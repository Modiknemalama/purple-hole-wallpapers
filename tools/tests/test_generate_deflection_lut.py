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


class DeflectionLutTests(unittest.TestCase):
    def test_critical_impact_is_rejected_by_turning_solver(self):
        critical = 3.0 * math.sqrt(3.0)
        with self.assertRaises(ValueError):
            LUT.turning_radius(critical, 1.0)

    def test_deflection_is_finite_and_converged(self):
        for impact in (5.3, 6.0, 10.0, 20.0, 23.0, 24.0):
            coarse = LUT.deflection_angle(impact, 1.0, 24.0, 512)
            fine = LUT.deflection_angle(impact, 1.0, 24.0, 2048)
            self.assertTrue(math.isfinite(fine))
            self.assertLess(abs(coarse - fine), 1.0e-7)

    def test_hybrid_lut_interpolation_error(self):
        values, critical, minimum = LUT.generate(
            2048, 1.0, 24.0, 1.0e-4, 15.0, 25.06, 0.55, 1024
        )
        maximum_error = 0.0
        for i in range(1000):
            impact = minimum + (25.06 - minimum) * i / 999.0
            approx = LUT.interpolate_table(
                values, impact, critical, 1.0e-4, 15.0, 25.06, 0.55
            )
            exact = LUT.deflection_angle(impact, 1.0, 24.0, 1024)
            maximum_error = max(maximum_error, abs(approx - exact))
        self.assertLess(maximum_error, 1.0e-3)

    def test_generated_samples_and_binary_header(self):
        values, critical, minimum = LUT.generate(
            64, 1.0, 24.0, 1.0e-4, 15.0, 25.06, 0.55, 512
        )
        self.assertEqual(len(values), 64)
        self.assertGreater(values[0], values[1])
        self.assertTrue(all(math.isfinite(v) for v in values))
        self.assertGreater(minimum, critical)
        with tempfile.TemporaryDirectory() as tmp:
            out = Path(tmp) / "table.g1d"
            header = struct.pack(
                "<8sII7d", LUT.MAGIC, LUT.VERSION, len(values),
                1.0, 24.0, critical, 25.06, 1.0e-4, 15.0, 0.55
            )
            out.write_bytes(header + struct.pack(f"<{len(values)}f", *values))
            raw = out.read_bytes()
            magic, version, count, *_ = struct.unpack_from("<8sII7d", raw)
            self.assertEqual((magic, version, count), (LUT.MAGIC, 1, 64))
            self.assertEqual(len(raw), 72 + 64 * 4)

    def test_rejects_beyond_local_tangent_domain(self):
        with self.assertRaises(ValueError):
            LUT.generate(64, 1.0, 24.0, 1.0e-4, 15.0, 26.0, 0.55, 128)


if __name__ == "__main__":
    unittest.main()
