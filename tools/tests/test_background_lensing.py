#!/usr/bin/env python3
"""Regression checks for the analytic lensing background direction."""

from __future__ import annotations

import math
from pathlib import Path
import unittest


ROOT = Path(__file__).resolve().parents[2]
HELPER = ROOT / "scene/shaders/singularity/analytic_disk.glsl"
SCENE = ROOT / "scene/shaders/singularity/scene_analytic.frag"


def dot(a: tuple[float, float, float],
        b: tuple[float, float, float]) -> float:
    return sum(x * y for x, y in zip(a, b))


def cross(a: tuple[float, float, float],
          b: tuple[float, float, float]) -> tuple[float, float, float]:
    return (
        a[1] * b[2] - a[2] * b[1],
        a[2] * b[0] - a[0] * b[2],
        a[0] * b[1] - a[1] * b[0],
    )


def normalize(v: tuple[float, float, float]) -> tuple[float, float, float]:
    length = math.sqrt(dot(v, v))
    if length <= 1.0e-12:
        raise ValueError("cannot normalize a zero vector")
    return tuple(value / length for value in v)


def rotate_around_axis(
    value: tuple[float, float, float],
    axis: tuple[float, float, float],
    angle: float,
) -> tuple[float, float, float]:
    n = normalize(axis)
    c = math.cos(angle)
    s = math.sin(angle)
    nxv = cross(n, value)
    ndotv = dot(n, value)
    return tuple(
        value[i] * c + nxv[i] * s + n[i] * ndotv * (1.0 - c)
        for i in range(3)
    )


def select_background_direction(
    ray_status: int,
    incoming: tuple[float, float, float],
    outgoing: tuple[float, float, float],
) -> tuple[float, float, float]:
    return outgoing if ray_status == 1 else incoming


def incoming_leg_length(
    observer: tuple[float, float, float],
    direction: tuple[float, float, float],
) -> float:
    return max(-dot(observer, direction), 0.0)


def schwarzschild_turning_radius(impact: float, critical_impact: float) -> float:
    impact = max(impact, critical_impact)
    angle = math.acos(max(-1.0, min(1.0, -critical_impact / impact))) / 3.0
    return (2.0 * impact / math.sqrt(3.0)) * math.cos(angle)


class BackgroundLensingTests(unittest.TestCase):
    def test_positive_bend_moves_ray_toward_black_hole_axis(self) -> None:
        # Observer is on +Z; the ray approaches the hole with a +X offset.
        # cross(observer, ray) points +Y. A positive Rodrigues rotation around
        # that normal must reduce the ray's off-axis angle, matching the sign
        # of the legacy inward gravitational acceleration.
        alpha = 0.20
        observer = (0.0, 0.0, 24.0)
        incoming = (math.sin(alpha), 0.0, -math.cos(alpha))
        orbital_normal = cross(observer, incoming)
        outgoing = normalize(rotate_around_axis(incoming, orbital_normal, 0.05))

        incoming_angle = math.atan2(incoming[0], -incoming[2])
        outgoing_angle = math.atan2(outgoing[0], -outgoing[2])
        self.assertAlmostEqual(outgoing_angle, alpha - 0.05, places=12)
        self.assertLess(outgoing_angle, incoming_angle)

    def test_only_lensed_rays_use_outgoing_background_direction(self) -> None:
        incoming = (0.2, 0.0, -0.98)
        outgoing = (0.1, 0.0, -0.995)
        self.assertEqual(select_background_direction(1, incoming, outgoing), outgoing)
        self.assertEqual(select_background_direction(0, incoming, outgoing), incoming)

    def test_glsl_helper_has_direct_ray_fallback(self) -> None:
        helper = HELPER.read_text(encoding="utf-8")
        self.assertIn("vec3 gargSelectBackgroundDirection(", helper)
        self.assertIn(
            "return rayStatus == 1 ? outgoingDirection : incomingDirection;",
            helper,
        )

    def test_production_scene_samples_selected_direction(self) -> None:
        scene = SCENE.read_text(encoding="utf-8")
        self.assertIn(
            "gargSelectBackgroundDirection(\n"
            "        rayStatus, rayDirection, outgoingDirection\n"
            "    )",
            scene,
        )
        self.assertIn("gargSceneBackground(backgroundDirection, phase)", scene)
        self.assertNotIn("gargSceneBackground(rayDirection, phase)", scene)
        self.assertIn("gargStarfield(normalize(direction), phase) * 0.82", scene)
        self.assertIn("GARG_BACKGROUND_SEED = 7.3", scene)
        self.assertIn("GARG_CLUSTER_CORE", scene)

    def test_captured_rays_keep_near_side_disk_but_not_background(self) -> None:
        helper = HELPER.read_text(encoding="utf-8")
        scene = SCENE.read_text(encoding="utf-8")
        self.assertIn("float gargIncomingLegLength(", helper)
        self.assertIn(
            "return max(-dot(observerPosition, rayDirection), 0.0);", helper
        )
        self.assertNotIn("if (impact <= bCritical)", scene)

        capture_start = scene.index("if (rayStatus == 2) {")
        capture_end = scene.index("if (rayStatus == 1) {", capture_start)
        capture_branch = scene[capture_start:capture_end]
        self.assertIn("gargIncomingLegLength(observer, rayDirection)", capture_branch)
        self.assertIn("gargIntegrateDiskLeg(", capture_branch)
        self.assertIn("capturedRadiance, capturedTransmittance", capture_branch)
        self.assertIn(
            "outColor = vec4(max(capturedRadiance, vec3(0.0)), 1.0);",
            capture_branch,
        )
        self.assertNotIn("gargSceneBackground", capture_branch)
        self.assertNotIn("photonRing", capture_branch)

    def test_incoming_leg_length_stops_at_closest_approach(self) -> None:
        observer = (0.0, 0.0, 24.0)
        toward = normalize((0.2, 0.0, -0.98))
        outward = normalize((0.2, 0.0, 0.98))
        self.assertGreater(incoming_leg_length(observer, toward), 0.0)
        self.assertAlmostEqual(
            incoming_leg_length(observer, toward), -dot(observer, toward), places=12
        )
        self.assertEqual(incoming_leg_length(observer, outward), 0.0)

    def test_scene_shader_exposes_diagnostic_disk_profile_controls(self) -> None:
        scene = SCENE.read_text(encoding="utf-8")
        self.assertIn("#define GARG_DISK_HEIGHT_BASE 0.10", scene)
        self.assertIn("#define GARG_DISK_HEIGHT_SLOPE 0.035", scene)
        self.assertIn("#define GARG_ENABLE_ARTISTIC_RINGS 1", scene)
        self.assertEqual(scene.count("GARG_DISK_HEIGHT_BASE"), 5)
        self.assertEqual(scene.count("GARG_DISK_HEIGHT_SLOPE"), 5)

    def test_schwarzschild_turning_radius_round_trips_legacy_ring_radius(self) -> None:
        mass = 0.45
        twice_mass = 2.0 * mass
        critical_impact = 3.0 * math.sqrt(3.0) * mass
        self.assertAlmostEqual(
            schwarzschild_turning_radius(critical_impact, critical_impact),
            3.0 * mass,
            places=12,
        )
        legacy_ring_radius = 1.45
        impact = math.sqrt(
            legacy_ring_radius**3 / (legacy_ring_radius - twice_mass)
        )
        self.assertAlmostEqual(
            schwarzschild_turning_radius(impact, critical_impact),
            legacy_ring_radius,
            places=12,
        )

    def test_legacy_ring_profile_uses_turning_radius_not_scaled_impact(self) -> None:
        helper = HELPER.read_text(encoding="utf-8")
        scene = SCENE.read_text(encoding="utf-8")
        self.assertIn("float gargSchwarzschildTurningRadius(", helper)
        self.assertIn(
            "gargSchwarzschildTurningRadius(\n"
            "            verifiedImpact, bCritical\n"
            "        )",
            scene,
        )
        self.assertIn("(closestRadius - 1.45) * 3.4", scene)
        self.assertIn("(closestRadius - 1.28) * 6.0", scene)
        self.assertNotIn("bCritical * 1.28", scene)


if __name__ == "__main__":
    unittest.main()
