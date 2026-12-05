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

This report is submitted separately as documentation-only PR #27.

- Latest head: `3028ced777d0dd437143aec9776871d099cff0ce`.
- Hosted Windows / Node.js 22 CI run #127 (`47491908497`) completed with conclusion **success**. This supersedes the earlier note that no check was reported for the latest head.
- The initial report commit also passed CI run #126 (`47491435971`).

## PR #14 — architecture review (2026-12-05)

The design's separation of ingress, authentication, authorization, per-principal roots/capabilities, session identity, audit identity, and service lifecycle is directionally sound. It also correctly keeps production shared access behind independent security and filesystem-confinement acceptance gates. This is still a design proposal; no runtime behavior is implemented by PR #14.

### Alignment with the approved Raya MCP / Raya Agent boundary

The 2026-11-05 architecture decision keeps Raya MCP and Raya Agent as independent products and repositories. Raya MCP owns MCP protocol/transport, tool schemas, host capability adapters and MCP lifecycle; Raya Agent owns planning, orchestration, approvals, context and UX, and must consume MCP through a versioned public protocol rather than importing MCP private internals.

PR #14 is compatible with that boundary only as a future MCP-hosted multi-client service. It adds a new deployment/integration direction—one MCP service shared by ChatGPT and Raya Agent—which was not itself approved by the 2026-11-05 decision. It must not be treated as authorization to expose a shared endpoint or enable remote execution.

The current Raya Agent implementation is not yet a client of such a shared remote service: its `McpRuntimeSupervisor` launches and supervises a local MCP child over stdio, performs initialize and tools/list, and reports `toolExecutionEnabled=false` and `orchestrationEnabled=false`. The current public Agent docs explicitly say no MCP tool invocation is available. Moving to a shared service therefore requires a separately designed Agent attach/connect lifecycle; the Agent must not stop the MCP service when its own client exits.

### Source facts that need correction in PR #14

The PR says the current HTTP transport uses `sessionIdGenerator: undefined`. That statement is stale against current `main` source at `packages/raya-local-mcp/src/server.mjs` (blob `92a92c9885383b3c160da92b983e31778d2e4e25`): it currently creates the transport with `sessionIdGenerator: () => randomUUID()`. The current implementation is therefore session-ID-generating, not the stateless configuration described in the PR.

The remaining key concerns in the proposal are still supported by current source:
- one process-level MCP server and one Streamable HTTP transport are created for the HTTP listener;
- a single `MCP_BEARER_TOKEN` is used for every HTTP client, with no distinct server-derived principal or per-client credential profile;
- `ROOTS` is process-wide and tool registration receives the shared root set, not an immutable per-principal request context;
- the Origin allowlist is a browser-origin defense, not client authentication or authorization;
- the listener defaults to loopback, but `MCP_HOST` can override the bind host.

Do not infer from the presence of generated session IDs that session isolation between different principals has been proven. The current single-server/single-transport arrangement needs explicit concurrent multi-session and cross-principal isolation tests before any shared-client production claim.

### Required revisions and acceptance evidence before promotion

1. Correct the stale `sessionIdGenerator` description and distinguish generated session IDs from independently isolated server/transport state.
2. State explicitly that shared ChatGPT + Agent hosting is a proposed extension requiring owner approval and a compatible Agent connection/lifecycle design.
3. Define the actual credential issuer/provisioning, audience/resource binding, scope mapping, key rotation, revocation and failure behavior; OAuth compatibility language alone is not an implementation plan.
4. Add tests for two distinct principals concurrently, wrong/revoked/expired credentials, cross-principal session reuse, root/tool policy separation, session expiry, bounded concurrency, disconnect, restart, and attach-only Agent shutdown.
5. Keep filesystem Phase 1 NOT ACCEPTED and Production NO-GO until its independent gate passes.

**Disposition:** keep PR #14 Draft. Its architecture is promising but needs the factual correction and explicit integration decision above. No PR #14 review, merge, or runtime change was submitted as part of this review. Its synchronized-head CI run #119 (`47491127878`) passed; that result validates the workflow, not the proposed security architecture.

## Worktree preservation

The pre-existing PR #19 worktree and its untracked `.native-probe/broker-v2-pinned-read/READ-OPERATIONS-DESIGN.md` were left untouched. The pre-existing PR #20 worktree was also left untouched. Synchronization and verification were performed in separate temporary worktrees under the staging workspace.