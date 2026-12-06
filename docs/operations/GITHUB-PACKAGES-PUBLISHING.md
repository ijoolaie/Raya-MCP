# GitHub Packages publishing

Four independently versioned npm packages use the repository owner's scope:
- @ijoolaie/mcp-core
- @ijoolaie/local-mcp
- @ijoolaie/bridge
- @ijoolaie/stack

Registry: https://npm.pkg.github.com
Each package manifest declares publishConfig.registry and links to https://github.com/ijoolaie/Raya-MCP. The package scope matches the GitHub owner ijoolaie; @raya/* is not used because that scope does not match this repository owner.

## Automated publishing

Workflow: .github/workflows/publish-github-packages.yml
- Trigger: push a tag named packages-v<stack-version> or manually dispatch the workflow for verification only (see the verify_only input below).
- Requires the tag version to match packages/raya-stack/package.json.
- Runs npm ci and npm run verify:modular before publishing.
- Publishes Core, Local MCP, Bridge, then Stack.
- Uses GITHUB_TOKEN with contents: read and packages: write; no long-lived PAT is stored.
- Does not create tags, releases, commits, or push changes.
- The first publication was completed from tag packages-v0.1.0. Workflow run #47533407391 published all four 0.1.0 packages successfully.

## Post-publication checks

1. Confirm GitHub Actions are enabled and permitted to create packages.
2. Review each package's visibility and access list in GitHub; the hosted workflow's successful authenticated install does not establish anonymous visibility or the intended collaborator list.
3. If prompted, link each package to ijoolaie/Raya-MCP.
4. For an already-published version, set verify_only=true in workflow_dispatch to run authenticated installation acceptance. Manual dispatch does not publish; tag pushes remain the only publishing trigger.

## Installing from a local machine

Configure npm for the @ijoolaie scope:
    @ijoolaie:registry=https://npm.pkg.github.com
    //npm.pkg.github.com/:_authToken=${GITHUB_PACKAGES_TOKEN}
    always-auth=true

Set GITHUB_PACKAGES_TOKEN outside source control to a classic personal access token with read:packages and access to the target package. Never commit the token or a populated .npmrc.
    npm install @ijoolaie/mcp-core
    npm install @ijoolaie/local-mcp
    npm install @ijoolaie/bridge
    npm install @ijoolaie/stack

## Important release behavior

GitHub Packages has no dry-run that proves remote authorization or package creation without publishing. Local npm pack --dry-run and modular clean-install tests validate package contents and dependencies, but first remote publication is a separate deliberate action. Package versions are immutable in normal use; increment versions before retrying an already-published version.

## Registry installation acceptance — 2026-12-05

The publishing workflow has a post-publish registry_acceptance job. It installs the exact four-package version from GitHub Packages into an isolated temporary consumer project using a job-scoped GITHUB_TOKEN with packages: read, verifies installed package names/versions and imports Core / Bridge / Stack APIs, then runs the packaged Local MCP STDIO and Bridge Admin Panel consumer smoke tests. The npm cache is isolated and both temporary directories are removed on completion. See GITHUB-PACKAGES-ACCEPTANCE.md.

The post-merge verify-only run #47537526562 completed successfully: modular verification and authenticated installation/smoke checks passed for all four already-published v0.1.0 packages; the publish job was skipped, so no republish occurred. A local replay using the existing GitHub CLI credential was rejected because its scopes were insufficient; no credential was exposed or changed. The successful hosted workflow used its scoped GITHUB_TOKEN. Clean-machine interactive setup, external MCP client configuration, and upgrade/rollback remain separate acceptance gates.
