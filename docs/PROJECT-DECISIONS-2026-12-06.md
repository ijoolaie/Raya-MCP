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
- The canonical checkout is substantially dirty and contains pre-existing source, test, research, and documentation changes. Its root `HANDOFF.md` now contains a targeted additive 2026-12-06 checkpoint; preserve all other existing work and do not reset, clean, overwrite, or stage unrelated changes.
- `D:\Work\project\Raya-MCP` is **not** a Git repository. Its inspected contents are a standalone `broker-prototype-v2-20261106` research directory and a `TLAPlus` directory containing `tla2tools.jar`. Their presence does not establish that this path is a second clone, mirror, or canonical Raya MCP source repository.
- Preserve both D-drive research directories in place. Do not merge, move, or delete them as part of this documentation task. Reconcile their ownership and intended archival location only after a file-level dependency and provenance inventory.
- Git worktree inventory shows active worktrees under the canonical repository's `.worktrees/`. The clean linked worktree `feature/modular-packages-pr-20261126` was moved from `C:\Users\Ali\Raya-MCP-pr-modular-20261126` into `.worktrees/raya-mcp-pr-modular-20261126` with `git worktree move`; its branch, HEAD `11b8eb0d181ff3055ece8865e116533cada23fa2`, and clean state were verified after the move. One stale/prunable registration under `node_modules/.cache` remains untouched because its Git directory pointer is missing. No worktree or artifact was deleted.

## 3. Synchronization and validation state

- GitHub `main` is `9340724fcdeb213570111b465adc355859e82615`. PR #14 was merged as `c835f3e8ced6ac92325798fdc333ee0254198a49`; PR #36 was subsequently merged as `9340724fcdeb213570111b465adc355859e82615`.
- Draft PR #37 was created from initial commit `1d4c4a1e3395854c8f2604110ffb91e9291529ed`; follow-up reconciliation commits `c44f5fb`, `8b18388`, and `8fbcd37` are on branch `docs/local-trusted-mode-readiness-20261206`. The PR branch is four commits ahead of `main` and none behind.
- The local branch `docs/local-trusted-mode-readiness-20261206` tracks `origin/docs/local-trusted-mode-readiness-20261206` at `8fbcd37408253958c3a7558bf70aa4187bba98b2`. Draft PR #37 is open. CI run #181 (`47625018958`) passed for the initial PR head; CI run #184 (`47625620222`) passed for head `8fbcd37408253958c3a7558bf70aa4187bba98b2`. Final handoff/status checkpoint edits are being prepared as a follow-up commit.
- Hosted GitHub Actions push run #180 for commit `9340724` completed successfully.
- A local `git fetch origin main` attempt timed out without output. The explicit GitHub API read of `ref=main` and commit comparison are the authoritative evidence for the current main SHA; no successful local fetch is claimed in this continuation.
- The latest integrated validation pass was already executed once in the isolated worktree `.worktrees/docs-release-status-reconciliation-20261205` on 2026-12-06 and is recorded in the current status/handoff evidence: `npm ci --ignore-scripts`, `npm audit`, `npm run lint`, `npm test`, `npm run verify:modular`, and `git diff --check` all passed. Do not rerun the full suite merely for this documentation-only follow-up. The current branch's documentation changes must pass `git diff --check` before commit.
- Live GitHub issue lookups confirmed PRs #15–#20 and #28 remain open Drafts. They remain research-only and unmerged; no new merge was performed.
- The clean-machine first-run acceptance protocol remains **NOT RUN** because no disposable clean Windows profile/VM has been established. Do not run it against the user's live profile or configuration.
- The aggregate `npm test` includes startup, format/config, HTTP and URL-security tests; the project records known side effects, including persisting `search.maxDepth=8` and starting a local HTTP listener. Never run it against the live user configuration.

## 4. Preservation rule

No files or directories were deleted, no production runtime was changed, and no existing dirty checkout was overwritten during this continuation. Any future workspace consolidation must be copy/verify-first and preserve the source until content, Git metadata, and external path dependencies are proven recoverable.

## 5. CI run concurrency - 2026-12-06

- Decision: serialize the newest CI run per pull request by using a concurrency group based on `${{ github.workflow }}-${{ github.event.pull_request.number || github.ref }}` and `cancel-in-progress: true`.
- Rationale: a `synchronize` event for each pushed commit otherwise starts another workflow run, while the workflow had no concurrency policy. Canceling superseded runs avoids wasting CI capacity and makes the newest commit's result authoritative.
- Different pull requests receive different groups. Pushes to `main` use the branch ref and therefore do not share a PR group.
- This is CI scheduling policy only; no product capability, runtime behavior, API, tool, service, ACL or credential is changed.
- Implementation branch `ci/concurrency-group-20261206` is based on `3a82027` and remains pending PR review/hosted CI. Merge only after the exact diff and required checks pass.
