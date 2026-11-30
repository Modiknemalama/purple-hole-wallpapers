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


def integrate_profile_nodes(nodes, entries, rin, rout):
    radiance = [0.0, 0.0, 0.0]
    transmittance = 1.0
    total_optical_depth = 0.0
    for _, weight, _, _, _, radius in nodes:
        extinction, sr, sg, sb = MATERIAL_LUT.interpolate_profile(
            entries, radius, rin, rout
        )
        delta_tau = max(0.0, extinction * weight)
        alpha = 1.0 - math.exp(-delta_tau)
        source = (sr, sg, sb)
        for channel in range(3):
            radiance[channel] += transmittance * source[channel] * alpha
        transmittance *= math.exp(-delta_tau)
        total_optical_depth += delta_tau
    return tuple(radiance), transmittance, total_optical_depth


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
