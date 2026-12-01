import assert from "node:assert/strict";
import { brokerModeEnabled, readFileChunkViaBroker, writeFileViaBroker, createDirectoryViaBroker, moveFileViaBroker } from "../../packages/raya-local-mcp/src/broker-client.mjs";

if (process.platform !== "win32") {
  console.log("SKIP Broker configuration tests require Windows path semantics");
} else {
  const keys = ["RAYA_BROKER_REQUIRED", "RAYA_BROKER_PIPE", "RAYA_BROKER_ROOTS_JSON", "RAYA_BROKER_CLIENT_EXE"];
  const previous = Object.fromEntries(keys.map(key => [key, process.env[key]]));
  const root = "C:\\RayaBrokerConfigTest";
  const input = `${root}\\sample.txt`;
  try {
    for (const key of keys) delete process.env[key];
    assert.equal(brokerModeEnabled(), false);
    process.env.RAYA_BROKER_REQUIRED = "true";
    assert.equal(brokerModeEnabled(), true);
    await assert.rejects(() => readFileChunkViaBroker({ input, offsetBytes: 0, maxBytes: 10, allowedRoots: [root] }), /requires RAYA_BROKER_PIPE and RAYA_BROKER_ROOTS_JSON/);

    process.env.RAYA_BROKER_PIPE = String.raw`\\.\pipe\RayaConfigTest`;
    process.env.RAYA_BROKER_ROOTS_JSON = "{";
    await assert.rejects(() => readFileChunkViaBroker({ input, offsetBytes: 0, maxBytes: 10, allowedRoots: [root] }), /invalid JSON/);

    process.env.RAYA_BROKER_ROOTS_JSON = JSON.stringify({ outside: "C:\\OutsideRoot" });
    await assert.rejects(() => readFileChunkViaBroker({ input, offsetBytes: 0, maxBytes: 10, allowedRoots: [root] }), /not an exact member/);

    process.env.RAYA_BROKER_ROOTS_JSON = JSON.stringify({ one: root, two: root });
    await assert.rejects(() => readFileChunkViaBroker({ input, offsetBytes: 0, maxBytes: 10, allowedRoots: [root] }), /more than one ID/);

    process.env.RAYA_BROKER_ROOTS_JSON = JSON.stringify({ allowed: root });
    await assert.rejects(() => readFileChunkViaBroker({ input: "C:\\OutsideRoot\\sample.txt", offsetBytes: 0, maxBytes: 10, allowedRoots: [root] }), /outside the configured Broker root allowlist/);

    await assert.rejects(() => readFileChunkViaBroker({ input: "relative.txt", offsetBytes: 0, maxBytes: 10, allowedRoots: [root] }), /absolute file path/);
    for (const key of keys) delete process.env[key];
    process.env.RAYA_BROKER_PIPE = String.raw`\\.\pipe\RayaConfigTest`;
    assert.equal(brokerModeEnabled(), true);
    await assert.rejects(() => readFileChunkViaBroker({ input, offsetBytes: 0, maxBytes: 10, allowedRoots: [root] }), /requires RAYA_BROKER_PIPE and RAYA_BROKER_ROOTS_JSON/);

    for (const key of keys) delete process.env[key];
    process.env.RAYA_BROKER_ROOTS_JSON = JSON.stringify({ allowed: root });
    assert.equal(brokerModeEnabled(), true);
    await assert.rejects(() => readFileChunkViaBroker({ input, offsetBytes: 0, maxBytes: 10, allowedRoots: [root] }), /requires RAYA_BROKER_PIPE and RAYA_BROKER_ROOTS_JSON/);

    for (const key of keys) delete process.env[key];
    process.env.RAYA_BROKER_CLIENT_EXE = "C:\\Raya\\broker-client.exe";
    assert.equal(brokerModeEnabled(), false);

    console.log("PASS executable override alone does not activate Broker mode");
    process.env.RAYA_BROKER_PIPE = "\\\\.\\pipe\\RayaConfigTest";
    process.env.RAYA_BROKER_ROOTS_JSON = "{}";
    await assert.rejects(() => readFileChunkViaBroker({ input, offsetBytes: 0, maxBytes: 10, allowedRoots: [root] }), /between 1 and 8 roots/);
    process.env.RAYA_BROKER_ROOTS_JSON = JSON.stringify([root]);
    await assert.rejects(() => readFileChunkViaBroker({ input, offsetBytes: 0, maxBytes: 10, allowedRoots: [root] }), /must be an object/);
    process.env.RAYA_BROKER_ROOTS_JSON = JSON.stringify({ "bad id": root });
    await assert.rejects(() => readFileChunkViaBroker({ input, offsetBytes: 0, maxBytes: 10, allowedRoots: [root] }), /invalid root ID or absolute path/);
    process.env.RAYA_BROKER_ROOTS_JSON = JSON.stringify({ relative: "relative\\root" });
    await assert.rejects(() => readFileChunkViaBroker({ input, offsetBytes: 0, maxBytes: 10, allowedRoots: [root] }), /invalid root ID or absolute path/);
    process.env.RAYA_BROKER_ROOTS_JSON = JSON.stringify({ upper: root, lower: root.toLowerCase() });
    await assert.rejects(() => readFileChunkViaBroker({ input, offsetBytes: 0, maxBytes: 10, allowedRoots: [root] }), /more than one ID/);

    const manyRoots = Array.from({ length: 9 }, (_, index) => `C:\\\\RayaBrokerConfigRoot${index + 1}`);
    const tooManyRoots = Object.fromEntries(manyRoots.map((value, index) => [`root${index + 1}`, value]));
    process.env.RAYA_BROKER_ROOTS_JSON = JSON.stringify(tooManyRoots);
    await assert.rejects(() => readFileChunkViaBroker({ input: `${manyRoots[0]}\\sample.txt`, offsetBytes: 0, maxBytes: 10, allowedRoots: manyRoots }), /between 1 and 8 roots/);

    process.env.RAYA_BROKER_PIPE = "\\\\server\\pipe\\remote";
    process.env.RAYA_BROKER_ROOTS_JSON = JSON.stringify({ allowed: root });
    await assert.rejects(() => readFileChunkViaBroker({ input, offsetBytes: 0, maxBytes: 10, allowedRoots: [root] }), /not a valid local named-pipe path/);

    process.env.RAYA_BROKER_PIPE = String.raw`\\.\pipe\RayaConfigTest`;
    process.env.RAYA_BROKER_ROOTS_JSON = JSON.stringify({ allowed: root });
    console.log("PASS partial Broker environment configuration fails closed");
    console.log("PASS malformed, duplicate, empty, excessive and non-allowlisted root maps fail before IPC");
    console.log("PASS remote pipe names are rejected");
    console.log("PASS Broker mode opt-in and fail-closed configuration validation");
    const preAbortedMutation = new AbortController();
    preAbortedMutation.abort();
    const assertNotStarted = error => error?.name === "AbortError" && error?.commitState === "not_started";
    await assert.rejects(() => writeFileViaBroker({ input, content: "x", allowedRoots: [root], signal: preAbortedMutation.signal }), assertNotStarted);
    await assert.rejects(() => createDirectoryViaBroker({ input: `${root}\\new-dir`, allowedRoots: [root], signal: preAbortedMutation.signal }), assertNotStarted);
    await assert.rejects(() => moveFileViaBroker({ source: input, destination: `${root}\\moved.txt`, allowedRoots: [root], signal: preAbortedMutation.signal }), assertNotStarted);
    console.log("PASS pre-dispatch cancellation for file_write/create_directory/move_file reports commitState=not_started");
    console.log("PASS Broker root mapping must be a unique exact subset of Local MCP roots");
    console.log("PASS non-absolute and out-of-root paths rejected before native IPC");
  } finally {
    for (const key of keys) {
      if (previous[key] === undefined) delete process.env[key];
      else process.env[key] = previous[key];
    }
  }
}
