# Worktree Inventory and Preservation Register
**Snapshot date:** 2026-12-08 (UTC)
**Repository:** `ijoolaie/Raya-MCP`
**Canonical remote:** `origin/main`
**Current verified mainline:** `12fd695580c0579ddd9f3360944bfd7e01f7da1` (PR #59 squash merge; PR-head CI `47818297600` and post-merge main CI `47848287134` both passed).
## Purpose and operating rules
This register preserves the purpose, Git identity, observed working-tree state, and disposition of every worktree returned by `git worktree list --porcelain` on the snapshot date. It is an index, not a replacement for Git objects, commits, branches, or the actual files.
- Do not delete, prune, reset, clean, rebase, or force-update a worktree/branch merely to make it resemble `main`.
- A historical or research worktree does not need to be merged into `main` to preserve its history.
- Any dirty worktree is protected: inspect and classify its changes before proposing movement or integration.
- A detached worktree is retained as-is until its purpose and references are established.
- `origin/main` is the published reference. Local-only work is not automatically promoted.
- This inventory records the observed state; it does not claim that every branch has been reviewed for mergeability or that every research result is accepted.
- The cache worktree marked prunable by Git is intentionally retained pending a separate, explicit preservation decision.
## Summary
- **34 worktree entries observed:** 1 canonical checkout, 32 linked worktrees under `.worktrees`, and 1 cache worktree.
- **Current mainline baseline:** `origin/main` is `12fd695`. A clean verification worktree `.worktrees/mainline-authoritative-20261208` was created at this exact commit; `npm ci --ignore-scripts --no-audit --no-fund`, `npm test`, `npm run lint`, and `npm run verify:modular` passed. The previous PR #58 documentation worktrees and branches remain preserved.
- **Known high-preservation dirty worktrees:** canonical checkout, `.worktrees/stage5`, `.worktrees/reconciliation-main-20261205`, and detached `.worktrees/post-merge-status-reconciliation-20261205`. The async-framed and IOCP research worktrees are now clean snapshots.
- **Divergent clean documentation worktrees:** `docs-pr-sync`, `docs-release-status-reconciliation`, and `pr37-merge-handoff-sync`; preserve their commits, do not merge solely to reduce ahead/behind counts.
- **Open research PRs at snapshot:** #15, #16, #17, #18, #19, #20, and #28 (all Draft). Their status requires evidence-based review; no automatic merge.
- No worktree or file was deleted during this inventory.
## Worktree register
| # | Path (relative to repository root) | Branch / state | HEAD | Observed working-tree state | Disposition |
|---:|---|---|---|---|---|
| 1 | `.` | `security/hardlink-alias-policy-probe` | `017f08fabe88be725be5c2834bd5f15983cade7b` | **DIRTY, extensive; 9 commits ahead / 44 behind `origin/main`.** 29 tracked files modified and 175 untracked files. HEAD is exactly PR #2's head SHA. Many edits and prototype/docs/assets/research files. | **Protect as canonical local work.** PR #1 and PR #2 were both closed without merge on 2026-11-27; do not merge this 9-commit branch or its dirty worktree wholesale. No reset, checkout, clean, or broad staging. Review in place or copy+verify to an isolated worktree before any integration. |
| 2 | `.worktrees/admin-panel-credential-recovery-20261204` | `feature/admin-panel-credential-recovery-20261204` | `57e1b60d3c0625ce37c9f6c8cf48f79c54d1431c` | Clean; upstream shown as gone. | Historical feature worktree. Preserve branch/commit; inspect PR and refs before disposition. |
| 3 | `.worktrees/ci-concurrency-20261206` | `ci/concurrency-group-20261206` | `96de76f5053e81f713c685eba0d75daab06a17c6` | Clean; tracking branch present. | Historical/merged CI work. Preserve as evidence; no need to rebase. |
| 4 | `.worktrees/docs-pr-sync-20261206` | `docs/pr-branch-sync-20261206` | `769949fd3cb1ea411bb103ca4a7a0bd9fd4ff06c` | Clean; ahead 10 / behind 19 relative to tracked `origin/main`. | Divergent documentation history. Preserve; review unique commits only if a concrete missing change is identified. |
| 5 | `.worktrees/docs-release-status-reconciliation-20261205` | `docs/release-status-reconciliation-20261205` | `1772f75df44f764add60cbf3657ccae218f1e026` | Clean; ahead 2 / behind 23 relative to tracked `origin/main`. | Historical documentation branch. Preserve; no forced synchronization. |
| 6 | `.worktrees/local-trusted-mode-readiness-20261206` | `docs/local-trusted-mode-readiness-20261206` | `6134548ca84a1ec76a9e71f0994efb7d681dad94` | Clean; tracking branch present. | Retain readiness evidence; compare against merged mainline docs before any further action. |
| 7 | `.worktrees/local-trusted-release-20261205` | `raya/local-trusted-release-20261205` | `06fc8e02052c7a8ec6555d665630a8baebee66bf` | Clean; tracking branch present. | Preserve release worktree and evidence; no automatic merge. |
| 8 | `.worktrees/main-after-pr33-20261206` | `docs/final-handoff-sync-20261206` | `ccf5ff81afe6676db3a1572b50a9e3869c22702f` | Clean; tracking branch present. | Historical handoff checkpoint; retain. |
| 9 | `.worktrees/main-clean-reconciliation-20261206` | `docs/pr48-post-merge-ci-sync-20261206` | `e141bca5d056b98d4997348774fdf97cdeb60d3a` | Clean; tracking branch present. | Historical reconciliation checkpoint; retain. |
| 10 | `.worktrees/main-verified-20261206` | `docs/pr34-merge-handoff-20261206` | `2c5626b55c950cf74c5d50fb829c5a09c232fd4c` | Clean; tracking branch present. | Historical verification checkpoint; retain. |
| 11 | `.worktrees/main-verified-pr35-20261206` | detached HEAD | `4a5a321f880a0c5c1ac6b3bde78e6cb9555197d9` | Clean, detached. | Preserve exact commit; do not attach/delete until its purpose and branch references are checked. |
| 12 | `.worktrees/mainline-after-pr49-20261206` | `docs/pr49-post-merge-ci-sync-20261206` | `410919b7935f4d72ad1ae26b7e5fce38cac1532d` | Clean; tracking branch present. | Historical PR #50 checkpoint worktree; retain. |
| 13 | `.worktrees/mainline-after-pr50-20261206` | `docs/pr58-postmerge-inventory-sync-20261207` | `9da76204c6a7984d22280c6da4d1733671571dab` | Clean; post-PR #58 follow-up branch based on `origin/main`. | **Active documentation reconciliation worktree.** Previous PR #58 branch `docs/pr57-live-inventory-reconciliation-20261207` remains preserved at `a9d069c`. |
| 14 | `.worktrees/post-merge-doc-reconciliation-20261205` | `docs/post-merge-status-reconciliation-20261205` | `f0f3925cd3fc22dba18df55d6f602aa51d39857a` | Clean; tracking branch present. | Historical docs reconciliation; retain. |
| 15 | `.worktrees/post-merge-status-reconciliation-20261205` | detached HEAD | `0babf0f90acadcecfba3455cc5d7b9a45406a471` | **DIRTY:** four status/handoff documents modified (58 insertions / 17 deletions); no edits made during this pass. | Preserve exact detached state and edits. Do not overwrite with newer mainline docs; reconcile content separately if needed. |
| 16 | `.worktrees/post-publish-registry-acceptance-20261205` | `docs/record-registry-acceptance-success-20261205` | `bfa0fa4dd881084487b4f2dc4bc1f7520727033b` | Clean; tracking branch present. | Historical registry acceptance evidence; retain. |
| 17 | `.worktrees/pr14-sync-main-20261206` | `sync/pr14-main-20261206` | `aac2d86fba25d254f8cb8db0f5a3dff229dcdbed` | Clean; tracks `origin/docs/shared-client-isolation-mainline-20261127`. | Historical sync branch; preserve. |
| 18 | `.worktrees/pr15-sync-main-20261206` | `sync/pr15-main-20261206` | `25533c3bf10e06a4c9ab4f69c107acf20bd237af` | Clean; tracks research branch. | Preserve; related research PR #15 remains Draft/open. |
| 19 | `.worktrees/pr16-sync-main-20261206` | `sync/pr16-main-20261206` | `8831ff906914d42228c24a18f6c914821f22a083` | Clean; tracks research branch. | Preserve; related research PR #16 remains Draft/open. |
| 20 | `.worktrees/pr17-sync-main-20261206` | `sync/pr17-main-20261206` | `547a8b7a15f01b15e86cc0011b7c9a92d0f0a9e2` | Clean; tracks research branch. | Preserve; related research PR #17 remains Draft/open. |
| 21 | `.worktrees/pr18-sync-main-20261206` | `sync/pr18-main-20261206` | `d26a8093f012aa04c7d37a6f174f5d784c483f53` | Clean; tracks research branch. | Preserve; related research PR #18 remains Draft/open. |
| 22 | `.worktrees/pr19-sync-main-20261206` | `sync/pr19-main-20261206` | `5237f2773c2b23c31cf5df773e5ba9a0709da554` | Clean; tracks `origin/research/broker-v2-pinned-read-vertical-slice-20261127`. Latest isolated cleanup-ownership prototype and design record were committed and pushed; PR #19 CI run `47987243179` was in progress at snapshot. | Preserve as research-only; PR #19 remains Draft/open pending CI and further acceptance. No production integration. |
| 23 | `.worktrees/pr20-async-framed-transport-20261205` | `research/broker-v2-async-framed-transport-20261205` | `39f406b37c6a4d63d053494c53eb1da9ab4ff653` | Clean at the last live scan. The remote PR #28 branch has advanced independently; local worktree remains an older research snapshot and is not a promotion candidate. | Retain as historical research snapshot. PR #28 remains Draft/open; do not replay remote history into this worktree automatically. |
| 24 | `.worktrees/pr20-hardening-20261205` | `fix/ci-pr28-base-trigger-20261205` | `254aba2dd1394c706cd32248193a2b1afcb85aa4` | Clean; no upstream shown; 9 commits ahead of `origin/research/broker-v2-read-ops-foundation-20261127`, 0 behind that branch, and 39 commits ahead of `origin/main`. Contains the PR #20 research chain plus nine follow-up commits (tests, evidence docs and a one-line CI pull-request branch filter). | Preserve as a research follow-up snapshot. Do not merge wholesale into `main`; PR #20 remains Draft and PR #28 remains stacked research. |
| 25 | `.worktrees/pr20-iocp-transport-20261205` | `research/broker-v2-iocp-transport-20261205` | `0bca41a7c746a83b775daf453d8cd0399fdc2dd2` | Clean after local-only commit `0bca41a`, which preserves the IOCP test source, build script, design and reconciled documentation. The branch has no upstream and was not pushed or opened as a PR. A 2026-12-08 build attempt stopped before compilation because `cl.exe` was unavailable in the current process. | Retain as a separate local research snapshot. Do not fold into PR #20/#28 or mainline without a separate scope review and a successful native-toolchain run. |
| 26 | `.worktrees/pr20-sync-main-20261206` | `sync/pr20-main-20261206` | `9681daa25fc82fc4895bb1046c141ab82be233b9` | Clean; tracks research foundation branch. | Historical sync worktree; retain. |
| 27 | `.worktrees/pr28-sync-base-20261206` | `sync/pr28-base-20261206` | `ad6e1c688e25f8067523956a84dc01eb2e6054a1` | Clean; tracks the updated async transport research branch. | Historical sync worktree; retain. |
| 28 | `.worktrees/pr37-merge-handoff-sync-20261206` | `docs/pr37-merge-handoff-sync-20261206` | `5a7b5e2d11011451e88b6bf86a1853d348affc7c` | Clean; ahead 2 / behind 17 relative to tracked `origin/main`. | Historical documentation branch; preserve unique commits; do not merge just to synchronize. |
| 29 | `.worktrees/pr53-post-merge-ci-sync-20261207` | `docs/pr53-post-merge-ci-sync-20261207` | `b62fa13b006118dd501aad9d7543e064653b1bc3` | Clean; PR #54 merged. | Retain as PR #54 source checkpoint. Branch cleanup is not required for project correctness. |
| 30 | `.worktrees/raya-mcp-pr-modular-20261126` | `feature/modular-packages-pr-20261126` | `11b8eb0d181ff3055ece8865e116533cada23fa2` | Clean; behind 5. | Historical modular-package worktree. Preserve; merged outcome is on mainline. |
| 31 | `.worktrees/reconciliation-main-20261205` | `feature/admin-panel-endpoint-profiles` | `46e656c7adeb99d94b04b0203a8e1f84affdc456` | **DIRTY:** three untracked files under `.acceptance/`: `route-c-connector-smoke.mjs`, `route-c-mcp-fixture.mjs`, and `route-c-panel-api-acceptance.mjs`. The panel API script is state-changing and remains unexecuted. | Preserve acceptance artifacts. Do not run the panel API script until its live target, collision behavior and restore path are independently established. |
| 32 | `.worktrees/stage5` | `raya/broker-stage5-integration-20261119` | `12422013e569f12f0a0780f9aeca4c22f5bb4d1a` | **DIRTY, extensive:** 18 tracked files modified and 165 untracked prototype/test/evidence files; 70 commits ahead / 44 behind `origin/main`. | **Protected research/evidence worktree.** Do not alter source, run build/cleanup scripts, merge, reset, or rebase. Gate E/F remain blocked; Stage 5.20 incomplete; Phase 1 not accepted; Production NO-GO. |
| 33 | `node_modules/.cache/raya-pr-validation-20261126` | detached HEAD | `11b8eb0d181ff3055ece8865e116533cada23fa2` | Git reports: `prunable gitdir file points to non-existent location`; path remains absent. | **PRESERVE / INVESTIGATE LATER.** No prune or deletion authorized. |
| 34 | `.worktrees/mainline-authoritative-20261208` | `docs/repository-sync-closeout-20261208` (temporary documentation branch from `main`) | `12fd695580c0579ddd9f3360944bfd7e01f7da1` | Clean verification worktree created from `origin/main`; mainline test, lint and modular acceptance passed. | Active repository synchronization closeout; after the documentation PR is merged, return this worktree to `main` and fast-forward to the merged `origin/main`. |
## Mainline and recent integration checkpoint
- PR #57: documentation-only reconciliation was squash-merged at `f202669812ed87498ab259f1bbd417eadabb222d` at `2026-12-07T10:42:26Z`. PR-head CI `47801778979` and post-merge `main` CI `47802802403` passed; post-merge CI completed at `2026-12-07T10:48:46Z`.
- The active documentation worktree is clean at PR #58 head `47082cf`, based on `origin/main` `f202669`; it is not itself checked out to `main`. PR #57 was documentation-only; PR #58 continues the inventory/handoff reconciliation.

- PR #54: merged by squash at `61248d6017c75127cb3c26fd3ab9f04feea8df04`.
- PR #56: merged by squash at `fa1e2e32cb9ce56b31ea20eda9c5bd959d5da5d8`; PR CI run `47761599157` passed. Post-merge main CI run `47800215372` passed at `2026-12-07T10:32:32Z`; all Windows / Node.js 22 steps passed, including modular package boundaries/clean-install profiles and MCP/format tests.
- PR #55: merged by squash at `138d1aa6e4dc10dd609735baf4fbcf1e2c208d02`; PR CI run `47759152394` passed at `2026-12-07T05:59:51Z`. Post-merge main CI run `47760393183` completed successfully at `2026-12-07T06:05:25Z`; all Windows / Node.js 22 steps passed.
- PR #54 head CI: run `47755600708`, Windows / Node.js 22 passed.
- Post-merge main CI: run `47756668950`, completed successfully at `2026-12-07T05:36:11Z`; all steps passed, including modular package boundaries/clean-install profiles and MCP/format tests.
- The isolated mainline worktree was fetched and fast-forwarded from `c515ed4783dd810675a9d7aa40a1f96fa9d99cbb` to `61248d6017c75127cb3c26fd3ab9f04feea8df04`.
- A first attempt to run `gh pr merge 54 --squash --delete-branch` reported a local Git error because `main` was already checked out in another worktree. GitHub independently confirmed PR #54 state `MERGED`; remote CI passed; the isolated mainline worktree was then safely fast-forwarded. This was a local branch-checkout conflict, not a failed remote merge.
## Review of divergent documentation / feature branches

The following clean branches were compared against the fetched `origin/main` using commit and tree-diff inspection. They are retained rather than merged automatically:

- `docs-pr-sync-20261206`: 10 branch-only commits and 80 insertions / 20 deletions across four status documents. Its checkpoint is based on an older mainline SHA (`c835f3e`) and contains stale PR counts, SHA references, and CI states that have since been superseded by PRs #37–#54. **Disposition: retain as historical audit trail; do not merge its current tree.**
- `docs-release-status-reconciliation-20261205`: two branch-only commits; a 16-file documentation reorganization with 1,659 insertions / 1,273 deletions, including an archived HANDOFF history and workspace-organization notes. The changes are not a simple status checkpoint and would replace a substantial amount of current handoff structure. **Disposition: preserve as a historical organization proposal; do not merge wholesale.** Any future reuse requires a narrow content-level comparison, not branch merge.
- `pr37-merge-handoff-sync-20261206`: two branch-only commits and 25 insertions / 16 deletions across three documents, recording PR #37 merge and post-merge CI. These facts are superseded by later mainline checkpoints. **Disposition: retain; no merge needed.**
- `admin-panel-credential-recovery-20261204`: four branch-only commits and 12 changed files (554 insertions / 8 deletions), including credential-recovery runtime code and tests. Its remote tracking branch is gone and the feature is not present in current `main`. **Disposition: retain for history and possible later product review; do not merge under the current no-new-capabilities scope.**

The seven currently open PRs (#15–#20 and #28) are all Draft and their latest reported Windows / Node.js 22 CI checks succeeded. Green CI establishes that the research changes pass their automated workflow; it does not satisfy the missing production acceptance gates. They remain intentionally unmerged. PR #28 is stacked on PR #20's research branch and must not be treated as an independently production-ready change.

## Deep divergence and closed-PR provenance — 2026-12-07

- **Canonical local checkout:** branch `security/hardlink-alias-policy-probe` is 9 commits ahead and 39 behind `origin/main`; its HEAD `017f08fabe88be725be5c2834bd5f15983cade7b` exactly matches PR #2's head. PR #2 (NTFS hard-link / ACL denial probes) was closed without merge on 2026-11-27; its base PR #1 (ExcelJS dependency remediation) was also closed without merge on that date. The branch-only diff against `origin/main` is 71 files (8,744 insertions / 39 deletions), and the worktree itself has extensive uncommitted changes. This is not a candidate for wholesale merge. The mainline has since evolved through the modular-package PR sequence; preserve the closed-PR branch and its dirty state as historical/research material.
- **Stage 5:** branch `raya/broker-stage5-integration-20261119` is 70 commits ahead / 39 behind `origin/main`, with 18 tracked modifications and 165 untracked files. This is a separate research/evidence line, not a local-main synchronization target. Its acceptance disposition remains Gate D COMPLETE — NO ACTION APPROVED; Gate E BLOCKED; Gate F BLOCKED — NOT ACCEPTED; Stage 5.20 INCOMPLETE; Phase 1 NOT ACCEPTED; Production NO-GO.
- **PR #20 hardening follow-up worktree:** `fix/ci-pr28-base-trigger-20261205` is 9 commits ahead of PR #20's remote research branch and contains follow-up security tests, evidence documentation and a CI branch-filter change. It is not a one-line-only fix. Preserve it as a research follow-up; do not merge the full research history into `main`.
- **PR #33 historical worktree:** `docs/release-status-reconciliation-20261205` is the original PR #33 head (`1772f75df44f764add60cbf3657ccae218f1e026`); PR #33 was already squash-merged as `872ebc2979836b8b1edaa13fbe8f5896f0a59c38`. The worktree remains a historical snapshot, not an unmerged PR candidate.
- All seven open research PRs (#15–#20 and #28) were individually checked on 2026-12-07: each is Draft/open and its latest Windows / Node.js 22 check is SUCCESS. They remain unmerged because their passing CI does not close production acceptance gates.

## Next disposition work
1. Preserve every dirty/detached worktree listed above; do not normalize it automatically.
2. Review only the high-value dirty worktrees and any unique commits not represented in mainline.
3. Classify clean historical worktrees as retained history; no need to rebase or merge them.
4. Review the seven open Draft research PRs as a grouped set; do not merge unless evidence and acceptance gates support it.
5. Update this register only when a worktree's state or disposition actually changes.
6. Batch the next documentation checkpoint with other substantive status changes. Do not create a PR solely to record each individual CI result.
## Open research PR scope review — 2026-12-07

The seven open Draft PRs were re-enumerated from GitHub metadata and their actual changed-file lists. All have a successful Windows / Node.js 22 CI check, but **none changes production runtime source paths**; their diffs are research probes, native C test harnesses, setup/acceptance scripts, docs, or CI configuration. This is a path-level classification, not a code-safety or acceptance verdict.

| PR | Files | Additions / deletions | Runtime source paths | Scope / caution |
|---:|---:|---:|---:|---|
| #15 | 5 | 2,210 / 0 | 0 | Guarded RootAPI native prototype; review hard-link/handle-relative tests |
| #16 | 3 | 487 / 0 | 0 | Supervisor pipe security native probe |
| #17 | 3 | 426 / 0 | 0 | Peer-token session native probe |
| #18 | 3 | 123 / 0 | 0 | Root-handle pinning native probe |
| #19 | 8 | 1,521 / 0 | 0 | Pinned-read research; includes setup, cleanup and elevated acceptance scripts — do not run casually |
| #20 | 43 | 9,624 / 1 | 0 | Broker v2 research suite; includes a CI workflow change and extensive native C tests |
| #28 | 5 | 416 / 10 | 0 | Stacked overlapped framed-response research; see scope clarification below |

**Disposition:** retain all seven Draft PRs as research evidence; do not merge them into the product merely because CI is green. Their missing production authentication, integration, lifecycle and operation acceptance gates remain controlling.

## PR #28 scope clarification — 2026-12-07

- The 10-commit ancestry gap between local async worktree HEAD `39f406b` and PR #28 head `af86c5a` includes merged mainline/history commits (#29, #33, #34 and #35); it must not be interpreted as ten independent feature commits to port.
- GitHub reports PR #28's actual review diff as **five files, 416 insertions / 10 deletions**: four research-only native prototype/test files under `.native-probe/broker-v2-read-ops/` and the Phase 1 acceptance matrix. No production runtime source is in the PR diff.
- PR #28 is Draft and stacked on PR #20's research foundation. Its Windows / Node.js 22 CI passed, but that workflow does not establish that the native C/PowerShell test runner was executed in CI. The PR records a local 18/18 consolidated native test run; preserve that as local evidence until its logs/artifacts and reproducibility are independently checked.
- The one-line acceptance-matrix correction was committed to PR #28's remote head as `fa02bd9` and pushed to `research/broker-v2-async-framed-transport-20261205`; its Windows / Node.js 22 CI run `47812900370` is in progress. The original async worktree still retains the same one-line correction as an uncommitted local edit; keep it protected, then verify exact equality before clearing that duplicate working-tree diff. No merge or native test execution was performed in this review.

**Snapshot limitation:** This register captures Git worktree metadata and `git status` for the entries listed. It is not a full content audit of every clean worktree, branch, stash, reflog, remote ref, or external backup.
## Live recheck — 2026-12-07 10:50 UTC

- Re-enumerated all 33 worktree entries. Six remain dirty: canonical checkout (30 tracked + 175 untracked), detached status checkpoint (4 tracked), async transport (1 tracked), IOCP transport (4 tracked + 3 untracked), Route C acceptance (3 untracked), and Stage 5 (18 tracked + 165 untracked). The other 27 entries are clean or the preserved prunable cache registration.
- `git diff --check` and `git diff --cached --check` both passed in all six dirty worktrees; this checks whitespace only, not correctness or acceptance.
- PR #57 is merged; the isolated mainline worktree is clean and matches `origin/main` at `f202669`. Post-merge CI `47802802403` passed all Windows / Node.js 22 steps.
- Historical note: the PR #28 async worktree contained a duplicate one-line matrix edit at snapshot time. It was later verified identical to the remote correction in `fa02bd9` and restored to the committed file state; no unique work was discarded.
- Route C acceptance scripts are untracked and not yet executed. The panel API script writes an endpoint profile, connects a local fixture, disconnects, and removes the profile; it hardcodes the current worktree and port 8876. Treat it as state-changing acceptance, not a harmless smoke test; first verify the live panel, endpoint ID collision, target config and backup/restore behavior.
- Stage 5 evidence explicitly keeps Stage 5.20 incomplete, Gate E blocked, Gate F not accepted, Phase 1 not accepted and Production NO-GO. Stage 5 prototype build scripts include destructive output-directory cleanup hazards; do not run them without per-output collision checks.

## PR #58 post-merge verification and current repository checkpoint - 2026-12-07

- Documentation-only PR #58 was squash-merged as `9da76204c6a7984d22280c6da4d1733671571dab`. PR-head CI `47813058759` and post-merge `main` CI `47814132630` both passed; post-merge CI completed at `2026-12-07T11:56:29Z`, including modular package-boundary/clean-install checks and MCP/format tests.
- PR #28's corrected head `fa02bd9bb8f6e9cdfab3ea340eb3e9c464c5faf6` passed CI run `47812900370`. PR #28 remains OPEN and Draft as native-probe research; CI success is not production acceptance, so it is not being merged.
- Fresh scan: 33 worktree registrations and five dirty worktrees: canonical checkout (30 tracked + 119 untracked), detached status checkpoint (4 tracked), IOCP transport (4 tracked + 3 untracked), reconciliation-main (1 untracked), and Stage 5 (18 tracked + 165 untracked). One registered cache path is missing on disk and Git reports it as prunable; it was deliberately retained.
- The isolated documentation worktree now uses branch `docs/pr58-postmerge-inventory-sync-20261207` at `9da7620`, based on `origin/main`. The previous PR #58 branch `docs/pr57-live-inventory-reconciliation-20261207` at `a9d069c` remains preserved.
- The duplicate PR #28 matrix edit in the older async worktree was restored only after exact equivalence with the committed `fa02bd9` content was verified. Its worktree HEAD was not changed; no unique work was discarded.
- Stage 5 remains NOT ACCEPTED: Stage 5.20 INCOMPLETE, Gate E BLOCKED, Gate F BLOCKED / NOT ACCEPTED, Phase 1 NOT ACCEPTED, Production NO-GO. No risky acceptance scripts were executed.
- This follow-up is documentation-only. No runtime/source, feature, test, build, acceptance-gate, or dirty-worktree changes were made.
- Canonical checkout correction: the earlier snapshot's statement that an uncommitted `start-mcp-stdio.cmd` change enabled `MCP_ENABLE_POWERSHELL=true` is superseded. The user-approved narrow edit removed that line and the launcher file was verified to match its committed version; the remaining canonical checkout changes are unrelated and remain preserved.

## Live repository synchronization recheck — 2026-12-08

- `origin/main` and local `main` were aligned at `12fd695580c0579ddd9f3360944bfd7e01f7da1` after `git fetch origin`; a fresh isolated worktree was created from that commit. No changes were made to the original dirty canonical checkout.
- Fresh enumeration found **34 worktree registrations**: one canonical checkout, 32 linked worktrees and one missing cache registration. Four worktrees are dirty: canonical checkout (29 tracked modifications + 175 untracked files), detached status checkpoint (4 tracked modifications), Route C reconciliation artifacts (3 untracked files), and Stage 5 (18 tracked modifications + 165 untracked files). The async-framed and IOCP research snapshots are clean. The PR #19 sync worktree is clean after its isolated prototype commit was pushed.
- The canonical checkout remains 9 commits ahead / 44 behind `origin/main`; Stage 5 is 70 ahead / 44 behind. Neither is a safe bulk-merge candidate. The original checkout's branch is from closed PR #2 and its current tree differs from `main` across 75 paths, including deletions of files now present on main. Keep it preserved; any reuse must be selected path-by-path with review and tests.
- The detached status checkpoint contains four documentation edits about the earlier Local Trusted Mode / PR #29 merge. These are historical updates on a detached worktree and are superseded by later mainline status documents. Preserve them; do not copy them wholesale into current docs.
- The Route C `.acceptance` files are preserved, not executed. The panel API script mutates endpoint configuration and creates/connects/disconnects a fixture; no live panel acceptance was performed.
- The IOCP worktree is now a clean, local-only research commit (`0bca41a`) separate from PR #28's remote diff. Its documentation now distinguishes the 14 source assertions and four-client concurrency sample from unimplemented worker-pool/admission features. The focused build attempt did not reach compilation because `cl.exe` was unavailable; the historical 30-run/420-assertion record is explicitly marked as not independently reproduced in this review.
- Stage 5 remains isolated research with Gate E BLOCKED, Gate F BLOCKED / NOT ACCEPTED, Stage 5.20 INCOMPLETE, Phase 1 NOT ACCEPTED and Production NO-GO. Do not run its build/cleanup scripts or merge its branch wholesale.
- Open Draft research PRs remain #15, #16, #17, #18, #19, #20 and #28. Latest Windows / Node.js 22 checks for #15–#18, #20 and #28 passed. PR #19 was updated with commit `5237f2773c2b23c31cf5df773e5ba9a0709da554`; its CI run `47987243179` was still running at this snapshot. All seven remain research-only and unmerged; green CI does not equal production acceptance.
- The PR #19 isolated cleanup-ownership prototype was built and run locally: same-handle file create/write/readback/disposition tests passed, including atomic directory creation relative to a retained parent handle and directory disposition through that same handle. Reparse-point coverage was skipped because symbolic-link creation was unavailable (`ERROR_PRIVILEGE_NOT_HELD`, 1314). No production cleanup scripts, service setup or elevated acceptance were run.
- On the clean mainline verification worktree, `npm ci --ignore-scripts --no-audit --no-fund`, `npm test`, `npm run lint` and `npm run verify:modular` all passed. `git status` was clean before creating this documentation branch; no product runtime code was changed by this checkpoint.
- No worktree was deleted or pruned, no dirty worktree was reset/cleaned, and no research PR was merged. Historical clean worktrees remain historical snapshots; they do not need to be rebased merely to reduce ahead/behind counts.

## Post-closeout live updates - 2026-12-08

The inventory above records the state observed at its original snapshot. The following deltas were verified after PR #60 was merged; they supersede only the corresponding live-status statements above:

- PR #19 rerun `47987243179` completed successfully across all eight Windows / Node.js 22 stages. PR #19 remains Draft/research-only; no production integration or merge was performed.
- Documentation PR #60 was squash-merged as `bb65eb1102365394ab4e739d98d0beb2e1fb0b30`. Post-merge `main` CI run `47990243520` passed all eight stages. The isolated mainline worktree `.worktrees/mainline-authoritative-20261208` is now on `main` at that commit, tracks `origin/main`, and has a clean working tree.
- IOCP research commit `0bca41a7c746a83b775daf453d8cd0399fdc2dd2` was pushed to `origin/research/broker-v2-iocp-transport-20261205`; the worktree is clean and tracks that remote branch. It remains a separate research branch, with no PR created and no merge into PR #20/#28 or `main`.
- Route C's isolated `route-c-connector-smoke.mjs` was executed in `.worktrees/reconciliation-main-20261205` and passed: stdio fixture connected, `ping` was discovered and returned `pong`, and the connector closed with zero sessions. The panel API acceptance script remains unexecuted because it mutates the live endpoint profile and connect/disconnect state.
- The original canonical checkout, Stage 5, and detached status checkpoint remain untouched. No worktree was deleted, pruned, reset, or cleaned; no research PR was merged.
