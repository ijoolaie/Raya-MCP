# Phase 4 — Developer and Workspace Capabilities

Last updated: 2026-12-01
Status: **ACCEPTED / CLOSED** — 2026-12-01
Execution root: isolated staging only

## Scope and exit boundary

Phase 4 delivers bounded local workspace discovery, lightweight project identification, Git inspection workflows, predefined test/check workflows, and diagnostic commands. It does not implement arbitrary shell/Git command execution, a full IDE/project model, MCP management, or observability features assigned to Phase 5.

## Delivered behavior

### Workspace discovery and project metadata

- `workspace_roots` continues to expose only configured allowlisted roots.
- `workspace_list` now returns a structured result with at most 500 entries per directory and an explicit `truncated` flag. Non-Broker enumeration uses a streaming directory iterator and stops after the first extra entry rather than materializing an unbounded directory listing; Broker mode retains its bounded native enumeration.
- Added `workspace_info`. It validates the requested path against configured roots, lists at most 500 entries, reports detected project markers/types, Git metadata presence, and truncation.
- Recognized project markers include Node/package.json, pnpm workspaces, Python, Rust, Go, Ruby, PHP, .NET solution/project files, container files, and `.git`.
- For Node projects, the tool reads `package.json` with a 64 KiB cap and returns only safe metadata: name, version, private flag, package manager, workspace flag, script names (not script command values), and dependency counts.
- When Broker mode is enabled, directory listing and package manifest reads use the Broker-backed client operations; there is no fallback to direct filesystem reads after a Broker failure. Non-Broker mode retains the existing configured-root path validation model.

### Git and test/check workflows

The `run_check` tool remains an enum-based preset interface; it does not accept user-supplied executable names, arbitrary arguments, or shell snippets.

Added presets:
- `git_branch`
- `git_diff_stat`
- `git_changed_files`
- `git_untracked_files`
- `npm_check`
- `npm_test_packages`
- `verify_modular`

Existing presets retained:
- `git_status`, `git_diff_check`, `git_recent_log`
- `npm_test`, `npm_lint`, `pytest`
- `docker_ps`, `docker_compose_ps`

Windows npm checks route only the fixed script names through `cmd.exe`/npm.cmd; all other presets remain direct executable + argument-array launches. Each stdout/stderr stream retains at most 64 KiB of trailing text. The check runner has a 120-second timeout and requests process-tree termination on timeout.

## Acceptance evidence — 2026-12-01

Environment: Windows staging host, Node.js v22.23.2, isolated staging worktree. No production service or original checkout was used.

- `npm run test:workspace`: **WORKSPACE_ACCEPTANCE_PASS checks=32**.
  - Project marker/type classification.
  - Package manifest metadata extraction, script-value redaction, dependency counts, malformed JSON and 64 KiB size rejection.
  - Workspace path normalization and allowlist rejection.
  - Bounded listing/truncation propagation, including a real 501-entry disposable directory fixture proving the 500-entry cap and early stop.
  - Cancellation before and during the inspection boundary.
  - Missing root/list callback validation.
- `node smoke-test.mjs`: **49/49 checks passed**, tool inventory 49. Added end-to-end STDIO checks for `workspace_info`, bounded `workspace_list`, `git_branch`, `git_status`, `git_diff_check`, and `npm_check`.
- `npm run check`: PASS (Node syntax checks, including new workspace module and acceptance test).
- `npm run test:packages`: PASS — Core 6/6, Bridge 11/11, Stack 3/3 (20 total).
- `npm run test:process-lifecycle`: PASS — process lifecycle 21 checks, STDIO shutdown 2 checks, HTTP shutdown 2 checks.
- `npm run verify:modular`: PASS — core-only, local-mcp-only, bridge-only, and full-stack profiles; terminal marker `RAYA_MODULAR_PACKAGE_ACCEPTANCE_OK`.
- `git diff --check`: PASS; only expected LF-to-CRLF working-copy warnings were emitted.
- A first modular verification attempt correctly caught a stale consumer assertion expecting 48 tools. Updated `local-mcp-stdio-consumer-smoke.mjs` to expect the now-authoritative 49-tool catalog; the full modular verification then passed.

## Explicit limitations and residual risks

- Project classification is marker-based discovery, not full parsing or validation of each ecosystem's project format.
- `workspace_list` and `workspace_info` are bounded first-page operations; no continuation cursor, snapshot, or recursive project inventory is promised.
- Node package metadata is limited to 64 KiB and exposes script names only; script command bodies and arbitrary project configuration are not returned.
- Git presets are read-only inspection commands. No commit, checkout, branch creation, merge, push, remote mutation, or PR operation is exposed by this phase.
- `npm_test`, `npm_check`, `npm_test_packages`, and `verify_modular` execute repository-defined scripts. Such scripts may have project-defined side effects; inspect them before invoking in an unfamiliar workspace.
- `run_check` is bounded by output retention and a 120-second timeout, but it is not a managed process session and does not currently provide the Phase 3 MCP cancellation/session lifecycle contract. Timeout process-tree termination remains best-effort on Windows.
- Non-Broker mode continues to use the existing path-validation implementation and is not equivalent to the handle-pinned Broker confinement guarantees. Production remains NO-GO.
- The aggregate `npm test` command was not run in this phase because the repository's existing format/config smoke test mutates `raya-config.json`; focused workspace, smoke, package, process, and modular checks were run instead.
- PowerShell execution remains separately disabled unless explicitly enabled by the runtime environment; Phase 4 does not enable it or make it a prerequisite.

## Closeout

**PHASE 4 ACCEPTED / CLOSED** within the bounded staging scope above.

Phase 5 — MCP management and observability — remains **NOT STARTED** and is explicitly outside this authorization. Production remains **NO-GO**. No commit, push, merge, PR update, release, deployment, or original-checkout modification occurred.

## Superseding project status — 2026-12-01

This is a dated phase handoff/snapshot. Later owner-authorized work has progressed the project through Phase 6. The consolidated current status and full evidence index are in docs/PROJECT-HANDOFF-2026-12-01.md. Phases 1–6 are accepted/closed within their documented isolated staging scopes; Phase 1 acceptance is specifically the bounded NTFS MVP, while the separate 15-row Production-oriented operation matrix remains Partial/Blocked where stronger semantics are unproven. P9-C's complete trusted provisioner/live update transaction remains IN PROGRESS / NOT ACCEPTED and is not a blocker for the immutable-policy Phase 1 MVP. Phase 7 remains NOT STARTED and prohibited. Production remains NO-GO.