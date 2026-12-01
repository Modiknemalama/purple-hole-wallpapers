// Bounded Gaussian-coordinate quadrature for the smooth radial disk core.
// Coordinates are world XYZ; the disk lies in XZ. Nodes are accumulated in
// increasing path distance so radiance and transmittance share one ordering.

const float GARG_GAUSS3_NODES[3] = float[3](
    -0.7745966692414834, 0.0, 0.7745966692414834
);
const float GARG_GAUSS3_WEIGHTS[3] = float[3](
    0.5555555555555556, 0.8888888888888889, 0.5555555555555556
);

float gargDiskHeight(float radius, float heightBase, float heightSlope)
{
    return max(heightBase + heightSlope * radius, 1.0e-5);
}

vec3 gargDiskTint(float radius, float toward, float innerRadius,
                  float outerRadius, float colorMix)
{
    float t = clamp((radius - innerRadius) /
                    max(outerRadius - innerRadius, 1.0e-5), 0.0, 1.0);
    vec3 hot = mix(vec3(0.45, 0.75, 1.45), vec3(0.25, 1.15, 1.50), colorMix);
    vec3 mid = mix(vec3(0.60, 0.20, 1.25), vec3(0.15, 0.70, 1.15), colorMix * 0.7);
    vec3 outer = mix(vec3(0.26, 0.08, 0.55), vec3(0.06, 0.28, 0.55), colorMix * 0.6);
    vec3 base = mix(hot, mid, smoothstep(0.0, 0.35, t));
    base = mix(base, outer, smoothstep(0.35, 1.0, t));
    return base + vec3(-0.16, 0.04, 0.20) * toward;
}

void gargAddRadialCut(inout float cuts[13], inout int count,
                      float value, float start, float end)
{
    if (value > start + 1.0e-7 && value < end - 1.0e-7 && count < 13)
        cuts[count++] = value;
}

// Maximum cuts: interval endpoints, horizontal closest approach, and two
// crossings for each of five radial profile boundaries.
int gargBuildRadialBandCuts(vec3 origin, vec3 direction,
                            float start, float end, float innerRadius,
                            float outerRadius, out float cuts[13])
{
    cuts[0] = start;
    cuts[1] = end;
    int count = 2;
    vec2 p = origin.xz;
    vec2 d = direction.xz;
    float a = dot(d, d);
    float halfB = dot(p, d);
    if (a >= 1.0e-8)
    {
        gargAddRadialCut(cuts, count, -halfB / a, start, end);
        float boundaries[5] = float[5](
            innerRadius, innerRadius + 0.45,
            innerRadius + 0.35 * (outerRadius - innerRadius),
            outerRadius * 0.62, outerRadius
        );
        float p2 = dot(p, p);
        for (int i = 0; i < 5; ++i)
        {
            float c = p2 - boundaries[i] * boundaries[i];
            float discriminant = halfB * halfB - a * c;
            if (discriminant >= 0.0)
            {
                float root = sqrt(max(discriminant, 0.0));
                gargAddRadialCut(cuts, count, (-halfB - root) / a, start, end);
                gargAddRadialCut(cuts, count, (-halfB + root) / a, start, end);
            }
        }
    }

    // Fixed-size insertion sort.
    for (int i = 1; i < 13; ++i)
    {
        if (i >= count) break;
        float key = cuts[i];
        int j = i - 1;
        for (int step = 0; step < 13; ++step)
        {
            if (j < 0 || cuts[j] <= key) break;
            cuts[j + 1] = cuts[j];
            --j;
        }
        cuts[j + 1] = key;
    }

    // Remove coincident cuts from a boundary/closest-point intersection.
    int uniqueCount = 1;
    for (int i = 1; i < 13; ++i)
    {
        if (i >= count) break;
        if (abs(cuts[i] - cuts[uniqueCount - 1]) > 1.0e-6)
            cuts[uniqueCount++] = cuts[i];
    }
    return uniqueCount;
}

void gargAccumulateDiskNode(
    inout vec3 radiance, inout float transmittance,
    sampler1D diskMaterialLut, vec3 position, vec3 pathDirection,
    float radius, float gaussianWeight, float innerRadius,
    float outerRadius, float colorMix, float diskDirection)
{
    if (gaussianWeight <= 0.0) return;
    vec4 material = gargSampleDiskMaterialLut(
        diskMaterialLut, radius, innerRadius, outerRadius
    );
    if (material.r <= 0.0) return;

    vec3 tangent = vec3(-position.z, 0.0, position.x);
    float tangentLength = length(tangent);
    float toward = 0.0;
    if (tangentLength > 1.0e-6)
        toward = dot(tangent / tangentLength * diskDirection,
                     -normalize(pathDirection));

    vec3 source;
    vec3 tintZero = gargDiskTint(radius, 0.0, innerRadius, outerRadius, colorMix);
    vec3 tintToward = gargDiskTint(radius, toward, innerRadius, outerRadius, colorMix);
    if (!gargApplyDirectionalDiskSource(
            material.gba, tintZero, tintToward, toward, source))
        source = material.gba;

    // The LUT K channel already includes the radial mean-density calibration.
    float deltaTau = max(material.r, 0.0) * gaussianWeight;
    radiance = gargAccumulateDiskSegment(
        radiance, transmittance, source, deltaTau
    );
}

// Integrate one straight broken-ray leg through zero, one or two annulus
// intervals. Keep the same inout transmittance across both legs and intervals.
vec3 gargIntegrateDiskLeg(
    vec3 radiance, inout float transmittance,
    vec3 origin, vec3 direction, float tMax,
    sampler1D diskMaterialLut, float innerRadius, float outerRadius,
    float heightBase, float heightSlope, float colorMix, float diskDirection)
{
    vec2 interval0;
    vec2 interval1;
    int intervalCount = gargAnnulusIntervals(
        origin.xz, direction.xz, tMax, innerRadius, outerRadius,
        interval0, interval1
    );

    float radialSpeed = length(direction.xz);
    for (int intervalIndex = 0; intervalIndex < 2; ++intervalIndex)
    {
        if (intervalIndex >= intervalCount) break;
        vec2 interval = intervalIndex == 0 ? interval0 : interval1;
        float cuts[13];
        int cutCount = gargBuildRadialBandCuts(
            origin, direction, interval.x, interval.y,
            innerRadius, outerRadius, cuts
        );

        for (int bandIndex = 0; bandIndex < 12; ++bandIndex)
        {
            if (bandIndex + 1 >= cutCount) break;
            float bandStart = cuts[bandIndex];
            float bandEnd = cuts[bandIndex + 1];
            if (bandEnd <= bandStart) continue;

            // Vertical path: radial coefficients are constant, so use the
            // exact erf column integral and one source/material sample.
            if (radialSpeed < 1.0e-8)
            {
                float midpoint = 0.5 * (bandStart + bandEnd);
                vec3 position = origin + direction * midpoint;
                float radius = length(position.xz);
                float height = gargDiskHeight(radius, heightBase, heightSlope);
                float yStart = origin.y + bandStart * direction.y;
                float weight = gargGaussianColumnDensity(
                    yStart, direction.y, bandEnd - bandStart, height, 1.0
                );
                gargAccumulateDiskNode(
                    radiance, transmittance, diskMaterialLut, position,
                    direction, radius, weight, innerRadius, outerRadius,
                    colorMix, diskDirection
                );
                continue;
            }

            vec3 atStart = origin + direction * bandStart;
            vec3 atEnd = origin + direction * bandEnd;
            float radialChange = abs(length(atEnd.xz) - length(atStart.xz));
            int subdivisions = clamp(int(ceil(radialChange / 2.0)), 1, 4);
            float segmentLength = (bandEnd - bandStart) / float(subdivisions);

            for (int subIndex = 0; subIndex < 4; ++subIndex)
            {
                if (subIndex >= subdivisions) break;
                float start = bandStart + float(subIndex) * segmentLength;
                float end = start + segmentLength;
                float dy = direction.y;
                float midpoint = 0.5 * (start + end);
                float nearestPlane = midpoint;
                if (abs(dy) > 1.0e-8)
                    nearestPlane = clamp(-origin.y / dy, start, end);
                vec3 nearest = origin + direction * nearestPlane;
                float referenceHeight = gargDiskHeight(
                    length(nearest.xz), heightBase, heightSlope
                );

                // Shallow pieces use 3-point Gauss-Legendre in path distance.
                if (abs(dy) * segmentLength < 0.5 * referenceHeight ||
                    abs(dy) <= 1.0e-8)
                {
                    float halfLength = 0.5 * segmentLength;
                    float center = 0.5 * (start + end);
                    for (int nodeIndex = 0; nodeIndex < 3; ++nodeIndex)
                    {
                        float t = center + halfLength * GARG_GAUSS3_NODES[nodeIndex];
                        vec3 position = origin + direction * t;
                        float radius = length(position.xz);
                        float height = gargDiskHeight(radius, heightBase, heightSlope);
                        float gaussian = exp(
                            -1.4 * position.y * position.y / (height * height)
                        );
                        float weight = halfLength * GARG_GAUSS3_WEIGHTS[nodeIndex] *
                                       gaussian;
                        gargAccumulateDiskNode(
                            radiance, transmittance, diskMaterialLut, position,
                            direction, radius, weight, innerRadius, outerRadius,
                            colorMix, diskDirection
                        );
                    }
                }
                else
                {
                    // Steep pieces use x=sqrt(1.4)*y/H_ref. Reverse sections
                    // and Gauss nodes when dy<0 so transfer order remains front-to-back.
                    float yStart = origin.y + start * dy;
                    float yEnd = origin.y + end * dy;
                    float scale = sqrt(1.4) / referenceHeight;
                    float x0 = scale * yStart;
                    float x1 = scale * yEnd;
                    float xStart = max(-4.0, min(x0, x1));
                    float xEnd = min(4.0, max(x0, x1));
                    if (xEnd <= xStart) continue;

                    float xCuts[5];
                    int xCutCount = 1;
                    xCuts[0] = xStart;
                    if (xStart < -2.0 && xEnd > -2.0)
                        xCuts[xCutCount++] = -2.0;
                    if (xStart < 0.0 && xEnd > 0.0)
                        xCuts[xCutCount++] = 0.0;
                    if (xStart < 2.0 && xEnd > 2.0)
                        xCuts[xCutCount++] = 2.0;
                    xCuts[xCutCount++] = xEnd;

                    int sectionCount = xCutCount - 1;
                    for (int sectionOrder = 0; sectionOrder < 4; ++sectionOrder)
                    {
                        if (sectionOrder >= sectionCount) break;
                        int sectionIndex = dy < 0.0
                            ? sectionCount - 1 - sectionOrder
                            : sectionOrder;
                        float xa = xCuts[sectionIndex];
                        float xb = xCuts[sectionIndex + 1];
                        float halfSpan = 0.5 * (xb - xa);
                        float center = 0.5 * (xa + xb);

                        for (int gaussOrder = 0; gaussOrder < 3; ++gaussOrder)
                        {
                            int gaussIndex = dy < 0.0 ? 2 - gaussOrder : gaussOrder;
                            float xValue = center + halfSpan * GARG_GAUSS3_NODES[gaussIndex];
                            float y = referenceHeight * xValue / sqrt(1.4);
                            float t = start + (y - yStart) / dy;
                            vec3 position = origin + direction * t;
                            float radius = length(position.xz);
                            float height = gargDiskHeight(radius, heightBase, heightSlope);
                            float correction = exp(
                                -1.4 * y * y / (height * height) + xValue * xValue
                            );
                            float weight = halfSpan * GARG_GAUSS3_WEIGHTS[gaussIndex] *
                                referenceHeight / (sqrt(1.4) * abs(dy)) *
                                exp(-xValue * xValue) * correction;
                            gargAccumulateDiskNode(
                                radiance, transmittance, diskMaterialLut, position,
                                direction, radius, weight, innerRadius, outerRadius,
                                colorMix, diskDirection
                            );
                        }
                    }
                }
            }
        }
    }
    return radiance;
}
