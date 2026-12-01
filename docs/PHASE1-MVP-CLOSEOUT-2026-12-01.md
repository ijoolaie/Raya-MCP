# Phase 1 MVP Closeout — 2026-12-01

## Decision

**Phase 1 is ACCEPTED for the explicitly scoped, opt-in Windows NTFS filesystem MVP in disposable/local staging.** This is not Production acceptance, does not claim race-freedom for every possible schedule, and does not authorize installation, rollout, mandatory Broker enforcement, merge, or release.

The accepted scope is the 14 enabled filesystem modes other than `edit_block`, subject to the bounded contracts in `PHASE1-FILESYSTEM-OPERATION-ACCEPTANCE-MATRIX.md`. Broker-backed `edit_block` remains disabled and fail-closed.

## Final identity and trusted-policy gate

User-run Elevated command:

```powershell
Set-Location '%USERPROFILE%\Raya-Local-MCP-staging-20261126\phase1-implementation-20261128\.native-probe\broker-v2-integrated-read'
.\run-roots-policy-v2-acceptance.ps1 -RunSameSidSessionIsolation
```

Observed final results:

- All inventory planner, gate, ReplaceFileW result-classifier, candidate-generation, strict roots.policy parser, filesystem root identity, duplicate physical HANDLE, updater preflight, candidate fixture, service startup and negative startup checks passed.
- Malformed/trailing-data `client.policy` was rejected at service start (`win32Exit=13`); restoring the original policy allowed valid startup.
- A root File ID mismatch was rejected at service start (`win32Exit=5`); restoring the valid v2 policy allowed startup.
- The S4U helper created a second real Windows logon session under the same SID. The second session authenticated but could not read or close the first session's Broker snapshot token. The first session retained and closed its snapshot successfully.
- Terminal markers: `SAME_SID_TWO_WINDOWS_SESSION_ISOLATION_PASS` and `ROOTS_POLICY_V2_ELEVATED_ACCEPTANCE_PASS`.
- Cleanup: `CLEANUP_VERIFIED service=absent brokerProcesses=0 fixture=absent renamedFixture=absent image=absent buildOutputs=absent`.

This is a real, distinct Windows logon session obtained through Task Scheduler S4U batch logon. It is not a second interactive desktop session and does not use a fabricated Session ID.

## Integrated Broker evidence

The preceding full Elevated framed acceptance run passed its terminal marker `BROKER_V2_BINARY_FRAMED_PROTOCOL_ACCEPTANCE_PASS` and verified cleanup. It covered the enabled Broker filesystem operation cases, framed client/service protocol, authenticated roots, immutable snapshots and chunk reads, bounded directory/search behavior, metadata, mutations, session isolation, forced termination/orphan recovery and graceful shutdown.

Additional explicit results recorded by that run and its focused companions:

- Real Named Pipe peer authentication binds the configured SID and OS-derived session; injected TokenSessionId query failure rejects authentication.
- Snapshot tokens are bound to SID, runtime Windows Session ID and root ID; cross-session read/close is rejected.
- Malformed client policy, invalid root identity and unknown roots fail closed.
- Filename search stops at the 10,000-entry scan cap; content search enforces the eight-second deadline.
- Real-service post-dispatch disconnect tests cover `file_write`, `create_directory` and `move_file`. The filesystem mutation may already have committed, so the disconnected caller correctly receives `commitState=unknown`; no automatic retry or rollback is claimed.
- The Broker remains available after the tested mutation disconnects; forced termination, startup orphan recovery and graceful shutdown cleanup passed.

## Final local verification on the staging worktree

Executed after the final Elevated acceptance:

- `npm test`: PASS (42 core smoke checks, 34 format/config checks, HTTP authentication/initialize, 36 URL-security checks, Broker client configuration and cancellation checks).
- `npm run lint`: PASS.
- `npm run verify:modular`: PASS; `core-only`, `local-mcp-only`, `bridge-only`, `full-stack`; terminal marker `RAYA_MODULAR_PACKAGE_ACCEPTANCE_OK`.
- `npm audit --omit=dev`: 0 vulnerabilities.
- `git diff --check`: exit 0; Git emitted only LF/CRLF normalization warnings.
- MSVC native Broker build under `/W4 /WX`: PASS, including the final focused runner build.
- Focused PowerShell and Node syntax checks: PASS.

Hosted CI has not been run against the current dirty working tree. Previously green hosted runs apply only to their recorded committed SHAs, not to these uncommitted changes.

## Accepted MVP constraints

- Windows NTFS only; tested disposable staging environment.
- One configured client identity/session per service instance; different Windows logon sessions are isolated even when they share the same SID.
- Strict v2 roots policy with pinned NTFS root identity, volume serial/File ID checks, non-reparse admission and protected DACL validation.
- `roots.policy` is provisioned once through the tested no-replace path and treated as immutable while installed. Read-only inventory and startup/update exclusion gate are included.
- Bounded first-page, non-snapshot listing/search; no stable continuation token.
- UTF-8-only content contract and documented byte/resource caps.
- Create-only/no-overwrite writes; same-root no-replace move; single-root sequential batch reads.
- Mutation disconnect after native dispatch may yield `commitState=unknown`; callers must not blindly retry.
- `edit_block` is disabled and fail-closed; no unsafe path-based fallback.

## Explicitly outside Phase 1

Deferred to Phase 2 hardening or later setup/release phases:

- Exhaustive Broker-internal cancellation/reaper fault schedules and every combinatorial operation race.
- Stable pagination/snapshot directory listings; binary content semantics; cross-root batch; overwrite and identity-conditional edit.
- Non-NTFS providers.
- Live `ReplaceFileW` roots.policy update transaction, mandatory backup/rollback, 1177 recovery/promotion, crash/reboot and power-loss durability.
- Product-grade trusted provisioner, installer, signing, clean-machine setup, production ACL/trust policy, production dispatcher migration, mandatory Broker enforcement and release/deployment.

The production-oriented 15-operation matrix therefore remains Partial/Blocked where its stronger production semantics are not yet proven. This does not contradict acceptance of the narrower 14-mode Phase 1 MVP.

## Repository boundary

All work remained in:

`%USERPROFILE%\Raya-Local-MCP-staging-20261126\phase1-implementation-20261128`

The original checkout `%USERPROFILE%\local-mcp-bridge` was not modified. No commit, push, merge, PR update, production service change, real workspace ACL/owner migration or deployment was performed. The staging worktree remains uncommitted.

## Next phase

Phase 1 is closed at the accepted MVP boundary. The next planned development phase is Phase 2 safe filesystem hardening, using this closeout and the acceptance matrix as the handoff. Production remains **NO-GO** until its separate provisioning, dispatcher, security, compatibility and release gates are accepted.

## Superseding project status — 2026-12-01

This is a dated phase handoff/snapshot. Later owner-authorized work has progressed the project through Phase 6. The consolidated current status and full evidence index are in docs/PROJECT-HANDOFF-2026-12-01.md. Phases 1–6 are accepted/closed within their documented isolated staging scopes; Phase 1 acceptance is specifically the bounded NTFS MVP, while the separate 15-row Production-oriented operation matrix remains Partial/Blocked where stronger semantics are unproven. P9-C's complete trusted provisioner/live update transaction remains IN PROGRESS / NOT ACCEPTED and is not a blocker for the immutable-policy Phase 1 MVP. Phase 7 remains NOT STARTED and prohibited. Production remains NO-GO.