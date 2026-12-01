// std140 ABI shared with scene_render_ubo.h.
// Include this block only after #version and the required GLSL extensions.
layout(std140, set = 0, binding = 0) uniform SceneRenderBlock {
    vec4 cameraPositionMass;
    vec4 lensDomain;
    vec4 lutDomain;
    vec4 viewportPhase;
    vec4 screenTransform;
} scene;
