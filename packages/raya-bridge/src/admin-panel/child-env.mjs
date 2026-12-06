const WINDOWS_RUNTIME_ENV = [
  "PATH",
  "SystemRoot",
  "WINDIR",
  "TEMP",
  "TMP",
  "USERPROFILE",
  "APPDATA",
  "LOCALAPPDATA",
  "ProgramFiles",
  "ProgramFiles(x86)",
  "ProgramData",
  "ComSpec",
  "PROCESSOR_ARCHITECTURE",
  "PATHEXT",
  "HOMEDRIVE",
  "HOMEPATH",
  "USERNAME",
  "USERDOMAIN"
];

export function buildTunnelEnvironment(sourceEnv = process.env, options = {}) {
  if (!sourceEnv || typeof sourceEnv !== "object" || Array.isArray(sourceEnv)) {
    throw new TypeError("sourceEnv must be an environment object.");
  }
  if (!options || typeof options !== "object" || Array.isArray(options)) {
    throw new TypeError("options must be an object.");
  }

  const childEnv = {};
  for (const key of WINDOWS_RUNTIME_ENV) {
    const value = sourceEnv[key];
    if (typeof value === "string" && value.length > 0) childEnv[key] = value;
  }

  // The tunnel client needs this credential to authenticate. No other
  // application credentials or Node.js runtime injection variables pass through.
  if (typeof sourceEnv.CONTROL_PLANE_API_KEY === "string" && sourceEnv.CONTROL_PLANE_API_KEY.length > 0) {
    childEnv.CONTROL_PLANE_API_KEY = sourceEnv.CONTROL_PLANE_API_KEY;
  }

  // These two values come only from the panel's validated configuration,
  // never from arbitrary inherited environment variables.
  if (options.allowedRoots !== undefined) {
    const roots = options.allowedRoots;
    if (!Array.isArray(roots) || roots.length < 1 || roots.length > 32 ||
        roots.some(root => typeof root !== "string" || !root.trim() || /[;\r\n\0]/.test(root))) {
      throw new TypeError("allowedRoots must contain 1..32 valid workspace paths.");
    }
    childEnv.MCP_ALLOWED_ROOTS = roots.join(";");
  }
  if (options.powershellEnabled !== undefined && typeof options.powershellEnabled !== "boolean") {
    throw new TypeError("powershellEnabled must be a boolean.");
  }
  if (options.powershellEnabled === true) childEnv.MCP_ENABLE_POWERSHELL = "true";

  return childEnv;
}
