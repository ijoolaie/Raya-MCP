import assert from "node:assert/strict";
import fs from "node:fs/promises";
import net from "node:net";
import os from "node:os";
import path from "node:path";
import { spawn } from "node:child_process";
import test from "node:test";
import vm from "node:vm";
import { fileURLToPath } from "node:url";

const HERE = path.dirname(fileURLToPath(import.meta.url));
const PACKAGE = path.resolve(HERE, "..");
const SERVER = path.join(PACKAGE, "src", "admin-panel", "server.mjs");
const HTML = path.join(PACKAGE, "src", "admin-panel", "index.html");

async function reservePort() {
  const server = net.createServer();
  await new Promise((resolve, reject) => server.once("error", reject).listen(0, "127.0.0.1", resolve));
  const { port } = server.address();
  await new Promise(resolve => server.close(resolve));
  return port;
}

function waitForPanel(child, port, timeoutMs = 12000) {
  return new Promise((resolve, reject) => {
    let output = "";
    const timer = setTimeout(() => finish(new Error("Admin Panel did not announce readiness")), timeoutMs);
    const finish = (error, token) => {
      clearTimeout(timer);
      child.stdout.off("data", onData);
      child.once("error", () => {});
      if (error) reject(error); else resolve(token);
    };
    const onData = chunk => {
      output += chunk.toString("utf8");
      const match = output.match(new RegExp(`http://127\\.0\\.0\\.1:${port}/\\?token=([a-f0-9]+)`));
      if (match) finish(null, match[1]);
    };
    child.stdout.on("data", onData);
    child.once("exit", code => finish(new Error(`Admin Panel exited before readiness (code ${code})`)));
  });
}

async function stopChild(child) {
  if (child.exitCode !== null || child.signalCode !== null) return;
  const closed = new Promise(resolve => child.once("exit", resolve));
  child.kill("SIGTERM");
  await Promise.race([closed, new Promise(resolve => setTimeout(resolve, 5000))]);
  if (child.exitCode === null && child.signalCode === null) child.kill("SIGKILL");
}

test("Admin Panel UI exposes credential recovery and independent diagnostics", async () => {
  const html = await fs.readFile(HTML, "utf8");
  const script = html.match(/<script>([\s\S]*?)<\/script>/)?.[1];
  assert.ok(script, "inline script exists");
  assert.doesNotThrow(() => new vm.Script(script));
  for (const id of ["runtimeApiKey", "saveApiKeyBtn", "credentialState", "credentialSaveState", "page-troubleshooting", "runDiagnosticsBtn", "diagnosticSummary", "diagnosticOutput"]) {
    assert.ok(html.includes(`id="${id}"`), `missing UI element ${id}`);
  }
  for (const route of ["/diagnostics", "/credentials/replace"]) assert.ok(script.includes(route), `missing API route ${route}`);
  assert.ok(html.includes("type=\"password\""), "credential input must be masked");
});

test("Admin Panel starts without CONTROL_PLANE_API_KEY and exposes independent status/diagnostics", async t => {
  const temp = await fs.mkdtemp(path.join(os.tmpdir(), "raya-panel-recovery-"));
  const port = await reservePort();
  const panelConfig = path.join(temp, "panel-config.json");
  const runtimeConfig = path.join(temp, "raya-config.json");
  await fs.writeFile(panelConfig, JSON.stringify({ version: 1, allowedRoots: [temp], powershellEnabled: false }));
  await fs.writeFile(runtimeConfig, JSON.stringify({ maxSessions: 32, maxSearches: 8, searchMaxResults: 500, searchMaxDepth: 8 }));
  const env = { ...process.env, RAYA_WORKSPACE_ROOT: temp, RAYA_PANEL_CONFIG_FILE: panelConfig, RAYA_CONFIG_FILE: runtimeConfig, RAYA_TUNNEL_EXE: path.join(temp, "missing-tunnel.exe"), RAYA_PANEL_PORT: String(port), RAYA_PANEL_NO_BROWSER: "true", LOCALAPPDATA: temp };
  delete env.CONTROL_PLANE_API_KEY;
  const child = spawn(process.execPath, [SERVER], { cwd: temp, env, windowsHide: true, stdio: ["ignore", "pipe", "pipe"] });
  let stderr = "";
  child.stderr.on("data", chunk => { stderr += chunk.toString("utf8").slice(0, 4000); });
  t.after(async () => { await stopChild(child); await fs.rm(temp, { recursive: true, force: true }); });

  const token = await waitForPanel(child, port);
  const headers = { authorization: `Bearer ${token}` };
  const statusResponse = await fetch(`http://127.0.0.1:${port}/api/status`, { headers });
  assert.equal(statusResponse.status, 200, stderr);
  const status = await statusResponse.json();
  assert.equal(status.apiKeyAvailable, false);
  assert.equal(status.credential.available, false);

  const diagnosticsResponse = await fetch(`http://127.0.0.1:${port}/api/diagnostics`, { headers });
  assert.equal(diagnosticsResponse.status, 200, stderr);
  const diagnostics = await diagnosticsResponse.json();
  assert.equal(diagnostics.panel.ok, true);
  assert.equal(diagnostics.credential.available, false);
  assert.equal(diagnostics.tunnelExecutable.ok, false);
  assert.ok(!JSON.stringify({ status, diagnostics }).includes("CONTROL_PLANE_API_KEY="), "diagnostics must not expose key material");

  const invalidKeyResponse = await fetch(`http://127.0.0.1:${port}/api/credentials/replace`, { method: "POST", headers: { ...headers, "content-type": "application/json" }, body: JSON.stringify({ apiKey: "short" }) });
  assert.equal(invalidKeyResponse.status, 400, "invalid key input must be rejected before network validation or storage");

  const startResponse = await fetch(`http://127.0.0.1:${port}/api/server/start`, { method: "POST", headers: { ...headers, "content-type": "application/json" }, body: "{}" });
  assert.equal(startResponse.status, 400, "starting the tunnel without a DPAPI key must fail safely");
  const startFailure = await startResponse.json();
  assert.match(startFailure.error, /api_key_missing|credential_store_windows_only/);
});
