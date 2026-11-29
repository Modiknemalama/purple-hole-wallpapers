---
name: vulkan-x11-renderer
description: Implement and debug the fixed two-pass Vulkan renderer for Purple Hole Wallpapers.
---

# Vulkan X11 renderer skill

## Project-specific baseline

- C++20, Vulkan 1.2 baseline, Xlib surface.
- One X11 output per process.
- Two fixed passes only: raymarch to RGBA16F, post to swapchain.
- VMA for buffer/image allocations; pin an exact upstream version and retain its MIT license.
- Traditional VkRenderPass/VkFramebuffer for the first implementation.
- Two frames in flight, with one offscreen raymarch target per frame slot.
- No Sokol, SDL, render graph, generic resource manager or audio.

## Before changing code

1. Read docs/DEVELOPMENT_PLAN.md and docs/CHAT_HANDOFF.md.
2. Inspect current device, queue and surface selection code.
3. Identify the owner and destruction order for every Vulkan handle touched.
4. Confirm whether the change affects swapchain-dependent resources.

## Required initialization order

1. Xlib Display and desktop Window.
2. Vulkan instance with VK_KHR_surface and VK_KHR_xlib_surface.
3. VkSurfaceKHR using vkCreateXlibSurfaceKHR.
4. Physical device supporting graphics and present for that surface.
5. Logical device with VK_KHR_swapchain.
6. VMA allocator.
7. Swapchain and swapchain image views.
8. Render passes, descriptors, pipelines, frame resources.

Destroy in reverse dependency order. Do not destroy VkDevice before VMA allocator or resources allocated from it.

## Frame invariants

- Wait for the current frame-slot fence before updating its UBO or using its command buffer.
- Acquire a swapchain image; handle VK_ERROR_OUT_OF_DATE_KHR and VK_SUBOPTIMAL_KHR.
- Raymarch writes only to the current frame slot's RGBA16F target.
- Post samples that same frame slot's target.
- Submit with acquire semaphore wait and render-finished semaphore signal.
- Present the acquired swapchain image.
- Track which fence owns each swapchain image.
- Never overwrite an offscreen target that an earlier in-flight frame may still sample.

## Format requirements

Query vkGetPhysicalDeviceFormatProperties before pipeline creation. RGBA16F must support color attachment and sampled image usage. If unavailable, test RGBA32F. Do not silently fall back to RGBA8 because the raymarch shader produces HDR values above 1.

Post shader applies gamma encoding itself. Prefer a compatible UNORM swapchain format with nonlinear color space. Verify the actual chosen surface format; avoid double gamma.

## Synchronization and resize

- Use render pass attachment layouts/dependencies deliberately.
- Keep swapchain and offscreen image layouts explicit.
- Recreate swapchain-dependent images, framebuffers and descriptors after resize/out-of-date.
- Wait for GPU completion before destroying resources still referenced by submitted command buffers.
- Use device idle only for coarse lifecycle operations such as swapchain recreation/shutdown, not every frame.

## Diagnostics

- Enable VK_LAYER_KHRONOS_validation in debug builds when available.
- Log GPU name, driver, Vulkan API version, selected queue family, surface format, present mode and offscreen format.
- Use timestamp queries to measure raymarch and post independently.
- Treat validation errors and synchronization warnings as blockers, not noise.

## Keep the implementation small

Do not add vk-bootstrap, Volk, Vulkan-Hpp, VMA alternatives, descriptor indexing, dynamic rendering or a render graph unless a concrete requirement appears. A fixed renderer is easier to audit with explicit Vulkan objects.

## Primary references

- Vulkan specification: https://registry.khronos.org/vulkan/
- Xlib surface: https://docs.vulkan.org/refpages/latest/refpages/source/vkCreateXlibSurfaceKHR.html
- Vulkan rendering pipeline: https://docs.vulkan.org/tutorial/latest/Building_a_Simple_Engine/Engine_Architecture/05_rendering_pipeline.html
- VMA: https://gpuopen-librariesandsdks.github.io/VulkanMemoryAllocator/html/
