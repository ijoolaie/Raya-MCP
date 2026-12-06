import assert from "node:assert/strict";
import { spawnSync } from "node:child_process";
import fs from "node:fs/promises";
import os from "node:os";
import path from "node:path";
import { fileURLToPath } from "node:url";

const root = path.resolve(path.dirname(fileURLToPath(import.meta.url)), "..");
const version = JSON.parse(await fs.readFile(path.join(root, "packages/raya-stack/package.json"), "utf8")).version;
const packageNames = [
  "@ijoolaie/mcp-core",
  "@ijoolaie/local-mcp",
  "@ijoolaie/bridge",
  "@ijoolaie/stack"
];
const tempRoot = await fs.mkdtemp(path.join(os.tmpdir(), "raya-registry-acceptance-"));
const cacheRoot = path.join(tempRoot, "npm-cache");
const consumerRoot = path.join(tempRoot, "consumer");
const npmExecPath = process.env.npm_execpath;

function run(command, args, cwd) {
  const useNpm = command === "npm";
  const executable = useNpm && npmExecPath
    ? process.execPath
    : useNpm && process.platform === "win32"
      ? "npm.cmd"
      : command;
  const executableArgs = useNpm && npmExecPath ? [npmExecPath, ...args] : args;
  const result = spawnSync(executable, executableArgs, {
    cwd,
    env: process.env,
    encoding: "utf8",
    windowsHide: true,
    shell: useNpm && !npmExecPath && process.platform === "win32",
    timeout: 180_000,
    maxBuffer: 8 * 1024 * 1024
  });
  if (result.error) throw result.error;
  if (result.status !== 0) {
    const token = process.env.NODE_AUTH_TOKEN;
    const redact = value => token ? String(value || "").split(token).join("[REDACTED]") : String(value || "");
    process.stderr.write(redact(result.stdout).slice(-4000));
    process.stderr.write(redact(result.stderr).slice(-4000));
    throw new Error(`Command failed (${result.status}): ${command} ${args.join(" ")}`);
  }
  return result.stdout || "";
}

try {
  await fs.mkdir(cacheRoot);
  await fs.mkdir(consumerRoot);
  const dependencies = Object.fromEntries(packageNames.map(name => [name, version]));
  await fs.writeFile(path.join(consumerRoot, "package.json"), JSON.stringify({
    name: "raya-published-package-acceptance",
    private: true,
    type: "module",
    dependencies
  }, null, 2));

  assert.ok(process.env.NODE_AUTH_TOKEN, "NODE_AUTH_TOKEN must be supplied by GitHub Actions");
  const scopedRegistry = run("npm", ["config", "get", "@ijoolaie:registry"], root).trim();
  assert.equal(new URL(scopedRegistry).origin, "https://npm.pkg.github.com", "npm @ijoolaie scope registry");

  run("npm", [
    "install",
    "--prefix", consumerRoot,
    "--ignore-scripts",
    "--no-audit",
    "--no-fund",
    "--prefer-online",
    "--fetch-retries=1",
    "--fetch-timeout=60000",
    "--cache", cacheRoot
  ], root);

  run("npm", ["ls", "--prefix", consumerRoot, "--depth=0"], root);

  for (const name of packageNames) {
    const manifestPath = path.join(consumerRoot, "node_modules", ...name.split("/"), "package.json");
    const manifest = JSON.parse(await fs.readFile(manifestPath, "utf8"));
    assert.equal(manifest.name, name, `${name} resolved package name`);
    assert.equal(manifest.version, version, `${name} resolved package version`);
    process.stdout.write(`REGISTRY_PACKAGE_OK ${name}@${version}\n`);
  }

  const smoke = `import assert from "node:assert/strict";
import { createCoreClient } from "@ijoolaie/mcp-core";
import { createBridgeConnector } from "@ijoolaie/bridge/connector";
import { getStackProfile, listStackProfiles } from "@ijoolaie/stack";
assert.equal(typeof createCoreClient, "function");
assert.equal(typeof createBridgeConnector, "function");
assert.ok(listStackProfiles().includes("full-stack"));
assert.deepEqual(getStackProfile("full-stack").install, ["@ijoolaie/stack"]);
assert.throws(() => getStackProfile("not-a-profile"), RangeError);
process.stdout.write("REGISTRY_IMPORT_SMOKE_OK\\n");
`;
  const smokePath = path.join(consumerRoot, "registry-import-smoke.mjs");
  await fs.writeFile(smokePath, smoke);
  run(process.execPath, [smokePath], consumerRoot);

  for (const smokeName of ["local-mcp-stdio-consumer-smoke.mjs", "bridge-consumer-smoke.mjs"]) {
    const source = path.join(root, smokeName);
    const destination = path.join(consumerRoot, smokeName);
    await fs.copyFile(source, destination);
    run(process.execPath, [destination], consumerRoot);
  }

  process.stdout.write(JSON.stringify({
    ok: true,
    registry: "https://npm.pkg.github.com/",
    version,
    packages: packageNames,
    isolatedConsumerInstall: true,
    isolatedNpmCache: true,
    coreBridgeStackImports: true,
    localMcpStdioAcceptance: true,
    bridgePanelAndConnectorAcceptance: true
  }) + "\n");
} finally {
  await fs.rm(tempRoot, { recursive: true, force: true });
}