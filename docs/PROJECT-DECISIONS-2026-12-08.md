# Project Decision — Clean Local Baseline, Preserved History, Exact Remote Synchronization

**Decision date:** 2026-12-08
**Status:** USER-APPROVED / BINDING
**Scope:** Raya MCP repository and its directly dependent modules only. AI-Employee remains a separate project and is out of scope.

## Decision

The immediate project priority is repository consolidation and synchronization, not new feature work or research prototyping. This priority has been reaffirmed by the user and must not be silently reversed in later turns.

The work will proceed in this order:

1. **Establish one clean local project folder.** Create one clearly identified, self-contained, clean Local baseline representing the latest project state that has been reviewed and accepted for inclusion. It must not be assembled by blindly copying or merging every branch. Unreviewed, conflicting, experimental, or otherwise unaccepted work must remain outside the baseline until its disposition is explicit. Record the exact path, branch, commit SHA, source of each included change, and validation status.
2. **Preserve previous project folders as history.** Keep prior checkouts, staging folders, worktrees, backups, logs, research artifacts, and branch history in a separately identified historical/archive area or preserve them in place when relocation would damage Git worktree metadata or external references. Do not delete, overwrite, reset, clean, prune, or rewrite their history. Record an inventory and explain any item intentionally left in place.
3. **Synchronize Local and Remote precisely.** Reconcile the selected Local baseline against the canonical GitHub repository (`ijoolaie/Raya-MCP`) using explicit branch/commit/PR inventories and ancestry comparisons. Resolve each relevant change deliberately, preserving unique work and provenance. Verify the resulting Local and Remote refs and working-tree state with exact SHAs and clean/dirty status. Do not force-push, rewrite published history, bulk-merge research, or treat green CI as production acceptance.

## Execution order and safeguards

- Inventory first; preserve before reorganizing; establish the clean Local baseline before attempting final Local/Remote synchronization.
- The clean baseline is the sole active working copy for the consolidated project once established. Historical copies are retained for traceability and recovery, not used as competing active sources.
- A Git worktree registered with the common repository must not be moved as an ordinary folder. Preserve it in place unless a Git-aware relocation has been explicitly planned and verified.
- No prior folder or worktree is presumed disposable. Ambiguous or dirty content is preserved and reviewed before inclusion or archival relocation.
- Do not create new product features, APIs, tools, UI behavior, runtime behavior, or Production Broker functionality during this consolidation. Documentation, inventory, preservation, safe organization, reconciliation, and synchronization are in scope.
- Defer broad/integrated test runs until workspace organization and source/branch reconciliation are complete; then run the agreed integrated final validation in an isolated clean worktree and record exact evidence and exclusions.
- Do not commit, push, merge, close PRs, or change remote refs without the user's explicit authorization for that operation. Read-only inspection and local documentation of this decision do not authorize those actions.
- Keep AI-Employee completely separate; do not import, merge, or reorganize it into Raya MCP.

## Required completion evidence

The consolidation is not complete until documentation records:

- the canonical clean Local folder path, branch, exact commit SHA, and clean working-tree status;
- the historical/archive location and inventory, including preserved worktrees left in place and the reason;
- the canonical Remote (`ijoolaie/Raya-MCP`), default branch, exact synchronized commit SHA, and relevant branch/PR dispositions;
- exact Local-versus-Remote ref comparisons showing whether they match, plus any intentionally retained divergence;
- the final integrated validation results, skipped checks, and unresolved risks.

Until all evidence is available, report the project as **CONSOLIDATION IN PROGRESS — NOT YET SYNCHRONIZED**. Never claim that all repositories or folders are synchronized based only on one branch being up to date.

## Priority rule for future work

If a later task appears to conflict with this decision, continue consolidation and synchronization first. Do not resume optional research prototypes or feature development unless the user explicitly changes this priority.
