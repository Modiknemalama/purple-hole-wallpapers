#version 450
#extension GL_GOOGLE_include_directive : require

#include "app/graphics/vulkan/scene_render_ubo.glsl"
#include "analytic_disk.glsl"

layout(set = 0, binding = 1) uniform sampler1D deflectionLut;
layout(set = 0, binding = 2) uniform sampler1D diskMaterialLut;

layout(location = 0) in vec2 vUv;
layout(location = 0) out vec4 outColor;

vec2 rotate2(vec2 value, float angle) {
    float cosine = cos(angle);
    float sine = sin(angle);
    return mat2(cosine, sine, -sine, cosine) * value;
}

void main() {
    vec2 extent = max(scene.viewportPhase.xy, vec2(1.0));
    float aspect = extent.x / extent.y;
    vec2 screen = (vUv - 0.5) * 2.0 * vec2(aspect, 1.0);
    vec2 cameraUv = rotate2(screen, scene.screenTransform.z)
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

    float impact = gargImpactParameter(observer, rayDirection, mass);
    if (impact <= bCritical) {
        outColor = vec4(0.004, 0.002, 0.009, 1.0);
        return;
    }

    float deflection = gargSampleDeflectionLut(
        deflectionLut, impact, bCritical, bSplit, bMax,
        epsilon, lowFraction
    );

    vec3 turnPoint;
    vec3 outgoingDirection;
    float verifiedImpact;
    float verifiedDeflection;
    int rayStatus = gargBuildBrokenRay(
        observer, rayDirection, mass, bCritical, bSplit, bMax,
        epsilon, lowFraction, deflectionLut,
        turnPoint, outgoingDirection, verifiedImpact, verifiedDeflection
    );

    float radius = mix(innerRadius, outerRadius, clamp(vUv.x, 0.0, 1.0));
    vec4 material = gargSampleDiskMaterialLut(
        diskMaterialLut, radius, innerRadius, outerRadius
    );

    float bend = clamp(deflection / 3.14159265, 0.0, 1.0);
    float materialEnergy = max(dot(material.gba, vec3(0.2126, 0.7152, 0.0722)),
                               0.0);
    float lensEnergy = clamp(impact / max(scene.lutDomain.w, 1.0), 0.0, 1.0);
    vec3 color = material.gba * (0.25 + 0.75 * bend)
               + vec3(0.025, 0.008, 0.05) * lensEnergy;
    color += vec3((rayStatus == 1 ? 1.0 : 0.0) * 1.0e-3);
    color += vec3(materialEnergy * 1.0e-4
                + abs(verifiedImpact - impact) * 1.0e-5
                + abs(verifiedDeflection - deflection) * 1.0e-5
                + length(outgoingDirection + turnPoint) * 1.0e-7);
    outColor = vec4(color, 1.0);
}
