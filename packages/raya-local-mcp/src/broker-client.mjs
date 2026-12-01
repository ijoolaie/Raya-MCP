import { spawn } from "node:child_process";
import { randomUUID } from "node:crypto";
import path from "node:path";
import { fileURLToPath } from "node:url";
import { TextDecoder } from "node:util";

const MAX_BROKER_CHUNK_BYTES = 256 * 1024 - 16;
const CLIENT_EXE = fileURLToPath(new URL("../native/broker-client/broker-client.exe", import.meta.url));
const BROKER_TIMEOUT_MS = 12_000;
const MAX_STDERR_BYTES = 4096;
const MAX_SNAPSHOT_BYTES = 16 * 1024 * 1024;
const SNAPSHOT_IDLE_TTL_MS = 55_000;
const SNAPSHOT_ABSOLUTE_TTL_MS = 4 * 60_000;
const MAX_LOCAL_SNAPSHOTS = 2;
const activeReadSnapshots = new Map();
const closedSnapshotSessions = new Set();

export function decodeBrokerUtf8(value) {
  try {
    return new TextDecoder("utf-8", { fatal: true }).decode(value);
  } catch {
    throw new Error("Broker file content is not valid UTF-8.");
  }
}
function brokerConfiguration(allowedRoots) {
  if (process.platform !== "win32") throw new Error("The Raya Broker transport is supported only on Windows.");
  const pipe = process.env.RAYA_BROKER_PIPE;
  const rootsJson = process.env.RAYA_BROKER_ROOTS_JSON;
  if (!pipe || !rootsJson) throw new Error("Raya Broker mode requires RAYA_BROKER_PIPE and RAYA_BROKER_ROOTS_JSON; refusing filesystem fallback.");
  if (!/^\\\\\.\\pipe\\[A-Za-z0-9_.-]{1,180}$/.test(pipe)) throw new Error("RAYA_BROKER_PIPE is not a valid local named-pipe path.");
  let parsed;
  try { parsed = JSON.parse(rootsJson); } catch { throw new Error("RAYA_BROKER_ROOTS_JSON is invalid JSON."); }
  if (!parsed || typeof parsed !== "object" || Array.isArray(parsed)) throw new Error("RAYA_BROKER_ROOTS_JSON must be an object of root IDs to absolute paths.");
  const allow = new Set(allowedRoots.map(root => path.resolve(root).toLowerCase()));
  const roots = [];
  const seenPaths = new Set();
  for (const [id, configuredPath] of Object.entries(parsed)) {
    if (!/^[A-Za-z0-9_-]{1,64}$/.test(id) || typeof configuredPath !== "string" || !path.isAbsolute(configuredPath)) {
      throw new Error("RAYA_BROKER_ROOTS_JSON contains an invalid root ID or absolute path.");
    }
    const absolute = path.resolve(configuredPath);
    const normalized = absolute.toLowerCase();
    if (!allow.has(normalized)) throw new Error(`Broker root ${id} is not an exact member of MCP_ALLOWED_ROOTS.`);
    if (seenPaths.has(normalized)) throw new Error("RAYA_BROKER_ROOTS_JSON maps more than one ID to the same workspace path.");
    seenPaths.add(normalized);
    roots.push({ id, path: absolute });
  }
  if (roots.length < 1 || roots.length > 8) throw new Error("RAYA_BROKER_ROOTS_JSON must contain between 1 and 8 roots.");
  return { pipe, roots };
}

function resolveRelativeBrokerPath(input, roots, allowRoot = false) {
  if (typeof input !== "string" || input.length === 0 || input.includes("\0") || !path.isAbsolute(input)) throw new Error("A nonempty absolute file path is required.");
  const absolute = path.resolve(input);
  const matches = roots.map(root => ({ ...root, relative: path.relative(root.path, absolute) }))
    .filter(root => root.relative === "" || (root.relative !== ".." && !root.relative.startsWith(`..${path.sep}`) && !path.isAbsolute(root.relative)))
    .sort((a, b) => b.path.length - a.path.length);
  if (matches.length === 0) throw new Error("Path is outside the configured Broker root allowlist.");
  const selected = matches[0];
  if (!selected.relative && !allowRoot) throw new Error("A workspace root directory is not a file.");
  const parts = selected.relative ? selected.relative.split(path.sep) : [];
  if (parts.some(part => !part || part === "." || part === ".." || part.includes(":") || /^\.raya-[0-9a-f]{32}\.tmp$/i.test(part))) {
    throw new Error("Path contains an invalid relative component.");
  }
  return { rootId: selected.id, relativePath: parts.join("\\") };
}

function safeClientEnvironment(pipe) {
  const env = {};
  for (const key of ["PATH", "SystemRoot", "WINDIR", "TEMP", "TMP", "USERPROFILE", "ProgramFiles", "ProgramFiles(x86)"]) {
    if (process.env[key] !== undefined) env[key] = process.env[key];
  }
  env.RAYA_BROKER_PIPE = pipe;
  return env;
}

function brokerError(stderr, code) {
  const message = String(stderr || "").trim().slice(0, MAX_STDERR_BYTES);
  const match = message.match(/BROKER_ERROR:(\d+):(\d+)/);
  if (match) {
    const errors = {
      1: "Broker rejected the file-read request.",
      2: "The requested Broker root ID is not configured.",
      3: "The requested file was not found.",
      4: "Broker denied access to the requested file.",
      5: "Broker does not support this filesystem operation.",
      6: "Broker rejected the request because of a resource limit.",
      7: "Broker reported an internal filesystem error."
    };
    const error = new Error(errors[Number(match[1])] || "Broker returned an unknown error.");
    error.brokerCode = Number(match[1]);
    return error;
  }
  const pipeFailure = message.match(/(PIPE_UNAVAILABLE|PIPE_OPEN_FAILED):(\d+)/);
  if (pipeFailure) return new Error(`Raya Broker service or named pipe is unavailable (${pipeFailure[1]} Win32=${pipeFailure[2]}).`);
  if (/timed out|TIMEOUT/i.test(message)) return new Error("Raya Broker request exceeded its 12-second deadline.");
  if (/INVALID|MISMATCH|LIMIT/.test(message)) return new Error("Raya Broker returned an invalid or inconsistent chunk response.");
  return new Error(`Raya Broker client failed (exit ${code ?? "unknown"}).`);
}

async function invokeClient(executable, args, pipe, input = null, maxOutputBytes = 256 * 1024, timeoutMs = BROKER_TIMEOUT_MS, signal = null) {
  if (signal?.aborted) {
    const error = new Error("Raya Broker request was aborted by its MCP caller.");
    error.name = "AbortError";
    throw error;
  }
  return new Promise((resolve, reject) => {
    const child = spawn(executable, args, { windowsHide: true, shell: false, stdio: [input === null ? "ignore" : "pipe", "pipe", "pipe"], env: safeClientEnvironment(pipe) });
    const stdout = [];
    let stdoutBytes = 0;
    let stderr = "";
    let settled = false;
    let timedOut = false;
    let abortError = null;
    let abortHandler = null;
    const finish = (error, value) => {
      if (settled) return;
      settled = true;
      clearTimeout(timer);
      if (signal && abortHandler) signal.removeEventListener("abort", abortHandler);
      if (error) {
        for (const chunk of stdout) chunk.fill(0);
        stdout.length = 0;
      }
      error ? reject(error) : resolve(value);
    };
    child.stdout.on("data", chunk => {
      stdoutBytes += chunk.length;
      if (stdoutBytes > maxOutputBytes) {
        try { child.kill(); } catch {}
        finish(new Error("Raya Broker client exceeded the bounded response size."));
        return;
      }
      stdout.push(chunk);
    });
    child.stderr.on("data", chunk => { stderr = (stderr + chunk.toString("utf8")).slice(-MAX_STDERR_BYTES); });
    child.once("error", error => finish(abortError || new Error(`Raya Broker client could not start: ${error.message}`)));
    if (input !== null) {
      child.stdin.on("error", error => finish(new Error(`Raya Broker client token input failed: ${error.message}`)));
      child.stdin.end(input);
    }
    child.once("close", code => {
      if (abortError) return finish(abortError);
      if (timedOut) return finish(new Error("Raya Broker request exceeded its deadline."));
      if (code !== 0) return finish(brokerError(stderr, code));
      const output = Buffer.concat(stdout, stdoutBytes);
      for (const chunk of stdout) chunk.fill(0);
      stdout.length = 0;
      finish(null, output);
    });
    const timer = setTimeout(() => {
      timedOut = true;
      try { child.kill(); } catch {}
    }, timeoutMs);
    if (signal) {
      abortHandler = () => {
        if (settled || abortError) return;
        abortError = new Error("Raya Broker request was aborted by its MCP caller.");
        abortError.name = "AbortError";
        try { child.kill(); } catch {}
      };
      if (signal.aborted) abortHandler();
      else signal.addEventListener("abort", abortHandler, { once: true });
    }
  });
}

async function invokeSnapshotRead(entry, offsetBytes, maxBytes, signal = null) {
  return invokeClient(entry.executable, [
    "--operation", "read_snapshot_chunk", "--root", entry.rootId,
    "--offset", String(offsetBytes), "--length", String(maxBytes)
  ], entry.pipe, entry.token, 256 * 1024, BROKER_TIMEOUT_MS, signal);
}

async function closeSnapshotEntry(entry) {
  return invokeClient(entry.executable, [
    "--operation", "close_read_snapshot", "--root", entry.rootId
  ], entry.pipe, entry.token);
}

async function reapExpiredReadSnapshots(now = Date.now()) {
  for (const [key, entry] of activeReadSnapshots) {
    if (entry.busy || (entry.expiresAt > now && entry.absoluteExpiresAt > now)) continue;
    activeReadSnapshots.delete(key);
    await closeSnapshotEntry(entry).catch(() => {});
    entry.token.fill(0);
  }
}

export async function closeReadSnapshotForSession(sessionId, snapshotId) {
  if (typeof sessionId !== "string" || typeof snapshotId !== "string") return false;
  const key = sessionId + "\0" + snapshotId;
  const entry = activeReadSnapshots.get(key);
  if (!entry) return false;
  activeReadSnapshots.delete(key);
  if (entry.busy) {
    entry.closePending = true;
    return true;
  }
  await closeSnapshotEntry(entry).catch(() => {});
  entry.token.fill(0);
  return true;
}

export async function closeReadSnapshotsForSession(sessionId) {
  if (typeof sessionId !== "string" || sessionId.length === 0) return;
  closedSnapshotSessions.add(sessionId);
  if (closedSnapshotSessions.size > 256) {
    const oldest = closedSnapshotSessions.values().next().value;
    if (oldest !== undefined) closedSnapshotSessions.delete(oldest);
  }
  const prefix = sessionId + "\0";
  for (const [key, entry] of activeReadSnapshots) {
    if (!key.startsWith(prefix)) continue;
    activeReadSnapshots.delete(key);
    if (entry.busy) {
      entry.closePending = true;
      continue;
    }
    await closeSnapshotEntry(entry).catch(() => {});
    entry.token.fill(0);
  }
}

function decodeSnapshotChunk(raw, { offsetBytes, maxBytes, totalBytes }) {
  if (raw.length < 16) throw new Error("Raya Broker returned a truncated snapshot chunk envelope.");
  const total = raw.readBigUInt64LE(0);
  const returnedOffset = raw.readBigUInt64LE(8);
  if (total > BigInt(MAX_SNAPSHOT_BYTES) || total !== BigInt(totalBytes) ||
      returnedOffset !== BigInt(offsetBytes) || BigInt(offsetBytes) > total) {
    throw new Error("Raya Broker returned inconsistent snapshot metadata.");
  }
  const content = raw.subarray(16);
  const expectedLength = Math.min(maxBytes, totalBytes - offsetBytes);
  if (content.length !== expectedLength) {
    throw new Error("Raya Broker returned a snapshot chunk length inconsistent with its size.");
  }
  return {
    nextOffsetBytes: offsetBytes + content.length,
    totalBytes,
    done: offsetBytes + content.length >= totalBytes,
    contentBase64: content.toString("base64")
  };
}

async function readFileChunkRequestScoped({ input, offsetBytes, maxBytes, relative, pipe, executable, signal = null }) {
  const raw = await invokeClient(executable, [
    "--operation", "read_file_chunk", "--root", relative.rootId,
    "--path", relative.relativePath, "--offset", String(offsetBytes), "--length", String(maxBytes)
  ], pipe, null, 256 * 1024, BROKER_TIMEOUT_MS, signal);
  if (raw.length < 16) throw new Error("Raya Broker returned a truncated chunk envelope.");
  const totalBytesBig = raw.readBigUInt64LE(0);
  const returnedOffsetBig = raw.readBigUInt64LE(8);
  if (totalBytesBig > BigInt(Number.MAX_SAFE_INTEGER) || returnedOffsetBig > BigInt(Number.MAX_SAFE_INTEGER)) {
    throw new Error("Raya Broker returned file metadata outside JavaScript's safe integer range.");
  }
  const totalBytes = Number(totalBytesBig);
  const returnedOffset = Number(returnedOffsetBig);
  const content = raw.subarray(16);
  if (returnedOffset !== offsetBytes || offsetBytes > totalBytes) {
    throw new Error("Raya Broker returned a mismatched chunk offset or file size.");
  }
  const expectedLength = Math.min(maxBytes, totalBytes - offsetBytes);
  if (content.length !== expectedLength) {
    throw new Error("Raya Broker returned a chunk length inconsistent with the file size.");
  }
  return {
    path: input, offsetBytes, nextOffsetBytes: offsetBytes + content.length,
    totalBytes, done: offsetBytes + content.length >= totalBytes,
    contentBase64: content.toString("base64"), snapshot: false
  };
}

async function invokeMutationClient(executable, args, pipe, input, maxOutputBytes, timeoutMs = BROKER_TIMEOUT_MS, signal = null) {
  if (signal?.aborted) {
    const error = new Error("Raya Broker mutation was cancelled before dispatch.");
    error.name = "AbortError";
    error.commitState = "not_started";
    throw error;
  }
  try {
    return await invokeClient(executable, args, pipe, input, maxOutputBytes, timeoutMs, signal);
  } catch (error) {
    if (error?.name === "AbortError" || /deadline/i.test(String(error?.message || ""))) {
      error.commitState = "unknown";
    }
    throw error;
  }
}
export async function readFileChunkViaBroker({
  input, offsetBytes, maxBytes, allowedRoots, sessionId, snapshotId, signal = null
}) {
  if (signal?.aborted) {
    const error = new Error("Raya Broker request was aborted by its MCP caller.");
    error.name = "AbortError";
    throw error;
  }
  if (!Number.isSafeInteger(offsetBytes) || offsetBytes < 0) {
    throw new Error("offsetBytes must be a nonnegative safe integer.");
  }
  if (!Number.isSafeInteger(maxBytes) || maxBytes < 1 || maxBytes > MAX_BROKER_CHUNK_BYTES) {
    throw new Error("maxBytes must be between 1 and " + MAX_BROKER_CHUNK_BYTES + ".");
  }
  if (!Array.isArray(allowedRoots) || allowedRoots.length === 0) {
    throw new Error("No Local MCP workspace roots are configured.");
  }
  const { pipe, roots } = brokerConfiguration(allowedRoots);
  const relative = resolveRelativeBrokerPath(input, roots);
  if (typeof sessionId !== "string" || sessionId.length === 0 || sessionId.length > 256) {
    throw new Error("A stable MCP caller session is required for Broker snapshot reads.");
  }
  if (closedSnapshotSessions.has(sessionId)) {
    throw new Error("The MCP caller session is closed; create a new session before reading snapshots.");
  }
  const executable = process.env.RAYA_BROKER_CLIENT_EXE || CLIENT_EXE;
  const pathKey = path.resolve(input).toLowerCase();
  const now = Date.now();
  await reapExpiredReadSnapshots(now);

  if (snapshotId !== undefined) {
    if (typeof snapshotId !== "string" ||
        !/^[0-9a-f]{8}-[0-9a-f]{4}-[1-8][0-9a-f]{3}-[89ab][0-9a-f]{3}-[0-9a-f]{12}$/i.test(snapshotId)) {
      throw new Error("snapshotId is invalid.");
    }
    const key = sessionId + "\0" + snapshotId;
    const entry = activeReadSnapshots.get(key);
    if (!entry) throw new Error("The requested read snapshot is unknown, expired, or belongs to another MCP session.");
    if (entry.busy) throw new Error("The requested read snapshot already has an active chunk request.");
    if (entry.pathKey !== pathKey || entry.rootId !== relative.rootId ||
        entry.relativePath.toLowerCase() !== relative.relativePath.toLowerCase()) {
      throw new Error("snapshotId is bound to a different file path.");
    }
    if (entry.expiresAt <= now || entry.absoluteExpiresAt <= now) {
      activeReadSnapshots.delete(key);
      await closeSnapshotEntry(entry).catch(() => {});
      entry.token.fill(0);
      throw new Error("The requested read snapshot has expired.");
    }

    entry.busy = true;
    try {
      const raw = await invokeSnapshotRead(entry, offsetBytes, maxBytes, signal);
      const decoded = decodeSnapshotChunk(raw, { offsetBytes, maxBytes, totalBytes: entry.totalBytes });
      const result = { path: input, offsetBytes, ...decoded, snapshot: true };
      if (decoded.done) {
        activeReadSnapshots.delete(key);
        try {
          await closeSnapshotEntry(entry);
        } finally {
          entry.token.fill(0);
        }
      } else {
        entry.expiresAt = Math.min(Date.now() + SNAPSHOT_IDLE_TTL_MS, entry.absoluteExpiresAt);
        result.snapshotId = snapshotId;
      }
      return result;
    } catch (error) {
      if (error && (error.brokerCode === 4 || error.name === "AbortError")) {
        activeReadSnapshots.delete(key);
        await closeSnapshotEntry(entry).catch(() => {});
        entry.token.fill(0);
        entry.closePending = false;
      }
      throw error;
    } finally {
      entry.busy = false;
      if (entry.closePending) {
        await closeSnapshotEntry(entry).catch(() => {});
        entry.token.fill(0);
        entry.closePending = false;
      }
    }
  }

  if (activeReadSnapshots.size >= MAX_LOCAL_SNAPSHOTS) {
    return readFileChunkRequestScoped({ input, offsetBytes, maxBytes, relative, pipe, executable, signal });
  }

  let created;
  try {
    created = await invokeClient(executable, [
      "--operation", "create_read_snapshot", "--root", relative.rootId,
      "--path", relative.relativePath
    ], pipe, null, 256 * 1024, BROKER_TIMEOUT_MS, signal);
  } catch (error) {
    if (error && error.brokerCode === 6) {
      return readFileChunkRequestScoped({ input, offsetBytes, maxBytes, relative, pipe, executable, signal });
    }
    throw error;
  }
  if (created.length !== 40) {
    created.fill(0);
    throw new Error("Raya Broker returned an invalid read-snapshot creation response.");
  }
  const token = Buffer.from(created.subarray(0, 32));
  const tokenBits = token.reduce((value, byte) => value | byte, 0);
  const totalBig = created.readBigUInt64LE(32);
  created.fill(0);
  if (tokenBits === 0 || totalBig > BigInt(MAX_SNAPSHOT_BYTES)) {
    if (tokenBits !== 0) {
      await invokeClient(executable, [
        "--operation", "close_read_snapshot", "--root", relative.rootId
      ], pipe, token).catch(() => {});
    }
    token.fill(0);
    throw new Error("Raya Broker returned invalid read-snapshot token or size metadata.");
  }
  const totalBytes = Number(totalBig);
  const entry = {
    executable, pipe, rootId: relative.rootId, relativePath: relative.relativePath,
    pathKey, token, totalBytes, busy: true, createdAt: now,
    expiresAt: now + SNAPSHOT_IDLE_TTL_MS,
    absoluteExpiresAt: now + SNAPSHOT_ABSOLUTE_TTL_MS
  };
  try {
    const raw = await invokeSnapshotRead(entry, offsetBytes, maxBytes, signal);
    const decoded = decodeSnapshotChunk(raw, { offsetBytes, maxBytes, totalBytes });
    const result = { path: input, offsetBytes, ...decoded, snapshot: true };
    if (decoded.done || closedSnapshotSessions.has(sessionId)) {
      await closeSnapshotEntry(entry);
      token.fill(0);
      if (!decoded.done) throw new Error("The MCP caller session closed while the snapshot was being created.");
    } else {
      const id = randomUUID();
      activeReadSnapshots.set(sessionId + "\0" + id, entry);
      entry.busy = false;
      result.snapshotId = id;
    }
    return result;
  } catch (error) {
    await closeSnapshotEntry(entry).catch(() => {});
    token.fill(0);
    throw error;
  }
}
export async function listDirectoryViaBroker({ input, maxEntries = 500, allowedRoots, signal = null }) {
  if (!Number.isInteger(maxEntries) || maxEntries < 1 || maxEntries > 2000) {
    throw new Error("maxEntries must be an integer from 1 through 2000.");
  }
  const { pipe, roots } = brokerConfiguration(allowedRoots);
  const relative = resolveRelativeBrokerPath(input, roots, true);
  const executable = process.env.RAYA_BROKER_CLIENT_EXE || CLIENT_EXE;
  const raw = await invokeClient(executable, [
    "--operation", "list_directory", "--root", relative.rootId,
    "--path", relative.relativePath, "--max-entries", String(maxEntries)
  ], pipe, null, 256 * 1024, BROKER_TIMEOUT_MS, signal);
  try {
    if (raw.length < 8 || raw.length > 256 * 1024 ||
        raw.readUInt16LE(0) !== 1 || (raw.readUInt16LE(2) & 0xfffe) !== 0) {
      throw new Error("Raya Broker returned an invalid directory response header.");
    }
    const flags = raw.readUInt16LE(2);
    const count = raw.readUInt32LE(4);
    if (count > maxEntries) throw new Error("Raya Broker exceeded the directory entry limit.");
    const entries = [];
    let position = 8;
    const filetimeToIso = value => {
      const unixMs = value / 10000n - 11644473600000n;
      const number = Number(unixMs);
      return Number.isFinite(number) && Math.abs(number) <= 8640000000000000
        ? new Date(number).toISOString()
        : null;
    };
    for (let i = 0; i < count; i++) {
      if (position + 38 > raw.length) throw new Error("Raya Broker returned a truncated directory entry.");
      const nameChars = raw.readUInt16LE(position);
      const attributes = raw.readUInt32LE(position + 2);
      const size = raw.readBigUInt64LE(position + 6);
      const created = raw.readBigUInt64LE(position + 14);
      const accessed = raw.readBigUInt64LE(position + 22);
      const modified = raw.readBigUInt64LE(position + 30);
      position += 38;
      const nameBytes = nameChars * 2;
      if (nameChars < 1 || nameChars > 255 || position + nameBytes > raw.length ||
          size > BigInt(Number.MAX_SAFE_INTEGER)) {
        throw new Error("Raya Broker returned invalid directory entry metadata.");
      }
      const name = raw.toString("utf16le", position, position + nameBytes);
      position += nameBytes;
      if (!name || name.includes("\\0") || name === "." || name === "..") {
        throw new Error("Raya Broker returned an invalid directory entry name.");
      }
      const isDirectory = (attributes & 0x10) !== 0;
      const reparsePoint = (attributes & 0x400) !== 0;
      entries.push({
        name,
        type: (attributes & 0x40) !== 0 ? "other" : isDirectory ? "directory" : "file",
        isDirectory,
        reparsePoint,
        hidden: (attributes & 0x2) !== 0 || name.startsWith("."),
        sizeBytes: Number(size),
        attributes,
        createdAt: filetimeToIso(created),
        accessedAt: filetimeToIso(accessed),
        modifiedAt: filetimeToIso(modified)
      });
    }
    if (position !== raw.length) throw new Error("Raya Broker returned trailing directory response bytes.");
    const visibleEntries = entries.filter(entry => !/^\.raya-[0-9a-f]{32}\.tmp$/i.test(entry.name));
    return { entries: visibleEntries, count: visibleEntries.length, truncated: (flags & 1) !== 0 };
  } finally {
    raw.fill(0);
  }
}

export async function readMultipleFilesViaBroker({ inputs, allowedRoots, signal = null }) {
  if (!Array.isArray(inputs) || inputs.length < 1 || inputs.length > 20 ||
      inputs.some(input => typeof input !== "string" || input.length === 0)) {
    throw new Error("paths must contain between 1 and 20 absolute file paths.");
  }
  const { pipe, roots } = brokerConfiguration(allowedRoots);
  const resolved = inputs.map(input => ({ input, ...resolveRelativeBrokerPath(input, roots) }));
  const rootId = resolved[0].rootId;
  if (resolved.some(item => item.rootId !== rootId)) {
    throw new Error("A Broker batch must target files within one configured workspace root.");
  }
  const parts = [Buffer.from([inputs.length & 0xff, (inputs.length >> 8) & 0xff, 0, 0])];
  for (const item of resolved) {
    const encodedPath = Buffer.from(item.relativePath, "utf16le");
    const pathChars = encodedPath.length / 2;
    if (pathChars < 1 || pathChars > 8150) throw new Error("A batch path exceeds the native request limit.");
    const pathLength = Buffer.alloc(2);
    pathLength.writeUInt16LE(pathChars);
    parts.push(pathLength, encodedPath);
  }
  const input = Buffer.concat(parts);
  if (input.length + 8 + Buffer.byteLength(rootId, "ascii") > 16384) {
    input.fill(0);
    throw new Error("The encoded Broker batch exceeds the bounded request frame.");
  }
  const executable = process.env.RAYA_BROKER_CLIENT_EXE || CLIENT_EXE;
  const maxOutputBytes = 1024 * 1024 + 8 + (20 * 8);
  let raw;
  try {
    raw = await invokeClient(executable, [
      "--operation", "read_multiple_files", "--root", rootId
    ], pipe, input, maxOutputBytes, BROKER_TIMEOUT_MS, signal);
  } finally {
    input.fill(0);
  }
  try {
    if (raw.length < 8 || raw.readUInt16LE(0) !== inputs.length ||
        raw.readUInt16LE(2) !== 0) {
      throw new Error("Raya Broker returned an invalid batch response header.");
    }
    const declaredTotal = raw.readUInt32LE(4);
    if (declaredTotal > 1024 * 1024) throw new Error("Raya Broker exceeded the 1 MiB aggregate batch limit.");
    const errors = {
      1: "Broker rejected this file request.",
      2: "The configured Broker root is unavailable.",
      3: "File not found.",
      4: "Access denied.",
      5: "This filesystem operation is unsupported.",
      6: "The file or aggregate batch exceeds a resource limit.",
      7: "Internal Broker filesystem error."
    };
    const files = [];
    let position = 8;
    let observedTotal = 0;
    for (let i = 0; i < inputs.length; i++) {
      if (position + 8 > raw.length) throw new Error("Raya Broker returned a truncated batch item header.");
      const status = raw.readUInt32LE(position);
      const length = raw.readUInt32LE(position + 4);
      position += 8;
      if (status > 7 || (status !== 0 && length !== 0) ||
          length > 256 * 1024 || position + length > raw.length) {
        throw new Error("Raya Broker returned an invalid batch item.");
      }
      if (status !== 0) {
        files.push({ path: inputs[i], error: errors[status] });
      } else {
        const contentBytes = raw.subarray(position, position + length);
        try {
          const content = decodeBrokerUtf8(contentBytes);
          files.push({ path: inputs[i], sizeBytes: length, content });
        } catch (error) {
          files.push({ path: inputs[i], error: error.message });
        }
        observedTotal += length;
      }
      position += length;
    }
    if (position !== raw.length || observedTotal !== declaredTotal || observedTotal > 1024 * 1024) {
      throw new Error("Raya Broker returned inconsistent batch aggregate metadata.");
    }
    return { files, totalBytes: observedTotal };
  } finally {
    raw.fill(0);
  }
}

export async function getFileInfoViaBroker({ input, allowedRoots, signal = null }) {
  const { pipe, roots } = brokerConfiguration(allowedRoots);
  const relative = resolveRelativeBrokerPath(input, roots);
  const executable = process.env.RAYA_BROKER_CLIENT_EXE || CLIENT_EXE;
  const raw = await invokeClient(executable, [
    "--operation", "get_file_info", "--root", relative.rootId,
    "--path", relative.relativePath
  ], pipe, null, 256 * 1024, BROKER_TIMEOUT_MS, signal);
  try {
    if (raw.length !== 48) throw new Error("Raya Broker returned an invalid file metadata response.");
    const size = raw.readBigUInt64LE(0);
    const links = raw.readBigUInt64LE(8);
    const attributes = raw.readUInt32LE(16);
    const creation = raw.readBigUInt64LE(20);
    const access = raw.readBigUInt64LE(28);
    const write = raw.readBigUInt64LE(36);
    const flags = raw.readUInt32LE(44);
    if (size > BigInt(Number.MAX_SAFE_INTEGER) ||
        links > BigInt(Number.MAX_SAFE_INTEGER) || (flags & ~7) !== 0) {
      throw new Error("Raya Broker returned out-of-range file metadata.");
    }
    const filetimeToIso = value => {
      const unixMs = value / 10000n - 11644473600000n;
      const number = Number(unixMs);
      return Number.isFinite(number) && Math.abs(number) <= 8640000000000000
        ? new Date(number).toISOString()
        : null;
    };
    const directory = (flags & 1) !== 0;
    const reparsePoint = (flags & 2) !== 0;
    return {
      path: input,
      type: reparsePoint ? "reparse_point" : directory ? "directory" : "file",
      sizeBytes: Number(size),
      linkCount: Number(links),
      attributes,
      createdAt: filetimeToIso(creation),
      accessedAt: filetimeToIso(access),
      modifiedAt: filetimeToIso(write),
      readonly: (attributes & 1) !== 0,
      symlink: reparsePoint,
      reparsePoint,
      deletePending: (flags & 4) !== 0
    };
  } finally {
    raw.fill(0);
  }
}

export async function readFileTailViaBroker({ input, lines, allowedRoots, signal = null }) {
  if (!Number.isInteger(lines) || lines < 1 || lines > 2000) {
    throw new Error("lines must be an integer from 1 through 2000.");
  }
  const { pipe, roots } = brokerConfiguration(allowedRoots);
  const relative = resolveRelativeBrokerPath(input, roots);
  const executable = process.env.RAYA_BROKER_CLIENT_EXE || CLIENT_EXE;
  const raw = await invokeClient(executable, [
    "--operation", "read_file_tail", "--root", relative.rootId,
    "--path", relative.relativePath, "--length", String(MAX_BROKER_CHUNK_BYTES)
  ], pipe, null, 256 * 1024, BROKER_TIMEOUT_MS, signal);
  try {
    if (raw.length < 16 || raw.length > 256 * 1024) {
      throw new Error("Raya Broker returned an invalid bounded tail response.");
    }
    const totalBig = raw.readBigUInt64LE(0);
    const offsetBig = raw.readBigUInt64LE(8);
    const contentLength = raw.length - 16;
    if (totalBig > BigInt(Number.MAX_SAFE_INTEGER) ||
        offsetBig > totalBig || offsetBig + BigInt(contentLength) !== totalBig ||
        contentLength > MAX_BROKER_CHUNK_BYTES) {
      throw new Error("Raya Broker returned inconsistent tail metadata.");
    }
    const totalBytes = Number(totalBig);
    const offsetBytes = Number(offsetBig);
    let start = 16;
    if (offsetBytes > 0) {
      let skipped = 0;
      while (start + skipped < raw.length && skipped < 3 &&
          (raw[start + skipped] & 0xc0) === 0x80) skipped++;
      start += skipped;
    }
    const decoded = decodeBrokerUtf8(raw.subarray(start));
    const rows = decoded.split(/\r?\n/);
    if (rows.at(-1) === "") rows.pop();
    return {
      path: input,
      totalBytes,
      truncatedAtStart: offsetBytes > 0,
      tail: rows.slice(-lines).join("\n")
    };
  } finally {
    raw.fill(0);
  }
}

function readU32LE(buffer, offset = 0) {
  return buffer.readUInt32LE(offset);
}

export async function writeFileViaBroker({ input, content, overwrite = false, allowedRoots, signal = null }) {
  if (overwrite) throw new Error("Broker mode supports atomic create-if-absent file writes only; overwrite is not supported.");
  if (typeof content !== "string") throw new Error("File content must be a UTF-8 string.");
  const data = Buffer.from(content, "utf8");
  if (data.length > 256 * 1024) {
    data.fill(0);
    throw new Error("UTF-8 content is larger than 256 KiB.");
  }
  const { pipe, roots } = brokerConfiguration(allowedRoots);
  const relative = resolveRelativeBrokerPath(input, roots);
  try {
    const raw = await invokeMutationClient(CLIENT_EXE, [
      "--operation", "file_write", "--root", relative.rootId,
      "--path", relative.relativePath, "--length", String(data.length)
    ], pipe, data, 64, BROKER_TIMEOUT_MS, signal);
    if (raw.length !== 12) throw new Error("Raya Broker returned an invalid file-write response.");
    const status = readU32LE(raw, 0);
    const bytesWritten = readU32LE(raw, 4);
    const createdParentDirectories = readU32LE(raw, 8);
    if (status === 1) {
      const error = new Error("File publication committed, but Broker reported a cleanup/status failure.");
      error.committed = true;
      error.bytesWritten = bytesWritten;
      throw error;
    }
    if (status === 2) {
      const error = new Error("Parent directories were created, but the file was not published.");
      error.committed = createdParentDirectories > 0;
      error.createdParentDirectories = createdParentDirectories;
      throw error;
    }
    if (status !== 0 || bytesWritten !== data.length) {
      throw new Error("Raya Broker returned an inconsistent file-write result.");
    }
    return {
      written: path.resolve(input),
      bytes: bytesWritten,
      overwritten: false,
      createdParentDirectories
    };
  } finally {
    data.fill(0);
  }
}

export async function writeFileBufferViaBroker({ input, content, allowedRoots, signal = null }) {
  if (!Buffer.isBuffer(content)) throw new Error("Broker chunk upload content must be a Buffer.");
  if (content.length > 32 * 1024 * 1024) throw new Error("UTF-8 content is larger than 32 MiB.");
  const { pipe, roots } = brokerConfiguration(allowedRoots);
  const relative = resolveRelativeBrokerPath(input, roots);
  const raw = await invokeMutationClient(CLIENT_EXE, [
    "--operation", "file_write", "--root", relative.rootId,
    "--path", relative.relativePath, "--length", String(content.length)
  ], pipe, content, 64, 120_000, signal);
  if (raw.length !== 12) throw new Error("Raya Broker returned an invalid chunk-upload publication response.");
  const status = readU32LE(raw, 0);
  const bytesWritten = readU32LE(raw, 4);
  const createdParentDirectories = readU32LE(raw, 8);
  if (status === 1) {
    const error = new Error("Chunk upload file publication committed, but Broker reported a cleanup/status failure.");
    error.committed = true;
    error.bytesWritten = bytesWritten;
    throw error;
  }
  if (status === 2) {
    const error = new Error("Parent directories were created, but the chunk-upload file was not published.");
    error.committed = createdParentDirectories > 0;
    error.createdParentDirectories = createdParentDirectories;
    throw error;
  }
  if (status !== 0 || bytesWritten !== content.length) {
    throw new Error("Raya Broker returned an inconsistent chunk-upload publication result.");
  }
  return {
    written: path.resolve(input),
    bytes: bytesWritten,
    overwritten: false,
    createdParentDirectories
  };
}

export async function createDirectoryViaBroker({ input, recursive = true, allowedRoots, signal = null }) {
  const { pipe, roots } = brokerConfiguration(allowedRoots);
  const relative = resolveRelativeBrokerPath(input, roots);
  const raw = await invokeMutationClient(CLIENT_EXE, [
    "--operation", "create_directory", "--root", relative.rootId,
    "--path", relative.relativePath, "--recursive", recursive ? "true" : "false"
  ], pipe, null, 64, BROKER_TIMEOUT_MS, signal);
  if (raw.length !== 12) throw new Error("Raya Broker returned an invalid directory-create response.");
  const status = readU32LE(raw, 0);
  const createdCount = readU32LE(raw, 4);
  const existingCount = readU32LE(raw, 8);
  if (status === 1) {
    const error = new Error("Directory creation partially committed (" + createdCount + " component(s) created); a later component or cleanup failed.");
    error.committed = createdCount > 0;
    error.createdCount = createdCount;
    error.existingCount = existingCount;
    throw error;
  }
  if (status !== 0) throw new Error("Raya Broker returned an unknown directory-create status.");
  return { created: path.resolve(input), recursive, createdCount, existingCount };
}

export async function moveFileViaBroker({ source, destination, allowedRoots, signal = null }) {
  const { pipe, roots } = brokerConfiguration(allowedRoots);
  const src = resolveRelativeBrokerPath(source, roots);
  const dst = resolveRelativeBrokerPath(destination, roots);
  if (src.rootId !== dst.rootId) {
    throw new Error("Move must remain within the same configured workspace root.");
  }
  const raw = await invokeMutationClient(CLIENT_EXE, [
    "--operation", "move_file", "--root", src.rootId,
    "--source", src.relativePath, "--destination", dst.relativePath
  ], pipe, null, 64, BROKER_TIMEOUT_MS, signal);
  if (raw.length !== 4) throw new Error("Raya Broker returned an invalid move response.");
  const status = readU32LE(raw, 0);
  if (status === 1) {
    const error = new Error("Move committed, but Broker reported a source HANDLE cleanup/status failure.");
    error.committed = true;
    throw error;
  }
  if (status !== 0) throw new Error("Raya Broker returned an unknown move status.");
  return { moved: path.resolve(source), to: path.resolve(destination), committed: true };
}

export function brokerModeEnabled() {
  return process.env.RAYA_BROKER_REQUIRED === "true" ||
    process.env.RAYA_BROKER_PIPE !== undefined ||
    process.env.RAYA_BROKER_ROOTS_JSON !== undefined;
}

export { MAX_BROKER_CHUNK_BYTES };
