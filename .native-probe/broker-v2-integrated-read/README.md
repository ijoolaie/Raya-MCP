# Broker v2 integrated pinned-root read vertical slice

Date: 2026-11-28
Status: Trusted roots.policy loader + binary-framed two-root Elevated acceptance PASS. Test-only disposable fixture. Not Production integration and does not complete Phase 1.

## What is integrated in this probe

- Dedicated Windows virtual service identity and service-token privilege checks.
- Independently pinned service configuration directory and `client.policy`; client SID/session is loaded from that service-owned config directory.
- Named-pipe peer PID acquisition plus impersonated OS token SID/session authentication. No request-supplied identity is trusted.
- Pinned workspace-root HANDLE with exact protected owner/DACL validation and client read-only access.
- The service duplicates its already-pinned root HANDLE into `RAYA_ROOT_REGISTRY` using `raya_root_registry_init_secure_handles`; it does not reopen the root path in the registry.
- The authenticated read request creates a request-scoped registry context, resolves `fixture/payload.txt` handle-relatively, validates the final file HANDLE, reads through that HANDLE, copies the bytes to a random-name service-private snapshot, and returns bytes read from the validated snapshot HANDLE.
- Registry context and duplicated root HANDLE are closed during request/service cleanup.

## Explicit limitations

- Root IDs and root directory leaf names are loaded from the independently pinned service-owned roots.policy file. The strict parser accepts 1 to 8 entries, ASCII root IDs (A-Z, a-z, 0-9, underscore, hyphen), and one direct-child directory name under the pinned ProgramData HANDLE. Absolute paths, separators, traversal names, empty entries, malformed records and over-limit lists are rejected. Each opened root HANDLE is checked against the exact service-owner/client-read-only DACL and passed to the registry as an already-open HANDLE. The two-entry fixture and archive policy passed Elevated multi-root acceptance: both roots returned distinct expected payloads, an unknown third ID was rejected, and WORKSPACE_ROOTS returned exactly the two configured IDs.
- The service now accepts one binary `REQUEST` frame per message-mode pipe message, validates it with the PR #20 codec, and dispatches `READ_FILE`, `READ_FILE_CHUNK`, `READ_FILE_TAIL`, `GET_FILE_INFO`, and `WORKSPACE_ROOTS` through the authenticated registry initialized from the trusted roots policy. Responses use `RESPONSE_HEADER` / `DATA` / `END` frames with per-frame ACK validation; errors use structured `ERROR` frames with ACK. Known but unimplemented operations are rejected with `UNSUPPORTED_OPERATION`; there is no path-based fallback.
- `READ_FILE_CHUNK` is now dispatched through the same authenticated request-scoped HANDLE and private-snapshot path as `READ_FILE`. The framed client runner includes a bounded 13-byte read at offset 7 and checks the exact returned bytes. The updated Broker builds under MSVC `/W4 /WX`; Elevated framed acceptance passed, including the bounded 13-byte offset-7 exact-byte case and CLEANUP_VERIFIED. This accepts only the isolated Broker vertical slice, not the Local MCP production response mapping or cross-request continuity.
- `GET_FILE_INFO` now returns a fixed 48-byte little-endian Windows metadata record from the same validated regular-file HANDLE (size, link count, attributes, creation/access/write FILETIMEs, and directory/reparse/delete-pending flags). The current registry open contract admits regular files only, so directory and reparse-entry metadata are not implemented. Its Elevated acceptance case checks the expected fixture size, single link, normal attributes and clear flags.
- `READ_FILE_TAIL` now returns a requested bounded byte suffix from the same validated file HANDLE via the private snapshot path. The current framed case checks an exact 16-byte suffix. This is not yet the production line-count (1..2000) behavior and does not yet normalize UTF-8/newline boundaries.
- No write, upload, create-directory, directory enumeration, move, edit, batch multi-file, or search dispatch is integrated.
- The probe is not wired to `server.mjs` or `advanced-tools.mjs`; no path-based production fallback is allowed.
- No second-user/session, multi-host, restart/tamper recovery, full concurrency, or production handler acceptance.

## Build and acceptance

`build.cmd` compiles the service with the existing relative-path, HANDLE-chain, frame-codec, and root-registry modules under MSVC `/W4 /WX`.

Run `run-elevated-acceptance.ps1` from an elevated PowerShell session. It builds this new integrated binary, creates only uniquely named disposable service/root/config/image fixtures under `C:\ProgramData`, exercises the integrated read path and DACL-negative startup checks, and invokes the matching cleanup script. It intentionally does not rerun the separate `--peer-auth-test` or `--io-cancel-test` suites whose unchanged standalone evidence already exists; the integrated request path still exercises actual peer authentication.

The user confirmed the elevated script completed successfully. Its final `CLEANUP_VERIFIED` line confirms service absence, zero broker processes, all disposable fixture directories and image absent, and build outputs absent.

## Phase 1 status

This is the first combined service + authenticated peer + pinned registry + request-scoped read + private snapshot vertical slice. The isolated one-root legacy-text read slice passed its elevated end-to-end acceptance. The new binary-framed transport integration and the subsequent trusted roots.policy startup path passed focused elevated end-to-end acceptance. All 15 production filesystem operations/modes remain unaccepted; Phase 1 remains IN PROGRESS / NOT ACCEPTED and Production remains NO-GO.

For the new binary-framed protocol, run `run-framed-acceptance.ps1` from an elevated PowerShell session. This focused script rebuilds the service and runs only the newly added framed REQUEST/response/ACK/ERROR and WORKSPACE_ROOTS client cases; it does not repeat the prior DACL-negative, restricted-token, hard-link, or pinned-path replacement acceptance suites. It cleans up the disposable service, fixtures, and build outputs.


The user confirmed `run-framed-acceptance.ps1` passed: framed configured-root read, unknown-root rejection, unsupported-operation ERROR, and root-ID-only WORKSPACE_ROOTS all passed; `CLEANUP_VERIFIED` confirmed all disposable artifacts absent. This acceptance remains limited to one configured root and the read/root-enumeration operations.


The current build loads root IDs and direct-child root directory names from the protected `roots.policy` config file instead of a compile-time root path. The parser and service startup compile successfully under MSVC `/W4 /WX`; the focused Elevated acceptance must be rerun because this changes the security-critical root-loading path. The current disposable config still has one root; dynamic multi-root acceptance is a separate remaining gate.

## 2026-11-28 trusted roots.policy loader — Elevated framed acceptance PASS

User reran `.native-probe/broker-v2-integrated-read/run-framed-acceptance.ps1` after the trusted root-policy loader change. Observed output:

- MSVC build passed for Broker, relative-path, HANDLE-chain, frame codec, root registry, service-account helper and security-negative helper.
- Disposable service created as `NT SERVICE\RayaFsBrokerV2Integrated20261128`; fixture and image setup completed.
- `PASS binary framed read-only configured root`.
- `PASS binary framed unknown root rejected`.
- `PASS known but unsupported operation rejected with ERROR frame`.
- `PASS WORKSPACE_ROOTS exposes configured IDs only`.
- `BROKER_V2_BINARY_FRAMED_PROTOCOL_ACCEPTANCE_PASS`.
- Cleanup completed; `CLEANUP_VERIFIED` confirmed service absent, zero Broker processes, fixture/renamed fixture/image absent and build outputs absent.

This specifically revalidates service startup and root registration through the protected `roots.policy` loader. It accepts only the current one-root configuration and the framed READ_FILE/WORKSPACE_ROOTS vertical slice. It does not establish multi-root behavior, malformed/duplicate policy rejection by runtime acceptance, the other filesystem operations, full async cancellation/deadline integration, or Node/production dispatch. Phase 1 remains IN PROGRESS / NOT ACCEPTED; Production remains NO-GO. Do not repeat this focused test unless its code or security dependencies change.
## 2026-11-28 two-root framed Broker acceptance PASS (Elevated)

User ran `.native-probe/broker-v2-integrated-read/run-framed-acceptance.ps1` Elevated after expanding the trusted policy fixture to two roots. Observed results:

- MSVC build passed for Broker, relative-path, HANDLE-chain, frame codec, root registry, service-account helper and security-negative helper.
- Disposable service created and fixture/image setup completed.
- `PASS binary framed read-only configured root` (`fixture`).
- `PASS binary framed read-only second configured root` (`archive`).
- `PASS binary framed unknown root rejected`.
- `PASS known but unsupported operation rejected with ERROR frame`.
- `PASS WORKSPACE_ROOTS exposes exactly two configured IDs`.
- `BROKER_V2_BINARY_FRAMED_PROTOCOL_ACCEPTANCE_PASS`.
- Cleanup completed; `CLEANUP_VERIFIED` confirmed service absent, zero Broker processes, fixture/renamed fixture/image absent and build outputs absent.

This accepts the tested two-root trusted-policy loading and binary-framed READ_FILE/WORKSPACE_ROOTS vertical slice only. It does not accept malformed/duplicate policy rejection, more than two roots, the remaining Local MCP operations, full async cancellation/deadline integration, or Node/production dispatch. Phase 1 remains IN PROGRESS / NOT ACCEPTED; Production remains NO-GO. Do not repeat this focused test unless its code or security dependencies change.
## 2026-11-28 roots.policy negative acceptance PASS (Elevated)

- Added .native-probe/broker-v2-integrated-read/run-roots-policy-negative-acceptance.ps1.
- User ran the script Elevated: all nine invalid policies were rejected by actual service startup with nonzero exit codes; the security descriptor remained unchanged across content rewrites.
- The known-good two-root policy was restored and revalidated: framed reads from both roots passed, unknown root was rejected, unsupported operation returned a structured ERROR frame, and WORKSPACE_ROOTS exposed exactly two IDs.
- Observed BROKER_V2_ROOTS_POLICY_NEGATIVE_ACCEPTANCE_PASS and CLEANUP_VERIFIED service=absent brokerProcesses=0 fixture=absent renamedFixture=absent image=absent buildOutputs=absent.
- Phase 1 remains IN PROGRESS / NOT ACCEPTED; Production remains NO-GO. Do not repeat this focused test unless its code or security dependencies change.

## 2026-11-28 framed READ_FILE_TAIL + GET_FILE_INFO implementation — Elevated acceptance pending

The isolated Broker now dispatches READ_FILE_TAIL and GET_FILE_INFO after the same named-pipe peer authentication and trusted-root registry checks as the accepted read operations. The tail case reads and verifies a 16-byte suffix; the metadata case returns a 48-byte fixed record from the validated regular-file HANDLE. MSVC `/W4 /WX`, `npm run lint`, `npm test`, and `git diff --check` passed. The connected process is not elevated, so the expanded `run-framed-acceptance.ps1` still needs an Elevated run. Directory/reparse metadata and production line-based/UTF-8 tail semantics are not implemented. No Local MCP production dispatcher integration is claimed.