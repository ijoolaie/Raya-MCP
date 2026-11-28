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

Chunk response v1 carries `totalBytes:u64-le`, `offsetBytes:u64-le`, then the returned bytes. The Broker obtains size and content from one request-scoped validated file HANDLE. A requested range that reaches EOF is clamped to the remaining bytes; an offset beyond EOF is rejected. Each MCP call is a separate Broker request: callers should compare `totalBytes` across calls and restart if it changes. Cross-call snapshot/identity continuity is not yet implemented.

This integration currently targets the isolated Broker v2 test service and its configured pipe. It is not a production service installer, deployment configuration, or acceptance of the other filesystem operations. The isolated end-to-end slice has passed Elevated acceptance. Production use remains disabled until a stable configurable service/pipe/root-policy lifecycle, production enforcement, and acceptance of the remaining filesystem operations are completed.
