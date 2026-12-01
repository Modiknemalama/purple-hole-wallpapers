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

// Fixed-cost Post profile mirroring the legacy pass's enabled spatial taps:
// 3 RGB-separated samples + 8 glow samples + 16 anamorphic samples = 27.
void main() {
    vec2 uv = clamp(vUv, vec2(0.001), vec2(0.999));
    vec2 radial = uv - 0.5;
    const float chromatic = 0.0032;

    vec3 color;
    color.r = texture(hdrScene, clamp(uv + radial * chromatic,
                                     vec2(0.001), vec2(0.999))).r;
    color.g = texture(hdrScene, uv).g;
    color.b = texture(hdrScene, clamp(uv - radial * chromatic,
                                     vec2(0.001), vec2(0.999))).b;

    vec3 glow = vec3(0.0);
    glow += max(texture(hdrScene, clamp(uv + vec2( 0.010,  0.004), vec2(0.001), vec2(0.999))).rgb - 0.62, vec3(0.0));
    glow += max(texture(hdrScene, clamp(uv + vec2(-0.010, -0.004), vec2(0.001), vec2(0.999))).rgb - 0.62, vec3(0.0));
    glow += max(texture(hdrScene, clamp(uv + vec2( 0.004,  0.010), vec2(0.001), vec2(0.999))).rgb - 0.62, vec3(0.0));
    glow += max(texture(hdrScene, clamp(uv + vec2(-0.004, -0.010), vec2(0.001), vec2(0.999))).rgb - 0.62, vec3(0.0));
    glow += max(texture(hdrScene, clamp(uv + vec2( 0.020,  0.008), vec2(0.001), vec2(0.999))).rgb - 0.62, vec3(0.0));
    glow += max(texture(hdrScene, clamp(uv + vec2(-0.020, -0.008), vec2(0.001), vec2(0.999))).rgb - 0.62, vec3(0.0));
    glow += max(texture(hdrScene, clamp(uv + vec2( 0.008,  0.020), vec2(0.001), vec2(0.999))).rgb - 0.62, vec3(0.0));
    glow += max(texture(hdrScene, clamp(uv + vec2(-0.008, -0.020), vec2(0.001), vec2(0.999))).rgb - 0.62, vec3(0.0));
    color += glow * 0.125 * vec3(0.55, 0.45, 1.05);
    color += glow.bgr * 0.06;

    vec3 streak = vec3(0.0);
    for (int i = 1; i <= 8; ++i) {
        float offset = float(i) * 0.00176;
        float weight = 1.0 - float(i) / 9.0;
        vec3 leftSample = texture(hdrScene, clamp(uv + vec2(offset, 0.0),
                                                  vec2(0.001), vec2(0.999))).rgb;
        vec3 rightSample = texture(hdrScene, clamp(uv - vec2(offset, 0.0),
                                                   vec2(0.001), vec2(0.999))).rgb;
        streak += (max(leftSample - 0.9, vec3(0.0)) +
                   max(rightSample - 0.9, vec3(0.0))) * weight;
    }
    color += streak * vec3(0.35, 0.55, 1.0) * 0.32;
    color += streak.bgr * vec3(0.25, 0.12, 0.45) * 0.22;

    float luminance = dot(color, vec3(0.2126, 0.7152, 0.0722));
    vec3 mapped = max(color, vec3(0.0)) / (vec3(1.0) + max(color, vec3(0.0)));
    mapped *= 1.0 + 0.045 * sin(0.5);
    float mappedLuma = dot(mapped, vec3(0.2126, 0.7152, 0.0722));
    mapped = mix(vec3(mappedLuma), mapped, 1.12);
    outColor = vec4(linearToSrgb(mapped), 1.0 + luminance * 0.0);
}
