import test from "node:test";
import assert from "node:assert/strict";
import fs from "node:fs/promises";
import path from "node:path";
import { fileURLToPath } from "node:url";

const HERE = path.dirname(fileURLToPath(import.meta.url));
const PACKAGE = path.resolve(HERE, "..");

async function readJson(name) {
  return JSON.parse(await fs.readFile(path.join(PACKAGE, name), "utf8"));
}

test("ships safe, complete first-run Admin Panel configuration templates", async () => {
  const packageJson = await readJson("package.json");
  const panel = await readJson("panel-config.example.json");
  const runtime = await readJson("raya-config.example.json");
  const endpoints = await readJson("mcp-endpoints.example.json");

  assert.ok(packageJson.files.includes("panel-config.example.json"));
  assert.ok(packageJson.files.includes("raya-config.example.json"));
  assert.ok(packageJson.files.includes("mcp-endpoints.example.json"));

  assert.equal(panel.version, 1);
  assert.equal(panel.powershellEnabled, false);
  assert.equal(panel.allowedRoots.length, 1);
  assert.ok(panel.allowedRoots[0].includes("PATH"));
  assert.ok(panel.allowedRoots[0].includes("WORKSPACE"));

  assert.deepEqual(runtime, {
    maxSessions: 32,
    maxSearches: 8,
    searchMaxResults: 500,
    searchMaxDepth: 8
  });
  assert.equal(endpoints.version, 1);
  assert.ok(Array.isArray(endpoints.endpoints));
});
