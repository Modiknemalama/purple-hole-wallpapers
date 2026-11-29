# Purple Hole Wallpapers

A dedicated Linux wallpaper renderer for the GARGANTUA-Δ9 scene.

This repository separates the scene from the general-purpose `linux-wallpaperengine` runtime. The first step is to preserve and study the exact scene assets before designing a scene-specific renderer.

## Repository layout

- `scene/` — imported GARGANTUA-Δ9 scene definition and original source assets.
- `scene/scene.pkg` — original PKGV0008 package, retained as a reference and compatibility artifact.
- `scene/README-original-linux-wallpaperengine.md` — documentation from the source scene repository; it describes the previous runtime, not installation instructions for this project.
- `docs/linux-wallpaperengine-analysis.md` — architecture research and dependency assessment for the dedicated renderer.

## Source revision

Scene files were imported from:

- Repository: https://github.com/Modiknemalama/Gargantua-Delta9
- Branch: `fix/vulkan-hdr-camera-x11`
- Commit: `34bac7b1662ef22ba31f9f7e76cb706983fb34d7`
- Pull request: https://github.com/Modiknemalama/Gargantua-Delta9/pull/1

At the time of import, this branch was 24 commits ahead of `main` and 0 commits behind it.

## Current status

Scene files and architecture research only. No renderer implementation has been started in this repository yet.

The next phase is to choose the smallest viable rendering backend and verify the two-pass pipeline, actual 0.55 render-target scaling, HDR intermediate format, X11 desktop-window behavior, and looped audio before implementation.
