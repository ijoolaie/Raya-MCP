# Raya MCP Stack — Consolidated Project Handoff

Date: 2026-12-01
Repository: ijoolaie/Raya-MCP
Scope: isolated Windows staging implementation and acceptance; not a Production release declaration.

## 1. Executive status

- Phases 1–6 are ACCEPTED / CLOSED only within the bounded contracts and isolated staging evidence documented below.
- Phase 7 (setup, UX and compatibility) is NOT STARTED and remains explicitly prohibited by the owner.
- Phase 8 (release and maintenance) is out of scope.
- Production remains NO-GO. No installer, signing, production service deployment, real workspace ACL/owner migration, mandatory Broker dispatcher migration, or production data operation is accepted by this handoff.
- The current implementation branch is phase1/filesystem-confinement-completion-20261128. Its 62 commits ahead of main were already present on the matching GitHub branch before this publication task; they were not 62 unpushed local commits.
- The current branch has no pull request of its own. Existing Broker research PRs #19 and #20 and other research/documentation PRs remain separate Drafts; they are not implicitly included, merged, or retargeted by this handoff.

## 2. Product architecture

The parent product is Raya MCP Stack, composed of three independently installable/versionable modules:

1. Raya MCP Core — protocol and shared contracts; must not depend on Local MCP or Bridge.
2. Raya Local MCP — local workspace, filesystem, process and management capabilities; depends on Core.
3. Raya Bridge — external MCP/provider and integration boundary; depends on Core, not Local MCP.

The modular verification suite exercises core-only, local-mcp-only, bridge-only and full-stack installation/consumer profiles. A successful modular test does not imply Production deployment readiness.

## 3. Phase acceptance summary

| Phase | Decision | Accepted boundary |
|---|---|---|
| 1 — Filesystem confinement | ACCEPTED / CLOSED | Opt-in Windows NTFS staging MVP, pinned-handle primitives and bounded filesystem contracts. This is not Production authorization or universal race-freedom. |
| 2 — Safe filesystem hardening | ACCEPTED / CLOSED | P2-A through P2-G within isolated NTFS contracts: resource lifecycle, adversarial races, commit/unknown semantics, bounded enumeration, strict UTF-8/single-root batch, edit_block unavailable, and roots.policy transaction/recovery helpers. |
| 3 — Process lifecycle | ACCEPTED / CLOSED | Managed privileged process/session lifecycle, cancellation-aware startup, bounded output, identity checks, shutdown barriers and cleanup. Not a sandbox or hard descendant-containment boundary. |
| 4 — Developer/workspace | ACCEPTED / CLOSED | Bounded workspace listing and project identification, safe package metadata, fixed read-only Git and predefined npm/pytest/Docker checks. |
| 5 — MCP management/observability | ACCEPTED / CLOSED | Stable structured errors, session-owner scoping, safe diagnostics/audit metadata, settings visibility and serialized allowlisted writes. |
| 6 — Integrated security/reliability | ACCEPTED / CLOSED | Cross-tool security, HTTP admission, concurrency/resource/recovery checks, native HANDLE/reparse/race tests, dependency review and modular regression. |

### Phase 1 boundary

The accepted Phase 1 MVP is limited to the documented Windows NTFS/local staging contract. Fourteen of the fifteen registered filesystem operation families are enabled within their individual limits; edit_block remains disabled/fail-closed. Important constraints include bounded first-page listing/search, UTF-8 content, create-only/no-overwrite write semantics, same-root no-replace move, single-root batch reads, and an indeterminate commitState=unknown result for a mutation already dispatched when the client disconnects. No unsafe path-based fallback is accepted. The separate 15-row Production-oriented operation matrix intentionally remains Partial/Blocked wherever stronger Production semantics are not proven; Phase 1 MVP acceptance does not promote those rows to Production Accepted.

### Phase 2 boundary

P2-A through P2-G are accepted in the isolated staging scope. The accepted evidence covers native HANDLE ownership and cleanup, race/failure cases, mutation commit-point reporting, bounded enumeration, strict UTF-8, single-root batch behavior, fail-closed edit_block, and the test-only roots.policy transaction model. Reboot and power-loss durability remain unproven.

### Phase 3 boundary

The process manager has bounded sessions/output, UTF-8-safe output decoding, pending-start reservations, cancellation-aware startup, timeout/termination handling, managed-PID protection, idempotent termination, and STDIO/HTTP shutdown cleanup with a launch barrier. The Local MCP process runs with the server user's permissions. Windows tree termination uses taskkill /T, not Job Objects; detached/escaped descendants are not guaranteed to be reaped.

### Phase 4 boundary

workspace_list is capped at 500 entries with explicit truncation; workspace_info uses bounded marker-based discovery and 64 KiB package metadata inspection. run_check exposes fixed presets only; it is not arbitrary command execution or a managed cancellable process session. npm presets run repository-defined scripts and may have side effects.

### Phase 5 boundary

The 49-tool surface has structured error codes/safe messages, owner-scoped process and search IDs, close cleanup, safe audit metadata, recent-call/diagnostic scoping, config visibility and serialized allowlisted settings writes. HTTP session ownership is not role/tenant authorization.

### Phase 6 boundary

HTTP admission validates POST bodies before allocating new sessions and creates a session only for a complete initialize request. The dedicated boundary suite passed 13 checks. Integrated regression evidence includes Phase 5, process lifecycle, workspace, package, URL-security, consumer and modular suites; native HANDLE ownership, ACL, path/namespace, allocation-failure, concurrency, rename, reparse/symlink, disconnect and shutdown tests are detailed in the Phase 6 plan and handoff.

At the time of Phase 6 closeout review, the owner-provided GitHub Security > Dependabot is:open view showed “No open alerts”; the closed view showed seven closed alerts. A new advisory was published later on 2026-12-01. The subsequent feature-branch push reported one vulnerability on the default branch (GitHub push output categorized it as one High and linked Dependabot alert #9). An isolated audit of main SHA c967dcb104acbc33b8a4af8087747e8f1c2a8648 confirmed that its cross-spawn 7.0.6 dependency is affected by GHSA-ghv9-86vm-4v8m / CVE-2026-137199; npm audit classifies it Critical. The affected range is >=7.0.0 and <7.1.0; the advisory lists 7.1.0 as patched. The current feature branch lockfile uses cross-spawn 7.1.2 and its npm audit reports zero vulnerabilities. The exact alert #9 state/severity mapping was not independently retrieved; do not claim alert #1 or #9 is resolved. The main branch remains vulnerable until a separate minimal security PR is reviewed and merged. No main update, PR creation or merge has been performed in this task.

## 4. Broker and Windows service lifecycle status

The Broker work remains an opt-in, local Windows NTFS design and staging implementation.

- Native HANDLE-relative path resolution, root identity pinning, reparse-point rejection, bounded reads/enumeration and mutation primitives have focused native acceptance evidence.
- P9-A lifecycle and P9-B roots.policy v2 startup/identity checks have passed the documented disposable Elevated acceptance, including fail-closed malformed policy, client.policy rejection/restoration, TokenSessionId query-failure rejection and identity mismatch behavior. The real same-SID/distinct-Windows-logon-session test confirmed both sessions authenticate while snapshot tokens remain session-isolated.
- The owner-run same-SID/two-Windows-logon-session test and the later native rename/reparse-parity tests are recorded in the chronological handoff evidence.
- Phase 2 P2-G's isolated roots.policy transaction tests are distinct from a Production trusted provisioner.
- The Phase 1-required P9-C slice is accepted in disposable staging: read-only HANDLE-based active/candidate/backup inventory and planning, the shared startup/update exclusion gate, initial no-replace policy publication, candidate-only fixture publication/inventory/deletion, and positive/negative service-start validation. The full P9-C trusted product provisioner and live ReplaceFileW update transaction with mandatory backup/rollback, 1177 recovery/promotion and interruption durability are not implemented; P9-C overall remains IN PROGRESS / NOT ACCEPTED. Those items do not block the bounded Phase 1 MVP because roots.policy is provisioned once and immutable while installed. No Production trusted provisioner/installer is delivered.

## 5. Validation evidence index

The detailed command outputs and assertion counts are in the phase plans/handoffs. The recorded passing evidence includes:

- npm run check.
- npm run test:phase5: TOOL_ERRORS_ACCEPTANCE_PASS checks=19 and PHASE5_HTTP_ACCEPTANCE_PASS checks=18.
- npm run test:phase6: PHASE6_HTTP_BOUNDARY_ACCEPTANCE_PASS checks=13.
- npm run test:process-lifecycle: process lifecycle 21, STDIO shutdown 2, HTTP shutdown 2.
- npm run test:workspace: WORKSPACE_ACCEPTANCE_PASS checks=32.
- npm run test:packages: Core 6/6, Bridge 11/11, Stack 3/3.
- npm run verify:modular: core-only, local-mcp-only, bridge-only and full-stack profiles.
- node smoke-test.mjs: 49 tools and 50 STDIO checks in the latest Phase 6 evidence.
- node url-security-test.mjs: 36 checks.
- Local MCP and Bridge STDIO/HTTP consumer smoke tests.
- Native tests for HANDLE lifetime/identity, ACLs, namespace and path policy, allocation failures, concurrent rename/publication, cleanup, HTTP disconnect/shutdown and reparse parity.
- Owner-run elevated native relative-rename acceptance: 15 checks; owner-run reparse parity acceptance passed for junction, directory/file symlink and Unicode symlink cases.
- npm audit --json: zero reported vulnerabilities; npm ls --all --depth=3 exited successfully with one explicitly optional SDK dependency unmet.

The aggregate npm test was intentionally not used as the final verification because the existing format/config smoke mutates raya-config.json. Focused suites were used instead. Do not describe skipped aggregate tests as passing.

## 6. Accepted residual limitations and NO-GO items

- Broker support is Windows NTFS-specific; other providers are not accepted.
- Directory enumeration is bounded and non-snapshot-consistent; there is no stable continuation token.
- edit_block remains unavailable in Broker mode because identity-conditional atomic replacement is not established.
- Raw HTTP socket loss is not guaranteed to interrupt a handler or synchronous kernel call. MCP cancellation and transport close are separately tested; they are not equivalent to arbitrary socket disconnect.
- Process execution is privileged/non-sandboxed; taskkill /T is not Job Object containment.
- HTTP session ownership is not a role/tenant authorization model.
- Diagnostics/metrics are in-memory and do not survive restart.
- Reboot/power-loss durability is unproven.
- A current npm audit result is a point-in-time lockfile/registry snapshot, not a guarantee about future advisories.
- Elevated Broker service acceptance was not rerun as part of the Phase 6 closeout session; the accepted historical owner-run results are cited as such.
- Production service provisioning, real workspace ACL migration, mandatory dispatcher integration, signing, installer, release and deployment remain unaccepted.

## 7. GitHub repository baseline before this publication

Read-only inspection on 2026-12-01 established:

- Repository: ijoolaie/Raya-MCP; default branch: main.
- main SHA: c967dcb104acbc33b8a4af8087747e8f1c2a8648 (2026-11-27).
- Feature branch: phase1/filesystem-confinement-completion-20261128.
- Feature branch SHA: bd2705505002b3824dbad77fde41783bcf30208d.
- Compare main...feature branch: 62 commits ahead, 0 behind.
- git ls-remote confirmed the remote feature branch already pointed to bd2705505002b3824dbad77fde41783bcf30208d. The 62 commits were already on GitHub.
- Before publication, the worktree contained 34 modified tracked files and 32 untracked files. These represented implementation/test changes and phase documentation, not 66 additional commits.
- The feature branch had no associated PR in the recent PR listing. PRs #19 and #20 are separate Draft research branches; other open Draft PRs are likewise not this feature branch.
- No main ref update, PR merge, release, deployment or Production mutation is authorized by this handoff.

## 8. Publication policy for this handoff

The owner explicitly authorized documenting the state, committing the reviewed staging changes and updating GitHub in this task. Publication is limited to the existing feature branch. Do not force-push, rewrite history, merge to main, create a release, deploy, or mutate Production. Preserve the existing branch history and report the exact commit(s) and remote ref after push.
## 9. Publication-review validation rerun — 2026-12-01

The following checks were freshly rerun against the reviewed staging worktree before publication:

- PowerShell parser: both changed Broker acceptance scripts parse without errors.
- Node syntax: all 24 changed/new JavaScript module files parse.
- npm run check: PASS.
- npm run test:phase5: TOOL_ERRORS_ACCEPTANCE_PASS checks=19; PHASE5_HTTP_ACCEPTANCE_PASS checks=18.
- npm run test:phase6: PHASE6_HTTP_BOUNDARY_ACCEPTANCE_PASS checks=13.
- npm run test:process-lifecycle: PROCESS_LIFECYCLE_ACCEPTANCE_PASS checks=21; STDIO shutdown checks=2; HTTP shutdown checks=2.
- npm run test:workspace: WORKSPACE_ACCEPTANCE_PASS checks=32.
- npm run test:packages: Core 6/6, Bridge 11/11, Stack 3/3.
- node smoke-test.mjs: 49 tools, 50 checks, all passed.
- node url-security-test.mjs: 36 checks, all passed.
- Broker UTF-8 contract acceptance passed.
- Broker upload lifecycle acceptance passed, including completion/zeroization, global concurrency limits, TTL reaping, session close, and abort of in-flight publication.
- Fake-pipe Broker client cancellation acceptance passed: 7 checks. Fake-pipe mutation cancellation passed: 9 checks; it explicitly does not prove Broker service-internal cleanup.
- Local MCP HTTP disconnect acceptance passed: 52 checks, covering response disconnect, session DELETE and server shutdown cleanup.
- The standalone HTTP Broker snapshot acceptance was attempted outside its required disposable Elevated Broker service fixture and returned BROKER_UNAVAILABLE. The expected ProgramData fixture root was verified absent afterward; no fixture was created. This attempt is not counted as a pass. The owner-run full Elevated framed acceptance is retained as historical evidence; it was not rerun during this publication review.
- HTTP smoke: unauthenticated request rejected; authenticated initialize returned 200.
- Local MCP STDIO consumer: 49 tools; Local MCP HTTP consumer: 401 unauthenticated / 200 authenticated.
- Bridge STDIO consumer and Bridge Streamable HTTP integration passed.
- npm run verify:modular: core-only, local-mcp-only, bridge-only and full-stack profiles; marker RAYA_MODULAR_PACKAGE_ACCEPTANCE_OK.
- npm audit --json: zero info/low/moderate/high/critical vulnerabilities (213 production, 10 optional, 222 total).
- npm ls --all --depth=3: exit 0; @cfworker/json-schema is the one explicitly optional unmet SDK dependency.
- git diff --check passed after the documentation and safety-script changes.

The aggregate npm test was not run because its existing format/config smoke writes raya-config.json. Elevated Broker service acceptance was not rerun in this review; the latest owner-run native rename (15 checks) and reparse-parity acceptance remain owner-supplied historical evidence, not newly executed tests in this review.
## 10. Post-closeout dependency security finding — 2026-12-01

After the two feature-branch commits were pushed, GitHub's push response reported one vulnerability on the repository default branch and linked Dependabot alert #9. The alert details were not available through the connected GitHub read operations. The main branch manifest/lockfile were audited in an isolated temporary directory at main SHA c967dcb104acbc33b8a4af8087747e8f1c2a8648: cross-spawn 7.0.6 is affected by GHSA-ghv9-86vm-4v8m / CVE-2026-137199 (Windows command injection when spawning batch files); npm audit classified one Critical vulnerability. The advisory identifies >=7.0.0 <7.1.0 as affected and 7.1.0 as patched. The feature branch uses 7.1.2 and its audit is clean.

The earlier zero-open-alert screenshot remains a valid historical observation from before this new advisory appeared; it is no longer a safe statement of current repository-wide status. The exact alert #9 status and GitHub severity mapping remain unverified. No direct main update, security branch, PR or merge was made. Recommended next step: a minimal, separate security branch/PR containing only the lockfile fix, then review and merge through the repository's normal protections. The large Phase 1–6 feature branch should not be used as the security PR because it contains unrelated work.
## 11. GitHub publication record — 2026-12-01

The existing feature branch was updated only by normal fast-forward pushes (no force):

- 42748ee229420e1bb401dcb8306a2d7cd0a5b59e — feat: complete local MCP and Broker staging workflows.
- d6fc796d78aee8c54d149a47b8f30ef23986d7a0 — docs: consolidate Phase 1-6 acceptance and project handoff.
- 38f99a383b0f2c672eb9b51a66197f787f101a73 — docs: record default-branch dependency advisory.

The branch tracks origin/phase1/filesystem-confinement-completion-20261128. GitHub confirmed each fast-forward. After these three commits, GitHub compare reported 65 commits ahead of main and 0 behind. This final ledger correction is another documentation-only commit to the same feature branch. No force push, main update, PR creation/merge, release or deployment occurred.