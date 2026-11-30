# Dependency audit — Purple Hole Wallpapers

Status: pinned upstream source tree was imported and merge-verified in the user's local integration branch `integration/upstream-azpepoze-dbc43d6` (merge commit `b2cc18fec415a054c7aced032fa503cf2ba583a8`). The branch is not pushed. This document contains a preliminary static xmake inventory and scene/shader review; the complete include/call graph, baseline build and binary dependency audit are still pending.

## Purpose

Reduce the universal linux-wallpaperengine runtime to the smallest reliable target for GARGANTUA-Δ9 without accidentally deleting shared code or leaving unnecessary transitive dependencies.

Never remove a library based only on its name. For every candidate, trace:
1. xmake target/source inclusion and build options;
2. direct and transitive includes;
3. symbols and link flags;
4. plugin registration and dynamic loading;
5. runtime call sites, CLI/config options and asset paths;
6. generated assets and packaging/install rules.

## Pinned upstream static build inventory

This is a read-only inspection of `AzPepoze/linux-wallpaperengine` at `dbc43d6447609a8845817fe0d5fb5bc473bee625`. The tree is now imported in the user's local branch, but this inventory is not a build result and is not yet a complete call-graph audit. Source file: [xmake.lua at the pinned revision](https://github.com/AzPepoze/linux-wallpaperengine/blob/dbc43d6447609a8845817fe0d5fb5bc473bee625/xmake.lua) (625 lines; blob `d96b43bf5ae26d9dd6957e48eda4284fe1e8e111`).

### Main executable target

The `linux-wallpaperengine` target (xmake lines 155–231) is a broad source glob over `src/**.cpp`, with plugin sources excluded. It declares:

| Category | Pinned xmake declarations | Initial interpretation |
|---|---|---|
| Core packages | `sokol`, `linmath.h`, `vulkan-headers`, `lz4`, `cjson`, `stb`, `miniaudio`, `quickjs` | Sokol/Vulkan graphics; math; package/texture handling; JSON; image codecs; audio; SceneScript runtime. Trace each remaining call path after import. |
| System links | `slang-compiler`, `slang-rt`, `vulkan`, `X11`, `Xcursor`, `Xi`, `avformat`, `avcodec`, `avutil`, `swscale`, `swresample`, `va`, `va-drm`, `drm`, `dl`, `m`, `pthread` | Includes runtime shader compilation, video/VA-API, X11/input and generic engine services. These are current upstream links, not the target's final runtime list. |
| Optional package | `imgui` | Added in debug/asan/ubsan builds for developer UI. |
| Generated/vendor inputs | `third_party/smaa/SMAA.hlsl`, `third_party/fxaa/FXAA3_11.h` | Embedded into generated C++ includes during xmake load; preserve their license/provenance if the relevant paths remain. |

The main source target defines `LWE_WEB` and `LWE_LAYER_SHELL`, and compiles a broad source set. Removing a dependency requires narrowing both the source glob and its target declarations; changing only `add_packages`/link flags is insufficient.

### Optional/plugin targets

| Target/option | Current upstream behavior | Target direction |
|---|---|---|
| `web` / `linux-wallpaperengine-webrender` | Optional Qt6 WebEngine helper, separate executable | Remove from single-scene runtime. |
| `layer_shell` / `wayland` | Optional Wayland layer-shell plugin; generates protocol code and links Wayland/Vulkan | Exclude from initial X11-only target. |
| `x11` | Shared plugin containing `x11_desktop.cpp`; links X11 + Xrandr | Reuse algorithms selectively, but replace plugin loading with native Xlib ownership. |
| `mpris` | Optional shared plugin; links systemd and uses stb/media metadata | Remove. |
| `xkbcommon` | Optional text-input support for debug UI on Wayland | Remove with Wayland/debug UI unless a proven remaining need exists. |

The only Git submodule declared at this revision is `third_party/wlr-protocols` (Wayland layer-shell protocol XML). Do not initialize/import it into the target if the Wayland path is excluded; verify whether any remaining build rule references it first.

### High-value source entry points

- `src/app/main.cpp`: defines `SOKOL_VULKAN`, includes Sokol App/GFX and the audio engine, initializes/shuts down audio, and loads platform plugins. This is the startup boundary to specialize.
- `src/app/frame_loop.cpp`: calls `AudioEngine::update` and forwards audio spectrum bands into SceneScript. Audio removal must include this per-frame path, not only CLI flags.
- `src/wallpaper/2d/scene_2d.cpp`: generic scene runtime and Sokol app coupling; use only as a dependency map, not as the target architecture.
- `src/app/platform/x11_desktop/x11_desktop.cpp`: X11 desktop helper currently built as a plugin; inspect which XRandR/EWMH routines can be detached.
- `src/shared/graphics/passes/` and `src/shared/graphics/backend/sokol/`: upstream Sokol pass/backend implementation; the target replaces this boundary with direct Vulkan.

### Tests and tools

The pinned xmake file defines many opt-in unit-test targets. Several explicitly link Sokol, QuickJS, LZ4, cJSON, stb, or FFmpeg. Preserve useful pure-math/CLI tests, but remove or rewrite tests coupled to deleted subsystems as part of the corresponding focused change. Do not retain the entire universal test graph by default.

**Audit boundary:** these declarations establish what upstream currently builds and links. They do not prove which shared libraries the final executable loads on the target machine, nor which individual source files are dead. Complete the call graph after the source import and verify the resulting binary with dynamic-link inspection.

## Target runtime boundary

Required capability groups:
- native Xlib window/event lifecycle;
- XRandR output selection and geometry;
- EWMH desktop state and active-window maximize detection;
- XInput2 raw button press only if click pulse needs global input;
- Vulkan 1.2 instance/device/surface/swapchain;
- fixed raymarch and post pipelines;
- RGBA16F intermediate image;
- typed SceneState and fixed uniforms;
- logging, timing, frame pacing and orderly shutdown;
- local scene asset installation.

No audio subsystem is permitted.

## Preliminary dependency decisions

| Candidate | Target decision | Evidence required before removal/retention |
|---|---|---|
| Sokol App/GFX | Replace with native Xlib + Vulkan | Remove all Sokol target/source references after replacement path works |
| Slang compiler/runtime | Build-time glslang only | Remove old shader processor/compiler/backend coupling, not only linker flags |
| QuickJS | Remove | All SceneScript behavior ported and no JS entrypoints remain |
| PKG/VFS/LZ4 | Remove | All required scene assets are unpacked/local; no package resolver call sites |
| Steam/workshop | Remove | No workshop discovery/download path remains |
| Audio/miniaudio/WAV | Remove completely | No audio code, assets, properties, settings or APIs remain |
| FFmpeg/VA-API/video | Remove | No video layer or decoder call sites |
| Qt WebEngine/web | Remove | No web wallpaper/devtools target |
| MPRIS/media bridge | Remove | No media metadata/thumbnail/spectrum path |
| Wayland | Exclude from initial target | No Wayland objects or transitive link dependencies |
| Generic layer/effect graph | Replace with fixed two-pass path | Raymarch/post output parity and no remaining generic call sites |
| Xlib | Keep | Native desktop window/event loop |
| XRandR | Keep if output selection uses it | Verify output geometry/selection code |
| XInput2 | Conditional | Keep only if XI2 raw click pulse is enabled |
| Vulkan loader | Keep | Required by native Vulkan |
| xmake | Keep initially | Avoid simultaneous build-system migration |
| VMA/vk-bootstrap/Volk/Vulkan-Hpp | Do not add initially | Require measured code complexity or concrete missing capability |
| SDL/GLFW | Do not add | No cross-platform windowing requirement |

## Build tools are not runtime dependencies

Expected build/test-only tools:
- compiler and linker;
- xmake;
- glslangValidator;
- spirv-val;
- Vulkan validation layers;
- optional RenderDoc/RGA.

Expected runtime shared libraries must be determined from the actual executable and tested independently. Do not make developer shader tools or validation layers mandatory for end users.

## Audit record template

For each dependency, record:
- name and exact version/revision;
- category (build/runtime/test/transitive);
- owner target and source files;
- include/symbol evidence;
- why the scene needs it;
- decision (keep/remove/conditional);
- files/build rules changed;
- verification command and result;
- commit that performed the change.

## Removal sequence

1. [Completed locally] Import pinned upstream source and preserve license/provenance; see `UPSTREAM_IMPORT.md`. The merge branch is not pushed.
2. Build the unmodified pinned baseline where feasible; not yet confirmed.
3. Identify the executable target and feature/build options.
4. Create a dependency graph before editing.
5. Replace the Sokol graphics/window boundary with native Xlib/Vulkan in a separate, testable sequence.
6. Replace runtime shader compilation with fixed build-time SPIR-V.
7. Port SceneScript behavior to typed C++ and test pure math independently.
8. Remove generic runtime groups one at a time.
9. After each group: configure/build, run tests, launch on X11, inspect validation output, capture a scene screenshot, inspect dynamic dependencies.
10. Update this audit and CHAT_HANDOFF with actual results.

Do not mark a candidate removed until both source/build references and runtime linkage are gone.


## Scene-specific shader/runtime review (2026-11-29)

Source files reviewed:
- `scene/shaders/singularity/raymarch.frag`
- `scene/shaders/singularity/post.frag`
- `scene/effects/singularity/effect.json`
- `scene/materials/singularity/raymarch.json`
- `scene/materials/singularity/post.json`
- `scene/scene.json`

### Scene behavior and audio boundary

- The target scene's current `scene/scene.json` has no audio/sound/music/volume references.
- The SceneScript exports `init`, `applyUserProperties`, `update`, `cursorClick`; it does not read audio spectrum or sound state.
- Upstream `src/app/frame_loop.cpp` does call `AudioEngine::update` and forwards audio spectrum bands into generic SceneScript. This is universal engine plumbing, not a dependency of the target scene. Remove both the audio update path and spectrum bridge when specializing the runtime; do not retain miniaudio merely because upstream frame_loop references it.
- SceneScript is small enough to port to typed C++ `SceneState`; complete exact uniform mapping and timing verification is still required.

### Current shader workload

Raymarch:
- Main loop hard cap 160, current material `uSteps=80`.
- Disk mid-plane sample has a meteor loop hard cap/current value 48.
- Four-octave `pfbm` and `pnoise` are used in disk and volume calculations.
- Current `uNebula=0`, but `nebula(vd)` is called unconditionally and evaluates multiple noise fields before multiplying by zero. Guarding the call is the first source-level optimization candidate.
- Other features set to zero include jets, holographic rings, foreground volume and atmosphere; inspect branches and compiler output before assuming they cost nothing.

Post-processing at current material values:
- 3 RGB base texture samples;
- 10 radial-ray samples disabled by `uRays=0`;
- 8 glow samples enabled by `uGlow=1`;
- 16 anamorphic samples enabled by `uAnam=0.16`;
- 27 active texture sampling operations per fragment, not 27 guaranteed physical VRAM transactions.

Do not merge the complete post shader into raymarch by default. Chromatic aberration, glow and anamorphic streaks resample displaced/neighbouring image coordinates. Reproducing them inside raymarch would require additional raymarch evaluations or visual compromises. Keep the two-pass path until per-pass GPU timings and image comparisons demonstrate a better alternative. See `SHADER_PIPELINE_OPTIMIZATION.md`.

### Render resolution clarification

The scene script's `OUTPUT_SCALE=0.55` sets shader `uRes`; it does not allocate/resize Vulkan images. In the reviewed upstream, effect-chain dimensions come from the engine effect resolution. The named target has `scale:1`, and the following pass renders at the effect-chain dimensions too. Thus both passes share the effect resolution; do not describe raymarch as reduced resolution with post at physical desktop resolution. Track physical output extent, effect extent and shader uniform separately. Exact launch effect resolution still needs confirmation from the actual run configuration/log.


## Scene-render architecture update (2026-11-29)

The shader inventory in this audit describes the current legacy raymarch/post source. The user has approved a separate visual refactor: the target first pass is Scene Render with a 1D deflection LUT and analytic disk integration. The old raymarch shader remains a reference and must not be re-enabled for disk thickness.

This visual change does not authorize broad dependency removal or a build-system migration. Keep the Vulkan 1.2 + Xlib, xmake, build-time GLSL-to-SPIR-V and two-pass constraints. See docs/ANALYTIC_LENSING_DISK.md.

## Native backend boundary and reuse map (2026-11-30)

The detailed file-by-file dependency and ownership map is [NATIVE_BACKEND_MIGRATION_MAP.md](NATIVE_BACKEND_MIGRATION_MAP.md).

Key corrections from the pinned source review:

- `GpuDeviceManager` is **device discovery only**: it creates an enumeration `VkInstance` and discovers `VkPhysicalDevice` properties, but does not create the target `VkDevice`, queues, Xlib surface, swapchain, command buffers, synchronization, descriptors or render targets. The target must own one instance and perform enumeration/presentation selection through it; do not keep the old manager as a second independent Vulkan instance.
- The upstream X11 plugin does not own the window or Vulkan surface. It opens a separate X connection, finds the already-created Sokol window by title, then applies EWMH/XRandR geometry/pointer operations. Retain useful Xlib/XRandR operations but move ownership of Display/Window/event loop into the target application.
- `main.cpp` and `frame_loop.cpp` mix useful app/update orchestration with Sokol App/GFX callbacks and frame submission. Preserve/port the CPU orchestration; replace the window lifecycle and render/submit/present path.
- Sokol types leak past the renderer into `surface.*`, `EngineContext`, `Scene2DRuntime`, `Layer`, `ImageLayer`, `SceneBuilder` and `AssetManager`. The generic 2D renderer cannot be treated as backend-neutral. Keep only scene/data logic that the fixed scene actually needs.
- `AssetManager` combines reusable CPU path/decode/cache logic with `sg_image` creation/update and video/audio. Split CPU asset access from Vulkan upload only for retained assets.
- Slang is a runtime shader compiler in this revision: `shader_backend.cpp` calls `compile_spirv_impl`; `shader_slang_compile.cpp` creates Slang sessions, loads/links shader modules and emits SPIR-V at runtime; xmake links `slang-compiler` and `slang-rt`. Replace it with build-time GLSL 450 compilation via glslang and validation via spirv-val; do not carry Slang into the target executable.

### Target ownership graph

```
ApplicationController / SceneState / CPU AssetRepository
                 |                 |
              XlibHost        validated CPU LUT data
                 |                 |
            VkSurfaceKHR      staging upload
                 |                 |
              VulkanContext / device
                 |
      swapchain + FrameSlot[2] + command/sync
                 |
      Scene Render -> HDR RGBA16F -> Post -> present
```

No audio is ever retained. Video/FFmpeg/VA-API, QuickJS, Wayland, Qt/WebEngine, MPRIS and generic plugin/layer/effect runtime are removal candidates only after actual local callsites are checked. Conditional CPU dependencies include cJSON, LZ4, stb, linmath and pthread, depending on retained scene/asset code. This is an evidence-led migration plan, not a claim that packages have already been removed.
