# Raya MCP Stack — Integration Status

**Review date:** 2026-12-05\
**Tree:** Draft PR #29 on branch `raya/local-trusted-release-20261205`; candidate head `bd1e2b5` locally includes latest `main` commit `dde25133f734e7c3466ec4602197f5df678685df`\
**Status:** Draft PR #29 contains the Local Trusted Mode release candidate. Its latest hosted CI run #47525742089 passed; clean-machine acceptance and candidate-specific Tunnel Client child-environment propagation remain open. PR #23 (dependency-security ledger reconciliation), PR #24 (credential recovery), PR #25 (Admin Panel endpoint-profile CRUD), and PR #26 (post-merge documentation reconciliation) are merged. Route C is part of `main`; its manual browser CRUD and live local STDIO connect/discover/invoke/disconnect acceptance passed before merge, and its hosted Windows / Node.js 22 CI workflow #113 passed. The original local checkout remains dirty and is preserved; no local changes were copied into this documentation worktree.

## Current route status

| Route | Status | Current evidence / remaining gate |
|---|---|---|
| A — Modular packages | Implemented in GitHub `main`; revalidated in isolated release-candidate worktree | Four separately packaged components and all four consumer profiles passed `npm run verify:modular` on 2026-12-05 after the explicit-root startup change. |
| B — Native Broker/Provisioner | **NOT ACCEPTED / Production NO-GO** | PRs #15–#20 and related prototypes remain isolated research/test work. No Production handler integration; Phase 1 filesystem confinement is not accepted. |
| C — Admin Panel endpoint profiles | **Merged and manually accepted** | PR #25 merged as `d49623b16a0b2e6107c74fe50e9af5e1a2821d0e`; authenticated profile create/update/delete, live fixture connect/discover/call/disconnect and cleanup passed. Bridge tests 18/18 and hosted workflow #113 passed. |
| D — CI / packaging / release | **Candidate validated locally; release pending** | Main CI run #47490809179 passed on Windows / Node.js 22. Local `npm ci`, lint, full tests, modular clean-install profiles, audit and package dry-runs passed in the isolated candidate. GitHub Packages publication, version/tag, published-package first-use, release acceptance and upgrade/rollback evidence remain pending. |

PR #23 merged as `884d8737df81ff04d6e040643a92cd5476294a1a`; it reconciles the dependency-security ledger for `minimatch@11.0.10`. The GitHub Dependabot alert itself has not been independently queried and must not be reported as closed based only on `npm audit` or the ledger. Nine Draft PRs (#14–#20, #28–#29) remain open. PR #27 was merged as `dde25133f734e7c3466ec4602197f5df678685df`; its merge-commit CI run #47526693238 completed successfully. PR #13 was closed without merge; its proposal to keep Raya Agent in this repository was not adopted and conflicts with the approved 2026-11-05 separate-repository architecture decision. PR #14 is a shared-client isolation design proposal; PRs #15–#20 are test-only/native research; PR #27's documentation-only branch synchronization is merged; PR #28 is a test-only overlapped transport experiment. None changes the Production NO-GO gate. Do not merge Draft PRs as a batch.

The original dirty checkout (`security/hardlink-alias-policy-probe`) and existing worktrees remain preserved. Release-candidate work is isolated in `raya/local-trusted-release-20261205`, based on current `main`; it does not alter those workspaces. See [docs/RECONCILIATION-2026-12-05.md](docs/RECONCILIATION-2026-12-05.md) for earlier source/branch preservation evidence; note that its PR inventory predates the #23/#25/#26 merges.

## Product shape

The approved product family is **Raya MCP Stack**, composed of three independently useful and composable components plus an integrated distribution meta-package:

1. **Raya MCP Core** — protocol runtime, transport and public MCP contracts.
2. **Raya Local MCP** — local workspace and machine capabilities, built on Core.
3. **Raya Bridge** — connectivity, lifecycle and orchestration for compatible MCP endpoints.
4. **Raya MCP Stack** — integrated meta-package and compatibility manifest for the supported component profiles.

Users should be able to install any supported component profile or the full Stack. The formal dependency rules and migration gates are in [docs/architecture/MODULAR-PRODUCT-ARCHITECTURE.md](docs/architecture/MODULAR-PRODUCT-ARCHITECTURE.md).

**Current implementation reality:** Raya MCP Core (`@ijoolaie/mcp-core`), Raya Local MCP (`@ijoolaie/local-mcp`) and Raya Bridge (`@ijoolaie/bridge`) exist as separate npm workspace packages; the integrated `@ijoolaie/stack` meta-package pins all three. Local MCP and Bridge depend on Core public APIs; Bridge does not depend on Local MCP. The Bridge connector supports STDIO and Streamable HTTP. Admin Panel endpoint-profile CRUD is merged to `main` through PR #25 (`d49623b`); the manual browser and live local STDIO acceptance, focused Bridge tests (18/18), and hosted workflow #113 passed. Package publication and Release 1.0 acceptance remain pending. Raya Agent is a separate product/repository by the approved 2026-11-05 architecture decision; it is not implemented by this stack.

## Current source map

| Logical module | Current files | Notes |
|---|---|---|
| Raya MCP Core | `packages/raya-mcp-core/` | Extracted library owns MCP server/client construction and STDIO/Streamable HTTP client/server transport factories; Local MCP registers capabilities through the public factory API |
| Raya Local MCP | `packages/raya-local-mcp/src/` | Independently packaged workspace component; depends on Core; owns server runtime and local tool handlers. Root-level module files are compatibility wrappers. |
| Raya Bridge | `packages/raya-bridge/src/`, root `raya-admin-panel/` compatibility files and `start-*` launchers | Admin Panel + generic STDIO/Streamable HTTP connector; depends on Core, not Local MCP; external Tunnel Client |
| Raya MCP Stack | `packages/raya-stack/` | Full distribution meta-package, pinned compatibility manifest and four component-selection profiles |
| Research only | `.native-probe/`, `research/` | Not production runtime dependencies |

## Historical modularization progress (baseline 2026-11-26)

- **Gate 0 — Architecture baseline: documentation completed and integrated into the source working tree.** The approved product model, component responsibilities, dependency rules, adoption profiles, independent version/release expectations and migration gates are recorded in `docs/architecture/MODULAR-PRODUCT-ARCHITECTURE.md`.
- README, architecture overview, repository structure, development guide and operations index now point to the modular product model and explicitly distinguish target architecture from current implementation.
- **Gate 1 — Core extraction: implemented as an installable library package.** Added `@ijoolaie/mcp-core@0.1.0` under `packages/raya-mcp-core/`, with an initially versioned JS API (`0.1.0`), MCP server factory, STDIO/Streamable HTTP transport factories, package README and five server/client/transport unit tests plus one Core-only STDIO integration test. The Local MCP package creates its MCP server and transports through Core; the root workspace links both packages through semver workspace dependencies.
- Core package tests: 6/6 passed (server/client/transport API checks plus a Core-only STDIO integration test). Core package dry-run: 4 publishable files, no bundled dependencies. `npm run check` passed. Dedicated STDIO integration listed 47 tools; HTTP smoke test confirmed unauthenticated requests return 401 and authenticated initialize returns 200. After correcting the smoke test's stale `maxSessions` expectation from 32 to the source-defined 64, the full STDIO smoke suite passed 52/52 checks.
- **Remaining Gate 1 work:** explicit transport lifecycle orchestration and a published contract compatibility policy remain pending; the private registry workflow is configured but has not yet run on GitHub. The Core-only package install and STDIO handshake have passed.
- The root npm package remains a private workspace/compatibility shell (`local-mcp-bridge@0.1.0`); its package identity has not yet been renamed.

- **Gate 2 — Local MCP extraction: package boundary implemented and consumer-tested.** Added `@ijoolaie/local-mcp@0.1.0` under `packages/raya-local-mcp/`, with Core as a semver dependency, local capability modules and the STDIO/HTTP runtime. The root package now uses npm workspaces; root `server.mjs` and tool-module files are compatibility wrappers.
- Packed Core + Local MCP tarballs installed together in a clean temporary consumer project (293 packages). The installed Local MCP server started over STDIO without Bridge and exposed all 47 expected tools; key workspace, process, URL and PDF tool families were present. A separate clean consumer HTTP test returned 401 without a token and 200 for authenticated initialize with a stateful MCP session ID.
- **Gate 3 — Bridge package boundary: implemented and consumer-tested.** Added `@ijoolaie/bridge@0.1.0` as a workspace package with Core as its only runtime dependency and no Local MCP dependency. The Admin Panel server/UI live under `packages/raya-bridge/src/admin-panel/`; the programmatic connector lives under `packages/raya-bridge/src/connector/`. Workspace/config paths, tunnel profile and health URLs are configurable by environment variables, and headless startup can suppress browser launch.
- The Bridge package and Core dependency were installed from packed tarballs in a clean consumer project (97 packages). The connector attached to the Core example MCP server over STDIO, discovered the `ping` tool and invoked it (`pong`) without Local MCP. The packed-consumer Admin Panel API acceptance also passed: unauthorized dashboard/API requests returned 401; a configured endpoint was listed, connected, its `ping` tool discovered and invoked (`pong`), then disconnected. Bridge-to-Local-MCP HTTP integration completed initialize (200), initialized notification (202), GET (200), tools/list (200) and tools/call (200), discovering and invoking against all 47 tools.

- **Gate 3 — Bridge connector: implemented and tested.** The package uses Core's public client/transport API and supports arbitrary configured STDIO and Streamable HTTP MCP endpoints. The Bridge package tests passed 8/8: STDIO and Streamable HTTP connector behavior, endpoint configuration/security, and Admin Panel inline-script/UI wiring. The Admin Panel now provides endpoint listing, connect/disconnect, tool discovery and invocation for locally preconfigured profiles. Profile editing remains a local file operation.
- **Gate 4 — Stack distribution: implemented and clean-install profile-tested.** Added `@ijoolaie/stack@0.1.0` with pinned dependencies on Core, Local MCP and Bridge. Its versioned manifest describes Core-only, Local-MCP-only, Bridge-only and Full-Stack profiles. Stack manifest tests passed 3/3; all four profiles installed successfully from packed tarballs in four separate clean consumer folders, with the expected dependency inclusion/exclusion.

- **Gate 5 — CI enforcement: integrated into the source working tree.** Added `scripts/verify-modular-packages.mjs` and `npm run verify:modular`; it checks package identity/dependency boundaries and forbidden source imports, packs all four packages, installs each adoption profile into a fresh consumer, runs Local MCP's 47-tool STDIO smoke and Bridge's Core-only connector check. `npm run verify:modular` passed locally after the final Bridge Admin Panel endpoint UI/API integration. It runs the root syntax check, Core 6/6 tests, Bridge 8/8 tests, Stack 3/3 tests, package/import boundary assertions, all four packed clean-install profiles, Local MCP's 47-tool STDIO consumer smoke, Bridge's connector smoke, Bridge-to-Local-MCP Streamable HTTP integration smoke and the packed-consumer Admin Panel auth/endpoint lifecycle smoke. `.github/workflows/ci.yml` now runs it before the legacy aggregate tests; hosted Actions execution awaits a commit/push.

## Historical validation evidence (baseline 2026-11-26)

- The pre-install curated source tree contained 918 files at the initial staging audit; its measured size before generated `node_modules/` was approximately 5.88 MB. `node_modules/` is ignored and excluded from release contents.
- Forbidden-file audit previously returned zero matches.
- Relative import audit of the primary runtime, panel and smoke-test entry points found zero missing relative imports.
- `npm ci --ignore-scripts --no-audit --no-fund` passed after all four workspace packages were added (209 packages); `npm run check` passed (syntax checks only). Core package tests passed 6/6; Bridge package tests passed 8/8; `core-integration-smoke.mjs` confirmed the STDIO server exposed 47 tools; `http-smoke-test.mjs` passed authenticated/unauthenticated checks; `npm pack --dry-run --json` showed the intended 4-file Core package payload. The packed Core tarball was installed in a clean consumer project and its API/STDIO example passed without Local MCP or Bridge. Separately, packed Core + Local MCP tarballs installed in a clean consumer project and the installed Local MCP server passed STDIO tool discovery without Bridge; a packed-consumer HTTP check also confirmed 401 without a token and 200 with a valid bearer token. Packed Core + Bridge consumer acceptance passed: Bridge connected to the Core example MCP server over STDIO, discovered and invoked `ping` (`pong`), and no Local MCP package was installed. Bridge package tests passed 8/8; Stack manifest tests passed 3/3; all four install profiles passed packed clean-consumer acceptance. The STDIO smoke test's stale `maxSessions` expectation was corrected from 32 to the source-defined 64, after which all 52 assertions passed. Panel server/launcher checks and prior documentation/import audits remain recorded in `docs/ACCEPTANCE-RESULTS.md`.
- Package manifest audit found two optional executable-only native test aliases pointing to omitted compiled binaries; those aliases were removed from the modularized manifest. The same audit found `jszip` was imported directly but only supplied transitively, so the root manifest now declares `jszip@3.10.2` directly and updates the lockfile. Existing source-only native test scripts were preserved when merging the root manifest.
- Dependency installation and the phase-4 acceptance checks are recorded in `docs/ACCEPTANCE-RESULTS.md` after execution.

## Important operational limits

- The Admin Panel config files and Tunnel Client binary/profile are intentionally not included. A clean clone needs local setup before panel management/tunnel actions can work.
- The server runs with the Windows account's permissions; it is not an OS sandbox.
- Production filesystem race-resistant confinement is not accepted merely because prototype probes exist.
- The aggregate `npm test` is not safe to run casually on a user's live configuration: `format-smoke-test.mjs` persists `search.maxDepth=8` to `raya-config.json` without restoring the prior value. The HTTP smoke test also starts a local listener.
- Native probes are opt-in and must be reviewed individually in disposable workspaces.

- Packed profile acceptance: Core-only, Local-MCP-only, Bridge-only and Full-Stack each installed successfully from tarballs in isolated clean consumer folders. The Bridge-only consumer connected to the Core sample MCP server and invoked `ping` (`pong`); the Full-Stack consumer imported and read the Stack profile API.

## Publication state

- The four package identities now use the GitHub-owner scope `@ijoolaie/*`; package manifests declare `https://npm.pkg.github.com` and link to `ijoolaie/Raya-MCP`.
- Added `.github/workflows/publish-github-packages.yml` with tag/manual triggers, `GITHUB_TOKEN`, and job-scoped `contents: read` / `packages: write` permissions. It verifies modular acceptance before publishing Core, Local MCP, Bridge, then Stack.
- Added `docs/operations/GITHUB-PACKAGES-PUBLISHING.md` with private install/authentication and first-release instructions.
- Scope migration updated 34 source/documentation/configuration files and the npm lockfile. `npm ls --depth=0` resolves all four renamed workspace packages.
- `npm run verify:modular` passed after the scope migration: syntax checks, Core 6/6, Bridge 8/8, Stack 3/3, all four clean-install profiles, Local MCP and Bridge consumer smoke tests, and HTTP integration.
- `npm pack --dry-run` passed for all four packages; current local package contents are 4 / 6 / 12 / 4 files respectively (Core / Local MCP / Bridge / Stack). The Bridge count includes the Admin Panel first-run templates. Static registry/lock/workflow checks passed.
- PR #25 hosted Windows / Node.js 22 workflow #113 passed. The post-merge `main` push workflow #47490809179 completed successfully on 2026-12-05. No package publication has occurred; GitHub package visibility/permissions must be confirmed after first publication.

## Local Trusted Mode release candidate — 2026-12-05

Candidate scope: deliver a useful local-first MCP release without claiming OS sandboxing or race-free filesystem confinement. The candidate uses STDIO as the primary transport; optional HTTP remains authenticated and loopback-only. Remote/tunnel exposure and multi-principal shared service are out of scope for this first release.

- `MCP_ALLOWED_ROOTS` is now mandatory for direct Local MCP startup. Missing/empty configuration fails closed; no implicit user-profile or project-folder roots are granted.
- `start-mcp-stdio.cmd` preserves an explicitly supplied allowlist and otherwise grants only its own repository directory. It no longer embeds machine-specific paths. PowerShell remains disabled unless the server process is explicitly opted in with `MCP_ENABLE_POWERSHELL=true`.
- Bridge Admin Panel now validates `panel-config.json` roots and passes `MCP_ALLOWED_ROOTS` plus the explicit PowerShell opt-in to the external Tunnel Client process. Actual inheritance from that external process to its configured MCP child still requires live acceptance.
- Added `startup-config-test.mjs` to the standard test and syntax-check chain; updated HTTP smoke setup to supply an isolated root. Updated Local MCP installation guidance with a copy-ready STDIO client configuration and the security-boundary record.
- Candidate environment: Windows 11, Node.js 22.23.2, npm 10.9.8; clean worktree now synchronized with `main` at `dde25133f734e7c3466ec4602197f5df678685df`; earlier isolated clean-install validation installed 209 packages using `npm ci --ignore-scripts --no-audit --no-fund`.
- Verified: `npm run lint` PASS; `npm test` PASS (startup fail-closed regression, 42 core smoke assertions, 34 format/config checks, HTTP 401/200, 36 URL/SSRF checks); `npm run verify:modular` PASS (Core 6/6, Bridge 19/19, Stack 3/3, all four clean-install profiles and packed consumer integrations); final `npm audit --omit=dev` reported zero vulnerabilities; all four package `npm pack --dry-run` checks passed after the final startup, Bridge environment and documentation edits.
- GitHub `main` CI run #47490809179 passed all six workflow steps, including dependency audit, syntax checks, modular package verification and the MCP/format test suite.
- Not accepted yet: published-package installation/authentication, clean-machine first-run by a new user, upgrade/rollback, external client setup, and any production claim of race-free filesystem confinement. Native Broker Phase 1 remains NOT ACCEPTED / Production NO-GO.
- Candidate committed as `270d2488afe7c58413229bdff0ad7b4edceed255` and pushed to `raya/local-trusted-release-20261205`; Draft PR #29 is open. No tag, package publication, Release, live service restart, or change to the original dirty checkout was made.

Historical staging note (2026-11-26): the modularized files were transferred into the source working tree. Fifteen pre-existing collision files were backed up under `C:\Users\Ali\Raya-Local-MCP-staging-20261126\source-collision-backup-20261126` before replacement; the root `package.json` was merged to retain source-only scripts and dependencies. The existing dirty worktree changes were not reset or cleaned. No Git add, commit, push, tag, or release has been created.