# Dependency security review — updated 2026-11-27

## Current status

### Phase 6 verification — 2026-12-01

A fresh staging-host npm audit --json completed with exit code 0 and reported zero vulnerabilities (213 production dependencies; 222 total including optional dependencies). npm ls --all --depth=3 completed with exit code 0 and showed the expected workspace dependency direction and pinned overrides. One SDK optional dependency (@cfworker/json-schema) was not installed; npm classified it as optional and the audit/tests remained successful.

This is a point-in-time registry audit for the current lockfile and does not query GitHub Dependabot. Alert #1 status remains unverified; do not claim the GitHub alert is closed. The current phase does not publish packages or change dependency versions.

**The dependency remediation is present on the default branch; the GitHub alert state is not independently verified.**

The default-branch `package.json` contains these overrides:

- `archiver`: `8.0.0`
- `unzipper`: `0.12.5`
- `minimatch`: `11.0.1`
- Existing `uuid`: `11.1.1`

The changes were first validated on `security/minimatch-remediation`. The modular package update was subsequently merged through PR #8 on 2026-11-26 (merge commit `736baad87491ddabfa3c775e6add07e7e3754aef`). The PR's Windows / Node.js 22 workflow completed successfully, including its `npm audit` step.

This is evidence that the merged change passed the PR CI path. It is **not** a direct query of the current GitHub Dependabot alert, and this document does not claim that alert #1 is closed. Confirm its state under GitHub Security before recording the advisory as fully resolved.

- Repository alert: https://github.com/ijoolaie/Raya-MCP/security/dependabot/1
- Advisory: https://github.com/advisories/GHSA-g3hv-75wg-m249
- CVE: CVE-2026-118764
- Affected range: `minimatch < 11.0.1`
- Patched version: `11.0.1`

## Remediation rationale

A global `minimatch@11.0.1` override by itself was rejected after an executable `glob@7` sync smoke test failed because that older major depends on the legacy Minimatch internal structure. The selected remediation upgrades the legacy transitive consumers together:

- `archiver@8.0.0`
- `unzipper@0.12.5`
- `minimatch@11.0.1`

This removes the old `glob@7` / `rimraf@2` path from the ExcelJS dependency tree while retaining the existing `uuid@11.1.1` override.

## Historical verification evidence

Environment: Windows, Node.js v22.23.2, npm 10.9.8.

The remediation branch recorded the following checks:

- `npm install --ignore-scripts` completed successfully and updated the lockfile.
- `npm ls minimatch glob archiver archiver-utils readdir-glob unzipper rimraf --all` showed the upgraded Archiver 8 / readdir-glob 3 / minimatch 11 / Unzipper 0.12.5 path for ExcelJS.
- `npm audit` reported zero vulnerabilities on the candidate branch.
- XLSX round-trip smoke passed: create workbook, write buffer, reopen, read B2=42.
- `npm run lint` and `npm test` passed on the candidate branch.
- A clean-checkout install verified `npm ci --ignore-scripts`, `npm audit`, lint and tests on that branch.
- PR #8 Windows CI also completed successfully after the modularization merge.

These results should be read with their stated branch and run context; they are not a live query of Dependabot's alert state.

## Historical remaining action (superseded by the 2026-12-01 owner-verified alert view)

Check GitHub Security alert #1. If it is still open, inspect its affected package instances and confirm the default-branch dependency graph before dismissing or closing it. Do not manually dismiss it solely because the package overrides are present.

## Historical security boundary (superseded by the 2026-12-01 phase closeout records)

This dependency remediation does not change the filesystem-security assessment. Phase 1 filesystem confinement remains **IN PROGRESS / NOT ACCEPTED**; native filesystem prototypes remain test-only; Production integration remains **NO-GO** pending the separate filesystem acceptance gates.

### GitHub Dependabot alert state — owner-verified UI evidence (2026-12-01)

The owner supplied the repository GitHub Security > Dependabot alerts is:open view, which explicitly displayed “No open alerts. There are no open Dependabot alerts for this repository.” The closed-alert view showed seven closed alerts. Therefore the repository had zero open Dependabot alerts at the time of inspection, and no unresolved open Critical/High Dependabot advisory remained for the Phase 6 exit gate.

This does not establish the individual resolution state of alert #1; it is not described here as fixed or closed. The separate npm audit --json result is a point-in-time audit of the current lockfile/registry snapshot and independently reported zero vulnerabilities. The two evidence sources are not conflated.
### Current lockfile note — 2026-12-01

The current staging lockfile refreshes the transitive cross-spawn package from 7.0.6 to 7.1.2. The Phase 6 npm audit snapshot reported zero vulnerabilities. This is a lockfile/registry snapshot, not a guarantee against future advisories.
### Post-closeout advisory — GHSA-ghv9-86vm-4v8m (2026-12-01)

GitHub's response to the feature-branch push reported one vulnerability on the default branch and linked Dependabot alert #9. The alert detail itself was not available through the connected GitHub read operations. An isolated npm audit of main SHA c967dcb104acbc33b8a4af8087747e8f1c2a8648 identified cross-spawn 7.0.6 as the only vulnerable dependency: GHSA-ghv9-86vm-4v8m / CVE-2026-137199, command injection on Windows when spawning batch files. npm audit classifies the finding Critical; affected range >=7.0.0 <7.1.0; patched version 7.1.0.

The feature branch lockfile is already at cross-spawn 7.1.2 and npm audit on that branch reports zero vulnerabilities. The earlier “No open alerts” UI observation predates this newly published advisory and is historical, not current repository-wide status. Alert #9's exact state and GitHub severity mapping remain unverified. Main has not been changed and no PR has been opened or merged.