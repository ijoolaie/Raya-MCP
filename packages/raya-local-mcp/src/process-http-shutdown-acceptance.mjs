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

if (process.platform !== "win32") throw new Error("This acceptance runner requires Windows.");
const here = path.dirname(fileURLToPath(import.meta.url));
const packageRoot = path.resolve(here, "..", "..", "..");
const serverPath = path.join(packageRoot, "server.mjs");
const root = await fs.mkdtemp(path.join(os.tmpdir(), "raya-http-process-shutdown-"));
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
child.stderr.on("data", chunk => { stderr = (stderr + chunk.toString()).slice(-16000); });
const transport = new StreamableHTTPClientTransport(new URL("http://127.0.0.1:" + port + "/mcp"), {
  requestInit: { headers: { Authorization: "Bearer " + token } }
});
const client = new Client({ name: "raya-http-process-shutdown-acceptance", version: "1.0.0" });
function parse(result) {
  if (result.isError) throw new Error("MCP tool failed: " + JSON.stringify(result));
  const text = result.content?.find(item => item.type === "text")?.text;
  if (!text) throw new Error("MCP tool returned no text.");
  return JSON.parse(text);
}
function processExists(pid) {
  try { process.kill(pid, 0); return true; }
  catch (error) { if (error.code === "ESRCH") return false; throw error; }
}
function check(name, condition) {
  assert.ok(condition, name);
  process.stdout.write("PASS " + name + "\n");
}
try {
  let ready = false;
  for (let attempt = 0; attempt < 50; attempt++) {
    if (stderr.includes("listening at")) { ready = true; break; }
    if (child.exitCode !== null) throw new Error("HTTP server exited early: " + stderr);
    await new Promise(resolve => setTimeout(resolve, 100));
  }
  assert.ok(ready, "HTTP server started: " + stderr);
  await client.connect(transport);
  const started = parse(await client.callTool({
    name: "start_process",
    arguments: { executable: process.execPath, args: ["-e", "setInterval(()=>{},1000)"], cwd: root, initialWaitMs: 100 }
  }));
  assert.ok(started.pid && processExists(started.pid));
  check("HTTP server launched managed child process", true);

  const serverClosed = new Promise(resolve => child.once("close", resolve));
  child.kill("SIGTERM");
  await Promise.race([
    serverClosed,
    new Promise((_, reject) => setTimeout(() => reject(new Error("HTTP server did not close after SIGTERM: " + stderr)), 20000))
  ]);
  const deadline = Date.now() + 5000;
  while (processExists(started.pid) && Date.now() < deadline) await new Promise(resolve => setTimeout(resolve, 100));
  check("HTTP SIGTERM shutdown reaps managed child", !processExists(started.pid));
  process.stdout.write("PROCESS_HTTP_SHUTDOWN_ACCEPTANCE_PASS checks=2\n");
} finally {
  await client.close().catch(() => {});
  if (child.exitCode === null) child.kill("SIGKILL");
  await fs.rm(root, { recursive: true, force: true });
}
