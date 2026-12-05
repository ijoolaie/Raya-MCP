import assert from "node:assert/strict";
import fs from "node:fs/promises";
import os from "node:os";
import path from "node:path";
import net from "node:net";
import { spawn } from "node:child_process";
import test from "node:test";
import { fileURLToPath } from "node:url";

const serverPath = fileURLToPath(new URL("../src/admin-panel/server.mjs", import.meta.url));
const coreStdioExample = fileURLToPath(new URL("../../raya-mcp-core/examples/minimal-stdio-server.mjs", import.meta.url));

async function freePort() {
  const server = net.createServer();
  await new Promise((resolve, reject) => server.once("error", reject).listen(0, "127.0.0.1", resolve));
  const port = server.address().port;
  await new Promise(resolve => server.close(resolve));
  return port;
}

test("Admin Panel endpoint profiles support authenticated create, update and delete without storing secret values", async t => {
  const root = await fs.mkdtemp(path.join(os.tmpdir(), "raya-bridge-endpoints-"));
  const configDir = path.join(root, "raya-admin-panel");
  const localAppData = path.join(root, "localappdata");
  await fs.mkdir(configDir, { recursive: true });
  await fs.mkdir(localAppData, { recursive: true });
  const panelConfig = path.join(configDir, "panel-config.json");
  const rayaConfig = path.join(root, "raya-config.json");
  const endpointsFile = path.join(configDir, "mcp-endpoints.json");
  const panelTemplate = JSON.parse(await fs.readFile(new URL("../panel-config.example.json", import.meta.url), "utf8"));
  panelTemplate.allowedRoots = [root];
  await fs.writeFile(panelConfig, JSON.stringify(panelTemplate));
  const runtimeTemplate = JSON.parse(await fs.readFile(new URL("../raya-config.example.json", import.meta.url), "utf8"));
  await fs.writeFile(rayaConfig, JSON.stringify(runtimeTemplate));
  await fs.writeFile(endpointsFile, JSON.stringify({ version: 1, endpoints: [] }));
  const port = await freePort();
  const token = "test-panel-token-".padEnd(40, "x");
  const child = spawn(process.execPath, [serverPath], {
    cwd: root,
    env: {
      ...process.env,
      RAYA_WORKSPACE_ROOT: root,
      RAYA_PANEL_CONFIG_FILE: panelConfig,
      RAYA_CONFIG_FILE: rayaConfig,
      RAYA_MCP_ENDPOINTS_FILE: endpointsFile,
      RAYA_PANEL_PORT: String(port),
      RAYA_PANEL_TOKEN: token,
      CONTROL_PLANE_API_KEY: "",
      LOCALAPPDATA: localAppData,
      RAYA_PANEL_NO_BROWSER: "true",
      RAYA_SERVICE_TOKEN: "secret-value"
    },
    windowsHide: true,
    stdio: ["ignore", "pipe", "pipe"]
  });
  let output = "";
  let stderr = "";
  child.stdout.on("data", chunk => output += chunk.toString());
  child.stderr.on("data", chunk => stderr += chunk.toString());
  const base = "http://127.0.0.1:" + port;
  const headers = { authorization: "Bearer " + token, "content-type": "application/json" };
  const wait = async () => {
    const deadline = Date.now() + 8000;
    while (Date.now() < deadline) {
      if (child.exitCode !== null) throw new Error("Admin Panel exited: " + stderr);
      try {
        const response = await fetch(base + "/api/mcp/endpoints", { headers });
        if (response.status === 200) return;
      } catch {}
      await new Promise(resolve => setTimeout(resolve, 100));
    }
    throw new Error("Admin Panel did not become ready: " + output + stderr);
  };
  t.after(async () => {
    if (child.exitCode === null) {
      child.kill();
      await Promise.race([
        new Promise(resolve => child.once("close", resolve)),
        new Promise(resolve => setTimeout(resolve, 2000))
      ]);
    }
    await fs.rm(root, { recursive: true, force: true });
  });

  await wait();
  const unauthenticated = await fetch(base + "/api/mcp/endpoints");
  assert.equal(unauthenticated.status, 401);

  const startupStatus = await fetch(base + "/api/status", { headers });
  assert.equal(startupStatus.status, 200);
  const startupBody = await startupStatus.json();
  assert.equal(startupBody.apiKeyAvailable, false);

  const diagnostics = await fetch(base + "/api/diagnostics", { headers });
  assert.equal(diagnostics.status, 200);
  const diagnosticsBody = await diagnostics.json();
  assert.equal(diagnosticsBody.panel.ok, true);
  assert.equal(typeof diagnosticsBody.credential.available, "boolean");
  assert.equal(JSON.stringify(diagnosticsBody).includes("secret-value"), false);

  const rejectedCredential = await fetch(base + "/api/credentials/replace", { method: "POST", headers, body: JSON.stringify({ apiKey: "short" }) });
  assert.equal(rejectedCredential.status, 400);

  const profile = {
    id: "local-tools",
    name: "Local tools",
    transport: "stdio",
    command: "node",
    args: [coreStdioExample],
    cwd: path.dirname(coreStdioExample),
    env: { SERVICE_TOKEN: "RAYA_SERVICE_TOKEN" }
  };
  const create = await fetch(base + "/api/mcp/endpoints/save", { method: "POST", headers, body: JSON.stringify({ endpoint: profile }) });
  assert.equal(create.status, 200);
  assert.equal((await create.json()).created, true);

  const duplicateCreate = await fetch(base + "/api/mcp/endpoints/save", { method: "POST", headers, body: JSON.stringify({ endpoint: profile }) });
  assert.equal(duplicateCreate.status, 400);

  const listed = await fetch(base + "/api/mcp/endpoints", { headers });
  const listedBody = await listed.json();
  assert.equal(listedBody.endpoints.length, 1);
  assert.equal(listedBody.endpoints[0].id, profile.id);
  assert.equal(JSON.stringify(listedBody).includes("RAYA_SERVICE_TOKEN"), false);
  assert.equal(JSON.stringify(listedBody).includes("server.mjs"), false);

  const configResponse = await fetch(base + "/api/mcp/endpoints/config", { headers });
  const configBody = await configResponse.json();
  assert.equal(configBody.endpoints[0].env.SERVICE_TOKEN, "RAYA_SERVICE_TOKEN");
  assert.equal(JSON.stringify(configBody).includes("secret-value"), false);

  const updatedProfile = { ...profile, name: "Updated local tools", args: [coreStdioExample] };
  const update = await fetch(base + "/api/mcp/endpoints/save", { method: "POST", headers, body: JSON.stringify({ endpoint: updatedProfile, originalId: profile.id }) });
  assert.equal(update.status, 200);
  assert.equal((await update.json()).created, false);

  const persisted = JSON.parse(await fs.readFile(endpointsFile, "utf8"));
  assert.equal(persisted.endpoints[0].name, "Updated local tools");
  assert.deepEqual(persisted.endpoints[0].env, { SERVICE_TOKEN: "RAYA_SERVICE_TOKEN" });
  assert.equal(JSON.stringify(persisted).includes("secret-value"), false);

  const invalid = await fetch(base + "/api/mcp/endpoints/save", {
    method: "POST", headers,
    body: JSON.stringify({ endpoint: { ...updatedProfile, id: "bad profile", transport: "stdio" }, originalId: profile.id })
  });
  assert.equal(invalid.status, 400);
  const renamed = await fetch(base + "/api/mcp/endpoints/save", {
    method: "POST", headers,
    body: JSON.stringify({ endpoint: { ...updatedProfile, id: "renamed-profile" }, originalId: profile.id })
  });
  assert.equal(renamed.status, 400);
  assert.equal(JSON.parse(await fs.readFile(endpointsFile, "utf8")).endpoints[0].id, profile.id);

  const connect = await fetch(base + "/api/mcp/connect", { method: "POST", headers, body: JSON.stringify({ id: profile.id }) });
  assert.equal(connect.status, 200);
  const connectedList = await fetch(base + "/api/mcp/endpoints", { headers });
  assert.equal((await connectedList.json()).endpoints[0].state, "connected");

  const blockedUpdate = await fetch(base + "/api/mcp/endpoints/save", {
    method: "POST", headers,
    body: JSON.stringify({ endpoint: { ...updatedProfile, name: "Must not update while connected" }, originalId: profile.id })
  });
  assert.equal(blockedUpdate.status, 400);
  const afterBlockedUpdate = JSON.parse(await fs.readFile(endpointsFile, "utf8"));
  assert.equal(afterBlockedUpdate.endpoints[0].name, "Updated local tools");

  const blockedRemove = await fetch(base + "/api/mcp/endpoints/remove", {
    method: "POST", headers, body: JSON.stringify({ id: profile.id })
  });
  assert.equal(blockedRemove.status, 400);
  assert.equal(JSON.parse(await fs.readFile(endpointsFile, "utf8")).endpoints.length, 1);

  const disconnect = await fetch(base + "/api/mcp/disconnect", {
    method: "POST", headers, body: JSON.stringify({ id: profile.id })
  });
  assert.equal(disconnect.status, 200);

  const remove = await fetch(base + "/api/mcp/endpoints/remove", { method: "POST", headers, body: JSON.stringify({ id: profile.id }) });
  assert.equal(remove.status, 200);
  assert.deepEqual(JSON.parse(await fs.readFile(endpointsFile, "utf8")).endpoints, []);
});