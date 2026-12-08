#include "raya-effect-policy-v2.h"
#include <stdio.h>
#include <string.h>

#define CHECK(x) do { ++checks; if (!(x)) { printf("FAIL line %d\n", __LINE__); return 1; } } while (0)
static unsigned checks;

static void make_policy(raya_effect_policy_v2 *p) {
    memset(p, 0, sizeof(*p));
    p->policy_version = RAYA_EFFECT_POLICY_V2_VERSION;
    memset(p->policy_id, 0x5a, sizeof(p->policy_id));
    p->operation_kind = RAYA_EFFECT_KIND_WRITE;
    p->allowed_effect_mask = RAYA_EFFECT_ISSUE | RAYA_EFFECT_HANDOFF | RAYA_EFFECT_RECIPIENT;
    p->required_effect_mask = RAYA_EFFECT_ISSUE;
    p->dependency_flags =
        RAYA_EFFECT_POLICY_REQUIRE_HANDOFF_IF_ISSUE_ACCEPTED |
        RAYA_EFFECT_POLICY_REQUIRE_RECIPIENT_IF_HANDOFF_TRANSFERRED;
}

int main(void) {
    raya_effect_policy_v2 p;
    raya_effect_state_v2 s[3];

    make_policy(&p);
    s[0] = RAYA_EFFECT_STATE_ISSUE_OS_ACCEPTED;
    s[1] = RAYA_EFFECT_STATE_HANDOFF_TRANSFERRED;
    s[2] = RAYA_EFFECT_STATE_RECIPIENT_ACCEPTED;
    CHECK(raya_effect_policy_v2_evaluate(&p, RAYA_EFFECT_KIND_WRITE, s) == RAYA_EFFECT_POLICY_DETERMINATE);

    s[2] = RAYA_EFFECT_STATE_RECIPIENT_NOT_ACCEPTED;
    CHECK(raya_effect_policy_v2_evaluate(&p, RAYA_EFFECT_KIND_WRITE, s) == RAYA_EFFECT_POLICY_DETERMINATE);
    s[2] = RAYA_EFFECT_STATE_NOT_STARTED;
    CHECK(raya_effect_policy_v2_evaluate(&p, RAYA_EFFECT_KIND_WRITE, s) == RAYA_EFFECT_POLICY_MISSING_REQUIRED);
    s[2] = RAYA_EFFECT_STATE_IN_PROGRESS;
    CHECK(raya_effect_policy_v2_evaluate(&p, RAYA_EFFECT_KIND_WRITE, s) == RAYA_EFFECT_POLICY_IN_PROGRESS);
    s[2] = RAYA_EFFECT_STATE_UNKNOWN;
    CHECK(raya_effect_policy_v2_evaluate(&p, RAYA_EFFECT_KIND_WRITE, s) == RAYA_EFFECT_POLICY_UNKNOWN);

    s[1] = RAYA_EFFECT_STATE_HANDOFF_NOT_TRANSFERRED;
    s[2] = RAYA_EFFECT_STATE_NOT_STARTED;
    CHECK(raya_effect_policy_v2_evaluate(&p, RAYA_EFFECT_KIND_WRITE, s) == RAYA_EFFECT_POLICY_DETERMINATE);
    s[2] = RAYA_EFFECT_STATE_RECIPIENT_NOT_ACCEPTED;
    CHECK(raya_effect_policy_v2_evaluate(&p, RAYA_EFFECT_KIND_WRITE, s) == RAYA_EFFECT_POLICY_SEQUENCE_VIOLATION);

    s[0] = RAYA_EFFECT_STATE_ISSUE_NOT_SUBMITTED;
    s[1] = RAYA_EFFECT_STATE_NOT_STARTED;
    s[2] = RAYA_EFFECT_STATE_NOT_STARTED;
    CHECK(raya_effect_policy_v2_evaluate(&p, RAYA_EFFECT_KIND_WRITE, s) == RAYA_EFFECT_POLICY_DETERMINATE);
    s[1] = RAYA_EFFECT_STATE_HANDOFF_NOT_TRANSFERRED;
    CHECK(raya_effect_policy_v2_evaluate(&p, RAYA_EFFECT_KIND_WRITE, s) == RAYA_EFFECT_POLICY_SEQUENCE_VIOLATION);

    s[0] = RAYA_EFFECT_STATE_NOT_STARTED;
    s[1] = RAYA_EFFECT_STATE_NOT_STARTED;
    CHECK(raya_effect_policy_v2_evaluate(&p, RAYA_EFFECT_KIND_WRITE, s) == RAYA_EFFECT_POLICY_MISSING_REQUIRED);
    s[0] = RAYA_EFFECT_STATE_IN_PROGRESS;
    CHECK(raya_effect_policy_v2_evaluate(&p, RAYA_EFFECT_KIND_WRITE, s) == RAYA_EFFECT_POLICY_IN_PROGRESS);
    s[0] = RAYA_EFFECT_STATE_UNKNOWN;
    CHECK(raya_effect_policy_v2_evaluate(&p, RAYA_EFFECT_KIND_WRITE, s) == RAYA_EFFECT_POLICY_UNKNOWN);

    s[0] = RAYA_EFFECT_STATE_ISSUE_OS_ACCEPTED;
    s[1] = RAYA_EFFECT_STATE_NOT_STARTED;
    s[2] = RAYA_EFFECT_STATE_NOT_STARTED;
    CHECK(raya_effect_policy_v2_evaluate(&p, RAYA_EFFECT_KIND_WRITE, s) == RAYA_EFFECT_POLICY_MISSING_REQUIRED);

    CHECK(raya_effect_policy_v2_evaluate(&p, RAYA_EFFECT_KIND_READ, s) == RAYA_EFFECT_POLICY_KIND_MISMATCH);
    CHECK(raya_effect_policy_v2_evaluate(NULL, RAYA_EFFECT_KIND_WRITE, s) == RAYA_EFFECT_POLICY_INVALID);
    CHECK(raya_effect_policy_v2_evaluate(&p, RAYA_EFFECT_KIND_WRITE, NULL) == RAYA_EFFECT_POLICY_INVALID);

    p.policy_version = 1u;
    CHECK(raya_effect_policy_v2_evaluate(&p, RAYA_EFFECT_KIND_WRITE, s) == RAYA_EFFECT_POLICY_INVALID);
    p.policy_version = RAYA_EFFECT_POLICY_V2_VERSION;
    memset(p.policy_id, 0, sizeof(p.policy_id));
    CHECK(raya_effect_policy_v2_evaluate(&p, RAYA_EFFECT_KIND_WRITE, s) == RAYA_EFFECT_POLICY_INVALID);
    memset(p.policy_id, 0x5a, sizeof(p.policy_id));

    p.allowed_effect_mask |= 8u;
    CHECK(raya_effect_policy_v2_evaluate(&p, RAYA_EFFECT_KIND_WRITE, s) == RAYA_EFFECT_POLICY_INVALID);
    p.allowed_effect_mask &= 7u;
    p.required_effect_mask |= 8u;
    CHECK(raya_effect_policy_v2_evaluate(&p, RAYA_EFFECT_KIND_WRITE, s) == RAYA_EFFECT_POLICY_INVALID);
    p.required_effect_mask &= 7u;
    p.dependency_flags |= 4u;
    CHECK(raya_effect_policy_v2_evaluate(&p, RAYA_EFFECT_KIND_WRITE, s) == RAYA_EFFECT_POLICY_INVALID);
    p.dependency_flags &= 3u;

    p.required_effect_mask = 0u;
    CHECK(raya_effect_policy_v2_evaluate(&p, RAYA_EFFECT_KIND_WRITE, s) == RAYA_EFFECT_POLICY_INVALID);
    p.required_effect_mask = RAYA_EFFECT_ISSUE;
    p.allowed_effect_mask = RAYA_EFFECT_ISSUE | RAYA_EFFECT_HANDOFF;
    CHECK(raya_effect_policy_v2_evaluate(&p, RAYA_EFFECT_KIND_WRITE, s) == RAYA_EFFECT_POLICY_INVALID);
    p.allowed_effect_mask = RAYA_EFFECT_ISSUE | RAYA_EFFECT_HANDOFF | RAYA_EFFECT_RECIPIENT;
    p.dependency_flags = RAYA_EFFECT_POLICY_REQUIRE_RECIPIENT_IF_HANDOFF_TRANSFERRED;
    CHECK(raya_effect_policy_v2_evaluate(&p, RAYA_EFFECT_KIND_WRITE, s) == RAYA_EFFECT_POLICY_INVALID);

    make_policy(&p);
    p.allowed_effect_mask = RAYA_EFFECT_ISSUE;
    p.required_effect_mask = RAYA_EFFECT_ISSUE;
    p.dependency_flags = 0u;
    s[0] = RAYA_EFFECT_STATE_ISSUE_OS_ACCEPTED;
    s[1] = RAYA_EFFECT_STATE_NOT_STARTED;
    s[2] = RAYA_EFFECT_STATE_NOT_STARTED;
    CHECK(raya_effect_policy_v2_evaluate(&p, RAYA_EFFECT_KIND_WRITE, s) == RAYA_EFFECT_POLICY_DETERMINATE);
    s[1] = RAYA_EFFECT_STATE_HANDOFF_TRANSFERRED;
    CHECK(raya_effect_policy_v2_evaluate(&p, RAYA_EFFECT_KIND_WRITE, s) == RAYA_EFFECT_POLICY_UNGOVERNED_EFFECT);

    make_policy(&p);
    s[0] = RAYA_EFFECT_STATE_ISSUE_OS_ACCEPTED;
    s[1] = RAYA_EFFECT_STATE_HANDOFF_TRANSFERRED;
    s[2] = (raya_effect_state_v2)99;
    CHECK(raya_effect_policy_v2_evaluate(&p, RAYA_EFFECT_KIND_WRITE, s) == RAYA_EFFECT_POLICY_INVALID_STATE);

    printf("PASS raya-effect-policy-v2 assertions: %u\n", checks);
    return 0;
}
