# Raya Local MCP Bridge â€” Handoff
Updated: 2026-11-01

## Goal
Build a reliable local-computer/software-development MCP with capability coverage comparable to Desktop Commander MCP, without overstating implementation or weakening safety.

## Environment
- Windows host: Windows staging host
- Directory: %USERPROFILE%\local-mcp-bridge
- Node: C:\Program Files\nodejs\node.exe (Node 22)
- Entry: server.mjs; stdio launcher: start-mcp-stdio.cmd
- Tunnel client: downloads\tunnel-client-v0.0.17\tunnel-client.exe
- Profile: raya-local
- Tunnel ID: tunnel_6adaf37ba87c819190a638ae8f1729f7
- Backup: backup-before-powershell-20261023-120142
- GitHub repository: https://github.com/ijoolaie/Raya-MCP (Private), default branch `main`; created and initially pushed on 2026-11-01. The bootstrap commit is `bf78a715ba16ed1d0e4a600af171f50aed628cbe`.
- Do not touch the separate IranPriceScout tunnel on port 8765. HTTP mode also defaults to 8765; check conflicts before starting it.

## Configured roots
%USERPROFILE%\AI-Employee
%USERPROFILE%\IranPriceScout
%USERPROFILE%\Nova-Audit-pr2-clean-check
%USERPROFILE%\imoxy-net-review-worktree
%USERPROFILE%\local-mcp-bridge

## Implemented tools
workspace_roots; workspace_list; file_read (UTF-8, 256 KiB); file_write (UTF-8, 256 KiB, overwrite opt-in); run_check (git_status, git_diff_check, git_recent_log, npm_test, npm_lint, pytest, docker_ps, docker_compose_ps); powershell_execute (Windows-only, command max 16 KiB, timeout 1â€“120 s, cwd in configured root, MCP_ENABLE_POWERSHELL=true required).

## Verified evidence (2026-10-23)
- node --check server.mjs: exit 0.
- Live powershell_execute returned hostname Windows staging host, PowerShell 5.1.26100.9711, cwd %USERPROFILE%\local-mcp-bridge, exit 0, no timeout, empty stderr.
- Roots tool returned the five paths above.
- Existing smoke test does not cover all tools, security cases, sessions, or parity.
- Historical baseline note (2026-10-23): the initial `git status` attempt failed because Git had not yet been initialized. This was superseded by the private GitHub repository bootstrap on 2026-11-01.

## Risks and rules
PowerShell runs with the server user's Windows permissions; cwd validation is not a sandbox. Never print/store runtime API keys. Keep CONTROL_PLANE_API_KEY in the process environment, not YAML/docs/source. Preserve the backup. Do not touch the IranPriceScout tunnel or run destructive tests against user data.

## Official reference
https://github.com/wonderwhy-er/DesktopCommanderMCP
https://github.com/wonderwhy-er/DesktopCommanderMCP/blob/main/FAQ.md
https://desktopcommander.app/mcp/
Upstream inventory varies by distribution/version; inspect current schemas before implementing.

## Roadmap
1. Safety foundation: extend tests for all current tools, outside-root denial, overwrite, size limits, malformed paths, timeouts, output limits, and symlink/reparse-point risks. Ensure no secret logging.
2. Process/session manager: start/read/interact/list/terminate; stable MCP session IDs distinct from OS PIDs; incremental paginated output, stdin, timeout, cancellation and cleanup.
3. Filesystem parity: multi-file read, metadata, create/list/move, recursive depth limits, safe exact-match edit blocks.
4. Progressive search: session IDs, pagination, list/stop, expiry, concurrency caps.
5. Formats/diagnostics: PDF, DOCX, Excel adapters with round-trip tests; validated config; redacted recent calls and usage stats.
6. Parity audit: every reference feature has a status, test, manual acceptance, or documented exclusion.

## Resume prompt
Read AGENTS.md and docs/DESKTOP_COMMANDER_PARITY.md. Inspect current state and run baseline checks before editing. Implement one vertical slice at a time; record real test output; update docs. Work only in this bridge directory unless authorized otherwise. Preserve backup and unrelated tunnel.

## Latest documentation update (2026-10-23)
- Updated README.md to match the six current tools and actual verification status.
- Created AGENTS.md with repository-wide implementation, security, testing, and reporting rules.
- Created three agent instructions under .github/agents/: architecture, Desktop Commander parity, and security review.
- Created docs/DESKTOP_COMMANDER_PARITY.md with the upstream capability inventory, acceptance criteria, security requirements, implementation order, and checklist.
- Confirmed all seven files exist, are non-empty, and contain no Unicode replacement characters.
- Validation: node --check server.mjs passed (exit 0); smoke-test.mjs passed with toolCount 6 and outsideRootBlocked true (exit 0); npm run check passed (exit 0).
- Implementation status is unchanged: documentation and agent rules are created, but Desktop Commander parity features are not implemented by these docs alone.

## Runtime diagnosis update (2026-10-23 16:25 +03:30)
- Re-ran tunnel health with `--require-control-plane-poll`: healthz HTTP 200, readyz HTTP 200, control-plane poll `ok`, overall result `ok`.
- Re-ran bridge checks: `npm run check` exit 0; `smoke-test.mjs` exit 0 (`toolCount: 6`, outside-root denial passed); `http-smoke-test.mjs` exit 0 (unauthenticated request blocked, authenticated initialize HTTP 200).
- Historical 2026-10-23 note: live sequential MCP calls succeeded, while `run_check(git_status)` returned exit 128 because Git had not yet been initialized. Superseded by the private GitHub repository bootstrap on 2026-11-01.
- One `MCP server is not initialized` error occurred during a Promise.all call that invoked `file_read` and `workspace_roots` concurrently; immediate sequential retries succeeded. This is consistent with a transient client/connector initialization or concurrency race, but does not prove root cause. Until reproduced independently, invoke connected MCP tools sequentially rather than concurrently; do not restart the healthy tunnel to chase this error.
- Tunnel `/api/logs?limit=100` showed recent dispatcher-forwarded commands and responses delivered to control plane. One generic `dispatcher delivered preserved MCP error response` event was seen; tunnel logs do not expose enough information to attribute it to a specific blocked request.
- Interface discrepancy to investigate: local `server.mjs` also calls `registerAdvancedTools`, but the currently connected MCP interface advertises only six methods (`workspace_roots`, `workspace_list`, `file_read`, `file_write`, `run_check`, `powershell_execute`). Advanced tool availability through this connector is therefore not verified; do not claim those tools are callable from ChatGPT until the connector schema/registration is checked.
- No source code, allowlist, tunnel process, or security settings changed during this diagnosis.


## Implementation expansion â€” 2026-10-23
- Added advanced-tools.mjs and wired it into the server: managed process sessions (start/read/interact/list/terminate), OS process listing and guarded PID termination, multi-file reads, metadata, recursive bounded directory listing, directory creation, move/rename, exact-match edit blocks, progressive search sessions, runtime settings, recent-call statistics, prompts, and tail reads.
- Added format-tools.mjs: XLSX read/write/range/search, DOCX create/read/search, PDF create/info/text extraction/merge. Format limitations are documented in README.md.
- Added url-tools.mjs: HTTPS text fetch with public-IP checks, DNS pinning, redirect revalidation, timeout, and byte limits.
- Added dependencies: exceljs, mammoth, docx, pdf-lib, pdf-parse.
- Hardened checkedPath in server.mjs to resolve existing path components and reject canonical paths outside the configured root, including symlink/reparse escape attempts where Node exposes them.
- Added persistent allowlisted runtime settings in raya-config.json. Allowed settings: sessions.maxSessions (1â€“32), search.maxSessions (1â€“8), search.maxResults (1â€“2000), search.maxDepth (0â€“12). Do not store secrets in this file.
- Smoke evidence: npm run check passed; npm test passed after the first format tool set (38 tools, 22 core checks, 19 format/config checks, authenticated HTTP initialize 200 and unauthorized 401). Subsequent updates added excel_read_range, excel_search_workbook, docx_search, pdf_merge, docx_replace_text, excel_set_formula, pdf_add_text and DNS-pinned URL fetching. The latest full npm test run now verifies the current 45-tool inventory.
- Known remaining parity gaps: no formatting-preserving DOCX surgical edit, no XLS/XLSM support, no arbitrary PDF page-content editing, no general binary/media viewer, no desktop UI preview/open-in-folder actions, and no dedicated SSH API (SSH can be composed via managed terminal sessions). PDF text creation uses Helvetica and may not render Persian/Arabic correctly.
- Dependency note: npm install reported two moderate vulnerabilities and deprecated transitive packages. Do not run npm audit fix --force blindly; inspect current advisories and update dependencies safely.


## Final verification â€” 2026-10-23
- npm run check: exit 0 across server.mjs, advanced-tools.mjs, format-tools.mjs, url-tools.mjs, and all smoke test files.
- npm test: exit 0. Core smoke: 45 tools listed and 25 checks passed. Format/config smoke: 34 checks passed, including XLSX read/write/range/search, DOCX create/read/search, PDF create/info/extract/merge, URL HTTP/private-target guard, and persisted settings. HTTP smoke: unauthorized request returned 401; authenticated initialize returned 200 with text/event-stream.
- Latest changes include recursive directory creation fix, feedback redaction (only character count retained), URL fetch DNS pinning and redirect revalidation, and four additional format tools.
- npm install reported two moderate vulnerabilities and deprecated transitive packages; detailed audit endpoint did not return a usable advisory report. Review before production use; do not run npm audit fix --force blindly.
- Remaining limitations are documented in README.md and docs/DESKTOP_COMMANDER_PARITY.md. This is broad functional parity, not 100% parity: DOCX formatting-preserving surgical edits, XLS/XLSM, arbitrary PDF content editing, complex-script PDF fonts, and client UI-only features remain unimplemented.


## Tunnel reload required
The code and tests are updated, but the already-running tunnel client may still have an older stdio server child loaded. Restart only the raya-local tunnel from the same original PowerShell window that already has CONTROL_PLANE_API_KEY in its process environment: press Ctrl+C in that tunnel window, then run:
& "%USERPROFILE%\local-mcp-bridge\downloads\tunnel-client-v0.0.17\tunnel-client.exe" run --profile raya-local --log.level debug
Do not restart it from a new shell unless the runtime key has been securely provided in that process. Do not touch the separate IranPriceScout tunnel on port 8765. After reconnecting in ChatGPT, refresh the MCP connector and confirm the updated tool list.


## Latest verified state after document-edit additions — 2026-10-23
- Added docx_replace_text (exact text replacement within individual Word text runs, with overwrite confirmation), excel_set_formula (restricted formula subset; external/DDE-capable syntax blocked), and pdf_add_text (explicitly confirmed overlay).
- Final npm run check: exit 0. Final npm test: exit 0; 45 tools listed, 25 core checks, 34 format/config checks; HTTP authentication checks returned 401 unauthenticated and 200 authenticated initialize.
- DOCX cross-run replacement, XLS/XLSM, general PDF object editing, complex-script PDF font embedding, and client-specific UI tools remain out of scope or unsupported.
- Restart the raya-local tunnel from the original PowerShell window to reload its stdio child; see the Tunnel reload required section above. Do not touch the separate IranPriceScout tunnel.


## 2026-10-23 — MCP tool visibility diagnosis

- Verified the local stdio server using a fresh child process and actual JSON-RPC `initialize` followed by `tools/list`: the server returned **45 tools**. This is a protocol-level result, not just a smoke-test counter.
- In the active ChatGPT tool catalog available during the same troubleshooting session, only **6** `mcp__Raya_MCP__*` tools were exposed (`workspace_roots`, `workspace_list`, `file_read`, `file_write`, `run_check`, `powershell_execute`).
- Therefore local tool registration and ChatGPT-side tool exposure are currently out of sync. Editing `server.mjs` alone cannot prove or guarantee that the ChatGPT app/connector's declared tool catalog has changed.
- The running tunnel process was confirmed alive (PID 193252, started 2026-10-23 17:04:20 local time). Existing tunnel log files end at 17:03:58 and are stale relative to that process; they are not evidence that the current tunnel session loaded all 45 tools.
- No tunnel restart was performed, no credentials were read or printed, and the separate IranPriceScout tunnel was not touched.
- **Next required fix at that historical checkpoint:** inspect/update the ChatGPT-side Raya MCP app/connector tool declarations or registration mechanism, then verify the newly exposed tools from a fresh catalog and call at least one newly added tool end-to-end. The note that documentation changes were local-only was true before the private repository was created on 2026-11-01.

## Connector-level tool audit - 2026-10-23
- Live connected catalog still exposes six tools only. The local MCP server exposes 45 through protocol-level `tools/list`.
- Sequential live checks: `workspace_roots`, `workspace_list`, `file_read`, `file_write`, `powershell_execute` and `run_check` responded. Boundary traversal was blocked; overwrite without explicit permission was blocked. A temporary test file was removed.
- A single rapid consecutive tool call returned `MCP server is not initialized`; retries in separate turns worked. Root cause remains unproven.
- `run_check git_status` is functional but correctly returns Git exit 128 when pointed at `local-mcp-bridge`, which has no `.git`; it returned exit 0 against the allowed AI-Employee repository. No repository files were changed.
- `kill_process` has not been positively tested because that would be destructive; it needs a controlled disposable-process test before being marked fully verified.

## Expanded tool tests - 2026-10-23
- Expanded core smoke coverage from 25 to 29 assertions: added Windows process enumeration, safe PID-name mismatch rejection (no process termination), local-only feedback behavior, and PowerShell feature-gate behavior.
- Latest `npm run check`: exit 0. Latest `npm test`: exit 0; core smoke **29** assertions, format/config smoke **34** checks, HTTP smoke verifies unauthorized 401 and authenticated initialize 200.
- Destructive positive-path testing of `kill_process` remains intentionally unperformed. `read_url` currently has deterministic SSRF/HTTP-scheme blocking coverage; a successful fetch against a public live website has not been verified in this test suite.
- The tool inventory is complete at the local protocol level (45 definitions), but functional test coverage is not the same as full acceptance of every tool and every edge case.

## Direct system-level follow-up - 2026-10-23 17:55 local
- Used the running tunnel's loopback health API. `/healthz` and `/readyz` returned live/ready. The active tunnel is version `0.0.17+a248b7f725fc989c1eb26680cf4351ee33421f61`; control-plane polling showed zero consecutive failures and dispatcher activity continued.
- The tunnel health snapshot reports MCP `initialize.ok=true`, child running, but `tools_list.ok=false` and `retained_count=0`. This is direct evidence the tunnel's observed discovery state does not contain the local tools, even though tool calls are being dispatched. Logs show repeated `initialize` and `tools/call`, but no recorded `tools/list` RPC method.
- Repeated the local protocol test with the tunnel's negotiated protocol version `2025-11-25`, sent `notifications/initialized`, then `tools/list`: **45 tools**, 21,229-byte response. A schema-shape audit found no missing descriptions, wrong root schema type, missing required properties, or invalid tool-name formats. A direct `tools/call` to the otherwise ChatGPT-hidden `get_config` returned a successful response.
- The read-only `tunnel-client admin tunnels get` confirmed the active tunnel ID and metadata. The `doctor --profile raya-local` command failed only because it tried to bind the health port `127.0.0.1:8080` already occupied by the currently running healthy daemon; do not stop the daemon based on that result.
- Current best diagnosis: local server definitions and schemas are valid; the connected ChatGPT catalog still statically exposes six tools, and the tunnel's own observed discovery cache also shows no retained tool list. The precise control-plane/connector-side cause remains unproven. No API keys were printed or changed, no tunnel was restarted, and IranPriceScout was untouched.
- Next action requires a connector/control-plane operation that triggers fresh MCP `tools/list` discovery or access to the hosted Raya MCP app tool declaration. Neither is exposed by the currently available six-tool connector interface. Do not falsely mark the visibility issue fixed.

## Cloudflare Quick Tunnel diagnosis - 2026-10-25
- Rechecked the separate Cloudflare Quick Tunnel path for Raya MCP using the protected HTTP endpoint on loopback port 18765. A temporary random bearer token was kept only in the server process environment and was not printed or persisted.
- Local unauthenticated POST returned HTTP 401 as expected. The temporary HTTP server and cloudflared processes were stopped after external connectivity failed. Port 18765 is not left listening.
- `cloudflared` pre-check: DNS and Cloudflare API HTTPS reachability passed, but edge transport pre-checks failed for both UDP/QUIC and TCP/HTTP2 on port 7844 in this run. `cloudflared --protocol http2` then timed out during TLS handshake to Cloudflare edge. Raw TCP connect to edge port 7844 succeeded, but TLS handshake timed out. A direct TLS probe to the same edge IP on 443 also timed out; this indicates an environment/network-path issue, but does not identify whether the cause is local filtering, upstream filtering, or an interception/routing problem.
- The already-running `tunnel-client` control-plane path remains healthy: `/healthz` = `live`, `/readyz` = `ready`. It was not restarted or modified.
- `npm test` in this directory passed: smoke tests reported 45 tools / 29 checks, format tests 45 tools / 34 checks, and HTTP auth test passed (unauthorized blocked; authenticated initialize HTTP 200).
- No code/configuration changes were made; this handoff note records diagnosis only. Do not claim Cloudflare Quick Tunnel is operational until a fresh public authenticated MCP request succeeds. Next step: test from a different network path (e.g. a phone hotspot or VPN that permits Cloudflare edge traffic), then retry Quick Tunnel; do not alter the unrelated IranPriceScout tunnel on port 8765.

## Windows tool-response fixes - 2026-10-25
- Updated `read_file_tail` payload field from `content` to `tail` to avoid ambiguity with the outer MCP result envelope in connector adapters. Updated the core smoke assertion to verify `tail` contains the final expected line.
- Updated `run_check` so `npm_test` and `npm_lint` are launched via `cmd.exe /d /s /c npm.cmd run ...` on Windows. Other predefined checks continue to use direct shell-free `spawn`.
- Documentation updated in README and parity matrix. Backups created for `server.mjs`, `advanced-tools.mjs`, `smoke-test.mjs`, `README.md`, and `HANDOFF.md` using suffix `.before-fix-20261025-182414.bak`.
- Validation after source edits: `npm run check` exit 0; `npm test` exit 0. Core smoke: 45 tools / 29 assertions including the new `tail` field; format/config smoke: 45 tools / 34 checks; HTTP smoke: unauthenticated request blocked, authenticated initialize HTTP 200 with `text/event-stream`. A separate Node `spawnSync` probe using the exact `cmd.exe /d /s /c npm.cmd run check` pattern exited 0 with no spawn error.
- Live ChatGPT tunnel process still needs a controlled restart to load updated source. After restart, call `read_file_tail` against a small log and `run_check(npm_test)` through ChatGPT to verify the connector returns `tail` and the npm preset completes. Do not claim these two fixes are live until those post-restart checks pass. The independent tunnel health report's `tools_list.ok=false` remains a tunnel-client discovery-observation issue and is not fixed by these bridge source changes.
`r`n## Follow-up validation (2026-10-25)`r`n- After tunnel restart, live `read_file_tail` returned JSON containing `tail` and the expected log text; live `run_check(npm_test)` returned exit code 0.`r`n- The first live `npm_lint` check exposed that package.json had no `lint` script. Added `lint: npm run check`; this is explicitly a syntax-check alias and does not claim a dedicated lint engine.`r`n- Local `npm run lint`, `npm test`, and live `run_check(npm_lint)` now pass (exit code 0).`r`n- `/healthz` and `/readyz` return HTTP 200. `/health/mcp` shows `initialize.ok=true`, `tools_list.ok=false`, no retained tool names. The tunnel-client health docs describe `tools_list` as observed evidence from forwarded `tools/list` traffic; reading health does not initiate it. This still needs connector/tunnel discovery-level follow-up and is not marked fixed.
`r`n- Tunnel-client redacted support export inspected for the latest 10 minutes. The runtime log records repeated `initialize` and `tools/call` requests with successful 200 response delivery, but no `tools/list` RPC. This explains why the same-child `tools_list` health observation remains false: the runtime has not observed that RPC from the forwarded connector path. Official tunnel-client troubleshooting recommends testing/creating the ChatGPT connector while the runtime is running and confirming the connector is bound to the same tunnel ID. Since tool calls already succeed, do not modify bridge behavior just to force the health field green; validate connector rediscovery in ChatGPT settings first.

## Follow-up live validation - 2026-10-25 19:45 local
- The active ChatGPT tool catalog exposes all 45 `mcp__Raya_MCP_Local__*` declarations. `workspace_roots`, `workspace_list`, `get_config`, `read_multiple_files`, `read_file_tail`, `get_file_info`, and `get_prompts`; `read_url` also returned HTTP 200 were called successfully; `read_file_tail` returned the expected `tail` field with real file text.
- `run_check(npm_test)` returned exit code 0: core smoke 45 tools / 29 assertions, format/config smoke 34 checks, and HTTP authentication checks passed (unauthorized blocked; authenticated initialize HTTP 200).
- Direct `npm run lint` returned exit code 0. This script is an alias for syntax checks, not a separate linter.
- Two `run_check(npm_lint)` attempts failed at the connector layer with `MCP server is not initialized`, even after a successful recovery call. Do not treat this as a lint failure; the direct lint script passed. Intermittent connector initialization remains observable.
- Current loopback `/health/mcp`: `status=ok`, child state `running`, initialize successful with protocol `2025-11-25`, but `tools_list.ok=false`, `retained_count=0`. `/healthz` and `/readyz` responded successfully. The health field records observed forwarded `tools/list` traffic; it does not contradict the current 45-tool catalog or successful tool calls.
- Additional live calls succeeded for `workspace_list`, `get_file_info`, and `get_prompts`.
- Progressive search lifecycle: an eight-session cap was initially full from stale search sessions belonging to earlier work. Stopped those eight sessions, then `start_search` found the expected diagnosis file, `list_searches` showed the session, and `stop_search` returned `removed=true`. A subsequent content search returned 100 bounded matches across `.mjs` files, advertised another page, `get_more_search_results` returned the remaining 50, and `stop_search` removed the session. No workspace files were changed by this cleanup.
- Live `read_url` fetched `https://example.com/` successfully: HTTP 200, `text/html`, 577 bytes, not truncated. This verifies one public HTTPS success path; it is not exhaustive redirect/SSRF acceptance.
- Managed-process termination was tested safely: started a disposable `ping.exe` session, `kill_process` correctly refused to terminate it directly because it was a Raya-managed process, then `force_terminate` accepted the managed session ID. A separate OS check confirmed PID 45268 no longer existed. This validates the intended ownership boundary and the managed termination path; it does not positively test `kill_process` against a non-managed process.
- No tunnel restart, root allowlist change, secret change, or IranPriceScout tunnel modification was made.

## Additional live acceptance — 2026-10-26
- Read-only diagnostics passed live: `get_usage_stats` reported 106 calls, 9 errors, average duration 105 ms, zero active process sessions, and three leftover search sessions. These are bounded runtime counters, not a quality score; connector initialization errors contribute to the error count.
- `get_recent_tool_calls` returned bounded metadata only (tool, timestamp, duration, success flag); no command content or secrets were included.
- `get_config` confirmed the five expected roots, bounded limits, `shellIsSandboxed=false`, and `secretsIncluded=false`. No config was changed.
- `list_directory` enumerated 58 top-level entries in the bridge directory and four controlled fixture files in `raya-tool-test-temp`.
- Stopped three stale search sessions found during diagnostics; each `stop_search` returned `removed=true`. Active search count was thereby cleaned up without touching files.
- Live format reads passed: `excel_read_workbook` found `Sheet1` with cell A1=`test`; `excel_read_range` returned A1=`test`; `excel_search_workbook` found one matching A1 cell. `pdf_info` reported a one-page PDF titled `Tool Test`; `pdf_extract_text` returned `Tool Test` and `hello world`.
- One batched tool call hit the known transient `MCP server is not initialized` connector error. Sequential retry after `workspace_roots` succeeded for the individual format calls. This further confirms the error is intermittent at the connector layer; root cause is still unproven.
- Additional controlled DOCX live acceptance passed: created a new fixture, `docx_read` extracted both paragraphs, `docx_search` found `ORCHID`, `docx_replace_text` replaced exactly one occurrence with `VIOLET`, and readback confirmed the replacement. Cross-run matching remains unsupported.
- Additional controlled PDF live acceptance passed: `pdf_create` generated a one-page fixture; `pdf_merge` combined two inputs into a two-page output; `pdf_info` confirmed two pages; `pdf_add_text` added `LIVE ACCEPTANCE` to page 1 with explicit overwrite confirmation; `pdf_extract_text` read back the overlay and both pages' text.
- These format write tests created/modified only new controlled fixtures under `raya-tool-test-temp` (`live-docx-acceptance.docx`, `live-generated.pdf`, and `live-merged-acceptance.pdf`). Existing user project files were not changed. `npm test` and `npm run check` were run after the documentation edits and passed (exit code 0); this tool-family acceptance extended the live checks after that test run.

## Dependency security update — 2026-10-26
- Created isolated test directory `security-validation-20261026` and copied the current application/test `.mjs` files into it. With `@modelcontextprotocol/sdk@1.32.2`, `zod@4.6.7`, and `overrides.uuid=11.1.1`, `npm run check` passed and `npm test` passed: 29 core assertions, 34 format/config checks, and HTTP auth checks (unauthorized 401, authenticated initialize 200). `npm audit --json` reported 0 vulnerabilities in this isolated tree.
- Before changing active dependency manifests, backed up the prior `package.json` and `package-lock.json` in `backup-security-20261026`.
- Updated active `package.json` to pin `@modelcontextprotocol/sdk` 1.32.2 and `zod` 4.6.7, and override transitive `uuid` to 11.1.1. Ran `npm install --ignore-scripts --no-audit --no-fund`; install exited 0 and changed the lockfile/node_modules.
- Post-update active verification: `npm test` exit 0 (29 core assertions, 34 format/config checks, HTTP auth checks passed); `npm run check` exit 0; `npm audit --json` exit 0 with 0 vulnerabilities; `npm ls @modelcontextprotocol/sdk zod uuid --depth=2` confirms SDK 1.32.2, Zod 4.6.7, and ExcelJS's uuid override 11.1.1.
- This is dependency-level test evidence, not a full production acceptance. `npm install` used `--ignore-scripts`; no tunnel restart was performed. The already-running tunnel child may still have old dependency modules loaded until the Raya Local tunnel is restarted from its original PowerShell window. Do not restart from a new shell without securely provisioned environment; do not touch the separate IranPriceScout tunnel on port 8765.

## Follow-up security tests — 2026-10-26
- Added `url-security-test.mjs` with deterministic mocked HTTPS responses; added it to `npm run check` and `npm test`. A pre-change `package.json` backup is stored at `backup-security-20261026\\package.json.before-url-tests.json`.
- URL regression tests verify: a redirect to loopback/private IP is blocked before a second request; a redirect to a public IP is revalidated and followed; redirect hop count is bounded.
- Validation: `npm run lint` exit 0; `npm test` exit 0 — 45-tool inventory, 29 core assertions, 34 format/config checks, HTTP auth 401/200, and 3 URL redirect checks.
- Active dependency audit: `npm audit --json` exit 0, zero vulnerabilities across 301 dependency entries.
- Added a core smoke assertion for concurrent `file_write` calls targeting the same new file. Live test run passed: one writer succeeded, one failed safely, and the resulting file contained one complete payload.
- After this addition, `npm run lint` and `npm test` both exited 0. The test suite includes 30 core assertions, 34 format/config checks, HTTP authentication checks, and 3 deterministic URL redirect tests.
- Two calls briefly hit `MCP server is not initialized`; a later sequential `get_config` recovered the connector, and both validation checks passed. Root cause remains unproven; no tunnel restart was performed.
- TOCTOU/reparse-point investigation (2026-10-26): reviewed `checkedPath` in `server.mjs` and `securePath`/`noSymlinkAncestors` in `advanced-tools.mjs`. They reject static symlink/reparse escapes, but subsequent operations use ordinary path-based Node APIs. A hostile local process able to replace workspace parent directories between validation and use could theoretically race the check. A second `lstat`/realpath check would only narrow—not close—the window, so no superficial production patch was made.
- Risk disposition: treat configured roots and their parent chain as trusted against concurrent untrusted local modification; keep roots narrow, deny untrusted users/processes write access to root ancestors, and avoid running the bridge as a privileged account. A stronger race-free guarantee needs a Windows-specific native handle-based implementation and adversarial race tests; this is a separate design task. Static junction escape denial and concurrent `file_write` create atomicity are separate checks and do not prove TOCTOU resistance.
- Recorded the same disposition in `docs/TOOL-AUDIT-20261026.md`. After the documentation-only update, `npm run lint` and `npm test` both passed (exit 0; 30 core checks, 34 format/config checks, HTTP auth checks, and 3 deterministic URL redirect tests). No production code changed. Next design task: assess a Windows native handle-relative filesystem layer and define adversarial race tests before claiming TOCTOU closure. Do not repeat the 45-tool inventory, restart the healthy tunnel, or touch the separate IranPriceScout tunnel.

## Raya intermittent unavailability investigation — 2026-10-26
- The exact connector error `MCP server is not initialized; send initialize and notifications/initialized before operational requests` has occurred intermittently in previous and current sessions. On earlier occasions, it appeared during concurrent/batched calls and sequential retries succeeded. This is consistent with an MCP client/connector lifecycle or concurrency race, but the root cause is not proven.
- Current live check: `workspace_roots`, `get_config`, usage statistics, recent call metadata, process/session inventory, file reads, and both predefined checks were callable. Eight sequential `get_config` calls all succeeded. `npm test` and `npm run lint` both exited 0. Therefore the bridge is reachable now; this run did not reproduce the initialization error.
- The tool-call statistics showed 572 calls and 40 errors historically, but the aggregate counter does not identify which errors were expected negative tests versus connector failures. Recent metadata showed successful calls. Do not treat this aggregate as an outage rate.
- Existing `diag-http-stderr.log` records an older failed attempt to bind a second HTTP listener on 127.0.0.1:18767 (`EADDRINUSE`), while `mcp-http-error.log` records a listener at 127.0.0.1:8766. These logs are not proof of the current MCP stdio connector outage; avoid launching duplicate listeners or restarting a healthy tunnel without a reproduced fault.
- Security mismatch found in the stdio launcher: `start-mcp-stdio.cmd` explicitly set `MCP_ENABLE_POWERSHELL=true`, contradicting the intended disabled-by-default policy. Removed that explicit enable line; PowerShell should remain disabled unless deliberately enabled in a separately reviewed runtime environment. This correction is not established as the cause of the initialization error.
- Updated `docs/WINDOWS-FILESYSTEM-TOCTOU-DESIGN.md` to reflect configured-root component walking and the synchronized root-chain race test. Updated `docs/ROOT-CHAIN-HARDENING-NEXT-STEPS.md` from 12 to 13 passing native harness outcomes. The prototype remains NOT ACCEPTED as race-free and is not integrated into production handlers.
- If the error recurs: capture the exact time and whether calls were parallel/batched; retry one harmless tool sequentially; inspect live tunnel/connector health and the selected tunnel ID without restarting; correlate timestamps with MCP initialize, notifications/initialized, and tools/call events. Avoid speculative transport code changes until there is a reproducible sequence or protocol trace.
- Additional live inventory: the tunnel-client process was present (PID 75644) at the time of inspection. The local bridge's `mcp-http-error.log` only contains a successful listener-start message for port 8766. `tunnel-debug.jsonl` ends on 2026-10-23 and records an orderly shutdown of tunnel ID `tunnel_6adaf37ba87c819190a638ae8f1729f7`; it is historical evidence and cannot establish the tunnel's current state. The diagnostic listener log's `EADDRINUSE` on port 18767 is an attempted duplicate listener, not a demonstrated MCP initialization failure.
- Search-session capacity is nearly full: `search.maxSessions=8`, with 7 sessions currently retained, most created earlier on 2026-10-26. This can cause search-start failures but is not evidence that ordinary MCP tool calls or the whole connector are unavailable. The sessions span other workspaces, so they were not cleared during this bridge-scoped investigation. Managed process inventory showed 4 active sessions against a limit of 32; that is not a current session-capacity problem.
- Latest counters at 2026-10-26T20:37:57Z: 606 calls, 41 errors, 4 active process sessions, 7 active searches. The error counter is aggregate-only and cannot be interpreted as the connector outage rate; individual recent calls, including sequential `get_config`, succeeded.

## Cloudflare Quick Tunnel follow-up — 2026-10-28

### Scope and safety
- Investigation is limited to `%USERPROFILE%\local-mcp-bridge` and the separate Cloudflare Quick Tunnel diagnostic path. The original Raya MCP tunnel/client must remain running; do not stop or restart it without explicit authorization.
- Historical checkpoint note (2026-10-23): the local bridge directory was not a Git repository and had no branch, remote, commit, or PR. Superseded on 2026-11-01 when the private repository https://github.com/ijoolaie/Raya-MCP was created.
- Do not change DNS, system proxy, VPN, routing, or the unrelated IranPriceScout tunnel on port 8765 without explicit authorization. The user restored DNS after a temporary test; do not alter it again.

### Confirmed local state
- `http://127.0.0.1:8080/healthz` and `/readyz` returned HTTP 200 in the latest recorded checks.
- `/health/mcp` reports `initialize.ok=true`, `child_state=running`, protocol `2025-11-25`, and `same_child` evidence. `tools_list.ok=false` / `retained_count=0` reflects observed forwarded `tools/list` traffic, not a live catalog query and not proof that the 45 local tool definitions are missing.
- Original `cloudflared` process PID 51920 was recorded running since 2026-10-25 23:26:48 with command `cloudflared tunnel --no-autoupdate --url http://127.0.0.1:18767`. Do not terminate it as part of a diagnostic test.
- Windows default IPv4 route is via Wi-Fi gateway `192.168.100.1`; Wi-Fi DNS is `1.1.1.1` and `217.218.127.127`. A local SOCKS listener exists at `127.0.0.1:10808` under xray, but Windows user proxy is disabled and WinHTTP is direct. There is no evidence that the original cloudflared process uses this SOCKS path.

### Cloudflare edge evidence
- Live `cloudflared` stderr repeatedly records QUIC dial timeouts (`no recent network activity`) and DNS resolver timeouts for `region1.v2.argotunnel.com`.
- Prior edge prechecks resolved Cloudflare tunnel hostnames and reached `api.cloudflare.com:443`, but both UDP/QUIC and TCP/HTTP2 transport checks to edge port 7844 failed; TLS handshakes to the edge timed out. Basic TCP connect success alone does not prove the Cloudflare tunnel protocol can establish.
- On 2026-10-28, short isolated Quick Tunnel tests using HTTP/2 and a deliberately closed origin (`127.0.0.1:1`) did not expose the MCP service. They showed DNS resolver timeouts and failed QUIC/HTTP2 prechecks; no stable tunnel connection was proven. All temporary test cloudflared processes were stopped; the original process was not intentionally stopped.
- A proposed isolated test setting `HTTP_PROXY`/`HTTPS_PROXY` to `socks5://127.0.0.1:10808` was blocked by host safety checks before it ran. Do not claim proxy-path testing succeeded. `cloudflared` help showed no general native `--proxy` option; `--proxy-dns` is not a general edge-transport proxy setting.

### Current diagnosis and next action
- Local MCP service health is good. Failure is narrowed to Cloudflare edge connectivity and/or resolver/network path; exact root cause is not established. Evidence does not yet distinguish local filtering, ISP/upstream filtering, DNS behavior, or a route/interception issue.
- Do not repeat the same direct Quick Tunnel precheck. The discriminating next test is a controlled comparison over an independently different network path (for example, a phone hotspot) while preserving the original Raya tunnel and all current settings. If no alternate path can be made available, document the blocker rather than asserting a root cause.
- Only after a tunnel establishes should validation proceed to an authenticated public request against a protected disposable origin. Do not expose the MCP origin, run destructive tests, or claim Quick Tunnel operational without a successful external authenticated request.
- Current phase status: local health complete; evidence collection complete; failure narrowed but root cause unproven; discriminating alternate-network test pending; fix/acceptance not started.

## Raya MCP search lifecycle patch — 2026-10-28
- Scope: local `local-mcp-bridge` only. No Git metadata is present, so these are local changes, not a commit or PR.
- Root cause found in `advanced-tools.mjs`: search result snapshots were stored indefinitely in the in-memory map; `start_search` rejected new work as soon as the configured cap of 8 was reached, with no expiry/automatic cleanup.
- Implemented: search snapshots expire after 15 minutes; expired sessions are pruned before pagination/listing/new searches; when the map is full, the oldest snapshot is evicted to admit the new search; `list_searches` reports `expiresAt`.
- Added regression coverage to `smoke-test.mjs` for 9 sequential searches, bounded capacity, and oldest-session eviction. Updated `docs/DESKTOP_COMMANDER_PARITY.md` accordingly.
- Validation: `run_check(npm_lint)` passed (exit 0; all JS syntax checks); final `run_check(npm_test)` passed (exit 0; 33 core checks, 34 format/config checks, authenticated HTTP initialize 200 / unauthorized 401, and 3 URL security checks). The new bounded-capacity and oldest-session eviction tests passed. Expiry is covered by code inspection, not a 15-minute wall-clock test. A sequential call to the currently connected `list_searches` still returned the old 8 sessions without `expiresAt`, proving the active connected runtime has not loaded these local edits yet. The latest `raya-cloudflare-live.stderr.log` tail (through 2026-10-28 06:26:29Z) continues to show QUIC dial timeouts and resolver timeouts for `region1.v2.argotunnel.com`; the existing tunnel should not be restarted as part of this patch. Do not claim live behavior fixed until the relevant MCP process/connector reloads safely and a fresh live call confirms expiry metadata.
- Separate issue: one tool call returned `MCP server is not initialized` during concurrent connector calls. The older handoff notes this can be transient and recommends sequential calls; this patch does not claim to fix transport/client initialization. No tunnel restart or network setting changes were made.

## Search patch reload follow-up — 2026-10-28 10:26 local
- Re-ran `run_check(npm_lint)` and `run_check(npm_test)` against `%USERPROFILE%\local-mcp-bridge`: both exited 0. Test output: 45-tool inventory, 33 core assertions, 34 format/config checks, authenticated HTTP initialize 200 / unauthorized 401, and 3 URL security checks. The search-expiry metadata, bounded capacity, and oldest-session eviction assertions all passed against a fresh local test process.
- Live `list_searches` still returned eight legacy sessions created on 2026-10-26/27, with no `expiresAt`. This is direct confirmation that the connected runtime is still serving the pre-patch implementation; do not mark the live fix accepted. No sessions were deleted because they may belong to other active work. A disposable live `start_search` probe was rejected with `Maximum active search sessions reached`; no new session was created. This confirms the full 8-session map currently blocks new live searches.
- Read-only process inventory still shows `tunnel-client` PID 75644 and `cloudflared` PID 51920. The stdio launcher `start-mcp-stdio.cmd` starts `node server.mjs`; there is no hot-reload path in that launcher. A safe reload therefore requires a controlled restart of the Raya MCP tunnel/client from its original owning terminal or an equivalent documented runtime control. Do not kill either process through the generic process tool, do not start a duplicate tunnel with the same profile, and do not restart while the current Cloudflare edge timeouts remain unresolved.
- The local patch is verified; activation is blocked on a safe runtime reload. Next step: use the original tunnel owner's terminal/control plane to reload only the Raya MCP stdio child when the operator can observe/recover the connection, then verify `list_searches` includes `expiresAt` and perform a disposable live search/pagination/cleanup test. Keep the separate IranPriceScout tunnel untouched. No network settings, processes, search sessions, or user project files were changed in this follow-up.

## Search patch reload follow-up — 2026-10-28 10:34 local
- Rechecked live state sequentially. `list_searches` still shows all eight legacy sessions from 2026-10-26/27 without `expiresAt`; the runtime is still on the old search implementation and the capacity blocker remains live.
- `get_config` confirms `search.maxSessions=8`. `run_check(npm_test)` passed again (exit 0; 45-tool inventory, 33 core assertions, 34 format/config checks, authenticated HTTP initialize 200 / unauthorized 401, and 3 URL security checks). `run_check(npm_lint)` also passed (exit 0; JavaScript syntax checks). These are local test results and do not prove live runtime activation.
- Managed-session inventory shows four sessions marked `running` while also `timedOut=true`: one AI-Employee frontend dev-server session and three `build-handle-relative.cmd` sessions under `.native-probe`. They have not been terminated; session ownership and the implications of cleanup were not independently verified. This does not provide a safe reload mechanism for the connected MCP child.
- Earlier calls reported `powershell_execute` as `feature_disabled`, but a fresh read-only call on 2026-10-28 succeeded. The current tool-host process environment has `MCP_ENABLE_POWERSHELL=true`; user- and machine-level environment values are unset. Therefore the earlier disabled result is stale/transient or came from a different runtime context; do not state that PowerShell is currently unavailable. PowerShell is privileged and not sandboxed, so use it only for narrowly scoped diagnostics. `list_processes` omits command lines. No supported Raya MCP service-reload/control-plane tool was found in the exposed tool catalog.
- Decision: do not guess at a PID, terminate sessions, or start a duplicate tunnel. Activation remains blocked until the original tunnel/client owner can reload the Raya MCP child in its owning terminal/control plane and observe recovery. After that, re-run `list_searches` and confirm `expiresAt`, then test a disposable search, pagination, and explicit cleanup. Keep Cloudflare/network settings and the separate IranPriceScout tunnel untouched.

## Live health recheck — 2026-10-28 10:34 local
- Direct loopback HTTP probes executed with short-lived Node processes and exited cleanly: `/healthz` HTTP 200 (`live`), `/readyz` HTTP 200 (`ready`), `/health/mcp` HTTP 200.
- Full `/health/mcp` snapshot at 2026-10-28T07:33:49Z says `status=ok`, `state=initialized`, `child_state=running`, `evidence=same_child`, initialize success and protocol `2025-11-25`; however `tools_list.ok=false`, `tool_names=[]`, `retained_count=0`, `complete=false`. This is consistent with the earlier note that the health observer has not seen/retained forwarded `tools/list`; it does not mean the visible connector catalog lacks tools, and it is not enough to justify restarting the tunnel.
- Latest inspected `raya-cloudflare-live.stderr.log` tail includes QUIC dial timeouts through 2026-10-28T07:32:49Z and DNS resolver timeouts at 07:31:28Z. The tunnel's edge path therefore still has recent failures; do not claim public tunnel health.
- No supported reload action was found. At the time of this health recheck, `powershell_execute` was reported gated off; a later recheck on 2026-10-28 succeeded, as documented in `PowerShell gate recheck` below. No restart, session deletion, process termination, network change, or tunnel setting change was performed. The two one-shot diagnostic Node processes exited with code 0.
- Next discriminating action remains an operator-controlled reload from the original owning terminal/control plane, only when recovery can be observed. After reload, validate live `expiresAt`, search creation, pagination and cleanup; separately verify authenticated external connectivity only if the Cloudflare edge connection first establishes.

## PowerShell gate recheck — 2026-10-28 10:41 local
- Read-only test `powershell_execute({command: "$PSVersionTable.PSVersion.ToString()"})` succeeded with exit code 0 and Windows PowerShell 5.1.26100.9711. A follow-up read-only CIM/process query also succeeded. The tool-host process environment reports `MCP_ENABLE_POWERSHELL=true`; User and Machine environment scopes are unset. This means the running bridge inherits the opt-in from its parent process environment; the launcher itself does not set it. Do not add a persistent global/user environment setting or hard-code the opt-in into the launcher.
- Safe process metadata confirmed the process chain `tunnel-client.exe` PID 75644 -> `cmd.exe` PID 80700 -> `node.exe` PID 85408, with an owning Windows PowerShell process PID 20636. Command-line contents and environment secrets were not printed. No process was stopped or restarted.
- A fresh live `list_searches` still returns eight legacy sessions without `expiresAt`, confirming that the search lifecycle patch is not active in the connected runtime and the eight-session capacity remains exhausted. These sessions were not deleted because they span other workspaces and ownership is unclear.
- Decision: PowerShell is currently callable; the old `feature_disabled` observation is no longer current. Keep using narrow read-only commands. Do not restart the tunnel solely to address the search patch while Cloudflare edge failures remain and recovery cannot be observed. Next step is still a controlled reload by the owner from the original terminal/control plane, followed by live expiry/search/pagination/cleanup acceptance.

## Follow-up verification — 2026-10-28
- Re-read the handoff and confirmed the stale PowerShell-disabled statement is corrected: the historical health-check section now explicitly distinguishes the earlier gated-off result from the later successful PowerShell recheck.
- Rechecked live loopback endpoints: `/healthz`, `/readyz`, and `/health/mcp` all return HTTP 200; `/health/mcp` reports `status=ok`. This verifies local liveness/readiness only, not Cloudflare edge connectivity or the runtime tool-list observer.
- Rechecked the connected runtime's `list_searches`: the same eight legacy sessions remain and none exposes `expiresAt`. No session was deleted or modified.
- Rechecked the process chain using metadata only: the existing `tunnel-client.exe` still owns the `cmd.exe` stdio launcher and `node.exe` running `server.mjs`; no supported in-process reload/control-plane action is exposed by the available tool catalog or documented launcher. No process was stopped, restarted, or duplicated.
- Re-ran `npm_test`: exit code 0; 45-tool inventory, 33 core checks, 34 format/config checks, authenticated HTTP initialize/unauthorized rejection, and three URL security checks all passed. This validates local source/tests, not deployment of the patch into the connected runtime.
- Current decision remains unchanged: do not restart `tunnel-client`, `cloudflared`, or the MCP child while Cloudflare edge failures are unresolved and no observable recovery path is available. Next operational step requires the owner to reload from the original terminal/control plane, then verify live `expiresAt`, fresh search creation at capacity, pagination, and cleanup.
- Additional read-only network diagnostics: system DNS resolution for `region1.v2.argotunnel.com` succeeded, and a TCP connectivity probe to port 7844 reported reachable. This does not validate Cloudflare QUIC/UDP transport, tunnel authentication, or end-to-end edge health; the active tunnel log still shows QUIC dial timeouts and intermittent resolver timeouts. Do not infer that a protocol switch is safe from this probe alone. Before any tunnel restart, the owner should inspect the original launcher/configuration and confirm a documented rollback/reconnect path. Keep the local MCP process untouched until then.

## Recovery-path inspection — 2026-10-28 11:39 local
- Read-only inspection of `%APPDATA%\\tunnel-client\\raya-local.yaml` confirmed the configured control-plane URL/tunnel ID, loopback health listener, and stdio command pointing to `start-mcp-stdio.cmd`. No Cloudflare transport/protocol override or independent reload/recovery command is declared in this YAML. Credential fields were not displayed.
- `start-mcp-stdio.cmd` only changes directory/PATH and runs `node server.mjs`; it does not start or supervise `tunnel-client`/`cloudflared`, and it does not set the inherited `CONTROL_PLANE_API_KEY` or `MCP_ENABLE_POWERSHELL` environment variables. Do not hard-code credentials or persist environment changes as a workaround.
- Historical `tunnel-recovery.log.err` (last modified 2026-10-25) records a failed recovery attempt because the child process environment did not contain `CONTROL_PLANE_API_KEY`. This is historical evidence, not proof of a current missing variable. It demonstrates that a restart must be launched from the original owner environment/control plane rather than an unrelated shell.
- Historical `raya-cloudflare-http2.stderr.log` shows the diagnostic precheck suggested QUIC and the attempted edge connections failed with TLS handshake `EOF`; the regular tunnel log shows repeated QUIC dial timeouts. Separate temporary quick-tunnel tests did register, but they were not the production Raya tunnel and are not a safe substitute. No protocol change was made.
- Current process metadata still confirms the existing `tunnel-client` -> stdio launcher -> `node server.mjs` chain. No supported reload action was found in the exposed tool catalog or launcher/config. Do not stop/restart these processes, delete the eight legacy search sessions, or touch the separate IranPriceScout tunnel. Safe activation of the local search lifecycle patch remains blocked on the original tunnel owner providing an observable, recoverable reload path. After that reload, verify `expiresAt`, fresh search creation, pagination and cleanup.
- Additional owner-path check: `tunnel-client.exe` is still a child of the interactive owner `powershell.exe` (whose parent is `explorer.exe`); the observed `cloudflared.exe` parent PID no longer resolves to a live process. No scheduled task matching Raya/tunnel/Cloudflare was found. A running Hiddify tunnel service exists but is unrelated and must not be changed. This further supports that the current tunnel lifecycle is manually/externally owned and there is no safe generic service restart target.

## Continued read-only verification — 2026-10-28 11:50 local
- Re-ran the full local test suite and syntax checks: `npm_test` exit 0 (45-tool inventory; 33 core checks; 34 format/config checks; HTTP auth 401/200; three URL security checks) and `npm_lint` exit 0. This is local-source evidence only.
- Rechecked `list_searches`: eight legacy sessions remain from 2026-10-26/27, all without `expiresAt`. No session was deleted, and no capacity setting was changed.
- Rechecked loopback health: `/healthz`=200 (`live`), `/readyz`=200 (`ready`), `/health/mcp`=200 (`status=ok`, initialized, child running, initialize evidence `same_child`). The observer still reports `tools_list.ok=false`, `retained_count=0`, `complete=false`; this observer has not retained a forwarded `tools/list` exchange, so it does not prove the visible 45-tool catalog is missing.
- Read-only process metadata still shows the original `tunnel-client` -> `cmd` -> `node server.mjs` chain and no process was restarted. Latest available Cloudflare stderr entries (through 2026-10-28T08:34:05Z) still show QUIC dial timeouts and intermittent DNS resolver timeouts. The edge path remains unverified; no protocol or network setting was changed.
- Decision unchanged: do not restart the tunnel or delete cross-workspace search sessions without an owner-controlled recovery path. The remaining acceptance gate is controlled reload from the original owner terminal/control plane, followed by live expiry metadata and disposable search/pagination/cleanup checks.

## Continued verification — 2026-10-28 16:41 local
- Re-ran `run_check(npm_test)`: exit 0. Results again show 45 tools in the local stdio test, 33 core assertions, 34 format/config checks, authenticated HTTP initialize 200 / unauthorized 401, and three URL redirect/security checks. Search expiry metadata, cleanup, bounded capacity and oldest-session eviction tests all passed against a fresh local test process.
- Re-ran `run_check(npm_lint)`: exit 0. Note: `npm run lint` is an alias for `node --check` syntax validation, not a comprehensive lint/static-analysis engine.
- Sequential live `get_config` confirms `search.maxSessions=8`. Live `list_searches` again returns the same eight legacy sessions from 2026-10-26/27 without `expiresAt`; this connected runtime has not loaded the local lifecycle patch. No session was removed, and no capacity setting was changed.
- One initial `get_config` call returned the known transient `MCP server is not initialized` error; an immediate sequential retry succeeded. This is still an unresolved connector/runtime lifecycle issue, not evidence of a code-test failure.
- Source review of `url-tools.mjs` and `url-security-test.mjs` confirms HTTPS-only requests, rejection of credential-bearing URLs and non-standard ports, public-address validation, DNS-pinned requests, redirect revalidation, byte limits, and a four-request redirect cap; the existing automated suite covers private redirect rejection, public redirect following, and redirect-limit enforcement. This is bounded review, not a complete security audit; IPv6/reparse-point race acceptance remains open.
- No process, tunnel, network setting, config value, or legacy session was changed. Do not restart the owner-managed tunnel while the Cloudflare edge path remains unverified and no observable recovery path is available. The remaining acceptance gate is still an owner-controlled reload from the original terminal/control plane, then live `expiresAt` confirmation and disposable search/pagination/cleanup checks.

## Continued runtime/source comparison — 2026-10-28 16:43 local
- Re-ran `npm_test` and `npm_lint`: both exit 0. The suite again confirms 45-tool inventory, 33 core checks, 34 format/config checks, authenticated HTTP initialize/unauthorized rejection, and three URL security checks. `npm_lint` remains syntax validation only.
- Read the current source around the search lifecycle handlers: `list_searches` calls `pruneSearches()` and returns `expiresAt`; `get_more_search_results` prunes before lookup; `start_search` prunes expired sessions before scanning and only evicts the oldest session after a scan completes. These are present in local source.
- The connected runtime still reports eight legacy search sessions without `expiresAt`, and `start_search` is rejected at the configured capacity. Therefore the local patch is tested but not loaded into the connected runtime. No search session or config value was changed.
- Live read-only metadata reports 4 active process sessions and 8 active search sessions. Tool-catalog inspection exposed no supported reload/control-plane operation. No process, tunnel, network setting, or session was restarted, terminated, or deleted.
- Next step remains an owner-controlled reload from the original terminal/control plane with an observable recovery path; afterward verify `expiresAt`, new search creation, pagination and expiry cleanup.

## Continued verification — 2026-10-28 17:26 local
- Fresh sequential runtime checks: `get_config` reports `search.maxSessions=8`; `list_searches` still returns eight sessions created on 2026-10-26/27, none with `expiresAt`. `get_usage_stats` reports 4 active process sessions and 8 active search sessions. No legacy session was deleted and no setting was changed.
- Re-ran `run_check(npm_test)`: exit 0; 45-tool local inventory, 33 core assertions, 34 format/config checks, authenticated HTTP initialize 200 / unauthorized 401, and three URL security checks. The search-expiry metadata, cleanup, bounded capacity and oldest-session eviction tests passed in the fresh test process.
- Re-ran `run_check(npm_lint)`: exit 0; this is JavaScript syntax validation via `node --check`, not comprehensive static analysis.
- `start-mcp-stdio.cmd` remains a plain launcher for `node server.mjs`; no supported hot-reload/control-plane action was identified. The local patch is verified but the connected runtime is still stale. Do not restart/terminate the owner-managed tunnel or child, clear cross-workspace sessions, change `maxSearches`, or touch IranPriceScout. The remaining activation gate is an owner-controlled reload from the original terminal/control plane with an observable recovery path, followed by live `expiresAt`, fresh search, pagination and cleanup acceptance.

## Continued live verification — 2026-10-28 17:34 local
- Re-ran `npm_test`: exit 0; all 45-tool, 33 core, 34 format/config, HTTP authentication, and 3 URL redirect-security checks passed. Re-ran `npm_lint`: exit 0; it performs Node syntax checks only.
- Sequential live `get_config` still reports `maxSearches=8`. `list_searches` still returns the same eight sessions from 2026-10-26/27 without `expiresAt`; no search session was deleted and no capacity setting was changed.
- Fresh loopback probes: `/healthz` HTTP 200 (`live`), `/readyz` HTTP 200 (`ready`), and `/health/mcp` HTTP 200 (`status=ok`, `state=initialized`, `details.child_state=running`, `details.initialize.ok=true`). The health snapshot still reports `details.tools_list.ok=false` and `retained_count=0`; this observer has not retained a forwarded `tools/list` exchange and does not establish that the 45-tool connector catalog is absent.
- No process, tunnel, network setting, or configuration was changed. Runtime activation remains unverified. Continue to require owner-controlled reload with an observable recovery path before accepting the search lifecycle patch; keep cross-workspace sessions and IranPriceScout untouched.

## URL validation test expansion — 2026-10-28 17:45 local
- Expanded `url-security-test.mjs` from 3 to 8 checks without changing `url-tools.mjs` behavior. Added explicit rejection tests for plain HTTP, credential-bearing HTTPS URLs, non-standard HTTPS ports, IPv6 loopback (`::1`), and IPv6 unique-local (`fc00::1`). Each test asserts rejection occurs before any HTTPS request is issued.
- `npm_test` passed (exit 0): 45-tool inventory, 33 core checks, 34 format/config checks, HTTP authentication checks, and all 8 URL security checks. `npm_lint` passed (exit 0), with the caveat that it is Node syntax validation rather than comprehensive lint/static analysis.
- Initial test-first probe for `https://[2001:2::1]/benchmark` failed as expected: the address was accepted and reached the mocked request layer. This identified a gap in IPv6 benchmarking-range rejection.
- Updated `privateIp()` in `url-tools.mjs` to reject the `2001:2::/48` benchmarking prefix, then reran the full suite successfully. `url-security-test.mjs` now reports 9 checks, including the regression case. `npm_lint` also passed (Node syntax checks only).
- This focused fix does not prove all special-use IP ranges are covered. Broader IPv6/special-use range review and DNS lookup timeout behavior remain open. A subsequent pass expanded `url-security-test.mjs` to 24 checks, including a positive mocked request for public IPv6 `2606:4700:4700::1111`; `npm_test` and `npm_lint` both passed (exit 0). The test count includes redirect policy, protocol/credential/port checks, and IPv4/IPv6 special-use rejection cases. Runtime activation remains unverified; no live services or sessions were changed. No live processes, tunnels, network settings, runtime config, or search sessions were changed; the connected-runtime reload blocker remains unchanged.\n\n## Special-use address regression coverage — 2026-10-28 17:52 local\n- Expanded `url-security-test.mjs` from 9 to 23 checks. New rejection cases cover IPv4 unspecified, shared address space, documentation, benchmarking, TEST-NET-2/3, multicast and reserved ranges; IPv6 link-local, multicast, documentation, protocol-assignment (`2001:3::/32`), AS112 (`2001:4:112::/48`) and 6to4 (`2002::/16`) ranges. Every case asserts no HTTPS request is issued after rejection.\n- Updated `privateIp()` to explicitly reject the two additional IPv6 special-purpose prefixes covered by the new tests. Existing URL normalization is performed by the WHATWG URL parser before the hostname is passed into validation; exhaustive canonicalization/CIDR review remains open.\n- `npm_test` passed (exit 0): 45-tool inventory, 33 core checks, 34 format/config checks, HTTP auth checks, and all 23 URL security checks. `npm_lint` passed (exit 0); it only runs `node --check`, not comprehensive linting.\n- No live process, tunnel, network setting, runtime config, or search session was changed. Connected-runtime activation remains open. DNS lookup timeout handling was subsequently added locally: `resolveHost()` now bounds hostname resolution to 5 seconds and clears its timer on either resolution or rejection. Fresh `npm_test` passed (exit 0; 24 URL checks, 33 core checks, 34 format/config checks, HTTP authentication checks) and `npm_lint` passed (exit 0; Node syntax checks only). The timeout path is not independently simulated by the current tests, so add a deterministic DNS-timeout regression test before treating that behavior as fully verified. No live services, tunnel, runtime configuration, or search sessions were changed.

## Continued verification — 2026-10-28 18:49 local
- Fresh `npm_test` completed with exit code 0: local protocol inventory 45 tools; core smoke 33/33 checks; format/config smoke 34/34 checks; HTTP authentication checks passed (unauthorized request blocked, authenticated initialize returned 200); URL security suite 25/25 checks, including deterministic DNS lookup timeout enforcement.
- Fresh `npm_lint` completed with exit code 0. It runs `node --check` on the JavaScript modules and test files; it is syntax validation, not comprehensive static analysis.
- Live `get_config` still reports `search.maxSessions=8`. Live `list_searches` still returns eight legacy sessions created 2026-10-26/27, without `expiresAt`. No sessions were deleted and no setting was changed. The connected runtime therefore still does not show the local search-lifecycle patch as active.
- No process, tunnel, network configuration, or runtime settings were changed. The tunnel reload remains blocked on an owner-controlled, observable recovery path; do not restart the owner-managed tunnel or touch the separate IranPriceScout tunnel until that path is established.

## Continued live health and edge-log check — 2026-10-28 18:50 local
- Read-only PowerShell probes returned HTTP 200 for `/healthz`, `/readyz`, and `/health/mcp`; the MCP health response reports `status=ok`, `state=initialized`, `child_state=running`, and `initialize.ok=true`, but `tools_list.ok=false`, `retained_count=0`, and `complete=false`. This supports local liveness only; the tool-list observer still has no retained discovery evidence.
- Process metadata confirms the existing `tunnel-client.exe` PID 75644 -> `cmd.exe` PID 80700 -> `node.exe` PID 85408 chain remains present. Process command lines and environment variables were not read. No process was stopped or restarted.
- The tail of `raya-cloudflare-live.stderr.log` still shows QUIC dial timeouts and DNS resolver timeouts, most recently at 2026-10-28T15:24:16Z. This log tail does not establish current end-to-end tunnel connectivity; public connectivity remains unverified.
- No configuration, network setting, search session, or process was changed. Do not reload until the owner-controlled recovery path is observable; after reload, revalidate live search expiry and lifecycle behavior.

## Operator acceptance checklist before activating local patches — 2026-10-28
This checklist records the safe next action; it does not authorize an unattended restart.
1. From the original interactive PowerShell window that owns the Raya `tunnel-client.exe` chain, verify the owner shell is still the original one and that the required `CONTROL_PLANE_API_KEY` is present using a boolean-only check (for example, `[bool]$env:CONTROL_PLANE_API_KEY`). Never print, copy into logs, or persist the key.
2. Before changing lifecycle, inspect the current tunnel-client's documented reload/reconnect procedure and confirm how to observe success and restore the previous child if reconnect fails. The current `start-mcp-stdio.cmd` only launches `node server.mjs`; it is not a supervisor or rollback mechanism.
3. Do not proceed with a tunnel restart while the Cloudflare log shows unresolved edge failures and there is no observable recovery route. A local `/healthz` 200 is not evidence that the public tunnel is reachable. Do not switch QUIC/HTTP2 or other network settings as an experiment.
4. Once an owner-controlled reload is safe and explicitly undertaken, make one change at a time and verify, in order: authenticated connector call succeeds; `list_searches` exposes `expiresAt`; a new disposable search succeeds at former capacity; pagination works; expiry pruning works; and only the newly created disposable session is cleaned up. Preserve the eight existing cross-workspace sessions.
5. Record the timestamp, exact non-secret outcome of each check, and whether recovery was needed. If any check fails, stop and restore via the documented owner path instead of killing processes or starting a duplicate tunnel.

Acceptance boundary: local `npm_test`/`npm_lint` success proves source/test behavior only. The patch remains unaccepted for the connected runtime until the live checks above pass. Do not touch the separate IranPriceScout tunnel or Hiddify service.

## IPv6 discard-only prefix regression — 2026-10-28 15:56 UTC
- Added an explicit `2001:100::/48` IPv6 discard-only prefix rejection to `privateIp()` and a regression case in `url-security-test.mjs`. The request is rejected before any HTTPS network request.
- Updated the URL security suite's reported count from 25 to 26 and added the new case to the printed check list.
- Fresh `npm_test` passed (exit 0): 33 core checks, 34 format/config checks, HTTP auth checks, and 26 URL security checks. Fresh `npm_lint` passed (exit 0; syntax validation via `node --check`).
- This is a focused prefix addition, not an exhaustive IPv6 canonicalization/CIDR audit. Runtime activation remains unverified; no live processes, tunnels, network settings, runtime config, or legacy search sessions were changed.

## Expanded IPv6 URL normalization regression — 2026-10-28 16:01 UTC
- Added a second regression input using the fully expanded spelling `2001:0100:0000:0000:0000:0000:0000:0001` to check that URL parsing and validation reject the same discard-only address regardless of spelling.
- Corrected an accidental duplicate discard-only test case in the test table before adding the expanded-form case.
- Fresh `npm_test` passed (exit 0): 33 core checks, 34 format/config checks, HTTP auth checks, and 27 URL security checks. Fresh `npm_lint` passed (exit 0; `node --check` syntax validation only).
- The expanded spelling is rejected by the end-to-end mocked `read_url` path, and no HTTPS request is issued. This adds one canonicalization regression example but does not constitute exhaustive IPv6 canonicalization or CIDR coverage. Connected runtime activation remains unverified.

## IPv4-mapped IPv6 regression checks — 2026-10-28 16:08 UTC
- Added two `read_url` regression cases for IPv4-mapped IPv6 loopback: compressed `::ffff:127.0.0.1` and expanded `0:0:0:0:0:ffff:7f00:1` spellings.
- Both cases were rejected by the current URL parsing and `privateIp()` validation path before any HTTPS request; no change to `url-tools.mjs` was needed.
- Fresh `npm_test` passed (exit 0): 45-tool inventory, 33 core checks, 34 format/config checks, HTTP auth checks, and 29 URL security checks. Fresh `npm_lint` passed (exit 0; Node syntax checks only).
- This validates these two loopback representations only; it is not an exhaustive IPv6/CIDR or filesystem reparse-point race audit. Connected runtime activation remains unverified. No live services, processes, tunnels, settings, or legacy search sessions were changed.

## Continued URL-security verification — 2026-10-28 16:12 UTC
- Re-read `url-tools.mjs` and `url-security-test.mjs` through the allowed workspace. The IPv4-mapped IPv6 tests cover compressed and expanded loopback spellings and assert rejection before any HTTPS request. Public IPv6 positive-path test and redirect revalidation tests remain present.
- A test-first review found that the IPv4 classifier was conservatively rejecting the entire `192.0.0.0/16` range because of a broad `a[0]===192 && a[1]===0` condition. Narrowed this to the `192.0.0.0/24` special-purpose prefix while retaining the separate `192.0.2.0/24` documentation block. Added a positive regression test confirming `https://192.0.1.1/public` is not rejected by the address classifier.
- Fresh `npm_test` exited 0: 45-tool inventory, 33 core checks, 34 format/config checks, HTTP authentication checks, and 30 URL security checks. Fresh `npm_lint` exited 0; this is `node --check` syntax validation only.
- Updated `docs/DESKTOP_COMMANDER_PARITY.md` to reflect 30 URL security checks and the narrowed IPv4 range handling.
- Review boundary: this is a focused correction to overblocking, not a complete IPv4/IPv6 special-purpose CIDR audit. Filesystem reparse-point/TOCTOU testing remains open. Connected-runtime activation and public tunnel connectivity remain unverified. No live services, processes, tunnels, settings, or legacy search sessions were changed.

## IPv4 boundary regressions — 2026-10-28 16:32 UTC
- Added three positive read_url tests confirming 172.15.255.255, 172.32.0.0, and 100.128.0.1 are allowed by the private/shared-range classifier, using mocked HTTPS responses.
- Added three negative boundary tests confirming 172.16.0.0 and 172.31.255.255 are blocked as the lower/upper edges of 172.16.0.0/12, and 100.127.255.255 is blocked at the upper edge of 100.64.0.0/10. All blocked-target cases assert no HTTPS request is issued.
- Fresh npm_test exited 0: 45-tool inventory, 33 core checks, 34 format/config checks, HTTP authentication checks, and 36 URL security checks. Fresh npm_lint exited 0; it runs Node --check syntax validation only.
- Re-read server.mjs and advanced-tools.mjs for filesystem safety. Both perform canonical-path checks before file operations, and the advanced module has a no-symlink-ancestor check for moves. However, validation and later filesystem operations are separate steps; race resistance under concurrent reparse-point/symlink mutation is not established. This is recorded as an open TOCTOU acceptance gap, not a confirmed exploit. No filesystem path code was changed in this pass.
- The connected MCP returned a transient MCP server is not initialized on one tail-read call; a sequential retry succeeded. No tunnel restart, process termination, runtime-setting change, or legacy search-session cleanup was performed. Connected runtime activation and public tunnel connectivity remain unverified.

## Filesystem path review follow-up — 2026-10-29 07:00 UTC
- Re-read `server.mjs`, `advanced-tools.mjs`, `smoke-test.mjs`, and `url-security-test.mjs`. Existing tests still pass: `npm_test` exit 0; 45-tool inventory, 33 core checks, 34 format/config checks, HTTP authentication checks, and 36 URL security checks.
- Code review: `checkedPath()` and `securePath()` resolve the existing probe before returning a path, and `move_file`/`edit_block` reject symlink ancestors at validation time. However, operations occur after validation, so concurrent path replacement remains a TOCTOU risk to test; no exploit was demonstrated and no filesystem implementation was changed.
- A focused symlink-escape regression test was prepared in preview mode, but the actual test-file edit was blocked by the tool safety layer. Therefore no symlink regression was added and the existing suite does not yet prove symlink/reparse-point escape resistance.
- No tunnel restart, process termination, runtime-setting change, or legacy search-session cleanup was performed. Connected runtime activation and public tunnel connectivity remain unverified.

## Filesystem junction-escape regression — 2026-10-29 07:15 UTC
- Added a controlled Windows directory-junction regression to `smoke-test.mjs`. The test creates a temporary target outside the configured workspace, links to it from the disposable smoke-test directory, then asserts `file_read`, `edit_block`, and `move_file` all reject access through that junction.
- Fresh `npm_test` exited 0 on 2026-10-29 08:16 UTC: 42 core smoke checks, 34 format/config checks, HTTP authentication checks, and 36 URL-security checks. Stable-junction regression now covers eight operations (`file_read`, `edit_block`, `move_file`, `get_file_info`, `list_directory`, `read_multiple_files`, `file_write`, and `create_directory`) and confirms the outside fixture remains unchanged.
- The junction was successfully created on this host, so these assertions ran rather than being skipped. Test fixtures are cleaned in `finally`; no project/user data outside the temporary fixture was modified.
- This proves rejection for a stable junction present before validation; it does not close the concurrent TOCTOU race. Source review confirms that `securePath()` and `noSymlinkAncestors()` are separate path-based checks followed by later path-based filesystem calls (`mkdir`, `stat`/`readFile`, `writeFile`, `rename`). Another path check alone would not close the race; a reliable Windows fix needs handle/reparse-point semantics. No filesystem implementation was changed. Fresh `npm_lint` subsequently passed on 2026-10-29 08:16 UTC (Node `--check` syntax validation only).
- No tunnel restart, process termination, runtime-setting change, or legacy search-session cleanup was performed. Connected runtime activation and public tunnel connectivity remain unverified.

## Native TOCTOU prototype harness review — 2026-10-29
- Read `docs/WINDOWS-FILESYSTEM-TOCTOU-DESIGN.md`, `docs/FILESYSTEM-CONFINEMENT-IMPLEMENTATION-PLAN.md`, `.native-probe/handle-relative-test.cjs`, `.native-probe/handle-relative-race-worker.cjs`, and `.native-probe/handle-relative-probe.c`.
- The isolated native prototype has prior documented passes for synchronized descendant-junction swap and configured-root-chain swap, but remains disconnected from production handlers and is not a production security guarantee.
- New test-harness review found cleanup gaps: child workers are not consistently tracked/awaited if an assertion or timeout fails; the root-chain junction and renamed directory are not comprehensively handled in the outer `finally`; cleanup exceptions are swallowed. The adversarial test must not be promoted into routine unattended execution until these are fixed.
- Updated the TOCTOU design note and filesystem implementation plan with this blocker and cleanup requirements. No native test was executed in this pass, no production filesystem code or dependencies were changed, and no live processes/tunnels/settings/search sessions were touched.

## Native TOCTOU harness cleanup hardening — 2026-10-29
- Updated `.native-probe/handle-relative-test.cjs` to retain references to both child workers outside the main `try`, terminate and await them during `finally`, and report cleanup failures rather than silently swallowing them. Cleanup checks expected junction targets before unlinking and restores renamed `safe` and `root-race\branch` directories when possible. If cleanup fails, the fixture root is deliberately retained rather than recursively removed.
- Updated `package.json` `check` script to run `node --check` on both `.native-probe/handle-relative-test.cjs` and `.native-probe/handle-relative-race-worker.cjs`; this catches syntax errors in the harness that the prior lint command omitted.
- Fresh `npm_lint` passed (exit 0) after the harness and package-script edits. Fresh `npm_test` passed (exit 0): 42 core smoke checks, 34 format/config checks, HTTP auth checks, and 36 URL-security checks. These standard tests do not execute the native adversarial race harness.
- Initial note: the native adversarial test had not been rerun after cleanup changes. Superseded by the execution record below; failure/timeout/junction-denial cleanup remains unverified. Production filesystem handlers remain unchanged and TOCTOU remains open. No live service processes, tunnels, runtime settings, or legacy search sessions were changed.

## Native worker close-tracking correction — 2026-10-29
- Source review identified that the prior cleanup implementation depended on `proc.closed`, which is not a documented public `ChildProcess` property and could cause false cleanup timeouts after a worker had already emitted `close`.
- Updated `.native-probe/handle-relative-test.cjs` to register `close` listeners immediately after spawning both workers, retain closed-state in a `WeakSet`, and use that tracked state in cleanup and fixture-retention checks. This removes reliance on the undocumented property and narrows the close-listener race.
- `npm_lint` passed (exit 0), including `node --check` for both native probe scripts. This is syntax-only validation; at the time of this note the native race harness had not been executed. See the execution record below for the subsequent controlled success-path runs. Production filesystem handlers are unchanged; TOCTOU remains an open acceptance gap. No live processes, tunnels, runtime settings, or legacy search sessions were changed.

## Native TOCTOU harness execution — 2026-10-29
- Ran `node .native-probe/handle-relative-test.cjs` twice through the managed process runner. Both runs exited `0` without timeout and reported `ok: true`.
- Both runs passed the synchronized descendant-ancestor junction swap: the native open/read remained on the held in-root directory after the old path was replaced with a junction to the outside canary. Both also passed the configured-root-chain swap: replacing the next root component with an outside junction caused the native root walk to fail closed.
- Each successful run cleaned up its own fixture; a subsequent workspace listing showed no additional fixture directories created by these runs. Three older `.native-probe/fixture-*` directories were already present; their provenance and link targets were not fully verified, so they were not removed.
- A fresh `npm_test` exited `0`: 42 core smoke checks, 34 format/config checks, HTTP auth checks, and 36 URL-security checks. `npm_lint` also exited `0` and syntax-checked both native scripts.
- Scope limits: this verifies only the current native prototype's synchronized read/open scenarios and the cleanup paths exercised below. The prototype is not connected to production handlers; production filesystem operations remain path-based, so TOCTOU is still an open acceptance gap. Do not add the harness to unattended CI or claim production confinement until broader operation-family semantics are tested.

## Native harness cleanup fault-injection — 2026-10-29
- Added isolated `.native-probe`-only test hooks for deterministic cleanup tests; no production handlers or dependencies changed. The worker can suppress the parent-handle signal, and the harness can use a bounded signal timeout (100–5000 ms, default 5000 ms), inject an assertion failure after the descendant worker synchronizes, or simulate junction-creation denial before the descendant swap.
- Assertion-failure scenario: `RAYA_NATIVE_PROBE_FAULT=assertion-descendant` exited 1 with the injected failure, as expected. The worker was terminated/awaited by `finally`; the subsequent workspace listing showed no new fixture directory.
- Timeout scenario: `RAYA_NATIVE_PROBE_SUPPRESS_SIGNAL=PARENT_HANDLE_OPENED` plus `RAYA_NATIVE_PROBE_SIGNAL_TIMEOUT_MS=250` exited 1 with `race worker did not signal parent-handle open`, as expected. Cleanup terminated/awaited the blocked worker; the subsequent workspace listing showed no new fixture directory.
- Junction-denial scenario: `RAYA_NATIVE_PROBE_FAULT=junction-denial-descendant` exited 0; the harness restored the renamed directory, recorded the descendant swap as skipped, then completed the independent configured-root-chain race. No new fixture directory remained.
- After fault injection, a clean normal harness run exited 0 and passed both synchronized swap scenarios. A fresh `npm_lint` and `npm_test` also exited 0; the latter reports 42 core checks, 34 format/config checks, HTTP auth checks, and 36 URL-security checks.
- Three pre-existing `.native-probe/fixture-*` directories remain untouched because their provenance and junction targets were not fully verified. The fault hooks remain test-only and are not wired into package `test`/CI. These results validate specific cleanup paths, not every OS-level failure. Production TOCTOU remains open; do not claim race-free confinement or integrate the prototype into production handlers yet.

## Operation-family acceptance matrix refresh — 2026-10-29
- Corrected a stale sentence in `docs/WINDOWS-FILESYSTEM-TOCTOU-DESIGN.md` that said the harness had not been run after cleanup changes; it now points to the later runtime evidence and keeps the stated scope limits.
- Expanded `docs/FILESYSTEM-CONFINEMENT-IMPLEMENTATION-PLAN.md` into an explicit matrix separating prototype coverage, production status, and acceptance evidence for read/multi-read/tail, write/edit, directory creation, list/search, metadata, move/rename, and process working directory.
- Re-ran `npm_lint` and `npm_test` after the documentation changes; both exited 0. This is documentation/test consistency only. No production handlers, dependencies, service processes, tunnels, runtime settings, or legacy search sessions were changed.

## Create-new handle-relative primitive design gate — 2026-10-29
- Added a design contract to `docs/WINDOWS-FILESYSTEM-TOCTOU-DESIGN.md` for the next isolated native prototype: create a new file relative to a held parent-directory handle, use `FILE_CREATE` to enforce no-overwrite, write through the returned handle with a 1 MiB cap, and fail closed on path syntax, reparse-point, short-write, verification, or cleanup errors.
- Explicitly separated this contract from implementation: `.native-probe` still provides open/metadata/bounded-read only; no create-new API was added and no production handler was changed.
- Required tests now include collision preserving existing bytes, ancestor rename/swap behavior, outside-canary integrity, write/cleanup failures, timeout handling, and handle-count stability. Before coding, confirm the SDK constants and NTSTATUS behavior on the supported Windows/Node host.
- Fresh `npm_lint` passed (exit 0; Node syntax checks include both native probe scripts). Fresh `npm_test` passed (exit 0): 42 core smoke checks, 34 format/config checks, HTTP auth checks, and 36 URL-security checks. The normal suite does not execute the native adversarial harness or validate a create-new implementation.
- No runtime service, tunnel, process, setting, or legacy search session was changed. These results validate source syntax and existing suites only; create-new remains design-only and production TOCTOU remains open.

## Create-new parent-handle refactor gate — 2026-10-30
- Re-read the native prototype source and implementation plan. The current `openRelative` walks descendant components relative to held handles, but closes each prior directory handle during the walk and returns only the final opened file; it does not expose a validated parent handle for a create operation.
- Updated `docs/FILESYSTEM-CONFINEMENT-IMPLEMENTATION-PLAN.md` to require a reviewed internal walk refactor that can retain/transfer ownership of the parent handle before implementing create-new. This avoids reconstructing a path and reopening the check/use gap.
- Required behavior: final-component-only name validation; `NtCreateFile` relative to the held parent with `FILE_CREATE`; collision preservation; synchronized swap and outside-canary checks; failed-write cleanup; worker timeout handling; and handle-count stability.
- This remains a design/acceptance update only. No native create/write code or production handler was changed. Existing native prototype remains open/metadata/bounded-read only; production TOCTOU remains NOT ACCEPTED.
- Fresh `npm_lint` and `npm_test` passed after the documentation change. They do not exercise the proposed native create-new primitive. No service, tunnel, process, runtime setting, or legacy search session was changed.

## Native harness rerun — 2026-10-30
- Located and inspected `.native-probe/build-handle-relative.cmd`; it initializes the installed Visual Studio 2026 x64 toolchain, compiles the isolated N-API probe, and runs `handle-relative-test.cjs`.
- Executed that existing build-and-test script through the managed process runner. It exited 0; MSVC compiled the native addon successfully and the harness reported `ok: true`.
- The run passed nested handle-relative open; root parser and 100-repeat handle-count checks; bounded read and oversized-read rejection; traversal/missing-target/type rejection; static junction, root-junction, and root-ancestor-junction rejection; synchronized descendant ancestor-swap read staying on the held in-root directory; and synchronized configured-root-chain swap failing closed.
- This is a fresh pass of the existing read/open prototype only. It does not implement or test create-new/write, does not prove production filesystem confinement, and does not close the production TOCTOU gap. No production source, dependencies, service/tunnel processes, runtime settings, or legacy search sessions were changed. The three pre-existing fixture directories were not touched.

## Parent-handle ownership review — 2026-10-30
- Read `.native-probe/handle-relative-probe.c` and `.native-probe/handle-relative-test.cjs` directly. The current descendant walk closes the previous directory handle as each child opens; at completion it retains only the final target handle. There is no returned/retained final parent-directory handle, so adding a write call to the existing routine would not satisfy the held-parent create contract.
- Updated `docs/WINDOWS-FILESYSTEM-TOCTOU-DESIGN.md` with the 2026-10-30 native rerun evidence, the limitation above, and a no-write parent-handle ownership gate. Caller ownership on success, intermediate-handle cleanup on every failure, and one unambiguous close/finalizer path must be proven before create-new work.
- Re-ran `npm_lint`; exit 0. The `npm_test` attempt in this continuation was blocked by the local tool safety layer, so no fresh full-suite result is claimed.
- No native source, production handler, dependency, or service process was changed. Production filesystem confinement remains NOT ACCEPTED as race-free; no create/write capability exists in the prototype.

## Binding phase roadmap and execution policy — 2026-10-30
- User approved the three project principles: every phase must produce a defined deliverable; every phase ends with comprehensive, strict acceptance testing; and documentation remains continuously current with an explicit handoff to the next phase.
- User clarified that implementation should proceed pragmatically without unnecessary strictness/ceremony. This means removing avoidable workflow friction, NOT lowering security, correctness, data-integrity, or phase-acceptance standards.
- Created `docs/PROJECT-ROADMAP.md` as the binding phase sequence and execution policy, covering phases 0–8, dependencies, exit gates, and document responsibilities.
- Created `docs/CURRENT-STATUS.md` as the concise authoritative status snapshot, including latest 2026-10-30 evidence, open blockers, and the exact next action.
- Updated `AGENTS.md` with mandatory phase execution, comprehensive phase-end tests, continuous documentation, blocked-test handling, and handoff requirements.
- Core documentation roles: `CURRENT-STATUS.md` = live state; `PROJECT-ROADMAP.md` = phase sequence and rules; `HANDOFF.md` = chronological evidence and continuation contract. Technical design/operation matrix/parity docs must also be updated when relevant.
- Current phase remains Phase 1 (filesystem confinement), NOT ACCEPTED as race-free. The next authorized technical step is the isolated no-write parent-handle ownership primitive and its lifecycle/race/cleanup tests. Do not add create/write or production integration before that gate passes.
- This documentation update does not claim any phase has newly passed acceptance. No source code, runtime settings, service/tunnel processes, or unrelated workspaces were changed.

## Parent-handle primitive implementation — 2026-10-30
- Added isolated native `openParentRelative(root, relativeParent)`: component-by-component directory walk rooted at the held configured root; final directory HANDLE transfers to a N-API external owner.
- Added `inspectParentHandle` (volume/file identity plus directory/reparse attributes) and idempotent `closeParentHandle`; the external finalizer closes a handle if the caller does not explicitly close it.
- Added `readChildFromParent(parent, childName, maxReadBytes)` for bounded, one-component, handle-relative reads. It compiles, but the harness does not yet exercise it; mark IMPLEMENTED/UNTESTED only.
- Extended `.native-probe/handle-relative-test.cjs` to verify the held directory's file identity remains stable after renaming the directory and installing an outside junction at its old name; explicit close, double-close, inspect-after-close rejection; and stable process handle count across 300 invalid/missing/trailing-path failures plus successful open/close.
- Native build script ran successfully twice after the parent-handle changes; latest run exited 0 and harness returned `ok: true`. The latest harness outcomes include all pre-existing root/parser/read/junction/race checks plus the new parent ownership and handle-count checks.
- Fresh `npm_lint` exited 0. Fresh `npm_test` exited 0: core smoke 42, format/config 34, HTTP unauthorized/authenticated initialization checks, URL security 36.
- Attempt to extend the harness to invoke `readChildFromParent` was blocked by the local safety layer. No alternative edit path or shell workaround was used. The helper remains untested and must not be represented as verified.
- No production handler, package dependency, service/tunnel, runtime setting, or unrelated workspace was changed. The three pre-existing uncertain `.native-probe/fixture-*` directories remain untouched.
- Phase 1 remains IN PROGRESS / NOT ACCEPTED. Production filesystem confinement remains NOT ACCEPTED as race-free.
- Exact next action: add a deterministic harness case that calls `readChildFromParent` after parent directory rename plus outside-junction replacement; prove the returned content is the in-root marker and not the outside marker. Add invalid child-name, cap, directory/reparse, child cleanup, and parent finalizer-path tests. Then rerun native build/harness, lint, and full npm tests. Do not add create/write or production integration before this gate passes.

## Parent-relative child-read acceptance — 2026-10-30
- Added harness coverage for readChildFromParent after the held parent directory was renamed and its old path replaced with an outside junction. The read returned the in-root marker PARENT-IDENTITY (15 bytes); the outside marker OUTSIDE-MARKER remained unchanged.
- Added negative tests for traversal/multi-component child names, missing child, read-cap rejection, directory child, and child junction. The junction was successfully created and rejected on this host.
- Repeated successful reads and missing/cap failures 25 times; process handle count remained stable. Explicit parent close, double-close, inspect-after-close rejection, 300 invalid/missing/trailing-path failures, and identity stability after rename/junction replacement also passed.
- Latest build-handle-relative.cmd exited 0; MSVC compiled the addon and the harness returned ok:true. Outcomes include the parent-relative child read, child reparse rejection, static junction checks, synchronized descendant swap staying in-root, and configured-root-chain swap failing closed.
- Fresh npm_lint exited 0. Fresh npm_test exited 0: 42 core checks, 34 format/config checks, HTTP unauthorized/authenticated initialization checks, and 36 URL-security checks.
- Parent external finalizer is implemented but its fallback close path has not yet been independently proven with deterministic GC/finalization. Explicit close is verified.
- Updated docs/WINDOWS-FILESYSTEM-TOCTOU-DESIGN.md, docs/FILESYSTEM-CONFINEMENT-IMPLEMENTATION-PLAN.md, docs/CURRENT-STATUS.md, and docs/PROJECT-ROADMAP.md to reflect the new evidence and remaining gate.
- No production handler, package dependency, runtime setting, service/tunnel process, or unrelated workspace was changed. Three pre-existing uncertain .native-probe/fixture-* directories remain untouched.
- Phase 1 remains IN PROGRESS / NOT ACCEPTED. Production filesystem confinement remains NOT ACCEPTED as race-free; no create/write capability was added.
- Exact next action: review N-API ownership/lifetime edge cases and broaden the operation-family race/security matrix. Only after this gate passes may a separate no-overwrite create-new experiment be considered; no production integration yet.

## Parent external-finalizer verification — 2026-10-30
- Added a deterministic finalizer check to `.native-probe/handle-relative-test.cjs`, isolated in a disposable child process started with Node `--expose-gc`.
- The child recorded process handle count 164, opened a parent-relative handle (165), dropped the only JS reference, explicitly invoked GC, and observed the external finalizer return the count to 164 on the first collection cycle. The child exited 0.
- The child uses a `finally` cleanup for its temporary directory. The parent harness enforces a 10-second timeout; on timeout it kills and reaps the child before failing.
- Latest `build-handle-relative.cmd` rebuilt the addon with MSVC and ran the full native harness; exit 0, `ok: true`. New outcome confirms N-API external finalizer closed the transferred HANDLE. Existing parent-relative child-read, reparse rejection, cleanup/handle-count, explicit/double-close, static junction, synchronized descendant-swap and configured-root-chain fail-closed checks also passed.
- Fresh `npm_lint` exit 0. Fresh `npm_test` exit 0: 42 core checks, 34 format/config checks, HTTP auth 401/200, and 36 URL-security checks.
- Updated `docs/CURRENT-STATUS.md`, `docs/PROJECT-ROADMAP.md`, `docs/WINDOWS-FILESYSTEM-TOCTOU-DESIGN.md`, and `docs/FILESYSTEM-CONFINEMENT-IMPLEMENTATION-PLAN.md` with the finalizer evidence.
- This verifies the finalizer path on the current Windows/Node 22 x64 host, not every process-abort or environment-shutdown scenario. No create/write primitive, production handler, dependency, runtime setting, service/tunnel, or unrelated workspace was changed.
- Harness review caught and fixed a cleanup-scope issue: the finalizer child now runs inside the outer fixture `try/finally`; timeout kills and reaps the child before failure. Native build/harness, `npm_lint`, and `npm_test` were rerun after this correction and all exited 0.
- Phase 1 remains IN PROGRESS / NOT ACCEPTED; production filesystem confinement remains NOT ACCEPTED as race-free. Next: review N-API ownership/API edge cases and broaden operation-family race tests before considering a separate isolated no-overwrite create-new experiment.

## N-API ownership/API review follow-up — 2026-10-30
- Reinitialized the local workspace and reread the governing `AGENTS.md`, current status, roadmap, native C source, native harness, and filesystem TOCTOU design/implementation plan before continuing.
- Re-ran `build-handle-relative.cmd` through the managed process runner. MSVC x64 build and complete isolated native harness exited 0. The finalizer child-process test, parent-relative child read after rename/outside-junction replacement, child junction rejection, repeated handle-count checks, explicit/double close, static junction checks, synchronized descendant swap, and configured-root-chain fail-closed test all passed.
- Re-ran `npm_lint` (exit 0) and `npm_test` (exit 0): 42 core checks, 34 format/config checks, HTTP unauthorized/authenticated initialize checks, and 36 URL-security checks.
- Source review identified three API/lifecycle items before any create/write work: (1) `_nativeParentHandle` is a writable JS property containing an N-API external, so wrapper mutation can detach the handle and copied externals can alias one shared close state; (2) several intermediate/final child `CloseHandle` results are ignored, so a close failure may not be surfaced; (3) child-name validation does not yet explicitly reject trailing-dot/space aliases or reserved Windows device basenames. These are review findings, not demonstrated path escapes, and no fixes were made in this continuation.
- Updated `docs/WINDOWS-FILESYSTEM-TOCTOU-DESIGN.md`, `docs/CURRENT-STATUS.md`, and `docs/PROJECT-ROADMAP.md` with the review findings and exact next gate. No native source, production handler, package dependency, service/tunnel, runtime setting, or unrelated workspace was changed. Three pre-existing uncertain `.native-probe/fixture-*` directories remain untouched.
- Phase 1 remains IN PROGRESS / NOT ACCEPTED. Production filesystem confinement remains NOT ACCEPTED as race-free. Exact next action: harden or constrain the N-API wrapper ownership contract, audit and test close/error cleanup, and define strict Windows leaf-name validation; only then proceed to an isolated `FILE_CREATE` no-overwrite experiment.

## Follow-up blocked by local safety layer — 2026-10-30
- On the next continuation, reinitialized the workspace and attempted to reread the native C source, harness, and current status before making changes. The local safety layer blocked the read request. No alternate shell/path or other read mechanism was used to bypass the block.
- Used the permitted workspace inventory only. It showed the expected native probe source/build files and four fixture directories: `fixture-44rMi4`, `fixture-D5O24B`, `fixture-xCzR9s`, and `fixture-wVjwIN`. The additional `fixture-wVjwIN` directory has metadata timestamp 2026-10-30 06:18 UTC and zero reported size; its provenance/contents/target are unverified. It was not opened, changed, or removed. Preserve all four until provenance and link targets can be safely established.
- No source or documentation change was made in this blocked continuation; no new code/test result is claimed. The previously recorded successful native harness, lint, and npm tests remain the last verified test evidence.
- Exact next action: when source reads are permitted, inspect the N-API external wrapper, all `CloseHandle` paths, and leaf-name validation; add focused tests and only then consider the isolated create-new experiment. Phase 1 and production race-free confinement remain NOT ACCEPTED.

## N-API ownership and leaf-name hardening — 2026-10-30
- Reinitialized the local workspace and read `AGENTS.md`, native C source, harness, current status, roadmap, design and implementation-plan documents. Source reads were permitted in this continuation.
- Replaced the writable `_nativeParentHandle` property containing an N-API external with object-bound ownership via `napi_wrap`; all parent API lookups now use `napi_unwrap`. The external finalizer remains attached to the object.
- Added harness tests that assign to and delete a legacy-looking property while confirming the wrapped parent still works; copying that property to a plain object cannot alias native ownership.
- Added strict child leaf validation for trailing dot/space, reserved DOS device basenames (CON/PRN/AUX/NUL, CONIN$/CONOUT$, COM1–COM9/LPT1–LPT9 and superscript ¹/²/³ forms), control characters and forbidden Win32 punctuation. Tests include CON .txt and extension variants.
- The successful `readChildFromParent` path now invalidates its local child variable before closing and throws instead of returning success if its final `CloseHandle` call fails.
- Rebuilt with `build-handle-relative.cmd`: MSVC x64 compile succeeded; full native harness exit 0. Outcomes include wrapper mutation/deletion and alias rejection, leaf-name negative cases, finalizer GC, held-parent read after rename/junction replacement, child reparse rejection, handle-count checks, static junctions, synchronized descendant swap and configured-root-chain fail-closed behavior.
- Fresh `npm_lint` exit 0. Fresh `npm_test` exit 0: 42 core checks, 34 format/config checks, HTTP unauthorized/authenticated initialization (401/200), and 36 URL-security checks.
- Close/lifecycle audit remains incomplete. Unchecked `CloseHandle` calls remain in root-chain/intermediate transitions and some failure cleanup paths. N-API finalizer close failures are not observable to the JS caller, and there is no deterministic close-failure injection test. This is an unresolved gate; no claim of full close semantics.
- Updated `docs/WINDOWS-FILESYSTEM-TOCTOU-DESIGN.md`, `docs/FILESYSTEM-CONFINEMENT-IMPLEMENTATION-PLAN.md`, `docs/CURRENT-STATUS.md`, and `docs/PROJECT-ROADMAP.md`.
- No create/write primitive, production handler, dependency, runtime setting, service/tunnel process, or unrelated workspace was changed. Preserve all four uncertain fixture directories (`fixture-44rMi4`, `fixture-D5O24B`, `fixture-xCzR9s`, `fixture-wVjwIN`) untouched.
- Phase 1 remains IN PROGRESS / NOT ACCEPTED. Production filesystem confinement remains NOT ACCEPTED as race-free.
- Exact next action: finish the per-call-site close audit and define observable/fail-closed cleanup semantics without ambiguous double-close/retry; add deterministic fault injection if feasible. Only after that gate passes may a separate isolated `FILE_CREATE` no-overwrite experiment be considered. No production integration.

## Close lifecycle hardening and FILE_CREATE gate decision — 2026-10-30
- Audited all native C close sites. Replaced every direct close call outside the helper with close_handle_once(HANDLE *); source now contains one direct OS CloseHandle(value) call, inside that helper.
- The helper copies the HANDLE, sets the owning slot to INVALID_HANDLE_VALUE before the OS call, increments an interlocked aggregate counter on failure, and never retries. This prevents ambiguous repeated close against a potentially reused numeric handle.
- Updated root-chain and both relative-walk intermediate transitions to abort if releasing the prior directory handle fails. Explicit parent close marks ownership consumed before attempting the close and throws if the helper reports failure. Finalizer and failure cleanup make one best-effort attempt; their failures increment the aggregate counter and do not replace the primary operation error.
- Added isolated-addon test-only one-shot fault injection. The hook closes the actual OS handle and then returns a synthetic failure status (post-close status failure), so it exercises ownership and error paths without leaking a live handle.
- Native harness passed: explicit parent close injection throws, increments failure count once, returns process handle count to baseline, and second close is idempotent; finalizer injection in a disposable --expose-gc child increments the counter and returns handle count to baseline; root-chain intermediate close injection aborts traversal, increments the counter and leaks no handle. Existing held-parent identity, junction replacement, child reparse rejection, invalid leaf names, finalizer GC, race and handle-count tests also passed.
- Native build command build-handle-relative.cmd exited 0 (MSVC x64). npm_lint and npm_test exited 0 earlier in this continuation before a final test-output-label-only edit; rerun them before the next phase boundary. A subsequent native build/harness rerun after adding the intermediate-transition fault test also exited 0.
- The injected failure is deliberately post-close. It does not model every kernel failure mode where handle-table state may be uncertain. Cleanup close failures are best-effort and aggregate-observable; no retries occur. This limitation is documented in the TOCTOU design and implementation plan.
- Updated CURRENT-STATUS.md, PROJECT-ROADMAP.md, WINDOWS-FILESYSTEM-TOCTOU-DESIGN.md, and FILESYSTEM-CONFINEMENT-IMPLEMENTATION-PLAN.md.
- Gate decision: close-lifecycle code review is sufficiently closed to begin a separate isolated no-overwrite FILE_CREATE experiment. Phase 1 remains IN PROGRESS / NOT ACCEPTED; production filesystem confinement remains NOT ACCEPTED as race-free. No production integration.
- Exact next action: rerun npm_lint and npm_test after the final harness label edit, then design the isolated FILE_CREATE experiment. Hold parent HANDLE; validate a single leaf component; prove collision leaves existing bytes unchanged; prove ancestor rename + old-path junction replacement creates under the held parent; verify every success/failure path returns handle count to baseline. Keep production handlers untouched.

## Initial exclusive create experiment evidence — 2026-10-30
- Reran npm_lint and npm_test after the close-fault test label update: both exit 0. Full npm suite: 42 core checks, 34 format/config checks, HTTP unauthorized/authenticated initialization (401/200), and 36 URL-security checks.
- Implemented isolated native-probe API `createChildExclusive(parent, childName)`; no production handlers were changed. It uses the held parent HANDLE as the `RootDirectory`, strict one-component leaf validation, `OBJ_CASE_INSENSITIVE | OBJ_DONT_REPARSE`, and `NtCreateFile` with `FILE_CREATE` (no overwrite/open-existing fallback). It creates a zero-byte regular file and closes its child HANDLE with `close_handle_once`.
- Native build/harness rerun exited 0 (MSVC x64). The harness proves:
  - Existing `collision.txt` rejected; bytes remain exactly `DO-NOT-OVERWRITE`.
  - Collision path does not leak a HANDLE.
  - Trailing-dot and reserved DOS-device names reject.
  - With a held parent HANDLE, rename the parent and install an outside junction at the old path; create through the held HANDLE creates only under the renamed original parent, not the outside target.
  - Successful create returns process HANDLE count to baseline.
  - Prior close-fault injection tests remain passing for explicit owner close, finalizer, and root-chain intermediate transition.
- Updated `CURRENT-STATUS.md`, `PROJECT-ROADMAP.md`, `WINDOWS-FILESYSTEM-TOCTOU-DESIGN.md`, and `FILESYSTEM-CONFINEMENT-IMPLEMENTATION-PLAN.md`.
- Important limitation: this is a first proof, not a complete create operation contract. Remaining tests: concurrent same-name collisions; repeated success/failure handle-count loops; injected post-create close-failure semantics (the file can be created even when close status reports failure); file ID/volume identity readback; unusual Unicode and ADS cases; broader create race coverage.
- No file-content write, overwrite, directory create, rename, delete, production integration, service/tunnel or runtime setting was changed. Four uncertain fixture directories remain untouched.
- Phase 1 remains IN PROGRESS / NOT ACCEPTED; production filesystem confinement remains NOT ACCEPTED as race-free.
- Exact next action: deepen FILE_CREATE acceptance with same-name concurrency, repeated leak loops, post-create close-fault semantics and file identity checks. Then broaden the operation-family race matrix. Do not integrate with production until all Phase 1 gates pass.

## FILE_CREATE acceptance expansion — 2026-10-30
- Continued from the prior handoff. Read `AGENTS.md`, current status, roadmap, native source/harness, and design/implementation-plan docs before changes. The local workspace roots were confirmed.
- Added an eight-process same-leaf concurrency test. The first barrier implementation blocked because synchronous stdin reads prevented reliable readiness signaling. Replaced it with filesystem ready/go/report files; all eight independent Node processes now reach the barrier before release.
- Fixed nondeterministic parent-process HANDLE accounting in the harness. Spawned child-process handles were retained until GC; the harness now uses `--expose-gc`, drops worker references, explicitly collects, and uses report files instead of child stdio pipes. The baseline is also taken after a GC stabilization pass.
- Added 30 repeated create-success/collision pairs, Unicode BMP/supplementary filename creation, ADS-colon/control-character rejection, and injected post-create close-status failure semantics.
- Verified native acceptance: exactly one of eight processes created the shared leaf; seven collided. Thirty repeated success/collision pairs showed no process HANDLE growth. Unicode creation passed; ADS and control names rejected. Injected post-create close-status failure was surfaced and counted with no HANDLE leak, while the already-created zero-byte file remained. This is an ambiguous committed outcome, not rollback.
- The previous timed-out run left the original `.node` output locked. The managed session was force-termination-requested but continued to appear as running; a rebuild to the original filename failed with `LNK1104` because the file was locked. The PowerShell inspection path was disabled, so no attempt was made to bypass the safety layer or kill unidentified Node processes. The old binary was preserved; the build and test were redirected to a separately named acceptance addon `napi_probe_rootchain_acceptance.node`.
- The separately named MSVC x64 build plus full native harness exited 0. The harness reported `ok: true` and passed all 27 outcome groups, including eight-process contention, 30 repeated pairs, Unicode/ADS, post-create close ambiguity, parent identity, finalizer, close-fault, static junction, synchronized descendant swap and configured-root-chain fail-closed checks.
- Fresh `npm_lint` exited 0. Fresh `npm_test` exited 0: 42 core checks, 34 format/config checks, HTTP unauthorized/authenticated initialize checks (401/200), and 36 URL-security checks.
- Updated `CURRENT-STATUS.md`, `PROJECT-ROADMAP.md`, `WINDOWS-FILESYSTEM-TOCTOU-DESIGN.md`, and `FILESYSTEM-CONFINEMENT-IMPLEMENTATION-PLAN.md` with exact results and limitations. No production source/handler, dependency, service, tunnel, runtime setting, or unrelated workspace changed. Four uncertain fixture directories remain untouched.
- Important remaining gap: child file ID/volume identity readback has not been implemented; the existing identity test covers the held parent directory handle only. Additional case-folding/normalization, ADS aliases and parent/leaf race schedules remain.
- Phase 1 remains IN PROGRESS / NOT ACCEPTED. Production filesystem confinement remains NOT ACCEPTED as race-free. No production integration.
- Exact next action: continue with case-insensitive/normalization collision tests, ADS aliases and parent/leaf replacement schedules, then expand operation-family races. Keep prototype isolated and preserve the old locked addon and four uncertain fixtures.

## Created-child identity readback — 2026-10-30
- Added isolated native API `inspectChildFromParent(parent, childName)`. It opens the child relative to the held parent HANDLE with `OBJ_DONT_REPARSE` and `FILE_OPEN_REPARSE_POINT`, then reads `FILE_ID_INFO`, `FILE_ATTRIBUTE_TAG_INFO`, and size from that same HANDLE. It returns the volume serial, 128-bit file ID, size, regular-file flag and reparse flag.
- Harness checks the newly created zero-byte file has a nonzero 128-bit ID, is regular/non-reparse, has the same volume serial as the held parent, and returns stable identical identity on a second handle-relative readback. Missing child, traversal and ADS-colon leaf names are rejected.
- Identity readback runs after the original parent directory was renamed and its old path replaced with an outside junction, so it continues through the held original parent.
- Native MSVC x64 build and full harness exited 0. `npm_lint` and `npm_test` exited 0: 42 core, 34 format/config, HTTP auth/initialize, 36 URL-security checks.
- Added further leaf-edge acceptance: ASCII case-only collision rejects without replacement; ADS colon, `::$DATA`, named-stream `:$DATA`, and control-character names reject. Composed `é` and decomposed `e + combining acute` names were distinct on this NTFS test volume; treat this only as a host observation, not a cross-volume normalization guarantee.
- Added an independent API-level identity cross-check: Node `fs.statSync(path, { bigint: true }).ino` matched the low 64 bits of the native 128-bit FILE_ID_INFO identifier (decoded in Windows little-endian byte order) for the created file on this volume. Additional Unicode/ADS variants and broader parent/leaf race schedules remain.
- Updated CURRENT-STATUS.md, PROJECT-ROADMAP.md, WINDOWS-FILESYSTEM-TOCTOU-DESIGN.md, and FILESYSTEM-CONFINEMENT-IMPLEMENTATION-PLAN.md. No production handler, dependency, service/tunnel, runtime setting or unrelated workspace changed. Four uncertain fixture directories remain untouched.
- Phase 1 remains IN PROGRESS / NOT ACCEPTED. Production filesystem confinement remains NOT ACCEPTED as race-free. No production integration.
- Exact next action: add synchronized parent/leaf replacement and failure-cleanup schedules, then expand the operation-family race matrix.

## Continuation verification — 2026-10-30
- Reinitialized the local MCP workspace and confirmed the configured roots. Read `AGENTS.md`, `CURRENT-STATUS.md`, `PROJECT-ROADMAP.md`, and the relevant handoff context. Attempts to reread the native C source and harness were blocked by the local safety layer in this continuation; the already documented native build script and harness were executed without using an alternate read path. A transient `MCP server is not initialized` response was handled by reinitializing and retrying sequentially.
- Fresh `npm_lint` exited 0. Fresh `npm_test` exited 0: 42 core checks, 34 format/config checks, HTTP unauthorized/authenticated initialize checks (401/200), and 36 URL-security checks.
- Rebuilt and reran `.native-probe\build-handle-relative.cmd` from its required `.native-probe` working directory. MSVC x64 build and complete harness exited 0; `ok: true`, 27 outcome groups. The first invocation from the project root failed because the build script expects its own directory as cwd; no source or artifact was changed by that failed invocation. The correctly scoped rerun passed.
- Exercised the harness's explicit assertion-fault path with `RAYA_NATIVE_PROBE_FAULT=assertion-descendant`. It exited 1 at the deliberate assertion after the descendant worker synchronized. The output contained the original injected assertion and no cleanup AggregateError, indicating the harness `finally` cleanup completed without a reported cleanup failure. This is one targeted failure-cleanup test, not broad cleanup acceptance.
- Immediately rebuilt and reran the unmodified native harness without fault injection; it exited 0 with the same 27 outcome groups.
- The continuation did not add new synchronized parent/leaf replacement schedules or operation-family primitives. Source/document reads for some requested paths were intermittently blocked by the local safety layer; no alternate shell/path was used to bypass a blocked read. No source code or production handler was changed.
- Workspace inventory exposed an additional `.native-probe\fixture-6cUakW` directory beyond the previously documented uncertain fixtures. It was not opened, changed, or removed. Preserve it alongside `fixture-44rMi4`, `fixture-D5O24B`, `fixture-wVjwIN`, and `fixture-xCzR9s` until provenance and link targets can be established safely.
- No dependencies, runtime settings, services, tunnels, credentials, or unrelated workspaces were changed. Phase 1 remains IN PROGRESS / NOT ACCEPTED; production filesystem confinement remains NOT ACCEPTED as race-free.
- Exact next action: add synchronized parent/leaf replacement schedules (including leaf replacement after the held parent is established), test cleanup after each injected failure point and prove fixture restoration/worker reaping, then begin the read/write/mkdir/enumeration/search/metadata/move-rename operation-family race matrix. Keep the native prototype isolated; do not integrate production handlers until the complete Phase 1 gate passes.

## Synchronized held-parent FILE_CREATE race — 2026-10-30

Added a separate isolated acceptance pair under `.native-probe`: `handle-relative-create-race-test.cjs` and `handle-relative-create-race-worker.cjs`. The worker opens the configured in-root parent directory and signals the harness only after the parent HANDLE has been acquired. The harness then renames that directory, installs an outside-root junction at its former path, and releases the worker to call the existing `createChildExclusive` primitive through the held HANDLE.

Verified on the current Windows/Node 22 x64 host:
- The synchronized race exited 0. The zero-byte file was created only in the renamed original directory; it was absent from the outside junction target.
- Both in-root and outside sentinel files retained their original bytes.
- The worker's own HANDLE count increased by exactly one for the parent HANDLE and returned to its pre-open baseline after explicit close.
- A second synchronized run injected a worker failure after parent acquisition and after the same parent-path replacement. The worker exited nonzero as expected, its `finally` closed the held parent HANDLE, and no outside file was created.
- The standalone test's temporary fixture was removed in its `finally` path.

The first draft of this new test incorrectly compared the parent harness's process HANDLE count across spawned-child stdio lifetime and failed (165 vs 175); this was test-accounting noise, not evidence of a native leak. The test was corrected to measure HANDLE ownership inside each worker process, after its stdio stream was initialized. The corrected isolated test passed with both workers returning to their own baselines.

The new files are included in `npm run lint` syntax checking. This is additional evidence for the isolated zero-byte FILE_CREATE primitive only. It does not cover a concurrent leaf-name replacement, content writes, overwrite/publish, directory creation, enumeration/search, metadata, move/rename, or production-handler integration. Phase 1 remains IN PROGRESS / NOT ACCEPTED; production filesystem confinement remains NOT ACCEPTED as race-free.

Exact next action: add a synchronized leaf replacement/collision schedule and cleanup-fault coverage, then expand the isolated operation-family matrix. Keep production handlers and dependencies unchanged.

## Live ChatGPT connector and search-session verification — 2026-10-30
- The current callable ChatGPT registry exposes 45 `mcp__Raya_MCP_Local__*` declarations. The live `get_config` response confirms Windows / Node v22.23.2, six configured roots, `maxSearches=8`, 15-minute search-session expiry behavior, process sessions and format adapters enabled, and arbitrary PowerShell execution disabled.
- A live filename search for the newly added native race test returned the expected path. The response included an `expiresAt` timestamp 15 minutes after creation. `stop_search` returned `removed:true`; after cleanup, `list_searches` returned an empty list. The six content-search sessions created during this inspection were also explicitly stopped; final live search list is empty.
- This confirms representative end-to-end operation of the connected progressive-search lifecycle. It does not mean all 45 tools have been individually exercised.
- Initial parallel diagnostics produced `MCP server is not initialized`. Sequential retries and subsequent individual calls succeeded. Continue using sequential local MCP calls; root cause of the concurrency/lifecycle error is not established.
- `tunnel-client` was visible in the Windows process inventory (PID 58724), but public tunnel connectivity/health was not independently probed in this continuation. No tunnel restart was performed.
- One pre-existing managed build session remains `running` with `timedOut:true` (PID 22608, `build-handle-relative.cmd`, started 2026-10-30 08:44:22Z). Its last output stopped during MSVC linking. It was not terminated because the prior handoff records a locked build artifact and explicitly requires preserving the uncertain process/artifact; do not start another build to the same output name or kill it without renewed identification/approval.
- Historical 2026-10-30/31 checkpoint note: `local-mcp-bridge` was not yet a Git repository. Superseded by the private GitHub repository bootstrap on 2026-11-01; current branch is `main` with remote `origin`.

## Synchronized leaf-race acceptance expansion — 2026-10-30

Extended the isolated standalone harness `.native-probe\handle-relative-create-race-test.cjs` and worker with two additional deterministic schedules. Each worker acquires the parent directory HANDLE and signals readiness before the harness mutates the leaf name and releases it:

- **Regular-file leaf insertion:** the harness writes a temporary sentinel file and atomically renames it to the requested leaf after parent-HANDLE acquisition. `createChildExclusive` returns the expected FILE_CREATE collision; the installed leaf bytes remain exactly `LEAF-CANARY-MUST-SURVIVE`, and no outside file appears.
- **Leaf junction insertion:** the harness inserts an outside-root junction at the requested leaf after parent-HANDLE acquisition. `createChildExclusive` fails on collision without following the junction; no file appears in the outside target and the outside sentinel remains unchanged.

Both worker reports assert that acquiring the parent adds exactly one HANDLE and explicit close returns the worker's process HANDLE count to its pre-open baseline. Worker timeout/error paths now terminate and reap the worker before fixture cleanup; the fixture cleanup verifies expected junction targets before removing them. The standalone harness exited 0 with four outcomes: parent-path swap, injected post-open failure cleanup, regular-file leaf collision, and leaf-junction collision. No temporary fixture remained.

The first implementation of the test's parent-process HANDLE accounting was intentionally rejected after it counted Node child/stdio handles (not the native parent HANDLE); final assertions are made inside each worker process and pass. Fresh `npm_lint` exited 0 (including syntax checks for both new scripts). Fresh `npm_test` exited 0: 42 core checks, 34 format/config checks, HTTP auth/initialize 401/200, and 36 URL-security checks. Note: `npm_test` does not execute this standalone native test; it was run separately against the existing acceptance addon. No native C source, production handler, dependency, runtime setting, service, or tunnel was changed.

This remains isolated evidence for zero-byte `FILE_CREATE` only. It does not establish content-write, overwrite/publish, directory-create, enumeration/search, metadata, or move/rename confinement. Phase 1 remains IN PROGRESS / NOT ACCEPTED as race-free.

Exact next action: broaden the isolated operation-family race matrix, beginning with read/multi-read/tail and directory creation; add cleanup/fault schedules for each family. Keep all production handlers unchanged until the complete Phase 1 gate is accepted.

## Synchronized held-parent child-read race — 2026-10-30

Extended the same isolated worker/harness to exercise `readChildFromParent` under synchronized leaf mutation:

- **In-root leaf insertion:** after the worker acquires its parent HANDLE, the harness atomically renames a file containing `READ-IN-ROOT-CANARY` into the requested leaf. The native helper returns exactly those bytes and the expected size; the worker's parent HANDLE count returns to baseline after close.
- **Outside leaf junction insertion:** after parent-HANDLE acquisition, the harness inserts a junction at the requested leaf pointing to an outside directory containing `READ-OUTSIDE-SECRET`. The native helper rejects the reparse point; the worker receives no outside bytes, the outside canary remains unchanged, and its HANDLE count returns to baseline.

The standalone harness now exits 0 with six outcome groups: parent-path replacement for FILE_CREATE; injected post-open worker failure cleanup; regular-file leaf collision; leaf-junction collision; handle-relative read of an inserted in-root leaf; and rejection of a leaf junction during handle-relative read. All worker-local HANDLE accounting passes and no temporary fixture remains. Fresh `npm_lint` and `npm_test` both exited 0: 42 core checks, 34 format/config checks, HTTP auth/initialize 401/200, and 36 URL-security checks. The standalone native harness remains separate from `npm_test` and uses the existing acceptance addon; no native C source or production handler was changed.

This adds evidence for the isolated single-child read helper only. It does not verify production `file_read`, multi-read, tail, directory enumeration, or search under concurrent replacement. Phase 1 remains IN PROGRESS / NOT ACCEPTED.

Exact next action: extend handle-relative read coverage to multi-read/tail semantics and add a handle-relative directory-creation primitive/test; then continue enumeration/search, metadata, write/edit, and move/rename families with cleanup/fault schedules. Keep production handlers unchanged.

## Isolated handle-relative directory creation — 2026-10-30

Added a new isolated native API, `createDirectoryChildExclusive(parent, childName)`, in the separate source copy `.native-probe\handle-relative-probe-phase1-dircreate.c`. It reuses the validated single-leaf policy and held parent HANDLE, calls `NtCreateFile` with `FILE_CREATE`, `FILE_DIRECTORY_FILE`, `FILE_OPEN_REPARSE_POINT`, and `OBJ_DONT_REPARSE`, verifies the created object is a directory and not a reparse point, and closes the returned HANDLE through the consume-once helper. The original native C source and production handlers were not changed.

A separate MSVC x64 build script `build-raya-phase1-dircreate.cmd` produced `build\Release\napi_probe_raya_phase1_dircreate.node` (164,352 bytes; build exit 0). This unique source/object/library/addon naming avoids the old timed-out build's locked artifact. The standalone test `.native-probe\handle-relative-dircreate-race-test.cjs` exited 0 with four outcome groups:
- Parent directory renamed and old path replaced with an outside junction after the worker acquired its HANDLE; the new directory was created only beneath the renamed original parent.
- Existing directory collision returned the expected failure and preserved its marker file.
- Outside-root junction inserted at the new directory's leaf caused a collision without following or changing the outside target.
- Injected post-create close-status failure was surfaced and counted; the directory remained committed (ambiguous outcome), and the worker's parent HANDLE returned to baseline.

Every worker report verified exactly one additional HANDLE while the parent was open and return to the pre-open count after close. Fresh `npm_lint` exited 0 and includes syntax checks for the new test/worker. Fresh `npm_test` exited 0: 42 core checks, 34 format/config checks, HTTP auth/initialize 401/200, and 36 URL-security checks. The native directory test is deliberately separate from `npm_test`; run it with `node --expose-gc handle-relative-dircreate-race-test.cjs` from `.native-probe` after building with `build-raya-phase1-dircreate.cmd`. A convenience script `npm run test:native-dircreate-race` is available from the project root once the addon has been built. The existing file create/read harness is available as `npm run test:native-create-race`.

This is still an isolated prototype and does not establish production mkdir safety or integration. It does not cover multi-component recursive directory creation, directory-handle transfer/descendant operations, concurrent enumeration, or cross-operation cleanup. Phase 1 remains IN PROGRESS / NOT ACCEPTED as race-free.

Exact next action: extend the read primitive to multi-read/tail and directory-handle/descendant operations, then cover list/search, metadata, write/edit, and move/rename with equivalent race and failure-cleanup schedules. Keep production handlers unchanged.

## Native race command verification — 2026-10-30

Verified both root-level convenience scripts after adding them to `package.json`:
- `npm run test:native-create-race`: exit 0; six outcomes covering parent/leaf create races, child-read leaf insertion/reparse rejection, and worker cleanup.
- `npm run test:native-dircreate-race`: exit 0; four outcomes covering parent-path replacement, existing-directory collision, leaf-junction collision, and post-create close-status ambiguity.

Both scripts use `--expose-gc` and run separate standalone harnesses. Neither is included in the default `npm_test` chain; their syntax is included in `npm_lint`. The directory-create test requires the separate addon built by `.native-probe\build-raya-phase1-dircreate.cmd`. Both test runs exited 0 and their fixture directories were cleaned.

## Isolated bounded tail-read and multi-read family — 2026-10-30

Added a separate native source copy `.native-probe\handle-relative-probe-phase1-tail.c` and unique MSVC x64 build script `.native-probe\build-raya-phase1-tail.cmd`. The new `readTailChildFromParent(parent, childName, tailBytes)` opens exactly one safe leaf relative to the held parent HANDLE, rejects reparse points/directories, caps the returned tail to 1 MiB, seeks to `fileSize - min(fileSize, tailBytes)`, reads the exact bounded byte count, and returns `content`, total `size`, `offset`, and `bytesRead`. The tail open uses `FILE_SHARE_READ` only (denying concurrent write/delete sharing while the handle is held) and verifies the file size remains stable across the read. Child HANDLE ownership is consumed immediately after the read and before N-API result construction.

Added isolated worker/harness `.native-probe\handle-relative-read-family-worker.cjs` / `handle-relative-read-family-test.cjs`. It covers:
- A file inserted only after the worker acquired its parent HANDLE; bounded tail read returns exact final five bytes, total file size, offset, and byte count.
- An outside-root junction inserted at the tail leaf after parent-HANDLE acquisition; tail read rejects it and does not expose outside bytes.
- A multi-read wrapper that invokes the native handle-relative child-read primitive sequentially for two files plus one missing file; per-file success/error results remain isolated.
- A multi-read wrapper with an outside-root junction in the middle item; only that item errors and no outside bytes are returned.

The native multi-read behavior is currently an isolated JavaScript wrapper over the single-child native primitive, not a native bulk API and not production `file_read_multiple` integration. The test explicitly re-baselines HANDLE accounting after the worker's stdin synchronization because Node lazily initializes a pipe HANDLE on that first synchronous read; operation HANDLE count is checked against that synchronized baseline, then the held parent HANDLE is checked separately. This avoids a false-positive one-HANDLE delta while still asserting child and parent ownership cleanup.

Unique MSVC x64 build exited 0. Standalone `npm run test:native-read-family-race` exited 0 with four outcome groups. Fresh `npm_lint` and `npm_test` both exited 0: 42 core checks, 34 format/config checks, authenticated HTTP initialize 200 / unauthorized blocked, and 36 URL-security checks. The standalone native test is separate from default `npm_test`; its test/worker syntax is included in `npm_lint`. No production C source, handler, dependency, runtime setting, service, tunnel, or credential was changed.

Limitations: tail stability is protected against ordinary concurrent writers/deleters by the restrictive share mode and checked by stable size; this does not claim a fully transactional snapshot against kernel/filesystem-level mutation. Multi-read is sequential and single-component only. Neither operation is wired into production. Phase 1 remains IN PROGRESS / NOT ACCEPTED as race-free.

Exact next action: implement and test safe handle-relative directory open/descendant traversal and enumeration primitives, then bind production-equivalent list/search and metadata behavior to held handles. Continue write/edit and move/rename only after their own same-handle and failure-cleanup designs are independently tested. Keep production handlers unchanged.

## 2026-10-30 directory-walk verification update

The isolated directory-walk native addon now has a persistent harness: `.native-probe/handle-relative-dirwalk-test.cjs`, invoked with `npm run test:native-dirwalk-race`. The native source was corrected so enumeration never silently drops records when the OS returns more entries than `maxEntries`: it validates the full returned record chain and throws an explicit consumed-page error; reopening the directory handle restarts enumeration. Filename lengths are checked against record boundaries.

Verified: nested handle-relative directory opens; enumeration of expected files; intermediate-component junction replacement after parent-handle acquisition is blocked; outside fixture remains unchanged; a junction entry is reported as reparse metadata but not traversed; over-cap pages fail explicitly and reopen returns the complete expected set; HANDLE count returns to baseline. MSVC x64 build exit 0/no warnings, native harness exit 0/seven checks, fresh npm_lint exit 0, fresh npm_test exit 0 (42 core, 34 format/config, HTTP auth 401/200, 36 URL-security checks).

Limitations: one OS-provided 64-KiB page per call; no explicit continuation token/restart API. On overflow the enumeration cursor has advanced; callers must reopen the directory handle to restart. These remain isolated prototypes; no production handler was changed and Phase 1 remains IN PROGRESS / NOT ACCEPTED.

## 2026-10-30 enumeration pagination hardening

The isolated API now supports `enumerateDirectoryPage(directoryHandle, maxEntries, restart?)`: repeated calls continue from the current handle cursor; `restart=true` restarts on the same handle; `ERROR_NO_MORE_FILES` returns explicit `done=true` with an empty entry list. Entry cap is 1..1024 and overflow fails explicitly without silently truncating. The persistent test creates 1,000 extra files and verifies all 1,002 entries across multiple 64-KiB pages exactly once, plus reparse-entry reporting without traversal, intermediate junction replacement rejection, over-cap failure, same-handle restart, end-of-directory, and HANDLE cleanup. Build exit 0/no warnings; native test eight checks pass; npm_lint and npm_test pass (42 core, 34 format/config, HTTP 401/200, 36 URL-security).

Still an isolated prototype; Production handlers unchanged. Pagination is now exercised but full filesystem adversarial/integration acceptance remains outstanding. Phase 1 remains IN PROGRESS / NOT ACCEPTED.

## 2026-10-30 final directory-enumeration pagination verification

The API now exposes `enumerateDirectoryPage(handle, maxEntries, restart?)`. A normal call continues from the directory HANDLE's current cursor; `restart=true` uses `FileIdBothDirectoryRestartInfo` to restart on that same handle; `ERROR_NO_MORE_FILES` becomes `{entries: [], pageRead: false, done: true}`. The maximum requested entry cap is 1..1024. If the OS page contains more than the requested cap, the function validates the full returned record chain and fails explicitly rather than dropping entries; the caller can restart on the same handle with a larger cap.

The persistent harness creates 1,000 additional files and verifies 1,002 entries across multiple 64-KiB pages with no omissions or duplicates. It also verifies junction metadata without traversal, a synchronized intermediate junction replacement is blocked, over-cap failure, same-handle restart, explicit end-of-directory, and HANDLE count returns to baseline. MSVC x64 build exit 0/no warnings; all four standalone native suites pass in one chained run (file create/read, directory create, tail/multi-read, directory walk); native directory-walk suite passes eight checks. Latest npm_lint and npm_test both pass (42 core, 34 format/config, HTTP 401/200, 36 URL-security).

These remain isolated native prototypes; no production handler was modified. Directory traversal/enumeration is not yet integrated with production list/search/metadata behavior. Phase 1 remains IN PROGRESS / NOT ACCEPTED.

## Handle-relative metadata primitive — 2026-10-30

Added isolated native export `inspectEntryMetadata(parentHandle, childName)`. It opens one validated leaf relative to the held parent HANDLE using `FILE_OPEN_REPARSE_POINT` and `OBJ_DONT_REPARSE`, reads `FILE_ID_INFO`, `FILE_STANDARD_INFO`, `FILE_BASIC_INFO`, and `FILE_ATTRIBUTE_TAG_INFO`, then closes the child HANDLE before constructing the JS result. It returns file ID/volume serial, size and allocation size as decimal strings, link count, directory/delete-pending flags, attributes, reparse flag, and NT 100-ns timestamp values as strings. A leaf junction is opened as the reparse object itself and reported as reparse metadata; it is not followed.

Persistent harness now additionally verifies regular-file metadata, directory metadata, and junction metadata. Latest MSVC x64 build exit 0/no warnings. Latest directory-walk suite passes ten checks; all four isolated native suites pass in one chained run. Latest npm_lint and npm_test both exit 0 (42 core, 34 format/config, HTTP 401/200, 36 URL-security). This primitive is isolated and not integrated into production metadata/list/search handlers. Phase 1 remains IN PROGRESS / NOT ACCEPTED.

## Recursive handle-relative list/search semantics — 2026-10-30

Extended the isolated harness with a recursive traversal/search wrapper built only from the new handle-relative primitives. It enumerates pages from each held directory HANDLE, obtains metadata relative to that HANDLE, opens only entries marked as directories and not reparse points, and reads bounded file contents relative to the same held parent. The wrapper uses relative names only for returned display paths; it does not use constructed paths for filesystem access. The fixture includes a nested in-root match and an outside-root match reachable only through a junction. Verified search returns only `sub/inner/nested/needle.txt`, reports the junction as metadata, and never traverses it or returns the outside-root match. It enforces test caps of depth 8, 5,000 entries, and 1 MiB per file.

The directory-walk suite now passes 11 checks. All four native suites pass in one chained run. Latest npm_lint and npm_test both pass (42 core, 34 format/config, HTTP 401/200, 36 URL-security). This is a test-only wrapper, not production `list_directory` or `search` integration. Phase 1 remains IN PROGRESS / NOT ACCEPTED.

## Resilient list/search harness failure isolation — 2026-10-30

Extended `.native-probe\\handle-relative-dirwalk-test.cjs` with a second, explicitly test-only traversal wrapper that separates per-entry failures from traversal-wide failures. It records metadata/open/read errors against the affected relative display path and continues with other entries; it does not use display paths for filesystem access. A synchronized test renames an enumerated in-root file immediately before metadata inspection: that entry produces an isolated error while the nested in-root search hit is still returned and the file is restored in cleanup. Added empty-directory coverage and explicit depth/total-entry budget assertions. The wrapper also has a per-file byte cap and a pattern-based match list; it remains a test harness, not production code.

The directory-walk harness exits 0 and now reports 15 checks, including synchronized per-entry metadata failure isolation, empty-directory traversal, depth/entry limits, rejection of enumeration on a closed directory HANDLE, and conversion of a closed-handle page failure into a directory-scoped error without leaking handles. Re-ran all four isolated native suites in one chain; each passed. Re-ran `npm test`; exit 0 with 42 core checks, 34 format/config checks, HTTP unauthorized/authorized initialize 401/200, and 36 URL-security checks. `npm_lint` also exits 0. No production handler, native production source, dependency, runtime setting, service, tunnel, or credential was changed; fixture cleanup and HANDLE baseline assertions passed.

## Search-session lifecycle and cooperative cancellation prototype — 2026-10-30

Extended the isolated handle-relative traversal harness with cooperative cancellation checks at entry boundaries. Cancellation propagates through recursive descent and returns through each directory's `finally` close path; the test asserts traversal stops at the configured check boundary and the process HANDLE count returns to baseline. Added a small in-memory search-session model in the test harness to exercise page cursor advancement, stable next-page behavior, session metadata, bounded session capacity with oldest-session eviction, explicit stop, and TTL expiry using an injected clock. These tests validate lifecycle semantics only; they do not implement or replace the production search session store.

The directory-walk suite now passes 22 checks. Added direct native API argument-validation coverage for zero and over-limit page sizes, a non-boolean restart argument, and unsafe child names; each is rejected before filesystem traversal. The previous mid-pagination held-HANDLE closure and independent `failNextDirectoryPageForTest()` schedules remain passing, each recording a directory-scoped error and returning process HANDLE count to baseline. These hooks and checks exist only in the isolated native-probe harness.

Re-ran the complete chain on 2026-10-30: all four isolated native suites passed; `npm test` exited 0 with 42 core checks, 34 format/config checks, HTTP unauthorized/authorized initialize 401/200, and 36 URL-security checks; `npm_lint` exited 0. The 22-check directory-walk harness and all new recursive behavior remain test-only. Remaining gaps: Windows ACL/permission-denied schedules and production-equivalent integration tests. No production handler or native production source was changed. Phase 1 remains IN PROGRESS / NOT ACCEPTED.

## 2026-10-31 — root HANDLE API and read-only adapter harness

Added the isolated native source/build target `.native-probe/handle-relative-probe-phase1-rootapi.c` and `build-raya-phase1-rootapi.cmd`. Its new `openWorkspaceRoot(rootPath)` export returns an opaque root HANDLE owner, allowing root-level child access. Root and parent path components now use the strict Windows filename validator. The API remains test-only and accepts a path string; any future adapter must resolve that path from configured `ROOTS`, never from caller authority.

The root API harness passed 10 checks, including root-level read/metadata, nested reads, unsafe component rejection, root-directory rename followed by outside-junction replacement while the held root HANDLE continued to return original bytes, and HANDLE count baseline. The native x64 build exited 0.

Added `.native-probe/handle-relative-readonly-adapter-test.cjs`, a JS-only comparison harness. It passed 9 checks covering allowlist root selection, root-level/nested reads, Node-compatible UTF-8 decoding including invalid bytes, the 256-KiB cap, root/file/directory metadata, ordinary file size and creation/modification timestamp parity, read-only mapping on the fixture, outside-root rejection, reparse fail-closed behavior, and HANDLE cleanup. Reparse-point metadata is intentionally rejected until Windows reparse tags can be mapped to Node's symlink semantics without conflating junctions and other reparse types.

All six isolated native suites (the four pre-existing race suites, root API, and read-only adapter comparison) were chained after the final native metadata build and exited 0. Full `npm test` passed (42 core, 34 format/config, HTTP 401/200, 36 URL-security); `npm lint` passed with both new harnesses in the syntax chain. No Production handler, native production source, dependency, runtime setting, root allowlist, or permissions changed. Reparse tag/size/timestamp/readonly parity for mount-point and symlink tags, plus adapter root/parent replacement and cleanup schedules, now pass in isolated tests. Next: implement explicit native-to-public error-category mapping and safe access-denied fault coverage; resolve configured rootId binding and request-scoped HANDLE lifecycle. Phase 1 remains IN PROGRESS / NOT ACCEPTED.

## Reparse-tag parity and adapter error probes — 2026-10-31

Added `.native-probe/reparse-parity-probe.cjs` and the `test:native-reparse-parity` package script. Runtime fixtures successfully created a directory junction, directory symlink, and file symlink on this host. The native metadata tags matched the Windows definitions exactly: junction `0xA0000003` (`IO_REPARSE_TAG_MOUNT_POINT`); both symlinks `0xA000000C` (`IO_REPARSE_TAG_SYMLINK`). Node `lstat().isSymbolicLink()` returned true for all three and `lstat().isDirectory()` returned false. Native metadata correctly marked all three as reparse points, but its directory attribute was true for directory junction/symlink objects.

A material parity gap was measured: native `FILE_STANDARD_INFO` reported size `0` for all three reparse objects, while Node `lstat().size` reported 66 bytes for the directory links and 77 bytes for the file symlink in this fixture. Therefore tag-based type mapping alone is insufficient to reproduce `get_file_info`; reparse metadata remains fail-closed in the adapter until size/timestamp/mode semantics are resolved without following the target. The adapter must not copy the native `isDirectory` bit into Node's public type for reparse entries.

Extended the read-only adapter harness with missing-leaf, missing-parent, and unavailable configured-root failure checks; each fails closed and returns the process HANDLE count to baseline. Permission-denied behavior is still untested because no safe ACL fixture or approved injected access-denied path is available. No ACL changes were made.

Verification on 2026-10-31: `npm lint` passed; `npm test` passed (42 core, 34 format/config, HTTP unauthorized/authorized 401/200, 36 URL-security); all six prior native suites passed individually, and the new reparse parity suite passed. The read-only adapter comparison now includes the additional missing-path/root checks. A direct `npm` executable launch through the managed-process tool returned `spawn npm ENOENT`; the predefined local lint/test checks succeeded and are the authoritative full-suite evidence. No Production handler, native production source, configured root, dependency, runtime setting, service, tunnel, or permission changed. Phase 1 remains IN PROGRESS / NOT ACCEPTED.

## Reparse metadata mapping and adapter race verification — 2026-10-31 (supersedes earlier reparse-size blocker)

Extended the isolated root API native metadata probe to read reparse data from the held reparse HANDLE with `FSCTL_GET_REPARSE_POINT`, validate the reparse header/name bounds, convert the print name to UTF-8, and derive Node-compatible logical size. `FILE_STANDARD_INFO.EndOfFile` and `GetFileInformationByHandle` both return zero for these reparse objects; the Node-compatible size is instead the UTF-8 byte length of the stored print name after removing the Windows extended-path `\\?\` prefix where present. This parsing is limited to the known mount-point and symlink tags; other reparse tags remain unsupported/fail-closed.

Added a durable parity harness for five fixture types: directory junction (`0xA0000003`), absolute directory symlink, absolute file symlink, relative file symlink, and Unicode directory symlink. All five matched Node `lstat` for `isSymbolicLink`, public type semantics (symlink, not directory), size, creation/modification/access timestamps (within 1 ms), and readonly mapping. Native directory attributes remain true for directory reparse objects; the JS adapter correctly maps recognized reparse tags to public `type: symlink` and does not reuse the native directory bit for public type.

Updated the JS-only read-only adapter harness to map only `IO_REPARSE_TAG_MOUNT_POINT` and `IO_REPARSE_TAG_SYMLINK` to Node's symlink metadata contract, using the validated native reparse logical size. Unsupported reparse tags fail closed. File reads through a reparse point still fail closed; metadata reads inspect the link object itself and do not follow its target. Junction and symlink canaries outside the root remain unchanged.

Extended adapter fault/race schedules: injected exceptions immediately after root HANDLE acquisition and parent HANDLE acquisition both release all acquired HANDLEs; a root directory rename followed by outside-junction replacement still reads the original in-root file through the held root HANDLE; a parent directory rename followed by outside-junction replacement still reads the original in-root file through the held parent HANDLE. Process HANDLE count returns to baseline after all success and failure cases.

Build and verification on 2026-10-31: root API MSVC x64 build exited 0 with no warnings. All seven isolated native harnesses passed individually (create race, directory-create race, read-family race, directory-walk race, root API, read-only adapter, reparse parity). `npm lint` passed; `npm test` passed (42 core, 34 format/config, HTTP unauthorized/authorized 401/200, 36 URL-security).

Remaining blockers: Production error-category parity is not implemented; missing-path tests prove fail-closed cleanup but do not establish exact not-found/permission distinctions. Permission-denied/ACL behavior remains untested and no ACL changes were made. Unknown reparse tags remain unsupported. The adapter still uses a test-only configured-root array and is not wired to MCP registration or Production `ROOTS` root identity. No Production handler, native production source, configured root, dependency, runtime setting, service, tunnel, or permission changed. Phase 1 remains IN PROGRESS / NOT ACCEPTED.

## Native error categories — 2026-10-31

Added a test-only NTSTATUS classification layer to `.native-probe/handle-relative-probe-phase1-rootapi.c` and exposed it as `classifyNtStatusForTest`. The classifier distinguishes `not_found`, `access_denied`, `already_exists`, `invalid_name`, `is_directory`, `not_directory`, `reparse_blocked`, `sharing_violation`, `storage_full`, and `resource_exhausted`; unknown statuses remain `io_error`. The ten native NTSTATUS open-failure formatting sites now include the stable category prefix alongside the raw NTSTATUS for diagnostics. This is still an isolated probe API, not the Production MCP error contract.

Added `.native-probe/native-error-map-test.cjs` and `test:native-error-map`; 17 status/argument cases passed. The read-only adapter harness now asserts real `not_found` categories for missing leaf, missing parent and missing configured root, and `is_directory` when a directory is passed to the file reader. These real operations also preserve HANDLE cleanup. `access_denied` now also has a one-shot native child-open fault-injection test; collision now has a live FILE_CREATE test, invalid-name has an actual unsafe-leaf test, and reparse-blocked remains a classifier-vector test. This does not prove live ACL behavior. No ACL was modified; permission-denied ACL acceptance remains open.

Latest verification after the native error classifier and parser-bound checks: isolated MSVC x64 root API build exited 0; all eight native harnesses passed (create race, directory-create race, read-family race, directory-walk race, root API, read-only adapter, reparse parity, native error map); `npm lint` passed including the new harness syntax check; `npm test` passed (42 core, 34 format/config, HTTP unauthorized/authorized initialize 401/200, 36 URL-security).

Remaining gates: real access-denied/ACL test without bypassing safety controls; live collision and other status-path mapping assertions where practical; rootId-to-configured-`ROOTS` binding; request-scoped HANDLE lifecycle; production-equivalent integration for each filesystem operation family; write/replace/move transaction semantics; and acceptance review. No Production handler, native production source, configured root, dependency, runtime setting, service, tunnel or permission changed. Phase 1 remains IN PROGRESS / NOT ACCEPTED.

## Access-denied fault injection — 2026-10-31

Extended the isolated native probe with a one-shot `failNextChildOpenStatusForTest` injector scoped to the handle-relative child-read open. The injected `STATUS_ACCESS_DENIED` follows the same native NTSTATUS error path and is emitted as `access_denied`; the read-only adapter harness confirms the error is distinct and all root/parent HANDLEs are closed afterward. This exercises the category path without changing Windows ACLs or creating a permission-denied ACE. It is deterministic fault injection, not a live ACL/authorization test.

The same adapter harness now verifies real `not_found` for missing leaf, missing parent and unavailable configured root, and real `is_directory` for a directory passed to the file reader. The native status classifier vectors cover known status families and generic fallback; the native error harness now has 18 total checks including a real collision. The access-denied case is no longer classifier-only, but real ACL behavior remains unverified.

Rebuilt the isolated root API addon with MSVC x64 (exit 0). After this change all eight native suites passed again; `npm lint` and `npm test` both passed. No Production handler, native production source, dependency, runtime setting, root allowlist, service, tunnel or ACL changed. Phase 1 remains IN PROGRESS / NOT ACCEPTED.

## Live collision, invalid-name and close-failure categories — 2026-10-31

Extended the native error harness to exercise a real `FILE_CREATE` collision against an existing file. The OS-returned NTSTATUS is surfaced as `already_exists`; the original file bytes remain unchanged and process HANDLE accounting returns to baseline. The adapter harness now exercises an actual unsafe leaf (`bad:name`) and receives `invalid_name`; missing leaf/parent/root still produce `not_found`; a directory passed to the file reader produces `is_directory`.

Normalized close failures with the `close_failure` category prefix. A deterministic `failNextCloseForTest` is armed only after the root HANDLE has been acquired, so the injected failure is consumed by the child file HANDLE close rather than a root-chain transition. The adapter observes `close_failure` and still closes the remaining parent/root HANDLEs. This models a post-close failure status; it does not model every possible kernel close failure.

The native error harness now passes 18 checks, including the real collision case. The adapter harness now covers real not-found, invalid-name, is-directory, live injected access-denied, and injected close-failure categories with HANDLE cleanup. Access-denied remains a native fault injection, not a live ACL test; no ACL changes were made.

Rebuilt the isolated root API addon with MSVC x64 (exit 0). All eight native suites passed again; `npm lint` passed; `npm test` passed (42 core, 34 format/config, HTTP 401/200, 36 URL-security). No Production handler, native production source, configured root, dependency, runtime setting, service, tunnel or permission changed. Phase 1 remains IN PROGRESS / NOT ACCEPTED.

## RootId contract prototype — 2026-10-31

Added a test-only server-owned root registry model in `.native-probe/handle-relative-readonly-adapter-test.cjs` and a standalone deterministic contract test in `.native-probe/rootid-contract-test.cjs`. The model assigns opaque IDs to configured roots; a request selects a root by ID and supplies only a relative path. It rejects unknown IDs, caller-supplied absolute/drive/UNC paths, traversal components, duplicate configured roots, and nested/overlapping roots that would make root selection ambiguous. The standalone contract test passed 12 assertions. The native read-only adapter harness was rerun after these changes and passed, including its existing HANDLE cleanup and root/parent replacement schedules. `npm lint` passed after correcting the test file to CommonJS; `npm test` passed (42 core, 34 format/config, HTTP 401/200, 36 URL-security).

This is strictly a test model: no production MCP tool schema or handler now accepts rootId, and no Production `ROOTS` mapping was changed. A material unresolved issue is configured-root identity across rename/replacement: the model retains the configured path string, but it does not pin or verify the underlying directory identity across requests. The native root opener still receives a path at request time. Root replacement acceptance therefore remains open. Request-scoped HANDLE lifecycle/concurrency isolation also remains open; the existing adapter uses synchronous try/finally and does not yet establish async request lifecycle semantics. No Production handler, native production source, dependency, configured root, runtime setting, permission, service, or tunnel changed. Phase 1 remains IN PROGRESS / NOT ACCEPTED; Production integration remains NO-GO.

Exact next action: design and test an async-safe request scope that owns one root HANDLE and its parent HANDLE chain per request, closes in reverse order on success/error/cancellation, proves concurrent requests never share handles, and rejects root identity replacement. Keep it isolated from Production until all gates pass.

## Async request-scoped HANDLE lifecycle prototype — 2026-10-31

Added isolated .native-probe/request-scope-lifecycle-test.cjs and the test:native-request-scope package script; the file is included in npm run check. Its test-only withRequestScope opens a fresh root HANDLE and any required parent HANDLEs for each invocation, holds them across an awaited callback, and closes owned handles in reverse order in finally. The callback receives a request-local frozen scope; no HANDLE or scope is stored in a shared registry.

The 12-check lifecycle harness passed twice in its final form. It verifies two overlapping requests receive distinct root and parent owner objects; completing request B closes B's owners while A's remain usable; successful completion closes A's owners; callback rejection closes the owners; cooperative cancellation observed after the callback resumes rejects with AbortError and closes owners; cancellation before acquisition opens none; and a root renamed/replaced with an outside junction during an awaited request remains bound to the already-open root HANDLE and reads the original content, not the replacement target. It checks closed owners by attempting native inspection after close. The existing read-only adapter, rootId contract harness, npm lint, and npm test also passed after this addition (42 core, 34 format/config, HTTP auth 401/200, 36 URL-security).

Important limits: cancellation is cooperative and checked at acquisition boundaries and callback completion; it cannot forcibly interrupt a callback that never settles. The prototype uses synchronous native filesystem operations inside an async JS request wrapper; it does not prove cancellation of kernel I/O or production MCP request-disconnect propagation. Root identity is pinned only after the request opens its root HANDLE; the rootId registry still does not pin/validate directory identity between requests. The harness also does not establish a clean global process HANDLE-count baseline under asynchronous runtime noise; per-owner closed/open state is directly verified instead. No Production handler/schema, native production source, configured ROOTS, dependency, service, tunnel, runtime setting, or permission changed. Phase 1 remains IN PROGRESS / NOT ACCEPTED; Production integration remains NO-GO.

Next: validate root identity across requests using a server-owned root registry that stores stable directory identity (not only a path string), then add production-equivalent request cancellation/disconnect tests and expand the same request-scope ownership discipline across operation-family adapters. Keep all work isolated; do not migrate Production handlers yet.

## Root identity across requests — 2026-10-31

The isolated native addon exposes directory identity from a held HANDLE via GetFileInformationByHandleEx(FileIdInfo): VolumeSerialNumber + 128-bit FileId.Identifier. Added test-only .native-probe/root-identity-registry-test.cjs and npm script test:native-root-identity; included it in npm run check. The registry binds opaque rootIds to server-owned configured paths and captured identities; each request reopens the path, rejects reparse roots, verifies identity before access, and closes on mismatch. Unknown/stale IDs, overlapping roots and duplicate identities fail closed.

12-check test passed: registration/read, unknown ID, overlap/duplicate config, rename+replacement detection, junction rejection, and legitimate move accepted only after explicit re-registration at the new path. Policy: rootIds are path-bound; no silent following of moved/replaced directories.

Verification: npm lint, npm test (42 core, 34 format/config, HTTP 401/200, 36 URL security), native rootapi, read-only adapter, rootId contract, request-scope lifecycle and root-identity tests all passed. No Production handler/schema, native production source, configured ROOTS, dependencies, service, tunnel, runtime setting or permission changed.

Limits: test-only; not connected to live MCP or Production ROOTS. Uses filesystem-provided volume serial + file ID; remote filesystem guarantees are unverified. Live ACL-denial acceptance remains open. Phase 1 IN PROGRESS / NOT ACCEPTED; Production integration NO-GO. Next: production-equivalent disconnect/cancellation tests and request-scope adapters for write/replace, move, directory operations, search, tail/multi-read, edit and formats; keep isolated.

## MCP cancellation and HTTP disconnect lifecycle — 2026-10-31

MCP SDK inspection: tool handlers receive extra.signal; SDK aborts it for notifications/cancelled and transport close. The Streamable HTTP response-stream cancel callback removes its response mapping but does not abort the Protocol request handler.

Added test-only harnesses: mcp-cancellation-lifecycle-test.mjs (6 checks: protocol cancellation and transport close abort SDK signal and close HANDLEs); http-disconnect-cancellation-test.mjs (6 checks: real HTTP client response cancellation does NOT abort extra.signal; HANDLEs close only when handler eventually settles); http-disconnect-bridge-prototype-test.mjs (8 checks: test adapter maps sessionId + JSON-encoded requestId to a disconnect controller, detects premature response close, combines it with extra.signal using AbortSignal.any, and cleans controller registry; real disconnect aborts combined signal and closes HANDLEs). Package scripts and npm syntax checks were updated.

Verification: all three harnesses passed; root identity and request-scope suites passed; npm lint and npm test passed (42 core, 34 format/config, HTTP 401/200, 36 URL security). No Production handler/HTTP wrapper, native production source, configured ROOTS, dependency, service, tunnel, runtime setting or permission changed.

Limits: bridge is isolated and not wired into server.mjs/live MCP. Body buffering/limits, malformed input, batch behavior, session/request ID correlation, close races and cleanup on every failure path require adversarial tests. Cancellation is cooperative; cannot interrupt synchronous native calls already executing. Phase 1 IN PROGRESS / NOT ACCEPTED; Production integration NO-GO; live ACL denial acceptance open.

Next: harden the bridge in isolation for body limits/malformed JSON, batches, colliding request IDs across sessions, premature request abort, normal response vs close races, cleanup on errors and transport shutdown; then extend request-scope adapters across operation families. Keep Production untouched until every acceptance gate, including live ACL denial, passes.


## HTTP disconnect bridge hardening — 2026-10-31

Added isolated .native-probe/http-disconnect-bridge-hardening-test.mjs and package script test:native-http-disconnect-hardening; added the file to the npm run check syntax chain. The harness passes 13 checks covering streamed JSON body parsing, malformed JSON rejection, a strict body-size cap (1 KiB in the harness), explicit rejection of JSON-RPC batches, invalid JSON-RPC shape, request-key isolation across sessions, numeric-vs-string request IDs, duplicate active ID rejection, normal response close not aborting, premature response close aborting, identity-checked cleanup, interrupted body reads, and final registry cleanup.

Verification on 2026-10-31: dedicated hardening test exited 0 with 13 checks. npm run lint exited 0 and syntax-checked the new harness. npm test exited 0 (42 core checks, 34 format/config checks, HTTP auth 401/200, 36 URL-security checks). Re-ran rootId contract (12), request-scope lifecycle (12), root identity (12), MCP cancellation lifecycle (6), HTTP disconnect baseline (6), and HTTP disconnect bridge prototype (8); all exited 0.

Scope and limits: the new hardening harness tests policy/helper semantics in isolation; it does not yet prove all those cases against a fully integrated real HTTP server/SDK bridge. Batch requests are explicitly rejected by the prototype policy rather than supported. Premature abort during body receipt is covered as a stream-read rejection, but production server-level socket/timeout behavior still needs an end-to-end test. Transport shutdown with multiple pending requests, handler rejection races, parsing/transport exceptions under real HTTP, and close-vs-response completion races still need dedicated integration coverage. No Production HTTP wrapper, MCP handler, native production source, configured ROOTS, dependencies, services, tunnels, runtime settings, or permissions were changed. No ACL changes were made. Phase 1 remains IN PROGRESS / NOT ACCEPTED; Production integration remains NO-GO. Live ACL permission-denied acceptance remains open.

Next: extend the real local HTTP bridge harness to cover error-path cleanup, multiple pending requests during transport shutdown, and response-completion/disconnect races; then map request-scoped HANDLE ownership across operation-family adapters, still test-only.


## Real HTTP bridge shutdown/error-path acceptance probe — 2026-10-31

Added `.native-probe/http-disconnect-bridge-shutdown-test.mjs` and `test:native-http-disconnect-shutdown`; included the harness in `npm run check`. This is a local real-HTTP + MCP SDK + native HANDLE integration harness, still isolated from Production. It verifies malformed JSON and JSON-RPC batch requests are rejected before controller registration; a tool-handler rejection does not strand a registry entry; normal successful response completion does not falsely abort its request signal; and shutting down the Streamable HTTP transport while two tool requests are pending aborts both handler signals. After the pending handlers are allowed to settle, both native root HANDLEs are closed and the request controller registry is empty. Dedicated test exited 0 and reported 12 checks.

Verification: `npm run lint` exited 0, including syntax check of the new harness. `npm test` exited 0 (42 core checks, 34 format/config checks, HTTP auth 401/200, 36 URL-security checks). The prior test-only suites remain separately available; the dedicated new shutdown/error harness passed on its latest run.

Limits: this harness closes the MCP Streamable HTTP transport explicitly; it does not yet simulate an operating-system listener shutdown with active sockets, kernel-level cancellation of a blocked native I/O call, every possible race between response `finish` and socket `close`, or real Production HTTP middleware behavior. The bridge remains a prototype. No Production HTTP wrapper, MCP handlers, native production source, configured ROOTS, dependencies, services, tunnels, runtime settings, or permissions were changed. No ACL changes were made. Phase 1 remains IN PROGRESS / NOT ACCEPTED; Production integration remains NO-GO. Live ACL permission-denied acceptance remains open.

Next: test listener/socket shutdown and response-finish/close ordering under repeated concurrency, then review cancellation propagation for each filesystem operation family. Keep all work in `.native-probe` until all acceptance gates, including live ACL denial, pass.


## Follow-up: real HTTP socket-close case — 2026-10-31

Extended `.native-probe/http-disconnect-bridge-shutdown-test.mjs` with a third in-flight tool request and a real server-side socket close via `http.closeAllConnections()`. The test now proves the client fetch is terminated, the request-scoped combined signal aborts on the response `close` event, and the native HANDLE closes after the test handler settles. It separately retains the two-request `transport.close()` scenario. It also verifies that a normal fast response does not abort its signal after response completion. Latest dedicated result: exit 0, 15 checks; reported `httpSocketDisconnectAborts:true`, `normalResponseCloseSafe:true`, `pendingRequestsAbortedOnTransportClose:true`, `handlesClosed:true`, and `registryClean:true`.

After this extension, `npm run lint` and `npm test` were rerun and both exited 0. The 42 core, 34 format/config, HTTP auth, and 36 URL-security checks all passed. This remains a test-only harness; no Production integration or ACL changes. Remaining limits: OS listener shutdown semantics across all deployment topologies, exhaustive `finish`/`close` race permutations, kernel-level cancellation of blocked native I/O, and Production middleware behavior remain unproven. Phase 1 is still IN PROGRESS / NOT ACCEPTED; Production remains NO-GO pending all gates, especially live ACL permission-denied acceptance.


## Filesystem operation-family review — 2026-10-31

Re-ran native test-only write/create and directory-create race suites. `test:native-create-race` exited 0 and covered six outcomes: parent rename plus outside junction replacement stays bound to held parent HANDLE; injected post-open failure closes parent HANDLE; regular leaf collision preserves bytes; leaf junction collision fails closed; in-root read after synchronized insertion returns exact bytes; outside leaf junction read is blocked. `test:native-dircreate-race` exited 0 and covered four outcomes: parent replacement containment, existing directory collision preservation, junction collision fail-closed, and injected post-create close-status failure with committed-result reporting and parent HANDLE release. Also re-ran `test:native-read-family-race` (4 outcomes), `test:native-dirwalk-race` (22 checks), and `test:native-readonly-adapter` (10 checks); all exited 0. `npm run lint` and `npm test` both exited 0 (42 core checks, 34 format/config checks, HTTP auth 401/200, 36 URL-security checks).

Important gap found by source review of `advanced-tools.mjs`: current `move_file` still performs path-based `securePath` + `noSymlinkAncestors` checks followed by `fs.rename`; `edit_block` performs path-based checks and uses temp-file `fs.writeFile` + `fs.rename`; `create_directory` uses path-based resolution followed by `fs.mkdir`. The native test-only addon coverage currently demonstrates exclusive file creation and exclusive directory creation relative to held parent HANDLEs, but does not provide equivalent HANDLE-relative rename/move, replace/edit, or general write adapters. Therefore these mutating operation families are NOT accepted against TOCTOU races. Existing ordinary smoke tests prove functional behavior and basic junction checks, not adversarial race safety. `read_multiple_files` and `list_directory` production paths also remain path-based despite the separate native read-family/dirwalk prototypes.

No Production handler was modified. Do not infer that file move/edit/write safety is accepted from the current native create tests. Next work should remain test-only: define required native contracts for safe replace/edit and rename/move (including collision, same-volume, reparse, and failure-after-commit semantics), then implement and race-test one operation family at a time. `create_directory` production handler remains path-based and also requires a future migration plan despite the test-only native exclusive directory primitive. No configured ROOTS, runtime settings, dependencies, services, tunnels, or permissions were changed; no ACL changes. Phase 1 remains IN PROGRESS / NOT ACCEPTED; Production integration remains NO-GO. Live ACL permission-denied acceptance remains open.


## Next mutation-family design gate — 2026-10-31

Added `.native-probe/mutation-adapter-contract.md` as a test-only design contract for HANDLE-relative rename/move and atomic replace/edit. It defines request-scoped parent HANDLE ownership, single-leaf validation, same-volume-only rename, native RootDirectory-relative rename, atomic no-overwrite/replacement policy, explicit pre-commit vs post-commit error reporting, temporary sibling lifecycle, metadata questions, synchronized race cases, and HANDLE accounting. It also explicitly states that the existing exclusive directory primitive does not make Production recursive `create_directory` safe.

This is a design artifact, not an implementation or acceptance result. No native C source, Production handler, runtime configuration, ROOTS, service, tunnel, dependency, or permission was changed. The immediate implementation target should be the smaller rename/move primitive, isolated in a separate native probe/addon, with no-overwrite semantics and deterministic worker-process race tests. Replace/edit follows only after rename semantics and post-commit reporting are proven. Phase 1 remains IN PROGRESS / NOT ACCEPTED; Production remains NO-GO; live ACL permission-denied acceptance remains open.

## Test-only HANDLE-relative rename prototype — 2026-10-31

Implemented a separate native addon source at .native-probe/handle-relative-rename-probe.c, build script at .native-probe/build-raya-phase1-rename.cmd, and JS harness at .native-probe/handle-relative-rename-test.cjs; registered test:native-rename-relative and its syntax check in package.json. The addon consumes the existing opaque parent HANDLE owners (it does not reopen either parent by path), validates both leaf names, verifies both parents are plain directories on the same volume, opens the source leaf relative to the held source parent using NtCreateFile with DELETE, FILE_OPEN_REPARSE_POINT, and OBJ_DONT_REPARSE, rejects reparse points/directories, and performs NtSetInformationFile(FileRenameInformation) with RootDirectory=destinationParent and ReplaceIfExists=FALSE. Cross-volume moves fail closed; no copy/delete fallback exists. The result distinguishes successful commit from committed_but_cleanup_failed after a source-HANDLE close-status failure.

The independent addon compiled successfully with Visual Studio 2026 Build Tools. test:native-rename-relative exited 0 with 15 checks: same-parent rename; distinct-parent same-volume rename; existing file and directory collisions preserve the destination; existing destination reparse leaf blocks without following or replacing it; directory source rejected by the regular-file-only v1 prototype; missing source rejection; unsafe source/destination leaf rejection; source file-symlink rejection without following its target; injected pre-commit failure preserves source; post-commit cleanup failure is reported distinctly; source-parent and destination-parent rename plus junction replacement cannot redirect their already-held HANDLEs; and explicit parent HANDLE owners return process HANDLE count to baseline. Cross-volume behavior was not exercised because the fixture used one volume. Added a separate worker-process race harness at .native-probe/handle-relative-rename-worker.cjs and .native-probe/handle-relative-rename-worker-race-test.cjs. Four independent Node workers each opened source and destination parent HANDLEs, signaled readiness, then the parent process renamed both directories and installed outside junctions before releasing all workers. All four renames committed into the original held destination directories; outside source/destination sentinels remained unchanged; all worker-owned parent HANDLEs were explicitly closed. The worker harness was then repeated for five full rounds: 20 worker processes total and 120 assertions, all passing. The repeat runner is .native-probe/handle-relative-rename-worker-stress-test.cjs and is exposed as test:native-rename-worker-stress.

Verification after adding the new test script: npm run test:native-rename-relative, npm run test:native-rename-workers, npm run test:native-rename-worker-stress, npm run lint, and npm test all exited 0. The repeated worker race test passed five rounds (20 worker processes, 120 assertions). npm test reported 42 core checks, 34 format/config checks, HTTP authentication (unauthorized blocked; authenticated initialize 200), and 36 URL-security checks.

This is a test-only prototype, not Production integration or acceptance of the move_file handler. Production move_file remains path-based; edit_block, create_directory, and the read/list operation paths remain as previously assessed. No Production handler/native source, configured ROOTS, runtime settings, dependencies, services, tunnels, or permissions were changed; no ACL changes were made. Phase 1 remains IN PROGRESS / NOT ACCEPTED; Production integration remains NO-GO. Live ACL permission-denied acceptance remains open. Cross-volume rejection was tested successfully between C: and D:; remote/network volume semantics remain unverified. Decision update (2026-10-31): the documented Windows APIs reviewed do not expose an expected destination volume+FileId compare-and-swap condition for atomic replacement. FileRenameInformation/Ex selects the destination by parent-relative name; ReplaceFileW selects it by pathname and opens the target with FILE_SHARE_DELETE. A restrictive-share target HANDLE can pin identity but prevents the sibling replacement commit while held; writing through it is in-place, non-atomic mutation with partial-write risk. Therefore existing-file atomic edit has no accepted implementation and must fail closed. Keep atomic create-if-absent publish as the only accepted write-publication subset. A weaker in-place edit would require a separately approved product contract that explicitly accepts partial visibility and durability risk; it must not be called atomic replace. No Production changes. Phase 1 remains IN PROGRESS / NOT ACCEPTED; Production remains NO-GO; live ACL denial remains open.

## Atomic publish contention stress — 2026-10-31

Added `.native-probe/handle-relative-publish-worker.cjs` and `.native-probe/handle-relative-publish-worker-stress-test.cjs`; registered `test:native-publish-workers` and included both scripts in the `npm run check` syntax chain. Five synchronized rounds each launched four independent worker processes. In all 5 rounds exactly one worker published the shared destination using the native parent-HANDLE-relative create-if-absent primitive; the other three received no-overwrite collisions. Winner bytes were intact, all losing temporary siblings were removed, and each worker's process HANDLE count returned to its own baseline. Result: 20 worker processes, 20 round-level assertions, exit 0.

Fresh verification after adding the stress harness: `npm run test:native-publish-workers` exit 0; `npm run test:native-publish-exclusive` exit 0 (9 checks); `npm run test:native-rename-relative` exit 0 (15 checks); `npm run test:native-rename-worker-stress` exit 0 (5 rounds / 20 workers / 120 assertions); `npm run lint` exit 0; `npm test` exit 0 (42 core, 34 format/config, HTTP auth 401/200, 36 URL-security checks). These are test-only prototypes; no Production handler or native production source changed.

The identity-conditional replacement decision above remains unchanged: existing-file atomic edit is unsupported / fail closed. The publish stress proves atomic create-if-absent contention only, not replacement. Phase 1 remains IN PROGRESS / NOT ACCEPTED; Production remains NO-GO; live ACL permission-denied acceptance remains open.

Next: continue the remaining operation-family acceptance work with the same test-only discipline. Keep existing-file atomic edit unsupported unless a filesystem/provider-specific identity-conditional transaction or a separately approved weaker cooperative/in-place contract is proven; do not weaken the threat model. The Windows rename API exposes replace/no-replace and POSIX replacement semantics, but no expected-target-FileId compare-and-swap contract; do not implement existing-file atomic edit until that gap is resolved. A separate test-only atomic create-if-absent publish primitive is now implemented and verified (9 checks). The publish test, existing rename stress (5 rounds / 20 workers / 120 assertions), npm run lint, and npm test all exited 0. See .native-probe/mutation-adapter-contract.md. This primitive does not replace existing files; no Production handlers, native source, ROOTS, runtime settings, services, tunnels, or permissions were changed.

## Recursive directory-create containment regression — 2026-10-31

Added an adversarial case to `.native-probe/handle-relative-dircreate-race-test.cjs`. The worker first opens the configured parent directory HANDLE. While it is paused, the test renames that actual directory from inside the workspace root to a sibling path outside the root, installs an outside Junction at the original in-root name, then releases the worker to call `createDirectoryPathRelative(parent, "recursive-a\\\\recursive-b\\\\recursive-c")`.

Result: the dedicated `npm run test:native-dircreate-race` exited 0 and explicitly reported **SECURITY FAILURE**: the native operation created all three components under the moved directory outside the workspace root. The test checks that these components did not pre-exist (it removes the earlier in-root fixture path before the move), and confirms the operation reports `createdCount:3, existingCount:0`. An initial run before that fixture cleanup returned existingCount:3 and was discarded as invalid evidence; the corrected run is the valid reproduction.

Root cause indicated by source inspection: `open_parent_relative` and `open_root_chain` open directory handles with `FILE_SHARE_DELETE`; the recursive walk then trusts the held parent HANDLE even if the directory object itself is renamed outside the configured root. HANDLE-relative addressing prevents junction substitution from redirecting the handle, but it does not by itself enforce continued namespace containment after the held directory is moved.

**Disposition:** `createDirectoryPathRelative` is NOT security-accepted and must not be migrated into Production. Do not treat the prior in-root parent-rename/Junction test as proof against outside relocation. Next work must design and test a containment strategy that prevents or detects relocation of every relevant ancestor (including the configured root itself), under concurrent adversarial rename attempts. A plausible restrictive sharing mode is only a hypothesis; it must be validated against Windows sharing semantics, existing handles, and races before adoption. Add tests for moving the leaf parent outside root, moving an ancestor outside root, moving the configured root itself, and pre-existing DELETE-capable handles. Keep this isolated under `.native-probe`; no Production handler/native source, configured ROOTS, dependencies, services, tunnels, runtime settings, or permissions were changed. Phase 1 remains IN PROGRESS / NOT ACCEPTED; Production integration remains NO-GO; live ACL permission-denied acceptance remains open.

## Namespace-pinning experiment — 2026-10-31

Added .native-probe/directory-share-delete-semantics.ps1 and ran it on the local Windows host. It opens directory handles with FILE_LIST_DIRECTORY while omitting FILE_SHARE_DELETE. Results: a later DELETE-capable open is rejected with Win32 error 32 (sharing violation); a rename of the opened directory is blocked; a restrictive open is also rejected with error 32 when a DELETE-capable handle already exists. A separate ancestor-chain scenario showed that an open descendant directory handle also blocks renaming its ancestor on this test filesystem. This confirms the expected Windows share-mode behavior for the tested operations, but it is not by itself proof of the native adapter's full lifecycle.

Created an isolated hardened source copy .native-probe/handle-relative-probe-phase1-dircreate-pinned.c and build script .native-probe/build-raya-phase1-dircreate-pinned.cmd; the original vulnerable prototype and its reproduction test remain unchanged. The pinned copy changes only test-addon directory opens: open_root_chain has a pinNamespace mode used by openParentRelative; parent-chain components and recursive path components omit FILE_SHARE_DELETE. openRelative retains its original sharing behavior. The separate addon compiled successfully with Visual Studio Build Tools.

Created .native-probe/handle-relative-dircreate-pinned-worker.cjs and .native-probe/handle-relative-dircreate-pinned-test.cjs. The first adversarial run reached the rename assertions and proved that moving the held parent, configured root, and ancestor was blocked while the pinned parent HANDLE remained open. The subsequent recursive-create check succeeded, but HANDLE accounting FAILED: baseline 164, after parent open 165, after create 166, and after closing parent 165 (one handle above baseline); close-failure counter remained 0. The test was reduced to a single-component create and reproduced the same +1 delta, so this is not specific to recursive depth. Do not accept the pinned prototype until the extra HANDLE is identified and the count returns exactly to baseline. Also still required: a native integration test in which a pre-existing DELETE-capable handle causes openParentRelative to fail closed, repeated concurrent rename attempts against parent/root/ancestor, and verification of cleanup on every failure path.

The separate share-mode semantics script is diagnostic and is not registered in npm scripts. The pinned addon and its worker/test are also not registered in the standard suite yet. npm run lint and npm test were not rerun after adding these latest diagnostic files. No Production handler, original native source, configured ROOTS, runtime settings, dependencies, services, tunnels, or permissions were changed. The original createDirectoryPathRelative still has the reproduced outside-root escape and remains NOT ACCEPTED.

## HANDLE-count false-positive investigation — 2026-11-01

Re-examined the pinned addon's HANDLE accounting after the first worker test showed baseline 164, parent-open 165, after-create 166, parent-close 165. A repeated in-process probe ran eight separate single-component createDirectoryPathRelative calls against one held parent HANDLE. Every call had a zero before/after HANDLE-count delta; after closing the parent, process HANDLE count returned from 165 to 164; close-failure counter remained zero.

Instrumented the worker at each boundary. The count sequence was: baseline 164; after openParentRelative 165; immediately after writing the readiness line to the worker's stdout pipe 166; before wait 166; after reading the command 166; after createDirectoryPathRelative 166; after closing the parent HANDLE 165. This isolates the extra count to Node's stdout pipe becoming active on the first write, before the native create operation. The native create call itself has zero measured HANDLE-count delta. The prior test's baseline-to-final assertion was therefore invalid because it omitted the worker's lazily activated stdout HANDLE.

Corrected .native-probe/handle-relative-dircreate-pinned-test.cjs to account for the stdout HANDLE explicitly and assert: parent open adds exactly one HANDLE; readiness stdout activation adds exactly one HANDLE; wait/read and native create do not increase the count further; closing the parent returns to the post-stdout count; and close-failure count remains zero. The rerun reported ok:true, blocked rename attempts for held parent/configured root/ancestor (Node errors EBUSY/EPERM/EPERM), created the child inside the original pinned parent, stable HANDLE count across create, parent HANDLE released, and rename allowed again after release. Observed counts: baseline 164, opened 165, afterReady 166, afterCreate 166, afterClose 165. The earlier claimed native HANDLE leak is not supported; it was a test-accounting false positive.

This resolves only the HANDLE-count discrepancy. The pinned variant remains NOT ACCEPTED pending standard lint/suite verification and any further adversarial coverage. The original vulnerable recursive-create prototype still has the reproduced outside-root escape and remains NOT ACCEPTED. No Production handler, original native source, configured ROOTS, runtime settings, dependencies, services, tunnels, or permissions were changed. Phase 1 remains IN PROGRESS / NOT ACCEPTED; Production remains NO-GO; live ACL permission-denied acceptance remains open.

## Pinned recursive-create follow-up tests — 2026-11-01

Expanded the pinned worker test from a single directory to a three-component recursive create (`recursive-a\\recursive-b\\recursive-c`). It passed with `createdCount:3, existingCount:0`; HANDLE count remained stable across the native create call (baseline 164, parent open 165, stdout activation 166, after create 166, after parent close 165). The worker test now makes 10 repeated rename attempts against each of the held parent, configured root, and ancestor: all 30 attempts were blocked (parent returned EBUSY; root and ancestor returned EPERM). After the parent HANDLE was closed, a rename of the parent succeeded and was reversed, confirming the lock is released. The test exited 0.

Added `.native-probe/delete-share-holder.c`, `.native-probe/build-delete-share-holder.cmd`, and `.native-probe/handle-relative-dircreate-preexisting-delete-test.cjs`. The helper process holds the parent directory open with DELETE access and permissive sharing. While that pre-existing DELETE-capable handle is held, the pinned native `openParentRelative(root, "parent")` fails closed with NTSTATUS `0xC0000043` (sharing violation). The failure path returned process HANDLE count to its pre-attempt value. After the helper releases the handle, `openParentRelative` succeeds and its returned parent HANDLE closes successfully. Dedicated test exited 0.

Added `.native-probe/handle-relative-dircreate-pinned-cleanup-test.cjs`. Injected post-close-status failures verified both final-close `committed_but_cleanup_failed` reporting and intermediate-close `partial_commit` reporting. In both cases the created directory state matched the reported commit status, the borrowed parent HANDLE remained usable, close-failure count incremented exactly twice, and closing the parent returned process HANDLE count to baseline. Dedicated test exited 0. An initial version of this test sampled HANDLE count after writing its success line and failed by exactly one due to stdout pipe activation; the assertion was moved before output and the corrected run exited 0.

These results close the specific pre-existing DELETE-handle and cleanup-path gaps and provide 30 repeated rename-blocking attempts plus a three-component create. They do not prove every possible concurrent rename schedule or full filesystem-provider portability.

Updated `package.json` so `npm run check`/`npm run lint` syntax-check the pinned worker and all three new test files. Added dedicated commands: `npm run test:native-dircreate-pinned`, `npm run test:native-dircreate-preexisting-delete`, and `npm run test:native-dircreate-pinned-cleanup`. Verification on 2026-11-01: `npm run lint` exited 0; `npm test` exited 0 (42 core checks, 34 format/config checks, HTTP auth initialize 200, and 36 URL-security checks); each of the three dedicated pinned tests exited 0. The pinned race test confirmed all 30 rename attempts were blocked, the three nested directories were created inside the pinned parent, HANDLE counts were stable across native create, and rename worked again after release. The pre-existing DELETE test confirmed fail-closed behavior with NTSTATUS `0xC0000043` and successful reopen after release. Cleanup test confirmed both final-close and intermediate-close error reporting and parent HANDLE release.

The pinned variant remains a test-only prototype and NOT ACCEPTED pending independent review of the native source and broader filesystem/provider and concurrent scheduling coverage. The original vulnerable recursive-create source remains NOT ACCEPTED due to its reproduced outside-root escape. No Production handlers/source, configured ROOTS, runtime settings, dependencies, services, tunnels, or permissions were changed; Production remains NO-GO and Phase 1 remains IN PROGRESS / NOT ACCEPTED. Live ACL permission-denied acceptance remains open.


## Concurrent namespace-pinning stress — 2026-11-01

Added isolated worker/controller coverage:
- `.native-probe/handle-relative-dircreate-pinned-concurrent-worker.cjs`
- `.native-probe/handle-relative-dircreate-pinned-concurrent-test.cjs`
- Registered `test:native-dircreate-pinned-concurrent` and both scripts in the `npm run check` syntax chain.

The worker opens and holds the pinned parent HANDLE, performs 200 separate three-level recursive creates, then deliberately keeps the parent HANDLE open until the controller sends RELEASE. The controller process attempts to rename the held parent, configured root, and their ancestor while the worker is creating; it then repeats the rename checks after the worker reports completion but before the HANDLE is released. Result: dedicated npm command exited 0; 9,000 attempted rename cycles during the worker phase plus 90 post-create checks were all blocked (3,010 per target: parent/root/ancestor). All 200 directory trees were present under the pinned parent. Worker process HANDLE count returned from 166 after stdout activation to 165 after closing the parent (baseline before stdout activation 164); no native create HANDLE delta or close failures were observed. This corrects an initial stress-harness false positive: the first version did not hold the worker HANDLE open after its create loop, so the worker could close it before the controller reached the ancestor assertion. The corrected harness explicitly waits for RELEASE and removes that scheduling ambiguity.

Verification: `npm run lint` exited 0, including syntax checks for both new files. `npm run test:native-dircreate-pinned-concurrent` exited 0 with 9,000 concurrent-phase attempts, 90 post-create pinned attempts, 200 successful recursive creates, and all rename attempts blocked. `npm test` was attempted twice via the predefined check and once directly; core smoke (42 checks) and format/config smoke (34 checks) passed, but HTTP smoke could not bind 127.0.0.1:18766 and exited with EADDRINUSE. A later netstat inspection showed no LISTENING process on 18766 (only TIME_WAIT/CLOSED connections), so the conflict's cause remains unresolved. Do not claim the complete npm test suite passed in this run.

The separate exploratory ancestor-escape test file was not accepted as evidence: it attempted to demonstrate a successful ancestor move, but the pinned ancestor rename was denied with EPERM when tested with the parent HANDLE held. The corrected concurrent test is the valid evidence and retains the HANDLE until all post-create attempts finish.

This is still only test-only evidence on the current local Windows filesystem. It does not establish compatibility across filesystem providers, prove every possible kernel scheduling/interference condition, or satisfy live ACL-denial acceptance. Original vulnerable recursive-create implementation remains NOT ACCEPTED due to its confirmed outside-root escape. Pinned variant remains test-only / NOT ACCEPTED pending independent native review, filesystem-provider coverage, and ACL acceptance. No Production handler/source, configured ROOTS, runtime settings, dependencies, services, tunnels, or permissions were changed; Production remains NO-GO.



### Follow-up correction — 2026-11-01

After the initial npm test attempts hit a transient HTTP smoke bind conflict on 127.0.0.1:18766, a subsequent direct `cmd.exe /d /c npm test` run exited 0. The complete suite therefore passed on the later rerun: 42 core checks, 34 format/config checks, authenticated HTTP initialize, and 36 URL-security checks. The earlier EADDRINUSE remains recorded as a transient observed failure, not the final suite status.

## ACL permission-denied acceptance — 2026-11-01

Added `.native-probe/handle-relative-dircreate-pinned-acl-test.cjs` and registered it in `npm run check` plus `npm run test:native-dircreate-pinned-acl`.

The test creates a disposable fixture under `.native-probe`, opens the parent with the pinned native HANDLE, then applies an explicit deny ACE for the current user SID on the Windows AD (add subdirectory) right using `icacls`. The native recursive-create attempt failed closed; no first directory component was created; the failed operation did not leak a HANDLE. The test removed the deny ACE, verified creation succeeds using the same still-open parent HANDLE after ACL restoration, closed the parent, and verified process HANDLE count returned to baseline. The final run exited 0 and reported: `deniedCreateFailedClosed=true`, `noPartialDirectoryCreated=true`, `noHandleLeakOnDeniedCreate=true`, `aclRestored=true`, `createSucceededAfterAclRestoration=true`, `handleCountReturnedToBaseline=true`.

An initial test-harness cleanup bug used `icacls /remove:d SID:(AD)`; `/remove:d` accepts the trustee only, not a rights suffix. That first run left its disposable fixture and deny ACE in place. A separate recovery helper then removed the deny ACE using `icacls /remove:d *SID`, verified the resulting inherited SYSTEM/Administrators/current-user full-control ACL, and deleted the fixture. The corrected test uses the proper removal syntax and its successful run confirms cleanup. No permission changes were made outside the disposable fixture; the fixture was deleted.

Fresh verification after adding the ACL test: `npm run lint` exited 0 with the ACL test included in syntax checks; `npm test` exited 0 (42 core checks, 34 format/config checks, authenticated HTTP initialize 200, 36 URL-security checks); dedicated ACL test exited 0.

This closes the live ACL-denial acceptance case for the tested Windows filesystem and current-user AD right only. It does not prove all ACL combinations, network filesystems, third-party filesystem providers, or all access masks. The pinned variant remains test-only / NOT ACCEPTED pending independent native source review and broader filesystem/provider compatibility coverage. The original recursive-create implementation remains NOT ACCEPTED due to the confirmed outside-root escape. Production remains NO-GO; no Production handler/source, configured ROOTS, runtime settings, dependencies, services, tunnels, or global permissions were changed.

## Embedded-NUL path validation finding and isolated fix — 2026-11-01

During independent source review of `.native-probe/handle-relative-probe-phase1-dircreate-pinned.c`, found that `get_string` obtained the JavaScript UTF-8 byte length but passed the NUL-terminated buffer to `MultiByteToWideChar(..., -1, ...)` without rejecting embedded NUL bytes. This silently truncated path strings at the first embedded NUL. A disposable adversarial probe reproduced both cases: `createDirectoryPathRelative(parent, "nul-prefix\\0\\\\nested")` unexpectedly succeeded and created only `nul-prefix`; `openParentRelative(root + "\\0\\\\..\\\\outside", "parent")` also unexpectedly accepted the truncated root prefix. This is input/path interpretation ambiguity; the test did not demonstrate an outside-root escape.

Applied a test-only fix to the pinned source copy: `get_string` now checks `memchr(buf, '\\0', len)` and rejects embedded NUL before any NUL-terminated UTF-8-to-UTF-16 conversion. Rebuilt the isolated native addon successfully with Visual Studio Build Tools. Reworked `.native-probe/handle-relative-dircreate-nul-probe.cjs` into an acceptance test and registered `test:native-dircreate-nul` plus its syntax check in `package.json`.

Verification after rebuild:
- `npm run test:native-dircreate-nul` exited 0: embedded-NUL relative path rejected; no truncated directory created; embedded-NUL root path rejected; no HANDLE leak; final HANDLE count returned to baseline.
- All six dedicated recursive-create tests exited 0 in one sequential run: NUL acceptance, pinned rename test, pre-existing DELETE-capable HANDLE rejection, cleanup/failure paths, concurrent namespace-pinning stress, and ACL denial/restoration.
- The existing pinned rename test still blocked all 30 parent/root/ancestor rename attempts; the concurrent test still blocked 9,000 in-phase plus 90 post-create attempts across the three targets while 200 recursive creates succeeded inside the pinned parent.
- `npm run lint` exited 0, including syntax check for the new NUL test.
- `npm test` exited 0: 42 core checks, 34 format/config checks, authenticated HTTP initialize 200, and 36 URL-security checks.

The first diagnostic NUL run intentionally demonstrated the bug and exited nonzero only because its fixture cleanup tried to remove a directory while a second parent HANDLE (opened by the root-path test case) remained live. The test was corrected to close both handles; the disposable fixture was removed, and the final acceptance test passes. No persistent fixture remains.

This fix and all tests remain confined to `.native-probe` plus the `package.json` check/test registrations. No Production source/handlers, configured ROOTS, runtime settings, dependencies, services, tunnels, or global permissions changed. The original recursive-create prototype remains NOT ACCEPTED due to the confirmed outside-root escape. The pinned prototype remains test-only / NOT ACCEPTED pending independent native review and broader filesystem/provider coverage. Production remains NO-GO.

## Windows path-component policy consistency — 2026-11-01

Independent review found that `createDirectoryPathRelative` validated each component with `is_safe_leaf_name`, but `openParentRelative` and the configured-root traversal in `open_root_chain` did not apply the same Windows filename policy. The existing helper rejects empty/overlong components, trailing dot or space, reserved DOS device basenames (including extensions and COM/LPT variants), control characters, and Win32-invalid characters (`\\/:|?*<>\"`). This was a validation-policy inconsistency; no outside-root escape was demonstrated by this finding.

Applied an isolated fix only to `.native-probe/handle-relative-probe-phase1-dircreate-pinned.c`: added a forward declaration for `is_safe_leaf_name`, applied it to each configured-root component after bounded copying, and applied it to every relative parent component before opening it. The drive root itself remains handled separately. No Production source was changed.

Added `.native-probe/handle-relative-dircreate-path-policy-test.cjs`, registered `test:native-dircreate-path-policy`, and added its `node --check` to the npm check chain. The test exercises 19 relative-parent invalid-input cases (trailing dot/space, CON/NUL/AUX/COM1, COM¹/LPT², reserved basename with space before extension, invalid angle bracket/quote, nested reserved/trailing-dot components, ADS syntax, absolute and drive-relative paths, dot/dot-dot, repeated separator); five invalid root-component cases (trailing dot/space, CON, COM1, invalid angle bracket); and six malformed root forms (UNC, drive-relative, forward slash, repeated separator, dot-dot, ADS). All 30 were rejected; component-policy cases failed before attempting to open the invalid component, and malformed-root cases failed closed. The root-chain parser may open the drive root before validating later root components, but the tests confirm all temporary HANDLEs are released. HANDLE count did not increase on rejected calls and returned to baseline after parent close.

Rebuilt the isolated native addon with Visual Studio Build Tools (exit 0). The new dedicated test exited 0. A sequential run of all seven dedicated recursive-create tests exited 0: path policy, embedded NUL, pinned rename, pre-existing DELETE-capable HANDLE, cleanup/failure, concurrent namespace pinning (9,000 in-phase and 90 post-create attempts blocked; 200 recursive creates succeeded), and ACL denial/restoration. `npm run lint` exited 0. `npm test` exited 0: 42 core checks, 34 format/config checks, authenticated HTTP initialize 200, and 36 URL-security checks.

Scope caveat: these tests validate the current local Windows filesystem only. They do not establish compatibility with network filesystems or third-party providers, nor do they prove every Windows namespace edge case. The pinned prototype remains test-only / NOT ACCEPTED pending broader filesystem/provider review and independent native review. The original vulnerable recursive-create implementation remains NOT ACCEPTED due to its confirmed outside-root escape. Production remains NO-GO; no Production handlers/source, configured ROOTS, runtime settings, dependencies, services, tunnels, or global permissions were changed.

## Recursive-create partial-commit error reporting — 2026-11-01

A deterministic ACL-inheritance test exposed an error-contract gap: `createDirectoryPathRelative(parent, "first\\\\second")` could create `first`, then fail creating `second` because an inherit-only deny-AD ACE on the parent was inherited by the new `first` directory. The function left the first component in place but returned only `directory component create failed (NTSTATUS 0xC0000022)`, without disclosing that the operation had partially committed. HANDLE count remained stable; this was a partial-result reporting defect, not a containment escape.

Updated the isolated pinned source to report `partial_commit` and the number of already-created components when a later create or existing-component open fails after earlier components were created. Type/reparse verification failure after creation also reports partial commit; intermediate-close partial commit and final-close committed-but-cleanup-failed messages now include the created component count. No rollback is claimed: the directories already created remain present and are explicitly identified in the error.

Converted the reproducer into `.native-probe/handle-relative-dircreate-partial-acl-test.cjs`, registered `test:native-dircreate-partial-acl`, and included it in the npm syntax check chain. The test applies an inherit-only deny ACE so creation of the first component succeeds while the second fails. Final result: `partial_commit` reported, committed count exactly 1, first directory remains, second is absent, HANDLE count stable and returned to baseline after closing parent, ACL restored, and disposable fixture deleted. Dedicated test exited 0. Rebuilt the native addon with Visual Studio Build Tools (exit 0).

Verification after this change: all eight dedicated recursive-create tests exited 0 (path policy, partial ACL commit, NUL, pinned rename, pre-existing DELETE handle, cleanup/failure, concurrent stress, and ACL denial/restoration); `npm run lint` exited 0; `npm test` exited 0 (42 core checks, 34 format/config checks, authenticated HTTP initialize 200, 36 URL-security checks). The full dedicated run reported 9,000 concurrent-phase plus 90 post-create rename attempts blocked across parent/root/ancestor and 200 successful recursive creates.

This improves truthful error reporting but does not make recursive directory creation transactional or automatically roll back already-created components. Callers must treat `partial_commit` as a real state requiring reconciliation. All changes remain in `.native-probe` and `package.json`; Production remains NO-GO and unchanged.

## Parent HANDLE finalizer lifecycle — 2026-11-01

Added `.native-probe/handle-relative-dircreate-finalizer-test.cjs`, registered `test:native-dircreate-finalizer` using `node --expose-gc`, and added the test to the npm syntax-check chain. The test opens a parent object, confirms exactly one HANDLE is added, drops the last JS reference, forces GC with bounded retries, and confirms the N-API finalizer releases the HANDLE. It then renames the formerly pinned directory successfully, checks HANDLE count returned to baseline, and removes the disposable fixture. Dedicated test exited 0 with `wrappedHandleReleasedByFinalizer=true`, `renameAllowedAfterFinalization=true`, `handleCountReturnedToBaseline=true`, and `fixtureRemoved=true`.

The code review of ownership paths found the expected transfer model in the isolated source: before `napi_wrap`, the local `ref` owns the HANDLE and cleanup closes/frees it on failure; after successful `napi_wrap`, `ref` is nulled locally and the JS object's finalizer owns it; if setting the `opened` property fails after wrapping, the finalizer still owns cleanup. Explicit close and finalizer both mark the ref closed and invalidate the numeric HANDLE before freeing or returning, avoiding a second close attempt. This is a source review plus finalizer success-path test; actual N-API allocation/wrap failure injection remains untested.

After adding the finalizer test, `npm run lint` exited 0 and `npm test` exited 0 (42 core checks, 34 format/config checks, authenticated HTTP initialize 200, 36 URL-security checks).

## Consistent filename policy in openRelative — 2026-11-01

Further comparison of the three path entry points found `openRelative` still checked only empty/dot/dot-dot components, component length, and colon syntax; it did not call `is_safe_leaf_name`. This was another filename-policy inconsistency. No containment escape was demonstrated. Added the same component check to the isolated `open_relative` walk before any relative component is opened.

Extended `.native-probe/handle-relative-dircreate-path-policy-test.cjs` to test 12 additional `openRelative` cases: trailing dot/space, CON, NUL.txt, COM¹, LPT², reserved basename with space before extension, AUX.log, invalid angle bracket/quote, nested reserved device and nested trailing-dot component. The first test run caught a test-fixture escaping error in the nested cases (the test passed doubled separators); corrected the fixture to pass one path separator. The final path-policy test exited 0 across all three entry points (19 parent-relative cases, 12 openRelative cases, five root-component cases, six malformed root forms), with no HANDLE leak and HANDLE count restored to baseline. Rebuilt the isolated addon successfully with Visual Studio Build Tools (exit 0). `npm run lint` and the updated dedicated path-policy test both exited 0.

A fresh `npm test` run exited 0: 42 core checks, 34 format/config checks, authenticated HTTP initialize status 200, and 36 URL-security checks. The six-test native regression batch (NUL, pinned rename, pre-existing DELETE handle, cleanup/failure, concurrent pinning, ACL denial/restoration) exited 0; concurrent stress continued to exercise 9,000 in-phase plus 90 post-create rename attempts and 200 recursive creates. A separate three-test batch (path policy, partial ACL commit, finalizer) exited 0. `npm run lint` exited 0 after the latest change.

All changes remain isolated to `.native-probe` and test/check registrations in `package.json`; no Production source or runtime configuration changed. The pinned prototype remains NOT ACCEPTED pending independent native review and filesystem/provider compatibility testing. Production remains NO-GO.

## N-API ownership failure injection — 2026-11-01

A focused review of `open_parent_relative` found a cleanup defect in the post-`napi_wrap` failure branch: if `napi_get_boolean` or setting the `opened` property failed, the function returned `NULL` directly. The wrapped object's finalizer still owned and eventually released the parent HANDLE, but four local path allocations (`root8`, `rel8`, `root`, `rel`) bypassed cleanup. Fixed the isolated pinned prototype to free those local buffers before returning; HANDLE ownership remains with the wrapped object's finalizer.

Added native-probe-only fault-injection shims for failure of parent result-object creation, `napi_wrap`, and setting the post-wrap `opened` property. Added `.native-probe/handle-relative-dircreate-napi-failure-test.cjs`, registered `test:native-dircreate-napi-failures`, and added its syntax check to `npm run check`. The injections return `napi_generic_failure` at the wrapper boundary; they test the addon's cleanup/ownership branches but do not simulate allocator exhaustion or a failure originating inside Node's N-API implementation.

Rebuilt the isolated addon with Visual Studio Build Tools (exit 0). The new N-API failure test exited 0: object-creation failure released the locally owned HANDLE, wrap failure released the locally owned HANDLE, post-wrap property failure released the finalizer-owned HANDLE, rename succeeded after release, and HANDLE count returned to baseline. `npm run lint` exited 0. A combined regression run exited 0: finalizer test, partial-ACL commit test (ACL restored and fixture removed), path-policy test (all invalid cases rejected without HANDLE leak), and `npm test` (42 core checks, 34 format/config checks, authenticated HTTP initialize 200, 36 URL-security checks).

Limitations: this verifies the shimmed error branches and observable HANDLE lifecycle; it does not independently measure native heap allocations, induce real `calloc` failure, or force an internal N-API allocation failure. The working directory does not expose a Git repository to the predefined `git_status`/`git_diff_check` checks, so repository diff status was not verified in this run. All edits remain confined to `.native-probe`, `package.json`, and this handoff note; Production source/handlers, configured ROOTS, runtime settings, dependencies, services, tunnels, and global permissions were not changed. Original recursive-create remains NOT ACCEPTED due to its confirmed outside-root escape; pinned prototype remains test-only / NOT ACCEPTED pending independent native review and broader filesystem/provider compatibility. Production remains NO-GO.

## Parent-owner allocation failure injection — 2026-11-01

Extended the isolated N-API failure harness to inject a NULL result from the `ParentHandleRef` allocation wrapper before `calloc` is called. This exercises the existing out-of-memory branch while the parent directory HANDLE is still locally owned. The test catches the expected `out of memory creating parent handle owner` exception and verifies HANDLE count remains at baseline. The N-API failure test now passes four cases: parent-owner allocation failure, result-object creation failure, `napi_wrap` failure, and post-wrap `opened` property failure; the latter confirms finalizer-owned HANDLE release. The native addon was rebuilt successfully, and the final `npm run lint`, `test:native-dircreate-napi-failures`, and `npm test` chain exited 0 (42 core, 34 format/config, HTTP initialize 200, 36 URL-security checks).

This is allocator-path fault injection, not actual process-wide heap exhaustion or a measurement of freed native heap bytes. No production files or settings were touched; test-only status and Production NO-GO remain unchanged.

## Native heap allocation fault injection and accounting — 2026-11-01

Extended the isolated .native-probe/handle-relative-probe-phase1-dircreate-pinned.c allocator instrumentation to cover every probe-owned calloc/free allocation and the _wcsdup validation copy. The test-only allocator prepends an aligned metadata header, tracks live allocation blocks and payload bytes, and can fail a selected allocation attempt. The wrappers are confined to this native-probe source; they do not intercept Node.js/N-API or CRT-internal allocations and do not affect Production.

Added .native-probe/handle-relative-dircreate-allocator-failure-test.cjs, registered test:native-dircreate-allocator-failures, and added its syntax check to npm run check. The harness injects each allocation failure position in seven API paths: openParentRelative (5 positions: two UTF-8 buffers, two UTF-16 buffers, parent-owner allocation); createDirectoryPathRelative (3 positions including _wcsdup validation); readChildFromParent (3 positions including read buffer); openRelative (5 positions including read buffer); inspectChildFromParent (2 positions); createChildExclusive (2 positions); and createDirectoryChildExclusive (2 positions). All 22 injected failures caused the expected operation failure. After every failure, tracked live allocation blocks/bytes and process HANDLE count returned to that operation's baseline. Recursive creation did not begin when any of its pre-validation allocations failed. After parent close and finalizer collection, the test reported zero live tracked blocks and zero live tracked bytes; its disposable fixture was removed.

The native addon rebuilt successfully with Visual Studio Build Tools (exit 0). npm run lint exited 0. test:native-dircreate-napi-failures exited 0. test:native-dircreate-allocator-failures exited 0 with all 22 positions passing. npm test exited 0: 42 core checks, 34 format/config checks, authenticated HTTP initialize 200, and 36 URL-security checks. The full nine-test native recursive-create regression batch also exited 0: path policy, partial ACL commit reporting, embedded NUL, pinned rename, pre-existing DELETE-capable HANDLE rejection, cleanup/failure, concurrent namespace pinning, ACL denial/restoration, and finalizer lifecycle. Concurrent stress again blocked 9,000 in-phase plus 90 post-create rename attempts across parent/root/ancestor while 200 recursive creates completed inside the pinned parent.

Scope and limits: this is deterministic fault injection through the probe's allocator wrapper, not process-wide heap exhaustion, not a test of Node's internal allocator failures, and not a complete memory-safety proof. Tracked counts cover allocations routed through the probe's wrapped allocation sites; OS/CRT/Node allocations remain outside the counters. No Production source/handlers, configured ROOTS, runtime settings, dependencies, services, tunnels, or global permissions were changed. Original recursive-create remains NOT ACCEPTED due to the confirmed outside-root escape; pinned prototype remains test-only / NOT ACCEPTED pending independent native review and broader filesystem/provider compatibility. Production remains NO-GO.

## Windows path namespace and alias policy — 2026-11-01

Reviewed the isolated pinned prototype's root and relative path parsing and existing component policy. The prototype is intentionally drive-rooted: roots must be drive-absolute (for example C:\\workspace); a single trailing root separator is accepted. Root forward slashes, repeated separators, dot/dot-dot components, ADS colons, UNC roots, drive-relative roots, and non-drive prefixes are rejected. Relative paths reject rooted/drive-relative forms, UNC and device namespace prefixes, ADS colons, dot-dot traversal, repeated separators, and trailing separators. Component policy also rejects trailing dots/spaces, Win32 reserved device basenames (including extensions and superscript COM/LPT aliases), control characters, and invalid Win32 filename characters.

Added `.native-probe/handle-relative-dircreate-win-namespace-test.cjs` and registered `test:native-dircreate-win-namespace` plus its syntax check. On this Windows host, the new matrix passed: 11 malformed root forms were each rejected through both `openParentRelative` and `openRelative` (22 calls); 12 malformed relative forms were each rejected through both APIs (24 calls). Positive checks confirmed a normal drive-absolute root and one trailing root separator work. HANDLE count returned to baseline. Existing path-policy suite also passed all prior reserved-name, ADS, separator, traversal, and malformed-root cases.

Regression verification after adding the test: `npm run lint` exited 0; `npm test` exited 0 (42 core, 34 format/config, authenticated HTTP initialize 200, 36 URL-security checks); `test:native-dircreate-path-policy`, `test:native-dircreate-win-namespace`, and `test:native-dircreate-allocator-failures` all exited 0. No native C source change was needed for this step; edits are limited to the new test and `package.json`, with this handoff note.

Limits: this establishes fail-closed behavior for the tested forms on the current Windows host only. UNC, `\\\\?\\`, `\\\\.\\`, and `\\??\\` namespaces are unsupported by this drive-rooted prototype, not proven safe/compatible for future support. Read-only `fsutil fsinfo volumeinfo C:` identified the tested C: volume as NTFS, with named streams, reparse points, ACLs, Unicode, and case-sensitive directories supported. NTFS is the only provider tested so far; no ReFS/network/removable/cloud-provider compatibility testing has been done. No Production source/handlers, configured ROOTS, runtime settings, dependencies, services, tunnels, or global permissions were changed. Original recursive-create remains NOT ACCEPTED due to the confirmed outside-root escape; pinned prototype remains test-only / NOT ACCEPTED pending independent native review and broader filesystem/provider compatibility. Production remains NO-GO.


## NTFS hard-link alias boundary probe — 2026-11-01

Reviewed the isolated pinned prototype's regular-file open/read and identity-inspection paths. `readChildFromParent` and `inspectChildFromParent` open a child relative to the held parent, reject reparse points and directories, and report volume serial + file ID; they do not currently inspect `FILE_STANDARD_INFO.NumberOfLinks` or otherwise enumerate all hard-link names.

Added `.native-probe/handle-relative-hardlink-alias-probe.cjs` as a standalone characterization probe (intentionally not registered as a passing npm regression test, because the observed behavior is an unresolved policy question). On the current local NTFS volume, the probe created a disposable file outside the root and a hard link to the same file inside the root. Node confirmed both names shared the same volume/file identity and `nlink=2`. `openParentRelative` succeeded; both `readChildFromParent` and `inspectChildFromParent` accepted the inside alias as a regular, non-reparse file; the read returned the outside file's exact contents. After closing the parent, process HANDLE count returned to its baseline and the disposable fixture was removed. `node --check` and the standalone probe both exited 0.

Finding: path-relative traversal and reparse rejection do not by themselves prevent an in-root hard-link name from exposing the same file object that also has an outside-root name. This is not a demonstrated path traversal or reparse escape; it is a distinct aliasing boundary. Whether it is a security defect depends on the product's containment contract and who can create hard links in the workspace volume. If strict object-level confinement is required, a policy decision and mitigation are needed before acceptance. A simple `NumberOfLinks > 1` rejection is conservative but may reject legitimate in-root hard links; full hard-link-name enumeration/containment is more complex and provider-dependent. No mitigation was implemented in this step.

Scope: one disposable NTFS characterization only; no Production source/handlers, runtime settings, ROOTS, dependencies, services, tunnels, or global permissions changed. The original recursive-create implementation remains NOT ACCEPTED due to its confirmed outside-root escape. The pinned prototype remains test-only / NOT ACCEPTED pending independent native review, an explicit hard-link policy, and broader filesystem/provider compatibility. Production remains NO-GO.

## Private GitHub repository bootstrap and dependency alert — 2026-11-01

Created the independent private GitHub repository https://github.com/ijoolaie/Raya-MCP under the authenticated `ijoolaie` account. Default branch is `main`; local remote is `origin`. The initial import commit is `bf78a715ba16ed1d0e4a600af171f50aed628cbe` (101 files, 20,668 insertions). The initial remote branch SHA was independently checked against local HEAD after push.

The first reviewed import included the server/tool source, package manifests and lockfile, smoke/security tests, AGENTS/README/HANDOFF, roadmap/status/parity/design documents, agent instructions, and text/source artifacts for isolated native probes. The reviewed `.gitignore` excludes environment files, `raya-config.json`, logs/traces, backups, node_modules, downloads/tunnel binaries, build outputs, compiled native artifacts, duplicate security-validation copies, dated marketplace probe captures, and `to-iman-hand-off.md`. No excluded local files were deleted. A heuristic scan of 101 candidate text/source files found no recognized private-key, GitHub/OpenAI/AWS token, JWT, Cloudflare-key, or high-entropy secret-assignment patterns; this is not a guarantee that no secret exists.

Local verification before dependency remediation: `npm run lint` passed; `npm test` passed (42 core checks, 34 format/config checks, HTTP unauthorized/authenticated initialize, 36 URL-security checks). The test inventory reports 45 tools. Representative connected MCP calls succeeded, but not all 45 tools have been individually acceptance-tested.

After the first push, GitHub Dependabot opened alert #1 for GHSA-g3hv-75wg-m249 / CVE-2026-118764, a moderate minimatch globparts-amplification denial-of-service advisory. Local `npm ls minimatch glob archiver exceljs --all` found minimatch 3.1.5 and 5.1.9 below ExcelJS 4.4.0 / archiver 5.3.2. `npm audit --json` reports eight moderate transitive package records in the same dependency chain, zero high and zero critical. The advisory's patched minimatch version is 11.0.1. `npm audit fix --dry-run` proposed a semver-major ExcelJS downgrade to 4.1.1; this was not applied. No dependency or lockfile changes were made. Reachability from Raya's XLSX operations has not been established. See `docs/DEPENDENCY-SECURITY-20261101.md`; keep Dependabot alert #1 open until a compatible fix or justified mitigation is verified.

A later status check found a local uncommitted modification in `.native-probe/hardlink-sharing-experiment.c`; its diff was inspected and preserved, not staged or pushed. `to-iman-hand-off.md` remains ignored and local-only. Do not overwrite or discard either local artifact without review.

Phase 1 filesystem confinement remains IN PROGRESS / NOT ACCEPTED. The native HANDLE-relative work remains isolated test/probe code and is not integrated into Production handlers. Production filesystem confinement is not established as race-free; Production integration remains NO-GO.


## 2026-11-27 latest continuation handoff — Phase 1 / PR #19 and #20

### Current PRs and worktrees
- PR #19: Draft, separate test-only pinned-root Broker v2 slice; worktree %USERPROFILE%\Raya-Local-MCP-staging-20261126\broker-v2-ipc-acceptance-20261127.
- PR #20: Draft, not merged; branch research/broker-v2-read-ops-foundation-20261127; worktree %USERPROFILE%\Raya-Local-MCP-staging-20261126\broker-v2-read-ops-research-20261127; latest head ae0ea46126b4daee5d62e8ea2d5fafb94acabae5.
- Original dirty checkout %USERPROFILE%\local-mcp-bridge remains untouched. No production service, production ACL migration or workspace deployment was performed.

### PR #20 current research components
1. UTF-16 relative-path lexical gate (25 tests).
2. HANDLE-relative nested directory chain and same-HANDLE final regular-file open.
3. Multi-page HANDLE-relative directory enumeration (30 base assertions; 4 more when symlink creation is permitted).
4. Configured root registry and request-scoped HANDLE context (44 assertions). Service config supplies rootId/path pairs; READ_FILE and LIST_DIRECTORY use only relative paths; active contexts prevent registry shutdown.
5. Synthetic I/O lifecycle state model (34 assertions).
6. Monotonic request/per-frame deadline arithmetic (20 assertions).
7. Actual overlapped named-pipe cancellation and shared request/per-frame deadline reads (23 assertions).
8. Heap-owned four-operation reaper experiment (42 assertions).
9. RYA2 frame codec/response TX/RX sequencing (57 assertions).
10. REQUEST/ERROR payload schema (44 assertions).
11. Message-mode pipe frame transport, including REQUEST/ERROR (28 assertions).

All eleven native commands passed locally on Windows x64 / MSVC. File/directory/configured-root symbolic-link creation is skipped locally when the environment returns ERROR_PRIVILEGE_NOT_HELD (1314). The CI runner has exercised directory reparse creation; latest CI run #59 is pending for the new root-registry test.

### Important unresolved findings
- NumberOfLinks == 1 is a point-in-time observation. Windows permits a new hard link after the check while the file HANDLE remains open. This remains an explicit security acceptance question.
- Directory enumeration is not a snapshot: child creation succeeded while the directory HANDLE was open, even though directory rename was blocked. Serialize enumeration calls on one HANDLE; returned names are never authorization and must be reopened relative to the pinned parent.
- The test-only root registry does not validate owner/DACL, authenticate the caller, load production ROOTS, or integrate with Node handlers.
- Deadline arithmetic and actual overlapped read timeout/cancellation are tested, but the budget is not yet wired into the message-frame transport/reaper.
- REQUEST parser validates syntax, but rootId mapping and request HANDLE context remain test-only.
- ERROR code mapping from real Windows failures and full disconnect coverage at every protocol phase remain outstanding.
- Write/edit/move/rename/delete semantics and operation-family race/transaction/failure matrices are not accepted.

### Phase 1 status
IN PROGRESS / NOT ACCEPTED. Production filesystem confinement remains NO-GO.
All 15 registered production filesystem operations/modes remain unaccepted against the handle-relative / strict-single-link contract.

### Exact next actions
1. Poll GitHub Actions run #59 (run ID 45970700533). Fix any failure; do not claim CI acceptance until the whole job completes green.
2. If green, wire the monotonic deadline budget into asynchronous framed message-pipe ACK waits using the tested cancellation/reaper ownership model.
3. Add disconnect tests before header ACK, between DATA frames, during final ACK, and after END.
4. Continue operation-family acceptance and resolve the hard-link threat-model/enforcement decision.
5. Keep PR #19 and #20 Draft. Do not merge or connect them to Production before every Phase 1 acceptance gate is met.

## 2026-11-27 latest continuation handoff — end-to-end read-only slice

- PR #20 latest head: d6a896675f1500a3834879bbed64a68efd43228d; Draft, not merged.
- Added end-to-end test in message-pipe-frame-transport-tests.c: REQUEST frame → rootId parser → configured root registry → request-scoped HANDLE context → final file read → RESPONSE_HEADER/DATA/END frames → ACK for each frame. Message-mode suite now has 86 assertions.
- All eleven native test commands passed locally on Windows x64 / MSVC. CI run #59 completed green for preceding commit ae0ea46; run #60 (45971616128) is queued for latest head and must be polled.
- The framed message-mode test is synchronous. Deadline arithmetic and cancellation are separately tested with real overlapped reads but are not yet wired into framed ACK waits.
- Root registry remains test-only: no owner/DACL validation, caller authentication, production ROOTS loading or Node handler integration.
- Remaining Phase 1 blockers: hard-link mutation policy, directory enumeration snapshot limitations, asynchronous framed deadlines and disconnect tests at each phase, root owner/DACL and identity, write/edit/move/rename/delete operation families and their race/transaction matrices.
- Phase 1 remains IN PROGRESS / NOT ACCEPTED; all 15 registered production filesystem operations/modes remain unaccepted. PR #19 and #20 remain Draft; do not merge or connect to Production before the full acceptance gate passes.
- Worktree: %USERPROFILE%\Raya-Local-MCP-staging-20261126\broker-v2-read-ops-research-20261127. Original dirty checkout %USERPROFILE%\local-mcp-bridge remains untouched.

\n\n## 2026-11-27 current handoff — Phase 1 / PR #19 and #20\n\n### PR and worktrees\n- PR #19: Draft, separate test-only pinned-root Broker v2 slice; not merged.\n- PR #20: Draft, not merged; branch research/broker-v2-read-ops-foundation-20261127.\n- Current pushed PR #20 head before this increment: d74c23c4213c518db768a84771a1d48f290c74da.\n- Current worktree: C:\\Users\\Ali\\Raya-Local-MCP-staging-20261126\\broker-v2-read-ops-research-20261127.\n- Original dirty checkout C:\\Users\\Ali\\local-mcp-bridge remains untouched.\n\n### Test-only native work\n- UTF-16 relative-path lexical gate; HANDLE-relative directory chain and final-file open; bounded directory enumeration.\n- Configured root registry and request-scoped HANDLE context.\n- Five read-only operation contracts: READ_FILE, LIST_DIRECTORY, GET_FILE_INFO, READ_FILE_CHUNK, READ_FILE_TAIL. REQUEST fixed header is 20 bytes with 64-bit offset and 32-bit length. Reads and metadata use the same validated final-file HANDLE. Root-level LIST_DIRECTORY obtains an independent root HANDLE view via GetFinalPathNameByHandleW plus CreateFileW and accepts it only after exact volume serial and 128-bit file ID comparison; this prevents shared enumeration cursors.\n- RYA2 frame codec, REQUEST/ERROR payload validation, bounded response TX/RX state machine, message-mode transport and end-to-end READ_FILE slice.\n- Synthetic I/O lifecycle, monotonic deadline arithmetic, actual overlapped pipe cancellation, heap-owned reaper experiment.\n- The latest overlapped message-mode ACK-read experiment applies one request deadline plus per-frame cap. On timeout it transfers heap-owned OVERLAPPED/event/buffer/pipe HANDLE to a per-operation reaper thread and returns with a caller-owned completion ticket. The reaper frees resources only after terminal completion; a four-operation cap rejects the fifth. This is one thread per timed-out operation, not a shared persistent reaper or final IOCP design, and is not integrated into the full framed transport.\n\n### Local validation\n- Twelve native build/test commands pass locally on Windows x64/MSVC.\n- Counts: lexical path 25; directory enumeration 39; root registry/request contexts 67; I/O lifecycle 34; deadline arithmetic 20; overlapped cancellation 23; heap reaper 42; frame codec 57; REQUEST/ERROR 62; message-mode transport 109; overlapped message-mode ACK read 58. HANDLE-chain suite passed.\n- The new overlapped message-mode test passed four consecutive runs.\n- Some symbolic-link fixtures are explicitly SKIP locally because Windows returned ERROR_PRIVILEGE_NOT_HELD (1314); these are not counted as passes.\n- GitHub Actions run #63 (45973916065) is fully green for d74c23c, including all native steps, npm audit, syntax, modular verification and MCP tests. The current uncommitted increment must be committed/pushed and its own CI observed.\n\n### Unresolved Phase 1 gates\n- Hard-link count is an admission-time observation; Windows allows a new link after the check while the same HANDLE remains open. Security policy decision remains open.\n- Directory enumeration is not snapshot-consistent under concurrent child mutation.\n- Test root registry does not validate owner/DACL, authenticate callers or load production ROOTS.\n- Full framed transport remains synchronous. The overlapped message-mode helper is not integrated into all TX/RX/ACK paths and does not use a persistent reaper.\n- workspace_roots/workspace_list, read_multiple_files, filename/content search, write/edit/create/move/rename/delete operations remain unimplemented or unaccepted in this native slice.\n- All 15 production filesystem operations/modes remain unaccepted. Phase 1 is IN PROGRESS / NOT ACCEPTED; Production confinement is NO-GO.\n\n### Next actions\n1. Commit/push the overlapped message-mode experiment and observe its complete CI run.\n2. Integrate the tested per-operation reaper into every framed ACK wait, then compare shared reaper queue and IOCP alternatives.\n3. Wire deadlines/cancellation/reaper into every framed REQUEST/RESPONSE/ACK/ERROR operation and add async disconnect/race tests.\n4. Design and test remaining read/list/search operation families, then write/edit/create/move/rename/delete with transaction/race/failure matrices.\n5. Resolve hard-link policy and production root owner/DACL/client identity before any Production integration.\n\nNo Production service installation, production ACL migration, real workspace deployment or Node handler integration was performed.\n

## 2026-11-27 current handoff — Phase 1 / PR #19 and #20

### PR and worktrees
- PR #19: Draft, separate test-only pinned-root Broker v2 slice; not merged.
- PR #20: Draft, not merged; branch research/broker-v2-read-ops-foundation-20261127.
- Current pushed PR #20 head before this increment: d74c23c4213c518db768a84771a1d48f290c74da.
- Current worktree: %USERPROFILE%\Raya-Local-MCP-staging-20261126\broker-v2-read-ops-research-20261127.
- Original dirty checkout %USERPROFILE%\local-mcp-bridge remains untouched.

### Test-only native work
- UTF-16 relative-path lexical gate; HANDLE-relative directory chain and final-file open; bounded directory enumeration.
- Configured root registry and request-scoped HANDLE context.
- Five read-only operation contracts: READ_FILE, LIST_DIRECTORY, GET_FILE_INFO, READ_FILE_CHUNK, READ_FILE_TAIL. REQUEST fixed header is 20 bytes with 64-bit offset and 32-bit length. Reads and metadata use the same validated final-file HANDLE. Root-level LIST_DIRECTORY obtains an independent root HANDLE view via GetFinalPathNameByHandleW plus CreateFileW and accepts it only after exact volume serial and 128-bit file ID comparison; this prevents shared enumeration cursors.
- RYA2 frame codec, REQUEST/ERROR payload validation, bounded response TX/RX state machine, message-mode transport and end-to-end READ_FILE slice.
- Synthetic I/O lifecycle, monotonic deadline arithmetic, actual overlapped pipe cancellation, heap-owned reaper experiment.
- The latest overlapped message-mode ACK-read experiment applies one request deadline plus per-frame cap. On timeout it transfers heap-owned OVERLAPPED/event/buffer/pipe HANDLE to a per-operation reaper thread and returns with a caller-owned completion ticket. The reaper frees resources only after terminal completion; a four-operation cap rejects the fifth. This is one thread per timed-out operation, not a shared persistent reaper or final IOCP design, and is not integrated into the full framed transport.

### Local validation
- Twelve native build/test commands pass locally on Windows x64/MSVC.
- Counts: lexical path 25; directory enumeration 39; root registry/request contexts 67; I/O lifecycle 34; deadline arithmetic 20; overlapped cancellation 23; heap reaper 42; frame codec 57; REQUEST/ERROR 62; message-mode transport 109; overlapped message-mode ACK read 58. HANDLE-chain suite passed.
- The new overlapped message-mode test passed four consecutive runs.
- Some symbolic-link fixtures are explicitly SKIP locally because Windows returned ERROR_PRIVILEGE_NOT_HELD (1314); these are not counted as passes.
- GitHub Actions run #63 (45973916065) is fully green for d74c23c, including all native steps, npm audit, syntax, modular verification and MCP tests. The current uncommitted increment must be committed/pushed and its own CI observed.

### Unresolved Phase 1 gates
- Hard-link count is an admission-time observation; Windows allows a new link after the check while the same HANDLE remains open. Security policy decision remains open.
- Directory enumeration is not snapshot-consistent under concurrent child mutation.
- Test root registry does not validate owner/DACL, authenticate callers or load production ROOTS.
- Full framed transport remains synchronous. The overlapped message-mode helper is not integrated into all TX/RX/ACK paths and does not use a persistent reaper.
- workspace_roots/workspace_list, read_multiple_files, filename/content search, write/edit/create/move/rename/delete operations remain unimplemented or unaccepted in this native slice.
- All 15 production filesystem operations/modes remain unaccepted. Phase 1 is IN PROGRESS / NOT ACCEPTED; Production confinement is NO-GO.

### Next actions
1. Commit/push the overlapped message-mode experiment and observe its complete CI run.
2. Integrate the tested per-operation reaper into every framed ACK wait, then compare shared reaper queue and IOCP alternatives.
3. Wire deadlines/cancellation/reaper into every framed REQUEST/RESPONSE/ACK/ERROR operation and add async disconnect/race tests.
4. Design and test remaining read/list/search operation families, then write/edit/create/move/rename/delete with transaction/race/failure matrices.
5. Resolve hard-link policy and production root owner/DACL/client identity before any Production integration.

No Production service installation, production ACL migration, real workspace deployment or Node handler integration was performed.

## 2026-11-27 latest continuation state — rootless workspace discovery

- PR #20 remains Draft/unmerged. Remote head at last confirmed check: 78c87be289a4cf5423479bfd6e5670a26a6bae34. CI run #67 for that exact head was green; local changes described below are not yet pushed, so they have no CI result yet.
- New rootless operation WORKSPACE_ROOTS (code 6): REQUEST must carry empty rootId/path and zero offset/length. The configured root registry returns only stable root IDs, encoded as u16 count + repeated u8 length and ASCII ID. Absolute paths are never returned. This metadata operation is separate from request-scoped filesystem HANDLE contexts.
- Added actual message-mode named-pipe harness path for WORKSPACE_ROOTS: sends rootless REQUEST, decodes schema, gets IDs from registry, transfers bounded response through RESPONSE_HEADER/DATA/END with per-frame ACKs, and byte-compares the received IDs.
- Current local test counts after all eleven native commands: lexical 25; HANDLE chain passes; directory enumeration 39 (symbolic-link case skipped locally due ERROR_PRIVILEGE_NOT_HELD 1314); root registry/request contexts 72 (configured-root symbolic-link case skipped for same reason); lifecycle model 34; deadline arithmetic 20; overlapped pipe cancellation 23; heap reaper 42; frame codec 57; REQUEST/ERROR 69; message-pipe transport 123. All passed locally on Windows x64/MSVC.
- All changes are isolated in %USERPROFILE%\Raya-Local-MCP-staging-20261126\broker-v2-read-ops-research-20261127. The dirty original checkout remains untouched.
- Next: review and commit the local WORKSPACE_ROOTS changes; push PR #20 Draft; poll CI for the new head. Then connect the monotonic deadline budget to actual asynchronous frame/ACK transport and add cancellation/disconnect tests. Do not claim Production acceptance.
- Important residuals remain: hard-link count is point-in-time only; enumeration is not a snapshot; root registry lacks owner/DACL and client identity validation; metadata operation has test harness only, no production dispatch/UI; async message transport deadline wiring is not implemented; all 15 production filesystem operations/modes remain unaccepted.
- Phase 1: IN PROGRESS / NOT ACCEPTED. Production filesystem confinement: NO-GO.
## 2026-11-27 workspace_list aggregate adapter

- Added raya_root_registry_list_roots/raya_workspace_list_free to the isolated Broker v2 read research. It returns one bounded first page per configured root, using a separate identity-verified root HANDLE view for each. Per-root failures map to bounded error categories and do not suppress other roots. The active registry reference blocks shutdown until enumeration completes.
- Each root page is capped at 64 entries; a second-page probe sets truncated. It returns rootId and relative entry names only, never absolute paths. No continuation token/session exists yet.
- Root registry/context/workspace_list suite: 83 passed, 0 failed locally. This advances workspace_list only to Partial research evidence, not Production acceptance.
- Next after this: run all thirteen native commands; update PR #20 and matrix; CI for current head must be green. Then define continuation semantics or retain this as an explicitly bounded summary, and move to caller identity/root owner-DACL acceptance.
## 2026-11-27 configured-root security policy adapter

- Added raya_validate_root_security and raya_root_registry_init_secure. The validator checks owner SID and exact protected DACL from the already-open root HANDLE: service/SYSTEM/Administrators full, authorized client read-only, exactly four inheritable allow ACEs, no unknown/duplicate/broad ACEs.
- Secure registry initialization closes all opened roots if any root fails validation. New root-security-policy test passes 31 assertions locally.
- The fixture uses current process user SID as a synthetic service identity and LocalService as client. It does not authenticate the actual service or named-pipe peer; production client.policy loading, service identity validation and token/session binding remain open.
- New CI step was added for this test; run all thirteen native commands and poll the new CI run after push.

## 2026-11-28 Phase 1 continuation handoff — architecture approved

- User approved ADR-0001: dedicated service identity owns protected workspace roots; client direct access is read-only; all mutations are Broker-mediated; client/root policy comes from an independent service-owned config directory; named-pipe identity is derived from the OS token/session; reads are returned from service-private snapshots; unsupported operations fail closed.
- ADR: `docs/ADR-0001-service-owned-workspace-roots.md`.
- Active isolated clone: `%USERPROFILE%\Raya-Local-MCP-staging-20261126\phase1-implementation-20261128`.
- Active branch: `phase1/filesystem-confinement-completion-20261128`.
- PR #20 read-operation foundation is merged into this local branch. PR #19 pinned-read/service probe files are imported selectively; the PR #19 HANDOFF conflict was intentionally not merged. The imported probe is still test-only.
- The current service probe has actual service identity checks, independent config directory, client SID/session policy, named-pipe peer authentication and private read snapshots, but it still serves a legacy one-root text request. The read-operations harness has a multi-root registry and framed transport but is not connected to that service. This integration gap is the next implementation target.
- No test was rerun during this continuation. Previously successful elevated acceptance and native suites remain historical evidence for their exact unchanged commits only.
- No real workspace ACL/owner migration, production deployment, production handler integration, or changes to the original checkout were performed or authorized. Production remains NO-GO; Phase 1 remains IN PROGRESS / NOT ACCEPTED.


## 2026-11-28 integrated read implementation checkpoint

- New registry API: `raya_root_registry_init_secure_handles` in `.native-probe/broker-v2-read-ops/root-registry.c/.h`. It accepts already-pinned root HANDLEs, duplicates and validates them, keeps caller HANDLE ownership unchanged, and atomically rejects partial invalid root sets.
- New focused test: `.native-probe/broker-v2-read-ops/build-pinned-handle-registry-focused-tests.cmd` / `pinned-handle-registry-focused-tests.c`; latest run: 10 passed, 0 failed. Do not rerun the old full root-security suite for this API.
- New integrated service copy: `.native-probe/broker-v2-integrated-read`. It is based on the prior isolated service probe but uses unique service/fixture names. The service passes its pinned root HANDLE into the registry; `READ fixture` now reads via a request-scoped registry context and returns bytes from the service-private snapshot.
- `build.cmd` succeeded under MSVC `/W4 /WX`. Elevated end-to-end acceptance has NOT run because this execution context is not elevated. The exact runner is `.native-probe/broker-v2-integrated-read/run-elevated-acceptance.ps1`; run it from an elevated PowerShell session. It skips unchanged standalone peer-auth and I/O-cancel suites and exercises actual peer authentication through the integrated request path.
- This is not the final binary framed protocol integration, does not yet load a multi-root config file, and supports only one read request/root fixture. Other 14 operation modes remain unaccepted. No Production integration or real workspace migration.
- No test was run against the original checkout. Original `%USERPROFILE%\local-mcp-bridge` remains untouched. Production remains NO-GO.

## 2026-11-28 — integrated Broker read Elevated acceptance PASS

User ran `.native-probe/broker-v2-integrated-read/run-elevated-acceptance.ps1` from an elevated PowerShell session after commit `6da70f3`. Observed evidence:

- Service created and ran as `NT SERVICE\RayaFsBrokerV2Integrated20261128`; service process ExitCode 0.
- `PASS read-only configured root`; `PASS unknown root rejected`; `PASS unsupported operation rejected`; `PASS caller-supplied absolute path rejected`.
- Independent config and protected root each rejected an over-broad Everyone Modify DACL and passed again after restoration.
- Restricted-token checks denied file data write, WRITE_DAC, WRITE_OWNER, FILE_WRITE_ATTRIBUTES, directory FILE_ADD_FILE, broker image GENERIC_WRITE, and hard-link creation into the protected fixture.
- Pinned-root acceptance completed after the configured root path was renamed/replaced with a decoy; service continued to use its pinned original root HANDLE.
- `BROKER_V2_PINNED_ROOT_ACCEPTANCE_PASS` and `BROKER_V2_INTEGRATED_READ_ACCEPTANCE_COMPLETED` observed.
- Cleanup verified service absent, zero broker processes, original/renamed fixtures absent, image absent, and build outputs absent (`CLEANUP_VERIFIED`).

This accepts the isolated one-root legacy-text authenticated read vertical slice only. It does NOT accept the binary framed transport, dynamic multi-root configuration, or any of the 15 Local MCP operations. Phase 1 remains IN PROGRESS / NOT ACCEPTED; Production remains NO-GO. Next integration gate is binary message-mode framed request/response transport in the same authenticated service process, followed by trusted multi-root config and operation-by-operation acceptance. Do not rerun this successful Elevated test unless the integrated service code or its security dependencies change.
## 2026-11-28 binary-framed integrated Broker acceptance PASS

User ran `.native-probe/broker-v2-integrated-read/run-framed-acceptance.ps1` from an elevated PowerShell session after commit `2b5d1ec`. Observed evidence:

- MSVC build completed for `broker-v2.c`, `relative-path.c`, `handle-chain.c`, `read-frame.c`, `root-registry.c`, service-account helper and security-negative helper.
- Disposable service created as `NT SERVICE\RayaFsBrokerV2Integrated20261128`; fixture prepared and protected service image installed.
- `PASS binary framed read-only configured root`.
- `PASS binary framed unknown root rejected`.
- `PASS known but unsupported operation rejected with ERROR frame`.
- `PASS WORKSPACE_ROOTS exposes configured IDs only`.
- `BROKER_V2_BINARY_FRAMED_PROTOCOL_ACCEPTANCE_PASS` observed.
- Cleanup completed and verified service absent, zero Broker processes, fixture/renamed fixture/image absent and build outputs absent (`CLEANUP_VERIFIED`).

This accepts the isolated one-root binary-framed authenticated read + root-ID enumeration vertical slice only. It does not accept dynamic multi-root configuration, other filesystem operations, full async deadline/cancellation behavior in this integrated service, or Node/production dispatch. Phase 1 remains IN PROGRESS / NOT ACCEPTED; Production remains NO-GO. Do not rerun this successful focused framed acceptance unless its code or security dependencies change.
## 2026-11-28 trusted root policy loader (Elevated acceptance pending)

- Replaced the integrated probe's compile-time root path / hard-coded `fixture` registration with a strict `roots.policy` loader read relative to the already pinned service-owned config directory.
- Root directory names are single direct-child components opened relative to the pinned `ProgramData` HANDLE using the existing `OBJ_DONT_REPARSE` directory opener. Absolute paths, separators, traversal components, malformed records, invalid IDs and more than eight roots are rejected.
- Each root is checked for the exact protected service-owner/client-read-only DACL and supplied to `raya_root_registry_init_secure_handles`; the registry duplicates and revalidates the already-open HANDLEs. No request path or client-supplied root path is used.
- Fixture preparation now creates protected `roots.policy`; cleanup removes it. Current fixture still declares one root, so multi-root positive/negative acceptance is not yet established.
- MSVC `/W4 /WX` build and `git diff --check` pass. The new root-policy loading path changes a security-critical startup dependency and requires a fresh focused Elevated acceptance before it can be accepted. Prior successful framed and legacy acceptance evidence is not repeated or promoted to this new code.
- Phase 1 remains IN PROGRESS / NOT ACCEPTED; Production remains NO-GO.
## 2026-11-28 trusted roots.policy loader — Elevated framed acceptance PASS

User reran `.native-probe/broker-v2-integrated-read/run-framed-acceptance.ps1` after the trusted root-policy loader change. Observed output:

- MSVC build passed for Broker, relative-path, HANDLE-chain, frame codec, root registry, service-account helper and security-negative helper.
- Disposable service created as `NT SERVICE\RayaFsBrokerV2Integrated20261128`; fixture and image setup completed.
- `PASS binary framed read-only configured root`.
- `PASS binary framed unknown root rejected`.
- `PASS known but unsupported operation rejected with ERROR frame`.
- `PASS WORKSPACE_ROOTS exposes configured IDs only`.
- `BROKER_V2_BINARY_FRAMED_PROTOCOL_ACCEPTANCE_PASS`.
- Cleanup completed; `CLEANUP_VERIFIED` confirmed service absent, zero Broker processes, fixture/renamed fixture/image absent and build outputs absent.

This specifically revalidates service startup and root registration through the protected `roots.policy` loader. It accepts only the current one-root configuration and the framed READ_FILE/WORKSPACE_ROOTS vertical slice. It does not establish multi-root behavior, malformed/duplicate policy rejection by runtime acceptance, the other filesystem operations, full async cancellation/deadline integration, or Node/production dispatch. Phase 1 remains IN PROGRESS / NOT ACCEPTED; Production remains NO-GO. Do not repeat this focused test unless its code or security dependencies change.
## 2026-11-28 two-root framed acceptance prepared (Elevated run pending)

- Expanded the disposable `roots.policy` fixture from one root to two independently protected roots: `fixture` and `archive`, each with a distinct payload.
- The framed client now verifies reads from both configured root IDs, rejects an unknown third ID, and verifies that `WORKSPACE_ROOTS` returns exactly the two configured IDs in policy order without paths.
- Extended collision guards and cleanup inventories for the second disposable root. Cleanup removes both root payloads and directories; no persistent fixture is intended.
- MSVC `/W4 /WX` build passed after these changes. PowerShell syntax checks passed for the framed runner, setup and cleanup scripts. The build outputs were then removed and `CLEANUP_VERIFIED` confirmed no service/process/fixture/image/build output remained.
- This is implementation/build evidence only. The new two-root runtime behavior has NOT yet been run Elevated and is not accepted. The next action is the focused `run-framed-acceptance.ps1` Elevated run. Phase 1 remains IN PROGRESS / NOT ACCEPTED; Production remains NO-GO.
## 2026-11-28 two-root framed Broker acceptance PASS (Elevated)

User ran `.native-probe/broker-v2-integrated-read/run-framed-acceptance.ps1` Elevated after expanding the trusted policy fixture to two roots. Observed results:

- MSVC build passed for Broker, relative-path, HANDLE-chain, frame codec, root registry, service-account helper and security-negative helper.
- Disposable service created and fixture/image setup completed.
- `PASS binary framed read-only configured root` (`fixture`).
- `PASS binary framed read-only second configured root` (`archive`).
- `PASS binary framed unknown root rejected`.
- `PASS known but unsupported operation rejected with ERROR frame`.
- `PASS WORKSPACE_ROOTS exposes exactly two configured IDs`.
- `BROKER_V2_BINARY_FRAMED_PROTOCOL_ACCEPTANCE_PASS`.
- Cleanup completed; `CLEANUP_VERIFIED` confirmed service absent, zero Broker processes, fixture/renamed fixture/image absent and build outputs absent.

This accepts the tested two-root trusted-policy loading and binary-framed READ_FILE/WORKSPACE_ROOTS vertical slice only. It does not accept malformed/duplicate policy rejection, more than two roots, the remaining Local MCP operations, full async cancellation/deadline integration, or Node/production dispatch. Phase 1 remains IN PROGRESS / NOT ACCEPTED; Production remains NO-GO. Do not repeat this focused test unless its code or security dependencies change.
## 2026-11-28 roots.policy negative acceptance PASS (Elevated)

- Added .native-probe/broker-v2-integrated-read/run-roots-policy-negative-acceptance.ps1.
- The disposable service-startup test covers duplicate root IDs, missing/multiple separators, invalid root-ID characters, traversal in a root leaf, blank records, nonexistent root directories, more than the eight-root registry limit, and an empty policy.
- User ran the script Elevated: all nine invalid policies were rejected by actual service startup with nonzero exit codes; the security descriptor remained unchanged across content rewrites.
- The known-good two-root policy was restored and revalidated: framed reads from both roots passed, unknown root was rejected, unsupported operation returned a structured ERROR frame, and WORKSPACE_ROOTS exposed exactly two IDs.
- Observed BROKER_V2_ROOTS_POLICY_NEGATIVE_ACCEPTANCE_PASS and CLEANUP_VERIFIED service=absent brokerProcesses=0 fixture=absent renamedFixture=absent image=absent buildOutputs=absent.
- Phase 1 remains IN PROGRESS / NOT ACCEPTED; Production remains NO-GO. Do not repeat this focused test unless its code or security dependencies change.

## 2026-11-28 — framed READ_FILE_CHUNK implementation (Elevated acceptance pending)

- Extended the isolated integrated Broker dispatch to accept READ_FILE_CHUNK in addition to READ_FILE.
- The chunk request uses the existing overflow-safe offset/length request contract and the existing request-scoped validated file HANDLE. The Broker reads only the requested range, copies those bytes to a service-private snapshot, and sends the snapshot bytes through the existing framed RESPONSE_HEADER/DATA/END + ACK transport.
- Extended the framed client acceptance path with a 13-byte read at offset 7 and an exact byte-for-byte assertion against the fixture payload.
- MSVC x64 build via .native-probe/broker-v2-integrated-read/build.cmd passed with /W4 /WX; git diff --check passed.
- The current tool process is not elevated, so the focused .native-probe/broker-v2-integrated-read/run-framed-acceptance.ps1 runtime test was not run. It now includes the new chunk case because it invokes --client-test. Do not mark file_read_chunk accepted until the Elevated runner passes.
- No production dispatcher, legacy fallback, configured root, ACL, service, dependency, or production source was changed. Phase 1 remains IN PROGRESS / NOT ACCEPTED; Production remains NO-GO.
## 2026-11-28 — Elevated framed READ_FILE_CHUNK acceptance passed

User ran .native-probe/broker-v2-integrated-read/run-framed-acceptance.ps1 elevated and supplied the complete output. It rebuilt all native components and reported:
- PASS binary framed read-only configured root
- PASS binary framed read-only second configured root
- PASS binary framed bounded file chunk (13 bytes at offset 7, exact byte comparison)
- PASS binary framed unknown root rejected
- PASS known but unsupported operation rejected with ERROR frame
- PASS WORKSPACE_ROOTS exposes exactly two configured IDs
- BROKER_V2_BINARY_FRAMED_PROTOCOL_ACCEPTANCE_PASS
- CLEANUP_VERIFIED service=absent brokerProcesses=0 fixture=absent renamedFixture=absent image=absent buildOutputs=absent

This closes the Elevated runtime gate for the isolated Broker READ_FILE_CHUNK vertical slice only. The Local MCP production offsetBytes/nextOffsetBytes/totalBytes/done/base64 mapping, cross-request chunk continuity/mutation semantics, dispatcher integration, and remaining operation acceptance are still open. No production acceptance is implied.
## 2026-11-28 — framed READ_FILE_TAIL and GET_FILE_INFO implementation (Elevated acceptance pending)

- Added authenticated Broker dispatch for READ_FILE_TAIL. It uses the existing request-scoped validated regular-file HANDLE, bounded byte-suffix read (request.length <= 256 KiB), service-private snapshot, and framed response/ACK transport. The client acceptance runner requests the final 16 bytes and compares them exactly.
- Added authenticated Broker dispatch for GET_FILE_INFO. It serializes a fixed 48-byte record from the same validated regular-file HANDLE: size, link count, attributes, creation/access/write FILETIMEs, and directory/reparse/delete-pending flags. Metadata requests are not artificially limited by the 256 KiB content-read cap. The client acceptance runner validates fixture size, one link, normal attributes, and clear flags.
- MSVC x64 `/W4 /WX` build passed after these changes. `npm run lint`, `npm test` and `git diff --check` passed.
- Elevated framed runtime acceptance has not yet been run because the connected PowerShell process is not elevated. The updated `.native-probe/broker-v2-integrated-read/run-framed-acceptance.ps1` includes both new cases; do not mark either operation accepted until the user-run script passes and cleanup is verified.
- Scope limitations remain: READ_FILE_TAIL is currently byte-suffix semantics, not production line-count/UTF-8-boundary semantics; GET_FILE_INFO currently admits regular files only, not directories/reparse entries. `read_multiple_files` still has no native batch request/response contract and remains unintegrated. The Node Local MCP dispatcher is not connected to this test-only Broker, and no path-based fallback or Production integration was added.
- Phase 1 remains IN PROGRESS / NOT ACCEPTED; Production remains NO-GO.
## 2026-11-28 integrated Broker read acceptance update

- The isolated `.native-probe/broker-v2-integrated-read` service now dispatches `READ_FILE`, `READ_FILE_CHUNK`, `READ_FILE_TAIL`, `GET_FILE_INFO`, and rootless `WORKSPACE_ROOTS` through the framed protocol. This remains a test-only service vertical slice, not production Local MCP integration.
- Elevated Windows acceptance passed after correcting the metadata test to allow benign regular-file attributes (observed `0x00002020`, ARCHIVE plus NOT_CONTENT_INDEXED) while continuing to reject DIRECTORY and REPARSE_POINT. The test verified 48-byte metadata response, exact file size (54), one link, and zero flags.
- User-run elevated output ended with `BROKER_V2_BINARY_FRAMED_PROTOCOL_ACCEPTANCE_PASS` and `CLEANUP_VERIFIED service=absent brokerProcesses=0 fixture=absent renamedFixture=absent image=absent buildOutputs=absent`.
- The acceptance runner also passed configured-root reads, second-root reads, bounded chunk read, bounded byte-tail read, unknown-root rejection, unsupported-operation ERROR framing, and exact two-ID WORKSPACE_ROOTS response.
- The earlier metadata failure was a test expectation defect: it required `FILE_ATTRIBUTE_NORMAL`, while the real file reported valid benign attributes `0x00002020`. No Broker metadata encoding change was needed for this correction; only the test's attribute predicate and failure diagnostics changed.
- `GET_FILE_INFO` passed only in this isolated regular-file framed test vertical slice; this is not full operation acceptance. Directory/reparse semantics, production response mapping, dispatcher integration, and full operation-level race/lifecycle acceptance remain open. `READ_FILE_TAIL` is still a bounded byte suffix, not the production line/UTF-8 tail contract. Local MCP `file_read_chunk` response mapping is now implemented behind optional Broker mode; the new native client requires Elevated end-to-end acceptance. Cross-request file identity/version continuity remains open.
- Local `npm run lint`, `npm test`, MSVC build, and `git diff --check` passed during this correction cycle. No changes were pushed to GitHub or integrated into Production.

## 2026-11-28 Local MCP Broker-backed file_read_chunk implementation (Elevated acceptance pending)

- Added a Windows native client under `packages/raya-local-mcp/native/broker-client`. It uses local message-mode named-pipe I/O, the framed protocol codec, request/response validation, per-frame ACKs, 5-second I/O timeouts, a 12-second operation deadline, binary-only stdout, and a strict local `\\.\pipe\` name check. The client is built with `npm --workspace @ijoolaie/local-mcp run build:broker-client`; generated `.exe` output is not committed.
- Added `packages/raya-local-mcp/src/broker-client.mjs` and wired `file_read_chunk` to it when `RAYA_BROKER_REQUIRED=true` or any Broker configuration variable is present. In Broker mode, incomplete/invalid configuration, unavailable service, protocol errors, and Broker errors fail closed; the handler does not fall back to Node filesystem reads. When Broker mode is not configured, the pre-existing legacy handler remains enabled for compatibility and must not be mistaken for production Broker enforcement.
- Broker root IDs map to unique absolute paths that must be an exact subset of `MCP_ALLOWED_ROOTS`. Relative paths are derived locally and validated; Broker remains authoritative through its protected roots policy, authenticated peer identity, and pinned root/file HANDLEs.
- Extended the integrated Broker chunk response v1 to carry `totalBytes:u64-le`, `offsetBytes:u64-le`, then chunk bytes. The size and content are obtained from the same request-scoped validated file HANDLE. Chunk requests can reach EOF and are clamped to available bytes; offsets beyond EOF are rejected. The chunk payload is capped at 256 KiB including its 16-byte envelope (maximum content 262,128 bytes).
- Local MCP maps the response to `offsetBytes`, `nextOffsetBytes`, `totalBytes`, `done`, and `contentBase64`. Each call opens a new request-scoped HANDLE; cross-call identity/version continuity is not yet provided. A caller can detect size changes by comparing `totalBytes`, but same-size content mutation between calls is not fully detectable.
- Extended `run-framed-acceptance.ps1` to build the native client and run `node-broker-client-acceptance.mjs` while the disposable Elevated Broker service is active. The Node acceptance covers offset chunks, short final chunks, exact EOF, and path escape rejection. This new runtime path has not yet been run Elevated; prior green Broker evidence predates the envelope change and native client integration.
- Verified locally: native MSVC `/W4 /WX` client and Broker builds; `npm --workspace @ijoolaie/local-mcp run build:broker-client`; `npm run lint`; `npm test` including Broker config/fail-closed tests; and `git diff --check`. The configuration smoke also confirmed that a missing service fails closed. These checks do not replace the pending Elevated end-to-end test.
- Production remains NO-GO. The service still uses test-only fixed service/pipe/configuration/fixture names; there is no stable installer, production root-policy provisioning, service lifecycle integration, or default Broker-required deployment. No push, PR update, or Production change was made.
- Contract divergence to resolve before acceptance: `.native-probe/broker-v2-read-ops/read-only-operation-contracts.md` currently specifies that READ_FILE_CHUNK rejects a range extending beyond EOF. This integrated probe instead clamps to the remaining bytes to preserve the existing Local MCP chunk contract. Treat clamp-at-EOF as provisional until the operation contract and its tests are formally aligned.

## 2026-11-28 Elevated end-to-end Local MCP → Broker file_read_chunk acceptance PASS

User ran `.native-probe/broker-v2-integrated-read/run-framed-acceptance.ps1` in an elevated PowerShell session. The supplied output confirms:
- MSVC build passed for Broker, protocol/handle/root-registry components, service-account helper and security-negative helper.
- Disposable service and fixture/image setup succeeded.
- Existing Broker acceptance passed: configured root, second configured root, bounded chunk, short final chunk, byte tail, regular-file metadata, unknown-root rejection, unsupported-operation ERROR frame, and exact two-ID WORKSPACE_ROOTS.
- The native Local MCP Broker client built successfully.
- Actual MCP `tools/call` succeeded through `file_read_chunk` → Local MCP handler → native Windows client → authenticated Broker.
- Offset chunk envelope, short final chunk, exact EOF empty completed response, and out-of-root rejection all passed.
- `BROKER_V2_BINARY_FRAMED_PROTOCOL_ACCEPTANCE_PASS` and `CLEANUP_VERIFIED service=absent brokerProcesses=0 fixture=absent renamedFixture=absent image=absent buildOutputs=absent` were reported.

This closes the Elevated end-to-end runtime gate for the isolated `file_read_chunk` vertical slice. It does NOT complete Phase 1 or production acceptance. Remaining gates include resolving the documented EOF overrun contract discrepancy, cross-request file identity/version continuity and mutation semantics, stable configurable production service/pipe/root-policy lifecycle, and integration/acceptance of the remaining filesystem operations. Broker mode remains opt-in; legacy fallback remains when it is not configured. Production remains NO-GO. No push, PR update, merge, or Production change was made.

## 2026-11-29 handoff — constrained filesystem worklist items 1–4

### Authorization boundary
The user explicitly authorized only items 1–4 of the eight-item filesystem completion worklist. Do not start item 5 until the user says so. Items 5–8 are not started. Do not interpret worklist item numbers as PROJECT-ROADMAP phase numbers.

### Active isolated workspace
%USERPROFILE%\Raya-Local-MCP-staging-20261126\phase1-implementation-20261128

Original repository %USERPROFILE%\local-mcp-bridge remains untouched. No commit/push/merge or PR state change.

### Current implementation
- Snapshot: independent absolute expiry and 24 repeated expiry/quota-release component checks pass. Updated Elevated runner includes exact service-account DACL inspection and forced Broker termination/delete-on-close verification. HTTP harness includes two sessions and cross-session token rejection plus session DELETE close path. These new end-to-end cases await a fresh elevated run. Other provider coverage and stable production service lifecycle remain open.
- read_file_tail: existing native byte-tail retained; response now includes total size and actual offset. Local MCP implements line count, CRLF/LF and truncated leading UTF-8 sequence handling. Direct/MCP tests are in the updated runner.
- get_file_info: native client and Local MCP Broker-mode dispatch decode the existing 48-byte metadata contract.
- read_multiple_files: native operation ID 10 and authenticated batch contract; 1–20 paths, one configured root per batch, 256 KiB per file, 1 MiB aggregate content, independent per-file errors. Local MCP integration and acceptance cases are present.
- Directory/Search: LIST_DIRECTORY Broker dispatch uses existing handle-relative directory-chain and page-enumeration primitives; max 1–2000 entries and explicit truncation. Local MCP recursive directory listing and content search use Broker calls in Broker mode. Search pagination/expiry uses the existing local search-session store. Filename search is intentionally not implemented; it belongs to worklist item 6.
- No item 5 Write/Create/Move integration, item 6 upload/filename search, item 7 edit_block decision, or item 8 final integration/CI work was started.

### Verified locally on 2026-11-29
- Isolated Broker MSVC /W4 /WX build: PASS.
- Packaged native Broker client MSVC /W4 /WX build: PASS.
- Snapshot protocol codec: 14 checks PASS.
- Snapshot Manager: PASS, including absolute expiry and 24 repeated cleanup cycles.
- npm_lint: PASS.
- npm_test: PASS (42 core, 34 format/config, HTTP auth/initialize, 36 URL-security).
- These local checks do not constitute the updated Elevated end-to-end acceptance.

### Next exact action
Run .native-probe\broker-v2-integrated-read\run-framed-acceptance.ps1 from an elevated PowerShell session in the active workspace. It now builds the Broker and native client and runs the updated STDIO/HTTP acceptance for tail, metadata, batch, directory, content search, two HTTP sessions, service-account DACL, and forced process termination. Reconcile all output and cleanup evidence with docs/PHASE1-FILESYSTEM-OPERATION-ACCEPTANCE-MATRIX.md. Do not repeat already-passing basic idle/quota tests unless their implementation changes.

**Do not begin worklist item 5 until the user explicitly authorizes it.**
## 2026-11-29 — Elevated acceptance failure triage

The user's first updated run-framed-acceptance.ps1 execution passed all 14 snapshot codec checks, the real virtual-service-account snapshot directory owner/protected-DACL check, the two configured-root reads, bounded chunk/EOF, byte-tail, regular-file metadata, unknown-root rejection, and authenticated Broker snapshot CREATE/READ/CLOSE. Cleanup was verified: service absent, zero Broker processes, fixture/image/build outputs absent.

The single visible Broker failure was a stale negative assertion: it still expected LIST_DIRECTORY to return UNSUPPORTED_OPERATION, even though worklist item 4 had implemented and dispatched LIST_DIRECTORY. The process exit code 2 was the test program's aggregate failure status; it did not mean two independent FAIL lines.

Removed only that obsolete negative assertion; did not add a new operation or an additional test. Broker rebuilt successfully with MSVC /W4 /WX afterward. The full Elevated runner must be rerun to confirm the correction and continue to the Node STDIO/HTTP, tail, metadata, batch, directory/content-search, two-session, and forced-termination stages. The earlier run stopped before those later stages, so none of them is accepted by that run.

## 2026-11-29 — latest handoff after authorization of worklist items 5-8

Current isolated repo: %USERPROFILE%\Raya-Local-MCP-staging-20261126\phase1-implementation-20261128
Branch: phase1/filesystem-confinement-completion-20261128

Items 5-8 have local implementation. Write/Create/Move dispatch through the authenticated Broker in Broker mode; file_write_chunk uses session-bound bounded memory staging and final Broker atomic publication; filename search uses Broker traversal and continuation; edit_block explicitly fails closed in Broker mode. Broker root-level temporary publication files are hidden, service-owned, atomically renamed and reaped on startup/shutdown. The expanded acceptance runner now includes the new STDIO/HTTP cases.

Local gates all PASS on 2026-11-29: Broker build, native mutation acceptance, packaged native-client build, npm lint, npm test, Node syntax checks, and git diff --check. The new elevated end-to-end acceptance has NOT yet been run. The connected PowerShell process is Medium Integrity/non-administrator, so it cannot perform service installation/startup.

Next action required from the user: in an elevated PowerShell window, run:

    cd "%USERPROFILE%\Raya-Local-MCP-staging-20261126\phase1-implementation-20261128\.native-probe\broker-v2-integrated-read"
    .\run-framed-acceptance.ps1

Do not mark Phase 1 closed until the complete runner reports PASS and verified cleanup. Production remains NO-GO. No commit/push, PR state change, merge, or Production change was made; PR #19/#20 remain Draft/open/unmerged.

## 2026-11-29 - final Elevated acceptance for filesystem worklist items 1-8

The user supplied the complete output from the current Elevated run-framed-acceptance.ps1 run. All stages completed successfully:
- SNAPSHOT_PROTOCOL_CODEC_ACCEPTANCE PASS failures=0
- MUTATION_OPS_ACCEPTANCE_PASS
- actual virtual-service-account snapshot directory owner/protected DACL passed
- direct Broker tail, metadata, directory and batch cases passed
- Broker atomic file_write, create_directory and move_file acceptance passed
- STDIO file_write_chunk ordering, session cleanup, expiry, abort and 32 MiB cap passed
- Broker filename search filters, hidden handling, regex and pagination passed
- edit_block failed closed in Broker mode and source remained unchanged
- immutable snapshots, exact session/path binding, STDIO continuation/EOF, two HTTP snapshot sessions, cross-session rejection, HTTP DELETE snapshot cleanup/quota release, forced Broker termination recovery, startup orphan reaping and graceful shutdown cleanup passed
- terminal markers: BROKER_V2_BINARY_FRAMED_PROTOCOL_ACCEPTANCE_PASS and CLEANUP_VERIFIED service=absent brokerProcesses=0 fixture=absent renamedFixture=absent image=absent buildOutputs=absent

After this user-run acceptance, the connected local PowerShell validation on the active staging branch also completed with exit code 0 for git diff --check, npm test and npm run lint. The test suite reported 42 core, 34 format/config, HTTP auth/initialize and 36 URL-security checks.

The eight-item isolated filesystem implementation/acceptance worklist is complete for the tested scope. This does **not** close the formal Phase 1 gate defined by docs/PHASE1-FILESYSTEM-OPERATION-ACCEPTANCE-MATRIX.md: all 15 production filesystem operations/modes remain Partial or Blocked, with full same-HANDLE/race/cancellation/resource/cleanup/Windows-CI acceptance and production Local MCP dispatcher integration still required. The Broker service and configuration remain an isolated test implementation; stable production installer/service lifecycle and trusted root-policy provisioning are not implemented. Non-NTFS provider coverage is unavailable on this host. edit_block remains unsupported and explicitly fail-closed. Production remains NO-GO.

No commit, push, PR state update, merge, production deployment, production handler migration or real workspace ACL/owner migration was performed. PR #19/#20 remain Draft/open/unmerged.

## 2026-11-29 - Phase 1 remaining-gate execution continuation

Current isolated repo: %USERPROFILE%\Raya-Local-MCP-staging-20261126\phase1-implementation-20261128
Branch: phase1/filesystem-confinement-completion-20261128

The user authorized continuing the remaining Phase 1 work. Preserve all existing uncommitted implementation changes. Do not modify the original %USERPROFILE%\local-mcp-bridge repository. No commits, pushes, PR state changes, merges, Production deployments, service installs outside disposable acceptance, or real workspace ACL/owner migration are authorized.

Completed in this continuation:
- Corrected matrix row 14 so it no longer claims filename-search acceptance is pending; row 13 contains the 2026-11-29 Elevated STDIO filename-search acceptance.
- Added .native-probe/broker-v2-integrated-read/run-framed-acceptance.ps1 to the Windows CI workflow after npm ci; increased the Windows job timeout to 30 minutes.
- Updated CURRENT-STATUS, PROJECT-ROADMAP and this handoff with the new CI state and sequencing guardrails.

Important: the CI workflow change is configured, not remotely verified. The next step is local validation (git diff --check, npm run lint, npm test, workflow inspection/YAML parse if available), then obtain a GitHub Actions run after an authorized push/PR update. Do not claim CI success before the run is observed.

Current architecture facts:
- Local MCP Broker dispatch exists for selected operations, but it is opt-in. brokerModeEnabled() is true only when RAYA_BROKER_REQUIRED=true or Broker environment variables are present.
- Without Broker configuration, legacy path-based handlers remain active. This is compatibility behavior, not production confinement.
- The integrated Broker service still uses fixed test service/pipe/config/fixture naming and the .native-probe implementation. It has not been converted to a production installer/service lifecycle.
- Do not make Broker mandatory or remove the legacy fallback until operation contracts and the full cross-cutting matrix pass, and the production service/root-policy lifecycle is implemented and accepted.
- Filename search is accepted only for its tested Elevated STDIO scope; content-search deadline/cancellation and large-scale scan-cap stress remain open.
- edit_block remains fail-closed in Broker mode; do not introduce a path-based fallback.

Next exact work:
1. Validate the CI workflow and local lint/test/diff checks.
2. Inspect operation-specific cancellation/deadline propagation from MCP request through JS native client, framed pipe transport and Broker; identify the smallest missing operation family and add a focused adversarial acceptance test.
3. Run the full Elevated runner after any native/protocol change; do not rely on unit tests alone.
4. Keep the matrix status Partial/Blocked until each row meets all seven acceptance criteria and production-equivalent dispatch/lifecycle exists.

## 2026-11-29 - Broker file_read_chunk cancellation slice

Implementation on the active staging branch:
- server.mjs file_read_chunk forwards extra.signal to readFileChunkViaBroker.
- broker-client.mjs accepts signal on readFileChunkViaBroker, request-scoped READ_FILE_CHUNK, snapshot CREATE and READ_SNAPSHOT_CHUNK.
- invokeClient rejects pre-aborted work before spawn. During cancellation it kills the native child but waits for the child close event before rejecting with AbortError. Snapshot CLOSE cleanup does not reuse the aborted signal.
- Added .native-probe/broker-v2-integrated-read/node-broker-client-cancellation-acceptance.mjs using the real MCP SDK and a deliberately nonresponsive Windows named-pipe server. It verifies pre-aborted/no-spawn, notifications/cancelled propagation to extra.signal, native child pipe closure before the 5-second native I/O timeout, and handler settlement.
- Added the acceptance to run-framed-acceptance.ps1 after native client build and to npm run lint syntax checks.
- Updated matrix row 4 with the exact limited evidence and remaining service-side/HTTP-disconnect gates.

Verified locally: npm ci --ignore-scripts succeeded; packaged native Broker client MSVC build succeeded; dedicated cancellation acceptance passed; npm run lint passed; npm test passed (42 core, 34 format/config, HTTP auth/initialize, 36 URL-security, Broker config); git diff --check passed.

Not yet verified: complete Elevated service runner after adding the cancellation test; remote GitHub Actions job with the new integrated runner. The dedicated cancellation test uses a fake pipe and does not prove service-side request-context cleanup. HTTP response-stream disconnect is distinct and remains open. Other Broker operations have not all been wired to MCP AbortSignal. Do not mark the matrix operation accepted or close Phase 1.

## 2026-11-29 - Broker dispatcher routing + HTTP disconnect cancellation

Current implementation:
- server.mjs Broker-mode file_read calls readMultipleFilesViaBroker for one path and preserves the 256 KiB UTF-8 cap.
- server.mjs Broker-mode workspace_list calls listDirectoryViaBroker per configured root with maxEntries=500, per-root errors and truncation.
- advanced-tools addTool wrapper now receives MCP extra, combines the SDK signal with the HTTP disconnect controller and releases the controller in finally. Broker listDirectory/getFileInfo/readMultipleFiles/readFileTail calls receive signal. walkBroker and startBrokerSearch check abort state and rethrow AbortError rather than swallowing it as an enumeration/read failure.
- file_write_chunk passes extra.signal into writeBrokerUploadChunk; final publication uses AbortSignal.any(upload.controller.signal, request signal). file_write/create_directory/move_file reject already-aborted requests before dispatch; once an atomic mutation is dispatched it is not interrupted, and a disconnect may leave the caller uncertain whether it committed.
- HTTP server parses bounded single JSON-RPC POST messages (1 MiB), rejects malformed/batch messages, tracks active tools/call by session + request ID, caps active requests at 128, aborts on premature response close/session DELETE/server shutdown, and uses a 5-second fallback cleanup for a disconnected request whose tool callback has not started yet.

Acceptance/test changes:
- node-broker-client-cancellation-acceptance.mjs passed 6 checks.
- node-http-broker-disconnect-acceptance.mjs passed 36 checks on the actual Local MCP HTTP server with a deliberately nonresponsive fake named pipe. It covers file_read_chunk disconnect, list_directory session DELETE, read_multiple_files disconnect, file_write_chunk final-publish disconnect, filename-search shutdown, HTTP body cap/malformed/Batch rejection and session continuity. Observed cancellation times were 1 ms, 0 ms and 2 ms for the read, batch and upload cases in the successful run.
- node-broker-client-acceptance.mjs now includes file_read and workspace_list tool-level Broker dispatch assertions.
- run-framed-acceptance.ps1 invokes both new cancellation tests; npm run lint syntax-checks both.
- packages/raya-local-mcp/README.md and the 15-operation acceptance matrix were updated.

Latest local validation: npm run lint PASS; npm test PASS (42 core, 34 format/config, HTTP auth/initialize, 36 URL-security and Broker config tests); git diff --check PASS. The native client had already been rebuilt before the cancellation acceptance.

Important pending step: the connected shell is not elevated, so the complete Elevated run-framed-acceptance.ps1 has not yet been rerun with the latest code. The new file_read/workspace_list tests in node-broker-client-acceptance.mjs also await that run. Fake-pipe acceptance proves the Local MCP/native-client cancellation boundary, not Broker-side service cancellation. Keep Phase 1 open and Production NO-GO. Do not commit/push or change PR state.


## 2026-11-29 - HTTP content-search cancellation test

The HTTP disconnect acceptance now starts content-mode and filename-mode `start_search` requests concurrently during Local MCP server shutdown. The real Local MCP HTTP server plus deliberately stalled disposable named pipes confirms both native clients are cancelled and their pipes close; 38 checks pass. Content-mode cancellation is exercised during Broker directory-enumeration/traversal, not after enumeration succeeds and a Broker snapshot content read is in flight. Large-scale scan-cap/deadline stress, Broker-side cancellation cleanup, production service/root-policy lifecycle and mandatory production dispatcher integration remain open. No production deployment or PR state change was made.
## 2026-11-29 - cancellation harness correction and search stress coverage

The earlier Node `net.createServer` fake named-pipe harness was not sufficient evidence: the native client connection could close before the test issued cancellation. Those earlier 36/38-check cancellation claims are superseded. Both cancellation harnesses now use .NET `NamedPipeServerStream` with `PipeTransmissionMode.Message`, matching the native client's required message-mode pipe contract.

- MCP SDK cancellation-to-native-client acceptance: 7 checks passed. It verifies the native request is still live before `notifications/cancelled`, confirms the request is a `CREATE_READ_SNAPSHOT` operation, then verifies signal propagation, native pipe closure and handler settlement.
- Local MCP HTTP disconnect acceptance: 52 checks passed. It verifies each stalled native request is still live before cancellation, including the content-search sequence `LIST_DIRECTORY` -> `CREATE_READ_SNAPSHOT` -> in-flight `READ_SNAPSHOT_CHUNK`. The fake Broker sends valid framed responses and waits for ACKs; HTTP disconnect closes the in-flight snapshot-read client, after which `CLOSE_READ_SNAPSHOT` cleanup is observed. Filename-search enumeration is separately cancelled on server shutdown. This tests the Local MCP/native-client protocol boundary, not the Broker service's internal cancellation behavior.
- Added real-service search stress cases to `node-broker-client-acceptance.mjs`: exactly 10,000 traversed entries across five bounded directory pages, plus a 2,000-file content search intended to exercise the eight-second deadline. Added exact fixture cleanup in the native acceptance cleanup helper.
- Native Broker build passed after cleanup-helper changes. `npm run lint`, `npm test`, `git diff --check`, the 7-check MCP cancellation suite and the 52-check HTTP suite passed.

The current PowerShell host is not elevated, so the expanded full service-backed runner (including the new 10,000-entry and eight-second stress cases) has not yet been executed. Formal Phase 1 remains IN PROGRESS / NOT ACCEPTED; Production remains NO-GO.
## 2026-11-29 - superseding full Elevated acceptance with search stress results

The user supplied the terminal output from the latest elevated run of `run-framed-acceptance.ps1`. Both newly added real-service search stress tests passed:

- Filename search enforced the 10,000-entry traversal cap across bounded directory pages: `SEARCH_CAP_ACCEPTANCE scanned=10000 elapsedMs=308 truncated=true`.
- Content search enforced its eight-second deadline under snapshot-read load: `SEARCH_DEADLINE_ACCEPTANCE scanned=85 elapsedMs=8080 truncated=true`.

The run then passed the immutable snapshot/source-mutation test, MCP-session and exact-path binding, end-to-end MCP -> Local MCP -> native client -> Broker chunk continuation, EOF and out-of-range behavior, pre-IPC root confinement, concurrent HTTP-session isolation, cross-session snapshot rejection, HTTP DELETE quota release, forced Broker termination, startup orphan recovery, and graceful-shutdown cleanup. It ended with `BROKER_V2_BINARY_FRAMED_PROTOCOL_ACCEPTANCE_PASS` and `CLEANUP_VERIFIED service=absent brokerProcesses=0 fixture=absent renamedFixture=absent image=absent buildOutputs=absent`.

This supersedes the immediately preceding note that the scan-cap and deadline tests were pending. The eight-item isolated implementation/acceptance worklist is now complete for the tested Windows NTFS staging scope. It does not close formal Phase 1 or authorize Production: the production-equivalent service/root-policy lifecycle, mandatory production dispatcher integration, remaining operation-specific identity/race/cancellation/resource/failure-cleanup criteria, applicable non-NTFS provider coverage, and remote CI verification remain outstanding. `edit_block` remains unsupported and fail-closed. No commit, push, PR update, merge, production deployment, or real workspace ACL/owner migration was performed; PR #19 and #20 remain Draft/open/unmerged.
## 2026-11-29 - priorities 1-4 execution and CI smoke correction

Scope authorization: execute only priorities 1-4 of the eight-step Phase 1 remaining-gate plan. Do not begin priority 5 (production service lifecycle / trusted-root provisioning / mandatory production dispatcher integration) until the user explicitly authorizes it. No push, merge, PR-state change, production deployment, or real workspace ACL/owner migration.

### Priority 1 - documentation reconciliation
- Updated matrix rows 13 and 14 with the latest Elevated evidence: filename scan cap `scanned=10000 elapsedMs=308 truncated=true`; content deadline `scanned=85 elapsedMs=8080 truncated=true`.
- Added superseding authoritative sections to the matrix, CURRENT-STATUS and PROJECT-ROADMAP; historical notes remain chronology, not current state.
- Matrix still has 15 rows Partial/Blocked; no Production operation was promoted to Accepted.

### Priority 2 - CI validation
- Parsed `.github/workflows/ci.yml` with PyYAML BaseLoader and asserted the Windows job, PR/push triggers, 30-minute timeout, integrated acceptance step and script path. PASS.
- `npm run lint`: PASS. `npm test`: PASS (42 core, 34 format/config, HTTP auth/initialize, 36 URL-security and Broker config tests).
- `npm audit`: PASS, 0 vulnerabilities.
- `npm run verify:modular`: first attempt exposed a stale assertion in `local-mcp-stdio-consumer-smoke.mjs` (expected 47 tools while current Local MCP correctly returns 48). Updated that isolated consumer assertion to 48; direct smoke passed and full modular verification passed all four clean-install profiles, package tests and `RAYA_MODULAR_PACKAGE_ACCEPTANCE_OK`.
- `git diff --check`: PASS.
- Current staging HEAD is unpushed, so no remote CI run can validate this exact worktree. Existing green runs for PR #19/#20 are tied to their own recorded heads and are not evidence for this branch. Recorded GitHub results inspected: PR #19 head `62ea5715` run `46109530175` SUCCESS; PR #20 code head `0e7eed9` run `45987685452` SUCCESS; PR #20 docs head `3d1d356` run `45988189049` SUCCESS. These are historical PR-head runs, not this local staging HEAD. The integrated acceptance script requires Administrator; hosted-runner behavior is unverified until a run on this branch occurs.

### Priority 3 - operation-by-operation audit
- Reconciled all 15 matrix rows and added a row-by-row remaining-work checklist. Rows 13/14 reflect the newly passed stress tests; all remain Partial or Blocked because remaining acceptance criteria are broader than these stress cases.
- `edit_block` remains explicitly Blocked/fail-closed. No path fallback or weaker edit contract was introduced.

### Priority 4 - cross-cutting audit
- Added a nine-gate disposition table for caller identity, root authorization, handle-relative resolution, object identity, concurrency/mutation, resource bounds, failure cleanup, protocol and verification/portability.
- Unresolved facts retained: Broker-internal cancellation/cleanup is not proven per operation; directory enumeration is not snapshot-consistent; atomic mutation results may be indeterminate after disconnect; current host evidence is NTFS-only; current staging commit has no remote CI result.

### Current state / stop boundary
- Latest Elevated run: `SEARCH_CAP_ACCEPTANCE scanned=10000 elapsedMs=308 truncated=true`; `SEARCH_DEADLINE_ACCEPTANCE scanned=85 elapsedMs=8080 truncated=true`; `BROKER_V2_BINARY_FRAMED_PROTOCOL_ACCEPTANCE_PASS`; `CLEANUP_VERIFIED service=absent brokerProcesses=0 fixture=absent renamedFixture=absent image=absent buildOutputs=absent`.
- Phase 1 remains IN PROGRESS / NOT ACCEPTED; Production remains NO-GO.
- PR #19 and #20 remain open Draft/unmerged. No commit/push/merge or PR mutation.
- Historical stop boundary at that time; superseded by the later explicit user authorization of priorities 5-8 in the subsequent handoff section. Current execution remains staging-only.

## 2026-11-29 - exact staging HEAD published and hosted CI fully green

- Committed the authorized isolated Phase 1 implementation and documentation reconciliation on `phase1/filesystem-confinement-completion-20261128`: `a64b7ec93f2a344c4527d944257355ea8860352f` (`Complete isolated Broker filesystem Phase 1 acceptance`).
- Added this exact branch to the `push.branches` trigger in `.github/workflows/ci.yml`; pushed the branch to `origin`. Remote ref verification returned the same SHA as local HEAD. Worktree was clean after publication.
- GitHub Actions run #81, ID `46271622557`, for that exact SHA completed **SUCCESS**. All 14 native build/test commands passed; the hosted Windows integrated Broker service and Local MCP acceptance passed; `npm audit`, syntax/lint, modular clean-install verification, and MCP/format tests all passed. No failed or skipped workflow steps.
- Run: https://github.com/ijoolaie/Raya-MCP/actions/runs/46271622557
- This completes priorities 1-4, including the remote part of priority 2. It does not promote any of the 15 operation rows to Accepted and does not close formal Phase 1. Broker-internal per-operation cancellation/cleanup, operation-specific identity/race/failure semantics, enumeration consistency, provider coverage beyond NTFS, and the other gaps in the acceptance matrix remain open.
- Phase 1 remains **IN PROGRESS / NOT ACCEPTED**; Production remains **NO-GO**. PR #19 and #20 remain Draft/open/unmerged. No production service installation, trusted-root migration, production dispatcher switch, merge, or PR-state change occurred.
- Historical stop boundary at that time; superseded by the later explicit user authorization of priorities 5-8. Production service rollout, trusted-root migration and mandatory dispatcher migration remain excluded.

## 2026-11-29 — user authorized priorities 5-8 (staging-only)

Authorization: execute priorities 5-8 only, then stop. Exact scope and acceptance boundaries: `docs/PHASE1-PRIORITIES-5-8-EXECUTION-PLAN.md`. No Production deployment, real workspace ACL/owner migration, mandatory Broker rollout, PR state change, merge, or push was performed. Original `%USERPROFILE%\local-mcp-bridge` remains untouched.

Changes in the current uncommitted staging worktree:
- `.native-probe/broker-v2-integrated-read/broker-client-config-test.mjs`: tests partial Broker env settings, malformed/empty/array/invalid/duplicate/excessive root maps, remote pipe rejection, and confirms executable override alone does not activate Broker mode.
- `.native-probe/broker-v2-integrated-read/run-framed-acceptance.ps1`: after confirming actual disposable service identity, executes `broker-v2-security-negative.exe` to verify restricted-token denial for root file write, WRITE_DAC, WRITE_OWNER, FILE_WRITE_ATTRIBUTES, directory FILE_ADD_FILE/SUBDIRECTORY, protected Broker image write and hard-link creation.
- `.github/workflows/ci.yml`: Windows matrix `windows-2022` + `windows-latest`; added `run-roots-policy-negative-acceptance.ps1` step.
- Added `docs/PHASE1-PRIORITIES-5-8-EXECUTION-PLAN.md` and updated current status, roadmap and operation matrix.

Local verification after these changes:
- `npm run lint`: PASS.
- `npm test`: PASS (42 core, 34 format/config, HTTP auth/initialize, 36 URL-security; expanded Broker config acceptance PASS).
- `npm run verify:modular`: PASS (Core 6, Bridge 11, Stack 3 tests; four clean-install profiles; `RAYA_MODULAR_PACKAGE_ACCEPTANCE_OK`).
- `npm audit`: 0 vulnerabilities.
- PowerShell parser: changed Elevated runner and roots.policy negative runner parse successfully.
- PyYAML BaseLoader: updated CI YAML and two-leg Windows matrix parse successfully.
- `git diff --check`: PASS.

Remote evidence: GitHub Actions run #82 / `46272378587` completed SUCCESS on prior committed SHA `76a8d7b7fe3ae0f151b28f8115e1700a0f29aeea`. Its integrated service acceptance, native tests, dependency audit, lint, modular verification and npm tests all passed. It predates the current local modifications; do not cite it as validation of the new restricted-token invocation, roots.policy CI step, or Windows matrix.

Blocked/pending:
- Connected PowerShell session is not Administrator. The newly expanded full Elevated runner and roots.policy negative service runner have not been executed locally. Require updated hosted CI or a user-run Elevated acceptance.
- New CI workflow matrix/roots.policy step has not run because current changes are uncommitted/unpushed. No push was made; publication needs explicit authorization.
- Broker-internal per-operation cancellation/reaper proof, same-HANDLE race semantics across all operation rows, atomic mutation post-disconnect reconciliation, directory enumeration consistency and non-NTFS provider coverage remain open.
- `edit_block` remains fail-closed. All 15 production operation rows remain Partial or Blocked. Phase 1 remains IN PROGRESS / NOT ACCEPTED; Production remains NO-GO.

Stop after priority 8. Do not start priority 9, Production rollout, mandatory dispatcher migration, PR updates or merge without a new explicit instruction.

## 2026-12-01 — Phase 3 explicitly authorized; process lifecycle implementation slice

Owner instruction: start Phase 3 and continue until it is complete. Do not start Phase 4 without a separate explicit owner instruction. Work is restricted to this staging worktree. No commit, push, merge, PR update, release, deployment or Production change is authorized.

Phase 2 remains ACCEPTED / CLOSED within the documented isolated Windows NTFS staging boundary. Phase 3 is now IN PROGRESS.

Implementation in this slice:
- Added per-stream UTF-8 StringDecoder handling to preserve multibyte output split across OS pipe chunks.
- Clamped incremental output offsets to actual stream end; added correct retained byte/character accounting.
- Removed raw process argument arrays from session views; session metadata does not return environment values.
- Added atomic pending-start reservations so concurrent process launches cannot exceed the configured session cap.
- Added cancellation-aware initial wait; a cancelled start_process request terminates the child before returning AbortError.
- Changed kill_process to verify and terminate through the same .NET Process object, avoiding a second PID-based Stop-Process lookup. Raya-managed PIDs remain protected.
- Added shutdownManagedProcesses and wired cleanup into both STDIO and authenticated HTTP SIGINT/SIGTERM shutdown.
- Added three focused Windows acceptance runners and npm run test:process-lifecycle.

Acceptance:
- PROCESS_LIFECYCLE_ACCEPTANCE_PASS checks=19.
- PROCESS_SERVER_SHUTDOWN_ACCEPTANCE_PASS checks=2.
- PROCESS_HTTP_SHUTDOWN_ACCEPTANCE_PASS checks=2.
- npm run check PASS.
- git diff --check PASS (only expected/pre-existing LF-to-CRLF warnings).

Important limitation/open gate: Windows process-tree termination still uses taskkill /T and the implementation does not assign children to a Windows Job Object. It is not a security sandbox or hard containment boundary. Complete the process-tree ownership/PID-reuse review and termination failure-path acceptance before closing Phase 3. Full npm test was not run because the documented aggregate test mutates raya-config.json; focused isolated process acceptance was run instead.

Detailed current record: docs/PHASE3-PROCESS-LIFECYCLE-PLAN-2026-12-01.md. CURRENT-STATUS.md and PROJECT-ROADMAP.md now show Phase 3 IN PROGRESS. Phase 4 remains NOT STARTED. Production remains NO-GO. Original checkout C:UsersAlilocal-mcp-bridge remains untouched.

## 2026-12-01 — Phase 3 additional integrated regression

After the focused process suite, the live Local MCP STDIO smoke test was run separately (not the aggregate npm test). It passed all 42 core checks, including actual MCP tool registration/invocation, start_process, read_process_output, interact_with_process, list_sessions, force_terminate, list_processes and kill_process PID-name mismatch protection. It also confirmed the tool catalog count (48), workspace-root handling and filesystem safety checks. The disposable smoke fixtures were handled by the test's cleanup path.

The safe package regression also passed: Core 6/6, Bridge 11/11, Stack 3/3. Together with PROCESS_LIFECYCLE_ACCEPTANCE_PASS (19), STDIO shutdown (2), HTTP shutdown (2), npm run check and git diff --check, these are the current local Phase 3 evidence. The aggregate npm test remains intentionally skipped because format-smoke-test.mjs mutates raya-config.json.

## 2026-12-01 — Phase 3 failure-path acceptance update

The process acceptance runner was extended with two further negative cases: PowerShell process-name argument injection is safely quoted, and a nonexistent OS PID is rejected without false success. The refreshed run passed PROCESS_LIFECYCLE_ACCEPTANCE_PASS checks=21, plus the 2 STDIO and 2 HTTP shutdown checks. npm run check, node smoke-test.mjs (42), npm run test:packages (20), and git diff --check all passed.

## 2026-12-01 — Phase 3 accepted / closed

The owner authorized Phase 3 and directed that Phase 4 must not start without a separate explicit instruction. Phase 3 is now ACCEPTED / CLOSED within the documented privileged Windows process-management scope.

Final evidence:
- PROCESS_LIFECYCLE_ACCEPTANCE_PASS checks=21.
- PROCESS_SERVER_SHUTDOWN_ACCEPTANCE_PASS checks=2.
- PROCESS_HTTP_SHUTDOWN_ACCEPTANCE_PASS checks=2.
- node smoke-test.mjs: 42/42 core checks.
- npm run check: PASS.
- npm run test:packages: PASS (Core 6/6, Bridge 11/11, Stack 3/3).
- git diff --check: PASS.

Implementation covers UTF-8-safe bounded process output, offset pagination, atomic concurrent session reservation, cancellation-aware initial wait, timeout, stdin, process identity checks, managed-PID protection, concurrent/idempotent termination, descendant termination for an active managed tree, and STDIO/HTTP server-shutdown cleanup.

Accepted limits are explicit: Local MCP process execution is privileged and not a sandbox; no Windows Job Object is used; taskkill /T is best-effort process-tree termination; deliberately detached/escaped descendants are not guaranteed to be reaped. OS-level access-denied and forced taskkill-helper-timeout injection were not directly exercised. Do not claim hard process containment.

Phase 4 remains NOT STARTED and is blocked pending a separate explicit owner authorization. Production remains NO-GO. No commit, push, merge, PR update, release, deployment or original-checkout modification occurred.

## 2026-12-01 — Phase 3 final continuation and shutdown-race closure

The follow-up review found a real shutdown race: start_process could be waiting for asynchronous workspace-path validation while shutdown enumerated active sessions, allowing a child to be spawned after the shutdown cleanup snapshot. Fixed in packages/raya-local-mcp/src/advanced-tools.mjs:
- process manager enters a permanent shutdown gate;
- new start_process calls are rejected once shutdown begins;
- in-flight start reservations are drained within the shutdown deadline;
- a start operation rechecks the shutdown gate after asynchronous path validation and before spawn;
- only after pending starts reach zero are active sessions enumerated and terminated.

The dedicated acceptance suite now includes an in-flight start/shutdown race assertion. Results after the fix:
- PROCESS_LIFECYCLE_ACCEPTANCE_PASS checks=21, passed twice consecutively.
- PROCESS_SERVER_SHUTDOWN_ACCEPTANCE_PASS checks=2.
- PROCESS_HTTP_SHUTDOWN_ACCEPTANCE_PASS checks=2.
- npm run check PASS.
- npm run test:packages PASS (Core 6/6, Bridge 11/11, Stack 3/3).
- node smoke-test.mjs PASS (42/42 core checks).
- npm run verify:modular PASS (core-only, local-mcp-only, bridge-only, full-stack).
- git diff --check PASS (only Git LF-to-CRLF working-copy warnings on existing files).

Phase 3 is ACCEPTED / CLOSED within the documented privileged trusted-local process-management scope. Accepted limits remain explicit: no Windows Job Object, no security sandbox, taskkill /T process-tree cleanup is best-effort and not a hard descendant-ownership guarantee; detached/escaped descendants are not guaranteed; OS access-denied and forced helper-timeout injection were not directly tested. Untrusted arbitrary command execution is not an accepted security use case. If that threat model is later required, Job Object containment is a new mandatory gate.

Phase 4 remains NOT STARTED and prohibited until a separate explicit owner instruction. Production remains NO-GO. All work remains in this staging worktree. No commit, push, merge, PR update, release, deployment, or original-checkout modification occurred.

## 2026-12-01 — Consolidated closeout and repository publication

The owner subsequently authorized Phases 4–6 through completion, then explicitly authorized consolidating all work to this point, committing the reviewed staging state and updating GitHub. This current instruction supersedes earlier chronological handoff statements that prohibited later phases or repository publication.

Current phase decision: Phases 1–6 ACCEPTED / CLOSED within their bounded isolated staging scopes. Phase 7 remains NOT STARTED and explicitly prohibited. Phase 8 is out of scope. Production remains NO-GO.

The authoritative consolidated record is docs/PROJECT-HANDOFF-2026-12-01.md. Phase-specific evidence is in the Phase 1 MVP closeout and Phase 2–6 plans/handoffs. The GitHub baseline was verified read-only: the existing feature branch phase1/filesystem-confinement-completion-20261128 already existed on origin at bd2705505002b3824dbad77fde41783bcf30208d, 62 commits ahead of main and zero behind. Those 62 commits were already on GitHub; the additional local changes were uncommitted worktree changes. Publication is limited to this feature branch; no main merge, PR merge, release, deployment or Production operation is authorized.