#version 450
#extension GL_GOOGLE_include_directive : require

layout(set = 0, binding = 0) uniform sampler1D deflectionLut;
layout(location = 0) out vec4 outColor;

#include "analytic_disk.glsl"

void main()
{
    vec3 observer = vec3(0.0, 0.0, 24.0);
    vec3 direction = normalize(vec3(0.3, 0.2, -1.0));

    vec3 turnPoint;
    vec3 outgoingDirection;
    float impact;
    float deflection;

    int rayStatus = gargBuildBrokenRay(
        observer, direction,
        1.0, 2.598, 3.0, 12.0,
        0.001, 0.35,
        deflectionLut,
        turnPoint, outgoingDirection,
        impact, deflection
    );

    vec2 interval0;
    vec2 interval1;

    int intervalCount = gargAnnulusIntervals(
        turnPoint.xz,
        outgoingDirection.xz,
        100.0,
        4.0, 12.0,
        interval0, interval1
    );

    float column = gargGaussianColumnDensity(
        -0.5, outgoingDirection.y,
        1.0, 0.5, 1.0
    );
    float opacity = gargOpticalOpacity(column, 1.0);
    vec3 radiance = gargIntegratedDiskRadiance(vec3(1.0), opacity);

    // Keep the complete helper call graph live in this compile-only fixture.
    vec3 backgroundDirection = gargSelectBackgroundDirection(
        rayStatus, direction, outgoingDirection
    );
    vec3 diagnostics = vec3(
        float(rayStatus),
        float(intervalCount),
        impact + deflection + interval0.x + interval0.y + interval1.x + interval1.y
            + backgroundDirection.x * 1.0e-3
    );
    outColor = vec4(radiance + diagnostics * 1.0e-20, 1.0);
}
