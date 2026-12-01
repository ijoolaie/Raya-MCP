import path from "node:path";
import fs from "node:fs/promises";
import { listDirectoryViaBroker } from "./broker-client.mjs";

const PROJECT_MARKERS = Object.freeze({
  "package.json": "node",
  "pnpm-workspace.yaml": "node-workspace",
  "pyproject.toml": "python",
  "requirements.txt": "python",
  "Pipfile": "python",
  "Cargo.toml": "rust",
  "go.mod": "go",
  "Gemfile": "ruby",
  "composer.json": "php",
  "*.sln": "dotnet",
  "*.csproj": "dotnet",
  "Dockerfile": "container",
  "docker-compose.yml": "container",
  "compose.yaml": "container",
  ".git": "git"
});

export async function listDirectoryLocal({ input, maxEntries = 500, signal = null } = {}) {
  if (typeof input !== "string" || input.length === 0) throw new TypeError("A directory path is required.");
  if (!Number.isInteger(maxEntries) || maxEntries < 1 || maxEntries > 500) {
    throw new RangeError("maxEntries must be an integer from 1 to 500.");
  }
  if (signal?.aborted) {
    const error = new Error("Directory listing was cancelled.");
    error.name = "AbortError";
    throw error;
  }
  const directory = await fs.opendir(input);
  const entries = [];
  let truncated = false;
  for await (const entry of directory) {
    if (signal?.aborted) {
      const error = new Error("Directory listing was cancelled.");
      error.name = "AbortError";
      throw error;
    }
    if (entries.length === maxEntries) {
      truncated = true;
      break;
    }
    entries.push({ name: entry.name, type: entry.isDirectory() ? "directory" : "file" });
  }
  return { entries, truncated };
}

export async function workspaceListViaBroker({ input = null, roots, signal = null } = {}) {
  if (!Array.isArray(roots) || roots.length === 0) {
    throw new Error("No Local MCP workspace roots are configured.");
  }
  const targets = input ? [input] : roots;
  const listings = await Promise.all(targets.map(async root => {
    try {
      const page = await listDirectoryViaBroker({
        input: root, maxEntries: 500, allowedRoots: roots, signal
      });
      return {
        path: root,
        entries: page.entries.map(entry => ({ name: entry.name, type: entry.type })),
        truncated: page.truncated
      };
    } catch (error) {
      if (signal?.aborted || error?.name === "AbortError") throw error;
      return { path: root, error: String(error?.message || error).slice(0, 240) };
    }
  }));
  if (input && listings[0]?.error) throw new Error(listings[0].error);
  return input ? listings[0] : listings;
}

export function summarizePackageManifest(source) {
  if (typeof source !== "string") throw new TypeError("Package manifest must be text.");
  if (Buffer.byteLength(source, "utf8") > 64 * 1024) {
    throw new Error("package.json exceeds the 64 KiB inspection limit.");
  }
  let manifest;
  try { manifest = JSON.parse(source); }
  catch { throw new Error("package.json is not valid JSON."); }
  if (!manifest || typeof manifest !== "object" || Array.isArray(manifest)) {
    throw new Error("package.json must contain a JSON object.");
  }
  const scripts = manifest.scripts && typeof manifest.scripts === "object" && !Array.isArray(manifest.scripts)
    ? Object.keys(manifest.scripts).filter(key => typeof key === "string").sort().slice(0, 100)
    : [];
  const count = value => value && typeof value === "object" && !Array.isArray(value) ? Object.keys(value).length : 0;
  return {
    name: typeof manifest.name === "string" ? manifest.name.slice(0, 200) : null,
    version: typeof manifest.version === "string" ? manifest.version.slice(0, 100) : null,
    private: typeof manifest.private === "boolean" ? manifest.private : null,
    packageManager: typeof manifest.packageManager === "string" ? manifest.packageManager.slice(0, 100) : null,
    workspace: Boolean(manifest.workspaces),
    scripts,
    dependencyCounts: {
      dependencies: count(manifest.dependencies),
      devDependencies: count(manifest.devDependencies),
      peerDependencies: count(manifest.peerDependencies)
    }
  };
}

export function classifyWorkspaceEntries(entries) {
  if (!Array.isArray(entries)) throw new TypeError("entries must be an array.");
  const names = entries
    .filter(entry => entry && typeof entry.name === "string")
    .map(entry => entry.name);
  const lower = new Set(names.map(name => name.toLowerCase()));
  const markers = [];
  const types = new Set();
  for (const [marker, type] of Object.entries(PROJECT_MARKERS)) {
    const found = marker.startsWith("*.")
      ? names.some(name => name.toLowerCase().endsWith(marker.slice(1).toLowerCase()))
      : lower.has(marker.toLowerCase());
    if (found) {
      markers.push(marker);
      types.add(type);
    }
  }
  return {
    projectTypes: [...types].sort(),
    markers: markers.sort(),
    isGitRepository: lower.has(".git")
  };
}

export async function inspectWorkspace({ input, roots, listEntries, readPackageManifest = null, signal = null } = {}) {
  if (typeof input !== "string" || input.length === 0) {
    throw new TypeError("A workspace path is required.");
  }
  if (!Array.isArray(roots) || roots.length === 0) {
    throw new Error("No Local MCP workspace roots are configured.");
  }
  if (signal?.aborted) {
    const error = new Error("Workspace inspection was cancelled.");
    error.name = "AbortError";
    throw error;
  }
  const absolute = path.resolve(input);
  const allowed = roots.some(root => {
    const rel = path.relative(path.resolve(root), absolute);
    return rel === "" || (!rel.startsWith("..") && !path.isAbsolute(rel));
  });
  if (!allowed) throw new Error("Path is outside the configured workspace allowlist.");
  if (typeof listEntries !== "function") throw new TypeError("listEntries callback is required.");
  const listing = await listEntries(absolute, signal);
  if (signal?.aborted) {
    const error = new Error("Workspace inspection was cancelled.");
    error.name = "AbortError";
    throw error;
  }
  const entries = Array.isArray(listing) ? listing : listing?.entries;
  if (!Array.isArray(entries)) throw new TypeError("listEntries must return an array or { entries, truncated }.");
  const summary = classifyWorkspaceEntries(entries);
  const result = {
    path: absolute,
    entryCount: entries.length,
    truncated: Array.isArray(listing) ? false : listing.truncated === true,
    ...summary
  };
  if (summary.markers.includes("package.json") && typeof readPackageManifest === "function") {
    try {
      const manifest = await readPackageManifest(absolute, signal);
      result.package = summarizePackageManifest(manifest);
    } catch (error) {
      if (signal?.aborted || error?.name === "AbortError") throw error;
      result.packageError = String(error?.message || error).slice(0, 200);
    }
  }
  return result;
}
