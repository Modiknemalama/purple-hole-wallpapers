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

- One-shot dark-purple frame was visually confirmed. During the genuine 60-second resize run, the user confirmed the frame stayed visible throughout both mode changes and until test completion.
- Genuine resize test passed after X11 race fix: 1920×1080 → 1680×1050 → 1920×1080; 3587 accepted presents, exactly 2 swapchain recreations, 2 X11 window resize events, 2 RandR geometry events, final 1920×1080.
- User installed `vulkan-validationlayers` 1.3.275.0. SyncVal was enabled by `VK_LAYER_ENABLES=VK_VALIDATION_FEATURE_ENABLE_SYNCHRONIZATION_VALIDATION_EXT`; layer confirmed enabled.
- Initial SyncVal run reported repeated `SYNC-HAZARD-WRITE-AFTER-READ` on swapchain image layout transition following acquire. Root cause: incoming render pass external dependency had `srcStageMask=TOP_OF_PIPE`, while acquire semaphore wait stage was `COLOR_ATTACHMENT_OUTPUT`.
- Source commit `a0f9382308b97dc0d093ddb6a4801e4b6f468de2` aligns the external subpass dependency stage masks to `COLOR_ATTACHMENT_OUTPUT`, matching Khronos swapchain acquire/present synchronization examples.
- Source commit `fa344a283b779132826b3b0188f4a941a4061946` counts validation warnings/errors and makes frame-loop smoke test fail if any validation errors are reported. This avoids success exit codes with SyncVal errors.
- Both source commits require target-device compile-only and SyncVal retest; do not mark the hazard fixed until the user gets `Vulkan validation errors: 0`.
- RX 5600 XT / RADV Mesa 25.2.8 advertises instance `VK_EXT_surface_maintenance1`, device `VK_EXT_swapchain_maintenance1` and feature `swapchainMaintenance1 = true`.
- Implement the EXT present-fence feature path next. Present fences guarantee associated presentation resources / wait semaphore payloads are safe to recycle or destroy; they do not necessarily wait for actual scanout completion.
- Current renderer remains clear-only. Keep two frames in flight and image-indexed present semaphores; don't add HDR targets or Scene Render/Post until SyncVal and present-resource retirement are resolved.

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
