# PR branch synchronization — 2026-12-05

## Scope and result

After PR #26 was squash-merged, the seven remaining Draft PR branches (#14–#20) were synchronized with the new `main` head.

- `main`: `ad3245aa37e826168b0b958fe8be131937010e3c`
- The previous common base `c967dcb104acbc33b8a4af8087747e8f1c2a8648` was six commits behind.
- All seven PR branches contain current `main` as an ancestor.
- GitHub reports all seven PRs open, Draft, targeting `main`, and `mergeable=true`.
- No PR was merged or closed as part of this synchronization. No runtime release, tag, package publication, or deployment was performed.

## Branch updates

| PR | Synchronization merge commit |
|---:|---|
| #14 | `963b26274775757c9b9281931af0ba8ec1fbb9dd` |
| #15 | `0adcb87c2271a8b79679c0a5d5c3ccfb36197fcd` |
| #16 | `8a6e4f8a0a5a0ac5e6dc7000ba894297be124fb8` |
| #17 | `a98d962190f604c2cb9b2fc8965a1649ab27c046` |
| #18 | `e5062820fc717fe5df24a8facf1b0a2fe91bee8a` |
| #19 | `91fdf120967dd12732d6ee052ea35700c9a27823` |
| #20 | `6f40a1e9554c175aa1779afaae45806ab7dd07db` |

The updates were fast-forward pushes of merge commits; no force push was used.

## Conflict handling

A non-mutating merge simulation found no conflicts for PRs #14–#18. PR #19 conflicted in `HANDOFF.md`; PR #20 conflicted in `HANDOFF.md`, `docs/CURRENT-STATUS.md`, and `docs/PROJECT-ROADMAP.md`.

For those overlapping status/handoff files, the current `main` versions were retained to avoid reintroducing stale status. The PR-specific research files and non-conflicting additions remain in their branches. In particular, PR #20 retains its acceptance matrix and read-operations progress note. These branches remain research/test-only; this synchronization does not accept Native Broker Phase 1 or authorize Production integration.

## Validation

- Git ancestry check passed for all seven branches: current `origin/main` is an ancestor of each synchronized head.
- All seven synchronized worktrees were clean before push.
- GitHub metadata was re-read after push: all seven PRs report `mergeable=true`.
- Hosted GitHub Actions Windows / Node.js 22 CI passed for all seven updated heads:
  - PR #14 run `47491127878`
  - PR #15 run `47491140197`
  - PR #16 run `47491144068`
  - PR #17 run `47491148009`
  - PR #18 run `47491152154`
  - PR #19 run `47491155415`
  - PR #20 run `47491160372`
- PR #20's 13 native Windows test commands were run locally on the synchronized branch and passed. The HANDLE-chain test passed; symlink fixtures were skipped where the local token lacked the required privilege (1314). The hosted CI result is separate from these native test results.
- PRs #14–#20 have no submitted GitHub reviews or inline review threads at this check. They remain Draft; green CI and mergeability do not constitute independent code/security review.

## PR disposition

- **#14:** documentation-only shared-client isolation design. It correctly describes the current HTTP path as unsuitable for multi-principal production use. Keep Draft pending architecture review; it is a proposal, not implementation.
- **#15:** test-only root-relative read adapter. Its synchronized experiment demonstrates the admission-time hard-link count check is raceable. This is a useful negative security finding, not an acceptable production boundary.
- **#16:** test-only named-pipe DACL and remote-client rejection probes.
- **#17:** test-only reciprocal named-pipe peer PID, TokenUser and TokenSessionId identity probe.
- **#18:** test-only root/parent HANDLE pinning probe.
- **#19:** test-only Broker v2 pinned-root read-only service prototype. Its PR discussion records successful elevated acceptance and green CI for an earlier source head; the synchronized head adds the current-main ancestry. This scoped prototype acceptance does not accept the broader Phase 1 matrix.
- **#20:** test-only read-operation contracts, frame protocol, HANDLE-relative root registry and overlapped message-pipe experiments. Local native commands and hosted CI pass, but production integration and full operation acceptance remain incomplete.

No PR in this group should be promoted to Production solely because CI is green. Phase 1 remains **IN PROGRESS / NOT ACCEPTED** and Production remains **NO-GO**. Keep #14–#20 Draft until the relevant architecture/security review and explicit merge decisions are complete.

## PR #27 — this report

This report is submitted separately as documentation-only PR #27. Its hosted Windows / Node.js 22 CI was still running when this revision was prepared; check the PR's current status before merging.

## Worktree preservation

The pre-existing PR #19 worktree and its untracked `.native-probe/broker-v2-pinned-read/READ-OPERATIONS-DESIGN.md` were left untouched. The pre-existing PR #20 worktree was also left untouched. Synchronization and verification were performed in separate temporary worktrees under the staging workspace.