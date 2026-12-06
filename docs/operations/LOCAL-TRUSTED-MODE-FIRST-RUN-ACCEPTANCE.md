# Local Trusted Mode — Clean-Machine First-Run Acceptance

**Status:** Planned / NOT RUN
**Target:** Published `@ijoolaie/local-mcp@0.1.0` over MCP STDIO on a clean Windows user profile or disposable Windows VM
**Related assessment:** [Local Trusted Mode readiness](../LOCAL-TRUSTED-MODE-READINESS-2026-12-06.md)

This is a manual acceptance protocol, not a claim that first-run acceptance has passed. Run it on a disposable or dedicated test machine/profile. Do not run it against the user's active production workspace, live tunnel, or existing Raya MCP configuration.

## Acceptance objective

Prove that a new user can install the published package, grant access to exactly one intended workspace, connect one external MCP client over STDIO, use representative tools, and confirm that unrelated paths and privileged capabilities remain unavailable by default.

## Preconditions

- Windows 10/11 x64, a supported Node.js version (package engine: Node.js >=20), and a clean test user/profile or disposable VM.
- A GitHub Packages identity with read access to the private package namespace, if the packages remain private. Never put a token in command history, a checked-in file, screenshots, logs or the test report.
- One disposable test workspace containing a harmless text fixture and one separate outside-root sentinel directory.
- One MCP client with documented support for local STDIO servers.
- Record Windows build, Node/npm versions, package registry visibility, client name/version, date, and test operator. Redact usernames and all credential material from shared evidence.

## Procedure

### 1. Verify package access

1. Confirm whether the four packages are visible to the intended audience and whether a new user can obtain read access.
2. Authenticate to GitHub Packages using the organization's approved credential mechanism. Do not create or paste a token into this document.
3. Install the exact published version in a fresh empty test directory:

```powershell
npm install @ijoolaie/local-mcp@0.1.0
```

4. Record the resolved package versions and installation result. Confirm that the Core dependency resolves to the compatible published version.
5. Do not use a workspace checkout or repository-relative package link for this test; the purpose is to test the published consumer package.

**Pass:** installation succeeds from the intended registry using the intended audience's access model, with exact package versions recorded.
**Fail/block:** package is inaccessible to the intended audience, requires an undocumented private setup, or resolves an unexpected version.

### 2. Configure one least-privilege workspace

Set the allowed root to the disposable workspace only:

```powershell
$env:MCP_ALLOWED_ROOTS = (Resolve-Path "C:\Path\To\Disposable\Workspace").Path
```

- Do not grant the user profile, home directory, drive root, Downloads, repository parent, archive directories, or unrelated projects.
- Do not set `MCP_ENABLE_POWERSHELL`.
- Do not set `MCP_HOST`, `MCP_PORT`, or an HTTP bearer token for this STDIO acceptance.
- Do not use `start-mcp-stdio.cmd` as a substitute for explicit configuration; verify the environment supplied by the MCP client itself.

**Pass:** exactly the intended root is configured and the Local MCP process starts without an implicit broad root.
**Fail/block:** an empty root, an unexpected default root, or an unrelated path is granted.

### 3. Connect the external MCP client

Use the package's published entry point and pass the single allowed root through the client's process environment. Example shape (replace the install path and workspace path with real test paths):

```json
{
  "mcpServers": {
    "raya-local": {
      "command": "node",
      "args": ["C:\\Path\\To\\Install\\node_modules\\@ijoolaie\\local-mcp\\src\\server.mjs"],
      "env": {
        "MCP_ALLOWED_ROOTS": "C:\\Path\\To\\Disposable\\Workspace"
      }
    }
  }
}
```

Restart/reload only the disposable test client's MCP configuration. Do not modify the user's live ChatGPT, desktop, tunnel, panel or service configuration as part of this checklist.

**Pass:** client establishes STDIO MCP initialization and lists the expected Local MCP tools without launching HTTP.
**Fail/block:** startup fails, client requires undocumented steps, or process startup binds an HTTP listener.

### 4. Functional smoke checks

Run only non-destructive calls against the disposable workspace:

- `workspace_roots`: returns only the explicitly configured workspace root.
- `list_directory`: lists the fixture directory.
- `file_read`: reads the known harmless fixture.
- `get_file_info`: reports metadata for that fixture.
- `start_search`: finds a known unique fixture string; then stop the search session.
- `get_config`: confirm effective non-secret configuration. Do not publish environment values or secrets.

Do not run arbitrary shell/PowerShell commands, destructive file operations, move/rename, overwrite, upload, or process-kill tests during this first-run acceptance.

**Pass:** each selected operation returns the expected fixture result and the search session is cleaned up.
**Fail/block:** a tool returns data outside the configured root, fails without a clear error, or leaves an unbounded session/process.

### 5. Negative boundary checks

- Attempt a read of the known outside-root sentinel by absolute path. It must be rejected.
- Attempt a traversal path from the allowed workspace to the sentinel. It must be rejected.
- Confirm the tool list does not expose `powershell_execute` when `MCP_ENABLE_POWERSHELL` is absent.
- Confirm no HTTP endpoint is configured or listening for this STDIO profile.
- Confirm no other workspace, user profile, archive, or drive root appears in the effective root list.

These checks establish only the tested behavior. They do not prove race-free TOCTOU/hard-link confinement or an OS sandbox.

**Pass:** all negative checks are rejected and no additional roots/capabilities appear.
**Fail:** any outside-root read succeeds, PowerShell appears unexpectedly, or HTTP is exposed.

### 6. Upgrade and rollback rehearsal

On the disposable installation only:

1. Record the installed package version and lockfile.
2. Upgrade only when a newer approved version exists; record the exact command and resulting version.
3. Verify that the MCP client can reconnect and repeat the representative smoke checks.
4. Reinstall the recorded prior version and verify reconnect/smoke behavior.
5. Do not overwrite or migrate the user's live configuration as part of this rehearsal.

**Pass:** upgrade and rollback are reproducible with no undocumented manual repair.
**Block:** no newer release exists; mark this gate NOT RUN rather than inventing an upgrade result.

## Evidence record

Complete this table only after the test is actually run:

| Field | Result |
|---|---|
| Test date / operator | NOT RUN |
| Windows build / Node / npm | NOT RUN |
| Intended audience and package access | NOT RUN |
| Exact package versions resolved | NOT RUN |
| MCP client and version | NOT RUN |
| Effective allowed roots | NOT RUN |
| STDIO initialization and tool discovery | NOT RUN |
| Functional smoke checks | NOT RUN |
| Outside-root / traversal rejection | NOT RUN |
| PowerShell absent by default | NOT RUN |
| HTTP listener absent | NOT RUN |
| Upgrade / rollback | NOT RUN |
| Overall result | **NOT RUN — release gate remains open** |

## Stop conditions and security limits

Stop immediately if the test unexpectedly accesses a non-test workspace, exposes credentials, starts or changes a live service/tunnel, binds HTTP beyond loopback, or requires broadening workspace permissions to proceed.

Local Trusted Mode runs under the Windows account that launches it. Process execution is not an OS sandbox. Filesystem checks are not accepted as race-free under adversarial namespace mutation. A single-user STDIO pass does not approve remote access, shared hosting, multiple independent principals, or Native Broker production claims.
