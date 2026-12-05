# Admin Panel Credential Recovery — 2026-12-04

## Scope

Prepare the credential-recovery work as an isolated change based on the latest GitHub `main`. This slice contains only the Bridge package Admin Panel credential lifecycle, its UI, tests, and supporting documentation. It deliberately excludes the unrelated local MCP profile editor, privileged-helper work, native filesystem probes, large prototype trees, local runtime configuration, and legacy root-level launchers.

## Behavior

- The Admin Panel process starts without `CONTROL_PLANE_API_KEY` in its environment.
- The current-user DPAPI credential is read only when a tunnel start is requested.
- The API key is injected only into the tunnel child environment through `buildTunnelEnvironment`; it is not added to the panel process environment, saved to JSON, shown in diagnostics, or written to logs.
- Settings accepts a replacement key. Explicit HTTP 401/403 validation results reject it. A network failure is reported as unverified and does not prevent offline recovery.
- The PowerShell helper writes an encrypted temporary file, verifies a DPAPI decrypt round-trip, creates a timestamped backup of an existing credential, and replaces the store file. It supports Status, Read and Replace operations.
- Replacing a key while a panel-managed tunnel is running uses the serialized lifecycle queue to stop and restart it. The API response distinguishes a confirmed restart from a restart requiring attention.
- Troubleshooting runs panel, credential-store, API-authentication, configuration, executable, tunnel-health, readiness and MCP-health checks independently. It never returns key contents.
- A standalone `raya-credential-recovery.ps1` supports `Status`, `Diagnose` and secure-prompt `Replace` without starting the Admin Panel or tunnel. `Diagnose` checks DPAPI readability and, when a key is present, tests API authentication without displaying the key. CLI replacement verifies DPAPI storage and creates a backup without requiring network/API validation.
- Credential status is cached for up to 10 seconds during routine status polling; explicit diagnostics refreshes it.

## Tests and evidence

- `npm run check` — PASS.
- `npm test` — PASS on Windows / Node 22; includes the existing Bridge connector tests, UI script parsing, live Admin Panel startup without `CONTROL_PLANE_API_KEY`, authenticated status/diagnostics routes, invalid-key rejection before network/storage, missing-key tunnel-start failure, isolated DPAPI missing/replace/read/backup/invalid-input tests, standalone CLI Status/Diagnose without the Admin Panel, and CLI secure-prompt replacement against an isolated temporary DPAPI store (with an assertion that the key is not echoed).
- The DPAPI test uses a disposable temporary `LOCALAPPDATA` directory. It does not read or modify the user's actual `%LOCALAPPDATA%\RayaMCP\control-plane-key.dpapi` file.
- No real API key was submitted or rotated. No live tunnel or panel was restarted by these tests.

## Release boundaries

- This slice was merged to GitHub `main` through PR #24 on 2026-12-04. Automated acceptance is recorded above; live production credential rotation and managed-tunnel restart remain manual, user-authorized operations.
- The original dirty repository at `C:\Users\Ali\local-mcp-bridge` was preserved. The merged change was developed in `.worktrees\admin-panel-credential-recovery-20261204` on branch `feature/admin-panel-credential-recovery-20261204`, based on `origin/main`.
- PR #24 is already merged; do not replay this branch or re-submit the same change.
- A real credential rotation and restart/rollback acceptance remains a manual, user-authorized operation; do not use the user's production key as a test fixture.
