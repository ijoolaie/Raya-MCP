import assert from "node:assert/strict";
import fs from "node:fs";
import { spawn } from "node:child_process";
import os from "node:os";
import path from "node:path";
import { randomUUID } from "node:crypto";
import { fileURLToPath } from "node:url";
import { writeFileViaBroker, createDirectoryViaBroker, moveFileViaBroker } from "../../packages/raya-local-mcp/src/broker-client.mjs";

const here = path.dirname(fileURLToPath(import.meta.url));
const clientExe = path.resolve(here, "../../packages/raya-local-mcp/native/broker-client/broker-client.exe");
const fixture = fs.mkdtempSync(path.join(os.tmpdir(), "raya-broker-mutation-cancel-"));
const root = path.join(fixture, "root");
fs.mkdirSync(root);
const source = path.join(root, "source.txt");
fs.writeFileSync(source, "move-source");
const pipePath = "\\\\.\\pipe\\RayaMutationCancelProbe-" + randomUUID();
const envKeys = ["RAYA_BROKER_PIPE", "RAYA_BROKER_ROOTS_JSON"];
const previousEnv = Object.fromEntries(envKeys.map(key => [key, process.env[key]]));
const expectedOperations = [11, 12, 13];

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

async function main() {
  assert.equal(process.platform, "win32", "the mutation cancellation probe is Windows-only");
  assert.ok(fs.existsSync(clientExe), "the packaged native Broker client must be built before this test");
  process.env.RAYA_BROKER_PIPE = pipePath;
  process.env.RAYA_BROKER_ROOTS_JSON = JSON.stringify({ mutationRoot: root });

  const preAborted = new AbortController();
  preAborted.abort();
  const notStarted = error => error?.name === "AbortError" && error?.commitState === "not_started";
  await assert.rejects(() => writeFileViaBroker({ input: path.join(root, "pre-aborted.txt"), content: "x", allowedRoots: [root], signal: preAborted.signal }), notStarted);
  await assert.rejects(() => createDirectoryViaBroker({ input: path.join(root, "pre-aborted-dir"), allowedRoots: [root], signal: preAborted.signal }), notStarted);
  await assert.rejects(() => moveFileViaBroker({ source, destination: path.join(root, "pre-aborted-move.txt"), allowedRoots: [root], signal: preAborted.signal }), notStarted);

  const accepted = expectedOperations.map(() => deferred());
  const closed = expectedOperations.map(() => deferred());
  let acceptedIndex = 0;
  let closedIndex = 0;
  let ready = false;
  let helperBuffer = "";
  let helperError = "";
  const pipeServerScript = path.join(fixture, "fake-mutation-cancel-pipe.ps1");
  fs.writeFileSync(pipeServerScript, String.raw`param([string]$PipeName)
$ErrorActionPreference = 'Stop'
$code = @"
using System;
using System.IO.Pipes;
public static class RayaMutationCancelPipe {
    public static void Run(string name) {
        using (var pipe = new NamedPipeServerStream(name, PipeDirection.InOut, 1, PipeTransmissionMode.Message, PipeOptions.None)) {
            Console.WriteLine("READY"); Console.Out.Flush();
            for (int i = 0; i < 3; i++) {
                pipe.WaitForConnection();
                byte[] request = new byte[65536];
                int count = pipe.Read(request, 0, request.Length);
                int operation = count >= 18 ? BitConverter.ToUInt16(request, 16) : -1;
                Console.WriteLine("ACCEPT:" + operation); Console.Out.Flush();
                byte[] buffer = new byte[65536];
                try { while (pipe.IsConnected) { int n = pipe.Read(buffer, 0, buffer.Length); if (n == 0) break; } } catch { }
                Console.WriteLine("CLOSE"); Console.Out.Flush();
                pipe.Disconnect();
            }
        }
    }
}
"@
Add-Type -TypeDefinition $code
[RayaMutationCancelPipe]::Run($PipeName)
`);
  const pipeName = pipePath.slice(pipePath.lastIndexOf("\\") + 1);
  const pipeServer = spawn("powershell.exe", ["-NoLogo", "-NoProfile", "-NonInteractive", "-ExecutionPolicy", "Bypass", "-File", pipeServerScript, pipeName], { windowsHide: true, stdio: ["ignore", "pipe", "pipe"] });
  pipeServer.stdout.on("data", chunk => {
    helperBuffer += chunk.toString("utf8");
    const lines = helperBuffer.split(/\r?\n/);
    helperBuffer = lines.pop() || "";
    for (const line of lines) {
      if (line === "READY") ready = true;
      else if (line.startsWith("ACCEPT:")) accepted[acceptedIndex++].resolve(Number(line.slice(7)));
      else if (line === "CLOSE") closed[closedIndex++].resolve();
    }
  });
  pipeServer.stderr.on("data", chunk => { helperError = (helperError + chunk.toString("utf8")).slice(-8000); });

  try {
    await waitFor(() => ready, "message-mode .NET named-pipe server readiness");
    const operations = [
      { name: "file_write", expected: 11, invoke: signal => writeFileViaBroker({ input: path.join(root, "write-cancel.txt"), content: "mutation-cancel-write", allowedRoots: [root], signal }) },
      { name: "create_directory", expected: 12, invoke: signal => createDirectoryViaBroker({ input: path.join(root, "create-cancel"), allowedRoots: [root], signal }) },
      { name: "move_file", expected: 13, invoke: signal => moveFileViaBroker({ source, destination: path.join(root, "move-cancel.txt"), allowedRoots: [root], signal }) }
    ];
    for (let i = 0; i < operations.length; i++) {
      const controller = new AbortController();
      const pending = operations[i].invoke(controller.signal);
      const operation = await accepted[i].promise;
      assert.equal(operation, operations[i].expected, operations[i].name + " must reach the matching native Broker operation");
      await new Promise(resolve => setTimeout(resolve, 100));
      controller.abort();
      await closed[i].promise;
      await assert.rejects(pending, error => error?.name === "AbortError" && error?.commitState === "unknown");
    }
    assert.equal(helperError, "", "fake named-pipe helper must not report errors");
    assert.equal(fs.readFileSync(source, "utf8"), "move-source", "the fake Broker must not mutate the fixture");
    process.stdout.write(JSON.stringify({ ok: true, checks: 9, preDispatchCommitState: "not_started", dispatchedCommitState: "unknown", operations: operations.map(x => x.name), nativePipeClosedAfterEachAbort: true, serviceInternalCleanupProven: false }) + "\n");
  } finally {
    if (pipeServer && !pipeServer.killed) {
      pipeServer.kill();
      await Promise.race([new Promise(resolve => pipeServer.once("close", resolve)), new Promise(resolve => setTimeout(resolve, 3000))]);
    }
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