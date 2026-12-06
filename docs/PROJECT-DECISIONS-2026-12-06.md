# Project decisions — 2026-12-06

This dated addendum records decisions and repository-boundary findings made during the Local Trusted Mode readiness and documentation-only continuation. It supplements, and does not replace, [the binding decisions from 2026-12-05](PROJECT-DECISIONS-2026-12-05.md).

## 1. Local Trusted Mode release boundary

- Retain **Conditional GO** only for one trusted Windows user, local STDIO, and deliberately narrow workspace roots.
- Retain **NO-GO** for OS-sandbox claims, race-free filesystem confinement, multi-principal/shared hosting, non-loopback/public HTTP exposure, and Native Broker production claims.
- The clean-machine first-run protocol remains **NOT RUN**. Do not convert a documented procedure or hosted package-consumer workflow into a clean-machine acceptance result.
- Keep PowerShell disabled in the default first-run profile. Any explicit enablement runs with the Windows account's permissions and is not a sandbox.
- No product capability, API, tool, runtime behavior, service, ACL, credential, or live configuration change is authorized by this assessment.

## 2. Repository and workspace boundary

- The canonical Git repository remains `C:\Users\Ali\local-mcp-bridge`; the documentation continuation is isolated in `.worktrees/local-trusted-mode-readiness-20261206`.
- The canonical checkout is substantially dirty and contains pre-existing source, test, research, and documentation changes. Preserve all of that existing work; do not reset it, clean it, or stage unrelated changes. A targeted additive update was made only to the root `HANDOFF.md` to add the current 2026-12-06 checkpoint; no other canonical-checkout file was changed.
- `D:\Work\project\Raya-MCP` is **not** a Git repository. Its inspected contents are a standalone `broker-prototype-v2-20261106` research directory and a `TLAPlus` directory containing `tla2tools.jar`. Their presence does not establish that this path is a second clone, mirror, or canonical Raya MCP source repository.
- Preserve both D-drive research directories in place. Do not merge, move, or delete them as part of this documentation task. Reconcile their ownership and intended archival location only after a file-level dependency and provenance inventory.
- Git worktree inventory shows several legacy worktrees under the canonical repository's `.worktrees/`, plus preserved historical worktree paths outside it and one stale/prunable worktree registration. Do not relocate or prune any of them until each path, Git metadata, dirty state, and external dependencies are inventoried. No cleanup or deletion is authorized.

## 3. Synchronization and validation state

- GitHub `main` is `c835f3e8ced6ac92325798fdc333ee0254198a49`, the squash-merge commit for PR #14. PR #36 was also merged; its merge commit is this same mainline checkpoint.
- Documentation follow-up commit `9340724fcdeb213570111b465adc355859e82615` is a direct descendant of `main` and is one commit ahead (`compare_commits`: ahead 1, behind 0). Hosted GitHub Actions push run #180 for this commit completed successfully. This commit is **not** part of `main` yet.
- The current local branch `docs/local-trusted-mode-readiness-2026-12-06` is based on commit `9340724` and has seven documentation files changed (five tracked, two new) before final review. The branch has not been pushed; the corresponding remote branch lookup returned not found. Do not claim local/remote synchronization until the reviewed commit is pushed and its PR/merge state is verified.
- The latest integrated validation pass was already executed once in the isolated worktree `.worktrees/docs-release-status-reconciliation-20261205` on 2026-12-06 and is recorded in the current status/handoff evidence: `npm ci --ignore-scripts`, `npm audit`, `npm run lint`, `npm test`, `npm run verify:modular`, and `git diff --check` all passed. Do not rerun the full suite merely for this documentation-only follow-up. The current branch's documentation changes must pass `git diff --check` before commit.
- The clean-machine first-run acceptance protocol remains **NOT RUN** because no disposable clean Windows profile/VM has been established. Do not run it against the user's live profile or configuration.
- The aggregate `npm test` includes startup, format/config, HTTP and URL-security tests; the project records known side effects, including persisting `search.maxDepth=8` and starting a local HTTP listener. Never run it against the live user configuration.

## 4. Preservation rule

No files or directories were deleted, no production runtime was changed, and no existing dirty checkout was overwritten during this continuation. Any future workspace consolidation must be copy/verify-first and preserve the source until content, Git metadata, and external path dependencies are proven recoverable.
