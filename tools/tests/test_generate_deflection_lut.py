import importlib.util
import math
import struct
import tempfile
import unittest
from pathlib import Path

SCRIPT = Path(__file__).parents[1] / "generate_deflection_lut.py"
SPEC = importlib.util.spec_from_file_location("generate_deflection_lut", SCRIPT)
LUT = importlib.util.module_from_spec(SPEC)
SPEC.loader.exec_module(LUT)

MASS = LUT.DEFAULT_MASS
OBSERVER_RADIUS = LUT.DEFAULT_OBSERVER_RADIUS
EPSILON = LUT.DEFAULT_EPSILON
B_SPLIT = LUT.default_b_split(MASS)
B_MAX = LUT.default_b_max(MASS, OBSERVER_RADIUS)
LOW_FRACTION = LUT.DEFAULT_LOW_FRACTION
CRITICAL = 3.0 * math.sqrt(3.0) * MASS


class DeflectionLutTests(unittest.TestCase):
    def test_critical_impact_is_rejected_by_turning_solver(self):
        with self.assertRaises(ValueError):
            LUT.turning_radius(CRITICAL, MASS)

    def test_flat_reference_uses_local_observer_angle(self):
        tangent = LUT.local_tangent_impact(MASS, OBSERVER_RADIUS)
        self.assertAlmostEqual(
            LUT.flat_reference_angle(tangent, MASS, OBSERVER_RADIUS),
            0.5 * math.pi,
            places=12,
        )
        half_sine_impact = 0.5 * tangent
        self.assertAlmostEqual(
            LUT.flat_reference_angle(half_sine_impact, MASS, OBSERVER_RADIUS),
            5.0 * math.pi / 6.0,
            places=12,
        )

    def test_default_b_max_stays_inside_local_tangent_domain(self):
        tangent = LUT.local_tangent_impact(MASS, OBSERVER_RADIUS)
        self.assertLess(B_MAX, tangent)
        self.assertAlmostEqual(B_MAX / tangent, 1.0 - LUT.DEFAULT_B_MAX_MARGIN)

    def test_deflection_is_finite_and_converged(self):
        for impact in (2.36, 2.4, 2.6, 4.0, 8.0, 16.0, 23.0):
            coarse = LUT.deflection_angle(impact, MASS, OBSERVER_RADIUS, 512)
            fine = LUT.deflection_angle(impact, MASS, OBSERVER_RADIUS, 2048)
            self.assertTrue(math.isfinite(fine))
            self.assertLess(abs(coarse - fine), 1.0e-7)

    def test_hybrid_lut_interpolation_error(self):
        values, critical, minimum = LUT.generate(
            2048, MASS, OBSERVER_RADIUS, EPSILON,
            B_SPLIT, B_MAX, LOW_FRACTION, 1024
        )
        maximum_error = 0.0
        for i in range(1000):
            impact = minimum + (B_MAX - minimum) * i / 999.0
            approx = LUT.interpolate_table(
                values, impact, critical, EPSILON,
                B_SPLIT, B_MAX, LOW_FRACTION
            )
            exact = LUT.deflection_angle(impact, MASS, OBSERVER_RADIUS, 1024)
            maximum_error = max(maximum_error, abs(approx - exact))
        self.assertLess(maximum_error, 1.0e-3)

    def test_generated_samples_and_binary_header(self):
        values, critical, minimum = LUT.generate(
            64, MASS, OBSERVER_RADIUS, EPSILON,
            B_SPLIT, B_MAX, LOW_FRACTION, 512
        )
        self.assertEqual(len(values), 64)
        self.assertGreater(values[0], values[1])
        self.assertTrue(all(math.isfinite(v) for v in values))
        self.assertGreater(minimum, critical)
        with tempfile.TemporaryDirectory() as tmp:
            out = Path(tmp) / "table.g1d"
            raw = LUT.encode_table(
                values, MASS, OBSERVER_RADIUS, critical, B_MAX,
                EPSILON, B_SPLIT, LOW_FRACTION
            )
            out.write_bytes(raw)
            saved = out.read_bytes()
            (magic, version, count, mass, radius, b_critical, b_max,
             epsilon, b_split, low_fraction) = struct.unpack_from("<8sII7d", saved)
            self.assertEqual((magic, version, count), (LUT.MAGIC, 1, 64))
            self.assertAlmostEqual(mass, MASS)
            self.assertAlmostEqual(radius, OBSERVER_RADIUS)
            self.assertAlmostEqual(b_critical, critical)
            self.assertAlmostEqual(b_max, B_MAX)
            self.assertAlmostEqual(b_split, B_SPLIT)
            self.assertAlmostEqual(low_fraction, LOW_FRACTION)
            self.assertEqual(len(saved), 72 + count * 4)
            decoded = struct.unpack_from(f"<{count}f", saved, 72)
            self.assertTrue(all(math.isfinite(value) for value in decoded))

    def test_rejects_beyond_local_tangent_domain(self):
        tangent = LUT.local_tangent_impact(MASS, OBSERVER_RADIUS)
        with self.assertRaises(ValueError):
            LUT.generate(
                64, MASS, OBSERVER_RADIUS, EPSILON,
                B_SPLIT, tangent * 1.0001, LOW_FRACTION, 128
            )


if __name__ == "__main__":
    unittest.main()
