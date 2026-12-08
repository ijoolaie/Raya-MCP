#ifndef RAYA_EFFECT_POLICY_V2_H
#define RAYA_EFFECT_POLICY_V2_H

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

#define RAYA_EFFECT_POLICY_V2_VERSION 2u
#define RAYA_EFFECT_POLICY_V2_ID_BYTES 16u

typedef enum {
    RAYA_EFFECT_KIND_INVALID = 0,
    RAYA_EFFECT_KIND_GENERIC = 1,
    RAYA_EFFECT_KIND_READ = 2,
    RAYA_EFFECT_KIND_WRITE = 3,
    RAYA_EFFECT_KIND_MESSAGE = 4
} raya_effect_operation_kind_v2;

typedef enum {
    RAYA_EFFECT_ISSUE = 1u,
    RAYA_EFFECT_HANDOFF = 2u,
    RAYA_EFFECT_RECIPIENT = 4u
} raya_effect_plane_v2;

typedef enum {
    RAYA_EFFECT_STATE_NOT_STARTED = 0,
    RAYA_EFFECT_STATE_IN_PROGRESS = 1,
    RAYA_EFFECT_STATE_ISSUE_OS_ACCEPTED = 2,
    RAYA_EFFECT_STATE_ISSUE_NOT_SUBMITTED = 3,
    RAYA_EFFECT_STATE_HANDOFF_TRANSFERRED = 4,
    RAYA_EFFECT_STATE_HANDOFF_NOT_TRANSFERRED = 5,
    RAYA_EFFECT_STATE_RECIPIENT_ACCEPTED = 6,
    RAYA_EFFECT_STATE_RECIPIENT_NOT_ACCEPTED = 7,
    RAYA_EFFECT_STATE_UNKNOWN = 8
} raya_effect_state_v2;

typedef enum {
    RAYA_EFFECT_POLICY_REQUIRE_HANDOFF_IF_ISSUE_ACCEPTED = 1u,
    RAYA_EFFECT_POLICY_REQUIRE_RECIPIENT_IF_HANDOFF_TRANSFERRED = 2u
} raya_effect_policy_flag_v2;

/*
 * Immutable, versioned policy record supplied by a trusted policy registry.
 * This module does not create that registry, authenticate its source, or map
 * GENERIC/READ/WRITE/MESSAGE to product policies. No production policy is
 * defined by this prototype.
 *
 * required_effect_mask contains unconditional requirements.
 * dependency_flags add conditional requirements for the selected profile.
 * allowed_effect_mask defines every effect plane the profile may record.
 */
typedef struct {
    uint32_t policy_version;
    uint8_t policy_id[RAYA_EFFECT_POLICY_V2_ID_BYTES];
    raya_effect_operation_kind_v2 operation_kind;
    uint32_t allowed_effect_mask;
    uint32_t required_effect_mask;
    uint32_t dependency_flags;
} raya_effect_policy_v2;

typedef enum {
    RAYA_EFFECT_POLICY_INVALID = 0,
    RAYA_EFFECT_POLICY_KIND_MISMATCH = 1,
    RAYA_EFFECT_POLICY_INVALID_STATE = 2,
    RAYA_EFFECT_POLICY_UNGOVERNED_EFFECT = 3,
    RAYA_EFFECT_POLICY_MISSING_REQUIRED = 4,
    RAYA_EFFECT_POLICY_IN_PROGRESS = 5,
    RAYA_EFFECT_POLICY_UNKNOWN = 6,
    RAYA_EFFECT_POLICY_SEQUENCE_VIOLATION = 7,
    RAYA_EFFECT_POLICY_DETERMINATE = 8
} raya_effect_policy_result_v2;

/*
 * DETERMINATE means only that every effect required by this exact policy
 * record has a plane-specific resolved state and no started effect remains
 * ambiguous. It does NOT mean business success, recipient commit, safe retry,
 * resource release, or permission to take any action.
 */
raya_effect_policy_result_v2 raya_effect_policy_v2_evaluate(
    const raya_effect_policy_v2 *policy,
    raya_effect_operation_kind_v2 operation_kind,
    const raya_effect_state_v2 states[3]);

#ifdef __cplusplus
}
#endif
#endif
