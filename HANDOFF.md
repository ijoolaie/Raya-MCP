# Raya MCP — Project Handoff

**Updated:** 2026-12-06
**Scope:** Raya MCP and directly dependent modules only
**Canonical local root:** `C:\Users\Ali\local-mcp-bridge`
**Remote:** `https://github.com/ijoolaie/Raya-MCP`
**Default branch:** `main`

> This is the current authoritative handoff. The previous long-form handoff history is preserved verbatim at [docs/archive/HANDOFF-HISTORY-2026-12-05.md](docs/archive/HANDOFF-HISTORY-2026-12-05.md). Treat dated historical entries as evidence, not current operational instructions.

## 1. Binding user decisions

1. Update and maintain all project documentation.
2. Add no new product capabilities, APIs, tools, UI behavior, runtime features, or Production Broker functionality during this consolidation.
3. Defer all tests until the end; run one integrated final validation pass after documentation, workspace organization and repository reconciliation are complete.
4. Organize the active workspace under the canonical project root.
5. Delete nothing. Preserve every file, directory, backup, log, branch, worktree and research artifact.
6. Record final changes and evidence in project documentation.
7. Record new project decisions in a dated decision record.
8. Synchronize local and remote repository state without force-push or destructive Git operations.
9. Complete this handoff and keep the same authoritative version in the local canonical working tree and GitHub repository.

AI-Employee is a separate product/repository. It is explicitly out of scope and must not be imported, merged, reorganized, or treated as a Raya MCP module.

Detailed binding decisions: [docs/PROJECT-DECISIONS-2026-12-05.md](docs/PROJECT-DECISIONS-2026-12-05.md).

## 2. Product composition

Raya MCP Stack consists of four separately packaged modules:

| Module | Package | Responsibility |
|---|---|---|
| Raya MCP Core | `@ijoolaie/mcp-core` | MCP contracts, server/client construction and transport APIs |
| Raya Local MCP | `@ijoolaie/local-mcp` | Local MCP runtime and local capability handlers |
| Raya Bridge | `@ijoolaie/bridge` | MCP endpoint connectivity, lifecycle and Admin Panel |
| Raya MCP Stack | `@ijoolaie/stack` | Integrated meta-package and supported install profiles |

The Bridge depends on Core public APIs, not Local MCP. Local MCP depends on Core. The four packages have been published at version `0.1.0`.

## 3. Verified remote release state

- Tag: `packages-v0.1.0`
- Tag target: `0babf0f90acadcecfba3455cc5d7b9a45406a471`
- Publish workflow run #47533407391: all four package publish steps succeeded.
- Verify-only Registry acceptance run #47537526562: authenticated installation of all four packages and packaged consumer smoke tests passed; publish job skipped, no republish.
- Post-merge `main` CI run #47540016043: passed.
- No GitHub Release exists.
- Remaining release gates: package visibility/collaborator-access review, clean-machine first run, external MCP-client setup, release notes, and upgrade/rollback evidence.

## 4. Current GitHub pull requests

Eight Draft PRs remain open:

- #14 — shared-client isolation design.
- #15–#20 — test-only/native Broker and security research.
- #28 — stacked test-only overlapped framed transport experiment based on PR #20's research branch.

Review each PR independently. Do not bulk-merge or promote research to Production.

Merged PRs #29–#32 delivered Local Trusted Mode and the post-publication Registry acceptance/fix/documentation sequence. The current `main` SHA at the start of this consolidation was `b6e8703b616d752f10f6d658a172458b58f56050`.

## 5. Security and Broker boundary

- Native Broker Phase 1 remains **NOT ACCEPTED**.
- Production filesystem confinement remains **NO-GO**.
- The strict single-link rule is an approved policy decision, not proof that every operation enforces it safely at the commit/read boundary.
- Current-user path-based handlers are not claimed to provide race-free filesystem confinement.
- Broker prototypes and native probes are research only; no Production integration is authorized by this consolidation.
- Do not change Production handlers, workspace ACL/ownership, service identities, runtime roots, credentials, live services, tunnel processes or panel configuration.

## 6. Canonical workspace organization

The only canonical Git repository root is:

`C:\Users\Ali\local-mcp-bridge`

The remote is `ijoolaie/Raya-MCP`. Keep active Git worktrees belonging to this repository under `.worktrees/`.

| Path | Purpose |
|---|---|
| `packages/` | Core, Local MCP, Bridge and Stack source |
| `docs/` | Architecture, decisions, status, operations, acceptance and user documentation |
| `.native-probe/` | Isolated native filesystem/security probes; not Production code |
| `research/` | Broker v2 and other non-production research |
| `.worktrees/` | Active isolated Git worktrees |
| `.github/` | CI, publishing workflows and agent guidance |
| `assets/` | Raya MCP branding |
| `scripts/` | Verification and maintenance scripts |
| `raya-admin-panel/` | Existing compatibility/management entry points |

On 2026-12-05, the local root-level `broker-prototype-v2-20261106/` directory was moved, without deleting its contents, to `research/broker-prototype-v2-20261106/`. It is excluded from accidental staging because it contains a large non-production research corpus and generated artifacts.

### Preserved legacy workspaces

- `C:\Users\Ali\Raya-Local-MCP-staging-20261126` is a legacy staging workspace with uncommitted Broker research. It contains dirty Broker work and Git worktrees whose `.git` pointer files reference the staging repository's internal `.git/worktrees` metadata. Moving it without a dedicated Git metadata migration would break those worktrees; it remains preserved in place.
- `D:\Work\project\Raya-MCP` is not a Git repository. It contains a Broker prototype corpus and TLA+ model-checking artifacts. Preserve it as a research archive; do not copy generated traces/binaries wholesale into the distributable repository.
- Local `tools/`, `workspaces/`, backups, configs, credentials, logs, downloads, caches, and generated binaries are not product source. Do not stage or modify unrelated data.
- See [docs/WORKSPACE-ORGANIZATION-2026-12-05.md](docs/WORKSPACE-ORGANIZATION-2026-12-05.md).

## 7. Local Git state and preservation rules

At the start of this consolidation:

- The original checkout at `C:\Users\Ali\local-mcp-bridge` was on branch `security/hardlink-alias-policy-probe`, HEAD `017f08f`.
- Compared with remote `main`, that branch was 9 commits ahead and 16 commits behind.
- Its working tree contained many modified and untracked code, documentation, test and research files. Do not merge or push that entire dirty tree as one change.
- The documentation worktree is `.worktrees/docs-release-status-reconciliation-20261205`, branch `docs/release-status-reconciliation-20261205`, based on fetched `origin/main` at `b6e8703`.
- Existing worktrees and local changes must remain untouched unless individually reviewed and explicitly reconciled.

No `git reset`, `git clean`, destructive checkout, force-push, or deletion is permitted.

## 8. Test policy and final integrated validation

The integrated final validation for this consolidation has been completed in the isolated Windows / Node.js 22 worktree documented in section 10. Do not rerun suites without a specific code or dependency change; the hosted PR CI result is also recorded below.

The following integrated validation sequence was run in the isolated Windows / Node.js 22 worktree and passed. It covers existing supported behavior only:

```powershell
npm ci --ignore-scripts
npm audit
npm run lint
npm run verify:modular
npm test
```

This sequence intentionally does not run the separate native Broker prototype test matrix: those experiments are not part of supported Production behavior and cannot establish Broker Phase 1 acceptance.

1. Clean dependency installation.
2. Lint and syntax checks.
3. Aggregate unit/integration tests.
4. Modular package verification and all four consumer profiles.
5. Dependency/security audit.
6. Git diff, accidental-file and secret review.
7. Hosted PR CI.
8. Hosted Registry verify-only acceptance if required; never republish as part of verification.

Record exact commands, environment, results, skipped/blocked checks, and residual risks. Experimental Broker tests remain separate and cannot establish Production acceptance.

## 9. Synchronization sequence

1. Complete all documentation, workspace and branch reconciliation.
2. Ensure the proposed change contains documentation/organization/preservation only, with no new product capability.
3. Run the integrated local validation pass once.
4. Commit and push the isolated branch; open a Draft PR.
5. Wait for hosted CI and review its results.
6. Merge only through the normal approved PR process; do not force-push.
7. Create or update a clean local `main` worktree under `.worktrees/`.
8. Verify local `main` SHA equals remote `main` SHA and record PR, CI and merge evidence here.
9. Mirror this final handoff and decision record into the local canonical workspace.

## 10. Current consolidation checkpoint

- Decision record created: `docs/PROJECT-DECISIONS-2026-12-05.md`.
- Workspace map created: `docs/WORKSPACE-ORGANIZATION-2026-12-05.md`.
- Project status, roadmap, architecture, repository structure, import manifest, agent rules, ignore rules and reconciliation record now reflect the published v0.1.0 Registry state and the user's feature-freeze/preservation decisions.
- Previous oversized handoff was moved intact to `docs/archive/HANDOFF-HISTORY-2026-12-05.md`; this concise root handoff is authoritative. Historical content remains preserved.
- Local Broker prototype corpus was moved under `research/`. The D-drive `TLAPlus` folder currently contains `tla2tools.jar`; it remains at `D:\\Work\\project\\Raya-MCP\\TLAPlus` because the local move tool rejects cross-workspace-root moves. A destination placeholder exists at `research/TLAPlus/`, but no cross-drive transfer was performed. The legacy staging repository and remaining D-drive Broker archive were preserved.
- Integrated local validation completed in this isolated Windows worktree on Node.js 22: `npm ci --ignore-scripts` PASS (209 packages); `npm audit` PASS (0 vulnerabilities); `npm run lint` PASS; `npm test` PASS (42 Local MCP smoke checks, 34 format/config checks, HTTP auth checks, 36 URL/SSRF checks and fail-closed startup); `npm run verify:modular` PASS (Core 6/6, Bridge 19/19, Stack 3/3, all four clean-consumer profiles, packaged consumer smoke, `RAYA_MODULAR_PACKAGE_ACCEPTANCE_OK`); `git diff --check` PASS after correcting trailing whitespace in this handoff. No native Broker prototype tests were run; they are outside supported Production acceptance.
- All test commands ran inside `.worktrees/docs-release-status-reconciliation-20261205`, not the original dirty checkout, live runtime or active service configuration. No tunnel, panel, service, credential, ACL or production runtime setting was changed.
- GitHub `main` advanced to merge commit `872ebc2979836b8b1edaa13fbe8f5896f0a59c38` after PR #33 was squash-merged.
- PR #34 (`docs: record PR 33 merge and CI evidence`) was marked Ready for review and squash-merged with explicit user authorization. Hosted CI run `47610641447` passed all Windows / Node.js 22 steps (dependency install, audit, syntax, modular package verification, MCP and format tests). Merge commit: `66d918a614cf150667376714620242db18415363`; GitHub `main` now points to this SHA. The clean local worktree `.worktrees/main-verified-20261206` was fast-forwarded to the same SHA and a new isolated documentation branch was created for this post-merge handoff record. The original dirty checkout and live runtime remain untouched. The documentation-only consolidation is committed as `d201a3e4ab7e54704b3298cf98aa6be2686faf69` on `docs/release-status-reconciliation-20261205` and pushed to origin. PR #33 (16 files; documentation / ignore rules / research organization only, no product source changes) was squash-merged into `main`: https://github.com/ijoolaie/Raya-MCP/pull/33. Hosted CI run `47609892322` completed successfully; all Windows / Node.js 22 job steps passed. Eight other open Draft PRs remain: #14–#20 and #28. The local clean worktree `.worktrees/main-after-pr33-20261206` was created from fetched `origin/main` at the merge commit. The original dirty checkout remains untouched.

## 11. Exact next action

PR #33 and the documentation-only follow-up PR #34 have both been squash-merged with explicit user authorization; both hosted CI runs passed. GitHub `main` and the clean local worktree are synchronized at `66d918a614cf150667376714620242db18415363`. The original dirty checkout and all legacy worktrees remain preserved. Next, continue the independent review of the remaining Draft PRs (#14–#20 and #28); do not bulk-merge research or promote Broker prototypes to Production.