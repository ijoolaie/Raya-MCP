# Broker immutable read snapshot lifecycle design

Date: 2026-11-28  
Status: Design plus isolated test-only Snapshot Manager prototype implemented. Component-level Windows acceptance passed; Broker protocol integration and Production acceptance remain incomplete.

## 1. Problem and required guarantee

The current `READ_FILE_CHUNK` path creates and destroys a private snapshot for each request. Each request opens a new source HANDLE. The response's `totalBytes` can reveal a size change, but cannot detect same-size content mutation between calls. Therefore the current implementation does not provide a stable multi-chunk view of one file.

The required contract is stronger: after snapshot creation succeeds, every subsequent chunk for that snapshot must return bytes from the same immutable byte sequence, regardless of later rename, replacement, truncation, or same-size modification of the original path. No later request may reopen the original path.

## 2. Proposed protocol lifecycle

Introduce a distinct snapshot lifecycle rather than silently changing the existing one-shot request:

1. `CREATE_READ_SNAPSHOT(rootId, relativePath)`
   - Authenticate the named-pipe peer and bind the operation to the OS-derived client SID and session.
   - Resolve and validate the source using the existing pinned-root / HANDLE-relative path.
   - Copy the complete source byte sequence into a new service-private snapshot object.
   - Return an opaque 256-bit cryptographically random token, immutable total byte length, and expiry metadata. Never return the private object name or raw filesystem path.
2. `READ_SNAPSHOT_CHUNK(token, offset, maxBytes)`
   - Authenticate every request again.
   - Resolve the token only in the Broker's in-memory snapshot table.
   - Require exact client SID, session, and configured root identity binding.
   - Read only from the retained snapshot HANDLE; do not resolve or open the source path.
   - Preserve the established EOF rules: offset equal to size returns an empty completed chunk; offset greater than size is rejected; requested length is clamped to remaining bytes.
3. `CLOSE_READ_SNAPSHOT(token)`
   - Authenticate and require the same client binding.
   - Mark the entry closing, prevent new reads, wait for or cancel in-flight reads, then delete and close exactly once.
   - Closing an unknown, expired, or foreign token must not reveal whether another client's token exists.
4. Broker reaper
   - Expire snapshots on idle TTL and absolute lifetime.
   - Reap on service shutdown and remove abandoned files from prior crashes during trusted startup.
   - Reaper and request completion share one lifecycle lock/reference-count contract; no HANDLE may be closed while an I/O is in flight.

Existing `READ_FILE_CHUNK` remains the current one-request snapshot behavior until the new lifecycle passes acceptance. Do not claim cross-call continuity before then.

## 3. Snapshot construction and immutability

- Create snapshots only inside a dedicated service-owned directory beneath the independently pinned service configuration directory. The directory must have an exact protected DACL granting access only to the Broker service identity, SYSTEM, and Administrators; the client receives no direct access.
- Open the directory by HANDLE relative to the already pinned configuration directory. Create each object exclusively with an independently generated random leaf name; never derive a filesystem name from the client token.
- Use `BCryptGenRandom` (or an equivalently approved Windows CSPRNG) for both the opaque token and private object leaf. Token entropy must be at least 256 bits.
- Copy from the already validated source HANDLE into the private object, enforcing the snapshot size cap while copying. Flush the completed private object before publishing its token in the in-memory table.
- Keep the already validated source HANDLE open for the entire copy. The current HANDLE-relative open uses read-only access and `FILE_SHARE_READ` (not write/delete sharing); preserve and explicitly test that contract for snapshot creation. Windows share-mode compatibility should prevent a pre-existing writer/deleter from coexisting with this open and should prevent new write/delete opens while it remains open; if the source cannot be opened under that contract, fail closed. Do not close and reopen the source during capture.
- Capture source identity, size, and last-write metadata before and after the copy from that same still-open source HANDLE. If identity or relevant metadata changes, discard the private object and fail closed. These checks are defense in depth; the primary capture-coherence control is the restrictive source HANDLE sharing contract. Test writable memory-mapped views and provider/filesystem-specific behavior explicitly before claiming universal guarantees.
- Retain the private snapshot HANDLE in the table for all subsequent chunk reads. Do not close and reopen by name for each chunk.
- Validate the private object HANDLE and expected size before publishing. No client-supplied path, root ID, or filename is accepted by the chunk/close operations.

## 4. Initial conservative resource limits

These are proposed prototype defaults, not production tuning:

| Limit | Proposed value |
|---|---:|
| Maximum source/snapshot size | 16 MiB |
| Maximum chunk data | 256 KiB |
| Active snapshots per Broker | 8 |
| Active snapshots per authenticated client SID/session | 2 |
| Idle expiry | 60 seconds |
| Absolute lifetime | 5 minutes |
| Token entropy | 256 bits |
| In-flight reads per snapshot | 1 |

Reject a request before allocating/copying when a quota is already exceeded. Enforce checked arithmetic for offset + length and all size conversions. Limits must be configurable only through trusted service configuration in a future product design, not request fields.

## 5. Token and identity handling

- The token is an opaque bearer capability in addition to, not instead of, pipe peer authentication.
- Bind every table entry to the OS-authenticated client SID, TokenSessionId, and root ID/registry generation used at creation.
- A different SID or session cannot read or close the snapshot even if it learns the token.
- Compare token material in constant time. Prefer storing a cryptographic digest of the random token in the table rather than the raw token.
- Do not log tokens, private object names, or file contents. Normalize foreign/unknown/expired token failures to one non-disclosing error.
- A service restart invalidates all tokens. No snapshot survives a restart; stale private objects are removed during startup recovery.

## 6. Lifecycle state machine and cleanup ownership

States: `CREATING -> ACTIVE -> CLOSING -> DELETED`; failed creation transitions directly to cleanup and never publishes a token.

- Table insertion is the publication point and occurs only after the private object is fully copied, flushed, validated, and quotas are reserved.
- Each chunk operation obtains a reference while the entry is ACTIVE. Close/expiry changes the state to CLOSING and rejects new references.
- The final reference owner performs deletion and HANDLE close exactly once. No other path independently deletes or closes the same object.
- On copy failure, quota failure, token-table insertion failure, client disconnect during create, or Broker shutdown, delete the unpublished object and release every HANDLE.
- On expiry, reject new reads immediately; allow an already-started bounded read to reach a safe terminal point, then delete.
- Windows file deletion is namespace cleanup, not guaranteed physical secure erasure. The design must not claim forensic wiping.

## 7. Required acceptance before status can advance

The test-only prototype must include real Windows elevated integration tests for:

1. Normal create, multiple sequential chunks, exact EOF, beyond-EOF rejection, explicit close.
2. Original file modified in place to different-size and same-size content after snapshot creation; all subsequent chunks must still equal the original captured bytes.
3. Original file renamed, deleted, or replaced after snapshot creation; reads still return the captured bytes.
4. Token from another SID/session rejected; wrong root binding rejected.
5. Random/unknown, malformed, expired, closed, and replayed tokens rejected without information leakage.
6. Idle expiry and absolute expiry; expiry racing a chunk read; close racing a chunk read; no use-after-close or double cleanup.
7. Per-client and global quota boundaries, oversized source rejection, integer overflow, and chunk cap enforcement.
8. Source mutation during snapshot capture causes safe failure (or is otherwise proven to produce one coherent capture); no partial token is published.
9. Service stop with active snapshots and simulated crash/restart; all handles are released and stale private files are removed at next startup.
10. Private snapshot directory DACL, object DACL, no client direct access, no reparse traversal, and no client-controlled private object path.
11. Repeated create/close/expiry stress; no orphan files, handle growth, table leaks, or quota leaks.
12. Node Local MCP integration tests for the create/chunk/close lifecycle and fail-closed behavior.

Every test must assert exact cleanup. Run static analysis and MSVC `/W4 /WX`; then the elevated acceptance runner must report a cleanup-verified terminal state.

## 8. Open design risks / decisions

- A copy performed while another process writes the source can observe a mixed-time byte sequence. Before implementation, determine whether the accepted source mutation checks are sufficient for the product contract or whether a filesystem/provider-specific coherent snapshot primitive is required. Do not claim an atomic point-in-time snapshot based only on before/after size and timestamps.
- The 16 MiB cap is deliberately conservative. Larger files require a separate bounded streaming/snapshot-storage design and must not be solved by silently removing the cap.
- Snapshot table synchronization, reaper ownership, service shutdown, and overlapped I/O cancellation must be designed together. A simple timer or raw HANDLE map is insufficient.
- The service currently handles one request per pipe connection. The lifecycle protocol may keep one request per connection; continuity is through the opaque token and in-memory table, not a persistent client connection.
- No production installer, stable service config, or production handler is included in this design.

## 9. Decision and current status

The next implementation step is to integrate the accepted component into a versioned Broker request protocol and the Local MCP create/chunk/close flow. Keep the existing one-shot chunk path unchanged until end-to-end acceptance passes.

### Source HANDLE sharing acceptance — 2026-11-28

Added `snapshot-source-lock-test.c` and `run-snapshot-source-lock-test.cmd` to the isolated integrated-read probe. The local Windows x64/MSVC `/W4 /WX` test passed all cases:

- An active read-only source HANDLE opened with `FILE_SHARE_READ` blocks a concurrent writer.
- It also blocks a DELETE handle (and therefore the ordinary rename/delete path).
- A pre-existing writer causes the Broker-style read open to fail with `ERROR_SHARING_VIOLATION`.
- A writable memory-mapped view backed by a writer handle also prevents the Broker-style read open after the original writer HANDLE is closed.
- Output: `SNAPSHOT_SOURCE_LOCK_ACCEPTANCE_PASS failures=0`.

This supports the proposed source-capture gate on the tested local Windows filesystem: hold the same restrictive source HANDLE through the complete copy, and fail closed if it cannot be acquired. It is not yet a proof for every filesystem/provider or a complete snapshot lifecycle acceptance. The test cleaned its temporary file and generated build outputs.

### Snapshot Manager component acceptance — 2026-11-28

Implemented the isolated native manager in `.native-probe/broker-v2-integrated-read/snapshot-manager.{h,c}` with 256-bit CSPRNG tokens, SHA-256 token digests, SID/session/root binding, a protected per-manager private directory, delete-on-close backing files, retained snapshot HANDLEs, 16 MiB/256 KiB limits, 8-global/2-per-client quotas, idle/absolute expiry checks, and shutdown cleanup. Manager operations are serialized by one exclusive SRW lock; this is intentionally correctness-first and limits concurrency while copying/reading.

The local x64 MSVC `/W4 /WX` acceptance passed: same-size source mutation, original rename/delete after capture, multi-chunk stability, EOF/beyond-EOF, wrong SID/session/root, unknown token, explicit close, quotas, idle expiry, oversized input, 25 read-versus-close races, and verified shutdown cleanup. The source-lock acceptance also passed. Full details and exact scope are in `docs/BROKER-READ-SNAPSHOT-MANAGER-ACCEPTANCE.md`.

Important limitations: this manager is not yet wired into `broker-v2.c`, the framed request codec, the native client, or Local MCP. Absolute expiry has not been independently timed, crash/forced-termination cleanup is not yet tested, and service-account DACL integration is still pending. The component-level DACL test uses the current test process SID as the configured service SID.

`file_read_chunk` remains **Partial**. Phase 1 remains **IN PROGRESS / NOT ACCEPTED**. Production remains **NO-GO**. This document does not authorize push, PR state changes, deployment, or production workspace migration.
