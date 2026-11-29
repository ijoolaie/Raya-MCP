import assert from "node:assert/strict";
import fs from "node:fs";
import net from "node:net";
import os from "node:os";
import path from "node:path";
import { spawn } from "node:child_process";
import { randomUUID } from "node:crypto";
import { fileURLToPath } from "node:url";

const here = path.dirname(fileURLToPath(import.meta.url));
const repoRoot = path.resolve(here, "../..");
const serverScript = path.join(repoRoot, "packages/raya-local-mcp/src/server.mjs");
const clientExe = path.join(repoRoot, "packages/raya-local-mcp/native/broker-client/broker-client.exe");
const fixture = fs.mkdtempSync(path.join(os.tmpdir(), "raya-http-broker-disconnect-"));
const root = path.join(fixture, "root");
fs.mkdirSync(root);
const target = path.join(root, "payload.txt");
fs.writeFileSync(target, "HTTP-DISCONNECT-MUST-CANCEL-BROKER-CLIENT");
const pipePath = "\\\\.\\pipe\\RayaHttpDisconnectProbe-" + randomUUID();
const token = randomUUID() + randomUUID();
const connections = [];
let helperReady = false;
let helperStdout = "";
let helperStderr = "";
const helperLines = [];
const pipeServerScript = path.join(fixture, "fake-broker-pipe.ps1");
fs.writeFileSync(pipeServerScript, String.raw`param([string]$PipeName)
$ErrorActionPreference = 'Stop'
$code = @"
using System;
using System.IO;
using System.IO.Pipes;
using System.Text;
public static class RayaHttpFakeBrokerPipe {
    static void WriteU16(byte[] b, int o, ushort v) { Buffer.BlockCopy(BitConverter.GetBytes(v), 0, b, o, 2); }
    static void WriteU32(byte[] b, int o, uint v) { Buffer.BlockCopy(BitConverter.GetBytes(v), 0, b, o, 4); }
    static void WriteFrame(NamedPipeServerStream pipe, ushort type, uint seq, byte[] payload) {
        byte[] frame = new byte[16 + payload.Length];
        Buffer.BlockCopy(Encoding.ASCII.GetBytes("RYA2"), 0, frame, 0, 4);
        WriteU16(frame, 4, 2); WriteU16(frame, 6, type); WriteU32(frame, 8, seq); WriteU32(frame, 12, (uint)payload.Length);
        if (payload.Length != 0) Buffer.BlockCopy(payload, 0, frame, 16, payload.Length);
        pipe.Write(frame, 0, frame.Length); pipe.Flush();
    }
static void WaitForAck(NamedPipeServerStream pipe) {
        byte[] ack = new byte[64]; int count = pipe.Read(ack, 0, ack.Length);
        if (count != 20 || BitConverter.ToUInt16(ack, 6) != 6) throw new IOException("Invalid protocol ACK.");
    }
    static void SendResponse(NamedPipeServerStream pipe, byte[] data) {
        byte[] header = new byte[8]; WriteU32(header, 0, (uint)data.Length); WriteU32(header, 4, (uint)Math.Max(1, data.Length));
        WriteFrame(pipe, 2, 0, header); WaitForAck(pipe); Console.WriteLine("ACK_HEADER"); Console.Out.Flush();
        if (data.Length != 0) { WriteFrame(pipe, 3, 1, data); WaitForAck(pipe); Console.WriteLine("ACK_DATA"); Console.Out.Flush(); }
        WriteFrame(pipe, 4, data.Length == 0 ? 1u : 2u, new byte[0]); WaitForAck(pipe); Console.WriteLine("ACK_END"); Console.Out.Flush();
    }
    static byte[] DirectoryData() {
        string name = "search-pending.txt"; byte[] nameBytes = Encoding.Unicode.GetBytes(name);
        byte[] data = new byte[8 + 38 + nameBytes.Length];
        WriteU16(data, 0, 1); WriteU16(data, 2, 0); WriteU32(data, 4, 1);
        WriteU16(data, 8, (ushort)name.Length); WriteU32(data, 10, 0x80); Buffer.BlockCopy(BitConverter.GetBytes((ulong)128), 0, data, 14, 8);
        Buffer.BlockCopy(nameBytes, 0, data, 46, nameBytes.Length); return data;
    }
    static byte[] SnapshotData() {
        byte[] data = new byte[40]; for (int i = 0; i < 32; i++) data[i] = (byte)(i + 1);
        Buffer.BlockCopy(BitConverter.GetBytes((ulong)128), 0, data, 32, 8); return data;
    }
    public static void Run(string name) {
        int id = 0; Console.WriteLine("READY"); Console.Out.Flush();
        while (true) {
            using (var pipe = new NamedPipeServerStream(name, PipeDirection.InOut, 1, PipeTransmissionMode.Message, PipeOptions.None)) {
                pipe.WaitForConnection(); id++;
                byte[] request = new byte[65536]; int count = pipe.Read(request, 0, request.Length);
                int operation = count >= 18 ? BitConverter.ToUInt16(request, 16) : -1;
                Console.WriteLine("ACCEPT:" + id + ":" + operation); Console.Out.Flush();
                if (id == 7 && operation == 2) { Console.WriteLine("RESPOND_DIR"); Console.Out.Flush(); SendResponse(pipe, DirectoryData()); }
                else if (id == 8 && operation == 7) SendResponse(pipe, SnapshotData());
                else if (id == 10 && operation == 9) SendResponse(pipe, new byte[0]);
                byte[] buffer = new byte[65536];
                try { while (pipe.IsConnected) { int n = pipe.Read(buffer, 0, buffer.Length); if (n == 0) break; } } catch { }
                Console.WriteLine("CLOSE:" + id); Console.Out.Flush();
            }
        }
    }
}
"@
Add-Type -TypeDefinition $code
[RayaHttpFakeBrokerPipe]::Run($PipeName)
`);
const pipeName = pipePath.slice(pipePath.lastIndexOf("\\") + 1);
const pipeServer = spawn("powershell.exe", ["-NoLogo", "-NoProfile", "-NonInteractive", "-ExecutionPolicy", "Bypass", "-File", pipeServerScript, pipeName], { windowsHide: true, stdio: ["ignore", "pipe", "pipe"] });
function onPipeServerOutput(chunk) {
  helperStdout += chunk.toString("utf8");
  const lines = helperStdout.split(/\r?\n/);
  helperStdout = lines.pop() || "";
  for (const line of lines) {
    if (line) helperLines.push(line);
    if (line === "READY") helperReady = true;
    else if (line.startsWith("ACCEPT:")) {
      const [, idText, opText] = line.split(":");
      const id = Number(idText);
      connections[id - 1] = { index: id - 1, operation: Number(opText), socket: { destroyed: false, destroy() { this.destroyed = true; } }, closed: deferred() };
    } else if (line.startsWith("CLOSE:")) {
      const id = Number(line.slice(6));
      const event = connections[id - 1];
      if (event) { event.socket.destroyed = true; event.closed.resolve(); }
    }
  }
}
pipeServer.stdout.on("data", onPipeServerOutput);
pipeServer.stderr.on("data", chunk => { helperStderr = (helperStderr + chunk.toString("utf8")).slice(-12000); });
pipeServer.once("error", error => { helperStderr += String(error); });
function deferred() {
  let resolve;
  const promise = new Promise(r => { resolve = r; });
  return { promise, resolve };
}

async function waitFor(predicate, label, timeoutMs = 5000) {
  const end = Date.now() + timeoutMs;
  while (Date.now() < end) {
    if (predicate()) return;
    await new Promise(resolve => setTimeout(resolve, 10));
  }
  throw new Error("Timed out waiting for " + label);
}

async function waitForConnection(index) {
  try { await waitFor(() => Boolean(connections[index]), "native Broker client connection " + (index + 1)); }
  catch (error) { throw new Error(error.message + " | helper=" + helperStdout + " | helperError=" + helperStderr + " | log=" + helperLines.join(";") + " | accepted=" + connections.map(c => c ? c.operation : null).join(",")); }
  return connections[index];
}

async function freePort() {
  const probe = net.createServer();
  await new Promise((resolve, reject) => {
    probe.once("error", reject);
    probe.listen(0, "127.0.0.1", resolve);
  });
  const port = probe.address().port;
  await new Promise(resolve => probe.close(resolve));
  return port;
}

async function initializeSession(endpoint, headers) {
  const init = await fetch(endpoint, {
    method: "POST",
    headers,
    body: JSON.stringify({
      jsonrpc: "2.0", id: 1, method: "initialize",
      params: { protocolVersion: "2025-03-26", capabilities: {}, clientInfo: { name: "disconnect-acceptance", version: "1" } }
    })
  });
  assert.equal(init.status, 200);
  const sessionId = init.headers.get("mcp-session-id");
  assert.ok(sessionId);
  await init.text();
  const sessionHeaders = { ...headers, "mcp-session-id": sessionId, "mcp-protocol-version": "2025-03-26" };
  const initialized = await fetch(endpoint, {
    method: "POST", headers: sessionHeaders,
    body: JSON.stringify({ jsonrpc: "2.0", method: "notifications/initialized" })
  });
  assert.equal(initialized.status, 202);
  return { sessionId, sessionHeaders };
}

async function main() {
  assert.equal(process.platform, "win32", "the HTTP named-pipe acceptance is Windows-only");
  assert.ok(fs.existsSync(clientExe), "packaged native Broker client must be built");
  try { await waitFor(() => helperReady, "message-mode .NET named-pipe test server readiness"); } catch (error) { throw new Error(error.message + " | helperError=" + helperStderr); }

  const port = await freePort();
  const env = {
    ...process.env,
    MCP_HOST: "127.0.0.1",
    MCP_PORT: String(port),
    MCP_BEARER_TOKEN: token,
    MCP_ALLOWED_ROOTS: root,
    RAYA_BROKER_REQUIRED: "true",
    RAYA_BROKER_PIPE: pipePath,
    RAYA_BROKER_ROOTS_JSON: JSON.stringify({ httpRoot: root }),
    RAYA_BROKER_CLIENT_EXE: clientExe
  };
  const child = spawn(process.execPath, [serverScript, "--http"], {
    cwd: repoRoot,
    env,
    windowsHide: true,
    stdio: ["ignore", "ignore", "pipe"]
  });
  let stderr = "";
  child.stderr.on("data", chunk => { stderr = (stderr + chunk.toString("utf8")).slice(-20000); });
  const endpoint = "http://127.0.0.1:" + port + "/mcp";
  const headers = {
    authorization: "Bearer " + token,
    "content-type": "application/json",
    accept: "application/json, text/event-stream"
  };
  const sessions = [];
  let childClosed = false;
  child.once("close", () => { childClosed = true; });

  try {
    await waitFor(() => stderr.includes("Local MCP HTTP endpoint listening"), "Local MCP HTTP listener");
    const firstSession = await initializeSession(endpoint, headers);
    sessions.push(firstSession);

    const malformed = await fetch(endpoint, { method: "POST", headers: firstSession.sessionHeaders, body: "{broken" });
    assert.equal(malformed.status, 400, "malformed JSON-RPC must be rejected before the MCP transport");
    const batch = await fetch(endpoint, {
      method: "POST", headers: firstSession.sessionHeaders,
      body: JSON.stringify([{ jsonrpc: "2.0", id: 8, method: "tools/list" }])
    });
    assert.equal(batch.status, 400, "JSON-RPC batch requests must be explicitly rejected");
    const oversized = await fetch(endpoint, {
      method: "POST", headers: firstSession.sessionHeaders,
      body: "x".repeat(1024 * 1024 + 1)
    });
    assert.equal(oversized.status, 413, "oversized request bodies must be rejected at the 1 MiB cap");

    const pending = await fetch(endpoint, {
      method: "POST",
      headers: firstSession.sessionHeaders,
      body: JSON.stringify({
        jsonrpc: "2.0", id: 2, method: "tools/call",
        params: { name: "file_read_chunk", arguments: { path: target } }
      })
    });
    assert.equal(pending.status, 200);
    const firstConnection = await waitForConnection(0);
    await new Promise(resolve => setTimeout(resolve, 100));
    assert.equal(firstConnection.socket.destroyed, false, "fake Broker must keep the first native request pending before HTTP cancellation");
    const disconnectStarted = Date.now();
    await pending.body.cancel();
    const disconnectElapsedMs = Date.now() - disconnectStarted;
    assert.ok(disconnectElapsedMs < 1500, "HTTP disconnect must abort the native client well before its 5-second I/O deadline");
    await firstConnection.closed.promise;
    assert.ok(firstConnection.socket.destroyed, "HTTP response disconnect must terminate the native client pipe");
    await waitFor(() => stderr.includes('"tool":"file_read_chunk","ok":false'), "cancelled Local MCP handler settlement");

    const next = await fetch(endpoint, {
      method: "POST",
      headers: firstSession.sessionHeaders,
      body: JSON.stringify({
        jsonrpc: "2.0", id: 2, method: "tools/call",
        params: { name: "workspace_roots", arguments: {} }
      })
    });
    assert.equal(next.status, 200, "HTTP MCP session must remain usable after one request disconnects");
    const nextBody = await next.text();
    assert.ok(nextBody.includes(path.basename(fixture)), "subsequent tool call must return configured roots");

    const pendingClose = await fetch(endpoint, {
      method: "POST", headers: firstSession.sessionHeaders,
      body: JSON.stringify({
        jsonrpc: "2.0", id: 4, method: "tools/call",
        params: { name: "list_directory", arguments: { path: root, recursive: false, maxDepth: 0, maxEntries: 20, includeHidden: false } }
      })
    });
    assert.equal(pendingClose.status, 200);
    const secondConnection = await waitForConnection(1);
    const deleteResponse = await fetch(endpoint, {
      method: "DELETE",
      headers: firstSession.sessionHeaders
    });
    assert.ok(deleteResponse.status < 500, "session DELETE must be handled");
    await secondConnection.closed.promise;
    assert.ok(secondConnection.socket.destroyed, "closing the MCP session must abort its active Broker client");

    const secondSession = await initializeSession(endpoint, headers);
    sessions.push(secondSession);
    const pendingMultiple = await fetch(endpoint, {
      method: "POST", headers: secondSession.sessionHeaders,
      body: JSON.stringify({
        jsonrpc: "2.0", id: 5, method: "tools/call",
        params: { name: "read_multiple_files", arguments: { paths: [target] } }
      })
    });
    assert.equal(pendingMultiple.status, 200);
    const thirdConnection = await waitForConnection(2);
    const batchCancelStarted = Date.now();
    await pendingMultiple.body.cancel();
    const batchCancelElapsedMs = Date.now() - batchCancelStarted;
    assert.ok(batchCancelElapsedMs < 1500, "HTTP disconnect must cancel the Broker batch read before its I/O deadline");
    await thirdConnection.closed.promise;
    assert.ok(thirdConnection.socket.destroyed, "disconnect must cancel advanced-tool batch reads");

    const uploadId = randomUUID();
    const uploadPath = path.join(root, "http-disconnect-upload.txt");
    const uploadContent = "UPLOAD-CANCEL-MUST-CLOSE-NATIVE-CLIENT";
    const pendingUpload = await fetch(endpoint, {
      method: "POST", headers: secondSession.sessionHeaders,
      body: JSON.stringify({
        jsonrpc: "2.0", id: 6, method: "tools/call",
        params: { name: "file_write_chunk", arguments: { path: uploadPath, uploadId, content: uploadContent, offsetBytes: 0, totalBytes: Buffer.byteLength(uploadContent) } }
      })
    });
    assert.equal(pendingUpload.status, 200);
    const fourthConnection = await waitForConnection(3);
    const uploadCancelStarted = Date.now();
    await pendingUpload.body.cancel();
    const uploadCancelElapsedMs = Date.now() - uploadCancelStarted;
    assert.ok(uploadCancelElapsedMs < 1500, "HTTP disconnect must cancel the final Broker upload publication promptly");
    await fourthConnection.closed.promise;
    assert.ok(fourthConnection.socket.destroyed, "disconnect must terminate the final upload Broker client");
    await waitFor(() => stderr.includes("\"tool\":\"file_write_chunk\",\"ok\":false"), "cancelled upload handler settlement");
    const abortCheck = await fetch(endpoint, {
      method: "POST", headers: secondSession.sessionHeaders,
      body: JSON.stringify({ jsonrpc: "2.0", id: 7, method: "tools/call", params: { name: "file_write_abort", arguments: { uploadId } } })
    });
    assert.equal(abortCheck.status, 200);
    const abortBody = await abortCheck.text();
    assert.ok(abortBody.includes("removed") && abortBody.includes("false"), "cancelled upload must already be removed from the session registry");

    const pendingInfo = await fetch(endpoint, {
      method: "POST", headers: secondSession.sessionHeaders,
      body: JSON.stringify({ jsonrpc: "2.0", id: 8, method: "tools/call", params: { name: "get_file_info", arguments: { path: target } } })
    });
    assert.equal(pendingInfo.status, 200);
    const fifthConnection = await waitForConnection(4);
    const metadataCancelStarted = Date.now();
    await pendingInfo.body.cancel();
    const metadataCancelElapsedMs = Date.now() - metadataCancelStarted;
    assert.ok(metadataCancelElapsedMs < 1500, "HTTP disconnect must cancel Broker metadata reads promptly");
    await fifthConnection.closed.promise;
    assert.ok(fifthConnection.socket.destroyed, "disconnect must terminate the Broker metadata client");

    const pendingTail = await fetch(endpoint, {
      method: "POST", headers: secondSession.sessionHeaders,
      body: JSON.stringify({ jsonrpc: "2.0", id: 9, method: "tools/call", params: { name: "read_file_tail", arguments: { path: target, lines: 10 } } })
    });
    assert.equal(pendingTail.status, 200);
    const sixthConnection = await waitForConnection(5);
    const tailCancelStarted = Date.now();
    await pendingTail.body.cancel();
    const tailCancelElapsedMs = Date.now() - tailCancelStarted;
    assert.ok(tailCancelElapsedMs < 1500, "HTTP disconnect must cancel Broker tail reads promptly");
    await sixthConnection.closed.promise;
    assert.ok(sixthConnection.socket.destroyed, "disconnect must terminate the Broker tail client");
const pendingContentSearch = await fetch(endpoint, {
      method: "POST", headers: secondSession.sessionHeaders,
      body: JSON.stringify({
        jsonrpc: "2.0", id: 10, method: "tools/call",
        params: { name: "start_search", arguments: { roots: [root], pattern: "unlikely-content-match", mode: "content", regex: false, maxResults: 5, maxDepth: 1, includeHidden: false, extensions: [] } }
      })
    });
    assert.equal(pendingContentSearch.status, 200);
    const seventhConnection = await waitForConnection(6);
    const snapshotCreateConnection = await waitForConnection(7);
    const contentReadConnection = await waitForConnection(8);
    assert.equal(seventhConnection.operation, 2, "content search must enumerate its root before reading files");
    assert.equal(snapshotCreateConnection.operation, 7, "content search must create an immutable Broker snapshot");
    assert.equal(contentReadConnection.operation, 8, "content search must enter Broker snapshot content read");
    await seventhConnection.closed.promise;
    await snapshotCreateConnection.closed.promise;
    const contentCancelStarted = Date.now();
    await pendingContentSearch.body.cancel();
    const contentCancelElapsedMs = Date.now() - contentCancelStarted;
    assert.ok(contentCancelElapsedMs < 1500, "HTTP response disconnect must cancel content search during an in-flight Broker snapshot read");
    await contentReadConnection.closed.promise;
    assert.ok(contentReadConnection.socket.destroyed, "content-search snapshot-read native pipe must close on HTTP cancellation");
    const snapshotCloseConnection = await waitForConnection(9);
    assert.equal(snapshotCloseConnection.operation, 9, "aborted content search must attempt Broker snapshot cleanup");
    await snapshotCloseConnection.closed.promise;
    assert.ok(snapshotCloseConnection.socket.destroyed, "Broker snapshot cleanup request must complete after cancelled content read");

    const pendingFilenameSearch = await fetch(endpoint, {
      method: "POST", headers: secondSession.sessionHeaders,
      body: JSON.stringify({
        jsonrpc: "2.0", id: 11, method: "tools/call",
        params: { name: "start_search", arguments: { roots: [root], pattern: "unlikely-filename-match", mode: "filename", regex: false, maxResults: 5, maxDepth: 1, includeHidden: false, extensions: [] } }
      })
    });
    assert.equal(pendingFilenameSearch.status, 200);
    const filenameSearchConnection = await waitForConnection(10);
    assert.equal(filenameSearchConnection.operation, 2, "filename search must enumerate the configured root");
    child.kill();
    await filenameSearchConnection.closed.promise;
    await waitFor(() => childClosed, "Local MCP shutdown after active request cancellation", 7000);
    assert.ok(filenameSearchConnection.socket.destroyed, "server shutdown must abort active Broker filename search");

    process.stdout.write(JSON.stringify({
      ok: true,
      checks: 52,
      realLocalMcpHttpServer: true,
      malformedBatchAndOversizedBodiesRejected: true,
      disconnectElapsedMs,
      responseDisconnectAbortedTool: firstConnection.socket.destroyed,
      sessionRemainsUsable: next.status === 200,
      sessionDeleteAbortedDirectoryTool: secondConnection.socket.destroyed,
      responseDisconnectAbortedBatchRead: thirdConnection.socket.destroyed,
      batchCancelElapsedMs,
      uploadCancelElapsedMs,
      metadataCancelElapsedMs,
      tailCancelElapsedMs,
      contentCancelElapsedMs,
      httpDisconnectAbortedContentSearchDuringSnapshotRead: contentReadConnection.socket.destroyed,
      contentSearchDirectoryEnumerated: seventhConnection.operation === 2,
      contentSearchSnapshotCreated: snapshotCreateConnection.operation === 7,
      contentSearchSnapshotCleanupCompleted: snapshotCloseConnection.socket.destroyed,
      serverShutdownAbortedFilenameSearch: filenameSearchConnection.socket.destroyed,
      nativeClientConnections: connections.length
    }) + "\n");
  } finally {
    if (!childClosed) {
      child.kill();
      await Promise.race([
        new Promise(resolve => child.once("close", resolve)),
        new Promise(resolve => setTimeout(resolve, 3000))
      ]);
    }
    for (const connection of connections) {
      if (!connection.socket.destroyed) connection.socket.destroy();
    }
    if (pipeServer && !pipeServer.killed) { pipeServer.kill(); await Promise.race([new Promise(resolve => pipeServer.once("close", resolve)), new Promise(resolve => setTimeout(resolve, 3000))]); }
    fs.rmSync(fixture, { recursive: true, force: true });
  }
}

main().catch(error => {
  console.error(error);
  process.exitCode = 1;
});
