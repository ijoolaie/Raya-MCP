import fs from "node:fs/promises";
import fsSync from "node:fs";
import { writeFileBufferViaBroker } from "./broker-client.mjs";

export const UPLOAD_TTL_MS = Math.max(1000, Math.min(60 * 60 * 1000,
  Number(process.env.RAYA_UPLOAD_TTL_MS) || 60 * 60 * 1000));
const MAX_ACTIVE_BROKER_UPLOADS = 2;
const MAX_ACTIVE_BROKER_UPLOAD_BYTES = 64 * 1024 * 1024;
const MAX_UPLOAD_BYTES = 32 * 1024 * 1024;
const MAX_CHUNK_BYTES = 200 * 1024;

export const activeUploads = new Map();

export async function expireUploads() {
  const now = Date.now();
  for (const [id, upload] of activeUploads) {
    if (!upload.busy && upload.expiresAt <= now) {
      activeUploads.delete(id);
      if (Buffer.isBuffer(upload.content)) upload.content.fill(0);
      if (upload.temp) await fs.unlink(upload.temp).catch(() => {});
    }
  }
}

export function closeUploadsForSession(sessionId) {
  if (typeof sessionId !== "string" || sessionId.length === 0) return;
  for (const [id, upload] of activeUploads) {
    if (upload.sessionId !== sessionId) continue;
    if (upload.busy) {
      upload.closePending = true;
      upload.controller?.abort();
      continue;
    }
    activeUploads.delete(id);
    if (Buffer.isBuffer(upload.content)) upload.content.fill(0);
    if (upload.temp) void fs.unlink(upload.temp).catch(() => {});
  }
}

export function abortUploadForSession(uploadId, sessionId) {
  const upload = activeUploads.get(uploadId);
  if (!upload) return { uploadId, removed: false };
  if (upload.sessionId && upload.sessionId !== sessionId) {
    throw new Error("Upload ID belongs to another MCP session.");
  }
  if (upload.busy) {
    upload.closePending = true;
    upload.controller?.abort();
    return { uploadId, removed: false, cleanupScheduled: true };
  }
  activeUploads.delete(uploadId);
  if (Buffer.isBuffer(upload.content)) upload.content.fill(0);
  if (upload.temp) void fs.unlink(upload.temp).catch(() => {});
  return { uploadId, removed: true };
}

export function clearAllUploads() {
  for (const [id, upload] of activeUploads) {
    activeUploads.delete(id);
    upload.controller?.abort();
    if (Buffer.isBuffer(upload.content)) upload.content.fill(0);
    if (upload.temp) {
      try { fsSync.unlinkSync(upload.temp); } catch {}
    }
  }
}

export async function writeBrokerUploadChunk({
  target, uploadId, content, offsetBytes, totalBytes, sessionId,
  allowedRoots, signal = null, publish = writeFileBufferViaBroker
}) {
  if (signal?.aborted) {
    const error = new Error("MCP request was cancelled before the upload chunk started.");
    error.name = "AbortError";
    throw error;
  }
  if (!Number.isSafeInteger(offsetBytes) || offsetBytes < 0 ||
      !Number.isSafeInteger(totalBytes) || totalBytes < 0 ||
      totalBytes > MAX_UPLOAD_BYTES || typeof uploadId !== "string" ||
      typeof sessionId !== "string" || sessionId.length === 0 ||
      typeof target !== "string" || !Array.isArray(allowedRoots) ||
      typeof publish !== "function") {
    throw new Error("Upload metadata is invalid.");
  }
  const chunk = Buffer.from(content, "utf8");
  if (chunk.length > MAX_CHUNK_BYTES || offsetBytes + chunk.length > totalBytes ||
      (totalBytes > 0 && chunk.length === 0)) {
    chunk.fill(0);
    throw new Error("Chunk size or range is invalid.");
  }
  let upload = activeUploads.get(uploadId);
  if (!upload) {
    if (offsetBytes !== 0) {
      chunk.fill(0);
      throw new Error("Unknown or expired upload; restart from offset zero.");
    }
    const sessionCount = [...activeUploads.values()].filter(item =>
      item.brokerMemory && item.sessionId === sessionId).length;
    const activeBytes = [...activeUploads.values()].reduce(
      (sum, item) => sum + (Buffer.isBuffer(item.content) ? item.content.length : 0), 0);
    if (activeUploads.size >= MAX_ACTIVE_BROKER_UPLOADS ||
        sessionCount >= MAX_ACTIVE_BROKER_UPLOADS ||
        activeBytes + totalBytes > MAX_ACTIVE_BROKER_UPLOAD_BYTES) {
      chunk.fill(0);
      throw new Error("Broker upload concurrency or aggregate memory limit reached.");
    }
    upload = {
      target, totalBytes, nextOffset: 0,
      expiresAt: Date.now() + UPLOAD_TTL_MS,
      busy: true, sessionId, brokerMemory: true,
      content: Buffer.alloc(totalBytes)
    };
    activeUploads.set(uploadId, upload);
  } else {
    if (upload.sessionId !== sessionId || !upload.brokerMemory) {
      chunk.fill(0);
      throw new Error("Upload ID belongs to another MCP session or upload mode.");
    }
    if (upload.busy) {
      chunk.fill(0);
      throw new Error("An operation for this upload is already in progress.");
    }
    if (upload.target !== target || upload.totalBytes !== totalBytes) {
      chunk.fill(0);
      throw new Error("Upload ID is already bound to a different target or total size.");
    }
    if (offsetBytes !== upload.nextOffset) {
      chunk.fill(0);
      throw new Error("Upload offset mismatch; expected " + upload.nextOffset + ".");
    }
    upload.busy = true;
  }

  try {
    if (chunk.length !== 0) chunk.copy(upload.content, offsetBytes);
    upload.nextOffset = offsetBytes + chunk.length;
    upload.expiresAt = Date.now() + UPLOAD_TTL_MS;
    if (upload.nextOffset < totalBytes) {
      upload.busy = false;
      return {
        uploadId, receivedBytes: upload.nextOffset, totalBytes,
        complete: false, nextOffsetBytes: upload.nextOffset
      };
    }
    if (upload.nextOffset !== totalBytes) {
      throw new Error("Upload byte count did not match the declared total.");
    }
    if (signal?.aborted) {
      const error = new Error("MCP request was cancelled before upload publication.");
      error.name = "AbortError";
      throw error;
    }
    upload.controller = new AbortController();
    const publishSignals = [upload.controller.signal, signal].filter(Boolean);
    const publishSignal = publishSignals.length > 1
      ? AbortSignal.any(publishSignals) : publishSignals[0];
    const published = await publish({
      input: target, content: upload.content, allowedRoots, signal: publishSignal
    });
    activeUploads.delete(uploadId);
    upload.content.fill(0);
    return {
      written: published.written, uploadId, bytes: published.bytes,
      complete: true, createdParentDirectories: published.createdParentDirectories
    };
  } catch (error) {
    activeUploads.delete(uploadId);
    upload.content.fill(0);
    throw error;
  } finally {
    chunk.fill(0);
    if (activeUploads.get(uploadId) === upload) {
      upload.controller = null;
      if (upload.closePending) {
        activeUploads.delete(uploadId);
        upload.content.fill(0);
      } else {
        upload.busy = false;
      }
    }
  }
}
