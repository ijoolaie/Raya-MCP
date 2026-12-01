# Phase 6 — Integrated Security and Reliability

Date: 2026-12-01
Status: ACCEPTED / CLOSED — 2026-12-01. All bounded Phase 6 exit criteria have evidence or explicitly documented residual limits. GitHub Security UI showed no open Dependabot alerts; Phase 7 remains NOT STARTED and explicitly excluded.
Execution boundary: isolated staging worktree only.

## Authority and non-goals

The owner explicitly authorized Phase 6 and completion, while prohibiting entry into Phase 7. This plan does not authorize Phase 7, release engineering, signing, packaging, installer/provisioner work, deployment, production dispatcher migration, production ACL changes, commits, pushes, merges, PR updates, or mutation of the original checkout.

The implementation target remains the composable Raya MCP Stack: Core, Local MCP, Bridge, and Stack. Security checks must preserve the dependency direction documented by the package manifests.

## Baseline facts to preserve

- Phase 1–5 are recorded as accepted/closed only within their dated, bounded staging contracts.
- The Local MCP server is a privileged local process; process execution is not a sandbox.
- Windows process-tree termination uses taskkill /T, not a Job Object hard-containment guarantee.
- HTTP MCP session ownership is not user/role/tenant authorization; a shared bearer token remains a shared trust boundary.
- Metrics are in-memory; run_check remains a predefined command interface.
- The Broker is Windows/NTFS-specific and Production remains NO-GO.
- The staging worktree is already dirty with Phase 1–5 artifacts. Do not reset, revert, clean, or attribute all existing changes to this phase.

## Phase 6 scope and acceptance criteria

### 6.1 Cross-tool security invariants
- Verify allowed-root confinement and reject traversal, alternate path namespaces, malformed paths, reparse/symlink escape attempts, and cross-root boundary confusion across every applicable tool family.
- Verify tool-level limits and authorization remain consistent when calls are made concurrently or through different transports.
- Verify HTTP authentication, session ownership, request cancellation, and close/shutdown behavior across tools.
- Verify Bridge endpoint configuration rejects unsafe transports, malformed IDs, forbidden headers, credentials/fragments, invalid environment mappings, and duplicate endpoint IDs; secrets must not appear in public/session diagnostics.
- Verify no tool logs or diagnostics expose command contents, environment values, bearer tokens, private paths, raw exception details, or request payloads.
- Verify fail-closed behavior where the Broker or required runtime is unavailable; no unsafe fallback is permitted.

### 6.2 Concurrency and resource exhaustion
- Stress concurrent process starts, process output reads, search creation/pagination/stop, uploads/chunks, config writes, HTTP requests, and session closure.
- Verify configured and hard caps, bounded buffers, TTL cleanup, in-flight operation draining, and deterministic rejection under saturation.
- Check for leaked processes, HTTP controllers, uploads, snapshots, search records, temporary files, handles, and owner/session records after normal and abnormal completion.
- Do not claim kernel syscall interruption or hard process containment where the implementation does not provide it.

### 6.3 Recovery and shutdown
- Exercise server shutdown and HTTP session close while operations are in flight.
- Exercise malformed/unavailable Broker responses and transport interruption before and after mutation dispatch; preserve the documented unknown-commit semantics and prohibit blind retry.
- Verify restart recovery and cleanup for temporary/config state without claiming reboot or power-loss durability that has not been tested.
- Verify repeated shutdown/close calls are idempotent and late operations cannot republish resources after closure.

### 6.4 Dependency and supply-chain review
- Inspect package manifests and lockfile consistency.
- Run dependency tree and audit checks where network/registry availability permits; distinguish current results from historical PR evidence.
- Review direct/transitive dependency versions, overrides, install scripts, workspace dependency direction, and package-specific production dependencies.
- Do not modify dependency versions merely to silence an advisory; reproduce and test compatibility before changing the lockfile.
- Record any unavailable registry/GitHub advisory state as unverified, not clean.

### 6.5 Regression and modularity
- Run focused Local MCP, Bridge, Core, Stack, native Broker, protocol, and consumer acceptance suites relevant to changed code.
- Verify core-only, local-mcp-only, bridge-only, and full-stack profiles.
- Run syntax/checks and git diff --check.
- Use disposable staging fixtures and temporary ports only. Never run acceptance against real user workspace contents or production services.

## Exit gate

Phase 6 may be marked ACCEPTED / CLOSED only when:
1. Each criterion above has an explicit test/evidence result or an explicitly accepted residual limitation.
2. No unresolved Critical/High security or data-integrity finding remains in the bounded staging scope.
3. Stress and shutdown tests finish with verified cleanup and no orphaned managed resources.
4. Dependency findings are either remediated and tested or precisely documented as externally unverifiable/unresolved; an unresolved Critical/High advisory blocks closure.
5. Relevant regression and modular-package suites pass.
6. CURRENT-STATUS, PROJECT-ROADMAP, README, and a dated Phase 6 handoff reflect the verified result and remaining limits.

Closeout decision — 2026-12-01: PHASE 6 ACCEPTED / CLOSED for the bounded isolated staging scope. The owner supplied GitHub Security > Dependabot alerts evidence showing “No open alerts” for ijoolaie/Raya-MCP; the closed-alert view showed seven closed alerts. This establishes that no currently open Dependabot alert remains, including no open Critical/High Dependabot alert. It does not establish the individual resolution state of alert #1, which is not inferred or described as fixed/closed here. The independent npm audit --json snapshot also reported zero vulnerabilities. All remaining criteria have recorded passing evidence or explicitly accepted bounded limitations in the Phase 6 handoff. Raw HTTP socket-disconnect cancellation remains an accepted limitation: arbitrary socket loss is not claimed to interrupt a handler or synchronous kernel operation. Process execution remains non-sandboxed; Windows tree termination uses taskkill /T, not Job Objects; HTTP sessions are not role/tenant authorization; reboot/power-loss durability is unproven; aggregate npm test was skipped because its existing format/config test mutates raya-config.json; elevated Broker service acceptance was not rerun in this Phase 6 session. Production remains NO-GO. Phase 7 remains NOT STARTED and explicitly prohibited.

## Subsequent repository publication authorization

The Phase 6 test/acceptance decision above was made before repository publication. The owner later explicitly authorized documenting the complete state, committing the reviewed staging work and updating GitHub. This does not change the Phase 6 acceptance boundary and does not authorize a main merge, release, deployment or Production operation. The publication target is the existing feature branch only.