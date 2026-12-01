import unittest

from tools import compare_ray_trajectories as comparison


class RayTrajectoryComparisonTests(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.profile = comparison.load_legacy_profile()

    def test_cpu_profile_uses_committed_legacy_scene_constants(self):
        self.assertAlmostEqual(self.profile["lens_strength"], 0.9)
        self.assertAlmostEqual(self.profile["mass"], 0.45)
        self.assertEqual(self.profile["max_steps"], 80)
        self.assertAlmostEqual(self.profile["disk_thickness"], 0.01)
        self.assertEqual(self.profile["observer"], (19.8, 3.84, -13.57))

        shader = comparison.LEGACY_SHADER.read_text(encoding="utf-8")
        self.assertIn("float h2 = dot(hv, hv)*uLens;", shader)
        self.assertIn("v += acc*dt;", shader)
        self.assertIn("p += v*dt;", shader)
        self.assertIn("if(p.y*prev.y < 0.0)", shader)
        self.assertIn("if(r2 > 1400.0 && dot(p, v) > 0.0) break;", shader)

    def test_legacy_cpu_path_records_both_original_disk_crossings(self):
        result = comparison.compare_ray(0.620, 0.440, self.profile)
        old_radii = [item["radius"] for item in result["legacy_disk_crossings"]]

        self.assertEqual(result["legacy"]["termination"], "step_limit")
        self.assertEqual(result["legacy"]["steps"], 80)
        self.assertEqual(len(old_radii), 2)
        self.assertAlmostEqual(old_radii[0], 7.2601, delta=0.01)
        self.assertAlmostEqual(old_radii[1], 10.6030, delta=0.01)

    def test_broken_ray_matches_near_crossing_but_misplaces_far_crossing(self):
        result = comparison.compare_ray(0.620, 0.440, self.profile)
        old_radii = [item["radius"] for item in result["legacy_disk_crossings"]]
        new_radii = [item["radius"] for item in result["broken_disk_crossings"]]

        self.assertEqual(len(old_radii), 2)
        self.assertEqual(len(new_radii), 2)
        self.assertLess(abs(old_radii[0] - new_radii[0]), 0.05)
        self.assertGreater(abs(old_radii[1] - new_radii[1]), 3.0)
        self.assertLess(abs(new_radii[0] - new_radii[1]), 0.05)

    def test_legacy_pericenter_matches_schwarzschild_turning_radius_better(self):
        result = comparison.compare_ray(0.620, 0.440, self.profile)
        old_min_radius = result["legacy"]["min_radius"]
        new_turn_radius = result["broken"]["turn_radius"]
        schwarzschild_turn_radius = comparison.generate_deflection_lut.turning_radius(
            result["impact"], self.profile["mass"]
        )

        self.assertLess(abs(old_min_radius - schwarzschild_turn_radius), 0.06)
        self.assertGreater(abs(new_turn_radius - schwarzschild_turn_radius), 0.5)

    def test_current_broken_ray_can_miss_a_legacy_annulus_crossing(self):
        result = comparison.compare_ray(0.610, 0.550, self.profile)
        self.assertEqual(result["legacy"]["termination"], "step_limit")
        self.assertEqual(len(result["legacy_disk_crossings"]), 1)
        self.assertEqual(len(result["broken_disk_crossings"]), 0)

    def test_weak_field_total_bend_agrees_while_crossing_position_does_not(self):
        for uv in ((0.500, 0.400), (0.550, 0.400), (0.600, 0.400)):
            with self.subTest(uv=uv):
                result = comparison.compare_ray(*uv, self.profile)
                self.assertEqual(result["legacy"]["termination"], "escaped")
                self.assertIsNotNone(result["bend_angle_error"])
                self.assertLess(result["bend_angle_error"], 0.02)

    def test_near_critical_legacy_path_reaches_the_80_step_limit(self):
        result = comparison.compare_ray(0.630, 0.500, self.profile)
        critical = 3.0 * (3.0 ** 0.5) * self.profile["mass"]

        self.assertGreater(result["impact"], critical)
        self.assertEqual(result["legacy"]["termination"], "step_limit")
        self.assertEqual(result["legacy"]["steps"], 80)
        self.assertEqual(result["broken"]["status"], "escape")
        self.assertGreater(result["broken"]["deflection"], 8.0)


if __name__ == "__main__":
    unittest.main()
