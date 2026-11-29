# Agent collaboration workflow — GitHub-first, local verification

This project is maintained through a shared GitHub repository, while the user's Linux workstation is the target environment for hardware- and desktop-dependent verification. Do not make the user act as a file-dumping interface.

## 1. Default division of work

**Use GitHub as the primary source for repository understanding.** Before requesting source files, command output, or logs from the user, inspect the connected repository yourself. Read the current branch and commit, `AGENTS.md`, `docs/CHAT_HANDOFF.md`, the relevant plan section and the relevant skill. Then inspect the exact files, call sites, configuration and related tests needed for the task.

The agent should independently handle work that can be grounded in repository content:
- reading and comparing source files, shaders, scripts, build definitions and configuration;
- tracing references, call sites, includes, ownership and dependency relationships;
- reviewing algorithms, mathematics, data layouts and API usage;
- drafting patches, documentation, tests and focused commits/PRs;
- checking repository history, branch divergence and source provenance.

Do not ask the user to repeat information already present in repository files or earlier conversation output.

## 2. What requires the user's workstation

Ask for local execution only when the result depends on the user's actual environment or on changes not present in GitHub:
- compiling/running on the target Linux installation;
- actual Vulkan loader, driver, GPU, surface, extension, format or validation-layer behavior;
- visual output, screenshots, artifacts, input behavior, desktop integration and window-manager behavior;
- real FPS, GPU timings, memory use, frame pacing and power/performance measurements;
- confirming local uncommitted changes, local branch status or files that have not been pushed.

A source-level inspection is not a substitute for a hardware run. Conversely, do not request a hardware run to answer a question that can be settled from the checked-in source.

## 3. Remote and local state must remain distinct

GitHub content is the shared repository state, not proof of the user's current working tree. A local branch, uncommitted edit, generated file, build result or screenshot is invisible until the user supplies it or publishes it.

Before any edit through GitHub:
1. Re-check the target branch head and fetch fresh contents/SHAs for every file being changed.
2. Work on a focused branch unless the user explicitly directs otherwise; do not casually commit directly to `main`.
3. Do not overwrite, reset, clean, merge, rebase, cherry-pick or push the user's local work.
4. Never infer that a local-only branch or commit exists remotely.
5. After writes, verify the resulting commit and branch head. Clearly state the branch/PR and whether the change has or has not been merged.

When local and remote state may differ, say exactly which one is being discussed. Do not claim a local tree is clean or synchronized without fresh evidence.

## 4. Keep terminal requests small

The user has reported that large pasted command blocks and large logs are error-prone. Treat concise diagnostics as a project requirement:
- Prefer one short, self-contained command (or a small logically related pair) per request.
- Aim for 5–15 command lines. Avoid long shell scripts, heredocs, embedded Python programs and multi-stage command chains.
- Query only the needed files/line ranges. Prefer targeted `grep -n`, bounded `sed -n`, `git status --short --branch`, and `git --no-pager log -n N --oneline`.
- Never request an unrestricted recursive dump or a whole build log. Filter logs for the relevant error/context and cap output with `head`/specific ranges.
- If an output is still too large, narrow the next request rather than asking the user to paste it all.
- Ask for the minimum evidence that distinguishes the competing hypotheses; do not run broad audits on the user's machine merely for completeness.

## 5. Reporting and evidence

Separate findings into:
- **Confirmed from GitHub/source** — cite the relevant path, symbol and branch/commit.
- **Confirmed locally** — only facts shown by the user's current command output.
- **Not yet verified** — build, runtime, visual or performance claims that still require execution.

Never claim that a build, test, shader compilation, Vulkan validation, screenshot capture or benchmark passed unless it was actually run and its result is available. If a local check is necessary, explain what it proves and request only the minimal command needed.

## 6. Handoff

Keep `docs/CHAT_HANDOFF.md` concise. Record the current remote branch/commit separately from any user-confirmed local branch/commit. Include the next concrete task, the checks actually run and any local-only verification still required. Link to this document instead of repeating the full collaboration policy in every skill.
