# Broker v2 relative-path and HANDLE-chain research

This directory contains test-only research components. Nothing here is connected to the
Raya Local MCP production handlers or installed as a persistent service.

## Lexical path gate

`relative-path.c` rejects rooted paths, alternate separators, empty components,
dot components, Win32-invalid characters, trailing dots/spaces, alternate data
stream syntax, and reserved DOS device names. It is a lexical check only.

## Configured root registry and request-scoped HANDLEs

`root-registry.c/.h` is a test-only configured-root binding layer:

- Service configuration supplies a fixed list of 1..8 `rootId -> absolute path`
  pairs. Request data supplies only the rootId and a validated relative path; it
  never supplies an absolute filesystem path.
- Root IDs are syntax-checked and duplicates rejected. Configured paths must be
  absolute; each root is opened once with `FILE_FLAG_OPEN_REPARSE_POINT` and
  checked through the returned HANDLE for disk directory type, non-reparse and
  non-delete-pending state. The root HANDLE is retained until registry shutdown.
- A READ_FILE request resolves its rootId, opens parent components relative to the
  pinned root, opens the final regular file relative to the pinned parent, and
  transfers ownership of the final file HANDLE to the request context.
- GET_FILE_INFO, READ_FILE_CHUNK and READ_FILE_TAIL use the same final-file
  HANDLE path. Chunk reads use a checked 64-bit offset and exact bounded length;
  tail reads return up to the requested final bytes; metadata is read from the
  same validated HANDLE. NtReadFile uses an explicit byte offset, avoiding a
  mutable shared file pointer; per-context I/O and close are serialized.- A LIST_DIRECTORY request resolves its rootId and pins the requested directory
  through the HANDLE chain; an empty relative path binds to the configured root.
- Active request contexts hold a registry reference. Shutdown returns ERROR_BUSY
  until all contexts close. A context closes its file and directory-chain HANDLEs
  before releasing the registry reference.
- `build-root-registry-context-tests.cmd`: 276 assertions for two-root binding,
  read/list dispatch, root-level and nested file opens, GET_FILE_INFO, chunk/tail reads, metadata, invalid ranges, unknown root rejection,
  invalid paths, size cap, directory-vs-file rejection, WORKSPACE_ROOTS rootId-only enumeration, workspace_list per-root isolation/truncation, context close/double-close,
  shutdown while active, root namespace pinning, atomic invalid-config rejection,
  and 64 synchronized Begin/Close lifecycle races.
  Configured-root symbolic-link creation is explicitly skipped locally when
  ERROR_PRIVILEGE_NOT_HELD (1314); CI exercises this rejection.

The plain `raya_root_registry_init` path does not enforce owner/DACL policy. The
separate `raya_root_registry_init_secure` test API validates each configured
root, copies the expected service/client SIDs into registry-owned storage, and
enables per-request validation of every opened descendant directory and final
file HANDLE. It does not authenticate the caller, derive the real service SID,
load production configuration, or integrate with Node handlers. Configured
paths remain trusted service configuration and must not come from request
payloads. It is not Production acceptance.

## Phase 1 operation acceptance matrix

See docs/PHASE1-FILESYSTEM-OPERATION-ACCEPTANCE-MATRIX.md for the explicit 15-operation production acceptance matrix, current research evidence and per-operation remaining gates.

## Read-only operation contracts

See read-only-operation-contracts.md for the 20-byte REQUEST schema and the current READ_FILE, GET_FILE_INFO, READ_FILE_CHUNK, READ_FILE_TAIL and LIST_DIRECTORY research contracts, including their limits and non-acceptance boundaries.

## Workspace root discovery

The request protocol defines WORKSPACE_ROOTS as a rootless operation: its
REQUEST contains neither rootId nor relative path. The test-only registry returns
a bounded little-endian payload containing a 16-bit root count followed by
one-byte ASCII rootId lengths and rootId bytes. Only stable IDs are exposed;
configured absolute filesystem paths are never serialized. Unknown or closed
registries fail closed. The request-context opener intentionally rejects this
metadata-only operation because it does not open a filesystem object.

- `build-root-registry-context-tests.cmd` also covers root list encoding, stable
  ID order, absence of absolute paths, undersized output buffers, and rejection
  after registry shutdown.
- build-request-error-tests.cmd: 69 assertions, including rootless
  WORKSPACE_ROOTS request round-trip and rejection of caller-supplied rootId/path.

This is only the native protocol/registry seam. No UI, user-facing root picker,
Node handler, named-pipe dispatch or production workspace configuration is wired.
## Workspace listing across configured roots

raya_root_registry_list_roots is a test-only adapter for the no-path
workspace_list behavior. It snapshots the configured root IDs and pinned root
HANDLE values under the registry lock, increments the active registry reference,
then opens a separate identity-verified directory HANDLE view for each root.
Each root is enumerated independently; one root's failure is mapped to a
bounded RAYA_ERROR category and does not suppress the other roots.

- Returns stable root IDs and relative entry names only; never absolute paths.
- Each root returns at most the requested 1..64 entries from its first OS page.
- A second page probe determines whether more entries exist; the probe page is
  discarded and the result marks truncated=true. This is a bounded first-page
  summary, not a continuation/session implementation.
- The active registry reference prevents shutdown while all roots are processed.
- raya_workspace_list_free releases every page.
- The 276-assertion root-registry suite covers two-root listing, separate results,
  truncation, per-root error isolation, cleanup and active-reference release.

This is not production workspace_list integration: no framed request dispatcher,
client authentication, Node handler, UI or production ROOTS loading is connected.
## Configured-root owner and DACL policy

raya_validate_root_security validates the security descriptor obtained from the
already-open root HANDLE. The owner must equal the expected service SID; the DACL
must be present and protected; exactly four ACEs must exist, all ACCESS_ALLOWED
with OBJECT_INHERIT_ACE | CONTAINER_INHERIT_ACE:
- service SID: FILE_ALL_ACCESS
- SYSTEM: FILE_ALL_ACCESS
- Administrators: FILE_ALL_ACCESS
- authorized client SID: the explicit read-only mask used by the Broker policy

Unknown trustees, broad principals, duplicate ACEs, deny/callback ACEs, wrong
masks, wrong inheritance flags, missing DACL, unprotected DACL and wrong owner
are rejected. `raya_root_registry_init_secure` opens configured roots and validates
every root before returning a usable registry; on any failure it closes all
opened root HANDLEs and fails atomically.

The secure registry copies the expected service and client SIDs into its own
fixed-size storage, so caller-owned SID buffers may be released after init. For
every secure request, the registry validates the actual opened HANDLEs, not path
strings: each directory in the HANDLE chain must have an unprotected inherited
DACL with exactly the four expected inherited allow ACEs; directory ACE flags
must be `INHERITED_ACE | OBJECT_INHERIT_ACE | CONTAINER_INHERIT_ACE`, while
regular-file ACE flags must be `INHERITED_ACE`. The owner must remain the service
SID and the masks/trustees must exactly match the root policy. A protected child,
extra trustee (including Everyone), explicit/non-inherited ACE, wrong owner or
changed mask is rejected with `ERROR_ACCESS_DENIED`. No descendant ACL is
silently rewritten or normalized: pre-existing nonconforming objects fail
closed when a request attempts to open them. The file and directory opens request
`READ_CONTROL` so the same validated HANDLE can supply its security descriptor.

- `build-root-security-policy-tests.cmd`: 67 assertions for the root descriptor,
  inherited nested directory/file descriptors, protected child directory and
  file DACLs, an unexpected Everyone trustee, and secure request-path enforcement.
- The local fixture uses the current process user SID as the test service owner
  and LocalService as the test client. It validates the policy primitive, not
  Windows service identity. The caller must independently authenticate the
  actual service process and obtain the authorized client SID from trusted policy.
- This is still a test-only API. It is not wired to the production service's
  client.policy loading or authenticated pipe peer identity.
## HANDLE-relative directory chain

`handle-chain.c` takes a borrowed, already-authorized root directory HANDLE and a
validated relative directory path. It opens each component individually using
`NtCreateFile` with the preceding directory HANDLE as `OBJECT_ATTRIBUTES.RootDirectory`.
Each open requests a directory plus `READ_CONTROL`, uses `OBJ_DONT_REPARSE` and
`FILE_OPEN_REPARSE_POINT`, and validates directory/reparse/delete-pending state
through the returned HANDLE. `READ_CONTROL` lets the secure registry validate
the descendant DACL on this same opened HANDLE. The chain retains every opened directory HANDLE until
the caller closes it. Intermediate handles are opened with read sharing only so a
concurrent rename/delete requiring incompatible access is denied while the chain
is retained.

## HANDLE-relative directory enumeration

`raya_enumerate_directory_page` enumerates one 64 KiB page from an already-open
directory HANDLE using `GetFileInformationByHandleEx(FileIdBothDirectoryInfo)`.
It validates each record's offset, alignment, filename length, supported leaf-name
policy, and nonnegative size metadata before returning any entries. It returns
bounded metadata and names only; it does not open or traverse listed directories.
Reparse entries are reported by attributes and must not be traversed without a
separate handle-relative open and same-HANDLE revalidation.

- Entry cap: 1..1024 per returned page. If the OS page contains more entries than
  requested, it fails explicitly with `ERROR_MORE_DATA`; the cursor may have
  advanced, so the caller must restart on the same handle with a larger cap.
- `ERROR_NO_MORE_FILES` becomes explicit `done=true`.
- `restart=TRUE` uses `FileIdBothDirectoryRestartInfo` to reset the same handle's
  cursor.
- Each root-level LIST_DIRECTORY context owns its own verified root HANDLE view; nested contexts already own separate component HANDLEs. The page must be zero-initialized before first use. Always call
  `raya_free_directory_page` after use. Serialize enumeration calls on one
  directory HANDLE because its cursor is shared.
- Enumeration is not a snapshot. On the current NTFS host, creating a new child
  succeeded while the directory HANDLE was open, even though renaming the
  directory itself was blocked. Concurrent create/delete/rename can therefore
  change which entries appear across pages; callers must not assume snapshot
  semantics or use returned names as authorization.
- `build-directory-enumeration-tests.cmd`: 39 assertions (plus four when
  directory symbolic-link creation is permitted) over 1,200 files across multiple
  pages, restart, over-cap failure, empty-directory end, invalid handles, and
  directory rename pinning. Directory symbolic-link creation was explicitly
  skipped on this host because Windows returned ERROR_PRIVILEGE_NOT_HELD (1314);
  CI's symbolic-link-capable runner exercises reparse-entry reporting.

## Final regular-file open

`raya_open_single_link_regular_file` opens one validated path component relative
to a pinned parent directory HANDLE. It requests a non-directory open plus
`READ_CONTROL`, does not follow reparse points, and validates the resulting HANDLE for disk-file type,
non-directory/non-reparse status, non-delete-pending state, nonnegative bounded
size, and exactly one hard link. The returned HANDLE is the one intended for the
subsequent read; the caller owns and must close it.

The link count is an observation made on the opened file HANDLE. Windows permits
a hard link to be created after that check, even while this read HANDLE remains
open. The test demonstrates that the existing HANDLE continues to reference the
same file object and that a subsequent open rejects the now-multi-link file.
This helper therefore does not claim to prevent all future link-count changes or
provide a volume-wide hard-link prohibition. Whether that residual behavior meets
the final product policy remains an explicit security acceptance question.

## I/O cancellation, deadlines and reaper experiments

- `build-io-lifecycle-model.cmd`: pure C state-machine tests (34 assertions) for
  synchronous/pending completion, cancellation races, late completion, exactly-once
  reaping, unresolved-operation retention, registry admission caps, and shutdown admission.
- `build-deadline-tests.cmd`: 20 deterministic assertions for one monotonic
  request deadline, per-frame budgets capped by the remaining overall time, zero
  timeout rejection, and overflow-safe deadline creation.
- `build-overlapped-pipe-lifetime-tests.cmd`: disposable local named-pipe experiment
  using real Windows overlapped ReadFile and CancelIoEx (23 assertions). It verifies
  pending-read cancellation reaches ERROR_OPERATION_ABORTED, normal completion returns
  the exact payload, late CancelIoEx after completion returns ERROR_NOT_FOUND, a
  cancel/completion race reaches one terminal outcome, and two timed-out pending reads
  are canceled/reaped using a shared 500 ms request deadline with 200 ms per-frame caps.
- `build-overlapped-pipe-reaper-tests.cmd`: four independent pending named-pipe
  reads backed by heap-allocated OVERLAPPED/buffer/event/pipe-handle records
  (42 assertions). The request side requests cancellation and returns without
  touching those resources. A single reaper thread observes all completions, validates
  terminal cancellation, closes each event and both pipe handles, and releases each
  record exactly once. If the reaper's five-second grace wait expires, it retains
  ownership and waits for actual completion rather than freeing pending resources.
- The real named-pipe tests use disposable in-process pipes only. They do not install
  a service, touch a workspace, integrate with Broker, or establish behavior for
  every Windows driver or every supported Windows release.
- The reaper prototype uses per-operation events and a bounded four-operation
  registry. This demonstrates a simple ownership path for the experiment, not a
  final throughput architecture decision. A production cap and whether IOCP is
  preferable remain to be determined.

## Bounded read protocol

- `read-frame.h/.c` implements the 16-byte RYA2 envelope with explicit
  little-endian field encoding; no packed-struct casts or untrusted pointer casts.
- The decoder rejects bad magic/version/type, truncated headers/payloads, trailing
  bytes, and payloads above 16 KiB.
- REQUEST payload: 20-byte fixed header (operation u16, rootId length u16, UTF-16
  path code-unit length u16, reserved u16=0, offset u64 LE, length u32 LE), followed by a 1..64-byte ASCII rootId
  and relative UTF-16LE path. RootId syntax is [A-Za-z0-9_-]. All file operations require
  a nonempty relative path; LIST_DIRECTORY may use an empty path to list the root. READ_FILE and GET_FILE_INFO require zero offset/length; READ_FILE_CHUNK requires a nonzero bounded length and checked 64-bit offset; READ_FILE_TAIL requires a nonzero bounded length and zero offset.
  The parser validates UTF-16 surrogate pairs and delegates path syntax to the
  relative-path gate.
- ERROR payload: numeric code u32, retryable u8, three reserved zero bytes. Codes
  are BAD_REQUEST, UNKNOWN_ROOT, NOT_FOUND, ACCESS_DENIED, UNSUPPORTED_OPERATION,
  RESOURCE_LIMIT, and INTERNAL. ERROR is a terminal sequence-zero frame and is
  acknowledged with the matching sequence-zero ACK; no raw OS error or path is sent.
- Response TX/RX implements RESPONSE_HEADER, sequential DATA, END, and one ACK per
  frame. ACKs echo the acknowledged sequence in both the ACK frame header and its
  fixed four-byte little-endian payload.
- Response bounds: 256 KiB body, 16 KiB chunk, no more than 16 DATA frames. All
  chunks must have the exact expected size, including the final short chunk.
- `build-read-frame-tests.cmd`: 57 pure C assertions for wire layout, malformed
  frames, response boundaries, ACK validation and response sequencing.
- `build-request-error-tests.cmd`: 69 assertions for REQUEST/ERROR payload
  contracts, rootId syntax, relative path and UTF-16 validation, reserved fields,
  frame sequencing, error-code bounds, and terminal ERROR acknowledgement.
- build-message-pipe-frame-transport-tests.cmd: 109 actual Windows message-mode
  pipe assertions. It transfers zero bytes, chunk-plus-one, and exactly 256 KiB
  through one-message-per-frame with an ACK for each frame; exercises REQUEST and
  terminal ERROR over the pipe; and runs an end-to-end READ_FILE request through
  configured-root resolution, request-scoped HANDLE acquisition, file read,
  RESPONSE_HEADER/DATA/END frames, and an ACK for each response frame. It also
  verifies ERROR_MORE_DATA on an undersized read, rejects a truncated frame, and
  fails closed on disconnect between frames.
- The original message-mode transport harness remains synchronous. The new, separate overlapped server-side response exchange exercises frame reads and writes against one request deadline; it is still test-only, not a production dispatcher or shared reaper.

## Overlapped message-mode reads

overlapped-message-frame-tests.c adds a real Windows message-mode pipe experiment with FILE_FLAG_OVERLAPPED. It applies one monotonic request deadline and per-frame cap to ACK reads, covers delayed success, deadline sharing, ERROR_MORE_DATA and disconnect, and tests both safe synchronous cancellation drain and heap-owned timeout handoff. On timeout the request transfers the pending OVERLAPPED, event, buffer and pipe HANDLE to a per-operation reaper thread, then returns with a caller-owned completion ticket. The reaper observes terminal completion before closing/freeing resources. The outstanding reaper-operation cap is four; a fifth operation is rejected with ERROR_BUSY. This is a test prototype using one reaper thread per timed-out operation, not a shared persistent reaper or final IOCP architecture. A focused TX/RX test now drives a real response header ACK through the heap-owned overlapped read, then forces a DATA ACK timeout and verifies reaper handoff; the complete server-side TX/RX exchange is now covered by a separate test-only path below; the application/service transport remains unintegrated.

- build-overlapped-message-frame-tests.cmd: 95 assertions for overlapped message-mode reads/writes, complete server-side response/ACK exchange, 256 KiB transfer, write backpressure/cancellation, heap-owned timeout handoff, reaper cleanup, four-operation cap, deadline sharing, ERROR_MORE_DATA and disconnect.
## IOCP message-pipe transport experiment

`iocp-message-pipe-transport-tests.c` is a separate test-only full-duplex IOCP experiment. It opens both ends of a local message-mode named pipe for overlapped I/O, associates both handles with one completion port, and validates paired write/read completions using distinct completion keys. It exercises both synthetic transport markers and the actual RYA2 RESPONSE_HEADER/DATA/END codec and TX/RX state machine, including per-frame ACK validation.

- `build-iocp-message-pipe-transport-tests.cmd`: 14 assertions for full-duplex exchange, actual RYA2 response framing and sequencing, zero-byte/chunk-plus-one/256 KiB bodies, REQUEST payload round-trip, terminal ERROR and ACK, four concurrent clients sharing one completion port, IOCP wait timeout, targeted cancellation, terminal completion drain, cancel-versus-arrival race, peer writer termination, and completion-port shutdown after drain.
- Recorded local x64/MSVC evidence dated 2026-12-05: 30 consecutive executions passed (420 assertions, zero failures). This review inspected the source and harness but did not independently reproduce that 30-run claim. A 2026-12-08 rerun attempt stopped before compilation because `cl.exe` was unavailable in the current process.
- This is not a production worker pool or operation registry. Malformed REQUEST/ERROR payload and sequence cases, bounded multi-request admission, multiple IOCP worker threads, overlapped connect lifecycle, and the complete protocol disconnect/error matrix remain unimplemented. See `iocp-transport-design.md` for ownership rules and remaining gates.

## Test commands

Run from an x64 Native Tools Command Prompt:

- `build-and-test.cmd`: MSVC x64 lexical path tests (25 cases).
- `build-handle-chain-tests.cmd`: nested HANDLE-relative directory opens,
  traversal rejection, rename blocking, final-file open, size cap, directory
  rejection, hard-link detection, active-handle stability after link-count change,
  and directory-junction rejection.
- `build-directory-enumeration-tests.cmd`: HANDLE-relative multi-page directory
  enumeration (39 assertions; four additional if symlink creation is permitted).
- `build-root-registry-context-tests.cmd`: configured rootId binding and
  request-scoped HANDLE lifecycle (276 assertions, including 64 synchronized
  Begin/Close races; one reparse-root assertion is skipped locally when symlink
  creation is unavailable).
- `build-io-lifecycle-model.cmd`: synthetic lifecycle model (34 assertions).
- `build-deadline-tests.cmd`: request/per-frame deadline arithmetic (20 assertions).
- `build-overlapped-pipe-lifetime-tests.cmd`: actual named-pipe cancellation and
  deadline experiment (23 assertions).
- `build-overlapped-pipe-reaper-tests.cmd`: heap-owned operation/reaper
  experiment (42 assertions).
- `build-read-frame-tests.cmd`: bounded read-frame codec and response state
  machine (57 assertions).
- `build-request-error-tests.cmd`: REQUEST/ERROR payload contracts (69 assertions), including WORKSPACE_ROOTS plus five read-only operation schemas and offset/length bounds.
- `build-message-pipe-frame-transport-tests.cmd`: message-mode pipe framing
  experiment (123 assertions), including end-to-end READ_FILE, rootless WORKSPACE_ROOTS discovery, and disconnects at four protocol phases.
- build-overlapped-message-frame-tests.cmd: overlapped message-mode ACK/deadline
  experiment (95 assertions), including full overlapped-server RESPONSE_HEADER/DATA/END plus per-frame ACK exchange for zero-byte, chunk-plus-one and 256 KiB bodies, peer disconnect, write backpressure/cancellation and terminal completion drain.
- `build-iocp-message-pipe-transport-tests.cmd`: full-duplex IOCP message-pipe transport (14 assertions): marker exchange; RYA2 RESPONSE_HEADER/DATA/END with per-frame ACKs; zero-byte, chunk-plus-one and 256 KiB bodies; REQUEST round-trip; terminal ERROR and ACK; four concurrent clients sharing one completion port; timeout, cancellation/drain, cancel-versus-arrival race and shutdown after drain.

## Consolidated test runner

Run the complete native research suite from any PowerShell session on a Windows
host with Visual Studio Build Tools installed:

```powershell
powershell.exe -NoProfile -ExecutionPolicy Bypass -File .\run-all-broker-v2-tests.ps1
```

The runner discovers the latest Visual Studio installation with vswhere,
initializes the x64 MSVC environment for every build, executes all 14 native
build/test scripts, and repeats the overlapped message-frame and IOCP executables five
additional times each. It fails fast per check while continuing the remaining
checks, writes an individual log per invocation plus a CSV summary under the
user TEMP directory, and returns a nonzero exit code if any check fails.
Override repeat counts with `-OverlappedRepeatCount N -IocpRepeatCount M`.

Recorded 2026-12-05 local consolidated-run evidence: 24/24 invocations passed (14 suite scripts, five overlapped-frame repeats, and five IOCP repeats). Logs were not independently revalidated in this review.
The IOCP suite's separate 30-run / 420-assertion result is also a historical recorded claim; it was not independently reproduced in this review. Suites that emit machine-readable assertion
summaries reported at least 1,404 passing assertions and zero failures across
the 22 logs with explicit assertion totals. Two legacy suites report named
PASS checks without a numeric aggregate. This is local Windows evidence; CI
must independently validate any future pushed commit.

## Not yet established

This is not production acceptance. The secure test-only registry now validates
root and opened-descendant owner/DACL policy, but it does not authenticate callers
or connect the expected SIDs to a production pipe peer. Remaining work includes a bounded production IOCP worker/operation registry,
request/peer authentication, full async disconnect/cancellation races, production
root configuration and
request identity binding, directory enumeration consistency under concurrent
mutation, write/edit/move semantics, broader adversarial race testing, and a
decision on the residual hard-link mutation behavior. None of the native I/O,
root-registry or frame-codec experiments is integrated into the Broker service
or Raya Local MCP handlers.
