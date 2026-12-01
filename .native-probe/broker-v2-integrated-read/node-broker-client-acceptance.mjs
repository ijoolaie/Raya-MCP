import assert from "node:assert/strict";
import fs from "node:fs/promises";
import path from "node:path";
import { randomUUID } from "node:crypto";
import { fileURLToPath } from "node:url";
import { Client } from "@modelcontextprotocol/sdk/client/index.js";
import { StdioClientTransport, getDefaultEnvironment } from "@modelcontextprotocol/sdk/client/stdio.js";
import { readFileChunkViaBroker, readFileTailViaBroker, getFileInfoViaBroker, listDirectoryViaBroker, readMultipleFilesViaBroker, writeFileViaBroker, createDirectoryViaBroker, moveFileViaBroker } from "../../packages/raya-local-mcp/src/broker-client.mjs";

const root = "C:\\ProgramData\\RayaFsBrokerV2IntegratedRoot-20261128";
const file = path.join(root, "payload.txt");
process.env.RAYA_BROKER_PIPE = "\\\\.\\pipe\\RayaFsBrokerV2IntegratedPipe20261128";
process.env.RAYA_BROKER_ROOTS_JSON = JSON.stringify({ fixture: root });
process.env.RAYA_BROKER_CLIENT_EXE = fileURLToPath(new URL("../../packages/raya-local-mcp/native/broker-client/broker-client.exe", import.meta.url));
const expected = "Raya isolated Broker v2 pinned-root read-only fixture\n";

await assert.rejects(() => readFileChunkViaBroker({
  input: path.join(root, ".raya-" + "a".repeat(32) + ".tmp"),
  offsetBytes: 0, maxBytes: 1, allowedRoots: [root]
}));

const first = await readFileChunkViaBroker({
  input: file, offsetBytes: 7, maxBytes: 13, allowedRoots: [root], sessionId: "direct-acceptance"
});
assert.equal(first.totalBytes, Buffer.byteLength(expected));
assert.equal(first.offsetBytes, 7);
assert.equal(first.nextOffsetBytes, 20);
assert.equal(first.done, false);
assert.equal(first.snapshot, true);
assert.match(first.snapshotId, /^[0-9a-f-]{36}$/i);
assert.equal(Buffer.from(first.contentBase64, "base64").toString("utf8"), expected.slice(7, 20));

const mutated = "Raya Broker snapshot source changed after the first chunk.\\n";
await fs.writeFile(file, mutated, "utf8");
assert.equal(await fs.readFile(file, "utf8"), mutated);

await assert.rejects(() => readFileChunkViaBroker({
  input: file, offsetBytes: 20, maxBytes: 13, allowedRoots: [root],
  sessionId: "different-session", snapshotId: first.snapshotId
}), /unknown, expired, or belongs to another MCP session/);
await assert.rejects(() => readFileChunkViaBroker({
  input: path.join(root, "other.txt"), offsetBytes: 20, maxBytes: 13,
  allowedRoots: [root], sessionId: "direct-acceptance", snapshotId: first.snapshotId
}), /snapshotId is bound to a different file path/);

const second = await readFileChunkViaBroker({
  input: file, offsetBytes: 20, maxBytes: 13, allowedRoots: [root],
  sessionId: "direct-acceptance", snapshotId: first.snapshotId
});
assert.equal(second.totalBytes, Buffer.byteLength(expected));
assert.equal(second.nextOffsetBytes, 33);
assert.equal(second.done, false);
assert.equal(second.snapshotId, first.snapshotId);
assert.equal(Buffer.from(second.contentBase64, "base64").toString("utf8"), expected.slice(20, 33));

const final = await readFileChunkViaBroker({
  input: file, offsetBytes: 33, maxBytes: 64, allowedRoots: [root],
  sessionId: "direct-acceptance", snapshotId: first.snapshotId
});
assert.equal(final.totalBytes, Buffer.byteLength(expected));
assert.equal(final.nextOffsetBytes, Buffer.byteLength(expected));
assert.equal(final.done, true);
assert.equal(final.snapshot, true);
assert.equal(final.snapshotId, undefined);
assert.equal(Buffer.from(final.contentBase64, "base64").toString("utf8"), expected.slice(33));
await fs.writeFile(file, expected, "utf8");

const atEof = await readFileChunkViaBroker({
  input: file, offsetBytes: expected.length, maxBytes: 1,
  allowedRoots: [root], sessionId: "direct-acceptance"
});
assert.equal(atEof.totalBytes, Buffer.byteLength(expected));
assert.equal(atEof.nextOffsetBytes, expected.length);
assert.equal(atEof.done, true);
assert.equal(atEof.contentBase64, "");

await assert.rejects(() => readFileChunkViaBroker({
  input: file, offsetBytes: expected.length + 1, maxBytes: 1,
  allowedRoots: [root], sessionId: "direct-acceptance"
}), /Broker rejected the file-read request/);

const smallTailFixture = "first line\r\nsecond line\r\nthird line\n";
await fs.writeFile(file, smallTailFixture, "utf8");
console.error("STAGE direct small read_file_tail");
  const smallTail = await readFileTailViaBroker({ input: file, lines: 2, allowedRoots: [root] });
assert.equal(smallTail.totalBytes, Buffer.byteLength(smallTailFixture));
assert.equal(smallTail.truncatedAtStart, false);
assert.equal(smallTail.tail, "second line\nthird line");

const emptyTailFile = path.join(root, "tail-empty.txt");
await fs.writeFile(emptyTailFile, Buffer.alloc(0));
const emptyTail = await readFileTailViaBroker({ input: emptyTailFile, lines: 5, allowedRoots: [root] });
assert.equal(emptyTail.totalBytes, 0);
assert.equal(emptyTail.truncatedAtStart, false);
assert.equal(emptyTail.tail, "");

const tailBoundaryFile = path.join(root, "tail-boundary.txt");
const tailBoundaryBytes = 256 * 1024 - 16;
await fs.writeFile(tailBoundaryFile, Buffer.alloc(tailBoundaryBytes, 0x78));
const exactBoundaryTail = await readFileTailViaBroker({ input: tailBoundaryFile, lines: 1, allowedRoots: [root] });
assert.equal(exactBoundaryTail.totalBytes, tailBoundaryBytes);
assert.equal(exactBoundaryTail.truncatedAtStart, false);
assert.equal(exactBoundaryTail.tail.length, tailBoundaryBytes);
assert.equal(exactBoundaryTail.tail, "x".repeat(tailBoundaryBytes));
await fs.writeFile(tailBoundaryFile, Buffer.alloc(tailBoundaryBytes + 1, 0x79));
const beyondBoundaryTail = await readFileTailViaBroker({ input: tailBoundaryFile, lines: 1, allowedRoots: [root] });
assert.equal(beyondBoundaryTail.totalBytes, tailBoundaryBytes + 1);
assert.equal(beyondBoundaryTail.truncatedAtStart, true);
assert.equal(beyondBoundaryTail.tail.length, tailBoundaryBytes);
assert.equal(beyondBoundaryTail.tail, "y".repeat(tailBoundaryBytes));

const tailLimit = 256 * 1024 - 16;
const tailEnding = Buffer.from("middle\nlast-one\nlast-two\n", "utf8");
const tailAfterEmoji = Buffer.concat([Buffer.alloc(tailLimit - 3 - tailEnding.length, 0x78), tailEnding]);
const largeTailFixture = Buffer.concat([Buffer.from("prefix", "utf8"), Buffer.from([0xf0, 0x9f, 0x99, 0x82]), tailAfterEmoji]);
assert.equal(largeTailFixture.length - tailLimit, Buffer.byteLength("prefix") + 1);
await fs.writeFile(file, largeTailFixture);
console.error("STAGE direct large read_file_tail");
  const largeTail = await readFileTailViaBroker({ input: file, lines: 2, allowedRoots: [root] });
assert.equal(largeTail.totalBytes, largeTailFixture.length);
assert.equal(largeTail.truncatedAtStart, true);
assert.equal(largeTail.tail, "last-one\nlast-two");
assert.equal(largeTail.tail.includes("\ufffd"), false);
await fs.writeFile(file, expected, "utf8");
console.error("STAGE direct get_file_info");
  const metadata = await getFileInfoViaBroker({ input: file, allowedRoots: [root] });
assert.equal(metadata.type, "file");
assert.equal(metadata.sizeBytes, Buffer.byteLength(expected));
assert.equal(metadata.linkCount, 1);
assert.equal(metadata.reparsePoint, false);
assert.equal(metadata.deletePending, false);
const directoryFixture = path.join(root, "dir-test");
const nestedFixture = path.join(directoryFixture, "nested");
await fs.mkdir(nestedFixture, { recursive: true });
await fs.writeFile(path.join(nestedFixture, "deep.txt"), "utf8-search-hit \u03a9\u{1F642}\n", "utf8");
await fs.writeFile(path.join(directoryFixture, ".hidden-only.txt"), "hidden-only-hit\n", "utf8");
await fs.writeFile(path.join(directoryFixture, "extension-only.log"), "extension-only-hit\n", "utf8");
const batchEmptyFile = path.join(root, "batch-empty.txt");
const oversizedSearchFile = path.join(root, "search-oversized.txt");
await fs.writeFile(oversizedSearchFile, Buffer.concat([
  Buffer.alloc(300 * 1024, 0x78),
  Buffer.from("\noversized-search-hit\n", "utf8")
]));
await fs.writeFile(batchEmptyFile, Buffer.alloc(0));

const directoryMetadata = await getFileInfoViaBroker({ input: nestedFixture, allowedRoots: [root] });
assert.equal(directoryMetadata.type, "directory");
assert.equal(directoryMetadata.reparsePoint, false);
const reparseMetadata = await getFileInfoViaBroker({
  input: path.join(directoryFixture, "reparse-link"), allowedRoots: [root]
});
assert.equal(reparseMetadata.type, "reparse_point");
assert.equal(reparseMetadata.reparsePoint, true);
assert.equal(reparseMetadata.symlink, true);

console.error("STAGE direct list_directory root");
  const rootListing = await listDirectoryViaBroker({ input: root, maxEntries: 20, allowedRoots: [root] });
assert.equal(rootListing.entries.some(entry => entry.name === "payload.txt" && entry.type === "file"), true);
assert.equal(rootListing.truncated, false);
const nestedListing = await listDirectoryViaBroker({ input: directoryFixture, maxEntries: 20, allowedRoots: [root] });
assert.equal(nestedListing.entries.some(entry => entry.name === "nested" && entry.isDirectory), true);
assert.equal(nestedListing.entries.some(entry => entry.name === ".hidden-only.txt" && entry.hidden), true);
assert.equal(nestedListing.entries.some(entry => entry.name === "reparse-link" && entry.reparsePoint), true);
const limitedDirectoryPage = await listDirectoryViaBroker({ input: directoryFixture, maxEntries: 1, allowedRoots: [root] });
assert.equal(limitedDirectoryPage.entries.length, 1);
assert.equal(limitedDirectoryPage.truncated, true);

const liveDirectoryFixture = path.join(root, "live-enumeration-" + randomUUID());
await fs.mkdir(liveDirectoryFixture);
let liveMutationPromise;
try {
  for (let i = 0; i < 1100; i++) {
    await fs.writeFile(path.join(liveDirectoryFixture, "item-" + String(i).padStart(4, "0") + ".txt"),
      "live-enumeration-" + i, "utf8");
  }
  liveMutationPromise = (async () => {
    for (let iteration = 0; iteration < 240; iteration++) {
      const index = iteration % 1100;
      const source = path.join(liveDirectoryFixture,
        "item-" + String(index).padStart(4, "0") + ".txt");
      const renamed = path.join(liveDirectoryFixture, "renamed-" + iteration + ".txt");
      try {
        await fs.rename(source, renamed);
        if ((iteration & 1) === 0) await fs.rename(renamed, source);
        else await fs.unlink(renamed);
      } catch (error) {
        if (error?.code !== "ENOENT" && error?.code !== "EEXIST") throw error;
      }
      const transient = path.join(liveDirectoryFixture, "transient-" + iteration + ".tmp");
      await fs.writeFile(transient, "x", "utf8");
      await fs.unlink(transient).catch(error => {
        if (error?.code !== "ENOENT") throw error;
      });
      await new Promise(resolve => setTimeout(resolve, 1));
    }
  })();
  await new Promise(resolve => setTimeout(resolve, 5));
  console.error("STAGE bounded live enumeration under concurrent create/delete/rename");
  for (let iteration = 0; iteration < 12; iteration++) {
    const started = Date.now();
    const page = await listDirectoryViaBroker({
      input: liveDirectoryFixture, maxEntries: 2000, allowedRoots: [root]
    });
    assert.ok(page.entries.length <= 2000);
    assert.equal(page.count, page.entries.length);
    assert.equal(typeof page.truncated, "boolean");
    for (const entry of page.entries) {
      assert.equal(typeof entry.name, "string");
      assert.ok(entry.name.length > 0 && entry.name.length <= 255);
      assert.notEqual(entry.name, ".");
      assert.notEqual(entry.name, "..");
      assert.equal(entry.name.includes("\\"), false);
      assert.equal(entry.name.includes("/"), false);
    }
    assert.ok(Date.now() - started < 5000, "live enumeration must remain bounded");
  }
  await liveMutationPromise;
  console.log("PASS bounded live enumeration under concurrent create/delete/rename; no snapshot consistency is promised");
} finally {
  if (liveMutationPromise) await liveMutationPromise.catch(() => {});
  await fs.rm(liveDirectoryFixture, { recursive: true, force: true });
}

const batchSecondFile = path.join(root, "batch-second.txt");
const batchMissingFile = path.join(root, "batch-missing.txt");
const batchSecondContent = "second file: UTF-8 \u03b2eta \u{1F642}\n";
await fs.writeFile(batchSecondFile, batchSecondContent, "utf8");
console.error("STAGE direct read_multiple_files basic");
  const batch = await readMultipleFilesViaBroker({
  inputs: [file, batchMissingFile, batchSecondFile, batchEmptyFile], allowedRoots: [root]
});
assert.equal(batch.files.length, 4);
assert.equal(batch.files[0].content, expected);
assert.match(batch.files[1].error, /not found/i);
assert.equal(batch.files[2].content, batchSecondContent);
assert.equal(batch.files[3].sizeBytes, 0);
assert.equal(batch.files[3].content, "");
assert.equal(batch.totalBytes, Buffer.byteLength(expected) + Buffer.byteLength(batchSecondContent));
await assert.rejects(() => readMultipleFilesViaBroker({
  inputs: [file, path.join("C:\\ProgramData\\RayaFsBrokerV2IntegratedRoot2-20261128", "payload.txt")],
  allowedRoots: [root, "C:\\ProgramData\\RayaFsBrokerV2IntegratedRoot2-20261128"]
}), /outside the configured Broker root allowlist/i);

const aggregateFiles = Array.from({ length: 5 }, (_, i) => path.join(root, `batch-limit-${i}.bin`));
const aggregateContent = Buffer.alloc(256 * 1024, 0x61);
await Promise.all(aggregateFiles.map(filePath => fs.writeFile(filePath, aggregateContent)));
console.error("STAGE direct read_multiple_files aggregate");
  const aggregateBatch = await readMultipleFilesViaBroker({ inputs: aggregateFiles, allowedRoots: [root] });
assert.equal(aggregateBatch.files.length, 5);
assert.equal(aggregateBatch.files.slice(0, 4).every(item => item.sizeBytes === aggregateContent.length), true);
assert.match(aggregateBatch.files[4].error, /resource limit/i);
assert.equal(aggregateBatch.totalBytes, 4 * aggregateContent.length);
await Promise.all(aggregateFiles.map(filePath => fs.rm(filePath, { force: true })));
aggregateContent.fill(0);

const oversizedFile = path.join(root, "batch-oversized.bin");
await fs.writeFile(oversizedFile, Buffer.alloc(300 * 1024, 0x62));
console.error("STAGE direct read_multiple_files oversized");
  const oversizedBatch = await readMultipleFilesViaBroker({ inputs: [oversizedFile], allowedRoots: [root] });
assert.match(oversizedBatch.files[0].error, /resource limit/i);
assert.equal(oversizedBatch.totalBytes, 0);
await fs.rm(oversizedFile, { force: true });
await assert.rejects(() => readMultipleFilesViaBroker({
  inputs: Array.from({ length: 21 }, () => file), allowedRoots: [root]
}), /between 1 and 20/);

console.error("STAGE mutation create_directory first");
const mutationRoot = path.join(root, "broker-mutation-acceptance");
const createdMutationRoot = await createDirectoryViaBroker({
  input: mutationRoot, recursive: true, allowedRoots: [root]
});
assert.equal(createdMutationRoot.createdCount, 1);
assert.equal(createdMutationRoot.existingCount, 0);
const existingMutationRoot = await createDirectoryViaBroker({
  input: mutationRoot, recursive: true, allowedRoots: [root]
});
assert.equal(existingMutationRoot.createdCount, 0);
assert.equal(existingMutationRoot.existingCount, 1);

const mutationTarget = path.join(mutationRoot, "nested", "created-utf8.txt");
const mutationText = "Broker atomic write: UTF-8 ÃƒÆ’Ã†â€™Ãƒâ€¦Ã‚Â½ÃƒÆ’Ã¢â‚¬Å¡Ãƒâ€šÃ‚Â©ÃƒÆ’Ã†â€™Ãƒâ€šÃ‚Â°ÃƒÆ’Ã¢â‚¬Â¦Ãƒâ€šÃ‚Â¸ÃƒÆ’Ã‚Â¢ÃƒÂ¢Ã¢â€šÂ¬Ã…Â¾Ãƒâ€šÃ‚Â¢ÃƒÆ’Ã‚Â¢ÃƒÂ¢Ã¢â‚¬Å¡Ã‚Â¬Ãƒâ€¦Ã‚Â¡\n";
console.error("STAGE mutation file_write first atomic publish");
const mutationWrite = await writeFileViaBroker({
  input: mutationTarget, content: mutationText, allowedRoots: [root]
});
assert.equal(mutationWrite.bytes, Buffer.byteLength(mutationText));
assert.equal(mutationWrite.overwritten, false);
assert.equal(mutationWrite.createdParentDirectories, 1);
assert.equal(await fs.readFile(mutationTarget, "utf8"), mutationText);
await assert.rejects(() => writeFileViaBroker({
  input: mutationTarget, content: "must-not-overwrite", allowedRoots: [root]
}));
await assert.rejects(() => writeFileViaBroker({
  input: mutationTarget, content: "must-not-overwrite", overwrite: true, allowedRoots: [root]
}), /overwrite is not supported/i);

const moveDirectory = path.join(mutationRoot, "move-destination");
await createDirectoryViaBroker({ input: moveDirectory, recursive: true, allowedRoots: [root] });
const movedTarget = path.join(moveDirectory, "moved.txt");
console.error("STAGE mutation move_file first rename");
const moved = await moveFileViaBroker({
  source: mutationTarget, destination: movedTarget, allowedRoots: [root]
});
assert.equal(moved.committed, true);
assert.equal(await fs.readFile(movedTarget, "utf8"), mutationText);
await assert.rejects(() => fs.stat(mutationTarget), { code: "ENOENT" });
console.error("STAGE mutation move_file conflict setup");
const moveConflictSource = path.join(mutationRoot, "move-conflict-source.txt");
const moveConflictDestination = path.join(mutationRoot, "move-conflict-destination.txt");
await writeFileViaBroker({ input: moveConflictSource, content: "source", allowedRoots: [root] });
await writeFileViaBroker({ input: moveConflictDestination, content: "destination", allowedRoots: [root] });
await assert.rejects(() => moveFileViaBroker({
  source: moveConflictSource, destination: moveConflictDestination, allowedRoots: [root]
}));
assert.equal(await fs.readFile(moveConflictSource, "utf8"), "source");
assert.equal(await fs.readFile(moveConflictDestination, "utf8"), "destination");
await assert.rejects(() => moveFileViaBroker({
  source: movedTarget,
  destination: path.join("C:\\ProgramData\\RayaFsBrokerV2IntegratedRoot2-20261128", "outside.txt"),
  allowedRoots: [root, "C:\\ProgramData\\RayaFsBrokerV2IntegratedRoot2-20261128"]
}), /same configured workspace root|outside the configured Broker root allowlist/i);

console.error("STAGE mutation create_directory nonrecursive failure");
const nonRecursiveMissing = path.join(mutationRoot, "nonrecursive-parent", "child");
await assert.rejects(() => createDirectoryViaBroker({
  input: nonRecursiveMissing, recursive: false, allowedRoots: [root]
}));
await assert.rejects(() => fs.stat(path.dirname(nonRecursiveMissing)), { code: "ENOENT" });

console.error("STAGE mutation file_write empty file");
const emptyWritePath = path.join(mutationRoot, "empty.txt");
const emptyWrite = await writeFileViaBroker({
  input: emptyWritePath, content: "", allowedRoots: [root]
});
assert.equal(emptyWrite.bytes, 0);
assert.equal((await fs.stat(emptyWritePath)).size, 0);

console.error("STAGE mutation file_write maximum payload");
const maxWritePath = path.join(mutationRoot, "max-256k.txt");
const maxWriteContent = "m".repeat(256 * 1024);
const maxWrite = await writeFileViaBroker({
  input: maxWritePath, content: maxWriteContent, allowedRoots: [root]
});
assert.equal(maxWrite.bytes, 256 * 1024);
assert.equal((await fs.stat(maxWritePath)).size, 256 * 1024);
await fs.rm(maxWritePath);
await assert.rejects(() => writeFileViaBroker({
  input: path.join(mutationRoot, "over-limit.txt"),
  content: "x".repeat(256 * 1024 + 1), allowedRoots: [root]
}), /larger than 256 KiB/i);

console.error("STAGE mutation hardlink rejection");
const hardlinkSource = path.join(mutationRoot, "hardlink-source.txt");
const hardlinkAlias = path.join(mutationRoot, "hardlink-alias.txt");
await writeFileViaBroker({ input: hardlinkSource, content: "linked", allowedRoots: [root] });
await fs.link(hardlinkSource, hardlinkAlias);
await assert.rejects(() => moveFileViaBroker({
  source: hardlinkSource,
  destination: path.join(mutationRoot, "hardlink-moved.txt"),
  allowedRoots: [root]
}), /denied|internal/i);
assert.equal(await fs.readFile(hardlinkSource, "utf8"), "linked");
assert.equal(await fs.readFile(hardlinkAlias, "utf8"), "linked");
await fs.rm(hardlinkAlias);
await fs.rm(hardlinkSource);

console.error("STAGE mutation concurrent exclusive write race");
const raceTarget = path.join(mutationRoot, "single-winner.txt");
const writeRace = await Promise.allSettled(Array.from({ length: 8 }, (_, index) =>
  writeFileViaBroker({ input: raceTarget, content: "winner-" + index, allowedRoots: [root] })
));
assert.equal(writeRace.filter(item => item.status === "fulfilled").length, 1);
assert.equal(writeRace.filter(item => item.status === "rejected").length, 7);
assert.match(await fs.readFile(raceTarget, "utf8"), /^winner-[0-7]$/);

console.error("STAGE mutation concurrent recursive directory race");
const directoryRace = path.join(mutationRoot, "directory-race", "nested");
const directoryRaceResults = await Promise.all(Array.from({ length: 6 }, () =>
  createDirectoryViaBroker({ input: directoryRace, recursive: true, allowedRoots: [root] })
));
assert.equal(directoryRaceResults.reduce((sum, item) => sum + item.createdCount, 0), 2);
assert.equal(directoryRaceResults.every(item => item.createdCount + item.existingCount === 3), true);
assert.equal(directoryRaceResults.reduce((sum, item) => sum + item.existingCount, 0), 16);

console.error("STAGE mutation reparse traversal rejection");
const reparseMutationTarget = path.join(directoryFixture, "reparse-link", "must-not-create");
await assert.rejects(() => createDirectoryViaBroker({
  input: reparseMutationTarget, recursive: true, allowedRoots: [root]
}));
await assert.rejects(() => writeFileViaBroker({
  input: path.join(directoryFixture, "reparse-link", "escape.txt"),
  content: "must-not-escape", allowedRoots: [root]
}));
assert.equal(await fs.stat(path.join(
  "C:\\ProgramData\\RayaFsBrokerV2IntegratedRoot2-20261128",
  "search-reparse-target", "marker.txt"
)).then(() => true), true);
await fs.rm(mutationRoot, { recursive: true, force: true });
console.error("PASS Broker atomic file_write, create_directory and move_file acceptance");

console.error("STAGE MCP STDIO initialization");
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
    RAYA_BROKER_CLIENT_EXE: process.env.RAYA_BROKER_CLIENT_EXE,
     NODE_ENV: "test",
     RAYA_UPLOAD_TTL_MS: "1000",
     RAYA_UPLOAD_REAPER_INTERVAL_MS: "1000"
  }
});
const client = new Client({ name: "raya-broker-chunk-acceptance", version: "0.1.0" });
try {
  await client.connect(transport);
  const uploadRoot = path.join(root, "mcp-mutation-acceptance");
  await fs.mkdir(uploadRoot, { recursive: true });

  const overChunk = await client.callTool({
    name: "file_write_chunk",
    arguments: { path: path.join(uploadRoot, "over-chunk.txt"), uploadId: randomUUID(), content: "x".repeat(204801), offsetBytes: 0, totalBytes: 204801 }
  });
  assert.equal(overChunk.isError, true);
  const overTotal = await client.callTool({
    name: "file_write_chunk",
    arguments: { path: path.join(uploadRoot, "over-total.txt"), uploadId: randomUUID(), content: "x", offsetBytes: 0, totalBytes: 32 * 1024 * 1024 + 1 }
  });
  assert.equal(overTotal.isError, true);

  const bindingUploadId = randomUUID();
  const bindingUploadPath = path.join(uploadRoot, "upload-binding.txt");
  const bindingFirst = await client.callTool({
    name: "file_write_chunk",
    arguments: { path: bindingUploadPath, uploadId: bindingUploadId, content: "a", offsetBytes: 0, totalBytes: 2 }
  });
  assert.notEqual(bindingFirst.isError, true);
  const changedBinding = await client.callTool({
    name: "file_write_chunk",
    arguments: { path: path.join(uploadRoot, "upload-other-target.txt"), uploadId: bindingUploadId, content: "b", offsetBytes: 1, totalBytes: 2 }
  });
  assert.equal(changedBinding.isError, true);
  const bindingFinal = await client.callTool({
    name: "file_write_chunk",
    arguments: { path: bindingUploadPath, uploadId: bindingUploadId, content: "b", offsetBytes: 1, totalBytes: 2 }
  });
  if (bindingFinal.isError === true) console.error("DEBUG bindingFinal response", JSON.stringify(bindingFinal));
  assert.notEqual(bindingFinal.isError, true);
  assert.equal(await fs.readFile(bindingUploadPath, "utf8"), "ab");

  const concurrentUploadId = randomUUID();
  const concurrentUploadPath = path.join(uploadRoot, "upload-concurrent.txt");
  const concurrentCalls = await Promise.all([
    client.callTool({ name: "file_write_chunk", arguments: { path: concurrentUploadPath, uploadId: concurrentUploadId, content: "a", offsetBytes: 0, totalBytes: 2 } }),
    client.callTool({ name: "file_write_chunk", arguments: { path: concurrentUploadPath, uploadId: concurrentUploadId, content: "a", offsetBytes: 0, totalBytes: 2 } })
  ]);
  assert.equal(concurrentCalls.filter(result => result.isError !== true).length, 1);
  assert.equal(concurrentCalls.filter(result => result.isError === true).length, 1);
  const concurrentFinal = await client.callTool({
    name: "file_write_chunk",
    arguments: { path: concurrentUploadPath, uploadId: concurrentUploadId, content: "b", offsetBytes: 1, totalBytes: 2 }
  });
  assert.notEqual(concurrentFinal.isError, true);
  assert.equal(await fs.readFile(concurrentUploadPath, "utf8"), "ab");

  const existingUploadPath = path.join(uploadRoot, "upload-existing.txt");
  await fs.writeFile(existingUploadPath, "original", "utf8");
  const existingUploadId = randomUUID();
  const existingFirst = await client.callTool({
    name: "file_write_chunk",
    arguments: { path: existingUploadPath, uploadId: existingUploadId, content: "a", offsetBytes: 0, totalBytes: 2 }
  });
  assert.notEqual(existingFirst.isError, true);
  const existingFinal = await client.callTool({
    name: "file_write_chunk",
    arguments: { path: existingUploadPath, uploadId: existingUploadId, content: "b", offsetBytes: 1, totalBytes: 2 }
  });
  assert.equal(existingFinal.isError, true);
  assert.equal(await fs.readFile(existingUploadPath, "utf8"), "original");

  const abortUploadId = randomUUID();
  const abortUploadPath = path.join(uploadRoot, "upload-abort-must-not-exist.txt");
  const abortChunk = await client.callTool({
    name: "file_write_chunk",
    arguments: { path: abortUploadPath, uploadId: abortUploadId, content: "partial", offsetBytes: 0, totalBytes: 14 }
  });
  assert.notEqual(abortChunk.isError, true);
  assert.equal(JSON.parse(abortChunk.content?.[0]?.text || "{}").complete, false);
  await assert.rejects(() => fs.stat(abortUploadPath), { code: "ENOENT" });
  const aborted = await client.callTool({ name: "file_write_abort", arguments: { uploadId: abortUploadId } });
  assert.notEqual(aborted.isError, true);
  assert.equal(JSON.parse(aborted.content?.[0]?.text || "{}").removed, true);
  const abortedContinuation = await client.callTool({
    name: "file_write_chunk",
    arguments: { path: abortUploadPath, uploadId: abortUploadId, content: "continued", offsetBytes: 7, totalBytes: 14 }
  });
  assert.equal(abortedContinuation.isError, true);

  const orderedUploadId = randomUUID();
  const orderedUploadPath = path.join(uploadRoot, "upload-ordered.txt");
  const orderedFirst = await client.callTool({
    name: "file_write_chunk",
    arguments: { path: orderedUploadPath, uploadId: orderedUploadId, content: "ab", offsetBytes: 0, totalBytes: 4 }
  });
  assert.notEqual(orderedFirst.isError, true);
  const wrongOffset = await client.callTool({
    name: "file_write_chunk",
    arguments: { path: orderedUploadPath, uploadId: orderedUploadId, content: "d", offsetBytes: 3, totalBytes: 4 }
  });
  assert.equal(wrongOffset.isError, true);
  const orderedFinal = await client.callTool({
    name: "file_write_chunk",
    arguments: { path: orderedUploadPath, uploadId: orderedUploadId, content: "cd", offsetBytes: 2, totalBytes: 4 }
  });
  assert.notEqual(orderedFinal.isError, true);
  assert.equal(JSON.parse(orderedFinal.content?.[0]?.text || "{}").complete, true);
  assert.equal(await fs.readFile(orderedUploadPath, "utf8"), "abcd");

  const expiredUploadId = randomUUID();
  const expiredUploadPath = path.join(uploadRoot, "upload-expired-must-not-exist.txt");
  const expiredFirst = await client.callTool({
    name: "file_write_chunk",
    arguments: { path: expiredUploadPath, uploadId: expiredUploadId, content: "a", offsetBytes: 0, totalBytes: 2 }
  });
  assert.notEqual(expiredFirst.isError, true);
  await new Promise(resolve => setTimeout(resolve, 1200));
  const expiredNext = await client.callTool({
    name: "file_write_chunk",
    arguments: { path: expiredUploadPath, uploadId: expiredUploadId, content: "b", offsetBytes: 1, totalBytes: 2 }
  });
  assert.equal(expiredNext.isError, true);
  await assert.rejects(() => fs.stat(expiredUploadPath), { code: "ENOENT" });

  const zeroUploadPath = path.join(uploadRoot, "upload-empty.txt");
  const zeroUpload = await client.callTool({
    name: "file_write_chunk",
    arguments: { path: zeroUploadPath, uploadId: randomUUID(), content: "", offsetBytes: 0, totalBytes: 0 }
  });
  assert.notEqual(zeroUpload.isError, true);
  assert.equal((await fs.stat(zeroUploadPath)).size, 0);

  const maxUploadPath = path.join(uploadRoot, "upload-32mib.bin");
  const maxUploadId = randomUUID();
  const maxUploadBytes = 32 * 1024 * 1024;
  const maxChunkChars = 200 * 1024;
  const quotaUploadId = randomUUID();
  const quotaUploadPath = path.join(uploadRoot, "upload-quota-reserved.bin");
  const quotaStart = await client.callTool({
    name: "file_write_chunk",
    arguments: { path: quotaUploadPath, uploadId: quotaUploadId, content: "q", offsetBytes: 0, totalBytes: maxUploadBytes }
  });
  assert.notEqual(quotaStart.isError, true);
  let maxOffset = 0;
  const firstMaxChunk = "u".repeat(maxChunkChars);
  const firstMaxResult = await client.callTool({
    name: "file_write_chunk",
    arguments: { path: maxUploadPath, uploadId: maxUploadId, content: firstMaxChunk, offsetBytes: 0, totalBytes: maxUploadBytes }
  });
  assert.notEqual(firstMaxResult.isError, true);
  maxOffset = maxChunkChars;
  const thirdUpload = await client.callTool({
    name: "file_write_chunk",
    arguments: { path: path.join(uploadRoot, "upload-quota-third.txt"), uploadId: randomUUID(), content: "x", offsetBytes: 0, totalBytes: 1 }
  });
  assert.equal(thirdUpload.isError, true);
  const quotaAbort = await client.callTool({ name: "file_write_abort", arguments: { uploadId: quotaUploadId } });
  assert.equal(JSON.parse(quotaAbort.content?.[0]?.text || "{}").removed, true);
  while (maxOffset < maxUploadBytes) {
    const length = Math.min(maxChunkChars, maxUploadBytes - maxOffset);
    const chunkText = "u".repeat(length);
    const chunkResult = await client.callTool({
      name: "file_write_chunk",
      arguments: {
        path: maxUploadPath, uploadId: maxUploadId, content: chunkText,
        offsetBytes: maxOffset, totalBytes: maxUploadBytes
      }
    });
    assert.notEqual(chunkResult.isError, true, chunkResult.content?.[0]?.text || "chunk upload failed");
    const chunkPayload = JSON.parse(chunkResult.content?.[0]?.text || "{}");
    maxOffset += length;
    assert.equal(chunkPayload.receivedBytes ?? chunkPayload.bytes, maxOffset);
    assert.equal(chunkPayload.complete, maxOffset === maxUploadBytes);
  }
  assert.equal((await fs.stat(maxUploadPath)).size, maxUploadBytes);
  const maxUploadHandle = await fs.open(maxUploadPath, "r");
  try {
    const firstByte = Buffer.alloc(1), lastByte = Buffer.alloc(1);
    await maxUploadHandle.read(firstByte, 0, 1, 0);
    await maxUploadHandle.read(lastByte, 0, 1, maxUploadBytes - 1);
    assert.equal(firstByte.toString("utf8"), "u");
    assert.equal(lastByte.toString("utf8"), "u");
  } finally {
    await maxUploadHandle.close();
  }
  await fs.rm(bindingUploadPath, { force: true });
  await fs.rm(concurrentUploadPath, { force: true });
  await fs.rm(existingUploadPath, { force: true });
  await fs.rm(orderedUploadPath, { force: true });
  await fs.rm(zeroUploadPath, { force: true });
  await fs.rm(maxUploadPath, { force: true });
  console.error("PASS Broker file_write_chunk ordering, session cleanup, expiry, abort and 32 MiB cap");

  const mcpMutationDirectory = path.join(root, "mcp-mutation-acceptance");
  const mcpDirectoryResult = await client.callTool({
    name: "create_directory",
    arguments: { path: mcpMutationDirectory, recursive: true }
  });
  assert.notEqual(mcpDirectoryResult.isError, true);
  const mcpWritePath = path.join(mcpMutationDirectory, "mcp-created.txt");
  const mcpWriteText = "MCP Broker mutation path: ÃƒÆ’Ã†â€™Ãƒâ€¦Ã‚Â½ÃƒÆ’Ã¢â‚¬Å¡Ãƒâ€šÃ‚Â©ÃƒÆ’Ã†â€™Ãƒâ€šÃ‚Â°ÃƒÆ’Ã¢â‚¬Â¦Ãƒâ€šÃ‚Â¸ÃƒÆ’Ã‚Â¢ÃƒÂ¢Ã¢â€šÂ¬Ã…Â¾Ãƒâ€šÃ‚Â¢ÃƒÆ’Ã‚Â¢ÃƒÂ¢Ã¢â‚¬Å¡Ã‚Â¬Ãƒâ€¦Ã‚Â¡\n";
  const mcpWriteResult = await client.callTool({
    name: "file_write",
    arguments: { path: mcpWritePath, content: mcpWriteText }
  });
  assert.notEqual(mcpWriteResult.isError, true);
  assert.equal(JSON.parse(mcpWriteResult.content?.[0]?.text || "{}").bytes,
    Buffer.byteLength(mcpWriteText));
  const deniedEdit = await client.callTool({
    name: "edit_block",
    arguments: { path: mcpWritePath, search: "MCP Broker", replace: "unsafe edit" }
  });
  assert.equal(deniedEdit.isError, true);
  const deniedEditPayload = JSON.parse(deniedEdit.content?.[0]?.text || "{}");
  assert.equal(deniedEditPayload.error?.code, "FEATURE_DISABLED");
  assert.equal(await fs.readFile(mcpWritePath, "utf8"), mcpWriteText);
  const mcpMovePath = path.join(mcpMutationDirectory, "mcp-moved.txt");
  const mcpMoveResult = await client.callTool({
    name: "move_file",
    arguments: { source: mcpWritePath, destination: mcpMovePath }
  });
  assert.notEqual(mcpMoveResult.isError, true);
  assert.equal(await fs.readFile(mcpMovePath, "utf8"), mcpWriteText);
  await fs.rm(mcpMutationDirectory, { recursive: true, force: true });

  const result = await client.callTool({ name: "file_read_chunk", arguments: { path: file, offsetBytes: 7, maxBytes: 13 } });
  assert.notEqual(result.isError, true);
  const mcpPayload = JSON.parse(result.content?.[0]?.text || "{}");
  assert.equal(mcpPayload.totalBytes, Buffer.byteLength(expected));
  assert.equal(mcpPayload.nextOffsetBytes, 20);
  const wholeReadResult = await client.callTool({ name: "file_read", arguments: { path: file } });
  assert.notEqual(wholeReadResult.isError, true, wholeReadResult.content?.[0]?.text || "file_read failed without an error message");
  assert.equal(wholeReadResult.content?.[0]?.text, expected);
  const workspaceListResult = await client.callTool({ name: "workspace_list", arguments: { path: root } });
  assert.notEqual(workspaceListResult.isError, true, workspaceListResult.content?.[0]?.text || "workspace_list failed without an error message");
  const workspaceListPayload = JSON.parse(workspaceListResult.content?.[0]?.text || "{}");
  assert.equal(workspaceListPayload.entries.some(entry => entry.name === "payload.txt"), true);
  assert.equal(workspaceListPayload.truncated, false);
  assert.equal(mcpPayload.snapshot, true);
  assert.match(mcpPayload.snapshotId, /^[0-9a-f-]{36}$/i);
  assert.equal(Buffer.from(mcpPayload.contentBase64, "base64").toString("utf8"), expected.slice(7, 20));

  const nextResult = await client.callTool({ name: "file_read_chunk", arguments: {
    path: file, offsetBytes: 20, maxBytes: 64, snapshotId: mcpPayload.snapshotId
  } });
  assert.notEqual(nextResult.isError, true);
  const nextPayload = JSON.parse(nextResult.content?.[0]?.text || "{}");
  assert.equal(nextPayload.totalBytes, Buffer.byteLength(expected));
  assert.equal(nextPayload.nextOffsetBytes, Buffer.byteLength(expected));
  assert.equal(nextPayload.done, true);
  assert.equal(nextPayload.snapshot, true);
  assert.equal(nextPayload.snapshotId, undefined);
  assert.equal(Buffer.from(nextPayload.contentBase64, "base64").toString("utf8"), expected.slice(20));
  await fs.writeFile(file, smallTailFixture, "utf8");
  const tailResult = await client.callTool({ name: "read_file_tail", arguments: { path: file, lines: 2 } });
  assert.notEqual(tailResult.isError, true);
  const tailPayload = JSON.parse(tailResult.content?.[0]?.text || "{}");
  assert.equal(tailPayload.totalBytes, Buffer.byteLength(smallTailFixture));
  assert.equal(tailPayload.truncatedAtStart, false);
  assert.equal(tailPayload.tail, "second line\nthird line");
  await fs.writeFile(file, expected, "utf8");

  const metadataResult = await client.callTool({ name: "get_file_info", arguments: { path: file } });
  assert.notEqual(metadataResult.isError, true);
  const metadataPayload = JSON.parse(metadataResult.content?.[0]?.text || "{}");
  assert.equal(metadataPayload.type, "file");
  assert.equal(metadataPayload.sizeBytes, Buffer.byteLength(expected));
  assert.equal(metadataPayload.linkCount, 1);
  assert.equal(metadataPayload.reparsePoint, false);

  const directoryResult = await client.callTool({
    name: "list_directory",
    arguments: { path: root, recursive: false, maxEntries: 20, includeHidden: false }
  });
  assert.notEqual(directoryResult.isError, true);
  const directoryPayload = JSON.parse(directoryResult.content?.[0]?.text || "{}");
  assert.equal(directoryPayload.entries.some(entry => entry.name === "payload.txt"), true);
  assert.equal(directoryPayload.truncated, false);

  const infoDirectoryResult = await client.callTool({ name: "get_file_info", arguments: { path: nestedFixture } });
  assert.notEqual(infoDirectoryResult.isError, true);
  const infoDirectoryPayload = JSON.parse(infoDirectoryResult.content?.[0]?.text || "{}");
  assert.equal(infoDirectoryPayload.type, "directory");
  const infoReparseResult = await client.callTool({
    name: "get_file_info", arguments: { path: path.join(directoryFixture, "reparse-link") }
  });
  assert.notEqual(infoReparseResult.isError, true);
  const infoReparsePayload = JSON.parse(infoReparseResult.content?.[0]?.text || "{}");
  assert.equal(infoReparsePayload.type, "reparse_point");
  assert.equal(infoReparsePayload.reparsePoint, true);

  const recursiveDirectoryResult = await client.callTool({
    name: "list_directory",
    arguments: { path: directoryFixture, recursive: true, maxDepth: 3, maxEntries: 50, includeHidden: false }
  });
  assert.notEqual(recursiveDirectoryResult.isError, true);
  const recursiveDirectoryPayload = JSON.parse(recursiveDirectoryResult.content?.[0]?.text || "{}");
  assert.equal(recursiveDirectoryPayload.entries.some(entry => entry.name === "deep.txt"), true);
  assert.equal(recursiveDirectoryPayload.entries.some(entry => entry.name === ".hidden-only.txt"), false);
  assert.equal(recursiveDirectoryPayload.entries.some(entry => entry.name === "reparse-link" && entry.isReparsePoint), true);
  assert.equal(recursiveDirectoryPayload.entries.some(entry => entry.path?.includes("reparse-link") && entry.name === "marker.txt"), false);
  assert.equal(recursiveDirectoryPayload.errors.some(error => error.path.endsWith("\\denied")), true);

  const hiddenDirectoryResult = await client.callTool({
    name: "list_directory",
    arguments: { path: directoryFixture, recursive: false, maxEntries: 50, includeHidden: true }
  });
  const hiddenDirectoryPayload = JSON.parse(hiddenDirectoryResult.content?.[0]?.text || "{}");
  assert.equal(hiddenDirectoryPayload.entries.some(entry => entry.name === ".hidden-only.txt"), true);
  const truncatedDirectoryResult = await client.callTool({
    name: "list_directory",
    arguments: { path: directoryFixture, recursive: false, maxEntries: 1, includeHidden: true }
  });
  const truncatedDirectoryPayload = JSON.parse(truncatedDirectoryResult.content?.[0]?.text || "{}");
  assert.equal(truncatedDirectoryPayload.truncated, true);

     const filenameFixtures = Array.from({ length: 60 }, (_, i) =>
    path.join(root, "filename-hit-" + String(i).padStart(2, "0") + ".txt"));
   await Promise.all(filenameFixtures.map(filePath => fs.writeFile(filePath, "filename fixture\n", "utf8")));
   const logFilenameFixture = path.join(root, "filename-hit-extension.log");
   await fs.writeFile(logFilenameFixture, "log filename fixture\n", "utf8");

const utf8SearchResult = await client.callTool({
    name: "start_search",
    arguments: { roots: [root], pattern: "\u03a9\u{1F642}", mode: "content", regex: false, maxResults: 10, maxDepth: 3, includeHidden: false, extensions: ["txt"] }
  });
  const utf8SearchPayload = JSON.parse(utf8SearchResult.content?.[0]?.text || "{}");
  assert.equal(utf8SearchPayload.totalFound, 1);
  assert.equal(utf8SearchPayload.errors.some(error => error.path.endsWith("\\denied")), true);
  await client.callTool({ name: "stop_search", arguments: { searchId: utf8SearchPayload.searchId } });

     const filenameSearchResult = await client.callTool({
    name: "start_search",
    arguments: { roots: [root], pattern: "filename-hit-", mode: "filename", regex: false, maxResults: 100, maxDepth: 2, includeHidden: false, extensions: ["txt"] }
   });
   assert.notEqual(filenameSearchResult.isError, true);
   const filenameSearchPayload = JSON.parse(filenameSearchResult.content?.[0]?.text || "{}");
   assert.equal(filenameSearchPayload.totalFound, 60);
   assert.equal(filenameSearchPayload.results.length, 50);
   assert.equal(filenameSearchPayload.nextPageAvailable, true);
   const filenameNextPage = await client.callTool({
    name: "get_more_search_results",
    arguments: { searchId: filenameSearchPayload.searchId, pageSize: 20 }
   });
   const filenameNextPayload = JSON.parse(filenameNextPage.content?.[0]?.text || "{}");
   assert.equal(filenameNextPayload.returned, 10);
   assert.equal(filenameNextPayload.nextOffset, 60);
   await client.callTool({ name: "stop_search", arguments: { searchId: filenameSearchPayload.searchId } });

   const hiddenFilenameSearch = await client.callTool({
    name: "start_search",
    arguments: { roots: [root], pattern: "hidden-only", mode: "filename", regex: false, maxResults: 10, maxDepth: 2, includeHidden: false, extensions: ["txt"] }
   });
   const hiddenFilenamePayload = JSON.parse(hiddenFilenameSearch.content?.[0]?.text || "{}");
   assert.equal(hiddenFilenamePayload.totalFound, 0);
   await client.callTool({ name: "stop_search", arguments: { searchId: hiddenFilenamePayload.searchId } });
   const includeHiddenFilenameSearch = await client.callTool({
    name: "start_search",
    arguments: { roots: [root], pattern: "hidden-only", mode: "filename", regex: false, maxResults: 10, maxDepth: 2, includeHidden: true, extensions: ["txt"] }
   });
   const includeHiddenFilenamePayload = JSON.parse(includeHiddenFilenameSearch.content?.[0]?.text || "{}");
   assert.equal(includeHiddenFilenamePayload.totalFound, 1);
   await client.callTool({ name: "stop_search", arguments: { searchId: includeHiddenFilenamePayload.searchId } });

   const wrongExtensionFilenameSearch = await client.callTool({
    name: "start_search",
    arguments: { roots: [root], pattern: "filename-hit-extension", mode: "filename", regex: false, maxResults: 10, maxDepth: 2, includeHidden: true, extensions: ["txt"] }
   });
   const wrongExtensionFilenamePayload = JSON.parse(wrongExtensionFilenameSearch.content?.[0]?.text || "{}");
   assert.equal(wrongExtensionFilenamePayload.totalFound, 0);
   await client.callTool({ name: "stop_search", arguments: { searchId: wrongExtensionFilenamePayload.searchId } });
   const logFilenameSearch = await client.callTool({
    name: "start_search",
    arguments: { roots: [root], pattern: "^filename-hit-extension\\.log$", mode: "filename", regex: true, maxResults: 10, maxDepth: 2, includeHidden: true, extensions: ["log"] }
   });
   const logFilenamePayload = JSON.parse(logFilenameSearch.content?.[0]?.text || "{}");
   assert.equal(logFilenamePayload.totalFound, 1);
   await client.callTool({ name: "stop_search", arguments: { searchId: logFilenamePayload.searchId } });
   await Promise.all([...filenameFixtures, logFilenameFixture].map(filePath => fs.rm(filePath, { force: true })));
   console.error("PASS Broker filename search filters, hidden handling, regex and pagination");

const shallowSearchResult = await client.callTool({
    name: "start_search",
    arguments: { roots: [root], pattern: "utf8-search-hit", mode: "content", regex: false, maxResults: 10, maxDepth: 1, includeHidden: false, extensions: ["txt"] }
  });
  const shallowSearchPayload = JSON.parse(shallowSearchResult.content?.[0]?.text || "{}");
  assert.equal(shallowSearchPayload.totalFound, 0);
  await client.callTool({ name: "stop_search", arguments: { searchId: shallowSearchPayload.searchId } });

  const extensionSearchResult = await client.callTool({
    name: "start_search",
    arguments: { roots: [root], pattern: "extension-only-hit", mode: "content", regex: false, maxResults: 10, maxDepth: 3, includeHidden: false, extensions: ["txt"] }
  });
  const extensionSearchPayload = JSON.parse(extensionSearchResult.content?.[0]?.text || "{}");
  assert.equal(extensionSearchPayload.totalFound, 0);
  await client.callTool({ name: "stop_search", arguments: { searchId: extensionSearchPayload.searchId } });
  const logSearchResult = await client.callTool({
    name: "start_search",
    arguments: { roots: [root], pattern: "extension-only-hit", mode: "content", regex: false, maxResults: 10, maxDepth: 3, includeHidden: false, extensions: ["log"] }
  });
  const logSearchPayload = JSON.parse(logSearchResult.content?.[0]?.text || "{}");
  assert.equal(logSearchPayload.totalFound, 1);
  await client.callTool({ name: "stop_search", arguments: { searchId: logSearchPayload.searchId } });

  const hiddenSearchResult = await client.callTool({
    name: "start_search",
    arguments: { roots: [root], pattern: "hidden-only-hit", mode: "content", regex: false, maxResults: 10, maxDepth: 3, includeHidden: false, extensions: [] }
  });
  const hiddenSearchPayload = JSON.parse(hiddenSearchResult.content?.[0]?.text || "{}");
  assert.equal(hiddenSearchPayload.totalFound, 0);
  await client.callTool({ name: "stop_search", arguments: { searchId: hiddenSearchPayload.searchId } });
  const includeHiddenSearchResult = await client.callTool({
    name: "start_search",
    arguments: { roots: [root], pattern: "hidden-only-hit", mode: "content", regex: false, maxResults: 10, maxDepth: 3, includeHidden: true, extensions: [] }
  });
  const includeHiddenSearchPayload = JSON.parse(includeHiddenSearchResult.content?.[0]?.text || "{}");
  assert.equal(includeHiddenSearchPayload.totalFound, 1);
  await client.callTool({ name: "stop_search", arguments: { searchId: includeHiddenSearchPayload.searchId } });

  const reparseSearchResult = await client.callTool({
    name: "start_search",
    arguments: { roots: [root], pattern: "junction-only-hit", mode: "content", regex: false, maxResults: 10, maxDepth: 8, includeHidden: true, extensions: [] }
  });
  const reparseSearchPayload = JSON.parse(reparseSearchResult.content?.[0]?.text || "{}");
  assert.equal(reparseSearchPayload.totalFound, 0);
  await client.callTool({ name: "stop_search", arguments: { searchId: reparseSearchPayload.searchId } });

  const oversizedSearchResult = await client.callTool({
    name: "start_search",
    arguments: { roots: [root], pattern: "oversized-search-hit", mode: "content", regex: false, maxResults: 10, maxDepth: 2, includeHidden: true, extensions: ["txt"] }
  });
  const oversizedSearchPayload = JSON.parse(oversizedSearchResult.content?.[0]?.text || "{}");
  assert.equal(oversizedSearchPayload.totalFound, 0);
  assert.equal(oversizedSearchPayload.skippedLargeFiles >= 1, true);
  await client.callTool({ name: "stop_search", arguments: { searchId: oversizedSearchPayload.searchId } });

  const searchLinesFile = path.join(root, "search-continuation.txt");
  const searchLines = Array.from({ length: 80 }, (_, i) => `continuation-hit line ${i + 1}`).join("\n") + "\n";
  await fs.writeFile(searchLinesFile, searchLines, "utf8");

  const cappedSearchResult = await client.callTool({
    name: "start_search",
    arguments: { roots: [root], pattern: "continuation-hit", mode: "content", regex: false, maxResults: 1, maxDepth: 2, includeHidden: false, extensions: [] }
  });
  const cappedSearchPayload = JSON.parse(cappedSearchResult.content?.[0]?.text || "{}");
  assert.equal(cappedSearchPayload.totalFound, 1);
  assert.equal(cappedSearchPayload.truncated, true);
  await client.callTool({ name: "stop_search", arguments: { searchId: cappedSearchPayload.searchId } });

  const searchResult = await client.callTool({
    name: "start_search",
    arguments: { roots: [root], pattern: "continuation-hit", mode: "content", regex: false, maxResults: 100, maxDepth: 2, includeHidden: false, extensions: [] }
  });
  assert.notEqual(searchResult.isError, true);
  const searchPayload = JSON.parse(searchResult.content?.[0]?.text || "{}");
  assert.equal(searchPayload.totalFound, 80);
  assert.equal(searchPayload.results.length, 50);
  assert.equal(searchPayload.nextPageAvailable, true);
  const nextSearchPage = await client.callTool({
    name: "get_more_search_results",
    arguments: { searchId: searchPayload.searchId, pageSize: 30 }
  });
  assert.notEqual(nextSearchPage.isError, true);
  const nextSearchPayload = JSON.parse(nextSearchPage.content?.[0]?.text || "{}");
  assert.equal(nextSearchPayload.returned, 30);
  assert.equal(nextSearchPayload.nextOffset, 80);
  assert.equal(nextSearchPayload.nextPageAvailable, false);
  await client.callTool({ name: "stop_search", arguments: { searchId: searchPayload.searchId } });
  await fs.rm(searchLinesFile, { force: true });

  const searchCapRoot = path.join(root, "search-cap-acceptance");
  let searchCapId = null;
  try {
    await fs.rm(searchCapRoot, { recursive: true, force: true });
    await fs.mkdir(searchCapRoot, { recursive: true });
    for (let group = 0; group < 5; group++) {
      const directory = path.join(searchCapRoot, "group-" + group);
      await fs.mkdir(directory);
      for (let batchStart = 0; batchStart < 1999; batchStart += 100) {
        const batch = Array.from({ length: Math.min(100, 1999 - batchStart) }, (_, offset) => {
          const index = batchStart + offset;
          return fs.writeFile(path.join(directory, "entry-" + String(index).padStart(4, "0") + ".txt"), "", "utf8");
        });
        await Promise.all(batch);
      }
    }
    const capStarted = Date.now();
    const capResult = await client.callTool({
      name: "start_search",
      arguments: { roots: [searchCapRoot], pattern: "__raya-no-cap-match__", mode: "filename", regex: false, maxResults: 1, maxDepth: 1, includeHidden: false, extensions: ["txt"] }
    });
    const capElapsedMs = Date.now() - capStarted;
    assert.notEqual(capResult.isError, true);
    const capPayload = JSON.parse(capResult.content?.[0]?.text || "{}");
    searchCapId = capPayload.searchId;
    assert.equal(capPayload.scanned, 10000, "search must stop exactly at the 10,000-entry scan cap");
    assert.equal(capPayload.truncated, true, "search must report truncation when the 10,000-entry cap is reached");
    assert.equal(capPayload.totalFound, 0, "cap fixture deliberately contains no matching filenames");
    await client.callTool({ name: "stop_search", arguments: { searchId: searchCapId } });
    searchCapId = null;
    console.error("PASS Broker filename search enforces the 10,000-entry scan cap across bounded directory pages");
    console.error("SEARCH_CAP_ACCEPTANCE scanned=" + capPayload.scanned + " elapsedMs=" + capElapsedMs + " truncated=" + capPayload.truncated);
  } finally {
    if (searchCapId) await client.callTool({ name: "stop_search", arguments: { searchId: searchCapId } }).catch(() => {});
    await fs.rm(searchCapRoot, { recursive: true, force: true });
  }

  const searchDeadlineRoot = path.join(root, "search-deadline-acceptance");
  let searchDeadlineId = null;
  try {
    await fs.rm(searchDeadlineRoot, { recursive: true, force: true });
    await fs.mkdir(searchDeadlineRoot, { recursive: true });
    for (let batchStart = 0; batchStart < 2000; batchStart += 100) {
      const batch = Array.from({ length: Math.min(100, 2000 - batchStart) }, (_, offset) => {
        const index = batchStart + offset;
        return fs.writeFile(path.join(searchDeadlineRoot, "deadline-" + String(index).padStart(4, "0") + ".txt"), "small fixture\n", "utf8");
      });
      await Promise.all(batch);
    }
    const deadlineStarted = Date.now();
    const deadlineResult = await client.callTool({
      name: "start_search",
      arguments: { roots: [searchDeadlineRoot], pattern: "__raya-no-deadline-match__", mode: "content", regex: false, maxResults: 1, maxDepth: 0, includeHidden: false, extensions: ["txt"] }
    });
    const deadlineElapsedMs = Date.now() - deadlineStarted;
    assert.notEqual(deadlineResult.isError, true);
    const deadlinePayload = JSON.parse(deadlineResult.content?.[0]?.text || "{}");
    searchDeadlineId = deadlinePayload.searchId;
    assert.equal(deadlinePayload.truncated, true, "content search must stop when its eight-second deadline expires");
    assert.ok(deadlineElapsedMs >= 7500 && deadlineElapsedMs < 15000, "deadline stress must exercise the configured eight-second scan window");
    assert.ok(deadlinePayload.scanned > 0 && deadlinePayload.scanned < 2000, "deadline must stop content scanning before all fixture files are processed");
    await client.callTool({ name: "stop_search", arguments: { searchId: searchDeadlineId } });
    searchDeadlineId = null;
    console.error("PASS Broker content search enforces its eight-second deadline under snapshot-read load");
    console.error("SEARCH_DEADLINE_ACCEPTANCE scanned=" + deadlinePayload.scanned + " elapsedMs=" + deadlineElapsedMs + " truncated=" + deadlinePayload.truncated);
  } finally {
    if (searchDeadlineId) await client.callTool({ name: "stop_search", arguments: { searchId: searchDeadlineId } }).catch(() => {});
    await fs.rm(searchDeadlineRoot, { recursive: true, force: true });
  }

  const batchResult = await client.callTool({
    name: "read_multiple_files",
    arguments: { paths: [file, batchMissingFile, batchSecondFile] }
  });
  assert.notEqual(batchResult.isError, true);
  const batchPayload = JSON.parse(batchResult.content?.[0]?.text || "{}");
  assert.equal(batchPayload.files.length, 3);
  assert.equal(batchPayload.files[0].content, expected);
  assert.match(batchPayload.files[1].error, /not found/i);
  assert.equal(batchPayload.files[2].content, batchSecondContent);
  assert.equal(batchPayload.totalBytes, Buffer.byteLength(expected) + Buffer.byteLength(batchSecondContent));
} finally {
  await client.close().catch(() => {});
}
await fs.rm(batchSecondFile, { force: true });
await assert.rejects(() => readFileChunkViaBroker({
  input: path.join(root, "..", "outside.txt"), offsetBytes: 0, maxBytes: 10, allowedRoots: [root]
}), /outside the configured Broker root allowlist/);

console.log("PASS immutable Broker snapshot preserves captured bytes across source mutation");
console.log("PASS snapshotId is bound to the originating MCP session and exact file path");
console.log("PASS MCP tools/call -> Local MCP -> native client -> Broker continues one snapshot across chunks and closes at EOF");
console.log("PASS Broker chunk envelope carries totalBytes and requested offset");
console.log("PASS bounded chunk and short final chunk semantics");
console.log("PASS EOF offset returns an empty completed response");
console.log("PASS offset beyond EOF rejected");
console.log("PASS path outside Broker roots rejected before IPC");
