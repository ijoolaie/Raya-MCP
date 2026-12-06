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

`D:\Work\project\Raya-MCP` was inspected on 2026-12-06 and is not a Git repository; it currently contains standalone Broker prototype research and a TLA+ tools directory. Do not treat it as a second clone or mirror, and preserve both directories pending provenance/dependency review. See [the 2026-12-06 decision addendum](docs/PROJECT-DECISIONS-2026-12-06.md).

Detailed binding decisions: [docs/PROJECT-DECISIONS-2026-12-06.md](docs/PROJECT-DECISIONS-2026-12-06.md) (latest addendum); [docs/PROJECT-DECISIONS-2026-12-05.md](docs/PROJECT-DECISIONS-2026-12-05.md) (original binding decisions).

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

**Checkpoint: 2026-12-06.** GitHub `main` is `3a82027c8157c25fa4dc749a76c41b6ee13156b1`; PRs #14, #36 and #37 are merged. PR #37 was squash-merged after final PR-head CI run #185 passed. Post-merge `main` CI run #186 is in progress. Seven Draft PRs remain open (#15–#20 and #28); they are research-only and intentionally unmerged. Local Trusted Mode is conditional GO for single-user local STDIO only; see `docs/LOCAL-TRUSTED-MODE-READINESS-2026-12-06.md`. The clean-machine first-run protocol is documented at `docs/operations/LOCAL-TRUSTED-MODE-FIRST-RUN-ACCEPTANCE.md` and remains NOT RUN.

| PR | Scope / current diff | Synchronized head | Hosted CI |
|---:|---|---|---|
| #14 | Shared-client isolation design; documentation only, 1 file | `aac2d86fba25d254f8cb8db0f5a3dff229dcdbed` | Trust-boundary commit passed run #168 (`47614429235`); latest process-state inventory commit `aac2d86` passed run #172 (`47615493030`) |
| #15 | Root-relative read-only adapter and hard-link race probe; 5 test-only files | `25533c3bf10e06a4c9ab4f69c107acf20bd237af` | Run #161 (`47613288135`) passed |
| #16 | Named-pipe DACL / remote-client rejection probe; 3 test-only files | `8831ff906914d42228c24a18f6c914821f22a083` | Run #162 (`47613328552`) passed |
| #17 | Reciprocal named-pipe peer PID/token/session probe; 3 test-only files | `547a8b7a15f01b15e86cc0011b7c9a92d0f0a9e2` | Run #163 (`47613365552`) passed |
| #18 | Root/parent HANDLE pinning probe; 3 test-only files | `d26a8093f012aa04c7d37a6f174f5d784c483f53` | Run #164 (`47613406796`) passed |
| #19 | Pinned-root Broker v2 read-only vertical slice; 8 test-only files | `9a1c89252e7a48f847f6c75d6537db39e4b0a516` | Run #165 (`47613458572`) passed |
| #20 | Broker v2 read-path research, acceptance matrix and native CI; 43 files | `9681daa25fc82fc4895bb1046c141ab82be233b9` | Run #166 (`47613504781`) passed; all 13 native test steps and remaining Node/package/MCP checks passed |
| #28 | Stacked overlapped framed-response transport follow-up; 5 files, based on PR #20 | `af86c5a09c4b282a737471910f6673f3a1e4cfd0` | Run #167 (`47613550801`) passed; all 13 native test steps and remaining Node/package/MCP checks passed |

PRs #15–#20 and #28 remain test-only research; none is Production integration. PR #15's independent review confirms the deterministic TOCTOU finding: a second hard link is created after the `NumberOfLinks == 1` check and before `ReadFile`, yet bytes are still returned. The same admission check is not atomic for metadata; enumeration's reopen/identity comparison also remains point-in-time. This is negative security evidence, not an accepted enforcement boundary. PR #19 contains elevated setup/cleanup scripts that can create a disposable Windows service and alter fixture ACLs; those scripts were not executed during this synchronization. Independent review found that cleanup deletes the fixed-name service without verifying its image/account and resets ACLs/deletes fixed ProgramData paths without proving fixture ownership. Do not run these elevated cleanup scripts against a live machine until those identity/ownership checks are added or a disposable VM snapshot is used. No service, ACL, root, tunnel, panel, credential or live runtime setting was changed.

Independent PR #20/#28 review (2026-12-06): PR #20's acceptance matrix enumerates 15 production filesystem operations/modes; every row remains NOT ACCEPTED (some have partial/test-only research evidence, several have no native implementation). The secure root/descendant owner-DACL validator and 13 native CI suites are useful research evidence, but the registry is not connected to authenticated pipe-peer identity, trusted client policy, production ROOTS, Node handlers or a production dispatcher. Directory enumeration is not a snapshot, and the hard-link count check remains admission-time and raceable. PR #20 CI run #166 (`47613504781`) passed all 13 native research steps plus dependency audit, syntax, modular-package, MCP and format checks. PR #28 adds a test-only overlapped server-side RESPONSE_HEADER/DATA/END exchange with per-frame ACKs, payload/backpressure/disconnect/cancellation coverage; its peer remains synchronous and it does not supply a production dispatcher, authenticated request context, shared reaper or IOCP integration. PR #28 CI run #167 (`47613550801`) passed the full native and Node/package/MCP/format workflow. Both PRs remain Draft, research-only and unmerged; Broker Phase 1 remains NOT ACCEPTED and Production remains NO-GO.\n\nReview each PR independently. Do not bulk-merge or promote research to Production. Wait for the current hosted CI runs to finish before making any readiness decision.

Merged PRs #29–#32 delivered Local Trusted Mode and the post-publication Registry acceptance/fix/documentation sequence. PRs #33–#35 completed documentation/organization and merge-evidence synchronization. The original dirty checkout and legacy worktrees remain preserved.

## 4A. Current Local Trusted Mode readiness checkpoint — 2026-12-06

- Current source baseline: GitHub `main` at `9340724fcdeb213570111b465adc355859e82615`.
- Readiness decision: conditional GO for one trusted Windows user, local STDIO and narrowly scoped explicit workspace roots.
- NO-GO: OS sandbox claims, race-free filesystem confinement, shared/multi-principal hosting, non-loopback/public HTTP, or tunnel exposure as an identity boundary.
- The connected Raya MCP Local runtime was observed with 14 configured workspace roots, `arbitraryPowerShell=true`, and `shellIsSandboxed=false`. This is a runtime observation, not a product-default guarantee. No runtime configuration was changed.
- The published-package first-run checklist is documented but NOT RUN on a clean machine. Package visibility/access, external MCP-client setup, release notes and upgrade/rollback remain release gates.
- Detailed evidence: `docs/LOCAL-TRUSTED-MODE-READINESS-2026-12-06.md`; acceptance protocol: `docs/operations/LOCAL-TRUSTED-MODE-FIRST-RUN-ACCEPTANCE.md`.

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
- PR #33 (documentation/ignore/research organization; no product source changes) was squash-merged as `872ebc2979836b8b1edaa13fbe8f5896f0a59c38`; hosted CI run `47609892322` passed. PR #34 (HANDOFF merge-evidence update) was squash-merged as `66d918a614cf150667376714620242db18415363`; hosted CI run `47610641447` passed. PR #35 (PR #34 merge-evidence follow-up) was squash-merged as `4a5a321f880a0c5c1ac6b3bde78e6cb9555197d9`; hosted CI run `47611427388` and post-merge `main` CI run `47612355672` passed. Clean local worktree `.worktrees/main-verified-pr35-20261206` matches `origin/main` at that SHA and is clean. The original dirty checkout and live runtime remain untouched. All eight remaining Draft PRs (#14–#20 and #28) have now been synchronized with their current base in isolated worktrees; details and pending hosted CI status are recorded in sections 4 and 11.

## 11. Exact next action

PRs #33, #34 and #35 are merged. GitHub `main` and the clean local worktree `.worktrees/main-verified-pr35-20261206` are synchronized at `4a5a321f880a0c5c1ac6b3bde78e6cb9555197d9`. The original dirty checkout and all legacy worktrees remain preserved.

All eight remaining PRs (#14–#20 and #28) have been independently synchronized with their current base using non-force merge commits in isolated worktrees. GitHub reports each as mergeable and each remains Draft. Hosted CI runs #160–#168 all completed successfully. PR #14's final documentation commit passed run #168 (`47614429235`). PRs #15–#19 passed the standard Windows / Node.js 22 CI; PRs #20 and #28 passed all 13 native research test steps plus the remaining Node/package/MCP checks. PR #15's independent review confirms the deterministic hard-link check/use race is a negative security result, not an enforceable boundary.

Next: continue the independent review of PR #20/#28 evidence and preserve the research-only disposition. PR #14 documentation-only design proposal was squash-merged as `c835f3e8ced6ac92325798fdc333ee0254198a49` after CI run #172 (`47615493030`) passed. This merge records a future design proposal only; it does not enable shared clients or change runtime behavior. PR #36 documentation commits passed run #169 (`47614636618`), #171 (`47615361406`), #173 (`47615774589`) and #174 (`47615888842`). Latest PR #36 head is `e95c0772c9d87bc9bcfcdd76f510536abfa607a8`; CI runs #175 (`47616651588`) and #176 (`47616757637`) both completed successfully, including dependency audit, modular package verification, MCP tests and format checks. The documentation-only PR #36 remains under final CI review; its latest head is `c135f6ec384355bdf4a8e2a8bc1730a48d68448b` and run #177 (`47617351923`) is in progress. Do not run PR #19's elevated service/ACL setup scripts or modify live services, ACLs, tunnels, panel configuration or credentials. Keep Broker Phase 1 NOT ACCEPTED / Production NO-GO. AI-Employee remains out of scope.

## 12. Latest continuation checkpoint — 2026-12-06

- Reconnected to the authorized Raya Local MCP workspace. `workspace_roots` confirmed the canonical Git checkout at `C:\Users\Ali\local-mcp-bridge` and the separate `D:\Work\project\Raya-MCP` archive path.
- `D:\Work\project\Raya-MCP` is **not a Git repository**. Its inspected top-level contents are the preserved `broker-prototype-v2-20261106/` research corpus and `TLAPlus/tla2tools.jar`. It is an archival research directory, not a second clone/mirror. No files were moved, copied or deleted.
- An explicit GitHub read of `ref=main` and a `main...9340724` compare confirmed `main` at `9340724fcdeb213570111b465adc355859e82615`. Draft PR #37 was created from commit `1d4c4a1e3395854c8f2604110ffb91e9291529ed`; follow-up documentation reconciliation commits `c44f5fb`, `8b18388`, and `8fbcd37` are on the same branch. CI run #181 (`47625018958`) passed for the initial PR head; run #184 (`47625620222`) passed for head `8fbcd37408253958c3a7558bf70aa4187bba98b2`. The final handoff/status checkpoint update is being prepared as a follow-up commit. A local `git fetch origin main` attempt timed out; the explicit GitHub API read remains authoritative for `main`.
- Live GitHub issue lookups on 2026-12-06 confirmed PRs #15–#20 and #28 are open Drafts; PR #36 is closed/merged. PR #14's merge is recorded at `c835f3e`. Research PRs remain unmerged by design; no new merge was performed.
- `docs/CURRENT-STATUS.md` is explicitly labeled a historical 2026-11-27 engineering log. It is not the live status source and should remain preserved; use root `PROJECT-STATUS.md` plus the dated Local Trusted Mode readiness assessment for current status.
- The readiness assessment and first-run checklist remain documentation only. Clean-machine acceptance is still NOT RUN. The one integrated final validation pass was already completed in `.worktrees/docs-release-status-reconciliation-20261205` on 2026-12-06 and is recorded in `PROJECT-STATUS.md`; no full suite was repeated during this documentation-only continuation. No runtime configuration, process, service, ACL, tunnel, panel, credential, product source or feature was changed.
- The documentation-only PR #37 contains 10 documentation files across four commits; the latest branch head is `8fbcd37408253958c3a7558bf70aa4187bba98b2`, pushed to `origin/docs/local-trusted-mode-readiness-20261206`. `git diff --check` passed and the isolated worktree is clean. CI run #181 (`47625018958`) passed for the initial PR head; run #184 (`47625620222`) passed for the latest published head. The final handoff/status checkpoint update will receive its own PR CI run. No merge has occurred.
- The original canonical checkout at `C:\Users\Ali\local-mcp-bridge` remains on its pre-existing dirty branch; its root `HANDOFF.md` contains the 2026-12-06 authoritative checkpoint. The clean linked worktree `feature/modular-packages-pr-20261126` was moved to `.worktrees/raya-mcp-pr-modular-20261126` with `git worktree move`; post-move verification confirmed the source path absent, destination registered, branch and HEAD unchanged, and working tree clean. The separate legacy staging workspace remains preserved in place because its linked worktree metadata refers to internal paths. AI-Employee remains untouched.

**Next safe action:** complete review and hosted CI for PR #39, merge only after all required checks pass, then continue the independent evidence review of research PRs #20 and #28. Keep clean-machine first-run acceptance explicitly NOT RUN until a disposable Windows profile/VM exists.

## 13. PR #37 merge checkpoint - 2026-12-06

- PR #37 was squash-merged into `main` as `3a82027c8157c25fa4dc749a76c41b6ee13156b1` after final PR-head CI run #185 (`47626463273`) passed.
- The merged PR contains 10 documentation-only files across five commits. It adds the Local Trusted Mode evidence matrix and clean-machine first-run protocol, reconciles handoff/status/decision records, and records verified workspace organization. No product capabilities, APIs, tools, runtime behavior, credentials, services or ACLs were changed; no files were deleted.
- Post-merge `main` CI run #186 (`47626989672`) passed.
- Local Trusted Mode remains Conditional GO only for one trusted Windows user using local STDIO with narrow explicit workspace roots. OS sandboxing, race-free filesystem confinement, shared multi-principal hosting, public/non-loopback HTTP and Native Broker production remain NO-GO.
- Clean-machine first-run acceptance remains **NOT RUN** because no disposable Windows profile/VM is established. Do not run the protocol against the live user profile/configuration.
- The canonical local checkout remains dirty and preserved. The old modular-packages linked worktree is now under `.worktrees/raya-mcp-pr-modular-20261126`, with branch/HEAD unchanged and clean after relocation. The D-drive research archive and stale/prunable cache registration remain preserved. AI-Employee remains out of scope.

## 14. CI concurrency policy - 2026-12-06

- The GitHub Actions workflow previously had no `concurrency` group, so every `pull_request` event (`opened`, `synchronize`, `reopened`) could run concurrently for the same PR.
- The CI policy change adds a workflow-scoped group keyed by PR number (or `github.ref` for non-PR runs) and enables `cancel-in-progress: true`. New commits supersede older runs for the same PR; different PRs and the `main` push stream remain separate groups.
- This changes CI scheduling only. It adds no product capability, runtime behavior, API, tool, service, ACL or credential change.
- Implemented on branch `ci/concurrency-group-20261206`; PR #39 is open and hosted CI is running. Do not merge until the exact workflow diff and required checks pass.
- The original dirty checkout, existing worktrees, research archives and AI-Employee remain untouched.

## 15. Package artifact boundary and local backup ignore checkpoint — 2026-12-06

- PR #39 (`ci: cancel superseded workflow runs per PR`) was squash-merged as `fc013ebc3a4e424cf9f1456a1f1482504722ef0d`; its PR and post-merge CI runs passed.
- PR #40 (`build: constrain bridge npm package contents`) passed all hosted CI steps, including actual `npm pack --json` manifest checks for all modular packages and MCP/format tests. It was squash-merged as `1343cad5e74773f41255be2e9910ef0b4ed7c987`. Post-merge `main` CI run `47649708545` was still in progress at this checkpoint; do not report it as passed until confirmed.
- The package manifest now uses explicit top-level admin-panel and connector source globs. The modular-package verifier rejects binary/native extensions and any nested `privileged-helper` directory in generated package manifests. The dated artifact-boundary decision is in `docs/PACKAGE-ARTIFACT-BOUNDARY-2026-12-06.md`.
- A local dirty checkout contained an untracked `raya-admin-panel/panel-config.json.backup-20261105`; this was preserved. The existing ignore patterns did not match the `.backup-<date>` suffix. PR #41 adds the narrow ignore pattern `raya-admin-panel/panel-config.json.backup-*` and records the rationale in `docs/LOCAL-CONFIG-BACKUP-IGNORE-2026-12-06.md`. PR #41 CI is pending; do not merge until all required checks pass.
- Read-only inspection confirmed `raya-admin-panel/server.mjs` is a compatibility adapter importing `@ijoolaie/bridge/admin-panel/server`; the package README documents the Bridge package as the implementation source. No duplicate implementation migration or file movement was performed.
- The canonical local checkout remains dirty on `security/hardlink-alias-policy-probe` with pre-existing modifications and untracked research/config artifacts. It was not reset, staged, committed, cleaned, or synchronized from remote. Local `.gitignore` is itself already modified in that checkout; do not overwrite it as part of remote reconciliation.
- PowerShell remains enabled in the local MCP configuration and is not sandboxed. This is a high-risk configuration; it was not changed without explicit authorization. Do not use arbitrary PowerShell for routine work. `AI-Employee` remains strictly out of scope and untouched.
- The final integrated test pass remains deferred until the planned end-of-project checkpoint. No runtime services, credentials, ACLs, tunnel, or live panel configuration were changed in this continuation.

**Next safe action:** monitor PR #41 CI and the PR #40 post-merge `main` run. Merge PR #41 only after all required checks pass. Then reconcile the remote handoff checkpoint with a clean local documentation worktree, preserving the dirty canonical checkout and all existing worktrees.


## 16. Repository reconciliation checkpoint — 2026-12-06

- PR #39 is merged as `fc013ebc3a4e424cf9f1456a1f1482504722ef0d`; PR #40 is merged as `1343cad5e74773f41255be2e9910ef0b4ed7c987`; PR #41 is merged as `27977dc4d10bb33da687a91cb497438145ec8e68`.
- PR #41 CI run `47649908751` passed. Latest post-merge `main` CI run `47650881554` passed all Windows / Node.js 22 steps, including modular package boundaries, clean-install profiles, MCP and format tests. This supersedes the pending/in-progress statements in sections 14–15.
- The dated backup ignore rule is now on remote `main` and was added additively to the dirty local `.gitignore`. The dated backup file was preserved.
- The current local/remote divergence inventory is recorded in `docs/REPOSITORY-RECONCILIATION-2026-12-06.md`. The canonical checkout remains on `security/hardlink-alias-policy-probe` with 30 modified tracked files and 175 untracked files at initial inventory (174 currently visible after the backup ignore rule); linked worktree exceptions and archive/staging paths remain preserved. No local dirty worktree was synchronized or cleaned.
- The remaining open PRs #15–#20 and #28 are Draft research/test branches and remain unmerged. Production Broker/filesystem acceptance remains NO-GO.
- No product feature was added; no files were deleted; final integrated tests remain deferred. AI-Employee remains strictly out of scope.

**Next safe action:** preserve the dirty workspaces and review uncommitted Admin Panel/helper and Stage 5 artifacts in isolation before considering any separate, evidence-backed PR.
