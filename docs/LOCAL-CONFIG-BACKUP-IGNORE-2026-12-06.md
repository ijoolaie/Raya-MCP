# Local panel configuration backup ignore rule — 2026-12-06

## Decision

Ignore local dated backups matching `raya-admin-panel/panel-config.json.backup-*` in Git. The existing ignore rules cover the active `panel-config.json` and `panel-config.*.json` names, but do not match the additional `.backup-<date>` suffix.

## Scope

- This is a repository hygiene guard against accidentally staging local runtime configuration backups.
- The rule is intentionally limited to the panel configuration backup filename pattern.
- Existing local backup files are not deleted, moved, read, or modified by this change.
- Active panel configuration ignore rules remain unchanged.

## Validation

The pull request CI validates the commit. Local workspace state is preserved; no local checkout or runtime configuration is rewritten as part of this repository change.
