# Purple Hole Wallpapers

A dedicated Linux wallpaper renderer for the GARGANTUA-Δ9 scene.

This repository separates the scene from the general-purpose `linux-wallpaperengine` runtime. The first step is to preserve and study the exact scene assets before designing a scene-specific renderer.

## Repository layout

- `scene/` — imported GARGANTUA-Δ9 scene definition and original source assets.
- `scene/scene.pkg` — original PKGV0008 package, retained as a reference and compatibility artifact.
- `scene/README-original-linux-wallpaperengine.md` — documentation from the source scene repository; it describes the previous runtime, not installation instructions for this project.

## Source revision

Scene files were imported from:

- Repository: https://github.com/Modiknemalama/Gargantua-Delta9
- Branch: `fix/vulkan-hdr-camera-x11`
- Commit: `34bac7b1662ef22ba31f9f7e76cb706983fb34d7`
- Pull request: https://github.com/Modiknemalama/Gargantua-Delta9/pull/1

At the time of import, this branch was 24 commits ahead of `main` and 0 commits behind it.

## Current status

Scene files only. No renderer implementation has been started in this repository yet.

The next phase is architectural analysis: identify the smallest runtime needed for this fixed scene, then decide which parts of the upstream renderer can be reused and which can be replaced with scene-specific code.
