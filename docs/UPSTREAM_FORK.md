# Upstream fork integration plan

Status checked: 2026-11-29. Pinned upstream: AzPepoze/linux-wallpaperengine at dbc43d6447609a8845817fe0d5fb5bc473bee625.

## Verified repository identity and current references

- The intended engine source is **AzPepoze/linux-wallpaperengine**. Its current `main` HEAD at the 2026-11-29 check is exactly `dbc43d6447609a8845817fe0d5fb5bc473bee625` (2026-10-15). This is the pinned revision used by the local build and by PR #1 patches.
- Do not confuse it with **Almamu/linux-wallpaperengine**. That is a different C++ project with a CMake/OpenGL codebase; it does not contain this checkout's Sokol/xmake paths such as `src/shared/graphics/passes/shader_pass.cpp`.
- The target repository reports `fork: false`; its Git history is still independent of the upstream history. Do not describe it as a GitHub fork or claim a common ancestor before verifying one after integration.
- Gargantua-Delta9 PR #1 is currently **open and draft** (7 changed files; 398 additions, 22 deletions). It is a patch/scene reference, not a clean import bundle.
- PR #1 still contains `scene.pkg`, `sounds/gargantua-ambient.wav`, and audio behavior in `scene.json` (`lastSound`, `sound`, and `audioLayer`). The target repository's current `scene/` tree does not contain that package or sound directory; its current `scene/scene.json` has no audio hooks. Keep that separation and do not copy the PR package or audio code into the target.
- The PR README describes the launcher pause trigger as `_NET_WM_STATE_FULLSCREEN`, but the launcher code actually tests for both `_NET_WM_STATE_MAXIMIZED_HORZ` and `_NET_WM_STATE_MAXIMIZED_VERT`. Function names, environment variables and some comments still say “fullscreen”. More importantly, the implementation iterates `_NET_CLIENT_LIST_STACKING` and pauses if **any** eligible visible client window on the current desktop is maximized in both dimensions; it does not read `_NET_ACTIVE_WINDOW` and therefore does not implement the target's active-window-only rule. Before reuse, rewrite the check to resolve `_NET_ACTIVE_WINDOW`, inspect only that window's `_NET_WM_STATE`, and require both maximize atoms. Correct the prose/names as well. The target policy remains active window maximized in both dimensions, not fullscreen.
- PR README wording such as “native Vulkan” refers to the AzPepoze engine's Sokol-based Vulkan backend. It is not the planned direct Vulkan/Xlib renderer. The PR build helper also installs universal-engine libraries (including FFmpeg/VA-API/DRM/PulseAudio development packages); do not copy that dependency list into the specialized runtime.
- The last user-confirmed local target clone recorded in docs/CHAT_HANDOFF.md is ~/src/purple-hole-wallpapers, on integration/upstream-azpepoze-dbc43d6; verify its current status before asking for commands. The separate ~/src/linux-wallpaperengine checkout is the AzPepoze upstream working tree and contains user diagnostic/logging changes. Never reset/clean either checkout or assume the recorded local branch is still current.

## 1. Product definition

Purple Hole Wallpapers is intended to become a scene-specialized fork/derivative of linux-wallpaperengine. It must contain and build its own runtime; it must not shell out to an externally installed upstream binary.

Use selective retention: import the complete upstream source at a pinned revision, establish a reproducible baseline, retain independent useful code, replace Sokol App/GFX with native Vulkan 1.2 + Xlib, and remove generic features/dependencies not used by GARGANTUA-Δ9.

## 2. Current repository facts

The current main branch is still a preparation repository. At the time of this check, scene/, documentation and .agents/skills/ are present; root xmake.lua and the complete upstream src/, third_party/ and build files are absent. The current Git history has not been joined to upstream history. No renderer implementation or buildable application exists.

Do not describe upstream ancestry as already preserved or the application as buildable until integration and verification are complete.

## 3. Source-of-truth revisions

| Material | Revision | Role |
|---|---|---|
| linux-wallpaperengine | dbc43d6447609a8845817fe0d5fb5bc473bee625 | Complete engine base to import |
| Gargantua-Delta9 | 34bac7b1662ef22ba31f9f7e76cb706983fb34d7 | Scene-specific source and fixes |
| Gargantua-Delta9 PR #1 | https://github.com/Modiknemalama/Gargantua-Delta9/pull/1 | Patch/launcher reference, not complete engine source |

PR #1 does not contain the full engine. It contains scene files, launcher configuration and a small number of patches prepared against the pinned upstream revision. Apply/adapt those changes only after the full upstream source is available.

## 4. Git integration strategy

A GitHub fork relationship is not currently present (`fork: false`). The target history has not been joined to the upstream history. The desired result is therefore a transparent Git integration with the pinned upstream commit reachable in history, not a claim that the existing repository is already a GitHub fork.

Before integration, inspect the target root commit/parents, upstream tags/remotes and whether a safe unrelated-history merge is possible without overwriting scene/docs work.

If GitHub fork relationship cannot be established for the existing repository, preserve current history and use a transparent Git integration: add upstream as a named remote, fetch the pinned commit, then create an explicit merge/integration commit or documented subtree import. Preserve the upstream hash and verify with git log --graph --all and git merge-base. Do not rewrite/force-push main merely to make history look like a fork. Do not flatten the upstream tree into an undocumented copy.

Local inspection:

```bash
cd ~/path/to/purple-hole-wallpapers
git status --short --branch
git remote -v
git log --graph --decorate --oneline --all -n 30
git rev-list --max-parents=0 HEAD
git ls-tree --name-only HEAD
```

Record the actual integration method, commit and verification output here and in CHAT_HANDOFF.

## 5. License and provenance gate

The pinned upstream repository contains GPL-3.0 license text and source notices indicate GPL-3.0-or-later. Before importing/redistributing upstream source, preserve the complete license, copyright/license headers, third-party notices and submodule license files. Mark modified files and dates as required. Maintain a provenance ledger for copied/adapted files.

Do not assume scene assets are covered by the engine's GPL. Track scene asset provenance/licensing separately. This is engineering guidance, not legal advice.

## 6. Baseline before pruning

1. Build the unmodified pinned upstream revision using its own documented toolchain.
2. Run it against the scene/launcher configuration from PR #1.
3. Capture command, environment, log, executable revision and screenshot.
4. Confirm behavior on the target Cinnamon X11 + RADV machine.
5. Only then modify build targets or remove code.

Do not combine import, graphics backend replacement and broad dependency pruning into one unreviewable change.

## 7. Scene-specific changes to port

- Scene data/shader changes: retain as scene source where licensing permits.
- Camera/pitch bounds: port to native SceneState logic.
- Named HDR render target changes: reimplement in native Vulkan resource creation, not as Sokol-specific code.
- Recursive X11 window lookup: reuse/adapt only if still needed by native Xlib desktop behavior.
- Launcher settings: translate into a minimal CLI/config contract.

Review each PR patch against the pinned upstream source; do not copy blindly if coupled to Sokol or an abstraction being removed.

## 8. PR #1 file-by-file disposition

| PR file | Current role | Target-project decision |
|---|---|---|
| `README-RU.md` | Installation/use instructions for the Sokol-based upstream renderer | Historical reference only. Its pause explanation is wrong (fullscreen wording); do not use it as the target README. |
| `apply-linux-wallpaperengine-fixes.sh` | Applies two patches to a separate local engine checkout | Temporary migration helper only; not part of the final application. It must not be run against the user's modified checkout without reviewing its Git status and patch applicability first. |
| `build-vulkan-engine-mint.sh` | Installs/builds the universal xmake + Slang engine | Not the target dependency manifest. It includes FFmpeg, VA-API, DRM and PulseAudio development packages and requires `slangc`; audit the actual specialized target independently. |
| `launch-mint-x11.sh` | Starts an external `linux-wallpaperengine` process and supervises it | Do not retain as the final architecture: the target executable owns its Xlib window and event loop. Reimplement only the required pause behavior, using `_NET_ACTIVE_WINDOW` and both maximize atoms. |
| `patches/linux-wallpaperengine-hdr-x11.patch` | Changes Sokol render-target creation and diagnostics | Do not apply to the native Vulkan target. Port the requirement: raymarch target is RGBA16F, query/check format features, log the actual format, and do not silently downgrade to RGBA8. |
| `patches/linux-wallpaperengine-x11-recursive.patch` | Recursively searches for an X11 window by title and adds legacy `WM_NAME` fallback | Reference only. A native application already owns its XID; reuse only if a separate external-window lookup remains demonstrably necessary. |
| `scene.json` | Scene configuration and embedded SceneScript | The target's `scene/scene.json` script was compared with the PR version: the target copy matches after removing the 11 audio-related lines (sound state/property/layer handling). Preserve the target's audio-free copy; do not merge the PR script wholesale. |

The PR package and sound file are present in its branch tree, but neither is tracked in the target repository. The target's current scene script is already audio-free. The PR's Sokol-based Vulkan implementation is not the final direct Vulkan implementation, even where the PR README calls it “native Vulkan”.

## 9. Acceptance criteria

- [ ] Complete pinned upstream source tree present.
- [ ] Upstream ancestry/merge-base or documented subtree provenance verified.
- [x] Upstream GPL-3.0 license text copied to COPYING.linux-wallpaperengine.
- [ ] Source-file copyright notices and third-party notices verified/preserved during full source import.
- [ ] Scene asset provenance recorded separately.
- [ ] Unmodified pinned upstream build succeeds on target environment.
- [ ] PR #1 changes mapped to upstream files and classified.
- [ ] Current local changes and user scene assets preserved.
- [ ] Handoff records real integration commit and test output.

Only after these criteria should staged Sokol-to-native-Vulkan replacement and dependency removal begin.