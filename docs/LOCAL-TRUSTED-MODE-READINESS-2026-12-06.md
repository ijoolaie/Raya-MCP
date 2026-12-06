# Raya MCP — Local Trusted Mode Readiness Assessment

**Date:** 2026-12-06
**Reviewed source:** GitHub `main`, commit `9340724fcdeb213570111b465adc355859e82615` (PR #36 merge; post-merge CI run #180 passed)
**Worktree:** `.worktrees/local-trusted-mode-readiness-20261206` (isolated; original dirty checkout untouched)
**Scope:** Raya MCP / Local MCP / Bridge only. AI-Employee remains a separate project and is excluded.

## Executive decision

**Conditional GO** for a single-user, trusted-Windows-account, local STDIO workflow with a deliberately narrow set of trusted workspace roots.

**NO-GO** for describing the current implementation as an OS sandbox, race-free filesystem boundary, multi-principal service, or safe remotely exposed MCP endpoint. Do not expose Local MCP HTTP beyond loopback, and do not treat a tunnel or shared bearer token as principal isolation.

The v0.1.0 packages are published and hosted Registry consumer acceptance has passed. That is useful distribution evidence, but it is not the same as a first-run acceptance by a new user on a clean machine. Package visibility/access, clean-machine setup, external-client setup, release notes, and upgrade/rollback remain release gates.

## Evidence matrix

| Capability | Evidence in current source / tests | Status | Limitation / release consequence |
|---|---|---|---|
| Modular product packages | Core, Local MCP, Bridge and Stack are separate npm workspaces; package manifests and Stack profiles are present. Hosted verify-only Registry acceptance and the integrated validation recorded in the handoff passed. | Implemented | Package publication does not close package visibility, clean-machine onboarding, external client setup or upgrade/rollback. |
| STDIO MCP runtime | Local MCP starts with Core's STDIO transport; package README documents a direct STDIO client configuration. Prior integrated smoke/consumer acceptance discovered 47 tools. | Implemented | Current assessment did not rerun suites; evidence is from the recorded candidate/hosted runs, not a fresh test execution in this worktree. |
| Explicit workspace allowlist | `MCP_ALLOWED_ROOTS` is required at server startup; empty/missing roots fail closed. Paths are normalized and checked against configured roots. | Implemented, with limits | `start-mcp-stdio.cmd` defaults to the repository directory when the variable is absent. That is convenient but broader than a narrowly selected project folder. |
| Filesystem containment | `checkedPath` / `securePath` use lexical and canonical path checks; selected tests cover traversal and static junction/symlink escapes. | Partially implemented | Validation and later filesystem operations are separate path-based operations. TOCTOU, hard-link alias and namespace mutation races are not accepted as closed. Native Broker work remains research-only. |
| File writes / chunk uploads | Size caps, overwrite opt-in, exclusive create and same-directory temporary upload/publish behavior exist; smoke tests cover representative collisions and upload lifecycle. | Partially implemented | These semantics do not establish race-free parent/leaf identity or full transactional behavior under adversarial namespace changes. |
| Process execution | Argument-array spawning, `shell:false`, restricted child environment, bounded output and process-tree termination helpers exist. | Implemented for trusted local use | Child processes still run with the MCP server user's Windows permissions. No Job Object or OS sandbox is established. |
| PowerShell execution | Product source gates `powershell_execute` on `MCP_ENABLE_POWERSHELL=true`; the standard smoke test contains a gate assertion. The packaged Bridge example defaults `powershellEnabled` to false and only maps an explicit true setting to the child environment. | Conditional / runtime-dependent | When enabled, PowerShell has the server user's permissions and is not sandboxed. The currently connected local MCP runtime's `get_config` reports `arbitraryPowerShell: true` and `shellIsSandboxed: false`; this is an observed property of that running connector, not proof that a fresh package install enables it. |
| Streamable HTTP authentication | Server requires a bearer token of at least 32 characters, compares it with `timingSafeEqual`, and checks Origin allowlist. Existing HTTP smoke evidence covers unauthenticated rejection and authenticated initialization. | Implemented, with deployment guard | `MCP_HOST` is configurable and the source does not enforce loopback-only binding. Default is `127.0.0.1`; an operator can override it to a non-loopback address. A single bearer token is not per-client identity or multi-principal isolation. |
| Admin Panel | Panel source binds to `127.0.0.1`, authenticates requests, validates local workspace roots, and has endpoint-profile CRUD and connector lifecycle tests. | Implemented; operational acceptance partial | External Tunnel Client behavior and local credential/configuration prerequisites are environment-dependent. Do not infer live tunnel safety or restart behavior from unit tests. |
| URL fetch | HTTPS-only fetch, public-address checks, DNS pinning, redirect revalidation, time and byte bounds; 36 mocked/unit assertions are documented. | Implemented, bounded | Mocked tests do not prove every real DNS/network/proxy/tunnel condition. |
| Office/PDF adapters | XLSX, DOCX and PDF tool families are present with explicit documented format limitations and smoke coverage. | Implemented, bounded | Complex formatting fidelity and malformed/very-large files are not exhaustively accepted; PDF Helvetica output may not render Persian/Arabic correctly. |
| Diagnostics / usage | Tool start/end metadata, bounded usage statistics, recent-call metadata and progressive-search lifecycle are implemented. | Implemented | Process-wide stores and quotas are not independent per client/principal. |
| Remote / shared hosting | No accepted per-principal identity/session boundary; Native Broker Phase 1 is not accepted. | Not implemented / NO-GO | Do not expose as a shared multi-user service or use a public tunnel as a substitute for identity isolation. |
| Clean-machine onboarding and rollback | Published-package install/consumer checks passed in hosted verify-only run #47537526562. | Partially verified | New-user first-run, external MCP-client configuration, package access policy and upgrade/rollback evidence remain open. |

## Live connector observation (2026-12-06)

The connected Raya MCP Local runtime reported:
- Windows / Node.js v22.23.2.
- 14 configured workspace roots spanning multiple projects, archives, downloads and a user configuration directory.
- Process sessions and progressive search enabled.
- `arbitraryPowerShell: true`; `shellIsSandboxed: false`.

This is runtime evidence for the currently connected tool host only. It is not a substitute for inspecting the environment of a newly installed Local MCP process. Keep this assessment scoped to the Raya MCP repository; do not use or reorganize the separate AI-Employee workspace.

## Release gates still open

1. **Least-privilege root setup:** document a clean first-run that configures only the intended project/workspace roots; avoid broad profile, drive-root, archive or unrelated project grants.
2. **PowerShell decision:** keep it disabled for the default Local Trusted Mode profile. Any deliberate enablement must be an explicit operator decision with a clear warning that it runs as the Windows user. The connected runtime currently reports it enabled; this assessment made no runtime changes.
3. **HTTP bind guard:** operational instructions must require loopback only. The current source defaults to loopback but permits an operator-supplied non-loopback `MCP_HOST`; do not use that override for Local Trusted Mode.
4. **Filesystem security boundary:** retain the explicit limitation that path-based checks are not race-free. Do not promote Native Broker prototypes or PR research to Production without the full Phase 1 acceptance decision.
5. **Distribution acceptance:** finish package visibility/access review, clean-machine first-run, external MCP-client setup, release notes, and upgrade/rollback.
6. **Documentation synchronization:** `docs/CURRENT-STATUS.md` remains a historical 2026-11-27 engineering log and is explicitly not the live status source. Root `PROJECT-STATUS.md` and `HANDOFF.md` have a 2026-12-06 current checkpoint at main commit `9340724`; older dated entries below it are historical snapshots.

## Validation performed for this assessment

- Retrieved the available Raya MCP Local tool declarations and ran `workspace_roots`.
- Read the live non-secret `get_config` response.
- The isolated documentation worktree is based on commit `9340724`, which GitHub explicitly confirms as the current `main` head; the documentation-only working branch was created from that commit. A later local `git fetch origin main` attempt timed out, so the live GitHub API read and commit comparison are the authoritative remote evidence for this checkpoint.
- Inspected current Local MCP server source, Core factory, Bridge Admin Panel source/environment builder, package READMEs/manifests, security-boundary documentation and test-coverage map.
- **No unit/integration test suite was run during this assessment.** The aggregate `npm test` has documented side effects, including persisting `search.maxDepth=8` to `raya-config.json` and starting a local listener. The documentation-only continuation subsequently ran `npm run lint` successfully (syntax checks only) and `git diff --check` successfully. Prior integrated validation is recorded in the project handoff; no claim is made that this assessment freshly reran the test suites.
- The clean-machine first-run acceptance protocol is documented in `docs/operations/LOCAL-TRUSTED-MODE-FIRST-RUN-ACCEPTANCE.md`; it remains NOT RUN because no disposable clean Windows profile/VM was available in this execution.
- No production code, runtime configuration, credentials, ACLs, services, panel or tunnel were changed. No files were deleted. No commit, push, PR, merge, tag or release was created.

## Recommended next step

Complete the release gates for the single-user Local Trusted Mode distribution, beginning with a clean-machine first-run checklist and explicit least-privilege root configuration. Keep Native Broker as a separate research track; do not add product capabilities as part of this readiness pass.
