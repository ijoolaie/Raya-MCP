# Broker v2 integrated pinned-root read vertical slice

Date: 2026-11-28
Status: Compiles locally; elevated end-to-end acceptance is pending. Test-only disposable fixture. Not Production integration and does not complete Phase 1.

## What is integrated in this probe

- Dedicated Windows virtual service identity and service-token privilege checks.
- Independently pinned service configuration directory and `client.policy`; client SID/session is loaded from that service-owned config directory.
- Named-pipe peer PID acquisition plus impersonated OS token SID/session authentication. No request-supplied identity is trusted.
- Pinned workspace-root HANDLE with exact protected owner/DACL validation and client read-only access.
- The service duplicates its already-pinned root HANDLE into `RAYA_ROOT_REGISTRY` using `raya_root_registry_init_secure_handles`; it does not reopen the root path in the registry.
- The authenticated read request creates a request-scoped registry context, resolves `fixture/payload.txt` handle-relatively, validates the final file HANDLE, reads through that HANDLE, copies the bytes to a random-name service-private snapshot, and returns bytes read from the validated snapshot HANDLE.
- Registry context and duplicated root HANDLE are closed during request/service cleanup.

## Explicit limitations

- One fixed `fixture` root ID and one fixed `payload.txt` read only. The root path is a compile-time disposable fixture constant, not yet loaded from a multi-root service configuration file.
- The wire request remains the legacy text probe. The PR #20 binary framed transport, REQUEST/RESPONSE/ACK/ERROR state machine, and async reaper are not yet integrated into this service.
- No write, upload, create-directory, metadata, enumeration, move, edit, or search dispatch is integrated.
- The probe is not wired to `server.mjs` or `advanced-tools.mjs`; no path-based production fallback is allowed.
- No second-user/session, multi-host, restart/tamper recovery, full concurrency, or production handler acceptance.

## Build and acceptance

`build.cmd` compiles the service with the existing relative-path, HANDLE-chain, frame-codec, and root-registry modules under MSVC `/W4 /WX`.

Run `run-elevated-acceptance.ps1` from an elevated PowerShell session. It builds this new integrated binary, creates only uniquely named disposable service/root/config/image fixtures under `C:\ProgramData`, exercises the integrated read path and DACL-negative startup checks, and invokes the matching cleanup script. It intentionally does not rerun the separate `--peer-auth-test` or `--io-cancel-test` suites whose unchanged standalone evidence already exists; the integrated request path still exercises actual peer authentication.

The current ChatGPT local execution context is not elevated, so the elevated script has not been run here. Confirm all four fixture paths and the service name are absent before running. The cleanup script refuses to claim success unless the service, process, fixture directories, image, and build outputs are absent.

## Phase 1 status

This is the first combined service + authenticated peer + pinned registry + request-scoped read + private snapshot vertical slice. It is not accepted until the new elevated end-to-end run passes. All 15 production filesystem operations/modes remain unaccepted; Phase 1 remains IN PROGRESS / NOT ACCEPTED and Production remains NO-GO.
