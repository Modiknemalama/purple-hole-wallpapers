---
name: shader-porting
description: Port the four original GARGANTUA-Δ9 GLSL stages to Vulkan GLSL and maintain build-time SPIR-V generation, UBO layouts and descriptor bindings.
---

# Shader porting skill

## Scope

Only these stages belong to the initial renderer:

- scene/shaders/singularity/raymarch.vert
- scene/shaders/singularity/raymarch.frag
- scene/shaders/singularity/post.vert
- scene/shaders/singularity/post.frag

Preserve shader mathematics. API-port and visual redesign are separate changes.

## Vulkan GLSL requirements

Port explicitly to #version 450 (or another deliberately selected Vulkan GLSL version):

- attribute → explicit layout(location=N) in;
- varying → matching explicit out/in locations;
- texture2D → texture;
- gl_FragColor → explicit layout(location=0) out vec4;
- loose uniforms → UBO members;
- samplers → explicit layout(set=0,binding=N).

Do not run a broad regex over all shaders. Edit and review each of four files individually.

## Descriptor contract

Initial fixed contract:

- set 0, binding 0: pass-specific uniform buffer;
- set 0, binding 1: combined image sampler for post pass only.

Do not create a generic material system. Keep separate typed UBO structures for raymarch and post.

## std140 correctness

- Every C++ UBO field must have a documented GLSL offset/alignment.
- Use alignas(16) and static_assert(offsetof(...)), or explicit vec4-packed groups.
- Avoid assuming a default glm::vec3 has std140-compatible size/alignment.
- Do not use C++ bool in GPU UBOs; use 32-bit integers or floats.
- Keep descriptor range at least the exact UBO struct size rounded to required alignment.

## Build and validation

Compile at build time:

glslangValidator -V --target-env vulkan1.2 -S vert|frag -o output.spv source.glsl

Then validate:

spirv-val --target-env vulkan1.2 output.spv

Register shader compilation as a build-time xmake rule or helper script with explicit source dependencies. Runtime must load SPIR-V binaries; it must not link Slang or invoke a compiler. Keep glslangValidator and spirv-val as developer/build tools only.

## Image-space correctness

- Preserve UV orientation and verify with a diagnostic gradient/checker before visual comparison.
- Vulkan clip-space Y and framebuffer coordinate conventions can differ from the original GL-style source.
- Do not fix a flip by changing both vertex UVs and viewport; isolate one transformation.
- Verify swapchain UNORM/SRGB behavior. The current post shader applies gamma encoding with pow(clamp(col,0,1), vec3(1/2.2)); do not accidentally apply gamma twice.

## uRes invariant

The original SceneScript sets uRes to output resolution multiplied by 0.55. Both shaders use uRes for aspect/screen-space detail. Preserve this initially and compare against a source screenshot before experimenting with per-pass resolution values.

## Verification checklist

- All four stages compile.
- All SPIR-V modules pass spirv-val.
- Vertex locations match pipeline declarations.
- UBO sizes and offsets match std140.
- Post sampler binding matches descriptor layout.
- Raymarch HDR values survive the intermediate target.
- Screenshot confirms orientation, aspect, grain frequency and post-process appearance.

## References

- Vulkan SPIR-V guide: https://docs.vulkan.org/guide/latest/what_is_spirv.html
- glslang: https://github.com/KhronosGroup/glslang
- SPIR-V tools: https://github.com/KhronosGroup/SPIRV-Tools
- GLSL specification: https://github.com/KhronosGroup/GLSL


## Approved analytic Scene Render refactor

The user explicitly approved a visual refactor separate from the mechanical Vulkan API port:

- Keep raymarch.frag as the legacy visual reference; do not re-enable its uThick volume branch.
- The target Scene Render fragment shader uses a 1D impact-parameter deflection LUT and analytic disk intersections/column integration.
- scene/shaders/singularity/analytic_disk.glsl is a helper include, not a standalone shader stage. Compile it only through the eventual Vulkan GLSL 450 fragment shader.
- Preserve the existing post-processing pass and linear HDR intermediate.
- Do not claim exact geodesic tracing: the first LUT path is a thin-lens/broken-ray approximation. See docs/ANALYTIC_LENSING_DISK.md.
