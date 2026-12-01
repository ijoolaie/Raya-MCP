import assert from "node:assert/strict";
import { spawnSync } from "node:child_process";
import { randomUUID } from "node:crypto";
import fs from "node:fs";
import fsp from "node:fs/promises";
import os from "node:os";
import path from "node:path";
import { fileURLToPath } from "node:url";
import { setTimeout as delay } from "node:timers/promises";

const here = path.dirname(fileURLToPath(import.meta.url));
const repoRoot = path.resolve(here, "..", "..");
const clientExe = path.join(repoRoot, "packages", "raya-local-mcp", "native", "broker-client", "broker-client.exe");
const rootId = "fixture";
const pipe = "\\\\.\\pipe\\RayaFsBrokerV2IntegratedPipe20261128";
const expected = Buffer.from("Raya isolated Broker v2 pinned-root read-only fixture\n", "utf8");

function currentIdentity() {
  const sidResult = spawnSync("powershell.exe", ["-NoLogo", "-NoProfile", "-NonInteractive", "-Command",
    "[System.Security.Principal.WindowsIdentity]::GetCurrent().User.Value"], { encoding: "utf8", windowsHide: true, timeout: 10000 });
  assert.equal(sidResult.status, 0, "could not query the actual Windows SID");
  const sessionResult = spawnSync("powershell.exe", ["-NoLogo", "-NoProfile", "-NonInteractive", "-Command",
    `(Get-Process -Id ${process.pid}).SessionId`], { encoding: "utf8", windowsHide: true, timeout: 10000 });
  assert.equal(sessionResult.status, 0, "could not query this process's actual Windows Session ID");
  const sid = sidResult.stdout.trim();
  const sessionId = Number(sessionResult.stdout.trim());
  assert.match(sid, /^S-1-/);
  assert.ok(Number.isInteger(sessionId) && sessionId >= 0);
  return { sid, sessionId, pid: process.pid };
}

function invoke(args, input = undefined) {
  const result = spawnSync(clientExe, args, {
    cwd: repoRoot,
    env: { ...process.env, RAYA_BROKER_PIPE: pipe },
    input,
    encoding: null,
    windowsHide: true,
    timeout: 15000,
    maxBuffer: 256 * 1024
  });
  return {
    status: result.status,
    stdout: Buffer.isBuffer(result.stdout) ? result.stdout : Buffer.alloc(0),
    stderr: Buffer.isBuffer(result.stderr) ? result.stderr.toString("utf8") : String(result.stderr || ""),
    error: result.error?.message
  };
}

function snapshotRead(token) {
  return invoke(["--operation", "read_snapshot_chunk", "--root", rootId,
    "--offset", "0", "--length", "8"], token);
}
function snapshotClose(token) {
  return invoke(["--operation", "close_read_snapshot", "--root", rootId], token);
}
function authenticatedProbe() {
  return invoke(["--operation", "get_file_info", "--root", rootId, "--path", "payload.txt"]);
}

async function runA() {
  const identityA = currentIdentity();
  const created = invoke(["--operation", "create_read_snapshot", "--root", rootId, "--path", "payload.txt"]);
  assert.equal(created.status, 0, "session A could not create a Broker snapshot: " + created.stderr);
  assert.equal(created.stdout.length, 40, "snapshot creation must return 32 token bytes plus 8 size bytes");
  const token = Buffer.from(created.stdout.subarray(0, 32));
  const total = created.stdout.readBigUInt64LE(32);
  assert.equal(total, BigInt(expected.length), "snapshot size differs from fixture bytes");
  assert.notEqual(token.reduce((v, b) => v | b, 0), 0, "snapshot token must be nonzero");

  const firstRead = snapshotRead(token);
  assert.equal(firstRead.status, 0, "session A initial snapshot read failed: " + firstRead.stderr);
  assert.ok(firstRead.stdout.length >= 16);
  assert.equal(firstRead.stdout.readBigUInt64LE(0), total);
  assert.equal(firstRead.stdout.readBigUInt64LE(8), 0n);
  assert.deepEqual(firstRead.stdout.subarray(16), expected.subarray(0, 8));

  const handoffDir = path.join(process.env.LOCALAPPDATA || path.join(os.homedir(), "AppData", "Local"), "Temp");
  await fsp.mkdir(handoffDir, { recursive: true });
  const handoffPath = path.join(handoffDir, "raya-same-sid-session-" + randomUUID() + ".json");
  const resultPath = handoffPath + ".result.json";
  const handoff = {
    sid: identityA.sid,
    sessionId: identityA.sessionId,
    tokenBase64: token.toString("base64"),
    totalBytes: Number(total),
    createdByPid: identityA.pid
  };
  fs.writeFileSync(handoffPath, JSON.stringify(handoff), { flag: "wx", mode: 0o600 });

  console.log("SESSION_A_READY");
  console.log("SID=" + identityA.sid);
  console.log("SESSION_ID=" + identityA.sessionId);
  console.log("HANDOFF_FILE=" + handoffPath);

  const taskName = "RayaBrokerSessionIsolation-" + randomUUID();
  const launcher = path.join(here, "launch-s4u-session-b.ps1");
  try {
    const launch = spawnSync("powershell.exe", [
      "-NoLogo", "-NoProfile", "-NonInteractive", "-ExecutionPolicy", "Bypass", "-File", launcher,
      "-NodeExe", process.execPath,
      "-ScriptPath", fileURLToPath(import.meta.url),
      "-HandoffPath", handoffPath,
      "-TaskName", taskName
    ], { encoding: "utf8", windowsHide: true, timeout: 30000 });
    assert.equal(launch.status, 0, "could not launch a genuine same-SID S4U logon task: " + (launch.stderr || launch.stdout));
    console.log("S4U_SECOND_LOGON_TASK_STARTED");
    let result = null;
    const deadline = Date.now() + 90 * 1000;
    while (Date.now() < deadline) {
      if (fs.existsSync(resultPath)) {
        result = JSON.parse(await fsp.readFile(resultPath, "utf8"));
        break;
      }
      await delay(500);
    }
    assert.ok(result, "timed out waiting for the real second Windows session");
    assert.equal(result.ok, true, "second-session helper failed: " + (result.error || "unknown error"));
    assert.equal(result.sid, identityA.sid, "session B did not use the same Windows SID");
    assert.notEqual(result.sessionId, identityA.sessionId, "session B is not a distinct Windows logon session");
    assert.equal(result.authenticated, true, "session B did not authenticate to the Broker");
    assert.equal(result.readRejected, true, "session B unexpectedly read session A's snapshot");
    assert.equal(result.closeRejected, true, "session B unexpectedly closed session A's snapshot");

    const secondReadA = snapshotRead(token);
    assert.equal(secondReadA.status, 0, "session A snapshot was damaged by session B: " + secondReadA.stderr);
    assert.deepEqual(secondReadA.stdout.subarray(16), expected.subarray(0, 8));
    const closedA = snapshotClose(token);
    assert.equal(closedA.status, 0, "session A could not close its own snapshot: " + closedA.stderr);

    console.log("PASS same configured SID authenticated in two distinct real Windows logon sessions");
    console.log("PASS session B cannot read or close session A's Broker snapshot token");
    console.log("PASS session A retains and closes its snapshot after session B's rejected attempts");
    console.log("SAME_SID_TWO_WINDOWS_SESSION_ISOLATION_PASS");
  } finally {
    const cleanup = "Stop-ScheduledTask -TaskName '" + taskName + "' -ErrorAction SilentlyContinue; Unregister-ScheduledTask -TaskName '" + taskName + "' -Confirm:$false -ErrorAction SilentlyContinue";
    spawnSync("powershell.exe", ["-NoLogo", "-NoProfile", "-NonInteractive", "-Command", cleanup],
      { encoding: "utf8", windowsHide: true, timeout: 15000 });
    await fsp.rm(handoffPath, { force: true }).catch(() => {});
    await fsp.rm(resultPath, { force: true }).catch(() => {});
    token.fill(0);
  }
}

async function runB(handoffPath) {
  assert.ok(handoffPath && path.isAbsolute(handoffPath), "an absolute handoff file path is required");
  const identityB = currentIdentity();
  let handoff;
  let result = { ok: false, sid: identityB.sid, sessionId: identityB.sessionId, authenticated: false, readRejected: false, closeRejected: false };
  try {
    handoff = JSON.parse(await fsp.readFile(handoffPath, "utf8"));
    assert.equal(identityB.sid, handoff.sid, "session B must use the same configured Windows SID");
    assert.notEqual(identityB.sessionId, handoff.sessionId, "this is the same Windows logon session; the S4U task must create a distinct actual logon");
    const token = Buffer.from(handoff.tokenBase64, "base64");
    assert.equal(token.length, 32, "handoff snapshot token must be exactly 32 bytes");
    assert.notEqual(token.reduce((v, b) => v | b, 0), 0);

    const auth = authenticatedProbe();
    assert.equal(auth.status, 0, "session B failed ordinary Broker authentication/probe: " + auth.stderr);
    result.authenticated = true;

    const read = snapshotRead(token);
    assert.equal(read.status, 4, "session B snapshot read should be rejected by Broker; got " + read.status + ": " + read.stderr);
    assert.match(read.stderr, /BROKER_ERROR:/);
    result.readRejected = true;

    const close = snapshotClose(token);
    assert.equal(close.status, 4, "session B snapshot close should be rejected by Broker; got " + close.status + ": " + close.stderr);
    assert.match(close.stderr, /BROKER_ERROR:/);
    result.closeRejected = true;
    token.fill(0);
    result.ok = true;
    console.log("PASS second Windows session authenticated with the same SID and a distinct actual Session ID");
    console.log("PASS second Windows session was denied read and close of session A's snapshot");
  } catch (error) {
    result.error = String(error?.stack || error);
    throw error;
  } finally {
    result.completedAt = new Date().toISOString();
    await fsp.writeFile(handoffPath + ".result.json", JSON.stringify(result), { flag: "wx" }).catch(error => {
      if (error.code !== "EEXIST") throw error;
    });
  }
}

const mode = process.argv[2];
if (mode === "--mode" && process.argv[3] === "A") {
  await runA();
} else if (mode === "--mode" && process.argv[3] === "B") {
  await runB(process.argv[4]);
} else {
  throw new Error("Usage: node-broker-two-windows-session-acceptance.mjs --mode A | --mode B <handoff-file>");
}
