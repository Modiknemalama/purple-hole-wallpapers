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

## Recommended safe Git procedure

Perform this locally after confirming the current main HEAD and making a backup. Do not force-push or rewrite main.

```bash
git clone https://github.com/Modiknemalama/purple-hole-wallpapers.git
cd purple-hole-wallpapers

git status --short --branch
git log --oneline --decorate -10
git branch backup/pre-upstream-import

git remote add upstream https://github.com/AzPepoze/linux-wallpaperengine.git
git fetch upstream dbc43d6447609a8845817fe0d5fb5bc473bee625

git show --stat --oneline FETCH_HEAD
git show FETCH_HEAD:LICENSE
```

Before merging, inspect the pinned upstream tree and its license files. If the histories are unrelated, preserve both with an explicit merge commit:

```bash
git merge --allow-unrelated-histories --no-commit FETCH_HEAD
```

Resolve overlapping root documentation deliberately:
- keep Purple Hole Wallpapers README.md and project docs;
- retain the upstream license and copyright notices;
- do not discard upstream source, xmake metadata or third-party notices;
- inspect every merge conflict rather than applying a blanket ours/theirs strategy.

Then inspect the staged tree and commit:

```bash
git status
git diff --cached --stat
git diff --cached --check
git diff --cached -- README.md LICENSE
git commit -m "Import pinned linux-wallpaperengine source base"
```

If Git reports that FETCH_HEAD is not the expected pinned commit, stop. Verify with:

```bash
git rev-parse FETCH_HEAD
```

The result must equal dbc43d6447609a8845817fe0d5fb5bc473bee625.

This procedure intentionally does not force-push, reset main or rewrite existing project commits. If the merge is not clean or the histories are already related, stop and inspect the graph before choosing another strategy.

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
