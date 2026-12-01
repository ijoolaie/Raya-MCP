# Broker v2 integrated pinned-root read vertical slice

Date: 2026-11-28
Status: Trusted roots.policy loader + binary-framed two-root Elevated acceptance PASS. Test-only disposable fixture. Not Production integration and does not complete Phase 1.

## What is integrated in this probe

- Dedicated Windows virtual service identity and service-token privilege checks.
- Independently pinned service configuration directory and strict v2 `client.policy`; the configured client SID is loaded from that service-owned config directory, while each runtime Session ID is obtained from the impersonated Named Pipe token and is never persisted as a credential.
- Named-pipe peer PID acquisition plus impersonated OS token SID/session authentication. No request-supplied identity is trusted.
- Pinned workspace-root HANDLE with exact protected owner/DACL validation and client read-only access.
- The service duplicates its already-pinned root HANDLE into `RAYA_ROOT_REGISTRY` using `raya_root_registry_init_secure_handles`; it does not reopen the root path in the registry.
- The authenticated read request creates a request-scoped registry context, resolves `fixture/payload.txt` handle-relatively, validates the final file HANDLE, reads through that HANDLE, copies the bytes to a random-name service-private snapshot, and returns bytes read from the validated snapshot HANDLE.
- Registry context and duplicated root HANDLE are closed during request/service cleanup.

## Explicit limitations

- Root IDs and root directory leaf names are loaded from the independently pinned service-owned roots.policy file. The strict parser accepts 1 to 8 entries, ASCII root IDs (A-Z, a-z, 0-9, underscore, hyphen), and one direct-child directory name under the pinned ProgramData HANDLE. Absolute paths, separators, traversal names, empty entries, malformed records and over-limit lists are rejected. Each opened root HANDLE is checked against the exact service-owner/client-read-only DACL and passed to the registry as an already-open HANDLE. The two-entry fixture and archive policy passed Elevated multi-root acceptance: both roots returned distinct expected payloads, an unknown third ID was rejected, and WORKSPACE_ROOTS returned exactly the two configured IDs.
- The service now accepts one binary `REQUEST` frame per message-mode pipe message, validates it with the PR #20 codec, and dispatches `READ_FILE`, `READ_FILE_CHUNK`, `READ_FILE_TAIL`, `GET_FILE_INFO`, and `WORKSPACE_ROOTS` through the authenticated registry initialized from the trusted roots policy. Responses use `RESPONSE_HEADER` / `DATA` / `END` frames with per-frame ACK validation; errors use structured `ERROR` frames with ACK. Known but unimplemented operations are rejected with `UNSUPPORTED_OPERATION`; there is no path-based fallback.
- `READ_FILE_CHUNK` is dispatched through the same authenticated request-scoped HANDLE and private-snapshot path as `READ_FILE`. The current response v1 envelope is `totalBytes:u64-le`, `offsetBytes:u64-le`, then the returned bytes. The service clamps a requested length at EOF and rejects an offset beyond EOF. The C acceptance includes a bounded 13-byte offset-7 case and a short final chunk case. The new envelope and Local MCP native client changes require a fresh Elevated run; the earlier raw-byte acceptance does not validate this changed wire response.
- `GET_FILE_INFO` now returns a fixed 48-byte little-endian Windows metadata record from the same validated regular-file HANDLE (size, link count, attributes, creation/access/write FILETIMEs, and directory/reparse/delete-pending flags). The current registry open contract admits regular files only, so directory and reparse-entry metadata are not implemented. Its Elevated acceptance case checks the expected fixture size, single link, permits benign regular-file attributes (including NOT_CONTENT_INDEXED), and requires clear directory/reparse/delete flags.
- `READ_FILE_TAIL` now returns a requested bounded byte suffix from the same validated file HANDLE via the private snapshot path. The current framed case checks an exact 16-byte suffix. This is not yet the production line-count (1..2000) behavior and does not yet normalize UTF-8/newline boundaries.
- No write, upload, create-directory, directory enumeration, move, edit, batch multi-file, or search dispatch is integrated.
- The probe is not wired to `server.mjs` or `advanced-tools.mjs`; no path-based production fallback is allowed.
- No second-user/session, multi-host, restart/tamper recovery, full concurrency, or production handler acceptance.

## Build and acceptance

`build.cmd` compiles the service with the existing relative-path, HANDLE-chain, frame-codec, and root-registry modules under MSVC `/W4 /WX`.

Run `run-elevated-acceptance.ps1` from an elevated PowerShell session. It builds this new integrated binary, creates only uniquely named disposable service/root/config/image fixtures under `C:\ProgramData`, exercises the integrated read path and DACL-negative startup checks, and invokes the matching cleanup script. It intentionally does not rerun the separate `--peer-auth-test` or `--io-cancel-test` suites whose unchanged standalone evidence already exists; the integrated request path still exercises actual peer authentication.

The user confirmed the elevated script completed successfully. Its final `CLEANUP_VERIFIED` line confirms service absence, zero broker processes, all disposable fixture directories and image absent, and build outputs absent.


## 2026-11-28 authenticated immutable read-snapshot protocol (Elevated acceptance pending)

- The test-only service build now links `snapshot-manager.c` and `Bcrypt.lib`. The manager initializes after trusted client/root policy and secure root registry setup, and shuts down before the pinned config HANDLE closes. The service reaps expired entries after each bounded pipe connect/serve cycle (connect polling is capped at 10 seconds).
- Added strict operation IDs 7/8/9: `CREATE_READ_SNAPSHOT`, `READ_SNAPSHOT_CHUNK`, `CLOSE_READ_SNAPSHOT`. Create accepts root ID + relative path and uses the validated READ_FILE request-context HANDLE (16 MiB maximum); response is token[32] + total size:u64-le. Read accepts root ID + token[32] + offset + length (no path); response is total size:u64-le + offset:u64-le + bytes. Close accepts root ID + token[32] only and returns an empty framed response.
- The framed codec requires the token suffix on each snapshot operation; create requires an all-zero token field and read/close require a nonzero token. It rejects missing/invalid root IDs, unexpected paths, caller-chosen create tokens, zero read/close tokens, and truncated token suffixes. The caller cannot supply SID or session; after pipe impersonation authenticates the peer SID against protected service policy, the Broker passes the configured SID and the runtime Session ID obtained from that same token into the Snapshot Manager. Snapshot entries bind SID, runtime Session ID, and root ID.
- The service acceptance client now tests create, cross-call chunk stability, wrong-root denial, short final chunk, exact EOF, beyond-EOF rejection, close, and post-close denial. `run-snapshot-protocol-codec-tests.cmd` passes 12 positive/negative output checks. MSVC `/W4 /WX` Broker build, `npm run lint`, `npm test`, and `git diff --check` passed.
- The connected process is not elevated. Therefore the updated `run-framed-acceptance.ps1` has not completed its real service-account/pipe test in this session. Run it from Elevated PowerShell before claiming Broker protocol acceptance. Local MCP does not yet expose these snapshot operations; `file_read_chunk` remains Partial, Phase 1 remains IN PROGRESS / NOT ACCEPTED, Production remains NO-GO.

## Phase 1 status

This is the first combined service + authenticated peer + pinned registry + request-scoped read + private snapshot vertical slice. The isolated one-root legacy-text read slice passed its elevated end-to-end acceptance. The new binary-framed transport integration and the subsequent trusted roots.policy startup path passed focused elevated end-to-end acceptance. All 15 production filesystem operations/modes remain unaccepted; Phase 1 remains IN PROGRESS / NOT ACCEPTED and Production remains NO-GO.

For the new binary-framed protocol, run `run-framed-acceptance.ps1` from an elevated PowerShell session. This focused script rebuilds the service and runs only the newly added framed REQUEST/response/ACK/ERROR and WORKSPACE_ROOTS client cases; it does not repeat the prior DACL-negative, restricted-token, hard-link, or pinned-path replacement acceptance suites. It cleans up the disposable service, fixtures, and build outputs.


The user confirmed `run-framed-acceptance.ps1` passed: framed configured-root read, unknown-root rejection, unsupported-operation ERROR, and root-ID-only WORKSPACE_ROOTS all passed; `CLEANUP_VERIFIED` confirmed all disposable artifacts absent. This acceptance remains limited to one configured root and the read/root-enumeration operations.


The current build loads root IDs and direct-child root directory names from the protected `roots.policy` config file instead of a compile-time root path. The parser and service startup compile successfully under MSVC `/W4 /WX`; the focused Elevated acceptance must be rerun because this changes the security-critical root-loading path. The current disposable config still has one root; dynamic multi-root acceptance is a separate remaining gate.

## 2026-11-28 trusted roots.policy loader â€” Elevated framed acceptance PASS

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

## 2026-11-28 framed READ_FILE_TAIL + GET_FILE_INFO implementation â€” Elevated acceptance pending

The isolated Broker now dispatches READ_FILE_TAIL and GET_FILE_INFO after the same named-pipe peer authentication and trusted-root registry checks as the accepted read operations. The tail case reads and verifies a 16-byte suffix; the metadata case returns a 48-byte fixed record from the validated regular-file HANDLE. MSVC `/W4 /WX`, `npm run lint`, `npm test`, and `git diff --check` passed. The connected process is not elevated, so the expanded `run-framed-acceptance.ps1` still needs an Elevated run. Directory/reparse metadata and production line-based/UTF-8 tail semantics are not implemented. No Local MCP production dispatcher integration is claimed.
## 2026-11-28 Local MCP Broker-backed file_read_chunk implementation (Elevated acceptance PASS)

- Added a Windows native client under `packages/raya-local-mcp/native/broker-client`. It uses local message-mode named-pipe I/O, the framed protocol codec, request/response validation, per-frame ACKs, 5-second I/O timeouts, a 12-second operation deadline, binary-only stdout, and a strict local `\\.\pipe\` name check. The client is built with `npm --workspace @ijoolaie/local-mcp run build:broker-client`; generated `.exe` output is not committed.
- Added `packages/raya-local-mcp/src/broker-client.mjs` and wired `file_read_chunk` to it when `RAYA_BROKER_REQUIRED=true` or any Broker configuration variable is present. In Broker mode, incomplete/invalid configuration, unavailable service, protocol errors, and Broker errors fail closed; the handler does not fall back to Node filesystem reads. When Broker mode is not configured, the pre-existing legacy handler remains enabled for compatibility and must not be mistaken for production Broker enforcement.
- Broker root IDs map to unique absolute paths that must be an exact subset of `MCP_ALLOWED_ROOTS`. Relative paths are derived locally and validated; Broker remains authoritative through its protected roots policy, authenticated peer identity, and pinned root/file HANDLEs.
- Extended the integrated Broker chunk response v1 to carry `totalBytes:u64-le`, `offsetBytes:u64-le`, then chunk bytes. The size and content are obtained from the same request-scoped validated file HANDLE. Chunk requests can reach EOF and are clamped to available bytes; offsets beyond EOF are rejected. The chunk payload is capped at 256 KiB including its 16-byte envelope (maximum content 262,128 bytes).
- Local MCP maps the response to `offsetBytes`, `nextOffsetBytes`, `totalBytes`, `done`, and `contentBase64`. Each call opens a new request-scoped HANDLE; cross-call identity/version continuity is not yet provided. A caller can detect size changes by comparing `totalBytes`, but same-size content mutation between calls is not fully detectable.
- Extended `run-framed-acceptance.ps1` to build the native client and run `node-broker-client-acceptance.mjs` while the disposable Elevated Broker service is active. The Node acceptance covers offset chunks, short final chunks, exact EOF, and path escape rejection. The user subsequently ran this exact runtime path Elevated; the full MCP-to-Broker pass and cleanup are recorded in the final acceptance section below.
- Verified locally: native MSVC `/W4 /WX` client and Broker builds; `npm --workspace @ijoolaie/local-mcp run build:broker-client`; `npm run lint`; `npm test` including Broker config/fail-closed tests; and `git diff --check`. The configuration smoke also confirmed that a missing service fails closed. The Elevated end-to-end test subsequently passed; see the final acceptance section below.
- Production remains NO-GO. The service still uses test-only fixed service/pipe/configuration/fixture names; there is no stable installer, production root-policy provisioning, service lifecycle integration, or default Broker-required deployment. No push, PR update, or Production change was made.


The expanded `.native-probe/broker-v2-integrated-read/run-framed-acceptance.ps1` builds the native client and runs `node-broker-client-acceptance.mjs` against the disposable service before cleanup. This is the Node-to-Broker end-to-end acceptance runner; its Elevated pass is recorded below.
- EOF contract discrepancy resolved on 2026-11-28: the research operation contract now matches the existing Local MCP behavior. The Elevated acceptance passed on 2026-11-28. It covers a short final chunk, offset exactly at EOF (empty completed response), and offset beyond EOF (rejected), with MCP tools/call through the native client and authenticated Broker. Cleanup was verified: service, broker processes, fixture, renamed fixture, image, and build outputs absent.

## 2026-11-28 Elevated Local MCP-to-Broker acceptance PASS

The user-run Elevated `run-framed-acceptance.ps1` passed the complete MCP `tools/call` path through Local MCP, the native Windows message-mode client, and the authenticated disposable Broker. The test confirmed the chunk envelope and requested offset, a short final chunk clamped at EOF, an empty completed response at exact EOF, and rejection of a path outside the configured Broker roots before IPC. The prior framed Broker root/read/tail/metadata/negative cases also passed. Final cleanup verified the service, Broker processes, fixture, renamed fixture, image, and build outputs were absent.

This accepts the isolated end-to-end `file_read_chunk` vertical slice only. The clamp-at-EOF behavior follows the current Local MCP contract. Cross-request file identity/version continuity, same-size mutation detection, configurable production service lifecycle, remaining filesystem operations, and production enforcement are still open. Production remains NO-GO.

## 2026-11-28 immutable Snapshot Manager component prototype

Added `snapshot-manager.h/.c` and a dedicated Windows acceptance harness. This component is not part of `build.cmd` and is not wired to the Broker protocol or Local MCP yet. Build/run it with `run-snapshot-manager-acceptance.cmd`; run the source HANDLE sharing test with `run-snapshot-source-lock-test.cmd`. Both passed locally under MSVC `/W4 /WX`.

The manager uses a 256-bit CSPRNG token (stores only SHA-256 digest), SID/session/root binding, a protected random private directory with exactly SYSTEM + service SID allow ACEs, delete-on-close backing files held only by HANDLE, a 16 MiB snapshot cap, 256 KiB chunk cap, 8 global / 2 per-SID-across-sessions quotas, 60-second idle and 5-minute absolute expiry checks, and serialized create/read/close/reap/shutdown. Acceptance passed for same-size source mutation, source rename/delete after capture, multi-chunk stability, EOF, wrong SID/session/root, unknown/closed tokens, cross-session per-SID quota enforcement, global quotas, idle expiry, oversize rejection, 25 read-close races, and cleanup. Source-lock tests passed for concurrent writers, delete access, pre-existing writers, and writable mapped views. Failure paths now clear caller token/size outputs before work begins.

See `docs/BROKER-READ-SNAPSHOT-MANAGER-ACCEPTANCE.md` for exact results and limitations. The manager is a correctness-first component prototype: all operations currently share one exclusive lock; absolute expiry has not been independently timed; crash cleanup and actual service-account DACL integration remain untested; and authenticated framed create/read/close operations still need implementation. The source HANDLE must be opened by the Broker with read-only access and `FILE_SHARE_READ`, and the caller must keep it open until snapshot creation returns. `file_read_chunk` remains Partial; Phase 1 remains IN PROGRESS / NOT ACCEPTED; Production remains NO-GO.
