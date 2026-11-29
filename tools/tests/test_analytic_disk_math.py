import math
import unittest


def cylinder_interval(p, d, radius, t_max):
    a = d[0] * d[0] + d[1] * d[1]
    if a < 1.0e-8:
        r2 = p[0] * p[0] + p[1] * p[1]
        return (0.0, t_max) if r2 <= radius * radius and t_max > 0 else None
    half_b = p[0] * d[0] + p[1] * d[1]
    c = p[0] * p[0] + p[1] * p[1] - radius * radius
    discriminant = half_b * half_b - a * c
    if discriminant < 0:
        return None
    root = math.sqrt(max(discriminant, 0.0))
    t0 = max((-half_b - root) / a, 0.0)
    t1 = min((-half_b + root) / a, t_max)
    return (t0, t1) if t1 > t0 else None


def annulus_intervals(p, d, t_max, inner, outer):
    outer_interval = cylinder_interval(p, d, outer, t_max)
    if outer_interval is None:
        return []
    inner_interval = cylinder_interval(p, d, inner, t_max)
    if (inner_interval is None or inner_interval[1] <= outer_interval[0]
            or inner_interval[0] >= outer_interval[1]):
        return [outer_interval]
    result = []
    left_end = min(outer_interval[1], inner_interval[0])
    if left_end > outer_interval[0]:
        result.append((outer_interval[0], left_end))
    right_start = max(outer_interval[0], inner_interval[1])
    if outer_interval[1] > right_start:
        result.append((right_start, outer_interval[1]))
    return result


def gaussian_column(y0, direction_y, ds, height, density):
    h = max(height, 1.0e-5)
    if ds <= 0 or density <= 0:
        return 0.0
    y1 = y0 + direction_y * ds
    y_mid = 0.5 * (y0 + y1)
    if abs(direction_y) * ds < h * 1.0e-3:
        return density * math.exp(-1.4 * y_mid * y_mid / (h * h)) * ds
    sigma = h / math.sqrt(2.8)
    integral = (sigma * math.sqrt(math.pi / 2.0)
                * abs(math.erf(y1 / (math.sqrt(2.0) * sigma))
                      - math.erf(y0 / (math.sqrt(2.0) * sigma)))
                / abs(direction_y))
    return density * max(integral, 0.0)


class AnalyticDiskMathTests(unittest.TestCase):
    def test_annulus_crossing_produces_two_intervals(self):
        intervals = annulus_intervals((-6.0, 0.0), (1.0, 0.0), 12.0, 2.0, 5.0)
        self.assertEqual(len(intervals), 2)
        self.assertAlmostEqual(intervals[0][0], 1.0)
        self.assertAlmostEqual(intervals[0][1], 4.0)
        self.assertAlmostEqual(intervals[1][0], 8.0)
        self.assertAlmostEqual(intervals[1][1], 11.0)

    def test_vertical_ray_crossing_annulus_has_one_interval(self):
        intervals = annulus_intervals((0.0, 0.0), (0.0, 1.0), 8.0, 2.0, 5.0)
        self.assertEqual(intervals, [(2.0, 5.0)])

    def test_parallel_ray_inside_annulus_uses_finite_segment(self):
        self.assertEqual(annulus_intervals((3.0, 0.0), (0.0, 0.0), 7.0, 2.0, 5.0),
                         [(0.0, 7.0)])
        self.assertEqual(annulus_intervals((1.0, 0.0), (0.0, 0.0), 7.0, 2.0, 5.0),
                         [])

    def test_gaussian_integral_matches_numeric_quadrature(self):
        y0, dy, ds, height, density = -0.8, 0.37, 3.4, 0.6, 0.73
        analytic = gaussian_column(y0, dy, ds, height, density)
        n = 200000
        step = ds / n
        numeric = 0.0
        for i in range(n + 1):
            t = i * step
            y = y0 + dy * t
            weight = 1 if i in (0, n) else (4 if i % 2 else 2)
            numeric += weight * density * math.exp(-1.4 * y * y / (height * height))
        numeric *= step / 3.0
        self.assertAlmostEqual(analytic, numeric, delta=1.0e-8)

    def test_horizontal_limit_is_stable(self):
        y, ds, height, density = 0.4, 3.0, 0.8, 0.5
        expected = density * math.exp(-1.4 * y * y / (height * height)) * ds
        self.assertAlmostEqual(gaussian_column(y, 0.0, ds, height, density), expected)

    def test_opacity_and_transmittance_are_complements(self):
        for tau in (1.0e-6, 0.01, 0.5, 5.0, 30.0):
            opacity = 1.0 - math.exp(-tau)
            transmittance = math.exp(-tau)
            self.assertAlmostEqual(opacity + transmittance, 1.0)

    def test_gaussian_integral_is_positive_for_negative_vertical_direction(self):
        y0, dy, ds, height, density = 0.8, -0.37, 3.4, 0.6, 0.73
        result = gaussian_column(y0, dy, ds, height, density)
        self.assertGreater(result, 0.0)
        self.assertAlmostEqual(
            result, gaussian_column(-y0, -dy, ds, height, density)
        )


if __name__ == "__main__":
    unittest.main()
