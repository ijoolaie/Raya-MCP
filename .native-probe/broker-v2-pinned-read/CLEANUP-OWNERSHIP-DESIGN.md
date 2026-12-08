# Broker v2 fixture cleanup ownership design

Status: design only; not implemented or accepted.
Scope: disposable PR #19 native probe fixtures and their elevated test runner.
Production runtime: out of scope and must remain unchanged.

## 1. Security objective

Cleanup may modify or remove a resource only when the current invocation can prove both:
1. the resource was created by this invocation; and
2. the live operating-system object is still the exact object recorded at acquisition.

A matching service name or filesystem path is never sufficient authority. A manifest is an ownership record, not a substitute for checking the live object. Any missing, malformed, stale, inaccessible, or mismatching evidence means **refuse cleanup and retain the object**.

The safety property is stronger than successful cleanup: on every collision, interruption, replacement, or partial failure, unrelated objects must retain their identity, contents, owner, DACL, service configuration, and running state.

## 2. Run identity and manifest

- Generate a cryptographically random run ID (at least 128 bits) once, before acquiring any privileged resource. Do not derive it from a timestamp, PID, username, or predictable counter.
- Derive a service name and all fixture paths from that run ID. Enforce Windows service-name and path-length limits before acquisition. Never fall back to the historical fixed names.
- Create a dedicated per-run directory with a protected DACL granting access only to the elevated test principal, SYSTEM, and Administrators. Reject reparse points. Open and retain its directory HANDLE.
- Create the manifest with create-new semantics (no overwrite, no open-if). Keep the manifest HANDLE open with restrictive sharing and validate its owner, protected DACL, file type, volume serial, and file ID.
- Record each resource only after its creation succeeds and its identity has been queried through a HANDLE or authoritative service configuration query. Flush the manifest record to durable storage before proceeding to the next dependent acquisition.
- Manifest records are append-only state transitions. A record must include run ID, resource kind, exact derived name, acquisition state, volume serial and file ID for filesystem objects, expected object type, expected owner SID, expected protected DACL fingerprint, and (for services) service account/SID type/configured image path plus image file identity.
- Do not store credentials, access tokens, private keys, or arbitrary command strings in the manifest. The manifest is not a general-purpose execution plan.
- A manifest copied from another machine, run, or directory is invalid. Bind it to the retained per-run directory identity and verify that binding on every reopen.

## 3. Acquisition state machine

Each resource follows:

    NOT_CREATED -> CREATE_ATTEMPTED -> CREATED_AND_IDENTIFIED -> VERIFIED -> CLEANUP_STARTED -> DELETED

- CREATE_ATTEMPTED is not proof of ownership. A crash or error in this state must not authorize deletion by name.
- Only CREATED_AND_IDENTIFIED or VERIFIED records with a matching live object can authorize cleanup.
- If creation succeeds but identity capture or durable manifest recording fails, stop the test. Do not guess which object to delete. Retain the object and report its name/run ID for manual inspection.
- A resource can be marked DELETED only after the deletion operation is confirmed against the same object identity. A path becoming absent is not sufficient proof that the recorded object was deleted.
- Dependencies are cleaned in reverse acquisition order. If a dependent resource cannot be safely stopped or removed, retain its dependencies too unless their independent deletion is proven safe.

## 4. Service ownership checks

Before stopping or deleting a service:
- Require a valid current-run manifest record in VERIFIED state.
- Query the service configuration and verify the exact derived service name, expected virtual service account, service SID type, start type, and configured image path.
- Open/query the configured image and verify its volume/file identity against the manifest; verify the image is inside the current run's image directory by handle-relative identity, not string-prefix comparison.
- Verify the service's current process image and service association where the service is running. If the service is running under an unexpected PID, account, image, or configuration, refuse.
- Re-query immediately before each destructive service-control operation. If configuration changes between checks, stop.
- Never run sc delete, Stop-Service, or equivalent against a service discovered only by a fixed or derived name without these checks.
- If service deletion is asynchronous or marked for deletion, wait for confirmed absence and verify that no process belonging to the recorded image remains. Do not infer completion from a successful command exit code alone.

## 5. Filesystem identity and deletion

- Open each candidate relative to a retained, validated parent-directory HANDLE. Use flags that open the reparse point itself and prevent traversal through reparse points; reject reparse points rather than following them.
- Query identity from the opened HANDLE: volume serial, file ID, object type, link count where relevant, owner SID, DACL, and reparse attributes. Compare every field required by the manifest.
- Do not perform a path-based security change followed by a separate path-based delete. That creates a replacement race between validation and mutation.
- If permissions must be changed to permit deletion, change them through the already validated HANDLE using handle-based security APIs. Re-query the same HANDLE after the change and before deletion.
- Delete using a disposition operation on the validated HANDLE (for example, an appropriate SetFileInformationByHandle disposition class supported by the target Windows versions). Do not call DeleteFileW or RemoveDirectoryW on the original string path after validation.
- Keep the parent HANDLE pinned for the complete operation. Verify the child's parent relationship and identity while operating relative to that parent. Never trust a lexical path prefix as proof of ancestry.
- Handle hard links explicitly. If a resource's deletion semantics could affect another name, require a recorded single-link invariant or a safe strategy that removes only the owned directory entry. A link count check alone is not atomic unless the same HANDLE and operation semantics close the race.
- If the required Windows API cannot provide the necessary same-object guarantee for a particular object type, do not attempt automatic cleanup of that object. Retain it and report manual remediation.

## 6. PowerShell runner behavior

- The runner creates the run ID and protected manifest before resource acquisition and passes only the run ID/manifest location to setup and cleanup.
- Remove both unconditional outer finally cleanup and broad cleanup from setup's catch block. The outer finally may restore process-local state (such as Pop-Location) but must not delete resources.
- Setup failure invokes a single cleanup coordinator only if the manifest contains verified resources for this run. Failure before first acquisition is a no-op.
- Cleanup reads and validates the manifest, verifies every live object again, and processes only resources in verified states. It must not enumerate fixed historical names and decide that existence means ownership.
- Cleanup errors must not overwrite the original setup/test exception. Report the original failure, cleanup failures, and exact retained resource identities separately.
- Do not remove build outputs outside the run-owned directory as part of elevated fixture cleanup. Build outputs in the source worktree are not privileged fixture resources and require a separate explicit local build-clean action.

## 7. Required negative tests

Run only in a disposable, revertible VM after implementation. Every test must assert that the unrelated object is unchanged, including identity, content, owner, DACL, service configuration, and running state as applicable.

1. Pre-existing service with the derived name.
2. Pre-existing file/directory at each derived fixture path.
3. Failure before first resource acquisition.
4. Failure immediately after each successful resource creation but before manifest flush.
5. Failure immediately after each durable manifest transition.
6. Manifest missing, malformed, truncated, replaced, copied, wrong owner, or wrong DACL.
7. Same-name file/directory replacement after identity capture.
8. Parent-directory replacement and reparse-point substitution.
9. Service account, SID type, start type, image path, image identity, or process identity mismatch.
10. Hard-link creation or link-count change between admission and cleanup.
11. Access denied or sharing violation at each cleanup step.
12. Service marked for deletion, service stop timeout, and process-exit timeout.
13. Cleanup interruption and rerun (idempotence without deleting a replacement object).
14. A failed cleanup of one resource must not cause broad deletion of remaining names.

## 8. Acceptance gates

- Static review confirms no destructive fixed-name cleanup remains.
- Unit/native tests cover manifest parsing, state transitions, identity mismatch, and fail-closed behavior.
- Windows integration tests prove handle-relative identity and deletion semantics on supported filesystems.
- Failure-injection matrix passes in a disposable VM snapshot.
- A second independent review verifies the cleanup code and evidence.
- Only then may elevated acceptance be rerun. Passing cleanup tests does not establish production integration or Phase 1 acceptance.

## 9. Current disposition

The current PR #19 scripts and C cleanup do not satisfy this design. This document is a design proposal only; it does not change runtime code, authorize elevated execution, or claim acceptance. Until implemented and independently validated, elevated setup/cleanup must remain blocked.

## 10. Source-level Windows API feasibility review (read-only)

The current source already contains useful primitives, but they are not wired into cleanup:

- `open_relative_regular` and `open_relative_directory` dynamically resolve `NtCreateFile`, use the retained parent HANDLE as `OBJECT_ATTRIBUTES.RootDirectory`, and request `OBJ_DONT_REPARSE` plus `FILE_OPEN_REPARSE_POINT`. This is a starting point for handle-relative acquisition, not yet a complete deletion proof. Native status values are currently collapsed to `ERROR_ACCESS_DENIED`; any new cleanup path should preserve/report the NTSTATUS for diagnosis.
- `GetSecurityInfo(handle, SE_FILE_OBJECT, ...)` is already used to inspect security on opened handles. A future cleanup implementation can investigate the corresponding handle-based `SetSecurityInfo`; it must never fall back to `SetNamedSecurityInfoW` after identity validation.
- `SetFileInformationByHandle(..., FileDispositionInfo, ...)` is already used to delete a private temporary snapshot through the same file HANDLE. This proves the codebase has a handle-disposition pattern for a file. It does **not** prove the required behavior for directories, all sharing modes, hard links, or the supported Windows/filesystem matrix. Those remain explicit integration-test gates.
- The current source does not use `FILE_ID_INFO` / `FileIdInfo`, `FILE_DISPOSITION_INFO_EX`, or `NtSetInformationFile`. It therefore does not currently record volume/file identity for cleanup. Add identity capture only after deciding the minimum supported Windows version and testing the exact filesystem semantics; do not assume a link-count observation is race-free.
- The native probe is compiled with `_WIN32_WINNT 0x0601`. Any use of newer disposition flags or structures must be dynamically gated or accompanied by an intentional minimum-OS change; do not silently assume newer SDK declarations imply runtime support.

### Service Control Manager limitation

A service is not a filesystem object: file IDs and file-handle disposition do not identify or delete it. Current code uses none of `LockServiceDatabase`, `OpenServiceW`-handle-based deletion, or service configuration revalidation. A safer candidate protocol is to use a cryptographically unique service name and run marker, acquire the SCM database lock, open the exact service, validate its configuration/description and image identity, control/delete through that service HANDLE while the database remains locked, then confirm the recorded process has exited. The implementation must verify the documented lock scope and behavior for service configuration/start/stop operations; the lock must not be described as freezing service runtime state. If the SCM APIs cannot establish a sufficiently strong same-object guarantee under the tested concurrency model, automatic service deletion must remain disabled and require manual remediation.

### Concrete source gaps confirmed

1. C cleanup is entirely path-based: it changes owner and DACL by name, then deletes by name.
2. C cleanup enumerates eight fixed historical paths and treats existence as sufficient reason to mutate them.
3. PowerShell cleanup stops and deletes the service by fixed name before validating its account, SID type, start type, image, or run ownership.
4. Setup's broad catch invokes that cleanup even when preflight refused because a colliding service/path already existed.
5. The outer runner's unconditional finally invokes cleanup even if build or pre-setup tests failed before any resource acquisition.
6. Build outputs in the worktree are deleted by the elevated cleanup script even though they are not privileged fixture resources.

### Acquisition and partial-failure details confirmed in the native source

The current native acquisition routines are multi-step and non-transactional:

- `prepare_fixture` creates the root directory first, then creates the independent config directory/policy file, then writes the payload. A later failure can leave earlier resources behind.
- `install_image` creates the image directory, copies the executable, then changes the copied image owner using the path-based `SetNamedSecurityInfoW`. A failure after either creation can leave a partial image fixture.
- The standalone `--cleanup` command accepts no run ID or manifest argument. It can therefore be invoked without proving that the caller owns any of the fixed-name resources.
- `write_file_secure` and `create_config_directory` should be reviewed individually before any acquisition rewrite; this source pass did not establish that their internal create/flush/rollback behavior is sufficient for crash recovery.

Additional helper-level findings:

- `write_file_secure` uses `CREATE_NEW`, writes and flushes through the returned HANDLE, then closes it. If writing or flushing fails, it returns failure but leaves the newly created file in place; it does not return the HANDLE or identity to its caller.
- `create_config_directory` creates the directory and then calls `write_file_secure`. If policy creation/write fails, the directory (and potentially a partial policy file) can remain.
- `install_image` applies the copied executable's owner using `SetNamedSecurityInfoW(BIN_EXE_PATH, ...)`, introducing another path-based security mutation in the acquisition path, not only cleanup.

The first implementation slice should therefore avoid a broad rewrite of all setup operations. Introduce a narrowly scoped ownership/acquisition abstraction and test it independently; then migrate one resource kind at a time. Any resource created before its identity is durably recorded must be reported as an orphan and retained, not cleaned up by guessing its fixed or derived name.

At the time of this design review, no implementation or tests had been run. The implementation and focused test status are recorded in the section below; elevated acceptance remains blocked.

## Narrow first prototype: same-process regular file only

The source review identifies an existing in-repository implementation pattern that is materially closer to the required primitive than the general-purpose cleanup code: `read_from_private_snapshot`.

That function already:
- Generates a non-user-selected leaf name and opens it relative to a retained config-directory HANDLE.
- Uses `NtCreateFile` with `FILE_CREATE` (create-new semantics), `OBJ_DONT_REPARSE`, `FILE_OPEN_REPARSE_POINT`, and `FILE_NON_DIRECTORY_FILE`.
- Supplies an explicit protected security descriptor at creation.
- Requests `DELETE` on the created HANDLE and uses share mode `0`.
- Writes and flushes through that HANDLE, validates the resulting regular file and its security through the same HANDLE, and requests deletion with `SetFileInformationByHandle(FileDispositionInfo)` before closing it.

This is a useful same-process prototype starting point, but it is not yet a complete ownership-safe cleanup implementation:
- The function is a short-lived private snapshot flow, not a reusable resource owner or durable run-manifest implementation.
- Its cleanup attempt can itself fail; on that path it returns failure but does not provide a durable orphan record or recovery mechanism.
- Its `NumberOfLinks == 1` check is an admission check, not by itself a race-free guarantee against a separately authorized/trusted principal creating another link.
- It does not prove that the path still names the same object after a process restart, and it does not cover directory or service deletion.
- The current general `open_relative_regular` helper is unsuitable as-is for creation/deletion: it hardcodes `FILE_OPEN` and `FILE_SHARE_READ`, and does not request `DELETE`. Do not silently broaden that helper's semantics for the prototype.

### Proposed prototype boundary

Implement a separate, narrowly named helper pair for a disposable regular file under an already pinned, private parent-directory HANDLE. Do not refactor or replace the existing general open helper in the same change.

1. **Acquire:** use a one-component validated leaf and `NtCreateFile(FILE_CREATE)` relative to the retained parent HANDLE, with `OBJ_DONT_REPARSE`, `FILE_OPEN_REPARSE_POINT`, `FILE_NON_DIRECTORY_FILE`, an explicit protected security descriptor, and only the required access rights. Request `DELETE` on the returned HANDLE and use a deliberately documented share mode. A name collision must fail without opening or modifying the existing object.
2. **Own in memory:** retain the exact returned HANDLE in a small owner structure; do not close and reopen by path between create, write, validation, and cleanup. Capture the volume identity and file ID from that HANDLE, plus object type, link count, size, owner, and DACL evidence. Prefer the strongest file-ID query supported by the declared OS floor; if a fallback is needed for Windows 7 compatibility, document and test its semantics rather than assuming newer `FILE_ID_INFO` support.
3. **Write and verify:** write and flush through the retained HANDLE; query all properties through that same HANDLE. A write/flush/verification failure must still enter the same-handle cleanup path. If cleanup cannot be confirmed, return a distinct retained-orphan result and do not attempt a path-based fallback.
4. **Delete:** re-query the same HANDLE immediately before deletion, compare it with the captured identity and expected security/type/link constraints, then use `SetFileInformationByHandle(FileDispositionInfo)` on that HANDLE. Close it only after the disposition request; report success only if the disposition request and final close path meet the documented acceptance criteria. Never call `SetNamedSecurityInfoW`, `DeleteFileW`, or `RemoveDirectoryW` in this prototype.
5. **Scope:** this first slice proves only same-process ownership of a file created by this invocation while its HANDLE remains open. It does not claim crash recovery, restart recovery, manifest-backed ownership, directory cleanup, service cleanup, or protection against principals already trusted with equivalent administrative rights.

### Minimum acceptance cases for this slice

- A pre-existing same-name file causes `FILE_CREATE` to fail and its bytes, owner, DACL, and file identity remain unchanged.
- Successful create/write/flush/readback/delete uses one retained HANDLE and leaves no directory entry.
- Injected write and flush failures take the same-handle cleanup path.
- Injected disposition failure reports a retained orphan and never falls back to path deletion.
- A reparse-point leaf is not followed; the parent HANDLE remains the namespace anchor.
- A same-name replacement after the original HANDLE is acquired cannot redirect deletion to the replacement.
- A second hard link or incompatible share/open attempt is rejected or causes fail-closed retention; the test must establish actual filesystem behavior rather than infer it from the initial link-count check.
- Verify behavior on the declared minimum Windows version and on a current Windows version.

The isolated helper and focused test harness have now been added in the research worktree. The existing cleanup command, PowerShell runner, service setup, and production paths remain unchanged. See the implementation status below.

## Implementation status: isolated same-process file prototype

Implemented in `cleanup-ownership-prototype.c`; `build.cmd` now compiles it as a separate executable. The existing `broker-v2.c`, `setup.ps1`, `cleanup.ps1`, and `run-elevated-acceptance.ps1` were not changed.

The prototype exposes separate create, write/verify, and delete operations over an `OWNED_FILE` record:

- Creation uses a validated single-component leaf, an already-open parent-directory HANDLE, `NtCreateFile(FILE_CREATE)`, `OBJ_DONT_REPARSE`, `FILE_OPEN_REPARSE_POINT`, `FILE_NON_DIRECTORY_FILE`, an explicit protected DACL, `DELETE` access, and share mode zero. Existing names fail as collisions.
- The exact file HANDLE remains open through write, flush, readback, identity/security validation, and disposition. No close-and-reopen-by-path occurs in the owned-resource flow.
- Identity evidence uses `BY_HANDLE_FILE_INFORMATION` volume serial + 64-bit file index (compatible with the declared Windows 7 API floor), plus regular-file attributes, `FILE_STANDARD_INFO` link count/state, owner SID, and an exact DACL byte snapshot. The same HANDLE is queried again before deletion.
- Write verification is bounded to 64 KiB, flushes, reads the bytes back through the same HANDLE, compares them with the input, then revalidates identity and security.
- Deletion uses only `SetFileInformationByHandle(FileDispositionInfo)` on the retained HANDLE. A validation or disposition failure returns `OWNED_RESULT_RETAINED_ORPHAN` and leaves the HANDLE open for explicit handling. There is no path-based fallback.
- The helper is deliberately separate from `open_relative_regular`; its sharing and access semantics do not alter existing read behavior.

### Build and focused test result

The existing `build.cmd` completed successfully with `/W4 /WX` for all four native targets, including the new prototype.

The new executable completed successfully on the current Windows host. Observed passing cases:
1. Existing same-name file collision preserved; the test compares its bytes, volume/file index, owner SID, and DACL.
2. Same-name open/replacement attempt blocked while the owned HANDLE is pinned.
3. Normal create/write/flush/readback/delete.
4. Injected failure before write, followed by same-HANDLE cleanup.
5. Injected failure before flush, followed by same-HANDLE cleanup.
6. Injected disposition failure reports a retained orphan; the test verifies the path remains and then retries through the same HANDLE.
7. Hard-link condition either cannot be created while the no-sharing HANDLE is open, or the helper refuses deletion when the link count is no longer one.

Final executable output: `CLEANUP_OWNERSHIP_PROTOTYPE: PASS`. Successful runs removed their temporary test directory using a directory HANDLE and disposition. An earlier failing harness run left one disposable test directory under the user's local Temp directory (`RayaOwnedProbe-{923A72EE-8E9B-4604-8901-22B89FC191F1}`); it is outside this workspace connector's allowed paths and was not modified afterward.

### Explicit limitations

- The disposition-failure case is fault-injected before the OS call; it tests fail-closed reporting and same-HANDLE retry, not a naturally occurring filesystem disposition failure.
- No reparse-point leaf integration case has been added yet.
- The build ran on the current host only; Windows 7 compatibility has not been independently executed. The file-ID query deliberately uses the legacy volume serial/file-index fields rather than requiring `FILE_ID_INFO`.
- This prototype proves only same-process ownership while the HANDLE remains open. It does not provide durable manifests, crash/restart recovery, parent-directory identity recovery, service ownership/deletion, directory cleanup, or a full hard-link threat guarantee against principals with equivalent administrative privileges.
- It is not wired into the current `--cleanup` command and must not be treated as fixing PR #19's existing unsafe cleanup path.

No commit or push was performed. Elevated setup, service installation, and production acceptance were not run.

### Follow-up: reparse coverage and harness correction

- Fixed `open_parent` so a HANDLE opened with `FILE_FLAG_OPEN_REPARSE_POINT` is closed and invalidated when parent validation rejects a reparse point. This prevents a test/consumer-side HANDLE leak on rejection.
- Added a reparse test that attempts to create a symbolic-link leaf and a symbolic-link parent. If available, it checks that the leaf is treated as an existing-name collision without modifying the target and that the parent HANDLE is rejected.
- On this host, `CreateSymbolicLinkW` returned `ERROR_PRIVILEGE_NOT_HELD (1314)`. The reparse integration test therefore reports **SKIP**, not PASS. Neither leaf nor parent reparse behavior has been runtime-verified on this host.
- The harness now attempts to remove its unique temporary directory even if another test fails. The target cleanup uses a HANDLE disposition, not `DeleteFileW`.
- After these changes, `build.cmd` again completed successfully with `/W4 /WX`; the executable exited 0. Existing collision, pinned-HANDLE, write/flush fault, disposition-failure, and hard-link tests passed. Reparse was skipped due to the host privilege restriction. The temporary test directory was removed.

### Follow-up: reject alternate data stream and ambiguous leaf names

A source review found that the original leaf validator rejected separators but still accepted `:`. On NTFS, colon participates in alternate data stream syntax, so accepting it would weaken the "one new regular file" contract. The validator now allows only ASCII letters, digits, dot, underscore, and hyphen; it rejects empty/overlong names, dot segments, trailing dot, separators, colon, whitespace, and other punctuation. A focused negative test covers ADS syntax, both separators, trailing dot/space, wildcard, pipe, quote, and dot-dot names.

The latest `build.cmd` run succeeded with `/W4 /WX`; the executable exited 0. The new invalid-leaf test passed, as did the earlier collision, same-HANDLE, fault-injection, and hard-link tests. Reparse remains SKIP on this host because symbolic-link creation is denied with error 1314. The test directory was removed.

### Follow-up: parent-directory ownership and process-exit review

A focused source review found that the parent directory is an unowned namespace anchor, not an owned resource:

- `create_test_directory` calls `CreateDirectoryW(directory, NULL)`. It supplies no explicit security attributes, so the test directory inherits its security from the temporary parent. The protected descriptor produced by `current_user_security` is applied to child files only; it does not protect or establish ownership of the parent directory.
- `open_parent` opens the directory with `FILE_LIST_DIRECTORY | FILE_TRAVERSE | FILE_READ_ATTRIBUTES`, and share flags include `FILE_SHARE_DELETE`. It validates directory type, non-delete-pending state, and absence of a reparse attribute, but it does not capture the parent volume/file identity, owner SID, or DACL. No later operation revalidates the parent HANDLE.
- Handle-relative child creation remains anchored to the opened directory object: renaming/replacing the directory pathname does not retarget an already-open directory HANDLE. Because delete sharing is allowed, however, the name may be renamed while that HANDLE remains open. This behavior has not been runtime-tested by this harness.
- The harness's `remove_test_directory` ignores its `parent` parameter, reopens the directory by its original pathname, and requests disposition on that newly opened HANDLE. It does not prove that the path still names the directory originally created and pinned by `open_parent`. If that name were replaced before final cleanup, this routine could act on the replacement directory rather than the original one. This is a test-harness cleanup gap, not evidence that the child-file helper itself follows a replacement path.
- The parent directory is not opened with `DELETE` access and is closed before cleanup, so final directory removal cannot currently be performed through the original pinned HANDLE.

Process-exit boundary:

- The `OWNED_FILE` record and all identity/security evidence exist only in process memory. Process termination closes the HANDLE and destroys that evidence.
- There is no durable run ID, manifest, parent identity record, or restart/recovery command in this prototype. A later process cannot safely infer ownership from the temporary directory name or its continued existence.
- A crash or forced termination can therefore leave the test directory and child objects behind. Automatic recovery by reopening the remembered pathname would violate the same-object ownership rule unless a separately designed durable manifest and live-object identity validation protocol were added.
- The previously observed leftover temporary directory after an earlier failed harness run is consistent with this limitation; it was outside the connector's allowed workspace and was not modified.

Disposition and next gate:

1. Do not integrate this prototype into PR #19 cleanup or claim parent-directory ownership.
2. Before extending the prototype, make the harness create its unique directory with an explicit protected DACL, retain a directory HANDLE opened with the minimum required rights including `DELETE`, capture and revalidate its volume/file identity and owner/DACL on that same HANDLE, and perform final directory disposition through that retained HANDLE rather than reopening the path.
3. Add a controlled test that renames the directory pathname while the original HANDLE is pinned, then proves child creation and final disposition still address only the original directory object. Keep the replacement path and its sentinel contents untouched. The test must handle the platform's actual sharing/rename behavior and fail closed if unsupported.
4. Keep crash/restart recovery out of scope until a durable, protected manifest protocol is designed. Never sweep old `RayaOwnedProbe-*` names or delete them based on name/age alone.
5. This review was source-only. No parent-rename test, process-kill test, elevated operation, cleanup integration, commit, or push was performed.

This narrows the claim: the child-file prototype is a same-process, pinned-file-HANDLE experiment only. Its parent directory and test-harness directory cleanup are not yet ownership-safe, and it provides no recovery after process exit.

### Follow-up implementation: protect and pin the test parent directory

The isolated harness was narrowed further to avoid reopening its cleanup target by pathname:

- `create_test_directory` now applies the same protected DACL used for child fixtures (current user, SYSTEM, and Built-in Administrators) at directory creation time.
- `open_parent` now requests `DELETE` access and intentionally omits `FILE_SHARE_DELETE`. This pins the directory name against rename/delete while the test HANDLE remains open. Read/write sharing remains enabled.
- A parent-rename negative test attempts `MoveFileExW` while the directory HANDLE is pinned. It passes only when rename is denied with sharing/access failure and the original path remains present while the attempted destination remains absent.
- `remove_test_directory` no longer ignores the parent HANDLE or reopens the directory by path. It validates the retained directory HANDLE and sets disposition directly on that same HANDLE. The harness closes the HANDLE only after disposition is set.
- If the directory cannot be opened after creation, the harness reports its path as retained rather than attempting an unverified path-based cleanup.

Latest validation after this change:

- `build.cmd` compiled all four native targets successfully with `/W4 /WX`.
- The prototype executable exited 0.
- Existing leaf-name, collision, same-file-HANDLE, write/flush fault, disposition-failure, and hard-link checks passed.
- New parent rename-blocked check passed.
- Parent directory disposition was set on the retained HANDLE.
- Reparse test remains **SKIP** because symbolic-link creation is unavailable on this host (error 1314).

Remaining parent/process boundary:

- The parent HANDLE is now pinned and used for final disposition, but its volume/file identity and owner/DACL are not yet captured into a dedicated parent ownership record and revalidated. The directory is opened by pathname after creation, so a same-user concurrent actor could theoretically race that open despite the GUID name and protected DACL. This is a test harness improvement, not a complete parent-creation ownership proof.
- Rename is blocked by share-mode policy; this test does not demonstrate operations continuing through a directory HANDLE after a successful rename.
- No process-kill/crash-recovery test was run. All ownership evidence remains volatile; after process exit there is no safe automatic recovery. Do not recover or sweep by directory name.
- No PR #19 production cleanup, PowerShell setup/cleanup, service handling, or elevated acceptance path was changed. No commit or push was made.

The updated claim is limited to a same-process file HANDLE prototype whose temporary parent is DACL-protected, opened with delete access, pinned against rename/delete by share mode, and disposed through the retained parent HANDLE. It is not crash-recoverable and does not yet prove atomic parent acquisition or parent identity continuity against a same-user race.

### Follow-up implementation: atomically create and retain the test directory HANDLE

The next race was removed from the isolated harness:

- create_test_directory now opens the OS temporary directory as a directory HANDLE with FILE_ADD_SUBDIRECTORY, validates that HANDLE as a non-reparse directory, and calls the existing dynamically resolved NtCreateFile relative to that HANDLE.
- The new leaf is a validated GUID-derived single component. OBJECT_ATTRIBUTES carries the protected security descriptor and OBJ_DONT_REPARSE; creation uses FILE_CREATE, FILE_DIRECTORY_FILE, and FILE_OPEN_REPARSE_POINT.
- The NtCreateFile call returns the exact new directory HANDLE. That HANDLE is retained as the child-file namespace anchor and later receives SetFileInformationByHandle(FileDispositionInfo) for directory disposition. The harness no longer calls CreateDirectoryW and then reopens the resulting path.
- The full path is retained only for diagnostics and test assertions. It is not used to acquire or delete the created directory.
- If creation succeeds but the returned HANDLE fails directory validation, the harness reports the retained path and closes the HANDLE without attempting path-based cleanup.

Latest validation after atomic create/open:

- build.cmd compiled all four native targets successfully with /W4 /WX.
- The isolated prototype executable exited 0 with CLEANUP_OWNERSHIP_PROTOTYPE: PASS.
- Leaf validation, collision preservation, same-HANDLE write/readback/disposition, injected write/flush failures, fail-closed disposition handling, hard-link behavior, and parent rename blocking passed.
- Reparse integration remains SKIP because symbolic-link creation is unavailable on this host (ERROR_PRIVILEGE_NOT_HELD, 1314).
- The test directory disposition was requested through the exact HANDLE returned by the relative NtCreateFile call.

Remaining limits:

- The temporary root itself is opened by its configured path. Its HANDLE is checked for directory type and reparse status, but a separate durable identity/owner/DACL record for that root is not implemented.
- The newly created directory HANDLE is used directly, but a dedicated parent ownership record (volume/file ID, owner SID, exact DACL snapshot) is not captured and revalidated as a distinct protocol before final disposition.
- The test still demonstrates rename being blocked by share-mode policy, not successful rename followed by operations against the original directory HANDLE.
- All ownership evidence remains process-local. There is no crash/restart recovery or durable manifest.
- This remains an isolated same-process prototype. PR #19's existing cleanup scripts, service cleanup, production paths, and elevated acceptance flow are unchanged and remain unsafe/unaccepted. No commit, push, or merge was performed.
