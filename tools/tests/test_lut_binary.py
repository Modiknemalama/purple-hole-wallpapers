import importlib.util
import math
import struct
import unittest
from pathlib import Path


def load_sibling(name, relative_path):
    path = (Path(__file__).parent / relative_path).resolve()
    spec = importlib.util.spec_from_file_location(name, path)
    module = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(module)
    return module


BINARY = load_sibling("lut_binary", "../lut_binary.py")
DEFLECTION = load_sibling(
    "generate_deflection_lut", "../generate_deflection_lut.py"
)
MATERIAL = load_sibling(
    "generate_disk_material_lut", "../generate_disk_material_lut.py"
)


class LutBinaryFormatTests(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        values, critical, _ = DEFLECTION.generate(
            count=32,
            mass=DEFLECTION.DEFAULT_MASS,
            observer_radius=DEFLECTION.DEFAULT_OBSERVER_RADIUS,
            epsilon=DEFLECTION.DEFAULT_EPSILON,
            b_split=DEFLECTION.default_b_split(DEFLECTION.DEFAULT_MASS),
            b_max=DEFLECTION.default_b_max(
                DEFLECTION.DEFAULT_MASS, DEFLECTION.DEFAULT_OBSERVER_RADIUS
            ),
            low_fraction=DEFLECTION.DEFAULT_LOW_FRACTION,
            steps=128,
        )
        cls.deflection_bytes = DEFLECTION.encode_table(
            values,
            DEFLECTION.DEFAULT_MASS,
            DEFLECTION.DEFAULT_OBSERVER_RADIUS,
            critical,
            DEFLECTION.default_b_max(
                DEFLECTION.DEFAULT_MASS, DEFLECTION.DEFAULT_OBSERVER_RADIUS
            ),
            DEFLECTION.DEFAULT_EPSILON,
            DEFLECTION.default_b_split(DEFLECTION.DEFAULT_MASS),
            DEFLECTION.DEFAULT_LOW_FRACTION,
        )

        entries, _, _ = MATERIAL.generate_profile(
            count=16, angle_samples=8, phase_samples=4
        )
        cls.material_bytes = MATERIAL.encode_profile(
            entries, 8, 4, MATERIAL.DEFAULT_SEED, MATERIAL.DEFAULT_COLOR_MIX,
            MATERIAL.DEFAULT_RIN, MATERIAL.DEFAULT_ROUT,
            MATERIAL.DEFAULT_HEIGHT_BASE, MATERIAL.DEFAULT_HEIGHT_SLOPE,
            MATERIAL.DEFAULT_ALPHA_SCALE, MATERIAL.DEFAULT_MAX_ALPHA
        )

    def test_deflection_round_trip_and_fixed_header_size(self):
        decoded = BINARY.decode_deflection_lut(memoryview(self.deflection_bytes))
        self.assertEqual(BINARY.DEFLECTION_HEADER_SIZE, 72)
        self.assertEqual(decoded["version"], 1)
        self.assertEqual(decoded["count"], 32)
        self.assertEqual(len(decoded["values"]), 32)
        self.assertAlmostEqual(decoded["mass"], DEFLECTION.DEFAULT_MASS)
        self.assertEqual(len(self.deflection_bytes), 72 + 32 * 4)

    def test_deflection_rejects_truncated_and_trailing_payloads(self):
        for candidate in (self.deflection_bytes[:-1], self.deflection_bytes + b"\0"):
            with self.subTest(length=len(candidate)):
                with self.assertRaisesRegex(ValueError, "exactly"):
                    BINARY.decode_deflection_lut(candidate)

    def test_deflection_rejects_invalid_magic_version_and_count(self):
        for offset, fmt, value in (
            (0, "<8s", b"BADMAGIC"),
            (8, "<I", 2),
            (12, "<I", 15),
        ):
            data = bytearray(self.deflection_bytes)
            struct.pack_into(fmt, data, offset, value)
            with self.subTest(offset=offset):
                with self.assertRaises(ValueError):
                    BINARY.decode_deflection_lut(data)

    def test_deflection_rejects_invalid_metadata_and_samples(self):
        cases = (
            (16, "<d", -1.0, "mass"),
            (32, "<d", 0.1, "b_critical"),
            (64, "<d", float("nan"), "non-finite"),
            (72, "<f", float("inf"), "samples"),
            (76, "<f", -0.5, "samples"),
        )
        for offset, fmt, value, label in cases:
            data = bytearray(self.deflection_bytes)
            struct.pack_into(fmt, data, offset, value)
            with self.subTest(offset=offset):
                with self.assertRaisesRegex(ValueError, label):
                    BINARY.decode_deflection_lut(data)

    def test_material_round_trip_and_fixed_header_size(self):
        decoded = BINARY.decode_disk_material_lut(self.material_bytes)
        self.assertEqual(BINARY.DISK_MATERIAL_HEADER_SIZE, 88)
        self.assertEqual(decoded["version"], 1)
        self.assertEqual(decoded["count"], 16)
        self.assertEqual(decoded["angle_samples"], 8)
        self.assertEqual(decoded["phase_samples"], 4)
        self.assertEqual(len(decoded["entries"]), 16)
        self.assertEqual(len(self.material_bytes), 88 + 16 * 4 * 4)

    def test_material_rejects_truncated_and_trailing_payloads(self):
        for candidate in (self.material_bytes[:-1], self.material_bytes + b"\0"):
            with self.subTest(length=len(candidate)):
                with self.assertRaisesRegex(ValueError, "exactly"):
                    BINARY.decode_disk_material_lut(candidate)

    def test_material_rejects_invalid_magic_version_and_dimensions(self):
        cases = (
            (0, "<8s", b"BADMAGIC"),
            (8, "<I", 2),
            (12, "<I", 15),
            (16, "<I", 7),
            (20, "<I", 3),
        )
        for offset, fmt, value in cases:
            data = bytearray(self.material_bytes)
            struct.pack_into(fmt, data, offset, value)
            with self.subTest(offset=offset):
                with self.assertRaises(ValueError):
                    BINARY.decode_disk_material_lut(data)

    def test_material_rejects_nonfinite_metadata_and_invalid_domain(self):
        cases = (
            (24, "<d", float("nan"), "non-finite"),
            (40, "<d", 0.0, "rin"),
            (48, "<d", 2.0, "rin"),
            (56, "<d", -0.1, "scale-height"),
            (64, "<d", -0.1, "scale-height"),
            (72, "<d", 0.0, "alpha"),
            (80, "<d", 1.0, "alpha"),
        )
        for offset, fmt, value, label in cases:
            data = bytearray(self.material_bytes)
            struct.pack_into(fmt, data, offset, value)
            with self.subTest(offset=offset):
                with self.assertRaisesRegex(ValueError, label):
                    BINARY.decode_disk_material_lut(data)

    def test_material_rejects_nonfinite_or_negative_payload_channels(self):
        for value, label in ((float("nan"), "payload"), (float("inf"), "payload"),
                             (-0.01, "payload")):
            data = bytearray(self.material_bytes)
            struct.pack_into("<f", data, BINARY.DISK_MATERIAL_HEADER_SIZE + 4, value)
            with self.subTest(value=value):
                with self.assertRaisesRegex(ValueError, label):
                    BINARY.decode_disk_material_lut(data)


if __name__ == "__main__":
    unittest.main()
