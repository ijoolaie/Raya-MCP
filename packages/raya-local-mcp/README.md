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

## Maturity

Version 0.1.0 is the first extracted package boundary. Independent consumer install and full clean-room acceptance are still required before publication.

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
