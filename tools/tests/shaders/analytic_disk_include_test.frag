#version 450
#extension GL_GOOGLE_include_directive : require

layout(set = 0, binding = 0) uniform sampler1D deflectionLut;
layout(set = 0, binding = 1) uniform sampler1D diskMaterialLut;

#include "analytic_disk.glsl"

layout(location = 0) out vec4 outColor;

void main()
{
    vec3 turnPoint;
    vec3 outgoingDirection;
    float impact;
    float deflection;
    int rayStatus = gargBuildBrokenRay(
        vec3(24.0, 0.0, 0.0),
        normalize(vec3(-1.0, 0.04, 0.02)),
        0.45,
        2.33826859,
        6.75,
        24.460618882,
        1.0e-4,
        0.55,
        deflectionLut,
        turnPoint,
        outgoingDirection,
        impact,
        deflection
    );

    vec2 interval0;
    vec2 interval1;
    int intervalCount = gargAnnulusIntervals(
        vec2(-12.0, 3.0),
        vec2(1.0, 0.0),
        24.0,
        2.9,
        10.8,
        interval0,
        interval1
    );

    vec4 material = gargSampleDiskMaterialLut(
        diskMaterialLut, 6.0, 2.9, 10.8
    );
    float column = gargGaussianColumnDensity(-0.4, 0.3, 1.5, 0.5, 1.0);
    float opacity = gargOpticalOpacity(column, material.r);

    vec3 directionalSource;
    bool sourceValid = gargApplyDirectionalDiskSource(
        material.gba,
        vec3(1.0, 0.9, 0.8),
        vec3(1.1, 0.95, 0.85),
        0.35,
        directionalSource
    );

    float transmittance = 1.0;
    vec3 radiance = gargIntegratedDiskRadiance(
        directionalSource, opacity
    );
    radiance = gargAccumulateDiskSegment(
        vec3(0.0), transmittance, directionalSource, column * material.r
    );

    float diagnostic = float(rayStatus + intervalCount) * 1.0e-4;
    diagnostic += (impact + deflection + turnPoint.x + outgoingDirection.x
        + interval0.x + interval1.y) * 1.0e-6;
    if (!sourceValid)
        diagnostic = -diagnostic;
    outColor = vec4(radiance + vec3(diagnostic), transmittance);
}
