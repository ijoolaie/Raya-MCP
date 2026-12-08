# Stage 5 pure-C components (research extraction)

This directory contains six separately testable C components extracted from the Stage 5 prototype. It is a research-only extraction from the source worktree; it is **not** a production integration and does not change the broker, Journal, Supervisor, privileged helper, or runtime paths.

## Contents

1. `raya-effect-policy-v2` — evaluates supplied effect-plane state against a supplied policy.
2. `raya-evidence-events-v2` — structural and consistency checks for evidence events.
3. `raya-evidence-event-wire-v2` — fixed-size canonical big-endian wire codec for evidence events.
4. `raya-producer-envelope-v1` — producer-envelope codec.
5. `raya-producer-authz-v1` — evaluates a supplied authorization policy.
6. `raya-producer-event-binding-v1` — checks consistency between decoded event payload and envelope fields.

Each component includes its `.c`, `.h`, and standalone test source. The extraction intentionally excludes Journal and Supervisor sources.

## Build and test

The six test programs were built and run independently with MSVC 14.51.36231 using C11 and warnings-as-errors:

```powershell
cl /nologo /W4 /WX /TC /std:c11 <component-sources-and-test.c> /Fe:<test.exe>
<test.exe>
```

Dependencies when compiling a test:

- Effect Policy: `raya-effect-policy-v2.c` + `raya-effect-policy-v2-test.c`
- Evidence Events: `raya-evidence-events-v2.c` + `raya-evidence-events-v2-test.c`
- Event Wire: `raya-evidence-events-v2.c`, `raya-evidence-event-wire-v2.c`, `raya-evidence-event-wire-v2-test.c`
- Producer Envelope: `raya-producer-envelope-v1.c` + `raya-producer-envelope-v1-test.c`
- Producer Authorization: `raya-producer-envelope-v1.c`, `raya-producer-authz-v1.c`, `raya-producer-authz-v1-test.c`
- Producer Event Binding: `raya-evidence-events-v2.c`, `raya-evidence-event-wire-v2.c`, `raya-producer-envelope-v1.c`, `raya-producer-authz-v1.c`, `raya-producer-event-binding-v1.c`, `raya-producer-event-binding-v1-test.c`

The previously executed isolated test run reported 1,241 successful assertions/checks and zero failures. Re-run the commands in the target environment before relying on that result; this note is a record of the source-worktree test, not a claim that every target toolchain or platform has been validated.

## Security and semantic boundaries

- **No producer authentication:** producer identity, role, sequence, and payload claims are not authenticated by these components. The authorization evaluator does not authenticate an OS pipe peer; its policy must come from trusted server-side configuration after peer authentication.
- **No authorization enforcement:** the authorization module evaluates a supplied policy; it is not a trusted policy registry, identity provider, or enforcement boundary by itself.
- **No integrity or persistence:** the codecs provide serialization/deserialization only. They do not provide cryptographic integrity, signatures, durable storage, journaling, replay protection, or anti-rollback.
- **Evidence validation is limited:** evidence checks are structural/consistency checks. Claimed producer identity/role are not authenticated. Recipient receipts remain unresolved in this validator. Causal references are checked for topological consistency, not global chronological truth.
- **Event binding is not semantic validation:** it compares duplicated envelope/event fields but does not authenticate, authorize, or prove that an event is valid business evidence.
- **Effect policy is not business success:** `DETERMINATE` is only a policy evaluation result; it does not prove recipient commit, business success, or safe retry. This module does not supply or authenticate product policy.
- **Wire codec is not a protocol security layer:** canonical fixed-size big-endian encoding does not imply message authentication, transport security, replay defense, or safe framing.

## Acceptance status

Research extraction only. **Not accepted for production (NO-GO).** Do not connect these modules to the privileged broker, Journal, Supervisor, filesystem mutation paths, or production transport based solely on the standalone tests. Production use requires independently reviewed identity/authentication, policy provenance and enforcement, integrity, replay/rollback handling, durable receipt semantics, and end-to-end integration/security testing.
