# Purple Hole Wallpapers

A scene-specialized fork of [linux-wallpaperengine](https://github.com/AzPepoze/linux-wallpaperengine), tailored to run GARGANTUA-Δ9.

**Repository status (2026-11-29): preparation stage.** The current repository contains scene assets, documentation and AI-agent skills. It does NOT yet contain the complete upstream source tree, a root xmake.lua, or a buildable renderer. Upstream Git ancestry has not yet been imported. Do not describe the current checkout as a completed/buildable fork.

## Project contents

- scene/ — source scene definition, shaders, materials, effects and preview/reference assets.
- docs/UPSTREAM_FORK.md — fork/import strategy and verified repository facts.
- docs/DEPENDENCY_AUDIT.md — dependency policy and audit workflow.
- docs/linux-wallpaperengine-analysis.md — historical upstream analysis; some sections are superseded.
- docs/DEVELOPMENT_PLAN.md — architecture decisions and roadmap.
- docs/REFERENCE_INDEX.md and docs/KNOWLEDGE_BASE.md — technical references.
- docs/CHAT_HANDOFF.md — current state and next task.
- docs/BASELINE_CAPTURE.md — baseline capture protocol.
- .agents/skills/ — project-specific instructions for AI coding agents.

The original scene package and ambient WAV were removed from the target scene. The new application will not load PKG files and will never implement audio.

## Current architecture decision

- Product: specialized fork/derivative of linux-wallpaperengine, not an unrelated greenfield renderer and not a wrapper around an externally installed executable.
- Upstream source base: AzPepoze/linux-wallpaperengine commit dbc43d6447609a8845817fe0d5fb5bc473bee625.
- Scene-specific source: Gargantua-Delta9 PR #1, head commit 34bac7b1662ef22ba31f9f7e76cb706983fb34d7. The PR contains a limited set of scene/launcher changes and engine patches, not the complete engine source.
- Target graphics path: native Vulkan 1.2 + Xlib/XRandR/XInput2. Sokol App/GFX is not part of the planned final runtime.
- Reuse useful upstream code selectively. Replace the graphics backend for direct control over presentation, synchronization and the fixed two-pass pipeline.
- Fixed scene pipeline: raymarch into an RGBA16F intermediate image at 0.55 scale, then post-process to the swapchain.
- Compile four fixed shader stages to SPIR-V at build time; no runtime Slang compiler.
- Keep xmake initially after importing upstream; prune targets and dependencies only after the complete source tree is present and audited.
- Do not add VMA or other helper libraries without demonstrated need.
- Remove audio, generic PKG/VFS, QuickJS, video, web, Wayland, MPRIS and unused layer types only after tracing dependencies.

## Fork history and licensing

The current repository history has not yet been joined to upstream history. The next integration task must establish a traceable upstream base and preserve attribution/licensing. See UPSTREAM_FORK.md and DEPENDENCY_AUDIT.md. Upstream is GPL-3.0-or-later; preserve its license and source notices before importing code. Scene asset licensing is separate and must not be inferred from the engine license.

## Source revisions

- Engine: https://github.com/AzPepoze/linux-wallpaperengine/tree/dbc43d6447609a8845817fe0d5fb5bc473bee625
- Scene: https://github.com/Modiknemalama/Gargantua-Delta9/tree/34bac7b1662ef22ba31f9f7e76cb706983fb34d7
- PR: https://github.com/Modiknemalama/Gargantua-Delta9/pull/1

## Start here

1. Read AGENTS.md and docs/CHAT_HANDOFF.md.
2. Read docs/UPSTREAM_FORK.md and docs/DEVELOPMENT_PLAN.md.
3. Read docs/DEPENDENCY_AUDIT.md before importing/removing dependencies.
4. Read docs/BASELINE_CAPTURE.md for captured reference and missing run metadata.
5. Load the relevant skill from .agents/skills/ before subsystem work.