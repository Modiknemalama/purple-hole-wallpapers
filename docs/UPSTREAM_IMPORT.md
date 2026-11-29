# Upstream source import procedure

Status: preparation only. No upstream source import has been performed by this document.

## Goal

Bring the complete pinned linux-wallpaperengine source and build metadata into Purple Hole Wallpapers while preserving both the existing project history and upstream ancestry. The final executable must be built from this repository and must not invoke a separately installed upstream program.

Pinned source:
- Remote: https://github.com/AzPepoze/linux-wallpaperengine.git
- Commit: dbc43d6447609a8845817fe0d5fb5bc473bee625
- License: inspect the upstream LICENSE and all third-party notices at that exact commit before import.

Scene patch source:
- https://github.com/Modiknemalama/Gargantua-Delta9/pull/1
- Head commit: 34bac7b1662ef22ba31f9f7e76cb706983fb34d7
- The PR is a patch/source reference, not a complete engine tree. Review each changed file and import only the scene-specific pieces required.

## Why import is not yet complete

The repository was checked for these expected root paths:
- xmake.lua — not found;
- src/app/main.cpp — not found;
- root LICENSE — not found.

The upstream GPL-3.0 license text has already been copied to COPYING.linux-wallpaperengine. This is a license-text preservation step only; it does not mean the upstream source tree, per-file notices or third-party licenses have been imported. See UPSTREAM_FORK.md for the current fork/Git-history decision gate. Therefore the repository must not be described as containing the complete upstream runtime or as currently buildable. Re-check paths and current Git history immediately before import.

## Current operator constraint

The user currently has no local clone of `purple-hole-wallpapers`. The commands below are a **future import procedure**, not commands to run in the existing `~/src/linux-wallpaperengine` checkout. That directory is the upstream AzPepoze engine clone and contains user diagnostic changes. When the source import is ready, create a separate clone of this target repository using the first two commands below; never treat the existing engine checkout as the target repository and never reset/clean it.

The target repository is not a GitHub fork (`fork: false`) and its project history has not yet been joined to the upstream history. Plan for an explicit unrelated-history merge after confirming the local commit graph; do not rewrite or force-push `main`.

## Verified tree comparison and exact import procedure

The pinned upstream tree and current target tree were compared recursively on 2026-11-29:

- Upstream: 497 blob files, 57 directories, one git submodule.
- Target: 30 blob files at the comparison point.
- Path collisions: exactly one, root `README.md`.
- Target-only paths: all project documentation, AI skills and `scene/` assets. These must remain untouched.
- Upstream-only paths: 496 files, including `src/`, `xmake.lua`, upstream docs, `LICENSE`, `third_party/` and tests.
- Upstream submodule: `third_party/wlr-protocols` at gitlink `bf4fc79abc359eea5a0edec0ac6d4a2b2955f82a`. Do not initialize it for the initial X11-only target; keep the gitlink and `.gitmodules` for provenance until the Wayland build path is deliberately removed.

This means the expected unrelated-history merge has one known content conflict: `README.md`. The target README must win. Do not apply a blanket `--ours` or `--theirs` strategy to the rest of the tree.

### Commands to run when the user is ready

These commands create a **new, separate** local clone. They do not operate inside `~/src/linux-wallpaperengine`.

First ensure the intended destination does not already exist:

```bash
test ! -e "$HOME/src/purple-hole-wallpapers" || {
  echo "STOP: $HOME/src/purple-hole-wallpapers already exists; inspect it first."
  exit 1
}
```

Clone the target and create a dedicated integration branch:

```bash
git clone https://github.com/Modiknemalama/purple-hole-wallpapers.git "$HOME/src/purple-hole-wallpapers"
cd "$HOME/src/purple-hole-wallpapers"
git status --short --branch
git log --oneline --decorate -10
git switch -c integration/upstream-azpepoze-dbc43d6
```

Add the actual upstream and fetch its current main. Verify that it is still the exact reviewed revision before merging:

```bash
git remote add upstream-azpepoze https://github.com/AzPepoze/linux-wallpaperengine.git
git fetch upstream-azpepoze main
test "$(git rev-parse FETCH_HEAD)" = "dbc43d6447609a8845817fe0d5fb5bc473bee625" || {
  echo "STOP: upstream main moved; do not merge an unreviewed revision."
  exit 1
}
```

Create a merge commit while preserving both histories:

```bash
git merge --allow-unrelated-histories --no-commit FETCH_HEAD
```

Git is expected to report a conflict in root `README.md`, because both projects own that path. Keep the target project's README only for that one file:

```bash
git checkout --ours -- README.md
git add README.md
```

Now inspect the merge before committing:

```bash
git status --short
git diff --name-only --diff-filter=U
git diff --cached --stat
git diff --cached --check
git diff --cached -- README.md LICENSE .gitmodules
```

The unmerged-path command must print nothing. Verify that target scene/docs and the upstream source/build files are both present:

```bash
test -f AGENTS.md
test -f docs/CHAT_HANDOFF.md
test -f scene/scene.json
test -f src/app/main.cpp
test -f xmake.lua
test -f LICENSE
test -f .gitmodules
```

Then create the import commit on the integration branch:

```bash
git commit -m "Import pinned AzPepoze linux-wallpaperengine source"
git log --graph --oneline --decorate --all -20
git merge-base HEAD dbc43d6447609a8845817fe0d5fb5bc473bee625
```

The final `merge-base` command should print the pinned upstream commit (or an ancestor if the import commit itself is now HEAD and the source commit is a parent). Do not push or merge this branch into target `main` until the imported tree and build baseline have been reviewed.

If Git reports any conflict other than `README.md`, if the pinned upstream check fails, or if the target clone is not clean immediately after cloning, stop and inspect rather than guessing.

This procedure does not touch the user's existing engine checkout, does not reset or clean any directory, does not force-push, and does not rewrite either history.

## After import

1. Confirm upstream commit ancestry with git log --graph --oneline --decorate --all and git merge-base.
2. Confirm src/app/main.cpp, xmake.lua, LICENSE and third-party notices are present.
3. Review xmake.lua and build options without removing dependencies.
4. Configure/build the pinned upstream baseline in an isolated build directory.
5. Record exact commands, tool versions, errors and output in CHAT_HANDOFF.md.
6. Review PR #1's changed files and apply scene-specific patches in a separate commit. Do not blindly merge unrelated scene repository history.
7. Only after a reproducible baseline build, populate DEPENDENCY_AUDIT.md with source-level evidence.

## Import acceptance criteria

- Existing Purple Hole Wallpapers commit history remains reachable.
- Pinned upstream commit and its source history remain reachable.
- Upstream GPL-3.0 and third-party notices are preserved.
- The complete upstream source/build tree is present.
- The source revision is exactly the pinned SHA.
- The import commit contains no unrelated dependency cleanup or renderer rewrite.
- The repository can be built from its own source tree (build result recorded separately).
