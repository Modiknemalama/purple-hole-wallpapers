#version 450

layout(set = 0, binding = 0) uniform sampler2D hdrScene;

layout(location = 0) in vec2 vUv;
layout(location = 0) out vec4 outColor;

vec3 linearToSrgb(vec3 value) {
    value = max(value, vec3(0.0));
    vec3 low = value * 12.92;
    vec3 high = 1.055 * pow(value, vec3(1.0 / 2.4)) - 0.055;
    return mix(low, high, greaterThan(value, vec3(0.0031308)));
}

void main() {
    vec3 hdr = max(texture(hdrScene, vUv).rgb, vec3(0.0));
    vec3 mapped = hdr / (vec3(1.0) + hdr);
    outColor = vec4(linearToSrgb(mapped), 1.0);
}
