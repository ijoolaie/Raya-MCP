import assert from "node:assert/strict";
import { randomUUID } from "node:crypto";
import {
  activeUploads,
  abortUploadForSession,
  clearAllUploads,
  closeUploadsForSession,
  expireUploads,
  writeBrokerUploadChunk
} from "../../packages/raya-local-mcp/src/broker-upload-manager.mjs";

const root = "C:\\workspaces";
const target = name => root + "\\" + name + ".txt";
const allowedRoots = [root];
const id = () => randomUUID();
const incomplete = async (uploadId, sessionId, name = "partial") =>
  writeBrokerUploadChunk({
    target: target(name), uploadId, content: "abcd", offsetBytes: 0,
    totalBytes: 8, sessionId, allowedRoots
  });

async function main() {
  clearAllUploads();

  const successfulId = id();
  let publishedBytes = null;
  const first = await writeBrokerUploadChunk({
    target: target("success"), uploadId: successfulId, content: "hello",
    offsetBytes: 0, totalBytes: 10, sessionId: "session-success", allowedRoots
  });
  assert.equal(first.complete, false);
  const successfulUpload = activeUploads.get(successfulId);
  assert.ok(successfulUpload);
  assert.equal(successfulUpload.busy, false);
  assert.equal(successfulUpload.content.toString("utf8", 0, 5), "hello");

  await assert.rejects(
    writeBrokerUploadChunk({
      target: target("success"), uploadId: successfulId, content: "world",
      offsetBytes: 5, totalBytes: 10, sessionId: "different-session", allowedRoots
    }),
    /another MCP session/
  );
  await assert.rejects(
    writeBrokerUploadChunk({
      target: target("success"), uploadId: successfulId, content: "world",
      offsetBytes: 4, totalBytes: 10, sessionId: "session-success", allowedRoots
    }),
    /offset mismatch/
  );
  const final = await writeBrokerUploadChunk({
    target: target("success"), uploadId: successfulId, content: "world",
    offsetBytes: 5, totalBytes: 10, sessionId: "session-success", allowedRoots,
    publish: async ({ input, content, signal }) => {
      assert.equal(signal.aborted, false);
      publishedBytes = Buffer.from(content);
      return { written: input, bytes: content.length, createdParentDirectories: 0 };
    }
  });
  assert.equal(final.complete, true);
  assert.equal(publishedBytes.toString("utf8"), "helloworld");
  assert.equal(activeUploads.has(successfulId), false);
  assert.ok(successfulUpload.content.every(byte => byte === 0));
  publishedBytes.fill(0);
  console.log("PASS upload finalization removes state and zeroes the completed buffer");

  clearAllUploads();
  const a = id(), b = id(), c = id();
  await incomplete(a, "session-cap", "cap-a");
  await incomplete(b, "session-cap", "cap-b");
  await assert.rejects(incomplete(c, "session-cap", "cap-c"), /concurrency or aggregate memory limit/);
  assert.equal(activeUploads.size, 2);
  const aBuffer = activeUploads.get(a).content;
  const bBuffer = activeUploads.get(b).content;
  assert.equal(abortUploadForSession(a, "session-cap").removed, true);
  assert.equal(abortUploadForSession(b, "session-cap").removed, true);
  assert.ok(aBuffer.every(byte => byte === 0));
  assert.ok(bBuffer.every(byte => byte === 0));
  console.log("PASS global/per-session concurrency caps and explicit idle abort cleanup");

  clearAllUploads();
  const ttlId = id();
  await incomplete(ttlId, "session-ttl", "ttl");
  const ttlBuffer = activeUploads.get(ttlId).content;
  activeUploads.get(ttlId).expiresAt = Date.now() - 1;
  await expireUploads();
  assert.equal(activeUploads.has(ttlId), false);
  assert.ok(ttlBuffer.every(byte => byte === 0));
  console.log("PASS upload TTL reaper zeroes and removes idle expired buffers");

  clearAllUploads();
  const sessionId = "session-close-idle";
  const sessionUploadId = id();
  await incomplete(sessionUploadId, sessionId, "session-close");
  const sessionBuffer = activeUploads.get(sessionUploadId).content;
  closeUploadsForSession(sessionId);
  assert.equal(activeUploads.has(sessionUploadId), false);
  assert.ok(sessionBuffer.every(byte => byte === 0));
  console.log("PASS session close removes idle upload state and zeroes its buffer");

  clearAllUploads();
  const busySession = "session-close-busy";
  const busyId = id();
  let publishStarted;
  const started = new Promise(resolve => { publishStarted = resolve; });
  let publishSignal;
  const busyUpload = writeBrokerUploadChunk({
    target: target("busy-close"), uploadId: busyId, content: "data",
    offsetBytes: 0, totalBytes: 4, sessionId: busySession, allowedRoots,
    publish: ({ signal }) => new Promise((resolve, reject) => {
      publishSignal = signal;
      publishStarted();
      signal.addEventListener("abort", () => {
        const error = new Error("publication aborted by session close");
        error.name = "AbortError";
        reject(error);
      }, { once: true });
    })
  });
  await started;
  const busyBuffer = activeUploads.get(busyId).content;
  assert.equal(activeUploads.get(busyId).busy, true);
  closeUploadsForSession(busySession);
  assert.equal(activeUploads.get(busyId).closePending, true);
  assert.equal(publishSignal.aborted, true);
  await assert.rejects(busyUpload, error => error.name === "AbortError");
  assert.equal(activeUploads.has(busyId), false);
  assert.ok(busyBuffer.every(byte => byte === 0));
  console.log("PASS session close aborts in-flight publication and releases its buffer");

  clearAllUploads();
  const abortSession = "session-explicit-abort-busy";
  const abortId = id();
  let abortStarted;
  const abortReady = new Promise(resolve => { abortStarted = resolve; });
  let abortSignal;
  const abortBufferPromise = writeBrokerUploadChunk({
    target: target("busy-abort"), uploadId: abortId, content: "data",
    offsetBytes: 0, totalBytes: 4, sessionId: abortSession, allowedRoots,
    publish: ({ signal }) => new Promise((resolve, reject) => {
      abortSignal = signal;
      abortStarted();
      signal.addEventListener("abort", () => {
        const error = new Error("publication aborted explicitly");
        error.name = "AbortError";
        reject(error);
      }, { once: true });
    })
  });
  await abortReady;
  const abortBuffer = activeUploads.get(abortId).content;
  const abortResult = abortUploadForSession(abortId, abortSession);
  assert.equal(abortResult.cleanupScheduled, true);
  assert.equal(abortSignal.aborted, true);
  await assert.rejects(abortBufferPromise, error => error.name === "AbortError");
  assert.equal(activeUploads.has(abortId), false);
  assert.ok(abortBuffer.every(byte => byte === 0));
  console.log("PASS explicit abort of in-flight publication schedules cleanup and zeroes the buffer");

  clearAllUploads();
  assert.equal(activeUploads.size, 0);
  console.log("BROKER_UPLOAD_LIFECYCLE_ACCEPTANCE_PASS");
}

main().catch(error => {
  clearAllUploads();
  console.error(error);
  process.exitCode = 1;
});
