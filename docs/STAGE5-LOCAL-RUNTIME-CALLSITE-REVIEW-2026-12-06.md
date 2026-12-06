# Stage 5.20 local source and runtime call-site review — 2026-12-06

## Scope

Read-only inspection of the preserved local Stage 5 worktree at HEAD `12422013e569f12f0a0780f9aeca4c22f5bb4d1a`. This record captures source/call-site findings; it does not promote local changes or assert Production acceptance.

The local worktree had 18 modified tracked files and 165 untracked files at the end of this review (the 165th is the new local source-review note). These uncommitted files are not part of the remote Stage 5 branch tip.

## Runtime integration findings

Bounded searches of the Stage 5 worktree found:

- `raya_supervisor_start_with_peer_bootstrap`: implementation/header plus test harness references only; no production runtime caller.
- `raya_peer_verify_pipe_server` and `raya_peer_verify_pipe_client`: implementation/header plus test harness references only; no production runtime caller.
- `raya_ctl_mark_identity_verified`: exactly three references — implementation, declaration, and unit test. No production caller connects OS peer verification to the control transcript.
- `raya_ctl_request_sequence_begin` and `raya_ctl_step`: implementation/header/test references only; no production protocol loop or live pipe dispatcher was found.
- Adapter `diagnostic_pending_head`: append, invariant check, snapshot and destroy-block references only. No removal/reconciliation API or unlink path was found.

The peer-verification helpers therefore demonstrate prototype behavior in test harnesses, not an integrated runtime authentication boundary before protocol decode/dispatch.

## Prototype boundaries

1. The peer bootstrap duplicates a query-limited/synchronize-only Supervisor process HANDLE into a suspended child and publishes the child-local numeric handle via a named mapping before resume. This remains an isolated Process Supervisor prototype.
2. Mapping creation accepts caller-supplied protected DACL policy. The validation record describes the tested DACL as test-only/current-interactive-user; no dedicated Service SID/service-principal policy is established by this path.
3. The mapping record stores the remote HANDLE as `ULONG_PTR`; the implementation gates to AMD64 Supervisor + AMD64 Worker. ARM64 and cross-architecture behavior are not established.
4. A CNG random mapping-name helper and strict name-format checks exist, but no production caller was found to generate and wire the name into actual Worker startup.
5. Bootstrap startup may return false while retaining a live Worker or cleanup resources in a DEGRADED supervisor. Callers must inspect and drain/close the object; false does not imply no child was created.
6. The Adapter diagnostic callback runs while the Worker lock is held and then acquires the Adapter lock. The reviewed paths that separately take these locks did not show an obvious reverse nested order, but this inspection is not a complete global lock-order/concurrency proof.
7. The diagnostic-pending list is append-only in the reviewed implementation and blocks Adapter destruction while non-empty. It is diagnostic quarantine, not a recovery receipt or permission to release resources.
8. `raya_peer_verify_pipe_client` has a tri-state result: `1` verified, `0` rejected/error, `-1` when `RevertToSelf` fails. A future caller must require `result == 1`; generic truthiness would misread `-1` as success. Existing test `CHECK(expr)` macros use truthiness and do not inject a `RevertToSelf` failure, so this exceptional path is documented but not test-proven. No production caller currently exists.

## Validation boundary

This was source reading and bounded text search only. No build, native test, service, Worker, or MCP process was run. Historical test results in the local validation notes were not rerun or independently re-certified.

## Disposition

- Stage 1: NOT COMPLETE.
- Gate D: COMPLETE — NO ACTION APPROVED.
- Gate E: BLOCKED.
- Gate F: BLOCKED — NOT ACCEPTED.
- Stage 5.20: INCOMPLETE.
- Phase 1: NOT ACCEPTED.
- Production: NO-GO.

These findings reinforce the existing non-promotion decision. No PR or merge of Stage 5 source is recommended. Any future promotion requires a separately reviewed production caller, real OS peer-verification wiring before protocol decode/dispatch, approved service identity and mapping ACL policy, explicit architecture policy, complete lifecycle/recovery design, and independent current acceptance evidence.

## Test-harness cleanup safety scan

A read-only scan of the local `.cmd` build scripts found two scripts that are unsafe to execute without first isolating and checking their output directories:

- `build-reaper-native-multiproducer-shutdown-test.cmd` creates `.build-multiproducer` only when absent, but its cleanup unconditionally runs `rmdir /s /q .build-multiproducer`. If that directory already exists, it may reuse and then recursively delete pre-existing content.
- `build-reaper-native-wakefailure-retention-test.cmd` has the same pattern for `.build-wakefailure`.

Neither script was executed. The evidence-events build script refuses to proceed when its dedicated output directory already exists, then removes only that newly created directory; it has a safer collision guard. Other scripts contain targeted `del /q` cleanup for named EXE/OBJ outputs, which still requires per-script output-collision checks before any future run.

No directory or build artifact was removed. This scan reinforces deferring native tests until each harness's exact output/cleanup boundary is reviewed and isolated.
