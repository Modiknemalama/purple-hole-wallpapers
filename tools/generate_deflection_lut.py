#!/usr/bin/env python3
"""Generate a 1D Schwarzschild deflection LUT for the GARGANTUA prototype.

The table uses a hybrid coordinate: logarithmic close to the critical impact
parameter, then linear toward the observer's tangent domain. This preserves
resolution both near the photon sphere and near the high-impact edge.
Only Python's standard library is required.
"""
from __future__ import annotations

import argparse
import math
import struct
from pathlib import Path

MAGIC = b"GARG1DLT"
VERSION = 1
DEFAULT_COUNT = 2048
DEFAULT_MASS = 0.45  # 0.5 * the scene's fixed uLens=0.9
DEFAULT_OBSERVER_RADIUS = 24.0
DEFAULT_EPSILON = 1.0e-4
DEFAULT_B_SPLIT_M = 15.0  # split at 15 effective Schwarzschild masses
DEFAULT_B_MAX_MARGIN = 1.0e-4
DEFAULT_LOW_FRACTION = 0.55
DEFAULT_QUADRATURE_STEPS = 1024


def local_tangent_impact(mass: float, observer_radius: float) -> float:
    """Maximum impact parameter for a locally tangential ray at the observer."""
    if mass <= 0.0 or observer_radius <= 2.0 * mass:
        raise ValueError("require positive mass and observer outside the horizon")
    lapse_squared = 1.0 - 2.0 * mass / observer_radius
    return observer_radius / math.sqrt(lapse_squared)


def default_b_split(mass: float) -> float:
    """Keep the logarithmic/linear split at 15 effective masses."""
    if mass <= 0.0:
        raise ValueError("mass must be positive")
    return DEFAULT_B_SPLIT_M * mass


def default_b_max(mass: float, observer_radius: float,
                  margin: float = DEFAULT_B_MAX_MARGIN) -> float:
    """Stay just inside the observer's local tangent-ray impact parameter."""
    if not (0.0 < margin < 1.0):
        raise ValueError("b_max margin must be between zero and one")
    return local_tangent_impact(mass, observer_radius) * (1.0 - margin)


def flat_reference_angle(b: float, mass: float,
                         observer_radius: float) -> float:
    """Flat-space angular sweep for the same local ray angle at the observer."""
    lapse = math.sqrt(1.0 - 2.0 * mass / observer_radius)
    sin_alpha = b * lapse / observer_radius
    return 0.5 * math.pi + math.acos(max(0.0, min(1.0, sin_alpha)))


def turning_radius(b: float, mass: float) -> float:
    """Solve b = r/sqrt(1 - 2M/r), choosing the outer root r >= 3M."""
    critical = 3.0 * math.sqrt(3.0) * mass
    if b <= critical:
        raise ValueError("impact parameter must be above the critical value")
    lo, hi = 3.0 * mass, b
    for _ in range(90):
        mid = 0.5 * (lo + hi)
        value = mid / math.sqrt(1.0 - 2.0 * mass / mid)
        if value < b:
            lo = mid
        else:
            hi = mid
    return 0.5 * (lo + hi)


def radial_integral(b: float, r0: float, mass: float, x_start: float,
                    steps: int) -> float:
    """Integrate from x_start to 1 after x=r0/r and x=1-t^2 transforms."""
    k = b / r0
    t_end = math.sqrt(max(0.0, 1.0 - x_start))
    if t_end == 0.0:
        return 0.0
    m = mass / r0
    endpoint = 2.0 / (k * math.sqrt(max(1.0e-30, 2.0 - 6.0 * m)))

    def f(t: float) -> float:
        if t < 1.0e-10:
            return endpoint
        x = 1.0 - t * t
        radicand = 1.0 - (k * k) * x * x * (1.0 - 2.0 * m * x)
        return 2.0 * t / math.sqrt(max(radicand, 1.0e-30))

    n = max(32, steps + (steps % 2))
    h = t_end / n
    total = f(0.0) + f(t_end)
    for i in range(1, n):
        total += (4.0 if i & 1 else 2.0) * f(i * h)
    return (b / r0) * total * h / 3.0


def deflection_angle(b: float, mass: float, observer_radius: float,
                     steps: int) -> float:
    """Finite-observer bending relative to the corresponding flat-space path."""
    r0 = turning_radius(b, mass)
    if r0 >= observer_radius:
        raise ValueError("b_max must keep the turning point inside observer radius")
    x_obs = r0 / observer_radius
    phi_observer_to_turn = radial_integral(b, r0, mass, x_obs, steps)
    phi_turn_to_infinity = radial_integral(b, r0, mass, 0.0, steps)
    flat_angle = flat_reference_angle(b, mass, observer_radius)
    return phi_observer_to_turn + phi_turn_to_infinity - flat_angle


def sample_impact(index: int, count: int, b_critical: float,
                  epsilon: float, b_split: float, b_max: float,
                  low_fraction: float) -> float:
    """Hybrid mapping: logarithmic near capture, linear near observer tangent."""
    u = index / (count - 1)
    if u <= low_fraction:
        t = u / low_fraction
        delta_split = b_split / b_critical - 1.0
        delta = epsilon * math.exp(t * math.log(delta_split / epsilon))
        return b_critical * (1.0 + delta)
    t = (u - low_fraction) / (1.0 - low_fraction)
    return b_split + (b_max - b_split) * t


def lookup_coordinate(impact: float, b_critical: float, epsilon: float,
                      b_split: float, b_max: float,
                      low_fraction: float) -> float:
    """Inverse of sample_impact(), returning normalized LUT coordinate."""
    if impact <= b_split:
        delta = max(impact / b_critical - 1.0, epsilon)
        delta_split = b_split / b_critical - 1.0
        t = math.log(delta / epsilon) / math.log(delta_split / epsilon)
        return max(0.0, min(1.0, t)) * low_fraction
    t = (impact - b_split) / (b_max - b_split)
    return low_fraction + max(0.0, min(1.0, t)) * (1.0 - low_fraction)


def interpolate_table(values: list[float], impact: float, b_critical: float,
                      epsilon: float, b_split: float, b_max: float,
                      low_fraction: float) -> float:
    u = lookup_coordinate(impact, b_critical, epsilon, b_split, b_max,
                          low_fraction)
    texel = u * (len(values) - 1)
    i0 = int(texel)
    i1 = min(i0 + 1, len(values) - 1)
    fraction = texel - i0
    return values[i0] * (1.0 - fraction) + values[i1] * fraction


def encode_table(values: list[float], mass: float, observer_radius: float,
                 b_critical: float, b_max: float, epsilon: float,
                 b_split: float, low_fraction: float) -> bytes:
    """Serialize the versioned LUT header and little-endian float32 payload."""
    header = struct.pack(
        "<8sII7d", MAGIC, VERSION, len(values), mass, observer_radius,
        b_critical, b_max, epsilon, b_split, low_fraction
    )
    payload = struct.pack(f"<{len(values)}f", *values)
    return header + payload


def generate(count: int, mass: float, observer_radius: float, epsilon: float,
             b_split: float, b_max: float, low_fraction: float,
             steps: int) -> tuple[list[float], float, float]:
    b_critical = 3.0 * math.sqrt(3.0) * mass
    b_min = b_critical * (1.0 + epsilon)
    tangent_impact = local_tangent_impact(mass, observer_radius)
    if count < 16:
        raise ValueError("count must be at least 16")
    if not (b_min < b_split < b_max < tangent_impact):
        raise ValueError(
            "require b_critical*(1+epsilon) < b_split < b_max < local tangent impact"
        )
    if not (0.0 < low_fraction < 1.0):
        raise ValueError("low_fraction must be between 0 and 1")
    values = []
    for i in range(count):
        b = sample_impact(i, count, b_critical, epsilon, b_split,
                          b_max, low_fraction)
        values.append(deflection_angle(b, mass, observer_radius, steps))
    return values, b_critical, b_min


def main() -> None:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument(
        "--output",
        type=Path,
        default=Path("scene/lut/schwarzschild_deflection.g1d"),
    )
    parser.add_argument("--count", type=int, default=DEFAULT_COUNT)
    parser.add_argument("--mass", type=float, default=DEFAULT_MASS)
    parser.add_argument("--observer-radius", type=float,
                        default=DEFAULT_OBSERVER_RADIUS)
    parser.add_argument("--epsilon", type=float, default=DEFAULT_EPSILON)
    parser.add_argument("--b-split", type=float, default=None,
                        help="hybrid split impact (default: 15 * mass)")
    parser.add_argument("--b-max", type=float, default=None,
                        help="maximum impact parameter (default: just below local tangent)")
    parser.add_argument("--low-fraction", type=float, default=DEFAULT_LOW_FRACTION)
    parser.add_argument("--steps", type=int, default=DEFAULT_QUADRATURE_STEPS)
    args = parser.parse_args()

    b_split = args.b_split if args.b_split is not None else default_b_split(args.mass)
    b_max = args.b_max if args.b_max is not None else default_b_max(
        args.mass, args.observer_radius
    )
    values, b_critical, b_min = generate(
        args.count, args.mass, args.observer_radius, args.epsilon,
        b_split, b_max, args.low_fraction, args.steps
    )
    args.output.parent.mkdir(parents=True, exist_ok=True)
    # Header: magic[8], version, count, mass, observer radius, b-critical,
    # b-max, epsilon, b-split, low-fraction. Payload is float32 values.
    encoded = encode_table(
        values, args.mass, args.observer_radius, b_critical, b_max,
        args.epsilon, b_split, args.low_fraction
    )
    args.output.write_bytes(encoded)
    print(f"wrote {args.output} ({len(encoded)} bytes)")
    print(
        f"samples={args.count} b_critical={b_critical:.9f} "
        f"b_min={b_min:.9f} b_split={b_split:.9f} "
        f"b_max={b_max:.9f} low_fraction={args.low_fraction:.3f}"
    )
    print(f"deflection range: {values[0]:.6f} .. {values[-1]:.6f} rad")
    print(f"all finite: {all(math.isfinite(v) for v in values)}")


if __name__ == "__main__":
    main()
