---
name: project-workflow
description: Keep Purple Hole Wallpapers focused, verify each stage, make safe repository changes and maintain a useful cross-chat handoff.
---

# Project workflow skill

## Before starting a task

1. Read AGENTS.md, docs/CHAT_HANDOFF.md, docs/UPSTREAM_FORK.md and the relevant part of docs/DEVELOPMENT_PLAN.md. Confirm whether the upstream tree is actually present; do not assume the repository is already a GitHub fork.
2. Inspect current GitHub branch head and files. Do not assume the previous chat's commit is still HEAD.
3. Identify the current roadmap stage and its acceptance criteria.
4. Make the smallest change that advances that stage.

## Decision discipline

- Separate confirmed facts, assumptions and proposed decisions.
- Compare alternatives only when they solve the current requirement.
- Do not add an abstraction for a hypothetical future platform or scene type.
- Do not add audio; audio is explicitly out of scope permanently.
- Do not copy code from linux-wallpaperengine until GPL-3.0-or-later licensing, copyright notices and source provenance are preserved.
- Do not combine shader API conversion with visual redesign.

## Verification

- For source edits, inspect the final diff and run relevant build/tests.
- For shader edits, run glslangValidator and spirv-val.
- For Vulkan edits, run with validation layers where available and report warnings/errors.
- For X11 edits, test actual EWMH behavior on the target desktop environment.
- Never report a test as passed if it was not executed.

## GitHub changes

- Keep commits focused and messages descriptive.
- Verify the new commit and branch head after every write sequence.
- Do not overwrite concurrent user changes; use expected-head checks where available.
- Preserve source asset provenance and licenses. Distinguish the current preparation repository from the not-yet-imported upstream codebase.

## Handoff maintenance

Update docs/CHAT_HANDOFF.md whenever architecture decisions, project stage, tested behavior, or next task changes materially. Include:
- current commit SHA;
- what files changed;
- commands actually run;
- test results;
- unresolved issues;
- one clear next task.

Do not turn the handoff into a full design document. Keep detailed architecture in DEVELOPMENT_PLAN.md.

## GitHub-first collaboration and local verification

Follow [docs/AGENT_WORKFLOW.md](../../../docs/AGENT_WORKFLOW.md). Inspect the connected GitHub repository, current branch and relevant files before requesting local source dumps. Reserve user-run commands for build/runtime/hardware/Vulkan/desktop/visual/performance checks and genuinely local-only changes. Keep terminal requests small and bounded; do not ask for full logs or recursive dumps. Distinguish remote repository state from the user's unpushed local state, and never claim local build or runtime success from source inspection alone.
