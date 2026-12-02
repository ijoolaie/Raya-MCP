# Current Project Status — Raya Local MCP Bridge

Last updated: 2026-12-02

**Status reconciliation (2026-12-02):** See [PRODUCT-STATUS-SYNC-2026-12-02.md](PRODUCT-STATUS-SYNC-2026-12-02.md) for the verified local test reruns, current branch divergence, P9-C disposition and remaining Broker/product blockers. Phases 1–6 remain accepted only within their documented bounded isolated staging scopes; Phase 7 remains not started/prohibited; Production remains NO-GO. P9-C remains IN PROGRESS / NOT ACCEPTED.

Current phase decision: Phase 6 — Integrated Security and Reliability — ACCEPTED / CLOSED on 2026-12-01 for the bounded isolated staging scope. Phases 1–6 are accepted/closed within their documented staging contracts. Phase 7 is NOT STARTED and explicitly prohibited. Production remains NO-GO. See docs/PHASE6-INTEGRATED-SECURITY-RELIABILITY-PLAN-2026-12-01.md and docs/HANDOFF-PHASE6-2026-12-01.md for evidence and residual limits.

## Consolidated handoff and repository baseline

The authoritative consolidated record for Phases 1–6, Broker boundaries, evidence, residual limits and GitHub branch state is docs/PROJECT-HANDOFF-2026-12-01.md. Phases 1–6 are accepted/closed only within their documented isolated staging scopes; Phase 7 remains NOT STARTED and prohibited; Production remains NO-GO.

Repository baseline before this publication: main c967dcb104acbc33b8a4af8087747e8f1c2a8648; feature branch phase1/filesystem-confinement-completion-20261128 at bd2705505002b3824dbad77fde41783bcf30208d, already present on origin. Compare: 62 ahead / 0 behind. The pre-publication worktree contained 34 modified tracked files and 32 untracked files. This is not a claim that the 62 commits were unpushed.
## GitHub feature-branch publication — 2026-12-01

Three implementation/documentation commits were pushed successfully to origin/phase1/filesystem-confinement-completion-20261128 by fast-forward: 42748ee (implementation), d6fc796 (consolidated handoff), and 38f99a3 (default-branch advisory follow-up). The last verified remote head before this ledger-only update was 38f99a383b0f2c672eb9b51a66197f787f101a73; GitHub compare was 65 ahead / 0 behind. The branch has an upstream tracking reference. main remains unchanged. No PR was created or merged.
## Current dependency security follow-up — 2026-12-01

Post-closeout, GitHub reported one vulnerability on default branch main and linked Dependabot alert #9. Isolated audit of main SHA c967dcb104acbc33b8a4af8087747e8f1c2a8648 identified cross-spawn 7.0.6 affected by GHSA-ghv9-86vm-4v8m / CVE-2026-137199 (Windows command injection); npm audit classifies it Critical. The active feature branch is already on cross-spawn 7.1.2 and its npm audit is clean. The earlier “No open alerts” screenshot predates publication of this advisory. Exact alert #9 state/severity mapping is unverified. Main remains vulnerable until a separate minimal security PR is reviewed and merged; this task did not modify main or create/merge that PR. See docs/PROJECT-HANDOFF-2026-12-01.md.
Historical dated notes below are retained as chronology. The latest status and closeout entries supersede earlier phase-state statements.

## Phase 6 final closeout — 2026-12-01

PHASE 6 ACCEPTED / CLOSED for the bounded isolated staging scope.

The owner supplied GitHub Security > Dependabot alerts evidence for ijoolaie/Raya-MCP: the is:open view states “No open alerts”; the closed-alert view showed seven closed alerts. This establishes zero currently open Dependabot alerts and no unresolved open Critical/High Dependabot advisory. It does not establish the individual resolution state of alert #1; this status is not inferred or claimed as fixed/closed. Separately, npm audit --json reported zero vulnerabilities for the current lockfile/registry snapshot.

The implementation and acceptance evidence is detailed in the Phase 6 handoff: HTTP session-admission hardening (13 checks); Phase 5, process lifecycle, workspace and package suites; URL-security and consumer tests; native HANDLE ownership, ACL, namespace, path, concurrency, allocation-failure, rename and reparse/symlink acceptance; stress, disconnect and shutdown cleanup; and all four modular install profiles.

Accepted residual limits remain explicit: arbitrary raw socket loss is not guaranteed to interrupt a handler or synchronous kernel call; process execution is not sandboxed and Windows tree termination uses taskkill /T, not Job Objects; HTTP session ownership is not role/tenant authorization; metrics are in-memory; reboot/power-loss durability is unproven; aggregate npm test was skipped because its format/config smoke mutates raya-config.json; elevated Broker service acceptance was not rerun in this Phase 6 session. No Production acceptance is implied.

No commit, push, merge, PR update, release, deployment, production mutation or original-checkout modification occurred. Phase 7 remains NOT STARTED and prohibited.
## Phase 4 current closeout — 2026-12-01

**Phase 4: ACCEPTED / CLOSED** for bounded developer/workspace capabilities in isolated staging.

Delivered:
- `workspace_list` first-page listing capped at 500 entries, explicit truncation, streaming local enumeration.
- `workspace_info` marker-based project identification and 64 KiB-bounded Node package metadata (script names only).
- Added fixed Git presets (`git_branch`, `git_diff_stat`, `git_changed_files`, `git_untracked_files`) and fixed npm presets (`npm_check`, `npm_test_packages`, `verify_modular`).
- Existing Git/npm/pytest/Docker checks retained; no arbitrary commands or Git mutation commands were added to `run_check`.

Final evidence:
- `npm run test:workspace`: WORKSPACE_ACCEPTANCE_PASS checks=32.
- `node smoke-test.mjs`: 49/49 checks; 49 tools discovered; workspace/project, Git and npm_check paths passed over STDIO.
- `npm run check`: PASS.
- `npm run test:packages`: PASS (20 tests).
- `npm run test:process-lifecycle`: PASS (21 lifecycle + 2 STDIO shutdown + 2 HTTP shutdown checks).
- `npm run verify:modular`: PASS (all four profiles, including full-stack).
- `git diff --check`: PASS.

Limitations: project recognition is marker-based; no recursive project model or listing cursor/snapshot; Git presets are read-only; npm scripts may have side effects; run_check is not a managed session and lacks Phase 3 request-cancellation semantics. Non-Broker path handling is not the Broker's handle-pinned security boundary. Aggregate `npm test` was not run because its existing format/config smoke test mutates `raya-config.json`; focused suites were used. Production remains NO-GO.

## Phase 5 current closeout — 2026-12-01

**Phase 5: ACCEPTED / CLOSED** within the bounded MCP management and observability scope.

Delivered: 49-tool schema/catalog checks; roots/config visibility; serialized allowlisted settings writes; session-scoped diagnostics and safe audit logs; stable structured error responses; process/search ownership isolation; HTTP session-close cleanup and in-flight operation draining.

Final evidence:
- npm run test:phase5: TOOL_ERRORS_ACCEPTANCE_PASS checks=19; PHASE5_HTTP_ACCEPTANCE_PASS checks=18.
- node smoke-test.mjs: 49 tools, 50 STDIO checks passed.
- npm run test:process-lifecycle: 21 lifecycle + 2 STDIO shutdown + 2 HTTP shutdown checks.
- npm run test:workspace: WORKSPACE_ACCEPTANCE_PASS checks=32.
- npm run check: PASS.
- npm run test:packages: PASS (Core 6/6, Bridge 11/11, Stack 3/3).
- npm run verify:modular: PASS across all four profiles.
- HTTP authentication, Local MCP STDIO/HTTP consumers, and Bridge STDIO/HTTP consumer smoke tests passed.

Accepted limits: metrics are in-memory and reset on restart; SDK schema-validation errors remain SDK-level; HTTP ownership is MCP-session scoped rather than role/tenant authorization; STDIO is a single process owner; process execution is not a sandbox and Windows tree termination uses taskkill /T, not Job Objects. Aggregate npm test was not run because its existing format/config smoke test mutates raya-config.json; focused acceptance suites were run. Production remains NO-GO.

## Historical Phase 6 current execution snapshot (superseded by final closeout) — 2026-12-01

**Historical checkpoint (superseded): Phase 6 was IN PROGRESS at this point; the final closeout below records its later acceptance.** The owner authorized this phase through completion and prohibited Phase 7. The first implementation slice hardens HTTP session admission: request JSON is now parsed and validated before allocating an MCP session, and a new session is created only for a complete `initialize` request (protocolVersion, capabilities and clientInfo). This prevents malformed, oversized, batched, or non-initialize requests from allocating session state before rejection.

Evidence so far: `npm run test:phase6` — `PHASE6_HTTP_BOUNDARY_ACCEPTANCE_PASS checks=13`; `npm audit --json` — 0 vulnerabilities in the current registry snapshot (213 production dependencies, 222 total including optional); `npm run check`; `npm run test:phase5` (19 + 18); process lifecycle (21 + 2 + 2); workspace (32); Core/Bridge/Stack tests (20); modular verification (four profiles); Local MCP smoke (49 tools / 50 checks); HTTP auth, URL security (36), STDIO/HTTP consumer tests; and focused native race, allocation-failure, HANDLE ownership, ACL, namespace, request-scope and publication stress suites. Exact native results and blocked cases are in `docs/HANDOFF-PHASE6-2026-12-01.md`.

**Updated acceptance limits:** the owner reran `test:native-rename-relative` in elevated PowerShell and it passed all 15 checks, including reparse-leaf and parent-replacement defenses. `test:native-reparse-parity` passed for directory junctions and absolute, relative, file, directory and Unicode symlinks; metadata and HANDLE cleanup matched expectations. The earlier EPERM blocker is resolved. Raw HTTP socket loss is not an MCP cancellation guarantee; cleanup after handler settlement is tested, but arbitrary socket loss is not claimed to interrupt a handler or synchronous kernel operation. GitHub Dependabot alert #1 status/severity remains externally unverified; npm audit is clean for the current lockfile snapshot but does not query GitHub alerts. This is the remaining Phase 6 closure gate because an unresolved Critical/High advisory blocks closure. The aggregate npm test remains intentionally unrun because its format/config test mutates raya-config.json. No Production acceptance is implied.

Phase 7 remains **NOT STARTED and out of scope**. No commit, push, merge, PR update, release, deployment, production mutation, or original-checkout modification occurred.


**Authoritative phase decision:** Phase 1 is ACCEPTED for the scoped opt-in Windows NTFS staging MVP. This is not Production acceptance; Production remains NO-GO. See `docs/PHASE1-MVP-CLOSEOUT-2026-12-01.md` for exact final evidence, accepted limits, deferred work and handoff.

## Current decision — practical Phase 1 closeout boundary

Phase 1 is scoped to an **opt-in isolated Windows NTFS filesystem MVP**, not Production acceptance. The MVP supports the 14 filesystem modes other than edit_block, under the bounded contracts recorded in the acceptance matrix. Broker-backed edit_block stays disabled/fail-closed. Production dispatcher migration, installer, production ACL policy and release are separate Phase 7/8 gates.

**Phase 1 MVP blockers are CLOSED as of 2026-12-01:** the same-SID/different-Windows-logon-session isolation test, malformed client.policy service-start rejection/restoration, TokenSessionId query-failure injection, roots.policy/root-identity positive and negative startup checks, enabled-operation acceptance, bounded search, mutation-disconnect semantics, lifecycle/recovery/cleanup, and final local verification have passed in disposable staging. The accepted boundary and evidence are recorded in `docs/PHASE1-MVP-CLOSEOUT-2026-12-01.md`. This is not Production acceptance.

Accepted MVP limits: NTFS only; one configured client/session per service instance; UTF-8-only content; bounded first-page non-snapshot listing/search; no stable pagination; create-only/no-overwrite writes; single-root sequential batch reads; bounded operation/search sizes; post-dispatch mutation disconnect may return commitState=unknown. No blind retry or rollback is claimed. edit_block remains unsupported.

Move to Phase 2: exhaustive Broker-internal cancellation/reaper and fault schedules, stable pagination/snapshot listing, binary semantics, cross-root batch, overwrite/edit, non-NTFS providers, full roots.policy ReplaceFileW updater/backup/rollback/1177 recovery, and OS-crash/power-loss durability. For the Phase 1 MVP, roots.policy is provisioned once by verified no-replace publication and remains immutable while installed; the read-only inventory and shared startup gate remain in place. Production remains NO-GO.

## Latest local verification after scope decision and candidate fix — 2026-11-30

- MSVC native Broker build completed with /W4 /WX.
- Focused native tests passed: roots.policy inventory planner (8), ReplaceFileW result classifier (5), strict roots.policy parser (19), and startup/update gate (4).
- npm test passed: core smoke (42), format/config (34), HTTP auth/initialize, URL security (36), and Broker client config checks.
- npm run lint passed; npm run verify:modular passed all four profiles and reported RAYA_MODULAR_PACKAGE_ACCEPTANCE_OK.
- npm audit --omit=dev reported 0 vulnerabilities.
- Focused PowerShell runner syntax parse passed; git diff --check exited 0 (only expected LF/CRLF normalization warnings).
- Superseding 2026-12-01 result: `run-roots-policy-v2-acceptance.ps1 -RunSameSidSessionIsolation` passed the real second Windows logon session test, malformed client.policy startup rejection/restoration, root File ID mismatch rejection/restoration, candidate/inventory/gate/parser/identity tests, and cleanup. Markers: `SAME_SID_TWO_WINDOWS_SESSION_ISOLATION_PASS`, `ROOTS_POLICY_V2_ELEVATED_ACCEPTANCE_PASS`, `CLEANUP_VERIFIED`. The full framed acceptance had already passed its terminal Broker marker. The remaining work is Phase 2 hardening and later Production/setup gates, not a Phase 1 MVP blocker.

## P9-C serialization gate accepted in disposable staging; updater preflight accepted

- Added a named global mutex shared by Broker startup and the planned offline roots.policy updater. The service acquires it after service-identity verification and before opening/reading trusted configuration, then holds ownership through startup, runtime, shutdown cleanup, and release before reporting STOPPED.
- The mutex DACL is protected and checked on the opened object: exactly three non-inheriting full-access allow ACEs for SYSTEM, BUILTIN Administrators, and the Broker service SID. The updater must use the same object and validate the same DACL before checking SCM STOPPED while holding the gate. The mutex owner is not constrained because either the service or an authorized elevated updater may create the object; an untrusted pre-creation/ACL interference can cause denial of service, but validation failure is fail-closed and does not authorize policy mutation.
- Gate waits are bounded to 30 seconds. During service startup, the wait loop advances SCM START_PENDING checkpoints/wait hints once per second. WAIT_ABANDONED is surfaced distinctly; startup then relies on the existing strict HANDLE inventory/planner and does not auto-promote 1177.
- Added `--roots-policy-gate-test`: protected DACL validation, cross-thread exclusion while held, and abandoned-mutex observation/reacquisition. The test passes. MSVC `/W4 /WX` build and focused PowerShell runner syntax check pass.
- User-run focused Elevated acceptance passed after gate integration: gate tests, service startup, negative File ID startup rejection, restored-policy restart, and cleanup all passed. The serialization prerequisite is accepted for this staging fixture.
- Added a read-only `--roots-policy-update-preflight` path and inserted it into the focused Elevated runner after service image configuration and before service start. It acquires the shared gate, queries SCM while holding it, requires `SERVICE_STOPPED` and PID 0, pins ProgramData/config directory handles, inventories active/candidate/backup, and currently accepts only a valid ACTIVE_ONLY baseline. It never mutates files.
- The read-only updater preflight passed the user's Elevated disposable run while holding the shared gate and requiring SCM STOPPED/PID 0; it reported ACTIVE_ONLY and completed cleanup.
- Candidate fixture correction history: the first two Elevated attempts exposed Win32 13 because parse_roots_policy_text mutates its input delimiters; the fixture now parses private copies and uses advance_roots_policy_generation. The next attempt exposed Win32 1307 (ERROR_INVALID_OWNER) because the elevated fixture had not enabled SeRestorePrivilege before assigning the service SID as candidate owner. The fixture now enables that privilege only in its dedicated elevated test process; production Broker runtime is unchanged. The latest full Elevated run passed: `PASS candidate is published as newer pending generation without changing active`, `ROOTS_POLICY_CANDIDATE_FIXTURE_TEST: PASS`, `ROOTS_POLICY_V2_ELEVATED_ACCEPTANCE_PASS`, and `CLEANUP_VERIFIED service=absent brokerProcesses=0 fixture=absent image=absent buildOutputs=absent`. No active policy replacement occurred.
- Phase 1 MVP does not expose in-place roots.policy updates. Initial no-replace publication, strict read-only inventory and shared startup gate remain; policy is immutable while installed. ReplaceFileW transaction, backup/rollback, 1177 recovery and crash/power-loss durability are Phase 2 hardening, not Phase 1 blockers.
- No commit, push, merge, PR update, production changes, or original checkout changes. Phase 1 remains IN PROGRESS / NOT ACCEPTED; Production remains NO-GO.


## Current addendum — 2026-11-30

- **Superseding P9-C Elevated acceptance:** the user reran `run-roots-policy-v2-acceptance.ps1` from Elevated PowerShell after the candidate-generation and fixture-privilege corrections. All 8 inventory planner cases, 4 gate cases, 5 ReplaceFileW outcome-classifier cases, candidate-generation regression, 19 strict parser cases, filesystem identity test, duplicate physical HANDLE rejection, read-only updater preflight, and candidate publication/inventory/deletion fixture passed. The candidate was recognized as a newer pending generation while active remained unchanged. The disposable service started after v2 policy/NTFS/volume-file identity/protected-DACL validation; a tampered root File ID failed closed (`win32Exit=5`); restoring the original policy allowed startup again. Final marker: `ROOTS_POLICY_V2_ELEVATED_ACCEPTANCE_PASS`; cleanup marker: `CLEANUP_VERIFIED service=absent brokerProcesses=0 fixture=absent image=absent buildOutputs=absent`. This accepts the tested roots.policy read-only inventory, candidate-fixture and startup-validation slice in disposable staging only; it does not accept a live updater transaction.
- The startup failure was caused by reusing the active policy HANDLE after inventory had advanced its file pointer to EOF. `read_roots_from_config` now explicitly seeks that same HANDLE to `FILE_BEGIN` before the strict second read. The focused native build `/W4 /WX`, planner/classifier/parser/identity tests and `git diff --check` passed after this correction.
- **P9-C Phase 1 boundary:** no mutating `roots.policy` updater is required or exposed by the Phase 1 MVP. The tested scope is initial no-replace publication, immutable-while-installed policy, strict read-only HANDLE-based inventory, shared startup/update exclusion gate, candidate-only fixture publication/inventory/deletion, and service startup validation. The live `ReplaceFileW` transaction, mandatory backup/rollback, 1177 recovery/promotion, crash/reboot and power-loss durability remain Phase 2 hardening. Trusted product provisioning and production rollout remain later release work.

- P9-A service lifecycle changes passed focused unit checks and the user's Elevated disposable SCM run, including service start, restart after forced Broker termination, orphan recovery, graceful stop, deletion, and cleanup.
- ADR-0002 SID-only v2 client policy/runtime-session binding remains implemented in staging.
- roots.policy v2 is implemented in the isolated Broker: strict version/generation/record parsing; 1..8 roots; canonical lowercase IDs; duplicate ID, case-insensitive leaf, and physical identity rejection; NTFS-only admission; live volume serial + 128-bit File ID verification; and registry-level duplicate-HANDLE identity defense.
- The disposable fixture writer now generates v2 policy records from actual root HANDLE metadata. MSVC /W4 /WX build, 19 parser/contract assertions, and a real temporary-filesystem identity test pass.
- The user ran run-roots-policy-v2-acceptance.ps1 from Elevated PowerShell on 2026-11-30. The duplicate-HANDLE registry rejection, positive service startup, fail-closed startup on a tampered File ID (Stopped; Win32 exit 5 / ERROR_ACCESS_DENIED), restored-policy restart, and cleanup all passed. Final evidence: ROOTS_POLICY_V2_ELEVATED_ACCEPTANCE_PASS and CLEANUP_VERIFIED (service/processes/fixtures/image/build outputs absent). P9-B is ACCEPTED IN DISPOSABLE STAGING only.
- P9-C implementation slice: the disposable fixture policy writer now validates each root's NTFS type, directory/non-reparse status, service-SID owner, protected DACL, and 4 exact staging ACEs on the same opened HANDLE from which volume serial and 128-bit File ID are read. This removes the prior separate-open gap between ACL validation and identity capture. It still uses the existing staging fixture ACL, including the Administrators full-control ACE; this is not approved product policy.
- The updated native Broker rebuild passed MSVC `/W4 /WX`; the 19-case roots.policy parser suite and real temporary-filesystem identity test passed. Initial roots.policy publication now writes a same-directory `CREATE_NEW` candidate, flushes it, reopens and verifies file type, owner/DACL, exact bytes and the strict v2 parser, then uses same-volume `MOVEFILE_WRITE_THROUGH` without replacement. The user reran the focused Elevated `run-roots-policy-v2-acceptance.ps1` after these changes: root identity/DACL admission, duplicate-HANDLE rejection, positive startup, fail-closed File ID mismatch, restored-policy startup and cleanup all passed (`ROOTS_POLICY_V2_ELEVATED_ACCEPTANCE_PASS`, `CLEANUP_VERIFIED`). Atomic update/backup/rollback, interruption fault-injection, pinned-config-HANDLE provisioning and production-ready trust policy remain incomplete; P9-C remains IN PROGRESS / NOT ACCEPTED.
- New P9-C groundwork: added a conservative `ReplaceFileW` result classifier for the mandatory-backup update path. It treats success as published, 1175/1176 and other documented pre-publication errors as not published, and 1177 (`ERROR_UNABLE_TO_MOVE_REPLACEMENT_2`) as requiring filesystem inventory/recovery; it never retries automatically. Five focused classifier checks pass. The focused Elevated runner now invokes this test. This is classification-only: no update transaction, backup recovery, or production provisioning is wired yet.\n- Trusted provisioning, atomic policy publication/rollback, two-real-session isolation, service-startup client.policy negative acceptance, and token-query failure injection remain pending.
- No commit, push, merge, PR update, production service change, real workspace ACL change, or deployment was performed. Original checkout remains untouched. Production remains NO-GO; Phase 1 remains IN PROGRESS / NOT ACCEPTED.

### Immediate next action
Next: close the remaining Phase 1 client identity/policy blockers in the smallest verifiable sequence. First inspect and add service-start rejection tests for malformed/legacy/trailing-data `client.policy` and deterministic token-query failure injection; then arrange a second real Windows logon session for the same SID and verify snapshot read/close isolation across sessions. Do not simulate a second session by substituting a made-up Session ID. Keep all tests in disposable staging. Once those pass, complete positive/negative/resource-bound evidence for the 14 enabled filesystem modes and run only the final regression suites affected by the remaining changes. Full ReplaceFileW updater/backup/rollback/1177 recovery and crash/power-loss durability remain Phase 2, not the next Phase 1 task. Do not rerun the full framed acceptance runner unchanged.

## Mission
Build a secure, reliable Windows local MCP bridge with practical Desktop Commander-like capabilities.

## Historical Phase 1 snapshot - 2026-11-29

- Active branch: `phase1/filesystem-confinement-completion-20261128`; latest committed and pushed HEAD: `76a8d7b7fe3ae0f151b28f8115e1700a0f29aeea` (`Record successful Phase 1 staging CI validation`); current priority 5-8 changes are local and uncommitted. The isolated staging worktree was clean after publication; the original checkout remains untouched.
- Latest user-provided Elevated run passed filename traversal cap (`scanned=10000`, `308 ms`, `truncated=true`) and content-search deadline (`scanned=85`, `8080 ms`, `truncated=true`), then emitted `BROKER_V2_BINARY_FRAMED_PROTOCOL_ACCEPTANCE_PASS` and `CLEANUP_VERIFIED` with no service, Broker process, fixture or build output remaining.
- Matrix rows 13 and 14 now reflect those results. Both remain Partial; the run does not establish Broker-internal cancellation/cleanup for every operation or Production acceptance.
- Local CI-equivalent checks: workflow YAML parses and its integrated acceptance step/path exists; `npm run lint` passed; `npm test` passed (42 core, 34 format/config, HTTP auth/initialize, 36 URL-security, Broker config); `npm run verify:modular` initially exposed a stale isolated-package smoke expectation (47 vs actual 48 tools), corrected to 48; the full modular verification then passed (`RAYA_MODULAR_PACKAGE_ACCEPTANCE_OK`); `npm audit` found 0 vulnerabilities; `git diff --check` passed.
- `.github/workflows/ci.yml` includes the integrated Elevated Broker/Local MCP runner and a 30-minute Windows job timeout. GitHub Actions run #81 (ID `46271622557`) for exact HEAD `a64b7ec93f2a344c4527d944257355ea8860352f` completed SUCCESS: all 14 native build/test steps, integrated Elevated Broker/Local MCP acceptance, `npm audit`, lint, modular verification and MCP/format tests passed.
- PR #19 and #20 were independently checked as open; their bodies describe isolated research slices only. Existing green workflow runs on their recorded heads do not validate this staging worktree. Both remain Draft/open/unmerged.
- Formal Phase 1: **IN PROGRESS / NOT ACCEPTED**. All 15 production operation rows remain Partial or Blocked. Production remains **NO-GO**. The isolated staging commit was committed and pushed to its dedicated branch; no production service install, trusted-root migration, production dispatcher switch, merge or PR state change was made.

### Historical next action recorded on 2026-11-29

Priorities 1-4 are complete. The user has now authorized priorities 5-8 under `docs/PHASE1-PRIORITIES-5-8-EXECUTION-PLAN.md`, restricted to isolated staging fixtures. Current local lint, npm tests, modular verification, dependency audit and YAML parsing pass. The new Elevated roots-policy/security acceptance and updated Windows CI matrix are not yet remotely validated; do not treat GitHub Actions run #82 as validation of uncommitted changes. Production remains NO-GO.
## Repository and security status â€” 2026-11-27
- Private GitHub repository: https://github.com/ijoolaie/Raya-MCP; default branch `main`; initial source push verified. See HANDOFF.md for the import manifest and exclusions.
- Local baseline checks passed: `npm run lint`; `npm test` (42 core, 34 format/config, HTTP auth/initialize, 36 URL-security checks). The current Local MCP registry reports 48 tools; this does not mean every tool has independent acceptance coverage.
- The default-branch `package.json` now carries the verified dependency overrides `archiver@8.0.0`, `unzipper@0.12.5`, and `minimatch@11.0.1` (with `uuid@11.1.1` retained). PR #8 was merged on 2026-11-26; its Windows CI completed successfully, including the dependency-audit step. The current Dependabot alert #1 state has not been independently queried, so do not claim it is closed until GitHub Security confirms it. See `docs/DEPENDENCY-SECURITY-20261101.md`.
- A local change in `.native-probe/hardlink-sharing-experiment.c` remains uncommitted and preserved; `to-iman-hand-off.md` is ignored and unpushed.

## Overall status
<badge>Active development</badge> Phase 6 — Integrated Security and Reliability is IN PROGRESS. Phases 1–5 are accepted/closed within their documented staging scopes; Production remains NO-GO.

## Phase status
| Phase | Status | Notes |
|---|---|---|
| 0 â€” Baseline and architecture | Implemented; ongoing | Workspace, tool families, threat/acceptance gaps and phase policy documented |
| 1. Filesystem confinement | **ACCEPTED / CLOSED (2026-12-01)** | Opt-in Windows NTFS staging MVP only; bounded operation contracts; Production remains NO-GO |
| 2. Safe filesystem hardening | **ACCEPTED / CLOSED (2026-12-01)** | P2-A through P2-G closed within bounded NTFS staging contracts; reboot/power-loss durability unproven |
| 3. Process lifecycle | **ACCEPTED / CLOSED (2026-12-01)** | Non-sandboxed process management; taskkill /T, no Job Object guarantee |
| 4 â€” Developer/workspace capabilities | **ACCEPTED / CLOSED (2026-12-01)** | Bounded workspace discovery, project metadata, allowlisted Git/npm checks, STDIO integration acceptance |
| 5. MCP management/observability | **ACCEPTED / CLOSED (2026-12-01)** | 49 tools; structured errors, session ownership and diagnostics within documented limits |
| 6. Integrated security/reliability | **IN PROGRESS (2026-12-01)** | HTTP admission, cross-tool, native race/reparse, resource and recovery evidence passed; symlink blocker resolved; GitHub Dependabot alert #1 status/severity remains unverified |
| 7. Setup, UX and compatibility | **NOT STARTED — explicitly excluded by owner** | No Phase 7 work authorized or performed |
| 8 â€” Release/maintenance | Planned | Release candidate and maintenance controls |

## Latest verified evidence (2026-10-30)
- Native isolated build-and-test script completed successfully (exit 0); MSVC compiled the prototype.
- Native harness reported `ok: true`, including parser/root-chain rejection, repeated handle-count checks, bounded-read cap, traversal/missing/type rejection, static junction checks, held-parent child read after rename/outside-junction replacement, child reparse rejection, synchronized descendant swap staying in-root, and configured-root-chain swap failing closed.
- `npm_lint` passed (exit 0); this is Node syntax validation via `node --check`, not comprehensive static analysis.
- Fresh `npm_test` passed (exit 0): 42 core checks, 34 format/config checks, HTTP unauthorized/authenticated initialization checks, and 36 URL-security checks.
- Parent external-finalizer fallback is now independently verified in a disposable child process using Node `--expose-gc`: one transferred HANDLE increased the process count by exactly one, explicit GC triggered finalization, and the count returned exactly to baseline.
- Latest 2026-10-30 native rerun (MSVC x64, exit 0) additionally passed N-API wrapper mutation/deletion and copied-object non-alias tests; Windows leaf-name rejection tests for trailing dot/space, CON/PRN/AUX/NUL, CONIN$/CONOUT$, COM/LPT numeric and superscript forms, and forbidden punctuation.
- Native close handling now routes all direct close operations through a consume-once helper; explicit owner close, finalizer, and root-chain intermediate transition have injected post-close failure coverage. The finalizer test is verified in a disposable `--expose-gc` child. Cleanup-path close failures remain best-effort and aggregate-counted; the injector does not model every kernel failure mode.
- Fresh `npm_lint` and `npm_test` passed after these changes. Full npm test: 42 core, 34 format/config, HTTP auth 401/200, and 36 URL-security checks.

## Latest work â€” 2026-10-30
- Added isolated `openParentRelative`, `inspectParentHandle`, and idempotent `closeParentHandle` APIs; native ownership is now bound to the returned JS object with `napi_wrap` and finalized when the object is collected.
- Added and exercised `readChildFromParent` against the held parent after renaming the directory and replacing its former path with an outside junction. The helper returned the in-root marker (`PARENT-IDENTITY`), not the outside marker.
- Invalid child components, missing child, read-cap rejection, directory child, and child junction/reparse rejection passed. The child-junction case was actually created and rejected (not skipped).
- Repeated successful and failing child reads showed stable process handle counts. Explicit close, double-close, inspection-after-close rejection, and 300 invalid/missing/trailing-path failures also passed with stable handle counts.
- Latest native MSVC build and adversarial harness exited 0; outcomes include the parent-relative read, child reparse rejection, existing descendant race and configured-root-chain race tests.
- Fresh `npm_lint` exited 0. Fresh `npm_test` exited 0: 42 core checks, 34 format/config checks, HTTP unauthorized/authenticated initialization checks, and 36 URL-security checks.
- Added a deterministic child-process finalizer test to the native harness. Under `--expose-gc`, the transferred parent HANDLE raised process handle count from 164 to 165; after explicit GC the N-API external finalizer returned it to 164 on the first collection cycle. Explicit close/double-close remains separately tested.
- Reviewed the harness failure path and moved the finalizer subprocess inside the fixture's outer `try/finally`, so a finalizer-test failure also triggers worker reaping and fixture cleanup. The timeout path kills and awaits the child `close` event before failing.
- Rebuilt and reran the native harness after this cleanup correction; exit 0. Re-ran `npm_lint` and `npm_test`; both exit 0. No create/write API or production integration was added.

## Latest work â€” FILE_CREATE acceptance expansion (2026-10-30)

- Added an eight-independent-process barrier test against one shared leaf. Exactly one FILE_CREATE succeeded and seven received collisions; the created file was zero bytes.
- Added 30 repeated create/collision pairs and verified the current process HANDLE count returned to its pre-loop baseline.
- Added Unicode BMP/supplementary-plane filename creation; ADS colon, `::$DATA`, named-stream `:$DATA`, and control-character leaf names were rejected. An ASCII case-only collision was rejected without replacing the original file. Composed `Ã©` and decomposed `e + combining acute` were distinct files on this NTFS test volume; this is recorded as observed filesystem behavior, not a normalization guarantee.
- Added injected post-create close-status failure. The API throws and increments the close-failure counter, no HANDLE remains leaked, and the already-created zero-byte file remains. This is an explicit commit/outcome ambiguity, not rollback.
- The concurrency harness now uses filesystem ready/go/report barriers and runs with --expose-gc; explicit GC stabilizes child-process HANDLE accounting before and after the race.
- Native MSVC x64 build plus complete native harness exited 0. npm_lint and npm_test exited 0: 42 core checks, 34 format/config checks, HTTP auth/initialize checks, and 36 URL-security checks.
- Added `inspectChildFromParent`: new-child FILE_ID_INFO, volume serial, size and regular/non-reparse metadata are read from a handle-relative child open. The test confirms nonzero 128-bit file ID, same volume as held parent, stable repeated identity, and rejection of missing/traversal/ADS names after parent rename and old-path junction replacement. Node bigint `fs.stat().ino` independently matched the low 64 bits of FILE_ID_INFO on this volume.
- The previous locked build artifact was left untouched. A separately named acceptance-probe addon was built and tested successfully; no uncertain fixture directory was accessed.

## Known blockers and limitations
1. createChildExclusive is an isolated zero-byte create-only prototype; no content-write, overwrite, directory-create, rename, delete, or production integration exists.
2. Native prototype is not integrated with production handlers.
3. Production handlers still perform path validation separately from later path-based filesystem operations; concurrent reparse-point replacement is not ruled out.
4. New-child FILE_ID_INFO and volume-serial readback now pass through a held parent HANDLE, including regular-file/type checks, stable repeated identity, same-volume comparison, nonzero file ID, and missing/traversal/ADS rejection. Broader operation-family race matrices remain outstanding.
5. Therefore production filesystem confinement remains **NOT ACCEPTED as race-free**.
6. The connected ChatGPT catalog currently exposes 45 tools and representative progressive-search lifecycle calls succeed; public tunnel connectivity/health remains unverified. A pre-existing timed-out native build session (PID 22608) remains running and was preserved.
7. Native close failures now pass through a single consume-once helper and increment an observable failure counter; explicit close, finalizer, and root-chain transition failure injection are tested. Cleanup-path close failures remain best-effort and observable only through the aggregate counter; the fault injector simulates a post-close failure status, not every possible kernel/handle-table failure mode.

## Immediate next action

Historical snapshot from before the later explicit authorization: priorities 1-4 were complete at that time. This stop boundary is superseded by the 2026-11-29 user authorization of priorities 5-8, with the staging-only restrictions recorded in `docs/PHASE1-PRIORITIES-5-8-EXECUTION-PLAN.md`.
## Binding execution and documentation policy
See PROJECT-ROADMAP.md and AGENTS.md. In short: deliver each phase as a distinct unit; work pragmatically without lowering acceptance standards; run comprehensive adversarial phase-end tests; continuously update CURRENT-STATUS.md, PROJECT-ROADMAP.md, HANDOFF.md and relevant technical docs; transfer a precise handoff before the next phase. Blocked tests remain blocked, not passed.

## Synchronized held-parent FILE_CREATE race â€” 2026-10-30

Added a separate isolated acceptance pair under `.native-probe`: `handle-relative-create-race-test.cjs` and `handle-relative-create-race-worker.cjs`. The worker opens the configured in-root parent directory and signals the harness only after the parent HANDLE has been acquired. The harness then renames that directory, installs an outside-root junction at its former path, and releases the worker to call the existing `createChildExclusive` primitive through the held HANDLE.

Verified on the current Windows/Node 22 x64 host:
- The synchronized race exited 0. The zero-byte file was created only in the renamed original directory; it was absent from the outside junction target.
- Both in-root and outside sentinel files retained their original bytes.
- The worker's own HANDLE count increased by exactly one for the parent HANDLE and returned to its pre-open baseline after explicit close.
- A second synchronized run injected a worker failure after parent acquisition and after the same parent-path replacement. The worker exited nonzero as expected, its `finally` closed the held parent HANDLE, and no outside file was created.
- The standalone test's temporary fixture was removed in its `finally` path.

The first draft of this new test incorrectly compared the parent harness's process HANDLE count across spawned-child stdio lifetime and failed (165 vs 175); this was test-accounting noise, not evidence of a native leak. The test was corrected to measure HANDLE ownership inside each worker process, after its stdio stream was initialized. The corrected isolated test passed with both workers returning to their own baselines.

The new files are included in `npm run lint` syntax checking. This is additional evidence for the isolated zero-byte FILE_CREATE primitive only. It does not cover a concurrent leaf-name replacement, content writes, overwrite/publish, directory creation, enumeration/search, metadata, move/rename, or production-handler integration. Phase 1 remains IN PROGRESS / NOT ACCEPTED; production filesystem confinement remains NOT ACCEPTED as race-free.

Exact next action: add a synchronized leaf replacement/collision schedule and cleanup-fault coverage, then expand the isolated operation-family matrix. Keep production handlers and dependencies unchanged.

## Live ChatGPT connector and search-session verification â€” 2026-10-30
- The current callable ChatGPT registry exposes 45 `mcp__Raya_MCP_Local__*` declarations. The live `get_config` response confirms Windows / Node v22.23.2, six configured roots, `maxSearches=8`, 15-minute search-session expiry behavior, process sessions and format adapters enabled, and arbitrary PowerShell execution disabled.
- A live filename search for the newly added native race test returned the expected path. The response included an `expiresAt` timestamp 15 minutes after creation. `stop_search` returned `removed:true`; after cleanup, `list_searches` returned an empty list. The six content-search sessions created during this inspection were also explicitly stopped; final live search list is empty.
- This confirms representative end-to-end operation of the connected progressive-search lifecycle. It does not mean all 45 tools have been individually exercised.
- Initial parallel diagnostics produced `MCP server is not initialized`. Sequential retries and subsequent individual calls succeeded. Continue using sequential local MCP calls; root cause of the concurrency/lifecycle error is not established.
- `tunnel-client` was visible in the Windows process inventory (PID 58724), but public tunnel connectivity/health was not independently probed in this continuation. No tunnel restart was performed.
- One pre-existing managed build session remains `running` with `timedOut:true` (PID 22608, `build-handle-relative.cmd`, started 2026-10-30 08:44:22Z). Its last output stopped during MSVC linking. It was not terminated because the prior handoff records a locked build artifact and explicitly requires preserving the uncertain process/artifact; do not start another build to the same output name or kill it without renewed identification/approval.
- `local-mcp-bridge` is not a Git repository (`git_status` exit 128); there is no branch, commit, PR, or remote handoff for this workspace. Documentation and source changes are local files.

## Synchronized leaf-race acceptance expansion â€” 2026-10-30

Extended the isolated standalone harness `.native-probe\handle-relative-create-race-test.cjs` and worker with two additional deterministic schedules. Each worker acquires the parent directory HANDLE and signals readiness before the harness mutates the leaf name and releases it:

- **Regular-file leaf insertion:** the harness writes a temporary sentinel file and atomically renames it to the requested leaf after parent-HANDLE acquisition. `createChildExclusive` returns the expected FILE_CREATE collision; the installed leaf bytes remain exactly `LEAF-CANARY-MUST-SURVIVE`, and no outside file appears.
- **Leaf junction insertion:** the harness inserts an outside-root junction at the requested leaf after parent-HANDLE acquisition. `createChildExclusive` fails on collision without following the junction; no file appears in the outside target and the outside sentinel remains unchanged.

Both worker reports assert that acquiring the parent adds exactly one HANDLE and explicit close returns the worker's process HANDLE count to its pre-open baseline. Worker timeout/error paths now terminate and reap the worker before fixture cleanup; the fixture cleanup verifies expected junction targets before removing them. The standalone harness exited 0 with four outcomes: parent-path swap, injected post-open failure cleanup, regular-file leaf collision, and leaf-junction collision. No temporary fixture remained.

The first implementation of the test's parent-process HANDLE accounting was intentionally rejected after it counted Node child/stdio handles (not the native parent HANDLE); final assertions are made inside each worker process and pass. Fresh `npm_lint` exited 0 (including syntax checks for both new scripts). Fresh `npm_test` exited 0: 42 core checks, 34 format/config checks, HTTP auth/initialize 401/200, and 36 URL-security checks. Note: `npm_test` does not execute this standalone native test; it was run separately against the existing acceptance addon. No native C source, production handler, dependency, runtime setting, service, or tunnel was changed.

This remains isolated evidence for zero-byte `FILE_CREATE` only. It does not establish content-write, overwrite/publish, directory-create, enumeration/search, metadata, or move/rename confinement. Phase 1 remains IN PROGRESS / NOT ACCEPTED as race-free.

Exact next action: broaden the isolated operation-family race matrix, beginning with read/multi-read/tail and directory creation; add cleanup/fault schedules for each family. Keep all production handlers unchanged until the complete Phase 1 gate is accepted.

## Synchronized held-parent child-read race â€” 2026-10-30

Extended the same isolated worker/harness to exercise `readChildFromParent` under synchronized leaf mutation:

- **In-root leaf insertion:** after the worker acquires its parent HANDLE, the harness atomically renames a file containing `READ-IN-ROOT-CANARY` into the requested leaf. The native helper returns exactly those bytes and the expected size; the worker's parent HANDLE count returns to baseline after close.
- **Outside leaf junction insertion:** after parent-HANDLE acquisition, the harness inserts a junction at the requested leaf pointing to an outside directory containing `READ-OUTSIDE-SECRET`. The native helper rejects the reparse point; the worker receives no outside bytes, the outside canary remains unchanged, and its HANDLE count returns to baseline.

The standalone harness now exits 0 with six outcome groups: parent-path replacement for FILE_CREATE; injected post-open worker failure cleanup; regular-file leaf collision; leaf-junction collision; handle-relative read of an inserted in-root leaf; and rejection of a leaf junction during handle-relative read. All worker-local HANDLE accounting passes and no temporary fixture remains. Fresh `npm_lint` and `npm_test` both exited 0: 42 core checks, 34 format/config checks, HTTP auth/initialize 401/200, and 36 URL-security checks. The standalone native harness remains separate from `npm_test` and uses the existing acceptance addon; no native C source or production handler was changed.

This adds evidence for the isolated single-child read helper only. It does not verify production `file_read`, multi-read, tail, directory enumeration, or search under concurrent replacement. Phase 1 remains IN PROGRESS / NOT ACCEPTED.

Exact next action: extend handle-relative read coverage to multi-read/tail semantics and add a handle-relative directory-creation primitive/test; then continue enumeration/search, metadata, write/edit, and move/rename families with cleanup/fault schedules. Keep production handlers unchanged.

## Isolated handle-relative directory creation â€” 2026-10-30

Added a new isolated native API, `createDirectoryChildExclusive(parent, childName)`, in the separate source copy `.native-probe\handle-relative-probe-phase1-dircreate.c`. It reuses the validated single-leaf policy and held parent HANDLE, calls `NtCreateFile` with `FILE_CREATE`, `FILE_DIRECTORY_FILE`, `FILE_OPEN_REPARSE_POINT`, and `OBJ_DONT_REPARSE`, verifies the created object is a directory and not a reparse point, and closes the returned HANDLE through the consume-once helper. The original native C source and production handlers were not changed.

A separate MSVC x64 build script `build-raya-phase1-dircreate.cmd` produced `build\Release\napi_probe_raya_phase1_dircreate.node` (164,352 bytes; build exit 0). This unique source/object/library/addon naming avoids the old timed-out build's locked artifact. The standalone test `.native-probe\handle-relative-dircreate-race-test.cjs` exited 0 with four outcome groups:
- Parent directory renamed and old path replaced with an outside junction after the worker acquired its HANDLE; the new directory was created only beneath the renamed original parent.
- Existing directory collision returned the expected failure and preserved its marker file.
- Outside-root junction inserted at the new directory's leaf caused a collision without following or changing the outside target.
- Injected post-create close-status failure was surfaced and counted; the directory remained committed (ambiguous outcome), and the worker's parent HANDLE returned to baseline.

Every worker report verified exactly one additional HANDLE while the parent was open and return to the pre-open count after close. Fresh `npm_lint` exited 0 and includes syntax checks for the new test/worker. Fresh `npm_test` exited 0: 42 core checks, 34 format/config checks, HTTP auth/initialize 401/200, and 36 URL-security checks. The native directory test is deliberately separate from `npm_test`; run it with `node --expose-gc handle-relative-dircreate-race-test.cjs` from `.native-probe` after building with `build-raya-phase1-dircreate.cmd`. A convenience script `npm run test:native-dircreate-race` is available from the project root once the addon has been built. The existing file create/read harness is available as `npm run test:native-create-race`.

This is still an isolated prototype and does not establish production mkdir safety or integration. It does not cover multi-component recursive directory creation, directory-handle transfer/descendant operations, concurrent enumeration, or cross-operation cleanup. Phase 1 remains IN PROGRESS / NOT ACCEPTED as race-free.

Exact next action: implement and test safe handle-relative directory open/descendant traversal and enumeration primitives, then bind production-equivalent list/search and metadata behavior to held handles. Continue write/edit and move/rename only after their own same-handle and failure-cleanup designs are independently tested. Keep production handlers unchanged.

## Native race command verification â€” 2026-10-30

Verified both root-level convenience scripts after adding them to `package.json`:
- `npm run test:native-create-race`: exit 0; six outcomes covering parent/leaf create races, child-read leaf insertion/reparse rejection, and worker cleanup.
- `npm run test:native-dircreate-race`: exit 0; four outcomes covering parent-path replacement, existing-directory collision, leaf-junction collision, and post-create close-status ambiguity.

Both scripts use `--expose-gc` and run separate standalone harnesses. Neither is included in the default `npm_test` chain; their syntax is included in `npm_lint`. The directory-create test requires the separate addon built by `.native-probe\build-raya-phase1-dircreate.cmd`. Both test runs exited 0 and their fixture directories were cleaned.

## Isolated bounded tail-read and multi-read family â€” 2026-10-30

Added a separate native source copy `.native-probe\handle-relative-probe-phase1-tail.c` and unique MSVC x64 build script `.native-probe\build-raya-phase1-tail.cmd`. The new `readTailChildFromParent(parent, childName, tailBytes)` opens exactly one safe leaf relative to the held parent HANDLE, rejects reparse points/directories, caps the returned tail to 1 MiB, seeks to `fileSize - min(fileSize, tailBytes)`, reads the exact bounded byte count, and returns `content`, total `size`, `offset`, and `bytesRead`. The tail open uses `FILE_SHARE_READ` only (denying concurrent write/delete sharing while the handle is held) and verifies the file size remains stable across the read. Child HANDLE ownership is consumed immediately after the read and before N-API result construction.

Added isolated worker/harness `.native-probe\handle-relative-read-family-worker.cjs` / `handle-relative-read-family-test.cjs`. It covers:
- A file inserted only after the worker acquired its parent HANDLE; bounded tail read returns exact final five bytes, total file size, offset, and byte count.
- An outside-root junction inserted at the tail leaf after parent-HANDLE acquisition; tail read rejects it and does not expose outside bytes.
- A multi-read wrapper that invokes the native handle-relative child-read primitive sequentially for two files plus one missing file; per-file success/error results remain isolated.
- A multi-read wrapper with an outside-root junction in the middle item; only that item errors and no outside bytes are returned.

The native multi-read behavior is currently an isolated JavaScript wrapper over the single-child native primitive, not a native bulk API and not production `file_read_multiple` integration. The test explicitly re-baselines HANDLE accounting after the worker's stdin synchronization because Node lazily initializes a pipe HANDLE on that first synchronous read; operation HANDLE count is checked against that synchronized baseline, then the held parent HANDLE is checked separately. This avoids a false-positive one-HANDLE delta while still asserting child and parent ownership cleanup.

Unique MSVC x64 build exited 0. Standalone `npm run test:native-read-family-race` exited 0 with four outcome groups. Fresh `npm_lint` and `npm_test` both exited 0: 42 core checks, 34 format/config checks, authenticated HTTP initialize 200 / unauthorized blocked, and 36 URL-security checks. The standalone native test is separate from default `npm_test`; its test/worker syntax is included in `npm_lint`. No production C source, handler, dependency, runtime setting, service, tunnel, or credential was changed.

Limitations: tail stability is protected against ordinary concurrent writers/deleters by the restrictive share mode and checked by stable size; this does not claim a fully transactional snapshot against kernel/filesystem-level mutation. Multi-read is sequential and single-component only. Neither operation is wired into production. Phase 1 remains IN PROGRESS / NOT ACCEPTED as race-free.

Exact next action: implement and test safe handle-relative directory open/descendant traversal and enumeration primitives, then bind production-equivalent list/search and metadata behavior to held handles. Continue write/edit and move/rename only after their own same-handle and failure-cleanup designs are independently tested. Keep production handlers unchanged.

## Handle-relative directory traversal and bounded enumeration prototype â€” 2026-10-30

A new isolated native source/build target was added:
- `.native-probe/handle-relative-probe-phase1-dirwalk.c`
- `.native-probe/build-raya-phase1-dirwalk.cmd`
- output: `.native-probe/build/Release/napi_probe_raya_phase1_dirwalk.node`

New experimental exports:
- `openDirectoryChild(parentHandle, childName)`: opens exactly one validated leaf component relative to a held directory HANDLE using `NtCreateFile`, `RootDirectory`, `OBJ_DONT_REPARSE`, `FILE_OPEN_REPARSE_POINT`, and `FILE_DIRECTORY_FILE`. The returned JS external owns the new HANDLE and uses the existing explicit-close/finalizer lifecycle.
- `enumerateDirectoryPage(directoryHandle, maxEntries)`: requests a bounded 64-KiB `FileIdBothDirectoryInfo` page from the held directory HANDLE, validates record offsets and UTF-16 filename lengths, and returns names, file IDs, attributes, directory flags, and reparse flags. It does not open or follow entries. The API currently exposes only one page per invocation; continuation, restart, complete-directory semantics, and behavior on directories exceeding the page buffer are not implemented/accepted.

Build evidence: direct MSVC x64 build with the matching Node 22 headers completed with exit code 0 and no compiler warnings after correcting a signedness warning. The addon is isolated and is not imported by production code.

Verification limitation: attempts to create the standalone runtime test harness were blocked by the local safety layer. Therefore no runtime test, synchronized intermediate-component replacement test, enumeration-content assertion, reparse-entry assertion, or HANDLE-count test has been performed for these two new exports. Treat them as COMPILED / NOT TESTED. Do not infer runtime correctness from compilation alone. Existing read-family and directory-create test results remain separate and do not cover these exports.

Next required gate: add and run an approved standalone harness for ordinary nested directory opens, intermediate-component junction replacement, bounded enumeration, reparse-entry reporting without traversal, invalid/closed handle behavior, and HANDLE cleanup; then test pagination/continuation semantics before using enumeration for production list/search. Keep production handlers and dependencies unchanged. Phase 1 remains IN PROGRESS / NOT ACCEPTED.

## Directory traversal/enumeration runtime verification â€” 2026-10-30

The initial directory-walk prototype was reviewed and corrected before runtime acceptance. The original page loop could stop after `maxEntries` even though the OS had already advanced the directory enumeration cursor over the returned page. It now validates the entire returned record chain and fails explicitly if the page exceeds `maxEntries`, with an error stating that the current enumeration position was consumed and the caller must reopen the directory handle to restart. Record filename length is also checked against the next-record boundary.

Added persistent isolated harness `.native-probe/handle-relative-dirwalk-test.cjs` and root script `npm run test:native-dirwalk-race`; added its syntax check to `npm_lint`. Verified outcomes:
- Nested two-level child directory opens relative to held parent handles and enumerates the expected files.
- A junction inserted at the intermediate component after acquiring the parent handle is rejected; the outside fixture remains unchanged.
- Enumeration reports a junction entry with `isReparsePoint=true` and does not traverse it.
- A page exceeding `maxEntries` fails explicitly; reopening the directory handle starts a fresh enumeration and returns the complete expected set.
- Process HANDLE count returns to the synchronized baseline after success and failure paths.

Latest native build completed with MSVC x64 exit code 0 and no warnings. `npm run test:native-dirwalk-race` exited 0 with all seven checks. Fresh `npm_lint` exited 0. Fresh `npm_test` exited 0: 42 core checks, 34 format/config checks, authenticated HTTP initialize 200 / unauthorized blocked, and 36 URL-security checks.

Important limits remain: enumeration currently returns one OS-provided 64-KiB page only; no explicit continuation token or restart API exists. When a page exceeds the requested entry cap, it errors after the OS cursor has advanced; caller must close/reopen the directory handle to restart, as tested. No Production handlers were changed. Treat these as verified isolated primitives, not production integration or proof of complete directory listing/search correctness. Phase 1 remains IN PROGRESS / NOT ACCEPTED.

## Directory enumeration pagination hardening â€” 2026-10-30

Extended `enumerateDirectoryPage(directoryHandle, maxEntries, restart?)` with explicit same-handle restart via `FileIdBothDirectoryRestartInfo`, normal continuation via repeated `FileIdBothDirectoryInfo` calls, and explicit end-of-directory response (`done=true`, empty entries) on `ERROR_NO_MORE_FILES`. The per-page entry cap is now 1..1024; overflow still fails explicitly rather than silently dropping records. The persistent harness now creates 1,000 additional files and verifies multi-page enumeration returns all 1,002 entries exactly once, discovers a junction entry across pages without traversing it, blocks intermediate junction replacement, verifies over-cap error and same-handle restart, verifies explicit end-of-directory, and checks HANDLE count returns to baseline. Native build exit 0/no warnings; native harness exit 0 with eight checks; latest npm_lint and npm_test exit 0 (42 core, 34 format/config, HTTP 401/200, 36 URL-security). This remains isolated prototype code; no Production integration. Phase 1 remains IN PROGRESS / NOT ACCEPTED.

## 2026-10-30 final directory-enumeration pagination verification

The API now exposes `enumerateDirectoryPage(handle, maxEntries, restart?)`. A normal call continues from the directory HANDLE's current cursor; `restart=true` uses `FileIdBothDirectoryRestartInfo` to restart on that same handle; `ERROR_NO_MORE_FILES` becomes `{entries: [], pageRead: false, done: true}`. The maximum requested entry cap is 1..1024. If the OS page contains more than the requested cap, the function validates the full returned record chain and fails explicitly rather than dropping entries; the caller can restart on the same handle with a larger cap.

The persistent harness creates 1,000 additional files and verifies 1,002 entries across multiple 64-KiB pages with no omissions or duplicates. It also verifies junction metadata without traversal, a synchronized intermediate junction replacement is blocked, over-cap failure, same-handle restart, explicit end-of-directory, and HANDLE count returns to baseline. MSVC x64 build exit 0/no warnings; all four standalone native suites pass in one chained run (file create/read, directory create, tail/multi-read, directory walk); native directory-walk suite passes eight checks. Latest npm_lint and npm_test both pass (42 core, 34 format/config, HTTP 401/200, 36 URL-security).

These remain isolated native prototypes; no production handler was modified. Directory traversal/enumeration is not yet integrated with production list/search/metadata behavior. Phase 1 remains IN PROGRESS / NOT ACCEPTED.

## Handle-relative metadata primitive â€” 2026-10-30

Added isolated native export `inspectEntryMetadata(parentHandle, childName)`. It opens one validated leaf relative to the held parent HANDLE using `FILE_OPEN_REPARSE_POINT` and `OBJ_DONT_REPARSE`, reads `FILE_ID_INFO`, `FILE_STANDARD_INFO`, `FILE_BASIC_INFO`, and `FILE_ATTRIBUTE_TAG_INFO`, then closes the child HANDLE before constructing the JS result. It returns file ID/volume serial, size and allocation size as decimal strings, link count, directory/delete-pending flags, attributes, reparse flag, and NT 100-ns timestamp values as strings. A leaf junction is opened as the reparse object itself and reported as reparse metadata; it is not followed.

Persistent harness now additionally verifies regular-file metadata, directory metadata, and junction metadata. Latest MSVC x64 build exit 0/no warnings. Latest directory-walk suite passes ten checks; all four isolated native suites pass in one chained run. Latest npm_lint and npm_test both exit 0 (42 core, 34 format/config, HTTP 401/200, 36 URL-security). This primitive is isolated and not integrated into production metadata/list/search handlers. Phase 1 remains IN PROGRESS / NOT ACCEPTED.

## Recursive handle-relative list/search semantics â€” 2026-10-30

Extended the isolated harness with a recursive traversal/search wrapper built only from the new handle-relative primitives. It enumerates pages from each held directory HANDLE, obtains metadata relative to that HANDLE, opens only entries marked as directories and not reparse points, and reads bounded file contents relative to the same held parent. The wrapper uses relative names only for returned display paths; it does not use constructed paths for filesystem access. The fixture includes a nested in-root match and an outside-root match reachable only through a junction. Verified search returns only `sub/inner/nested/needle.txt`, reports the junction as metadata, and never traverses it or returns the outside-root match. It enforces test caps of depth 8, 5,000 entries, and 1 MiB per file.

The directory-walk suite now passes 11 checks. All four native suites pass in one chained run. Latest npm_lint and npm_test both pass (42 core, 34 format/config, HTTP 401/200, 36 URL-security). This is a test-only wrapper, not production `list_directory` or `search` integration. Phase 1 remains IN PROGRESS / NOT ACCEPTED.

## Resilient list/search harness failure isolation â€” 2026-10-30

Extended `.native-probe\\handle-relative-dirwalk-test.cjs` with a second, explicitly test-only traversal wrapper that separates per-entry failures from traversal-wide failures. It records metadata/open/read errors against the affected relative display path and continues with other entries; it does not use display paths for filesystem access. A synchronized test renames an enumerated in-root file immediately before metadata inspection: that entry produces an isolated error while the nested in-root search hit is still returned and the file is restored in cleanup. Added empty-directory coverage and explicit depth/total-entry budget assertions. The wrapper also has a per-file byte cap and a pattern-based match list; it remains a test harness, not production code.

The directory-walk harness exits 0 and now reports 15 checks, including synchronized per-entry metadata failure isolation, empty-directory traversal, depth/entry limits, rejection of enumeration on a closed directory HANDLE, and conversion of a closed-handle page failure into a directory-scoped error without leaking handles. Re-ran all four isolated native suites in one chain; each passed. Re-ran `npm test`; exit 0 with 42 core checks, 34 format/config checks, HTTP unauthorized/authorized initialize 401/200, and 36 URL-security checks. `npm_lint` also exits 0. No production handler, native production source, dependency, runtime setting, service, tunnel, or credential was changed; fixture cleanup and HANDLE baseline assertions passed.

## Search-session lifecycle and cooperative cancellation prototype â€” 2026-10-30

Extended the isolated handle-relative traversal harness with cooperative cancellation checks at entry boundaries. Cancellation propagates through recursive descent and returns through each directory's `finally` close path; the test asserts traversal stops at the configured check boundary and the process HANDLE count returns to baseline. Added a small in-memory search-session model in the test harness to exercise page cursor advancement, stable next-page behavior, session metadata, bounded session capacity with oldest-session eviction, explicit stop, and TTL expiry using an injected clock. These tests validate lifecycle semantics only; they do not implement or replace the production search session store.

The directory-walk suite now passes 22 checks. Added direct native API argument-validation coverage for zero and over-limit page sizes, a non-boolean restart argument, and unsafe child names; each is rejected before filesystem traversal. The previous mid-pagination held-HANDLE closure and independent `failNextDirectoryPageForTest()` schedules remain passing, each recording a directory-scoped error and returning process HANDLE count to baseline. These hooks and checks exist only in the isolated native-probe harness.

Re-ran the complete chain on 2026-10-30: all four isolated native suites passed; `npm test` exited 0 with 42 core checks, 34 format/config checks, HTTP unauthorized/authorized initialize 401/200, and 36 URL-security checks; `npm_lint` exited 0. The 22-check directory-walk harness and all new recursive behavior remain test-only. Remaining gaps: Windows ACL/permission-denied schedules and production-equivalent integration tests. No production handler or native production source was changed. Phase 1 remains IN PROGRESS / NOT ACCEPTED.

## Production filesystem access inventory â€” 2026-10-31

Completed a source-level inventory of filesystem operations across `server.mjs`, `advanced-tools.mjs`, and `format-tools.mjs`, with URL tools and process execution explicitly separated. The inventory maps each file operation to its current path-based access sequence, candidate native primitive, migration priority, and unresolved design requirements. Key findings: `file_write` and `move_file` have non-atomic preflight checks; `edit_block` and document writers use path-based temp-file/rename transactions; read handlers commonly separate metadata checks from reads; and process execution can independently access the host filesystem beyond bridge path confinement. The detailed matrix and recommended migration order are in `docs/PRODUCTION-FILESYSTEM-ACCESS-INVENTORY-20261031.md`. This is an inventory only: no production code or permissions changed, and no native prototype was connected. Phase 1 remains IN PROGRESS / NOT ACCEPTED.

## Production filesystem adapter contract â€” 2026-10-31

Created `docs/PRODUCTION-FILESYSTEM-ADAPTER-CONTRACT-20261031.md` as a design-only gate for future integration. It defines root identity, handle-relative access, reparse rejection, opaque HANDLE ownership, fail-closed behavior, bounded reads/enumeration, explicit error classes, and separate requirements for create/write/replace/move. It specifies a read-only-first migration order and production build/deployment gates. Source/prototype evidence is not treated as Production implementation. In particular, exclusive zero-byte create is not a complete write transaction, and no safe replace or handle-relative rename primitive has been accepted. No production code, package dependency, runtime configuration, or permissions changed. Phase 1 remains IN PROGRESS / NOT ACCEPTED.


## Native root HANDLE and read-only adapter harness â€” 2026-10-31

Added a separate test-only native source/build target:
- `.native-probe/handle-relative-probe-phase1-rootapi.c`
- `.native-probe/build-raya-phase1-rootapi.cmd`
- output: `.native-probe/build/Release/napi_probe_raya_phase1_rootapi.node`

The new `openWorkspaceRoot(rootPath)` export opens the configured root chain itself and returns the same opaque, single-owner N-API HANDLE wrapper used by the parent API. This closes the earlier primitive-level gap for files directly under a workspace root. It still accepts a path string rather than a root ID; a future JavaScript adapter must select that path exclusively from the server's configured `ROOTS` array. No caller-supplied path may become root authority.

Root-chain and relative-parent component validation in this isolated source now uses the strict Windows leaf-name validator, rejecting trailing-dot/space aliases, reserved device names (including COM/LPT variants), forbidden punctuation, and traversal components. `inspectParentHandle` now also returns size, allocation size, attributes, read-only attribute, reparse tag, and FILETIME metadata for the held directory itself.

The dedicated root API harness passed 10 checks, including root-level file read and metadata, nested handle-relative read, unsafe root/parent component rejection, root-directory rename followed by outside-junction replacement (the held root HANDLE still returned the original in-root bytes and left the outside canary unchanged), and HANDLE count returning to baseline. MSVC x64 build exited 0.

Added a separate JS-only test harness `.native-probe/handle-relative-readonly-adapter-test.cjs`. It selects a root only from a supplied configured-roots array, opens the root HANDLE, derives parent components, and performs native read/metadata operations without path-based I/O in the adapter path. It passed 9 checks: root-level/nested UTF-8 reads match Node output (including invalid UTF-8 replacement), the 256-KiB cap is enforced, directories are not read as files, root/file/directory metadata maps to the expected basic shape, ordinary-file size/creation/modification timestamps (within 1 ms) and read-only status match Node on the fixture, outside-root paths are rejected, reparse-point reads/metadata fail closed without following a junction, and all HANDLEs return to baseline.

Important compatibility limit: reparse-point metadata is deliberately rejected by this first adapter harness rather than incorrectly mapping every Windows reparse point to Node's `isSymbolicLink()`. Symlink/junction tag-to-public-output parity remains open. This is a test harness only; no MCP handler imports the addon, and no Production code, dependencies, permissions, runtime settings, or configured roots changed.

All six isolated native suites (the four existing race suites, root API, and read-only adapter comparison) were chained after the final native metadata build and exited 0. Fresh full `npm test` passed (42 core, 34 format/config, HTTP 401/200, 36 URL-security); `npm lint` passed with the new harness syntax check. Phase 1 remains IN PROGRESS / NOT ACCEPTED.

## Initial read-only adapter feasibility review â€” 2026-10-31 (superseded)

The initial review identified the missing root HANDLE API, incomplete root/parent component validation, and untested byte/metadata conversion. These findings drove the isolated `openWorkspaceRoot` implementation and JS-only comparison harness documented above. The primitive-level root and conversion gaps are now covered by test-only evidence; rootId-to-allowlist integration, reparse-point public-output parity, Production error mapping, ACL tests, and Production-equivalent integration remain open. No Production handler or fallback was authorized. Phase 1 remains IN PROGRESS / NOT ACCEPTED.

## Reparse-tag parity and adapter error probes â€” 2026-10-31

Added `.native-probe/reparse-parity-probe.cjs` and the `test:native-reparse-parity` package script. Runtime fixtures successfully created a directory junction, directory symlink, and file symlink on this host. The native metadata tags matched the Windows definitions exactly: junction `0xA0000003` (`IO_REPARSE_TAG_MOUNT_POINT`); both symlinks `0xA000000C` (`IO_REPARSE_TAG_SYMLINK`). Node `lstat().isSymbolicLink()` returned true for all three and `lstat().isDirectory()` returned false. Native metadata correctly marked all three as reparse points, but its directory attribute was true for directory junction/symlink objects.

A material parity gap was measured: native `FILE_STANDARD_INFO` reported size `0` for all three reparse objects, while Node `lstat().size` reported 66 bytes for the directory links and 77 bytes for the file symlink in this fixture. Therefore tag-based type mapping alone is insufficient to reproduce `get_file_info`; reparse metadata remains fail-closed in the adapter until size/timestamp/mode semantics are resolved without following the target. The adapter must not copy the native `isDirectory` bit into Node's public type for reparse entries.

Extended the read-only adapter harness with missing-leaf, missing-parent, and unavailable configured-root failure checks; each fails closed and returns the process HANDLE count to baseline. Permission-denied behavior is still untested because no safe ACL fixture or approved injected access-denied path is available. No ACL changes were made.

Verification on 2026-10-31: `npm lint` passed; `npm test` passed (42 core, 34 format/config, HTTP unauthorized/authorized 401/200, 36 URL-security); all six prior native suites passed individually, and the new reparse parity suite passed. The read-only adapter comparison now includes the additional missing-path/root checks. A direct `npm` executable launch through the managed-process tool returned `spawn npm ENOENT`; the predefined local lint/test checks succeeded and are the authoritative full-suite evidence. No Production handler, native production source, configured root, dependency, runtime setting, service, tunnel, or permission changed. Phase 1 remains IN PROGRESS / NOT ACCEPTED.

## Reparse metadata mapping and adapter race verification â€” 2026-10-31 (supersedes earlier reparse-size blocker)

Extended the isolated root API native metadata probe to read reparse data from the held reparse HANDLE with `FSCTL_GET_REPARSE_POINT`, validate the reparse header/name bounds, convert the print name to UTF-8, and derive Node-compatible logical size. `FILE_STANDARD_INFO.EndOfFile` and `GetFileInformationByHandle` both return zero for these reparse objects; the Node-compatible size is instead the UTF-8 byte length of the stored print name after removing the Windows extended-path `\\?\` prefix where present. This parsing is limited to the known mount-point and symlink tags; other reparse tags remain unsupported/fail-closed.

Added a durable parity harness for five fixture types: directory junction (`0xA0000003`), absolute directory symlink, absolute file symlink, relative file symlink, and Unicode directory symlink. All five matched Node `lstat` for `isSymbolicLink`, public type semantics (symlink, not directory), size, creation/modification/access timestamps (within 1 ms), and readonly mapping. Native directory attributes remain true for directory reparse objects; the JS adapter correctly maps recognized reparse tags to public `type: symlink` and does not reuse the native directory bit for public type.

Updated the JS-only read-only adapter harness to map only `IO_REPARSE_TAG_MOUNT_POINT` and `IO_REPARSE_TAG_SYMLINK` to Node's symlink metadata contract, using the validated native reparse logical size. Unsupported reparse tags fail closed. File reads through a reparse point still fail closed; metadata reads inspect the link object itself and do not follow its target. Junction and symlink canaries outside the root remain unchanged.

Extended adapter fault/race schedules: injected exceptions immediately after root HANDLE acquisition and parent HANDLE acquisition both release all acquired HANDLEs; a root directory rename followed by outside-junction replacement still reads the original in-root file through the held root HANDLE; a parent directory rename followed by outside-junction replacement still reads the original in-root file through the held parent HANDLE. Process HANDLE count returns to baseline after all success and failure cases.

Build and verification on 2026-10-31: root API MSVC x64 build exited 0 with no warnings. All seven isolated native harnesses passed individually (create race, directory-create race, read-family race, directory-walk race, root API, read-only adapter, reparse parity). `npm lint` passed; `npm test` passed (42 core, 34 format/config, HTTP unauthorized/authorized 401/200, 36 URL-security).

Remaining blockers: Production error-category parity is not implemented; missing-path tests prove fail-closed cleanup but do not establish exact not-found/permission distinctions. Permission-denied/ACL behavior remains untested and no ACL changes were made. Unknown reparse tags remain unsupported. The adapter still uses a test-only configured-root array and is not wired to MCP registration or Production `ROOTS` root identity. No Production handler, native production source, configured root, dependency, runtime setting, service, tunnel, or permission changed. Phase 1 remains IN PROGRESS / NOT ACCEPTED.

## Native error categories â€” 2026-10-31

Added a test-only NTSTATUS classification layer to `.native-probe/handle-relative-probe-phase1-rootapi.c` and exposed it as `classifyNtStatusForTest`. The classifier distinguishes `not_found`, `access_denied`, `already_exists`, `invalid_name`, `is_directory`, `not_directory`, `reparse_blocked`, `sharing_violation`, `storage_full`, and `resource_exhausted`; unknown statuses remain `io_error`. The ten native NTSTATUS open-failure formatting sites now include the stable category prefix alongside the raw NTSTATUS for diagnostics. This is still an isolated probe API, not the Production MCP error contract.

Added `.native-probe/native-error-map-test.cjs` and `test:native-error-map`; 17 status/argument cases passed. The read-only adapter harness now asserts real `not_found` categories for missing leaf, missing parent and missing configured root, and `is_directory` when a directory is passed to the file reader. These real operations also preserve HANDLE cleanup. `access_denied` now also has a one-shot native child-open fault-injection test; collision now has a live FILE_CREATE test, invalid-name has an actual unsafe-leaf test, and reparse-blocked remains a classifier-vector test. This does not prove live ACL behavior. No ACL was modified; permission-denied ACL acceptance remains open.

Latest verification after the native error classifier and parser-bound checks: isolated MSVC x64 root API build exited 0; all eight native harnesses passed (create race, directory-create race, read-family race, directory-walk race, root API, read-only adapter, reparse parity, native error map); `npm lint` passed including the new harness syntax check; `npm test` passed (42 core, 34 format/config, HTTP unauthorized/authorized initialize 401/200, 36 URL-security).

Remaining gates: real access-denied/ACL test without bypassing safety controls; live collision and other status-path mapping assertions where practical; rootId-to-configured-`ROOTS` binding; request-scoped HANDLE lifecycle; production-equivalent integration for each filesystem operation family; write/replace/move transaction semantics; and acceptance review. No Production handler, native production source, configured root, dependency, runtime setting, service, tunnel or permission changed. Phase 1 remains IN PROGRESS / NOT ACCEPTED.

## Access-denied fault injection â€” 2026-10-31

Extended the isolated native probe with a one-shot `failNextChildOpenStatusForTest` injector scoped to the handle-relative child-read open. The injected `STATUS_ACCESS_DENIED` follows the same native NTSTATUS error path and is emitted as `access_denied`; the read-only adapter harness confirms the error is distinct and all root/parent HANDLEs are closed afterward. This exercises the category path without changing Windows ACLs or creating a permission-denied ACE. It is deterministic fault injection, not a live ACL/authorization test.

The same adapter harness now verifies real `not_found` for missing leaf, missing parent and unavailable configured root, and real `is_directory` for a directory passed to the file reader. The native status classifier vectors cover known status families and generic fallback; the native error harness now has 18 total checks including a real collision. The access-denied case is no longer classifier-only, but real ACL behavior remains unverified.

Rebuilt the isolated root API addon with MSVC x64 (exit 0). After this change all eight native suites passed again; `npm lint` and `npm test` both passed. No Production handler, native production source, dependency, runtime setting, root allowlist, service, tunnel or ACL changed. Phase 1 remains IN PROGRESS / NOT ACCEPTED.

## Live collision, invalid-name and close-failure categories â€” 2026-10-31

Extended the native error harness to exercise a real `FILE_CREATE` collision against an existing file. The OS-returned NTSTATUS is surfaced as `already_exists`; the original file bytes remain unchanged and process HANDLE accounting returns to baseline. The adapter harness now exercises an actual unsafe leaf (`bad:name`) and receives `invalid_name`; missing leaf/parent/root still produce `not_found`; a directory passed to the file reader produces `is_directory`.

Normalized close failures with the `close_failure` category prefix. A deterministic `failNextCloseForTest` is armed only after the root HANDLE has been acquired, so the injected failure is consumed by the child file HANDLE close rather than a root-chain transition. The adapter observes `close_failure` and still closes the remaining parent/root HANDLEs. This models a post-close failure status; it does not model every possible kernel close failure.

The native error harness now passes 18 checks, including the real collision case. The adapter harness now covers real not-found, invalid-name, is-directory, live injected access-denied, and injected close-failure categories with HANDLE cleanup. Access-denied remains a native fault injection, not a live ACL test; no ACL changes were made.

Rebuilt the isolated root API addon with MSVC x64 (exit 0). All eight native suites passed again; `npm lint` passed; `npm test` passed (42 core, 34 format/config, HTTP 401/200, 36 URL-security). No Production handler, native production source, configured root, dependency, runtime setting, service, tunnel or permission changed. Phase 1 remains IN PROGRESS / NOT ACCEPTED.

## RootId contract prototype â€” 2026-10-31

Added a test-only server-owned root registry model in `.native-probe/handle-relative-readonly-adapter-test.cjs` and a standalone deterministic contract test in `.native-probe/rootid-contract-test.cjs`. The model assigns opaque IDs to configured roots; a request selects a root by ID and supplies only a relative path. It rejects unknown IDs, caller-supplied absolute/drive/UNC paths, traversal components, duplicate configured roots, and nested/overlapping roots that would make root selection ambiguous. The standalone contract test passed 12 assertions. The native read-only adapter harness was rerun after these changes and passed, including its existing HANDLE cleanup and root/parent replacement schedules. `npm lint` passed after correcting the test file to CommonJS; `npm test` passed (42 core, 34 format/config, HTTP 401/200, 36 URL-security).

This is strictly a test model: no production MCP tool schema or handler now accepts rootId, and no Production `ROOTS` mapping was changed. A material unresolved issue is configured-root identity across rename/replacement: the model retains the configured path string, but it does not pin or verify the underlying directory identity across requests. The native root opener still receives a path at request time. Root replacement acceptance therefore remains open. Request-scoped HANDLE lifecycle/concurrency isolation also remains open; the existing adapter uses synchronous try/finally and does not yet establish async request lifecycle semantics. No Production handler, native production source, dependency, configured root, runtime setting, permission, service, or tunnel changed. Phase 1 remains IN PROGRESS / NOT ACCEPTED; Production integration remains NO-GO.

Exact next action: design and test an async-safe request scope that owns one root HANDLE and its parent HANDLE chain per request, closes in reverse order on success/error/cancellation, proves concurrent requests never share handles, and rejects root identity replacement. Keep it isolated from Production until all gates pass.

## Async request-scoped HANDLE lifecycle prototype â€” 2026-10-31

Added isolated .native-probe/request-scope-lifecycle-test.cjs and the test:native-request-scope package script; the file is included in npm run check. Its test-only withRequestScope opens a fresh root HANDLE and any required parent HANDLEs for each invocation, holds them across an awaited callback, and closes owned handles in reverse order in finally. The callback receives a request-local frozen scope; no HANDLE or scope is stored in a shared registry.

The 12-check lifecycle harness passed twice in its final form. It verifies two overlapping requests receive distinct root and parent owner objects; completing request B closes B's owners while A's remain usable; successful completion closes A's owners; callback rejection closes the owners; cooperative cancellation observed after the callback resumes rejects with AbortError and closes owners; cancellation before acquisition opens none; and a root renamed/replaced with an outside junction during an awaited request remains bound to the already-open root HANDLE and reads the original content, not the replacement target. It checks closed owners by attempting native inspection after close. The existing read-only adapter, rootId contract harness, npm lint, and npm test also passed after this addition (42 core, 34 format/config, HTTP auth 401/200, 36 URL-security).

Important limits: cancellation is cooperative and checked at acquisition boundaries and callback completion; it cannot forcibly interrupt a callback that never settles. The prototype uses synchronous native filesystem operations inside an async JS request wrapper; it does not prove cancellation of kernel I/O or production MCP request-disconnect propagation. Root identity is pinned only after the request opens its root HANDLE; the rootId registry still does not pin/validate directory identity between requests. The harness also does not establish a clean global process HANDLE-count baseline under asynchronous runtime noise; per-owner closed/open state is directly verified instead. No Production handler/schema, native production source, configured ROOTS, dependency, service, tunnel, runtime setting, or permission changed. Phase 1 remains IN PROGRESS / NOT ACCEPTED; Production integration remains NO-GO.

Next: validate root identity across requests using a server-owned root registry that stores stable directory identity (not only a path string), then add production-equivalent request cancellation/disconnect tests and expand the same request-scope ownership discipline across operation-family adapters. Keep all work isolated; do not migrate Production handlers yet.

## Root identity across requests â€” 2026-10-31

Inspected the isolated native root API. The existing test-only addon already exposes stable directory identity from a held HANDLE using Windows `GetFileInformationByHandleEx(FileIdInfo)`: the pair `VolumeSerialNumber + 128-bit FILE_ID_INFO.FileId.Identifier`. The identity is read only after opening the root as a plain non-reparse directory. No native production source or Production handler was changed.

Added `.native-probe/root-identity-registry-test.cjs` and `test:native-root-identity`; included the new test in `npm run check`. Its server-owned test registry maps opaque rootIds to configured paths plus the stable identity captured from a native root HANDLE. Per request, it reopens the configured path, rejects reparse roots, compares the fresh HANDLE identity before allowing the operation, and closes the HANDLE on mismatch. It rejects unknown/stale rootIds, overlapping/duplicate configured roots, and duplicate directory identities.

The 12-check harness passed. It verifies initial registration and handle-relative read, unknown rootId rejection, overlapping/duplicate configuration rejection, detection when the configured directory is renamed and the original path is recreated with a different directory, rejection of a junction replacement, and successful access to the same original directory after it is moved and explicitly re-registered at its new path. This establishes the movement policy for the prototype: a configured root is path-bound; a legitimate move requires explicit server-side re-registration. A stale rootId never silently follows a replacement or a moved path.

Verification after the addition: `npm run lint` exit 0; `npm test` exit 0 (42 core checks, 34 format/config checks, HTTP auth 401/200, 36 URL-security checks); native root HANDLE API, read-only adapter, rootId contract, request-scope lifecycle, and root-identity registry suites all exit 0. The new root-identity harness reports 12 checks passed. No Production schema/handler, native production source, configured ROOTS, dependency, service, tunnel, runtime setting, or permissions changed.

Limits: this is a test-only registry model, not wired into live MCP tools or the configured Production ROOTS. It validates identity by reopening the registered path on each request; it does not persist HANDLEs across requests. The Windows identity is volume serial plus file ID, not a cryptographic identity and should be treated as filesystem-provided identity. Network/remote filesystem behavior and file-ID stability guarantees across all supported filesystems are not established. ACL permission-denied live acceptance remains open; injected access-denied is not a substitute. Phase 1 remains IN PROGRESS / NOT ACCEPTED; Production integration remains NO-GO.

Next: exercise production-equivalent disconnect/cancellation behavior and apply request-scoped HANDLE ownership to each operation family (write/atomic replace, move, directory create/list/search, tail/multi-read, edit and format operations), still test-only. Then repeat full acceptance including live ACL denial before considering any Production migration.

## MCP cancellation and HTTP disconnect lifecycle â€” 2026-10-31

Inspected the installed MCP SDK request lifecycle. Tool handlers receive `extra.signal`; the SDK aborts it on a `notifications/cancelled` notification and when the connected transport closes. The Streamable HTTP transport's response-stream `cancel` callback removes its response-stream mapping, but it does not itself abort the Protocol request-handler controller.

Added three isolated test harnesses and package scripts:
- `.native-probe/mcp-cancellation-lifecycle-test.mjs` / `test:native-mcp-cancellation`: exercises the real MCP SDK tool dispatch and proves both protocol cancellation notification and transport close abort `extra.signal`; request-scoped native HANDLEs close after the awaiting callback resumes (6 checks).
- `.native-probe/http-disconnect-cancellation-test.mjs` / `test:native-http-disconnect`: runs a real local Node HTTP + StreamableHTTPServerTransport request, cancels the client response stream while the tool handler is pending, and confirms `extra.signal.aborted` remains false. The handler's HANDLEs close only after the callback eventually settles (6 checks). This is a confirmed current behavior/gap, not a hypothetical concern.
- `.native-probe/http-disconnect-bridge-prototype-test.mjs` / `test:native-http-disconnect-bridge`: test-only proof of a possible adapter. It buffers/parses the incoming JSON-RPC body and forwards it as parsedBody, creates per-request disconnect controllers keyed by session ID plus JSON-encoded request ID, aborts on premature HTTP response close, combines that signal with the SDK `extra.signal` using `AbortSignal.any`, and cleans the controller registry after request handling. Real HTTP disconnect aborts the combined signal; the request HANDLE is closed and the registry entry is removed (8 checks).

Verification: all three new tests passed; the existing root identity and request-scope suites passed; `npm run lint` exit 0; `npm test` exit 0 (42 core, 34 format/config, HTTP auth 401/200, 36 URL-security). New harness files are included in the syntax-check script. No Production handler, Production HTTP wrapper, Native production source, configured ROOTS, dependency, service, tunnel, runtime setting, or permission changed.

Important limits: the disconnect bridge is only a test prototype and is not wired into `server.mjs` or live MCP tools. Its request-body buffering, body-size/error handling, batch behavior, session/request-ID correlation, races between normal response completion and close, and compatibility with the exact production HTTP wrapper still need hardening and broader tests. MCP cancellation is cooperative: it cannot interrupt a synchronous native filesystem call already executing; request scopes must check cancellation at safe acquisition/operation boundaries and always close in finally. Production integration remains NO-GO; Phase 1 remains IN PROGRESS / NOT ACCEPTED. Live ACL permission-denied acceptance is still open.

Next: harden and adversarially test the disconnect bridge in isolation (body limits and malformed JSON, batches, concurrent sessions with colliding IDs, premature request abort, normal completion vs close races, controller cleanup on all error paths, transport shutdown), then apply the accepted request-scope pattern to operation-family adapters. Do not modify Production until acceptance gates, including live ACL denial, are satisfied.


## HTTP disconnect bridge hardening â€” 2026-10-31

Added isolated .native-probe/http-disconnect-bridge-hardening-test.mjs and package script test:native-http-disconnect-hardening; added the file to the npm run check syntax chain. The harness passes 13 checks covering streamed JSON body parsing, malformed JSON rejection, a strict body-size cap (1 KiB in the harness), explicit rejection of JSON-RPC batches, invalid JSON-RPC shape, request-key isolation across sessions, numeric-vs-string request IDs, duplicate active ID rejection, normal response close not aborting, premature response close aborting, identity-checked cleanup, interrupted body reads, and final registry cleanup.

Verification on 2026-10-31: dedicated hardening test exited 0 with 13 checks. npm run lint exited 0 and syntax-checked the new harness. npm test exited 0 (42 core checks, 34 format/config checks, HTTP auth 401/200, 36 URL-security checks). Re-ran rootId contract (12), request-scope lifecycle (12), root identity (12), MCP cancellation lifecycle (6), HTTP disconnect baseline (6), and HTTP disconnect bridge prototype (8); all exited 0.

Scope and limits: the new hardening harness tests policy/helper semantics in isolation; it does not yet prove all those cases against a fully integrated real HTTP server/SDK bridge. Batch requests are explicitly rejected by the prototype policy rather than supported. Premature abort during body receipt is covered as a stream-read rejection, but production server-level socket/timeout behavior still needs an end-to-end test. Transport shutdown with multiple pending requests, handler rejection races, parsing/transport exceptions under real HTTP, and close-vs-response completion races still need dedicated integration coverage. No Production HTTP wrapper, MCP handler, native production source, configured ROOTS, dependencies, services, tunnels, runtime settings, or permissions were changed. No ACL changes were made. Phase 1 remains IN PROGRESS / NOT ACCEPTED; Production integration remains NO-GO. Live ACL permission-denied acceptance remains open.

Next: extend the real local HTTP bridge harness to cover error-path cleanup, multiple pending requests during transport shutdown, and response-completion/disconnect races; then map request-scoped HANDLE ownership across operation-family adapters, still test-only.


## Real HTTP bridge shutdown/error-path acceptance probe â€” 2026-10-31

Added `.native-probe/http-disconnect-bridge-shutdown-test.mjs` and `test:native-http-disconnect-shutdown`; included the harness in `npm run check`. This is a local real-HTTP + MCP SDK + native HANDLE integration harness, still isolated from Production. It verifies malformed JSON and JSON-RPC batch requests are rejected before controller registration; a tool-handler rejection does not strand a registry entry; normal successful response completion does not falsely abort its request signal; and shutting down the Streamable HTTP transport while two tool requests are pending aborts both handler signals. After the pending handlers are allowed to settle, both native root HANDLEs are closed and the request controller registry is empty. Dedicated test exited 0 and reported 12 checks.

Verification: `npm run lint` exited 0, including syntax check of the new harness. `npm test` exited 0 (42 core checks, 34 format/config checks, HTTP auth 401/200, 36 URL-security checks). The prior test-only suites remain separately available; the dedicated new shutdown/error harness passed on its latest run.

Limits: this harness closes the MCP Streamable HTTP transport explicitly; it does not yet simulate an operating-system listener shutdown with active sockets, kernel-level cancellation of a blocked native I/O call, every possible race between response `finish` and socket `close`, or real Production HTTP middleware behavior. The bridge remains a prototype. No Production HTTP wrapper, MCP handlers, native production source, configured ROOTS, dependencies, services, tunnels, runtime settings, or permissions were changed. No ACL changes were made. Phase 1 remains IN PROGRESS / NOT ACCEPTED; Production integration remains NO-GO. Live ACL permission-denied acceptance remains open.

Next: test listener/socket shutdown and response-finish/close ordering under repeated concurrency, then review cancellation propagation for each filesystem operation family. Keep all work in `.native-probe` until all acceptance gates, including live ACL denial, pass.


## Follow-up: real HTTP socket-close case â€” 2026-10-31

Extended `.native-probe/http-disconnect-bridge-shutdown-test.mjs` with a third in-flight tool request and a real server-side socket close via `http.closeAllConnections()`. The test now proves the client fetch is terminated, the request-scoped combined signal aborts on the response `close` event, and the native HANDLE closes after the test handler settles. It separately retains the two-request `transport.close()` scenario. It also verifies that a normal fast response does not abort its signal after response completion. Latest dedicated result: exit 0, 15 checks; reported `httpSocketDisconnectAborts:true`, `normalResponseCloseSafe:true`, `pendingRequestsAbortedOnTransportClose:true`, `handlesClosed:true`, and `registryClean:true`.

After this extension, `npm run lint` and `npm test` were rerun and both exited 0. The 42 core, 34 format/config, HTTP auth, and 36 URL-security checks all passed. This remains a test-only harness; no Production integration or ACL changes. Remaining limits: OS listener shutdown semantics across all deployment topologies, exhaustive `finish`/`close` race permutations, kernel-level cancellation of blocked native I/O, and Production middleware behavior remain unproven. Phase 1 is still IN PROGRESS / NOT ACCEPTED; Production remains NO-GO pending all gates, especially live ACL permission-denied acceptance.


## Filesystem operation-family review â€” 2026-10-31

Re-ran native test-only write/create and directory-create race suites. `test:native-create-race` exited 0 and covered six outcomes: parent rename plus outside junction replacement stays bound to held parent HANDLE; injected post-open failure closes parent HANDLE; regular leaf collision preserves bytes; leaf junction collision fails closed; in-root read after synchronized insertion returns exact bytes; outside leaf junction read is blocked. `test:native-dircreate-race` exited 0 and covered four outcomes: parent replacement containment, existing directory collision preservation, junction collision fail-closed, and injected post-create close-status failure with committed-result reporting and parent HANDLE release. Also re-ran `test:native-read-family-race` (4 outcomes), `test:native-dirwalk-race` (22 checks), and `test:native-readonly-adapter` (10 checks); all exited 0. `npm run lint` and `npm test` both exited 0 (42 core checks, 34 format/config checks, HTTP auth 401/200, 36 URL-security checks).

Important gap found by source review of `advanced-tools.mjs`: current `move_file` still performs path-based `securePath` + `noSymlinkAncestors` checks followed by `fs.rename`; `edit_block` performs path-based checks and uses temp-file `fs.writeFile` + `fs.rename`; `create_directory` uses path-based resolution followed by `fs.mkdir`. The native test-only addon coverage currently demonstrates exclusive file creation and exclusive directory creation relative to held parent HANDLEs, but does not provide equivalent HANDLE-relative rename/move, replace/edit, or general write adapters. Therefore these mutating operation families are NOT accepted against TOCTOU races. Existing ordinary smoke tests prove functional behavior and basic junction checks, not adversarial race safety. `read_multiple_files` and `list_directory` production paths also remain path-based despite the separate native read-family/dirwalk prototypes.

No Production handler was modified. Do not infer that file move/edit/write safety is accepted from the current native create tests. Next work should remain test-only: define required native contracts for safe replace/edit and rename/move (including collision, same-volume, reparse, and failure-after-commit semantics), then implement and race-test one operation family at a time. `create_directory` production handler remains path-based and also requires a future migration plan despite the test-only native exclusive directory primitive. No configured ROOTS, runtime settings, dependencies, services, tunnels, or permissions were changed; no ACL changes. Phase 1 remains IN PROGRESS / NOT ACCEPTED; Production integration remains NO-GO. Live ACL permission-denied acceptance remains open.


## Next mutation-family design gate â€” 2026-10-31

Added `.native-probe/mutation-adapter-contract.md` as a test-only design contract for HANDLE-relative rename/move and atomic replace/edit. It defines request-scoped parent HANDLE ownership, single-leaf validation, same-volume-only rename, native RootDirectory-relative rename, atomic no-overwrite/replacement policy, explicit pre-commit vs post-commit error reporting, temporary sibling lifecycle, metadata questions, synchronized race cases, and HANDLE accounting. It also explicitly states that the existing exclusive directory primitive does not make Production recursive `create_directory` safe.

This is a design artifact, not an implementation or acceptance result. No native C source, Production handler, runtime configuration, ROOTS, service, tunnel, dependency, or permission was changed. The immediate implementation target should be the smaller rename/move primitive, isolated in a separate native probe/addon, with no-overwrite semantics and deterministic worker-process race tests. Replace/edit follows only after rename semantics and post-commit reporting are proven. Phase 1 remains IN PROGRESS / NOT ACCEPTED; Production remains NO-GO; live ACL permission-denied acceptance remains open.

## Test-only HANDLE-relative rename prototype â€” 2026-10-31

Implemented a separate native addon source at .native-probe/handle-relative-rename-probe.c, build script at .native-probe/build-raya-phase1-rename.cmd, and JS harness at .native-probe/handle-relative-rename-test.cjs; registered test:native-rename-relative and its syntax check in package.json. The addon consumes the existing opaque parent HANDLE owners (it does not reopen either parent by path), validates both leaf names, verifies both parents are plain directories on the same volume, opens the source leaf relative to the held source parent using NtCreateFile with DELETE, FILE_OPEN_REPARSE_POINT, and OBJ_DONT_REPARSE, rejects reparse points/directories, and performs NtSetInformationFile(FileRenameInformation) with RootDirectory=destinationParent and ReplaceIfExists=FALSE. Cross-volume moves fail closed; no copy/delete fallback exists. The result distinguishes successful commit from committed_but_cleanup_failed after a source-HANDLE close-status failure.

The independent addon compiled successfully with Visual Studio 2026 Build Tools. test:native-rename-relative exited 0 with 15 checks: same-parent rename; distinct-parent same-volume rename; existing file and directory collisions preserve the destination; existing destination reparse leaf blocks without following or replacing it; directory source rejected by the regular-file-only v1 prototype; missing source rejection; unsafe source/destination leaf rejection; source file-symlink rejection without following its target; injected pre-commit failure preserves source; post-commit cleanup failure is reported distinctly; source-parent and destination-parent rename plus junction replacement cannot redirect their already-held HANDLEs; and explicit parent HANDLE owners return process HANDLE count to baseline. Cross-volume behavior was not exercised because the fixture used one volume. Added a separate worker-process race harness at .native-probe/handle-relative-rename-worker.cjs and .native-probe/handle-relative-rename-worker-race-test.cjs. Four independent Node workers each opened source and destination parent HANDLEs, signaled readiness, then the parent process renamed both directories and installed outside junctions before releasing all workers. All four renames committed into the original held destination directories; outside source/destination sentinels remained unchanged; all worker-owned parent HANDLEs were explicitly closed. The worker harness was then repeated for five full rounds: 20 worker processes total and 120 assertions, all passing. The repeat runner is .native-probe/handle-relative-rename-worker-stress-test.cjs and is exposed as test:native-rename-worker-stress.

Verification after adding the new test script: npm run test:native-rename-relative, npm run test:native-rename-workers, npm run test:native-rename-worker-stress, npm run lint, and npm test all exited 0. The repeated worker race test passed five rounds (20 worker processes, 120 assertions). npm test reported 42 core checks, 34 format/config checks, HTTP authentication (unauthorized blocked; authenticated initialize 200), and 36 URL-security checks.

This is a test-only prototype, not Production integration or acceptance of the move_file handler. Production move_file remains path-based; edit_block, create_directory, and the read/list operation paths remain as previously assessed. No Production handler/native source, configured ROOTS, runtime settings, dependencies, services, tunnels, or permissions were changed; no ACL changes were made. Phase 1 remains IN PROGRESS / NOT ACCEPTED; Production integration remains NO-GO. Live ACL permission-denied acceptance remains open. Cross-volume rejection was tested successfully between C: and D:; remote/network volume semantics remain unverified. Decision update (2026-10-31): the documented Windows APIs reviewed do not expose an expected destination volume+FileId compare-and-swap condition for atomic replacement. FileRenameInformation/Ex selects the destination by parent-relative name; ReplaceFileW selects it by pathname and opens the target with FILE_SHARE_DELETE. A restrictive-share target HANDLE can pin identity but prevents the sibling replacement commit while held; writing through it is in-place, non-atomic mutation with partial-write risk. Therefore existing-file atomic edit has no accepted implementation and must fail closed. Keep atomic create-if-absent publish as the only accepted write-publication subset. A weaker in-place edit would require a separately approved product contract that explicitly accepts partial visibility and durability risk; it must not be called atomic replace. No Production changes. Phase 1 remains IN PROGRESS / NOT ACCEPTED; Production remains NO-GO; live ACL denial remains open.

## Atomic publish contention stress â€” 2026-10-31

Added `.native-probe/handle-relative-publish-worker.cjs` and `.native-probe/handle-relative-publish-worker-stress-test.cjs`; registered `test:native-publish-workers` and included both scripts in the `npm run check` syntax chain. Five synchronized rounds each launched four independent worker processes. In all 5 rounds exactly one worker published the shared destination using the native parent-HANDLE-relative create-if-absent primitive; the other three received no-overwrite collisions. Winner bytes were intact, all losing temporary siblings were removed, and each worker's process HANDLE count returned to its own baseline. Result: 20 worker processes, 20 round-level assertions, exit 0.

Fresh verification after adding the stress harness: `npm run test:native-publish-workers` exit 0; `npm run test:native-publish-exclusive` exit 0 (9 checks); `npm run test:native-rename-relative` exit 0 (15 checks); `npm run test:native-rename-worker-stress` exit 0 (5 rounds / 20 workers / 120 assertions); `npm run lint` exit 0; `npm test` exit 0 (42 core, 34 format/config, HTTP auth 401/200, 36 URL-security checks). These are test-only prototypes; no Production handler or native production source changed.

The identity-conditional replacement decision above remains unchanged: existing-file atomic edit is unsupported / fail closed. The publish stress proves atomic create-if-absent contention only, not replacement. Phase 1 remains IN PROGRESS / NOT ACCEPTED; Production remains NO-GO; live ACL permission-denied acceptance remains open.

Next: continue the remaining operation-family acceptance work with the same test-only discipline. Keep existing-file atomic edit unsupported unless a filesystem/provider-specific identity-conditional transaction or a separately approved weaker cooperative/in-place contract is proven; do not weaken the threat model. The Windows rename API exposes replace/no-replace and POSIX replacement semantics, but no expected-target-FileId compare-and-swap contract; do not implement existing-file atomic edit until that gap is resolved. A separate test-only atomic create-if-absent publish primitive is now implemented and verified (9 checks). The publish test, existing rename stress (5 rounds / 20 workers / 120 assertions), npm run lint, and npm test all exited 0. See .native-probe/mutation-adapter-contract.md. This primitive does not replace existing files; no Production handlers, native source, ROOTS, runtime settings, services, tunnels, or permissions were changed.


## Broker v2 read-path research update â€” 2026-11-27

This section supersedes the older October 30 "Immediate next action" entries below for the current PR #19/#20 research branch. It does not change the Phase 1 acceptance gate.

### PR #19 â€” pinned-root Broker v2 read-only slice
- Remains an independent Draft PR; not merged or connected to production handlers.
- The one-host elevated acceptance run created a uniquely named disposable virtual-service-account probe, validated the protected root DACL, rejected an injected Everyone Modify ACE, exercised restricted-token write/DACL/owner/attribute/directory-create/image-write/hard-link denials, and verified cleanup removed the test service, process, fixture and image.
- This is a test-only fixed-root read slice, not general filesystem authorization or operation-family parity.

### PR #20 â€” read-path foundations
- Latest branch head at this update: `31d45eec805f7681b8f4e261f1b44d613c802176`; PR remains Draft and not merged.
- Added UTF-16 relative-path lexical validation; HANDLE-relative nested directory opens; same-HANDLE final regular-file open; bounded HANDLE-relative directory enumeration; a synthetic I/O lifecycle model; real disposable overlapped named-pipe cancellation; a heap-owned four-operation reaper experiment; a bounded RYA2 frame codec/response state machine; and a message-mode named-pipe frame transport experiment.
- Local MSVC x64 evidence: lexical 25 assertions; directory enumeration 39 base assertions; lifecycle model 34; overlapped cancellation 17; reaper 42; frame codec/state 57; message-mode transport 12. HANDLE-chain tests passed with the file-symbolic-link case explicitly skipped because this host disallowed it. Directory symbolic-link creation was also skipped locally with ERROR_PRIVILEGE_NOT_HELD (1314).
- GitHub Actions run #55 failed only in the directory-enumeration test: the test inspected only the first OS page even though the created reparse entry was on a later page. The harness now iterates every page before checking the reparse entry. Run #56 (commit `d559e1d`) is in progress; its result must be observed before claiming CI acceptance for the latest PR head.
- A directory HANDLE opened with read-only sharing blocked directory rename on this host, but did not block creation of a new child. Enumeration is therefore not a snapshot. Calls on one HANDLE must be serialized; returned names are not authorization and must be reopened relative to the pinned parent HANDLE and revalidated.
- The message-mode transport is still a synchronous test harness. Bounded per-frame ACK deadlines, an overall request deadline, REQUEST schema, ERROR semantics and disconnect coverage at every protocol phase are not implemented.
- The reaper prototype demonstrates one safe ownership pattern at a bounded four-operation test scale. It is not yet a final production concurrency cap or an IOCP-vs-event architecture decision.

### Phase 1 acceptance status

**IN PROGRESS / NOT ACCEPTED. Production filesystem confinement remains NO-GO.**

The source-to-contract audit still identifies all 15 registered filesystem operations/modes as not accepted: `workspace_roots`, `workspace_list`, `file_read`, `file_read_chunk`, `file_write`, `file_write_chunk`, `create_directory`, `get_file_info`, `read_multiple_files`, `list_directory`, `move_file`, `edit_block`, `start_search` filename mode, `start_search` content mode, and `read_file_tail`.

The following blockers remain:
1. The NumberOfLinks == 1 observation can become stale: Windows permits a new hard link after the check while the read HANDLE is still open. The protected-root/restricted-token denial tests are useful evidence, but the final threat-model decision and enforcement proof remain open.
2. Directory enumeration is bounded and HANDLE-relative but not snapshot-consistent under concurrent child creation/deletion; reparse-entry runtime coverage was skipped locally due privilege restrictions (CI rerun pending).
3. The frame transport lacks bounded ACK and request-wide deadlines, complete REQUEST/ERROR schemas, and full disconnect-phase coverage.
4. RootId-to-configured-ROOTS binding and request-scoped HANDLE lifecycle must be accepted end-to-end.
5. The operation-family race, transaction, permission-denied, failure/cleanup and provider-compatibility matrices remain incomplete.
6. The native probes are not integrated into production handlers. No production service, ACL migration, workspace deployment or runtime fallback was performed.

Exact next action: obtain a green latest-head CI run; then add bounded transport deadlines and REQUEST/ERROR semantics, expand the native transport disconnect tests, and continue the operation-family acceptance matrix. Do not integrate any candidate into Production until every Phase 1 gate is satisfied.


### PR #20 follow-up â€” request/error contract and deadlines (2026-11-27)
- Latest PR #20 head: `e9e1788a954a572a221160ed7e83a4a0c46bfc9d`; remains Draft, not merged.
- Added REQUEST payload schema: operation code, syntactically constrained rootId, UTF-16LE relative path, zero reserved field; READ_FILE requires a nonempty path and LIST_DIRECTORY permits the configured root. This validates syntax only; it does not bind rootId to configured ROOTS or authorize the caller.
- Added terminal ERROR payload with bounded numeric codes, retryable flag and reserved-zero checks; ACK is required for the terminal error.
- Added overflow-safe monotonic deadline arithmetic: one overall request deadline and each frame budget is the minimum of its per-frame cap and remaining request time.
- Extended actual overlapped named-pipe tests to 23 assertions. Two pending reads were canceled and safely reaped under one 500 ms request deadline with 200 ms per-frame caps; the second frame received only the remaining budget.
- Added request/error contract tests (44) and deterministic deadline tests (20). Message-mode pipe transport now has 28 assertions, including REQUEST and terminal ERROR round-trip.
- All ten native commands passed locally on this host. The preceding GitHub Actions run #56 completed green end-to-end for commit `d559e1d` (all then-configured native tests, npm audit, syntax, modular verification and MCP tests). The new commit `e9e1788` adds two more CI test commands; its own CI run must complete before claiming latest-head CI acceptance.
- The framed message-mode transport remains a synchronous test harness. The deadline arithmetic is tested against real overlapped reads, but it is not yet wired into the message-frame transport/reaper.

## 2026-11-27 follow-up â€” configured root registry and request contexts

- PR #20 latest head: ae0ea46126b4daee5d62e8ea2d5fafb94acabae5; Draft, not merged.
- Added test-only root-registry.c/.h: trusted config maps 1..8 unique rootIds to absolute paths; roots are opened once and retained; requests resolve rootId and use relative paths only.
- READ_FILE pins parent components relative to the configured root and opens the final regular file; LIST_DIRECTORY pins the requested directory. Active request contexts hold a registry reference; registry close refuses with ERROR_BUSY until contexts release their handles.
- The module validates configured root path type/reparse/delete-pending state, but it does NOT validate owner/DACL, authenticate the caller, load the application's actual ROOTS configuration, or integrate with Node handlers.
- Added 44 root-registry/request-context assertions: two-root selection, root and nested reads/listings, invalid root/path rejection, size caps, directory-vs-file rejection, request cleanup, shutdown while active, root namespace pinning and atomic invalid-config handling. Configured-root symlink test is skipped locally due ERROR_PRIVILEGE_NOT_HELD (1314); CI is expected to exercise it.
- All eleven native test commands passed locally on Windows x64 / MSVC. The previous CI run #58 was fully green for commit e9e1788; latest run #59 for ae0ea46 is in progress and includes the new root-registry test.
- Phase 1 remains IN PROGRESS / NOT ACCEPTED. All 15 production filesystem operations/modes remain unaccepted. Production confinement remains NO-GO.

## 2026-11-27 follow-up â€” end-to-end read-only vertical slice

- PR #20 latest head: d6a896675f1500a3834879bbed64a68efd43228d; Draft, not merged.
- Extended message-mode named-pipe tests to 86 assertions. The new end-to-end test sends a REQUEST, decodes its schema, resolves the configured rootId, acquires a request-scoped root/file HANDLE, reads the file, sends RESPONSE_HEADER/DATA/END as separate pipe messages, and validates the ACK for every frame.
- The vertical slice is still test-only and synchronous at the message-frame layer. It is not connected to the Broker service or Node handlers. The async deadline budget is tested separately against real overlapped pipe reads, not yet wired into this framed transport.
- All eleven native commands passed locally. GitHub Actions run #59 is fully green for the preceding commit ae0ea46, including all native commands, npm audit, lint, modular verification and MCP tests. Run #60 (ID 45971616128) for latest head d6a8966 is queued and must be observed.
- Remaining blockers: production root owner/DACL and client identity validation, production ROOTS integration, async framed ACK deadlines and disconnect coverage at each protocol phase, all write/edit/move/rename/delete operation families, operation race/transaction matrices, and hard-link mutation policy.
- Phase 1 remains IN PROGRESS / NOT ACCEPTED. All 15 production filesystem operations/modes remain unaccepted; production confinement remains NO-GO.

\n

### 2026-11-27 â€” current Phase 1 research status

- PR #20 remains Draft. Last pushed head: d74c23c4213c518db768a84771a1d48f290c74da. Run #63 (45973916065) is fully green for that head.
- Test-only REQUEST schema now has five read-only operation codes: READ_FILE, LIST_DIRECTORY, GET_FILE_INFO, READ_FILE_CHUNK and READ_FILE_TAIL. Its fixed header is 20 bytes and carries a checked 64-bit offset and bounded 32-bit length.
- File reads and metadata use the same validated final-file HANDLE. Chunk reads require an exact in-file range; tail reads return up to the requested suffix. Request contexts pin parent directory chains and hold registry references. Root-level LIST_DIRECTORY creates an independent root HANDLE view from the path obtained through the pinned root HANDLE and verifies exact volume serial plus 128-bit file ID, preventing shared enumeration cursors.
- A new overlapped message-mode ACK-read experiment applies a shared monotonic request deadline and per-frame cap. Timeout transfers the heap-owned OVERLAPPED/event/buffer/pipe HANDLE to a per-operation reaper thread and returns with a caller-owned completion ticket. The reaper frees resources only after terminal completion; a four-operation cap rejects the fifth outstanding operation. It has 58 assertions and passed four consecutive local runs. This is not a shared persistent reaper and is not integrated into the full framed transport.
- Twelve native test commands pass locally on Windows x64/MSVC. Key counts: root registry/request contexts 67; REQUEST/ERROR 62; message-mode transport 109; overlapped message-mode ACK reads 58; I/O lifecycle 34; deadline arithmetic 20; overlapped cancellation 23; reaper 42; frame codec 57. Some symbolic-link fixtures are explicit SKIPs due ERROR_PRIVILEGE_NOT_HELD (1314).
- Next increment must be committed/pushed and its own CI observed. Then integrate the tested per-operation reaper into full asynchronous message-mode frame/ACK operations and compare shared-reaper/IOCP alternatives.
- Remaining gates: production root owner/DACL and authenticated client identity; production ROOTS integration; full asynchronous framed deadlines/cancellation/disconnect matrix; workspace_roots/workspace_list/read_multiple_files/search; write/edit/create/move/rename/delete; directory enumeration consistency; hard-link mutation policy.
- Phase 1 remains IN PROGRESS / NOT ACCEPTED. All 15 production filesystem operations/modes remain unaccepted. Production confinement remains NO-GO.
- Original dirty checkout %USERPROFILE%\local-mcp-bridge remains untouched; no Production service, ACL migration or real workspace deployment.

## 2026-11-27 follow-up â€” WORKSPACE_ROOTS transport test

- Added a real message-mode named-pipe harness path for rootless WORKSPACE_ROOTS: REQUEST frame, schema decode, registry rootId-only payload, bounded RESPONSE_HEADER/DATA/END, per-frame ACK and byte-for-byte response verification.
- Message-pipe transport harness now passes 123 assertions; root registry/request contexts pass 72; REQUEST/ERROR contracts pass 69; directory enumeration passes 39 (plus four optional symlink assertions when privilege permits).
- The harness remains synchronous and test-only. It does not constitute production dispatch, deadline wiring, identity authorization or Node integration.
- CI run #67 was green for prior head 78c87be; the WORKSPACE_ROOTS transport changes are local pending commit/push and a new CI run.
## 2026-11-27 latest superseding state â€” WORKSPACE_ROOTS transport

- Current PR #20 remote head before this local batch: 78c87be289a4cf5423479bfd6e5670a26a6bae34. PR remains Draft and unmerged.
- The previously recorded 44 root-registry assertions are superseded: the expanded suite now passes 72 assertions. REQUEST/ERROR contract tests now pass 69 (previously 44/62 in older notes). Directory enumeration passes 39 assertions locally (plus four optional symlink checks if permitted).
- Added WORKSPACE_ROOTS as a rootless operation code 6. Its request contains no rootId/path; the registry emits only stable IDs in a bounded binary payload, never absolute paths. The request-context opener does not treat this metadata-only operation as a filesystem open.
- Added message-mode named-pipe coverage for the WORKSPACE_ROOTS request and response. Message-pipe transport tests now pass 123 assertions, including rootless request, root-ID-only payload, bounded response frames and ACKs.
- All eleven native test commands passed on this Windows x64/MSVC host after these local changes. The current local changes are not yet committed or pushed. The green CI run #67 applies to the earlier remote head 78c87be, not these unpushed changes.
- Production dispatch, Node/UI integration, root owner/DACL policy, caller identity, asynchronous deadline wiring and all 15 production filesystem operation acceptances remain outstanding. Phase 1 is IN PROGRESS / NOT ACCEPTED; production confinement remains NO-GO.
## 2026-11-27 latest overlapped ACK/reaper hardening

- Reviewed the heap-owned message reaper and found that its thread called GetOverlappedResult with bWait=FALSE immediately after starting. That could return ERROR_IO_INCOMPLETE and free the OVERLAPPED/buffer/pipe while the kernel still owned the pending I/O.
- Corrected the reaper to call GetOverlappedResult with bWait=TRUE, so it cannot release resources until the operation reaches a terminal completion.
- Added a gated regression assertion proving the reaper does not signal completion or release its slot before it is allowed to observe completion.
- Added a focused response TX/RX integration test: a delayed header ACK completes through the heap-owned overlapped read; the next DATA ACK is withheld, times out under the shared request deadline, transfers pipe/OVERLAPPED/buffer ownership to the reaper, and is drained before cleanup.
- The overlapped message-mode suite now passes 84 assertions locally (previously 58). This is still test-only; the one-thread-per-timeout reaper is not a production concurrency design.
'
[System.IO.File]::AppendAllText((Join-Path (Get-Location) $p), [Environment]::NewLine + $note, $utf8)

$p = 'HANDOFF.md'
$note = @'
## 2026-11-27 latest overlapped ACK/reaper correction

- In the real overlapped message-mode test harness, fixed a resource-lifetime race: the heap reaper previously called GetOverlappedResult(..., FALSE) immediately after handoff. If completion was not yet signaled, it could observe ERROR_IO_INCOMPLETE and free memory/pipe HANDLE still owned by the kernel. It now calls GetOverlappedResult(..., TRUE), which waits for terminal completion before cleanup.
- Added a gate-based regression proving the reaper retains its operation slot and ticket while completion observation is held back.
- Added focused framed TX/RX coverage: header ACK uses the heap-owned overlapped read and completes normally; DATA ACK is withheld, request deadline expires, operation is transferred to reaper, and resources are released only after terminal cancellation.
- Local overlapped-message-frame suite now passes 84 assertions (58 prior). Run all thirteen native commands locally before commit; push and poll CI for this change. The reaper remains a one-thread-per-timeout test prototype, not a final IOCP/shared-reaper architecture.
## 2026-11-27 workspace_list aggregate research

- Added test-only raya_root_registry_list_roots/raya_workspace_list_free. It snapshots configured root IDs/HANDLEs under lock, holds an active registry reference, opens a separate identity-verified directory HANDLE view per root, and enumerates each root independently.
- Each root returns a bounded first page of up to 64 entries, rootId and relative names only, no absolute paths. A second-page probe determines whether the result is truncated. Per-root failures map to bounded RAYA_ERROR categories and do not stop other roots.
- Root registry/request-context/workspace_list suite now passes 83 assertions, including two-root results, truncation, per-root failure isolation, cleanup and active-reference release.
- This is a test-only adapter, not full production workspace_list: no continuation token, framed dispatch, client authentication, Node handler, UI or production ROOTS loading.
## 2026-11-27 configured-root owner/DACL validation

- Added raya_validate_root_security and raya_root_registry_init_secure to the isolated native research. Security is checked from the already-open root HANDLE: service SID owner, present protected DACL, exactly four inheritable allow ACEs, service/SYSTEM/Administrators full access and authorized client read-only.
- Rejects extra/unknown trustees (including Everyone), duplicate ACEs, wrong client rights, wrong inheritance flags and default inherited DACLs. Secure registry initialization closes all opened root HANDLEs if any root fails validation.
- New build-root-security-policy-tests.cmd passes 31 assertions locally. Fixture uses current process user SID as a synthetic service owner and LocalService as synthetic client; it does not prove actual service identity or authenticated pipe peer identity.
- The CI workflow now includes the root-security policy test. Production client.policy loading and named-pipe client token/session binding remain open.

## 2026-11-28 architecture decision â€” service-owned workspace roots

The user approved ADR-0001 for isolated Phase 1 implementation: a dedicated Broker service identity owns protected workspace roots; the authorized client has direct read-only access; every mutation is Broker-mediated; trusted root/client policy is loaded from an independent service-owned config directory; unsupported operations fail closed. Read results must use service-private snapshots rather than relying on an admission-time source link-count check. This decision resolves the architecture choice, not the implementation or acceptance gates. Phase 1 remains IN PROGRESS / NOT ACCEPTED and Production remains NO-GO. Real workspace ACL/owner migration, persistent deployment, production handler integration, and Production release remain unauthorized.

The active isolated implementation branch is `phase1/filesystem-confinement-completion-20261128` in `%USERPROFILE%\Raya-Local-MCP-staging-20261126\phase1-implementation-20261128`. The original `%USERPROFILE%\local-mcp-bridge` checkout remains untouched. Already-passing tests for unchanged commits are not to be repeated.


## 2026-11-28 â€” first integrated Broker read slice (acceptance pending)

- Added `raya_root_registry_init_secure_handles`: it duplicates already-pinned root HANDLEs, validates disk-directory/non-reparse/non-delete-pending state and the exact service-owner/client-read-only DACL, and publishes the registry only after all roots pass. The caller retains ownership of input HANDLEs; partial initialization closes registry-owned duplicates.
- Added a separate focused test target. New targeted run: `PINNED_HANDLE_REGISTRY_TESTS: 10 passed, 0 failed` (MSVC x64). It covers duplicate ownership, caller-HANDLE preservation, atomic failure on a later invalid root, and invalid input HANDLE rejection.
- One earlier bundled test invocation also ran the legacy 31 security assertions along with the 7 new assertions. This repeated historical checks because the old harness bundled them; a focused target has since been added to avoid repeats.
- Created `.native-probe/broker-v2-integrated-read`: the service now initializes the root registry from its already-pinned root HANDLE, performs the read through a request-scoped registry context, copies to a service-private snapshot, and reads the returned bytes from that snapshot. Build succeeded under MSVC `/W4 /WX`.
- Elevated end-to-end acceptance for this new combined service path is pending. The current tool execution context is not elevated, so no service, ProgramData fixture, or ACL was created. `run-elevated-acceptance.ps1` is prepared to run only the new integrated path; it does not rerun the unchanged standalone peer-auth or I/O-cancellation suites.
- This is one integrated read-only vertical slice, not all 15 operations. Phase 1 remains IN PROGRESS / NOT ACCEPTED; Production remains NO-GO.

## 2026-11-28 â€” integrated Broker read Elevated acceptance PASS

User ran `.native-probe/broker-v2-integrated-read/run-elevated-acceptance.ps1` from an elevated PowerShell session after commit `6da70f3`. Observed evidence:

- Service created and ran as `NT SERVICE\RayaFsBrokerV2Integrated20261128`; service process ExitCode 0.
- `PASS read-only configured root`; `PASS unknown root rejected`; `PASS unsupported operation rejected`; `PASS caller-supplied absolute path rejected`.
- Independent config and protected root each rejected an over-broad Everyone Modify DACL and passed again after restoration.
- Restricted-token checks denied file data write, WRITE_DAC, WRITE_OWNER, FILE_WRITE_ATTRIBUTES, directory FILE_ADD_FILE, broker image GENERIC_WRITE, and hard-link creation into the protected fixture.
- Pinned-root acceptance completed after the configured root path was renamed/replaced with a decoy; service continued to use its pinned original root HANDLE.
- `BROKER_V2_PINNED_ROOT_ACCEPTANCE_PASS` and `BROKER_V2_INTEGRATED_READ_ACCEPTANCE_COMPLETED` observed.
- Cleanup verified service absent, zero broker processes, original/renamed fixtures absent, image absent, and build outputs absent (`CLEANUP_VERIFIED`).

This accepts the isolated one-root legacy-text authenticated read vertical slice only. It does NOT accept the binary framed transport, dynamic multi-root configuration, or any of the 15 Local MCP operations. Phase 1 remains IN PROGRESS / NOT ACCEPTED; Production remains NO-GO. Next integration gate is binary message-mode framed request/response transport in the same authenticated service process, followed by trusted multi-root config and operation-by-operation acceptance. Do not rerun this successful Elevated test unless the integrated service code or its security dependencies change.
## 2026-11-28 binary-framed integrated Broker acceptance PASS

User ran `.native-probe/broker-v2-integrated-read/run-framed-acceptance.ps1` from an elevated PowerShell session after commit `2b5d1ec`. Observed evidence:

- MSVC build completed for `broker-v2.c`, `relative-path.c`, `handle-chain.c`, `read-frame.c`, `root-registry.c`, service-account helper and security-negative helper.
- Disposable service created as `NT SERVICE\RayaFsBrokerV2Integrated20261128`; fixture prepared and protected service image installed.
- `PASS binary framed read-only configured root`.
- `PASS binary framed unknown root rejected`.
- `PASS known but unsupported operation rejected with ERROR frame`.
- `PASS WORKSPACE_ROOTS exposes configured IDs only`.
- `BROKER_V2_BINARY_FRAMED_PROTOCOL_ACCEPTANCE_PASS` observed.
- Cleanup completed and verified service absent, zero Broker processes, fixture/renamed fixture/image absent and build outputs absent (`CLEANUP_VERIFIED`).

This accepts the isolated one-root binary-framed authenticated read + root-ID enumeration vertical slice only. It does not accept dynamic multi-root configuration, other filesystem operations, full async deadline/cancellation behavior in this integrated service, or Node/production dispatch. Phase 1 remains IN PROGRESS / NOT ACCEPTED; Production remains NO-GO. Do not rerun this successful focused framed acceptance unless its code or security dependencies change.
## 2026-11-28 trusted root policy loader (Elevated acceptance pending)

- Replaced the integrated probe's compile-time root path / hard-coded `fixture` registration with a strict `roots.policy` loader read relative to the already pinned service-owned config directory.
- Root directory names are single direct-child components opened relative to the pinned `ProgramData` HANDLE using the existing `OBJ_DONT_REPARSE` directory opener. Absolute paths, separators, traversal components, malformed records, invalid IDs and more than eight roots are rejected.
- Each root is checked for the exact protected service-owner/client-read-only DACL and supplied to `raya_root_registry_init_secure_handles`; the registry duplicates and revalidates the already-open HANDLEs. No request path or client-supplied root path is used.
- Fixture preparation now creates protected `roots.policy`; cleanup removes it. Current fixture still declares one root, so multi-root positive/negative acceptance is not yet established.
- MSVC `/W4 /WX` build and `git diff --check` pass. The new root-policy loading path changes a security-critical startup dependency and requires a fresh focused Elevated acceptance before it can be accepted. Prior successful framed and legacy acceptance evidence is not repeated or promoted to this new code.
- Phase 1 remains IN PROGRESS / NOT ACCEPTED; Production remains NO-GO.
## 2026-11-28 trusted roots.policy loader â€” Elevated framed acceptance PASS

User reran `.native-probe/broker-v2-integrated-read/run-framed-acceptance.ps1` after the trusted root-policy loader change. Observed output:

- MSVC build passed for Broker, relative-path, HANDLE-chain, frame codec, root registry, service-account helper and security-negative helper.
- Disposable service created as `NT SERVICE\RayaFsBrokerV2Integrated20261128`; fixture and image setup completed.
- `PASS binary framed read-only configured root`.
- `PASS binary framed unknown root rejected`.
- `PASS known but unsupported operation rejected with ERROR frame`.
- `PASS WORKSPACE_ROOTS exposes configured IDs only`.
- `BROKER_V2_BINARY_FRAMED_PROTOCOL_ACCEPTANCE_PASS`.
- Cleanup completed; `CLEANUP_VERIFIED` confirmed service absent, zero Broker processes, fixture/renamed fixture/image absent and build outputs absent.

This specifically revalidates service startup and root registration through the protected `roots.policy` loader. It accepts only the current one-root configuration and the framed READ_FILE/WORKSPACE_ROOTS vertical slice. It does not establish multi-root behavior, malformed/duplicate policy rejection by runtime acceptance, the other filesystem operations, full async cancellation/deadline integration, or Node/production dispatch. Phase 1 remains IN PROGRESS / NOT ACCEPTED; Production remains NO-GO. Do not repeat this focused test unless its code or security dependencies change.
## 2026-11-28 two-root framed acceptance prepared (Elevated run pending)

- Expanded the disposable `roots.policy` fixture from one root to two independently protected roots: `fixture` and `archive`, each with a distinct payload.
- The framed client now verifies reads from both configured root IDs, rejects an unknown third ID, and verifies that `WORKSPACE_ROOTS` returns exactly the two configured IDs in policy order without paths.
- Extended collision guards and cleanup inventories for the second disposable root. Cleanup removes both root payloads and directories; no persistent fixture is intended.
- MSVC `/W4 /WX` build passed after these changes. PowerShell syntax checks passed for the framed runner, setup and cleanup scripts. The build outputs were then removed and `CLEANUP_VERIFIED` confirmed no service/process/fixture/image/build output remained.
- This is implementation/build evidence only. The new two-root runtime behavior has NOT yet been run Elevated and is not accepted. The next action is the focused `run-framed-acceptance.ps1` Elevated run. Phase 1 remains IN PROGRESS / NOT ACCEPTED; Production remains NO-GO.
## 2026-11-28 two-root framed Broker acceptance PASS (Elevated)

User ran `.native-probe/broker-v2-integrated-read/run-framed-acceptance.ps1` Elevated after expanding the trusted policy fixture to two roots. Observed results:

- MSVC build passed for Broker, relative-path, HANDLE-chain, frame codec, root registry, service-account helper and security-negative helper.
- Disposable service created and fixture/image setup completed.
- `PASS binary framed read-only configured root` (`fixture`).
- `PASS binary framed read-only second configured root` (`archive`).
- `PASS binary framed unknown root rejected`.
- `PASS known but unsupported operation rejected with ERROR frame`.
- `PASS WORKSPACE_ROOTS exposes exactly two configured IDs`.
- `BROKER_V2_BINARY_FRAMED_PROTOCOL_ACCEPTANCE_PASS`.
- Cleanup completed; `CLEANUP_VERIFIED` confirmed service absent, zero Broker processes, fixture/renamed fixture/image absent and build outputs absent.

This accepts the tested two-root trusted-policy loading and binary-framed READ_FILE/WORKSPACE_ROOTS vertical slice only. It does not accept malformed/duplicate policy rejection, more than two roots, the remaining Local MCP operations, full async cancellation/deadline integration, or Node/production dispatch. Phase 1 remains IN PROGRESS / NOT ACCEPTED; Production remains NO-GO. Do not repeat this focused test unless its code or security dependencies change.
## 2026-11-28 roots.policy negative acceptance PASS (Elevated)

- Added .native-probe/broker-v2-integrated-read/run-roots-policy-negative-acceptance.ps1.
- The disposable service-startup test covers duplicate root IDs, missing/multiple separators, invalid root-ID characters, traversal in a root leaf, blank records, nonexistent root directories, more than the eight-root registry limit, and an empty policy.
- User ran the script Elevated: all nine invalid policies were rejected by actual service startup with nonzero exit codes; the security descriptor remained unchanged across content rewrites.
- The known-good two-root policy was restored and revalidated: framed reads from both roots passed, unknown root was rejected, unsupported operation returned a structured ERROR frame, and WORKSPACE_ROOTS exposed exactly two IDs.
- Observed BROKER_V2_ROOTS_POLICY_NEGATIVE_ACCEPTANCE_PASS and CLEANUP_VERIFIED service=absent brokerProcesses=0 fixture=absent renamedFixture=absent image=absent buildOutputs=absent.
- Phase 1 remains IN PROGRESS / NOT ACCEPTED; Production remains NO-GO. Do not repeat this focused test unless its code or security dependencies change.

## 2026-11-28 â€” framed READ_FILE_CHUNK implementation (Elevated acceptance pending)

- Extended the isolated integrated Broker dispatch to accept READ_FILE_CHUNK in addition to READ_FILE.
- The chunk request uses the existing overflow-safe offset/length request contract and the existing request-scoped validated file HANDLE. The Broker reads only the requested range, copies those bytes to a service-private snapshot, and sends the snapshot bytes through the existing framed RESPONSE_HEADER/DATA/END + ACK transport.
- Extended the framed client acceptance path with a 13-byte read at offset 7 and an exact byte-for-byte assertion against the fixture payload.
- MSVC x64 build via .native-probe/broker-v2-integrated-read/build.cmd passed with /W4 /WX; git diff --check passed.
- The current tool process is not elevated, so the focused .native-probe/broker-v2-integrated-read/run-framed-acceptance.ps1 runtime test was not run. It now includes the new chunk case because it invokes --client-test. Do not mark file_read_chunk accepted until the Elevated runner passes.
- No production dispatcher, legacy fallback, configured root, ACL, service, dependency, or production source was changed. Phase 1 remains IN PROGRESS / NOT ACCEPTED; Production remains NO-GO.
## 2026-11-28 â€” Elevated framed READ_FILE_CHUNK acceptance passed

User ran .native-probe/broker-v2-integrated-read/run-framed-acceptance.ps1 elevated and supplied the complete output. It rebuilt all native components and reported:
- PASS binary framed read-only configured root
- PASS binary framed read-only second configured root
- PASS binary framed bounded file chunk (13 bytes at offset 7, exact byte comparison)
- PASS binary framed unknown root rejected
- PASS known but unsupported operation rejected with ERROR frame
- PASS WORKSPACE_ROOTS exposes exactly two configured IDs
- BROKER_V2_BINARY_FRAMED_PROTOCOL_ACCEPTANCE_PASS
- CLEANUP_VERIFIED service=absent brokerProcesses=0 fixture=absent renamedFixture=absent image=absent buildOutputs=absent

This closes the Elevated runtime gate for the isolated Broker READ_FILE_CHUNK vertical slice only. The Local MCP production offsetBytes/nextOffsetBytes/totalBytes/done/base64 mapping, cross-request chunk continuity/mutation semantics, dispatcher integration, and remaining operation acceptance are still open. No production acceptance is implied.
## 2026-11-28 â€” framed READ_FILE_TAIL and GET_FILE_INFO implementation (Elevated acceptance pending)

- Added authenticated Broker dispatch for READ_FILE_TAIL. It uses the existing request-scoped validated regular-file HANDLE, bounded byte-suffix read (request.length <= 256 KiB), service-private snapshot, and framed response/ACK transport. The client acceptance runner requests the final 16 bytes and compares them exactly.
- Added authenticated Broker dispatch for GET_FILE_INFO. It serializes a fixed 48-byte record from the same validated regular-file HANDLE: size, link count, attributes, creation/access/write FILETIMEs, and directory/reparse/delete-pending flags. Metadata requests are not artificially limited by the 256 KiB content-read cap. The client acceptance runner validates fixture size, one link, normal attributes, and clear flags.
- MSVC x64 `/W4 /WX` build passed after these changes. `npm run lint`, `npm test` and `git diff --check` passed.
- Elevated framed runtime acceptance has not yet been run because the connected PowerShell process is not elevated. The updated `.native-probe/broker-v2-integrated-read/run-framed-acceptance.ps1` includes both new cases; do not mark either operation accepted until the user-run script passes and cleanup is verified.
- Scope limitations remain: READ_FILE_TAIL is currently byte-suffix semantics, not production line-count/UTF-8-boundary semantics; GET_FILE_INFO currently admits regular files only, not directories/reparse entries. `read_multiple_files` still has no native batch request/response contract and remains unintegrated. The Node Local MCP dispatcher is not connected to this test-only Broker, and no path-based fallback or Production integration was added.
- Phase 1 remains IN PROGRESS / NOT ACCEPTED; Production remains NO-GO.
## 2026-11-28 integrated Broker read acceptance update

- The isolated `.native-probe/broker-v2-integrated-read` service now dispatches `READ_FILE`, `READ_FILE_CHUNK`, `READ_FILE_TAIL`, `GET_FILE_INFO`, and rootless `WORKSPACE_ROOTS` through the framed protocol. This remains a test-only service vertical slice, not production Local MCP integration.
- Elevated Windows acceptance passed after correcting the metadata test to allow benign regular-file attributes (observed `0x00002020`, ARCHIVE plus NOT_CONTENT_INDEXED) while continuing to reject DIRECTORY and REPARSE_POINT. The test verified 48-byte metadata response, exact file size (54), one link, and zero flags.
- User-run elevated output ended with `BROKER_V2_BINARY_FRAMED_PROTOCOL_ACCEPTANCE_PASS` and `CLEANUP_VERIFIED service=absent brokerProcesses=0 fixture=absent renamedFixture=absent image=absent buildOutputs=absent`.
- The acceptance runner also passed configured-root reads, second-root reads, bounded chunk read, bounded byte-tail read, unknown-root rejection, unsupported-operation ERROR framing, and exact two-ID WORKSPACE_ROOTS response.
- The earlier metadata failure was a test expectation defect: it required `FILE_ATTRIBUTE_NORMAL`, while the real file reported valid benign attributes `0x00002020`. No Broker metadata encoding change was needed for this correction; only the test's attribute predicate and failure diagnostics changed.
- `GET_FILE_INFO` passed only in this isolated regular-file framed test vertical slice; this is not full operation acceptance. Directory/reparse semantics, production response mapping, dispatcher integration, and full operation-level race/lifecycle acceptance remain open. `READ_FILE_TAIL` is still a bounded byte suffix, not the production line/UTF-8 tail contract. Local MCP `file_read_chunk` response mapping is now implemented behind optional Broker mode; the new native client requires Elevated end-to-end acceptance. Cross-request file identity/version continuity remains open.
- Local `npm run lint`, `npm test`, MSVC build, and `git diff --check` passed during this correction cycle. No changes were pushed to GitHub or integrated into Production.

## 2026-11-28 Local MCP Broker-backed file_read_chunk implementation (Elevated acceptance pending)

- Added a Windows native client under `packages/raya-local-mcp/native/broker-client`. It uses local message-mode named-pipe I/O, the framed protocol codec, request/response validation, per-frame ACKs, 5-second I/O timeouts, a 12-second operation deadline, binary-only stdout, and a strict local `\\.\pipe\` name check. The client is built with `npm --workspace @ijoolaie/local-mcp run build:broker-client`; generated `.exe` output is not committed.
- Added `packages/raya-local-mcp/src/broker-client.mjs` and wired `file_read_chunk` to it when `RAYA_BROKER_REQUIRED=true` or any Broker configuration variable is present. In Broker mode, incomplete/invalid configuration, unavailable service, protocol errors, and Broker errors fail closed; the handler does not fall back to Node filesystem reads. When Broker mode is not configured, the pre-existing legacy handler remains enabled for compatibility and must not be mistaken for production Broker enforcement.
- Broker root IDs map to unique absolute paths that must be an exact subset of `MCP_ALLOWED_ROOTS`. Relative paths are derived locally and validated; Broker remains authoritative through its protected roots policy, authenticated peer identity, and pinned root/file HANDLEs.
- Extended the integrated Broker chunk response v1 to carry `totalBytes:u64-le`, `offsetBytes:u64-le`, then chunk bytes. The size and content are obtained from the same request-scoped validated file HANDLE. Chunk requests can reach EOF and are clamped to available bytes; offsets beyond EOF are rejected. The chunk payload is capped at 256 KiB including its 16-byte envelope (maximum content 262,128 bytes).
- Local MCP maps the response to `offsetBytes`, `nextOffsetBytes`, `totalBytes`, `done`, and `contentBase64`. Each call opens a new request-scoped HANDLE; cross-call identity/version continuity is not yet provided. A caller can detect size changes by comparing `totalBytes`, but same-size content mutation between calls is not fully detectable.
- Extended `run-framed-acceptance.ps1` to build the native client and run `node-broker-client-acceptance.mjs` while the disposable Elevated Broker service is active. The Node acceptance covers offset chunks, short final chunks, exact EOF, beyond-EOF rejection, and path escape rejection. Elevated end-to-end execution passed on 2026-11-28 through MCP tools/call, Local MCP, native client, and authenticated Broker; cleanup was verified.
- Verified locally: native MSVC `/W4 /WX` client and Broker builds; `npm --workspace @ijoolaie/local-mcp run build:broker-client`; `npm run lint`; `npm test` including Broker config/fail-closed tests; and `git diff --check`. The configuration smoke also confirmed that a missing service fails closed. These local checks supplement the completed Elevated end-to-end acceptance.
- Production remains NO-GO. The service still uses test-only fixed service/pipe/configuration/fixture names; there is no stable installer, production root-policy provisioning, service lifecycle integration, or default Broker-required deployment. No push, PR update, or Production change was made.
- EOF contract discrepancy resolved on 2026-11-28: the research contract now matches the existing Local MCP behavior (clamp requested length at EOF; accept offset equal to EOF as an empty completed chunk; reject offset beyond EOF). The new beyond-EOF negative case passed in Elevated end-to-end acceptance on 2026-11-28, and cleanup was verified. Cross-request object identity/version continuity and mutation semantics remain unresolved.



## 2026-11-28 Broker immutable read-snapshot protocol implementation (Elevated acceptance pending)

- Integrated `snapshot-manager.c` into the isolated Broker service build and lifecycle. The manager initializes after trusted service/client/root setup, is shut down before the pinned config HANDLE closes, and receives periodic reaping after each bounded pipe connect/serve cycle.
- Added strict framed operations 7/8/9: `CREATE_READ_SNAPSHOT`, `READ_SNAPSHOT_CHUNK`, `CLOSE_READ_SNAPSHOT`. Create uses the validated READ_FILE context HANDLE and returns a 32-byte opaque token plus u64 size. Read/close require root ID + token; read also requires offset/length and returns total-size/offset/data. SID/session are passed from service policy only after the actual impersonated pipe identity has matched that policy; request fields cannot choose an identity or path for follow-up reads.
- Added strict codec checks for required token suffixes, zero/nonzero token rules, root/path shape, and truncated tokens. The dedicated codec harness passed all 11 positive/negative checks: `SNAPSHOT_PROTOCOL_CODEC_ACCEPTANCE PASS failures=0`.
- MSVC `/W4 /WX` Broker + Snapshot Manager build, `npm run lint`, `npm test`, and `git diff --check` passed.
- Updated `run-framed-acceptance.ps1` to exercise real named-pipe create, cross-call chunks, wrong-root denial, short final chunk, exact EOF, beyond-EOF rejection, close and post-close denial. This session is not elevated; running that service-level acceptance here correctly stopped at the script's elevation guard. No elevated service-account result is claimed yet.
- Local MCP does not yet expose the new snapshot operations. Existing `file_read_chunk` still uses the request-scoped path, so its status remains Partial until Local MCP token lifecycle is implemented and accepted. Phase 1 remains IN PROGRESS / NOT ACCEPTED; Production remains NO-GO. No push, PR update, merge or Production change was made.

## 2026-11-28 Elevated end-to-end Local MCP â†’ Broker file_read_chunk acceptance PASS

User ran `.native-probe/broker-v2-integrated-read/run-framed-acceptance.ps1` in an elevated PowerShell session. The supplied output confirms:
- MSVC build passed for Broker, protocol/handle/root-registry components, service-account helper and security-negative helper.
- Disposable service and fixture/image setup succeeded.
- Existing Broker acceptance passed: configured root, second configured root, bounded chunk, short final chunk, byte tail, regular-file metadata, unknown-root rejection, unsupported-operation ERROR frame, and exact two-ID WORKSPACE_ROOTS.
- The native Local MCP Broker client built successfully.
- Actual MCP `tools/call` succeeded through `file_read_chunk` â†’ Local MCP handler â†’ native Windows client â†’ authenticated Broker.
- Offset chunk envelope, short final chunk, exact EOF empty completed response, and out-of-root rejection all passed.
- `BROKER_V2_BINARY_FRAMED_PROTOCOL_ACCEPTANCE_PASS` and `CLEANUP_VERIFIED service=absent brokerProcesses=0 fixture=absent renamedFixture=absent image=absent buildOutputs=absent` were reported.

This closes the Elevated end-to-end runtime gate for the isolated `file_read_chunk` vertical slice. It does NOT complete Phase 1 or production acceptance. Remaining gates include resolving the documented EOF overrun contract discrepancy, cross-request file identity/version continuity and mutation semantics, stable configurable production service/pipe/root-policy lifecycle, and integration/acceptance of the remaining filesystem operations. Broker mode remains opt-in; legacy fallback remains when it is not configured. Production remains NO-GO. No push, PR update, merge, or Production change was made.

## 2026-11-28 Elevated immutable Broker snapshot protocol acceptance PASS

- User-run elevated `run-framed-acceptance.ps1` passed end-to-end after fixing the `WORKSPACE_ROOTS` encoder validation: that operation legitimately has an empty root ID and empty path, so the encoder now applies root/path requirements only to operations that require them.
- Snapshot codec regression suite passed 14 checks, including WORKSPACE_ROOTS empty-identity round trip and strict CREATE/READ/CLOSE token validation.
- MSVC build passed for Broker + Snapshot Manager. Disposable virtual-service-account setup succeeded.
- Elevated service tests passed for both configured roots, bounded chunk/tail, regular-file metadata, unknown-root rejection, unsupported-operation ERROR, and exactly two configured root IDs.
- Authenticated `CREATE_READ_SNAPSHOT` / multi-call `READ_SNAPSHOT_CHUNK` / `CLOSE_READ_SNAPSHOT` acceptance passed, including wrong-root denial, short final chunk, exact EOF, beyond-EOF rejection, and post-close denial.
- Existing Local MCP `file_read_chunk` MCP tools/call â†’ Local MCP â†’ native client â†’ Broker path also passed; this remains the existing request-scoped chunk operation and is not wired to snapshot tokens.
- Final result: `BROKER_V2_BINARY_FRAMED_PROTOCOL_ACCEPTANCE_PASS`; cleanup verified service absent, brokerProcesses=0, fixture/renamedFixture/image/buildOutputs absent.
- Temporary ROOTS diagnostics were removed after success. A clean rebuild, codec rerun, lint/test and diff validation are being performed against that cleanup.
- Status boundary: Broker snapshot protocol Elevated service acceptance is PASS; Local MCP snapshot token lifecycle and cross-request continuity remain NOT IMPLEMENTED. `file_read_chunk` remains Partial, Phase 1 remains IN PROGRESS / NOT ACCEPTED, Production remains NO-GO. No push, PR update, merge or Production change was made.

## 2026-11-28 Local MCP immutable snapshot continuation implementation (Elevated acceptance PASS)

- Extended the packaged native Windows Broker client with operations 7/8/9: CREATE_READ_SNAPSHOT, READ_SNAPSHOT_CHUNK and CLOSE_READ_SNAPSHOT. The client validates the 40-byte create response, total-size/offset/chunk envelope and empty close response. Snapshot tokens are read from stdin as exactly 32 binary bytes, never passed in process arguments, and cleared from native request/response buffers.
- Ported the strict snapshot request codec and token validation into the packaged client. Its native build passes MSVC `/W4 /WX`; the 14-check snapshot codec acceptance also passes.
- Local MCP `file_read_chunk` now accepts optional `snapshotId`. In Broker mode, a first call creates a snapshot and returns a random local ID when more chunks remain; follow-up calls must supply the ID and next offset. The adapter binds IDs to the MCP session and exact path, rejects cross-session/path reuse and concurrent use, closes the Broker token at EOF, and bounds local retention to two snapshots with 55-second idle / four-minute absolute expiry.
- `registerAuditedTool` now forwards the MCP SDK's request-handler context. HTTP uses `extra.sessionId`, with the validated `mcp-session-id` request header as a fallback for SDK requests where `extra.sessionId` is absent; STDIO uses the single-client server process identity. HTTP snapshot reads fail closed if neither session source is available.
- Snapshot-manager resource-limit/quota errors and the two-local-snapshot cap retain compatibility by falling back to the existing request-scoped Broker chunk operation; such results explicitly return `snapshot:false` and do not claim cross-call continuity. Files above the Snapshot Manager's 16 MiB cap remain on the request-scoped path only if the Broker returns the resource-limit error.
- Extended the elevated acceptance client to verify cross-session denial, path binding, source mutation after the first chunk while later chunks still return the captured original bytes, multi-call continuation through actual MCP `tools/call`, and automatic close at EOF.
- Elevated end-to-end runner `.native-probe/broker-v2-integrated-read/run-framed-acceptance.ps1` PASSED on 2026-11-28. It verified the complete MCP `tools/call` â†’ Local MCP â†’ native client â†’ authenticated Broker path, two-call snapshot continuation, source mutation after capture while the second chunk still returned original captured bytes, session/path binding, automatic close at EOF, offset/EOF limits, and out-of-root rejection. The disposable service, Broker processes, fixture, renamed fixture, image, and build outputs were all verified absent after cleanup.
- Post-acceptance local checks: packaged native client build (MSVC `/W4 /WX`), Broker build, all 14 snapshot codec checks, `npm run lint`, `npm test`, and `git diff --check` all PASS.
- Dedicated authenticated Streamable HTTP acceptance was executed successfully in the same Elevated runner on 2026-11-28. It verified real MCP SDK HTTP `tools/call`, stable caller-session context, exact-path binding, immutable continuation after source mutation, and automatic close at EOF. This was one HTTP client/session; simultaneous cross-session reuse and disconnect cleanup were not tested. Remaining gates: HTTP disconnect lifecycle, idle and absolute expiry, quota stress, actual service-account DACL verification, forced-process-termination cleanup, and filesystem/provider coverage beyond the tested Windows fixture. Stable production service/pipe/root-policy lifecycle and the remaining filesystem operations are also not accepted.
- Status boundary: the isolated Local MCP snapshot continuation vertical slice is ELEVATED-ACCEPTED. `file_read_chunk` remains Partial at the broader Phase 1/production scope; Phase 1 remains IN PROGRESS / NOT ACCEPTED; Production remains NO-GO. No push, PR update, merge or Production change was made.

## 2026-11-29 â€” constrained filesystem worklist items 1â€“4

The user authorized worklist items 1 through 4 only. Items 5â€“8 are not authorized yet; do not begin item 5 until the user explicitly instructs it. This worklist is distinct from the numbered phases in PROJECT-ROADMAP.md.

- **Item 1 â€” Snapshot gaps:** Snapshot Manager acceptance now passes independent absolute expiry and 24 repeated absolute-expiry/quota-release cycles. The updated Elevated runner includes actual virtual-service-account owner/DACL inspection and forced Broker-process termination with delete-on-close cleanup verification. The HTTP harness includes two real client sessions, cross-session token rejection, and session DELETE cleanup/quota progression. These new service-level checks have not yet been run against the current code. The current host exposes only C: and D: as NTFS volumes; no non-NTFS filesystem/provider is available for this acceptance; stable production service/pipe/root-policy lifecycle remains unaccepted and is not authorized for production deployment.
- **Item 2 â€” read_file_tail:** The existing bounded Broker byte-tail primitive now returns total size and actual byte offset in a 16-byte envelope. The packaged native client and Local MCP adapter implement 1â€“2000 line semantics, CRLF/LF splitting, and removal of a truncated leading UTF-8 continuation sequence. Direct and MCP cases are in the Elevated runner; runtime acceptance is pending.
- **Item 3 â€” get_file_info and read_multiple_files:** GET_FILE_INFO now has a packaged native-client decoder and Local MCP Broker-mode dispatch. READ_MULTIPLE_FILES now has native operation ID 10, an authenticated bounded batch request/response, independent per-file status records, max 20 paths, 256 KiB per file, and 1 MiB aggregate content. The batch adapter currently requires every path to belong to the same configured root. Direct and MCP acceptance cases are in the Elevated runner; runtime acceptance is pending.
- **Item 4 â€” Directory and Search:** LIST_DIRECTORY now dispatches through the existing handle-relative directory chain and enumeration primitive, with a 1â€“2000 entry cap, bounded metadata response, reparse reporting without traversal, and explicit truncation. Local MCP recursive listing uses Broker calls in Broker mode. Content search now uses Broker-backed directory enumeration and bounded Broker snapshot reads, reusing the existing search-session pagination/expiry store. Filename search remains deliberately unimplemented and deferred to worklist item 6.
- **Build and local verification:** isolated Broker and packaged native client MSVC /W4 /WX builds passed. Snapshot protocol codec acceptance passed 14 checks. Snapshot Manager acceptance passed, including absolute expiry and 24 repeated cleanup cycles. npm_lint and npm_test passed (42 core, 34 format/config, HTTP auth/initialize, 36 URL-security checks). These checks do not replace the updated Elevated Broker/MCP acceptance runner.
- **Acceptance boundary:** No current production operation is accepted by the matrix. The updated run-framed-acceptance.ps1 must be run elevated to validate the current DACL, HTTP multi-session, tail, metadata, batch, directory, content-search, and forced-termination paths. Verify its final cleanup report. Do not repeat already-passing basic idle/quota component tests without a relevant code change.
- No Production service, root policy, ACL migration, handler fallback, Git commit, push, merge, or PR-state change was performed. No worklist item 5â€“8 implementation was started.

**Next action:** run the updated Elevated acceptance script and reconcile every PASS/FAIL against the matrix. Keep item 5 blocked until the user explicitly authorizes it.
## 2026-11-29 â€” Elevated acceptance failure triage

The user's first updated run-framed-acceptance.ps1 execution passed all 14 snapshot codec checks, the real virtual-service-account snapshot directory owner/protected-DACL check, the two configured-root reads, bounded chunk/EOF, byte-tail, regular-file metadata, unknown-root rejection, and authenticated Broker snapshot CREATE/READ/CLOSE. Cleanup was verified: service absent, zero Broker processes, fixture/image/build outputs absent.

The single visible Broker failure was a stale negative assertion: it still expected LIST_DIRECTORY to return UNSUPPORTED_OPERATION, even though worklist item 4 had implemented and dispatched LIST_DIRECTORY. The process exit code 2 was the test program's aggregate failure status; it did not mean two independent FAIL lines.

Removed only that obsolete negative assertion; did not add a new operation or an additional test. Broker rebuilt successfully with MSVC /W4 /WX afterward. The full Elevated runner must be rerun to confirm the correction and continue to the Node STDIO/HTTP, tail, metadata, batch, directory/content-search, two-session, and forced-termination stages. The earlier run stopped before those later stages, so none of them is accepted by that run.
## 2026-11-29 â€” worklist items 1â€“4 Elevated acceptance completed

The latest user-run elevated `.native-probe/broker-v2-integrated-read/run-framed-acceptance.ps1` completed with `BROKER_V2_BINARY_FRAMED_PROTOCOL_ACCEPTANCE_PASS` and verified cleanup (`service=absent`, `brokerProcesses=0`, fixtures/image/build outputs absent). In addition to the snapshot/HTTP/session checks, it passed forced-termination recovery (orphan private directory reaped at Broker restart and fresh directory removed on graceful shutdown), expanded `read_file_tail`, file/directory/junction `get_file_info`, bounded `read_multiple_files`, directory enumeration and content-search cases. The separate Snapshot Manager component suite also passed absolute expiry and 24-cycle cleanup stress.

Post-acceptance `git diff --check`, `npm test`, and `npm lint` exited 0. The complete evidence and remaining limitations are recorded in `PHASE1-FILESYSTEM-OPERATION-ACCEPTANCE-MATRIX.md`.

Scope remains items 1â€“4 only. This is isolated test-only runtime acceptance, not Production acceptance: all registered production operations remain NOT ACCEPTED/Partial; other filesystem/provider coverage is unavailable on the current NTFS-only host; stable production service/pipe/root-policy lifecycle and broader cancellation/mutation stress remain open. Items 5â€“8 were not started; item 5 still requires explicit authorization. No commit, push, PR update, merge, or Production change was made.

## 2026-11-29 â€” worklist items 5-8 implemented; Phase 1 closure pending Elevated acceptance

The user authorized worklist items 5-8. Their isolated implementation is now present on branch phase1/filesystem-confinement-completion-20261128:

- Item 5 â€” Write/Create/Move: Broker-mode file_write, create_directory and move_file now use authenticated framed Broker operations. Direct file_write is capped at 256 KiB. File publication uses a hidden temporary file in the configured root, flushes it, then performs a handle-relative no-replace rename into the destination parent. Parent-directory partial commits are reported. Startup/shutdown cleanup deletes only exact hidden temporary names owned by the service SID.
- Item 6 â€” file_write_chunk and filename search: chunk uploads are held in memory, bound to MCP session, UUID, exact target and total size; offsets are contiguous; total limit is 32 MiB, chunk limit 200 KiB, concurrent upload limit 2 and aggregate memory limit 64 MiB. Expiry, explicit abort, HTTP session-close cleanup and process-exit cleanup are implemented. Incomplete uploads create no disk artifacts; only the final chunk invokes Broker publication. Filename search now uses Broker-backed traversal with regex/extension/hidden filters, depth/result limits and existing continuation sessions.
- Item 7 â€” edit_block: Broker mode fails closed and never falls back to path-based writes. Existing-file atomic edit remains unsupported because an identity-conditional atomic replacement contract has not been established.
- Item 8 â€” final integration: run-framed-acceptance.ps1 now builds and runs the native mutation acceptance and expanded STDIO/HTTP acceptance scripts for write/create/move, chunk upload, filename search, edit_block rejection, session isolation/cleanup and mutation staging recovery.

Local evidence on 2026-11-29:
- Broker MSVC /W4 /WX build: PASS.
- Native mutation acceptance (MUTATION_OPS_ACCEPTANCE_PASS): PASS, including recursive parent creation, atomic no-overwrite publication, race checks, final-file attribute normalization, reserved-temp path rejection and deletion of a simulated service-owned orphan staging file.
- Packaged native Broker client build: PASS.
- npm lint: PASS.
- npm test: PASS (47-tool inventory; 42 core checks, 34 format checks, HTTP authentication/initialize, 36 URL-security checks and Broker configuration/fail-closed checks).
- Node syntax checks for the modified server/client/search and both new acceptance scripts: PASS.
- git diff --check: PASS.

The expanded Elevated end-to-end runner has NOT been executed after these item 5-8 changes. The connected PowerShell execution context was checked and is Medium Integrity / non-administrator (IsAdministrator=False), so it cannot install/start the disposable service for the required acceptance. The user must run this from an elevated PowerShell window:

    cd "%USERPROFILE%\Raya-Local-MCP-staging-20261126\phase1-implementation-20261128\.native-probe\broker-v2-integrated-read"
    .\run-framed-acceptance.ps1

Until that run reports the complete acceptance PASS and verified cleanup, Phase 1 remains IN PROGRESS / NOT ACCEPTED. Production remains NO-GO because stable installer/service lifecycle, production root-policy provisioning, non-NTFS provider coverage and production dispatcher integration remain open. No commit, push, PR update, merge or Production change was made; PR #19 and #20 remain Draft/open/unmerged.
## 2026-11-29 final isolated filesystem worklist result

The user-provided Elevated acceptance run now passes the complete isolated runner for worklist items 1-8. It ends with BROKER_V2_BINARY_FRAMED_PROTOCOL_ACCEPTANCE_PASS and verified cleanup (service=absent, brokerProcesses=0, fixture/image/build outputs absent). Item 5 atomic Broker Write/Create/Move, item 6 chunk upload and filename search, and item 7's explicit fail-closed edit_block decision are included. Post-run git diff --check, npm test, and npm run lint also exited 0.

The eight-item isolated implementation/acceptance worklist is complete. This is **not** formal Phase 1 completion: the binding 15-operation matrix still marks production operations Partial/Blocked pending full cross-cutting acceptance and production Local MCP dispatcher integration. The Broker remains isolated/opt-in with test configuration; production service installation/lifecycle and trusted root-policy provisioning remain open. Production remains NO-GO. edit_block remains unsupported and fail-closed. Non-NTFS coverage is unavailable on this host.

No commit/push, PR state change, merge, production deployment, or real workspace ACL/owner migration was performed. PR #19/#20 remain Draft/open/unmerged.

## 2026-11-29 - Phase 1 remaining-gate execution started

The isolated eight-item filesystem worklist has passed the user-run Elevated acceptance runner. Formal Phase 1 remains open under the 15-row production operation matrix and its cross-cutting acceptance rule.

A stale matrix statement was corrected: row 14 no longer says filename-mode acceptance is pending; row 13 records the separate Elevated STDIO filename-search acceptance. Content-search time/deadline cancellation, large-scale scan-cap stress, and production dispatcher acceptance remain open.

The Windows CI workflow now invokes .native-probe/broker-v2-integrated-read/run-framed-acceptance.ps1 after npm ci, so CI will build the integrated native Broker/client, install/start the disposable virtual-service-account Broker, run the full Elevated STDIO/HTTP acceptance, and verify cleanup. The job timeout was increased from 20 to 30 minutes. This is configured but **not yet remotely verified**; GitHub-hosted runner administrator/service-install behavior and the new workflow result remain pending until a CI run executes.

Architecture guardrail: current MCP handlers use Broker only when RAYA_BROKER_REQUIRED=true or Broker variables are present; otherwise legacy path-based handlers remain available. Do not make Broker mandatory or remove compatibility fallback until all production operation contracts, identity/race/cancellation/resource/cleanup gates, and the production service/root-policy lifecycle are accepted. No production service installer or deployment has been created.

## 2026-11-29 - Broker file_read_chunk cancellation vertical slice

The production Local MCP file_read_chunk handler now forwards the MCP SDK tool AbortSignal to the Broker client. The Broker client propagates cancellation through snapshot creation, snapshot reads and request-scoped reads. An already-aborted request is rejected before spawning the native client. When cancellation occurs during native I/O, the client process is terminated and the promise settles only after the child close event; snapshot cleanup paths remain independent of the cancelled signal.

New acceptance: .native-probe/broker-v2-integrated-read/node-broker-client-cancellation-acceptance.mjs uses the real MCP SDK and a deliberately nonresponsive disposable named-pipe server. It verifies pre-abort/no-spawn, MCP notifications/cancelled to extra.signal, native-client pipe closure before the native 5-second I/O timeout, and handler settlement. The test passed on Windows after rebuilding the packaged native client. The Elevated runner now executes it, and npm run lint syntax-checks it.

Local verification after this change: npm run lint PASS; npm test PASS (42 core, 34 format/config, HTTP auth/initialize, 36 URL-security, Broker configuration tests); git diff --check PASS; native Broker client MSVC build PASS; dedicated cancellation acceptance PASS. The complete Elevated service runner has not yet been rerun with this new test, and the new GitHub Actions workflow has not yet run remotely.

Scope limitation: this proves MCP cancellation through the JS/native-client boundary using a fake pipe; it does not yet prove Broker-side request-context cleanup on a real service cancellation. HTTP response-stream disconnect is not the same as an MCP notifications/cancelled message and remains a separate open gate. Other filesystem operations do not yet all forward MCP AbortSignal.

## 2026-11-29 - Broker dispatcher routing and HTTP disconnect cancellation

Additional Phase 1 implementation on the active staging branch:
- Broker-mode Local MCP file_read now uses a one-file read_multiple_files request, preserves the UTF-8 response contract and enforces the 256 KiB cap.
- Broker-mode workspace_list now enumerates configured roots through listDirectoryViaBroker with a 500-entry bound, per-root errors and truncation metadata.
- Advanced-tool registration now receives the same request-scoped HTTP cancellation context as audited tools. Broker client calls for list_directory, get_file_info, read_multiple_files, read_file_tail and search receive the MCP AbortSignal. Search traversal and content-read loops explicitly rethrow AbortError instead of counting cancellation as an inaccessible directory or skipped file.
- file_write_chunk combines the MCP request signal with the upload-session controller during final Broker publication. file_write, create_directory and move_file reject requests already cancelled before dispatch; once an atomic mutation is dispatched, it is not interruptible and its result may be indeterminate if the caller disconnects during commit.
- HTTP request handling now parses bounded single JSON-RPC messages (1 MiB maximum), rejects malformed JSON and batches, tracks active tool calls by session/request ID, caps the registry at 128, aborts on premature response disconnect/session DELETE/server shutdown, and has bounded cleanup for a disconnect racing handler startup.

New acceptance:
- node-broker-client-cancellation-acceptance.mjs: 6 checks passed; MCP notifications/cancelled reaches the tool AbortSignal and terminates the native client pipe before its 5-second I/O deadline.
- node-http-broker-disconnect-acceptance.mjs: 36 checks passed against the actual Local MCP HTTP server and deliberately nonresponsive fake named pipe. It covers prompt cancellation of file_read_chunk, list_directory on session DELETE, read_multiple_files on response disconnect, final file_write_chunk publication on disconnect, filename search on shutdown, malformed/Batch/oversized HTTP requests, continued session usability and upload-session cleanup.
- Added both tests to the Elevated acceptance runner and npm syntax checks. Added file_read and workspace_list tool-level checks to node-broker-client-acceptance.mjs for the next Elevated full run.

Fresh local verification after these changes: npm run lint PASS; npm test PASS (42 core checks, 34 format/config checks, HTTP auth/initialize, 36 URL-security checks and Broker configuration checks); git diff --check PASS; dedicated MCP and HTTP cancellation acceptance PASS.

**Not yet verified:** this connected PowerShell context is not elevated, so the complete service-backed run-framed-acceptance.ps1 was not rerun after these latest dispatcher changes. The new file_read/workspace_list tool-level tests in that runner therefore remain pending. The fake-pipe tests prove Local MCP-to-native-client cancellation, not Broker-side service request cancellation. Production service lifecycle, trusted root-policy provisioning, mandatory production dispatcher enforcement and full 15-operation cross-cutting acceptance remain open. Production remains NO-GO. No commit/push or PR state change was made.

## 2026-11-29 - full Elevated isolated filesystem acceptance passed

The user reran `.native-probe/broker-v2-integrated-read/run-framed-acceptance.ps1` in elevated PowerShell. The runner reached `BROKER_V2_BINARY_FRAMED_PROTOCOL_ACCEPTANCE_PASS`; because this marker is emitted after the cancellation suites, full Node-to-Broker tool acceptance (including `file_read` and `workspace_list`), HTTP snapshot isolation, forced Broker termination, startup orphan recovery and graceful shutdown, these stages all completed successfully. Final cleanup reported `CLEANUP_VERIFIED service=absent brokerProcesses=0 fixture=absent renamedFixture=absent image=absent buildOutputs=absent`.

This closes the eight-item isolated implementation/acceptance worklist for the tested Windows NTFS scope. Post-run `npm test`, `npm run lint` and `git diff --check` passed. The earlier pending note for `file_read` / `workspace_list` and the complete Elevated run is superseded by this result.

Formal Phase 1 remains IN PROGRESS / NOT ACCEPTED. The 15-operation matrix still has Partial/Blocked rows and requires production-equivalent service installation/lifecycle, trusted root-policy provisioning, mandatory dispatcher integration, broader operation-specific race/cancellation/resource/failure-cleanup acceptance and applicable filesystem-provider coverage. `edit_block` remains fail-closed; production remains NO-GO. No commit/push, PR state change, merge, production deployment or real workspace ACL/owner migration was performed.

## 2026-11-29 - HTTP content-search cancellation test

The HTTP disconnect acceptance now starts content-mode and filename-mode `start_search` requests concurrently during Local MCP server shutdown. The real Local MCP HTTP server plus deliberately stalled disposable named pipes confirms both native clients are cancelled and their pipes close; 38 checks pass. Content-mode cancellation is exercised during Broker directory-enumeration/traversal, not after enumeration succeeds and a Broker snapshot content read is in flight. Large-scale scan-cap/deadline stress, Broker-side cancellation cleanup, production service/root-policy lifecycle and mandatory production dispatcher integration remain open. No production deployment or PR state change was made.
## 2026-11-29 - cancellation harness correction and search stress coverage

The earlier Node `net.createServer` fake named-pipe harness was not sufficient evidence: the native client connection could close before the test issued cancellation. Those earlier 36/38-check cancellation claims are superseded. Both cancellation harnesses now use .NET `NamedPipeServerStream` with `PipeTransmissionMode.Message`, matching the native client's required message-mode pipe contract.

- MCP SDK cancellation-to-native-client acceptance: 7 checks passed. It verifies the native request is still live before `notifications/cancelled`, confirms the request is a `CREATE_READ_SNAPSHOT` operation, then verifies signal propagation, native pipe closure and handler settlement.
- Local MCP HTTP disconnect acceptance: 52 checks passed. It verifies each stalled native request is still live before cancellation, including the content-search sequence `LIST_DIRECTORY` -> `CREATE_READ_SNAPSHOT` -> in-flight `READ_SNAPSHOT_CHUNK`. The fake Broker sends valid framed responses and waits for ACKs; HTTP disconnect closes the in-flight snapshot-read client, after which `CLOSE_READ_SNAPSHOT` cleanup is observed. Filename-search enumeration is separately cancelled on server shutdown. This tests the Local MCP/native-client protocol boundary, not the Broker service's internal cancellation behavior.
- Added real-service search stress cases to `node-broker-client-acceptance.mjs`: exactly 10,000 traversed entries across five bounded directory pages, plus a 2,000-file content search intended to exercise the eight-second deadline. Added exact fixture cleanup in the native acceptance cleanup helper.
- Native Broker build passed after cleanup-helper changes. `npm run lint`, `npm test`, `git diff --check`, the 7-check MCP cancellation suite and the 52-check HTTP suite passed.

The current PowerShell host is not elevated, so the expanded full service-backed runner (including the new 10,000-entry and eight-second stress cases) has not yet been executed. Formal Phase 1 remains IN PROGRESS / NOT ACCEPTED; Production remains NO-GO.
## 2026-11-29 - superseding full Elevated acceptance with search stress results

The user supplied the terminal output from the latest elevated run of `run-framed-acceptance.ps1`. Both newly added real-service search stress tests passed:

- Filename search enforced the 10,000-entry traversal cap across bounded directory pages: `SEARCH_CAP_ACCEPTANCE scanned=10000 elapsedMs=308 truncated=true`.
- Content search enforced its eight-second deadline under snapshot-read load: `SEARCH_DEADLINE_ACCEPTANCE scanned=85 elapsedMs=8080 truncated=true`.

The run then passed the immutable snapshot/source-mutation test, MCP-session and exact-path binding, end-to-end MCP -> Local MCP -> native client -> Broker chunk continuation, EOF and out-of-range behavior, pre-IPC root confinement, concurrent HTTP-session isolation, cross-session snapshot rejection, HTTP DELETE quota release, forced Broker termination, startup orphan recovery, and graceful-shutdown cleanup. It ended with `BROKER_V2_BINARY_FRAMED_PROTOCOL_ACCEPTANCE_PASS` and `CLEANUP_VERIFIED service=absent brokerProcesses=0 fixture=absent renamedFixture=absent image=absent buildOutputs=absent`.

This supersedes the immediately preceding note that the scan-cap and deadline tests were pending. The eight-item isolated implementation/acceptance worklist is now complete for the tested Windows NTFS staging scope. It does not close formal Phase 1 or authorize Production: the production-equivalent service/root-policy lifecycle, mandatory production dispatcher integration, remaining operation-specific identity/race/cancellation/resource/failure-cleanup criteria, applicable non-NTFS provider coverage, and remote CI verification remain outstanding. `edit_block` remains unsupported and fail-closed. No commit, push, PR update, merge, production deployment, or real workspace ACL/owner migration was performed; PR #19 and #20 remain Draft/open/unmerged.
## 2026-11-29 — priorities 5-8 staging execution update

The user authorized priorities 5-8. The scope and exit criteria are defined in `docs/PHASE1-PRIORITIES-5-8-EXECUTION-PLAN.md`. Work remains confined to the isolated staging branch and disposable fixtures; no Production deployment, real workspace ACL/owner migration, mandatory Broker rollout, PR state change, merge, or push was performed.

- Priority 5: expanded `broker-client-config-test.mjs` to cover partial environment configuration, empty/array/invalid/duplicate/excessive root maps, non-allowlisted paths, and remote named-pipe rejection. The executable override alone intentionally does not activate Broker mode. Local config acceptance passed. Added the restricted-token write/DACL/owner/hard-link denial executable to the full Elevated runner. Added the roots.policy malformed-policy/startup-fail-closed runner as a separate hosted-CI step. The connected PowerShell host is not Administrator, so these new Elevated checks have not been run locally.
- Priority 6: the existing integrated runner already checks actual virtual service identity, authenticated pipe access, protected snapshot DACL, session/path binding, pinned-root behavior, and reparse/path confinement. The restricted-token negative executable is now included in the runner. No production operation row is promoted; full same-HANDLE and operation-specific authorization gaps remain.
- Priority 7: existing Elevated acceptance evidence includes bounded search (10,000-entry cap and eight-second content deadline), snapshot quotas/expiry stress, HTTP session isolation, cancellation/disconnect harnesses, forced process termination, startup orphan recovery and graceful shutdown. The cancellation fake-pipe tests prove the Local MCP/native-client boundary, not Broker-internal cancellation for every operation; this remains open.
- Priority 8: CI workflow now defines Windows 2022 and `windows-latest` matrix legs and a roots.policy negative acceptance step. YAML parsing passed. `npm run lint`, `npm test` (including expanded Broker configuration tests), `npm run verify:modular`, `npm audit` (0 vulnerabilities), and `git diff --check` passed locally. GitHub Actions run #82 / `46272378587` completed SUCCESS on prior committed HEAD `76a8d7b...`, before these local modifications; it is not evidence for the current uncommitted diff or new matrix/negative-policy step.

Current worktree has local modifications only. No commit/push/PR update was made. Non-NTFS providers remain untested; no production service lifecycle, trusted-root migration, or mandatory production dispatcher switch was introduced. Formal Phase 1 remains IN PROGRESS / NOT ACCEPTED; all 15 operation rows remain Partial or Blocked; Production remains NO-GO.

## 2026-11-30 — priorities 5-8 closeout and superseding acceptance evidence

- The latest user-provided Elevated run of `.native-probe/broker-v2-integrated-read/run-framed-acceptance.ps1` completed successfully. The terminal marker `BROKER_V2_BINARY_FRAMED_PROTOCOL_ACCEPTANCE_PASS` followed all runner stages; final cleanup confirmed `service=absent brokerProcesses=0 fixture=absent renamedFixture=absent image=absent buildOutputs=absent`. The run includes the real-service mutation-disconnect acceptance for `file_write`, `create_directory`, and `move_file`; post-dispatch disconnect correctly reports `commitState=unknown`, while independent probes verify the mutation commit. The earlier `PIPE_UNAVAILABLE Win32=121` did not recur.
- Search stress remains PASS: filename traversal cap `scanned=10000 elapsedMs=308 truncated=true`; content-search deadline `scanned=85 elapsedMs=8080 truncated=true`. Snapshot immutability/session binding, chunk continuation, concurrent HTTP-session isolation, forced Broker termination, orphan recovery and graceful cleanup also passed in that run.
- Hosted CI was checked against the exact pushed branch HEAD `bd2705505002b3824dbad77fde41783bcf30208d`. GitHub Actions run #84 / `46276798998` completed SUCCESS. Both matrix jobs passed: `windows-2022` and `windows-latest`. Each completed all native build/test steps, integrated Broker service/Local MCP acceptance, `roots.policy` startup fail-closed acceptance, dependency audit, syntax checks, modular clean-install verification, and MCP/format tests. This validates the committed HEAD and CI workflow; it does not validate subsequent uncommitted working-tree modifications.
- Current local staging worktree remains dirty with the previously listed 14 modified paths and two new acceptance scripts. `git diff --check` was rerun and exited 0 (only Git LF/CRLF normalization warnings). No successful test suite was rerun unnecessarily.
- Formal Phase 1 remains **IN PROGRESS / NOT ACCEPTED**. All 15 production operation rows remain Partial or Blocked; `edit_block` remains fail-closed; NTFS-only provider coverage, Broker-internal cancellation/cleanup for every operation, broader operation-specific same-HANDLE/race/failure/resource proofs, production service/root-policy provisioning and production dispatcher integration remain open. Production remains **NO-GO**.
- Priorities 5-8 are complete for their authorized staging scope. Priority 9 was separately authorized on 2026-11-30. P9-A lifecycle changes passed focused tests and the user's full Elevated SCM acceptance. ADR-0002's SID-only v2 `client.policy` and runtime Session ID capture are implemented in staging. `roots.policy v2` is now implemented in the isolated Broker: strict version/generation/record parsing, 1..8 root bounds, canonical IDs, duplicate ID/leaf/physical-identity rejection, NTFS-only admission, live volume serial + 128-bit File ID verification, and registry-level duplicate HANDLE identity defense. The fixture writer now generates policy records from real root HANDLE metadata. MSVC `/W4 /WX` build, 19 parser/contract assertions, and a real temporary-filesystem identity test pass. A focused Elevated script `run-roots-policy-v2-acceptance.ps1` has been created and syntax-checked; it was subsequently run successfully by the user after the latest P9-C changes. Trusted product provisioner and atomic policy publication/rollback remain deferred beyond the Phase 1 MVP. The user subsequently passed malformed `client.policy` service-start rejection/restoration in the Elevated runner and TokenSessionId query-failure injection in the real Named Pipe peer-auth integration. The remaining identity gate is a real second Windows logon session using the same SID, with cross-session snapshot read/close rejection and per-session isolation; ADR-0002 requires both same-SID sessions to be accepted, not that the second session be denied. This does not authorize production rollout, real ACL/root changes, mandatory dispatcher migration, PR updates, commit/push/merge, or release. The original `%USERPROFILE%\local-mcp-bridge` remains untouched; Production remains NO-GO.

### P9-C read-only roots.policy inventory — implemented in staging, runtime acceptance pending (2026-11-30)

Implemented in the isolated Broker source:

- Startup now inventories roots.policy, roots.policy.candidate, and roots.policy.backup relative to the already pinned configuration-directory HANDLE. The inventory opener uses NtCreateFile with a single-component relative name, OBJ_DONT_REPARSE, FILE_OPEN_REPARSE_POINT, FILE_NON_DIRECTORY_FILE, and exclusive share access. Only STATUS_OBJECT_NAME_NOT_FOUND and STATUS_OBJECT_PATH_NOT_FOUND are classified as ABSENT; every other open failure is INVALID/UNREADABLE and fails startup closed.
- Each present file is retained open while the complete three-name inventory is evaluated. On the same HANDLE, validation checks regular non-reparse single-link file properties, service-owned protected DACL, bounded exact bytes, strict v2 parser/generation, and FILE_ID_INFO. The active HANDLE is then consumed directly by the existing roots-policy parser/admission path; startup does not close and reopen the active file between inventory and parsing.
- The read-only planner accepts only: (1) VALID active + ABSENT candidate + ABSENT backup; (2) VALID active + VALID newer candidate + ABSENT backup, keeping active; and (3) VALID newer active + ABSENT candidate + VALID older backup, keeping active. The 1177-shaped ABSENT active + VALID newer candidate + VALID older backup state is identified as requiring explicit recovery but is not promoted. Invalid/unreadable files, duplicate physical file IDs, stale/non-monotonic generations, incomplete combinations, and all unrecognized combinations fail closed.
- The planner has eight deterministic cases. The native MSVC /W4 /WX build, eight planner cases, five ReplaceFileW outcome-classifier cases, and the existing 19-case parser suite pass.
- The focused Elevated acceptance runner now invokes the planner test. The updated service-startup inventory path has not yet been exercised by a fresh Elevated service run; the user must run run-roots-policy-v2-acceptance.ps1 elevated to verify real disposable active-only inventory and cleanup. Do not rerun the full framed acceptance runner.
- No policy filename is mutated by inventory or planning. No ReplaceFileW transaction, backup creation, rollback, 1177 promotion, or crash/power-loss durability claim is implemented. P9-C remains IN PROGRESS / NOT ACCEPTED; Phase 1 remains NOT ACCEPTED and Production NO-GO.

### P9-C inventory startup acceptance — failure isolated for diagnosis (2026-11-30)

The first fresh focused Elevated run after integrating startup inventory did not pass. The planner's eight cases, ReplaceFileW classifier's five cases, parser's 19 cases, and filesystem identity test passed; disposable service creation/configuration and fixture preparation also passed. The service failed during startup with SCM event 7023 / ERROR_INVALID_DATA. The script's finally block removed the disposable service, Broker process, fixtures, image, and build outputs; cleanup verification passed. Do not mark the integrated startup inventory accepted.

A read-only --roots-policy-inventory-fixture-test diagnostic mode has now been added to the focused runner immediately after fixture preparation. It resolves the service SID, opens/pins ProgramData and the fixture config directory, inventories all three policy names using the production inventory routine, prints each state/generation and planner result, and closes all handles. This diagnostic is deliberately read-only and runs before image installation/service start. It should distinguish whether the failure is in file opening/validation/inventory/planning or later in the service startup path. The native /W4 /WX build, planner tests, PowerShell syntax check and git diff --check pass after adding the diagnostic. Next action: rerun only the focused Elevated roots-policy acceptance script and inspect the new INVENTORY line or the diagnostic's specific error. Do not rerun the full framed acceptance runner.

## P9-C candidate publication fixture — implemented; Elevated acceptance pending (2026-11-30)

- User-run Elevated acceptance passed the read-only updater preflight: the updater held the shared gate while SCM reported STOPPED/PID 0, pinned ProgramData/config handles, and inventoried a valid ACTIVE_ONLY state. The full service startup, negative File ID rejection, restored-policy restart, and cleanup also passed.
- Added a disposable-fixture-only candidate publication test. It reads the active policy through its inventoried HANDLE, increments only the 16-hex generation, creates `roots.policy.candidate` relative to the pinned config directory using `NtCreateFile` + `OBJ_DONT_REPARSE` + `FILE_CREATE`, applies a protected service-owned DACL, writes and flushes bytes, validates file type/security/length, reads back and compares exact bytes, and verifies inventory classifies it as a newer pending candidate while active remains unchanged. It then deletes the candidate through a handle-relative disposition and verifies inventory returns to ACTIVE_ONLY.
- Inventory now initializes absent file handles to `INVALID_HANDLE_VALUE` rather than NULL, avoiding invalid CloseHandle attempts in cleanup paths.
- MSVC `/W4 /WX` build, inventory planner tests, gate tests, ReplaceFileW result classifier tests, PowerShell runner syntax, and `git diff --check` pass. The candidate fixture test itself requires the next user-run Elevated acceptance.
- This is not the ReplaceFileW transaction: no active file replacement, backup, promotion, rollback, or crash/power-loss guarantee is implemented. Phase 1 remains IN PROGRESS / NOT ACCEPTED; Production remains NO-GO.

## 2026-11-30 — client identity negative-path coverage added (staging; Elevated startup execution pending)

- Rebuilt the isolated Broker with MSVC /W4 /WX. Added a compile-time-only test hook (RAYA_BROKER_TEST_TOKEN_QUERY_FAILURE) that deterministically fails the TokenSessionId query inside query_token_identity; the hook is enabled only by the disposable probe build.cmd, not by a production build configuration.
- Extended the actual local Named Pipe peer-auth integration fixture to run a fourth challenge with the token-query failure injected. It passed: TokenSessionId query failure rejects peer authentication. The same run retained PASS for valid SID/session authentication, mismatched SID rejection, OS-reported peer PID and session sourced from the authenticated pipe token. PEER_AUTH_INTEGRATION_TESTS: PASS.
- Executed --client-policy-parser-test: all eight strict parser cases passed, including legacy format, unknown version, invalid SID, missing final LF, trailing bytes, empty SID and CRLF rejection. CLIENT_POLICY_PARSER_TESTS: PASS.
- Added both focused tests to run-framed-acceptance.ps1. Added a real disposable service-start test to run-roots-policy-v2-acceptance.ps1: it saves the fixture client.policy, injects a valid-header policy with trailing data, requires SCM startup to fail closed, restores the exact original bytes, and requires a subsequent valid startup. Both PowerShell scripts parse without syntax errors.
- Re-ran local npm test (all configured smoke/security/config checks passed), npm run lint, npm run verify:modular (Core, Bridge and Stack package tests; four clean-install profiles; RAYA_MODULAR_PACKAGE_ACCEPTANCE_OK), npm audit --omit=dev (0 vulnerabilities), and git diff --check (exit 0; only expected line-ending normalization warnings).
- This connected PowerShell identity is non-elevated interactive Windows account, Session ID 7, ELEVATED=False. Therefore the newly added malformed-client.policy service-start fixture and the complete updated Elevated runner have not been executed here. The test hook and parser/peer-auth tests are locally executed; do not promote the service-start gate based on parser-only evidence.
- A second real interactive Windows logon session using the same user SID has not yet been exercised. Do not substitute runas within the same Terminal Services session or a fabricated Session ID. This remains a mandatory Phase 1 identity-isolation gate.
- No changes were made to the original checkout. No commit, push, PR update, merge, production rollout or real workspace ACL/owner migration occurred. Phase 1 remains IN PROGRESS / NOT ACCEPTED; Production remains NO-GO.

### Superseding Phase 1 gate status — 2026-11-30 22:50

The user's latest Elevated PowerShell output supersedes the earlier pending status above:

- `run-roots-policy-v2-acceptance.ps1` passed the candidate publication/inventory fixture, read-only updater preflight, valid service startup, malformed `client.policy` startup rejection (`win32Exit=13`), exact policy restoration and valid restart, root File ID mismatch fail-closed startup (`win32Exit=5`), restored-policy restart, and verified cleanup. Terminal markers: `ROOTS_POLICY_V2_ELEVATED_ACCEPTANCE_PASS` and `CLEANUP_VERIFIED service=absent brokerProcesses=0 fixture=absent renamedFixture=absent image=absent buildOutputs=absent`.
- The subsequent Elevated `run-framed-acceptance.ps1` passed strict client.policy parsing, real Named Pipe peer authentication, injected TokenSessionId query failure rejection, Broker read/write/chunk/list/search/metadata/mutation cases, 10,000-entry filename scan cap, eight-second content-search deadline, snapshot isolation across authenticated HTTP sessions, forced-termination orphan recovery, graceful shutdown, and cleanup. Terminal marker: `BROKER_V2_BINARY_FRAMED_PROTOCOL_ACCEPTANCE_PASS`; cleanup was verified.
- The real-service mutation-disconnect cases for `file_write`, `create_directory`, and `move_file` committed before the client disconnected; `commitState=unknown` is the correct caller-visible outcome. The Broker remained available afterward.
- Local reruns on the current staging tree passed `npm test`, `npm run lint`, `npm run verify:modular` (all four profiles; `RAYA_MODULAR_PACKAGE_ACCEPTANCE_OK`), `npm audit --omit=dev` (0 vulnerabilities), MSVC `/W4 /WX` native build, mutation primitive tests, roots.policy planner/parser/gate tests, client.policy parser tests, and `git diff --check`.

**Only mandatory Phase 1 identity test still awaiting execution:** the same-SID, distinct-Windows-logon-session snapshot test. I added `.native-probe/broker-v2-integrated-read/node-broker-two-windows-session-acceptance.mjs` plus `launch-s4u-session-b.ps1`. When the focused runner is invoked with `-RunSameSidSessionIsolation`, it creates a real Task Scheduler S4U batch logon for the same account (not a fabricated Session ID), queries the SID and Session ID from the second process's actual Windows token context, proves that the second session authenticates, requires its read and close attempts against session A's snapshot token to be rejected, then verifies session A can still read and close its own snapshot. The temporary task and token handoff file are cleaned up. This is a genuine non-interactive S4U logon; it is not claimed to be a second interactive desktop session.

The helper, PowerShell launcher and optional runner integration are syntax-checked; `npm run lint` and `git diff --check` pass. The connected MCP PowerShell identity is not elevated, and an attempt to register the S4U task from that non-elevated context returned Access Denied, so the real S4U acceptance has **not** run. Execute from Elevated PowerShell:

```powershell
Set-Location '%USERPROFILE%\Raya-Local-MCP-staging-20261126\phase1-implementation-20261128\.native-probe\broker-v2-integrated-read'
.\run-roots-policy-v2-acceptance.ps1 -RunSameSidSessionIsolation
```

If Windows policy blocks S4U logon, do not weaken the test or fabricate a Session ID; run the same helper in a supported Windows Server/VDI environment that can create a second actual same-SID logon. After this test passes, recheck the 14 enabled MVP modes against the bounded contracts and perform the final documentation/security review. `edit_block` remains disabled/fail-closed. Broker-internal exhaustive cancellation/reaper schedules, stable pagination, binary/cross-root/overwrite semantics, full roots.policy update/rollback/1177 recovery, power-loss durability, product installer/provisioning and Production dispatcher/release gates remain deferred to Phase 2 or later release scope. Do not commit, push, merge, alter PRs, or touch the original checkout.

## Phase 2 progress addendum — 2026-12-01

- P2-A shared HANDLE-chain lifecycle slice added in the isolated native probe: compile-time-only test failpoints cover allocation failure, partial component acquisition cleanup, and a one-shot close failure followed by retry. The tests verify no retained allocation after acquisition failure and retention/release of the ownership record across close retry.
- Local verification: MSVC `/W4 /WX` Broker and test builds passed; HANDLE-chain failure/cleanup tests and mutation primitive tests passed; Snapshot Manager acceptance passed with zero failures; source HANDLE sharing acceptance passed with zero failures; relevant Node syntax checks passed.
- The failpoint setter/API is compiled only into `mutation-ops-test.exe`; the Broker service build does not define `RAYA_HANDLE_CHAIN_TESTING`. This is one P2-A primitive slice only. Broker service-side cancellation/cleanup across all 14 enabled operations and the full P2-A gate remain open.
- P2-B also gained one deterministic parent-relocation test: the parent directory is renamed while its HANDLE remains open, a replacement is created at the old path, and the original child is still reached through the pinned parent HANDLE; distinct file IDs and fixture cleanup were verified. This is one race schedule, not full P2-B acceptance.
- A second P2-B schedule covers metadata leaf replacement: an open metadata HANDLE retains the original file identity after rename and publication of a different file at the old name; a fresh HANDLE sees the replacement's distinct identity. The mutation suite and fixture cleanup pass.
- Phase 2 remains IN PROGRESS. Phase 3 remains NOT STARTED and blocked pending explicit owner authorization after Phase 2 closeout. Production remains NO-GO.
## 2026-12-01 — P2-G roots.policy transaction/recovery Elevated acceptance

The user's latest Elevated run of .native-probe/broker-v2-integrated-read/run-roots-policy-v2-acceptance.ps1 completed with ROOTS_POLICY_V2_ELEVATED_ACCEPTANCE_PASS and verified cleanup (CLEANUP_VERIFIED service=absent brokerProcesses=0 fixture=absent renamedFixture=absent image=absent buildOutputs=absent).

The run passed the real disposable-service transaction sequence:
- Candidate publication and active-generation preservation.
- Forced updater-process termination immediately after ReplaceFileW; the next owner observed the abandoned mutex and validated the active-plus-backup state.
- Service start/stop with active plus valid backup.
- Explicit rollback to the prior active generation while retaining the newer candidate.
- Service start/stop with a newer pending candidate.
- Forced termination in the 1177-shaped intermediate state; no automatic candidate promotion.
- Separate explicit recovery promotion, followed by rollback.
- Re-application of the candidate and explicit backup discard, leaving a validated active-only state.
- Malformed client.policy and root File ID mismatch fail-closed startup checks, with valid-policy restoration and successful restart.

The initial post-crash inventory rejection exposed an overly strict ACE inheritance-flag check. The validator now accepts only the two observed safe forms for file ACE flags (0x00 and 0x03) while retaining the exact three-principal ACE set, exact FILE_ALL_ACCESS masks, protected DACL requirement, service-SID owner check, and fail-closed rejection of all other flags/ACE types/principals/masks. The user's Elevated run proves this corrected contract across the ReplaceFileW crash/recovery sequence.

P2-G's tested process-crash/recovery transaction slice is now accepted for the isolated NTFS staging fixture. This does NOT prove actual Windows error 1177 behavior, reboot recovery, power-loss durability, or production installer/update lifecycle. Power-loss/reboot durability remains explicitly unproven and must not be claimed. P2-G may be considered closed only if the owner accepts those durability limits as a non-goal for this phase; otherwise that portion remains open. Phase 2 remains IN PROGRESS; Phase 3 remains NOT STARTED; Production remains NO-GO. No commit, push, merge, PR update, release, or original-checkout modification occurred.

## 2026-12-01 — P2-A overlapped pipe cancellation/stop-event slice

Extended the isolated Broker io-cancel acceptance from timeout-only behavior to three explicit kernel-backed schedules: (1) timeout cancellation drains a pending pipe read before the OVERLAPPED/event can be released; (2) a signaled service-stop event cancels and drains a pending pipe read and returns ERROR_OPERATION_ABORTED; and (3) an I/O completion that wins before the cancellation wait is observed as successful with the exact transferred byte. The test restores the prior global stop-event pointer and closes all test handles after each schedule.

Local result: MSVC /W4 /WX Broker and companion test builds PASS; broker-v2.exe --io-cancel-test reports IO_CANCEL_ACCEPTANCE PASS failures=0; git diff --check PASS. The focused runner run-framed-acceptance.ps1 now invokes this test immediately after peer-auth tests, and its PowerShell syntax check passes. This is a shared pipe-I/O cancellation primitive slice only; it does not prove SCM stop during synchronous filesystem work, Broker-internal cancellation for every operation, or complete P2-A resource lifecycle closure. The updated full Elevated framed runner has not yet been rerun. Phase 2 remains IN PROGRESS; Phase 3 remains NOT STARTED; Production remains NO-GO.

## 2026-12-01 — P2-B intermediate reparse substitution race slice

Added a deterministic Windows/NTFS mutation primitive test for an intermediate directory-junction substitution: create and pin the original parent directory HANDLE; rename the original parent; place a directory junction at the old parent path pointing to a separate outside tree; then open/publish a child relative to the retained original parent HANDLE. The test verifies the sentinel exists only under the relocated original parent and that a fresh path-based handle-chain open through the substituted junction is rejected. Cleanup removes the junction itself and all original/outside fixture directories.

Local result: MSVC /W4 /WX Broker and mutation-test builds PASS; full MUTATION_OPS_ACCEPTANCE_PASS includes the new reparse-substitution assertion, existing parent relocation and metadata leaf replacement, HANDLE-chain allocation/partial-acquisition/close-retry failpoints, and pre-/post-commit publication fault cases. No RayaMutationOps-* fixture directories remain; git diff --check PASS. This is one deterministic race schedule, not full P2-B closure; hard-link, delete-pending, concurrent-writer and operation-specific same-HANDLE coverage still require reconciliation across the enabled operation set.

## 2026-12-01 — P2-B delete-pending leaf race slice

Added a deterministic NTFS mutation primitive test that publishes a single-link leaf, opens that exact leaf with DELETE access and compatible sharing, marks it delete-pending through FileDispositionInfo, and then attempts a fresh authorized-parent-relative regular-file open. The fresh open is required to fail; after the owning delete HANDLE closes, the leaf must be absent. The test verifies no reopened HANDLE is retained and cleans the fixture on failure.

Local result: MSVC /W4 /WX Broker and mutation-test builds PASS; full MUTATION_OPS_ACCEPTANCE_PASS includes the new delete-pending assertion plus the intermediate junction substitution, pinned-parent relocation, metadata leaf replacement, HANDLE-chain failure/close retry and publication commit-point fault tests. No RayaMutationOps-* fixture directories remain; git diff --check PASS. This is one race primitive slice, not full P2-B closure or all-14-operation coverage.

## 2026-12-01 — Framed acceptance result and cleanup allowlist correction

The user's elevated run of run-framed-acceptance.ps1 passed the substantive protocol/integration suites, including SNAPSHOT_PROTOCOL_CODEC_ACCEPTANCE, CLIENT_POLICY_PARSER_TESTS, PEER_AUTH_INTEGRATION_TESTS, IO_CANCEL_ACCEPTANCE, MUTATION_OPS_ACCEPTANCE, real-service mutation disconnect (file_write, file_write_chunk, create_directory, move_file), MCP cancellation/disconnect checks, bounded live enumeration under concurrent create/delete/rename, mutation concurrency/reparse tests, chunk-write lifecycle/32 MiB cap, search scan/deadline caps, immutable snapshot/session isolation, forced-termination startup reaping, and BROKER_V2_BINARY_FRAMED_PROTOCOL_ACCEPTANCE_PASS.

The run did NOT achieve final acceptance because cleanup.ps1 invoked Broker --cleanup and cleanup_disconnect_acceptance_artifacts rejected the test-created file `disconnect-chunk-<UUID>.txt`. Inspection confirmed the cleanup allowlist already accepted exact UUID-shaped disconnect-write, disconnect-create, disconnect-move-source and disconnect-move-destination entries, but omitted the equally intentional file_write_chunk publication artifact. This is a test cleanup allowlist omission, not evidence of an unexpected production filesystem entry.

Corrected broker-v2.c cleanup allowlist to additionally accept only the exact `disconnect-chunk-<UUID>.txt` shape via the existing strict cleanup_guid_name validator; reparse/type checks and fail-closed behavior remain unchanged. MSVC /W4 /WX build and git diff --check pass. Because the elevated fixture currently remains after the failed cleanup, the user must first run `.cleanup.ps1` from this staging directory in an elevated PowerShell session (the rebuilt Broker executable now contains the corrected allowlist), then rerun `.
un-framed-acceptance.ps1`. Only a successful rerun ending in CLEANUP_VERIFIED can be recorded as full framed acceptance. Do not claim final acceptance yet.
## 2026-12-01 — Final Elevated framed acceptance PASS

The user's subsequent Elevated run of `.native-probe/broker-v2-integrated-read/run-framed-acceptance.ps1` completed successfully. The supplied final output includes `BROKER_V2_BINARY_FRAMED_PROTOCOL_ACCEPTANCE_PASS` followed by `[SC] DeleteService SUCCESS`, `CLEANUP_COMPLETE`, and `CLEANUP_VERIFIED service=absent brokerProcesses=0 fixture=absent renamedFixture=absent image=absent buildOutputs=absent`. This closes the previously failed final acceptance gate for this exact staging tree and run.

The supplied output also confirms the Broker `file_write_chunk` ordering/session-cleanup/expiry/abort/32 MiB-cap acceptance; filename-search filters, hidden handling, regex and pagination; the 10,000-entry scan cap (`scanned=10000`, `truncated=true`); the content-search eight-second deadline under snapshot-read load (`scanned=88`, `elapsedMs=8090`, `truncated=true`); immutable snapshot preservation across source mutation; snapshot binding to MCP session and exact path; cross-chunk snapshot continuity and EOF closure; bounded chunk/EOF/offset semantics; HTTP session snapshot isolation and DELETE cleanup; forced-termination orphan snapshot recovery at Broker startup; and graceful shutdown cleanup.

The cleanup allowlist was corrected in the staging Broker to accept only the exact `disconnect-chunk-<UUID>.txt`, `disconnect-read-<UUID>.bin`, and fixed `disconnect-snapshot` test artifacts, in addition to the previously accepted exact mutation-disconnect artifacts. Snapshot directory acceptance still requires a real directory, rejects reparse points, and uses the existing bounded recursive cleanup. The Node snapshot-abort acceptance now attaches fulfillment/rejection handlers immediately so the intentionally aborted request is observed without an unhandled-rejection race. The preceding MSVC `/W4 /WX` build, Node syntax check and `git diff --check` passed.

This records the full framed acceptance runner PASS and verified cleanup only. It does not by itself close all Phase 2 workstreams: P2-A through P2-G still require their remaining operation-specific evidence or explicit owner-approved non-goals and reconciled documentation. Phase 2 remains IN PROGRESS; Phase 3 remains NOT STARTED pending explicit owner authorization; Production remains NO-GO. No commit, push, merge, PR update, release, or original-checkout modification occurred.
## 2026-12-01 — P2-A live Broker SCM-stop lifecycle schedules

Added a real-service SCM-stop acceptance slice to .native-probe/broker-v2-integrated-read/run-framed-acceptance.ps1 with four deterministic in-flight schedules:

1. file_write: pause after publication while the request still owns its parent HANDLE chain and mutation-root registry reference; issue a real SCM STOP; verify the request does not receive a successful response, the committed file remains, no .raya-<32 hex>.tmp staging file remains, and the Broker exits cleanly.
2. create_directory: pause after the directory tree is committed while the mutation-root reference remains held; issue SCM STOP and verify the committed directory remains and service shutdown succeeds.
3. move_file: pause after rename publication while source/destination parent HANDLE chains and the mutation-root reference remain owned by the request; issue SCM STOP and verify source absence, destination content, and clean service shutdown.
4. read_file_chunk snapshot path: stop while a snapshot token is active and its chunk response is held; verify the client settles, Broker shutdown removes the active private snapshot directory, and restart creates exactly one fresh directory.

The response holds are acceptance-build-only and require their named event watcher. They wait on the actual Broker g_stop_event rather than sleeping unconditionally. Mutation and snapshot response paths now suppress response delivery once STOP is observed, then follow their normal request cleanup; CREATE snapshot failure closes the undisclosed token, and service shutdown closes remaining snapshot-manager entries. The PowerShell runner verifies the watcher completion event, client settlement, SCM Stopped, service PID zero, zero Win32/service-specific exit codes, no remaining read-snapshots-* directory, and a clean restart with one new private directory after each schedule.

Local evidence on this staging host: MSVC /W4 /WX Broker/test builds PASS; IO_CANCEL_ACCEPTANCE PASS failures=0; MUTATION_OPS_ACCEPTANCE_PASS; SNAPSHOT_MANAGER_ACCEPTANCE_PASS failures=0; Node syntax check PASS; PowerShell parser check PASS; both mutation/snapshot event-watcher self-tests PASS; and git diff --check PASS.

**Elevated live-service execution ACCEPTED for these four representative schedules.** The user's 2026-12-01 Elevated run reported:
- BROKER_SERVICE_STOP_FILE_WRITE_ACCEPTANCE_PASS — request settled in 71 ms.
- BROKER_SERVICE_STOP_CREATE_DIRECTORY_ACCEPTANCE_PASS — request settled in 79 ms.
- BROKER_SERVICE_STOP_MOVE_FILE_ACCEPTANCE_PASS — request settled in 83 ms.
- BROKER_SERVICE_STOP_SNAPSHOT_ACCEPTANCE_PASS — request settled in 115 ms.
- The runner additionally verified each request's cancellation/settlement, private snapshot-directory cleanup, clean service restart, and final process/service exit conditions.
- Overall markers: BROKER_V2_BINARY_FRAMED_PROTOCOL_ACCEPTANCE_PASS, CLEANUP_COMPLETE, and CLEANUP_VERIFIED service=absent brokerProcesses=0 fixture=absent renamedFixture=absent image=absent buildOutputs=absent.

This closes the Elevated execution gate for the four implemented SCM-stop schedules only. **P2-A remains OPEN** because this is representative operation coverage, not exhaustive cancellation/reaper/resource-lifecycle evidence across all 14 enabled operations; it also does not prove interruption of a synchronous filesystem syscall already executing in the kernel. Phase 2 remains IN PROGRESS; Phase 3 remains NOT STARTED pending explicit owner authorization; Production remains NO-GO. No commit, push, merge, PR update, release, or original-checkout modification occurred.
## 2026-12-01 - P2-A request-context SCM-stop coverage

Extended the live Broker SCM-stop acceptance beyond the four previously Elevated-accepted schedules. The isolated acceptance Broker now has compile-time-only request-context stop barriers around the cleanup boundary for the shared native request-context families. The barriers are activated only for the exact disconnect-context-* test path prefix and require the dedicated event watcher; ordinary requests without that watcher follow the normal path.

Five additional real-service stop modes are now included in the full Elevated runner:

1. read_tail — READ_FILE_TAIL holds a live RAYA_REQUEST_CONTEXT (file HANDLE, pinned parent chain and registry active-context reference) after native read and before context close.
2. get_file_info — metadata request holds the same request-context ownership through its close boundary.
3. list_directory — directory enumeration holds the pinned directory context through its close boundary; each enumeration page has already been freed before the barrier.
4. read_multiple_files — batch read pauses inside the shared READ_FILE request-context path, then must stop iteration and free its batch paths, response buffer and file-data buffer without sending a response after STOP.
5. create_snapshot — snapshot creation pauses after capture while the source request context is still active; after SCM STOP the context closes, the undisclosed snapshot token is closed, and no successful response is delivered.

The Broker now suppresses generic response delivery after STOP for these request paths and prevents the batch response from being sent once STOP is observed. The request-context completion event is signaled only after the context-close attempt, so the watcher does not mistake barrier entry for resource cleanup. The runner requires the watcher completion event, client settlement, SCM Stopped, zero service PID/exit codes, no private snapshot directory left behind, and a clean restart.

Local evidence: MSVC /W4 /WX Broker/test build PASS; Node syntax PASS; PowerShell parser PASS; request-context event-watcher self-test PASS; IO_CANCEL_ACCEPTANCE PASS failures=0; MUTATION_OPS_ACCEPTANCE_PASS; SNAPSHOT_MANAGER_ACCEPTANCE_PASS failures=0; git diff --check PASS.

**Elevated live-service execution for these five new modes is pending.** The previous four SCM-stop schedules remain accepted from the user's 2026-12-01 Elevated run; this new slice must be accepted by rerunning the full run-framed-acceptance.ps1 Elevated and observing the five additional BROKER_SERVICE_STOP_*_ACCEPTANCE_PASS markers together with the overall framed acceptance and CLEANUP_VERIFIED markers. P2-A remains OPEN until the full 14-mode operation/resource map and remaining cancellation/reaper/fault boundaries are reconciled. This does not claim that a synchronous filesystem syscall already executing in the kernel can be interrupted. Phase 2 remains IN PROGRESS; Phase 3 remains NOT STARTED; Production remains NO-GO. No commit, push, merge, PR update, release, or original-checkout modification occurred.
### 2026-12-01 cleanup-classifier follow-up

The elevated framed acceptance run passed all five new request-context SCM-stop schedules and the overall BROKER_V2_BINARY_FRAMED_PROTOCOL_ACCEPTANCE_PASS gate, but final cleanup correctly failed closed on the first newly introduced disconnect-context-create_snapshot-<UUID> directory. Inspection confirmed that the five request-context fixture trees each contain only their expected payload.txt; the cleanup classifier had not yet admitted this new, operation-specific directory naming scheme.

Staging fix: cleanup now recognizes only the five exact operation prefixes (read_tail, get_file_info, list_directory, read_multiple_files, create_snapshot) followed by a syntactically valid UUID. These are treated as known test trees and removed through the existing bounded, no-reparse recursive cleanup. Unknown disconnect-* names and reparse points remain fail-closed. MSVC /W4 /WX, Node syntax, PowerShell parser, and git diff --check passed after the change.

Elevated end-to-end rerun is still required. Do not mark cleanup or the five schedules fully accepted until the rerun emits all five request-context PASS markers, BROKER_V2_BINARY_FRAMED_PROTOCOL_ACCEPTANCE_PASS, and CLEANUP_VERIFIED service=absent brokerProcesses=0 fixture=absent renamedFixture=absent image=absent buildOutputs=absent.
### 2026-12-01 elevated request-context stop acceptance

**Supersedes the earlier pending-rerun status and the cleanup-failure follow-up above.** The user reran the full run-framed-acceptance.ps1 in Elevated PowerShell after the staging cleanup-classifier fix. All five request-context SCM-stop schedules passed:
- BROKER_SERVICE_STOP_READ_TAIL_ACCEPTANCE_PASS
- BROKER_SERVICE_STOP_GET_FILE_INFO_ACCEPTANCE_PASS
- BROKER_SERVICE_STOP_LIST_DIRECTORY_ACCEPTANCE_PASS
- BROKER_SERVICE_STOP_READ_MULTIPLE_FILES_ACCEPTANCE_PASS
- BROKER_SERVICE_STOP_CREATE_SNAPSHOT_ACCEPTANCE_PASS

The four previously accepted schedules also passed (file_write, create_directory, move_file, snapshot), along with the framed protocol acceptance marker BROKER_V2_BINARY_FRAMED_PROTOCOL_ACCEPTANCE_PASS. Final cleanup completed and verified: CLEANUP_VERIFIED service=absent brokerProcesses=0 fixture=absent renamedFixture=absent image=absent buildOutputs=absent. Thus the five added request-context schedules and end-to-end cleanup are now Elevated-accepted.

P2-A remains OPEN: this evidence does not yet reconcile the complete 14-mode operation/resource map or all remaining cancellation, reaper, and fault boundaries, and does not claim that synchronous kernel filesystem calls can be interrupted. Phase 2 remains IN PROGRESS; Phase 3 remains NOT STARTED; Production remains NO-GO. No commit, push, merge, PR update, release, or original-checkout modification occurred.

## 2026-12-01 — P2-A 14-mode resource ownership reconciliation (working map)

Created `docs/P2-A-14-MODE-RESOURCE-LIFECYCLE-MATRIX-2026-12-01.md` to reconcile all 14 enabled public modes (the 15-row Phase 1 operation matrix excluding disabled/fail-closed `edit_block`). It distinguishes public modes from shared Broker wire operations and records resource owners, existing acceptance, and per-mode gaps. The map explicitly avoids treating shared sub-operation coverage as end-to-end coverage for workspace_list, file_write_chunk, or search orchestration.

Source inspection identified two concrete P2-A ownership blockers requiring implementation, not just more one-shot tests:
1. `raya_request_context_close` preserves an active context and registry reference after both close attempts fail, but current Broker callers keep the context in a stack local. On persistent close failure the helper can return and lose the only reachable owner while the registry reference/HANDLE ownership remains retained.
2. Mutation handlers and recursive directory creation keep HANDLE chains/current/child handles in stack locals and make two immediate close attempts. The HANDLE-chain primitive intentionally preserves ownership records on failure, but there is no durable owner after the handler/function returns if both attempts fail. Mutation-root view release also does not propagate CloseHandle failure before decrementing the registry reference.

Existing failpoints are one-shot and prove successful retry; they do not prove persistent-failure retention at these Broker call boundaries. The matrix therefore marks these as blockers and sets the next implementation order: durable deferred cleanup ownership, persistent close-failure tests, then missing orchestration schedules for workspace_list, file_write_chunk, and filename/content search. Snapshot Manager''s retained-owner behavior is a useful existing pattern and must not be weakened.

This is a source-trace finding and documented worklist, not a claim that a persistent CloseHandle failure was observed in the Elevated run. P2-A remains OPEN; Phase 2 IN PROGRESS; Phase 3 NOT STARTED; Production NO-GO. No commit/push/merge/PR update/release or original-checkout modification occurred.

## 2026-12-01 — deferred-cleanup ownership and expanded P2-A service-stop coverage

Implemented in the isolated staging tree:
- Broker request contexts are heap-owned. Failed close transfers the exact context and active registry reference to the Root Registry deferred-context list; partial begin-failure ownership follows the same path. Registry close drains and retains failed contexts for a later retry.
- Added a bounded 4,096-slot process-owned deferred-HANDLE queue for standalone handles and HANDLE chains. Broker mutation handlers, recursive directory creation, root-registry temporary views and mutation-root release use deferred-close wrappers. The service loop opportunistically drains deferred handles and request contexts after each request; Root Registry and service shutdown also drain both queues.
- Added deterministic persistent-close-failure tests for request contexts, HANDLE chains and standalone HANDLEs. Tests force repeated close failure, verify ownership transfer, force a failed drain pass and then verify successful retry.
- Added real-service SCM-stop schedules for file_write_chunk, workspace_list, filename search and content search. The request-context stop barrier now matches the exact operation family. These new schedules are locally built and syntax-checked; Elevated execution is still pending.
- Local PASS: MSVC /W4 /WX, MUTATION_OPS_ACCEPTANCE_PASS, REQUEST_CONTEXT_DEFERRED_CLEANUP_ACCEPTANCE_PASS, IO_CANCEL_ACCEPTANCE PASS failures=0, SNAPSHOT_MANAGER_ACCEPTANCE_PASS failures=0, Node/PowerShell syntax and git diff --check.

P2-A remains OPEN pending the updated Elevated framed run and final 14-mode reconciliation. Phase 2 remains IN PROGRESS; Phase 3 remains NOT STARTED; Production remains NO-GO. No commit, push, merge, PR update, release or original-checkout modification occurred.

## Phase 2 closeout checkpoint — 2026-12-01

- P2-A: deferred request-context and HANDLE ownership/reaper implementation is in staging; persistent-close tests pass locally. The updated full framed Elevated run is still required for the new service-stop schedules and cleanup verification.
- P2-B: shared HANDLE primitive/race evidence is reconciled in the 14-mode matrix. Parent relocation, junction substitution, leaf replacement, delete-pending, hard-link rejection and concurrent publisher integrity tests pass locally.
- P2-C: closed for the bounded mutation outcome contract (`not_started` before native dispatch, `unknown` after dispatch unless a definitive commit/partial result is returned); no durable operation ID or blind retry.
- P2-D: closed as bounded live enumeration v1; no stable continuation cursor or point-in-time directory snapshot.
- P2-E: closed for strict UTF-8 text and single-root sequential batch; invalid UTF-8 is rejected; binary file_read/write and cross-root batch are not promised.
- P2-F: closed for enforced restrictions: edit_block disabled/fail-closed, existing-file overwrite unsupported, NTFS only.
- P2-G: process-crash transaction/recovery semantics have prior Elevated acceptance; actual Win32 1177 and reboot/power-loss durability were not demonstrated. Those remain explicitly unproven non-goals and require owner sign-off before Phase 2 can be declared closed.

Phase 2 is not yet declared complete. Remaining gates: updated Elevated full framed acceptance, updated Elevated roots.policy v2 acceptance, and owner confirmation that reboot/power-loss durability plus the frozen UTF-8/single-root/NTFS/no-overwrite restrictions are acceptable Phase 2 non-goals. Phase 3 is NOT STARTED and must not begin without the user''s explicit instruction. Production remains NO-GO.

## Final Phase 2 closeout — 2026-12-01

**PHASE 2 ACCEPTED / CLOSED** for the isolated opt-in Windows NTFS MVP only.

Owner-supplied Elevated acceptance:
- `run-framed-acceptance.ps1`: `BROKER_V2_BINARY_FRAMED_PROTOCOL_ACCEPTANCE_PASS`; all 13 real-service SCM-stop operation schedules passed; request-context deferred cleanup, cancellation, mutation disconnect, upload lifecycle/cap, bounded enumeration/search, snapshot/session cleanup and forced-termination orphan cleanup passed; final `CLEANUP_VERIFIED service=absent brokerProcesses=0 fixture=absent renamedFixture=absent image=absent buildOutputs=absent`.
- `run-roots-policy-v2-acceptance.ps1`: `ROOTS_POLICY_V2_ELEVATED_ACCEPTANCE_PASS`; inventory, protected gate, ReplaceFileW classification, strict policy parser, root identity, pending candidate, process-crash recovery, explicit rollback/promotion, backup discard and fail-closed startup tests passed; final cleanup verified.
- Win32 1177 was represented by a simulated 1177-shaped inventory, not returned by Windows. Reboot and sudden power-loss durability were not tested.

P2-A through P2-G are closed only within their documented bounded contracts. The frozen limits remain: NTFS only; strict UTF-8 text; sequential single-root batch; bounded live listing without snapshot/cursor guarantees; create-if-absent writes and no overwrite; no-replace move; edit_block disabled; no durable operation ID/status reconciliation; post-dispatch lost response may be `unknown`, with no blind retry.

**Owner decision:** on 2026-12-01 the owner explicitly accepted reboot and sudden-power-loss durability as unproven non-goals for this Phase 2 scope. No claim of roots.policy durability across reboot or sudden power loss is permitted until separately tested.

This is not Production acceptance or release authorization. Production remains **NO-GO**. Work remains in the isolated staging branch; the original checkout remains untouched. No commit, push, merge, PR update, release or deployment was performed.

**Phase 3 was explicitly authorized by the owner on 2026-12-01 and is now ACCEPTED / CLOSED within its documented scope. Phase 4 must not start without a separate explicit owner instruction.**
## Phase 3 current execution snapshot — 2026-12-01

The process/session implementation now has UTF-8-safe incremental output, clamped output offsets, bounded stream retention, redacted session metadata, atomic concurrent-start reservations, cancellation-aware initial wait, identity-bound kill_process, and managed-session cleanup on STDIO and authenticated HTTP shutdown.

Dedicated Windows acceptance passed: PROCESS_LIFECYCLE_ACCEPTANCE_PASS checks=21 (repeated twice after the shutdown-barrier fix); PROCESS_SERVER_SHUTDOWN_ACCEPTANCE_PASS checks=2; PROCESS_HTTP_SHUTDOWN_ACCEPTANCE_PASS checks=2. The shutdown barrier rejects new process launches and drains in-flight start_process operations before terminating active sessions. npm run check, npm run test:packages (20 tests), node smoke-test.mjs (42 core checks), npm run verify:modular (four profiles), and git diff --check passed. The focused command is npm run test:process-lifecycle.

Phase 3 closeout: ACCEPTED / CLOSED within the documented privileged process-management scope. The implementation uses taskkill /T for managed process trees and does not provide a Job Object or security sandbox; deliberately detached/escaped descendants and OS-level access-denied/helper-timeout injection are not covered guarantees. Phase 4 has NOT STARTED and remains blocked pending separate owner authorization. Production remains NO-GO.