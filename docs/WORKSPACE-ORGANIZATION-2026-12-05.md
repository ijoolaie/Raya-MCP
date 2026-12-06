# Raya MCP workspace organization — 2026-12-05

## Canonical root

The canonical Git repository is:

`C:\Users\Ali\local-mcp-bridge`

Remote: `https://github.com/ijoolaie/Raya-MCP`
Default branch: `main`
Observed remote `main` at the start of this consolidation: `b6e8703b616d752f10f6d658a172458b58f56050`.

The folder `D:\Work\project\Raya-MCP` is not a Git repository. It contains a separate Broker prototype corpus and TLA+ model-checking artifacts. The folder `C:\Users\Ali\Raya-Local-MCP-staging-20261126` is a legacy staging workspace with uncommitted Broker research, not the canonical repository. It is inactive for this consolidation but its contents and dirty worktrees are preserved.

## Active repository layout

| Path | Responsibility |
|---|---|
| `packages/raya-mcp-core/` | Shared MCP contracts, server/client and transport APIs |
| `packages/raya-local-mcp/` | Local MCP runtime and local capability handlers |
| `packages/raya-bridge/` | Bridge connector and Admin Panel |
| `packages/raya-stack/` | Integrated distribution meta-package |
| `docs/` | Product, architecture, security, operations, acceptance and handoff documentation |
| `.native-probe/` | Isolated native filesystem/security probes; not production runtime |
| `research/` | Broker v2 and other non-production research |
| `.worktrees/` | All active worktrees created from this canonical Git repository |
| `.github/` | CI, package publishing workflows and repository agent guidance |
| `assets/` | Raya MCP branding assets |
| `scripts/` | Repository verification and maintenance scripts |

On 2026-12-05, the local root-level `broker-prototype-v2-20261106/` directory was moved, without deleting its contents, to `research/broker-prototype-v2-20261106/`. The new research path is local-only and is excluded from accidental staging.

## Preserved local-only content

The following are intentionally not product source and remain excluded from remote commits:

- `node_modules/`, build/cache outputs, generated binaries and temporary test fixtures.
- `tools/` and `workspaces/`, which contain unrelated local user data.
- Local runtime configuration, panel configuration, YAML/JSON backups, credentials and key material.
- Tunnel downloads, logs, archives, and diagnostic traces.
- Dated backups and legacy stage directories.

Do not delete these items as part of cleanup. Do not stage them merely because they are inside the canonical root.

## Preserved legacy workspaces

### Staging snapshot

`C:\Users\Ali\Raya-Local-MCP-staging-20261126` contains a historical source snapshot and multiple Git worktrees, including dirty Broker Phase 1 work. Its worktree `.git` pointer files reference the staging repository's internal `.git/worktrees` paths. Moving the directory without a planned Git metadata migration would break those worktrees. It is therefore preserved in place and is not used as the active development root for this consolidation.

### D-drive research archive

`D:\Work\project\Raya-MCP` contains a separate Broker prototype directory and `TLAPlus\tla2tools.jar`. It has no `.git` directory. The archive is preserved in place. The attempted cross-drive move of `tla2tools.jar` was rejected because the local file-move operation is restricted to one configured workspace root; an empty destination placeholder exists at `research/TLAPlus/`, but no file was transferred. Do not claim the TLA+ tool was consolidated under the canonical root. Generated TLC traces, binary outputs and model-checking artifacts are not copied wholesale into the distributable repository.

## Worktree discipline

- New active worktrees must be created under `.worktrees/` inside the canonical repository.
- Keep each research/feature branch isolated.
- Do not move a Git worktree independently of its owning repository metadata.
- Do not delete or prune historical worktrees until their branch, dirty state, and retained artifacts have been reconciled explicitly.

## Exclusions and boundaries

AI-Employee is a separate project and is not included in this repository organization. The current Codex/Raya MCP runtime configuration and active Tunnel Client/Panel are machine-local; this workspace reorganization does not change them.

## Continuation update — 2026-12-06

- The clean linked worktree previously located at `C:\Users\Ali\Raya-MCP-pr-modular-20261126` was moved using Git's worktree-aware move operation to `.worktrees/raya-mcp-pr-modular-20261126`. Before the move, branch `feature/modular-packages-pr-20261126` had a clean working tree at `11b8eb0d181ff3055ece8865e116533cada23fa2` (five commits behind its remote-tracking branch). After the move, `git worktree list --porcelain` reports the destination path, the source path is absent, and the destination has the same branch/HEAD and remains clean.
- The broken/prunable worktree registration under `node_modules/.cache/raya-pr-validation-20261126` remains untouched; Git reports its worktree gitdir pointer refers to a missing location. It is not safe to relocate or prune without recovering its original metadata.
- `D:\Work\project\Raya-MCP` remains a non-Git research archive containing the Broker prototype corpus and `TLAPlus/tla2tools.jar`. The legacy staging workspace at `C:\Users\Ali\Raya-Local-MCP-staging-20261126` remains in place because its linked worktree metadata refers to staging-internal Git paths. Neither archive was moved, copied or deleted.