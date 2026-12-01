# Phase 3 — Process and Command Lifecycle

Last updated: 2026-12-01
Status: ACCEPTED / CLOSED — 2026-12-01, within the documented privileged process-management scope.
Execution root: isolated staging only.

## Scope

Deliver a controlled Local MCP process/session lifecycle covering:
- executable + argument-array launch without shell interpolation;
- workspace-root validation for working directory;
- bounded child environment construction and secret-safe session metadata;
- session capacity, retention, output capture and incremental output reads;
- stdin interaction;
- timeout and MCP-request cancellation during initial startup wait;
- managed process and descendant termination with exit confirmation;
- explicit OS-PID termination with identity checks and managed-PID protection;
- cleanup of managed processes during both STDIO and authenticated HTTP server shutdown.

This phase does not make arbitrary executable or PowerShell execution a security sandbox. Child processes run with the Local MCP server user's permissions. Workspace cwd validation does not constrain what an executable can access.

## Implementation completed in this slice

1. Output decoding now uses per-stream UTF-8 StringDecoder instances so multibyte characters split across OS pipe chunks are preserved.
2. Output pagination clamps requested offsets to the actual stream end; output reports retained byte and character counts separately.
3. Session metadata no longer returns raw argument arrays or environment values. It reports argument count instead.
4. Process starts reserve capacity before asynchronous path validation/spawn, preventing concurrent starts from exceeding the configured session cap.
5. Cancellation during the initial wait terminates the child and only then returns AbortError.
6. kill_process obtains one .NET Process object, verifies its process name and terminates through that same object; it no longer performs a second Stop-Process PID lookup. Raya-managed PIDs remain protected and must use force_terminate by session ID.
7. shutdownManagedProcesses terminates active managed sessions and confirms child closure. Both STDIO and HTTP SIGINT/SIGTERM shutdown paths invoke this cleanup.
8. Added a shutdown barrier: new launches are rejected once shutdown begins; in-flight asynchronous start operations are drained before active sessions are enumerated and terminated. This closes the race where a child could be spawned after shutdown cleanup had already taken its snapshot. If the in-flight-start drain itself exceeds its deadline, cleanup still proceeds for already registered sessions and the shutdown result reports the undrained-start failure; the shutdown gate remains closed, so those pending starts cannot spawn later.
9. Added a dedicated Windows acceptance suite and package script: npm run test:process-lifecycle.

## Acceptance evidence — 2026-12-01

Environment: Windows staging host; disposable temporary roots; Node.js executable from the active runtime; no production service or original checkout used.

- PROCESS_LIFECYCLE_ACCEPTANCE_PASS checks=21:
  - argument-array launch and shell metacharacter preservation;
  - incremental output pagination and offsets beyond EOF;
  - bounded stdout retention and dropped-prefix accounting;
  - split multibyte UTF-8 decoding and byte/character accounting;
  - interactive stdin;
  - rejection of out-of-root cwd;
  - spawn failure status;
  - rejection of secret-like environment override keys;
  - timeout and timed_out status;
  - configured concurrent session cap;
  - idempotent managed termination;
  - concurrent-start capacity reservation;
  - descendant process cleanup;
  - cancellation during initial wait and child cleanup;
  - protection of Raya-managed PIDs from kill_process;
  - OS PID name mismatch rejection;
  - positive kill_process using same Process object;
  - managed-process shutdown drain, including rejection/drain of an in-flight start_process request;
  - session metadata does not expose args or environment.
- PROCESS_SERVER_SHUTDOWN_ACCEPTANCE_PASS checks=2: real STDIO server SIGTERM shutdown reaped an active managed child.
- PROCESS_HTTP_SHUTDOWN_ACCEPTANCE_PASS checks=2: real authenticated HTTP server SIGTERM shutdown reaped an active managed child.
- npm run check: PASS (Node syntax checks, including all three new acceptance scripts).
- npm run test:packages: PASS (Core 6/6, Bridge 11/11, Stack 3/3).
- node smoke-test.mjs: PASS (42 core checks, including real STDIO process start/output/stdin/termination, list_processes and PID mismatch protection).
- git diff --check: PASS; only pre-existing/expected LF-to-CRLF working-tree warnings were emitted.

Reproducible command:
```powershell
npm run check
npm run test:process-lifecycle
```

The repository's aggregate npm test was intentionally not run in this pass because its documented format smoke test persists search.maxDepth=8 into raya-config.json without restoring the previous value. The focused process acceptance suite uses isolated temporary roots and cleans them up.

## Final review disposition

The owner-authorized Phase 3 scope is accepted as a **privileged local process-management facility for trusted executables**, not as a security boundary for untrusted commands.

- The Windows process-tree mechanism remains taskkill /T. PID-tree enumeration is inherently weaker than a Windows Job Object; the implementation does not claim hard ownership of descendants, protection against deliberately detached/escaped children, or a sandbox. This limitation is accepted for the current trusted-local-use scope. If untrusted command execution or hard descendant containment becomes a requirement, a Job Object-backed implementation is a separate mandatory security gate before that expanded use.
- OS-level access-denied and forced taskkill-helper-timeout injection were not directly exercised. Existing acceptance does verify nonexistent PID rejection, process-name mismatch, command-injection-safe quoting, positive identity-bound termination, timeout cleanup, concurrent/idempotent termination, descendant cleanup, and STDIO/HTTP shutdown. The untested OS failure injection is recorded as a limitation, not a passed test.
- Process/session API contracts and limits are recorded in the Local MCP README and this plan.
- Safe package-level regression checks passed: npm run test:packages (20 tests total across Core, Bridge and Stack). node smoke-test.mjs passed 42/42 core checks. The aggregate npm test remains intentionally unrun because it mutates raya-config.json.
- Final worktree status and diff checks are reported separately in the current handoff; pre-existing Phase 1/2 staging modifications remain and were not reverted.

No production, installer, release or deployment readiness is implied.

## Explicit non-goals and limitations

- No Windows Job Object assignment; no security sandbox or filesystem confinement for launched executables.
- No claim that process execution is safe for untrusted commands. The user must trust the executable, arguments, working directory and inherited server account permissions.
- Process-tree termination currently uses taskkill /T on Windows; it is best-effort process management, not a hard containment boundary.
- No production/installer/release authorization.
- Phase 4 is explicitly out of scope and must not start without separate owner approval.

## Phase 3 closeout — 2026-12-01

**PHASE 3 ACCEPTED / CLOSED** within the documented Windows privileged process-management scope, including the shutdown barrier that drains in-flight process starts before terminating active sessions.

Accepted evidence:
- PROCESS_LIFECYCLE_ACCEPTANCE_PASS checks=21.
- PROCESS_SERVER_SHUTDOWN_ACCEPTANCE_PASS checks=2.
- PROCESS_HTTP_SHUTDOWN_ACCEPTANCE_PASS checks=2.
- node smoke-test.mjs: 42/42 core checks.
- npm run check: PASS.
- npm run test:packages: PASS (Core 6/6, Bridge 11/11, Stack 3/3).
- git diff --check: PASS.

Accepted limitations: no Job Object, no security sandbox, and no hard guarantee for deliberately detached/escaped descendants. Child processes run with the Local MCP server user's permissions. OS-level access-denied and forced taskkill-helper-timeout injection were not directly exercised. These limits are explicit and must not be overstated.

Phase 4 remains NOT STARTED and is blocked until separate explicit owner authorization. Production remains NO-GO. No commit, push, merge, PR update, release or deployment occurred.
## Superseding project status — 2026-12-01

This is a dated phase handoff/snapshot. Later owner-authorized work has progressed the project through Phase 6. The consolidated current status and full evidence index are in docs/PROJECT-HANDOFF-2026-12-01.md. Phases 1–6 are accepted/closed within their documented isolated staging scopes; Phase 1 acceptance is specifically the bounded NTFS MVP, while the separate 15-row Production-oriented operation matrix remains Partial/Blocked where stronger semantics are unproven. P9-C's complete trusted provisioner/live update transaction remains IN PROGRESS / NOT ACCEPTED and is not a blocker for the immutable-policy Phase 1 MVP. Phase 7 remains NOT STARTED and prohibited. Production remains NO-GO.