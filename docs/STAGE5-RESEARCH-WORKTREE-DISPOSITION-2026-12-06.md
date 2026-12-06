# Stage 5 research worktree disposition — 2026-12-06

## Scope and evidence basis

This record reconciles the local Stage 5.20 security-boundary reports and the current uncommitted research worktree. It does not promote code, claim Phase 1 acceptance, or authorize a Production action.

- Repository mainline at review: `55970226bcfbaa3648bbe39cd31aad899efa8b6b` (PR #43 merge; post-merge CI run `47661349949` passed).
- Local Stage 5 worktree: `.worktrees/stage5`, branch `raya/broker-stage5-integration-20261119`, HEAD `12422013e569f12f0a0780f9aeca4c22f5bb4d1a`.
- At the comparison against main before PR #43, the Stage 5 branch had 70 branch-only commits and 27 main-only commits. The subsequent PR #43 mainline documentation commit adds one more main-only commit; these counts exclude the dirty working-tree changes.
- The local worktree contains 18 modified tracked files (about 1,394 insertions / 65 deletions) and 164 untracked files: 62 Markdown, 53 CMD, 37 C, and 12 headers. None of these uncommitted changes is included in the remote branch tip.
- The remote branch's historical PR #6 is closed and unmerged. Its Stage 5 acceptance record explicitly says it is not eligible for wholesale retargeting or merge. No replacement PR is implied by this inventory.

## Review43–44 security-boundary reconciliation

The previously unreferenced local reports `STAGE-5-20-SECURITY-BOUNDARY-STAGE1-REVIEW43-20261204.md` and `STAGE-5-20-SECURITY-BOUNDARY-STAGE1-REVIEW44-20261204.md` record additional isolated-prototype evidence:

- Review43 observed a running helper under `NT AUTHORITY\LocalService`, a restricted Service SID, and an actual service-token Global mutex probe (16 assertions), plus interactive-user denial (2 assertions).
- Review44 recorded a process under a distinct interactive account/session (session 8) denied access to the service-owned Global fence (2 assertions).
- Review44 does not establish simultaneous-active-session timing or cross-session Writer-vs-Writer contention.
- Stage 1.1, 1.2, 1.5, 1.6, 1.7 and 1.8 are complete only for the isolated prototype evidence. Stage 1.3 remains PARTIAL because pre-start same-user object pre-creation and boot ordering are untested. Stage 1.4 is complete only for cross-session access denial, not contention.
- Stage 1 remains NOT COMPLETE.

The local Stage 5 worktree's `docs/CURRENT-STATUS.md` and `docs/PROJECT-ROADMAP.md` were updated additively to include these two reports. Its `HANDOFF.md` is 282,562 bytes, above the local edit-block limit, and was not modified; the root local HANDOFF and PROJECT-STATUS carry the cross-worktree checkpoint.

## Additional source-review boundaries

- The latest Review43–44 disposition states Gate D is COMPLETE — NO ACTION APPROVED; Gate E is BLOCKED; Gate F is BLOCKED — NOT ACCEPTED; Stage 5.20 is INCOMPLETE; Phase 1 is NOT ACCEPTED; Production is NO-GO. The earlier Stage 5.20 current-disposition report described Gate F as pending owner acceptance/review; Reviews 43–44 supersede that wording with the explicit BLOCKED / NOT ACCEPTED status.
- The Durable v1 promotion review identifies the current WAL as a byte codec/read-only scanner, with no file-backed append/flush, durable sequence allocator, cross-process writer fence, anti-rollback anchor, authenticated recipient receipt verifier, or restart recovery. In-memory owner/runtime prototypes do not establish an authenticated evidence authority. UNKNOWN remains quarantined; boolean reconciliation is not operational recovery permission.
- Source search in the dirty Stage 5 worktree found `raya_ctl_mark_identity_verified` and `RAYA_CTL_EV_IDENTITY_VERIFIED` only in their declarations/definitions and the unit-test file; no non-test runtime call site was found. Treat this control-state helper as prototype/test scaffolding, not proof of a live OS peer-identity verification path.
- The local Stage 5 modifications and untracked prototypes have not been built or tested during this reconciliation. Existing validation results in historical reports are not newly rerun or independently re-certified here.

## Other preserved research workspaces

- PR #28 remains Draft at head `af86c5a09c4b282a737471910f6673f3a1e4cfd0`, based on the Draft research foundation PR #20. The local async worktree is at `39f406b`, behind the PR head, and has one uncommitted documentation correction.
- The separate local IOCP experiment has an uncommitted test-only message-pipe/IOCP harness and design note. It is not connected to a production peer, service, authenticated identity path, or filesystem handler. Its build script leaves the generated executable in the source folder; it was not run during this reconciliation.
- The endpoint-profile acceptance worktree retains three untracked `.acceptance/` scripts. They remain local evidence and were not promoted or cleaned.
- PRs #15–#20 and #28 remain Draft research PRs. No batch merge is appropriate.

## Safety and next gate

No files or worktrees were deleted, reset, cleaned, pruned, staged, or bulk-synchronized. No native tests, builds, service operations, panel operations, tunnel operations, or runtime changes were performed in this review. No product feature was added. AI-Employee remains outside scope.

The next gate is a separate source/evidence review of each local prototype and its exact acceptance blockers. Only independently reviewed, narrowly scoped changes with current test evidence may be considered for a new PR. Do not merge the closed PR #6 branch wholesale or treat research results as Production acceptance.
