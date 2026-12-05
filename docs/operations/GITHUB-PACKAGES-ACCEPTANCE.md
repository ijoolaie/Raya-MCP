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

- Local checks can validate script syntax and the existing modular package suite, but cannot prove private Registry access without GitHub Actions credentials.
- A successful authenticated install proves that the workflow token can read and install the packages. It does not by itself establish package visibility for anonymous users or prove the intended collaborator access list; review package visibility/access settings separately.
- Clean-machine interactive setup, upgrade/rollback, and external MCP client configuration remain separate acceptance gates.
