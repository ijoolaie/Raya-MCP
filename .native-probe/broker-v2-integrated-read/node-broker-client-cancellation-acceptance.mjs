import assert from "node:assert/strict";
import fs from "node:fs";
import { spawn } from "node:child_process";
import os from "node:os";
import path from "node:path";
import { randomUUID } from "node:crypto";
import { McpServer } from "@modelcontextprotocol/sdk/server/mcp.js";
import { z } from "zod";
import { fileURLToPath } from "node:url";
import { readFileChunkViaBroker } from "../../packages/raya-local-mcp/src/broker-client.mjs";

const here = path.dirname(fileURLToPath(import.meta.url));
const clientExe = path.resolve(here, "../../packages/raya-local-mcp/native/broker-client/broker-client.exe");
const fixture = fs.mkdtempSync(path.join(os.tmpdir(), "raya-broker-cancel-"));
const root = path.join(fixture, "root");
fs.mkdirSync(root);
const target = path.join(root, "payload.txt");
fs.writeFileSync(target, "CANCEL-MUST-REACH-NATIVE-CLIENT");
const pipePath = "\\\\.\\pipe\\RayaCancelProbe-" + randomUUID();
const envKeys = ["RAYA_BROKER_PIPE", "RAYA_BROKER_ROOTS_JSON", "RAYA_BROKER_CLIENT_EXE"];
const previousEnv = Object.fromEntries(envKeys.map(key => [key, process.env[key]]));

function deferred() {
  let resolve;
  const promise = new Promise(r => { resolve = r; });
  return { promise, resolve };
}

async function waitFor(predicate, label, timeoutMs = 3000) {
  const end = Date.now() + timeoutMs;
  while (Date.now() < end) {
    if (predicate()) return;
    await new Promise(resolve => setTimeout(resolve, 10));
  }
  throw new Error("Timed out waiting for " + label);
}

class ProbeTransport {
  onmessage;
  onclose;
  onerror;
  messages = [];
  async start() {}
  async send(message) { this.messages.push(message); }
  async close() { this.onclose?.(); }
  receive(message) { this.onmessage?.(message); }
}

async function main() {
  assert.equal(process.platform, "win32", "the named-pipe cancellation probe is Windows-only");
  assert.ok(fs.existsSync(clientExe), "the packaged native Broker client must be built before this test");

  process.env.RAYA_BROKER_PIPE = pipePath;
  process.env.RAYA_BROKER_ROOTS_JSON = JSON.stringify({ cancelRoot: root });
  process.env.RAYA_BROKER_CLIENT_EXE = clientExe;

  const preAborted = new AbortController();
  preAborted.abort();
  await assert.rejects(
    readFileChunkViaBroker({
      input: target, offsetBytes: 0, maxBytes: 1, allowedRoots: [root],
      sessionId: "pre-aborted", signal: preAborted.signal
    }),
    error => error?.name === "AbortError"
  );

  const accepted = deferred();
const socketClosed = deferred();
let acceptedOperation = null;
let helperReady = false;
let helperBuffer = "";
let helperError = "";
const acceptedSocket = { destroyed: false };
const pipeServerScript = path.join(fixture, "fake-cancel-pipe.ps1");
fs.writeFileSync(pipeServerScript, String.raw`param([string]$PipeName)
$ErrorActionPreference = 'Stop'
$code = @"
using System;
using System.IO.Pipes;
public static class RayaCancelFakePipe {
    public static void Run(string name) {
        using (var pipe = new NamedPipeServerStream(name, PipeDirection.InOut, 1, PipeTransmissionMode.Message, PipeOptions.None)) {
            Console.WriteLine("READY"); Console.Out.Flush(); pipe.WaitForConnection();
            byte[] request = new byte[65536]; int count = pipe.Read(request, 0, request.Length);
            int operation = count >= 18 ? BitConverter.ToUInt16(request, 16) : -1;
            Console.WriteLine("ACCEPT:" + operation); Console.Out.Flush();
            byte[] buffer = new byte[65536];
            try { while (pipe.IsConnected) { int n = pipe.Read(buffer, 0, buffer.Length); if (n == 0) break; } } catch { }
            Console.WriteLine("CLOSE"); Console.Out.Flush();
        }
    }
}
"@
Add-Type -TypeDefinition $code
[RayaCancelFakePipe]::Run($PipeName)
`);
const pipeName = pipePath.slice(pipePath.lastIndexOf("\\") + 1);
const pipeServer = spawn("powershell.exe", ["-NoLogo", "-NoProfile", "-NonInteractive", "-ExecutionPolicy", "Bypass", "-File", pipeServerScript, pipeName], { windowsHide: true, stdio: ["ignore", "pipe", "pipe"] });
pipeServer.stdout.on("data", chunk => {
  helperBuffer += chunk.toString("utf8");
  const lines = helperBuffer.split(/\r?\n/);
  helperBuffer = lines.pop() || "";
  for (const line of lines) {
    if (line === "READY") helperReady = true;
    else if (line.startsWith("ACCEPT:")) { acceptedOperation = Number(line.slice(7)); accepted.resolve(); }
    else if (line === "CLOSE") { acceptedSocket.destroyed = true; socketClosed.resolve(); }
  }
});
pipeServer.stderr.on("data", chunk => { helperError = (helperError + chunk.toString("utf8")).slice(-8000); });
const mcp = new McpServer({ name: "broker-cancellation-acceptance", version: "1.0.0" });
  const transport = new ProbeTransport();
  let observedSignal;
  let handlerSettled = false;
  mcp.tool(
    "file_read_chunk",
    "Acceptance wrapper forwarding MCP cancellation to the Broker client",
    { path: z.string() },
    async ({ path: input }, extra) => {
      observedSignal = extra.signal;
      try {
        return await readFileChunkViaBroker({
          input, offsetBytes: 0, maxBytes: 1, allowedRoots: [root],
          sessionId: "mcp-cancel-probe", signal: extra.signal
        });
      } finally {
        handlerSettled = true;
      }
    }
  );

  try {
    try {
      await waitFor(() => helperReady, "message-mode .NET named-pipe test server readiness", 15000);
    } catch (error) {
      throw new Error(error.message + " | helperError=" + helperError + " | helperExitCode=" + pipeServer.exitCode);
    }
    await mcp.connect(transport);
    const requestId = 731;
    transport.receive({
      jsonrpc: "2.0",
      id: requestId,
      method: "tools/call",
      params: { name: "file_read_chunk", arguments: { path: target } }
    });

    await accepted.promise;
    await new Promise(resolve => setTimeout(resolve, 100));
    assert.equal(acceptedSocket.destroyed, false, "message-mode fake Broker must keep the native request pending before MCP cancellation");
    assert.equal(acceptedOperation, 7, "read_file_chunk must be blocked in Broker snapshot creation");
    assert.ok(observedSignal, "MCP SDK must supply the tool AbortSignal");
    assert.equal(observedSignal.aborted, false);
    transport.receive({
      jsonrpc: "2.0",
      method: "notifications/cancelled",
      params: { requestId, reason: "Broker cancellation acceptance" }
    });

    await Promise.all([
      socketClosed.promise,
      waitFor(() => handlerSettled, "cancelled MCP handler settlement")
    ]);
    assert.equal(observedSignal.aborted, true, "MCP cancellation notification must abort the handler signal");
    assert.ok(acceptedSocket.destroyed, "native client process exit must close its named-pipe connection");
    process.stdout.write(JSON.stringify({
      ok: true,
      checks: 7,
      preAbortedRequestDidNotStart: true,
      mcpSignalForwarded: observedSignal.aborted,
      nativeClientPipeClosed: acceptedSocket.destroyed,
      cancelledRequestSettled: handlerSettled,
      note: "The fake pipe deliberately withheld a response; cancellation closed the native client before the 5-second native I/O timeout."
    }) + "\n");
  } finally {
    try { await mcp.close(); } catch {}
    if (pipeServer && !pipeServer.killed) { pipeServer.kill(); await Promise.race([new Promise(resolve => pipeServer.once("close", resolve)), new Promise(resolve => setTimeout(resolve, 3000))]); }

    for (const key of envKeys) {
      if (previousEnv[key] === undefined) delete process.env[key];
      else process.env[key] = previousEnv[key];
    }
    fs.rmSync(fixture, { recursive: true, force: true });
  }
}

main().catch(error => {
  console.error(error);
  process.exitCode = 1;
});
