---
name: vulkan-x11-renderer
description: Maintain and specialize the upstream Sokol/Vulkan graphics path for the fixed two-pass GARGANTUA-Δ9 scene.
---

# Vulkan X11 renderer skill

## Project-specific baseline

- C++20 upstream fork; preserve xmake and Sokol app/GFX initially.
- Vulkan is accessed through the existing Sokol backend; do not build a parallel direct-Vulkan renderer.
- One X11 output per process for the target configuration.
- Two scene passes: raymarch to named RGBA16F target, then post to the existing presentation path.
- Preserve upstream resource ownership, synchronization, frame lifecycle and diagnostics.
- No audio, ever.

This skill is for scene-specific graphics work inside the upstream fork, not for implementing Vulkan instance/device/swapchain from scratch.

## Before changing code

1. Read docs/DEVELOPMENT_PLAN.md and docs/CHAT_HANDOFF.md.
2. Trace the existing Sokol/Vulkan path and identify the upstream module that owns the resource or pass.
3. Identify the owner and lifetime of every Sokol/Vulkan resource touched.
4. Confirm whether the change affects swapchain-dependent resources or scene target allocation.

## Scene graphics invariants

- Reuse the upstream graphics backend and frame lifecycle.
- Named HDR render target changes belong in the existing image/effect target allocation path.
- Keep RGBA16F scoped to the raymarch target where possible; do not make all ping-pong buffers HDR by default.
- Keep post-process output format and gamma behavior consistent with the source shader.
- Verify actual target format, dimensions, bindings and pass order through existing diagnostics.
- Never introduce a second command scheduler, frame-in-flight model or Vulkan resource manager.

## Backend changes

Only modify Vulkan backend internals when a concrete limitation or bug is demonstrated. Before doing so, trace the full Sokol backend call path and verify the corresponding Vulkan spec requirements. Do not copy standalone VkRenderPass/VkFramebuffer boilerplate into scene code.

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
