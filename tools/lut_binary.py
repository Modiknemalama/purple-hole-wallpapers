#!/usr/bin/env python3
"""Strict readers for the version-1 GARGANTUA 1D LUT binary formats.

This module is the executable file-format contract shared by generator tests
and future native loaders. All multi-byte fields are little-endian. Payloads
are packed float32 values; header physical parameters are IEEE-754 float64.
"""
from __future__ import annotations

import math
import struct
from typing import Any

DEFLECTION_MAGIC = b"GARG1DLT"
DEFLECTION_VERSION = 1
DEFLECTION_HEADER_FORMAT = "<8sII7d"
DEFLECTION_HEADER_SIZE = struct.calcsize(DEFLECTION_HEADER_FORMAT)

DISK_MATERIAL_MAGIC = b"GARG1DMT"
DISK_MATERIAL_VERSION = 1
DISK_MATERIAL_HEADER_FORMAT = "<8sIIII8d"
DISK_MATERIAL_HEADER_SIZE = struct.calcsize(DISK_MATERIAL_HEADER_FORMAT)


def _require_exact_size(data: bytes | bytearray | memoryview,
                        header_size: int, payload_size: int,
                        label: str) -> None:
    expected = header_size + payload_size
    actual = len(data)
    if actual != expected:
        raise ValueError(
            f"{label}: expected exactly {expected} bytes, got {actual}"
        )


def _require_finite(values: tuple[float, ...], label: str) -> None:
    if not all(math.isfinite(value) for value in values):
        raise ValueError(f"{label}: non-finite header value")


def decode_deflection_lut(
    data: bytes | bytearray | memoryview,
) -> dict[str, Any]:
    """Decode and validate a GARG1DLT v1 table.

    Returned keys: version, count, mass, observer_radius, b_critical, b_max,
    epsilon, b_split, low_fraction, values.
    """
    if len(data) < DEFLECTION_HEADER_SIZE:
        raise ValueError("GARG1DLT: truncated header")

    (
        magic, version, count, mass, observer_radius, b_critical,
        b_max, epsilon, b_split, low_fraction
    ) = struct.unpack_from(DEFLECTION_HEADER_FORMAT, data)

    if magic != DEFLECTION_MAGIC:
        raise ValueError("GARG1DLT: invalid magic")
    if version != DEFLECTION_VERSION:
        raise ValueError(f"GARG1DLT: unsupported version {version}")
    if count < 16:
        raise ValueError("GARG1DLT: count must be at least 16")

    metadata = (
        mass, observer_radius, b_critical, b_max,
        epsilon, b_split, low_fraction
    )
    _require_finite(metadata, "GARG1DLT")
    if mass <= 0.0 or observer_radius <= 2.0 * mass:
        raise ValueError("GARG1DLT: invalid mass/observer radius")
    if not 0.0 < epsilon < 1.0:
        raise ValueError("GARG1DLT: epsilon must be in (0, 1)")
    expected_critical = 3.0 * math.sqrt(3.0) * mass
    if not math.isclose(
        b_critical, expected_critical, rel_tol=1.0e-9, abs_tol=1.0e-12
    ):
        raise ValueError("GARG1DLT: b_critical does not match mass")
    b_min = b_critical * (1.0 + epsilon)
    tangent_limit = observer_radius / math.sqrt(
        1.0 - 2.0 * mass / observer_radius
    )
    if not (b_min < b_split < b_max < tangent_limit):
        raise ValueError("GARG1DLT: invalid impact-parameter domain")
    if not 0.0 < low_fraction < 1.0:
        raise ValueError("GARG1DLT: low_fraction must be in (0, 1)")

    _require_exact_size(data, DEFLECTION_HEADER_SIZE, count * 4, "GARG1DLT")
    values = struct.unpack_from(f"<{count}f", data, DEFLECTION_HEADER_SIZE)
    if not all(math.isfinite(value) and value >= 0.0 for value in values):
        raise ValueError("GARG1DLT: samples must be finite and nonnegative")

    return {
        "version": version,
        "count": count,
        "mass": mass,
        "observer_radius": observer_radius,
        "b_critical": b_critical,
        "b_max": b_max,
        "epsilon": epsilon,
        "b_split": b_split,
        "low_fraction": low_fraction,
        "values": values,
    }


def decode_disk_material_lut(
    data: bytes | bytearray | memoryview,
) -> dict[str, Any]:
    """Decode and validate a GARG1DMT v1 radial RGBA profile.

    Returned keys: version, count, angle_samples, phase_samples, seed,
    color_mix, rin, rout, height_base, height_slope, alpha_scale, max_alpha,
    entries. Each entry is (K, S0.r, S0.g, S0.b).
    """
    if len(data) < DISK_MATERIAL_HEADER_SIZE:
        raise ValueError("GARG1DMT: truncated header")

    (
        magic, version, count, angle_samples, phase_samples,
        seed, color_mix, rin, rout, height_base, height_slope,
        alpha_scale, max_alpha
    ) = struct.unpack_from(DISK_MATERIAL_HEADER_FORMAT, data)

    if magic != DISK_MATERIAL_MAGIC:
        raise ValueError("GARG1DMT: invalid magic")
    if version != DISK_MATERIAL_VERSION:
        raise ValueError(f"GARG1DMT: unsupported version {version}")
    if count < 16:
        raise ValueError("GARG1DMT: count must be at least 16")
    if angle_samples < 8 or phase_samples < 4:
        raise ValueError("GARG1DMT: insufficient averaging samples")

    metadata = (
        seed, color_mix, rin, rout, height_base, height_slope,
        alpha_scale, max_alpha
    )
    _require_finite(metadata, "GARG1DMT")
    if not 0.0 < rin < rout:
        raise ValueError("GARG1DMT: require 0 < rin < rout")
    if height_base <= 0.0 or height_slope < 0.0:
        raise ValueError("GARG1DMT: invalid scale-height parameters")
    if alpha_scale <= 0.0 or not 0.0 < max_alpha < 1.0:
        raise ValueError("GARG1DMT: invalid alpha parameters")

    _require_exact_size(
        data, DISK_MATERIAL_HEADER_SIZE, count * 4 * 4, "GARG1DMT"
    )
    flat = struct.unpack_from(
        f"<{count * 4}f", data, DISK_MATERIAL_HEADER_SIZE
    )
    if not all(math.isfinite(value) and value >= 0.0 for value in flat):
        raise ValueError("GARG1DMT: payload channels must be finite and nonnegative")
    entries = tuple(
        tuple(flat[index:index + 4])
        for index in range(0, len(flat), 4)
    )

    return {
        "version": version,
        "count": count,
        "angle_samples": angle_samples,
        "phase_samples": phase_samples,
        "seed": seed,
        "color_mix": color_mix,
        "rin": rin,
        "rout": rout,
        "height_base": height_base,
        "height_slope": height_slope,
        "alpha_scale": alpha_scale,
        "max_alpha": max_alpha,
        "entries": entries,
    }
