# P2-A — 14 enabled mode resource-lifecycle matrix

Date: 2026-12-01
Scope: isolated staging Broker/native probe plus the Local MCP layers that own uploads and search sessions.
Status: FINAL RECONCILIATION — P2-A ACCEPTED/CLOSED within the bounded isolated NTFS MVP contract. The per-row evidence and limitations below are interpreted together with the final Elevated acceptance addendum at the end of this file.

## Counting rule

The 14 enabled public modes are the 15-row Phase 1 operation matrix excluding `edit_block`, which remains disabled/fail-closed. Search filename and content are counted as separate modes. `workspace_list` and `list_directory` are separate modes. Broker wire operations are shared underneath some public modes; therefore public-mode count is not the count of distinct native operation IDs.

## Per-mode ownership and evidence

| # | Enabled public mode | Main resource owners / lifecycle | Existing evidence relevant to P2-A | Remaining P2-A gap |
|---:|---|---|---|---|
| 1 | `workspace_roots` | Broker stack response buffer; shared root-registry lock while encoding configured root IDs; named-pipe frame/response. No per-request file HANDLE is opened. | Authenticated framed protocol and root-ID-only response exercised in the Elevated suites. | No dedicated SCM-stop/fault schedule for response construction/send; reconcile pipe/stack lifetime and stop behavior. |
| 2 | `workspace_list` | Local MCP `workspaceListViaBroker` fans out to Broker directory-list requests; Local MCP owns aggregate results, errors and truncation state. | Elevated workspace-list tool acceptance; root identity and bounded first-page tests. A new SCM-stop harness now exercises the orchestration helper with a nested configured-root path. | Elevated rerun pending for the new orchestration stop schedule; no dedicated multi-root partial-success allocation failpoint. |
| 3 | `file_read` | Local MCP maps the public single-file read to Broker batch-read. Broker owns decoded batch root/path allocations, validation buffer, response buffer, per-file data buffer, and one stack `RAYA_REQUEST_CONTEXT` per sequential item. | End-to-end file_read path; batch ordering, per-item error isolation, 1 MiB aggregate cap; new SCM-stop batch/read_multiple_files schedule. | Need per-item injected failures at decode, context begin/read/close, response assembly and send; verify all remaining items stop and all buffers/contexts are released. |
| 4 | `file_read_chunk` | Local MCP/native client owns the request/abort flow; Broker Snapshot Manager owns token entry, private backing-file HANDLE, quota and expiry/reaper state. Chunk requests borrow the token by SID/session/root and read under manager synchronization. | Snapshot create/read/close, immutable bytes, SID/session/path binding, EOF, quota/expiry, disconnect cleanup, forced-termination recovery; SCM-stop snapshot response schedule. | Need stop/fault matrix across chunk read while manager close/reaper/shutdown race; same-file identity continuity across independent chunk calls under source rename/replace remains a P2-B concern. |
| 5 | `file_write` | Broker owns framed DATA accumulation buffer (up to 32 MiB protocol cap), decoded relative path, mutation-root reference, parent HANDLE chain, temporary/published file HANDLE and rename-info allocation; response reports commit status. | Atomic no-replace publication and commit-point fault tests; real-service post-dispatch disconnect; SCM-stop after publication schedule. | Inject failures at each receive/dispatch/publish/close/response boundary; persistent close-failure ownership and post-dispatch outcome reconciliation remain open. |
| 6 | `file_write_chunk` | Local MCP Upload Manager owns session buffers, quotas, offset/sequence, TTL/reaper, abort/session-close cleanup and finalization. Finalization dispatches to the Broker atomic file-write publication path. | Ordered chunks, 32 MiB cap, wrong-session/offset rejection, abort, expiry and in-flight publish/session-close tests; a distinct SCM-stop finalization schedule has been added locally. | Elevated rerun pending for the new schedule; upload-session cancellation versus atomic publish and unknown-commit reconciliation remain open. |
| 7 | `create_directory` | Broker owns decoded relative path, mutation-root reference, per-component current/child HANDLEs and temporary path copy/handle chain; created parents are a commit-bearing partial result. | Recursive/nonrecursive, collision/race/reparse tests; real-service post-dispatch disconnect; SCM-stop after committed directory schedule. | Deterministic persistent close-failure and partial-component cleanup schedules; stop before/during recursive component creation and explicit partial-commit matrix. |
| 8 | `get_file_info` | Broker stack `RAYA_REQUEST_CONTEXT` owns pinned root, parent directory chain, final metadata HANDLE and registry active-context reference; metadata result is copied into fixed response buffer. | File/directory/reparse metadata tests; SCM-stop at request-context close boundary. | Inject failures at context begin/metadata query/file-HANDLE close/chain close; add delete/replacement/link-race cases under P2-B. |
| 9 | `read_multiple_files` | Broker owns decoded batch path array and validation buffer, response and per-file buffers; sequential calls use a stack request context per file; stop flag prevents further items and suppresses batch response. | Ordered results, per-item failure isolation, single-root/aggregate bound; SCM-stop during an item request context and response suppression. | Inject failure at every item index and between items; prove zero residual context refs and buffers after mid-batch failure/stop; ensure no response after stop. |
| 10 | `list_directory` | Broker stack `RAYA_REQUEST_CONTEXT` owns pinned directory/root chain and active registry reference; each enumeration page owns entry/name allocations and is freed before the stop barrier; encoded output is in the caller response buffer. | Bounded enumeration, hidden/reparse handling, page cleanup, truncation; SCM-stop at context close boundary. | Inject enumeration/page allocation/free/context close failures and cancellation during page walk; no stable continuation is promised (P2-D v1 contract). |
| 11 | `move_file` | Broker owns decoded source/destination paths, mutation-root reference, source/destination parent HANDLE chains, exact source leaf HANDLE and rename-info allocation; atomic no-replace rename is commit point. | Same-root no-replace/race tests; real-service post-dispatch disconnect; SCM-stop after rename schedule. | Inject source/destination chain and leaf-close failures, response failure and partial acquisition; persistent cleanup owner and unknown caller outcome remain open. |
| 12 | `start_search` filename | Local MCP search execution owns bounded traversal/results and issues Broker `list_directory` requests. | Filters/regex/hidden handling/pagination, 10,000-entry cap; a distinct SCM-stop schedule now enters the real `start_search` handler and blocks its Broker enumeration request. | Elevated rerun pending; deadline/result-buffer fault injection remains open. |
| 13 | `start_search` content | Local MCP search execution owns traversal/results and uses Broker enumeration plus immutable snapshot create/chunk/close; Broker Snapshot Manager owns active snapshot tokens. | Eight-second deadline and snapshot lifecycle tests; a distinct SCM-stop schedule now enters the real `start_search` content handler and blocks its root enumeration request. Snapshot creation has its own separate SCM-stop schedule. | Elevated rerun pending; injected failure between create/chunk/close and token/quota leak proof remain open. |
| 14 | `read_file_tail` | Broker stack `RAYA_REQUEST_CONTEXT` owns pinned parent chain and file HANDLE; temporary source buffer is heap-owned; private snapshot copy and tail offset/response envelope are produced before context close. | UTF-8/empty/line-ending/boundary tests; SCM-stop at request-context close boundary. | Inject allocation/read/private-snapshot/context-close failures and source mutation schedules; ensure no active context reference survives every failure. |

## Shared ownership findings from source trace

### A. Request-context owner must outlive a failed close

`raya_request_context_close` still preserves the active context and registry reference when close fails, but Broker helpers no longer keep the owner on the stack. The four context-owning Broker helper families allocate `RAYA_REQUEST_CONTEXT` on the heap and use `close_request_context_owner`; a failed close transfers that exact object to the registry's deferred-context list under its own SRW lock. `raya_request_context_begin` marks the context active immediately after taking the registry reference and routes partial-acquisition failure through the same close path, so a failed begin can also be transferred rather than lost. `raya_root_registry_close` drains deferred contexts before closing root entries; a failed drain retains the object/reference for a later close attempt.

**Local acceptance:** `--request-context-deferred-cleanup-test` injects four consecutive CloseHandle failures across the initial close and first registry-shutdown drain, verifies the deferred context and registry reference remain owned, then calls registry close again and verifies the handle is invalid, the queue is empty and the active reference count is zero. This is a deterministic local test; the real-service SCM-stop rerun after these changes remains pending.

### B. Mutation HANDLE-chain owners also require a durable failure path

All Broker-owned HANDLE close sites now route through deferred close wrappers, including mutation chains, recursive directory creation, root-registry views/entries, pipe/event/process handles and service-owned handles. `handle-chain.c` owns a fixed-capacity 4,096-slot process queue for either a standalone HANDLE or a full `RAYA_HANDLE_CHAIN` ownership record; transfer resets the caller's stack wrapper only after the queue has accepted the resource. Mutation cleanup helpers preserve the publication commit result independently of deferred resource cleanup. Root-registry shutdown drains this queue before closing registry entries; the service shutdown path also drains it explicitly.

**Local acceptance:** mutation primitive tests inject five consecutive chain-close failures and three standalone-HANDLE failures, verify transfer to the queue, force a failed drain pass, and verify a later drain closes the exact retained resources. Queue saturation is bounded and returns `ERROR_TOO_MANY_OPEN_FILES`; normal service request concurrency is far below the configured slot count, but saturation remains an explicit fail-closed limit to monitor.

### C. Mutation-root release currently does not propagate root-view close failure

`raya_root_registry_release_mutation_root` now transfers the duplicated root view to the same deferred HANDLE queue when close fails, then releases the registry reference because the duplicate is independently owned and no longer borrows the registry's root HANDLE. Temporary root views in workspace-list and request-context acquisition paths use the same deferred close primitive. Root-registry entry handles themselves are retained in the registry on a failed shutdown close and the next close call drains the queue before retrying the registry.

### D. Snapshot Manager has a stronger retained-owner pattern

Snapshot Manager already retains retired entries, quota, private-directory and provider ownership after close failure, and supports authorized close/reaper/shutdown retry. Existing tests cover one-shot deterministic close failures and successful retry. Extend its fault matrix to persistent failures and bounded shutdown/reaper retry policy; do not regress the retained-owner behavior.

## Accepted SCM-stop evidence boundary (2026-12-01)

The user supplied a successful Elevated full framed run with all nine real-service stop schedules:
- `file_write`
- `create_directory`
- `move_file`
- `snapshot` (chunk-response path)
- `read_tail`
- `get_file_info`
- `list_directory`
- `read_multiple_files`
- `create_snapshot`

The same run ended with `BROKER_V2_BINARY_FRAMED_PROTOCOL_ACCEPTANCE_PASS` and `CLEANUP_VERIFIED service=absent brokerProcesses=0 fixture=absent renamedFixture=absent image=absent buildOutputs=absent`.

This is the previously Elevated-accepted baseline, not the latest source after deferred-cleanup changes. The new staging runner now adds four distinct service-stop schedules: `file_write_chunk` finalization, `workspace_list` orchestration, filename search orchestration and content search during snapshot creation. The request-context test barrier now matches the exact public operation family, so these schedules do not accidentally pause unrelated requests. `workspace_roots` returns configured identifiers only and owns no per-request filesystem HANDLE or heap resource; its authenticated framed request remains covered by the baseline protocol acceptance. The new schedules are locally syntax/build checked but require a fresh Elevated run before acceptance.

## New local implementation and validation (2026-12-01; Elevated rerun pending)

- Broker request contexts are heap-owned and can transfer to the Root Registry deferred-context list; `raya_root_registry_close` drains the list and preserves the registry/reference if a drain pass fails.
- A 4,096-slot bounded process queue retains standalone HANDLEs and HANDLE chains after persistent close failure. All Broker-owned HANDLE close sites use deferred close wrappers. The service loop opportunistically drains deferred handles and request contexts after each request; Root Registry and service shutdown also drain both queues.
- Deterministic local tests cover persistent close failures for a request context, a HANDLE chain and a standalone HANDLE, including one failed drain followed by a successful retry.
- New service-stop schedules cover `file_write_chunk`, `workspace_list`, `start_search` filename and `start_search` content. Their fixtures use the existing exact-name cleanup classifier and operation-matched request barrier.
- Local results: MSVC `/W4 /WX` PASS; `MUTATION_OPS_ACCEPTANCE_PASS`; `REQUEST_CONTEXT_DEFERRED_CLEANUP_ACCEPTANCE_PASS`; `IO_CANCEL_ACCEPTANCE PASS failures=0`; `SNAPSHOT_MANAGER_ACCEPTANCE_PASS failures=0`; Node and PowerShell syntax checks PASS; `git diff --check` PASS.

## Next implementation order

1. Run the updated full framed acceptance in Elevated PowerShell and verify all new stop schedules plus final cleanup.
2. Reconcile P2-B hard-link/concurrent-writer and same-HANDLE evidence against the 14-mode operation matrix; close only where shared primitive proof is sufficient and document remaining limits.
3. Finish P2-C outcome/reconciliation matrix, P2-E binary/cross-root contracts, P2-F provider/edit non-goals, and P2-G crash/reboot/power-loss limits with explicit owner decisions.
4. Run full package/native verification and update all Phase 2 closeout documents. Do not start Phase 3.

Phase 2 remains IN PROGRESS; P2-A remains OPEN pending the new Elevated run and remaining per-mode reconciliation; Phase 3 remains NOT STARTED; Production remains NO-GO. No commit, push, merge, PR update, release or original-checkout modification is authorized or performed.

## Final P2-A acceptance addendum — 2026-12-01

The owner supplied the successful Elevated `run-framed-acceptance.ps1` output after the deferred-cleanup and expanded SCM-stop changes. The run includes:
- `REQUEST_CONTEXT_DEFERRED_CLEANUP_ACCEPTANCE_PASS`, `IO_CANCEL_ACCEPTANCE PASS failures=0`, `MUTATION_OPS_ACCEPTANCE_PASS`, and `BROKER_V2_BINARY_FRAMED_PROTOCOL_ACCEPTANCE_PASS`.
- Real-service SCM-stop PASS for all 13 operation families represented by the runner: `file_write`, `file_write_chunk`, `create_directory`, `move_file`, snapshot/chunk response, snapshot creation, tail read, metadata, directory listing, batch read, workspace listing, filename search and content search.
- Bounded live enumeration, upload ordering/session cleanup/expiry/abort/32 MiB cap, search filters and scan/deadline limits, snapshot immutability/session binding/quota cleanup, forced-termination orphan cleanup and final `CLEANUP_VERIFIED service=absent brokerProcesses=0 fixture=absent renamedFixture=absent image=absent buildOutputs=absent`.

The fourteenth public mode, `workspace_roots`, returns configured root identifiers and has no per-request filesystem HANDLE/heap resource; it is covered by authenticated framed-protocol acceptance. The 14-mode matrix is a public API map, not 14 separate native operation IDs or an assertion that every combinatorial failure interleaving was tested independently.

The implementation now retains heap-owned request contexts on a Root Registry deferred-context list after persistent close failure and retains standalone HANDLEs/HANDLE chains in a bounded 4,096-slot deferred queue. Local deterministic tests exercise repeated close failures, failed drain and successful retry. The service loop and shutdown paths drain these owners. Queue saturation remains bounded and fail-closed. No claim is made that an already-running synchronous kernel filesystem syscall can be interrupted.

**P2-A is ACCEPTED/CLOSED** for this explicit MVP boundary. This does not claim exhaustive proof of every conceivable fault schedule, unbounded resource retention safety, stable directory snapshots, or Production readiness. The per-row "Remaining P2-A gap" notes above record conservative coverage caveats; they do not reopen the agreed bounded Phase 2 exit gate.

Phase 2 is ACCEPTED/CLOSED within scope. Phase 3 remains NOT STARTED and requires separate explicit owner authorization. Production remains NO-GO. No commit, push, merge, PR update, release, deployment or original-checkout modification was performed.
