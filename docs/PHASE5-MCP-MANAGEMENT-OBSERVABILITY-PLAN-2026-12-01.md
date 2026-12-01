# Phase 5 — MCP Management and Observability

Last updated: 2026-12-01
Status: **ACCEPTED / CLOSED** — 2026-12-01
Execution boundary: isolated staging worktree only

## Scope and exit criteria

Phase 5 covers the existing roadmap items:
- MCP tool catalog/schema contracts.
- Workspace roots and runtime configuration visibility.
- Bounded operational diagnostics.
- Process-session and progressive-search lifecycle ownership.
- Stable, safe structured tool errors.
- Connected-client acceptance over STDIO and authenticated Streamable HTTP.

Phase 6 — Integrated Security and Reliability — is not part of this phase and has not started.

## Baseline findings

The phase began with most user-facing tools already present: workspace_roots, get_config, set_config_value, get_usage_stats, get_recent_tool_calls, process-session tools, and progressive-search tools. Source inspection found two important gaps:
1. Tool handler failures were largely returned as SDK-generated text-only errors, with no stable machine-readable error code. The advanced-tool call history also retained raw error messages.
2. Process and search records were global to the server process. A client could enumerate or attempt to use another HTTP MCP session's opaque IDs, and closing an HTTP MCP session did not clean up its process/search state.

The phase did not count the pre-existing presence of tool names as acceptance evidence; the gaps were implemented and tested.

## Delivered implementation

### 1. Tool schemas and catalog contract

- The connected Local MCP server exposes 49 tools.
- Connected-client acceptance checks that every advertised tool has an object input schema.
- Focused schema checks verify required identifiers and typed properties for process/search lifecycle tools and the bounded allowlist for configuration keys.
- Both STDIO and authenticated Streamable HTTP clients exercise the published catalog.

### 2. Roots and configuration visibility

- workspace_roots returns the configured workspace root paths.
- get_config reports the platform/runtime, allowed roots, bounded numeric settings, operation limits, capabilities and explicit security flags.
- Configuration output explicitly states that secrets are not included and that process execution is not a security sandbox.
- set_config_value remains restricted to four numeric keys: sessions.maxSessions, search.maxSessions, search.maxResults, and search.maxDepth. It cannot change roots, authentication, secrets, shell policy or arbitrary configuration.
- Configuration writes use unique same-directory temporary files and a serialized write chain. Concurrent independent updates are preserved; the HTTP acceptance test updates two settings concurrently and verifies both persisted.

### 3. Diagnostics and privacy

- get_usage_stats reports in-memory call/error counts, per-tool counts, errors by stable code, bounded duration sample count/average, and active process/search counts for the calling MCP session.
- get_recent_tool_calls returns only metadata for the calling MCP session: tool name, timestamp, duration, success flag and optional stable error code.
- Recent-call records do not retain tool arguments, paths, raw exception messages, command text, or environment values.
- Server audit output uses tool names, timestamps, durations, success state and stable error codes; it does not print raw handler exception messages.
- Metrics are in-memory and reset when the server restarts. Aggregate call/error counters are server-wide; active session counts and recent call details are scoped to the calling MCP session.

### 4. Process and search session lifecycle

- Each managed process session and progressive search record is associated with its owning MCP session.
- list_sessions, read_process_output, interact_with_process, and force_terminate require the owning MCP session.
- list_searches, get_more_search_results, and stop_search require the owning MCP session.
- Unknown, expired, or foreign-owned opaque IDs are reported uniformly as NOT_FOUND, avoiding resource-existence disclosure.
- HTTP session close aborts active HTTP requests, drains in-flight process starts and search scans, terminates the session's managed processes, and removes its process/search records.
- A per-session closing gate prevents a late process start or search scan from publishing a resource after the session is closed. The gate is released only after the close cleanup has completed and in-flight operations have drained.
- STDIO continues to use one process-scoped owner; server shutdown drains all managed process sessions.
- Existing search TTL and bounded capacity behavior remain in place.

### 5. Structured errors

Tool handler failures now return MCP CallToolResult values with isError: true, a backwards-compatible text representation, and structuredContent.error:
- code: stable machine-readable category.
- message: safe generic text that does not expose private paths, raw OS messages, arguments or secrets.

Implemented codes:
- REQUEST_CANCELLED
- PATH_NOT_ALLOWED
- PERMISSION_DENIED
- NOT_FOUND
- CONFLICT
- SIZE_LIMIT
- RESOURCE_LIMIT
- TIMEOUT
- INVALID_STATE
- FEATURE_DISABLED
- RUNTIME_UNAVAILABLE
- BROKER_UNAVAILABLE
- INVALID_ARGUMENT
- INTERNAL_ERROR

Unknown failures map to INTERNAL_ERROR. MCP SDK input-schema validation occurs before tool handlers and remains an SDK/protocol validation response; it is not rewritten into the handler structured-error envelope.

## Acceptance evidence — 2026-12-01

Environment: Windows staging host, Node.js v22.23.2. Tests used disposable roots, temporary HTTP ports, short-lived test clients and managed helper processes. No production service or original checkout was used.

- npm run test:phase5: TOOL_ERRORS_ACCEPTANCE_PASS checks=19 and PHASE5_HTTP_ACCEPTANCE_PASS checks=18.
  - Error-code classification and safe-message redaction.
  - 49-tool catalog and schema contract.
  - Roots/config visibility and concurrent persisted configuration updates.
  - Two independent authenticated HTTP MCP clients.
  - Foreign-client process/search enumeration, read, pagination and delete rejection.
  - Diagnostics and recent-call redaction.
  - HTTP session close process termination and search/process record cleanup.
- node smoke-test.mjs: 49 tools; 50 STDIO checks passed, including structured error, schema, roots/config, diagnostics, search and process lifecycle checks.
- npm run test:process-lifecycle: PROCESS_LIFECYCLE_ACCEPTANCE_PASS checks=21, PROCESS_SERVER_SHUTDOWN_ACCEPTANCE_PASS checks=2, PROCESS_HTTP_SHUTDOWN_ACCEPTANCE_PASS checks=2.
- npm run test:workspace: WORKSPACE_ACCEPTANCE_PASS checks=32.
- npm run check: PASS, including syntax checks for the new error helper and acceptance suites.
- npm run test:packages: PASS — Core 6/6, Bridge 11/11, Stack 3/3 (20 total).
- npm run verify:modular: PASS — core-only, local-mcp-only, bridge-only and full-stack; terminal marker RAYA_MODULAR_PACKAGE_ACCEPTANCE_OK.
- node http-smoke-test.mjs: PASS — unauthenticated initialize rejected with HTTP 401; authenticated initialize returned HTTP 200.
- node local-mcp-stdio-consumer-smoke.mjs: PASS — 49 tools and workspace-roots call.
- node local-mcp-http-consumer-smoke.mjs: PASS — 401 unauthenticated, 200 authenticated.
- node bridge-consumer-smoke.mjs: PASS — generic STDIO endpoint discovered and invoked.
- node bridge-http-integration-smoke.mjs: PASS — Streamable HTTP bridge integration, 49 tools, workspace-roots call.
- git diff --check: final result recorded in the closeout handoff.

The aggregate npm test command was not run because its existing format/config smoke test mutates raya-config.json; the focused phase, workspace, process, package and modular suites above were run instead.

## Accepted limitations and residual risks

- Tool error classification is a bounded category map, not a complete taxonomy of every OS, Broker or SDK error. Unrecognized failures become INTERNAL_ERROR.
- SDK-level input-schema validation is outside the handler error envelope.
- Metrics are in-memory only, reset on restart, and do not provide durable telemetry, tracing, export, alerting or historical retention.
- Aggregate usage counts are server-wide. Recent call details and active resource counts are owner-scoped.
- HTTP session isolation is keyed by the MCP session identifier; it is not a separate user/role/tenant authorization system. A holder of the shared bearer token can create their own authenticated MCP sessions.
- STDIO is a single process-scoped owner, not a multi-user isolation boundary.
- HTTP session close cleanup is best-effort if an OS process cannot be terminated; failures are logged by stable error code and cleanup remains fail-closed.
- Process execution still runs with the Local MCP server user's permissions and is not a sandbox. Windows process-tree termination still uses taskkill /T; no Job Object hard-containment guarantee is claimed.
- run_check remains a predefined command interface, not a managed process session with Phase 3 cancellation semantics.
- The configured root paths are intentionally visible to authenticated MCP clients through the roots/config tools.
- Production remains NO-GO.

## Git/staging record

Staging branch: phase1/filesystem-confinement-completion-20261128. HEAD: bd27055 Diagnose Windows 2022 Broker pipe acceptance failure. Final git diff --check exited 0; only LF-to-CRLF normalization warnings were emitted. The worktree remains intentionally non-clean and contains pre-existing Phase 1–4 changes/artifacts in addition to Phase 5 changes. No commit/push/merge/PR update/release/deployment or original-checkout modification occurred.

## Closeout

**PHASE 5 ACCEPTED / CLOSED** within the tool-schema, roots/config, diagnostics, process/search session-lifecycle and structured-error scope above.

**Phase 6 — Integrated Security and Reliability — remains NOT STARTED.** It requires separate owner authorization. No Phase 6 work was performed.

No commit, push, merge, PR update, release, deployment, production mutation, or original-checkout modification occurred.

## Superseding project status — 2026-12-01

This is a dated phase handoff/snapshot. Later owner-authorized work has progressed the project through Phase 6. The consolidated current status and full evidence index are in docs/PROJECT-HANDOFF-2026-12-01.md. Phases 1–6 are accepted/closed within their documented isolated staging scopes; Phase 1 acceptance is specifically the bounded NTFS MVP, while the separate 15-row Production-oriented operation matrix remains Partial/Blocked where stronger semantics are unproven. P9-C's complete trusted provisioner/live update transaction remains IN PROGRESS / NOT ACCEPTED and is not a blocker for the immutable-policy Phase 1 MVP. Phase 7 remains NOT STARTED and prohibited. Production remains NO-GO.