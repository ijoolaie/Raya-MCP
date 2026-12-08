#ifndef RAYA_PRODUCER_AUTHZ_V1_H
#define RAYA_PRODUCER_AUTHZ_V1_H

#include <stdint.h>
#include "raya-producer-envelope-v1.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef enum {
    RAYA_PRODUCER_SCOPE_INVALID = 0,
    RAYA_PRODUCER_SCOPE_COMPOSITE_HOST = 1,
    RAYA_PRODUCER_SCOPE_DEDICATED_ROLE = 2
} raya_producer_scope_v1;

typedef struct {
    uint8_t producer_id[RAYA_PRODUCER_V1_ID_BYTES];
    uint8_t process_instance_id[RAYA_PRODUCER_V1_ID_BYTES];
    uint8_t boot_id[RAYA_PRODUCER_V1_ID_BYTES];
    uint64_t allowed_event_mask;
    uint64_t allowed_role_mask;
    raya_producer_scope_v1 scope;
} raya_trusted_producer_policy_v1;

typedef enum {
    RAYA_PRODUCER_AUTHZ_DENY_INVALID = 0,
    RAYA_PRODUCER_AUTHZ_ALLOW_COMPOSITE_SCOPE = 1,
    RAYA_PRODUCER_AUTHZ_ALLOW_DEDICATED_ROLE_SCOPE = 2,
    RAYA_PRODUCER_AUTHZ_DENY_PRODUCER = 3,
    RAYA_PRODUCER_AUTHZ_DENY_PROCESS_INSTANCE = 4,
    RAYA_PRODUCER_AUTHZ_DENY_BOOT = 5,
    RAYA_PRODUCER_AUTHZ_DENY_EVENT = 6,
    RAYA_PRODUCER_AUTHZ_DENY_ROLE = 7
} raya_producer_authz_result_v1;

/*
 * Pure policy evaluator only. 'policy' must come from trusted server-side
 * configuration selected after OS peer authentication; this function cannot
 * authenticate a pipe peer or prove the caller constructed that policy.
 *
 * COMPOSITE_HOST authorizes the process principal for event types but does not
 * authenticate the envelope's in-process role claim. DEDICATED_ROLE additionally
 * constrains the role to the configured role mask, assuming the OS principal
 * really belongs to that isolated producer process.
 */
raya_producer_authz_result_v1 raya_producer_v1_authorize(
    const raya_trusted_producer_policy_v1 *policy,
    const raya_producer_envelope_v1 *envelope);

#ifdef __cplusplus
}
#endif
#endif
