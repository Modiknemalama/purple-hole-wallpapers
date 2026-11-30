#!/usr/bin/env python3
"""Generate an averaged radial material LUT for the GARGANTUA disk core.

The generator mirrors the smooth/base part of the legacy diskSample() material,
averages it over azimuth and phase, then converts its mean surface alpha and
RGB into an equivalent Gaussian volume extinction K(r) and source function S0(r).
High-frequency cyan filaments, arcs, holograms, glitches and meteors are not
baked into the volume profile; they remain separate surface overlays.

Only Python's standard library is required.
"""
from __future__ import annotations

import argparse
import math
import struct
from pathlib import Path

MAGIC = b"GARG1DMT"
VERSION = 1
HEADER_FORMAT = "<8sIIII8d"
HEADER_SIZE = struct.calcsize(HEADER_FORMAT)
DEFAULT_COUNT = 128
DEFAULT_ANGLE_SAMPLES = 128
DEFAULT_PHASE_SAMPLES = 64
DEFAULT_SEED = 7.3
DEFAULT_COLOR_MIX = 0.08
DEFAULT_RIN = 2.9
DEFAULT_ROUT = 10.8
DEFAULT_HEIGHT_BASE = 0.10
DEFAULT_HEIGHT_SLOPE = 0.035
DEFAULT_ALPHA_SCALE = 2.2
DEFAULT_MAX_ALPHA = 0.95
GARG_SQRT_PI_OVER_ONE_POINT_FOUR = math.sqrt(math.pi / 1.4)


def fract(value: float) -> float:
    return value - math.floor(value)


def smoothstep(edge0: float, edge1: float, value: float) -> float:
    t = min(1.0, max(0.0, (value - edge0) / (edge1 - edge0)))
    return t * t * (3.0 - 2.0 * t)


def mix(a: float, b: float, t: float) -> float:
    return a * (1.0 - t) + b * t


def mix3(a: tuple[float, float, float],
         b: tuple[float, float, float], t: float
) -> tuple[float, float, float]:
    return tuple(mix(x, y, t) for x, y in zip(a, b))


def hash13(point: tuple[float, float, float], seed: float) -> float:
    p = [fract((value + seed * 0.317) * 0.1031) for value in point]
    dot_value = (
        p[0] * (p[1] + 33.33)
        + p[1] * (p[2] + 33.33)
        + p[2] * (p[0] + 33.33)
    )
    p = [value + dot_value for value in p]
    return fract((p[0] + p[1]) * p[2])


def pnoise(point: tuple[float, float, float], period: float,
           seed: float) -> float:
    cell = [math.floor(value) for value in point]
    f = [fract(value) for value in point]
    f = [value * value * (3.0 - 2.0 * value) for value in f]

    def lattice(dx: int, dy: int, dz: int) -> float:
        ip = (float(cell[0] + dx), float(cell[1] + dy),
              float((cell[2] + dz) % period))
        return hash13(ip, seed)

    n000 = lattice(0, 0, 0)
    n100 = lattice(1, 0, 0)
    n010 = lattice(0, 1, 0)
    n110 = lattice(1, 1, 0)
    n001 = lattice(0, 0, 1)
    n101 = lattice(1, 0, 1)
    n011 = lattice(0, 1, 1)
    n111 = lattice(1, 1, 1)
    lower = mix(mix(n000, n100, f[0]), mix(n010, n110, f[0]), f[1])
    upper = mix(mix(n001, n101, f[0]), mix(n011, n111, f[0]), f[1])
    return mix(lower, upper, f[2])


def pfbm(point: tuple[float, float, float], period: float,
         seed: float) -> float:
    total = 0.0
    amplitude = 0.5
    p = point
    size = period
    for _ in range(4):
        total += amplitude * pnoise(p, size, seed)
        p = tuple(value * 2.0 for value in p)
        size *= 2.0
        amplitude *= 0.5
    return total


def disk_heat(radius: float, rin: float) -> float:
    return ((rin / radius) ** 2.2 * 3.2 + 0.15) * math.sqrt(
        max(0.05, 1.0 - 1.0 / radius)
    )


def disk_tint(radius: float, toward: float, rin: float, rout: float,
              color_mix: float) -> tuple[float, float, float]:
    t = min(1.0, max(0.0, (radius - rin) / (rout - rin)))
    hot = mix3((0.45, 0.75, 1.45), (0.25, 1.15, 1.50), color_mix)
    mid = mix3((0.60, 0.20, 1.25), (0.15, 0.70, 1.15), color_mix * 0.7)
    outer = mix3((0.26, 0.08, 0.55), (0.06, 0.28, 0.55), color_mix * 0.6)
    base = mix3(hot, mid, smoothstep(0.0, 0.35, t))
    base = mix3(base, outer, smoothstep(0.35, 1.0, t))
    return (base[0] - 0.16 * toward,
            base[1] + 0.04 * toward,
            base[2] + 0.20 * toward)


def beam_factor(toward: float) -> float:
    """Legacy diskSample() Doppler/beaming multiplier."""
    value = min(2.2, max(0.25, 1.0 + 0.6 * toward))
    return value ** 3.0


def apply_directional_source(
    source: tuple[float, float, float], radius: float, toward: float,
    rin: float = DEFAULT_RIN, rout: float = DEFAULT_ROUT,
    color_mix: float = DEFAULT_COLOR_MIX
) -> tuple[float, float, float]:
    """Apply legacy beamF(toward)*diskTint(r,toward)/diskTint(r,0).

    The LUT source is calibrated at toward=0. This ratio reproduces the
    legacy base material's directional tint and beaming without sampling
    procedural density again. It intentionally does not modify extinction.
    """
    if not math.isfinite(radius) or radius <= 0.0:
        raise ValueError("radius must be finite and positive")
    if not math.isfinite(toward) or not -1.0 <= toward <= 1.0:
        raise ValueError("toward must be a finite dot product in [-1, 1]")
    if not (0.0 < rin < rout) or not math.isfinite(color_mix):
        raise ValueError("require finite color_mix and 0 < rin < rout")
    if len(source) != 3 or not all(math.isfinite(value) for value in source):
        raise ValueError("source must contain three finite channels")
    if toward == 0.0:
        return source

    tint_zero = disk_tint(radius, 0.0, rin, rout, color_mix)
    tint_directional = disk_tint(radius, toward, rin, rout, color_mix)
    tint_values = tint_zero + tint_directional
    if not all(math.isfinite(value) for value in tint_values):
        raise ValueError("tint contains non-finite channels")
    if any(value <= 1.0e-8 for value in tint_zero + tint_directional):
        raise ValueError("tint contains a non-positive or near-zero channel")

    beam = beam_factor(toward)
    return tuple(
        source[channel] * beam * tint_directional[channel] / tint_zero[channel]
        for channel in range(3)
    )


def edge_profile(radius: float, rin: float, rout: float) -> float:
    return smoothstep(rin, rin + 0.45, radius) * (
        1.0 - smoothstep(rout * 0.62, rout, radius)
    )


def sample_radial_material(
    radius: float, angle_samples: int, phase_samples: int, seed: float,
    color_mix: float, rin: float, rout: float, height_base: float,
    height_slope: float, alpha_scale: float, max_alpha: float
) -> tuple[tuple[float, float, float, float], float, tuple[float, float, float]]:
    """Return (K,S0.r,S0.g,S0.b), mean alpha and mean base surface RGB."""
    edge = edge_profile(radius, rin, rout)
    if edge <= 0.0:
        return (0.0, 0.0, 0.0, 0.0), 0.0, (0.0, 0.0, 0.0)

    winding = 3.5 * (rin / radius) ** 1.5 + 0.999
    lower_band = math.floor(winding)
    blend = smoothstep(0.0, 1.0, fract(winding))
    heat = disk_heat(radius, rin)
    base_tint = disk_tint(radius, 0.0, rin, rout, color_mix)
    alpha_sum = 0.0
    radiance_sum = [0.0, 0.0, 0.0]

    # Precompute angle and phase transforms. The groove noise depends only on
    # radius and phase, so it is also evaluated once per phase, not per angle.
    angle_directions = [
        (math.cos(2.0 * math.pi * (i + 0.5) / angle_samples),
         math.sin(2.0 * math.pi * (i + 0.5) / angle_samples))
        for i in range(angle_samples)
    ]
    phase_data = []
    for phase_index in range(phase_samples):
        phase = (phase_index + 0.5) / phase_samples
        time_z = phase * 4.0
        a0 = 2.0 * math.pi * phase * lower_band
        a1 = 2.0 * math.pi * phase * (lower_band + 1.0)
        phase_data.append((
            time_z, math.cos(a0), math.sin(a0),
            math.cos(a1), math.sin(a1),
            pnoise((radius * 9.0, 0.37, time_z), 4.0, seed),
        ))

    for time_z, c0, s0, c1, s1, grooves in phase_data:
        for cos_angle, sin_angle in angle_directions:
            px = radius * cos_angle
            pz = radius * sin_angle
            # rotate(hp.xz, -a0/-a1), expanded to avoid per-sample trig calls.
            q0 = (c0 * px + s0 * pz, -s0 * px + c0 * pz)
            q1 = (c1 * px + s1 * pz, -s1 * px + c1 * pz)
            d0 = pfbm((q0[0] * 1.35, q0[1] * 1.35, time_z), 4.0, seed)
            d1 = pfbm((q1[0] * 1.35, q1[1] * 1.35, time_z), 4.0, seed)
            swirl = mix(d0, d1, blend)
            density = edge * (0.35 + 1.3 * max(swirl, 0.0) ** 1.6) * (
                0.55 + 0.45 * grooves
            )
            alpha_sum += min(max_alpha, max(0.0, density * alpha_scale))

            # Only the base diskTint*density*heat term becomes the volume
            # source. The cyan swirl^5 highlight is retained as a surface overlay.
            for channel in range(3):
                radiance_sum[channel] += (
                    base_tint[channel] * density * heat * 0.85
                )

    sample_count = angle_samples * phase_samples
    mean_alpha = alpha_sum / sample_count
    mean_radiance = tuple(value / sample_count for value in radiance_sum)
    if mean_alpha <= 1.0e-8:
        return (0.0, 0.0, 0.0, 0.0), mean_alpha, mean_radiance

    height = height_base + height_slope * radius
    if height <= 0.0:
        raise ValueError("scale height must remain positive")
    optical_depth = -math.log1p(-mean_alpha)
    effective_extinction = optical_depth / (
        height * GARG_SQRT_PI_OVER_ONE_POINT_FOUR
    )
    source = tuple(value / mean_alpha for value in mean_radiance)
    return (effective_extinction, source[0], source[1], source[2]), mean_alpha, mean_radiance

def generate_profile(
    count: int = DEFAULT_COUNT, angle_samples: int = DEFAULT_ANGLE_SAMPLES,
    phase_samples: int = DEFAULT_PHASE_SAMPLES, seed: float = DEFAULT_SEED,
    color_mix: float = DEFAULT_COLOR_MIX, rin: float = DEFAULT_RIN,
    rout: float = DEFAULT_ROUT, height_base: float = DEFAULT_HEIGHT_BASE,
    height_slope: float = DEFAULT_HEIGHT_SLOPE,
    alpha_scale: float = DEFAULT_ALPHA_SCALE,
    max_alpha: float = DEFAULT_MAX_ALPHA
) -> tuple[list[tuple[float, float, float, float]], list[float], list[tuple[float, float, float]]]:
    if count < 16 or angle_samples < 8 or phase_samples < 4:
        raise ValueError("require count>=16, angle_samples>=8, phase_samples>=4")
    parameters = (
        seed, color_mix, rin, rout, height_base, height_slope,
        alpha_scale, max_alpha
    )
    if not all(math.isfinite(value) for value in parameters):
        raise ValueError("all material parameters must be finite")
    if not (0.0 < rin < rout):
        raise ValueError("require 0 < rin < rout")
    if not (height_base > 0.0 and height_slope >= 0.0):
        raise ValueError("require positive height_base and nonnegative height_slope")
    if not (alpha_scale > 0.0 and 0.0 < max_alpha < 1.0):
        raise ValueError("require alpha_scale>0 and 0<max_alpha<1")

    entries = []
    alphas = []
    radiances = []
    for index in range(count):
        radius = rin + (rout - rin) * index / (count - 1)
        entry, alpha, radiance = sample_radial_material(
            radius, angle_samples, phase_samples, seed, color_mix, rin, rout,
            height_base, height_slope, alpha_scale, max_alpha
        )
        entries.append(entry)
        alphas.append(alpha)
        radiances.append(radiance)
    return entries, alphas, radiances


def interpolate_profile(
    entries: list[tuple[float, float, float, float]],
    radius: float, rin: float, rout: float
) -> tuple[float, float, float, float]:
    """Manual linear interpolation matching the planned GLSL LUT sampler."""
    if len(entries) < 2 or rout <= rin:
        raise ValueError("profile requires at least two entries and rout>rin")
    u = min(1.0, max(0.0, (radius - rin) / (rout - rin)))
    texel = u * (len(entries) - 1)
    i0 = int(math.floor(texel))
    i1 = min(i0 + 1, len(entries) - 1)
    fraction = texel - i0
    return tuple(
        mix(a, b, fraction) for a, b in zip(entries[i0], entries[i1])
    )


def encode_profile(
    entries: list[tuple[float, float, float, float]],
    angle_samples: int, phase_samples: int, seed: float, color_mix: float,
    rin: float, rout: float, height_base: float, height_slope: float,
    alpha_scale: float, max_alpha: float
) -> bytes:
    """Serialize an 88-byte header followed by RGBA float32 radial samples."""
    header = struct.pack(
        HEADER_FORMAT, MAGIC, VERSION, len(entries), angle_samples, phase_samples,
        seed, color_mix, rin, rout, height_base, height_slope, alpha_scale, max_alpha
    )
    payload = struct.pack(
        f"<{len(entries) * 4}f",
        *(component for entry in entries for component in entry)
    )
    return header + payload


def main() -> None:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--output", type=Path,
                        default=Path("scene/lut/disk_material.g1d"))
    parser.add_argument("--count", type=int, default=DEFAULT_COUNT)
    parser.add_argument("--angles", type=int, default=DEFAULT_ANGLE_SAMPLES)
    parser.add_argument("--phases", type=int, default=DEFAULT_PHASE_SAMPLES)
    parser.add_argument("--seed", type=float, default=DEFAULT_SEED)
    parser.add_argument("--color-mix", type=float, default=DEFAULT_COLOR_MIX)
    parser.add_argument("--rin", type=float, default=DEFAULT_RIN)
    parser.add_argument("--rout", type=float, default=DEFAULT_ROUT)
    parser.add_argument("--height-base", type=float, default=DEFAULT_HEIGHT_BASE)
    parser.add_argument("--height-slope", type=float, default=DEFAULT_HEIGHT_SLOPE)
    parser.add_argument("--alpha-scale", type=float, default=DEFAULT_ALPHA_SCALE)
    parser.add_argument("--max-alpha", type=float, default=DEFAULT_MAX_ALPHA)
    args = parser.parse_args()

    entries, alphas, _ = generate_profile(
        args.count, args.angles, args.phases, args.seed, args.color_mix,
        args.rin, args.rout, args.height_base, args.height_slope,
        args.alpha_scale, args.max_alpha
    )
    encoded = encode_profile(
        entries, args.angles, args.phases, args.seed, args.color_mix,
        args.rin, args.rout, args.height_base, args.height_slope,
        args.alpha_scale, args.max_alpha
    )
    args.output.parent.mkdir(parents=True, exist_ok=True)
    args.output.write_bytes(encoded)
    print(f"wrote {args.output} ({len(encoded)} bytes)")
    print(
        f"samples={args.count} angles={args.angles} phases={args.phases} "
        f"alpha_range={min(alphas):.6f}..{max(alphas):.6f}"
    )
    print(f"all finite: {all(math.isfinite(v) for e in entries for v in e)}")


if __name__ == "__main__":
    main()
