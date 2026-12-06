# Tunnel Client MCP child environment acceptance

**Date:** 2026-12-05  
**Scope:** Isolated, local-only integration acceptance for the Local Trusted Mode candidate.

## Setup and safety

- Used Tunnel Client v0.0.17 with `dev proxy`, its in-memory local control plane, and an ephemeral loopback listener.
- Used the candidate worktree's `buildTunnelEnvironment` helper and a disposable temporary workspace root.
- Supplied only a dummy control-plane credential. No production credential, active tunnel, Admin Panel instance, or live service was used.
- No full environment dump or secret value was recorded. Child assertions were persisted as Booleans only.
- The temporary MCP process ran under the current Windows user, as the product does; this probe does not establish an OS sandbox.

## Environment propagation assertions

A disposable MCP STDIO stub confirmed all five assertions inside the child process:

| Assertion | Result |
|---|---|
| Child received the exact test `MCP_ALLOWED_ROOTS` | PASS |
| Child received explicit `MCP_ENABLE_POWERSHELL=true` | PASS |
| Child received the dummy control-plane credential | PASS |
| Unrelated inherited sentinel was absent | PASS |
| `OPENAI_API_KEY` was absent | PASS |

## Actual Local MCP child integration

Repeated the isolated Tunnel Client run with the candidate's actual `packages/raya-local-mcp/src/server.mjs` as the configured STDIO child (not the stub).

| Acceptance check | Result |
|---|---|
| Tunnel Client local proxy ready and MCP child started | PASS |
| MCP `initialize` | HTTP 200 |
| MCP `tools/list` | HTTP 200 |
| Tool inventory | 47 tools |
| `workspace_roots` exposed | Yes |
| `powershell_execute` exposed under explicit opt-in | Yes |
| `workspace_roots` tool call | HTTP 200 |
| Returned root exactly matched the disposable configured allowlist | PASS (one root) |

This confirms that the Tunnel Client child process received an effective allowlist: the actual Local MCP server reported exactly the one temporary test root and no other roots. The PowerShell tool appeared only in this run where the test harness explicitly set the opt-in to true; the tool was not invoked.

## Diagnosis

The first attempt failed because the Tunnel Client command-string parser removed backslashes from a quoted Windows executable path. Using forward-slash Windows paths resolved process launch. No Raya MCP product source change was needed to fix the test-harness quoting issue.

## Acceptance status and limits

- Bridge environment construction and filtering: PASS (candidate unit tests and child assertions).
- Tunnel Client v0.0.17 propagation to a real MCP child: PASS.
- Actual candidate Local MCP startup, tool discovery and effective root allowlist: PASS (47 tools; exact one-root result).
- Explicit PowerShell opt-in propagation: PASS; execution itself was intentionally not tested.
- Published-package installation/authentication, clean-machine/new-user first-run, external client setup and upgrade/rollback: PENDING.
- Native Broker Phase 1: NOT ACCEPTED / Production NO-GO.

This is positive evidence for the tested local `dev proxy` launch path and Tunnel Client version. It is not a live production-tunnel check and does not replace published-package or clean-machine acceptance.
