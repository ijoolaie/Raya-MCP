const SAFE_ERRORS = Object.freeze({
  REQUEST_CANCELLED: "The MCP request was cancelled.",
  PATH_NOT_ALLOWED: "The requested path is outside the configured workspace allowlist.",
  SIZE_LIMIT: "The requested operation exceeds a configured size limit.",
  RESOURCE_LIMIT: "A configured resource limit has been reached.",
  NOT_FOUND: "The requested resource was not found or has expired.",
  PERMISSION_DENIED: "The operation is not permitted by the current operating-system permissions.",
  TIMEOUT: "The operation exceeded its time limit.",
  FEATURE_DISABLED: "The requested feature is disabled by server configuration.",
  INVALID_STATE: "The resource is not in a state that supports this operation.",
  CONFLICT: "The operation conflicts with the current resource state.",
  RUNTIME_UNAVAILABLE: "A required local runtime or executable is unavailable.",
  BROKER_UNAVAILABLE: "The configured local Broker could not complete the request.",
  INVALID_ARGUMENT: "The supplied arguments are invalid.",
  INTERNAL_ERROR: "The operation failed unexpectedly."
});

export function classifyToolError(error) {
  const name = String(error?.name || "");
  const code = String(error?.code || "");
  const message = String(error?.message || error || "");
  if (name === "AbortError" || /request was cancelled|operation was aborted/i.test(message)) return "REQUEST_CANCELLED";
  if (/outside .*workspace|outside .*allowlist|resolves outside/i.test(message)) return "PATH_NOT_ALLOWED";
  if (code === "EACCES" || code === "EPERM" || /permission denied|access denied/i.test(message)) return "PERMISSION_DENIED";
  if (/spawn .*ENOENT|executable .*not found/i.test(message)) return "RUNTIME_UNAVAILABLE";
  if (code === "ENOENT" || /not found|unknown or expired/i.test(message)) return "NOT_FOUND";
  if (code === "EEXIST" || /already exists|conflict|mismatch|already in progress/i.test(message)) return "CONFLICT";
  if (error?.status === 413 || /larger than|exceeds .*bytes|exceeds .*KiB|too large/i.test(message)) return "SIZE_LIMIT";
  if (/maximum .* reached|resource limit|too many active|capacity/i.test(message)) return "RESOURCE_LIMIT";
  if (/timed out|timeout|deadline/i.test(message)) return "TIMEOUT";
  if (/not running|not accepting|invalid state|must be .*required|not supported in .*mode|shutting down|session is closing/i.test(message)) return "INVALID_STATE";
  if (/disabled|not enabled/i.test(message)) return "FEATURE_DISABLED";
  if (/broker|named pipe|service unavailable/i.test(message)) return "BROKER_UNAVAILABLE";
  if (/invalid .*argument|invalid .*path|invalid regular expression|must be .*integer|outside allowed range/i.test(message)) return "INVALID_ARGUMENT";
  return "INTERNAL_ERROR";
}

export function structuredToolError(error) {
  const code = classifyToolError(error);
  const payload = { error: { code, message: SAFE_ERRORS[code] } };
  return {
    isError: true,
    content: [{ type: "text", text: JSON.stringify(payload) }],
    structuredContent: payload
  };
}
