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

The pre-existing PR #19 worktree and its untracked `.native-probe/broker-v2-pinned-read/READ-OPERATIONS-DESIGN.md` were left untouched. The pre-existing PR #20 worktree was also left untouched.

## Follow-up verification — 2026-12-05

This section supersedes earlier statements in this report about the pending PR #14 CI run and the previous PR #27 head.

### PR #14 corrected design and final CI result

The factual and scope corrections identified in the architecture review were applied to `docs/SHARED-CLIENT-SERVICE-DESIGN.md` on the existing PR #14 branch:

- Commit: `6216bc3e45ac1c4f72a73693bde8d9f8d0e245ef` (`docs: correct shared client isolation design`).
- The current HTTP transport's `sessionIdGenerator: () => randomUUID()` is now described accurately; the document explicitly says generated IDs do not prove session isolation.
- Shared ChatGPT + Raya Agent hosting is described as a possible extension requiring separate architecture approval.
- The current Agent stdio-child lifecycle and the need for a future attach/connect lifecycle are documented; Agent shutdown must not stop an independently owned service.
- `git diff --check` passed and the isolated worktree was clean after push.

The corrected PR #14 head is open, Draft, unmerged, and mergeable against `main` at `ad3245aa37e826168b0b958fe8be131937010e3c`. GitHub reports no submitted reviews or inline review comments. CI run #129 (`47493770829`) for the exact corrected head completed with conclusion **success**. All eight substantive workflow steps passed, including modular-package/clean-install verification and MCP/format-tool tests. The completed job log is now available; the observed `path_not_allowed` and `feature_disabled` entries are expected negative-probe outcomes, and the Node `punycode` deprecation warning did not fail the run.

The earlier factual and scope corrections are therefore complete. The remaining gates are not documentation fixes: explicit architecture approval for any shared-client deployment, implementation of principal-specific authentication/authorization/session isolation, and independent security and filesystem acceptance. PR #14 remains Draft; CI success is not security approval.

### PRs #15–#20 current research disposition

The synchronized heads remain open Draft PRs targeting the current `main`. Their hosted Windows / Node.js 22 CI runs are successful:

| PR | CI run | Current evidence and limitation |
|---:|---:|---|
| #15 | `47491140197` | Read-only HANDLE-relative adapter research. The synchronized hard-link race proves that an admission-time `NumberOfLinks == 1` check can be bypassed between check and read. This is a confirmed negative security result; the adapter is not an acceptable enforcement boundary. |
| #16 | `47491144068` | Test-only named-pipe DACL and `PIPE_REJECT_REMOTE_CLIENTS` probes. One-host UNC loopback is not a true second-host remote-client test and does not validate production service identity/SDDL. |
| #17 | `47491148009` | Test-only reciprocal peer PID, TokenUser SID, and TokenSessionId checks. Both processes use the same interactive identity/session; service-token and cross-user/session cases remain untested. |
| #18 | `47491152154` | Test-only root/parent HANDLE pinning on one Windows NTFS host. It does not cover the full operation matrix or close the hard-link check/use race. |
| #19 | `47491155415` | Test-only Broker v2 pinned-root read-only vertical slice. Its narrowly scoped elevated acceptance is useful evidence, but it is one fixed root/one read operation and is not full Phase 1 acceptance. |
| #20 | `47491160372` | Test-only read-operation contracts, frame protocol, root registry, and overlapped message-pipe experiments. Thirteen local native test commands passed; symlink fixtures requiring unavailable local privilege were skipped, not passed. Production integration and the complete acceptance matrix remain incomplete. |

No submitted GitHub reviews or inline review threads were found for PRs #15–#20. The PRs remain research artifacts; green CI and mergeability do not change their security status. In particular, PR #20's CI workflow additions validate its isolated native probes, not a production Broker integration.

### PR #27 report status

This report's current PR #27 head is `4710eda546725d90b18a8f5cd2e7f8e0055ae609`. Hosted Windows / Node.js 22 CI run #128 (`47493018027`) completed with conclusion **success**.

### Updated disposition

- PR #14: corrected design proposal; keep Draft pending architecture approval and independent implementation/security gates.
- PRs #15–#18: keep Draft as isolated research/test evidence; do not treat as production-ready components.
- PR #19: keep Draft; its limited prototype acceptance does not complete Phase 1.
- PR #20: keep Draft; its broad test-only work and CI additions do not constitute production integration or full operation acceptance.

No PR #14–#20 was merged, closed, or promoted. Phase 1 remains **IN PROGRESS / NOT ACCEPTED** and Production remains **NO-GO**.

### Targeted PR #20 source review — additional findings

A follow-up source review of the current PR #20 head (`6f40a1e9554c175aa1779afaae45806ab7dd07db`) identified the following items to resolve or explicitly accept before any production integration. These are review findings, not claims that the test-only prototype is deployed.

1. **Descendant DACL coverage is incomplete.** `raya_validate_root_security` validates the owner and exact protected DACL of each configured root HANDLE. The security-policy test then creates a new child file under that root and verifies that the authorized client inherits read-only access. It does not test pre-existing files/directories with protected or otherwise nonconforming DACLs, nor does the registry validate descendant security when opening each object. Root DACL validation plus new-child inheritance tests therefore do not establish that every existing descendant is governed by the same policy. Before production, define whether descendants must be normalized/validated during provisioning or checked on the actual opened HANDLE, and add adversarial fixtures for protected child DACLs, unexpected trustees, and nested directories. Do not infer this coverage from the current 31 root-policy assertions.

2. **One registry-state read is outside its lock.** `raya_request_context_begin` reads `registry->initialized` in its initial argument guard before acquiring `registry->lock`, then correctly checks `initialized/closing` again while holding the exclusive lock. Registry shutdown changes this state under the lock. The pre-lock read is inconsistent with the otherwise lock-protected state discipline and can race with concurrent shutdown in the C memory model. Remove the unlocked read and rely on the locked validation; add concurrent begin/close stress coverage before treating registry lifecycle as accepted. This finding is confined to the test-only source in PR #20.

3. **The asynchronous transport is still a narrow read experiment.** `message-pipe-frame-transport-tests.c` exercises the end-to-end request/response path synchronously. `overlapped-message-frame-tests.c` separately exercises overlapped ACK reads and a per-timeout reaper, including one focused header-ACK-success/DATA-ACK-timeout path. The overlapped helper is not the full framed transport: async writes, every frame/ACK transition, disconnect/reconnect, cancellation races across the complete protocol, and shared reaper/IOCP lifecycle remain unimplemented. Keep the two test harnesses distinct in acceptance claims.

4. **Existing explicit non-acceptance boundaries remain decisive.** The 15-operation matrix still marks every production operation NOT ACCEPTED. The hard-link count check remains an admission-time observation; directory enumeration remains non-snapshot; the root registry is not connected to the production peer-authentication/client-policy path; and write, upload, create, move, edit, batch-read and search operations lack accepted native implementations.

**Recommended next engineering sequence:** first correct the unlocked registry-state read and add a deterministic concurrent begin/close regression; then define and test descendant DACL policy; only after those foundations are stable should the full asynchronous framed transport be designed and integrated. These steps should remain in the isolated research branch until their own evidence is reviewed. No source changes were made to PR #20 during this review. Synchronization and verification were performed in separate temporary worktrees under the staging workspace.