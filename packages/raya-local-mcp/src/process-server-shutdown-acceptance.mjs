import assert from "node:assert/strict";
import fs from "node:fs/promises";
import os from "node:os";
import path from "node:path";
import { fileURLToPath } from "node:url";
import { Client } from "@modelcontextprotocol/sdk/client/index.js";
import { StdioClientTransport } from "@modelcontextprotocol/sdk/client/stdio.js";

if (process.platform !== "win32") throw new Error("This acceptance runner requires Windows.");
const here = path.dirname(fileURLToPath(import.meta.url));
const packageRoot = path.resolve(here, "..", "..", "..");
const serverPath = path.join(packageRoot, "server.mjs");
const root = await fs.mkdtemp(path.join(os.tmpdir(), "raya-process-shutdown-"));
const transport = new StdioClientTransport({
  command: process.execPath,
  args: [serverPath],
  env: { ...process.env, MCP_ALLOWED_ROOTS: root }
});
const client = new Client({ name: "raya-process-shutdown-acceptance", version: "1.0.0" });
function parse(result) {
  if (result.isError) throw new Error("MCP tool failed: " + JSON.stringify(result));
  const text = result.content?.find(item => item.type === "text")?.text;
  if (!text) throw new Error("MCP tool returned no text.");
  return JSON.parse(text);
}
function check(name, condition) {
  assert.ok(condition, name);
  process.stdout.write("PASS " + name + "\n");
}
function processExists(pid) {
  try { process.kill(pid, 0); return true; }
  catch (error) { if (error.code === "ESRCH") return false; throw error; }
}
try {
  await client.connect(transport);
  const started = parse(await client.callTool({
    name: "start_process",
    arguments: {
      executable: process.execPath,
      args: ["-e", "setInterval(()=>{},1000)"],
      cwd: root,
      initialWaitMs: 100
    }
  }));
  assert.ok(started.sessionId && started.pid);
  check("server launched managed child process", processExists(started.pid));

  const closed = new Promise(resolve => { transport.onclose = resolve; });
  const serverProcess = transport._process;
  assert.ok(serverProcess?.pid);
  serverProcess.kill("SIGTERM");
  await Promise.race([
    closed,
    new Promise((_, reject) => setTimeout(() => reject(new Error("Server did not close after SIGTERM.")), 15000))
  ]);

  const deadline = Date.now() + 5000;
  while (processExists(started.pid) && Date.now() < deadline) {
    await new Promise(resolve => setTimeout(resolve, 100));
  }
  check("stdio SIGTERM shutdown reaps managed child", !processExists(started.pid));
  process.stdout.write("PROCESS_SERVER_SHUTDOWN_ACCEPTANCE_PASS checks=2\n");
} finally {
  await client.close().catch(() => {});
  if (transport._process && transport._process.exitCode === null) {
    transport._process.kill("SIGKILL");
  }
  await fs.rm(root, { recursive: true, force: true });
}
