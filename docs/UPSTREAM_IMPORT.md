# Upstream source import — completed locally

Status: the pinned upstream source import was completed and committed in the user's local integration branch. It has not been pushed to GitHub. This document distinguishes the verified local Git state from the remote repository state.

## Source

- Repository: https://github.com/AzPepoze/linux-wallpaperengine
- Exact imported commit: `dbc43d6447609a8845817fe0d5fb5bc473bee625`
- Target repository: https://github.com/Modiknemalama/purple-hole-wallpapers
- Local integration branch: `integration/upstream-azpepoze-dbc43d6`
- Local import merge commit: `b2cc18fec415a054c7aced032fa503cf2ba583a8`
- Merge parents:
  - target parent: `f1e5faa80600da4e162cfe0508ecb5c210dad42c`
  - upstream parent: `dbc43d6447609a8845817fe0d5fb5bc473bee625`

## User-confirmed import checks

The user ran the import and verification commands in `~/src/purple-hole-wallpapers`. Their terminal output confirmed:

- `git rev-parse --verify MERGE_HEAD` returned the pinned upstream SHA before the merge commit.
- Required files existed: `AGENTS.md`, `README.md`, `docs/CHAT_HANDOFF.md`, `docs/DEVELOPMENT_PLAN.md`, `docs/UPSTREAM_IMPORT.md`, `scene/scene.json`, `src/app/main.cpp`, `xmake.lua`, `LICENSE`, `.gitmodules`.
- `scene/scene.json` had no audio/sound/music/volume references.
- `git ls-files -u` printed no unmerged paths.
- No staged deletions.
- `git diff --cached --check` reported only pre-existing trailing whitespace in imported third-party file `third_party/fxaa/FXAA3_11.h`; it was intentionally not edited during the import.
- Staged change counts: 497 added, 0 modified, 0 deleted.
- Target README was kept when resolving the one expected add/add conflict.
- Merge commit was created successfully.
- `git log -1 --format='%H%n%P%n%s'` showed the two expected parents.
- `git merge-base HEAD dbc43d6447609a8845817fe0d5fb5bc473bee625` returned the exact pinned upstream SHA.

This is a genuine unrelated-histories merge preserving both Git histories, not a file copy.

## What this import does and does not prove

It proves that the pinned source tree and target project history were joined in the user's local repository. It does NOT prove:
- that the local branch has been pushed;
- that the imported upstream baseline builds on the workstation;
- that the imported executable launches;
- that the native Vulkan renderer exists;
- that any dependency has already been removed.

Do not describe the project as built or runtime-validated.

## Remote state

At the time of this documentation update, the GitHub remote `main` had not yet received local merge commit `b2cc18f`. Documentation-only commits are being made on remote `main` separately. The user's integration branch remains local until explicitly pushed.

Before merging/pushing anything:
1. Run `git status --short --branch` in the local target clone.
2. Run `git log --graph --oneline --decorate --all -12`.
3. Fetch `origin` and inspect the new remote `main` commit(s).
4. Merge remote documentation changes into the local integration branch without overwriting local source/import work.
5. Do not force-push.

## License and submodule

- Upstream root `LICENSE` was imported.
- `.gitmodules` was imported.
- The upstream Wayland submodule pointer `third_party/wlr-protocols` is retained for provenance but was not initialized. Initial product target remains X11-only.
- Review third-party license notices before removing or retaining third-party source files in the final distribution.
- Preserve copyright/license headers in retained source.

## Import result

The local target branch contains 497 upstream files added, no target files modified or deleted by the merge, and a merge commit with the pinned upstream commit as its second parent. This stage is complete locally.

## Next stage: baseline and dependency audit

1. Confirm local working tree is clean; the last observed status showed three accidental untracked files created by terminal command entry. The user was instructed to remove only these exact files, but a post-removal status has not yet been supplied:
   - `-files -u`
   - `e --verify MERGE_HEAD`
   - `tatus --short --branch`
2. Inspect `xmake.lua` and determine the exact default target/configuration.
3. Attempt a baseline build of the imported pinned upstream before renderer replacement, if feasible. Record tool versions, exact commands and all failures.
4. Complete source-level dependency mapping: target source inclusion, includes, symbols, call sites, plugin registration, asset paths, test targets and dynamic dependencies.
5. Keep baseline build, native Vulkan renderer, shader optimization and dependency removal as separate commits.


## Later local analytic integration — user clarification (2026-11-30)

The initial import merge above (b2cc18f...) is not the latest known state of the local integration branch. The user reports that the imported tree was subsequently merged with the analytic lensing/disk prototype; the last known local merge prefix is 58efff8, message Merge analytic lensing and disk thickness prototype. This later merge remains local and was not independently fetched during this session. Obtain its full SHA and exact branch HEAD from the local repository before treating its tree/diff as verified.

The absence of src/ and xmake.lua from the six published documentation/prototype branches does not mean the user project lacks those files. The existing imported source tree must be used; do not re-import upstream or create a separate runtime. The other checkout at ~/src/linux-wallpaperengine is not interchangeable with ~/src/purple-hole-wallpapers.

A pinned-upstream source map is maintained in docs/NATIVE_RUNTIME_SOURCE_MAP.md. It identifies candidate code paths but does not replace inspection of the exact local merged tree.
