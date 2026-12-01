import assert from "node:assert/strict";
import fs from "node:fs/promises";
import net from "node:net";
import os from "node:os";
import path from "node:path";
import { randomBytes } from "node:crypto";
import { spawn } from "node:child_process";
import { fileURLToPath } from "node:url";

if (process.platform !== "win32") throw new Error("Phase 6 HTTP boundary acceptance requires Windows.");
const here = path.dirname(fileURLToPath(import.meta.url));
const packageRoot = path.resolve(here, "..", "..", "..");
const serverPath = path.join(packageRoot, "server.mjs");
const allowedRoot = await fs.mkdtemp(path.join(os.tmpdir(), "raya-phase6-http-"));
const token = randomBytes(48).toString("base64url");
const portServer = net.createServer();
await new Promise((resolve, reject) => portServer.listen(0, "127.0.0.1", resolve).once("error", reject));
const port = portServer.address().port;
await new Promise(resolve => portServer.close(resolve));
const baseUrl = "http://127.0.0.1:" + port + "/mcp";
const child = spawn(process.execPath, [serverPath, "--http"], {
  cwd: packageRoot,
  env: { ...process.env, MCP_ALLOWED_ROOTS: allowedRoot, MCP_BEARER_TOKEN: token, MCP_HOST: "127.0.0.1", MCP_PORT: String(port) },
  windowsHide: true,
  stdio: ["ignore", "ignore", "pipe"]
});
let stderr = "";
child.stderr.on("data", chunk => { stderr = (stderr + chunk.toString()).slice(-32000); });
const checks = [];
function check(name, condition = true) {
  assert.ok(condition, name);
  checks.push(name);
  process.stdout.write("PASS " + name + "\n");
}
async function request({ url = baseUrl, method = "POST", auth = token, origin, headers = {}, body } = {}) {
  const h = { ...(auth === null ? {} : { authorization: "Bearer " + auth }), ...headers };
  if (origin) h.origin = origin;
  if (body !== undefined) h["content-type"] = "application/json";
  return fetch(url, { method, headers: h, body });
}
try {
  let ready = false;
  for (let attempt = 0; attempt < 80; attempt++) {
    if (stderr.includes("listening at")) { ready = true; break; }
    if (child.exitCode !== null) throw new Error("HTTP server exited early: " + stderr);
    await new Promise(resolve => setTimeout(resolve, 100));
  }
  assert.ok(ready, "HTTP server became ready: " + stderr);

  const missingAuth = await request({ auth: null, body: "{}" });
  check("missing bearer token is rejected", missingAuth.status === 401 && !(await missingAuth.text()).includes(token));
  const wrongAuth = await request({ auth: "wrong-token", body: "{}" });
  check("incorrect bearer token is rejected", wrongAuth.status === 401);
  const badOrigin = await request({ origin: "https://attacker.invalid", body: "{}" });
  check("untrusted browser origin is rejected", badOrigin.status === 403);
  const badPath = await request({ url: "http://127.0.0.1:" + port + "/other", method: "GET" });
  check("only the MCP route is exposed", badPath.status === 404);

  const malformedJson = await request({ body: "{" });
  check("malformed JSON is rejected before session allocation", malformedJson.status === 400);
  const malformedRpc = await request({ body: JSON.stringify({ jsonrpc: "1.0", id: 1, method: "initialize" }) });
  check("malformed JSON-RPC envelope is rejected", malformedRpc.status === 400);
  const batch = await request({ body: JSON.stringify([{ jsonrpc: "2.0", id: 1, method: "initialize" }]) });
  check("JSON-RPC batch payload is rejected", batch.status === 400);
  const oversized = await request({ body: " ".repeat(1024 * 1024 + 1) });
  check("HTTP body hard cap returns 413", oversized.status === 413);

  const nonInitialize = await request({ body: JSON.stringify({ jsonrpc: "2.0", id: 7, method: "tools/list" }) });
  check("new HTTP sessions cannot be allocated by non-initialize methods", nonInitialize.status === 404);

  const invalidInitialize = await request({ body: JSON.stringify({ jsonrpc: "2.0", id: 8, method: "initialize", params: {} }) });
  check("new sessions require complete initialize parameters", invalidInitialize.status === 404);

  const initializeBody = {
    jsonrpc: "2.0",
    id: 1,
    method: "initialize",
    params: {
      protocolVersion: "2025-03-26",
      capabilities: {},
      clientInfo: { name: "raya-phase6-boundary-test", version: "1.0.0" }
    }
  };
  const initialized = await request({
    body: JSON.stringify(initializeBody),
    headers: { accept: "application/json, text/event-stream", "mcp-protocol-version": "2025-03-26" }
  });
  const sessionId = initialized.headers.get("mcp-session-id");
  const initText = await initialized.text();
  check("valid initialize creates an authenticated MCP session", initialized.status === 200 && Boolean(sessionId) && initText.includes("serverInfo"));

  const closed = await request({
    method: "DELETE",
    headers: { "mcp-session-id": sessionId, "mcp-protocol-version": "2025-03-26" }
  });
  check("session DELETE is accepted and releases the HTTP session", closed.status === 200 || closed.status === 204);

  check("HTTP diagnostics do not echo the bearer token", !stderr.includes(token));
  process.stdout.write("PHASE6_HTTP_BOUNDARY_ACCEPTANCE_PASS checks=" + checks.length + "\n");
} finally {
  if (child.exitCode === null) {
    child.kill("SIGTERM");
    await new Promise(resolve => child.once("close", resolve));
  }
  assert.equal(stderr.includes(token), false, "server stderr must not contain the bearer token");
  await fs.rm(allowedRoot, { recursive: true, force: true });
}
