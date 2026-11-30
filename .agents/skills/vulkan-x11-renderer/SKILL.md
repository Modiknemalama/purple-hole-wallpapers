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


## Reuse boundaries from the imported upstream

Do not mistake these existing components for a ready native Vulkan backend:

- `GpuDeviceManager` creates an enumeration instance and lists physical devices/identity. It does not create a device, queues, Xlib surface, swapchain, command buffers, synchronization, descriptors or pipelines. Physical-device handles belong to their enumerating instance; integrate selection into the target-owned VulkanContext instead of running a second manager instance.
- The upstream X11 plugin finds and modifies a Sokol-created window. Reuse monitor geometry, XRandR and EWMH logic only; target Xlib owns Display, Window, event loop and surface creation.
- `surface.*`, `render.*`, `renderer_t`, `Scene2DRuntime` and frame submission are Sokol-dependent. Replace these with explicit Vulkan owners rather than adapting Sokol handles.
- Preserve app update/time/input separately from the GPU frame. A native frame should wait the slot fence, acquire, record Scene Render to the slot's HDR RGBA16F target, record Post sampling that same image, submit with explicit semaphores/fence, then present.
- CPU scene/asset data must not own Vulkan handles. Split CPU decoding from GPU upload, and keep LUT images device-lifetime while HDR targets remain per frame slot.
- Read `docs/NATIVE_BACKEND_MIGRATION_MAP.md` before editing the imported runtime.
