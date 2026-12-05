import assert from "node:assert/strict";
import fs from "node:fs/promises";
import os from "node:os";
import path from "node:path";
import { execFileSync } from "node:child_process";
import test from "node:test";
import { fileURLToPath } from "node:url";

const testDir = path.dirname(fileURLToPath(import.meta.url));
const helper = path.resolve(testDir, "../src/admin-panel/credential-store.ps1");
const recoveryCli = path.resolve(testDir, "../src/admin-panel/raya-credential-recovery.ps1");
const windowsRoot = process.env.SystemRoot || "C:\\Windows";
const powershell = path.join(windowsRoot, "System32", "WindowsPowerShell", "v1.0", "powershell.exe");
const powershellModulePath = path.join(windowsRoot, "System32", "WindowsPowerShell", "v1.0", "Modules");

function run(mode, localAppData, input) {
  return execFileSync(powershell, ["-NoProfile", "-NonInteractive", "-ExecutionPolicy", "Bypass", "-File", helper, "-Mode", mode], {
    encoding: "utf8", windowsHide: true, timeout: 10000, maxBuffer: 8192, stdio: ["pipe", "pipe", "pipe"],
    env: { ...process.env, LOCALAPPDATA: localAppData, PSModulePath: powershellModulePath },
    ...(input === undefined ? {} : { input })
  });
}

test("DPAPI credential store supports missing, replace, verify, read and backup without touching the user store", { skip: process.platform !== "win32" }, async t => {
  const temp = await fs.mkdtemp(path.join(os.tmpdir(), "raya-credential-test-"));
  t.after(() => fs.rm(temp, { recursive: true, force: true }));
  const status = JSON.parse(run("Status", temp));
  assert.equal(status.exists, false);
  assert.equal(status.decryptable, false);

  const first = "runtime-test-key-0123456789-abcdefghijkl";
  const saved = JSON.parse(run("Replace", temp, first));
  assert.equal(saved.saved, true);
  assert.equal(saved.length, first.length);
  assert.equal(saved.backupCreated, false);
  const readableStatus = JSON.parse(run("Status", temp));
  assert.equal(readableStatus.exists, true);
  assert.equal(readableStatus.decryptable, true);
  assert.equal(run("Read", temp), first);

  const second = "runtime-test-key-replacement-9876543210-zyxwvuts";
  const replaced = JSON.parse(run("Replace", temp, second));
  assert.equal(replaced.saved, true);
  assert.equal(replaced.backupCreated, true);
  assert.ok(replaced.backupName.startsWith("control-plane-key.dpapi.backup-"));
  assert.equal(run("Read", temp), second);

  assert.throws(() => run("Replace", temp, "short"), /api_key_length_invalid/);
  assert.equal(run("Read", temp), second);
});

test("standalone recovery CLI reports credential status without the Admin Panel", { skip: process.platform !== "win32" }, async t => {
  const temp = await fs.mkdtemp(path.join(os.tmpdir(), "raya-credential-cli-test-"));
  t.after(() => fs.rm(temp, { recursive: true, force: true }));
  const output = execFileSync(powershell, ["-NoProfile", "-ExecutionPolicy", "Bypass", "-File", recoveryCli, "-Action", "Status"], {
    encoding: "utf8", windowsHide: true, timeout: 15000, maxBuffer: 8192,
    env: { ...process.env, LOCALAPPDATA: temp, PSModulePath: powershellModulePath }
  });
  const status = JSON.parse(output);
  assert.equal(status.exists, false);
  assert.equal(status.decryptable, false);
  const diagnosisOutput = execFileSync(powershell, ["-NoProfile", "-ExecutionPolicy", "Bypass", "-File", recoveryCli, "-Action", "Diagnose"], {
    encoding: "utf8", windowsHide: true, timeout: 20000, maxBuffer: 8192,
    env: { ...process.env, LOCALAPPDATA: temp, PSModulePath: powershellModulePath }
  });
  const diagnosis = JSON.parse(diagnosisOutput);
  assert.equal(diagnosis.credential.exists, false);
  assert.equal(diagnosis.apiAuthentication.authenticated, null);
  assert.equal(diagnosis.apiAuthentication.error, "api_key_missing");
});

test("standalone recovery CLI securely prompts and replaces an isolated DPAPI credential", { skip: process.platform !== "win32" }, async t => {
  const temp = await fs.mkdtemp(path.join(os.tmpdir(), "raya-credential-cli-replace-"));
  t.after(() => fs.rm(temp, { recursive: true, force: true }));
  const driver = path.join(temp, "prompt-driver.ps1");
  const testKey = "isolated-cli-test-key-1234567890-abcdefghijkl";
  const quotedCli = "'" + recoveryCli.replace(/'/g, "''") + "'";
  await fs.writeFile(driver, `$env:LOCALAPPDATA = '${temp.replace(/'/g, "''")}'\n\nfunction Read-Host { param([string]$Prompt, [switch]$AsSecureString) ConvertTo-SecureString -String '${testKey}' -AsPlainText -Force }\n& ${quotedCli} -Action Replace\nif ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }\n`, "utf8");
  const output = execFileSync(powershell, ["-NoProfile", "-ExecutionPolicy", "Bypass", "-File", driver], { encoding: "utf8", windowsHide: true, timeout: 20000, maxBuffer: 8192, env: { ...process.env, LOCALAPPDATA: temp, PSModulePath: powershellModulePath } });
  const saved = JSON.parse(output);
  assert.ok(!output.includes(testKey), "CLI output must never echo the submitted key");
  assert.equal(saved.saved, true);
  assert.equal(saved.backupCreated, false);
  assert.equal(run("Read", temp), testKey);
});
