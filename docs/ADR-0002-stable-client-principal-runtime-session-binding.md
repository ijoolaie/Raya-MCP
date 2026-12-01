# ADR-0002 — Stable client principal with runtime session binding

Date: 2026-11-30
Status: Accepted for isolated Phase 1 design and staging implementation; not Production authorization.
Decision owner: User instruction on 2026-11-30 to review the program logic and apply the best approach.
Supersedes: ADR-0001 section 5 only to the extent that it is interpreted as requiring a persisted, preconfigured numeric Session ID. All other ADR-0001 decisions remain unchanged.

## Context

The integrated Broker currently reads two values from service-owned `client.policy`: an authorized client SID and a numeric logon Session ID. At startup, `service_main` loads both values once. For every named-pipe connection, `authenticate_client` obtains the actual impersonated pipe token and accepts it only when both `TokenUser` and `TokenSessionId` equal those persisted values.

The authentication source is sound: the named-pipe impersonation token is authoritative, and caller-supplied request fields are not trusted. The persistence model is not sound for a long-running Windows service: Session IDs are runtime logon-session identifiers, not stable user identities. A normal logoff/logon can change the Session ID while the user's SID remains unchanged. Persisting the old value can deny the legitimate client until policy regeneration and service restart. It also does not express a real multi-session policy.

## Decision

1. The durable configured authorization principal remains one explicitly provisioned Windows user SID for the initial single-user product mode. Do not widen to Everyone, Users, or an implicit list of users.
2. `client.policy` stores the authorized SID and schema metadata; it does not store a numeric Session ID as a durable authorization credential.
3. For every pipe connection, the Broker must still impersonate the named-pipe client and obtain both `TokenUser` and `TokenSessionId` from that token. Reject the connection unless the SID matches the configured SID and the session ID is valid/retrieved successfully.
4. The authenticated request context is bound to the tuple `(client SID, runtime Session ID, root-registry generation)`. Session ID is used for per-connection/request isolation, snapshot ownership, diagnostics, and cleanup; it is not compared with a stale persisted number.
5. Multiple concurrent logon sessions for the same configured SID are treated as the same Windows security principal. They may connect, but their request/snapshot/session contexts must remain isolated by the runtime Session ID. A different SID remains denied.
6. If a future product requirement demands exclusive single-session access, implement an explicit, expiring active-session registration/lease protocol with authenticated lifecycle and fail-closed revocation. Do not simulate that policy by persisting a stale Session ID in a static file.
7. The named-pipe peer PID remains a correlation/diagnostic value. It is not proof of executable identity. If the threat model later requires restricting the caller to a specific executable, add a separate verified code-identity mechanism; do not treat PID alone as durable identity.
8. This change does not alter service identity, root ownership/DACL, root registry authorization, operation contracts, path handling, or fail-closed behavior. It does not authorize production integration.

## Security rationale

A Windows SID is the stable user security principal. Session ID describes the logon session in which a token is operating. Comparing the actual token SID on every connection preserves the cross-user authorization boundary. Retaining Session ID in the authenticated runtime context preserves isolation for per-session resources without turning a volatile identifier into persistent configuration.

The Broker must not accept a client-supplied SID or Session ID. Both values must come from the impersonated OS token. A failed impersonation, token query, SID comparison, or session query rejects the connection. Failure to revert impersonation remains process-fatal as currently implemented.

## Required implementation and acceptance

- Introduce a versioned `client.policy` schema with an authorized SID and no persisted Session ID.
- Keep legacy policy parsing fail-closed; do not silently reinterpret malformed or legacy records. The installer/provisioner must explicitly generate the new schema.
- Change authentication to compare the token SID with the configured SID and return/capture the token Session ID in the authenticated connection context.
- Ensure snapshot/session tables and all per-request resources include the runtime Session ID wherever session isolation is required.
- Add focused tests: authorized SID in two different sessions accepted with distinct contexts; wrong SID rejected regardless of session; token/session query failure rejected; no request payload can override identity; session-specific snapshots cannot be read/closed across sessions.
- Existing wrong-session-rejection tests are superseded only for this new policy contract; retain them as historical evidence, but replace with the new two-session isolation tests. Do not rerun unchanged protocol suites.
- Do not run production installation, change real ACLs, or switch Local MCP dispatchers.

## Root-registry generation clarification (2026-11-30)

The current staging service does not support root-policy hot reload: the root registry is initialized once during service startup and remains immutable until shutdown. Snapshot entries bind the authenticated SID, runtime Session ID, and root ID; the manager is process-local and all entries are destroyed during service shutdown/restart before the next registry generation is loaded. Therefore the root-registry generation is currently implicit in the service-instance lifetime, not a separately persisted or client-supplied value. Any future hot-reload or in-place registry replacement must add an explicit generation identifier to the authenticated resource context and snapshot matching contract before it is enabled.

## Consequences

- Ordinary logoff/logon by the authorized user does not require editing `client.policy` or restarting the service solely because Session ID changed.
- Multiple sessions of the same SID are authorized as the same principal, with runtime resource isolation.
- Multi-user authorization remains out of scope; adding more SIDs requires a separate policy/installer decision and acceptance.
- Production remains NO-GO until the operation matrix and all cross-cutting gates pass.
