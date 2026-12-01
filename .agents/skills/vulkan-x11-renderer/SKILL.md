---
name: vulkan-x11-renderer
description: Implement and maintain the compact native Vulkan renderer for the fixed two-pass GARGANTUA-Δ9 scene.
---

# Vulkan X11 renderer skill

## Project-specific baseline

- C++20 upstream fork; keep xmake initially.
- Native Vulkan 1.2 via Xlib surface. Sokol App/GFX is not part of the target runtime.
- One X11 output per process.
- Two passes only: Scene Render to RGBA16F intermediate target, post to swapchain. The old raymarch shader is a reference; the approved target scene path uses analytic lensing/disk integration.
- Traditional render passes/framebuffers, explicit image layouts and synchronization.
- Two frames in flight; an independent Scene Render target per frame slot.
- Start with direct Vulkan memory allocation. Do not add VMA unless complexity justifies it.
- GLSL 450 → SPIR-V at build time; validate with spirv-val. No runtime Slang.
- No audio, ever.

The upstream renderer is the source of scene behavior and code provenance, not a graphics API dependency.

## Before changing code

1. Read docs/DEVELOPMENT_PLAN.md and docs/CHAT_HANDOFF.md.
2. Trace the native Vulkan object lifecycle and the owner of every handle/resource.
3. Identify all image layouts, queue ownership and synchronization touched by the change.
4. Confirm whether the change affects swapchain-dependent resources or per-frame Scene Render targets.

## Scene graphics invariants

- Scene Render intermediate format: VK_FORMAT_R16G16B16A16_SFLOAT when color-attachment and sampled-image features are supported.
- Target size: output size × 0.55 with deterministic even-dimension rounding; 1920×1080 maps to 1056×594.
- Post shader applies gamma encoding. Avoid double gamma through an sRGB swapchain format.
- Keep the two passes fixed; no generic effect graph or scene renderer abstraction.
- The post pass must sample the Scene Render target belonging to the same frame slot.

## Initialization

1. Xlib Display + native desktop Window.
2. Vulkan instance with surface and xlib-surface extensions.
3. VkSurfaceKHR from the X11 window.
4. Physical device with compatible graphics/present queue.
5. Logical device + VK_KHR_swapchain.
6. Swapchain, offscreen images, views, framebuffers, descriptors and pipelines.

## Frame invariants

- Wait for frame-slot fence before updating per-frame uniforms or resources.
- Acquire swapchain image; handle OUT_OF_DATE and SUBOPTIMAL.
- Scene Render writes only to the current frame slot's HDR target.
- Post samples that same target and writes to the acquired swapchain image.
- Submit with acquire wait semaphore and render-finished signal semaphore; present.
- Never overwrite an offscreen target referenced by an earlier in-flight frame.

## Resource lifetime

Destroy resources in reverse dependency order. Wait for in-flight work before destroying or recreating resources. Keep swapchain-dependent objects separate from device-lifetime objects. Don't call vkDeviceWaitIdle every frame.

## Diagnostics

- Enable VK_LAYER_KHRONOS_validation in debug builds when available.
- Log GPU name, driver, Vulkan API version, selected graphics/present queue family, surface format, present mode, offscreen format and dimensions.
- Use timestamp queries to measure Scene Render and post independently.
- Treat validation errors and synchronization warnings as blockers, not noise.

## Current continuous-presenter checkpoint — 2026-12-01

### Verified resize path before present fences

- Genuine visual resize passed: 1920×1080 → 1680×1050 → 1920×1080; 3587 accepted presents, 2 swapchain recreations, 2 X11 resize events and 2 RandR geometry events. The user confirmed the purple frame remained visible.
- A 60-second Synchronization Validation resize run also passed on the prior image-reacquire-based presenter: 3583 accepted presents, 2 recreations, 1 X11 resize event, 2 RandR events, final 1920×1080, 0 validation errors and 0 warnings. The second recreation was triggered by acquire/present `SUBOPTIMAL`.
- Do not treat this completed pre-present-fence resize test as pending or ask for it to be repeated.

### Verified present-fence path

- RX 5600 XT / RADV advertises instance `VK_EXT_surface_maintenance1`, device `VK_EXT_swapchain_maintenance1` and feature `swapchainMaintenance1 = true`.
- The user ran the extension-enabled path with Synchronization Validation. The harness printed `VK_EXT_swapchain_maintenance1 present fences enabled`.
- Static-extent results: 1805 frames / 30 seconds, then 3604 frames / 60 seconds twice; all runs had 0 swapchain recreations, 0 validation errors and 0 warnings.
- The 60-second runs completed presenter shutdown without printed errors. They contained no actual resize events.

### Remaining boundary

- The combined scenario—real swapchain resize/recreation while `VK_EXT_swapchain_maintenance1` present fences are enabled—has not yet been run on the target GPU.
- This is a new extension-specific lifecycle test, not a repetition of the already-passed legacy resize test. Run it at most once as a targeted acceptance check if the branch needs full local verification.
- Present fences permit safe reuse/destruction of associated presentation resources and wait-semaphore payloads; they do not necessarily imply physical scanout completion.
- The acquire/layout SyncVal hazard was fixed by aligning the external render-pass dependency with the `COLOR_ATTACHMENT_OUTPUT` acquire wait stage. Validation counters now make the harness fail when validation errors are reported.
- The presenter remains a clear-only swapchain stage; it is not the production Scene Render/Post renderer.
- Separate owners now exist for LUT images, Scene Render descriptors/UBOs, the diagnostic sampling pipeline, and initial per-frame HDR Scene Render targets.
- Target-GPU LUT upload, descriptor setup and diagnostic fragment sampling have passed on the RX 5600 XT with Synchronization Validation (608 frames, 0 validation errors/warnings). The diagnostic shader still does not render the disk annulus or the wallpaper.
- `VulkanSceneRenderTargets` has been added with two RGBA16F images/views/framebuffers at 55% even-rounded extent and a Scene Render render pass ending in `SHADER_READ_ONLY_OPTIMAL`. CI run [#118](https://github.com/Modiknemalama/purple-hole-wallpapers/actions/runs/46647391479) passed its compile and extent tests. Target-device image creation/render-pass execution remains pending.
- The extension-specific swapchain resize path with present fences remains a separate WSI gap. It should be closed before full application integration; it does not prevent isolated offscreen target development.

### Analytic Scene Render reference

- The analytic lensing/disk prototype is already merged into the integration branch at `58efff82d7360cab01fd3e86f5e2c1b7019f6707`; do not re-import its feature branch.
- `tools/tests/shaders/analytic_disk_compile.frag` compiles the helper call graph. CI runs `xmake validate-shaders` (glslang + SPIR-V validation), but the helper is not yet connected to the production Vulkan Scene Render pipeline.
- The approved design remains a 1D deflection LUT + broken-ray approximation + analytic disk column integration, with the old raymarch retained only as an A/B reference.

## Keep the implementation small

A fixed renderer is easier to audit with explicit Vulkan objects and a small set of dependencies.

## Primary references

- Vulkan specification: https://registry.khronos.org/vulkan/
- Xlib surface: https://docs.vulkan.org/refpages/latest/refpages/source/vkCreateXlibSurfaceKHR.html
- Vulkan rendering pipeline: https://docs.vulkan.org/tutorial/latest/Building_a_Simple_Engine/Engine_Architecture/05_rendering_pipeline.html
- VMA: https://gpuopen-librariesandsdks.github.io/VulkanMemoryAllocator/html/


## Approved scene-render visual path

- Do not re-enable the old volumetric raymarch branch to restore disk thickness.
- The user-approved target is a 1D impact-parameter deflection LUT plus analytic annulus intersections and Gaussian column-density integration.
- Preserve the two-pass renderer and the separate post pass.
- Keep the old raymarch shader as an A/B reference until the analytic path is integrated and visually checked.
- See docs/ANALYTIC_LENSING_DISK.md for the algorithm and its 1D-LUT accuracy limits.


## Native LUT and descriptor implementation checkpoint — 2026-12-01

- `VulkanLutTextures` uploads the deflection R32_SFLOAT and material R32G32B32A32_SFLOAT 1D images. The target RX 5600 XT passed a 10-second Synchronization Validation smoke: both 16-texel images uploaded, 604 presents, 0 errors/warnings.
- `SceneRenderUniforms` is exactly 80 bytes: five 16-byte vec4 groups, with C++ offset assertions matching `scene_render_ubo.glsl`.
- `VulkanSceneDescriptors` defines set 0 binding 0 UBO, binding 1 deflection sampler1D, binding 2 disk material sampler1D. Two sets/two UBO buffers match the two presenter frame slots.
- Update a frame-slot UBO only after that slot's fence signals. Non-coherent memory must be flushed. Destroy descriptor pool/UBOs before LUT textures and their views/sampler; destroy pipeline layout before descriptor layout.
- The descriptor owner and probe shader are newer than the target-GPU upload test. Do not describe them as target-tested until the updated harness runs with SyncVal.
- The diagnostic shader fixture is not the final Scene Render. Preserve the fixed two-pass pipeline: linear RGBA16F Scene Render followed by a separate Post pass.


## Analytic Scene Render + Post checkpoint — 2026-12-01

### Implemented resource and pipeline path

- `VulkanSceneRenderTargets` owns two independent `VK_FORMAT_R16G16B16A16_SFLOAT` frame-slot images, views and framebuffers. Usage is `COLOR_ATTACHMENT | SAMPLED`; require color-attachment, sampled-image and linear-filter format features.
- Output-to-scene scale is 55%, rounded to nearest pixel then odd dimensions rounded upward to even (1920×1080 -> 1056×594).
- Scene render pass clears/stores HDR, starts with `UNDEFINED` and ends in `SHADER_READ_ONLY_OPTIMAL`.
- Incoming dependency orders the previous fragment-stage Post sample before a later slot overwrite. Outgoing dependency makes the full Scene image available to the following Post fragment shader. Both use whole-image scope (no `BY_REGION`).
- `VulkanPostDescriptors` owns a linear/clamp sampler and two descriptor sets; each descriptor references the HDR view matching that frame slot.
- `VulkanPresenter` records Scene → HDR → Post → swapchain in one command buffer and submit. Both Scene and Post sets use the same `current_frame_`.
- Post currently applies Reinhard tone mapping and linear-to-sRGB conversion; this is a diagnostic display transform, not the finished grade.

### Analytic disk shader

- `scene_analytic.frag` builds camera rays from the fixed-scene UBO, uses the calibrated deflection LUT and critical boundary, then integrates both legs of the broken-ray approximation.
- `analytic_disk_quadrature.glsl` mirrors the CPU reference: split annulus intervals at radial profile boundaries and horizontal closest approach; subdivide radial change 1–4 times; use 3-point Gauss-Legendre on shallow pieces; use the transformed vertical Gaussian coordinate on steep pieces; use the exact erf integral for a vertical path.
- Keep all nodes in increasing path distance when `direction.y < 0`. Use the same nodes for material extinction and source radiance.
- Material LUT R is effective `K(r)`; GBA is `S₀.rgb`. Apply legacy `beamF` and `diskTint(r,toward)/diskTint(r,0)` to source only, not K/tau.
- Carry one front-to-back `T` across every node, both annulus intervals and both straight legs. Never reset T at the bend.
- The LUT is calibrated to fixed scene `uLens=0.9`, `M_eff=0.45`. Current bend at the Euclidean closest point is an approximation, not an exact Schwarzschild geodesic.
- The current core is smooth only. Add arcs, grooves, meteors, holographic sweep and other high-frequency details as separate bounded overlays; do not evaluate the old high-frequency pnoise/pfbm field at every Gaussian node.

### Verification status and limits

- CI #139 found a GLSL reserved identifier `half`; it was renamed `halfSpan`.
- CI #140 was cancelled by later pushes.
- Current PR-head CI [#141](https://github.com/Modiknemalama/purple-hole-wallpapers/actions/runs/46653455623) passed all 17 main steps, including analytic Scene and Post GLSL/SPIR-V validation and two-pass harness compile/link.
- Earlier RX 5600 XT runs accepted LUT upload, descriptor setup and the standalone 1D LUT sampling probe. The new RGBA16F + analytic Scene→Post path has not yet been executed on the target GPU.
- CI does not build the complete upstream `linux-wallpaperengine` application target.

### Next steps

1. Run the new two-pass smoke with Synchronization Validation on the RX 5600 XT.
2. Require zero validation errors/warnings, inspect visible smooth-core output and check per-pass performance.
3. Compare GLSL outputs against CPU quadrature reference cases, including negative vertical direction and both broken-ray legs.
4. Only then add separate legacy visual overlays and production LUT-file loading.
5. Integrate both native passes into the application lifecycle after resize, descriptor lifetime and frame-slot synchronization are verified.
