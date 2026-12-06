# Published GitHub Packages acceptance

## Scope

This acceptance is separate from the repository's local workspace/tarball checks. It creates a disposable consumer project and installs the published packages from GitHub Packages using the workflow-scoped `GITHUB_TOKEN`.

## Automated checks

Workflow: `.github/workflows/publish-github-packages.yml`.

- After a tag-triggered publish job succeeds, `registry_acceptance` runs with only `contents: read` and `packages: read`.
- The workflow configures the `@ijoolaie` npm scope for `https://npm.pkg.github.com`.
- The acceptance script installs all four packages at the exact version declared by the checked-out Stack manifest into a temporary consumer project, using a separate empty npm cache.
- It verifies each installed package name and version, imports Core / Bridge / Stack APIs, starts the packaged Local MCP server over STDIO and checks its expected tools, then starts the packaged Bridge Admin Panel and verifies authenticated endpoint discovery and tool invocation.
- The temporary consumer project and npm cache are removed in a `finally` block.
- The script requires `NODE_AUTH_TOKEN`; it never prints the token and redacts it from captured npm failure output.

## Verify an already-published version

After this change is merged to the default branch, use the workflow's `workflow_dispatch` trigger with `verify_only=true`. This runs repository verification and the Registry consumer acceptance without invoking the publish job. The default manual-dispatch value is false and does not publish anything.

A tag push remains the only publishing trigger. The Registry acceptance job runs only after the publish job succeeds.

## Evidence and limitations

- Initial hosted verify-only run #47536098799 successfully authenticated and installed all four published v0.1.0 packages, but its consumer smoke exposed a script-location module-resolution issue. The publish job was skipped; no republish occurred.
- PR #31 fixed the harness by copying the Local MCP STDIO and Bridge consumer smoke scripts into the isolated consumer root before execution. PR #31 passed CI and was squash-merged to `main` as `224d6d5b80517c70879708d13af82017c90d501f`.
- Post-merge hosted verify-only run #47537526562 completed successfully. The modular verification job passed, the authenticated Registry consumer installation and smoke job passed, and the publish job was skipped. This verifies installation of all four already-published v0.1.0 packages and execution of the consumer smoke checks without republishing.
- The local replay using the existing GitHub CLI credential was previously denied by GitHub Packages because that credential lacked the required package scopes; no token was exposed or changed. The successful hosted run used the workflow-scoped `GITHUB_TOKEN`.
- Successful authenticated installation proves that the workflow token can read and install the packages. It does not by itself establish package visibility for anonymous users or prove the intended collaborator access list; review package visibility/access settings separately.
- Clean-machine interactive setup, upgrade/rollback, and external MCP client configuration remain separate acceptance gates.