#version 450
#extension GL_GOOGLE_include_directive : require

#include "app/graphics/vulkan/scene_render_ubo.glsl"
#include "analytic_disk.glsl"
#include "analytic_disk_quadrature.glsl"

layout(set = 0, binding = 1) uniform sampler1D deflectionLut;
layout(set = 0, binding = 2) uniform sampler1D diskMaterialLut;

layout(location = 0) in vec2 vUv;
layout(location = 0) out vec4 outColor;

#ifndef GARG_DISK_HEIGHT_BASE
#define GARG_DISK_HEIGHT_BASE 0.10
#endif
#ifndef GARG_DISK_HEIGHT_SLOPE
#define GARG_DISK_HEIGHT_SLOPE 0.035
#endif
#ifndef GARG_ENABLE_ARTISTIC_RINGS
#define GARG_ENABLE_ARTISTIC_RINGS 1
#endif

vec2 gargRotate2(vec2 value, float angle) {
    float c = cos(angle);
    float s = sin(angle);
    return mat2(c, s, -s, c) * value;
}

const float GARG_BACKGROUND_SEED = 7.3;

const vec3 GARG_CLUSTER_1 = vec3(0.626, 0.222, -0.747);
const vec3 GARG_CLUSTER_2 = vec3(-0.724, 0.357, 0.591);
const vec3 GARG_CLUSTER_3 = vec3(0.182, -0.424, 0.887);
const vec3 GARG_CLUSTER_CORE = vec3(0.914, -0.193, 0.356);

float gargHash13(vec3 point) {
    point += GARG_BACKGROUND_SEED * 0.317;
    point = fract(point * 0.1031);
    point += dot(point, point.yzx + 33.33);
    return fract((point.x + point.y) * point.z);
}

float gargClusterBoost(vec3 direction) {
    float cluster =
        exp(-dot(direction - GARG_CLUSTER_1,
                 direction - GARG_CLUSTER_1) * 22.0)
      + exp(-dot(direction - GARG_CLUSTER_2,
                 direction - GARG_CLUSTER_2) * 30.0) * 0.8
      + exp(-dot(direction - GARG_CLUSTER_3,
                 direction - GARG_CLUSTER_3) * 16.0) * 0.65;
    cluster += exp(-dot(direction - GARG_CLUSTER_CORE,
                        direction - GARG_CLUSTER_CORE) * 7.0) * 1.2;
    return cluster;
}

// Port of the active legacy starfield. The default legacy scene sets
// uNebula=0 and uAtmo=0, so neither disabled contribution is evaluated here.
vec3 gargStarfield(vec3 direction, float phase) {
    float cluster = gargClusterBoost(direction);
    vec3 color = vec3(0.0);

    for (int level = 0; level < 4; ++level) {
        if (level == 3 && cluster < 0.04)
            continue;

        float scale = 26.0 + float(level) * 46.0;
        vec3 position = direction * scale;
        vec3 cell = floor(position);
        vec3 fraction = fract(position);
        float hash = gargHash13(cell + float(level) * 17.0);
        float threshold = 0.82 - clamp(cluster, 0.0, 1.0) * 0.10
                        - (level == 3 ? 0.05 : 0.0);

        if (hash > threshold) {
            vec3 starPosition = vec3(
                gargHash13(cell + 1.7),
                gargHash13(cell + 3.1),
                gargHash13(cell + 5.3)
            ) * 0.6 + 0.2;
            vec2 delta2 = fraction.xy - starPosition.xy;
            float distanceToStar = length(fraction - starPosition);
            float brightness = (hash - threshold) / (1.0 - threshold);
            float twinkle = 0.85 + 0.15 * sin(
                6.28318530718
                * (phase * (1.0 + floor(brightness * 7.0)) + hash * 9.0)
            );
            float star = exp(
                -distanceToStar * distanceToStar
                * (150.0 + 280.0 * brightness)
            ) * brightness * brightness * 2.4 * twinkle
              * (1.0 + cluster * 1.5);
            float tintHash = gargHash13(cell + 11.3);
            vec3 tint = mix(
                vec3(0.62, 0.72, 1.0),
                vec3(1.0, 0.92, 0.80),
                smoothstep(0.2, 0.8, tintHash)
            );
            if (tintHash > 0.93)
                tint = vec3(1.0, 0.55, 0.38);

            color += star * tint;
            if (brightness > 0.78 && level < 2) {
                float spike =
                    (exp(-abs(delta2.x) * 58.0)
                   + exp(-abs(delta2.y) * 58.0))
                   * exp(-distanceToStar * 7.0);
                color += tint * spike * brightness * 0.28 * twinkle;
            }
        }
    }

    return color;
}

vec3 gargSceneBackground(vec3 direction, float phase) {
    return gargStarfield(normalize(direction), phase) * 0.82;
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

    vec3 turnPoint;
    vec3 outgoingDirection;
    float verifiedImpact;
    float deflection;
    int rayStatus = gargBuildBrokenRay(
        observer, rayDirection, mass, bCritical, bSplit, bMax,
        epsilon, lowFraction, deflectionLut,
        turnPoint, outgoingDirection, verifiedImpact, deflection
    );
    if (rayStatus == 2) {
        // Match the legacy compositing rule: a captured ray keeps disk light
        // accumulated before capture, but receives no background or photon ring.
        // The incoming straight leg is the bounded approximation used here;
        // it does not invent an outgoing path for a captured ray.
        vec3 capturedRadiance = vec3(0.0);
        float capturedTransmittance = 1.0;
        float incomingLength = gargIncomingLegLength(observer, rayDirection);
        capturedRadiance = gargIntegrateDiskLeg(
            capturedRadiance, capturedTransmittance, observer, rayDirection,
            incomingLength, diskMaterialLut, innerRadius, outerRadius,
            GARG_DISK_HEIGHT_BASE, GARG_DISK_HEIGHT_SLOPE, 0.08, 1.0
        );
        outColor = vec4(max(capturedRadiance, vec3(0.0)), 1.0);
        return;
    }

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
        float incomingLength = gargIncomingLegLength(observer, rayDirection);
        radiance = gargIntegrateDiskLeg(
            radiance, transmittance, observer, rayDirection, incomingLength,
            diskMaterialLut, innerRadius, outerRadius,
            GARG_DISK_HEIGHT_BASE, GARG_DISK_HEIGHT_SLOPE,
            0.08, 1.0
        );

        // Keep the same radiance/T pair through the outgoing leg and any
        // second annulus crossing. Do not reset transmittance at the turn.
        float outgoingLength = max(observerRadius * 2.0, outerRadius * 4.0);
        radiance = gargIntegrateDiskLeg(
            radiance, transmittance, turnPoint, outgoingDirection, outgoingLength,
            diskMaterialLut, innerRadius, outerRadius,
            GARG_DISK_HEIGHT_BASE, GARG_DISK_HEIGHT_SLOPE,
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

#if GARG_ENABLE_ARTISTIC_RINGS
    if (rayStatus == 1) {
        // The legacy accents were defined in closest-coordinate radius, not
        // impact-parameter space. Recover the analytic outer turning radius
        // before applying the same two radial Gaussian profiles.
        float closestRadius = gargSchwarzschildTurningRadius(
            verifiedImpact, bCritical
        );
        vec3 ringTint = mix(
            vec3(0.55, 0.25, 1.60), vec3(0.15, 1.00, 1.50), 0.08
        );
        float ring1Offset = (closestRadius - 1.45) * 3.4;
        radiance += ringTint * exp(-ring1Offset * ring1Offset)
                  * (0.55 + 0.45 * transmittance) * 1.2;
        float ring2Offset = (closestRadius - 1.28) * 6.0;
        radiance += ringTint * exp(-ring2Offset * ring2Offset)
                  * 0.45 * (0.5 + 0.5 * transmittance);
    }
#endif

    outColor = vec4(max(radiance, vec3(0.0)), 1.0);
}
