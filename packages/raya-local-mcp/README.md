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

## Maturity and acceptance

Version `0.1.0` is the first extracted package boundary.

Verified locally on 2026-12-02 through `npm run verify:modular`:
- The packed Core + Local MCP packages installed in an isolated clean consumer.
- The Local MCP consumer STDIO smoke test discovered the expected 47 tools.
- The authenticated Streamable HTTP consumer smoke test rejected unauthenticated initialization (401) and accepted authenticated initialization (200).
- The modular verification also passed all four package-selection profiles and Bridge-to-Local-MCP integration.

This evidence establishes the current package boundary and tested consumer flows; it does **not** establish Production filesystem confinement as race-free, a supported Windows/OS matrix, or a published release. The package remains unpublished. API compatibility policy, release/signing policy, and the stronger Broker/Production security gates remain separate work. See `docs/PRODUCT-STATUS-SYNC-2026-12-02.md` and the repository's Phase 1 acceptance records.
