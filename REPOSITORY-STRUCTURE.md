# Raya MCP Stack — Repository Structure

The target modular product architecture and migration gates are defined in [docs/architecture/MODULAR-PRODUCT-ARCHITECTURE.md](docs/architecture/MODULAR-PRODUCT-ARCHITECTURE.md). The current tree contains separate Core, Local MCP and Bridge workspace packages plus the Stack meta-package. All four packages were published at `0.1.0` under tag `packages-v0.1.0`; authenticated Registry installation and consumer smoke acceptance passed in hosted verify-only run #47537526562. The remaining release gates are package visibility/access review, clean-machine first run, external client setup, release notes, and upgrade/rollback. No GitHub Release exists yet.

The canonical local Git root is `C:\Users\Ali\local-mcp-bridge`, with remote `https://github.com/ijoolaie/Raya-MCP`. Workspace organization and preserved legacy workspaces are documented in [docs/WORKSPACE-ORGANIZATION-2026-12-05.md](docs/WORKSPACE-ORGANIZATION-2026-12-05.md).

```text
Raya-Local-MCP/
├── packages/raya-mcp-core/     # Core library package
├── packages/raya-local-mcp/     # Local MCP server package
├── packages/raya-bridge/         # Bridge/Admin Panel/connector package
├── packages/raya-stack/          # Stack meta-package and profile manifest
├── server.mjs, advanced-tools.mjs, format-tools.mjs, url-tools.mjs  # compatibility wrappers
├── package.json, package-lock.json, *.mjs tests
├── start-*.cmd / *.ps1 / *.vbs
├── raya-admin-panel/
├── docs/ and PROJECT-STATUS.md
├── assets/
├── .github/agents/ and workflows/
├── .native-probe/             # experimental filesystem/lifecycle probes
└── research/
    └── broker-prototype-v2-20261106/
```

## Canonical workspace layout

- `packages/`: the four supported product packages.
- `docs/`: architecture, status, decisions, operations, acceptance and handoff records.
- `.native-probe/`: isolated native security experiments; not Production code.
- `research/`: Broker v2 prototype and other non-production research. The local `research/broker-prototype-v2-20261106/` corpus is excluded from accidental staging.
- `.worktrees/`: active Git worktrees belonging to this canonical repository.
- Machine-local configs, credentials, backups, logs, downloads, generated artifacts, `tools/`, and `workspaces/` are local-only and must not be committed.

See [docs/WORKSPACE-ORGANIZATION-2026-12-05.md](docs/WORKSPACE-ORGANIZATION-2026-12-05.md) before moving any legacy workspace; Git worktree metadata and dirty research must be preserved.

## Target products and current code mapping

- **Raya MCP Core:** extracted package at `packages/raya-mcp-core/`; owns MCP server construction and transport factories. Core is distributed as a library package (not an end-user CLI); its packed tarball passed an isolated consumer install/import check. The `0.1.0` package was published under `packages-v0.1.0`; authenticated Registry consumer acceptance passed. Broader explicit transport lifecycle policy remains a separate design/maintenance item.
- **Raya Local MCP:** package at `packages/raya-local-mcp/`; owns the local server runtime and capability handlers and depends on Core. Root paths are compatibility wrappers.
- **Raya Bridge:** package at `packages/raya-bridge/`; Admin Panel, tunnel lifecycle manager and programmatic MCP connector; depends on Core client/transport APIs, not Local MCP.
- **Raya MCP Stack:** meta-package at `packages/raya-stack/` pins the component versions and declares the four supported install profiles. The `0.1.0` Stack package was published under `packages-v0.1.0`; hosted authenticated install and consumer smoke acceptance passed. Clean-machine first run and upgrade/rollback evidence remain open.

Core, Local MCP and Bridge have separate npm workspace package boundaries. The Bridge connector supports STDIO and Streamable HTTP, and authenticated Admin Panel endpoint-profile CRUD is merged and manually accepted. All four packages were published at `0.1.0`; hosted Registry consumer acceptance passed. Remaining release gates are listed above.

## Exclusions

Not part of this repository: wardrobe/Blender `tools/`, local `workspaces/`, unrelated Agent/Control Center sources, local configuration, credentials, backups, logs, downloads, caches, build output and compiled artifacts.

See `IMPORT-MANIFEST.md`, `docs/IMPORT-REVIEW.md`, and `PROJECT-STATUS.md` for the curated-tree scope and validation state.
