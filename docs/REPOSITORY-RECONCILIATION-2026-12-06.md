# Repository reconciliation — 2026-12-06

**Reference point:** GitHub `main` at `27977dc4d10bb33da687a91cb497438145ec8e68` (PR #41 merge). This is a read-only inventory of repository/worktree state, except for the additive local ignore-rule correction and the documentation reconciliation in this branch. No product feature was added and no file was deleted.

## 1. Remote authoritative state

- PR #39 (CI concurrency) is merged as `fc013ebc3a4e424cf9f1456a1f1482504722ef0d`.
- PR #40 (npm package artifact boundary) is merged as `1343cad5e74773f41255be2e9910ef0b4ed7c987`. PR CI run `47648109478` and post-merge `main` run `47649708545` succeeded.
- PR #41 (dated Admin Panel backup ignore rule) is merged as `27977dc4d10bb33da687a91cb497438145ec8e68`. PR CI run `47649908751` succeeded. Latest post-merge `main` CI run `47650881554` completed successfully, including package-boundary verification, clean-install profiles, MCP tests and format tests.
- The remote `.gitignore` now includes `raya-admin-panel/panel-config.json.backup-*`.
- Open Draft research PRs remain #15–#20 and #28. They are intentionally not merged: comparing `main` as base with each PR branch as head shows #15 +10/-7, #16 +4/-7, #17 +3/-7, #18 +3/-7, #19 +13/-7 and #20 +39/-7 commits ahead/behind relative to `main`. PR #28 is three commits ahead of its PR #20 research base. These are research/test branches, not production acceptance.
- The GitHub branch listing reports `main` as unprotected. This is a repository-governance observation, not a change made in this reconciliation.

## 2. Canonical local checkout

Path: `C:\Users\Ali\local-mcp-bridge`

- Branch/HEAD: `security/hardlink-alias-policy-probe` at `017f08fabe88be725be5c2834bd5f15983cade7b`, tracking the same remote branch head. Its associated PR #2 is closed and was not merged.
- GitHub comparison against current `main`: this branch has 9 commits not in `main`; current `main` has 26 commits not in this branch. Do not treat this checkout as a local `main` mirror or fast-forward it over the working tree.
- Working tree at initial inventory: 30 modified tracked files and 175 untracked files; zero staged paths and zero deleted paths. Initial tracked diff summary: 30 files, 1,439 insertions and 1,315 deletions (later append-only documentation notes increase this baseline). After adding the dated-backup ignore rule, 174 remain visible as untracked; the backup still exists and is now ignored. The remaining untracked material spans native probes/research, documentation, package/admin-panel source and tests, assets and launchers.
- The tracked Admin Panel server changes include credential-store/DPAPI recovery, diagnostics, endpoint-profile CRUD, tunnel lifecycle handling and privileged-helper integration. Related helper sources/tests are untracked. The local server contains privileged-helper routes that are absent from the current remote-main server. These changes are not a reviewed, committed mainline release and must not be bulk-merged.
- The local Bridge manifest currently uses the broad `"files": ["src"]` package boundary. The local helper directory contains four ignored executable artifacts (`RayaHelperInstaller.exe`, `RayaHelperLauncher.exe`, `RayaJournalWriterPrototype.exe`, `RayaPrivilegedHelper.exe`). Earlier local `npm pack --dry-run` evidence showed helper executables entering a local package. Do not publish from this dirty checkout. Remote `main` has the narrower explicit package allowlist and a verifier that rejects helper paths and executable/native extensions. The local root package manifest also overrides `minimatch` to `11.0.8` while remote `main` uses `11.0.10`; the local lockfile likewise resolves `11.0.8` versus remote `11.0.10`. Local Hono is `4.13.23` versus remote `4.13.22`; `@hono/node-server` and `cross-spawn` match at `2.1.11` and `7.1.2` respectively.
- The local `start-mcp-stdio.cmd` explicitly enables `MCP_ENABLE_POWERSHELL=true`; its configured root list includes AI-Employee paths. Remote `main` instead uses a generic launcher, does not set this opt-in and defaults the root to the repository directory only when no roots are supplied. The running local MCP configuration also reports arbitrary PowerShell enabled and `shellIsSandboxed=false`. This is a high-risk local configuration. It was not changed here; do not use arbitrary PowerShell for routine reconciliation and do not access AI-Employee.
- The local `.gitignore` was already dirty and lacked the newly merged dated-backup rule. The exact ignore pattern was added additively and verified. The backup file itself was preserved. After this correction, the only remaining line-level difference from remote `main` is its broader `broker-prototype-v2-*/` ignore pattern; that was not copied locally because it would hide the still-untracked research archive under `.native-probe`.
- Local `HANDOFF.md` is 18,890 bytes versus 28,679 bytes on remote `main`; its latest section still says PR #39 is open. It is a separately modified local document, not a safe replacement for the remote handoff.

## 3. Linked worktrees

The local `.worktrees` directory contains 27 linked worktrees. The following have uncommitted state and remain preserved:

| Worktree | Uncommitted state | Additional finding |
|---|---:|---|
| `post-merge-status-reconciliation-20261205` | 4 modified tracked docs | Detached HEAD; 58 insertions / 17 deletions |
| `pr20-async-framed-transport-20261205` | 1 modified doc | Local HEAD is 10 commits behind the current remote PR #28 head |
| `pr20-iocp-transport-20261205` | 4 modified tracked + 3 untracked | Local-only experimental branch; no matching remote branch |
| `reconciliation-main-20261205` | 1 untracked `.acceptance/` directory | Contains `route-c-connector-smoke.mjs`, `route-c-mcp-fixture.mjs` and `route-c-panel-api-acceptance.mjs`; branch is the already merged Admin Panel endpoint-profile branch |
| `stage5` | 18 modified tracked + 164 untracked | 1,394 insertions / 65 deletions; extensive Stage 5.18/5.20 prototype, tests and validation evidence |

Other observations:

- `admin-panel-credential-recovery-20261204` is clean, but its upstream branch is gone after PR #24 was merged. Preserve this historical worktree.
- `raya-mcp-pr-modular-20261126` is clean, but its former remote branch is absent after the modularization PR was merged. Preserve the snapshot; do not infer that it is a current `main` checkout.
- The clean `docs-pr-sync`, `docs-release-status-reconciliation` and `pr37-merge-handoff-sync` worktrees are historical, squash-merged documentation branches. Their ahead/behind figures are branch-snapshot divergence, not uncommitted work. Their local remote-tracking `main` refs lag the live GitHub `main` by several commits.
- The clean PR14–PR20/PR28 sync worktrees track research branches; they are not mainline worktrees. The `pr20-hardening` local helper branch's commit `254aba2` is already contained in remote PR #28's later head; it is not missing from that research branch.
- `main-verified-pr35` is a clean detached historical snapshot at `4a5a321`, not current `main`.
- No worktree was reset, pruned, deleted, staged or cleaned.

## 4. Other local paths

- `C:\Users\Ali\Raya-Local-MCP-staging-20261126` is not a Git repository. It is a preserved staging snapshot with source, research and package files.
- `D:\Work\project\Raya-MCP` is not a Git repository. Its root contains the `broker-prototype-v2-20261106` and `TLAPlus` archives. It is not a second clone or mirror; preserve it.
- No local `main` branch is currently checked out in the enumerated linked worktrees; the canonical checkout remains on the old PR #2 branch.

## 5. Documentation inconsistencies found

- Remote `HANDOFF.md` sections 14–15 contained superseded statements: PR #39 was described as open, PR #40 post-merge CI as in progress, and PR #41 CI as pending. All three PRs are now merged and the latest `main` CI is green.
- Remote `PROJECT-STATUS.md` still described PR #39 as pending.
- Remote `docs/CURRENT-STATUS.md` ended with an older PR #14/PR #36 checkpoint and did not reflect PRs #39–#41.
- Local `HANDOFF.md`, `PROJECT-STATUS.md` and `docs/PROJECT-DECISIONS-2026-12-06.md` still described PR #39 as pending. Local status/roadmap documents also contain older closeout snapshots; these historical records were not rewritten.
- This report and the appended checkpoint supersede those status statements without deleting historical evidence.

## 6. Actions and disposition

**Done**
- PR #41 merged after all required checks passed.
- The PR #41 ignore rule was added to the already-dirty local `.gitignore` without replacing its other rules.
- Current remote PR/branch/CI state and all 27 linked worktree statuses were inventoried.
- No tracked deletion, staging, reset, cleanup, executable launch, service/ACL/tunnel/credential operation or AI-Employee access occurred.

**Not done / deliberately deferred**
- No local dirty branch or research worktree was force-synchronized with `main`.
- No uncommitted feature/prototype was committed or merged.
- No Stage 5, privileged-helper or Native Broker prototype was promoted to production.
- Final integrated tests remain deferred to the project-end checkpoint.
- The local PowerShell configuration remains unchanged pending a separate explicit decision.

**Next safe sequence:** retain all dirty and historical worktrees; review the uncommitted Admin Panel/helper changes and Stage 5 artifacts in isolated copies; reconcile the stale local tracking refs using a clean mainline worktree; only then decide which evidence-backed documentation or code changes deserve separate PRs.
