# Knowledge Base — Purple Hole Wallpapers

Updated: 2026-11-29

This file is the curated technical knowledge map for AI-assisted development. It is intentionally not a mirror of entire upstream documentation sites. Prefer the linked primary sources and the project-specific rules in `AGENTS.md` and `.agents/skills/`.

## 1. Project identity and visual target

Purple Hole Wallpapers is a dedicated X11 wallpaper renderer for one fixed scene: GARGANTUA-Δ9.

The native renderer-window baseline captured on 2026-11-29 (1920×1080 RGBA) shows:
- a dark starfield with sparse bright stars and subtle colored streaks;
- a black central singularity;
- a bright asymmetric accretion disk, primarily violet, magenta, cyan and white;
- lensing and atmospheric glow around the black hole;
- chromatic aberration, glitch slices, grain and post-process shading.

The image is a visual acceptance reference, not a license to redesign the shader. The screenshot was captured from the `linux-wallpaperengine` X11 window (`lwe-desktop HDMI-A-0 6557`) rather than the root desktop; launch arguments and matching runtime log are still pending. Preserve the existing composition and shader mathematics during the Vulkan API port. A later visual redesign must be a separate, explicit task.

The scene has two fixed fullscreen passes:
1. Raymarch fragment shader generates the scene into a floating-point intermediate image.
2. Post fragment shader samples that image and produces the final display image.

There is no audio now or in the future. Do not add sound files, audio libraries, APIs, settings, abstractions or roadmap items.

## 2. Source-of-truth hierarchy

When sources disagree, use this order:

1. Current repository source code and tests.
2. `AGENTS.md` and the relevant project-local skill under `.agents/skills/`.
3. `docs/DEVELOPMENT_PLAN.md` and `docs/CHAT_HANDOFF.md`.
4. Official API documentation and specifications linked below.
5. External Agent Skills and community examples.
6. General model knowledge.

Never let a generic skill override a project-specific invariant. Verify all API details against the official version/specification used by the build.

## 3. Vulkan and GPU programming

### Essential references

- [Vulkan Specification and Registry](https://registry.khronos.org/vulkan/) — normative API behavior, valid usage, extensions and formats.
- [Khronos Vulkan Guide](https://docs.vulkan.org/guide/latest/) — practical explanations and examples.
- [Khronos Vulkan Tutorial](https://docs.vulkan.org/tutorial/latest/00_Introduction.html) — useful learning sequence; note that its current edition targets newer Vulkan concepts (Vulkan 1.4, dynamic rendering, timeline semaphores, Slang and Vulkan-Hpp). Do not copy its code blindly into this project's Vulkan 1.2 baseline.
- [Vulkan SPIR-V guide](https://docs.vulkan.org/guide/latest/what_is_spirv.html) — shader modules and compiler toolchain.
- [Vulkan synchronization examples](https://docs.vulkan.org/guide/latest/synchronization_examples.html) — barrier and dependency examples. Check whether each example uses synchronization2 or legacy synchronization before adopting it.
- [Vulkan render pass specification](https://docs.vulkan.org/spec/latest/chapters/renderpass.html) — attachment and subpass semantics.
- [Vulkan resource specification](https://docs.vulkan.org/spec/latest/chapters/resources.html) — image usage, memory and image layouts.
- [Khronos validation layers](https://github.com/KhronosGroup/Vulkan-ValidationLayers) — diagnostics for invalid API usage.
- [Vulkan tools](https://www.vulkan.org/tools) — validation, shader and diagnostic utilities.

### Project-specific Vulkan invariants

- Vulkan 1.2 baseline through native Xlib surface; do not make Vulkan 1.3/1.4 features mandatory without a deliberate architecture decision.
- Sokol App/GFX is not part of the target runtime.
- First implementation uses traditional `VkRenderPass` / `VkFramebuffer`.
- One graphics/present queue path must be verified against the actual Xlib surface.
- Raymarch target: `VK_FORMAT_R16G16B16A16_SFLOAT` if both color-attachment and sampled-image format features are supported.
- Do not silently downgrade HDR to RGBA8. Check RGBA32F as a fallback and report unsupported formats clearly.
- Two frames in flight; each frame slot owns its own intermediate raymarch target.
- Keep image layouts, barriers, fences, semaphores and destruction order explicit.
- Enable Khronos validation layers in debug runs when available.
- Measure raymarch and post passes independently with GPU timestamps before optimizing.

### GPU memory allocation

VMA is not currently selected for the target runtime. The scene uses a small, fixed resource set; begin with explicit allocation and add an allocator dependency only if needed.

- [AMD GPUOpen — Vulkan Memory Allocator](https://gpuopen.com/vulkan-memory-allocator/) — official project page and releases.
- [VMA Quick Start](https://gpuopen-librariesandsdks.github.io/VulkanMemoryAllocator/html/quick_start.html) — allocator lifetime and initialization order.
- [VMA FAQ](https://gpuopen-librariesandsdks.github.io/VulkanMemoryAllocator/html/faq.html) — allocation strategy and common questions.

VMA is a memory-allocation helper, not a renderer abstraction. It does not remove responsibility for image layouts, synchronization, descriptors or resource lifetime. It is not selected for the initial target renderer; re-evaluate only if explicit allocation becomes a demonstrated maintenance burden.

## 3A. Sokol Vulkan assessment (reviewed 2026-11-29)

The upstream engine at `dbc43d6447609a8845817fe0d5fb5bc473bee625` pins Sokol dependency `662761bc242382216f8d508cde3d5ee317cc34f3` (2026-08-17).

Evidence from Sokol's own project:

- The current [Sokol README](https://github.com/floooh/sokol#core-libraries) still labels Vulkan in `sokol_gfx.h` as experimental.
- The [`sokol_app.h` platform matrix](https://github.com/floooh/sokol/blob/master/sokol_app.h) lists Linux+Vulkan as supported, but its footnote calls Vulkan highly experimental, identifies serious frame-pacing issues specifically on Windows+NVIDIA with FIFO presentation, and says swap interval is not supported on Vulkan.
- The pinned Sokol revision also contains these caveats. They do **not** prove that RADV/NAVI10 has the cited Windows+NVIDIA frame-pacing bug; do not attribute that particular defect to the user's AMD GPU without a local reproduction.
- The pinned upstream `linux-wallpaperengine` also links `slang-compiler` and `slang-rt`. Its `shader_backend.cpp` calls `compile_spirv_impl`, and `shader_slang_compile.cpp` creates Slang sessions, loads shader source strings and emits SPIR-V at runtime. The target scene has only four fixed shader stages, so build-time glslang compilation avoids carrying this runtime compiler and shader-cache path into the application. Sources: [upstream xmake.lua](https://github.com/AzPepoze/linux-wallpaperengine/blob/dbc43d6447609a8845817fe0d5fb5bc473bee625/xmake.lua), [shader_backend.cpp](https://github.com/AzPepoze/linux-wallpaperengine/blob/dbc43d6447609a8845817fe0d5fb5bc473bee625/src/shared/graphics/shader/shader_backend.cpp), [shader_slang_compile.cpp](https://github.com/AzPepoze/linux-wallpaperengine/blob/dbc43d6447609a8845817fe0d5fb5bc473bee625/src/shared/graphics/shader/shader_slang_compile.cpp).
- [Issue #1542](https://github.com/floooh/sokol/issues/1542) lists missing HDR swapchain/framebuffer support for Linux+Vulkan. This concerns HDR display/swapchain output. It is distinct from an offscreen RGBA16F image sampled by the post pass. The GARGANTUA-Δ9 target is SDR output with an HDR intermediate image, so this issue is a limitation to know about, not proof that the required offscreen target cannot work.
- [Issue #1391](https://github.com/floooh/sokol/issues/1391) records further Vulkan backend work, including barrier handling, allocator integration, multiple swapchain passes and native resource injection. It is an open TODO list, not a bug report for this particular scene.

**Project decision:** use native Vulkan 1.2 + Xlib for the target runtime. The reason is the fixed, very small renderer scope and the need for explicit control over presentation, frame pacing, image formats and synchronization, not a claim that Sokol cannot run Vulkan on Linux. Keep Sokol in the upstream ancestry/reference history only; do not link Sokol App/GFX into the target executable. Reconsider only if a measured native-Vulkan implementation cost/defect outweighs the known Sokol limitations on the actual RX 5600 XT / RADV system.

## 4. Shader language and SPIR-V toolchain

### Essential references

- [Khronos glslang](https://github.com/KhronosGroup/glslang) — reference GLSL front end and SPIR-V generator.
- [glslangValidator documentation](https://github.com/KhronosGroup/glslang/blob/main/README.md) — command-line compiler usage.
- [SPIRV-Tools](https://github.com/KhronosGroup/SPIRV-Tools) — validation, disassembly and optimization tools.
- [SPIR-V Guide](https://github.com/KhronosGroup/SPIRV-Guide) — SPIR-V concepts and capabilities.
- [GLSL specification](https://github.com/KhronosGroup/GLSL) — language specification.
- [Vulkan shader interface guide](https://docs.vulkan.org/guide/latest/shader_memory_layout.html) — memory layout and interface considerations.

### Project shader rules

- Compile shaders at build time with glslangValidator; runtime Slang or other shader compilation is out of scope.
- Validate generated modules with `spirv-val --target-env vulkan1.2`.
- Port the four original stages explicitly to Vulkan GLSL 450.
- Preserve shader mathematics and visual output; keep API conversion separate from artistic changes.
- Use explicit input/output locations, descriptor set/binding declarations and typed UBOs.
- Treat `std140` as a binary interface: verify C++ offsets/alignment with `alignas`, `offsetof` and `static_assert`.
- Do not assume `glm::vec3` has the layout required by std140.
- Preserve the original `uRes = output_resolution × 0.55` behavior initially for both passes. Change only after screenshot comparison demonstrates the intended correction.
- The post shader applies gamma encoding. Avoid double gamma through an sRGB attachment.
- Check UV orientation and Vulkan viewport conventions with a diagnostic gradient before judging the full scene.

## 5. X11 desktop integration

### Essential references

- [X.Org documentation portal](https://www.x.org/Documentation/) — primary X11 documentation index.
- [Xlib manual](https://www.x.org/docs/X11/xlib.pdf) — windows, properties, events and event loop.
- [EWMH specification](https://specifications.freedesktop.org/wm/latest-single/) — desktop window type, stacking, sticky state, maximization and active-window properties.
- [XRandR library](https://gitlab.freedesktop.org/xorg/lib/libxrandr) — output enumeration and monitor geometry.
- [XInput2 protocol specification](https://www.x.org/docs/Xi/proto.pdf) — raw input events.
- [XISelectEvents manual](https://man.archlinux.org/man/extra/libxi/XISelectEvents.3.en) — event selection.
- [Xlib reference pages](https://www.x.org/releases/current/doc/libX11/libX11/libX11.html) — API reference.

### Project-specific X11 invariants

- X11 only for the first version; no Wayland compatibility layer.
- Use Xlib, XRandR and XInput2 directly; do not add SDL or Sokol solely for window creation.
- One process owns one selected RandR output.
- Create an EWMH desktop-type window and set the intended BELOW/STICKY/SKIP_TASKBAR/SKIP_PAGER states before mapping.
- Test actual behavior on Cinnamon; EWMH is a protocol contract with the window manager, not a guarantee of identical desktop behavior.
- Obtain pointer position without grabbing it.
- Global click pulse uses XI2 raw button events if supported; never grab pointer/keyboard.
- Pause only when the active window has both `_NET_WM_STATE_MAXIMIZED_HORZ` and `_NET_WM_STATE_MAXIMIZED_VERT`. Do not substitute fullscreen detection.
- Resume with a reset frame clock to prevent a large `dt`.

## 6. Build system, C++ and testing

- [CMake tutorial](https://cmake.org/cmake/help/latest/guide/tutorial/index.html) — target-based build structure, dependencies and tests.
- [CMake buildsystem manual](https://cmake.org/cmake/help/latest/manual/cmake-buildsystem.7.html) — target properties and usage requirements.
- [C++ Core Guidelines](https://isocpp.github.io/CppCoreGuidelines/CppCoreGuidelines) — ownership, RAII and resource safety. Apply selectively; do not create framework layers for a small fixed application.
- [CTest documentation](https://cmake.org/cmake/help/latest/manual/ctest.1.html) — general test registration reference only; CTest is not a selected build-system dependency.
- [GoogleTest primer](https://google.github.io/googletest/primer.html) — reference only; the project may use tiny standalone tests instead of adding a framework.
- [RenderDoc documentation](https://renderdoc.org/docs/) — optional frame capture and inspection.
- [AMD Radeon GPU Analyzer](https://gpuopen.com/rga/) — optional shader ISA/performance inspection for AMD GPUs.

Build-time dependencies and runtime dependencies must be documented separately. A developer tool such as `glslangValidator` or `spirv-val` should not become a runtime dependency.

## 7. Agent Skills and discovery catalogs

Agent Skills are instructions for an AI agent, not runtime libraries and not authoritative API specifications. A skill should be loaded only when its scope matches the task.

### Catalogs reviewed

- [skills.sh](https://skills.sh/) — searchable index of Agent Skills from public repositories. Use it to discover candidates; inspect the original repository, license, maintenance and full skill contents before adoption.
- [Agent Skills specification](https://agentskills.io/) — portable `SKILL.md` structure and conventions.
- [awesome-gamedev-agent-skills](https://github.com/gamedev-skills/awesome-gamedev-agent-skills) — includes the engine-neutral `shader-programming` skill. Useful for general shader concepts, but not a Vulkan API or GLSL 450 authority.
- [j4flmao/agent-skills](https://github.com/j4flmao/agent-skills) — broad collection of 641 skills at the time checked; includes a Vulkan skill. Its public catalog overview is useful for discovery, but the project should inspect the complete skill and its references before copying or relying on it.
- [NVIDIA Agent Skills](https://docs.nvidia.com/skills) — official catalog, but most listed workflows (CUDA, Omniverse, robotics, AI) are outside this renderer's scope.

### Skills kept in this repository

- `.agents/skills/project-workflow/SKILL.md` — planning, GitHub changes, verification and handoff.
- `.agents/skills/x11-desktop-wallpaper/SKILL.md` — Xlib, EWMH, XRandR, XI2 and pause behavior.
- `.agents/skills/vulkan-x11-renderer/SKILL.md` — Vulkan lifecycle, frame resources, HDR and synchronization.
- `.agents/skills/shader-porting/SKILL.md` — GLSL conversion, SPIR-V, UBO layouts and visual checks.

These local skills are deliberately authored around this repository. Do not replace them with a generic skill unless the replacement has been inspected and provides concrete additional value.

### Adoption checklist for any new skill

1. Read the entire `SKILL.md` and every referenced local file.
2. Confirm that its APIs and versions match this project's Vulkan 1.2 / X11 / C++20 baseline.
3. Identify the license and whether copying is permitted.
4. Remove irrelevant engine-specific or audio guidance.
5. Keep only instructions that add verified value beyond `AGENTS.md` and the existing local skills.
6. Record provenance and review date in this file.

## 8. Suggested reading order for a new AI chat

1. `AGENTS.md`
2. `docs/CHAT_HANDOFF.md`
3. Relevant section of `docs/DEVELOPMENT_PLAN.md`
4. Relevant local skill under `.agents/skills/`
5. The official references for the exact API currently being changed
6. Source code and tests

Do not load every external skill or the entire Vulkan specification into context at once. Load only the subsystem-specific material needed for the current stage.
