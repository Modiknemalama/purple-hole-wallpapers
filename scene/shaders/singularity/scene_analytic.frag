#version 450
#extension GL_GOOGLE_include_directive : require

#include "app/graphics/vulkan/scene_render_ubo.glsl"
#include "analytic_disk.glsl"
#include "analytic_disk_quadrature.glsl"

layout(set = 0, binding = 1) uniform sampler1D deflectionLut;
layout(set = 0, binding = 2) uniform sampler1D diskMaterialLut;

layout(location = 0) in vec2 vUv;
layout(location = 0) out vec4 outColor;

vec2 gargRotate2(vec2 value, float angle) {
    float c = cos(angle);
    float s = sin(angle);
    return mat2(c, s, -s, c) * value;
}

float gargHash31(vec3 point) {
    return fract(sin(dot(point, vec3(127.1, 311.7, 74.7))) * 43758.5453123);
}

vec3 gargSceneBackground(vec3 direction, float phase) {
    vec3 galacticAxis = normalize(vec3(0.2126, 0.9664, 0.145));
    float latitude = dot(direction, galacticAxis);
    float band = exp(-latitude * latitude * 8.0);
    float cloud = 0.5 + 0.5 * sin(direction.x * 17.0
                                 + direction.z * 13.0
                                 + sin(direction.y * 11.0 + phase * 0.08));
    vec3 color = vec3(0.008, 0.003, 0.018);
    color += vec3(0.11, 0.025, 0.21) * band * cloud * 0.26;
    color += vec3(0.012, 0.045, 0.075)
           * exp(-pow(latitude + 0.18, 2.0) * 24.0) * cloud * 0.12;

    vec3 cell = floor(direction * 260.0);
    float starHash = gargHash31(cell);
    float star = step(0.9965, starHash);
    float twinkle = 0.72 + 0.28 * sin(phase * 6.2831853 * 0.17 + starHash * 80.0);
    vec3 starTint = mix(vec3(0.48, 0.57, 1.0), vec3(1.0, 0.76, 0.58),
                        gargHash31(cell + 19.7));
    color += star * twinkle * starTint * 1.5;
    return color;
}

void main() {
    vec2 sceneExtent = max(scene.viewportPhase.xy, vec2(1.0));
    float aspect = sceneExtent.x / sceneExtent.y;
    vec2 screen = (vUv - 0.5) * 2.0 * vec2(aspect, 1.0);
    vec2 cameraUv = gargRotate2(screen, scene.screenTransform.z)
                  + scene.screenTransform.xy;

    vec3 observer = scene.cameraPositionMass.xyz;
    vec3 forward = normalize(-observer);
    vec3 right = normalize(cross(forward, vec3(0.0, 1.0, 0.0)));
    vec3 up = cross(right, forward);
    vec3 rayDirection = normalize(
        forward * scene.screenTransform.w
        + right * cameraUv.x + up * cameraUv.y
    );

    float mass = scene.cameraPositionMass.w;
    float bCritical = scene.lensDomain.x;
    float bSplit = scene.lensDomain.y;
    float bMax = scene.lensDomain.z;
    float epsilon = scene.lensDomain.w;
    float lowFraction = scene.lutDomain.x;
    float innerRadius = scene.lutDomain.y;
    float outerRadius = scene.lutDomain.z;
    float observerRadius = scene.lutDomain.w;
    float phase = scene.viewportPhase.z;

    float impact = gargImpactParameter(observer, rayDirection, mass);
    if (impact <= bCritical) {
        outColor = vec4(0.0015, 0.0007, 0.0030, 1.0);
        return;
    }

    vec3 turnPoint;
    vec3 outgoingDirection;
    float verifiedImpact;
    float deflection;
    int rayStatus = gargBuildBrokenRay(
        observer, rayDirection, mass, bCritical, bSplit, bMax,
        epsilon, lowFraction, deflectionLut,
        turnPoint, outgoingDirection, verifiedImpact, deflection
    );
    if (rayStatus == 1) {
        // The LUT is calibrated to the scene's reference uLens=0.9. Keep
        // the fixed critical boundary, and scale only the tabulated bend
        // relative to that reference value.
        float deflectionScale = clamp(scene.viewportPhase.w / 0.9, 0.0, 2.0);
        vec3 angularMomentum = normalize(cross(observer, rayDirection));
        outgoingDirection = normalize(gargRotateAroundAxis(
            rayDirection, angularMomentum, deflection * deflectionScale
        ));
    }

    vec3 radiance = vec3(0.0);
    float transmittance = 1.0;

    if (rayStatus == 1) {
        // The helper uses a single Euclidean closest-point bend. This is the
        // approved bounded approximation, not an exact Schwarzschild geodesic.
        float incomingLength = max(-dot(observer, rayDirection), 0.0);
        radiance = gargIntegrateDiskLeg(
            radiance, transmittance, observer, rayDirection, incomingLength,
            diskMaterialLut, innerRadius, outerRadius, 0.10, 0.035,
            0.08, 1.0
        );

        // Keep the same radiance/T pair through the outgoing leg and any
        // second annulus crossing. Do not reset transmittance at the turn.
        float outgoingLength = max(observerRadius * 2.0, outerRadius * 4.0);
        radiance = gargIntegrateDiskLeg(
            radiance, transmittance, turnPoint, outgoingDirection, outgoingLength,
            diskMaterialLut, innerRadius, outerRadius, 0.10, 0.035,
            0.08, 1.0
        );
    }

    // Match the legacy renderer's use of the final bent ray direction
    // for the background lookup. The incoming direction remains correct for
    // direct rays that did not enter the lensing path.
    vec3 backgroundDirection = gargSelectBackgroundDirection(
        rayStatus, rayDirection, outgoingDirection
    );
    vec3 background = gargSceneBackground(backgroundDirection, phase);
    radiance += transmittance * background;

    float ringDistance = abs(impact - bCritical * 1.28);
    float photonRing = exp(-ringDistance * ringDistance * 18.0);
    vec3 ringTint = vec3(0.28, 0.09, 0.68) * (1.0 - scene.viewportPhase.w * 0.18)
                  + vec3(0.08, 0.62, 0.82) * scene.viewportPhase.w * 0.18;
    radiance += ringTint * photonRing * (0.25 + 0.35 * transmittance);

    outColor = vec4(max(radiance, vec3(0.0)), 1.0);
}
