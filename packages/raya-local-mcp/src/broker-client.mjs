import { spawn } from "node:child_process";
import path from "node:path";
import { fileURLToPath } from "node:url";

const MAX_BROKER_CHUNK_BYTES = 256 * 1024 - 16;
const CLIENT_EXE = fileURLToPath(new URL("../native/broker-client/broker-client.exe", import.meta.url));
const BROKER_TIMEOUT_MS = 12_000;
const MAX_STDERR_BYTES = 4096;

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

function resolveRelativeBrokerPath(input, roots) {
  if (typeof input !== "string" || input.length === 0 || input.includes("\0") || !path.isAbsolute(input)) throw new Error("A nonempty absolute file path is required.");
  const absolute = path.resolve(input);
  const matches = roots.map(root => ({ ...root, relative: path.relative(root.path, absolute) }))
    .filter(root => root.relative === "" || (root.relative !== ".." && !root.relative.startsWith(`..${path.sep}`) && !path.isAbsolute(root.relative)))
    .sort((a, b) => b.path.length - a.path.length);
  if (matches.length === 0) throw new Error("Path is outside the configured Broker root allowlist.");
  const selected = matches[0];
  if (!selected.relative) throw new Error("A workspace root directory is not a file.");
  const parts = selected.relative.split(/[\\/]/);
  if (parts.some(part => !part || part === "." || part === ".." || part.includes(":"))) {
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
    return new Error(errors[Number(match[1])] || "Broker returned an unknown error.");
  }
  if (/PIPE_UNAVAILABLE|PIPE_OPEN_FAILED/.test(message)) return new Error("Raya Broker service or named pipe is unavailable.");
  if (/timed out|TIMEOUT/i.test(message)) return new Error("Raya Broker request exceeded its 12-second deadline.");
  if (/INVALID|MISMATCH|LIMIT/.test(message)) return new Error("Raya Broker returned an invalid or inconsistent chunk response.");
  return new Error(`Raya Broker client failed (exit ${code ?? "unknown"}).`);
}

async function invokeClient(executable, args, pipe) {
  return new Promise((resolve, reject) => {
    const child = spawn(executable, args, { windowsHide: true, shell: false, stdio: ["ignore", "pipe", "pipe"], env: safeClientEnvironment(pipe) });
    const stdout = [];
    let stdoutBytes = 0;
    let stderr = "";
    let settled = false;
    let timedOut = false;
    const finish = (error, value) => {
      if (settled) return;
      settled = true;
      clearTimeout(timer);
      error ? reject(error) : resolve(value);
    };
    child.stdout.on("data", chunk => {
      stdoutBytes += chunk.length;
      if (stdoutBytes > 256 * 1024) {
        try { child.kill(); } catch {}
        finish(new Error("Raya Broker client exceeded the bounded response size."));
        return;
      }
      stdout.push(chunk);
    });
    child.stderr.on("data", chunk => { stderr = (stderr + chunk.toString("utf8")).slice(-MAX_STDERR_BYTES); });
    child.once("error", error => finish(new Error(`Raya Broker client could not start: ${error.message}`)));
    child.once("close", code => {
      if (timedOut) return finish(new Error("Raya Broker request exceeded its 12-second deadline."));
      if (code !== 0) return finish(brokerError(stderr, code));
      finish(null, Buffer.concat(stdout, stdoutBytes));
    });
    const timer = setTimeout(() => {
      timedOut = true;
      try { child.kill(); } catch {}
    }, BROKER_TIMEOUT_MS);
  });
}

export async function readFileChunkViaBroker({ input, offsetBytes, maxBytes, allowedRoots }) {
  if (!Number.isSafeInteger(offsetBytes) || offsetBytes < 0) throw new Error("offsetBytes must be a nonnegative safe integer.");
  if (!Number.isSafeInteger(maxBytes) || maxBytes < 1 || maxBytes > MAX_BROKER_CHUNK_BYTES) {
    throw new Error(`maxBytes must be between 1 and ${MAX_BROKER_CHUNK_BYTES}.`);
  }
  if (!Array.isArray(allowedRoots) || allowedRoots.length === 0) throw new Error("No Local MCP workspace roots are configured.");
  const { pipe, roots } = brokerConfiguration(allowedRoots);
  const relative = resolveRelativeBrokerPath(input, roots);
  const executable = process.env.RAYA_BROKER_CLIENT_EXE || CLIENT_EXE;
  const raw = await invokeClient(executable, [
    "--operation", "read_file_chunk", "--root", relative.rootId,
    "--path", relative.relativePath, "--offset", String(offsetBytes), "--length", String(maxBytes)
  ], pipe);
  if (raw.length < 16) throw new Error("Raya Broker returned a truncated chunk envelope.");
  const totalBytesBig = raw.readBigUInt64LE(0);
  const returnedOffsetBig = raw.readBigUInt64LE(8);
  if (totalBytesBig > BigInt(Number.MAX_SAFE_INTEGER) || returnedOffsetBig > BigInt(Number.MAX_SAFE_INTEGER)) {
    throw new Error("Raya Broker returned file metadata outside JavaScript's safe integer range.");
  }
  const totalBytes = Number(totalBytesBig);
  const returnedOffset = Number(returnedOffsetBig);
  const content = raw.subarray(16);
  if (returnedOffset !== offsetBytes || offsetBytes > totalBytes) throw new Error("Raya Broker returned a mismatched chunk offset or file size.");
  const expectedLength = Math.min(maxBytes, totalBytes - offsetBytes);
  if (content.length !== expectedLength) throw new Error("Raya Broker returned a chunk length inconsistent with the file size.");
  return {
    path: input,
    offsetBytes,
    nextOffsetBytes: offsetBytes + content.length,
    totalBytes,
    done: offsetBytes + content.length >= totalBytes,
    contentBase64: content.toString("base64")
  };
}

export function brokerModeEnabled() {
  return process.env.RAYA_BROKER_REQUIRED === "true" ||
    process.env.RAYA_BROKER_PIPE !== undefined ||
    process.env.RAYA_BROKER_ROOTS_JSON !== undefined;
}

export { MAX_BROKER_CHUNK_BYTES };
