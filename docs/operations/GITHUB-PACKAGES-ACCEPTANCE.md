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

- Hosted verify-only run #47536098799 successfully installed all four published v0.1.0 packages with `GITHUB_TOKEN`; the publish job was skipped, so no republish occurred.
- The first hosted run then failed in the consumer smoke because the smoke scripts were invoked from the repository checkout path. Node resolved imports relative to that path and could not find the SDK dependency in the isolated consumer. The harness was corrected to copy both smoke scripts into the temporary consumer root before execution. This correction is local and awaits a follow-up PR and hosted rerun.
- A local replay using the existing GitHub CLI credential was denied by GitHub Packages because that credential lacks the required package scopes; no token was exposed or changed. The workflow-scoped `GITHUB_TOKEN` remains the intended test credential.
- A successful authenticated install proves that the workflow token can read and install the packages. It does not by itself establish package visibility for anonymous users or prove the intended collaborator access list; review package visibility/access settings separately.
- Clean-machine interactive setup, upgrade/rollback, and external MCP client configuration remain separate acceptance gates.
