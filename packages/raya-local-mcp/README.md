# @ijoolaie/local-mcp

Raya Local MCP provides local workspace and machine capabilities on top of Raya MCP Core. It runs directly over MCP STDIO or an optional authenticated Streamable HTTP endpoint; it does not require Raya Bridge.

## Install and run

```powershell
npm install @ijoolaie/local-mcp
$env:MCP_ALLOWED_ROOTS = (Resolve-Path "C:\Path\To\Your\Workspace").Path
node .\node_modules\@ijoolaie\local-mcp\src\server.mjs
```

`MCP_ALLOWED_ROOTS` is required and must contain one or more existing, trusted workspace directories separated by semicolons. No home-directory or project-folder defaults are granted. For authenticated Streamable HTTP, set `MCP_BEARER_TOKEN` to a private value of at least 32 characters and run the same entry point with `--http`. HTTP binds to `127.0.0.1` by default; do not expose it directly to the internet.

## MCP client configuration (STDIO)

Add a server entry to the MCP client's configuration and replace both placeholder paths with real paths on the host:

```json
{
  "mcpServers": {
    "raya-local": {
      "command": "node",
      "args": ["C:\\Path\\To\\Your\\App\\node_modules\\@ijoolaie\\local-mcp\\src\\server.mjs"],
      "env": {
        "MCP_ALLOWED_ROOTS": "C:\\Path\\To\\Your\\Workspace"
      }
    }
  }
}
```

For multiple workspaces, separate absolute paths in `MCP_ALLOWED_ROOTS` with semicolons. Do not add `MCP_ENABLE_POWERSHELL` unless you deliberately want to grant shell execution with the Windows account's permissions.

## Architecture

- Depends on `@ijoolaie/mcp-core` for MCP server construction and transport factories.
- Owns filesystem, process/session, search, settings, URL and document-format tool implementations.
- Does not depend on Raya Bridge.
- The current package extraction preserves the existing tool handlers and root application wrapper for compatibility.

## Maturity

Version 0.1.0 is the first extracted package boundary and was published to GitHub Packages on 2026-12-05. The hosted verify-only Registry acceptance installed all four published packages and passed the Local MCP STDIO consumer smoke check (run #47537526562). This does not yet establish clean-machine interactive setup, every external MCP client's configuration, package visibility for anonymous users, or upgrade/rollback behavior.
