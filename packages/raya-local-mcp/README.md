# @ijoolaie/local-mcp

Raya Local MCP provides local workspace and machine capabilities on top of Raya MCP Core. It can run directly over MCP STDIO or authenticated Streamable HTTP; it does not require Raya Bridge.

## Run

```powershell
npm install @ijoolaie/local-mcp
node --input-type=module -e "import '@ijoolaie/local-mcp'"
```

For the normal CLI-style entry point, run `node src/server.mjs` from this package directory. Add `--http` to select Streamable HTTP; HTTP mode requires `MCP_BEARER_TOKEN` with at least 32 characters. `MCP_ALLOWED_ROOTS` can be set to a semicolon-separated list of allowed workspace roots.

## Architecture

- Depends on `@ijoolaie/mcp-core` for MCP server construction and transport factories.
- Owns filesystem, process/session, search, settings, URL and document-format tool implementations.
- Does not depend on Raya Bridge.
- The current package extraction preserves the existing tool handlers and root application wrapper for compatibility.

## Process and command lifecycle

The process/session tools launch an executable with an argument array (shell:false) and require the working directory to resolve under MCP_ALLOWED_ROOTS. Child environments are constructed from a restricted inherited-variable allowlist; secret-like override names are rejected and environment values are never returned by session listing. Managed sessions are capped (default 64, configurable up to 64), finished-session metadata expires after one hour, and stdout/stderr retention is bounded to 128 KiB per stream.

start_process supports a bounded initial wait and an optional 1-second to 24-hour timeout. If the initiating MCP request is cancelled during the initial wait, the newly launched child is terminated before the cancellation is returned. read_process_output uses character offsets, preserves split UTF-8 sequences, and reports dropped-prefix offsets when the retention cap is reached. interact_with_process accepts bounded stdin. force_terminate waits for the managed child to close and uses Windows process-tree termination; kill_process validates and terminates through the same opened .NET Process object to avoid a second PID lookup. Raya-managed PIDs must be terminated by session ID.

Both STDIO and authenticated HTTP server shutdown reject new process launches, drain in-flight start operations, and then terminate and reap active managed sessions. Process execution is not a security sandbox: the child runs with the Local MCP server user's permissions, workspace cwd validation does not confine executable behavior, and the current implementation does not assign children to a Windows Job Object. Windows process-tree termination uses taskkill /T; it is best-effort OS process management, not a hard isolation boundary.

Run the dedicated disposable Windows acceptance suite from the repository root:

```powershell
npm run test:process-lifecycle
```

This suite exercises argument-safe launch, output pagination/limits/UTF-8, stdin, invalid working directories, spawn failure, environment redaction, timeout, concurrent session capacity, cancellation cleanup, descendant termination, managed-PID protection, positive kill_process, and STDIO/HTTP shutdown cleanup.

## Maturity

Version 0.1.0 is the first extracted package boundary. Independent consumer install and full clean-room acceptance are still required before publication.

## Developer and workspace workflows

- `workspace_roots` lists configured roots; `workspace_list` returns a bounded first page of up to 500 entries and a `truncated` flag.
- `workspace_info` detects common project markers (Node, pnpm workspace, Python, Rust, Go, Ruby, PHP, .NET and container files), reports Git metadata presence, and summarizes Node `package.json` metadata when present.
- Package inspection is limited to 64 KiB. It returns package identity, workspace/package-manager flags, dependency counts and script names only; script command values are not exposed.
- Non-Broker directory enumeration uses a streaming iterator and stops after the 500-entry page plus one extra entry to determine truncation. Broker mode uses bounded Broker enumeration and Broker-backed manifest reads.
- `run_check` accepts only predefined checks. Git inspection presets include status, current branch, diff check/stat, changed and untracked files, and recent log. Test/diagnostic presets include npm test/lint/check, package tests, modular verification, pytest and Docker process/Compose status.
- Each `run_check` stdout/stderr stream retains at most 64 KiB and each check has a 120-second timeout. Windows npm presets invoke only fixed npm script names through cmd.exe; arbitrary shell commands or arbitrary Git arguments are not accepted by `run_check`.
- Project-defined npm scripts can have side effects. Review scripts before running them in an unfamiliar workspace. `run_check` is not a managed process session and does not provide the Phase 3 MCP cancellation/session lifecycle contract; timeout process-tree termination is best-effort.
- Dedicated tests: `npm run test:workspace`. End-to-end Local MCP STDIO smoke includes workspace discovery and Git/npm check workflows.

The feature is accepted only within this bounded local staging scope. It does not imply full IDE/project parsing, unbounded recursive inventory, production readiness, or arbitrary command execution safety.

## MCP management, diagnostics and structured errors

- The connected Local MCP server exposes 49 tools with object input schemas; process and search lifecycle identifiers are UUID-shaped and validated by their advertised schemas.
- workspace_roots lists configured workspace roots. get_config exposes runtime limits, allowed roots, capabilities and explicit security flags; it does not return secrets.
- set_config_value can persist only four bounded numeric settings (session/search caps and search limits). It cannot modify roots, authentication, secrets or shell policy. Concurrent settings writes are serialized.
- get_usage_stats provides bounded in-memory counts, per-tool/error-code totals, average sampled duration and active resources for the current MCP session. Aggregate call/error totals are server-wide; active counts are session-scoped.
- get_recent_tool_calls is session-scoped and returns metadata only. It does not retain arguments, command text, paths or raw exception messages.
- Tool-handler errors return isError=true with a structuredContent.error object containing a stable code and safe generic message. SDK input-schema validation remains an SDK/protocol response outside this handler envelope.
- Process and progressive-search records are scoped to the owning MCP session. Foreign or expired IDs are indistinguishable and return NOT_FOUND. Closing an authenticated HTTP MCP session aborts active requests, drains in-flight process starts/searches, terminates managed children and clears that session's resource records.
- Dedicated acceptance: npm run test:phase5. Evidence and limits: docs/PHASE5-MCP-MANAGEMENT-OBSERVABILITY-PLAN-2026-12-01.md.

Metrics are memory-only and reset on restart. Session ownership is not a role/tenant authorization system. STDIO uses one process-scoped owner. Process execution remains non-sandboxed and Windows tree termination uses taskkill /T rather than a Job Object. Phases 1–6 are ACCEPTED / CLOSED within their documented isolated staging scopes; Phase 7 remains NOT STARTED and explicitly prohibited; Production remains NO-GO. See docs/PROJECT-HANDOFF-2026-12-01.md, docs/PHASE6-INTEGRATED-SECURITY-RELIABILITY-PLAN-2026-12-01.md and docs/HANDOFF-PHASE6-2026-12-01.md.


## Authenticated Broker-backed file chunk reads (Windows)

`file_read_chunk` can be placed in Broker-required mode by setting all of these in the Local MCP process environment:

- `RAYA_BROKER_REQUIRED=true`
- `RAYA_BROKER_PIPE=\\.\pipe\<configured-local-pipe-name>`
- `RAYA_BROKER_ROOTS_JSON={"root-id":"C:\\absolute\\workspace"}`
- `MCP_ALLOWED_ROOTS` must include each mapped workspace root as an exact absolute path.

When Broker mode is enabled, configuration errors, unavailable service, protocol errors, and Broker errors fail closed. There is no filesystem fallback for `file_read_chunk`. The root-ID mapping is only a local path-to-ID selector; the Broker's independently protected roots policy and authenticated named-pipe peer check remain the authority for access.

The native Windows client is built with `npm --workspace @ijoolaie/local-mcp run build:broker-client` from a Visual Studio C++ build environment. The packaged client executable is `native/broker-client/broker-client.exe`; do not commit generated binaries. The client uses message-mode named-pipe I/O, validates framed response sequence/lengths, acknowledges each response frame, enforces a 5-second per-I/O timeout and a 12-second Local MCP operation deadline, and returns a binary-only stdout envelope.

Chunk response v1 carries `totalBytes:u64-le`, `offsetBytes:u64-le`, then the returned bytes. A requested range that reaches EOF is clamped to the remaining bytes; an offset beyond EOF is rejected. In Broker mode, the first `file_read_chunk` call creates an immutable read snapshot and returns a local opaque `snapshotId` when more chunks remain. Pass that `snapshotId` with the next `offsetBytes` to continue reading the same captured bytes; the Local MCP adapter binds it to the originating MCP session and exact file path, and closes the Broker token automatically when `done` becomes true. The raw Broker token is transferred to the native client through stdin and is never exposed in tool arguments or results. The local adapter keeps at most two active snapshots, with a 55-second idle and four-minute absolute local lifetime. The Broker snapshot manager caps each file at 16 MiB; if snapshot quota is unavailable, the adapter falls back to the existing request-scoped Broker chunk operation and returns `snapshot:false`, which does not guarantee continuity. Omitting `snapshotId` on a later call starts a new independent snapshot.

This integration currently targets the isolated Broker v2 test service and its configured pipe. It is not a production service installer or deployment configuration. The Local MCP snapshotId continuation adapter passed Elevated end-to-end acceptance on 2026-11-29 over STDIO and authenticated Streamable HTTP MCP tools/call, including two-session isolation, cross-session token rejection, HTTP DELETE snapshot cleanup, forced Broker termination recovery, startup orphan reaping and graceful shutdown cleanup. A separate real Local MCP HTTP-server test uses a deliberately nonresponsive fake named pipe to verify that response disconnect, session DELETE and server shutdown abort active native clients; this proves the Local MCP-to-native-client cancellation boundary, not Broker-side request cancellation or production service lifecycle. The acceptance still does not cover other filesystem providers or full cross-cutting production acceptance of all filesystem operations. Production use remains disabled until a stable configurable service/pipe/root-policy lifecycle, mandatory production enforcement and the complete 15-operation acceptance matrix are completed.

## Broker-backed filesystem routing and HTTP cancellation

When Broker-required mode is enabled, Local MCP routes file_read_chunk, file_read, workspace_list, get_file_info, read_multiple_files, list_directory, read_file_tail, and filename/content search through the authenticated Broker client. file_read uses a one-shot Broker batch read and retains the 256 KiB UTF-8 response cap; workspace_list uses bounded Broker enumeration (500 entries per configured root) and reports truncation and per-root errors. file_write, create_directory, move_file, and chunk uploads use Broker mutation paths. edit_block remains explicitly fail-closed in Broker-required mode.

Authenticated HTTP POST bodies are capped at 1 MiB and JSON-RPC batches are rejected. The HTTP adapter tracks active tools/call requests by MCP session and JSON-RPC request ID, caps the registry at 128 active requests, and aborts active tool signals on premature response disconnect, session DELETE, or server shutdown. The same request signal is combined with the MCP SDK signal for registered tools. Read-only Broker operations and search propagate cancellation to the native client; chunk-upload final publication combines request cancellation with the upload-session controller.

Atomic mutations (file_write, create_directory, and move_file) only check cancellation before Broker dispatch; they are not interruptible after dispatch. If the caller disconnects during an in-flight atomic mutation, the operation may still commit and the caller may not receive its result. Chunk-upload publication is atomic, but cancellation racing with commit can likewise leave an indeterminate outcome; callers should inspect the target before retrying. This is intentional fail-closed behavior, not a guarantee that a disconnected mutation was rolled back.

These routes and cancellation paths are still opt-in/test-service integration. The full Elevated acceptance runner must be rerun after the latest changes; production deployment remains disabled.
Security note (2026-12-01): the active feature branch lockfile pins cross-spawn 7.1.2, above the fixed 7.1.0 release for GHSA-ghv9-86vm-4v8m. The repository default branch still needs a separate minimal security PR; do not infer it is fixed from this feature branch.