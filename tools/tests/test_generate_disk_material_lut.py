import math
import struct
import subprocess
import sys
import tempfile
import unittest
from pathlib import Path
from unittest import mock

import importlib.util

SCRIPT = Path(__file__).parents[1] / "generate_disk_material_lut.py"
SPEC = importlib.util.spec_from_file_location("generate_disk_material_lut", SCRIPT)
LUT = importlib.util.module_from_spec(SPEC)
SPEC.loader.exec_module(LUT)


BINARY_SPEC = importlib.util.spec_from_file_location(
    "lut_binary", Path(__file__).parents[1] / "lut_binary.py"
)
BINARY = importlib.util.module_from_spec(BINARY_SPEC)
BINARY_SPEC.loader.exec_module(BINARY)

class DiskMaterialLutTests(unittest.TestCase):
    def test_normal_incidence_profile_reconstructs_mean_alpha_and_radiance(self):
        entries, alphas, radiances = LUT.generate_profile(
            count=16, angle_samples=16, phase_samples=8
        )
        for index in (3, 6, 9, 12):
            radius = LUT.DEFAULT_RIN + (
                LUT.DEFAULT_ROUT - LUT.DEFAULT_RIN
            ) * index / (len(entries) - 1)
            extinction, sr, sg, sb = entries[index]
            height = LUT.DEFAULT_HEIGHT_BASE + LUT.DEFAULT_HEIGHT_SLOPE * radius
            optical_depth = (
                extinction * height * LUT.GARG_SQRT_PI_OVER_ONE_POINT_FOUR
            )
            reconstructed_alpha = 1.0 - math.exp(-optical_depth)
            self.assertAlmostEqual(reconstructed_alpha, alphas[index], places=12)
            for source, target in zip((sr, sg, sb), radiances[index]):
                self.assertAlmostEqual(source * reconstructed_alpha, target, places=12)

    def test_radial_endpoints_are_zero_and_all_values_are_finite(self):
        entries, alphas, _ = LUT.generate_profile(
            count=16, angle_samples=8, phase_samples=4
        )
        self.assertEqual(entries[0], (0.0, 0.0, 0.0, 0.0))
        self.assertEqual(entries[-1], (0.0, 0.0, 0.0, 0.0))
        self.assertEqual(alphas[0], 0.0)
        self.assertEqual(alphas[-1], 0.0)
        self.assertTrue(all(
            math.isfinite(value) for entry in entries for value in entry
        ))

    def test_profile_generation_is_deterministic(self):
        args = dict(count=16, angle_samples=12, phase_samples=6)
        first = LUT.generate_profile(**args)
        second = LUT.generate_profile(**args)
        self.assertEqual(first, second)
    
    def test_generation_rejects_nonfinite_material_parameters(self):
        invalid_parameters = (
            ("seed", float("nan")),
            ("seed", float("inf")),
            ("color_mix", float("nan")),
            ("color_mix", float("inf")),
            ("rout", float("inf")),
            ("height_base", float("inf")),
            ("height_slope", float("nan")),
            ("alpha_scale", float("inf")),
            ("max_alpha", float("nan")),
        )
        for name, value in invalid_parameters:
            with self.subTest(parameter=name, value=value):
                with self.assertRaisesRegex(
                    ValueError, "all material parameters must be finite"
                ):
                    LUT.generate_profile(
                        count=16, angle_samples=8, phase_samples=4,
                        **{name: value}
                    )

    def test_cli_rejects_nonfinite_color_mix_before_writing(self):
        with tempfile.TemporaryDirectory() as tmp:
            output = Path(tmp) / "disk_material.g1d"
            result = subprocess.run(
                [
                    sys.executable, str(SCRIPT),
                    "--output", str(output),
                    "--count", "16",
                    "--angles", "8",
                    "--phases", "4",
                    "--color-mix", "nan",
                ],
                check=False,
                capture_output=True,
                text=True,
            )
            self.assertNotEqual(result.returncode, 0)
            self.assertIn("all material parameters must be finite", result.stderr)
            self.assertFalse(output.exists())


    def test_directional_source_matches_legacy_beaming_and_tint_ratio(self):
        radius = 7.25
        source = (0.17, 0.23, 0.41)
        tint_zero = LUT.disk_tint(
            radius, 0.0, LUT.DEFAULT_RIN, LUT.DEFAULT_ROUT, LUT.DEFAULT_COLOR_MIX
        )
        for toward in (-1.0, -0.4, 0.0, 0.35, 1.0):
            tint_directional = LUT.disk_tint(
                radius, toward, LUT.DEFAULT_RIN, LUT.DEFAULT_ROUT,
                LUT.DEFAULT_COLOR_MIX
            )
            expected = tuple(
                source[channel] * LUT.beam_factor(toward)
                * tint_directional[channel] / tint_zero[channel]
                for channel in range(3)
            )
            actual = LUT.apply_directional_source(source, radius, toward)
            for value, reference in zip(actual, expected):
                self.assertAlmostEqual(value, reference, places=14)
        self.assertEqual(
            LUT.apply_directional_source(source, radius, 0.0), source
        )

    def test_directional_source_rejects_invalid_dot_products_and_tint(self):
        source = (0.2, 0.3, 0.4)
        for toward in (float("nan"), float("inf"), -1.01, 1.01):
            with self.subTest(toward=toward):
                with self.assertRaises(ValueError):
                    LUT.apply_directional_source(source, 7.0, toward)

        with mock.patch.object(LUT, "disk_tint", return_value=(0.0, 1.0, 1.0)):
            with self.assertRaisesRegex(ValueError, "near-zero"):
                LUT.apply_directional_source(source, 7.0, 0.5)

        with self.assertRaises(ValueError):
            LUT.apply_directional_source((float("nan"), 0.3, 0.4), 7.0, 0.0)

    def test_sampler_clamps_and_interpolates(self):
        entries = [
            (0.0, 0.0, 0.0, 0.0),
            (2.0, 1.0, 2.0, 3.0),
            (4.0, 2.0, 4.0, 6.0),
        ]
        self.assertEqual(LUT.interpolate_profile(entries, 2.0, 2.0, 4.0), entries[0])
        self.assertEqual(LUT.interpolate_profile(entries, 4.0, 2.0, 4.0), entries[-1])
        middle = LUT.interpolate_profile(entries, 3.0, 2.0, 4.0)
        self.assertEqual(middle, (2.0, 1.0, 2.0, 3.0))

    def test_binary_encoder_serializes_real_profile_entries(self):
        entries, alphas, radiances = LUT.generate_profile(
            count=16, angle_samples=8, phase_samples=4
        )
        raw = LUT.encode_profile(
            entries, 8, 4, LUT.DEFAULT_SEED, LUT.DEFAULT_COLOR_MIX,
            LUT.DEFAULT_RIN, LUT.DEFAULT_ROUT,
            LUT.DEFAULT_HEIGHT_BASE, LUT.DEFAULT_HEIGHT_SLOPE,
            LUT.DEFAULT_ALPHA_SCALE, LUT.DEFAULT_MAX_ALPHA
        )
        with tempfile.TemporaryDirectory() as tmp:
            out = Path(tmp) / "disk_material.g1d"
            out.write_bytes(raw)
            saved = out.read_bytes()
        self.assertEqual(len(saved), LUT.HEADER_SIZE + 16 * 4 * 4)
        (magic, version, count, angles, phases, seed, color_mix,
         rin, rout, h0, h1, alpha_scale, max_alpha) = struct.unpack_from(
            LUT.HEADER_FORMAT, saved
        )
        self.assertEqual((magic, version, count, angles, phases),
                         (LUT.MAGIC, LUT.VERSION, 16, 8, 4))
        self.assertAlmostEqual(seed, LUT.DEFAULT_SEED)
        self.assertAlmostEqual(color_mix, LUT.DEFAULT_COLOR_MIX)
        self.assertAlmostEqual(rin, LUT.DEFAULT_RIN)
        self.assertAlmostEqual(rout, LUT.DEFAULT_ROUT)
        self.assertAlmostEqual(h0, LUT.DEFAULT_HEIGHT_BASE)
        self.assertAlmostEqual(h1, LUT.DEFAULT_HEIGHT_SLOPE)
        self.assertAlmostEqual(alpha_scale, LUT.DEFAULT_ALPHA_SCALE)
        self.assertAlmostEqual(max_alpha, LUT.DEFAULT_MAX_ALPHA)
        payload = struct.unpack_from("<64f", saved, LUT.HEADER_SIZE)
        self.assertTrue(all(math.isfinite(value) for value in payload))
        decoded = [tuple(payload[i:i + 4]) for i in range(0, len(payload), 4)]
        for index in (3, 6, 9, 12):
            radius = LUT.DEFAULT_RIN + (
                LUT.DEFAULT_ROUT - LUT.DEFAULT_RIN
            ) * index / (len(decoded) - 1)
            extinction, sr, sg, sb = decoded[index]
            height = LUT.DEFAULT_HEIGHT_BASE + LUT.DEFAULT_HEIGHT_SLOPE * radius
            tau = extinction * height * LUT.GARG_SQRT_PI_OVER_ONE_POINT_FOUR
            alpha32 = 1.0 - math.exp(-tau)
            self.assertAlmostEqual(alpha32, alphas[index], delta=2.0e-6)
            for source, target in zip((sr, sg, sb), radiances[index]):
                self.assertAlmostEqual(source * alpha32, target, delta=2.0e-6)

    def test_radial_lut_interpolation_matches_direct_midpoint_samples(self):
        count = 128
        entries, _, _ = LUT.generate_profile(
            count=count, angle_samples=32, phase_samples=16
        )
        for fraction in (0.08, 0.17, 0.31, 0.48, 0.63, 0.79, 0.92):
            texel = fraction * (count - 1)
            radius = LUT.DEFAULT_RIN + fraction * (
                LUT.DEFAULT_ROUT - LUT.DEFAULT_RIN
            )
            interpolated = LUT.interpolate_profile(
                entries, radius, LUT.DEFAULT_RIN, LUT.DEFAULT_ROUT
            )
            direct, _, _ = LUT.sample_radial_material(
                radius, 32, 16, LUT.DEFAULT_SEED, LUT.DEFAULT_COLOR_MIX,
                LUT.DEFAULT_RIN, LUT.DEFAULT_ROUT,
                LUT.DEFAULT_HEIGHT_BASE, LUT.DEFAULT_HEIGHT_SLOPE,
                LUT.DEFAULT_ALPHA_SCALE, LUT.DEFAULT_MAX_ALPHA
            )
            for actual, expected in zip(interpolated, direct):
                self.assertLessEqual(
                    abs(actual - expected) / max(abs(expected), 1.0e-5),
                    0.02,
                )

    def test_cli_writes_readable_binary_profile(self):
        with tempfile.TemporaryDirectory() as tmp:
            output = Path(tmp) / "nested" / "disk_material.g1d"
            result = subprocess.run(
                [
                    sys.executable, str(SCRIPT),
                    "--output", str(output),
                    "--count", "16",
                    "--angles", "8",
                    "--phases", "4",
                ],
                check=True,
                capture_output=True,
                text=True,
            )
            self.assertTrue(output.is_file())
            self.assertIn("wrote ", result.stdout)
            self.assertIn("all finite: True", result.stdout)

            raw = output.read_bytes()
            self.assertEqual(len(raw), LUT.HEADER_SIZE + 16 * 4 * 4)
            magic, version, count, angles, phases = struct.unpack_from(
                "<8sIIII", raw
            )
            self.assertEqual(
                (magic, version, count, angles, phases),
                (LUT.MAGIC, LUT.VERSION, 16, 8, 4),
            )
            payload = struct.unpack_from("<64f", raw, LUT.HEADER_SIZE)
            self.assertTrue(all(math.isfinite(value) for value in payload))
            decoded = BINARY.decode_disk_material_lut(raw)
            self.assertEqual(decoded["version"], 1)
            self.assertEqual(decoded["count"], 16)
            self.assertEqual(decoded["angle_samples"], 8)
            self.assertEqual(decoded["phase_samples"], 4)
            self.assertEqual(len(decoded["entries"]), 16)

    def test_float32_profile_payload_stays_finite_near_dark_outer_edge(self):
        entries, _, _ = LUT.generate_profile(
            count=64, angle_samples=16, phase_samples=8
        )
        raw = LUT.encode_profile(
            entries, 16, 8, LUT.DEFAULT_SEED, LUT.DEFAULT_COLOR_MIX,
            LUT.DEFAULT_RIN, LUT.DEFAULT_ROUT, LUT.DEFAULT_HEIGHT_BASE,
            LUT.DEFAULT_HEIGHT_SLOPE, LUT.DEFAULT_ALPHA_SCALE, LUT.DEFAULT_MAX_ALPHA
        )
        payload = struct.unpack_from(
            f"<{len(entries) * 4}f", raw, LUT.HEADER_SIZE
        )
        self.assertTrue(all(math.isfinite(value) for value in payload))
        self.assertTrue(all(value >= 0.0 for value in payload))
        self.assertEqual(payload[-4:], (0.0, 0.0, 0.0, 0.0))
    def test_profile_averaging_converges_with_more_angle_and_phase_samples(self):
        radius = 9.0
        low = LUT.sample_radial_material(
            radius, 64, 32, LUT.DEFAULT_SEED, LUT.DEFAULT_COLOR_MIX,
            LUT.DEFAULT_RIN, LUT.DEFAULT_ROUT, LUT.DEFAULT_HEIGHT_BASE,
            LUT.DEFAULT_HEIGHT_SLOPE, LUT.DEFAULT_ALPHA_SCALE, LUT.DEFAULT_MAX_ALPHA
        )
        high = LUT.sample_radial_material(
            radius, 128, 128, LUT.DEFAULT_SEED, LUT.DEFAULT_COLOR_MIX,
            LUT.DEFAULT_RIN, LUT.DEFAULT_ROUT, LUT.DEFAULT_HEIGHT_BASE,
            LUT.DEFAULT_HEIGHT_SLOPE, LUT.DEFAULT_ALPHA_SCALE, LUT.DEFAULT_MAX_ALPHA
        )
        self.assertLess(abs(low[1] - high[1]) / high[1], 0.02)
        for a, b in zip(low[0], high[0]):
            self.assertLess(abs(a - b) / max(abs(b), 1.0e-8), 0.02)


if __name__ == "__main__":
    unittest.main()
