import assert from "node:assert/strict";
import fs from "node:fs/promises";
import os from "node:os";
import path from "node:path";
import { spawn } from "node:child_process";
import { registerAdvancedTools, shutdownManagedProcesses } from "./advanced-tools.mjs";

if (process.platform !== "win32") throw new Error("This acceptance runner requires Windows.");
const root = await fs.mkdtemp(path.join(os.tmpdir(), "raya-process-lifecycle-"));
await fs.writeFile(path.join(root, "raya-config.json"), JSON.stringify({ maxSessions: 2 }), { flag: "wx" });
const handlers = new Map();
const server = { tool(name, _description, _schema, handler) { handlers.set(name, handler); } };
registerAdvancedTools(server, { ROOTS: [root] });
let checks = 0;
function check(name, condition, detail = "") {
  assert.ok(condition, name + (detail ? ": " + detail : ""));
  checks++;
  process.stdout.write("PASS " + name + "\n");
}
function decode(result) { return JSON.parse(result.content[0].text); }
async function call(name, args) {
  const handler = handlers.get(name);
  assert.equal(typeof handler, "function", "tool handler registered: " + name);
  const response = await handler(args, {});
  if (response?.isError) {
    const error = new Error(response.structuredContent?.error?.message || "Structured MCP tool error.");
    error.code = response.structuredContent?.error?.code;
    throw error;
  }
  return decode(response);
}
const live = [];
function track(session) { live.push(session.sessionId); return session; }
function processExists(pid) {
  try { process.kill(pid, 0); return true; }
  catch (error) { if (error.code === "ESRCH") return false; throw error; }
}
try {
  const argument = "space & semicolon; $(not-a-shell)";
  const launched = track(await call("start_process", {
    executable: process.execPath,
    args: ["-e", "process.stdout.write(process.argv[1])", argument],
    cwd: root, initialWaitMs: 300
  }));
  const output = await call("read_process_output", { sessionId: launched.sessionId, stdoutOffset: 0, stderrOffset: 0, maxChars: 2000 });
  check("argv launch does not invoke a shell", output.stdout === argument && output.status === "exited");

  const paged = track(await call("start_process", {
    executable: process.execPath,
    args: ["-e", "process.stdout.write('abcdef')"],
    cwd: root, initialWaitMs: 300
  }));
  const page1 = await call("read_process_output", { sessionId: paged.sessionId, stdoutOffset: 0, stderrOffset: 0, maxChars: 2 });
  const page2 = await call("read_process_output", { sessionId: paged.sessionId, stdoutOffset: page1.stdoutNextOffset, stderrOffset: 0, maxChars: 2 });
  const page3 = await call("read_process_output", { sessionId: paged.sessionId, stdoutOffset: page2.stdoutNextOffset, stderrOffset: 0, maxChars: 2 });
  const beyond = await call("read_process_output", { sessionId: paged.sessionId, stdoutOffset: 999999, stderrOffset: 999999, maxChars: 2 });
  check("output pagination and out-of-range offsets", page1.stdout + page2.stdout + page3.stdout === "abcdef" && beyond.stdout === "" && beyond.stdoutNextOffset === beyond.stdoutLength);

  const large = track(await call("start_process", {
    executable: process.execPath,
    args: ["-e", "process.stdout.write('x'.repeat(200000))"],
    cwd: root, initialWaitMs: 400
  }));
  const largeOutput = await call("read_process_output", { sessionId: large.sessionId, stdoutOffset: 0, stderrOffset: 0, maxChars: 128 * 1024 });
  check("stdout retention is bounded with dropped-offset accounting", largeOutput.stdout.length <= 128 * 1024 && largeOutput.stdoutDroppedBefore > 0 && largeOutput.stdoutLength === 200000);

  const unicode = track(await call("start_process", {
    executable: process.execPath,
    args: ["-e", "const b=Buffer.from('€');process.stdout.write(b.subarray(0,1));setTimeout(()=>process.stdout.write(b.subarray(1)),40)"],
    cwd: root, initialWaitMs: 300
  }));
  const unicodeOutput = await call("read_process_output", { sessionId: unicode.sessionId, stdoutOffset: 0, stderrOffset: 0, maxChars: 20 });
  check("UTF-8 output survives split multibyte chunks", unicodeOutput.stdout === "€" && unicodeOutput.outputBytes === 3 && unicodeOutput.outputChars === 1);

  const interactive = track(await call("start_process", {
    executable: process.execPath,
    args: ["-e", "process.stdin.once('data',d=>{process.stdout.write('echo:'+d.toString());process.exit(0)})"],
    cwd: root, initialWaitMs: 100
  }));
  const sent = await call("interact_with_process", { sessionId: interactive.sessionId, input: "hello", appendNewline: true });
  await new Promise(resolve => setTimeout(resolve, 200));
  const echoed = await call("read_process_output", { sessionId: interactive.sessionId, stdoutOffset: 0, stderrOffset: 0, maxChars: 100 });
  check("interactive stdin and output", sent.sent && echoed.stdout === "echo:hello\n" && echoed.status === "exited");

  let invalidCwdRejected = false;
  try {
    await call("start_process", { executable: process.execPath, args: [], cwd: os.tmpdir(), initialWaitMs: 0 });
  } catch { invalidCwdRejected = true; }
  check("working directory outside allowlist rejected", invalidCwdRejected);

  const missing = track(await call("start_process", {
    executable: path.join(root, "does-not-exist.exe"),
    args: [], cwd: root, initialWaitMs: 200
  }));
  check("spawn failure is reported as failed session", missing.status === "failed" && missing.stderr.length > 0);

  let secretEnvRejected = false;
  try {
    await call("start_process", { executable: process.execPath, args: ["-e", "process.exit(0)"], cwd: root, env: { API_KEY: "not-a-real-secret" }, initialWaitMs: 0 });
  } catch { secretEnvRejected = true; }
  check("secret-like child environment override rejected", secretEnvRejected);

  const timed = track(await call("start_process", {
    executable: process.execPath,
    args: ["-e", "setInterval(()=>{},1000)"],
    cwd: root, timeoutMs: 1000, initialWaitMs: 100
  }));
  await new Promise(resolve => setTimeout(resolve, 1500));
  const timedState = await call("read_process_output", { sessionId: timed.sessionId, stdoutOffset: 0, stderrOffset: 0, maxChars: 100 });
  check("timeout terminates process and reports timed_out", timedState.status === "timed_out" && timedState.exitCode !== null);

  const first = track(await call("start_process", { executable: process.execPath, args: ["-e", "setInterval(()=>{},1000)"], cwd: root, initialWaitMs: 100 }));
  const second = track(await call("start_process", { executable: process.execPath, args: ["-e", "setInterval(()=>{},1000)"], cwd: root, initialWaitMs: 100 }));
  let capacityRejected = false;
  try { await call("start_process", { executable: process.execPath, args: ["-e", "process.exit(0)"], cwd: root, initialWaitMs: 0 }); }
  catch { capacityRejected = true; }
  check("concurrent session cap enforced", capacityRejected);
  const simultaneousStops = await Promise.all([
    call("force_terminate", { sessionId: first.sessionId, force: true }),
    call("force_terminate", { sessionId: first.sessionId, force: true })
  ]);
  const stoppedAgain = await call("force_terminate", { sessionId: first.sessionId, force: true });
  check("concurrent managed termination is serialized and idempotent", simultaneousStops.every(item => item.exitConfirmed === true) && stoppedAgain.alreadyStopped === true);
  await call("force_terminate", { sessionId: second.sessionId, force: true });

  const concurrent = await Promise.all([
    call("start_process", { executable: process.execPath, args: ["-e", "setInterval(()=>{},1000)"], cwd: root, initialWaitMs: 150 }),
    call("start_process", { executable: process.execPath, args: ["-e", "setInterval(()=>{},1000)"], cwd: root, initialWaitMs: 150 })
  ]);
  let concurrentCapRejected = false;
  try { await call("start_process", { executable: process.execPath, args: ["-e", "process.exit(0)"], cwd: root, initialWaitMs: 0 }); }
  catch { concurrentCapRejected = true; }
  check("concurrent starts reserve capacity atomically", concurrent.length === 2 && concurrentCapRejected);
  await Promise.all(concurrent.map(session => call("force_terminate", { sessionId: session.sessionId, force: true })));

  const tree = track(await call("start_process", {
    executable: process.execPath,
    args: ["-e", "const {spawn}=require('node:child_process');const c=spawn(process.execPath,['-e','setInterval(()=>{},1000)'],{windowsHide:true,stdio:'ignore'});process.stdout.write(String(c.pid));setInterval(()=>{},1000)"],
    cwd: root, initialWaitMs: 250
  }));
  const treeOutput = await call("read_process_output", { sessionId: tree.sessionId, stdoutOffset: 0, stderrOffset: 0, maxChars: 100 });
  const descendantPid = Number(treeOutput.stdout.trim());
  assert.ok(Number.isInteger(descendantPid) && descendantPid > 0);
  await call("force_terminate", { sessionId: tree.sessionId, force: true });
  const treeDeadline = Date.now() + 5000;
  while (processExists(descendantPid) && Date.now() < treeDeadline) await new Promise(resolve => setTimeout(resolve, 100));
  check("managed termination reaps descendant processes", !processExists(descendantPid));

  const beforeAbort = Date.now();
  const controller = new AbortController();
  const cancelledStart = handlers.get("start_process")({
    executable: process.execPath,
    args: ["-e", "setInterval(()=>{},1000)"],
    cwd: root, initialWaitMs: 4000
  }, { signal: controller.signal });
  setTimeout(() => controller.abort(), 100);
  const cancelledResult = await cancelledStart;
  const startCancelled = cancelledResult?.isError === true && cancelledResult.structuredContent?.error?.code === "REQUEST_CANCELLED";
  const afterAbortSessions = await call("list_sessions", { includeFinished: true });
  const abortedSession = afterAbortSessions.find(item => Date.parse(item.startedAt) >= beforeAbort && item.status === "terminated");
  check("cancelled start_process reaps its child", startCancelled && Boolean(abortedSession));

  const managedGuard = track(await call("start_process", {
    executable: process.execPath, args: ["-e", "setInterval(()=>{},1000)"], cwd: root, initialWaitMs: 100
  }));
  let managedPidProtected = false;
  try {
    await call("kill_process", { pid: managedGuard.pid, expectedName: path.basename(process.execPath, path.extname(process.execPath)), confirm: true });
  } catch { managedPidProtected = true; }
  const managedStillRunning = processExists(managedGuard.pid);
  await call("force_terminate", { sessionId: managedGuard.sessionId, force: true });
  check("kill_process refuses Raya-managed PID", managedPidProtected && managedStillRunning);

  const external = spawn(process.execPath, ["-e", "setInterval(()=>{},1000)"], { windowsHide: true, stdio: "ignore" });
  await new Promise((resolve, reject) => { external.once("spawn", resolve); external.once("error", reject); });
  const externalClosed = new Promise(resolve => external.once("close", resolve));
  let mismatchRejected = false;
  try { await call("kill_process", { pid: external.pid, expectedName: "not-node", confirm: true }); }
  catch { mismatchRejected = true; }
  check("OS PID name mismatch rejected", mismatchRejected);
  let injectionRejected = false;
  try { await call("kill_process", { pid: external.pid, expectedName: "not-node'; exit 0; '", confirm: true }); }
  catch { injectionRejected = true; }
  check("PowerShell process-name input is safely quoted", injectionRejected && processExists(external.pid));
  let missingPidRejected = false;
  try { await call("kill_process", { pid: 2147483647, expectedName: "node", confirm: true }); }
  catch { missingPidRejected = true; }
  check("nonexistent OS PID rejected without false success", missingPidRejected);
  const killed = await call("kill_process", { pid: external.pid, expectedName: path.basename(process.execPath, path.extname(process.execPath)), confirm: true });
  await externalClosed;
  check("OS process killed using identity-bound process handle", killed.processExitConfirmed === true);

  const shutdownTarget = track(await call("start_process", { executable: process.execPath, args: ["-e", "setInterval(()=>{},1000)"], cwd: root, initialWaitMs: 100 }));
  const pendingLaunch = handlers.get("start_process")({
    executable: process.execPath, args: ["-e", "setInterval(()=>{},1000)"], cwd: root, initialWaitMs: 0
  }, {});
  await Promise.resolve();
  const shutdownPromise = shutdownManagedProcesses({ waitMs: 5000 });
  const pendingLaunchResult = await pendingLaunch;
  const launchRejectedDuringShutdown = pendingLaunchResult?.isError === true && pendingLaunchResult.structuredContent?.error?.code === "INVALID_STATE";
  const shutdown = await shutdownPromise;
  const shutdownState = await call("read_process_output", { sessionId: shutdownTarget.sessionId, stdoutOffset: 0, stderrOffset: 0, maxChars: 100 });
  const afterShutdownSessions = await call("list_sessions", { includeFinished: true });
  const noLateChildren = afterShutdownSessions.filter(item => item.status === "running").length === 0;
  check("server shutdown drains managed sessions and blocks in-flight starts", shutdown.requested >= 1 && shutdown.remaining === 0 && shutdownState.status === "terminated" && launchRejectedDuringShutdown && noLateChildren);

  const sessions = await call("list_sessions", { includeFinished: true });
  check("session listing excludes arguments and environment secrets", sessions.every(item => !("args" in item) && !("env" in item) && !("environment" in item)));

  process.stdout.write("PROCESS_LIFECYCLE_ACCEPTANCE_PASS checks=" + checks + "\n");
} finally {
  await shutdownManagedProcesses({ waitMs: 5000 }).catch(error => { process.stderr.write("CLEANUP_ERROR " + error.message + "\n"); });
  await fs.rm(root, { recursive: true, force: true });
}