# Phase 1 filesystem operation acceptance matrix

Date: 2026-11-30

## Binding Phase 1 MVP disposition — 2026-11-30

The Phase 1 closeout target is the **opt-in isolated Windows NTFS MVP**, not Production acceptance. Keep the 15-row Production status vocabulary below unchanged: every row remains Partial or Blocked until its stronger production-equivalent gate is met. This section adds a separate MVP disposition so that production-hardening work does not make the Phase 1 staging deliverable unbounded.

| Operation/mode | Phase 1 MVP disposition and enforced contract |
|---|---|
| workspace_roots | Enabled: authenticated configured root IDs only; do not reveal absolute paths. |
| workspace_list, list_directory | Enabled: bounded first page with truncation indication; enumeration is not a snapshot and no stable continuation token is promised. |
| file_read, read_file_tail | Enabled: UTF-8 contract and documented 256 KiB response bound; binary semantics are deferred. |
| file_read_chunk | Enabled: immutable Broker snapshot/session semantics and existing byte/expiry quotas; no cross-session reuse. |
| file_write | Enabled: create-if-absent only, max 256 KiB, atomic no-replace publication; overwrite is unsupported. |
| file_write_chunk | Enabled with the existing 32 MiB cap and bounded upload session; after dispatch, disconnect may leave commit outcome unknown. No blind retry. |
| create_directory | Enabled: bounded recursive creation; partial parent creation and post-dispatch disconnect outcome are explicitly reported/documented. |
| get_file_info | Enabled: metadata only; final reparse points are inspected without following their targets. |
| read_multiple_files | Enabled with the existing single-configured-root restriction and 1 MiB aggregate bound; sequential results are not a cross-file snapshot. |
| move_file | Enabled: same-root no-replace rename only; after dispatch, disconnect can make the caller's outcome unknown. |
| start_search filename/content | Enabled only with current hard caps/deadlines (10,000-entry filename scan; eight-second content-search deadline); results are bounded/non-snapshot. |
| edit_block | **Disabled / Blocked in Broker mode**. Must fail closed; no path-based write fallback. |

**Phase 1 blockers:** (1) execute the same-SID, different-real-Windows-logon-session acceptance: both sessions must authenticate, while session A's snapshot token must be rejected for read/close in session B and resources remain isolated; (2) reconcile positive/negative/resource-bound evidence for each of the 14 enabled MVP modes against the bounded contracts below, with race/failure coverage by shared primitive family rather than exhaustive combinatorial schedules; (3) pass relevant native build/tests, npm test, npm run lint, npm run verify:modular, npm audit, and git diff --check on the final staging tree; (4) resolve any Critical/High security or data-integrity finding and record all accepted constraints. Malformed `client.policy` service-start rejection/restoration, TokenSessionId query-failure injection, focused Elevated roots.policy/service acceptance and cleanup have since passed in the user's 2026-11-30 Elevated runs. ADR-0002 requires same-SID sessions to be accepted with isolated runtime resources; a second session must not be denied merely because its Session ID differs.

**Accepted MVP constraints:** NTFS only; no binary content promise; no overwrite; bounded first-page/non-snapshot enumeration; single-root sequential batch read; bounded searches; mutations are not cancelled once native dispatch begins and can return commitState=unknown after disconnect. These are acceptable only while enforced, surfaced honestly and covered by the existing operation-specific tests.

### Phase 1 MVP operation evidence reconciliation — 2026-11-30

This table is the MVP evidence view, separate from the 15-row Production acceptance status below. `Evidence present` means the current or superseding Elevated/local runs exercised the stated bounded contract; it does not mean Production acceptance or exhaustive Broker-internal cancellation proof.

| Enabled MVP mode | Latest evidence | MVP disposition |
|---|---|---|
| `workspace_roots` | Authenticated framed request returns exactly two configured root IDs; unknown root rejected; caller identity is sourced from the named-pipe token | Evidence present; same-SID second-Windows-session gate still open |
| `workspace_list` | Prior Elevated tool-level acceptance passed; latest full run invoked `workspace_list` successfully | Evidence present; keep bounded first-page/non-snapshot contract |
| `list_directory` | Root/nested enumeration, hidden entries, reparse reporting/non-traversal, inaccessible child handling, maxEntries/truncation and cancellation-boundary tests | Evidence present; no stable continuation promise |
| `file_read` | MCP-to-Broker read exercised; UTF-8/size and path/root confinement checks in the focused suites | Evidence present; UTF-8-only, 256 KiB response bound |
| `read_file_tail` | Empty, CRLF/LF, exact response boundary, over-bound truncation and UTF-8 multibyte boundary tests | Evidence present; UTF-8-only, 256 KiB response bound |
| `file_read_chunk` | Authenticated CREATE/READ/CLOSE; immutable bytes after source mutation; offset/EOF/range checks; HTTP-session snapshot isolation and cleanup; forced-termination orphan recovery | Evidence present; real Windows logon-session isolation still open |
| `file_write` | Atomic create-if-absent, no-overwrite, empty/max payload, concurrent exclusive-write race, hardlink/reparse rejection; real-service post-dispatch disconnect commit observed | Evidence present; post-dispatch caller outcome remains `unknown` |
| `file_write_chunk` | Ordered upload, session cleanup, expiry, abort and 32 MiB cap; real HTTP disconnect and upload-session cleanup tests | Evidence present; post-dispatch commit race remains indeterminate |
| `create_directory` | Recursive/nonrecursive behavior, collision/race/reparse tests; real-service disconnect confirmed committed directory while caller outcome remained `unknown` | Evidence present; partial parent creation is documented |
| `get_file_info` | File/directory/reparse metadata tests; final reparse point inspected without following | Evidence present; metadata-only contract |
| `read_multiple_files` | Ordered UTF-8, empty/missing-file isolation, mixed-root rejection, exact 1 MiB aggregate boundary and oversize rejection | Evidence present; single-root sequential, not cross-file snapshot |
| `move_file` | Same-root no-replace rename, conflict, hardlink/reparse and concurrent race tests; real-service disconnect confirmed commit while caller outcome remained `unknown` | Evidence present; post-dispatch caller outcome remains `unknown` |
| `start_search` filename | Filters, hidden handling, regex, pagination, 10,000-entry traversal cap (`truncated=true`) | Evidence present; bounded/non-snapshot |
| `start_search` content | Snapshot-backed search, oversized-file skip, cancellation-boundary checks, eight-second deadline (`truncated=true`) | Evidence present; bounded/non-snapshot |

`edit_block` is not an enabled MVP mode and remains Blocked/fail-closed. Across these rows, the latest full Elevated runner ended with `BROKER_V2_BINARY_FRAMED_PROTOCOL_ACCEPTANCE_PASS` and verified disposable cleanup. Real-service disconnect tests covered the three atomic mutation modes. Local native build, mutation primitive tests, npm test/lint, modular verification, dependency audit and diff check passed. The one remaining mandatory Phase 1 acceptance gate is actual same-SID isolation across two distinct interactive Windows logon sessions, including rejection of session A's snapshot token for both read and close in session B while both sessions authenticate successfully.


**Phase 2 / hardening:** per-operation Broker-internal cancellation/reaper and exhaustive failure schedules; stable continuation/snapshot listing; cross-root batch; binary semantics; overwrite and identity-conditional edit; non-NTFS provider matrix; exhaustive ReplaceFileW fault injection, backup/rollback and 1177 recovery/promotion; OS crash/reboot and power-loss durability. No roots.policy update transaction is exposed in the Phase 1 MVP; policy is provisioned once through verified no-replace initial publication and remains immutable while installed.

**Phase 7/8:** production ACL/trust policy, elevated product provisioner/installer, clean-machine setup, mandatory production dispatcher, signing and release/deployment acceptance. None is implied by Phase 1 closeout. No Production row is promoted by this MVP disposition.

Latest Priority 9 evidence (2026-11-30): P9-A service lifecycle and P9-B roots.policy v2 have passed focused Elevated disposable staging acceptance. The roots.policy v2 run verified duplicate physical HANDLE rejection, positive service startup, fail-closed startup on a tampered File ID (Stopped; Win32 error 5 / ERROR_ACCESS_DENIED), restored-policy startup, and cleanup. This does not promote any of the 15 production operation rows to Accepted. Trusted provisioner, atomic publication/rollback, two-real-session isolation, production service lifecycle/provisioning, dispatcher enforcement, and operation-specific cross-cutting gates remain open. Phase 1 remains IN PROGRESS / NOT ACCEPTED; Production remains NO-GO.

Status vocabulary:
- **Research slice exists**: a test-only native primitive or operation contract exists; it is not Production acceptance.
- **Partial**: only a subset of the production operation's behavior is represented.
- **Not started**: no accepted native operation contract/implementation exists.

No operation is Production-accepted by this matrix. All 15 registered production filesystem operations/modes remain NOT ACCEPTED.

| # | Production operation/mode | Current native research evidence | Status | Required acceptance work |
|---:|---|---|---|---|
| 1 | workspace_roots | Integrated test-only Broker authenticates the real named-pipe peer, loads client SID/session and root IDs from independently pinned service-owned config, validates protected root HANDLEs, and returns exactly the configured root IDs over binary frames; two-root positive and invalid-policy startup acceptance passed | Partial | Complete policy-approved display metadata/production response contract, integrate the authenticated Broker path into Local MCP dispatch only after all operations pass, and run per-operation authorization/resource/cancellation/cleanup acceptance |
| 2 | workspace_list | 2026-11-29 Broker-mode Local MCP workspace_list now routes through listDirectoryViaBroker for each configured root, returns a bounded first page (500 entries), per-root errors and truncation; 2026-11-29 Elevated tool-level acceptance passed for workspace_list; underlying Broker traversal tests cover identity-verified roots, reparse non-following and enumeration limits | Partial | Stable continuation token and pagination across concurrent mutation; per-root metadata and production service/root-policy acceptance remain open |
| 3 | file_read | 2026-11-29 Broker-mode Local MCP file_read now dispatches a one-file read_multiple_files request, returns UTF-8 content and enforces the 256 KiB cap; Broker batch tests cover per-file status and bounds. End-to-end file_read tool acceptance passed in the 2026-11-29 full Elevated runner, alongside workspace_list tool-level Broker dispatch | Partial | Finalize UTF-8/binary semantics and response contract; real-service race/failure/cancellation acceptance and production root-policy/dispatcher gate remain open |
| 4 | file_read_chunk | Elevated Snapshot acceptance passed. Direct MCP cancellation now uses a .NET NamedPipeServerStream in Message mode, verifies operation 7 is still pending before notifications/cancel, and passed 7 checks. The HTTP disconnect suite uses a Message-mode pipe with valid framed responses and ACKs; it verifies cancellation while the native client is inside READ_SNAPSHOT_CHUNK and that CLOSE_READ_SNAPSHOT cleanup is attempted; 52 checks passed | Partial | Broker service-side cancellation/cleanup, cross-request file identity continuity under concurrent mutation, production service/pipe/root-policy lifecycle and complete Windows CI acceptance remain open |
| 5 | file_write | 2026-11-29 Elevated isolated Broker/MCP acceptance passed atomic create-if-absent publication; native tests cover overwrite rejection, recursive parents, races, cleanup and service-owned orphan recovery. Local MCP rejects already-cancelled requests before dispatch | Partial | In-flight atomic publication is not interruptible; cancellation after dispatch can leave an indeterminate committed/not-committed result. Prove real-service outcome/cleanup semantics and production dispatcher/lifecycle acceptance; overwrite remains unsupported |
| 6 | file_write_chunk | 2026-11-29 Elevated STDIO acceptance passed ordered chunks, session cleanup, expiry, abort and 32 MiB cap. Final Broker publication now combines the MCP request signal with the upload-session controller; real Local MCP HTTP fake-pipe acceptance verifies disconnect closes the native client and removes the upload session | Partial | Real-service cancellation racing atomic publication can have an indeterminate commit result; verify Broker-side cleanup, retry/reconciliation semantics, HTTP concurrency/fault stress and production dispatcher integration |
| 7 | create_directory | 2026-11-29 Elevated isolated Broker mutation acceptance passed recursive creation, collisions and race tests. Local MCP rejects an already-cancelled request before Broker dispatch | Partial | In-flight recursive creation is not interruptible and may have completed before disconnect; prove service-side completion/cleanup and production dispatcher/root-policy acceptance |
| 8 | get_file_info | Broker metadata opens the final entry through a pinned parent HANDLE with FILE_OPEN_REPARSE_POINT, including final reparse points without following targets. Elevated tests cover regular file, nested directory and junction metadata; Broker client forwards MCP cancellation, and the real Local MCP HTTP fake-pipe test verifies a cancelled metadata request closes its native client promptly | Partial | Deletion/link-race behavior, unsupported-object cases, real Broker service cancellation cleanup and production response/dispatcher acceptance remain open |
| 9 | read_multiple_files | Elevated tests cover ordered UTF-8 including a four-byte character, empty file, missing-file isolation, mixed-root rejection, exact 1 MiB aggregate boundary and oversize rejection. Broker client now forwards MCP cancellation; real Local MCP HTTP acceptance verifies a cancelled batch read closes the native client promptly | Partial | Batch remains single-configured-root only; real-service cancellation cleanup, failure injection, concurrent resource cleanup and production dispatcher acceptance remain open |
| 10 | list_directory | Broker traversal reports bounded inaccessible-directory errors and continues other branches; Elevated tests cover nested entries, hidden filtering, reparse non-traversal, maxEntries and denied child directories. Local MCP list_directory now propagates MCP/HTTP cancellation through Broker enumeration; HTTP acceptance verifies session-close cancellation | Partial | Listings are not snapshots and lack stable continuation under concurrent mutation; real-service cancellation cleanup and production mutation/dispatcher acceptance remain open |
| 11 | move_file | 2026-11-29 Elevated isolated Broker acceptance passed same-root no-replace rename, destination conflict, hard-link rejection and concurrent move races. Local MCP rejects already-cancelled requests before Broker dispatch | Partial | In-flight rename is atomic but not interruptible; cancellation after dispatch can make the outcome indeterminate. Prove service-side result/cleanup and production dispatcher acceptance |
| 12 | edit_block | Broker mode explicitly fails closed; Elevated MCP acceptance confirms rejection and source remains unchanged. No identity-conditional atomic replacement primitive is established | Blocked / Not started | Keep existing-file edit unsupported unless a filesystem/provider-specific identity-conditional commit primitive is proven or a weaker contract is explicitly approved; never fall back to path-based writes |
| 13 | start_search filename mode | Elevated STDIO acceptance passed filename filters, hidden handling, regex and pagination through Broker traversal. The 52-check HTTP suite verifies a live filename-search LIST_DIRECTORY request is cancelled on Local MCP server shutdown using the Message-mode pipe. Latest Elevated real-service stress enforced the 10,000-entry cap across bounded pages: scanned=10000, elapsedMs=308, truncated=true | Partial | Broker service-side cancellation/cleanup, filename-search deadline behavior under large scans, resource/failure stress beyond the entry cap, and production dispatcher/service lifecycle acceptance remain open |
| 14 | start_search content mode | Broker content search uses bounded directory enumeration and Broker snapshot reads, reports inaccessible-directory errors and oversized-file skips; MCP cancellation propagates through traversal and content reads. The 52-check HTTP suite verifies disconnect during an in-flight READ_SNAPSHOT_CHUNK and observes CLOSE_READ_SNAPSHOT cleanup against a message-mode fake Broker; this is Local MCP/native-client protocol coverage, not Broker service-side cancellation. Latest Elevated real-service stress passed the eight-second content-search deadline under snapshot-read load: scanned=85, elapsedMs=8080, truncated=true | Partial | Broker service-side cancellation/cleanup, operation-specific failure/race stress, production dispatcher/service lifecycle acceptance and applicable provider coverage remain open |
| 15 | read_file_tail | Elevated direct Broker/MCP tests cover empty files, CRLF/LF, exact 256 KiB response boundary, one byte over and suffix starting inside a four-byte UTF-8 character. Broker client forwards MCP cancellation, and the real Local MCP HTTP fake-pipe test verifies a cancelled tail request closes its native client promptly | Partial | Real Broker service cancellation/cleanup, mutation semantics and production dispatcher acceptance remain open |

## Cross-cutting gates for every operation

1. **Caller identity**: authenticate the local client/session before root selection or data access. Bind request identity to the configured client identity; do not trust request-supplied identity.
2. **Root authorization**: the integrated test-only Broker now joins the actual service identity, independently pinned service-owned client/root configuration, named-pipe peer PID/token/session authentication, protected root HANDLE validation and secure registry initialization in one process. Elevated acceptance covers the framed read/root-list slice and trusted two-root policy startup. This is not yet a production Local MCP dispatcher integration and does not automatically accept other operations; each operation still needs its own authorization and same-HANDLE acceptance. Root paths remain trusted service configuration, never request data.
3. **Handle-relative resolution**: every component opens relative to the preceding pinned directory HANDLE; use no-follow/reparse protections and validate the returned HANDLE.
4. **Object identity**: validate type, reparse state, deletion state, size and link policy on the same HANDLE used for each operation. ADR-0001 fixes the architecture as service-owned protected roots, client read-only access, Broker-mediated writes and service-private read snapshots; isolated restricted-token tests deny client writes and hard-link creation into the protected root. A source link-count check remains admission-only and must not be treated as durable; each operation still needs evidence that its object-identity and snapshot/publication contract is upheld.
5. **Concurrency and mutation**: specify behavior when another process creates, deletes, renames or changes a file during the operation. Directory enumeration is not a snapshot.
6. **Resource bounds**: cap path length, depth, entries, file count, bytes, frame count, active operations, deadlines and cancellation/reaper backlog.
7. **Failure cleanup**: every temporary file, upload session, HANDLE, event, OVERLAPPED, pipe and request reference has one owner and exactly-once cleanup after terminal completion.
8. **Protocol**: validate operation-specific fields before filesystem access; never expose raw OS paths or sensitive errors to unauthenticated callers; enforce frame sequencing, ACK matching and request-wide deadlines.
9. **Verification**: native unit tests, real Windows filesystem/pipe integration tests, race/negative tests, CI on supported Windows versions, and an explicit evidence record per operation.

## Acceptance rule

An operation can move from NOT ACCEPTED only when its exact production semantics are represented by a native request/response contract and the implementation passes:
- positive behavior tests;
- invalid input and authorization tests;
- same-HANDLE identity tests;
- concurrent replacement/reparse/link race tests;
- timeout/cancellation/disconnect tests;
- resource-cap and failure-cleanup tests;
- Windows CI on the supported platform matrix.

This matrix does not authorize Production integration. PR #19 and PR #20 remain Draft until the full Phase 1 gate is met.

## 2026-11-27 evidence update

- workspace_roots remains **Partial**: the rootless WORKSPACE_ROOTS request and bounded rootId-only response now exist in the native protocol/registry test harness. The message-mode pipe harness sends the request and receives the response through RESPONSE_HEADER/DATA/END with ACKs. It returns stable IDs only, not absolute paths. It is not authenticated, does not validate root owner/DACL, and is not wired to production ROOTS or a UI.
- file_read has a test-only end-to-end synchronous message-pipe vertical slice. The full production async frame transport and caller authorization are not integrated.
- The overlapped message ACK prototype now has a focused TX/RX path: normal header ACK read, DATA ACK timeout, heap-reaper handoff, and terminal completion cleanup. The reaper now waits with GetOverlappedResult(..., TRUE) before freeing pending resources. This remains a per-timeout thread prototype.
- Local test counts: root registry/request contexts 72; REQUEST/ERROR contracts 69; message-mode frame transport 123; overlapped message-mode ACK/deadline/reaper 84. All thirteen native test commands passed locally on Windows x64/MSVC.
- Current PR #20 head at time of this note is 4e53bf6231719db35449a965893a8c393ee4886b. CI run #69 (45980705461) is still in progress for preceding code head 4aae5b6348d8f8d3e18346296899da57d542ee9b; docs-only head may have a separate CI run.
- No operation has crossed the Production acceptance rule. All 15 registered production operations/modes remain NOT ACCEPTED; Phase 1 remains IN PROGRESS / NOT ACCEPTED.

- workspace_list now has a test-only aggregate adapter: independent identity-verified HANDLE view per root; bounded first page (up to 64 entries per root); rootId and relative names only; per-root failures normalized and isolated; active registry reference prevents shutdown during enumeration. Truncation is reported, but no continuation/session token exists.
- Root registry/workspace_list suite now passes 83 assertions. This extends workspace_list to Partial evidence only; it is not production protocol dispatch or acceptance.
- Cross-cutting root security now has a native test-only validator for owner SID and exact protected DACL on the already-open HANDLE; secure registry init fails atomically on a bad root. 31 local assertions cover valid and adversarial descriptors. This is Partial evidence only: actual service identity verification, trusted client.policy loading and pipe peer token/session binding are not integrated.
## 2026-11-27 superseding root-security and workspace-list evidence

- Root owner/DACL validator now has 31 native assertions, including a restricted-token integration check: inherited child-file read succeeds, file write is denied, the client can create an unrelated file in a separate writable directory, and hard-link creation into the protected root is denied with the original file remaining single-link.
- This still does not bind the configured client SID to the OS-authenticated pipe peer. The test uses a synthetic service/client SID policy fixture; actual service token, client PID/token/session, and client.policy integration remain open.
- workspace_list now has independent per-root HANDLE views, identity checks, bounded first pages, per-root failure isolation and truncation indication. The missing continuation/session semantics and concurrent mutation policy remain acceptance blockers.
- No production filesystem operation is accepted. Phase 1 remains IN PROGRESS / NOT ACCEPTED; Production remains NO-GO.
- Identity evidence cross-reference: PR #19's isolated service probe verifies its service SID in the actual service token, obtains the OS-reported named-pipe peer PID and PID session, then impersonates the named-pipe client and compares TokenUser/TokenSessionId against its configured policy and the PID session. Its exact authenticate_client function now has a non-elevated local-pipe test (9 checks). PR #17 separately verifies the OS-reported named-pipe peer PID against an owned child process and compares both process tokens/sessions. These remain separate test probes, not one integrated authorization path; the PR #19 service-level change still needs a fresh elevated end-to-end run.
- Review note: PR #19 currently reads client.policy from the pinned workspace root before the final exact root-DACL validation. Although the later validation rejects a broad/unknown DACL before serving requests, the policy source is not yet an independently trusted service configuration. Resolve this trust chain before any production use.

## 2026-11-28 ÃƒÆ’Ã†â€™Ãƒâ€ Ã¢â‚¬â„¢ÃƒÆ’Ã¢â‚¬Â ÃƒÂ¢Ã¢â€šÂ¬Ã¢â€žÂ¢ÃƒÆ’Ã†â€™ÃƒÂ¢Ã¢â€šÂ¬Ã…Â¡ÃƒÆ’Ã¢â‚¬Å¡Ãƒâ€šÃ‚Â¢ÃƒÆ’Ã†â€™Ãƒâ€ Ã¢â‚¬â„¢ÃƒÆ’Ã¢â‚¬Å¡Ãƒâ€šÃ‚Â¢ÃƒÆ’Ã†â€™Ãƒâ€šÃ‚Â¢ÃƒÆ’Ã‚Â¢ÃƒÂ¢Ã¢â€šÂ¬Ã…Â¡Ãƒâ€šÃ‚Â¬ÃƒÆ’Ã¢â‚¬Â¦Ãƒâ€šÃ‚Â¡ÃƒÆ’Ã†â€™ÃƒÂ¢Ã¢â€šÂ¬Ã…Â¡ÃƒÆ’Ã¢â‚¬Å¡Ãƒâ€šÃ‚Â¬ÃƒÆ’Ã†â€™Ãƒâ€ Ã¢â‚¬â„¢ÃƒÆ’Ã¢â‚¬Å¡Ãƒâ€šÃ‚Â¢ÃƒÆ’Ã†â€™Ãƒâ€šÃ‚Â¢ÃƒÆ’Ã‚Â¢ÃƒÂ¢Ã¢â‚¬Å¡Ã‚Â¬Ãƒâ€¦Ã‚Â¡ÃƒÆ’Ã¢â‚¬Å¡Ãƒâ€šÃ‚Â¬ÃƒÆ’Ã†â€™ÃƒÂ¢Ã¢â€šÂ¬Ã…Â¡ÃƒÆ’Ã¢â‚¬Å¡Ãƒâ€šÃ‚Â accepted architecture decision (implementation pending)

ADR-0001 supersedes the earlier open architecture choice about same-user writable roots. The accepted model is service-owned protected roots with client read-only access and Broker-mediated writes. The independent service-owned configuration directory is the only source of client SID/session and root ID/path policy. The authenticated pipe token/session must be bound to that policy before any registry operation. Read responses must be copied to a random-name service-private snapshot and returned from the validated snapshot HANDLE; source `NumberOfLinks == 1` is admission-only and must never be treated as a durable invariant. Write operations must publish service-owned temporary files with operation-specific atomic semantics.

This decision does not change any operation's acceptance status. The existing PR #19 service probe and PR #20 operation harness are still separate; no operation is accepted end-to-end. The first integration gate is a single Broker process that authenticates the real pipe peer, initializes the trusted multi-root registry from protected service configuration, and dispatches the existing framed READ_FILE / WORKSPACE_ROOTS operations without a path-based fallback. All unsupported operations must return structured fail-closed errors.


## 2026-11-28 ÃƒÆ’Ã†â€™Ãƒâ€ Ã¢â‚¬â„¢ÃƒÆ’Ã¢â‚¬Â ÃƒÂ¢Ã¢â€šÂ¬Ã¢â€žÂ¢ÃƒÆ’Ã†â€™ÃƒÂ¢Ã¢â€šÂ¬Ã…Â¡ÃƒÆ’Ã¢â‚¬Å¡Ãƒâ€šÃ‚Â¢ÃƒÆ’Ã†â€™Ãƒâ€ Ã¢â‚¬â„¢ÃƒÆ’Ã¢â‚¬Å¡Ãƒâ€šÃ‚Â¢ÃƒÆ’Ã†â€™Ãƒâ€šÃ‚Â¢ÃƒÆ’Ã‚Â¢ÃƒÂ¢Ã¢â€šÂ¬Ã…Â¡Ãƒâ€šÃ‚Â¬ÃƒÆ’Ã¢â‚¬Â¦Ãƒâ€šÃ‚Â¡ÃƒÆ’Ã†â€™ÃƒÂ¢Ã¢â€šÂ¬Ã…Â¡ÃƒÆ’Ã¢â‚¬Å¡Ãƒâ€šÃ‚Â¬ÃƒÆ’Ã†â€™Ãƒâ€ Ã¢â‚¬â„¢ÃƒÆ’Ã¢â‚¬Å¡Ãƒâ€šÃ‚Â¢ÃƒÆ’Ã†â€™Ãƒâ€šÃ‚Â¢ÃƒÆ’Ã‚Â¢ÃƒÂ¢Ã¢â‚¬Å¡Ã‚Â¬Ãƒâ€¦Ã‚Â¡ÃƒÆ’Ã¢â‚¬Å¡Ãƒâ€šÃ‚Â¬ÃƒÆ’Ã†â€™ÃƒÂ¢Ã¢â€šÂ¬Ã…Â¡ÃƒÆ’Ã¢â‚¬Å¡Ãƒâ€šÃ‚Â integrated Broker read slice status

A new test-only service copy under `.native-probe/broker-v2-integrated-read` now calls `raya_root_registry_init_secure_handles` with the root HANDLE already pinned and validated by the service. Its `READ fixture` request authenticates the real named-pipe peer, begins a request-scoped registry context for `fixture/payload.txt`, reads from the same validated file HANDLE, copies the bytes to the private service snapshot, and returns bytes read from the validated snapshot HANDLE. The new service build passed MSVC `/W4 /WX`. The new focused pinned-HANDLE registry suite passed 10/10 assertions.

Elevated end-to-end acceptance is still PENDING because the current tool session is not elevated. This slice still uses one compile-time fixture root and a legacy text request; it does not yet integrate the PR #20 framed transport, dynamic multi-root service configuration, or any other filesystem operation. Therefore `file_read` remains Partial and no production operation changes status. The standalone peer-auth and I/O-cancellation tests were intentionally removed from this new acceptance runner to avoid repeating unchanged successful tests; peer authentication is still exercised through the integrated read request itself.

## 2026-11-28 integrated Broker read acceptance update

- The isolated `.native-probe/broker-v2-integrated-read` service now dispatches `READ_FILE`, `READ_FILE_CHUNK`, `READ_FILE_TAIL`, `GET_FILE_INFO`, and rootless `WORKSPACE_ROOTS` through the framed protocol. This remains a test-only service vertical slice, not production Local MCP integration.
- Elevated Windows acceptance passed after correcting the metadata test to allow benign regular-file attributes (observed `0x00002020`, ARCHIVE plus NOT_CONTENT_INDEXED) while continuing to reject DIRECTORY and REPARSE_POINT. The test verified 48-byte metadata response, exact file size (54), one link, and zero flags.
- User-run elevated output ended with `BROKER_V2_BINARY_FRAMED_PROTOCOL_ACCEPTANCE_PASS` and `CLEANUP_VERIFIED service=absent brokerProcesses=0 fixture=absent renamedFixture=absent image=absent buildOutputs=absent`.
- The acceptance runner also passed configured-root reads, second-root reads, bounded chunk read, bounded byte-tail read, unknown-root rejection, unsupported-operation ERROR framing, and exact two-ID WORKSPACE_ROOTS response.
- The earlier metadata failure was a test expectation defect: it required `FILE_ATTRIBUTE_NORMAL`, while the real file reported valid benign attributes `0x00002020`. No Broker metadata encoding change was needed for this correction; only the test's attribute predicate and failure diagnostics changed.
- `GET_FILE_INFO` passed only in this isolated regular-file framed test vertical slice; this is not full operation acceptance. Directory/reparse semantics, production response mapping, dispatcher integration, and full operation-level race/lifecycle acceptance remain open. `READ_FILE_TAIL` is still a bounded byte suffix, not the production line/UTF-8 tail contract. `READ_FILE_CHUNK` still lacks Local MCP response mapping and cross-request continuity semantics.
- Local `npm run lint`, `npm test`, MSVC build, and `git diff --check` passed during this correction cycle. No changes were pushed to GitHub or integrated into Production.

## 2026-11-29 ÃƒÆ’Ã†â€™Ãƒâ€ Ã¢â‚¬â„¢ÃƒÆ’Ã¢â‚¬Å¡Ãƒâ€šÃ‚Â¢ÃƒÆ’Ã†â€™Ãƒâ€šÃ‚Â¢ÃƒÆ’Ã‚Â¢ÃƒÂ¢Ã¢â‚¬Å¡Ã‚Â¬Ãƒâ€¦Ã‚Â¡ÃƒÆ’Ã¢â‚¬Å¡Ãƒâ€šÃ‚Â¬ÃƒÆ’Ã†â€™Ãƒâ€šÃ‚Â¢ÃƒÆ’Ã‚Â¢ÃƒÂ¢Ã¢â€šÂ¬Ã…Â¡Ãƒâ€šÃ‚Â¬ÃƒÆ’Ã¢â‚¬Å¡Ãƒâ€šÃ‚Â elevated Broker/MCP and Snapshot acceptance update

- The updated elevated runner completed successfully with BROKER_V2_BINARY_FRAMED_PROTOCOL_ACCEPTANCE_PASS and CLEANUP_VERIFIED service=absent brokerProcesses=0 fixture=absent renamedFixture=absent image=absent buildOutputs=absent.
- Actual virtual-service-account snapshot directory owner and protected DACL passed inspection. Two simultaneously authenticated HTTP sessions retained isolated snapshot ownership; cross-session snapshot-ID reuse was rejected. HTTP DELETE closed session A's active Broker snapshot and released its per-client quota. Each HTTP session retained its own captured bytes across source mutation and closed at EOF.
- Forced termination of the Broker process released the delete-on-close snapshot directory and backing handles.
- STDIO/MCP acceptance passed immutable snapshot continuity, exact session/path binding, bounded chunk and final-chunk semantics, EOF and beyond-EOF behavior, and out-of-root rejection before IPC.
- read_file_tail passed direct Broker-client and MCP checks for line semantics, LF/CRLF, totalBytes, truncatedAtStart, and a suffix beginning within a four-byte UTF-8 character without emitting a replacement character.
- get_file_info passed direct Broker-client and MCP regular-file metadata checks. Directory/reparse semantics remain unaccepted.
- read_multiple_files passed ordered UTF-8 reads, per-file missing-file error isolation, the 20-path cap, 256 KiB per-file cap, 1 MiB aggregate cap, and resource-limit error mapping.
- list_directory passed configured-root listing through the authenticated Broker and MCP adapter. This does not yet cover the full nested/reparse/hidden/truncation matrix.
- Historical note: at the end of worklist item 4, filename search was deferred to item 6. Item 6 has since implemented Broker-backed filename search; its new acceptance cases are authored and await Elevated execution (see row 13 and the 2026-11-29 update below).
- The separate Snapshot Manager component suite passed all checks, including source mutation and rename/delete continuity, foreign SID/session/root/token denial, per-client/global quotas, idle expiry, absolute expiry independently of idle expiry, 24 repeated expiry/quota-release cycles, 25 read-versus-close races, and shutdown cleanup.
- These results are isolated test-only Windows acceptance evidence. They do not accept any production operation, authorize production integration, or change the remaining scope boundary. Only worklist items 1ÃƒÆ’Ã†â€™Ãƒâ€ Ã¢â‚¬â„¢ÃƒÆ’Ã¢â‚¬Å¡Ãƒâ€šÃ‚Â¢ÃƒÆ’Ã†â€™Ãƒâ€šÃ‚Â¢ÃƒÆ’Ã‚Â¢ÃƒÂ¢Ã¢â‚¬Å¡Ã‚Â¬Ãƒâ€¦Ã‚Â¡ÃƒÆ’Ã¢â‚¬Å¡Ãƒâ€šÃ‚Â¬ÃƒÆ’Ã†â€™Ãƒâ€šÃ‚Â¢ÃƒÆ’Ã‚Â¢ÃƒÂ¢Ã¢â€šÂ¬Ã…Â¡Ãƒâ€šÃ‚Â¬ÃƒÆ’Ã¢â‚¬Â¦ÃƒÂ¢Ã¢â€šÂ¬Ã…â€œ4 are in scope; items 5ÃƒÆ’Ã†â€™Ãƒâ€ Ã¢â‚¬â„¢ÃƒÆ’Ã¢â‚¬Å¡Ãƒâ€šÃ‚Â¢ÃƒÆ’Ã†â€™Ãƒâ€šÃ‚Â¢ÃƒÆ’Ã‚Â¢ÃƒÂ¢Ã¢â‚¬Å¡Ã‚Â¬Ãƒâ€¦Ã‚Â¡ÃƒÆ’Ã¢â‚¬Å¡Ãƒâ€šÃ‚Â¬ÃƒÆ’Ã†â€™Ãƒâ€šÃ‚Â¢ÃƒÆ’Ã‚Â¢ÃƒÂ¢Ã¢â€šÂ¬Ã…Â¡Ãƒâ€šÃ‚Â¬ÃƒÆ’Ã¢â‚¬Â¦ÃƒÂ¢Ã¢â€šÂ¬Ã…â€œ8 remain unauthorized. Non-NTFS provider coverage and stable production service/pipe/root-policy lifecycle remain open.

## 2026-11-29 ÃƒÆ’Ã†â€™Ãƒâ€ Ã¢â‚¬â„¢ÃƒÆ’Ã¢â‚¬Å¡Ãƒâ€šÃ‚Â¢ÃƒÆ’Ã†â€™Ãƒâ€šÃ‚Â¢ÃƒÆ’Ã‚Â¢ÃƒÂ¢Ã¢â‚¬Å¡Ã‚Â¬Ãƒâ€¦Ã‚Â¡ÃƒÆ’Ã¢â‚¬Å¡Ãƒâ€šÃ‚Â¬ÃƒÆ’Ã†â€™Ãƒâ€šÃ‚Â¢ÃƒÆ’Ã‚Â¢ÃƒÂ¢Ã¢â€šÂ¬Ã…Â¡Ãƒâ€šÃ‚Â¬ÃƒÆ’Ã¢â‚¬Å¡Ãƒâ€šÃ‚Â expanded items 2ÃƒÆ’Ã†â€™Ãƒâ€ Ã¢â‚¬â„¢ÃƒÆ’Ã¢â‚¬Å¡Ãƒâ€šÃ‚Â¢ÃƒÆ’Ã†â€™Ãƒâ€šÃ‚Â¢ÃƒÆ’Ã‚Â¢ÃƒÂ¢Ã¢â‚¬Å¡Ã‚Â¬Ãƒâ€¦Ã‚Â¡ÃƒÆ’Ã¢â‚¬Å¡Ãƒâ€šÃ‚Â¬ÃƒÆ’Ã†â€™Ãƒâ€šÃ‚Â¢ÃƒÆ’Ã‚Â¢ÃƒÂ¢Ã¢â€šÂ¬Ã…Â¡Ãƒâ€šÃ‚Â¬ÃƒÆ’Ã¢â‚¬Â¦ÃƒÂ¢Ã¢â€šÂ¬Ã…â€œ4 implementation and test preparation (runtime pending)

- `GET_FILE_INFO` now opens the final entry itself relative to its pinned parent HANDLE using `FILE_OPEN_REPARSE_POINT`; parent components remain opened by the existing no-follow directory chain. This permits metadata for directories and final reparse points without following their targets. Elevated direct and MCP acceptance cases have been added but have not yet run.
- Broker-mode directory traversal now returns generic bounded per-directory errors (maximum 100, with an `errorsTruncated` indicator) and continues other branches. Content search separately reports inaccessible directories and per-file read failures; large-file skips retain their own counter.
- The expanded Elevated runner now prepares a disposable junction into the second configured root and a child directory denied to the service SID, then exercises nested/hidden/reparse listing, no-follow metadata, inaccessible-directory isolation, UTF-8/extension/hidden content search, hard-link rejection, depth/result limits and search continuation.
- `read_file_tail` cases now include empty content, exact response payload boundary, one byte beyond it, CRLF/LF and a leading partial four-byte UTF-8 character. `read_multiple_files` cases include empty files, four-byte UTF-8, mixed-root rejection and the exact 1 MiB aggregate boundary.
- Native Broker and packaged native-client MSVC builds, JavaScript/PowerShell syntax checks, `git diff --check`, `npm test` and `npm run lint` passed after these changes. The expanded elevated end-to-end runner has NOT been executed: the connected PowerShell process is not elevated. Therefore all new runtime assertions remain PENDING and no operation status is promoted.
- Scope remains limited to worklist items 1ÃƒÆ’Ã†â€™Ãƒâ€ Ã¢â‚¬â„¢ÃƒÆ’Ã¢â‚¬Å¡Ãƒâ€šÃ‚Â¢ÃƒÆ’Ã†â€™Ãƒâ€šÃ‚Â¢ÃƒÆ’Ã‚Â¢ÃƒÂ¢Ã¢â‚¬Å¡Ã‚Â¬Ãƒâ€¦Ã‚Â¡ÃƒÆ’Ã¢â‚¬Å¡Ãƒâ€šÃ‚Â¬ÃƒÆ’Ã†â€™Ãƒâ€šÃ‚Â¢ÃƒÆ’Ã‚Â¢ÃƒÂ¢Ã¢â€šÂ¬Ã…Â¡Ãƒâ€šÃ‚Â¬ÃƒÆ’Ã¢â‚¬Â¦ÃƒÂ¢Ã¢â€šÂ¬Ã…â€œ4. Items 5ÃƒÆ’Ã†â€™Ãƒâ€ Ã¢â‚¬â„¢ÃƒÆ’Ã¢â‚¬Å¡Ãƒâ€šÃ‚Â¢ÃƒÆ’Ã†â€™Ãƒâ€šÃ‚Â¢ÃƒÆ’Ã‚Â¢ÃƒÂ¢Ã¢â‚¬Å¡Ã‚Â¬Ãƒâ€¦Ã‚Â¡ÃƒÆ’Ã¢â‚¬Å¡Ãƒâ€šÃ‚Â¬ÃƒÆ’Ã†â€™Ãƒâ€šÃ‚Â¢ÃƒÆ’Ã‚Â¢ÃƒÂ¢Ã¢â€šÂ¬Ã…Â¡Ãƒâ€šÃ‚Â¬ÃƒÆ’Ã¢â‚¬Â¦ÃƒÂ¢Ã¢â€šÂ¬Ã…â€œ8 remain unauthorized; no commit, push, PR-state change or production integration was performed.

## 2026-11-29 ÃƒÆ’Ã†â€™Ãƒâ€ Ã¢â‚¬â„¢ÃƒÆ’Ã¢â‚¬Å¡Ãƒâ€šÃ‚Â¢ÃƒÆ’Ã†â€™Ãƒâ€šÃ‚Â¢ÃƒÆ’Ã‚Â¢ÃƒÂ¢Ã¢â‚¬Å¡Ã‚Â¬Ãƒâ€¦Ã‚Â¡ÃƒÆ’Ã¢â‚¬Å¡Ãƒâ€šÃ‚Â¬ÃƒÆ’Ã†â€™Ãƒâ€šÃ‚Â¢ÃƒÆ’Ã‚Â¢ÃƒÂ¢Ã¢â€šÂ¬Ã…Â¡Ãƒâ€šÃ‚Â¬ÃƒÆ’Ã¢â‚¬Å¡Ãƒâ€šÃ‚Â expanded Elevated filesystem acceptance PASS (worklist items 1ÃƒÆ’Ã†â€™Ãƒâ€ Ã¢â‚¬â„¢ÃƒÆ’Ã¢â‚¬Å¡Ãƒâ€šÃ‚Â¢ÃƒÆ’Ã†â€™Ãƒâ€šÃ‚Â¢ÃƒÆ’Ã‚Â¢ÃƒÂ¢Ã¢â‚¬Å¡Ã‚Â¬Ãƒâ€¦Ã‚Â¡ÃƒÆ’Ã¢â‚¬Å¡Ãƒâ€šÃ‚Â¬ÃƒÆ’Ã†â€™Ãƒâ€šÃ‚Â¢ÃƒÆ’Ã‚Â¢ÃƒÂ¢Ã¢â€šÂ¬Ã…Â¡Ãƒâ€šÃ‚Â¬ÃƒÆ’Ã¢â‚¬Â¦ÃƒÂ¢Ã¢â€šÂ¬Ã…â€œ4)

The user ran `.native-probe/broker-v2-integrated-read/run-framed-acceptance.ps1` in an elevated PowerShell session. The complete run ended with `BROKER_V2_BINARY_FRAMED_PROTOCOL_ACCEPTANCE_PASS` and `CLEANUP_VERIFIED service=absent brokerProcesses=0 fixture=absent renamedFixture=absent image=absent buildOutputs=absent`.

Runtime evidence in this run:
- Snapshot: actual virtual-service-account owner and protected DACL; authenticated Broker snapshot CREATE/READ/CLOSE; immutable bytes after source mutation; exact MCP session/path binding; simultaneous isolated HTTP sessions; cross-session token rejection; HTTP DELETE session cleanup and quota release.
- Forced termination lifecycle: killing Broker left its private snapshot directory for recovery; Broker restart reaped that orphan before creating a fresh private directory; graceful shutdown deleted the active private directory.
- `read_file_tail`: expanded direct Broker-client acceptance completed for empty files, CRLF/LF, exact response boundary, one byte beyond boundary, and UTF-8 suffix beginning inside a four-byte character.
- `get_file_info`: direct and MCP acceptance completed for regular file, nested directory and final junction/reparse metadata.
- `read_multiple_files`: ordered success, empty file, per-file missing error, UTF-8, mixed-root rejection, exact 1 MiB aggregate boundary, fifth-file aggregate rejection and per-file oversize rejection.
- `list_directory`: nested entries, hidden filtering, reparse-point reporting without traversal, entry cap/truncation and inaccessible child-directory error isolation.
- Content search: UTF-8 matching, hidden/extension filters, reparse non-traversal, oversized-file skip reporting, inaccessible-directory error isolation, depth/result caps and 50+30 continuation.
- The separate Snapshot Manager component suite passed idle/absolute expiry, 24-cycle expiry/quota cleanup stress, quotas, foreign identity denial, rename/delete continuity, read/close races and normal shutdown cleanup.

Post-run checks: `git diff --check`, `npm test` (42 core, 34 format/config, HTTP auth/initialize, 36 URL-security checks) and `npm lint` all exited 0. Native Broker/client build had succeeded before the user-run Elevated acceptance. Git status remains local modifications on `phase1/filesystem-confinement-completion-20261128`; no commit or push was made.

Acceptance boundary: worklist items 1ÃƒÆ’Ã†â€™Ãƒâ€ Ã¢â‚¬â„¢ÃƒÆ’Ã¢â‚¬Å¡Ãƒâ€šÃ‚Â¢ÃƒÆ’Ã†â€™Ãƒâ€šÃ‚Â¢ÃƒÆ’Ã‚Â¢ÃƒÂ¢Ã¢â‚¬Å¡Ã‚Â¬Ãƒâ€¦Ã‚Â¡ÃƒÆ’Ã¢â‚¬Å¡Ãƒâ€šÃ‚Â¬ÃƒÆ’Ã†â€™Ãƒâ€šÃ‚Â¢ÃƒÆ’Ã‚Â¢ÃƒÂ¢Ã¢â€šÂ¬Ã…Â¡Ãƒâ€šÃ‚Â¬ÃƒÆ’Ã¢â‚¬Â¦ÃƒÂ¢Ã¢â€šÂ¬Ã…â€œ4 now have the expanded isolated Elevated runtime evidence recorded, but the corresponding production operations remain Partial/NOT ACCEPTED under the production matrix. Non-NTFS provider coverage is unavailable on this host (C: and D: are NTFS); stable production service/pipe/root-policy lifecycle, broader mutation/cancellation/resource stress, and production dispatcher integration remain open. Filename search remains deferred. Items 5ÃƒÆ’Ã†â€™Ãƒâ€ Ã¢â‚¬â„¢ÃƒÆ’Ã¢â‚¬Å¡Ãƒâ€šÃ‚Â¢ÃƒÆ’Ã†â€™Ãƒâ€šÃ‚Â¢ÃƒÆ’Ã‚Â¢ÃƒÂ¢Ã¢â‚¬Å¡Ã‚Â¬Ãƒâ€¦Ã‚Â¡ÃƒÆ’Ã¢â‚¬Å¡Ãƒâ€šÃ‚Â¬ÃƒÆ’Ã†â€™Ãƒâ€šÃ‚Â¢ÃƒÆ’Ã‚Â¢ÃƒÂ¢Ã¢â€šÂ¬Ã…Â¡Ãƒâ€šÃ‚Â¬ÃƒÆ’Ã¢â‚¬Â¦ÃƒÂ¢Ã¢â€šÂ¬Ã…â€œ8 were not started; item 5 remains blocked pending explicit user authorization. No production service/deployment or PR state change was made.


## 2026-11-29 ÃƒÆ’Ã†â€™Ãƒâ€ Ã¢â‚¬â„¢ÃƒÆ’Ã¢â‚¬Å¡Ãƒâ€šÃ‚Â¢ÃƒÆ’Ã†â€™Ãƒâ€šÃ‚Â¢ÃƒÆ’Ã‚Â¢ÃƒÂ¢Ã¢â‚¬Å¡Ã‚Â¬Ãƒâ€¦Ã‚Â¡ÃƒÆ’Ã¢â‚¬Å¡Ãƒâ€šÃ‚Â¬ÃƒÆ’Ã†â€™Ãƒâ€šÃ‚Â¢ÃƒÆ’Ã‚Â¢ÃƒÂ¢Ã¢â€šÂ¬Ã…Â¡Ãƒâ€šÃ‚Â¬ÃƒÆ’Ã¢â‚¬Å¡Ãƒâ€šÃ‚Â worklist items 5-8 implementation status (Elevated acceptance pending)

Items 5-8 have now been implemented in the isolated staging branch. This is implementation completion, not final Phase 1 acceptance:

- Item 5 ÃƒÆ’Ã†â€™Ãƒâ€ Ã¢â‚¬â„¢ÃƒÆ’Ã¢â‚¬Å¡Ãƒâ€šÃ‚Â¢ÃƒÆ’Ã†â€™Ãƒâ€šÃ‚Â¢ÃƒÆ’Ã‚Â¢ÃƒÂ¢Ã¢â‚¬Å¡Ã‚Â¬Ãƒâ€¦Ã‚Â¡ÃƒÆ’Ã¢â‚¬Å¡Ãƒâ€šÃ‚Â¬ÃƒÆ’Ã†â€™Ãƒâ€šÃ‚Â¢ÃƒÆ’Ã‚Â¢ÃƒÂ¢Ã¢â€šÂ¬Ã…Â¡Ãƒâ€šÃ‚Â¬ÃƒÆ’Ã¢â‚¬Å¡Ãƒâ€šÃ‚Â Write/Create/Move: file_write, create_directory and move_file now dispatch through authenticated Broker operations in Broker mode. File publication is create-if-absent only; direct file_write is capped at 256 KiB. The Broker stages a hidden temporary file in the configured root, flushes it, then performs a handle-relative no-replace rename into the destination parent. Parent-directory partial commits are reported explicitly. Startup/shutdown cleanup removes only exact temporary names whose file owner matches the service SID.
- Item 6 ÃƒÆ’Ã†â€™Ãƒâ€ Ã¢â‚¬â„¢ÃƒÆ’Ã¢â‚¬Å¡Ãƒâ€šÃ‚Â¢ÃƒÆ’Ã†â€™Ãƒâ€šÃ‚Â¢ÃƒÆ’Ã‚Â¢ÃƒÂ¢Ã¢â‚¬Å¡Ã‚Â¬Ãƒâ€¦Ã‚Â¡ÃƒÆ’Ã¢â‚¬Å¡Ãƒâ€šÃ‚Â¬ÃƒÆ’Ã†â€™Ãƒâ€šÃ‚Â¢ÃƒÆ’Ã‚Â¢ÃƒÂ¢Ã¢â€šÂ¬Ã…Â¡Ãƒâ€šÃ‚Â¬ÃƒÆ’Ã¢â‚¬Å¡Ãƒâ€šÃ‚Â file_write_chunk and filename search: incomplete uploads are kept in bounded memory, bound to the MCP session, upload UUID, exact target and total byte count. Offsets must be contiguous. Limits are 32 MiB per upload, 200 KiB per UTF-8 chunk, two concurrent uploads and 64 MiB aggregate memory; uploads expire, can be aborted, and are cleared on HTTP session close/process exit. No target file is created before the final chunk. The final buffer is sent to Broker for atomic no-overwrite publication. Filename search now uses Broker-backed enumeration, hidden/extension/regex filters, depth/result bounds and existing continuation sessions.
- Item 7 ÃƒÆ’Ã†â€™Ãƒâ€ Ã¢â‚¬â„¢ÃƒÆ’Ã¢â‚¬Å¡Ãƒâ€šÃ‚Â¢ÃƒÆ’Ã†â€™Ãƒâ€šÃ‚Â¢ÃƒÆ’Ã‚Â¢ÃƒÂ¢Ã¢â‚¬Å¡Ã‚Â¬Ãƒâ€¦Ã‚Â¡ÃƒÆ’Ã¢â‚¬Å¡Ãƒâ€šÃ‚Â¬ÃƒÆ’Ã†â€™Ãƒâ€šÃ‚Â¢ÃƒÆ’Ã‚Â¢ÃƒÂ¢Ã¢â€šÂ¬Ã…Â¡Ãƒâ€šÃ‚Â¬ÃƒÆ’Ã¢â‚¬Å¡Ãƒâ€šÃ‚Â edit_block: no safe identity-conditional atomic replacement contract was established. Broker mode now rejects edit_block explicitly and never falls back to path-based writes. Existing-file editing remains unsupported.
- Item 8 ÃƒÆ’Ã†â€™Ãƒâ€ Ã¢â‚¬â„¢ÃƒÆ’Ã¢â‚¬Å¡Ãƒâ€šÃ‚Â¢ÃƒÆ’Ã†â€™Ãƒâ€šÃ‚Â¢ÃƒÆ’Ã‚Â¢ÃƒÂ¢Ã¢â‚¬Å¡Ã‚Â¬Ãƒâ€¦Ã‚Â¡ÃƒÆ’Ã¢â‚¬Å¡Ãƒâ€šÃ‚Â¬ÃƒÆ’Ã†â€™Ãƒâ€šÃ‚Â¢ÃƒÆ’Ã‚Â¢ÃƒÂ¢Ã¢â€šÂ¬Ã…Â¡Ãƒâ€šÃ‚Â¬ÃƒÆ’Ã¢â‚¬Å¡Ãƒâ€šÃ‚Â final integration: the Elevated runner now builds the mutation helper and runs the expanded STDIO/HTTP acceptance cases, including chunk limits/quotas/expiry/abort/session isolation, filename search pagination/filters, Broker mutation dispatch, and startup cleanup of orphaned root-staging files.

Local evidence: MSVC Broker build passed; native mutation acceptance passed, including atomic no-overwrite publication, recursive parent creation, race checks, final-file attribute normalization, reserved-temp path rejection and deletion of a simulated service-owned orphan staging file. Packaged native client build passed. npm lint/test and Node syntax checks passed. The expanded Elevated end-to-end runner has not yet been executed after these item 5-8 changes.

**Phase 1 remains IN PROGRESS / NOT ACCEPTED until the user runs the current Elevated runner and the output confirms all stages and cleanup.** Even after that isolated acceptance, Production remains NO-GO: stable installer/service lifecycle, production root-policy provisioning, non-NTFS provider coverage and production dispatcher integration remain outside this acceptance. No commit, push, PR update, merge or Production change was made.

## 2026-11-29 final isolated filesystem worklist acceptance (items 1-8)

The user-provided Elevated run of .native-probe/broker-v2-integrated-read/run-framed-acceptance.ps1 completed all stages and ended with BROKER_V2_BINARY_FRAMED_PROTOCOL_ACCEPTANCE_PASS; cleanup ended with CLEANUP_VERIFIED service=absent brokerProcesses=0 fixture=absent renamedFixture=absent image=absent buildOutputs=absent.

Additional item 5-8 evidence in this run:
- Broker atomic file_write, create_directory, and move_file acceptance passed.
- file_write_chunk passed ordered upload behavior, session cleanup, expiry, abort and the 32 MiB cap.
- Filename search passed filters, hidden-file handling, regex and pagination.
- edit_block remains deliberately fail-closed in Broker mode; the acceptance verifies the source is unchanged. Existing-file editing is not implemented.
- The full run also passed the previously implemented tail, metadata, batch, directory/content search, Snapshot Manager, STDIO/HTTP snapshot isolation, forced Broker termination recovery and graceful cleanup cases.

Fresh post-run checks on the active staging branch: git diff --check, npm test and npm run lint all exited 0. npm test reported 42 core checks, 34 format/config checks, HTTP authorization/initialize checks, and 36 URL-security checks. The native Broker build and native mutation acceptance passed inside the Elevated runner.

**Worklist status:** the eight-item isolated implementation/acceptance worklist is complete for the scope exercised by this runner.

**Formal Phase 1 status remains IN PROGRESS / NOT ACCEPTED.** The binding acceptance matrix still requires all 15 registered production filesystem operations/modes to pass their full cross-cutting criteria and be integrated into the production Local MCP dispatcher. The current Broker remains an isolated, opt-in/test-only service with fixed test configuration; production installer/service lifecycle and trusted root-policy provisioning are not implemented. This run does not authorize production deployment or mark any production operation accepted. Non-NTFS provider coverage is unavailable on this host (C: and D: are NTFS). edit_block remains unsupported and fail-closed.

No commit, push, PR update, merge, production handler migration, service deployment or real workspace ACL/owner migration was performed. PR #19 and #20 remain Draft/open/unmerged.

## 2026-11-29 superseding full Elevated acceptance result

The user reran `.native-probe/broker-v2-integrated-read/run-framed-acceptance.ps1` in an elevated PowerShell session. The terminal `BROKER_V2_BINARY_FRAMED_PROTOCOL_ACCEPTANCE_PASS` marker is emitted only after the runner has completed the MCP cancellation test, HTTP disconnect test, full Node-to-Broker tool acceptance (including `file_read` and `workspace_list`), HTTP snapshot-isolation acceptance, forced Broker termination, startup orphan recovery, and graceful shutdown. The run then completed cleanup with `CLEANUP_VERIFIED service=absent brokerProcesses=0 fixture=absent renamedFixture=absent image=absent buildOutputs=absent`.

This supersedes earlier notes that the new `file_read` / `workspace_list` tool checks and the expanded Elevated runner were awaiting execution. The 6-check MCP cancellation and 36-check Local MCP HTTP disconnect suites were included before the terminal PASS marker. `npm test`, `npm run lint`, and `git diff --check` also passed on the active staging branch after the Import correction.

This result closes the eight-item isolated implementation/acceptance worklist for the tested Windows NTFS scope. It does **not** promote any of the 15 production operation rows to Accepted: they remain Partial or Blocked until production-equivalent service/root-policy lifecycle, mandatory dispatcher integration, full operation-specific identity/race/cancellation/resource/failure-cleanup criteria, and applicable provider coverage are met. In-flight atomic mutation outcomes can remain indeterminate after disconnect; `edit_block` remains unsupported and fail-closed. Production remains NO-GO.

## 2026-11-29 - HTTP content-search cancellation coverage

The HTTP disconnect acceptance now starts both content-mode and filename-mode `start_search` requests concurrently, holds their Broker requests open on deliberately nonresponsive disposable named pipes, shuts down Local MCP, and verifies both native client pipes close. The updated 38-check test passed. Content-mode coverage reaches cancellation during Broker directory-enumeration/traversal; it does not simulate a successful Broker directory response followed by cancellation during an actual Broker snapshot content read. Large-scale scan-cap/deadline stress, Broker-side cancellation cleanup and production dispatcher/service gates remain open.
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
## 2026-11-29 authoritative search-stress reconciliation

The latest user-provided Elevated run supersedes earlier pending statements:
- Filename-mode traversal cap: `SEARCH_CAP_ACCEPTANCE scanned=10000 elapsedMs=308 truncated=true`.
- Content-mode deadline under snapshot-read load: `SEARCH_DEADLINE_ACCEPTANCE scanned=85 elapsedMs=8080 truncated=true`.
- The complete runner ended with `BROKER_V2_BINARY_FRAMED_PROTOCOL_ACCEPTANCE_PASS`; cleanup ended with `CLEANUP_VERIFIED service=absent brokerProcesses=0 fixture=absent renamedFixture=absent image=absent buildOutputs=absent`.

These results update evidence only. Rows 13 and 14 remain Partial: the tests do not establish Broker-internal cancellation/cleanup for every operation, complete race/failure/resource acceptance, production dispatcher integration, or provider portability. No row is promoted to Accepted.
### Operation-specific remaining work (authoritative checklist)

1. `workspace_roots`: approve safe display metadata/response semantics; retain root IDs only; complete operation-specific resource, authorization, cancellation and cleanup evidence.
2. `workspace_list`: design a continuation/session token and stable pagination semantics under concurrent directory mutation; add per-root metadata and failure tests.
3. `file_read`: freeze UTF-8 versus binary response semantics and limits; add real-service source mutation, identity, failure and cancellation-cleanup tests.
4. `file_read_chunk`: prove Broker-side cancellation/cleanup and same-file identity continuity across chunk requests while the source is renamed, replaced or mutated.
5. `file_write`: specify caller-visible result for disconnect during atomic publication; add real-service commit-observation/reconciliation and failure-cleanup tests. Overwrite remains unsupported.
6. `file_write_chunk`: prove Broker-side upload cleanup and cancel-versus-publish race; define retry/reconciliation for indeterminate commit; stress concurrent HTTP uploads and injected failures.
7. `create_directory`: specify partial recursive-create behavior and disconnect outcome; test service-side cleanup and races for each created parent component.
8. `get_file_info`: test delete/replacement/link races and unsupported object types on the exact metadata HANDLE; prove Broker-side cancellation cleanup.
9. `read_multiple_files`: decide whether single-root restriction is final; add real-service cancellation, per-item failure injection and concurrent resource-cleanup tests.
10. `list_directory`: define non-snapshot enumeration and continuation behavior under concurrent create/delete/rename; test Broker-side cancellation cleanup.
11. `move_file`: define observable outcome after disconnect during atomic rename; add real-service commit/result and cleanup tests for source/destination races.
12. `edit_block`: remain Blocked and fail-closed. No path-based fallback. Reopen only if identity-conditional atomic replacement is proven or the owner explicitly approves a weaker, clearly documented contract.
13. `start_search` filename: add Broker-internal cancellation/cleanup and deadline/failure tests under large scans; the 10,000-entry cap is now verified.
14. `start_search` content: add Broker-internal cancellation/cleanup and operation-specific failure/race stress; the eight-second deadline is now verified.
15. `read_file_tail`: test source mutation semantics and Broker-internal cancellation/cleanup on the real service.
### Cross-cutting gate disposition

| Gate | Evidence now available | Still required before Phase 1 acceptance |
|---|---|---|
| Caller identity | Integrated test-only service authenticates named-pipe peer PID/token/session against service-owned policy; Elevated read/root-list slice passed | Production service lifecycle/config provisioning and per-operation authorization evidence; never trust caller-supplied identity |
| Root authorization | Protected service-owned policy and protected root HANDLE validation; two-root positive/negative policy startup tests passed | Production-equivalent provisioning, lifecycle/tamper/restart tests and integration of every accepted operation with the authenticated registry |
| Handle-relative resolution | Isolated Broker operations use pinned parent/root HANDLE paths and no-follow/reparse checks | Per-operation same-HANDLE proof, including concurrent parent/root relocation and leaf replacement schedules |
| Object identity | Immutable service-private read snapshots; HANDLE-based metadata; atomic no-replace publication for create/write/move subset | Operation-specific delete/reparse/hard-link/replacement races; read identity continuity; commit identity and result semantics |
| Concurrency/mutation | Selected read/create/directory/move races; 24-cycle Snapshot expiry/quota stress; 10k traversal cap | Missing per-row race schedules; enumeration remains non-snapshot; atomic mutation disconnect outcomes can be indeterminate |
| Resource bounds | 256 KiB read limits, 1 MiB batch aggregate, 32 MiB upload cap, bounded search entries, eight-second content deadline and active HTTP request cap | Per-operation concurrent-load, exhaustion, deadline and cancellation/reaper-backlog tests; direct test of HTTP active-request ID/cap guard |
| Failure cleanup | Snapshot expiry/quota/races, graceful shutdown, forced Broker termination and startup orphan recovery; Local MCP/native-client cancellation tests | Broker-internal cancellation and exactly-once cleanup for each operation; mutation/upload commit-race reconciliation |
| Protocol | Framed request/response, ACK sequencing, payload caps, malformed/batch HTTP rejection and message-mode cancellation harnesses | Full supported operation contract validation, service-side request-wide cancellation/deadline and fault-injection coverage |
| Verification/portability | Latest Elevated Windows NTFS acceptance passed; local npm lint/test/modular verification and YAML validation passed; GitHub Actions run #81 / `46271622557` passed on exact staging commit `a64b7ec93f2a344c4527d944257355ea8860352f` | Supported Windows/filesystem provider matrix evidence (current host only C: and D: NTFS); additional operation-specific evidence listed in each row |

This checklist reconciles the 15 operation rows with the nine shared acceptance gates. It does not authorize or start the later production service/dispatcher work. Phase 1 remains IN PROGRESS / NOT ACCEPTED; Production remains NO-GO.

## 2026-11-29 — priorities 5-8 staging acceptance progress

The ordered scope is defined in `docs/PHASE1-PRIORITIES-5-8-EXECUTION-PLAN.md`.

| Priority | Work / evidence | Status and remaining gate |
|---|---|---|
| 5 — disposable service lifecycle, trusted roots, fail-closed configuration | Expanded Broker environment/root-map tests pass; P9-A lifecycle and P9-B roots.policy v2 focused Elevated disposable acceptance passed on 2026-11-30, including duplicate physical HANDLE rejection and startup fail-closed on File ID mismatch. | P9-A/P9-B accepted in disposable staging only. Trusted root provisioner, atomic publication/rollback, production ACL/recovery decision, production lifecycle and mandatory dispatcher enforcement remain open. Broker remains opt-in; no global mandatory dispatcher switch. |
| 6 — identity, authorization, confinement, object identity | Existing real-service tests cover service identity, pipe peer authentication, configured roots, protected DACL, pinned root, reparse behavior and snapshot session/path binding; restricted-token test added to runner. | Partial. Exact same-HANDLE and operation-specific authorization evidence is not complete for all 15 production operations. |
| 7 — concurrency, cancellation, resource bounds, cleanup | Existing elevated suite covers scan caps/deadlines, snapshot quotas/expiry stress, HTTP session isolation, forced termination, startup recovery and graceful cleanup; client cancellation/disconnect harnesses pass. | Partial. Fake-pipe tests prove Local MCP/native-client cancellation only. Broker-internal cancellation/reaping and operation-specific failure cleanup remain open. |
| 8 — CI, compatibility, verification, handoff | Local lint, npm test, modular clean-install verification, npm audit (0 vulnerabilities), YAML parse and diff check pass. Workflow now targets Windows 2022 and `windows-latest`, with an added roots.policy negative step. | Implemented locally, hosted validation pending. Run #82 (`46272378587`) is SUCCESS on prior committed SHA `76a8d7b...`, before the current local diff; it does not validate these changes. NTFS-only evidence; non-NTFS provider coverage remains open. |

No row in the 15-operation matrix is promoted to Accepted by this progress update. Phase 1 remains IN PROGRESS / NOT ACCEPTED; Production remains NO-GO.

## 2026-11-30 — mutation cancellation client-boundary evidence

- Local MCP now forwards request cancellation signals through the Broker client for `file_write`, `create_directory`, and `move_file`. The Broker client distinguishes cancellation before dispatch (`commitState=not_started`) from cancellation/deadline after native dispatch (`commitState=unknown`), reflecting that an atomic mutation may already have committed.
- Added `node-broker-mutation-cancellation-acceptance.mjs`. Its .NET message-mode fake-pipe harness passed 9 checks: three pre-dispatch abort cases, correct native operation IDs 11/12/13, and native client-pipe closure after each post-dispatch abort. The fixture confirms the fake Broker did not mutate files.
- Explicit limitation: this is Local MCP/native-client boundary evidence only. It does not prove Broker service-internal cancellation, exactly-once resource cleanup, or whether a real atomic mutation committed before disconnect. These remain open acceptance gates for all three operations.
- Re-run on the current local working tree: `npm test`, `npm run lint`, `git diff --check`, and the dedicated mutation-cancellation test all passed. The dedicated test reported `serviceInternalCleanupProven=false`.
- These changes are uncommitted and have not been covered by hosted CI. No PR, commit, push, merge, production dispatcher integration, or deployment was performed.

No production operation is promoted to Accepted. Phase 1 remains IN PROGRESS / NOT ACCEPTED; Production remains NO-GO.

## 2026-11-30 — real Broker mutation disconnect harness added (Elevated execution pending)

- Added a test-only post-commit response hold to the isolated Broker build (`RAYA_BROKER_TEST_MUTATION_RESPONSE_DELAY_MS=4000`). The delay is compiled only by this probe's `build.cmd`; it is not enabled in production sources/build configuration.
- Added `node-broker-real-service-mutation-disconnect-acceptance.mjs` and wired it into `run-framed-acceptance.ps1`. Against the actual disposable service, the test aborts the native client after dispatch while the service is holding the already-committed response, then verifies the real filesystem outcome for `file_write`, recursive `create_directory`, and `move_file`; it also checks that file-write staging artifacts are absent and that the service accepts a subsequent read request.
- This design specifically tests the honest atomic-mutation contract: after dispatch, a disconnect cannot tell the caller whether commit happened; the service must still release its request HANDLEs and buffers when the response pipe is gone. It does not pretend that disconnect rolls back a committed mutation.
- Local MSVC `/W4 /WX` Broker/probe build passed; `mutation-ops-test.exe` passed (`MUTATION_OPS_ACCEPTANCE_PASS`); new JS harness syntax check passed; `npm test`, `npm run lint`, `git diff --check`, and `npm run verify:modular` passed. Modular verification passed the `core-only`, `local-mcp-only`, `bridge-only`, and `full-stack` install profiles and ended with `RAYA_MODULAR_PACKAGE_ACCEPTANCE_OK`.
- The actual service-backed disconnect test has **not** run yet: the connected Windows identity is not elevated (`IsInRole(Administrator)=False`), and this runner deliberately refuses non-elevated execution. Therefore no real-service cancellation/cleanup acceptance is claimed yet. Run the updated `run-framed-acceptance.ps1` from an Elevated PowerShell session to produce that evidence.
- Changes remain uncommitted and unpushed; no PR or production deployment was changed.

Phase 1 remains IN PROGRESS / NOT ACCEPTED; Production remains NO-GO.

## 2026-11-30 — superseding full Elevated acceptance: real mutation disconnect and search stress

The user reran the current `.native-probe/broker-v2-integrated-read/run-framed-acceptance.ps1` from an Elevated PowerShell session. The run passed all scripted stages and reached the terminal `BROKER_V2_BINARY_FRAMED_PROTOCOL_ACCEPTANCE_PASS` marker. Final cleanup reported `CLEANUP_VERIFIED service=absent brokerProcesses=0 fixture=absent renamedFixture=absent image=absent buildOutputs=absent`.

Newly confirmed real-service evidence:
- The actual disposable Broker service accepted three mutation requests, committed each operation before the client disconnected, and remained available for a subsequent read probe: `file_write`, `create_directory`, and `move_file`. Each reports `commitState=unknown` at the caller boundary, correctly reflecting that a disconnect after dispatch cannot establish commit outcome from the caller's perspective.
- The earlier `PIPE_UNAVAILABLE Win32=121` during ordinary Node-to-Broker race tests no longer reproduced. The test-only 4-second post-commit response hold was scoped to dedicated `disconnect-*` fixture paths, so ordinary mutation/concurrency tests do not inherit that artificial delay. This affects only the isolated probe build; production build configuration and pipe instance count are unchanged.
- Filename search enforced the 10,000-entry traversal cap across bounded directory pages: `SEARCH_CAP_ACCEPTANCE scanned=10000 elapsedMs=325 truncated=true`.
- Content search enforced its eight-second deadline under snapshot-read load: `SEARCH_DEADLINE_ACCEPTANCE scanned=88 elapsedMs=8046 truncated=true`.
- Immutable snapshot/source-mutation behavior, exact MCP session/path binding, chunk continuation through MCP -> Local MCP -> native client -> Broker, EOF and out-of-range behavior, two-session HTTP isolation, cross-session snapshot rejection, HTTP DELETE snapshot cleanup/quota release, forced Broker termination recovery, startup orphan reaping, and graceful-shutdown cleanup all passed.
- The terminal PASS marker is emitted only after the full Node-to-Broker acceptance, HTTP snapshot acceptance, forced-termination recovery, and graceful-shutdown stages.

Post-run local verification after the scoped-delay change: isolated Broker build exit code 0; `mutation-ops-test.exe` reported `MUTATION_OPS_ACCEPTANCE_PASS`; `npm test`, `npm lint`, and `git diff --check` exited 0. The working tree remains uncommitted.

Evidence boundary: this closes the tested isolated Windows NTFS acceptance worklist for this runner; it does not prove Broker-internal cancellation cleanup for every operation, exactly-once cleanup under all failure schedules, all operation-specific races, production dispatcher integration, production service/root-policy provisioning, or non-NTFS portability. In-flight mutation outcomes remain indeterminate to a disconnected caller. `edit_block` remains unsupported and fail-closed. No production operation is promoted to Accepted; Phase 1 remains IN PROGRESS / NOT ACCEPTED and Production remains NO-GO. No commit, push, PR update, merge, production deployment, or real workspace ACL/owner migration was performed.

## 2026-11-30 — client identity gate reconciliation

The first blocker above is now split by evidence state:
- Strict client.policy parser: locally executed, all eight cases PASS.
- TokenSessionId query-failure injection: implemented only in the isolated probe build and locally executed through the real Named Pipe peer-auth integration; authentication fails closed as expected.
- Malformed client.policy service-start rejection/restoration: added to the focused Elevated roots.policy runner, syntax-checked, but not yet executed because the connected PowerShell identity is not elevated.
- Same-SID, different-real-Windows-session isolation: still not executed. A real second interactive Windows session is required; same-session runas or fabricated session identifiers are not substitutes.

Local verification on the current staging tree: MSVC /W4 /WX Broker build; mutation primitive tests; roots.policy parser (19 cases), inventory planner (8), shared gate (4), ReplaceFileW classifier (5), candidate generation; client.policy parser (8); peer-auth integration including injected TokenSessionId failure; npm test; npm run lint; npm run verify:modular; npm audit --omit=dev (0 vulnerabilities); and git diff --check all pass. Both modified Elevated PowerShell runners parse successfully.

No production operation row is promoted by these tests; the 15-row production matrix remains Partial/Blocked by design. The 14-mode Phase 1 MVP evidence must be judged against the separate bounded MVP contracts, not production semantics.

## 2026-11-30 — superseding Elevated Phase 1 acceptance evidence

The user's latest uploaded terminal log supersedes the earlier pending statements in this matrix:
- Focused Elevated roots.policy runner: malformed `client.policy` failed service startup closed (`win32Exit=13`); restoring the exact original bytes allowed the valid service to start. Root File ID mismatch also failed closed (`win32Exit=5`), followed by successful restored-policy startup. Candidate fixture, read-only preflight, and cleanup passed.
- Full Elevated framed runner: strict client.policy parser, real Named Pipe peer-auth integration, injected TokenSessionId query failure rejection, Broker read/write/chunk/list/search/metadata/mutation cases, bounded search stress, HTTP snapshot-session isolation, forced termination/orphan recovery and graceful shutdown passed. Terminal marker `BROKER_V2_BINARY_FRAMED_PROTOCOL_ACCEPTANCE_PASS`; cleanup verified service/process/fixture/image/build outputs absent.
- Real-service post-dispatch disconnect tests for `file_write`, `create_directory`, and `move_file` confirmed the filesystem commit while the disconnected caller correctly observed `commitState=unknown`; Broker remained available afterward.
- Latest local reruns: `npm test` PASS (42 core, 34 format/config, HTTP auth, 36 URL-security, Broker config); `npm run lint` PASS; `npm run verify:modular` PASS (core-only, local-mcp-only, bridge-only, full-stack; `RAYA_MODULAR_PACKAGE_ACCEPTANCE_OK`); `npm audit --omit=dev` reports 0 vulnerabilities; MSVC `/W4 /WX` native build and mutation/planner/parser/gate/client-policy tests PASS; `git diff --check` PASS.

**Remaining mandatory Phase 1 gate:** run the new same-SID, distinct-Windows-logon-session test. The focused Elevated runner now has an optional `-RunSameSidSessionIsolation` path that launches a real Task Scheduler S4U batch logon under the same account, queries the second process's actual SID/Session ID, proves authentication, rejects read and close of session A's snapshot token from session B, and verifies session A's snapshot remains intact. This is a real non-interactive S4U logon, not a fabricated Session ID. The helper and launcher are syntax-checked, but the test has not run: task registration from the non-elevated connected context returned Access Denied. Run the focused roots.policy runner elevated with that switch; if local policy blocks S4U, use a Windows Server/VDI test host rather than weakening the test. Two HTTP sessions in one Windows logon remain supporting evidence only.

The 14 enabled MVP modes have a row-by-row evidence reconciliation above. `edit_block` remains disabled/fail-closed. The stronger 15-row Production acceptance status remains Partial/Blocked; Production remains NO-GO.

## 2026-12-01 — Phase 1 scoped MVP closeout

The previously outstanding same-SID/different-Windows-logon-session gate has now passed in the user's Elevated run: `SAME_SID_TWO_WINDOWS_SESSION_ISOLATION_PASS`. Session B authenticated under the same SID but could neither read nor close Session A's Broker snapshot token; Session A retained and closed its snapshot. The same run ended with `ROOTS_POLICY_V2_ELEVATED_ACCEPTANCE_PASS` and verified cleanup. The focused run also passed roots.policy planner/gate/classifier/parser/identity checks, candidate publication/inventory, malformed `client.policy` service-start rejection and restoration, and fail-closed root File ID mismatch rejection/restoration.

The full Elevated framed Broker acceptance and its focused companions already passed the enabled-operation, real peer-auth/token-query-failure, bounded search, mutation-disconnect, snapshot isolation, termination/recovery and cleanup checks. The final local rerun after the Elevated test passed `npm test`, `npm run lint`, `npm run verify:modular` (four profiles), `npm audit --omit=dev` (0 vulnerabilities), and `git diff --check`; the native `/W4 /WX` build and focused acceptance tests passed. Exact scope and limitations are recorded in `docs/PHASE1-MVP-CLOSEOUT-2026-12-01.md`.

**Disposition:** Phase 1 is ACCEPTED for the explicitly scoped 14-mode opt-in Windows NTFS staging MVP. This does not promote the stronger 15-row Production matrix: its Partial/Blocked states remain unchanged. `edit_block` remains disabled/fail-closed; Production remains NO-GO. Phase 2 hardening and later setup/release gates remain open.

## Phase 2 progress — 2026-12-01

- P2-A: one shared HANDLE-chain lifecycle slice implemented and locally tested. Test-only failpoints cover allocation failure, partial component acquisition cleanup, and a one-shot close failure followed by retry. MSVC /W4 /WX, mutation primitive tests, Snapshot Manager acceptance, source HANDLE-sharing acceptance and relevant Node syntax checks passed.
- This evidence does not close P2-A or promote any Production operation row. Broker service-side cancellation/cleanup across the 14 enabled MVP modes and the remaining operation-specific race/failure matrix are still open.
- P2-D remains the explicitly bounded live-enumeration v1 contract; no stable continuation or snapshot claim is added. edit_block remains disabled/fail-closed. NTFS remains the only accepted provider. Phase 3 remains NOT STARTED pending explicit authorization after Phase 2 closeout.

## Phase 2 execution update — 2026-12-01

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

## 2026-12-01 — deferred-cleanup ownership and expanded P2-A service-stop coverage

Implemented in the isolated staging tree:
- Broker request contexts are heap-owned. Failed close transfers the exact context and active registry reference to the Root Registry deferred-context list; partial begin-failure ownership follows the same path. Registry close drains and retains failed contexts for a later retry.
- Added a bounded 4,096-slot process-owned deferred-HANDLE queue for standalone handles and HANDLE chains. Broker mutation handlers, recursive directory creation, root-registry temporary views and mutation-root release use deferred-close wrappers. The service loop opportunistically drains deferred handles and request contexts after each request; Root Registry and service shutdown also drain both queues.
- Added deterministic persistent-close-failure tests for request contexts, HANDLE chains and standalone HANDLEs. Tests force repeated close failure, verify ownership transfer, force a failed drain pass and then verify successful retry.
- Added real-service SCM-stop schedules for file_write_chunk, workspace_list, filename search and content search. The request-context stop barrier now matches the exact operation family. These new schedules are locally built and syntax-checked; Elevated execution is still pending.
- Local PASS: MSVC /W4 /WX, MUTATION_OPS_ACCEPTANCE_PASS, REQUEST_CONTEXT_DEFERRED_CLEANUP_ACCEPTANCE_PASS, IO_CANCEL_ACCEPTANCE PASS failures=0, SNAPSHOT_MANAGER_ACCEPTANCE_PASS failures=0, Node/PowerShell syntax and git diff --check.

P2-A remains OPEN pending the updated Elevated framed run and final 14-mode reconciliation. Phase 2 remains IN PROGRESS; Phase 3 remains NOT STARTED; Production remains NO-GO. No commit, push, merge, PR update, release or original-checkout modification occurred.
