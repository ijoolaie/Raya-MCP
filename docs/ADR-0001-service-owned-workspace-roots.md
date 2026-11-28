# ADR-0001 — Service-owned workspace roots and broker-mediated writes

Date: 2026-11-28
Status: Accepted for isolated Phase 1 implementation; not Production authorization.
Decision owner: User approval in the 2026-11-28 continuation.

## Context

The approved strict single-link policy cannot be enforced by an admission-time `NumberOfLinks == 1` check when an untrusted client can modify the workspace tree or its ACLs. Same-user writable roots also allow the client to race path-based checks and mutate the trust boundary. The read-only pinned-root and read-operations research slices exist separately, but they are not yet one authenticated service path.

## Decision

1. A dedicated Windows Broker service identity owns every protected workspace root and the independent service configuration directory.
2. The authorized interactive client receives direct read-only access to protected roots. It receives no permission to create, replace, rename, delete, change ACLs, take ownership, or create child entries there.
3. All workspace mutations are mediated by the Broker service. The client never receives a writable root HANDLE and never performs direct filesystem writes inside protected roots.
4. Root IDs map to absolute paths only through trusted configuration stored outside workspace roots, in a service-owned directory with a protected, exact DACL. Requests carry root IDs and relative paths, never absolute root paths or caller-supplied identity.
5. The Broker authenticates the named-pipe peer from the OS-provided client token and session. Request fields cannot override the authenticated identity. The service verifies its own service SID and rejects enabled Backup, Restore, Take Ownership, or Debug privileges.
6. The Broker pins configured roots and resolves descendants through handle-relative opens. Every operation validates the opened object from the same HANDLE it uses. Reparse points and unsupported object types fail closed.
7. For read operations, bytes returned to the client are read from a random-name service-private snapshot whose protected DACL prevents client access; the snapshot is validated and read through the same HANDLE, then deleted before close. A source link-count check is admission-only and is never treated as a durable invariant.
8. For write operations, the Broker creates service-private temporary objects, validates them through owned HANDLEs, flushes them, and publishes them using operation-specific atomic semantics. No path-based fallback is allowed.
9. Directory enumeration is explicitly bounded and reports that it is not snapshot-consistent unless a later implementation supplies a stronger snapshot contract. Paging and concurrent mutation behavior must be specified before acceptance.
10. Unsupported operations return a structured fail-closed error. They must not fall back to the existing Node path-based handlers.

## Security consequences

- The client cannot create hard links inside protected roots because it has no directory-entry creation rights there.
- Client-created links outside the root do not grant write access to the underlying service-owned file; content changes remain mediated by the Broker. Reads must still use service-private snapshots to avoid relying on stale link-count observations.
- The service identity, protected config, root ownership/DACL, and authenticated pipe peer form one trust chain. A mismatch at any point prevents service readiness.
- The design intentionally does not promise atomic snapshots for mutable directory enumeration. It must not describe a first-page enumeration as a stable snapshot.
- The design does not weaken the approved strict single-link policy for objects where the operation contract requires it. Any exception requires a separately approved threat-model change.

## Scope and authorization boundary

This ADR authorizes implementation and testing only against disposable fixtures in the isolated staging clone. It does not authorize migration of real workspaces, changes to real workspace ACLs/owners, changes to the original checkout, persistent service deployment, production handler integration, or Production release.

## Phase 1 integration sequence

1. Load and validate client identity plus root registry from the independent service-owned config directory; bind the authenticated pipe token/session to the configured client SID.
2. Combine service startup, pinned parent/config/root HANDLEs, root owner/DACL validation, and registry lifecycle into one Broker process.
3. Integrate the framed request/response transport with request-scoped registry contexts and the existing read operations. Keep unsupported operations fail-closed.
4. Implement and test write operations with service-private temp files and atomic publish; then directory creation, move, edit, upload, and search with explicit concurrency semantics.
5. Add per-operation race, identity, authorization, cancellation, limits, and cleanup acceptance. Verify only changed/new tests; retain existing successful evidence for unchanged commits.
6. Integrate into the Local MCP dispatcher only after all filesystem operations have accepted native contracts and end-to-end Broker evidence. Until then, Production remains NO-GO.

## Acceptance rule

Phase 1 remains IN PROGRESS / NOT ACCEPTED until all 15 registered Local MCP filesystem operations/modes have a supported, authenticated Broker implementation and pass the operation matrix. A research probe, documentation update, or isolated unit test does not constitute end-to-end acceptance.
