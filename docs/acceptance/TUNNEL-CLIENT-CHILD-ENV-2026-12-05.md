# Tunnel Client MCP child environment acceptance probe

**Date:** 2026-12-05  
**Scope:** Isolated, local-only integration probe for the Local Trusted Mode candidate.

## Setup

- Used the installed Tunnel Client v0.0.17 executable with `dev proxy`, its in-memory local control plane, and an ephemeral loopback listener.
- Launched a disposable Node.js MCP STDIO stub as the configured `main` child.
- Used the candidate worktree's `buildTunnelEnvironment` helper and a temporary allowlisted directory.
- Supplied only a dummy control-plane credential. No production credential, active tunnel, Admin Panel instance, or live service was used.
- The MCP child wrote Boolean-only assertions to a report; no environment dump or secret value was recorded.

## Results

| Assertion | Result |
|---|---|
| Child received the exact test `MCP_ALLOWED_ROOTS` | PASS |
| Child received explicit `MCP_ENABLE_POWERSHELL=true` | PASS |
| Child received the dummy control-plane credential | PASS |
| Unrelated inherited sentinel was absent | PASS |
| `OPENAI_API_KEY` was absent | PASS |
| Tunnel Client started its local proxy and spawned the MCP child | PASS |
| MCP `initialize` request/response | HTTP 200 |
| `notifications/initialized` | HTTP 200 |
| MCP `tools/list` request/response | HTTP 200; empty tool list from the test stub |

The probe report confirmed all five child-environment assertions as true. The MCP stub intentionally advertised zero tools; this test validates process launch, environment inheritance and protocol round-trip, not Local MCP's production tool inventory.

## Diagnosis and limits

The first attempt failed because the Tunnel Client's command-string parser removed Windows backslashes from a quoted executable path. Replacing command paths with forward-slash Windows paths resolved process launch. This was a test-harness command-quoting issue, not a code change to Raya MCP or the Tunnel Client.

This is positive integration evidence for Tunnel Client v0.0.17's local `dev proxy` launch path. It does not prove the hosted control-plane profile, a production tunnel session, a clean-machine install, or a published package's first-run behavior. It does not change the Local Trusted Mode trust boundary: the MCP child still runs with the Windows account's permissions. No active service or tunnel was changed.

## Acceptance status

- Candidate Bridge-to-Tunnel-Client environment construction: PASS (unit tests).
- Tunnel Client-to-MCP-child environment propagation: PASS (this isolated integration probe).
- MCP child initialize and tools/list round-trip: PASS (this isolated integration probe).
- Published-package installation/authentication and clean-machine first-run: PENDING.
- Native Broker Phase 1: NOT ACCEPTED / Production NO-GO.
