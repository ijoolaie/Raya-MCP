#include "raya-producer-event-binding-v1.h"
#include "raya-producer-authz-v1.h"
#include <stdio.h>
#include <string.h>

#define CHECK(x) do { ++checks; if (!(x)) { printf("FAIL line %d\n", __LINE__); return 1; } } while (0)
static unsigned checks;

static void fill(uint8_t *p, size_t n, uint8_t v) {
    size_t i;
    for (i = 0; i < n; ++i) p[i] = v;
}

int main(void) {
    uint8_t payload[RAYA_EVIDENCE_EVENT_V2_WIRE_SIZE];
    raya_evidence_event_v2 event, decoded;
    raya_evidence_v2_result validation_result;
    raya_trusted_producer_policy_v1 policy;
    raya_producer_envelope_v1 envelope;
    size_t payload_size = 0;

    memset(&event, 0, sizeof(event));
    event.format_version = RAYA_EVIDENCE_V2_FORMAT;
    fill(event.event_id, 16u, 1u);
    fill(event.operation_id, 16u, 2u);
    fill(event.operation_incarnation_id, 16u, 3u);
    fill(event.producer_id, 16u, 4u);
    event.producer_role = RAYA_EVIDENCE_V2_PRODUCER_SUBMITTER;
    fill(event.process_instance_id, 16u, 5u);
    fill(event.boot_id, 16u, 6u);
    event.producer_sequence = 1u;
    event.event_type = RAYA_EVIDENCE_V2_EVENT_ISSUE_ATTEMPT;
    event.effect_plane = RAYA_EVIDENCE_V2_PLANE_ISSUE;
    event.outcome = RAYA_EVIDENCE_V2_OUTCOME_ATTEMPTED;
    event.attempt = 1u;
    CHECK(raya_evidence_event_v2_encode(payload, sizeof(payload), &payload_size, &event));
    CHECK(payload_size == sizeof(payload));

    memset(&envelope, 0, sizeof(envelope));
    envelope.request_id = 9u;
    envelope.producer_sequence = event.producer_sequence;
    memcpy(envelope.event_id, event.event_id, 16u);
    memcpy(envelope.producer_id, event.producer_id, 16u);
    memcpy(envelope.process_instance_id, event.process_instance_id, 16u);
    memcpy(envelope.boot_id, event.boot_id, 16u);
    memcpy(envelope.operation_id, event.operation_id, 16u);
    memcpy(envelope.operation_incarnation_id, event.operation_incarnation_id, 16u);
    envelope.event_type = event.event_type;
    envelope.producer_role = event.producer_role;
    envelope.payload = payload;
    envelope.payload_length = sizeof(payload);

    memset(&policy, 0, sizeof(policy));
    memcpy(policy.producer_id, event.producer_id, 16u);
    memcpy(policy.process_instance_id, event.process_instance_id, 16u);
    memcpy(policy.boot_id, event.boot_id, 16u);
    policy.allowed_event_mask = UINT64_C(1) << (event.event_type - 1u);
    policy.allowed_role_mask = UINT64_C(1) << (event.producer_role - 1u);
    policy.scope = RAYA_PRODUCER_SCOPE_DEDICATED_ROLE;
    CHECK(raya_producer_v1_authorize(&policy, &envelope) ==
          RAYA_PRODUCER_AUTHZ_ALLOW_DEDICATED_ROLE_SCOPE);

    CHECK(raya_producer_v1_decode_bound_event(&envelope, &decoded) == RAYA_PRODUCER_BINDING_OK);
    CHECK(decoded.producer_sequence == event.producer_sequence);
    CHECK(decoded.event_type == event.event_type);
    CHECK(memcmp(decoded.event_id, event.event_id, 16u) == 0);
    CHECK(raya_evidence_validate_batch_v2(&decoded, 1u, &validation_result) ==
          RAYA_EVIDENCE_V2_STRUCTURAL_ONLY);

    envelope.producer_sequence++;
    CHECK(raya_producer_v1_decode_bound_event(&envelope, &decoded) == RAYA_PRODUCER_BINDING_HEADER_MISMATCH);
    envelope.producer_sequence--;
    envelope.event_type++;
    CHECK(raya_producer_v1_decode_bound_event(&envelope, &decoded) == RAYA_PRODUCER_BINDING_HEADER_MISMATCH);
    envelope.event_type--;
    envelope.producer_role++;
    CHECK(raya_producer_v1_decode_bound_event(&envelope, &decoded) == RAYA_PRODUCER_BINDING_HEADER_MISMATCH);
    envelope.producer_role--;
    envelope.producer_id[0]++;
    CHECK(raya_producer_v1_authorize(&policy, &envelope) == RAYA_PRODUCER_AUTHZ_DENY_PRODUCER);
    CHECK(raya_producer_v1_decode_bound_event(&envelope, &decoded) == RAYA_PRODUCER_BINDING_HEADER_MISMATCH);
    envelope.producer_id[0]--;
    envelope.operation_id[0]++;
    CHECK(raya_producer_v1_decode_bound_event(&envelope, &decoded) == RAYA_PRODUCER_BINDING_HEADER_MISMATCH);
    envelope.operation_id[0]--;
    envelope.operation_incarnation_id[0]++;
    CHECK(raya_producer_v1_decode_bound_event(&envelope, &decoded) == RAYA_PRODUCER_BINDING_HEADER_MISMATCH);
    envelope.operation_incarnation_id[0]--;

    payload[3] = 3u;
    CHECK(raya_producer_v1_decode_bound_event(&envelope, &decoded) == RAYA_PRODUCER_BINDING_PAYLOAD_INVALID);
    payload[3] = RAYA_EVIDENCE_V2_FORMAT;
    envelope.payload_length--;
    CHECK(raya_producer_v1_decode_bound_event(&envelope, &decoded) == RAYA_PRODUCER_BINDING_INVALID);
    envelope.payload_length++;
    envelope.payload = NULL;
    CHECK(raya_producer_v1_decode_bound_event(&envelope, &decoded) == RAYA_PRODUCER_BINDING_INVALID);
    CHECK(raya_producer_v1_decode_bound_event(NULL, &decoded) == RAYA_PRODUCER_BINDING_INVALID);
    CHECK(raya_producer_v1_decode_bound_event(&envelope, NULL) == RAYA_PRODUCER_BINDING_INVALID);

    printf("PASS raya-producer-event-binding-v1 assertions: %u\n", checks);
    return 0;
}
