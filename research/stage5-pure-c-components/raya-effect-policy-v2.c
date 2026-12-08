#include "raya-effect-policy-v2.h"
#include <string.h>

#define EFFECT_MASK_ALL 7u
#define FLAG_MASK_ALL 3u

static int id_nonzero(const uint8_t *p) {
    uint32_t i;
    uint8_t v = 0u;
    for (i = 0u; i < RAYA_EFFECT_POLICY_V2_ID_BYTES; ++i) v |= p[i];
    return v != 0u;
}

static int state_valid(uint32_t plane, raya_effect_state_v2 state) {
    if (state == RAYA_EFFECT_STATE_NOT_STARTED ||
        state == RAYA_EFFECT_STATE_IN_PROGRESS ||
        state == RAYA_EFFECT_STATE_UNKNOWN) return 1;
    if (plane == 0u)
        return state == RAYA_EFFECT_STATE_ISSUE_OS_ACCEPTED ||
               state == RAYA_EFFECT_STATE_ISSUE_NOT_SUBMITTED;
    if (plane == 1u)
        return state == RAYA_EFFECT_STATE_HANDOFF_TRANSFERRED ||
               state == RAYA_EFFECT_STATE_HANDOFF_NOT_TRANSFERRED;
    return state == RAYA_EFFECT_STATE_RECIPIENT_ACCEPTED ||
           state == RAYA_EFFECT_STATE_RECIPIENT_NOT_ACCEPTED;
}

static int state_resolved(uint32_t plane, raya_effect_state_v2 state) {
    return state_valid(plane, state) &&
           state != RAYA_EFFECT_STATE_NOT_STARTED &&
           state != RAYA_EFFECT_STATE_IN_PROGRESS &&
           state != RAYA_EFFECT_STATE_UNKNOWN;
}

static int policy_valid(const raya_effect_policy_v2 *p) {
    if (!p || p->policy_version != RAYA_EFFECT_POLICY_V2_VERSION ||
        !id_nonzero(p->policy_id) ||
        p->operation_kind < RAYA_EFFECT_KIND_GENERIC ||
        p->operation_kind > RAYA_EFFECT_KIND_MESSAGE ||
        p->allowed_effect_mask == 0u ||
        p->required_effect_mask == 0u ||
        (p->allowed_effect_mask & ~EFFECT_MASK_ALL) != 0u ||
        (p->required_effect_mask & ~p->allowed_effect_mask) != 0u ||
        (p->dependency_flags & ~FLAG_MASK_ALL) != 0u)
        return 0;

    if ((p->dependency_flags & RAYA_EFFECT_POLICY_REQUIRE_HANDOFF_IF_ISSUE_ACCEPTED) != 0u) {
        if ((p->required_effect_mask & RAYA_EFFECT_ISSUE) == 0u ||
            (p->allowed_effect_mask & (RAYA_EFFECT_ISSUE | RAYA_EFFECT_HANDOFF)) !=
                (RAYA_EFFECT_ISSUE | RAYA_EFFECT_HANDOFF))
            return 0;
    }
    if ((p->dependency_flags & RAYA_EFFECT_POLICY_REQUIRE_RECIPIENT_IF_HANDOFF_TRANSFERRED) != 0u) {
        if ((p->allowed_effect_mask & (RAYA_EFFECT_HANDOFF | RAYA_EFFECT_RECIPIENT)) !=
                (RAYA_EFFECT_HANDOFF | RAYA_EFFECT_RECIPIENT) ||
            ((p->required_effect_mask & RAYA_EFFECT_HANDOFF) == 0u &&
             (p->dependency_flags & RAYA_EFFECT_POLICY_REQUIRE_HANDOFF_IF_ISSUE_ACCEPTED) == 0u))
            return 0;
    }
    return 1;
}

raya_effect_policy_result_v2 raya_effect_policy_v2_evaluate(
    const raya_effect_policy_v2 *p,
    raya_effect_operation_kind_v2 kind,
    const raya_effect_state_v2 states[3]) {
    uint32_t i;
    const uint32_t masks[3] = {
        RAYA_EFFECT_ISSUE, RAYA_EFFECT_HANDOFF, RAYA_EFFECT_RECIPIENT
    };

    if (!policy_valid(p) || !states) return RAYA_EFFECT_POLICY_INVALID;
    if (kind != p->operation_kind) return RAYA_EFFECT_POLICY_KIND_MISMATCH;

    for (i = 0u; i < 3u; ++i) {
        if (!state_valid(i, states[i])) return RAYA_EFFECT_POLICY_INVALID_STATE;
        if ((p->allowed_effect_mask & masks[i]) == 0u) {
            if (states[i] != RAYA_EFFECT_STATE_NOT_STARTED)
                return RAYA_EFFECT_POLICY_UNGOVERNED_EFFECT;
            continue;
        }
        if (states[i] == RAYA_EFFECT_STATE_IN_PROGRESS)
            return RAYA_EFFECT_POLICY_IN_PROGRESS;
        if (states[i] == RAYA_EFFECT_STATE_UNKNOWN)
            return RAYA_EFFECT_POLICY_UNKNOWN;
        if ((p->required_effect_mask & masks[i]) != 0u &&
            !state_resolved(i, states[i]))
            return RAYA_EFFECT_POLICY_MISSING_REQUIRED;
    }

    if ((p->dependency_flags & RAYA_EFFECT_POLICY_REQUIRE_HANDOFF_IF_ISSUE_ACCEPTED) != 0u) {
        if (states[0] == RAYA_EFFECT_STATE_ISSUE_OS_ACCEPTED) {
            if (!state_resolved(1u, states[1]))
                return RAYA_EFFECT_POLICY_MISSING_REQUIRED;
        } else if (states[0] == RAYA_EFFECT_STATE_ISSUE_NOT_SUBMITTED) {
            if (states[1] != RAYA_EFFECT_STATE_NOT_STARTED)
                return RAYA_EFFECT_POLICY_SEQUENCE_VIOLATION;
        } else {
            return RAYA_EFFECT_POLICY_MISSING_REQUIRED;
        }
    }

    if ((p->dependency_flags & RAYA_EFFECT_POLICY_REQUIRE_RECIPIENT_IF_HANDOFF_TRANSFERRED) != 0u) {
        if (states[1] == RAYA_EFFECT_STATE_HANDOFF_TRANSFERRED) {
            if (!state_resolved(2u, states[2]))
                return RAYA_EFFECT_POLICY_MISSING_REQUIRED;
        } else if (states[1] == RAYA_EFFECT_STATE_HANDOFF_NOT_TRANSFERRED) {
            if (states[2] != RAYA_EFFECT_STATE_NOT_STARTED)
                return RAYA_EFFECT_POLICY_SEQUENCE_VIOLATION;
        } else if (states[1] == RAYA_EFFECT_STATE_NOT_STARTED &&
                   (p->dependency_flags & RAYA_EFFECT_POLICY_REQUIRE_HANDOFF_IF_ISSUE_ACCEPTED) != 0u &&
                   states[0] == RAYA_EFFECT_STATE_ISSUE_NOT_SUBMITTED) {
            if (states[2] != RAYA_EFFECT_STATE_NOT_STARTED)
                return RAYA_EFFECT_POLICY_SEQUENCE_VIOLATION;
        } else {
            return RAYA_EFFECT_POLICY_MISSING_REQUIRED;
        }
    }

    return RAYA_EFFECT_POLICY_DETERMINATE;
}
