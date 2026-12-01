# Native runtime and backend migration map — GARGANTUA-Δ9

Status checked 2026-12-01 against live GitHub: integration base HEAD `8d1e70afa945bb88433710129db0fe86a874303d`; PR #5 code-bearing review checkpoint `3621abe1bb4312d75e0d89b702d544dfdd86b664`; subsequent commits refresh project documentation. PR #5 is open/Draft and based directly on integration. The feature branch contains native C++ LUT readers, Vulkan 1D upload, two-frame descriptors/UBOs, per-frame HDR RGBA16F Scene targets, Post descriptors, an opt-in analytic Scene→HDR→Post path and per-pass GPU timestamp queries. On the RX 5600 XT, the timestamp harness loaded generated GARG1DLT/GARG1DMT benchmark files and completed a 12-variant sweep plus focused three-repeat retest under Synchronization Validation, all with zero reported validation errors/warnings. The last confirmed code-bearing CI checkpoint [#46697266510](https://github.com/Modiknemalama/purple-hole-wallpapers/actions/runs/46697266510) passed; it predates the latest background/starfield source changes. The current branch adds bent-background direction selection and ports the active legacy starfield into the analytic Scene shader, with Python regression and production-shader CI compile gates. Updated-head CI and RX 5600 XT visual verification are not yet confirmed. Production main-application integration, shader/CPU numerical equivalence, screenshots/visual acceptance and full main-target build remain pending.

## 1. Source identity and local/remote distinction

- Pinned source: AzPepoze/linux-wallpaperengine at commit `dbc43d6447609a8845817fe0d5fb5bc473bee625`. Its Git tree contains 555 entries, including the C++20 source tree, `xmake.lua`, tests, utils and third_party.
- The import added 497 upstream files through Git merge `b2cc18fec415a054c7aced032fa503cf2ba583a8`; the imported C++20/xmake tree is published on `integration/upstream-azpepoze-dbc43d6`.
- Analytic lensing/disk prototype merge: `58efff82d7360cab01fd3e86f5e2c1b7019f6707`.
- The default `main` branch remains a separate older docs/scene-preparation line. Do not infer the contents of the integration branch from `main`.
- `work/native-lut-binary-loader` is a review branch based directly on integration; PR #5 is open/draft and must not be assumed merged.
- `~/src/linux-wallpaperengine` is a separate checkout and is not an authoritative substitute for `~/src/purple-hole-wallpapers`. The local target clone's branch, HEAD and dirty state must be checked before local commands.

## 2. Architectural principle

Preserve useful application, scene, CPU asset and platform logic from the imported project. Replace its graphics/window lifecycle and Sokol rendering backend with a purpose-built native runtime inside that same imported project.

The target is not a port of the generic Sokol renderer to another abstraction. It is a small direct Vulkan backend for one fixed scene:

```
Xlib/XRandR host + application controller
                 |
       Vulkan 1.2 context/device
                 |
        swapchain + frame slots
                 |
  Scene Render -> HDR RGBA16F target
                 |
      separate Post-processing
                 |
            Presentation
```

Runtime shader compilation is excluded. GLSL 450 is compiled to SPIR-V at build time; the application loads SPIR-V binaries.

## 3. Verified dependency graph in the pinned source

### Application shell and frame loop

| File | What is actually there | Target treatment |
|---|---|---|
| `src/app/main.cpp` | CLI parsing, logging, signal setup, asset-root setup, shared asset initialization, wallpaper initialization and cleanup; also `sokol_main`, `sapp_desc`, `sg_setup`, Sokol callbacks and audio setup/shutdown. | Preserve useful CLI/config/logging/signal and app initialization policy. Replace the Sokol-provided window/callback lifecycle with an Xlib-owned window/event loop and native Vulkan startup/shutdown. Remove audio entirely. |
| `src/app/frame_loop.cpp/.h` | Scene update, controls, timing, pointer/input forwarding and frame orchestration; also `sapp_event`, `sg_begin_pass`, `sg_end_pass`, `sg_commit` and Sokol presentation. It also updates audio/video paths. | Split CPU update/orchestration from GPU submission. Preserve useful time/input/scene update pieces; remove audio/video paths and replace the pass/submit/present tail with the two native Vulkan passes. Translate Xlib events into a small typed input state rather than keeping `sapp_event`. |
| `src/app/cli_args.*`, `cli_options.*`, `identity.*`, `signals.*`, logger/frame-rate/phase-timer utilities | Mostly application-level code rather than graphics implementation. | Reuse after include and option audit; remove options belonging to deleted universal features. |

### X11 window and output handling

| File | Verified behavior | Target treatment |
|---|---|---|
| `src/app/platform/x11_desktop/x11_desktop.cpp` | Uses `XOpenDisplay`, `XRRGetMonitors`, `XQueryPointer`, window-property reads, EWMH desktop/skip-taskbar/above/below state and move/resize. Finds an already-existing window by title. | Reuse/adjust monitor lookup, output geometry, pointer and EWMH operations. |
| `src/app/platform/x11_desktop/x11_desktop_loader.cpp/.h` | Loads an `x11` shared plugin and calls its functions through the generic plugin ABI. | Remove plugin indirection for the fixed X11 target; call the retained platform helpers from the native host. |
| `xmake.lua` target `x11` | Builds the helper as a shared library and links X11/Xrandr. | Fold only required source into the application target and keep X11/Xrandr system links. |

Important boundary: this X11 helper does **not** create the application window, run the primary X event loop, create `VkSurfaceKHR` or own presentation. In the pinned upstream, Sokol App creates/owns the window; the X11 plugin later finds it by title. The target must create and own its window with Xlib, select the output through XRandR, and create the Vulkan Xlib surface from that same Display/Window.

### Vulkan device enumeration is not a renderer

| File | Verified behavior | Target treatment |
|---|---|---|
| `src/shared/graphics/backend/gpu_device_manager.cpp/.h` | Creates a Vulkan 1.2 `VkInstance`, enumerates `VkPhysicalDevice` handles and properties/UUID/PCI identity; also probes DRM render nodes and VA-API. | Reuse the GPU-selection logic selectively, but merge enumeration into the single target-owned Vulkan context. Do not retain a second independent Vulkan instance. |
| Missing in this manager | No logical `VkDevice`, graphics/present queue selection for a surface, `VkSurfaceKHR`, `VK_KHR_swapchain`, swapchain, command pools/buffers, semaphores/fences, image views, render passes, framebuffers, descriptors or rendering pipelines. | These are real target implementation responsibilities, not already-provided functionality. |

A `VkPhysicalDevice` is associated with the `VkInstance` that enumerated it. Therefore the target should create one instance with the required surface/Xlib extensions, enumerate devices through it, check queue-family presentation support against its surface, then create the logical device and queues. Do not initialize the old singleton manager first and attempt to pass its device handle into a different renderer instance.

### Sokol graphics boundary

| File/group | Verified coupling | Target treatment |
|---|---|---|
| `src/shared/graphics/backend/surface.cpp/.h` | `SurfaceProvider` exposes Sokol `sg_environment`/`sg_swapchain`; fallback calls `sapp_*`/`sglue_*`. | Replace with Xlib window extent/event state and native Vulkan surface/swapchain access. |
| `src/shared/graphics/render.h`, `render_init.cpp`, `render.cpp`, `pipeline_variants.*`, `gfx_resource.h` | Renderer structures own `sg_pipeline`, `sg_buffer`, `sg_image`, `sg_view`, `sg_sampler`; initialization calls `sg_make_*`. | Replace the generic renderer boundary with a small set of typed Vulkan owners for the fixed Scene Render, Post pass, HDR target and required resources. Do not port the entire sprite/mesh/effect framework just to preserve file structure. |
| `src/shared/core/engine_context.h` | Shared context contains `sg_pass_action` and `renderer_t`; this leaks backend types into app/scene state. | Remove backend objects from shared scene/application state. Keep typed scene values, time, camera, input and configuration separate from Vulkan handles. |
| `src/wallpaper/2d/scene_2d.cpp/.h` | `Scene2DRuntime` creates Sokol images/views for scene targets, chooses Sokol pixel formats, begins/ends Sokol passes, sets viewport/scissor and invokes `renderer_present`. | This is an existing Sokol renderer implementation, not a backend-neutral scene model. Extract genuinely reusable scene/update/camera logic; do not assume the whole 2D runtime can survive unchanged. The fixed-scene target may use a much smaller typed SceneState. |
| `src/wallpaper/2d/layers/image/image_layer_draw.cpp`, `image_layer.h`, `layers/*` | Image layers own Sokol image/view/buffer and effect-chain target handles and issue generic layer draw calls. | Retain only scene behavior/assets actually required by GARGANTUA. Remove unused generic layers/effect chains after callsite audit. |

Sokol is an application/window abstraction in `main.cpp` (`sokol_app`) and a graphics/resource/pass abstraction throughout the renderer and scene code (`sokol_gfx`). These are distinct seams and should be removed in a controlled order. The target does not keep Sokol for window creation while adding a parallel Vulkan renderer.

### Shader compilation: Slang is runtime, not the target build path

- `src/shared/graphics/shader/shader_backend.cpp` invokes `compileStage(SlangStage, ...)` and `compile_spirv_impl`, then creates Sokol shader objects.
- `src/shared/graphics/shader/shader_slang_compile.cpp` calls `slang_createGlobalSession2`, creates Slang sessions, loads source modules, resolves/links entry points and emits SPIR-V during runtime shader preparation.
- `xmake.lua` declares `/usr/include/shader-slang` and links `slang-compiler` and `slang-rt` into the upstream application.
- `shader_vulkan_source.cpp` rewrites source/bindings for the Slang Vulkan path; that conversion does not make the target a direct Vulkan/GLSL build pipeline.

For GARGANTUA, remove this runtime compiler path after the native pipelines consume build-generated SPIR-V. Use `glslangValidator -V --target-env vulkan1.2` and `spirv-val --target-env vulkan1.2` in xmake/CI. Do not retain Slang simply because the old Sokol backend uses it to produce SPIR-V.

### Asset and scene data: split CPU work from GPU upload

| Existing code | Backend coupling | Reuse boundary |
|---|---|---|
| `src/shared/assets/providers/*`, `IAssetProvider`, `src/shared/core/vfs.*` | Path resolution, package mount and file access are mostly CPU/filesystem logic. | Reuse only the provider/filesystem behavior required by the local scene. PKG/VFS is not mandatory if all scene assets are direct local files. |
| `src/shared/assets/decoded_image.h`, `tex_decoder.*`, `texture_decode_cache.*`, `texture_resize.*` | CPU-side decoded pixels, texture metadata and resize/cache operations. | Reuse if actual scene asset formats need them; test independently from Vulkan. |
| `src/shared/assets/asset_manager.*` | Combines CPU path resolution/decode/cache with Sokol pixel formats, `sg_make_image`, `sg_update_image`, video textures and audio streams. | Split the CPU asset repository/decoder from a Vulkan texture uploader. Do not pass `sg_image` through the target scene state. Exclude video/audio. |
| `src/wallpaper/2d/scene_builder.cpp`, parser/document types | Much of parsing and staged scene construction is CPU-side; some helpers query/create Sokol views and image metadata. | Preserve pure parsing/data transformations where needed; separate/remove GPU view creation. Do not retain the generic layer graph unless the fixed scene actually depends on it. |

### Scene behavior versus universal runtime

Potentially useful CPU-side pieces include camera paths, animation curves, math, scene parameter parsing, user-property conversion, timing and input state. They are candidates for reuse only after checking the exact local scene behavior. The generic SceneScript/QuickJS runtime, arbitrary wallpaper/project loader, audio/video, model/particle/text/sound layers, transitions, web and plugin manager are not target requirements by default. Port the small scene-specific behavior to typed C++ rather than keeping a scripting engine without a demonstrated need.

## 4. Target ownership graph

```
ApplicationController
  ├─ CLI / logger / signals / frame clock
  ├─ SceneState (camera, time, input, typed parameters)
  ├─ CPU AssetRepository (only required providers/decoders)
  └─ XlibHost (Display, Window, events, XRandR output)
       └─ VulkanContext (one VkInstance + VkSurfaceKHR
            + physical/logical device + queues)
            ├─ Swapchain + presentation
            ├─ FrameSlot[2]
            │    ├─ command buffer + acquire/render semaphores + fence
            │    └─ one HDR RGBA16F Scene Render image/view/framebuffer
            ├─ LUT resources (device-lifetime 1D images/views/sampler)
            ├─ Scene descriptor sets + per-frame UBOs
            ├─ SceneRenderPipeline (GLSL 450 SPIR-V)
            └─ PostPipeline (samples the matching frame-slot HDR target)
```

The CPU side should not own Vulkan handles. `VulkanContext` owns the instance/device/queues; resource owners hold images/buffers/views/pipelines and destroy them in reverse dependency order. A single transmittance value remains continuous across all analytic quadrature nodes and both broken-ray legs.

## 5. Dependency decisions — preliminary, evidence-led

| Dependency/area | Target decision | Notes |
|---|---|---|
| C++20, xmake | Keep initially | Do not combine renderer replacement with a build-system migration. Replace broad source globs with explicit target source lists as subsystems are removed. |
| Sokol App/GFX | Replace completely | No Sokol in the target application/window/graphics path. |
| Slang compiler/runtime | Remove completely | Use build-time glslang + SPIR-V validation; no runtime shader compiler. |
| Vulkan headers/loader | Keep | Direct Vulkan 1.2 runtime. |
| Xlib + XRandR | Keep | Native window/event loop, output geometry and selection. |
| XInput2 (`Xi`) | Conditional | Only if a global click-pulse requirement remains; current X11 pointer helper uses `XQueryPointer`, not XInput2. |
| `linmath.h` | Conditional keep | Reuse if current scene/camera math uses it and it does not force graphics dependencies. |
| `cjson` | Conditional keep | Keep only if selected scene/project files are parsed by existing cJSON-based code. |
| `lz4` | Conditional keep | Needed only if retained `.tex` decoding uses it. |
| `stb` | Conditional keep | Needed only for retained raster decoding/metadata paths. |
| `pthread` | Conditional keep | Keep if the selected task pool/worker decode remains. |
| `miniaudio`, WAV/audio | Remove | No audio now or in the future. |
| FFmpeg, swscale/swresample, VA-API | Remove | No video path in the fixed scene. |
| libdrm/VA-API probing | Remove unless a proven GPU-selection requirement remains | Device/queue selection belongs to the target Vulkan instance; do not retain video decode probes by default. |
| QuickJS | Remove after SceneScript behavior is ported | Replace the handful of needed scene callbacks with typed C++. |
| Qt/WebEngine, Wayland, MPRIS, web/devtools | Remove | Outside the X11 single-scene runtime. |
| Generic layer/effect/plugin runtime | Remove selectively | First prove the fixed scene no longer uses each code path. |
| VMA, vk-bootstrap, Volk, Vulkan-Hpp, SDL/GLFW | Do not add | Direct Vulkan/Xlib is the requirement; add only for demonstrated complexity. |

This table is a decision map, not proof that each package has already been removed. The exact imported local tree, include/call graph and baseline build must be checked before code deletion.

## 6. Ordered migration plan

1. Before local work, inspect `git status --short --branch`, `git fetch origin`, branch tracking and graph. Never clean/reset or assume the local clone follows GitHub.
2. The PR #5 CPU LUT data path and Vulkan 1D upload owner passed CI and target-device validation on RX 5600 XT. The timestamp benchmark additionally loads generated benchmark-profile GARG1DLT/GARG1DMT binary files through the native readers and samples them in the diagnostic shader under Synchronization Validation.
3. The fixed descriptor contract is implemented and target-tested: set 0 binding 0 per-frame SceneRenderUniforms UBO; binding 1 deflection sampler1D; binding 2 disk-material sampler1D. Two sets and two persistently mapped UBOs match the two frame slots; both UBOs were updated.
4. The diagnostic graphics pipeline binds the per-frame descriptor sets and samples both LUTs. Its earlier false-color run presented 608 frames in 10 seconds without validation messages.
5. `VulkanSceneRenderTargets` owns two RGBA16F per-frame images/views/framebuffers at 55% even-rounded resolution. The Scene render pass ends in `SHADER_READ_ONLY_OPTIMAL`.
6. `VulkanPostDescriptors` and the presenter two-pass path bind each slot's HDR target to a matching Post descriptor set, then run a separate tone-map/sRGB shader to the acquired swapchain image in one command buffer.
7. `scene_analytic.frag` + `analytic_disk_quadrature.glsl` are connected to that path. The target GPU timestamp harness loads generated benchmark-profile GARG1DLT/GARG1DMT files, executes Scene→HDR→Post and records separate pass timings under Synchronization Validation. The closest-point ray bend remains approximate and GPU/CPU numerical agreement is unverified. A later source update routes lensed background lookup through the bent outgoing direction and ports the active legacy multi-scale starfield; updated-head compilation, tests and RX 5600 XT visual verification remain pending.
8. Fence-safe Scene/Post timestamp queries are implemented and measured on the RX 5600 XT. Preserve these as diagnostic baselines; `spatial27` is synthetic and the current Scene shader is not final visual acceptance.
9. Verify the bent-background direction and active starfield on the RX 5600 XT with fixed camera/phase captures; then compare the actual GLSL quadrature with CPU references on adversarial rays.
10. Repeat Scene GPU timings because existing measurements predate the starfield port. Capture deterministic RX 5600 XT images, perform analytic-vs-legacy visual A/B and choose Scene scale only after thin-detail/aliasing review.
11. Integrate the native Xlib/Vulkan owners, production LUT asset path and typed SceneState into `main.cpp`; add a complete main-application build/run CI gate before pruning Sokol/Slang/audio and other generic runtime dependencies.

## 7. Safe access to the existing local tree

Use the remote feature branch/PR as the review surface. To run target-GPU checks, the user must safely fetch/switch the local `~/src/purple-hole-wallpapers` checkout after checking its dirty state. Preserve uncommitted changes and do not reset/clean it. The separate `~/src/linux-wallpaperengine` checkout is not the target repo.
