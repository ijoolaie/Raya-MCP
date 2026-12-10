# Project decisions — 2026-12-05

This record captures the user's binding execution decisions for the current Raya MCP consolidation. It applies only to the Raya MCP repository and its directly dependent modules.

## 1. Scope boundary

- In scope: Raya MCP Core, Raya Local MCP, Raya Bridge, Raya MCP Stack, their documentation, release/maintenance records, workspace organization, and directly related security/Broker research.
- Out of scope: AI-Employee and every other independent product/repository. AI-Employee may consume Raya Local MCP, but it is not a Raya MCP module and must not be imported, merged, or reorganized into this repository.
- Existing separate product/repository decisions remain in force.

## 2. Feature freeze

- Do not add new product capabilities, APIs, tools, UI behavior, runtime features, or production Broker functionality during this consolidation.
- Allowed work is limited to documentation corrections, recording decisions, safe workspace organization, preservation/reconciliation of existing work, and repository synchronization.
- Do not treat an existing local experiment or unmerged research PR as approval to productize it.

## 3. Test timing

- Do not run partial, exploratory, or repeated test suites during the consolidation.
- Finish documentation, workspace organization, decision records, and source/branch reconciliation first.
- At the end, run one planned integrated validation pass against an isolated clean worktree. Record exact commands, environment, outputs, skipped/blocked checks, and residual risks.
- The final suite must validate existing supported behavior only. Experimental Broker research is not production acceptance and must not be promoted by test results from unrelated prototypes.

## 4. Preservation / no deletion

- Do not delete files, directories, branches, worktrees, backups, logs, or research artifacts as part of this task.
- Prefer reversible moves inside the canonical repository root. Verify source and destination after each move.
- Do not use git reset, git clean, force-push, destructive checkout, or overwrite of uncommitted work.
- Preserve all pre-existing dirty changes and unmerged research branches. A file move is acceptable only when its contents and history remain recoverable.

## 5. Canonical repository and workspace

- Canonical local Git repository root: `C:\Users\Ali\local-mcp-bridge`.
- Canonical remote: `https://github.com/ijoolaie/Raya-MCP`; default branch: `main`.
- Keep active Git worktrees under the repository's `.worktrees/ directory.
- Keep product source under `packages/`, repository documentation under `docs/`, production compatibility entry points at their established paths, native security probes under `.native-probe/`, and Broker prototype research under `research/`.
- Machine-local configuration, credentials, backups, logs, downloads, generated binaries, caches, `tools/`, and `workspaces/` are not product source and must not be accidentally committed.
- Legacy staging and D-drive research copies are preserved as archival workspaces when they contain independent Git worktrees, dirty changes, or generated model-checking artifacts. Do not move them until their Git metadata and external path dependencies can be migrated without breaking them.

## 6. Broker/security release boundary

- Native Broker Phase 1 remains NOT ACCEPTED; production filesystem confinement remains NO-GO.
- The approved strict single-link policy remains a policy decision, not proof of implementation or race-free enforcement.
- Do not integrate native prototypes into production handlers or change ACLs, ownership, service identities, runtime roots, or live services as part of this documentation/workspace consolidation.
- Open research PRs #14–#20 and #28 must be reviewed individually. No bulk merge or automatic promotion to production.

## 7. Release state

- Tag `packages-v0.1.0` published all four packages at version `0.1.0` (Actions run #47533407391).
- Authenticated installation and packaged consumer smoke acceptance passed in verify-only run #47537526562.
- Post-merge `main` CI run #47540016043 passed.
- No GitHub Release exists. Package visibility/access review, clean-machine first run, external MCP-client setup, release notes, and upgrade/rollback evidence remain separate release gates.

## 8. Documentation and handoff

- Keep `PROJECT-STATUS.md`, `docs/PROJECT-ROADMAP.md`, `REPOSITORY-STRUCTURE.md`, and `HANDOFF.md` consistent with observed GitHub/local state.
- The current authoritative handoff belongs at the top of root `HANDOFF.md`; preserve historical handoff entries below it.
- The same current handoff and decision record must be present in the local canonical working tree and the GitHub repository.
- A repository is synchronized only when the relevant local commit, remote branch/PR, and resulting `main` commit are explicitly recorded. Do not claim synchronization while uncommitted local changes remain unaccounted for.

## 9. Continuation decisions — 2026-12-06

- Treat `D:\Work\project\Raya-MCP` as a preserved research archive, not a second Git checkout: inspection found no `.git` repository at that path; its visible contents include the Broker prototype corpus and `TLAPlus/tla2tools.jar`. Do not bulk-copy generated traces, binaries or model-checking outputs into the distributable repository.
- Treat `docs/CURRENT-STATUS.md` as a historical 2026-11-27 engineering log, as its own heading states. Do not rewrite historical evidence merely to make it look current; current status belongs in root `PROJECT-STATUS.md`, the dated readiness assessment and `HANDOFF.md`.
- The isolated readiness branch must remain based on the verified `origin/main` SHA and be submitted through a Draft PR. Do not write into the original dirty checkout until its pre-existing edits have been separately inventoried and preserved.
- Clean-machine first-run remains NOT RUN until a disposable Windows profile/VM is available. Never substitute the currently connected live MCP runtime for clean-machine acceptance.
- The seven open Draft PRs #15–#20 and #28 remain research-only. Passing research CI is not a reason to merge them or claim Production Broker acceptance.


## 10. Mandatory phase-end synchronization and documentation update — 2026-12-09

This is a binding, ongoing execution decision for every subsequent project phase and work stage:

1. A phase/stage is not closed merely because its implementation or tests are complete. Before moving forward, record its actual outcome, accepted deliverables, test/acceptance evidence, skipped or blocked checks, residual risks, and the exact next action.
2. At the end of **every** phase/stage, update the relevant project records before starting the next one. At minimum reconcile root `PROJECT-STATUS.md`, `docs/PROJECT-ROADMAP.md`, and root `HANDOFF.md`; update this decision record whenever a binding decision changes. Update design, implementation, parity, operations, and user documentation when the delivered behavior or evidence affects them.
3. The handoff must identify what is verified, what is only implemented or historical, what remains NOT RUN / blocked / not accepted, dependencies, constraints, and the next phase's entry point.
4. Synchronization is a separate required closeout item, not an assumption: inspect Git status and diff; account for every changed/untracked file; verify the intended local branch and commit; then reconcile the relevant remote PR/branch and resulting GitHub `main` SHA through the normal reviewed process. Record exact SHAs, PR/merge identifiers, CI results, and any pending state.
5. Never claim local/remote synchronization while documentation or code changes remain uncommitted, an intended PR remains unmerged, or the resulting remote SHA has not been verified. Clearly label such work as local-only / pending synchronization.
6. Do not create a separate PR solely for a trivial CI-result note; batch related documentation checkpoints where safe, while still completing and recording synchronization at each phase boundary.
7. Preserve historical records. Add a dated current checkpoint or superseding section rather than silently rewriting historical evidence. Do not delete or overwrite unrelated work to make synchronization easier.
8. If a required synchronization or documentation update is blocked, keep the phase open or explicitly mark its closeout as pending; do not silently proceed as though it were complete.

**Required phase-end checklist:**
- [ ] Acceptance outcome and evidence recorded.
- [ ] Blocked/skipped checks and residual risks recorded.
- [ ] `PROJECT-STATUS.md`, `PROJECT-ROADMAP.md`, and `HANDOFF.md` reconciled.
- [ ] Relevant decision/design/implementation/user docs updated.
- [ ] Git diff reviewed; every changed/untracked file accounted for; no secrets or unrelated files.
- [ ] Local branch/commit state verified.
- [ ] Remote PR/branch/merge and final `main` SHA verified, or explicitly marked pending with reason.
- [ ] Next action and entry constraints handed off before work resumes.

This rule supplements the existing execution policy and remains in force after the current consolidation closeout.