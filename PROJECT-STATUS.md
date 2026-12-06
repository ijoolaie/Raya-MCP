# Raya MCP Stack — Integration Status

**Review date:** 2026-12-06\
**Tree:** GitHub `main` at `3a82027c8157c25fa4dc749a76c41b6ee13156b1` (2026-12-06; PR #37 squash merge). PRs #14, #36 and #37 are merged; PR #37 head CI run #185 passed and post-merge main CI run #186 passed. The original dirty checkout and all pre-existing worktrees remain preserved.\\
**Status:** The four v0.1.0 packages are published; authenticated hosted Registry consumer acceptance passed (run #47537526562), and post-merge `main` CI run #47540016043 passed. PR #14, PR #36 and PR #37 are merged; PR #36 post-merge CI run #180 and PR #37 final PR-head CI run #185 passed. Post-merge main CI run #186 passed. Seven Draft research PRs remain open (#15–#20 and #28) and are intentionally unmerged because they do not establish Production Broker acceptance. Local Trusted Mode is a conditional GO only for single-user, trusted-host, local STDIO use with narrow explicit roots. It is not an OS sandbox, race-free filesystem boundary, shared multi-principal service, or approved public/remote endpoint. Remaining release gates: package visibility/access review, clean-machine first run, external MCP-client setup, release notes, and upgrade/rollback. No GitHub Release currently exists. See [Local Trusted Mode readiness](docs/LOCAL-TRUSTED-MODE-READINESS-2026-12-06.md) and [first-run acceptance checklist](docs/operations/LOCAL-TRUSTED-MODE-FIRST-RUN-ACCEPTANCE.md); the latter is planned and NOT RUN.

## Current documentation synchronization — 2026-12-06

- PR #33 (16 documentation/ignore/research-organization files) was squash-merged; CI run `47609892322` passed.
- PR #34 (HANDOFF merge-evidence update) was squash-merged; CI run `47610641447` passed.
- PR #35 (PR #34 merge-evidence follow-up) was squash-merged; CI run `47611427388` passed and post-merge `main` CI run `47612355672` passed.
- GitHub `main` is now `3a82027c8157c25fa4dc749a76c41b6ee13156b1`; PR #14 was squash-merged as a documentation-only design proposal after CI run #172 passed, PR #36 was merged as `9340724`, and PR #37 was squash-merged as `3a82027` after CI run #185 passed. Post-merge `main` CI run #186 passed.
- PRs #14, #36 and #37 are merged. PRs #15–#20 and #28 remain Draft, unmerged and research-only.
- Hosted CI runs #160–#174 all completed successfully. PRs #15–#19 passed the standard Windows / Node.js 22 workflow; PRs #20 and #28 passed all 13 native research test steps plus modular/package and MCP/format checks. PR #14's final documentation commit `50c452b` passed CI run #168 (`47614429235`). Its independent review clarified Windows process-identity limits, non-loopback bind controls, and process-wide capability-state isolation. Latest PR #14 documentation commit `aac2d86` inventories actual global stores `activeUploads`, `sessions`, `searches`, `recentCalls` and `stats`, plus usage/recent-call views and process-wide quotas; CI run #172 (`47615493030`) passed. PR #15's deterministic test demonstrates that the single-link count check is raceable after admission; it is negative security evidence, not an accepted enforcement boundary. PR #36 documentation CI runs #169 (`47614636618`), #171 (`47615361406`), #173 (`47615774589`) and #174 (`47615888842`) passed. Latest PR #36 head `c135f6ec384355bdf4a8e2a8bc1730a48d68448b` is undergoing CI run #177 (`47617351923`); runs #175 and #176 passed.
- PR #19's elevated cleanup scripts were independently reviewed but not executed: they can delete a fixed-name service without checking its image/account and change ACLs/delete fixed ProgramData fixture paths without proving ownership. Do not run them against a live machine without identity/ownership guards or a disposable VM snapshot.
- No product capabilities were added. No live service, tunnel, panel, credential, ACL, root or runtime configuration was changed.

## Current verified checkpoint — 2026-12-06

This checkpoint supersedes older SHA, PR-count and merge-status statements in the historical status sections below.

- GitHub `main`: `3a82027c8157c25fa4dc749a76c41b6ee13156b1` (PR #37 squash merge). PR #14 was merged as `c835f3e8ced6ac92325798fdc333ee0254198a49`; PR #36 as `9340724fcdeb213570111b465adc355859e82615`. PR #37 final PR-head CI run #185 passed; post-merge `main` CI run #186 passed.
- PR #14, PR #36 and PR #37 are merged. Seven Draft research PRs remain open: #15–#20 and #28. They remain unmerged because they do not constitute accepted Production Broker functionality.
- Post-merge CI runs #180 and #186 completed successfully, including dependency install/audit, syntax checks, modular package-boundary verification and MCP/format tests.
- Local Trusted Mode is suitable only as a conditional single-user, trusted-host, local workflow. It is not an OS sandbox, not race-free filesystem confinement, and not approved for shared multi-principal or public remote exposure.
- The dated source/runtime assessment and evidence matrix are in [LOCAL-TRUSTED-MODE-READINESS-2026-12-06.md](docs/LOCAL-TRUSTED-MODE-READINESS-2026-12-06.md).

## Documentation PR checkpoint — 2026-12-06

- The readiness and workspace-reconciliation documentation was committed in five commits on `docs/local-trusted-mode-readiness-20261206`, pushed to origin, and squash-merged as `3a82027c8157c25fa4dc749a76c41b6ee13156b1`.
- PR #37 was squash-merged as `3a82027c8157c25fa4dc749a76c41b6ee13156b1`; its final PR-head CI run #185 (`47626463273`) and post-merge `main` CI run #186 (`47626989672`) passed.
- PR #37 contained five documentation-only commits (initial `1d4c4a1`, follow-ups `c44f5fb`, `8b18388`, `8fbcd37`, and `6134548`) and was squash-merged as `3a82027`. CI run #185 passed for its final head and post-merge `main` CI run #186 passed. The PR added no product capability.
- The seven research Draft PRs (#15–#20 and #28) remain unmerged. PR #37 is documentation-only and does not change product behavior.


## Historical route status snapshot

**User-directed consolidation (2026-12-05; final validation 2026-12-06):** feature freeze; no new product capabilities; no file deletion; all active worktrees under `.worktrees/`; AI-Employee excluded; original dirty research checkout and legacy staging worktrees preserved. The single integrated final validation pass completed successfully in the isolated worktree; detailed results are below. Binding decisions: [docs/PROJECT-DECISIONS-2026-12-05.md](docs/PROJECT-DECISIONS-2026-12-05.md). Workspace map: [docs/WORKSPACE-ORGANIZATION-2026-12-05.md](docs/WORKSPACE-ORGANIZATION-2026-12-05.md).

| Route | Status | Current evidence / remaining gate |
|---|---|---|
| A — Modular packages | Implemented in GitHub `main`; revalidated in isolated release-candidate worktree | Four separately packaged components and all four consumer profiles passed `npm run verify:modular` on 2026-12-05 after the explicit-root startup change. |
| B — Native Broker/Provisioner | **NOT ACCEPTED / Production NO-GO** | PRs #15–#20 and related prototypes remain isolated research/test work. No Production handler integration; Phase 1 filesystem confinement is not accepted. |
| C — Admin Panel endpoint profiles | **Merged and manually accepted** | PR #25 merged as `d49623b16a0b2e6107c74fe50e9af5e1a2821d0e`; authenticated profile create/update/delete, live fixture connect/discover/call/disconnect and cleanup passed. Bridge tests 18/18 and hosted workflow #113 passed. |
| D — CI / packaging / release | **v0.1.0 published; hosted Registry acceptance passed** | Tag `packages-v0.1.0` published all four packages (Actions #47533407391). Authenticated installation and consumer smoke tests passed in verify-only run #47537526562; post-merge `main` CI #47540016043 passed. Remaining: visibility/access review, clean-machine first run, external client setup, release notes, and upgrade/rollback. No GitHub Release exists. |

PR #23 merged as `884d8737df81ff04d6e040643a92cd5476294a1a`; the GitHub Dependabot alert state remains independently unverified. PRs #24–#27 and #29–#32 are merged. PR #29 delivered Local Trusted Mode; PR #30 added post-publish Registry acceptance; PR #31 fixed consumer smoke module resolution; PR #32 recorded successful published-package acceptance. PR #27's merge-commit CI run #47526693238 passed. PR #13 was closed without merge; Raya Agent remains a separate product/repository under the approved architecture decision. Current open Draft PRs are #14–#20 and #28. All eight are synchronized with their current base and mergeable, but remain unmerged. PR #14 is documentation-only; #15–#20 and #28 are test-only/native Broker research. CI runs #160–#167 all passed. PRs #15–#19 passed standard Windows / Node.js 22 checks; PRs #20 and #28 passed all native research suites and remaining package/MCP checks. PR #14's final documentation commit passed CI run #168. None changes the Production NO-GO gate. Review each draft independently; do not merge them as a batch.

The original dirty checkout (`security/hardlink-alias-policy-probe`) and existing worktrees remain preserved. The prior documentation consolidation is isolated in `.worktrees/docs-release-status-reconciliation-20261205`; the current PR synchronization documentation is isolated in `.worktrees/docs-pr-sync-20261206`, created from GitHub `main` at `4a5a321f880a0c5c1ac6b3bde78e6cb9555197d9`. No uncommitted source or native-probe work was copied, reset, or cleaned.

## Final integrated validation — 2026-12-06

Executed once in `C:\\Users\\Ali\\local-mcp-bridge\\.worktrees\\docs-release-status-reconciliation-20261205` on Windows with Node.js 22:

| Check | Result |
|---|---|
| `npm ci --ignore-scripts` | PASS — 209 packages installed; 0 vulnerabilities reported by install audit |
| `npm audit` | PASS — 0 vulnerabilities |
| `npm run lint` | PASS — complete syntax-check chain |
| `npm test` | PASS — fail-closed startup, 42 Local MCP smoke checks, 34 format/config checks, authenticated HTTP checks, 36 URL/SSRF checks |
| `npm run verify:modular` | PASS — Core 6/6, Bridge 19/19, Stack 3/3; Core-only, Local-MCP-only, Bridge-only and Full-Stack consumer profiles; packaged consumer smoke; `RAYA_MODULAR_PACKAGE_ACCEPTANCE_OK` |
| `git diff --check` | PASS after removing trailing whitespace from the new handoff |

All tests ran in the isolated documentation worktree, not the original dirty checkout or live runtime. No native Broker prototype suite was run because it is not supported Production behavior and cannot establish Phase 1 acceptance. No tunnel, panel, service, credential, ACL, or live runtime configuration was changed. The original dirty checkout and all pre-existing worktrees remain preserved.

## Product shape

The approved product family is **Raya MCP Stack**, composed of three independently useful and composable components plus an integrated distribution meta-package:

1. **Raya MCP Core** — protocol runtime, transport and public MCP contracts.
2. **Raya Local MCP** — local workspace and machine capabilities, built on Core.
3. **Raya Bridge** — connectivity, lifecycle and orchestration for compatible MCP endpoints.
4. **Raya MCP Stack** — integrated meta-package and compatibility manifest for the supported component profiles.

Users should be able to install any supported component profile or the full Stack. The formal dependency rules and migration gates are in [docs/architecture/MODULAR-PRODUCT-ARCHITECTURE.md](docs/architecture/MODULAR-PRODUCT-ARCHITECTURE.md).

**Current implementation reality:** Raya MCP Core (`@ijoolaie/mcp-core`), Raya Local MCP (`@ijoolaie/local-mcp`) and Raya Bridge (`@ijoolaie/bridge`) are separate npm workspace packages; `@ijoolaie/stack` pins the three components. Local MCP and Bridge depend on Core public APIs; Bridge does not depend on Local MCP. The Bridge connector supports STDIO and Streamable HTTP. Admin Panel endpoint-profile CRUD is merged through PR #25 and manually accepted. All four packages were published at `0.1.0` under tag `packages-v0.1.0`; authenticated Registry installation and packaged consumer smoke tests passed in hosted verify-only run #47537526562. Package visibility/access policy, clean-machine first run, external client setup, release notes, and upgrade/rollback remain open. Native Broker Phase 1 is a separate hardening track and remains NOT ACCEPTED / Production NO-GO.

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
- **Remaining Gate 1 work:** explicit transport lifecycle orchestration and a published contract compatibility policy remain separate design/maintenance items. The four packages are already published at `0.1.0`; hosted authenticated Registry installation and packaged consumer smoke acceptance passed in run #47537526562.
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
- PR #25 hosted Windows / Node.js 22 workflow #113 passed. Post-merge `main` CI run #47540016043 completed successfully after PR #32. The four v0.1.0 packages were published by run #47533407391; authenticated Registry installation and consumer smoke acceptance passed in verify-only run #47537526562. Package visibility and collaborator access still require separate review.

## Local Trusted Mode release candidate — 2026-12-05

Candidate scope: deliver a useful local-first MCP release without claiming OS sandboxing or race-free filesystem confinement. The candidate uses STDIO as the primary transport; optional HTTP remains authenticated and loopback-only. Remote/tunnel exposure and multi-principal shared service are out of scope for this first release.

- `MCP_ALLOWED_ROOTS` is now mandatory for direct Local MCP startup. Missing/empty configuration fails closed; no implicit user-profile or project-folder roots are granted.
- `start-mcp-stdio.cmd` preserves an explicitly supplied allowlist and otherwise grants only its own repository directory. It no longer embeds machine-specific paths. PowerShell remains disabled unless the server process is explicitly opted in with `MCP_ENABLE_POWERSHELL=true`.
- Bridge Admin Panel now validates `panel-config.json` roots and passes `MCP_ALLOWED_ROOTS` plus the explicit PowerShell opt-in to the external Tunnel Client process. An isolated Tunnel Client v0.0.17 `dev proxy` test confirmed that `MCP_ALLOWED_ROOTS`, explicit PowerShell opt-in and a dummy credential reached its spawned MCP STDIO child; an unrelated sentinel and `OPENAI_API_KEY` did not. The actual Local MCP child returned successful `initialize`, `tools/list` and `workspace_roots` responses (HTTP 200), exposed 47 tools, and returned exactly the one disposable configured root. A separate stub-child assertion verified the five environment propagation/filtering conditions. This proves the tested local child-launch path, not published-package or clean-machine acceptance.
- Added `startup-config-test.mjs` to the standard test and syntax-check chain; updated HTTP smoke setup to supply an isolated root. Updated Local MCP installation guidance with a copy-ready STDIO client configuration and the security-boundary record.
- Candidate environment: Windows 11, Node.js 22.23.2, npm 10.9.8; the candidate was merged through PR #29. At that release-candidate checkpoint, GitHub `main` was `b6e8703b616d752f10f6d658a172458b58f56050`. Earlier isolated clean-install validation installed 209 packages using `npm ci --ignore-scripts --no-audit --no-fund`.
- Verified: `npm run lint` PASS; `npm test` PASS (startup fail-closed regression, 42 core smoke assertions, 34 format/config checks, HTTP 401/200, 36 URL/SSRF checks); `npm run verify:modular` PASS (Core 6/6, Bridge 19/19, Stack 3/3, all four clean-install profiles and packed consumer integrations); final `npm audit --omit=dev` reported zero vulnerabilities; all four package `npm pack --dry-run` checks passed after the final startup, Bridge environment and documentation edits.
- GitHub `main` CI run #47490809179 passed all six workflow steps, including dependency audit, syntax checks, modular package verification and the MCP/format test suite.
- Accepted: published-package installation/authentication and packaged consumer smoke tests for all four v0.1.0 packages in hosted verify-only run #47537526562. Still open: package visibility/collaborator access review, clean-machine first-run by a new user, external MCP-client setup, release notes, and upgrade/rollback. Any production claim of race-free filesystem confinement remains NOT ACCEPTED; Native Broker Phase 1 remains Production NO-GO.
- Local Trusted Mode was merged through PR #29 as `0babf0f90acadcecfba3455cc5d7b9a45406a471`. The `packages-v0.1.0` tag points to that release-candidate commit. Hosted publish run #47533407391 and verify-only Registry acceptance run #47537526562 succeeded. No live service restart was part of these release operations; the original dirty checkout remains untouched.

Historical staging note (2026-11-26): the modularized files were transferred into the source working tree. Fifteen pre-existing collision files were backed up under `C:\Users\Ali\Raya-Local-MCP-staging-20261126\source-collision-backup-20261126` before replacement; the root `package.json` was merged to retain source-only scripts and dependencies. The existing dirty worktree changes were not reset or cleaned. No Git add, commit, push, tag, or release has been created.
## GitHub Packages registry acceptance follow-up - 2026-12-05

The v0.1.0 tag packages-v0.1.0 was published successfully by GitHub Actions run #47533407391. All four npm publish steps succeeded. The follow-up Registry consumer acceptance is implemented in scripts/verify-published-packages.mjs and added as the registry_acceptance job in .github/workflows/publish-github-packages.yml. It requires an authenticated GitHub Actions run; local anonymous Registry access returned HTTP 401 and no user token was requested or exposed.

Local validation on the isolated branch from `0babf0f90acadcecfba3455cc5d7b9a45406a471`: `node --check scripts/verify-published-packages.mjs`, `npm ci --ignore-scripts` (209 packages), `npm run verify:modular` (Core 6/6, Bridge 19/19, Stack 3/3, four local clean-install profiles), and `git diff --check` passed. PR #30 was squash-merged as `f4591383d15d7292407ecf2613d1b21e38022387`. Its first hosted verify-only run #47536098799 installed all four published v0.1.0 packages but exposed a consumer smoke script-location issue. PR #31 fixed module resolution by running copied smoke scripts from the isolated consumer root; CI passed and PR #31 was squash-merged as `224d6d5b80517c70879708d13af82017c90d501f`. Post-merge verify-only run #47537526562 completed successfully: modular verification and authenticated Registry consumer installation/smoke both passed, while the publish job was skipped. No republish occurred. Package visibility and collaborator access still require separate review; clean-machine first-run, external client setup, and upgrade/rollback remain open acceptance gates.
## CI concurrency policy - 2026-12-06

- Added a workflow-level concurrency group keyed by PR number, falling back to `github.ref` for push runs, with `cancel-in-progress: true`.
- This prevents obsolete CI runs from continuing after a newer commit is pushed to the same PR while keeping distinct PRs and main-branch pushes in separate groups.
- Scope is `.github/workflows/ci.yml` plus this documentation; no product/runtime capability is changed. Branch `ci/concurrency-group-20261206` is pending hosted PR CI and review.


## Authoritative repository reconciliation — 2026-12-06

PR #39, #40 and #41 are merged. Latest main commit: `27977dc4d10bb33da687a91cb497438145ec8e68`. PR #41 CI run `47649908751` and post-merge main CI run `47650881554` passed. The dated Admin Panel backup ignore rule is present on main. This supersedes the earlier statement that PR #39 is pending. The canonical local checkout remains on the closed, unmerged PR #2 branch with 30 modified tracked files and 175 untracked files at initial inventory (174 currently visible after the backup ignore rule); preserve it and all linked worktrees. Full divergence inventory: `docs/REPOSITORY-RECONCILIATION-2026-12-06.md`. Open research PRs #15–#20 and #28 remain Draft and are not production-accepted.
