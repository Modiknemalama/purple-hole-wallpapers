# Purple Hole Wallpapers

A scene-specialized fork of [AzPepoze/linux-wallpaperengine](https://github.com/AzPepoze/linux-wallpaperengine) for the GARGANTUA-Δ9 desktop scene.

## Repository branches

The active integration line is [integration/upstream-azpepoze-dbc43d6](https://github.com/Modiknemalama/purple-hole-wallpapers/tree/integration/upstream-azpepoze-dbc43d6). It contains the pinned upstream C++20/xmake source import and analytic lensing/disk prototype merge.

Current review work is on [work/native-lut-binary-loader](https://github.com/Modiknemalama/purple-hole-wallpapers/tree/work/native-lut-binary-loader). [PR #5](https://github.com/Modiknemalama/purple-hole-wallpapers/pull/5) is open and remains Draft; it is not merged into integration. The default `main` branch is an older documentation/scene-preparation line, not the active imported-source runtime branch.

## Current verified state — 2026-12-01

- Code-bearing feature checkpoint reviewed: `3621abe1bb4312d75e0d89b702d544dfdd86b664`; integration base HEAD: `8d1e70afa945bb88433710129db0fe86a874303d`. Documentation-only audit commits follow the reviewed code checkpoint on the same feature branch.
- The code-bearing checkpoint passed CI [#46697266510](https://github.com/Modiknemalama/purple-hole-wallpapers/actions/runs/46697266510). CI covers Python/reference tests, native LUT reader/uploader compile tests, GLSL/SPIR-V, Xlib and diagnostic Vulkan harness builds. It does **not** build or run the complete application executable. The latest documentation-only commit has a separate Actions run; check the current PR head before treating that run as complete.
- A separate native Vulkan 1.2 + Xlib/XRandR diagnostic path exists: two frame slots, swapchain presenter, per-frame LUT descriptors/UBOs, HDR `RGBA16F` Scene targets and a separate Post pass sampling the matching frame-slot image.
- The diagnostic analytic Scene→HDR→Post path has run on an AMD Radeon RX 5600 XT (RADV NAVI10). The timestamp benchmark generates GARG1DLT/GARG1DMT binary LUT inputs, loads them through the native C++ readers, uploads and samples them, and records per-pass GPU timestamps.
- Synchronization Validation was enabled in both benchmark sessions. The harness requests validation, `VK_LAYER_KHRONOS_validation` 1.3.275 is present in both `system_info.txt` files, and the runs set `VK_LAYER_ENABLES=VK_VALIDATION_FEATURE_ENABLE_SYNCHRONIZATION_VALIDATION_EXT`. All 21 GPU variants reported zero validation errors and warnings.

## Implemented and tested

- Strict Python and C++20 readers for GARG1DLT/GARG1DMT v1.
- Vulkan 1D LUT upload, fixed Scene UBO/descriptor ABI, per-frame HDR Scene targets and Post descriptors.
- Analytic diagnostic Scene shader using LUT-driven broken-ray bending and ordered Gaussian-coordinate disk integration.
- Separate Post pass; the presenter supports clear-only mode and an explicitly configured diagnostic Scene→HDR→Post mode.
- Fence-safe timestamp queries for Scene and Post, with timestamp-valid-bit wrap handling and CSV/summary output.
- Native Xlib/Vulkan bootstrap, swapchain, frame-loop, resize/present and Scene probe harnesses.

## Performance evidence — diagnostic only

On the RX 5600 XT at 1920×1080, the full 12-case sweep (Scene 55/65/70/75/80/100%, Post `minimal`/`spatial27`) completed. Scene median ranged from 0.9903 ms at 55% to 2.2292 ms at 100%. A focused 20-second × 3 repeat at 65/70/75% with `minimal` Post measured Scene medians 1.0487/1.1945/1.4203 ms and Post medians 0.1284/0.1323/0.1430 ms. The initial 70% Post spike did not reproduce. `spatial27` is synthetic, not the production Post shader. Full data: [docs/VULKAN_BENCHMARKS.md](docs/VULKAN_BENCHMARKS.md).

These figures measure the diagnostic shader passes, not the final wallpaper, compositor latency or complete application. No final Scene scale has been selected.

## Not yet accepted

- `src/app/main.cpp` still uses upstream Sokol App/GFX and runtime Slang. Native Vulkan helpers and diagnostic Scene/Post pipelines are **not** attached to the main application's startup/frame loop.
- The benchmark runner and CI do not build/run the complete wallpaper executable.
- Background stars/nebula are not sampled from the bent/asymptotic direction; the closest-point broken-ray turn is an approximation, not an exact Schwarzschild geodesic.
- The analytic core is smooth and still lacks legacy grooves, arcs, meteors, holographic sweep and other detail layers. The photon-ring contribution is a visual heuristic.
- GPU/CPU numerical equivalence for the actual shader, deterministic screenshot A/B and visual acceptance remain pending.
- Benchmark-profile binary LUTs are generated and loaded by the diagnostic runner, but no production LUT assets are committed or loaded by main-app startup.
- Sokol/Slang/audio and other broad upstream dependencies have not been removed. Dependency pruning requires a complete call/include/build audit and a working replacement application lifecycle.

## Target architecture

- Native Vulkan 1.2 and Xlib own the final window, surface, swapchain and rendering lifecycle; XRandR selects and tracks the desktop output.
- Fixed two-pass pipeline: analytic Scene Render to a linear HDR `RGBA16F` target, then a separate Post-processing pass to the swapchain.
- The Scene Render uses an offline 1D deflection LUT, a bounded broken-ray approximation, analytic annulus intersections and analytic/Gaussian-coordinate disk integration. The old volumetric raymarch remains an A/B reference only; do not restore it to obtain disk thickness.
- GLSL 450 is compiled to SPIR-V at build time with glslang and validated with SPIR-V Tools. Runtime Slang is not part of the target renderer.
- Keep xmake for now. Narrow its broad upstream source/dependency set only after retained callsites are mapped.
- No audio, now or in the future.

## Provenance

- Pinned upstream: AzPepoze/linux-wallpaperengine, commit `dbc43d6447609a8845817fe0d5fb5bc473bee625`.
- Scene assets and visual reference originate from Gargantua-Delta9 PR #1; do not import its audio remnants or packaged audio assets.
- Preserve GPL-3.0 and third-party notices for retained upstream code.

Start with `AGENTS.md`, `docs/CHAT_HANDOFF.md`, `docs/DEVELOPMENT_PLAN.md`, `docs/NATIVE_BACKEND_MIGRATION_MAP.md`, `docs/DEPENDENCY_AUDIT.md` and the relevant `.agents/skills/*/SKILL.md`.

Keep source-build, target-GPU, image A/B and performance evidence separate. Diagnostic harness success is not complete application acceptance.
