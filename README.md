# Purple Hole Wallpapers

A scene-specialized fork of [AzPepoze/linux-wallpaperengine](https://github.com/AzPepoze/linux-wallpaperengine) for the GARGANTUA-Δ9 desktop scene.

## Repository branches

The active development line is [integration/upstream-azpepoze-dbc43d6](https://github.com/Modiknemalama/purple-hole-wallpapers/tree/integration/upstream-azpepoze-dbc43d6). It contains the pinned upstream C++20/xmake source import, the analytic lensing/disk prototype merge, and the native Vulkan/Xlib smoke scaffolding.

The repository's default main branch is still an older documentation/scene-preparation line. It is not the active imported-source runtime branch. Do not infer the contents of the integration branch from main, and do not re-import upstream.

## Current implementation boundary

- The imported application source and xmake build are present on the integration branch.
- A separate native Vulkan 1.2 + Xlib/XRandR smoke path exists and has passed target-device present, resize (pre-present-fence path), LUT upload, descriptor setup and diagnostic shader-sampling tests as recorded in docs/CHAT_HANDOFF.md.
- The current linux-wallpaperengine executable still follows the upstream Sokol App/GFX and runtime Slang path. The native Vulkan helpers are not yet the main application renderer.
- The feature branch now has a standalone per-frame HDR Scene Render target owner: two device-local `VK_FORMAT_R16G16B16A16_SFLOAT` images, views and framebuffers, plus a render pass that ends in `SHADER_READ_ONLY_OPTIMAL`. The owner computes a deterministic even-sized 55% extent (1920×1080 → 1056×594). CI run [#118](https://github.com/Modiknemalama/purple-hole-wallpapers/actions/runs/46647391479) passed its compile and extent tests; target-device creation/clear-pass verification is still pending.
- Target-device upload, descriptor setup and diagnostic LUT sampling have passed on the RX 5600 XT with zero validation errors/warnings. The sampling probe uses synthetic 16-texel LUT contents and a diagnostic swapchain pass; it does not render the disk annulus or the production analytic scene.
- The production renderer remains incomplete: the HDR target owner is not yet attached to a production analytic Scene Render pipeline, no separate Post-processing pass samples it, production LUT-file loading is not integrated, and the main application still uses upstream Sokol/Slang.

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
