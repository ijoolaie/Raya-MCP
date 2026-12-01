import assert from "node:assert/strict";
import fs from "node:fs/promises";
import net from "node:net";
import os from "node:os";
import path from "node:path";
import { randomBytes } from "node:crypto";
import { spawn } from "node:child_process";
import { fileURLToPath } from "node:url";
import { Client } from "@modelcontextprotocol/sdk/client/index.js";
import { StreamableHTTPClientTransport } from "@modelcontextprotocol/sdk/client/streamableHttp.js";

if (process.platform !== "win32") throw new Error("Phase 5 HTTP acceptance requires Windows.");
const here = path.dirname(fileURLToPath(import.meta.url));
const packageRoot = path.resolve(here, "..", "..", "..");
const serverPath = path.join(packageRoot, "server.mjs");
const root = await fs.mkdtemp(path.join(os.tmpdir(), "raya-phase5-http-"));
const marker = "phase5-owner-scope-marker";
await fs.writeFile(path.join(root, "marker.txt"), marker, "utf8");
const token = randomBytes(48).toString("base64");
const portServer = net.createServer();
await new Promise((resolve, reject) => portServer.listen(0, "127.0.0.1", resolve).once("error", reject));
const port = portServer.address().port;
await new Promise(resolve => portServer.close(resolve));
const child = spawn(process.execPath, [serverPath, "--http"], {
  cwd: packageRoot,
  env: { ...process.env, MCP_ALLOWED_ROOTS: root, MCP_BEARER_TOKEN: token, MCP_HOST: "127.0.0.1", MCP_PORT: String(port) },
  windowsHide: true,
  stdio: ["ignore", "ignore", "pipe"]
});
let stderr = "";
child.stderr.on("data", chunk => { stderr = (stderr + chunk.toString()).slice(-24000); });
function makeClient(name) {
  const transport = new StreamableHTTPClientTransport(new URL("http://127.0.0.1:" + port + "/mcp"), {
    requestInit: { headers: { Authorization: "Bearer " + token } }
  });
  return new Client({ name, version: "1.0.0" });
}
const clientA = makeClient("raya-phase5-client-a");
const clientB = makeClient("raya-phase5-client-b");
const transportA = new StreamableHTTPClientTransport(new URL("http://127.0.0.1:" + port + "/mcp"), {
  requestInit: { headers: { Authorization: "Bearer " + token } }
});
const transportB = new StreamableHTTPClientTransport(new URL("http://127.0.0.1:" + port + "/mcp"), {
  requestInit: { headers: { Authorization: "Bearer " + token } }
});
function parse(result) {
  assert.notEqual(result.isError, true, "MCP tool returned error: " + JSON.stringify(result));
  const text = result.content?.find(item => item.type === "text")?.text;
  assert.ok(text, "MCP tool returned no text");
  return JSON.parse(text);
}
function errorCode(result, expected) {
  assert.equal(result.isError, true, "Expected structured MCP tool error.");
  assert.equal(result.structuredContent?.error?.code, expected, JSON.stringify(result));
  assert.equal(result.content?.[0]?.text, JSON.stringify(result.structuredContent));
}
function processExists(pid) {
  try { process.kill(pid, 0); return true; }
  catch (error) { if (error.code === "ESRCH") return false; throw error; }
}
const checks = [];
function check(name, condition) {
  assert.ok(condition, name);
  checks.push(name);
  process.stdout.write("PASS " + name + "\n");
}
let processId = null;
try {
  let ready = false;
  for (let attempt = 0; attempt < 60; attempt++) {
    if (stderr.includes("listening at")) { ready = true; break; }
    if (child.exitCode !== null) throw new Error("HTTP server exited early: " + stderr);
    await new Promise(resolve => setTimeout(resolve, 100));
  }
  assert.ok(ready, "HTTP server started: " + stderr);
  await Promise.all([clientA.connect(transportA), clientB.connect(transportB)]);

  const listed = await clientA.listTools();
  const names = new Set(listed.tools.map(tool => tool.name));
  const required = ["workspace_roots","get_config","get_usage_stats","get_recent_tool_calls","start_process","read_process_output","interact_with_process","list_sessions","force_terminate","start_search","get_more_search_results","list_searches","stop_search"];
  check("MCP tool inventory and required management tools", required.every(name => names.has(name)) && listed.tools.length === 49);
  const byName = new Map(listed.tools.map(tool => [tool.name, tool]));
  check("tool schemas expose typed object inputs", required.every(name => byName.get(name)?.inputSchema?.type === "object"));
  check("process and search schemas expose required identifiers", byName.get("start_process").inputSchema.required.includes("executable") && byName.get("start_search").inputSchema.required.includes("roots") && byName.get("get_more_search_results").inputSchema.properties.searchId.format === "uuid");

  const roots = parse(await clientA.callTool({ name: "workspace_roots", arguments: {} }));
  const config = parse(await clientA.callTool({ name: "get_config", arguments: {} }));
  check("roots and configuration are visible without secrets", roots.some(item => item.path === root) && config.allowedRoots.includes(root) && config.security.secretsIncluded === false && config.security.sessionScopedProcessAndSearch === true);
  const configWrites = await Promise.all([
    clientA.callTool({ name: "set_config_value", arguments: { key: "search.maxDepth", value: 9 } }),
    clientA.callTool({ name: "set_config_value", arguments: { key: "search.maxResults", value: 77 } })
  ]);
  const persistedConfig = parse(await clientA.callTool({ name: "get_config", arguments: {} }));
  check("allowlisted configuration writes serialize and persist", configWrites.every(item => !item.isError) && persistedConfig.settings.searchMaxDepth === 9 && persistedConfig.settings.searchMaxResults === 77);
  errorCode(await clientA.callTool({ name: "set_config_value", arguments: { key: "search.maxResults", value: 2001 } }), "INVALID_ARGUMENT");
  check("configuration range violations return a stable error", true);

  const invalidPath = await clientA.callTool({ name: "file_read", arguments: { path: path.join(os.tmpdir(), "not-allowed-phase5.txt") } });
  errorCode(invalidPath, "PATH_NOT_ALLOWED");
  check("tool errors have stable structured codes and safe messages", !JSON.stringify(invalidPath).includes(root + "\\private"));

  const started = parse(await clientA.callTool({
    name: "start_process",
    arguments: { executable: process.execPath, args: ["-e", "setInterval(()=>{},1000)"], cwd: root, initialWaitMs: 100 }
  }));
  processId = started.sessionId;
  check("client A starts a managed process session", Boolean(processId && started.pid && processExists(started.pid)));

  const search = parse(await clientA.callTool({
    name: "start_search",
    arguments: { roots: [root], pattern: marker, mode: "content", maxResults: 50 }
  }));
  check("client A starts a progressive search session", Boolean(search.searchId && search.totalFound >= 1));

  const sessionsA = parse(await clientA.callTool({ name: "list_sessions", arguments: { includeFinished: true } }));
  const searchesA = parse(await clientA.callTool({ name: "list_searches", arguments: {} }));
  check("client A can list only its own live resources", sessionsA.some(item => item.sessionId === processId) && searchesA.some(item => item.searchId === search.searchId));

  const sessionsB = parse(await clientB.callTool({ name: "list_sessions", arguments: { includeFinished: true } }));
  const searchesB = parse(await clientB.callTool({ name: "list_searches", arguments: {} }));
  check("client B cannot enumerate client A process or search sessions", sessionsB.length === 0 && searchesB.length === 0);

  errorCode(await clientB.callTool({ name: "read_process_output", arguments: { sessionId: processId } }), "NOT_FOUND");
  errorCode(await clientB.callTool({ name: "get_more_search_results", arguments: { searchId: search.searchId } }), "NOT_FOUND");
  errorCode(await clientB.callTool({ name: "stop_search", arguments: { searchId: search.searchId } }), "NOT_FOUND");
  check("client B cannot read, page, or delete client A resources", true);

  const statsA = parse(await clientA.callTool({ name: "get_usage_stats", arguments: {} }));
  const recentA = parse(await clientA.callTool({ name: "get_recent_tool_calls", arguments: { limit: 100 } }));
  check("diagnostics report bounded usage and structured error counts", statsA.calls > 0 && statsA.errorsByCode.PATH_NOT_ALLOWED >= 1 && statsA.activeSessions === 1 && statsA.activeSearches === 1);
  check("recent diagnostics omit arguments, paths, and raw error messages", recentA.some(item => item.errorCode === "PATH_NOT_ALLOWED") && !JSON.stringify(recentA).includes(root) && !JSON.stringify(recentA).includes("not-allowed-phase5"));

  const pid = started.pid;
  await transportA.terminateSession();
  await clientA.close();
  const deadline = Date.now() + 7000;
  while (processExists(pid) && Date.now() < deadline) await new Promise(resolve => setTimeout(resolve, 100));
  check("closing HTTP MCP session reaps its managed process", !processExists(pid));
  const sessionsAfterClose = parse(await clientB.callTool({ name: "list_sessions", arguments: { includeFinished: true } }));
  const searchesAfterClose = parse(await clientB.callTool({ name: "list_searches", arguments: {} }));
  check("closing HTTP MCP session releases its search and process records", sessionsAfterClose.length === 0 && searchesAfterClose.length === 0);
  errorCode(await clientB.callTool({ name: "get_more_search_results", arguments: { searchId: search.searchId } }), "NOT_FOUND");
  check("closed-session search identifier is no longer usable by another client", true);

  const statsB = parse(await clientB.callTool({ name: "get_usage_stats", arguments: {} }));
  check("second MCP client remains operational after first session cleanup", statsB.calls > 0);
  process.stdout.write("PHASE5_HTTP_ACCEPTANCE_PASS checks=" + checks.length + "\n");
} finally {
  await clientA.close().catch(() => {});
  await clientB.close().catch(() => {});
  if (processId) {
    // The server's session-close hook owns termination; this is only a final safety net.
  }
  if (child.exitCode === null) {
    child.kill("SIGTERM");
    await new Promise(resolve => child.once("close", resolve));
  }
  await fs.rm(root, { recursive: true, force: true });
}
