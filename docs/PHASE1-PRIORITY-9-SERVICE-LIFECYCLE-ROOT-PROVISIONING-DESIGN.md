# Phase 1 Priority 9 — Broker service lifecycle and trusted provisioning design

Date: 2026-11-30
Status: P9-A accepted in disposable staging; P9-B roots.policy v2 accepted in disposable staging (including Elevated service startup and identity-mismatch rejection); P9-C trusted provisioner and atomic publication/rollback not implemented. Staging-only; no production authorization.
Branch: `phase1/filesystem-confinement-completion-20261128`

## 1. Authorization and boundary

The user authorized beginning the proposed Priority 9 scope on 2026-11-30:
- design the Broker service lifecycle (install, configure, start, stop, shutdown, recovery, upgrade, uninstall);
- define trusted provisioning for `roots.policy` and authenticated client identity;
- validate only against disposable test fixtures in the isolated staging environment;
- review, but do not execute, the conditions for later production dispatcher integration.

This document records the initial source/document review and defines the next safe work sequence. It does **not** authorize:
- production service installation or persistent deployment;
- changing real workspace owners or ACLs;
- modifying production roots or production identity configuration;
- mandatory Local MCP dispatcher migration or handler fallback changes;
- changes to the original `%USERPROFILE%\local-mcp-bridge` checkout;
- commit, push, merge, PR changes, or release.

The existing staging worktree was already dirty before this task. All prior uncommitted changes must be preserved. Existing successful acceptance runs must not be repeated unless relevant code changes or a new failure mode requires them.

## 2. Evidence reviewed

Reviewed:
- `docs/HANDOFF-2026-11-30-PRIORITIES-5-8-CLOSEOUT.md`
- `docs/PHASE1-FILESYSTEM-OPERATION-ACCEPTANCE-MATRIX.md`
- `docs/ADR-0001-service-owned-workspace-roots.md`
- `docs/PHASE1-PRIORITIES-5-8-EXECUTION-PLAN.md`
- `docs/BROKER-READ-SNAPSHOT-MANAGER-ACCEPTANCE.md`
- `docs/FILESYSTEM-CONFINEMENT-IMPLEMENTATION-PLAN.md`
- `docs/ROOT-CHAIN-HARDENING-NEXT-STEPS.md`
- isolated service source and fixture scripts under `.native-probe/broker-v2-integrated-read/`
- Local MCP Broker adapter source under `packages/raya-local-mcp/src/broker-client.mjs`

Previously recorded evidence retained without rerun:
- disposable service create/configure/start/stop/restart/delete and graceful shutdown;
- forced Broker termination and startup orphan recovery;
- protected two-root policy startup and authenticated root listing/read;
- malformed/duplicate/over-limit `roots.policy` rejection followed by restoration of a valid two-root policy;
- service identity, named-pipe peer PID/token/session checks, protected config/root DACL checks;
- latest complete Elevated runner terminal marker `BROKER_V2_BINARY_FRAMED_PROTOCOL_ACCEPTANCE_PASS` and verified cleanup;
- GitHub Actions run #84 success for exact committed HEAD `bd2705505002b3824dbad77fde41783bcf30208d`.

Run #84 validates that committed HEAD, not the current dirty working tree. No new tests were run for this design review.

## 3. Current architecture and concrete gaps

### 3.1 Service lifecycle

Current prototype:
- `broker-v2.c` contains the SCM entry point and `service_main` / `control` handlers (around lines 1881–1980 and 2806–2807).
- `setup.ps1` creates a disposable service with `sc.exe`, changes it to the virtual service account, configures the service SID, prepares disposable roots/config, installs a protected test image, starts it, and checks the reported identity.
- `cleanup.ps1` stops/deletes the disposable service, removes disposable fixtures and generated build outputs, and asserts no service/process/artifact remains.
- graceful shutdown, forced process termination, and startup recovery have passing isolated acceptance evidence.

Not yet established:
1. A supported product installer/uninstaller with explicit preflight, ownership checks, rollback, and idempotent retry. The current scripts are fixture-specific and intentionally refuse collisions.
2. Upgrade semantics: binary/config compatibility, service stop/drain, backup/rollback, schema migration, recovery after interrupted upgrade, and downgrade policy.
3. A stable service configuration contract independent of dated test fixture names and hard-coded `ProgramData` paths.
4. The initial SCM reporting defects have been addressed in the staging source: `report_service_status` serializes status updates, checks `SetServiceStatus`, advances START_PENDING/STOP_PENDING checkpoints, supplies wait hints, and advertises STOP/SHUTDOWN only in RUNNING. Startup failure captures the original Win32 error before cleanup; normal shutdown aggregates snapshot/root cleanup and status-reporting failures into the STOPPED exit code. The six-case `--service-status-test` passes. The subsequent full Elevated runner rebuilt this source and passed disposable SCM service create/configure/start, RUNNING-state and service-identity checks, forced Broker termination, service restart/orphan recovery, graceful Stop/STOPPED and final service deletion/cleanup.
5. A tested shutdown policy for stop requests arriving during every protocol phase, resource cleanup failure, and service timeout escalation. Existing graceful shutdown and process-kill evidence does not cover every in-flight operation.
6. Recovery policy for corrupted/missing binaries, invalid configuration, orphaned staging objects, service registration drift, and interrupted uninstall.

### 3.2 Trusted configuration and roots provisioning

Current prototype:
- service startup verifies the service identity, pins the ProgramData/config directories, validates their owner and protected DACL, reads `client.policy` and `roots.policy`, opens configured root directories relative to the pinned ProgramData HANDLE, validates each root's DACL, and initializes the root registry.
- `roots.policy` currently maps a public root ID to a single directory leaf under ProgramData; it does not accept an arbitrary client-supplied absolute path.
- policy files are validated as regular files with service-owned protected DACLs.
- malformed syntax, duplicate IDs, excessive root count, missing roots, and empty policy have recorded negative acceptance; a valid two-root policy was restored and accepted.

Not yet established:
1. A supported, versioned policy schema and compatibility rules. The current line-oriented format has no explicit schema version or generation identifier.
2. A trusted provisioning tool/workflow that validates every proposed root before publishing configuration, creates roots with the intended service owner and exact DACL, and refuses unsafe pre-existing directories rather than silently adopting them.
3. Atomic policy publication and interrupted-update behavior. No hot-reload contract is defined. Until one is designed and tested, configuration changes should require a stopped service and a validated offline replacement.
4. Duplicate physical root mapping, nested/overlapping roots, root aliasing, volume identity, and root removal while files/snapshots/staging artifacts remain need explicit policy.
5. A precise policy for Administrators' access. The current disposable fixture grants Administrators access to protected config/root objects; ADR-0001 requires a protected service-owned trust chain. Production least-privilege requirements and the administrative recovery model must be stated explicitly rather than inferred from the fixture.
6. Stable configuration location and ACL inheritance behavior across supported Windows installations and service account SID creation/recreation.

### 3.3 Authenticated client identity

Current prototype:
- The initial prototype persisted a client SID and numeric logon Session ID. ADR-0002 supersedes that model; the current staging source now uses strict `v2\\n<SID>\\n` policy syntax and stores only one configured client SID. Legacy/session-bearing policy is rejected.
- For each Named Pipe request, `authenticate_client` impersonates the peer and obtains `TokenUser` and `TokenSessionId` from that token. It rejects token-query failures and a SID mismatch; the Session ID is not loaded from policy.
- `serve_one` captures the authenticated runtime Session ID and passes it to snapshot create/read/close. Snapshot entries bind SID + runtime Session ID + root ID. The root registry is immutable during a service instance; restart destroys in-memory snapshots and reloads the registry, so its generation is implicit in the service-instance lifetime.
- The disposable fixture writer emits the v2 SID-only policy. The focused `--peer-auth-test` passes for current-session token derivation and wrong-SID rejection; it does not prove two distinct real logon sessions.
- PID remains an OS-reported peer-correlation value, not proof of executable identity.

Not yet established:
1. Production provisioning and lifecycle for the authorized client SID.
2. Acceptance with two distinct real Windows logon sessions for the same SID, including proof that snapshot tokens cannot be read or closed across sessions.
3. Token/session query failure injection, service-startup rejection of malformed/legacy/trailing-data client.policy files, and an explicit request-payload identity-override negative test. The pure parser harness now covers valid v2, legacy, unknown version, invalid SID, missing terminator, trailing data, empty SID, and CRLF cases.
4. Client executable identity/signing policy, if required by the threat model. PID is useful for peer correlation but is not a durable executable identity.
5. Policy rotation/revocation and behavior for a client whose SID remains the same but whose session changes.
6. End-to-end proof that every production operation uses only the authenticated identity supplied by the Broker boundary; current isolated service evidence does not establish production dispatcher enforcement.

## 4. Proposed target lifecycle contract

The following is a design proposal, not implemented behavior.

### Install / provision
1. Require an elevated, explicit installer invocation and a supported Windows/NTFS preflight.
2. Verify product identity, target paths, service name, service account availability, and absence of conflicting service/files. Refuse unexpected pre-existing objects; never take ownership or rewrite ACLs as an automatic repair.
3. Create a versioned, service-owned configuration directory outside all workspace roots. Apply and read back the exact owner, protected DACL, inheritance flags, and allowed trustees.
4. Provision exactly one authorized client SID from an explicit interactive-user selection into the versioned v2 `client.policy`. Do not persist a numeric Session ID. At each pipe connection, derive SID and Session ID from the impersonated OS token; compare the SID with policy and bind the runtime Session ID to per-session resources. Multiple sessions for the same configured SID are allowed but must remain isolated. An exclusive-session lease, if ever required, needs a separate authenticated expiring-registration design.
5. Provision each root only after validating its canonical supported location, volume identity, non-overlap/alias rules, expected owner and exact DACL. The service must open and validate the resulting roots itself through the trusted configuration chain.
6. Publish a complete versioned policy atomically only after all inputs and root handles pass validation. No partial policy is usable.
7. Install a versioned binary in a protected location, configure a dedicated least-privilege service identity and service SID, and verify SCM configuration by querying it back.
8. Start the service and require an explicit readiness result that includes successful identity, config, client policy, root registry, orphan recovery, and pipe initialization. SCM RUNNING alone is not sufficient product readiness.

### Runtime / stop
- Service startup is fail-closed: any identity/config/root mismatch prevents readiness.
- No runtime hot reload in the initial contract. A policy update requires a controlled stop, atomic offline publication, and restart.
- STOP/SHUTDOWN transitions to STOP_PENDING, rejects new work, cancels or drains in-flight requests according to bounded operation contracts, reaps private resources, closes registry/config handles, then reports STOPPED.
- Every pending SCM state must update checkpoint and wait hint coherently; report the original Win32 failure code even if cleanup also fails. Cleanup failures must be separately observable and must not overwrite the root cause.
- A bounded stop deadline must have an explicit escalation policy. Forced process termination is crash recovery, not graceful shutdown success.

### Upgrade / rollback
1. Verify current installed version and signed/expected new image before touching the service.
2. Validate configuration schema compatibility without mutating it.
3. Stop and drain the service; preserve a known-good binary/config backup.
4. Install the new image side-by-side, then switch SCM ImagePath only after verification.
5. Start and perform a bounded health/identity/root self-check. If any check fails, restore the previous ImagePath and binary; do not auto-migrate workspace ACLs.
6. Keep config migration explicit, versioned, reversible where possible, and independently tested. Do not silently downgrade a newer policy schema.
7. Record a durable upgrade result and retain enough evidence to diagnose interrupted upgrade recovery.

### Uninstall
- Require explicit confirmation and verify the service identity/path before deleting anything.
- Stop and drain; verify no Broker process or owned private resource remains.
- Remove only service-owned binaries/config created by the installer. Never delete workspace roots or user data as part of uninstall.
- If cleanup cannot be proven safe, stop and report the exact residue; do not force recursive deletion of unknown paths.

## 5. Proposed trusted policy model

Initial policy design should remain deliberately narrow:
- a schema version and monotonically increasing generation;
- one explicit client principal SID, with session binding defined as a runtime/registration property rather than a permanent identity;
- a bounded list of unique root IDs mapped to trusted provisioned root records;
- each root record includes a stable root identity (volume identity plus filesystem file ID), expected owner/DACL policy, and a provisioned location reference;
- reject duplicate IDs, duplicate physical root identities, nested/overlapping roots unless explicitly approved, reparse ancestors, unsupported volume/provider types, unknown fields, trailing data, malformed encoding, and over-limit records;
- policy files are service-owned, protected, regular files opened relative to a pinned config HANDLE;
- publish by write-to-new-file, flush, validate, then atomic replace/rename under a stopped-service maintenance window; keep a known-good prior generation for rollback;
- no client-controlled paths, SIDs, session IDs, or root identities in MCP request payloads.

Session decision resolved by ADR-0002 on 2026-11-30: the initial product mode provisions exactly one Windows user SID, but permits multiple concurrent logon sessions for that same SID. Each connection obtains Session ID from its impersonated token; snapshot/resource ownership is isolated per runtime session. A different SID is rejected. No static session ID or implicit multi-user SID list is allowed. If exclusive single-session access is later required, it must use a separately designed, expiring authenticated session lease rather than a persisted Session ID.

## 5.1 Source-confirmed root-policy baseline and recommended v2 contract

The isolated source review confirms the following current behavior (not a product provisioning contract):

- `roots.policy` is currently unversioned UTF-8/ASCII line text. Each record is `root-id|ProgramData-child-leaf`; the file is bounded to 4096 bytes and the registry to eight roots.
- Root IDs currently accept ASCII letters, digits, underscore, and hyphen, including uppercase. The leaf is a single printable-ASCII component; separators, colon, pipe, dot, and dot-dot are rejected.
- The Broker opens each leaf relative to the already pinned ProgramData directory HANDLE, rejects reparse roots, and validates the opened root's owner and protected DACL before passing the HANDLE to the registry. No arbitrary client absolute path is accepted.
- The root DACL validator currently requires service SID ownership, a protected DACL, and exactly four inheritable allow ACEs: SYSTEM, the service SID, and BUILTIN\\Administrators with FILE_ALL_ACCESS, plus the configured client SID with the explicit read/list/traverse mask. This is a fixture/source contract, not yet an approved production recovery model.
- The registry rejects duplicate root IDs, but it does not compare volume serial + 128-bit file ID across distinct IDs. Consequently the same physical ProgramData child can currently be listed twice under different IDs (including case-variant leaf names on a case-insensitive NTFS directory). The current one-component-under-ProgramData grammar prevents expressing a nested root, but does not prevent this duplicate-physical-root case.
- There is no supported product provisioner, policy generation, atomic update, rollback, or migration contract. The fixture writer creates the dated test roots and policy; it is not an installer.

Staging implementation status and strict v2 contract (2026-11-30):

1. The first product mode remains deliberately restricted to direct child directories of one protected, service-owned ProgramData configuration root. Arbitrary absolute workspace paths and nested roots are not representable.
2. Implemented in the isolated Broker staging source: strict ASCII/LF `roots.policy` v2 grammar, bounded to 4096 bytes and 1..8 roots, with a required final LF and no CR, NUL, BOM, blank/trailing lines, unknown fields, or extra data. Exact layout: `v2\n`, `generation|` plus 16 lowercase hex digits (nonzero), then one record per root: `<root-id>|<ProgramData-child-leaf>|<16-hex-volume-serial>|<32-hex-FILE_ID_INFO.Identifier>`. Root IDs are canonical lowercase `[a-z0-9_-]`; leaves are one printable-ASCII component, 1..255 bytes, with separators/colon/pipe and `.`/`..` rejected. Duplicate IDs, case-insensitive duplicate leaves, and duplicate volume/file-ID pairs are rejected.
3. Implemented at service startup: each child is opened relative to the already pinned ProgramData HANDLE; the same opened root HANDLE must report NTFS, a non-reparse directory, the exact protected owner/DACL, and `FILE_ID_INFO` matching both policy volume serial and 128-bit file ID. Any mismatch rejects startup. The identity is only an expectation; admission still validates the live HANDLE.
4. Added defense in depth to `raya_root_registry_init_secure_handles`: it independently queries the duplicated root HANDLEs and rejects two IDs that refer to the same physical volume/file identity.
5. The disposable fixture writer now emits the v2 schema by reading the actual FILE_ID_INFO from both fixture roots. No production provisioner or policy migration is included.
6. A trusted elevated provisioner remains unimplemented. It must create new roots itself, refuse to adopt/repair pre-existing directories in initial mode, apply the approved owner/DACL policy, reopen and read back identity/security, and create a complete validated generation. It must never silently take ownership or rewrite an existing user's ACL.
7. Atomic policy publication/rollback remains unimplemented. Configuration changes require a stopped service; write and flush a temporary candidate inside the pinned service-owned config directory, validate it with the same parser, atomically publish on the same volume, and retain one known-good prior generation for explicit rollback. No runtime hot reload. If atomic publication/durability cannot be proven, fail closed and preserve the old generation.
8. Keep the current Administrators full-control ACE out of any production decision by default. Before production, explicitly choose whether local Administrators are a trusted recovery principal, document the resulting ability to alter roots/configuration, specify audit/recovery controls, and test the exact rights. Do not broaden access by inheriting the fixture ACL without this decision.
9. Treat a generation change as a service-restart boundary in the initial product. Since the service has no hot reload and all in-memory snapshots are destroyed on shutdown, the generation may be used for diagnostics and rollback provenance initially. If hot reload is ever introduced, the generation must become part of every authenticated resource/snapshot key before reload is enabled.

Acceptance completed in disposable staging: valid v2 parse; legacy/unknown-version/malformed/trailing-data rejection; generation and count bounds; duplicate ID/leaf/physical identity rejection; real temporary-directory volume/file-ID matching/mismatch; registry duplicate-HANDLE rejection; Elevated service startup with generated v2 policy; fail-closed startup on identity mismatch; restored-policy startup; and verified cleanup. Remaining P9-C acceptance: provisioner refuses pre-existing roots/config, creates roots with the exact staging ACL from the trusted service identity, validates live NTFS/volume/file identity and security before policy publication, and survives interruption/failure during atomic publication and rollback. All tests must use disposable fixtures only.

### Windows replacement API constraints — reviewed 2026-11-30

The policy update design must distinguish namespace atomicity from crash/power-loss durability.

- Microsoft documents `ReplaceFileW` as a multi-step replacement API that can retain a backup and preserve the replaced file's DACL/metadata. Its documented error outcomes include `ERROR_UNABLE_TO_MOVE_REPLACEMENT` (1176), `ERROR_UNABLE_TO_MOVE_REPLACEMENT_2` (1177), and `ERROR_UNABLE_TO_REMOVE_REPLACED` (1175); callers must inspect the exact post-failure file set rather than assume the old/new names imply one outcome.
- `REPLACEFILE_WRITE_THROUGH` is explicitly documented as **unsupported**. Never pass it or claim that it supplies durable replacement.
- `MoveFileExW(..., MOVEFILE_WRITE_THROUGH)` documents that the call does not return until the move is completed; the explicit flush guarantee described by Microsoft applies to a cross-volume copy/delete move. For the same-volume rename used by the initial no-replace publication, do not infer a stronger parent-directory metadata durability guarantee than the API documentation states.
- Always flush the complete candidate contents before publication, close candidate handles, and validate exact bytes/schema/security before the namespace operation. Keep the active service stopped while changing policy.
- For updates, use a mandatory, previously absent same-volume backup name and classify `ReplaceFileW` results conservatively. The staging classifier is now implemented and tested: success => published; 1175 (`ERROR_UNABLE_TO_REMOVE_REPLACED`), 1176 (`ERROR_UNABLE_TO_MOVE_REPLACEMENT` with backup supplied), and other documented errors => not published/original names retained; 1177 (`ERROR_UNABLE_TO_MOVE_REPLACEMENT_2`) => filesystem inventory/recovery required. Never blindly retry 1177. This classifier is not yet connected to a file mutation path.\n- Next implement read-only HANDLE-based inventory of active/candidate/backup names, checking file ID/volume, owner/DACL, regular-file/single-link constraints, exact bytes, parser validity and generation. A table-driven recovery planner must return a named safe state or `UNKNOWN_FAIL_CLOSED`; it must not mutate names. Only after inventory and decision tests pass should the ReplaceFileW transaction be wired in. If state is ambiguous or no complete valid generation can be established, fail closed and do not start the service.
- Separate acceptance claims: (a) process-level interruption leaves a complete old or new generation; (b) OS crash/reboot recovery leaves a complete valid generation; (c) power-loss durability. Do not claim (b) or (c) from ordinary process-kill tests. If a supported, documented durability guarantee cannot be established on the supported filesystem, record that limitation and require explicit owner acceptance before production.

The isolated Broker now exposes `--roots-policy-replace-outcome-test` with five focused cases (success, 1175, 1176, 1177, generic failure). The native `/W4 /WX` build, all five classifier cases, and the existing 19-case parser suite pass. The focused Elevated runner invokes the classifier test before provisioning. This does not test the real ReplaceFileW syscall, file inventory, update, rollback or interruption behavior.

#### Recovery inventory matrix - read-only planner implemented; active-only startup accepted in disposable staging

Inventory each name by opening it relative to the pinned config-directory HANDLE with reparse-point traversal disabled and restrictive sharing. Record only ABSENT, VALID (with volume/file ID, security result, byte length and parsed generation), or INVALID/UNREADABLE. Any invalid/unreadable entry forces fail-closed handling.

| Active | Candidate | Backup | Interpretation / safe next action |
|---|---|---|---|
| VALID | ABSENT | ABSENT | Existing active generation; normal startup candidate |
| VALID | VALID | ABSENT | Candidate was not published (including documented 1175/1176 and generic pre-publication failures); keep active and leave candidate untouched |
| VALID | ABSENT | VALID | Replacement completed; active must be newer than backup; keep active |
| ABSENT | VALID | VALID | Documented 1177 partial state; validate candidate is newer and distinct from backup, then a separate no-replace recovery promotion may be considered |
| Any other combination | — | — | Ambiguous, unexpected or incomplete state; do not start or mutate automatically |

This table is intentionally conservative. The read-only inventory and planner are now implemented and wired into service startup. The planner does not mutate names; the 1177-shaped state remains explicit-recovery-only. Automatic recovery promotion is not authorized until relative no-replace rename, file identity/security revalidation, generation monotonicity, idempotence under repeated interruption, and service-start exclusion are proven. VALID means complete strict-v2 bytes, expected service owner/protected DACL, regular single-link file, and successful parser result—not merely that a pathname exists.

Primary API references:
- Microsoft Learn, ReplaceFileW: https://learn.microsoft.com/en-us/windows/desktop/api/winbase/nf-winbase-replacefilea
- Microsoft Learn, MoveFileExW: https://learn.microsoft.com/en-us/windows/desktop/api/winbase/nf-winbase-movefileexa

## 6. Priority 9 staged execution sequence

### P9-A — lifecycle code review and requirements
- Reviewed SCM status transitions, control handling, startup rollback, error preservation, stop timeout, and exact handle/resource ownership.
- Implemented a checked SCM status reporter, pending-state checkpoints/wait hints, RUNNING-only control acceptance, startup-error preservation, shutdown cleanup-error propagation, and explicit cleanup of partially opened root handles in the isolated staging Broker.
- Added `--service-status-test`; all six state-transition/error-propagation checks pass. The subsequent user-run Elevated acceptance rebuilt the current Broker and passed disposable SCM service start, restart after forced termination, orphan recovery, graceful stop, and cleanup.

### P9-B — policy and identity contract
- Client principal/session semantics are decided by ADR-0002: one configured SID, multiple runtime sessions for that SID, per-session resource isolation, and no persisted numeric Session ID.
- Source review is complete for the current root-policy parser, root HANDLE admission, root DACL validation, and fixture provisioning path. The exact staging v2 grammar and admission checks are implemented and documented in section 5.1.
- The initial scope is limited to direct ProgramData child roots with pinned volume/file identity, duplicate-physical-root rejection, explicit policy generation, and strict parsing. Offline atomic publication is a later provisioning requirement, not part of the current parser implementation.
- Production DACL/recovery policy for BUILTIN\\Administrators remains an explicit decision; the fixture's full-control ACE is not approved for production by inheritance.
- P9-B's v2 parser and runtime root identity admission are implemented in staging. The parser suite, real-filesystem identity comparison, and focused Elevated service-startup acceptance all pass. The user-run Elevated acceptance verified duplicate physical HANDLE rejection, positive startup, fail-closed File ID mismatch rejection, restored-policy startup, and cleanup. P9-B is accepted in disposable staging only; production acceptance is not claimed.
- Preserve ADR-0001's service-owned trust chain except for the explicitly superseded stale-session persistence interpretation in ADR-0002.

### P9-C — trusted root provisioner and atomic policy publication (in progress)
- P9-B strict v2 roots-policy parsing, generation capture, NTFS/volume/file identity validation, duplicate ID/leaf/physical identity rejection, and registry-level duplicate-HANDLE identity defense are implemented and accepted in disposable staging.
- P9-C must implement a staging-only elevated provisioner that creates only new disposable ProgramData child roots and a protected config directory; it must refuse every pre-existing target and must never adopt, repair, or take ownership of an existing user directory.
- Create roots and policy files with explicit security descriptors at object creation time, not by creating broadly inherited objects and tightening ACLs afterward. Reopen each object and read back owner, protected DACL, NTFS volume identity, and 128-bit File ID before policy publication.
- Generate strict v2 policy records from live HANDLE metadata, validate the complete candidate with the same Broker parser/admission rules, write a same-volume temporary candidate, flush it, and publish only while the service is stopped. Initial publication must be no-replace; updates must preserve one known-good prior generation and use a documented atomic replacement operation.
- Add deterministic fault-injection/interruption tests at candidate creation, write, flush, validation, backup, replacement, and rollback. After every failure, prove the active policy is either the complete old generation or complete new generation—never partial or mixed; tampered identity/DACL must fail startup.
- P9-C is IN PROGRESS, not accepted. The same-HANDLE root ACL/identity readback and initial no-replace candidate publication are implemented in the disposable fixture path and passed the focused Elevated acceptance. This is not a trusted product provisioner. Remaining work: controlled update/known-good backup/atomic replacement/rollback; deterministic interruption fault-injection; pinned config-directory HANDLE semantics; explicit refuse-existing-root/config behavior; and production trustee/recovery policy. Do not rerun unchanged parser/startup suites unless subsequent changes affect their security dependencies. BUILTIN\\Administrators full control remains fixture-only and must not be promoted without an explicit owner decision.

### P9-D — production dispatcher readiness review (review only)
Before any later integration authorization, require:
- all 15 operation rows accepted under the binding matrix;
- all nine cross-cutting gates accepted;
- stable production installer/service/config/client provisioning accepted;
- all handlers use authenticated Broker identity and no path-based fallback;
- unsupported operations, including `edit_block`, remain fail-closed;
- clean CI on the exact reviewed source and full evidence/rollback plan.
This phase only produces a GO/NO-GO assessment; it does not switch dispatchers.

### P9-C implementation update — 2026-11-30

The fixture roots-policy record builder now accepts the configured service/client SIDs and validates the root's service-owned protected DACL on the **same opened HANDLE** used to read NTFS volume type, directory/non-reparse attributes, and `FILE_ID_INFO`. This closes the prior validation-to-identity second-open gap in the disposable fixture generation path. The parser-only filesystem identity test explicitly uses its non-provisioning mode and does not bypass the actual `--prepare` provisioning path.

The updated Broker builds with MSVC `/W4 /WX`; the 19-case strict parser suite and real temporary-filesystem identity test pass. The focused Elevated `run-roots-policy-v2-acceptance.ps1` was subsequently rerun successfully by the user; real disposable service-account root creation/readback, mismatch rejection, restored-policy startup, initial no-replace publication, and cleanup passed. This is a narrow P9-C implementation slice, not a trusted product provisioner.

Important scope boundary: the readback validator currently expects the disposable fixture's four-ACE root ACL, including BUILTIN\\Administrators full control. This remains test-only and is not approved for a product installer or production recovery model.

Initial roots.policy publication is now implemented in the disposable fixture path: a same-directory candidate is created with `CREATE_NEW` and the config security descriptor, written and flushed, reopened to verify regular-file/single-link status, service owner/protected DACL, exact bytes and strict v2 parser acceptance, then published with same-volume `MoveFileExW(..., MOVEFILE_WRITE_THROUGH)` without replacement. Candidate residue is deleted on failure. This is only initial no-replace publication; it does not implement updates, known-good backup, atomic replacement/rollback, or fault injection. The current helper still uses the fixed isolated fixture path rather than a general product installer/provisioner operating from a pinned config-directory HANDLE.

The updated Broker builds with MSVC `/W4 /WX`; the 19-case parser suite and real temporary-filesystem identity test pass. The user reran the focused Elevated `run-roots-policy-v2-acceptance.ps1` after these changes. It passed root identity/DACL admission, duplicate-HANDLE rejection, positive service startup, fail-closed File ID mismatch startup, restored-policy startup, and verified cleanup (`ROOTS_POLICY_V2_ELEVATED_ACCEPTANCE_PASS`, `CLEANUP_VERIFIED`). P9-C remains IN PROGRESS / NOT ACCEPTED.

## 7. Immediate code-review findings to resolve before implementation

1. SCM state reporting: implemented in staging with checked status reporting, pending checkpoints/wait hints, RUNNING-only control acceptance, and passing `SetServiceStatus` failure injection in `--service-status-test`.
2. Startup failure reporting: the first startup error is captured before cleanup and is reported as the terminal service error; duplicate-thread-handle failure also attempts a terminal STOPPED report. `RegisterServiceCtrlHandlerW` failure remains inherently unable to report through an unavailable status handle.
3. Normal shutdown reporting: snapshot-manager, mutation-orphan, root-registry, and status-reporting failures are aggregated; required cleanup failure prevents a success STOPPED exit.
4. Service control lifecycle: prove stop handling is safe during connect, request read, response write, snapshot activity, and mutation publication; current broad graceful-stop evidence is not a complete phase-by-phase matrix.
5. Initialization rollback: verify every partial initialization point releases all opened root/config/programdata handles exactly once, including failures between root-registry initialization, snapshot manager initialization, and pipe creation.
6. Configuration provisioning: introduce a schema and atomic generation protocol before supporting live product upgrades. Keep initial runtime reload disabled.
7. Client session binding: ADR-0002 resolves the stale persisted Session ID problem for staging design. Production provisioning and true two-session isolation acceptance remain open.
8. Admin trustee policy: document why Administrators need access, which rights are required, and how recovery is audited; do not inherit the test fixture policy by assumption.
9. Root identity/overlap: policy currently maps IDs to ProgramData leaf names; add explicit duplicate-physical-root and overlap semantics before supporting arbitrary user-selected workspace roots.

## 8. Current disposition

- Priority 9: **IN PROGRESS - P9-A ACCEPTED IN DISPOSABLE STAGING; P9-B ACCEPTED IN DISPOSABLE STAGING INCLUDING ELEVATED STARTUP/MISMATCH ACCEPTANCE; P9-C TRUSTED PROVISIONER AND ATOMIC PUBLICATION/ROLLBACK NOT IMPLEMENTED**.
- ADR-0002's SID-only v2 client policy/runtime Session ID capture, scoped SCM lifecycle fixes, and roots.policy v2 parser/root identity admission are implemented in the isolated staging Broker; the fixture writer emits real volume/file identity records. No production service, real workspace ACL, owner, or root configuration was changed.
- The user then reran `run-framed-acceptance.ps1` elevated. It rebuilt the current Broker and reached `BROKER_V2_BINARY_FRAMED_PROTOCOL_ACCEPTANCE_PASS`; the output also confirms `DeleteService SUCCESS` and `CLEANUP_VERIFIED service=absent brokerProcesses=0 fixture=absent renamedFixture=absent image=absent buildOutputs=absent`. The runner's disposable SCM create/configure/start, RUNNING identity check, forced process termination, restart/orphan recovery, graceful stop and deletion all completed. The separate six-case `--service-status-test`, eight-case `--client-policy-parser-test`, and `--peer-auth-test` had also passed.
- The Windows host previously reported only one active interactive logon session; no synthetic Session ID was substituted. Two-real-session isolation, service-startup client.policy negative acceptance, token-query failure injection, trusted provisioner, atomic update/rollback, and production provisioning remain pending. The roots.policy v2 Elevated registry/startup positive/negative acceptance is complete in disposable staging.
- Formal Phase 1 remains **IN PROGRESS / NOT ACCEPTED**; all 15 production operation rows remain Partial/Blocked.
- `edit_block` remains fail-closed.
- Production remains **NO-GO**.
- No commit, push, merge, PR update, or deployment performed.

### P9-C read-only roots.policy inventory — implemented in staging, runtime acceptance pending (2026-11-30)

Implemented in the isolated Broker source:

- Startup now inventories roots.policy, roots.policy.candidate, and roots.policy.backup relative to the already pinned configuration-directory HANDLE. The inventory opener uses NtCreateFile with a single-component relative name, OBJ_DONT_REPARSE, FILE_OPEN_REPARSE_POINT, FILE_NON_DIRECTORY_FILE, and exclusive share access. Only STATUS_OBJECT_NAME_NOT_FOUND and STATUS_OBJECT_PATH_NOT_FOUND are classified as ABSENT; every other open failure is INVALID/UNREADABLE and fails startup closed.
- Each present file is retained open while the complete three-name inventory is evaluated. On the same HANDLE, validation checks regular non-reparse single-link file properties, service-owned protected DACL, bounded exact bytes, strict v2 parser/generation, and FILE_ID_INFO. The active HANDLE is then consumed directly by the existing roots-policy parser/admission path; startup does not close and reopen the active file between inventory and parsing.
- The read-only planner accepts only: (1) VALID active + ABSENT candidate + ABSENT backup; (2) VALID active + VALID newer candidate + ABSENT backup, keeping active; and (3) VALID newer active + ABSENT candidate + VALID older backup, keeping active. The 1177-shaped ABSENT active + VALID newer candidate + VALID older backup state is identified as requiring explicit recovery but is not promoted. Invalid/unreadable files, duplicate physical file IDs, stale/non-monotonic generations, incomplete combinations, and all unrecognized combinations fail closed.
- The planner has eight deterministic cases. The native MSVC /W4 /WX build, eight planner cases, five ReplaceFileW outcome-classifier cases, and the existing 19-case parser suite pass.
- The focused Elevated acceptance runner now invokes the planner test. The updated service-startup inventory path has not yet been exercised by a fresh Elevated service run; the user must run run-roots-policy-v2-acceptance.ps1 elevated to verify real disposable active-only inventory and cleanup. Do not rerun the full framed acceptance runner.
- No policy filename is mutated by inventory or planning. No ReplaceFileW transaction, backup creation, rollback, 1177 promotion, or crash/power-loss durability claim is implemented. P9-C remains IN PROGRESS / NOT ACCEPTED; Phase 1 remains NOT ACCEPTED and Production NO-GO.

### P9-C inventory startup acceptance — 2026-11-30

The integrated read-only inventory and active-HANDLE reuse path passed the user's focused Elevated disposable-service acceptance after correcting the second read to seek the retained active-policy HANDLE back to `FILE_BEGIN`. Evidence: all 8 planner cases, 5 ReplaceFileW outcome-classifier cases, 19 strict parser cases and filesystem identity test passed; fixture diagnostic reported active generation `01dd80f6d0831ccc`, candidate absent, backup absent, ACTIVE_ONLY plan. The actual service started successfully with v2 policy and root identity/security validation; a tampered File ID failed closed (Win32 exit 5); restoring the original policy allowed startup; cleanup verified no service, Broker process, fixture, image or build outputs remained.

This acceptance covers the tested active-only inventory/startup state in disposable staging. It does not cover the real ReplaceFileW syscall, update transaction, backup/rollback, 1177 promotion, interruption recovery, OS crash/reboot recovery, power-loss durability, or a trusted product provisioner. Next implementation slice: staging-only ReplaceFileW update transaction with a mandatory previously absent same-volume backup, pre/post HANDLE inventory, monotonic generation checks, service-stop/exclusion and deterministic fault injection. Keep 1177 recovery explicit and fail-closed until a separately tested no-replace promotion protocol exists. P9-C remains IN PROGRESS / NOT ACCEPTED; Production remains NO-GO.
#### Serialization prerequisite before ReplaceFileW transaction

Source review on 2026-11-30 found no shared named-mutex or equivalent cross-process update/start exclusion in the isolated Broker. A simple SCM status check ("service stopped") is not sufficient: another administrator or service controller could request startup between the check and namespace replacement. Before implementing the real ReplaceFileW transaction, introduce and test a shared exclusion protocol: the service must acquire and hold the gate before reading policy and retain it for its active lifetime; the updater must acquire the same gate, confirm the SCM state is STOPPED while holding it, and keep it through pre-inventory, candidate validation, ReplaceFileW, post-inventory and cleanup. Define bounded startup waiting, ACLs for SYSTEM/service SID/authorized elevated updater, abandoned-gate behavior, and cleanup/error propagation. On updater process death, service startup must rely on the existing fail-closed inventory; do not automatically promote the 1177-shaped state. Because ReplaceFileW accepts path names rather than a directory HANDLE, derive/validate paths against the pinned configuration-directory identity and document the trusted-admin boundary; never silently fall back to unverified paths.
### P9-C startup/update exclusion gate — implemented in staging; Elevated service acceptance pending (2026-11-30)

The Broker now uses a named global mutex (`Global\RayaFsBrokerV2IntegratedRootsPolicyGate20261128`) as the shared startup/maintenance exclusion primitive. `service_main` acquires it after verifying the service identity and before opening or reading trusted configuration. The service thread owns the mutex for its lifetime and releases it after resource cleanup, immediately before reporting STOPPED. This prevents a future updater holding the same mutex from racing a service startup; the updater must retain it through SCM STOPPED verification and the entire update transaction.

The mutex DACL is protected and validated from the opened kernel-object HANDLE. It must contain exactly three non-inheriting allow ACEs with full mutex access for SYSTEM, BUILTIN Administrators, and the Broker service SID. The owner is not constrained because either the service or an authorized elevated updater may create the named object. An untrusted pre-creation or owner-driven ACL interference can cause denial of service; any DACL mismatch fails closed and cannot authorize policy mutation. This residual DoS risk is explicit and must be reconsidered before production.

Waits are bounded to 30 seconds. During service startup, the wait loop reports START_PENDING checkpoint/wait-hint progress once per second. WAIT_ABANDONED is distinguished and logged; after acquiring an abandoned mutex, service startup still runs the existing strict inventory/planner. The 1177-shaped state remains fail-closed and is never auto-promoted.

The `--roots-policy-gate-test` mode passes protected-DACL validation, cross-thread exclusion while held, and abandoned-mutex observation/reacquisition. MSVC `/W4 /WX` build and focused PowerShell script syntax validation pass. These are local tests only; the focused Elevated service acceptance has not yet been rerun with the gate integrated into service startup. The updater, its SCM STOPPED check under the gate, pinned config path derivation, actual ReplaceFileW transaction, pre/post inventory, rollback and fault injection remain unimplemented. Do not treat the serialization prerequisite as accepted until the user-run Elevated service acceptance proves startup, stop and gate release.

### Read-only updater preflight — implemented in staging; Elevated acceptance pending (2026-11-30)

Added `--roots-policy-update-preflight` and wired it into the focused Elevated runner after the fixture service image path is configured and before the service is started. This command is intentionally read-only. It resolves the service SID, acquires the same protected global startup/update mutex, opens SCM with connect-only rights and the named service with query-status rights, queries `SERVICE_STATUS_PROCESS` while holding the mutex, and requires `SERVICE_STOPPED` plus PID 0. It then pins ProgramData and the protected configuration directory using the service SID policy, inventories active/candidate/backup by HANDLE, and currently accepts only a valid `ACTIVE_ONLY` baseline. It closes all inventory/directory/SCM handles and releases the mutex on every exit path. No policy file is created, renamed, replaced, or deleted.

MSVC `/W4 /WX` build, the gate unit test, and focused PowerShell runner syntax validation pass. The next user-run Elevated acceptance must demonstrate `ROOTS_POLICY_UPDATE_PREFLIGHT: PASS` and then the existing full service lifecycle acceptance. This preflight does not yet constitute an updater transaction and must not be used to claim ReplaceFileW, backup, rollback, crash recovery, or power-loss durability.

### Read-only updater preflight — implemented in staging; Elevated acceptance pending (2026-11-30)

Added `--roots-policy-update-preflight` and wired it into the focused Elevated runner after the fixture service image path is configured and before the service is started. This command is intentionally read-only. It resolves the service SID, acquires the same protected global startup/update mutex, opens SCM with connect-only rights and the named service with query-status rights, queries `SERVICE_STATUS_PROCESS` while holding the mutex, and requires `SERVICE_STOPPED` plus PID 0. It then pins ProgramData and the protected configuration directory using the service SID policy, inventories active/candidate/backup by HANDLE, and currently accepts only a valid `ACTIVE_ONLY` baseline. It closes all inventory/directory/SCM handles and releases the mutex on every exit path. No policy file is created, renamed, replaced, or deleted.

MSVC `/W4 /WX` build, the gate unit test, and focused PowerShell runner syntax validation pass. The next user-run Elevated acceptance must demonstrate `ROOTS_POLICY_UPDATE_PREFLIGHT: PASS` and then the existing full service lifecycle acceptance. This preflight does not yet constitute an updater transaction and must not be used to claim ReplaceFileW, backup, rollback, crash recovery, or power-loss durability.

### Candidate publication fixture — implemented in staging; Elevated acceptance pending (2026-11-30)

Added `--roots-policy-candidate-fixture-test`, wired into the focused Elevated runner after the read-only updater preflight and before service start. The test acquires the shared gate, requires SCM STOPPED/PID 0, pins ProgramData/config directory handles, and requires a clean ACTIVE_ONLY baseline. It reads active policy bytes from the already inventoried HANDLE, increments only the generation, and creates `roots.policy.candidate` relative to the pinned config directory with `NtCreateFile`, `OBJ_DONT_REPARSE`, and `FILE_CREATE`. The candidate receives an explicit protected DACL owned by the service SID with the expected SYSTEM/service/Administrators ACE set. The test writes and flushes the bounded bytes, validates regular-file shape and policy DACL on the same HANDLE, reads back and compares exact bytes, then closes the handle and inventories all three names. It requires the planner to return KEEP_ACTIVE_CANDIDATE_PENDING, verifies active generation remains unchanged and candidate generation is strictly newer, and checks distinct physical file identity. It then removes the candidate using a handle-relative DELETE open and `FileDispositionInfo`, and verifies inventory returns to ACTIVE_ONLY. On an unexpected cleanup failure it emits a diagnostic and leaves the unexpected entry for fail-closed inventory rather than deleting by an unpinned absolute path.

MSVC `/W4 /WX`, planner/gate/ReplaceFileW-classifier tests, PowerShell syntax, and `git diff --check` pass. This fixture test still needs user-run Elevated acceptance. It is not a production updater and does not replace active policy; no ReplaceFileW, backup, rollback, automatic promotion, OS crash recovery or power-loss durability is claimed.

### Candidate fixture error 13 — diagnosed and corrected (2026-11-30)

The user's Elevated runner reported candidate fixture errors 13 twice, then advanced further and reported Win32 1307 (ERROR_INVALID_OWNER); each run completed disposable cleanup successfully. Error 13 was caused by parse_roots_policy_text mutating its input delimiters; the fixture now parses private copies and uses advance_roots_policy_generation. Error 1307 occurred when NtCreateFile applied the service SID as file owner without SeRestorePrivilege enabled in the elevated provisioning process. The fixture now enables SeRestorePrivilege only in its dedicated elevated test process before candidate creation; production Broker runtime does not enable it. A dedicated candidate-generation regression test verifies generation increment, LF preservation and unchanged root-record bytes. Native /W4 /WX build and focused candidate-generation, planner, parser, ReplaceFileW-classifier and gate tests pass locally. The user's latest Elevated run then passed candidate publication as a newer pending generation without changing active, inventory recognition, candidate deletion and ACTIVE_ONLY restoration, service startup positive/negative checks, and cleanup (`ROOTS_POLICY_CANDIDATE_FIXTURE_TEST: PASS`, `ROOTS_POLICY_V2_ELEVATED_ACCEPTANCE_PASS`, `CLEANUP_VERIFIED`). This is disposable-staging fixture acceptance, not a live updater transaction.

### Phase 1 scope boundary

For the Phase 1 opt-in NTFS staging MVP, roots.policy is provisioned once with verified no-replace initial publication and treated as immutable while the service is installed. The read-only inventory and shared startup gate remain. A mutating ReplaceFileW updater, backup/rollback, 1177 promotion and crash/power-loss durability are deferred to Phase 2 hardening; no update command is exposed in the MVP. Product-grade trusted provisioning, approved production ACL policy and the elevated installer/helper belong to Phase 7/8.

## Superseding P9-C / P2-G implementation and acceptance reconciliation — 2026-12-02

This addendum supersedes earlier statements in this document that the staging source has no live `ReplaceFileW` transaction or that backup/rollback test behavior is not implemented. Those statements describe an earlier checkpoint and are no longer accurate for the current branch.

### Implemented and Elevated-accepted in the disposable NTFS fixture

The current `broker-v2.c` contains a fixture-only maintenance transaction path, guarded by the shared startup/update mutex and an SCM `STOPPED` / PID-zero check. It inventories the active, candidate and backup entries by HANDLE; validates strict v2 bytes, generation, file identity, owner/DACL and regular single-link shape; and uses `ReplaceFileW` with a mandatory backup name for candidate application and rollback. Explicit recovery promotion of the 1177-shaped state is a separate operator/test action; startup never auto-promotes it. Backup discard is also a separate explicit action.

The user-provided Elevated run recorded in `docs/PROJECT-ROADMAP.md` under “2026-12-01 — P2-G roots.policy transaction/recovery Elevated acceptance” and in `docs/CURRENT-STATUS.md` passed the following disposable-fixture sequence: candidate publication; forced updater-process termination immediately after a successful `ReplaceFileW`; abandoned-mutex reacquisition and active-plus-backup inventory; service start/stop with active-plus-backup and with a pending candidate; explicit rollback; a forced 1177-shaped intermediate state with no automatic promotion; explicit recovery promotion followed by rollback; re-application; explicit backup discard; fail-closed malformed-client-policy and root-identity checks; and verified cleanup. The focused runner emitted `ROOTS_POLICY_V2_ELEVATED_ACCEPTANCE_PASS` and `CLEANUP_VERIFIED`.

The native source was rebuilt locally on 2026-12-02 with MSVC `/W4 /WX`. The non-elevated deterministic suites passed: inventory planner (8 cases), shared gate (4 checks), ReplaceFileW result classifier (5 cases), candidate-generation regression, strict roots.policy parser (19 cases), and real temporary-filesystem identity check. These local checks do not replace the Elevated service-backed acceptance.

### Remaining P9-C limits — not accepted

- This is a disposable fixture/test maintenance path, not a supported trusted product provisioner, installer, upgrader or uninstaller.
- Root/config creation still uses dated fixture paths and the fixture trustee model. The Administrators full-control ACE is not approved as a product security/recovery policy. A product trustee model, least-privilege rights, recovery authority and audit contract remain undecided.
- The update path derives absolute paths from the pinned config-directory identity because `ReplaceFileW` is path-based. This is bounded by the staging trusted-administrator assumption and is not a general production provisioning contract.
- The 1177 case is a deliberately constructed 1177-shaped filesystem state; Windows did not return actual error 1177 in the acceptance run. The test does not establish every documented ReplaceFileW failure schedule.
- The accepted process-interruption evidence is termination immediately after the replacement call completed. It is not proof of interruption at every internal publication step, OS crash/reboot recovery, or sudden power-loss durability. Those remain unproven and must not be claimed.
- Deterministic fault injection at each candidate creation/write/flush/validation/replacement/rollback boundary and a production-grade provisioner remain future work.

**Disposition:** the test-only `ReplaceFileW` update/backup/rollback/recovery slice is implemented and process-crash accepted for the isolated NTFS fixture. P2-G's bounded process-crash contract is closed under the owner's documented acceptance of reboot and power-loss durability as non-goals. P9-C overall remains **IN PROGRESS / NOT ACCEPTED** because the trusted product provisioner, approved production trustee/recovery policy, general configuration contract and complete interruption/durability evidence are not delivered. The Phase 1 immutable-policy MVP acceptance is unchanged; Production remains **NO-GO**. No production service, user workspace, ACL, release or deployment is authorized by this addendum.