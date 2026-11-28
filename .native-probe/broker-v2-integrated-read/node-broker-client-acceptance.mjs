import assert from "node:assert/strict";
import path from "node:path";
import { fileURLToPath } from "node:url";
import { Client } from "@modelcontextprotocol/sdk/client/index.js";
import { StdioClientTransport, getDefaultEnvironment } from "@modelcontextprotocol/sdk/client/stdio.js";
import { readFileChunkViaBroker } from "../../packages/raya-local-mcp/src/broker-client.mjs";

const root = "C:\\ProgramData\\RayaFsBrokerV2IntegratedRoot-20261128";
const file = path.join(root, "payload.txt");
process.env.RAYA_BROKER_PIPE = "\\\\.\\pipe\\RayaFsBrokerV2IntegratedPipe20261128";
process.env.RAYA_BROKER_ROOTS_JSON = JSON.stringify({ fixture: root });
process.env.RAYA_BROKER_CLIENT_EXE = fileURLToPath(new URL("../../packages/raya-local-mcp/native/broker-client/broker-client.exe", import.meta.url));
const expected = "Raya isolated Broker v2 pinned-root read-only fixture\n";

const first = await readFileChunkViaBroker({ input: file, offsetBytes: 7, maxBytes: 13, allowedRoots: [root] });
assert.equal(first.totalBytes, Buffer.byteLength(expected));
assert.equal(first.offsetBytes, 7);
assert.equal(first.nextOffsetBytes, 20);
assert.equal(first.done, false);
assert.equal(Buffer.from(first.contentBase64, "base64").toString("utf8"), expected.slice(7, 20));

const eof = await readFileChunkViaBroker({ input: file, offsetBytes: 40, maxBytes: 64, allowedRoots: [root] });
assert.equal(eof.totalBytes, Buffer.byteLength(expected));
assert.equal(eof.nextOffsetBytes, Buffer.byteLength(expected));
assert.equal(eof.done, true);
assert.equal(Buffer.from(eof.contentBase64, "base64").toString("utf8"), expected.slice(40));

const atEof = await readFileChunkViaBroker({ input: file, offsetBytes: expected.length, maxBytes: 1, allowedRoots: [root] });
assert.equal(atEof.totalBytes, Buffer.byteLength(expected));
assert.equal(atEof.nextOffsetBytes, expected.length);
assert.equal(atEof.done, true);
assert.equal(atEof.contentBase64, "");

await assert.rejects(() => readFileChunkViaBroker({ input: file, offsetBytes: expected.length + 1, maxBytes: 1, allowedRoots: [root] }), /Broker rejected the file-read request/);

const serverEntry = fileURLToPath(new URL("../../packages/raya-local-mcp/src/server.mjs", import.meta.url));
const transport = new StdioClientTransport({
  command: process.execPath,
  args: [serverEntry],
  env: {
    ...getDefaultEnvironment(),
    MCP_ALLOWED_ROOTS: root,
    RAYA_BROKER_REQUIRED: "true",
    RAYA_BROKER_PIPE: process.env.RAYA_BROKER_PIPE,
    RAYA_BROKER_ROOTS_JSON: process.env.RAYA_BROKER_ROOTS_JSON,
    RAYA_BROKER_CLIENT_EXE: process.env.RAYA_BROKER_CLIENT_EXE
  }
});
const client = new Client({ name: "raya-broker-chunk-acceptance", version: "0.1.0" });
try {
  await client.connect(transport);
  const result = await client.callTool({ name: "file_read_chunk", arguments: { path: file, offsetBytes: 7, maxBytes: 13 } });
  assert.notEqual(result.isError, true);
  const mcpPayload = JSON.parse(result.content?.[0]?.text || "{}");
  assert.equal(mcpPayload.totalBytes, Buffer.byteLength(expected));
  assert.equal(mcpPayload.nextOffsetBytes, 20);
  assert.equal(Buffer.from(mcpPayload.contentBase64, "base64").toString("utf8"), expected.slice(7, 20));
} finally {
  await client.close().catch(() => {});
}
await assert.rejects(() => readFileChunkViaBroker({
  input: path.join(root, "..", "outside.txt"), offsetBytes: 0, maxBytes: 10, allowedRoots: [root]
}), /outside the configured Broker root allowlist/);

console.log("PASS MCP tools/call -> Local MCP handler -> native Windows client -> authenticated Broker READ_FILE_CHUNK");
console.log("PASS Broker chunk envelope carries totalBytes and requested offset");
console.log("PASS bounded chunk and short final chunk semantics");
console.log("PASS EOF offset returns an empty completed chunk");
console.log("PASS offset beyond EOF rejected");
console.log("PASS path outside Broker roots rejected before IPC");
