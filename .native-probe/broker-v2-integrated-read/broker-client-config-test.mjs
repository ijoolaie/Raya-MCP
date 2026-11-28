import assert from "node:assert/strict";
import { brokerModeEnabled, readFileChunkViaBroker } from "../../packages/raya-local-mcp/src/broker-client.mjs";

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
    console.log("PASS Broker mode opt-in and fail-closed configuration validation");
    console.log("PASS Broker root mapping must be a unique exact subset of Local MCP roots");
    console.log("PASS non-absolute and out-of-root paths rejected before native IPC");
  } finally {
    for (const key of keys) {
      if (previous[key] === undefined) delete process.env[key];
      else process.env[key] = previous[key];
    }
  }
}
