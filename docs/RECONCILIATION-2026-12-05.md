# Repository Reconciliation — 2026-12-05

> **Historical snapshot note:** The original reconciliation below records earlier pre-publication states. PRs #23–#32 have since merged; all four v0.1.0 packages were published and hosted Registry consumer acceptance passed. The current authoritative state is in root `PROJECT-STATUS.md`, `docs/PROJECT-ROADMAP.md`, and `HANDOFF.md`. Preserve the dated evidence below; do not follow superseded PR counts, SHAs, or release instructions.

## Final publication update — 2026-12-05

- GitHub `main` after PR #32: `b6e8703b616d752f10f6d658a172458b58f56050`.
- PRs #29–#32 are merged. Tag `packages-v0.1.0` published all four packages (Actions #47533407391).
- Authenticated Registry installation and packaged consumer smoke acceptance passed in verify-only run #47537526562; publish was skipped and no republish occurred.
- Post-merge `main` CI run #47540016043 passed.
- Eight Draft PRs remain open: #14–#20 and #28. Native Broker Phase 1 remains NOT ACCEPTED / Production NO-GO.
- No GitHub Release exists. Package visibility/access review, clean-machine first run, external client setup, release notes, and upgrade/rollback remain open.
- The original dirty local checkout and all research worktrees remain preserved. The current documentation/decision/workspace work is isolated under `.worktrees/docs-release-status-reconciliation-20261205`.

## Earlier post-merge update — 2026-12-05

- GitHub `main` is `884d8737df81ff04d6e040643a92cd5476294a1a`.
- PR #25 (Admin Panel endpoint-profile CRUD) merged as `d49623b16a0b2e6107c74fe50e9af5e1a2821d0e`. Its manual browser CRUD and live local STDIO fixture acceptance had passed before merge; hosted Windows / Node.js 22 workflow #113 passed.
- PR #23 (dependency-security ledger reconciliation) merged as `884d8737df81ff04d6e040643a92cd5476294a1a`. The ledger now records PR #22's `minimatch@11.0.10` remediation. The GitHub Dependabot alert itself remains unverified.
- The post-merge `main` push workflow #47488605615 completed successfully on 2026-12-05.
- PRs #13–#20 remain eight open Draft PRs. PR #13's proposal to keep Raya Agent in this repository conflicts with the approved 2026-11-05 separate-repository architecture decision. PR #14 is a shared-client design proposal; PRs #15–#20 remain isolated test/native research. None is Production acceptance.
- Route C is merged. Route B remains Phase 1 NOT ACCEPTED / Production NO-GO. Route D still requires deliberate package publication and Release 1.0 acceptance.
- The original dirty local worktree and all pre-existing worktrees remain preserved. The post-merge documentation changes are being prepared in a separate detached worktree at `884d873`; no user worktree was reset, cleaned, staged, committed, or pushed.

## Scope and safety

This reconciliation compares current GitHub `main`, the older local feature branch, open PRs, and the original dirty worktree. A separate clean worktree was created from current `origin/main`; Route C was then transferred into that worktree as a narrowly scoped change set.

The original dirty worktree and all pre-existing worktrees were preserved without reset, cleanup, deletion, or file movement. Only the explicit Route C allowlist was staged in the separate integration worktree; the disposable `.acceptance/` harness was excluded. No PR was merged or closed. No live service, tunnel, API credential, or runtime setting was changed.

## Git snapshot

- GitHub `origin/main`: `28a9264e52d20529b2718d38767eb1c8adec3378` (includes merged PR #24).
- Local `main` ref in the original repository: `16b018109fa66de0166f36af010b3e9cf187fd76`; it was stale and 8 commits behind `origin/main`.
- Original local branch: `security/hardlink-alias-policy-probe` at `017f08fabe88be725be5c2834bd5f15983cade7b`, matching its origin branch.
- Compared with current `origin/main`, the original local branch has 9 branch-only commits and is missing 8 main-only commits. It is divergent, not a fast-forward candidate.
- A non-mutating merge simulation reported conflicts in 15 paths, including `HANDOFF.md`, `docs/CURRENT-STATUS.md`, `docs/PROJECT-ROADMAP.md`, `docs/DEPENDENCY-SECURITY-20261101.md`, `package.json`, `package-lock.json`, smoke tests, Admin Panel files, and native research notes. A whole-branch merge is not a safe transfer strategy.
- Current `origin/main` already contains modular packages, publishing/CI workflows, later dependency security updates, and PR #24 credential recovery through separately merged PRs. Do not replay old branch commits just because they are branch-only by SHA.
- Dependency versions differ: the old committed branch has `minimatch@11.0.1`, the original dirty package manifest has `11.0.8`, and current main has `11.0.10` plus `cross-spawn@7.1.2`. Do not replace current main's root manifest or lockfile with the old branch/dirty versions.

## Preservation inventory

The original worktree remains dirty: 23 tracked files modified and 38,935 recursively counted untracked files. Most untracked files are under `broker-prototype-v2-20261106` (32,812) and `tools` (5,950), with additional native probes, docs, packages, workspaces, backups and logs. These were not bulk-copied, cleaned, or pruned.

The separate credential-recovery worktree was clean. The separate Stage 5 worktree contains extensive modified and untracked prototype work and was preserved.

## GitHub PR inventory

Ten PRs are open after creating Route C PR #25:

- PR #23 — dependency-security ledger reconciliation; non-Draft, documentation-only, currently mergeable.
- PRs #13–#20 — eight Draft PRs covering roadmap/security documentation and isolated Broker research/tests. They remain research/test work, not Production acceptance.
- PR #24 — Admin Panel offline API credential recovery; merged into `main` on 2026-12-04.
- PR #25 — Admin Panel endpoint-profile CRUD; open, Windows / Node.js 22 hosted CI passed (workflow #113).

PR #24 is already part of current main and was not replayed. PR #23 was not merged as part of this task.

## Security finding in the original dirty worktree

The dirty local Admin Panel `server.mjs` was not safe to copy wholesale. Besides endpoint-profile CRUD, it also imported an experimental privileged-helper implementation, added tunnel process adoption code, and replaced the existing `buildTunnelEnvironment(...)` allowlist with `{ ...process.env, CONTROL_PLANE_API_KEY: apiKey }`. That would have weakened the child-process environment boundary already present in current main.

Those unrelated changes were excluded. The isolated Route C transfer retains the current-main import of `./child-env.mjs` and the call to `buildTunnelEnvironment`; it does not include privileged-helper or adopted-tunnel code. The credential-recovery implementation and documentation from PR #24 remain intact.

## Route C transfer into the isolated current-main worktree

Validation / PR worktree: `.worktrees/reconciliation-main-20261205`, branch `feature/admin-panel-endpoint-profiles`, commit `c07a4928544126f04d10fa639e0625ba348c21bb`, based on `28a9264e52d20529b2718d38767eb1c8adec3378`.

Transferred only the endpoint-profile and first-run setup slice:

- Authenticated API routes: read profile configuration, create/update profiles, and remove profiles.
- Serialized profile writes and connect/disconnect transitions through one queue to avoid concurrent read/modify/write and active-session races.
- Duplicate create IDs are rejected; an update cannot rename the profile or target a missing profile.
- Connected profiles cannot be edited or deleted.
- Endpoint configuration stores environment-variable references, not secret values; the existing public endpoint listing continues to omit command/environment details.
- Admin Panel UI now provides add/edit/remove controls and a JSON profile editor.
- Added safe first-run templates for panel and runtime configuration, a first-run setup guide, and focused tests.
- Preserved PR #24 credential recovery, the current tunnel child environment allowlist, and all current-main security behavior.

The transfer deliberately did not include the unrelated privileged-helper feature, tunnel process adoption, or the stale root package manifest/lockfile changes from the original dirty tree.

## Validation on the isolated worktree

- `npm ci --ignore-scripts`: PASS; 209 packages installed, 214 audited, zero vulnerabilities.
- `npm run lint`: PASS.
- `npm test`: PASS — 42 core checks, 34 format/tool checks, authenticated HTTP initialize/unauthorized checks, and 36 URL-security checks.
- `npm --workspace @ijoolaie/bridge run check`: PASS.
- `npm --workspace @ijoolaie/bridge test`: PASS — 18/18 tests, including authenticated create/update/delete, duplicate-create rejection, secret non-persistence, connected-profile mutation guards, and first-run template checks.
- `npm run verify:modular`: PASS — Core 6/6, Bridge 18/18, Stack 3/3, and all four consumer profiles (`core-only`, `local-mcp-only`, `bridge-only`, `full-stack`); final marker `RAYA_MODULAR_PACKAGE_ACCEPTANCE_OK`.
- `npm audit`: zero vulnerabilities.
- `npm pack --dry-run`: PASS — Core 4 files, Local MCP 6, Bridge 12, Stack 4. Bridge package includes both new first-run templates.
- `git diff --check`: PASS.
- Security boundary check confirmed the Admin Panel server still imports `buildTunnelEnvironment` from `child-env.mjs` and uses it to construct the tunnel child environment.

These local validation results were completed on the isolated integration worktree before commit. Human browser and live local MCP acceptance also passed. Hosted Windows / Node.js 22 CI passed on PR #25 (workflow #113); this does not claim Production Broker acceptance, package publication, or Release 1.0.

## Current route disposition

1. **Route A — modular packages:** present in current main; local clean-consumer verification passed.
2. **Route B — Native Broker/Provisioner:** Phase 1 remains NOT ACCEPTED; Production remains NO-GO. Draft research PRs and isolated native tests do not change this gate.
3. **Route C — Admin Panel endpoint-profile CRUD:** implemented in the isolated current-main worktree. Human visual review and manual create/save, edit/save, and delete acceptance passed. A live acceptance run through the authenticated Admin Panel API also passed: a disposable STDIO MCP fixture connected, advertised `ping`, returned `pong` when invoked, disconnected, and its temporary profile was removed. It is committed in PR #25; hosted CI passed (workflow #113), while independent review and merge remain open.
4. **Route D — CI/release:** local validation passes. Hosted CI for PR #25, package publication, and Release 1.0 acceptance remain pending.

The roadmap authority mismatch was corrected in `docs/PROJECT-ROADMAP.md`: root `PROJECT-STATUS.md` is the current route/integration snapshot; `docs/CURRENT-STATUS.md` is a historical engineering log.

## Next safe steps

1. PR #25 hosted CI passed; no independent review is recorded. Keep it open until a deliberate merge decision.
2. PR #23 was independently inspected: one documentation file, four insertions/four deletions, hosted Windows / Node.js 22 CI passed, no review comments, and GitHub reports mergeable/clean. Its ledger update accurately records PR #22's merged `minimatch@11.0.10`; the separate Dependabot alert state remains unverified. Do not merge either PR without a separate explicit decision.
3. Keep Native Broker research separate; do not connect prototypes to Production handlers or weaken Phase 1 gates.
4. Do not merge, publish, tag, or deploy without a separate explicit decision.

## Route C human acceptance session — started 2026-12-05

- Started the Admin Panel from the isolated current-main worktree as managed Node process PID 24112 on loopback port 8876 (the initial process was restarted to load the port-rendering polish).
- Created a disposable acceptance workspace under `%LOCALAPPDATA%\Temp\RayaC-Acceptance-20261205`, with its own panel/runtime configuration and an empty MCP endpoint registry. The only allowed root is that disposable folder; `powershellEnabled` is false.
- The panel is configured not to use the real workspace, tunnel executable, API credential, or MCP endpoint profiles. No tunnel start/stop/restart or credential operation was invoked.
- Unauthenticated requests to both the panel root and `/api/status` returned HTTP 401, confirming the token gate is active.
- The pre-existing `tunnel-client` process (PID 20916) remained present after startup; the panel acceptance session did not modify it.
- The panel startup emitted its one-time loopback link and invoked the browser opener. The token is intentionally not copied into this report or chat.
- Human visual review and interactive create/edit/delete acceptance: **PASS**. User confirmed that adding/saving a profile, editing/saving it again, and deleting it all succeeded in the browser UI.
- The user also tried Connect on the deliberately non-server sample profile (`command: node`, `args: ["--version"]`). The process exits immediately after printing the Node version, and the panel returned `MCP error -32000: Connection closed`. This is the expected negative-control outcome; it does not indicate CRUD failure and does not count as a successful live MCP connection test.
- Visual-review polish: the About page now renders the actual configured panel port instead of hard-coding 8766. Bridge syntax checks passed, Bridge tests passed 18/18 after this change, and `git diff --check` passed.
- Final local recheck after manual acceptance: `npm run lint` PASS; `npm test` PASS (42 core, 34 format/tool, authenticated HTTP initialize, 36 URL-security checks); `git diff --check` PASS. Post-test `git status` showed no unexpected files or changes beyond the already documented Route C worktree changes. The test run did not alter the disposable acceptance workspace.
- Live Route C connection acceptance: **PASS** through the running Admin Panel on loopback port 8876, using the existing authenticated `/api/mcp/*` routes and a dedicated local STDIO fixture in `.acceptance/`. The disposable profile was created, connected, discovered `ping`, invoked it and received `pong`, disconnected, and was removed successfully. The automated runner exited with code 0; all six reported stages (`profile`, `connect`, `discovery`, `invocation`, `disconnect`, `cleanup`) passed. The fixture and runner files remain under the isolated worktree's untracked `.acceptance/` directory; no production package source or existing live MCP profile was modified.