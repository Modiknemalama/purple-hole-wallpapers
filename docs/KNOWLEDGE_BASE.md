# Knowledge Base — Purple Hole Wallpapers

Updated: 2026-11-29

Curated technical knowledge map for AI-assisted work on the single-scene fork. This is not a substitute for API specifications. Read AGENTS.md, the current handoff and the relevant local skill before editing.

## 1. Project identity and verified state

Current integration plan and dependency policy: [UPSTREAM_FORK.md](UPSTREAM_FORK.md) and [DEPENDENCY_AUDIT.md](DEPENDENCY_AUDIT.md). The pinned upstream tree was last documented as imported into the user's local branch integration/upstream-azpepoze-dbc43d6 (merge b2cc18fec415a054c7aced032fa503cf2ba583a8); that branch was not published. The public GitHub main and the analytic prototype branch still do not contain the imported engine src/, xmake.lua or full third_party/ tree. Re-check the user's local branch before runtime integration.

Purple Hole Wallpapers is a specialized fork of linux-wallpaperengine for one fixed scene: GARGANTUA-Δ9. It is not an unrelated launcher and not a general Wallpaper Engine runtime.

- Scene source: Gargantua-Delta9 PR #1, head commit 34bac7b1662ef22ba31f9f7e76cb706983fb34d7.
- Upstream engine reference: AzPepoze/linux-wallpaperengine, pinned analysis commit dbc43d6447609a8845817fe0d5fb5bc473bee625.
- PR #1 contains scene-specific changes, launcher and a small set of patches; it is not the complete engine source tree.
- The public remote tree does not prove that the local upstream import is present. Check the actual working branch for src/app/main.cpp, xmake.lua, third_party/, .gitmodules and preserved license/notices before claiming the fork is buildable. COPYING.linux-wallpaperengine alone is not proof of source import.
- No native renderer has been implemented or built yet.
- An X11 renderer-window XID was observed with xwininfo (1920×1080), but the ImageMagick window capture has not yet been confirmed. The user-provided 1919×1041 image is a visual reference, not a verified native baseline.

## 2. Non-negotiable constraints

- One scene only: GARGANTUA-Δ9.
- No audio now or in the future: no WAV, miniaudio, audio APIs, controls, settings, abstractions or roadmap items.
- X11/Cinnamon is the initial platform. Do not add Wayland or cross-platform windowing frameworks without an explicit decision.
- Native Vulkan 1.2 + Xlib is the target graphics/window architecture.
- Sokol App/GFX is not part of the final runtime.
- No runtime Slang compiler. Compile the fixed shader set to SPIR-V at build time.
- Keep xmake initially; do not combine build-system migration with renderer replacement.
- Do not add VMA, vk-bootstrap, Volk, Vulkan-Hpp, SDL, GLFW, ImGui or render graph unless a demonstrated need justifies it.
- No PKG/VFS, QuickJS, arbitrary scene loader, video, web, MPRIS, generic layer types or transition framework.
- Preserve shader mathematics and scene behavior during the API port. Visual redesign is a separate task.
- Pause only when active window has both _NET_WM_STATE_MAXIMIZED_HORZ and _NET_WM_STATE_MAXIMIZED_VERT; fullscreen alone is not equivalent.

## 3. Selected target architecture

### Platform
- Xlib owns the native desktop window and event loop.
- XRandR selects the output and provides geometry.
- EWMH desktop semantics: _NET_WM_WINDOW_TYPE_DESKTOP, _NET_WM_STATE_BELOW, STICKY, SKIP_TASKBAR and SKIP_PAGER.
- XInput2 raw button press is used only if needed for global click pulse; no pointer/keyboard grabs.
- Query pointer position and convert to selected-output local normalized coordinates.

### Renderer
- Vulkan 1.2 directly through Vulkan loader/headers.
- Xlib surface and one swapchain for the selected output.
- Two fixed full-screen passes only: Scene Render to RGBA16F intermediate color image at 0.55 output scale; post-process to acquired swapchain image. The old raymarch shader is a reference implementation; the approved target Scene Render uses 1D deflection LUT + analytic disk integration without runtime raymarching.
- Traditional render passes/framebuffers, explicit layouts and synchronization.
- Keep two frames in flight only if independent per-frame Scene Render targets are fenced correctly. Start simpler if required for bring-up.
- Post shader performs gamma encoding; avoid double encoding through an sRGB attachment.
- Confirm VK_FORMAT_R16G16B16A16_SFLOAT supports color-attachment and sampled-image usage on the selected GPU. Do not silently substitute RGBA8.

### Scene state
Port source SceneScript behavior to typed C++ state after extracting every uniform and timing rule. Preserve output scale 0.55, phase update/wrap, dt clamp, pointer normalization/smoothing, camera smoothing/limits, click pulse duration/decay, fixed composition offset/roll and every shader uniform default.

The original scene has four GLSL reference stages: raymarch vertex/fragment and post vertex/fragment. Convert the required fullscreen stages explicitly to Vulkan GLSL 450. The new analytic Scene Render fragment stage is a separate visual refactor; do not revive the old volume-march branch or bulk-regex convert.

## 4. Why native Vulkan, not Sokol

This is a project-specific decision, not a claim that Sokol cannot run Vulkan on Linux.

- Sokol's official README labels the Vulkan backend in sokol_gfx.h experimental.
- The sokol_app.h platform notes list Linux+Vulkan but qualify Vulkan support as highly experimental and describe presentation limitations. A specific frame-pacing issue mentioned there concerns Windows+NVIDIA; do not attribute it to RADV/NAVI10 without a local reproduction.
- The pinned upstream runtime uses Sokol and a Slang runtime compilation path. Our target has four fixed shader stages, so runtime shader compilation and a universal graphics abstraction add little value.
- Direct Vulkan gives this fixed renderer explicit control over surface formats, image usage, synchronization, present mode and frame pacing.
- The scene needs an RGBA16F offscreen intermediate image, not necessarily an HDR swapchain. The post shader outputs SDR.
- Sokol issue #1542 discusses HDR Linux/Vulkan swapchain limitations; it does not prove that Sokol cannot create/sample an RGBA16F offscreen image.
- Sokol issue #1391 is an open Vulkan TODO list, not proof of a defect on this GPU.

Primary evidence:
- https://github.com/floooh/sokol#core-libraries
- https://github.com/floooh/sokol/blob/master/sokol_app.h
- https://github.com/floooh/sokol/issues/1391
- https://github.com/floooh/sokol/issues/1542

Decision: native Vulkan 1.2 + Xlib for the target runtime. The reason is the fixed, small renderer scope and need for explicit control, not a claim that Sokol is universally unusable.

## 5. Build-time shaders and runtime boundary

Build-time developer tools:
- glslangValidator — GLSL to SPIR-V;
- spirv-val — validate SPIR-V for Vulkan 1.2.

Runtime:
- Vulkan loader/driver;
- X11 libraries actually used by the final target;
- no Slang compiler/runtime and no GLSL compiler.

Removing only slang-rt from linker settings is insufficient while retaining the old ShaderCompiler: upstream preprocessing, uniform reflection and Sokol binding construction are coupled. Replace the fixed-scene shader path with explicit Vulkan descriptor/pipeline layouts.

UBO contract:
- explicit std140-compatible layouts;
- alignas(16), packed vec4 groups and static_assert(offsetof(...));
- no C++ bool in GPU UBOs;
- set/binding 0 for pass-specific UBO; post pass binding 1 for combined image sampler, unless code review justifies another fixed layout.

## 6. Dependency discipline

Classify every dependency as build tool, direct runtime library, transitive runtime library, optional debug/test tool, or dependency to remove with its owning subsystem.

Do not infer removability from a package name alone. Trace xmake target declarations, source inclusion, includes, symbols, plugin registration, dynamic loading and runtime asset paths. Remove one subsystem in a focused change, then rebuild and smoke-test.

Start with direct Vulkan allocation. Add VMA only if allocation code becomes demonstrably complex or error-prone. Avoid helper libraries that duplicate a few lines of stable Xlib/Vulkan code.

## 7. Upstream provenance and licensing

- Keep a pinned upstream remote/ref and record the exact base commit.
- PR #1 is not a replacement for full upstream source.
- Before copying GPL-3.0 source, preserve applicable LICENSE/copyright notices and review distribution obligations.
- Preserve third-party licenses for every dependency or source file retained.
- Keep scene asset provenance distinct from engine source licensing; do not automatically label all scene assets GPL-3.0.
- Prefer Git ancestry or a documented source import that makes future upstream comparison reproducible.

## 8. Official technical references

### Vulkan
- https://registry.khronos.org/vulkan/
- https://docs.vulkan.org/guide/latest/
- https://docs.vulkan.org/refpages/latest/refpages/source/vkCreateXlibSurfaceKHR.html
- https://docs.vulkan.org/guide/latest/synchronization_examples.html
- https://docs.vulkan.org/guide/latest/what_is_spirv.html
- https://github.com/KhronosGroup/Vulkan-Samples

### Shader and SPIR-V
- https://github.com/KhronosGroup/glslang
- https://github.com/KhronosGroup/SPIRV-Tools
- https://github.com/KhronosGroup/SPIRV-Guide
- https://github.com/KhronosGroup/GLSL

### X11
- https://www.x.org/docs/X11/xlib.pdf
- https://specifications.freedesktop.org/wm/latest-single/
- https://www.x.org/docs/Xi/proto.pdf
- https://gitlab.freedesktop.org/xorg/lib/libxrandr

### Diagnostics and development
- https://renderdoc.org/
- https://gpuopen.com/rga/
- https://isocpp.github.io/CppCoreGuidelines/CppCoreGuidelines
- https://xmake.io/
- https://agentskills.io/

## 9. Local AI skills

Load only the skill relevant to the task:
- .agents/skills/project-workflow/SKILL.md — repository workflow and handoff;
- .agents/skills/x11-desktop-wallpaper/SKILL.md — Xlib, EWMH, XRandR, XI2;
- .agents/skills/vulkan-x11-renderer/SKILL.md — native Vulkan resources, frames and synchronization;
- .agents/skills/shader-porting/SKILL.md — fixed GLSL stages, SPIR-V and UBO ABI;
- .agents/skills/upstream-fork/SKILL.md — provenance, upstream import and dependency removal;
- .agents/skills/dependency-audit/SKILL.md — dependency tracing and removal checklist.

These are project instructions, not runtime dependencies and not replacements for official specifications.

## 8. Analytic lensing and disk thickness

The approved replacement for runtime raymarching is documented in docs/ANALYTIC_LENSING_DISK.md. A 1D impact-parameter LUT supplies a finite-observer Schwarzschild deflection angle; a two-segment bent-ray approximation then uses analytic annulus intersections. Disk vertical thickness is restored by integrating the Gaussian density analytically with an erf approximation and compositing via optical depth. This avoids skipping thin layers between ray steps and keeps the fixed two-pass HDR/post architecture.

The 1D table is not a full geodesic trajectory. It is an intentionally approximate first implementation; compare the lensed far-side disk against reference captures before deciding whether a 2D trajectory LUT is justified. Runtime raymarching is not the fallback for disk thickness.
