# npm package artifact boundary — 2026-12-06

## Decision

The `@ijoolaie/bridge` package uses an explicit top-level source-file allowlist rather than including the entire `src` tree. The allowlist includes the current admin-panel module files (`.mjs`, `.ps1`, and `.html`) and connector module files (`.mjs`), plus the README and example configuration files.

Nested helper directories and compiled native artifacts are not part of the package contract. This is intentional: a local untracked directory under `src/admin-panel/privileged-helper/` was observed to enter a local `npm pack --dry-run` when the manifest included all of `src`.

## Automated guard

The modular-package acceptance script inspects the JSON file manifest returned by each `npm pack`. It fails if any package tarball contains a compiled/native artifact (`.exe`, `.dll`, `.node`, `.pdb`, or `.obj`) or a `privileged-helper` directory.

This validates the actual package file list rather than relying only on source-tree status or manifest review.

## Release rule

Do not publish from a dirty working tree. Publish only from a reviewed, clean commit/tag after the modular package acceptance job succeeds. For manual release preparation, inspect the `npm pack --dry-run --json` file list before publishing.

## Scope and limitations

- No helper executable is included, installed, or run by this change.
- No local configuration, workspace root, service, or ACL is modified.
- The allowlist reflects the current tracked source tree; future package files must be added deliberately.
- A successful CI result is evidence for the checked commit and workflow only; it is not a production security certification.
