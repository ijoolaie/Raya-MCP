#include "raya-producer-event-binding-v1.h"
#include <string.h>

static int id_equal(const uint8_t *a, const uint8_t *b) {
    return memcmp(a, b, RAYA_PRODUCER_V1_ID_BYTES) == 0;
}

raya_producer_binding_result_v1 raya_producer_v1_decode_bound_event(
    const raya_producer_envelope_v1 *e,
    raya_evidence_event_v2 *out) {
    raya_evidence_event_v2 decoded;
    if (out) memset(out, 0, sizeof(*out));
    if (!e || !out || !e->payload ||
        e->payload_length != RAYA_EVIDENCE_EVENT_V2_WIRE_SIZE)
        return RAYA_PRODUCER_BINDING_INVALID;

    if (!raya_evidence_event_v2_decode(e->payload, e->payload_length, &decoded))
        return RAYA_PRODUCER_BINDING_PAYLOAD_INVALID;

    if (!id_equal(e->event_id, decoded.event_id) ||
        !id_equal(e->producer_id, decoded.producer_id) ||
        !id_equal(e->process_instance_id, decoded.process_instance_id) ||
        !id_equal(e->boot_id, decoded.boot_id) ||
        !id_equal(e->operation_id, decoded.operation_id) ||
        !id_equal(e->operation_incarnation_id, decoded.operation_incarnation_id) ||
        e->producer_sequence != decoded.producer_sequence ||
        e->event_type != decoded.event_type ||
        e->producer_role != decoded.producer_role)
        return RAYA_PRODUCER_BINDING_HEADER_MISMATCH;

    *out = decoded;
    return RAYA_PRODUCER_BINDING_OK;
}
