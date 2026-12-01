import assert from "node:assert/strict";
import fs from "node:fs";
import path from "node:path";
import { randomUUID } from "node:crypto";
import { fileURLToPath } from "node:url";
import { registerAdvancedTools } from "../../packages/raya-local-mcp/src/advanced-tools.mjs";
import { workspaceListViaBroker } from "../../packages/raya-local-mcp/src/workspace-tools.mjs";
import { activeUploads, writeBrokerUploadChunk } from "../../packages/raya-local-mcp/src/broker-upload-manager.mjs";
import { writeFileViaBroker, createDirectoryViaBroker, moveFileViaBroker, readFileChunkViaBroker, readFileTailViaBroker, listDirectoryViaBroker, readMultipleFilesViaBroker, getFileInfoViaBroker } from "../../packages/raya-local-mcp/src/broker-client.mjs";

const mode = process.argv[2];
assert.ok(["file_write", "file_write_chunk", "search_filename", "search_content", "workspace_list", "create_directory", "move_file", "snapshot", "read_tail", "get_file_info", "list_directory", "read_multiple_files", "create_snapshot"].includes(mode), "unsupported mode");
const root = "C:\\ProgramData\\RayaFsBrokerV2IntegratedRoot-20261128";
process.env.RAYA_BROKER_PIPE = "\\\\.\\pipe\\RayaFsBrokerV2IntegratedPipe20261128";
process.env.RAYA_BROKER_ROOTS_JSON = JSON.stringify({ fixture: root });
process.env.RAYA_BROKER_CLIENT_EXE = fileURLToPath(new URL(
  "../../packages/raya-local-mcp/native/broker-client/broker-client.exe",
  import.meta.url
));

const started = Date.now();
let outcome;
let committedPath;
let committedContent;
let committedDirectory;
let movedSource;
if (mode === "workspace_list") {
  const id = randomUUID();
  const contextDirectory = path.join(root, "disconnect-context-list_directory-" + id);
  fs.mkdirSync(contextDirectory);
  fs.writeFileSync(path.join(contextDirectory, "payload.txt"), "workspace-list-stop-" + id, "utf8");
  outcome = await workspaceListViaBroker({ input: contextDirectory, roots: [root] })
    .then(value => ({ value }), error => ({ error }));
} else if (mode === "search_filename" || mode === "search_content") {
  const id = randomUUID();
  const operation = "list_directory";
  const contextDirectory = path.join(root, "disconnect-context-" + operation + "-" + id);
  fs.mkdirSync(contextDirectory);
  fs.writeFileSync(path.join(contextDirectory, "payload.txt"),
    "search-stop-payload-" + id + "\nsecond line\n", "utf8");
  const handlers = Object.create(null);
  const server = { tool(name, description, schema, handler) { handlers[name] = handler; } };
  registerAdvancedTools(server, { ROOTS: [root] });
  const handler = handlers.start_search;
  assert.equal(typeof handler, "function", "start_search tool handler must be registered");
  const modeName = mode === "search_filename" ? "filename" : "content";
  outcome = await handler({
    roots: [contextDirectory], pattern: modeName === "filename" ? "payload" : "search-stop-payload",
    mode: modeName, regex: false, maxResults: 50, maxDepth: 4,
    includeHidden: false, extensions: []
  }, {}).then(value => ({ value }), error => ({ error }));
} else if (mode === "file_write") {
  committedPath = path.join(root, "disconnect-write-" + randomUUID() + ".txt");
  committedContent = "service-stop-committed-write-" + randomUUID();
  outcome = await writeFileViaBroker({
    input: committedPath, content: committedContent, allowedRoots: [root]
  }).then(value => ({ value }), error => ({ error }));
} else if (mode === "file_write_chunk") {
  committedPath = path.join(root, "disconnect-chunk-" + randomUUID() + ".txt");
  committedContent = "service-stop-committed-chunk-" + randomUUID();
  outcome = await writeBrokerUploadChunk({
    target: committedPath, uploadId: randomUUID(), content: committedContent,
    offsetBytes: 0, totalBytes: Buffer.byteLength(committedContent, "utf8"),
    sessionId: "service-stop-upload-" + randomUUID(), allowedRoots: [root]
  }).then(value => ({ value }), error => ({ error }));
} else if (mode === "create_directory") {
  committedDirectory = path.join(root, "disconnect-create-" + randomUUID(), "nested", "leaf");
  outcome = await createDirectoryViaBroker({
    input: committedDirectory, recursive: true, allowedRoots: [root]
  }).then(value => ({ value }), error => ({ error }));
} else if (mode === "move_file") {
  movedSource = path.join(root, "disconnect-move-source-" + randomUUID() + ".txt");
  committedPath = path.join(root, "disconnect-move-destination-" + randomUUID() + ".txt");
  committedContent = "service-stop-committed-move-" + randomUUID();
  fs.writeFileSync(movedSource, committedContent, "utf8");
  outcome = await moveFileViaBroker({
    source: movedSource, destination: committedPath, allowedRoots: [root]
  }).then(value => ({ value }), error => ({ error }));
} else if (mode === "snapshot") {
  outcome = await readFileChunkViaBroker({
    input: path.join(root, "payload.txt"), offsetBytes: 0, maxBytes: 65535,
    allowedRoots: [root], sessionId: "service-stop-snapshot-" + randomUUID()
  }).then(value => ({ value }), error => ({ error }));
} else {
  const id = randomUUID();
  const contextDirectory = path.join(root, "disconnect-context-" + mode + "-" + id);
  fs.mkdirSync(contextDirectory);
  const contextFile = path.join(contextDirectory, "payload.txt");
  fs.writeFileSync(contextFile, "context-stop-payload-" + id + "\nsecond line\n", "utf8");
  if (mode === "read_tail") {
    outcome = await readFileTailViaBroker({
      input: contextFile, lines: 2, allowedRoots: [root]
    }).then(value => ({ value }), error => ({ error }));
  } else if (mode === "get_file_info") {
    outcome = await getFileInfoViaBroker({
      input: contextFile, allowedRoots: [root]
    }).then(value => ({ value }), error => ({ error }));
  } else if (mode === "list_directory") {
    outcome = await listDirectoryViaBroker({
      input: contextDirectory, maxEntries: 20, allowedRoots: [root]
    }).then(value => ({ value }), error => ({ error }));
  } else if (mode === "read_multiple_files") {
    outcome = await readMultipleFilesViaBroker({
      inputs: [contextFile], allowedRoots: [root]
    }).then(value => ({ value }), error => ({ error }));
  } else {
    outcome = await readFileChunkViaBroker({
      input: contextFile, offsetBytes: 0, maxBytes: 65535,
      allowedRoots: [root], sessionId: "service-stop-create-snapshot-" + id
    }).then(value => ({ value }), error => ({ error }));
  }
}
const elapsedMs = Date.now() - started;
const structuredError = outcome.value?.isError === true &&
  typeof outcome.value?.structuredContent?.error?.code === "string";
assert.ok(outcome.error || structuredError,
  "the in-flight request must return a rejected promise or an MCP structured error after SCM stop");
assert.ok(elapsedMs < (mode === "snapshot" ? 1500 : 3000),
  "request must settle promptly from the service stop event; elapsedMs=" + elapsedMs + "; error=" + outcome.error);
if (mode === "file_write" || mode === "file_write_chunk") {
  if (mode === "file_write_chunk") assert.equal(activeUploads.size, 0, "upload manager must release the completed/failed session");
  assert.equal(fs.readFileSync(committedPath, "utf8"), committedContent,
    "the committed file must remain visible after its response is interrupted");
  const entries = fs.readdirSync(path.dirname(committedPath));
  assert.equal(entries.some(name => name.startsWith(".raya-") && name.endsWith(".tmp") && /^[0-9a-f]{32}$/i.test(name.slice(6, -4))), false,
    "no mutation staging temp may remain after the service-stop request");
} else if (mode === "create_directory") {
  assert.equal(fs.statSync(committedDirectory).isDirectory(), true,
    "the committed directory tree must remain visible after its response is interrupted");
} else if (mode === "move_file") {
  assert.equal(fs.existsSync(movedSource), false, "the move source must remain absent after commit");
  assert.equal(fs.readFileSync(committedPath, "utf8"), committedContent,
    "the moved destination must remain visible after its response is interrupted");
}
console.log("PASS Broker SCM stop interrupts active " + mode + " response; request settled in " + elapsedMs + "ms");
console.log("BROKER_SERVICE_STOP_" + mode.toUpperCase() + "_ACCEPTANCE_PASS");