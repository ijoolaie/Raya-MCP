# Phase 2 Execution Plan — Safe Filesystem Hardening

Date opened: 2026-12-01
Status: ACCEPTED / CLOSED within the isolated opt-in Windows NTFS MVP boundary as of 2026-12-01. Phase 3 remains explicitly gated and MUST NOT start until the owner separately authorizes it.

## Baseline and change boundary

Phase 1 scoped MVP remains accepted as recorded in `PHASE1-MVP-CLOSEOUT-2026-12-01.md`. This plan does not reopen Phase 1 or silently promote its bounded MVP contracts to Production guarantees.

All implementation, tests and documentation changes are restricted to `%USERPROFILE%\Raya-Local-MCP-staging-20261126\phase1-implementation-20261128`, branch `phase1/filesystem-confinement-completion-20261128`, and disposable fixtures. `%USERPROFILE%\local-mcp-bridge` is immutable. No commit, push, merge, PR update, release, deployment, production service change, or real workspace ACL/owner migration is authorized.

Phase 2 may modify only the isolated Broker/native probe and the corresponding Local MCP staging integration/tests needed to prove its contracts. Keep fail-closed behavior and no path-based fallback.

## Workstreams and exit gates

### P2-A — Broker lifecycle, cancellation, reaper and exactly-once cleanup

- Map every request-owned HANDLE, heap buffer, token, snapshot entry, upload buffer, directory chain and pipe/OVERLAPPED object from acquisition through all success/failure/timeout/disconnect/shutdown paths.
- Add test-only deterministic fault injection at acquisition, native dispatch, completion, response, cleanup and close boundaries. Production builds must not contain or activate these hooks.
- Prove that cancellation before dispatch prevents mutation; after atomic native dispatch, preserve `commitState=unknown` unless an independently observable result is available. Never retry a mutation automatically.
- Prove snapshot read/close/reap/shutdown interleavings, idle and absolute expiry, service stop during active requests, disconnect during reads/search and bounded reaper behavior.
- Prove no use-after-close, double-close, stale token reuse, orphaned staging object, leaked private directory, unbounded wait, or unbounded retained request resource in the tested schedules.
- Include per-operation acceptance for all enabled 14 MVP modes, not only the three atomic mutations and snapshot chunk path.

#### 2026-12-01 deferred-cleanup ownership and expanded SCM-stop schedules (local PASS; Elevated pending)

- Broker request contexts are heap-owned; close failure transfers the exact context plus its registry reference to a Root Registry-owned deferred list. Begin-failure partial ownership uses the same path. Registry shutdown drains the list and retains it across a failed drain pass.
- Added a bounded 4,096-slot process deferred-HANDLE queue for standalone handles and handle chains. Mutation handlers, recursive directory creation, temporary root views and mutation-root release use deferred-close wrappers. Root Registry and Broker service shutdown drain the queue.
- Added deterministic persistent-close-failure acceptance for a request context, a HANDLE chain and a standalone HANDLE. Tests force multiple failed CloseHandle attempts, verify owner retention, force a failed drain, then verify successful retry and zero remaining registry reference.
- Added four real-service SCM-stop schedules to the Elevated framed runner: `file_write_chunk` finalization, `workspace_list` orchestration, filename search orchestration and content search during root enumeration. The request barrier now matches the exact operation family. These schedules are compiled and syntax-checked locally; Elevated execution is pending.
- Local validation: MSVC `/W4 /WX`; `MUTATION_OPS_ACCEPTANCE_PASS`; `REQUEST_CONTEXT_DEFERRED_CLEANUP_ACCEPTANCE_PASS`; `IO_CANCEL_ACCEPTANCE PASS failures=0`; `SNAPSHOT_MANAGER_ACCEPTANCE_PASS failures=0`; Node/PowerShell syntax; `git diff --check` all PASS.
- P2-A remains OPEN until the updated Elevated run passes and the 14-mode lifecycle reconciliation is closed. `workspace_roots` has no per-request filesystem HANDLE/heap resource; it remains covered by authenticated framed protocol acceptance.

### P2-B — Same-HANDLE identity and adversarial filesystem races

- For each enabled operation, document the authoritative HANDLE(s), identity attributes checked on those exact handles, access/share flags, reparse policy, link policy, and the linearization/commit point.
- Add deterministic parent relocation, intermediate reparse substitution, leaf replacement, hard-link, delete-pending, concurrent writer, destination collision and close-failure schedules as applicable.
- Include file_read, tail, chunk snapshot, batch, metadata, directory walk, filename/content search, create/write/upload, recursive mkdir and move.
- Ensure race outcomes are explicit errors or bounded indeterminate commits; no path reopen after authorization and no silent traversal outside the pinned root.

#### 2026-12-01 shared-primitive race evidence reconciliation (local PASS)

- Native mutation acceptance now covers pinned-parent relocation with a replacement at the old path, intermediate directory-junction substitution, metadata leaf replacement, delete-pending leaf rejection, and hard-link rejection on the exact move source HANDLE. The hard-link assertion verifies the move does not commit and both names still expose the original bytes.
- Eight concurrent create-if-absent publishers now prove exactly one success and verify the destination bytes equal one complete writer payload. Concurrent recursive directory creation and concurrent no-replace move races verify one coherent result.
- The 14-mode resource matrix maps read, tail, batch, snapshot, metadata, listing and both search modes to the shared pinned-parent/request-context/snapshot primitives; create/write/upload/mkdir/move map to the shared mutation-root/parent-chain/leaf/rename primitives. This is shared-primitive coverage, not 14 independent combinatorial race suites.
- P2-B evidence is sufficient for the isolated NTFS MVP contract with these bounded semantics; no claim is made for non-NTFS providers, cross-root moves, hard-link-preserving mutation, or stable point-in-time directory views.

### P2-C — Mutation outcome and reconciliation contract

- Specify observable results for file_write, file_write_chunk, create_directory and move_file across pre-dispatch cancellation, dispatch failure, committed mutation with lost response, response failure and cleanup failure.
- Preserve `not_started` before native dispatch and `unknown` after dispatch unless the service can return an authenticated, durable operation result.
- If adding operation IDs/status reconciliation, bind them to authenticated SID/session/root and exact destination/source identity, use bounded storage and expiry, prevent replay/cross-session disclosure, and test service restart semantics before exposing it.
- Never add blind retry, overwrite fallback or rollback claims where the filesystem commit point is ambiguous.

#### 2026-12-01 mutation outcome disposition

- The isolated MVP contract is explicit: pre-dispatch cancellation returns `commitState=not_started`; once native mutation dispatch begins, a lost response returns `commitState=unknown` unless the Broker itself returned a definitive committed/partial-commit status. No mutation is automatically retried.
- `file_write` and upload finalization share atomic create-if-absent publication; `create_directory` reports created/existing component counts and partial commit; `move_file` reports commit only after the handle-relative no-replace rename. Cleanup/status failure after the rename never deletes the committed destination.
- Elevated real-service disconnect acceptance has already demonstrated committed destinations for file_write/create_directory/move and the upload-finalization path; the updated SCM-stop schedules are being expanded separately in P2-A. Local mutation tests inject pre-write, mid-write and post-rename failures and verify commit-state preservation.
- Durable operation IDs/status reconciliation are deliberately not implemented. The accepted limitation is that callers must inspect state or reconcile manually after `unknown`; blind retry is prohibited. P2-C is closed for this bounded MVP contract, not for an idempotent retry API.

### P2-D — Enumeration consistency and continuation

- Freeze a versioned API contract for directory/workspace listing under concurrent create/delete/rename. Distinguish best-effort live enumeration from stable snapshot enumeration.
- If stable continuation is implemented, use opaque authenticated tokens bound to caller SID/session/root and directory identity, bounded lifetime/entry count/memory, deterministic invalidation on directory identity change, and no path-based cursor reconstruction.
- If Windows provider semantics cannot guarantee a stable snapshot, keep the bounded non-snapshot contract and explicitly close this workstream as a documented limitation rather than pretending consistency.

#### 2026-12-01 disposition — CLOSED as enumeration contract v1

- The API contract is frozen as bounded live enumeration: workspace_list returns up to 500 names/types; list_directory returns up to 2,000 entries; neither issues a continuation token or point-in-time snapshot guarantee. `truncated=true` is a bound indicator, not a cursor.
- Concurrent create/delete/rename may affect which entries appear or their order between calls. Re-request for a fresh view. Reparse points are surfaced but not traversed. The expanded live-enumeration stress schedule was prepared and passed in the previous Elevated run; the contract does not claim stable snapshot consistency.

### P2-E — Content and batch semantics

- Define binary-safe byte response contracts, encoding metadata, caps, tail semantics and compatibility/version behavior before changing public APIs.
- Define whether batch reads remain single-root sequential or support multiple roots; if cross-root is added, authorize each root independently and preserve per-item error isolation and aggregate bounds.
- Add binary edge cases (NUL, invalid UTF-8, large chunks, empty, EOF, short read, source mutation) and batch cross-root authorization/failure/cancellation tests.

#### 2026-12-01 disposition — CLOSED for UTF-8/single-root MVP; binary and cross-root remain non-goals

- `file_read`, `read_file_tail`, batch read and content search are UTF-8 text contracts. Broker client decoding now uses fatal UTF-8 decoding: invalid sequences are rejected (per-file error for batch; request error for tail; skipped-file accounting for content search) rather than silently replaced. A local contract test covers ASCII, multibyte, four-byte characters, valid NUL, overlong encodings, isolated continuation bytes, truncated sequences and surrogate code points.
- `file_read_chunk` continues to expose captured bytes as base64 chunks; this is a byte transport, not a promise that `file_read`/tail/batch accept arbitrary binary. Write/upload tools remain UTF-8 text contracts.
- Batch read remains sequential and restricted to one configured root with per-file error isolation and a 1 MiB aggregate cap. Cross-root batch and binary-text ambiguity are explicitly unsupported; each root must be addressed independently.
- No wire/API expansion is made in Phase 2. P2-E is closed for the frozen UTF-8/single-root contract; a future binary/cross-root API requires a separately versioned design.

### P2-F — Overwrite/edit and provider compatibility

- Keep `edit_block` fail-closed until an identity-conditional atomic replacement protocol is proven against the exact opened object and destination parent, with no clobber on mismatch or reparse substitution.
- Any overwrite contract must be separate from create-if-absent and must explicitly define replacement, metadata/ACL inheritance, link behavior, atomicity and crash semantics.
- Keep NTFS as the only accepted provider unless another filesystem is actually available and passes an independent provider matrix. On unavailable providers, add explicit fail-closed detection/diagnostics; do not claim portability from NTFS-only tests.

#### 2026-12-01 disposition — CLOSED as explicit non-goals

- `edit_block` remains disabled/fail-closed in Broker mode. No identity-conditional atomic replacement protocol has been proven; there is no path-based write fallback.
- Existing-file overwrite remains unsupported. `file_write`/upload finalization remain create-if-absent only; `move_file` remains no-replace.
- NTFS is the only accepted provider. Startup verifies the configured volume/filesystem and rejects unsupported providers. The available staging volumes are NTFS; no non-NTFS provider is available for an independent matrix. No portability claim is made.
- P2-F is closed for the isolated MVP only with these restrictions enforced and documented. Any future overwrite/edit/provider expansion requires a separate acceptance plan.

### P2-G — roots.policy update/recovery and durability

- Define a versioned transaction state machine for candidate creation, strict validation, backup, ReplaceFileW outcome classification, inventory, recovery and explicit promotion.
- Fault-inject every relevant ReplaceFileW result including ambiguous error classes; validate active/candidate/backup by opened HANDLE identity, generation, strict content, ACL and volume.
- Prove idempotent restart recovery and explicit promotion rules; never auto-promote a candidate solely because it is newer.
- Test service/update mutex serialization, updater crash at each transaction boundary, service stop/start, process termination and reboot. Power-loss durability claims require an actual supported test setup; otherwise remain explicitly unproven and block a stronger durability claim.

#### 2026-12-01 disposition — process-crash transaction closed; reboot/power-loss explicitly unproven

- The Elevated roots.policy v2 acceptance previously passed the real CLI transaction paths, protected service/update gate, ReplaceFileW result classification, inventory/recovery, candidate pending state, active+backup rollback, 1177-shaped absent-active/candidate+backup recovery, explicit separate promotion, rollback after promotion, repeated update and explicit backup discard. The 1177 state was simulated; Windows did not return an actual Win32 1177 error.
- Updater child termination after ReplaceFileW publication and after the active-to-backup move was tested. Abandoned mutex recovery and service start/stop after the resulting inventories passed. Automatic candidate promotion remains prohibited.
- Reboot and sudden power-loss durability are not demonstrated. They remain explicit non-goals for this isolated Phase 2 closeout; no power-loss or crash-durable-on-media claim may be made. A future installer/release phase must run an actual reboot/power-loss matrix before stronger durability claims.
- P2-G is closed only for process-crash recovery and explicit promotion semantics. Re-run the Elevated roots.policy acceptance after the latest Root Registry cleanup changes before final Phase 2 closeout.

## Progress log

### P2-A initial snapshot lifecycle slice — implemented locally, Elevated service proof pending

- Added compile-time-only snapshot-manager fault points for failure after private backing-file acquisition, after a partial source-copy chunk, and before chunk-read I/O. The test-only active-entry counter is exposed only under `RAYA_SNAPSHOT_TESTING`; non-test Broker builds contain no setter or active-count API and the failpoint predicate is hardwired to false.
- Acceptance verifies failed create calls publish no token, clear size/token outputs, leave no active manager entry, release the quota for the next successful create/close, and that a failed read returns zero bytes without destroying a still-readable snapshot.
- `raya_snapshot_close` now rejects a manager already entering shutdown with `ERROR_OPERATION_ABORTED` instead of proceeding into a closed hash-provider state.
- Added concurrent read/close/shutdown race coverage in addition to the existing 25 read-versus-close schedules, 24 absolute-expiry cycles, idle expiry, quota release, source rename/delete and graceful cleanup checks.
- Introduced `raya_close_owned_handle` and made handle-chain close return an explicit result. Owned handles are marked invalid only after a successful close (or confirmed already-invalid state); an accidental `HANDLE_FLAG_PROTECT_FROM_CLOSE` is cleared and the same handle is closed once. A failed close retains the chain allocation/handle for retry rather than freeing the ownership record. Root-registry request close now checks chain cleanup and retains its active context/reference if cleanup still fails; mutation operations use the owned-handle helper for their native handles.
- Added a real Windows test that protects one pinned directory HANDLE from close, then verifies chain cleanup clears the owned protection flag, closes all handles and releases the chain allocation.
- Snapshot entry destruction now reports close failure rather than freeing the ownership record. Failed entries become retired (unreadable but still consuming quota) and remain available for authorized close retry or reaper retry. Manager shutdown no longer discards entry, private-directory or BCrypt handles on a failed close; it retains initialized/closing state and retries cleanup on a later shutdown call. Private-directory delete-on-close state is tracked so a retry does not repeat an already-successful disposition operation.
- Added deterministic close-failure injection and acceptance for explicit close retry, read-denial plus opportunistic reaper retry, and shutdown failure followed by successful resource-complete retry. The tests verify the manager/provider/private directory remain owned after the first failed shutdown and are all released on retry.
- Local results: MSVC `/W4 /WX` Broker build PASS; `SNAPSHOT_MANAGER_ACCEPTANCE_PASS failures=0`; focused PowerShell parser PASS for `run-framed-acceptance.ps1`.
- Code review found that a failed CREATE response send left a snapshot whose token the client never received active until expiry. The service now closes that token immediately on failed CREATE response delivery, preserving the original pipe-send error for diagnostics. A test-only delayed response fixture plus named-event handshake closes the client pipe after snapshot creation but before response, then waits for cleanup completion. The Elevated framed runner additionally creates two subsequent held snapshots to prove the orphan did not consume the per-client quota.
- Review of the Local MCP snapshot client found that an aborted `readFileChunkViaBroker` call with an already-issued `snapshotId` left the entry in `activeReadSnapshots` and the Broker token open until expiry. The AbortError path now removes the entry, closes the Broker token without the already-aborted caller signal, zeroes the token and clears `closePending` to prevent duplicate close.
- Added a deterministic real-service chunk-read disconnect test: a test-only request sentinel delays a specific `READ_SNAPSHOT_CHUNK` response after native read dispatch; a helper process coordinates readiness via named events; the Node caller aborts at that point; and two subsequent snapshots must both fit the per-client quota before being read to EOF and closed. The full Elevated service run is pending.

- Extracted Broker/legacy upload state and lifecycle into `broker-upload-manager.mjs` so its memory ownership and cancellation behavior can be tested independently. The server now delegates chunk publication, explicit abort, session-close cleanup, TTL expiry and process-exit cleanup to this manager. Added deterministic tests for successful finalization/zeroing, wrong-session and wrong-offset rejection, global/per-session concurrency caps, idle abort, TTL reaping, idle session close, session close during an in-flight publish, and explicit abort during an in-flight publish. `BROKER_UPLOAD_LIFECYCLE_ACCEPTANCE_PASS`.

### P2-A HANDLE-chain acquisition/close retry slice — implemented and locally tested

- Added compile-time-only deterministic failpoints to the isolated HANDLE-chain test build for failure after chain allocation, after the first child-directory HANDLE is acquired, and on one close attempt.
- The allocation failpoint verifies the chain returns empty with no retained allocation. The partial-acquisition failpoint verifies previously opened child HANDLEs are closed and the chain is reset. The close failpoint verifies a failed close does not free the ownership record or invalidate the still-owned HANDLE; a second close attempt releases the retained chain exactly once.
- Test API declarations and setters are present only under `RAYA_HANDLE_CHAIN_TESTING`. `build.cmd` defines that macro for the isolated acceptance Broker executable (needed by `--request-context-deferred-cleanup-test`) and `mutation-ops-test.exe`; the Broker executable produced by this script is test-only and includes acceptance hooks. Any release/production build must omit `RAYA_HANDLE_CHAIN_TESTING` and the `RAYA_BROKER_TEST_*` defines; no production executable is generated or accepted by this workstream.
- Local results after the change: MSVC `/W4 /WX` Broker and mutation-test builds PASS; four new HANDLE-chain failure/cleanup assertions PASS; existing mutation publication tests PASS; Snapshot Manager acceptance PASS (`failures=0`); source HANDLE sharing acceptance PASS (`failures=0`); Node syntax checks for the Broker client, mutation-cancellation and real-service mutation-disconnect harnesses PASS.
- This is a shared native primitive slice, not P2-A completion. Elevated Broker service cancellation/disconnect acceptance, other operation-family cleanup paths, and complete request-owned resource mapping remain open.

### P2-B pinned-parent relocation race slice — implemented and locally tested

- Added a deterministic Windows/NTFS mutation-test schedule that opens a parent directory HANDLE, renames that directory while the parent HANDLE remains open, creates a replacement directory at the original path, and then opens the original child relative to the retained parent HANDLE.
- The test publishes distinct sentinel content into the original and replacement trees, reads through each pinned child HANDLE, and verifies the two files have different file IDs. This proves that the operation rooted at the retained parent HANDLE continues to address the original directory object rather than silently switching to the replacement at the old path.
- Local result: MSVC /W4 /WX build PASS; pinned-parent relocation assertion PASS; full mutation primitive suite PASS; temporary fixture cleanup verified (no RayaMutationOps-* directories remain).
- Added a second deterministic P2-B schedule for metadata: keep the original leaf's metadata HANDLE open with delete sharing, rename the original file, publish a different file at the old leaf name, then verify the retained HANDLE still reports the original volume/file identity while a newly opened metadata HANDLE reports a different identity. The mutation test suite passes this assertion and cleans both names.
- These are two shared-primitive race schedules only. Intermediate reparse substitution, hard-link, delete-pending, concurrent-writer and per-operation race coverage across all 14 enabled operations remain open.

### P2-C mutation commit-point correction — implemented and native-tested locally

- Code review found that `raya_publish_file_exclusive_ex` marked the destination committed after the HANDLE-relative rename, but a later metadata/cleanup failure still entered the pre-commit `mark_delete(temp)` path. Because the temporary HANDLE now refers to the published destination, that could delete a file after its atomic publication commit point.
- Cleanup now marks the temporary object for deletion only when `committed` is still false. Post-rename failures retain the published destination and return `FALSE` with `committed=TRUE`, allowing the Broker's existing status-1 response to report a confirmed commit with a cleanup/status error.
- Added test-only, compile-gated failure injection after temp creation, after the first 64 KiB write, and immediately after rename. Tests verify pre-commit failures leave no destination or temp object, while post-rename failure preserves the exact destination bytes and its not-yet-cleared hidden/temporary attributes with `committed=TRUE`.
- Hardened mutation race-test thread joins so a timeout does not let stack-backed worker arguments go out of scope while workers are still running; partially created worker sets are joined before leaving their test scope.
- Extended the real-service post-dispatch disconnect acceptance to cover the `file_write_chunk` upload-finalization path (via `writeFileBufferViaBroker`) in addition to `file_write`, `create_directory` and `move_file`. It verifies `commitState=unknown`, confirms the committed destination bytes, and checks that no `.raya-*.tmp` staging file remains. Node syntax check passes; the full Elevated service run is still pending.
- Local results: MSVC `/W4 /WX` Broker and mutation-test builds PASS; `MUTATION_OPS_ACCEPTANCE_PASS` with all three new injected-failure assertions PASS; snapshot-manager acceptance PASS.

This completes one P2-C correctness slice, not the entire mutation contract or P2-C workstream.

This is one completed local P2-A slice, not P2-A completion. Other Broker operation families and native cleanup boundaries remain open.

### P2-D Enumeration consistency — contract v1 frozen as bounded live enumeration

Decision: do not promise a stable directory snapshot or stable continuation token. Windows directory enumeration is a live handle-based walk; concurrent create/delete/rename can affect which names appear in a response. The existing first-page contract is retained and explicitly frozen as enumeration contract v1 (documentation version only; no wire-version field is added).

- `workspace_list`: configured-root first page, bounded to 500 entries, names/types only, no cursor.
- `list_directory`: one configured root and one relative directory, caller limit bounded to 2,000 entries, names plus metadata, no cursor.
- `count` is the number of returned visible entries, not a total directory count.
- `truncated=true` means the response stopped before enumeration/output was exhausted because of the entry or response-byte bound. It is not a continuation token and does not guarantee that another request will resume at the next item.
- Hidden and reparse-point attributes are surfaced as metadata. Enumeration does not traverse a reparse point; subsequent handle-chain operations independently reject reparse traversal.
- A response is a best-effort live sample. Concurrent changes may make entries appear, disappear, or change between calls; ordering is not stable; clients must re-request when they need a fresh view. No duplicate-free or point-in-time snapshot guarantee is made.
- The framed client acceptance now stresses 1,100 entries while another process concurrently creates, deletes and renames files. It checks bounds, response shape and completion time, deliberately does not assert snapshot consistency, and removes its fixture in a finally block. Elevated execution is pending.

### P2-G roots.policy transaction/recovery slice — implemented locally, Elevated service proof pending

- Implemented staging maintenance commands `--roots-policy-apply-candidate`, `--roots-policy-rollback`, `--roots-policy-promote-recovery`, and `--roots-policy-discard-backup`. Each command acquires the shared startup/update gate, requires SCM `SERVICE_STOPPED` with PID 0, pins ProgramData/config, validates the exact inventory planner state and strict file identities/DACLs, performs only the allowed ReplaceFileW/no-replace promotion/explicit backup discard, then re-inventories and validates the resulting state. ReplaceFileW failures trigger inventory reporting; no automatic 1177 promotion occurs.
- The Elevated candidate fixture invokes these maintenance modes as separate child processes, verifies service start/stop with both active+backup and active+candidate-pending states, and deliberately terminates updater child processes immediately after ReplaceFileW publication and after the active-to-backup move. The parent must reacquire the abandoned mutex, inventory the resulting active+backup or 1177-shaped absent-active/candidate+backup state, and only then continue. It explicitly promotes the 1177-shaped state, rolls back, reapplies the candidate and explicitly discards the old backup. This tests the real CLI entrypoints and process-crash recovery, not only the pure planner/classifier.
- The user-run Elevated acceptance is pending. The 1177-shaped state is simulated; the OS has not been forced to return actual Win32 1177. No reboot or power-loss durability claim is made. Actual reboot/power-loss durability remains unproven and blocks any stronger durability claim.

## Execution order

1. Freeze P2 contracts and map current code ownership/cleanup paths.
2. Complete P2-A lifecycle/cancellation/fault-injection foundation.
3. Complete P2-B operation-family identity/race matrix using the P2-A hooks.
4. Complete P2-C mutation result contract and reconciliation decision.
5. Complete P2-D enumeration decision/implementation.
6. Complete P2-E binary/batch contract and implementation if compatibility can be maintained.
7. Complete P2-F edit/overwrite proof or explicitly retain fail-closed; test provider rejection and document NTFS-only support.
8. Complete P2-G roots.policy transaction/recovery and crash/reboot evidence.
9. Run full native, Broker service, Local MCP, package, security, modular and cleanup suites; reconcile every matrix row and closeout document.

Dependencies may cause a workstream to split into smaller reviewed slices, but no later workstream is considered complete merely because its design document exists.

## Definition of Phase 2 complete

Phase 2 is complete only when:

1. Every workstream P2-A through P2-G has a recorded PASS or an explicit, owner-approved non-goal. A deferred feature cannot be silently marked PASS.
2. Every enabled operation has an operation-specific identity/race, cancellation/deadline, resource-bound, failure-cleanup and result-semantics row with reproducible tests.
3. All test-only fault injection is isolated from non-test builds and cannot be activated by user input or environment in a production build.
4. All supported Windows/NTFS acceptance runners pass on the final staging tree, including Elevated real-service acceptance where required, and all cleanup markers are verified.
5. npm tests, lint, modular verification, dependency/security audit, native `/W4 /WX` build, focused test binaries, syntax checks and `git diff --check` pass. Hosted CI must validate the exact final commit only if a commit is explicitly authorized; until then CI status is reported as unavailable for the dirty tree.
6. The operation matrix, roadmap, current status, architecture decisions and Phase 2 closeout agree. No unsupported capability or Production readiness is implied.
7. Phase 2 closeout is recorded. Phase 3 remains NOT STARTED until the owner explicitly says to proceed.

## Current first implementation target

P2-A starts with snapshot manager and Broker request lifecycle because the snapshot manager currently holds one exclusive SRW lock across source copy and chunk file I/O. The first slice must preserve token/session/root binding and read-vs-close safety while testing expiry, reaper and shutdown races. Do not remove the lock or move I/O outside it until an explicit reference/retirement protocol and tests exist.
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

## Phase 2 closeout checkpoint — 2026-12-01

- P2-A: deferred request-context and HANDLE ownership/reaper implementation is in staging; persistent-close tests pass locally. The updated full framed Elevated run is still required for the new service-stop schedules and cleanup verification.
- P2-B: shared HANDLE primitive/race evidence is reconciled in the 14-mode matrix. Parent relocation, junction substitution, leaf replacement, delete-pending, hard-link rejection and concurrent publisher integrity tests pass locally.
- P2-C: closed for the bounded mutation outcome contract (`not_started` before native dispatch, `unknown` after dispatch unless a definitive commit/partial result is returned); no durable operation ID or blind retry.
- P2-D: closed as bounded live enumeration v1; no stable continuation cursor or point-in-time directory snapshot.
- P2-E: closed for strict UTF-8 text and single-root sequential batch; invalid UTF-8 is rejected; binary file_read/write and cross-root batch are not promised.
- P2-F: closed for enforced restrictions: edit_block disabled/fail-closed, existing-file overwrite unsupported, NTFS only.
- P2-G: process-crash transaction/recovery semantics have prior Elevated acceptance; actual Win32 1177 and reboot/power-loss durability were not demonstrated. Those remain explicitly unproven non-goals and require owner sign-off before Phase 2 can be declared closed.

Phase 2 is not yet declared complete. Remaining gates: updated Elevated full framed acceptance, updated Elevated roots.policy v2 acceptance, and owner confirmation that reboot/power-loss durability plus the frozen UTF-8/single-root/NTFS/no-overwrite restrictions are acceptable Phase 2 non-goals. Phase 3 is NOT STARTED and must not begin without the user''s explicit instruction. Production remains NO-GO.

## Phase 2 final acceptance and owner decision — 2026-12-01

**Status: PHASE 2 ACCEPTED / CLOSED for the isolated opt-in Windows NTFS MVP boundary. Phase 3 is NOT STARTED and remains explicitly gated on a separate, direct owner instruction. Production remains NO-GO.**

### Final Elevated evidence supplied by the owner

- Full `run-framed-acceptance.ps1` completed with `BROKER_V2_BINARY_FRAMED_PROTOCOL_ACCEPTANCE_PASS` and `CLEANUP_VERIFIED service=absent brokerProcesses=0 fixture=absent renamedFixture=absent image=absent buildOutputs=absent`.
- The run passed protocol codec, client-policy parser, peer-auth integration, I/O cancellation, request-context deferred cleanup, mutation operations, real-service mutation disconnect semantics, bounded live-enumeration stress, upload-manager lifecycle and 32 MiB cap, filename/content search limits, snapshot immutability/session ownership/quota cleanup, forced-termination orphan cleanup, and SCM-stop acceptance.
- Real-service SCM-stop coverage passed for the 13 filesystem/request modes exercised by the runner: `file_write`, `file_write_chunk`, `create_directory`, `move_file`, `snapshot`/chunk response, `create_snapshot`, `read_tail`, `get_file_info`, `list_directory`, `read_multiple_files`, `workspace_list`, filename search and content search. `workspace_roots` owns no per-request filesystem HANDLE/heap resource and is covered by authenticated framed-protocol acceptance.
- The separate Elevated `run-roots-policy-v2-acceptance.ps1` completed with `ROOTS_POLICY_V2_ELEVATED_ACCEPTANCE_PASS` and `CLEANUP_VERIFIED service=absent brokerProcesses=0 fixture=absent renamedFixture=absent image=absent buildOutputs=absent`.
- roots.policy acceptance covered inventory planning, protected service/SYSTEM/Administrators gate DACL, mutex ownership/exclusion/abandonment, ReplaceFileW result classification, strict v2 parsing, exact root volume/File ID validation, candidate publication as pending, process termination after publication, active-plus-backup recovery, explicit rollback, explicit 1177-shaped recovery promotion, repeated update, explicit backup discard, service start/stop and fail-closed malformed-policy/root-identity startup tests.
- The 1177-shaped inventory was simulated; Windows did not return an actual Win32 1177 error. No actual reboot or sudden-power-loss durability test was performed.
- Local deferred-cleanup, mutation, snapshot, cancellation, build and package validations are recorded in the preceding workstream sections. These acceptance results apply to the exact isolated staging tree and disposable fixtures, not to Production.

### P2 workstream disposition

- P2-A: CLOSED for the documented 14-mode lifecycle contract and tested deferred cleanup/SCM-stop coverage. Shared primitives and the operation matrix define the coverage boundary; this is not a claim that every possible failure interleaving or a synchronous kernel filesystem syscall is interruptible.
- P2-B: CLOSED for the isolated NTFS MVP using pinned HANDLE identity and the recorded adversarial race tests; not a non-NTFS or arbitrary-provider guarantee.
- P2-C: CLOSED with `not_started` before native dispatch and `unknown` after dispatch when the result is lost/indeterminate; no durable operation ID/status reconciliation and no blind retry.
- P2-D: CLOSED as bounded live enumeration v1 (workspace_list <= 500; list_directory <= 2,000); no stable cursor or point-in-time directory snapshot.
- P2-E: CLOSED as strict UTF-8 text and sequential single-root batch (1 MiB aggregate cap); arbitrary binary file_read/write and cross-root batch are unsupported. file_read_chunk byte payloads remain base64.
- P2-F: CLOSED with edit_block disabled/fail-closed, existing-file overwrite unsupported, create-if-absent writes, no-replace move, and NTFS-only startup admission.
- P2-G: CLOSED for process-crash transaction handling, inventory, backup/rollback and explicit recovery/promotion semantics only. Actual Win32 1177 and reboot/power-loss durability remain unproven.

### Explicit owner-approved non-goals and product boundary

The owner explicitly approved on 2026-12-01 that reboot and sudden-power-loss durability are outside this Phase 2 acceptance. The product must not claim that roots.policy updates are durable across reboot or sudden power loss until a separately scoped and executed test matrix demonstrates it. This approval does not waive the other frozen limits listed above.

The accepted deliverable is an isolated, opt-in Windows NTFS MVP in staging. It is not Production acceptance, installer/release approval, or authorization to change production roots/ACLs/services. Production remains **NO-GO**.

### Repository/action boundary

All work remains in `%USERPROFILE%\Raya-Local-MCP-staging-20261126\phase1-implementation-20261128`, branch `phase1/filesystem-confinement-completion-20261128`. The original checkout `%USERPROFILE%\local-mcp-bridge` remains untouched. No commit, push, merge, PR update, release, deployment or production change is authorized or performed by this closeout.

**Phase 2 is accepted and closed within the above scope. Phase 3 remains NOT STARTED; do not begin it without the owner's explicit instruction.**

## Superseding project status — 2026-12-01

This is a dated phase handoff/snapshot. Later owner-authorized work has progressed the project through Phase 6. The consolidated current status and full evidence index are in docs/PROJECT-HANDOFF-2026-12-01.md. Phases 1–6 are accepted/closed within their documented isolated staging scopes; Phase 1 acceptance is specifically the bounded NTFS MVP, while the separate 15-row Production-oriented operation matrix remains Partial/Blocked where stronger semantics are unproven. P9-C's complete trusted provisioner/live update transaction remains IN PROGRESS / NOT ACCEPTED and is not a blocker for the immutable-policy Phase 1 MVP. Phase 7 remains NOT STARTED and prohibited. Production remains NO-GO.