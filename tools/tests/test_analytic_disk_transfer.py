import importlib.util
import math
import unittest
from pathlib import Path


def load_sibling(name, filename):
    path = (Path(__file__).parent / filename).resolve()
    spec = importlib.util.spec_from_file_location(name, path)
    module = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(module)
    return module


DISK_MATH = load_sibling("test_analytic_disk_math", "test_analytic_disk_math.py")
MATERIAL_LUT = load_sibling(
    "generate_disk_material_lut", "../generate_disk_material_lut.py"
)


def integrate_profile_node_groups(groups, entries, rin, rout):
    """Integrate ordered ray legs while carrying one T across all of them."""
    radiance = [0.0, 0.0, 0.0]
    transmittance = 1.0
    total_optical_depth = 0.0
    for nodes, toward in groups:
        for _, weight, _, _, _, radius in nodes:
            extinction, sr, sg, sb = MATERIAL_LUT.interpolate_profile(
                entries, radius, rin, rout
            )
            delta_tau = max(0.0, extinction * weight)
            alpha = -math.expm1(-delta_tau)
            source = MATERIAL_LUT.apply_directional_source(
                (sr, sg, sb), radius, toward, rin, rout
            )
            for channel in range(3):
                radiance[channel] += transmittance * source[channel] * alpha
            transmittance *= math.exp(-delta_tau)
            total_optical_depth += delta_tau
    return tuple(radiance), transmittance, total_optical_depth


def integrate_profile_nodes(nodes, entries, rin, rout):
    return integrate_profile_node_groups(((nodes, 0.0),), entries, rin, rout)


def optical_depth_from_nodes(nodes, entries, rin, rout):
    return sum(
        MATERIAL_LUT.interpolate_profile(entries, node[5], rin, rout)[0]
        * node[1]
        for node in nodes
    )


class AnalyticDiskTransferTests(unittest.TestCase):
    def test_vertical_core_transfer_matches_mean_surface_reference(self):
        entries, alphas, mean_radiances = MATERIAL_LUT.generate_profile(
            count=16, angle_samples=16, phase_samples=8
        )
        index = 8
        rin, rout = MATERIAL_LUT.DEFAULT_RIN, MATERIAL_LUT.DEFAULT_ROUT
        radius = rin + (rout - rin) * index / (len(entries) - 1)
        position = (radius, 0.0, -4.0)
        direction = (0.0, 0.0, 1.0)
        intervals = [(0.0, 8.0)]
        nodes = DISK_MATH.gaussian_coordinate_quadrature_nodes(
            position, direction, intervals
        )
        radiance, transmittance, optical_depth = integrate_profile_nodes(
            nodes, entries, rin, rout
        )
        self.assertEqual(len(nodes), 1)
        self.assertAlmostEqual(transmittance, 1.0 - alphas[index], delta=2.0e-7)
        for actual, expected in zip(radiance, mean_radiances[index]):
            self.assertAlmostEqual(actual, expected, delta=2.0e-7)
        self.assertAlmostEqual(transmittance, math.exp(-optical_depth), places=14)

    def test_reversed_path_with_opposite_vertical_direction_keeps_column(self):
        entries, _, _ = MATERIAL_LUT.generate_profile(
            count=48, angle_samples=16, phase_samples=8
        )
        rin, rout = MATERIAL_LUT.DEFAULT_RIN, MATERIAL_LUT.DEFAULT_ROUT
        position = (-12.0, 3.8, -1.0)  # x, z, y
        direction = (math.sqrt(0.91), 0.0, 0.3)
        t_max = 26.0
        intervals = DISK_MATH.annulus_intervals(
            position[:2], direction[:2], t_max, rin, rout
        )
        forward_nodes = DISK_MATH.gaussian_coordinate_quadrature_nodes(
            position, direction, intervals
        )

        end_position = tuple(
            position[index] + direction[index] * t_max for index in range(3)
        )
        reverse_direction = tuple(-value for value in direction)
        reverse_intervals = DISK_MATH.annulus_intervals(
            end_position[:2], reverse_direction[:2], t_max, rin, rout
        )
        reverse_nodes = DISK_MATH.gaussian_coordinate_quadrature_nodes(
            end_position, reverse_direction, reverse_intervals
        )
        self.assertTrue(forward_nodes)
        self.assertTrue(reverse_nodes)
        self.assertGreater(direction[2], 0.0)
        self.assertLess(reverse_direction[2], 0.0)
        for nodes in (forward_nodes, reverse_nodes):
            distances = [node[0] for node in nodes]
            self.assertTrue(all(
                distances[index] <= distances[index + 1]
                for index in range(len(distances) - 1)
            ))

        forward_tau = optical_depth_from_nodes(
            forward_nodes, entries, rin, rout
        )
        reverse_tau = optical_depth_from_nodes(
            reverse_nodes, entries, rin, rout
        )
        self.assertAlmostEqual(
            forward_tau, reverse_tau,
            delta=max(1.0e-5, abs(forward_tau) * 0.003)
        )

    def test_broken_ray_legs_carry_transmittance_and_directional_source(self):
        entries, _, _ = MATERIAL_LUT.generate_profile(
            count=48, angle_samples=16, phase_samples=8
        )
        rin, rout = MATERIAL_LUT.DEFAULT_RIN, MATERIAL_LUT.DEFAULT_ROUT

        leg1_position = (-12.0, 1.5, -0.5)
        leg1_direction = (math.sqrt(0.96), 0.0, 0.2)
        leg1_intervals = DISK_MATH.annulus_intervals(
            leg1_position[:2], leg1_direction[:2], 26.0, rin, rout
        )
        leg1_nodes = DISK_MATH.gaussian_coordinate_quadrature_nodes(
            leg1_position, leg1_direction, leg1_intervals
        )

        leg2_position = (0.0, 0.0, 0.25)
        leg2_direction = (0.8, 0.6, 0.0)
        leg2_intervals = DISK_MATH.annulus_intervals(
            leg2_position[:2], leg2_direction[:2], 14.0, rin, rout
        )
        leg2_nodes = DISK_MATH.gaussian_coordinate_quadrature_nodes(
            leg2_position, leg2_direction, leg2_intervals
        )
        self.assertTrue(leg1_nodes)
        self.assertTrue(leg2_nodes)

        first_radiance, first_t, _ = integrate_profile_node_groups(
            ((leg1_nodes, 0.65),), entries, rin, rout
        )
        second_radiance, second_t, _ = integrate_profile_node_groups(
            ((leg2_nodes, -0.25),), entries, rin, rout
        )
        combined_radiance, combined_t, combined_tau = (
            integrate_profile_node_groups(
                ((leg1_nodes, 0.65), (leg2_nodes, -0.25)),
                entries, rin, rout
            )
        )
        expected_radiance = tuple(
            first_radiance[channel] + first_t * second_radiance[channel]
            for channel in range(3)
        )
        self.assertGreater(combined_tau, 0.0)
        for actual, expected in zip(combined_radiance, expected_radiance):
            self.assertAlmostEqual(actual, expected, places=12)
        self.assertAlmostEqual(combined_t, first_t * second_t, places=14)

        without_directional = integrate_profile_node_groups(
            ((leg1_nodes, 0.0), (leg2_nodes, 0.0)),
            entries, rin, rout
        )
        self.assertAlmostEqual(combined_t, without_directional[1], places=14)
        self.assertAlmostEqual(combined_tau, without_directional[2], places=12)

    def test_transmittance_is_carried_across_both_annulus_intervals(self):
        entries, _, _ = MATERIAL_LUT.generate_profile(
            count=32, angle_samples=16, phase_samples=8
        )
        rin, rout = MATERIAL_LUT.DEFAULT_RIN, MATERIAL_LUT.DEFAULT_ROUT
        position = (-6.0, 0.0, 0.0)
        direction = (1.0, 0.0, 0.0)
        intervals = DISK_MATH.annulus_intervals(
            position[:2], direction[:2], 12.0, rin, rout
        )
        self.assertEqual(len(intervals), 2)
        nodes = DISK_MATH.gaussian_coordinate_quadrature_nodes(
            position, direction, intervals
        )
        distances = [node[0] for node in nodes]
        self.assertTrue(all(
            distances[i] <= distances[i + 1]
            for i in range(len(distances) - 1)
        ))
        _, transmittance, total_tau = integrate_profile_nodes(
            nodes, entries, rin, rout
        )
        self.assertAlmostEqual(transmittance, math.exp(-total_tau), places=14)
        self.assertLess(transmittance, 1.0)
        self.assertGreater(total_tau, 0.0)


if __name__ == "__main__":
    unittest.main()
