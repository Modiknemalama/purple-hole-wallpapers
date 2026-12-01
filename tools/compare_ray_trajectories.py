#!/usr/bin/env python3
"""Compare the original variable-step scene rays with the analytic broken ray.

This is a CPU-only trajectory diagnostic. It mirrors the committed legacy shader
and the current analytic Scene's two straight legs; it does not render pixels.
The deflection angle is evaluated from the same generator function used to
build GARG1DLT, while LUT interpolation is covered by the separate LUT tests.
"""
from __future__ import annotations

import argparse
import csv
import json
import math
from pathlib import Path
from typing import Any

try:
    from tools import generate_deflection_lut
except ModuleNotFoundError:
    import generate_deflection_lut  # type: ignore[no-redef]


REPO_ROOT = Path(__file__).resolve().parents[1]
LEGACY_MATERIAL = REPO_ROOT / "scene/materials/singularity/raymarch.json"
LEGACY_SHADER = REPO_ROOT / "scene/shaders/singularity/raymarch.frag"

# Fixed samples in the committed scene camera's normalized UV space. The first
# two graze the annulus twice and expose the outgoing-leg mismatch.
DEFAULT_RAYS = (
    ("double-crossing-lower", 0.620, 0.440),
    ("double-crossing-nearby", 0.625, 0.425),
    ("missing-annulus-crossing", 0.610, 0.550),
    ("lower-single-crossing", 0.600, 0.600),
    ("weak-field-control", 0.500, 0.400),
    ("near-critical", 0.630, 0.500),
)

DISK_INNER_RADIUS = 2.9
DEFLECTION_QUADRATURE_STEPS = 1024
CALIBRATED_LENS_STRENGTH = 0.9
CAPTURE_RADIUS = 1.0
ESCAPE_RADIUS_SQUARED = 1400.0


Vector3 = tuple[float, float, float]


def _parse_vector(value: str) -> tuple[float, ...]:
    return tuple(float(component) for component in value.split())


def _add(a: Vector3, b: Vector3) -> Vector3:
    return (a[0] + b[0], a[1] + b[1], a[2] + b[2])


def _subtract(a: Vector3, b: Vector3) -> Vector3:
    return (a[0] - b[0], a[1] - b[1], a[2] - b[2])


def _scale(value: Vector3, factor: float) -> Vector3:
    return (value[0] * factor, value[1] * factor, value[2] * factor)


def _dot(a: Vector3, b: Vector3) -> float:
    return a[0] * b[0] + a[1] * b[1] + a[2] * b[2]


def _cross(a: Vector3, b: Vector3) -> Vector3:
    return (
        a[1] * b[2] - a[2] * b[1],
        a[2] * b[0] - a[0] * b[2],
        a[0] * b[1] - a[1] * b[0],
    )


def _length(value: Vector3) -> float:
    return math.sqrt(_dot(value, value))


def _normalize(value: Vector3) -> Vector3:
    magnitude = _length(value)
    if magnitude <= 1.0e-15:
        raise ValueError("cannot normalize a zero-length vector")
    return _scale(value, 1.0 / magnitude)


def _smoothstep(edge0: float, edge1: float, value: float) -> float:
    t = min(1.0, max(0.0, (value - edge0) / (edge1 - edge0)))
    return t * t * (3.0 - 2.0 * t)


def _rotate_around_axis(value: Vector3, axis: Vector3, angle: float) -> Vector3:
    n = _normalize(axis)
    cosine = math.cos(angle)
    sine = math.sin(angle)
    return _add(
        _add(_scale(value, cosine), _scale(_cross(n, value), sine)),
        _scale(n, _dot(n, value) * (1.0 - cosine)),
    )


def load_legacy_profile() -> dict[str, Any]:
    """Read the exact camera/material constants used by the legacy test scene."""
    material = json.loads(LEGACY_MATERIAL.read_text(encoding="utf-8"))
    values = material["passes"][0]["constantshadervalues"]
    camera = _parse_vector(values["uCamPos"])
    resolution = _parse_vector(values["uRes"])
    offset = _parse_vector(values["uOffset"])
    if len(camera) != 3 or len(resolution) != 2 or len(offset) != 2:
        raise ValueError("unexpected legacy camera/material vector shape")
    lens_strength = float(values["uLens"])
    return {
        "observer": (camera[0], camera[1], camera[2]),
        "resolution": (resolution[0], resolution[1]),
        "offset": (offset[0], offset[1]),
        "roll": float(values["uRoll"]),
        "lens_strength": lens_strength,
        "mass": 0.5 * lens_strength,
        "max_steps": int(float(values["uSteps"])),
        "disk_outer_radius": float(values["uDiskOut"]),
        "disk_thickness": float(values["uThick"]),
        "focal_scale": 1.6,
    }


def camera_ray(u: float, v: float, profile: dict[str, Any] | None = None) -> Vector3:
    """Build the same camera ray as raymarch.frag and scene_analytic.frag."""
    settings = profile or load_legacy_profile()
    observer = settings["observer"]
    forward = _scale(_normalize(observer), -1.0)
    right = _normalize(_cross(forward, (0.0, 1.0, 0.0)))
    up = _cross(right, forward)

    width, height = settings["resolution"]
    aspect = width / height
    screen_x = (u - 0.5) * 2.0 * aspect
    screen_y = (v - 0.5) * 2.0
    cosine = math.cos(settings["roll"])
    sine = math.sin(settings["roll"])
    rotated_x = cosine * screen_x - sine * screen_y
    rotated_y = sine * screen_x + cosine * screen_y
    camera_x = rotated_x + settings["offset"][0]
    camera_y = rotated_y + settings["offset"][1]

    direction = _add(
        _add(_scale(forward, settings["focal_scale"]),
             _scale(right, camera_x)),
        _scale(up, camera_y),
    )
    return _normalize(direction)


def trace_legacy(
    observer: Vector3,
    direction: Vector3,
    profile: dict[str, Any] | None = None,
) -> dict[str, Any]:
    """Reproduce raymarch.frag's variable-dt ODE loop and plane-crossing test.

    Important ordering is preserved:
      1. update minR and test capture/escape at the current point;
      2. compute acceleration from the current point;
      3. update velocity, then position (semi-implicit Euler);
      4. test the disk-plane sign change between prev and the new point.

    The configured uSteps limit is retained. A path that reaches the final
    iteration is reported as step_limit even when its final point has crossed
    the escape-radius threshold: the shader never checks that new point again.
    """
    settings = profile or load_legacy_profile()
    position = observer
    velocity = direction
    angular_momentum = _cross(position, velocity)
    h_squared = _dot(angular_momentum, angular_momentum) * settings["lens_strength"]

    min_radius = math.inf
    travelled = 0.0
    plane_crossings: list[dict[str, Any]] = []
    points = [position]
    termination = "step_limit"

    for _ in range(settings["max_steps"]):
        radius_squared = _dot(position, position)
        radius = math.sqrt(radius_squared)
        min_radius = min(min_radius, radius)

        if radius < CAPTURE_RADIUS:
            termination = "captured"
            break
        if radius_squared > ESCAPE_RADIUS_SQUARED and _dot(position, velocity) > 0.0:
            termination = "escaped"
            break

        radial_disk = math.hypot(position[0], position[2])
        dt = min(0.9, max(0.025, radius * 0.13)) * (
            0.25 + 0.75 * _smoothstep(1.0, 3.5, radius)
        )
        thickness = (0.10 + radial_disk * 0.035) * settings["disk_thickness"]
        if (settings["disk_thickness"] > 0.01
                and radial_disk > DISK_INNER_RADIUS
                and radial_disk < settings["disk_outer_radius"]
                and abs(position[1]) < thickness * 2.6 + 0.15):
            dt *= 0.55

        previous = position
        acceleration = _scale(
            position, -1.5 * h_squared / (radius_squared * radius_squared * radius)
        )
        velocity = _add(velocity, _scale(acceleration, dt))
        position = _add(position, _scale(velocity, dt))

        segment = _subtract(position, previous)
        segment_length = _length(segment)
        if previous[1] * position[1] < 0.0:
            fraction = previous[1] / (previous[1] - position[1])
            hit = _add(previous, _scale(segment, fraction))
            plane_crossings.append({
                "distance": travelled + fraction * segment_length,
                "radius": math.hypot(hit[0], hit[2]),
                "position": hit,
            })

        travelled += segment_length
        points.append(position)

    return {
        "termination": termination,
        "steps": len(points) - 1,
        "min_radius": min_radius,
        "final_radius": _length(position),
        "final_position": position,
        "final_velocity": velocity,
        "plane_crossings": plane_crossings,
        "points": points,
    }


def _plane_crossing_for_segment(
    origin: Vector3,
    direction: Vector3,
    segment_length: float,
    distance_before_segment: float,
) -> dict[str, Any] | None:
    if segment_length <= 0.0 or abs(direction[1]) <= 1.0e-12:
        return None
    end_y = origin[1] + direction[1] * segment_length
    if origin[1] * end_y >= 0.0:
        return None

    local_distance = -origin[1] / direction[1]
    if not (0.0 < local_distance < segment_length):
        return None
    hit = _add(origin, _scale(direction, local_distance))
    return {
        "distance": distance_before_segment + local_distance,
        "radius": math.hypot(hit[0], hit[2]),
        "position": hit,
    }


def trace_broken_ray(
    observer: Vector3,
    direction: Vector3,
    profile: dict[str, Any] | None = None,
) -> dict[str, Any]:
    """Reproduce gargBuildBrokenRay's current two straight path segments."""
    settings = profile or load_legacy_profile()
    observer_radius = _length(observer)
    mass = settings["mass"]
    lapse = math.sqrt(max(1.0e-5, 1.0 - 2.0 * mass / observer_radius))
    impact = observer_radius * _length(_cross(
        _scale(observer, 1.0 / observer_radius), direction
    )) / lapse
    critical = 3.0 * math.sqrt(3.0) * mass

    incoming_length = max(-_dot(observer, direction), 0.0)
    turn_point = _add(observer, _scale(direction, incoming_length))
    incoming_crossing = _plane_crossing_for_segment(
        observer, direction, incoming_length, 0.0
    )

    if _dot(direction, _scale(observer, -1.0 / observer_radius)) <= 0.0:
        return {
            "status": "direct", "impact": impact, "deflection": 0.0,
            "turn_point": turn_point, "outgoing_direction": direction,
            "plane_crossings": [],
        }

    if impact <= critical:
        return {
            "status": "captured", "impact": impact, "deflection": None,
            "turn_point": turn_point, "outgoing_direction": None,
            "plane_crossings": (
                [incoming_crossing] if incoming_crossing is not None else []
            ),
        }

    # This is the same finite-observer Schwarzschild deflection function used
    # to generate the GARG1DLT payload. We evaluate it directly here to isolate
    # path geometry from texture sampling/interpolation error.
    deflection = generate_deflection_lut.deflection_angle(
        impact, mass, observer_radius, DEFLECTION_QUADRATURE_STEPS
    )
    angular_momentum = _cross(observer, direction)
    outgoing_direction = _normalize(_rotate_around_axis(
        direction, angular_momentum, deflection
    ))

    outgoing_length = max(observer_radius * 2.0,
                          settings["disk_outer_radius"] * 4.0)
    outgoing_crossing = _plane_crossing_for_segment(
        turn_point, outgoing_direction, outgoing_length, incoming_length
    )
    crossings = [
        crossing for crossing in (incoming_crossing, outgoing_crossing)
        if crossing is not None
    ]
    crossings.sort(key=lambda crossing: crossing["distance"])

    return {
        "status": "escape",
        "impact": impact,
        "deflection": deflection,
        "turn_point": turn_point,
        "turn_radius": _length(turn_point),
        "outgoing_direction": outgoing_direction,
        "plane_crossings": crossings,
    }


def disk_crossings(trace: dict[str, Any], outer_radius: float) -> list[dict[str, Any]]:
    return [
        crossing for crossing in trace["plane_crossings"]
        if DISK_INNER_RADIUS <= crossing["radius"] <= outer_radius
    ]


def compare_ray(u: float, v: float,
                profile: dict[str, Any] | None = None) -> dict[str, Any]:
    settings = profile or load_legacy_profile()
    direction = camera_ray(u, v, settings)
    legacy = trace_legacy(settings["observer"], direction, settings)
    broken = trace_broken_ray(settings["observer"], direction, settings)
    old_disk = disk_crossings(legacy, settings["disk_outer_radius"])
    new_disk = disk_crossings(broken, settings["disk_outer_radius"])

    legacy_angle = None
    angle_error = None
    if legacy["termination"] == "escaped" and broken["status"] == "escape":
        axis = _normalize(_cross(settings["observer"], direction))
        old_direction = _normalize(legacy["final_velocity"])
        legacy_angle = math.atan2(
            _dot(axis, _cross(direction, old_direction)),
            _dot(direction, old_direction),
        )
        angle_error = abs(legacy_angle - broken["deflection"])

    return {
        "uv": (u, v),
        "impact": broken["impact"],
        "legacy": legacy,
        "broken": broken,
        "legacy_disk_crossings": old_disk,
        "broken_disk_crossings": new_disk,
        "legacy_bend_angle": legacy_angle,
        "bend_angle_error": angle_error,
    }


def _format_crossings(crossings: list[dict[str, Any]]) -> str:
    if not crossings:
        return "-"
    return "/".join(f'{item["radius"]:.3f}' for item in crossings)


def build_report_rows(profile: dict[str, Any] | None = None) -> list[dict[str, Any]]:
    settings = profile or load_legacy_profile()
    rows = []
    for label, u, v in DEFAULT_RAYS:
        result = compare_ray(u, v, settings)
        legacy = result["legacy"]
        broken = result["broken"]
        old_crossings = result["legacy_disk_crossings"]
        new_crossings = result["broken_disk_crossings"]
        far_error = None
        if len(old_crossings) >= 2 and len(new_crossings) >= 2:
            far_error = abs(old_crossings[1]["radius"] - new_crossings[1]["radius"])
        rows.append({
            "label": label,
            "u": u,
            "v": v,
            "impact": result["impact"],
            "legacy_termination": legacy["termination"],
            "legacy_steps": legacy["steps"],
            "legacy_min_radius": legacy["min_radius"],
            "schwarzschild_turn_radius": (
                generate_deflection_lut.turning_radius(
                    result["impact"], settings["mass"]
                ) if broken["status"] == "escape" else None
            ),
            "broken_turn_radius": broken.get("turn_radius"),
            "legacy_crossings": _format_crossings(old_crossings),
            "broken_crossings": _format_crossings(new_crossings),
            "far_crossing_error": far_error,
            "legacy_bend_angle": result["legacy_bend_angle"],
            "broken_deflection": broken["deflection"],
            "bend_angle_error": result["bend_angle_error"],
        })
    return rows


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--csv", type=Path, default=None,
                        help="optional CSV output path")
    args = parser.parse_args()

    profile = load_legacy_profile()
    observer_radius = _length(profile["observer"])
    print("GARGANTUA-Delta9 legacy ODE vs analytic broken-ray CPU comparison")
    print(
        f"camera R={observer_radius:.6f}, uLens={profile['lens_strength']:.3f}, "
        f"uSteps={profile['max_steps']}, uThick={profile['disk_thickness']:.3f}"
    )
    print("Crossing radii are XZ radii where the ray intersects the disk midplane y=0.")
    print()
    header = (
        "ray", "impact", "legacy", "steps", "legacy minR", "GR turnR",
        "broken bendR", "legacy disk r", "broken disk r", "far Δr", "bend Δθ"
    )
    print("{:<27} {:>8} {:>12} {:>5} {:>11} {:>9} {:>12} {:>19} {:>19} {:>8} {:>9}".format(*header))
    for row in build_report_rows(profile):
        far_error = "-" if row["far_crossing_error"] is None else f'{row["far_crossing_error"]:.3f}'
        bend_error = "-" if row["bend_angle_error"] is None else f'{row["bend_angle_error"]:.4f}'
        gr_turn = (
            "-" if row["schwarzschild_turn_radius"] is None
            else f'{row["schwarzschild_turn_radius"]:.3f}'
        )
        turn_radius = "-" if row["broken_turn_radius"] is None else f'{row["broken_turn_radius"]:.3f}'
        print(
            f'{row["label"]:<27} {row["impact"]:>8.3f} '
            f'{row["legacy_termination"]:>12} {row["legacy_steps"]:>5d} '
            f'{row["legacy_min_radius"]:>11.3f} {gr_turn:>9} {turn_radius:>12} '
            f'{row["legacy_crossings"]:>19} {row["broken_crossings"]:>19} '
            f'{far_error:>8} {bend_error:>9}'
        )

    if args.csv is not None:
        args.csv.parent.mkdir(parents=True, exist_ok=True)
        rows = build_report_rows(profile)
        with args.csv.open("w", newline="", encoding="utf-8") as output:
            writer = csv.DictWriter(output, fieldnames=list(rows[0]))
            writer.writeheader()
            writer.writerows(rows)
        print(f"\nWrote {args.csv}")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
