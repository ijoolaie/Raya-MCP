import assert from "node:assert/strict";
import { spawnSync } from "node:child_process";
import path from "node:path";
import { fileURLToPath } from "node:url";

const root = path.dirname(fileURLToPath(import.meta.url));
const env = { ...process.env };
delete env.MCP_ALLOWED_ROOTS;

const result = spawnSync(process.execPath, [path.join(root, "server.mjs")], {
  cwd: root,
  env,
  encoding: "utf8",
  timeout: 5000,
  windowsHide: true
});

assert.equal(result.error, undefined, result.error?.message);
assert.notEqual(result.status, 0, "Local MCP must not start without an explicit workspace allowlist.");
assert.match(result.stderr || "", /MCP_ALLOWED_ROOTS is required/);
process.stdout.write("STARTUP_CONFIG_FAIL_CLOSED_OK\n");
