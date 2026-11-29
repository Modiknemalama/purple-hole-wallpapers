# Dependency audit — Purple Hole Wallpapers

Status: audit template prepared; exact source-level results require the complete pinned upstream source tree to be present in this repository.

## Purpose

Reduce the universal linux-wallpaperengine runtime to the smallest reliable target for GARGANTUA-Δ9 without accidentally deleting shared code or leaving unnecessary transitive dependencies.

Never remove a library based only on its name. For every candidate, trace:
1. xmake target/source inclusion and build options;
2. direct and transitive includes;
3. symbols and link flags;
4. plugin registration and dynamic loading;
5. runtime call sites, CLI/config options and asset paths;
6. generated assets and packaging/install rules.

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

1. Import pinned upstream source and preserve license/provenance.
2. Build the unmodified pinned baseline where feasible.
3. Identify the executable target and feature/build options.
4. Create a dependency graph before editing.
5. Replace the Sokol graphics/window boundary with native Xlib/Vulkan in a separate, testable sequence.
6. Replace runtime shader compilation with fixed build-time SPIR-V.
7. Port SceneScript behavior to typed C++ and test pure math independently.
8. Remove generic runtime groups one at a time.
9. After each group: configure/build, run tests, launch on X11, inspect validation output, capture a scene screenshot, inspect dynamic dependencies.
10. Update this audit and CHAT_HANDOFF with actual results.

Do not mark a candidate removed until both source/build references and runtime linkage are gone.
