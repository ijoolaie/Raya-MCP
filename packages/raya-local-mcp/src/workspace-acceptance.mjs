import assert from "node:assert/strict";
import path from "node:path";
import fs from "node:fs/promises";
import os from "node:os";
import { classifyWorkspaceEntries, inspectWorkspace, summarizePackageManifest, listDirectoryLocal } from "./workspace-tools.mjs";

let checks = 0;
const check = (condition, message) => {
  assert.ok(condition, message);
  checks += 1;
};

const classified = classifyWorkspaceEntries([
  { name: "package.json", type: "file" },
  { name: "pnpm-workspace.yaml", type: "file" },
  { name: "pyproject.toml", type: "file" },
  { name: "Cargo.toml", type: "file" },
  { name: "app.sln", type: "file" },
  { name: ".git", type: "directory" },
  { name: "Dockerfile", type: "file" }
]);
check(classified.projectTypes.includes("node"), "detects Node projects");
check(classified.projectTypes.includes("node-workspace"), "detects Node workspaces");
check(classified.projectTypes.includes("python"), "detects Python projects");
check(classified.projectTypes.includes("rust"), "detects Rust projects");
check(classified.projectTypes.includes("dotnet"), "detects .NET solutions");
check(classified.projectTypes.includes("container"), "detects container projects");
check(classified.isGitRepository, "detects Git metadata");
check(classified.markers.length === 7, "returns detected marker names");

const manifest = summarizePackageManifest(JSON.stringify({
  name: "sample-project",
  version: "2.3.4",
  private: true,
  packageManager: "npm@10",
  workspaces: ["packages/*"],
  scripts: { test: "secret command text", build: "build" },
  dependencies: { a: "1", b: "2" },
  devDependencies: { c: "3" }
}));
check(manifest.name === "sample-project", "extracts package name");
check(manifest.version === "2.3.4" && manifest.private, "extracts safe package metadata");
check(manifest.workspace && manifest.packageManager === "npm@10", "detects workspace and package manager");
check(manifest.scripts.join(",") === "build,test", "returns script names without command values");
check(manifest.dependencyCounts.dependencies === 2, "returns dependency counts");
assert.throws(() => summarizePackageManifest("{invalid"), /not valid JSON/);
checks += 1;
assert.throws(() => summarizePackageManifest("x".repeat(64 * 1024 + 1)), /64 KiB/);
checks += 1;

const root = path.resolve(process.cwd());
const fixture = await fs.mkdtemp(path.join(os.tmpdir(), "raya-workspace-acceptance-"));
try {
  await Promise.all(Array.from({ length: 501 }, (_, index) =>
    fs.writeFile(path.join(fixture, `entry-${String(index).padStart(3, "0")}.txt`), "", "utf8")
  ));
  const page = await listDirectoryLocal({ input: fixture, maxEntries: 500 });
  check(page.entries.length === 500, "local directory iterator enforces the 500-entry cap");
  check(page.truncated, "local directory iterator detects additional entries");
  await assert.rejects(listDirectoryLocal({ input: fixture, maxEntries: 501 }), /1 to 500/);
  checks += 1;
} finally {
  await fs.rm(fixture, { recursive: true, force: true });
}
let called = 0;
const inspected = await inspectWorkspace({
  input: root,
  roots: [root],
  listEntries: async (directory) => {
    called += 1;
    check(directory === root, "passes normalized target to listing callback");
    return {
      entries: [{ name: "package.json", type: "file" }, { name: ".git", type: "directory" }],
      truncated: true
    };
  }
});
check(called === 1, "lists workspace exactly once");
check(inspected.entryCount === 2, "reports bounded entry count");
check(inspected.truncated, "preserves listing truncation");
check(inspected.projectTypes.includes("node"), "workspace inspection classifies project");
check(inspected.isGitRepository, "workspace inspection reports Git repository");

const duringAbort = new AbortController();
await assert.rejects(
  inspectWorkspace({
    input: root,
    roots: [root],
    signal: duringAbort.signal,
    listEntries: async () => { duringAbort.abort(); return []; }
  }),
  error => error?.name === "AbortError"
);
checks += 1;

let manifestRead = 0;
const withPackage = await inspectWorkspace({
  input: root,
  roots: [root],
  listEntries: async () => [{ name: "package.json", type: "file" }],
  readPackageManifest: async () => {
    manifestRead += 1;
    return JSON.stringify({ name: "workspace-under-test", scripts: { test: "do not expose" } });
  }
});
check(manifestRead === 1, "reads package metadata only when marker exists");
check(withPackage.package.name === "workspace-under-test", "includes safe package summary");
check(withPackage.package.scripts[0] === "test", "includes package script names only");

await assert.rejects(
  inspectWorkspace({
    input: path.resolve(root, "..", "outside-workspace"),
    roots: [root],
    listEntries: async () => []
  }),
  /outside the configured workspace allowlist/
);
checks += 1;

const abort = new AbortController();
abort.abort();
await assert.rejects(
  inspectWorkspace({ input: root, roots: [root], signal: abort.signal, listEntries: async () => [] }),
  error => error?.name === "AbortError"
);
checks += 1;

await assert.rejects(
  inspectWorkspace({ input: root, roots: [], listEntries: async () => [] }),
  /No Local MCP workspace roots/
);
checks += 1;

await assert.rejects(
  inspectWorkspace({ input: root, roots: [root] }),
  /listEntries callback is required/
);
checks += 1;

console.log(`WORKSPACE_ACCEPTANCE_PASS checks=${checks}`);
