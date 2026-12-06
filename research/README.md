# Raya MCP research workspace

This directory contains non-production research artifacts that support security and Broker design decisions. It is not part of the runtime dependency graph or the published npm package payloads.

## Local research corpus

- `broker-prototype-v2-20261106/` — local Broker v2 prototype, build scripts, native tests, logs and model-checking evidence. This corpus was moved here from the repository root on 2026-12-05 without deleting its contents.
- The large local corpus is ignored by Git to prevent accidental staging of generated binaries, logs, TLC traces and experimental code. Only this README and intentionally reviewed research documents belong in the remote repository.

## Preserved external archives

- `D:\Work\project\Raya-MCP` is a non-Git archive containing an additional Broker prototype snapshot and `TLAPlus\tla2tools.jar`. It remains preserved outside the canonical root. The local move operation rejected cross-root transfer of the JAR; no copy or deletion was performed.
- `C:\Users\Ali\Raya-Local-MCP-staging-20261126` is a historical staging repository with dirty worktrees whose Git metadata points into its own repository directory. Do not move it without a complete worktree-metadata migration.

## Production boundary

Native Broker Phase 1 remains NOT ACCEPTED and Production filesystem confinement remains NO-GO. Research code must not be integrated into Production handlers or described as a supported capability without a separately approved implementation and operation-level acceptance process.

For active worktree policy, see [workspace organization](../docs/WORKSPACE-ORGANIZATION-2026-12-05.md).