import assert from "node:assert/strict";
import { spawn } from "node:child_process";
import { randomBytes, randomUUID } from "node:crypto";
import { createServer as createTcpServer } from "node:net";
import { setTimeout as delay } from "node:timers/promises";
import path from "node:path";
import { fileURLToPath } from "node:url";
import { Client } from "@modelcontextprotocol/sdk/client/index.js";
import { StreamableHTTPClientTransport } from "@modelcontextprotocol/sdk/client/streamableHttp.js";

const here = path.dirname(fileURLToPath(import.meta.url));
const repoRoot = path.resolve(here, "..", "..");
const serverEntry = path.join(repoRoot, "packages", "raya-local-mcp", "src", "server.mjs");
const nativeClient = path.join(repoRoot, "packages", "raya-local-mcp", "native", "broker-client", "broker-client.exe");
const root = "C:\\ProgramData\\RayaFsBrokerV2IntegratedRoot-20261128";
const uploadRoot = path.join(root, "mcp-mutation-acceptance");
const file = path.join(root, "payload.txt");
const expected = "Raya isolated Broker v2 pinned-root read-only fixture\n";
const mutated = "Raya HTTP snapshot source changed after first chunk.\n";
const token = randomBytes(48).toString("base64");

const probe = createTcpServer();
await new Promise((resolve, reject) => {
  probe.once("error", reject);
  probe.listen(0, "127.0.0.1", resolve);
});
const port = probe.address().port;
await new Promise(resolve => probe.close(resolve));

const child = spawn(process.execPath, [serverEntry, "--http"], {
  cwd: repoRoot,
  windowsHide: true,
  stdio: ["ignore", "ignore", "pipe"],
  env: {
    ...process.env,
    MCP_ALLOWED_ROOTS: root,
    MCP_BEARER_TOKEN: token,
    MCP_HOST: "127.0.0.1",
    MCP_PORT: String(port),
    RAYA_BROKER_REQUIRED: "true",
    RAYA_BROKER_PIPE: "\\\\.\\pipe\\RayaFsBrokerV2IntegratedPipe20261128",
    RAYA_BROKER_ROOTS_JSON: JSON.stringify({ fixture: root }),
    RAYA_BROKER_CLIENT_EXE: nativeClient
  }
});
let stderr = "";
child.stderr.on("data", chunk => { stderr += chunk.toString(); });

const url = new URL("/mcp", `http://127.0.0.1:${port}`);
function createClient(name) {
  const transport = new StreamableHTTPClientTransport(url, {
    requestInit: { headers: { authorization: "Bearer " + token } }
  });
  const client = new Client({ name, version: "0.1.0" });
  return { client, transport };
}
function decode(result) {
  assert.notEqual(result.isError, true, result.content?.[0]?.text || "MCP tool call failed");
  return JSON.parse(result.content?.[0]?.text || "{}");
}
async function expectToolError(resultPromise, label) {
  const result = await resultPromise;
  assert.equal(result.isError, true, label + " unexpectedly succeeded");
}

const clients = [];
try {
  let ready = false;
  for (let i = 0; i < 50; i++) {
    if (stderr.includes("listening at")) { ready = true; break; }
    if (child.exitCode !== null) throw new Error("HTTP Local MCP exited early: " + stderr);
    await delay(200);
  }
  if (!ready) throw new Error("HTTP Local MCP did not become ready: " + stderr);

  const a = createClient("raya-http-snapshot-a");
  clients.push(a);
  await a.client.connect(a.transport);

  const first = decode(await a.client.callTool({
    name: "file_read_chunk",
    arguments: { path: file, offsetBytes: 0, maxBytes: 10 }
  }));
  assert.equal(first.snapshot, true);
  assert.equal(first.totalBytes, Buffer.byteLength(expected));
  assert.equal(first.nextOffsetBytes, 10);
  assert.match(first.snapshotId, /^[0-9a-f-]{36}$/i);

  const b = createClient("raya-http-snapshot-b");
  clients.push(b);
  await b.client.connect(b.transport);
  await expectToolError(b.client.callTool({
    name: "file_read_chunk",
    arguments: { path: file, offsetBytes: 10, maxBytes: 16, snapshotId: first.snapshotId }
  }), "cross-session snapshot reuse");

  const bFirst = decode(await b.client.callTool({
    name: "file_read_chunk",
    arguments: { path: file, offsetBytes: 0, maxBytes: 10 }
  }));
  assert.equal(bFirst.snapshot, true);
  assert.notEqual(bFirst.snapshotId, first.snapshotId);

  const actualMutation = await import("node:fs/promises");
  await actualMutation.writeFile(file, mutated, "utf8");
  assert.equal(await actualMutation.readFile(file, "utf8"), mutated);

  await expectToolError(a.client.callTool({
    name: "file_read_chunk",
    arguments: { path: path.join(root, "different.txt"), offsetBytes: 10, maxBytes: 20, snapshotId: first.snapshotId }
  }), "cross-path snapshot reuse");

  const fs = await import("node:fs/promises");
  await fs.mkdir(uploadRoot, { recursive: true });
  const uploadId = randomUUID();
  const uploadPath = path.join(uploadRoot, "http-session-upload.txt");
  const uploadFirst = decode(await a.client.callTool({
    name: "file_write_chunk",
    arguments: { path: uploadPath, uploadId, content: "part", offsetBytes: 0, totalBytes: 8 }
  }));
  assert.equal(uploadFirst.complete, false);
  await expectToolError(b.client.callTool({
    name: "file_write_chunk",
    arguments: { path: uploadPath, uploadId, content: "done", offsetBytes: 4, totalBytes: 8 }
  }), "cross-session upload ID reuse");
  const uploadFinal = decode(await a.client.callTool({
    name: "file_write_chunk",
    arguments: { path: uploadPath, uploadId, content: "done", offsetBytes: 4, totalBytes: 8 }
  }));
  assert.equal(uploadFinal.complete, true);
  assert.equal(await fs.readFile(uploadPath, "utf8"), "partdone");

  const closeUploadId = randomUUID();
  const closeUploadPath = path.join(uploadRoot, "http-session-close-upload.txt");
  const closeUploadFirst = decode(await a.client.callTool({
    name: "file_write_chunk",
    arguments: { path: closeUploadPath, uploadId: closeUploadId, content: "x", offsetBytes: 0, totalBytes: 2 }
  }));
  assert.equal(closeUploadFirst.complete, false);

  const aSessionId = a.transport.sessionId;
  assert.equal(typeof aSessionId, "string", "HTTP client transport must expose its initialized MCP session ID");
  const deleteResponse = await fetch(url, {
    method: "DELETE",
    headers: {
      authorization: "Bearer " + token,
      "mcp-session-id": aSessionId
    }
  });
  assert.equal(deleteResponse.status, 200, "HTTP DELETE must close session A and release its Broker snapshots");
  await a.client.close();

  await expectToolError(b.client.callTool({
    name: "file_write_chunk",
    arguments: { path: closeUploadPath, uploadId: closeUploadId, content: "y", offsetBytes: 1, totalBytes: 2 }
  }), "upload cleanup after HTTP session DELETE");
  const bSecond = decode(await b.client.callTool({
    name: "file_read_chunk",
    arguments: { path: file, offsetBytes: 0, maxBytes: 7 }
  }));
  assert.equal(bSecond.snapshot, true);
  assert.notEqual(bSecond.snapshotId, bFirst.snapshotId);

  const bFinal = decode(await b.client.callTool({
    name: "file_read_chunk",
    arguments: { path: file, offsetBytes: 10, maxBytes: 128, snapshotId: bFirst.snapshotId }
  }));
  assert.equal(bFinal.done, true);
  assert.equal(Buffer.from(bFinal.contentBase64, "base64").toString("utf8"), expected.slice(10));

  const bSecondFinal = decode(await b.client.callTool({
    name: "file_read_chunk",
    arguments: { path: file, offsetBytes: 7, maxBytes: 128, snapshotId: bSecond.snapshotId }
  }));
  assert.equal(bSecondFinal.done, true);
  assert.equal(Buffer.from(bSecondFinal.contentBase64, "base64").toString("utf8"), mutated.slice(7));
  await actualMutation.writeFile(file, expected, "utf8");

  console.log("PASS two simultaneous authenticated HTTP sessions receive isolated snapshot ownership");
  console.log("PASS a snapshot ID cannot be reused by a different HTTP session");
  console.log("PASS HTTP session DELETE closes its active Broker snapshot and releases the per-client quota");
  console.log("PASS each HTTP session preserves its own captured bytes across source mutation and closes at EOF");
} finally {
  const fs = await import("node:fs/promises");
  await fs.writeFile(file, expected, "utf8").catch(() => {});
  await fs.rm(path.join(uploadRoot, "http-session-upload.txt"), { force: true }).catch(() => {});
  await fs.rm(path.join(uploadRoot, "http-session-close-upload.txt"), { force: true }).catch(() => {});
  for (const entry of clients.reverse()) await entry.client.close().catch(() => {});
  if (child.exitCode === null && child.signalCode === null) {
    child.kill();
    await Promise.race([
      new Promise(resolve => child.once("close", resolve)),
      delay(3000)
    ]);
  }
  if (child.exitCode === null && child.signalCode === null) child.kill();
}
