# Phase 2 Handoff — 2026-12-01

## Starting point

Phase 1 is accepted for the scoped opt-in Windows NTFS filesystem MVP in disposable/local staging. Read `docs/PHASE1-MVP-CLOSEOUT-2026-12-01.md` before making changes; it is the authoritative acceptance record.

## Accepted baseline

- Branch: `phase1/filesystem-confinement-completion-20261128`
- Workspace: `%USERPROFILE%\Raya-Local-MCP-staging-20261126\phase1-implementation-20261128`
- Original checkout `%USERPROFILE%\local-mcp-bridge` is out of bounds and must remain untouched.
- The staging worktree is dirty and uncommitted. Do not discard, reset, commit, push, merge, or update PRs without explicit authorization.
- Latest focused Elevated run passed `SAME_SID_TWO_WINDOWS_SESSION_ISOLATION_PASS`, `ROOTS_POLICY_V2_ELEVATED_ACCEPTANCE_PASS`, and `CLEANUP_VERIFIED`.
- Full framed acceptance passed `BROKER_V2_BINARY_FRAMED_PROTOCOL_ACCEPTANCE_PASS`.
- Final local checks passed: npm test, lint, modular verification (four profiles), npm audit (0 vulnerabilities), diff check, MSVC `/W4 /WX` build, focused PowerShell/Node syntax checks.
- Production remains NO-GO. The 15-row production operation matrix remains Partial/Blocked where production semantics are not yet proven.

## Phase 2 objective

Continue safe filesystem hardening without silently expanding the accepted Phase 1 contract. Prioritize residual correctness/security gaps from the matrix:

1. Broker-internal cancellation/reaper behavior, exactly-once cleanup and fault injection for each primitive family.
2. Same-HANDLE identity and race/failure coverage for read, write, upload, create-directory, metadata, batch, move and search boundaries.
3. Mutation commit reconciliation design that preserves `commitState=unknown` semantics; do not add blind retry or pretend disconnect rolls back.
4. Enumeration consistency: design stable continuation/snapshot semantics only if needed; keep current bounded first-page behavior until a separately accepted contract exists.
5. Binary content and cross-root batch only after explicit API/compatibility contracts are written.
6. Overwrite/edit only with identity-conditional atomic replacement proof; `edit_block` stays disabled/fail-closed until then.
7. Non-NTFS providers only with provider-specific handle and reparse semantics and independent acceptance.
8. roots.policy live update/backup/rollback/1177 recovery and crash/power-loss durability are separate hardening work; Phase 1 MVP treats policy immutable while installed.

## Operating constraints

- Work only in the authorized staging checkout and disposable fixtures.
- Inspect source, roadmap, acceptance matrix and tests before each implementation slice.
- Preserve no-path-fallback and fail-closed behavior.
- Do not claim production acceptance, all-schedule race-freedom, crash durability or provider portability without direct evidence.
- Run focused tests while implementing, then the relevant adversarial regression suite at each Phase 2 boundary.
- Keep CURRENT-STATUS, PROJECT-ROADMAP, the acceptance matrix and this handoff synchronized.
- No commit/push/PR/merge/production changes without explicit authorization.

## Immediate next action

Before coding Phase 2, inspect the operation acceptance matrix and group remaining defects by shared native primitive (HANDLE-relative resolution, snapshot lifecycle, atomic publication, directory walk, mutation finalization). Choose one highest-risk primitive family, define its fault/race matrix and observable contract, then implement and test only that slice. Do not reopen accepted Phase 1 scope or add unrelated audits.

## Phase 2 execution update — 2026-12-01

P2-A has one additional locally tested shared HANDLE-chain slice. Test-only hooks (compiled only into mutation-ops-test.exe) inject failure after chain allocation, after partial component acquisition, and on one close attempt. The focused tests prove allocation/partial-chain cleanup and retention of the ownership record for close retry. Broker and mutation-test builds passed MSVC /W4 /WX; mutation, snapshot-manager, source HANDLE-sharing and relevant Node syntax tests passed. This does not close P2-A; real Broker service-side cancellation/cleanup across the enabled operation set and the other P2-A/P2-B requirements remain open. Phase 2 remains IN PROGRESS; Phase 3 remains NOT STARTED.
- P2-B local race slice: parent directory relocation while its HANDLE remains open, replacement at the original path, and access to the original child relative to the retained parent HANDLE passed; distinct file identities and fixture cleanup were verified. This is one shared-primitive race case only.
- P2-B metadata leaf-replacement slice: a retained metadata HANDLE was verified to preserve the original file ID after rename and replacement at the old leaf path; a newly opened HANDLE observed the replacement's distinct ID. Mutation suite and fixture cleanup passed.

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

**Phase 3 remains NOT STARTED and is blocked pending a separate explicit owner instruction.**

## Superseding project status — 2026-12-01

This is a dated phase handoff/snapshot. Later owner-authorized work has progressed the project through Phase 6. The consolidated current status and full evidence index are in docs/PROJECT-HANDOFF-2026-12-01.md. Phases 1–6 are accepted/closed within their documented isolated staging scopes; Phase 1 acceptance is specifically the bounded NTFS MVP, while the separate 15-row Production-oriented operation matrix remains Partial/Blocked where stronger semantics are unproven. P9-C's complete trusted provisioner/live update transaction remains IN PROGRESS / NOT ACCEPTED and is not a blocker for the immutable-policy Phase 1 MVP. Phase 7 remains NOT STARTED and prohibited. Production remains NO-GO.