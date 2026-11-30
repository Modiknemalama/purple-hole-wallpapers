import math
import random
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


def fract(value):
    return value - math.floor(value)


def composite_front_to_back(segments):
    """Composite (RGB source function, optical depth) segments in ray order."""
    radiance = [0.0, 0.0, 0.0]
    transmittance = 1.0
    for source, optical_depth in segments:
        tau = max(optical_depth, 0.0)
        alpha = 1.0 - math.exp(-tau)
        for channel in range(3):
            radiance[channel] += transmittance * source[channel] * alpha
        transmittance *= math.exp(-tau)
    return tuple(radiance), transmittance

def smoothstep(edge0, edge1, value):
    t = min(1.0, max(0.0, (value - edge0) / (edge1 - edge0)))
    return t * t * (3.0 - 2.0 * t)


def legacy_smooth_radial_envelope(radius):
    rin, rout = 2.9, 10.8
    heat = ((rin / radius) ** 2.2 * 3.2 + 0.15) * math.sqrt(
        max(0.05, 1.0 - 1.0 / radius)
    )
    inner_edge = smoothstep(rin, rin + 0.45, radius)
    outer_edge = 1.0 - smoothstep(rout * 0.62, rout, radius)
    return heat * inner_edge * outer_edge


def radial_envelope_simpson(a, b, steps=8192):
    n = max(2, steps + (steps % 2))
    h = (b - a) / n
    total = legacy_smooth_radial_envelope(a) + legacy_smooth_radial_envelope(b)
    for i in range(1, n):
        value = legacy_smooth_radial_envelope(a + i * h)
        total += (4.0 if i & 1 else 2.0) * value
    return total * h / 3.0


def radial_envelope_gauss2(a, b):
    midpoint = 0.5 * (a + b)
    half = 0.5 * (b - a)
    offset = half / math.sqrt(3.0)
    return half * (
        legacy_smooth_radial_envelope(midpoint - offset)
        + legacy_smooth_radial_envelope(midpoint + offset)
    )

def radial_band_cuts(p, d, start, end, boundaries):
    a = d[0] * d[0] + d[1] * d[1]
    half_b = p[0] * d[0] + p[1] * d[1]
    cuts = [start, end]
    if a >= 1.0e-8:
        closest = -half_b / a
        if start < closest < end:
            cuts.append(closest)
        p2 = p[0] * p[0] + p[1] * p[1]
        for radius in boundaries:
            c = p2 - radius * radius
            discriminant = half_b * half_b - a * c
            if discriminant >= 0.0:
                root = math.sqrt(discriminant)
                for value in ((-half_b - root) / a, (-half_b + root) / a):
                    if start + 1.0e-10 < value < end - 1.0e-10:
                        cuts.append(value)
    return sorted(set(cuts))


def banded_erf_disk_column(p, d, intervals, subdivisions_per_band=4):
    rin, rout = 2.9, 10.8
    boundaries = (
        rin, rin + 0.45, rin + 0.35 * (rout - rin), rout * 0.62, rout
    )
    total = 0.0
    for start, end in intervals:
        cuts = radial_band_cuts(p, d, start, end, boundaries)
        for band_start, band_end in zip(cuts, cuts[1:]):
            ds = (band_end - band_start) / subdivisions_per_band
            for i in range(subdivisions_per_band):
                segment_start = band_start + i * ds
                midpoint = segment_start + 0.5 * ds
                x = p[0] + midpoint * d[0]
                z = p[1] + midpoint * d[1]
                radius = math.hypot(x, z)
                height = 0.10 + 0.035 * radius
                density = legacy_smooth_radial_envelope(radius)
                y0 = p[2] + segment_start * d[2]
                total += gaussian_column(y0, d[2], ds, height, density)
    return total


def reference_disk_column(p, d, intervals, steps=30000):
    rin, rout = 2.9, 10.8
    total = 0.0
    for start, end in intervals:
        n = max(2, steps + (steps % 2))
        ds = (end - start) / n
        def density_at(t):
            x = p[0] + t * d[0]
            z = p[1] + t * d[1]
            y = p[2] + t * d[2]
            radius = math.hypot(x, z)
            height = 0.10 + 0.035 * radius
            return legacy_smooth_radial_envelope(radius) * math.exp(
                -1.4 * y * y / (height * height)
            )
        subtotal = density_at(start) + density_at(end)
        for i in range(1, n):
            subtotal += (4.0 if i & 1 else 2.0) * density_at(start + i * ds)
        total += subtotal * ds / 3.0
    return total

GAUSS2 = ((-1.0 / math.sqrt(3.0), 1.0), (1.0 / math.sqrt(3.0), 1.0))
GAUSS3 = (
    (-math.sqrt(3.0 / 5.0), 5.0 / 9.0),
    (0.0, 8.0 / 9.0),
    (math.sqrt(3.0 / 5.0), 5.0 / 9.0),
)


def integrate_gauss_legendre(function, start, end, nodes):
    midpoint = 0.5 * (start + end)
    half = 0.5 * (end - start)
    return half * sum(
        weight * function(midpoint + half * node)
        for node, weight in nodes
    )


def legacy_disk_heat(radius):
    rin = 2.9
    return ((rin / radius) ** 2.2 * 3.2 + 0.15) * math.sqrt(
        max(0.05, 1.0 - 1.0 / radius)
    )


def shader_hash13(point, seed=7.3):
    q = [fract((component + seed * 0.317) * 0.1031) for component in point]
    dot_value = (
        q[0] * (q[1] + 33.33)
        + q[1] * (q[2] + 33.33)
        + q[2] * (q[0] + 33.33)
    )
    q = [component + dot_value for component in q]
    return fract((q[0] + q[1]) * q[2])


def shader_pnoise(point, period, seed=7.3):
    cell = [math.floor(component) for component in point]
    fraction = [fract(component) for component in point]
    fraction = [value * value * (3.0 - 2.0 * value) for value in fraction]

    def lattice(dx, dy, dz):
        integer_point = [cell[0] + dx, cell[1] + dy, cell[2] + dz]
        integer_point[2] %= period
        return shader_hash13(integer_point, seed)

    n000 = lattice(0, 0, 0)
    n100 = lattice(1, 0, 0)
    n010 = lattice(0, 1, 0)
    n110 = lattice(1, 1, 0)
    n001 = lattice(0, 0, 1)
    n101 = lattice(1, 0, 1)
    n011 = lattice(0, 1, 1)
    n111 = lattice(1, 1, 1)

    def mix(a, b, t):
        return a * (1.0 - t) + b * t

    lower = mix(
        mix(n000, n100, fraction[0]),
        mix(n010, n110, fraction[0]),
        fraction[1],
    )
    upper = mix(
        mix(n001, n101, fraction[0]),
        mix(n011, n111, fraction[0]),
        fraction[1],
    )
    return mix(lower, upper, fraction[2])


def shader_pfbm(point, period, seed=7.3):
    value = 0.0
    amplitude = 0.5
    for _ in range(4):
        value += amplitude * shader_pnoise(point, period, seed)
        point = tuple(component * 2.0 for component in point)
        period *= 2.0
        amplitude *= 0.5
    return value


def procedural_disk_density(x, z, phase, seed=7.3, direction=1.0):
    rin, rout = 2.9, 10.8
    radius = math.hypot(x, z)
    if radius < rin or radius > rout:
        return 0.0
    edge = smoothstep(rin, rin + 0.45, radius) * (
        1.0 - smoothstep(rout * 0.62, rout, radius)
    )
    winding = 3.5 * (rin / radius) ** 1.5 + 0.999
    lower_band = math.floor(winding)
    blend = smoothstep(0.0, 1.0, fract(winding))

    def rotate(px, pz, angle):
        c, s = math.cos(angle), math.sin(angle)
        return (c * px - s * pz, s * px + c * pz)

    a0 = 2.0 * math.pi * phase * lower_band * direction
    a1 = 2.0 * math.pi * phase * (lower_band + 1.0) * direction
    q0 = rotate(x, z, -a0)
    q1 = rotate(x, z, -a1)
    time_z = phase * 4.0
    d0 = shader_pfbm((q0[0] * 1.35, q0[1] * 1.35, time_z), 4.0, seed)
    d1 = shader_pfbm((q1[0] * 1.35, q1[1] * 1.35, time_z), 4.0, seed)
    swirl = d0 * (1.0 - blend) + d1 * blend
    grooves = shader_pnoise((radius * 9.0, 0.37, time_z), 4.0, seed)
    return edge * (0.35 + 1.3 * max(swirl, 0.0) ** 1.6) * (
        0.55 + 0.45 * grooves
    )


def disk_density_at(x, z, radius, procedural_phase=None):
    if procedural_phase is None:
        return legacy_smooth_radial_envelope(radius)
    return legacy_disk_heat(radius) * procedural_disk_density(
        x, z, procedural_phase
    )


def reference_disk_column_profile(
    position, direction, intervals, procedural_phase=None, steps=12000
):
    total = 0.0
    for start, end in intervals:
        count = max(2, steps + (steps % 2))
        step = (end - start) / count

        def sample(t):
            x = position[0] + t * direction[0]
            z = position[1] + t * direction[1]
            y = position[2] + t * direction[2]
            radius = math.hypot(x, z)
            height = 0.10 + 0.035 * radius
            density = disk_density_at(x, z, radius, procedural_phase)
            return density * math.exp(-1.4 * y * y / (height * height))

        subtotal = sample(start) + sample(end)
        for i in range(1, count):
            subtotal += (4.0 if i & 1 else 2.0) * sample(start + i * step)
        total += subtotal * step / 3.0
    return total


def gaussian_coordinate_quadrature_nodes(
    position, direction, intervals, radial_step_max=2.0,
    max_subsegments=4,
):
    """Return ordered (t, effective_weight, x, z, y, radius) quadrature nodes.

    The effective weight already contains the vertical Gaussian profile and
    path-coordinate Jacobian. Multiplying it by the local radial density gives
    the column contribution. The same ordered nodes/weights can be reused for
    extinction and source-function evaluation.

    position/direction components use (x, z, y) order; t is path distance.
    """
    nodes = []
    radial_speed = math.hypot(direction[0], direction[1])

    for interval_start, interval_end in intervals:
        cuts = radial_band_cuts(
            position[:2], direction[:2], interval_start, interval_end,
            (2.9, 3.35, 2.9 + 0.35 * (10.8 - 2.9), 10.8 * 0.62, 10.8),
        )
        for band_start, band_end in zip(cuts, cuts[1:]):
            def position_at(t):
                x = position[0] + t * direction[0]
                z = position[1] + t * direction[1]
                y = position[2] + t * direction[2]
                return x, z, y, math.hypot(x, z)

            # Constant radius: D and H do not vary along this segment, so one
            # exact-erf weighted node is enough for the smooth core source.
            if radial_speed < 1.0e-8:
                midpoint = 0.5 * (band_start + band_end)
                x, z, y, radius = position_at(midpoint)
                height = 0.10 + 0.035 * radius
                weight = gaussian_column(
                    position[2] + band_start * direction[2],
                    direction[2], band_end - band_start, height, 1.0
                )
                if weight > 0.0:
                    nodes.append((midpoint, weight, x, z, y, radius))
                continue

            radius_start = position_at(band_start)[3]
            radius_end = position_at(band_end)[3]
            radial_change = abs(radius_end - radius_start)
            subdivisions = max(
                1, min(max_subsegments, math.ceil(radial_change / radial_step_max))
            )
            segment_length = (band_end - band_start) / subdivisions

            for sub_index in range(subdivisions):
                start = band_start + sub_index * segment_length
                end = start + segment_length
                vertical_direction = direction[2]
                midpoint = 0.5 * (start + end)
                if abs(vertical_direction) > 1.0e-8:
                    nearest_plane = min(
                        max(-position[2] / vertical_direction, start), end
                    )
                else:
                    nearest_plane = midpoint
                reference_height = 0.10 + 0.035 * position_at(nearest_plane)[3]
                local_nodes = []

                if (abs(vertical_direction) * segment_length < 0.5 * reference_height
                        or abs(vertical_direction) <= 1.0e-8):
                    half = 0.5 * segment_length
                    center = 0.5 * (start + end)
                    for gauss_node, gauss_weight in GAUSS3:
                        t = center + half * gauss_node
                        x, z, y, radius = position_at(t)
                        height = 0.10 + 0.035 * radius
                        vertical_weight = math.exp(
                            -1.4 * y * y / (height * height)
                        )
                        weight = half * gauss_weight * vertical_weight
                        local_nodes.append((t, weight, x, z, y, radius))
                else:
                    scale = math.sqrt(1.4) / reference_height
                    y_start = position[2] + start * vertical_direction
                    y_end = position[2] + end * vertical_direction
                    x0, x1 = scale * y_start, scale * y_end
                    x_start = max(-4.0, min(x0, x1))
                    x_end = min(4.0, max(x0, x1))
                    if x_end <= x_start:
                        continue
                    x_cuts = [x_start] + [
                        cut for cut in (-2.0, 0.0, 2.0)
                        if x_start < cut < x_end
                    ] + [x_end]

                    for xa, xb in zip(x_cuts, x_cuts[1:]):
                        half = 0.5 * (xb - xa)
                        center = 0.5 * (xa + xb)
                        for gauss_node, gauss_weight in GAUSS3:
                            x_value = center + half * gauss_node
                            y = reference_height * x_value / math.sqrt(1.4)
                            t = start + (y - y_start) / vertical_direction
                            x, z, _, radius = position_at(t)
                            height = 0.10 + 0.035 * radius
                            correction = math.exp(
                                -1.4 * y * y / (height * height) + x_value * x_value
                            )
                            weight = (
                                half * gauss_weight * reference_height
                                / (math.sqrt(1.4) * abs(vertical_direction))
                                * math.exp(-x_value * x_value) * correction
                            )
                            if weight > 0.0:
                                local_nodes.append((t, weight, x, z, y, radius))

                # The transformed x coordinate increases opposite to path
                # distance when d_y < 0. Sort by t for front-to-back transfer.
                local_nodes.sort(key=lambda item: item[0])
                nodes.extend(local_nodes)

    return nodes


def gaussian_coordinate_disk_column(
    position, direction, intervals, radial_step_max=2.0,
    max_subsegments=4, procedural_phase=None
):
    """Return (column, node_count) using the shared ordered quadrature nodes."""
    nodes = gaussian_coordinate_quadrature_nodes(
        position, direction, intervals, radial_step_max, max_subsegments
    )
    column = 0.0
    for _, weight, x, z, _, radius in nodes:
        density = disk_density_at(x, z, radius, procedural_phase)
        column += density * weight
    return column, len(nodes)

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

    def test_front_to_back_compositing_preserves_order_and_transmittance(self):
        red_front = (((1.0, 0.0, 0.0), 0.8), ((0.0, 0.0, 1.0), 1.4))
        blue_front = tuple(reversed(red_front))
        red_radiance, red_transmittance = composite_front_to_back(red_front)
        blue_radiance, blue_transmittance = composite_front_to_back(blue_front)
        self.assertNotEqual(red_radiance, blue_radiance)
        self.assertAlmostEqual(red_transmittance, blue_transmittance, places=14)
        self.assertAlmostEqual(red_transmittance, math.exp(-2.2), places=14)
        single_radiance, single_transmittance = composite_front_to_back(
            (((0.2, 0.4, 0.8), 0.7),)
        )
        self.assertAlmostEqual(single_radiance[0], 0.2 * (1.0 - math.exp(-0.7)))
        self.assertAlmostEqual(single_transmittance, math.exp(-0.7))

    def test_gaussian_integral_is_positive_for_negative_vertical_direction(self):
        y0, dy, ds, height, density = 0.8, -0.37, 3.4, 0.6, 0.73
        result = gaussian_column(y0, dy, ds, height, density)
        self.assertGreater(result, 0.0)
        self.assertAlmostEqual(
            result, gaussian_column(-y0, -dy, ds, height, density)
        )

    def test_radial_band_gauss2_matches_high_resolution_reference(self):
        rin, rout = 2.9, 10.8
        boundaries = sorted({
            rin,
            rin + 0.45,
            rin + 0.35 * (rout - rin),
            rout * 0.62,
            rout,
        })
        reference = 2.0 * sum(
            radial_envelope_simpson(a, b) for a, b in zip(boundaries, boundaries[1:])
        )
        approximation = 2.0 * sum(
            radial_envelope_gauss2(a, b) for a, b in zip(boundaries, boundaries[1:])
        )
        single_midpoint = 2.0 * (rout - rin) * legacy_smooth_radial_envelope(
            0.5 * (rin + rout)
        )
        self.assertGreater(abs(single_midpoint - reference) / reference, 0.08)
        self.assertLess(abs(approximation - reference) / reference, 1.0e-4)
    def test_banded_erf_column_converges_on_representative_ray_directions(self):
        raw_cases = (
            ((-10.8, 0.0, 0.5), (1.0, 0.0, -0.025)),
            ((-10.8, 0.0, 0.5), (1.0, 0.0, -0.08)),
            ((-6.0, 0.0, 0.8), (0.0, 0.0, -1.0)),
            ((-10.8, 5.0, 0.6), (1.0, 0.0, -0.04)),
        )
        for position, direction in raw_cases:
            length = math.sqrt(sum(component * component for component in direction))
            direction = tuple(component / length for component in direction)
            intervals = annulus_intervals(
                position[:2], direction[:2], 30.0, 2.9, 10.8
            )
            reference = reference_disk_column(position, direction, intervals)
            approximation = banded_erf_disk_column(
                position, direction, intervals, subdivisions_per_band=4
            )
            relative_error = abs(approximation - reference) / max(reference, 1.0e-12)
            self.assertLess(relative_error, 5.0e-3)
    def test_quadrature_nodes_are_sorted_in_front_to_back_ray_order(self):
        cases = (
            ((-10.8, 0.0, 0.5), (1.0, 0.0, 0.2)),
            ((-10.8, 0.0, -0.5), (1.0, 0.0, -0.2)),
        )
        columns = []
        for position, raw_direction in cases:
            length = math.sqrt(sum(value * value for value in raw_direction))
            direction = tuple(value / length for value in raw_direction)
            intervals = annulus_intervals(
                position[:2], direction[:2], 30.0, 2.9, 10.8
            )
            nodes = gaussian_coordinate_quadrature_nodes(
                position, direction, intervals
            )
            distances = [node[0] for node in nodes]
            self.assertTrue(all(
                distances[i] <= distances[i + 1]
                for i in range(len(distances) - 1)
            ))
            self.assertTrue(all(node[1] > 0.0 for node in nodes))
            columns.append(sum(
                disk_density_at(node[2], node[3], node[5]) * node[1]
                for node in nodes
            ))
        self.assertAlmostEqual(columns[0], columns[1], delta=1.0e-8)

    def test_gaussian_coordinate_quadrature_matches_smooth_profile_reference(self):
        raw_cases = (
            ((-10.8, 0.0, 0.5), (1.0, 0.0, -0.025)),
            ((-10.8, 0.0, 0.5), (1.0, 0.0, -0.08)),
            ((-6.0, 0.0, 0.8), (0.0, 0.0, -1.0)),
            ((-10.8, 5.0, 0.6), (1.0, 0.0, -0.04)),
            ((-10.8, 0.0, 0.5), (1.0, 0.0, -0.2)),
            ((-10.8, 0.0, 0.5), (1.0, 0.0, -0.5)),
            ((-10.8, 0.0, 0.5), (0.2, 0.0, -1.0)),
        )
        for position, direction in raw_cases:
            length = math.sqrt(sum(component * component for component in direction))
            direction = tuple(component / length for component in direction)
            intervals = annulus_intervals(
                position[:2], direction[:2], 30.0, 2.9, 10.8
            )
            reference = reference_disk_column_profile(
                position, direction, intervals, steps=8000
            )
            approximation, sample_count = gaussian_coordinate_disk_column(
                position, direction, intervals
            )
            relative_error = abs(approximation - reference) / max(reference, 1.0e-12)
            self.assertLess(relative_error, 5.0e-3)
            self.assertLessEqual(sample_count, 48)

    def test_vertical_gaussian_coordinate_path_uses_exact_erf(self):
        position = (4.0, 0.0, -0.75)
        direction = (0.0, 0.0, 1.0)
        intervals = [(0.0, 1.5)]
        approximate, samples = gaussian_coordinate_disk_column(
            position, direction, intervals
        )
        radius = 4.0
        expected = gaussian_column(
            position[2], direction[2], 1.5, 0.10 + 0.035 * radius,
            legacy_smooth_radial_envelope(radius)
        )
        self.assertAlmostEqual(approximate, expected, places=12)
        self.assertEqual(samples, 1)

    def test_gaussian_coordinate_quadrature_covers_camera_like_rays(self):
        rng = random.Random(44)
        checked = 0
        for _ in range(24):
            impact = rng.uniform(0.0, 10.6)
            vertical = rng.uniform(-0.25, 0.25)
            # Correlate camera height with pitch so the ray reaches the disk
            # plane near its closest approach instead of mostly missing it.
            plane_offset = rng.uniform(-0.4, 0.4)
            height = -24.0 * vertical + plane_offset
            tangential = rng.uniform(-0.18, 0.18)
            direction = (1.0, tangential, vertical)
            length = math.sqrt(sum(component * component for component in direction))
            direction = tuple(component / length for component in direction)
            position = (-24.0, impact, height)
            intervals = annulus_intervals(
                position[:2], direction[:2], 55.0, 2.9, 10.8
            )
            if not intervals:
                continue
            reference = reference_disk_column_profile(
                position, direction, intervals, steps=3000
            )
            if reference < 1.0e-4:
                continue
            approximation, sample_count = gaussian_coordinate_disk_column(
                position, direction, intervals
            )
            relative_error = abs(approximation - reference) / reference
            self.assertLess(relative_error, 3.0e-3)
            self.assertLessEqual(sample_count, 48)
            checked += 1
        self.assertGreaterEqual(checked, 12)

    def test_high_frequency_procedural_density_is_not_resolved_by_core_quadrature(self):
        position = (-10.8, 0.0, 0.5)
        raw_direction = (1.0, 0.0, -0.2)
        length = math.sqrt(sum(component * component for component in raw_direction))
        direction = tuple(component / length for component in raw_direction)
        intervals = annulus_intervals(
            position[:2], direction[:2], 30.0, 2.9, 10.8
        )
        reference = reference_disk_column_profile(
            position, direction, intervals, procedural_phase=0.23, steps=5000
        )
        approximation, _ = gaussian_coordinate_disk_column(
            position, direction, intervals, procedural_phase=0.23
        )
        relative_error = abs(approximation - reference) / max(reference, 1.0e-12)
        # This is intentional: it prevents treating the smooth-core quadrature
        # as validated for the animated pnoise/pfbm detail field.
        self.assertGreater(relative_error, 0.015)

if __name__ == "__main__":
    unittest.main()
