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

- One-shot dark-purple frame is user-confirmed visible on the target AMD Radeon RX 5600 XT with Cinnamon/X11 and Nemo Desktop running.
- On 2026-11-30, compile-only plus live 30-second and 60-second clear/present tests passed at a fixed 1920×1080 extent: 1804 and 3605 accepted present operations, respectively, with zero swapchain recreations. These rates characterize only the clear-only smoke test.
- A real mode change was tested on 2026-12-01: 1920×1080 → 1680×1050 → 1920×1080 during a 60-second run. Before the fix, the harness reported 3593 accepted presents, 20 swapchain recreations, 4 combined resize/output events and final extent 1920×1080. It exited without a runtime error, but repeatedly recreated the swapchain at stale extents; do not count this as accepted resize behavior.
- Root cause: XRandR output geometry was copied into the Xlib platform's reported window width/height before asynchronous `XMoveResizeWindow()` completed. The harness also requested recreation immediately on `OutputChanged`, before Vulkan surface `currentExtent` followed the native window.
- Source fix: commit `158e4f4d96d3fb5e8e3d6dacfeb4fce500d72263`. Window width/height now update only from actual `ConfigureNotify`; RandR output changes update output geometry and request the window resize, but do not directly dirty the swapchain. The harness logs window-resize and RandR-geometry counts separately.
- The new source fix still requires target-device compile-only and live resize retesting. Expected behavior: one swapchain recreation per real window-size transition, no repeated recreation at the old `currentExtent`, final extent 1920×1080.
- Uninterrupted visual visibility during the complete live tests/resize has not been explicitly confirmed.
- It uses two frame slots and per-swapchain-image present-wait semaphores. Track image fences by acquired image index.
- Reset the frame fence only after successful acquisition and immediately before submission.
- Image acquisition uses a bounded 100 ms timeout so the X11 event loop can process minimize, resize and close events.
- Re-query surface support on recreation; create replacement with `oldSwapchain`; rebuild image-count-dependent resources.
- Zero-sized extent pauses acquisition. RandR and ConfigureNotify are separate: only a changed actual window ConfigureNotify requests swapchain recreation.
- No queue/device idle in the steady-state loop. The current base Vulkan 1.2 retirement fallback uses `vkDeviceWaitIdle` only during recreation/shutdown.
- `VK_EXT/KHR_swapchain_maintenance1` present fences are not enabled yet. Do not treat the current idle fallback as a formally explicit presentation-engine completion signal; add the feature path or a justified deferred-retirement strategy before declaring present-resource retirement complete.
- `VK_LAYER_KHRONOS_validation` is unavailable on the target workstation; synchronization/lifetime validation remains outstanding.
- Keep this stage clear-only. Do not add RGBA16F or Scene Render/Post until the patched genuine-resize path and continuous visual output are confirmed on the target device.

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
