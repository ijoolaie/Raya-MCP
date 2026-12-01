import assert from "node:assert/strict";
import { classifyToolError, structuredToolError } from "./tool-errors.mjs";

const cases = [
  [Object.assign(new Error("MCP request was cancelled."), { name: "AbortError" }), "REQUEST_CANCELLED"],
  [new Error("Path is outside the configured workspace allowlist."), "PATH_NOT_ALLOWED"],
  [Object.assign(new Error("denied"), { code: "EACCES" }), "PERMISSION_DENIED"],
  [Object.assign(new Error("missing"), { code: "ENOENT" }), "NOT_FOUND"],
  [Object.assign(new Error("exists"), { code: "EEXIST" }), "CONFLICT"],
  [Object.assign(new Error("body too large"), { status: 413 }), "SIZE_LIMIT"],
  [new Error("Maximum concurrent sessions reached."), "RESOURCE_LIMIT"],
  [new Error("Operation timed out."), "TIMEOUT"],
  [new Error("PowerShell execution is disabled."), "FEATURE_DISABLED"],
  [new Error("Process session is not accepting stdin."), "INVALID_STATE"],
  [new Error("Value outside allowed range 0..12."), "INVALID_ARGUMENT"],
  [new Error("spawn git ENOENT"), "RUNTIME_UNAVAILABLE"],
  [new Error("Broker named pipe service unavailable."), "BROKER_UNAVAILABLE"],
  [new Error("Unexpected native exception."), "INTERNAL_ERROR"]
];
for (const [error, expected] of cases) assert.equal(classifyToolError(error), expected);
const secretPath = "C:\\private\\user\\workspace\\secret.txt";
const response = structuredToolError(new Error("Path is outside the configured workspace allowlist: " + secretPath));
assert.equal(response.isError, true);
assert.equal(response.structuredContent.error.code, "PATH_NOT_ALLOWED");
assert.equal(response.structuredContent.error.message, "The requested path is outside the configured workspace allowlist.");
assert.equal(JSON.stringify(response).includes(secretPath), false);
assert.equal(response.content[0].text, JSON.stringify(response.structuredContent));
console.log("TOOL_ERRORS_ACCEPTANCE_PASS checks=" + (cases.length + 5));
