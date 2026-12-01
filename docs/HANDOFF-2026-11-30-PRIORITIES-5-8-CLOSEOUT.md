# Phase 1 handoff — priorities 5-8 closeout

Date: 2026-11-30
Branch: `phase1/filesystem-confinement-completion-20261128`
Committed/pushed HEAD: `bd2705505002b3824dbad77fde41783bcf30208d`
Scope: isolated staging and disposable acceptance fixtures only.

## Completed evidence

- Latest user-provided Elevated `run-framed-acceptance.ps1` completed through `BROKER_V2_BINARY_FRAMED_PROTOCOL_ACCEPTANCE_PASS`; final cleanup: `service=absent brokerProcesses=0 fixture=absent renamedFixture=absent image=absent buildOutputs=absent`.
- Real-service mutation-disconnect acceptance passed for `file_write`, `create_directory`, and `move_file`. After dispatch, caller outcome is correctly `commitState=unknown`; independent verification confirmed the mutations committed. No rollback is claimed.
- Search stress: filename cap `scanned=10000 elapsedMs=308 truncated=true`; content deadline `scanned=85 elapsedMs=8080 truncated=true`.
- Snapshot immutability/session binding, chunk continuation, concurrent HTTP-session isolation, forced Broker termination, orphan recovery and graceful shutdown passed.
- The previous `PIPE_UNAVAILABLE Win32=121` was not reproduced by the latest full run.
- GitHub Actions run #84 / `46276798998` for exact pushed HEAD `bd2705505002b3824dbad77fde41783bcf30208d` completed SUCCESS. Both `windows-2022` and `windows-latest` jobs passed every step, including integrated Broker/Local MCP acceptance and `roots.policy` startup fail-closed acceptance.
- Local `git diff --check` after documentation updates exited 0; only LF/CRLF normalization warnings were reported. Successful test suites were not repeated.

## Current worktree

The staging worktree remains intentionally dirty. Modified paths:
- `.native-probe/broker-v2-integrated-read/broker-client-config-test.mjs`
- `.native-probe/broker-v2-integrated-read/broker-v2.c`
- `.native-probe/broker-v2-integrated-read/build.cmd`
- `.native-probe/broker-v2-integrated-read/mutation-ops.c`
- `.native-probe/broker-v2-integrated-read/mutation-ops.h`
- `.native-probe/broker-v2-integrated-read/root-registry.c`
- `.native-probe/broker-v2-integrated-read/root-registry.h`
- `.native-probe/broker-v2-integrated-read/run-framed-acceptance.ps1`
- `docs/CURRENT-STATUS.md`
- `docs/PHASE1-FILESYSTEM-OPERATION-ACCEPTANCE-MATRIX.md`
- `docs/PROJECT-ROADMAP.md`
- `package.json`
- `packages/raya-local-mcp/native/broker-client/broker-client.c`
- `packages/raya-local-mcp/src/advanced-tools.mjs`
- `packages/raya-local-mcp/src/broker-client.mjs`
- `packages/raya-local-mcp/src/server.mjs`

Untracked acceptance files:
- `.native-probe/broker-v2-integrated-read/node-broker-mutation-cancellation-acceptance.mjs`
- `.native-probe/broker-v2-integrated-read/node-broker-real-service-mutation-disconnect-acceptance.mjs`

No new test suite was run solely for reassurance. No commit, push, merge, PR-state change, production deployment, or real workspace ACL/owner migration was performed as part of this closeout. The original `%USERPROFILE%\local-mcp-bridge` remains untouched.

## Acceptance disposition and residual risks

Formal Phase 1 remains **IN PROGRESS / NOT ACCEPTED**. All 15 production operation rows remain Partial or Blocked. `edit_block` remains unsupported and fail-closed. Remaining gates include Broker-internal cancellation/reaper cleanup across operations, broader operation-specific same-HANDLE/object-identity/race/failure/resource proofs, production service lifecycle and trusted-root provisioning, production dispatcher integration, and non-NTFS provider coverage. Production remains **NO-GO**.

## Exact continuation boundary

Priorities 5-8 are complete for their authorized staging scope. Priority 9 was separately authorized on 2026-11-30. Continue only the remaining Phase 1 MVP gates in disposable staging; do not begin Production rollout, mandatory dispatcher migration, PR updates, merge, or publication without separate explicit authorization. Re-read the current status and acceptance matrix; do not rerun already-passing suites unless a relevant code change or a newly identified failure mode requires it.

## P9-C continuation update — 2026-11-30

- User reran the focused Elevated roots.policy runner after the shared startup/update gate was integrated. Gate DACL/exclusion/abandonment checks passed; the Broker service started, rejected the tampered root File ID, restarted with restored policy, and cleanup verified service/process/fixture/image/build outputs absent. The startup/update serialization prerequisite is accepted for this disposable fixture only.
- Added `--roots-policy-update-preflight`, a read-only maintenance path wired into `run-roots-policy-v2-acceptance.ps1` after service image configuration and before service start. It acquires the shared gate, queries SCM while holding it, requires STOPPED/PID 0, pins ProgramData/config directory handles, inventories active/candidate/backup, and currently accepts only ACTIVE_ONLY. It does not mutate policy files.
- MSVC `/W4 /WX` build, gate test, runner syntax check, and `git diff --check` pass. The new preflight still needs user-run Elevated acceptance.
- Next: prove updater preflight on the disposable fixture, then implement candidate publication, mandatory-backup ReplaceFileW transaction, post-call HANDLE inventory, explicit failure classification/recovery, and deterministic fault injection. No 1177 auto-promotion, OS-crash or power-loss durability claim.
- Phase 1 remains IN PROGRESS / NOT ACCEPTED; Production remains NO-GO. No commit/push/merge or original-checkout changes.

## P9-C candidate publication continuation — 2026-11-30

- The user's latest Elevated run passed `ROOTS_POLICY_UPDATE_PREFLIGHT: PASS`, `UPDATE_PREFLIGHT ... plan=1 abandoned=0`, the full service startup/negative File ID/restart sequence, and complete cleanup.
- Added `--roots-policy-candidate-fixture-test` to the focused runner. It derives a candidate from active bytes by incrementing generation only, creates the candidate relative to the pinned config directory with `NtCreateFile`/`FILE_CREATE` and a protected service-owned DACL, flushes and verifies exact readback, requires inventory to report a newer pending candidate while active remains unchanged, deletes the candidate by handle-relative disposition, and verifies ACTIVE_ONLY is restored.
- Fixed absent inventory entries to carry `INVALID_HANDLE_VALUE` rather than NULL. MSVC `/W4 /WX`, planner/gate/ReplaceFileW-classifier tests, runner syntax and `git diff --check` pass. The candidate fixture test itself awaits user-run Elevated acceptance.
- No active policy replacement has occurred. ReplaceFileW transaction, mandatory backup, post-call inventory, rollback and fault injection remain future work. No commit/push/merge; Phase 1 remains IN PROGRESS / NOT ACCEPTED; Production remains NO-GO.

## Phase 1 practical closeout decision — 2026-11-30

The closeout target is the opt-in isolated Windows NTFS MVP, not Production acceptance. The MVP enables the 14 filesystem modes other than edit_block, with the exact bounded contracts in the acceptance matrix: UTF-8/size limits, create-only writes, no-replace same-root move, bounded first-page non-snapshot listing/search, single-root sequential batch, and commitState=unknown for a mutation already dispatched when the caller disconnects. edit_block remains disabled and fail-closed.

Phase 1 blockers: actual configured client SID/session isolation (including a negative test from a second real Windows logon session), malformed client.policy startup rejection, token-query failure injection, final focused Elevated roots.policy/service acceptance and cleanup, final local regression checks, and no unresolved Critical/High security or data-integrity defect. Existing passing suites must not be rerun unless a relevant source change or new failure requires it.

Accepted constraints: NTFS-only; no binary content contract; no overwrite; bounded non-snapshot enumeration without stable continuation; single-root batch; bounded searches; no cancellation guarantee after native mutation dispatch and no automatic retry/rollback. These are MVP constraints, not claims that the broader production matrix is accepted.

Deferred to Phase 2: exhaustive per-operation cancellation/reaper and fault schedules, stable pagination/snapshot listing, binary/cross-root semantics, overwrite/edit, non-NTFS support, full roots.policy ReplaceFileW updater/backup/rollback/1177 recovery and OS-crash/power-loss durability. Phase 1 provisions roots.policy once through verified no-replace initial publication and does not expose in-place policy updates. Production installer/trust ACL policy/mandatory dispatcher/release remain Phase 7/8; Production stays NO-GO.

## Candidate fixture defect and correction — 2026-11-30

The user's Elevated runs first failed twice with Win32 error 13. The actual defect was that parse_roots_policy_text mutates its input buffer by replacing record LF and pipe delimiters with NUL; the fixture had parsed candidate_bytes in place and reused the mutated bytes for publication. It now parses private copies and uses advance_roots_policy_generation. The next Elevated run advanced beyond parsing and failed with Win32 1307 (ERROR_INVALID_OWNER) when NtCreateFile applied the service SID as owner. The fixture had not enabled SeRestorePrivilege in its elevated provisioning process; it now enables that privilege only in the dedicated test process before creating the candidate. Production Broker runtime code does not enable SeRestorePrivilege. Native /W4 /WX build and focused candidate-generation, planner, parser, ReplaceFileW-classifier and gate tests pass locally. The user's next full Elevated run passed candidate publication as a newer pending generation without changing active, inventory recognition, candidate deletion, ACTIVE_ONLY restoration, service startup positive/negative checks, and cleanup (`ROOTS_POLICY_CANDIDATE_FIXTURE_TEST: PASS`, `ROOTS_POLICY_V2_ELEVATED_ACCEPTANCE_PASS`, `CLEANUP_VERIFIED`). No parser/security check was weakened.

No commit, push, merge, PR change, Production change or original checkout modification was made.

## Superseding latest acceptance and continuation — 2026-11-30

The latest user-provided Elevated logs confirm that malformed `client.policy` service-start rejection/restoration passed (`win32Exit=13` on the negative case), TokenSessionId query-failure injection rejected peer authentication, and the full framed acceptance runner ended with `BROKER_V2_BINARY_FRAMED_PROTOCOL_ACCEPTANCE_PASS` plus `CLEANUP_VERIFIED`. The focused roots.policy runner also passed candidate publication/inventory, read-only updater preflight, positive startup, File ID mismatch rejection/restoration and cleanup. Real-service disconnect tests for `file_write`, `create_directory`, and `move_file` confirmed committed outcomes while correctly reporting caller `commitState=unknown`.

Fresh local verification passed: `npm test`, `npm run lint`, `npm run verify:modular` across all four profiles, `npm audit --omit=dev` (0 vulnerabilities), MSVC `/W4 /WX` native build, mutation primitive tests, roots.policy planner/parser/gate and client.policy parser tests, and `git diff --check`.

One mandatory Phase 1 identity test remains: same-SID isolation across distinct Windows logon sessions. A new optional path in `run-roots-policy-v2-acceptance.ps1` launches a Task Scheduler S4U batch logon under the same account, reads the second process's actual SID/Session ID, proves authentication, rejects read/close of session A's snapshot token, and verifies session A can still read/close it. This is a genuine non-interactive S4U logon, not a fabricated Session ID. The helper and PowerShell launcher are syntax-checked, but the S4U task has not run because task registration from the connected non-elevated context returned Access Denied. Run the focused runner elevated with `-RunSameSidSessionIsolation`; if local policy blocks S4U, use a Windows Server/VDI test host. Two HTTP sessions are not a substitute for a second Windows logon session.

The 14 enabled MVP modes now have a row-by-row evidence reconciliation against the bounded contracts. `edit_block` stays disabled/fail-closed. Production acceptance, production installer/provisioning, dispatcher migration, non-NTFS providers, and Phase 2 durability/update/recovery work remain outside this Phase 1 MVP. No commit/push/merge or original-checkout modification.

## Superseding project status — 2026-12-01

This is a dated phase handoff/snapshot. Later owner-authorized work has progressed the project through Phase 6. The consolidated current status and full evidence index are in docs/PROJECT-HANDOFF-2026-12-01.md. Phases 1–6 are accepted/closed within their documented isolated staging scopes; Phase 1 acceptance is specifically the bounded NTFS MVP, while the separate 15-row Production-oriented operation matrix remains Partial/Blocked where stronger semantics are unproven. P9-C's complete trusted provisioner/live update transaction remains IN PROGRESS / NOT ACCEPTED and is not a blocker for the immutable-policy Phase 1 MVP. Phase 7 remains NOT STARTED and prohibited. Production remains NO-GO.