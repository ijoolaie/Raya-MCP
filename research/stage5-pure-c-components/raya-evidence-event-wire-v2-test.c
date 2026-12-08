#include "raya-evidence-event-wire-v2.h"
#include <stdio.h>
#include <string.h>

#define CHECK(x) do { ++checks; if (!(x)) { printf("FAIL line %d\n", __LINE__); return 1; } } while (0)
static unsigned checks;

static void fill(uint8_t *p, size_t n, uint8_t v) {
    size_t i;
    for (i = 0; i < n; ++i) p[i] = v;
}

int main(void) {
    uint8_t wire[RAYA_EVIDENCE_EVENT_V2_WIRE_SIZE];
    uint8_t saved;
    size_t n = 0;
    raya_evidence_event_v2 in, out;

    memset(&in, 0, sizeof(in));
    in.format_version = RAYA_EVIDENCE_V2_FORMAT;
    fill(in.event_id, 16u, 1u);
    fill(in.operation_id, 16u, 2u);
    fill(in.operation_incarnation_id, 16u, 3u);
    fill(in.producer_id, 16u, 4u);
    in.producer_role = RAYA_EVIDENCE_V2_PRODUCER_ADAPTER;
    fill(in.process_instance_id, 16u, 5u);
    fill(in.boot_id, 16u, 6u);
    in.producer_sequence = UINT64_C(0x0102030405060708);
    in.event_type = RAYA_EVIDENCE_V2_EVENT_HANDOFF_ATTEMPT;
    in.effect_plane = RAYA_EVIDENCE_V2_PLANE_HANDOFF;
    in.outcome = RAYA_EVIDENCE_V2_OUTCOME_ATTEMPTED;
    in.attempt = 9u;
    fill(in.resource_token_id, 16u, 7u);
    fill(in.evidence_reference_id, 16u, 8u);
    in.causal_count = 2u;
    fill(in.causal_event_ids[0], 16u, 9u);
    fill(in.causal_event_ids[1], 16u, 10u);
    fill(in.recipient_id, 16u, 11u);
    fill(in.payload_digest, 32u, 12u);
    fill(in.idempotency_key, 16u, 13u);
    in.recipient_protocol_version = 14u;

    CHECK(raya_evidence_event_v2_encode(wire, sizeof(wire), &n, &in));
    CHECK(n == RAYA_EVIDENCE_EVENT_V2_WIRE_SIZE);
    CHECK(wire[0] == 0u && wire[3] == RAYA_EVIDENCE_V2_FORMAT);
    CHECK(wire[4] == 1u && wire[19] == 1u);
    CHECK(wire[104] == 1u && wire[111] == 8u);
    CHECK(wire[112] == 0u && wire[115] == RAYA_EVIDENCE_V2_EVENT_HANDOFF_ATTEMPT);
    CHECK(wire[160] == 0u && wire[163] == 2u);
    CHECK(memcmp(wire + 164, in.causal_event_ids[0], 16u) == 0);
    CHECK(memcmp(wire + 180, in.causal_event_ids[1], 16u) == 0);
    CHECK(memcmp(wire + 244, in.payload_digest, 32u) == 0);
    CHECK(wire[292] == 0u && wire[295] == 14u);

    CHECK(raya_evidence_event_v2_decode(wire, n, &out));
    CHECK(out.format_version == in.format_version);
    CHECK(memcmp(out.event_id, in.event_id, 16u) == 0);
    CHECK(memcmp(out.operation_id, in.operation_id, 16u) == 0);
    CHECK(memcmp(out.operation_incarnation_id, in.operation_incarnation_id, 16u) == 0);
    CHECK(memcmp(out.producer_id, in.producer_id, 16u) == 0);
    CHECK(out.producer_role == in.producer_role);
    CHECK(memcmp(out.process_instance_id, in.process_instance_id, 16u) == 0);
    CHECK(memcmp(out.boot_id, in.boot_id, 16u) == 0);
    CHECK(out.producer_sequence == in.producer_sequence);
    CHECK(out.event_type == in.event_type && out.effect_plane == in.effect_plane);
    CHECK(out.outcome == in.outcome && out.attempt == in.attempt);
    CHECK(memcmp(out.resource_token_id, in.resource_token_id, 16u) == 0);
    CHECK(memcmp(out.evidence_reference_id, in.evidence_reference_id, 16u) == 0);
    CHECK(out.causal_count == in.causal_count);
    CHECK(memcmp(out.causal_event_ids, in.causal_event_ids, sizeof(in.causal_event_ids)) == 0);
    CHECK(memcmp(out.recipient_id, in.recipient_id, 16u) == 0);
    CHECK(memcmp(out.payload_digest, in.payload_digest, 32u) == 0);
    CHECK(memcmp(out.idempotency_key, in.idempotency_key, 16u) == 0);
    CHECK(out.recipient_protocol_version == in.recipient_protocol_version);

    CHECK(!raya_evidence_event_v2_decode(wire, n - 1u, &out));
    CHECK(!raya_evidence_event_v2_decode(wire, n + 1u, &out));
    CHECK(!raya_evidence_event_v2_decode(NULL, n, &out));
    CHECK(!raya_evidence_event_v2_decode(wire, n, NULL));
    CHECK(!raya_evidence_event_v2_encode(wire, sizeof(wire) - 1u, &n, &in) && n == 0u);
    CHECK(!raya_evidence_event_v2_encode(NULL, sizeof(wire), &n, &in));
    CHECK(!raya_evidence_event_v2_encode(wire, sizeof(wire), NULL, &in));

    saved = wire[3]; wire[3] = 3u; CHECK(!raya_evidence_event_v2_decode(wire, sizeof(wire), &out)); wire[3] = saved;
    saved = wire[296]; wire[296] = 1u; CHECK(!raya_evidence_event_v2_decode(wire, sizeof(wire), &out)); wire[296] = saved;
    saved = wire[163]; wire[163] = 5u; CHECK(!raya_evidence_event_v2_decode(wire, sizeof(wire), &out)); wire[163] = saved;

    in.format_version = 3u; CHECK(!raya_evidence_event_v2_encode(wire, sizeof(wire), &n, &in)); in.format_version = RAYA_EVIDENCE_V2_FORMAT;
    in.causal_count = 5u; CHECK(!raya_evidence_event_v2_encode(wire, sizeof(wire), &n, &in)); in.causal_count = 2u;
    in.reserved[2] = 1u; CHECK(!raya_evidence_event_v2_encode(wire, sizeof(wire), &n, &in)); in.reserved[2] = 0u;
    fill(in.causal_event_ids[3], 16u, 99u); CHECK(!raya_evidence_event_v2_encode(wire, sizeof(wire), &n, &in));

    printf("PASS raya-evidence-event-wire-v2 assertions: %u\n", checks);
    return 0;
}
