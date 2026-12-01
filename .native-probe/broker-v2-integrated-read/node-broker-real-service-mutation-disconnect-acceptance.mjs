import assert from "node:assert/strict";
import fs from "node:fs/promises";
import path from "node:path";
import { randomUUID } from "node:crypto";
import { fileURLToPath } from "node:url";
import { spawn } from "node:child_process";
import { createInterface } from "node:readline";
import {
  writeFileViaBroker,
  writeFileBufferViaBroker,
  createDirectoryViaBroker,
  moveFileViaBroker,
  readFileChunkViaBroker
} from "../../packages/raya-local-mcp/src/broker-client.mjs";

const root = "C:\\ProgramData\\RayaFsBrokerV2IntegratedRoot-20261128";
process.env.RAYA_BROKER_PIPE = "\\\\.\\pipe\\RayaFsBrokerV2IntegratedPipe20261128";
process.env.RAYA_BROKER_ROOTS_JSON = JSON.stringify({ fixture: root });
process.env.RAYA_BROKER_CLIENT_EXE = fileURLToPath(new URL(
  "../../packages/raya-local-mcp/native/broker-client/broker-client.exe",
  import.meta.url
));
const brokerServiceExe = fileURLToPath(new URL("./broker-v2.exe", import.meta.url));

const pause = ms => new Promise(resolve => setTimeout(resolve, ms));
const unique = prefix => prefix + "-" + randomUUID();
async function expectCommittedAbort(label, invoke, verify) {
  console.log("START real Broker service disconnect test: " + label);
  const controller = new AbortController();
  const startedAt = Date.now();
  let abortAt = null;
  const operation = invoke(controller.signal);
  const abortTimer = setTimeout(() => { abortAt = Date.now(); controller.abort(); }, 1200);
  let caught;
  try {
    await operation;
  } catch (error) {
    caught = error;
  } finally {
    clearTimeout(abortTimer);
  }
  assert.ok(caught, label + ": client request should abort");
  const brokerDiagnostic = await fs.readFile("C:\\ProgramData\\RayaFsBrokerV2IntegratedConfig-20261128\\mutation-diagnostic.txt", "utf8").catch(() => "diagnostic-unavailable");
  const errorDiagnostic = JSON.stringify({ name: caught.name, message: caught.message, code: caught.code, commitState: caught.commitState, elapsedMs: Date.now() - startedAt, abortElapsedMs: abortAt === null ? null : abortAt - startedAt, brokerDiagnostic });
  assert.equal(caught.name, "AbortError", label + ": abort error name; actual=" + errorDiagnostic);
  assert.equal(caught.commitState, "unknown", label + ": commit state must be unknown after native dispatch; actual=" + errorDiagnostic);
  await pause(9500); // cover the 4-second response hold plus the service's bounded 5-second ACK wait
  await verify();
  console.log("PASS real Broker service " + label + " committed before client disconnect; commitState=unknown");
}

const writePath = path.join(root, unique("disconnect-write") + ".txt");
const writeContent = "real-service-write-" + randomUUID() + "\n";
await expectCommittedAbort(
  "file_write",
  signal => writeFileViaBroker({ input: writePath, content: writeContent, allowedRoots: [root], signal }),
  async () => {
    assert.equal(await fs.readFile(writePath, "utf8"), writeContent);
    const entries = await fs.readdir(root);
    assert.equal(entries.some(name => name.startsWith(".raya-") && name.endsWith(".tmp") && /^[0-9a-f]{32}$/i.test(name.slice(6, -4))), false,
      "file_write must not leave a staging file after the disconnected response");
  }
);

const chunkWritePath = path.join(root, unique("disconnect-chunk") + ".txt");
const chunkWriteContent = Buffer.from("real-service-chunk-publication-" + randomUUID() + "\\n", "utf8");
await expectCommittedAbort(
  "file_write_chunk publication",
  signal => writeFileBufferViaBroker({ input: chunkWritePath, content: chunkWriteContent, allowedRoots: [root], signal }),
  async () => {
    assert.equal(await fs.readFile(chunkWritePath, "utf8"), chunkWriteContent.toString("utf8"));
    const entries = await fs.readdir(root);
    assert.equal(entries.some(name => name.startsWith(".raya-") && name.endsWith(".tmp") && /^[0-9a-f]{32}$/i.test(name.slice(6, -4))), false,
      "file_write_chunk publication must not leave a staging file after the disconnected response");
  }
);
chunkWriteContent.fill(0);

const directoryPath = path.join(root, unique("disconnect-create"), "nested", "leaf");
await expectCommittedAbort(
  "create_directory",
  signal => createDirectoryViaBroker({ input: directoryPath, recursive: true, allowedRoots: [root], signal }),
  async () => {
    const stat = await fs.stat(directoryPath);
    assert.equal(stat.isDirectory(), true);
  }
);

const sourcePath = path.join(root, unique("disconnect-move-source") + ".txt");
const destinationPath = path.join(root, unique("disconnect-move-destination") + ".txt");
const moveContent = "real-service-move-" + randomUUID() + "\n";
await fs.writeFile(sourcePath, moveContent, "utf8");
await expectCommittedAbort(
  "move_file",
  signal => moveFileViaBroker({ source: sourcePath, destination: destinationPath, allowedRoots: [root], signal }),
  async () => {
    await assert.rejects(() => fs.stat(sourcePath), { code: "ENOENT" });
    assert.equal(await fs.readFile(destinationPath, "utf8"), moveContent);
  }
);

const readPath = path.join(root, unique("disconnect-read") + ".bin");
const readContent = Buffer.alloc(100000, 0x5a);
await fs.writeFile(readPath, readContent);
const watcher = spawn(brokerServiceExe, ["--snapshot-response-event-watcher"], {
  windowsHide: true,
  stdio: ["ignore", "pipe", "pipe"]
});
const watcherExit = new Promise(resolve => watcher.once("exit", resolve));
const watcherLines = createInterface({ input: watcher.stdout });
const watcherIterator = watcherLines[Symbol.asyncIterator]();
const expectWatcherLine = async expected => {
  const item = await watcherIterator.next();
  assert.equal(item.done, false, "snapshot event watcher exited before " + expected);
  assert.equal(item.value, expected);
};
try {
  await expectWatcherLine("SNAPSHOT_TEST_EVENTS_READY");
  const readController = new AbortController();
  const abortedRead = readFileChunkViaBroker({
    input: readPath, offsetBytes: 0, maxBytes: 65535, allowedRoots: [root],
    sessionId: unique("snapshot-abort-session"), signal: readController.signal
  });
  const abortedReadOutcome = abortedRead.then(
    value => ({ value }),
    error => ({ error })
  );
  await expectWatcherLine("SNAPSHOT_RESPONSE_READY");
  readController.abort();
  await expectWatcherLine("SNAPSHOT_RESPONSE_DONE");
  await watcherExit;
  const abortedReadResult = await abortedReadOutcome;
  const readAbortError = abortedReadResult.error;
  assert.ok(readAbortError, "snapshot chunk request should abort after native read dispatch");
  assert.equal(readAbortError.name, "AbortError");

  const quotaSession = unique("snapshot-quota-session");
  const firstSnapshot = await readFileChunkViaBroker({
    input: readPath, offsetBytes: 0, maxBytes: 65535, allowedRoots: [root],
    sessionId: quotaSession
  });
  const secondSnapshot = await readFileChunkViaBroker({
    input: readPath, offsetBytes: 0, maxBytes: 65535, allowedRoots: [root],
    sessionId: quotaSession
  });
  assert.ok(firstSnapshot.snapshotId, "first post-abort snapshot should remain active");
  assert.ok(secondSnapshot.snapshotId, "second post-abort snapshot should remain active; no orphan slot may remain");
  const firstTail = await readFileChunkViaBroker({
    input: readPath, offsetBytes: 65535, maxBytes: 65535, allowedRoots: [root],
    sessionId: quotaSession, snapshotId: firstSnapshot.snapshotId
  });
  const secondTail = await readFileChunkViaBroker({
    input: readPath, offsetBytes: 65535, maxBytes: 65535, allowedRoots: [root],
    sessionId: quotaSession, snapshotId: secondSnapshot.snapshotId
  });
  assert.equal(firstTail.done, true);
  assert.equal(secondTail.done, true);
  console.log("PASS real Broker snapshot chunk disconnect closes the abandoned token and releases its quota slot");
} finally {
  watcherLines.close();
  if (watcher.exitCode === null && watcher.signalCode === null) {
    watcher.kill();
    await watcherExit;
  }
  readContent.fill(0);
  await fs.unlink(readPath).catch(() => {});
}

console.log("START post-disconnect Broker availability probe");
const probe = await readFileChunkViaBroker({
  input: writePath, offsetBytes: 0, maxBytes: 128, allowedRoots: [root],
  sessionId: "real-service-mutation-disconnect-probe"
});
assert.equal(Buffer.from(probe.contentBase64, "base64").toString("utf8"), writeContent);
console.log("PASS Broker service remained available after all three disconnected mutation responses");
console.log("BROKER_REAL_SERVICE_MUTATION_DISCONNECT_ACCEPTANCE_PASS");