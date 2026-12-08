#include "raya-producer-authz-v1.h"
#include <string.h>

static int nonzero(const uint8_t *p, uint32_t n) {
    uint32_t i;
    uint8_t v = 0;
    for (i = 0; i < n; ++i) v |= p[i];
    return v != 0;
}

static int id_equal(const uint8_t *a, const uint8_t *b) {
    return memcmp(a, b, RAYA_PRODUCER_V1_ID_BYTES) == 0;
}

static int bit_allowed(uint64_t mask, uint32_t value) {
    if (value == 0u || value > 64u) return 0;
    return (mask & (UINT64_C(1) << (value - 1u))) != 0u;
}

raya_producer_authz_result_v1 raya_producer_v1_authorize(
    const raya_trusted_producer_policy_v1 *p,
    const raya_producer_envelope_v1 *e) {
    if (!p || !e || p->scope == RAYA_PRODUCER_SCOPE_INVALID ||
        (p->scope != RAYA_PRODUCER_SCOPE_COMPOSITE_HOST &&
         p->scope != RAYA_PRODUCER_SCOPE_DEDICATED_ROLE) ||
        !nonzero(p->producer_id, RAYA_PRODUCER_V1_ID_BYTES) ||
        !nonzero(p->process_instance_id, RAYA_PRODUCER_V1_ID_BYTES) ||
        !nonzero(p->boot_id, RAYA_PRODUCER_V1_ID_BYTES) ||
        p->allowed_event_mask == 0u ||
        e->request_id == 0u || e->producer_sequence == 0u ||
        e->event_type == 0u || e->event_type > RAYA_PRODUCER_V1_EVENT_TYPE_MAX ||
        e->producer_role == 0u || e->producer_role > RAYA_PRODUCER_V1_ROLE_MAX ||
        !nonzero(e->event_id, RAYA_PRODUCER_V1_ID_BYTES) ||
        !nonzero(e->producer_id, RAYA_PRODUCER_V1_ID_BYTES) ||
        !nonzero(e->process_instance_id, RAYA_PRODUCER_V1_ID_BYTES) ||
        !nonzero(e->boot_id, RAYA_PRODUCER_V1_ID_BYTES) ||
        !nonzero(e->operation_id, RAYA_PRODUCER_V1_ID_BYTES) ||
        !nonzero(e->operation_incarnation_id, RAYA_PRODUCER_V1_ID_BYTES))
        return RAYA_PRODUCER_AUTHZ_DENY_INVALID;

    if (!id_equal(p->producer_id, e->producer_id))
        return RAYA_PRODUCER_AUTHZ_DENY_PRODUCER;
    if (!id_equal(p->process_instance_id, e->process_instance_id))
        return RAYA_PRODUCER_AUTHZ_DENY_PROCESS_INSTANCE;
    if (!id_equal(p->boot_id, e->boot_id))
        return RAYA_PRODUCER_AUTHZ_DENY_BOOT;
    if (!bit_allowed(p->allowed_event_mask, e->event_type))
        return RAYA_PRODUCER_AUTHZ_DENY_EVENT;

    if (p->scope == RAYA_PRODUCER_SCOPE_COMPOSITE_HOST)
        return RAYA_PRODUCER_AUTHZ_ALLOW_COMPOSITE_SCOPE;
    if (!bit_allowed(p->allowed_role_mask, e->producer_role))
        return RAYA_PRODUCER_AUTHZ_DENY_ROLE;
    return RAYA_PRODUCER_AUTHZ_ALLOW_DEDICATED_ROLE_SCOPE;
}
