# PR branch synchronization — 2026-12-05

## Scope and result

After PR #26 was squash-merged, the seven remaining Draft PR branches (#14–#20) were synchronized with the new `main` head.

- `main`: `ad3245aa37e826168b0b958fe8be131937010e3c`
- The previous common base `c967dcb104acbc33b8a4af8087747e8f1c2a8648` was six commits behind.
- All seven PR branches now contain the current `main` commit as an ancestor.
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
- PR #20's 13 native Windows test commands were run locally on the synchronized branch: all passed. Reported counts include 25 lexical-path checks, 39 directory-enumeration checks, 83 root-registry/context checks, 31 root-security-policy checks, 34 lifecycle checks, 20 deadline checks, 23 overlapped-pipe lifetime checks, 42 reaper checks, 57 frame checks, 69 request/error checks, 123 message-pipe transport checks, and 84 overlapped message-frame checks. The HANDLE-chain test also passed; symlink fixtures were skipped where the local token lacked the required privilege (1314).
- Hosted Windows / Node.js 22 CI was observed running for all seven updated PR heads at the time of this note; results were still pending. Run IDs: #14 `47491127878`, #15 `47491140197`, #16 `47491144068`, #17 `47491148009`, #18 `47491152154`, #19 `47491155415`, #20 `47491160372`.

## Worktree preservation

The pre-existing PR #19 worktree and its untracked `.native-probe/broker-v2-pinned-read/READ-OPERATIONS-DESIGN.md` were left untouched. The pre-existing PR #20 worktree was also left untouched. Synchronization and verification were performed in separate temporary worktrees under the staging workspace.