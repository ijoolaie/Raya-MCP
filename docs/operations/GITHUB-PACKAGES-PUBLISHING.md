# Private package publishing — GitHub Packages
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

## First-time repository setup
1. Commit and push the prepared changes to ijoolaie/Raya-MCP (not performed by this staging task).
2. Ensure GitHub Actions are enabled and permitted to create packages.
3. After the first publication, confirm each package is private and access is limited to intended collaborators.
4. If prompted, link each package to ijoolaie/Raya-MCP.
5. Create and push packages-v<version> only after release review. Manual dispatch does not publish. Set verify_only=true to run authenticated installation acceptance for an already-published version; tag pushes remain the only publishing trigger.

## Installing from a local machine
Configure npm for the @ijoolaie scope:
    @ijoolaie:registry=https://npm.pkg.github.com
    //npm.pkg.github.com/:_authToken=\${GITHUB_PACKAGES_TOKEN}
    always-auth=true

Set GITHUB_PACKAGES_TOKEN outside source control to a classic personal access token with read:packages and access to the private repository/package. Never commit the token or a populated .npmrc.
    npm install @ijoolaie/mcp-core
    npm install @ijoolaie/local-mcp
    npm install @ijoolaie/bridge
    npm install @ijoolaie/stack

## Important release behavior
GitHub Packages has no dry-run that proves remote authorization or package creation without publishing. Local npm pack --dry-run and modular clean-install tests validate package contents and dependencies, but first remote publication is a separate deliberate action. Package versions are immutable in normal use; increment versions before retrying an already-published version.
## Registry installation acceptance - 2026-12-05

The publishing workflow now has a post-publish registry_acceptance job. It installs the exact four-package version from GitHub Packages into an isolated temporary consumer project using a job-scoped GITHUB_TOKEN with packages: read, verifies installed package names/versions and imports Core / Bridge / Stack APIs, then runs the packaged Local MCP STDIO and Bridge Admin Panel consumer smoke tests. The npm cache is isolated and both temporary directories are removed on completion. See GITHUB-PACKAGES-ACCEPTANCE.md.

For an already-published version, dispatch the workflow with verify_only=true after this workflow change reaches the default branch. Manual dispatch never publishes; tag pushes are the only publishing trigger. Local Windows validation cannot authenticate to the private Registry, so the authenticated Registry install remains pending hosted CI evidence. Package visibility/access-list review remains a separate manual gate.
