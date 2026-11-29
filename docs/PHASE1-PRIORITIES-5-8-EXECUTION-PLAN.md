# Phase 1 remaining priorities 5-8 — staging-only execution plan

Date: 2026-11-29
Branch: `phase1/filesystem-confinement-completion-20261128`

## Authorization and non-goals

This plan implements only priorities 5-8 of the Phase 1 remaining-gate work. All executable work stays in the isolated staging branch and disposable acceptance fixtures. It does not authorize a Production installer/service, persistent Production service, real workspace ACL/owner migration, mandatory Broker rollout, PR state changes, merge, or release. No changes are made to the original `local-mcp-bridge` workspace.

A successful staging test is evidence for its exact test slice only. It does not promote any of the 15 production filesystem operation rows to Accepted. `edit_block` remains fail-closed.

## Priority 5 — disposable service lifecycle, trusted roots, fail-closed Broker configuration

Scope:
- Exercise service create/configure/start/stop/restart/forced-termination/recovery/delete only through the existing disposable service fixture.
- Run malformed and over-broad `roots.policy` cases against the real test Broker service and prove startup fails closed, then restore a valid policy and prove recovery.
- Run restricted-token denial checks against disposable service-owned roots and the disposable protected Broker image.
- Expand Broker configuration tests for partial/malformed environment configuration, exact root allowlist mapping, and rejection before native IPC.
- Preserve opt-in Broker behavior. Do not make Broker mandatory globally or change Production dispatcher routing.

Exit evidence: the full Elevated disposable service runner, roots-policy negative runner, restricted-token suite, Broker config test, and verified cleanup all pass. Otherwise record the exact blocked cases.

## Priority 6 — identity, authorization, path confinement, and object identity

Scope:
- Re-run the actual service identity, named-pipe peer authentication, configured-root allowlist, protected owner/DACL, pinned-root, reparse, hard-link, and session/path-binding acceptance already present in the isolated harness.
- Add or repair only isolated acceptance tests where a concrete uncovered negative case is found.
- Audit each operation row against caller identity, root authorization, HANDLE-relative resolution, and same-object identity requirements.

Exit evidence: test results are mapped to the nine cross-cutting gates and 15 operation rows. Any operation lacking same-HANDLE or production-equivalent proof stays Partial/Blocked; no blanket promotion.

## Priority 7 — concurrency, cancellation, resource bounds, and failure cleanup

Scope:
- Re-run bounded search, upload/session quotas, snapshot expiry/quota stress, concurrent HTTP-session isolation, cancellation/disconnect, forced Broker termination, orphan recovery, and graceful cleanup tests.
- Add a deterministic regression only where a specific untested failure mode is identified.
- Distinguish Local MCP/native-client cancellation evidence from Broker-internal cancellation/reaping evidence. Do not claim the former proves the latter.

Exit evidence: all runnable bounded stress and cleanup tests pass with exact counts/timing and no residual fixture/service/process. Broker-internal cancellation gaps remain explicitly open unless tested against the actual service.

## Priority 8 — CI, compatibility, verification record, and handoff

Scope:
- Validate the exact staging source with local lint/tests, modular clean-install verification, dependency audit, native build, and the Elevated acceptance suite.
- Expand hosted Windows CI only to supported Windows runner images that can execute the same disposable service acceptance.
- Reconcile the 15-operation matrix, current status, roadmap, and handoff with exact commit/run IDs and unclosed risks.
- Do not claim non-NTFS or unsupported Windows/provider compatibility from NTFS-only evidence.

Exit evidence: local checks and hosted CI pass on the exact staging commit, cleanup is verified, documentation agrees, and unresolved gates are listed. No push is implied by this plan; publication requires separate explicit authorization.

## Stop condition

Stop immediately after priority 8. Do not begin priority 9, Production rollout, mandatory dispatcher migration, PR updates, or merge without a new explicit instruction.
