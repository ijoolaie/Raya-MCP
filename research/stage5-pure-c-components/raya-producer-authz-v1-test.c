#include "raya-producer-authz-v1.h"
#include <stdio.h>
#include <string.h>

#define CHECK(x) do { ++checks; if (!(x)) { printf("FAIL line %d\n", __LINE__); return 1; } } while (0)
static unsigned checks;

static void fill_id(uint8_t *p, uint8_t value) {
    size_t i;
    for (i = 0; i < RAYA_PRODUCER_V1_ID_BYTES; ++i) p[i] = value;
}

int main(void) {
    raya_trusted_producer_policy_v1 p;
    raya_producer_envelope_v1 e;
    raya_producer_authz_result_v1 result;

    memset(&p, 0, sizeof(p));
    memset(&e, 0, sizeof(e));
    fill_id(p.producer_id, 2u);
    fill_id(p.process_instance_id, 3u);
    fill_id(p.boot_id, 4u);
    p.allowed_event_mask = UINT64_C(1) << 3;
    p.allowed_role_mask = UINT64_C(1) << 3;
    p.scope = RAYA_PRODUCER_SCOPE_DEDICATED_ROLE;

    e.request_id = 1u;
    e.producer_sequence = 1u;
    fill_id(e.event_id, 1u);
    fill_id(e.producer_id, 2u);
    fill_id(e.process_instance_id, 3u);
    fill_id(e.boot_id, 4u);
    fill_id(e.operation_id, 5u);
    fill_id(e.operation_incarnation_id, 6u);
    e.event_type = 4u;
    e.producer_role = 4u;

    result = raya_producer_v1_authorize(&p, &e);
    CHECK(result == RAYA_PRODUCER_AUTHZ_ALLOW_DEDICATED_ROLE_SCOPE);
    CHECK(raya_producer_v1_authorize(NULL, &e) == RAYA_PRODUCER_AUTHZ_DENY_INVALID);
    CHECK(raya_producer_v1_authorize(&p, NULL) == RAYA_PRODUCER_AUTHZ_DENY_INVALID);

    p.scope = RAYA_PRODUCER_SCOPE_INVALID;
    CHECK(raya_producer_v1_authorize(&p, &e) == RAYA_PRODUCER_AUTHZ_DENY_INVALID);
    p.scope = RAYA_PRODUCER_SCOPE_DEDICATED_ROLE;

    e.producer_id[0] = 9u;
    CHECK(raya_producer_v1_authorize(&p, &e) == RAYA_PRODUCER_AUTHZ_DENY_PRODUCER);
    e.producer_id[0] = 2u;
    e.process_instance_id[0] = 9u;
    CHECK(raya_producer_v1_authorize(&p, &e) == RAYA_PRODUCER_AUTHZ_DENY_PROCESS_INSTANCE);
    e.process_instance_id[0] = 3u;
    e.boot_id[0] = 9u;
    CHECK(raya_producer_v1_authorize(&p, &e) == RAYA_PRODUCER_AUTHZ_DENY_BOOT);
    e.boot_id[0] = 4u;

    e.event_type = 5u;
    CHECK(raya_producer_v1_authorize(&p, &e) == RAYA_PRODUCER_AUTHZ_DENY_EVENT);
    e.event_type = 4u;
    e.producer_role = 5u;
    CHECK(raya_producer_v1_authorize(&p, &e) == RAYA_PRODUCER_AUTHZ_DENY_ROLE);
    e.producer_role = 4u;

    p.scope = RAYA_PRODUCER_SCOPE_COMPOSITE_HOST;
    p.allowed_role_mask = 0u;
    CHECK(raya_producer_v1_authorize(&p, &e) == RAYA_PRODUCER_AUTHZ_ALLOW_COMPOSITE_SCOPE);
    e.producer_role = 13u;
    CHECK(raya_producer_v1_authorize(&p, &e) == RAYA_PRODUCER_AUTHZ_DENY_INVALID);
    e.producer_role = 4u;

    p.allowed_event_mask = 0u;
    CHECK(raya_producer_v1_authorize(&p, &e) == RAYA_PRODUCER_AUTHZ_DENY_INVALID);
    p.allowed_event_mask = UINT64_C(1) << 3;

    memset(p.producer_id, 0, sizeof(p.producer_id));
    CHECK(raya_producer_v1_authorize(&p, &e) == RAYA_PRODUCER_AUTHZ_DENY_INVALID);
    fill_id(p.producer_id, 2u);
    memset(e.event_id, 0, sizeof(e.event_id));
    CHECK(raya_producer_v1_authorize(&p, &e) == RAYA_PRODUCER_AUTHZ_DENY_INVALID);
    fill_id(e.event_id, 1u);
    e.request_id = 0u;
    CHECK(raya_producer_v1_authorize(&p, &e) == RAYA_PRODUCER_AUTHZ_DENY_INVALID);
    e.request_id = 1u;
    e.producer_sequence = 0u;
    CHECK(raya_producer_v1_authorize(&p, &e) == RAYA_PRODUCER_AUTHZ_DENY_INVALID);

    printf("PASS raya-producer-authz-v1 assertions: %u\n", checks);
    return 0;
}
