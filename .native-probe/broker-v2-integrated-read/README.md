# Broker v2 integrated pinned-root read vertical slice

Date: 2026-11-28
Status: Legacy-text baseline acceptance PASS. Binary-framed integration build PASS; focused elevated acceptance pending. Test-only disposable fixture. Not Production integration and does not complete Phase 1.

## What is integrated in this probe

- Dedicated Windows virtual service identity and service-token privilege checks.
- Independently pinned service configuration directory and `client.policy`; client SID/session is loaded from that service-owned config directory.
- Named-pipe peer PID acquisition plus impersonated OS token SID/session authentication. No request-supplied identity is trusted.
- Pinned workspace-root HANDLE with exact protected owner/DACL validation and client read-only access.
- The service duplicates its already-pinned root HANDLE into `RAYA_ROOT_REGISTRY` using `raya_root_registry_init_secure_handles`; it does not reopen the root path in the registry.
- The authenticated read request creates a request-scoped registry context, resolves `fixture/payload.txt` handle-relatively, validates the final file HANDLE, reads through that HANDLE, copies the bytes to a random-name service-private snapshot, and returns bytes read from the validated snapshot HANDLE.
- Registry context and duplicated root HANDLE are closed during request/service cleanup.

## Explicit limitations

- Root IDs and root directory leaf names are now loaded from the independently pinned service-owned `roots.policy` file. The strict parser accepts 1–8 entries, ASCII root IDs (`A-Z`, `a-z`, `0-9`, `_`, `-`), and one direct-child directory name under the pinned `ProgramData` HANDLE; absolute paths, separators, traversal names, empty entries, malformed records and over-limit lists are rejected. Each opened root HANDLE is checked against the exact service-owner/client-read-only DACL and passed to the registry as an already-open HANDLE. The current fixture config contains one entry; multi-root behavior still needs dedicated acceptance.
- The service now accepts one binary `REQUEST` frame per message-mode pipe message, validates it with the PR #20 codec, and dispatches `READ_FILE` plus `WORKSPACE_ROOTS` through the authenticated registry initialized from the trusted roots policy. Responses use `RESPONSE_HEADER` / `DATA` / `END` frames with per-frame ACK validation; errors use structured `ERROR` frames with ACK. Known but unimplemented operations are rejected with `UNSUPPORTED_OPERATION`; there is no path-based fallback.
- No write, upload, create-directory, metadata, enumeration, move, edit, or search dispatch is integrated.
- The probe is not wired to `server.mjs` or `advanced-tools.mjs`; no path-based production fallback is allowed.
- No second-user/session, multi-host, restart/tamper recovery, full concurrency, or production handler acceptance.

## Build and acceptance

`build.cmd` compiles the service with the existing relative-path, HANDLE-chain, frame-codec, and root-registry modules under MSVC `/W4 /WX`.

Run `run-elevated-acceptance.ps1` from an elevated PowerShell session. It builds this new integrated binary, creates only uniquely named disposable service/root/config/image fixtures under `C:\ProgramData`, exercises the integrated read path and DACL-negative startup checks, and invokes the matching cleanup script. It intentionally does not rerun the separate `--peer-auth-test` or `--io-cancel-test` suites whose unchanged standalone evidence already exists; the integrated request path still exercises actual peer authentication.

The user confirmed the elevated script completed successfully. Its final `CLEANUP_VERIFIED` line confirms service absence, zero broker processes, all disposable fixture directories and image absent, and build outputs absent.

## Phase 1 status

This is the first combined service + authenticated peer + pinned registry + request-scoped read + private snapshot vertical slice. The isolated one-root legacy-text read slice passed its elevated end-to-end acceptance. The new binary-framed transport integration passed its focused elevated end-to-end acceptance. All 15 production filesystem operations/modes remain unaccepted; Phase 1 remains IN PROGRESS / NOT ACCEPTED and Production remains NO-GO.

For the new binary-framed protocol, run `run-framed-acceptance.ps1` from an elevated PowerShell session. This focused script rebuilds the service and runs only the newly added framed REQUEST/response/ACK/ERROR and WORKSPACE_ROOTS client cases; it does not repeat the prior DACL-negative, restricted-token, hard-link, or pinned-path replacement acceptance suites. It cleans up the disposable service, fixtures, and build outputs.


The user confirmed `run-framed-acceptance.ps1` passed: framed configured-root read, unknown-root rejection, unsupported-operation ERROR, and root-ID-only WORKSPACE_ROOTS all passed; `CLEANUP_VERIFIED` confirmed all disposable artifacts absent. This acceptance remains limited to one configured root and the read/root-enumeration operations.


The current build loads root IDs and direct-child root directory names from the protected `roots.policy` config file instead of a compile-time root path. The parser and service startup compile successfully under MSVC `/W4 /WX`; the focused Elevated acceptance must be rerun because this changes the security-critical root-loading path. The current disposable config still has one root; dynamic multi-root acceptance is a separate remaining gate.
