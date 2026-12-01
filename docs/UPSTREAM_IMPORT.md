# Upstream source import

## Current status — 2026-12-01

The pinned AzPepoze source import is present and published on the active integration branch:

- Target repository: https://github.com/Modiknemalama/purple-hole-wallpapers
- Active branch: integration/upstream-azpepoze-dbc43d6
- Verified integration HEAD at this checkpoint: 8d1e70afa945bb88433710129db0fe86a874303d
- Upstream repository: https://github.com/AzPepoze/linux-wallpaperengine
- Pinned upstream commit: dbc43d6447609a8845817fe0d5fb5bc473bee625
- Original import merge: b2cc18fec415a054c7aced032fa503cf2ba583a8
- Subsequent analytic lensing/disk prototype merge: 58efff82d7360cab01fd3e86f5e2c1b7019f6707

The original import joined the target history and the pinned upstream history as a Git merge; it was not a file copy. The imported source includes the C++20 application tree and xmake.lua. The current GitHub integration branch is published. The default main branch remains a separate, older documentation/scene-preparation line and must not be used as evidence for the integration branch's source contents.

## What this status proves — and does not prove

It proves that the pinned source history and source tree are reachable from the published integration branch. It does not prove that the complete application target currently builds or that the final renderer exists.

Current distinctions:

- The imported main executable still uses upstream Sokol App/GFX and runtime Slang.
- The direct Vulkan/Xlib implementation is a separately compiled clear-only smoke path. It is not yet the main application lifecycle or production renderer; the LUT upload sub-path is target-device tested but is not sampled in a shader.
- Native Vulkan/Xlib smoke tests have been exercised on the user's RX 5600 XT; see docs/CHAT_HANDOFF.md.
- The analytic lensing/disk code and compile fixtures exist. The development branch now has CPU binary readers plus a standalone Vulkan 1D LUT image/view/sampler uploader. A fixed Scene Render descriptor layout and per-frame UBOs are now added on the feature branch, but no production shader callsite or RGBA16F render target exists yet. The 1D upload path has passed the target-GPU SyncVal smoke.
- CPU-only native readers for the two version-1 LUT formats are being developed on work/native-lut-binary-loader; do not treat them as merged into integration until their PR is reviewed and merged.

## Import provenance

Pinned upstream: AzPepoze/linux-wallpaperengine at dbc43d6447609a8845817fe0d5fb5bc473bee625.

Original merge:
- Target parent: f1e5faa80600da4e162cfe0508ecb5c210dad42c
- Upstream parent: dbc43d6447609a8845817fe0d5fb5bc473bee625
- Import commit: b2cc18fec415a054c7aced032fa503cf2ba583a8

The original import added 497 upstream files and preserved the target README. The follow-on analytic prototype merge is a distinct later milestone; neither import needs to be repeated.

## Safe continuation rules

1. Work on integration/upstream-azpepoze-dbc43d6 or a short-lived feature branch based on its current HEAD.
2. Before editing locally, inspect git status --short --branch, git fetch origin, and the local/remote commit graph. Do not assume the workstation clone is synchronized with GitHub.
3. Preserve uncommitted changes. The user's separate ~/src/linux-wallpaperengine checkout is not interchangeable with ~/src/purple-hole-wallpapers.
4. Never force-push or overwrite a branch that has moved. Use normal fast-forward updates and reviewable PRs.
5. Do not re-import upstream or re-merge the analytic prototype.

## License and submodule

- Preserve the upstream GPL-3.0 license and all copyright headers/notices for retained code.
- Preserve relevant third-party license notices.
- third_party/wlr-protocols is an upstream Wayland gitlink. The initial target remains X11-only; do not initialize or link Wayland code without an explicit design change.

## Next development stage

Continue with descriptor/shader sampling integration after the accepted CPU and target-GPU upload gates. The 1D sampled images and staging uploader are implemented; the fixed UBO/descriptor owner is under CI/target verification. Keep Scene Render and Post as separate passes; do not re-enable volume raymarching for disk thickness.
