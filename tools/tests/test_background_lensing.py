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


if __name__ == "__main__":
    unittest.main()
