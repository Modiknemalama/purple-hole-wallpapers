# Purple Hole Wallpapers

A scene-specialized fork of [AzPepoze/linux-wallpaperengine](https://github.com/AzPepoze/linux-wallpaperengine) for the GARGANTUA-Δ9 desktop scene.

## Repository branches

The active development line is [integration/upstream-azpepoze-dbc43d6](https://github.com/Modiknemalama/purple-hole-wallpapers/tree/integration/upstream-azpepoze-dbc43d6). It contains the pinned upstream C++20/xmake source import, the analytic lensing/disk prototype merge, and the native Vulkan/Xlib smoke scaffolding.

The repository's default main branch is still an older documentation/scene-preparation line. It is not the active imported-source runtime branch. Do not infer the contents of the integration branch from main, and do not re-import upstream.

## Current implementation boundary

- The imported application source and xmake build are present on the integration branch.
- A separate native Vulkan 1.2 + Xlib/XRandR smoke path exists and has passed target-device present/resize tests as recorded in docs/CHAT_HANDOFF.md.
- The current linux-wallpaperengine executable still follows the upstream Sokol App/GFX and runtime Slang path. The native Vulkan helpers are not yet the main application renderer.
- The production GARGANTUA renderer is not complete: no integrated Scene Render pipeline, HDR RGBA16F intermediate, separate Post pass or production shader reads. A standalone Vulkan LUT uploader and fixed two-frame descriptor/UBO owner now exist on the development branch; LUT upload passed on the target GPU, while descriptor validation and shader sampling remain pending.
- Native C++20 CPU readers for GARG1DLT and GARG1DMT and a Vulkan 1D image uploader are under development on work/native-lut-binary-loader. The upload path has passed a 10-second Synchronization Validation smoke on the RX 5600 XT (both 1D formats uploaded, 604 presents, zero validation errors/warnings). Descriptor-backed shader sampling and production Scene Render remain unimplemented.

## Target architecture

- Native Vulkan 1.2 and Xlib own the final window, surface, swapchain and rendering lifecycle.
- XRandR selects and tracks the desktop output. XInput2 is only a candidate if the scene requires global click input.
- Fixed two-pass pipeline: analytic Scene Render to a linear HDR RGBA16F target, then a separate Post-processing pass to the swapchain.
- The Scene Render uses an offline 1D deflection LUT, a bounded broken-ray approximation, analytic annulus intersections and analytic/Gaussian-coordinate disk integration. The old volumetric raymarch remains an A/B reference only; do not restore it to obtain disk thickness.
- GLSL 450 is compiled to SPIR-V at build time with glslang and validated with SPIR-V Tools. Runtime Slang is not part of the target renderer.
- Keep xmake for now. Narrow its broad upstream source/dependency set only after retained callsites are mapped.
- No audio, now or in the future. Do not retain miniaudio, audio files, or audio-driven scene behavior in the specialized runtime.

## Provenance and project guidance

- Pinned upstream: AzPepoze/linux-wallpaperengine, commit dbc43d6447609a8845817fe0d5fb5bc473bee625.
- Scene assets and visual reference originate from Gargantua-Delta9 PR #1; do not import its audio remnants or packaged audio assets.
- Preserve GPL-3.0 and third-party notices for retained upstream code.

Start with:
1. AGENTS.md
2. docs/CHAT_HANDOFF.md
3. docs/DEVELOPMENT_PLAN.md
4. docs/NATIVE_BACKEND_MIGRATION_MAP.md
5. docs/DEPENDENCY_AUDIT.md
6. The relevant .agents/skills/*/SKILL.md

The smoke harness passing does not prove that the complete executable builds or that the production scene has been rendered. Keep source-build, target-GPU, image A/B and performance evidence separate.
