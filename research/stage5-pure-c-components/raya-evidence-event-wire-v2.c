#include "raya-evidence-event-wire-v2.h"
#include <string.h>

static void put_u32(uint8_t *p, uint32_t v) {
    p[0] = (uint8_t)(v >> 24);
    p[1] = (uint8_t)(v >> 16);
    p[2] = (uint8_t)(v >> 8);
    p[3] = (uint8_t)v;
}

static uint32_t get_u32(const uint8_t *p) {
    return ((uint32_t)p[0] << 24) | ((uint32_t)p[1] << 16) |
           ((uint32_t)p[2] << 8) | (uint32_t)p[3];
}

static void put_u64(uint8_t *p, uint64_t v) {
    unsigned i;
    for (i = 0; i < 8u; ++i) p[i] = (uint8_t)(v >> (56u - (i * 8u)));
}

static uint64_t get_u64(const uint8_t *p) {
    uint64_t v = 0;
    unsigned i;
    for (i = 0; i < 8u; ++i) v = (v << 8) | (uint64_t)p[i];
    return v;
}

static int zero_bytes(const uint8_t *p, size_t n) {
    size_t i;
    uint8_t v = 0;
    for (i = 0; i < n; ++i) v |= p[i];
    return v == 0;
}

static int canonical_shape(const raya_evidence_event_v2 *e) {
    uint32_t i;
    if (!e || e->format_version != RAYA_EVIDENCE_V2_FORMAT ||
        e->causal_count > RAYA_EVIDENCE_V2_MAX_CAUSAL_REFS)
        return 0;
    for (i = 0; i < 4u; ++i) if (e->reserved[i] != 0u) return 0;
    for (i = e->causal_count; i < RAYA_EVIDENCE_V2_MAX_CAUSAL_REFS; ++i) {
        if (!zero_bytes(e->causal_event_ids[i], RAYA_EVIDENCE_V2_ID_BYTES))
            return 0;
    }
    return 1;
}

int raya_evidence_event_v2_encode(uint8_t *out, size_t capacity,
                                  size_t *out_length,
                                  const raya_evidence_event_v2 *e) {
    uint32_t i;
    if (out_length) *out_length = 0;
    if (!out || !out_length || capacity < RAYA_EVIDENCE_EVENT_V2_WIRE_SIZE ||
        !canonical_shape(e)) return 0;

    put_u32(out + 0, e->format_version);
    memcpy(out + 4, e->event_id, 16u);
    memcpy(out + 20, e->operation_id, 16u);
    memcpy(out + 36, e->operation_incarnation_id, 16u);
    memcpy(out + 52, e->producer_id, 16u);
    put_u32(out + 68, e->producer_role);
    memcpy(out + 72, e->process_instance_id, 16u);
    memcpy(out + 88, e->boot_id, 16u);
    put_u64(out + 104, e->producer_sequence);
    put_u32(out + 112, e->event_type);
    put_u32(out + 116, e->effect_plane);
    put_u32(out + 120, e->outcome);
    put_u32(out + 124, e->attempt);
    memcpy(out + 128, e->resource_token_id, 16u);
    memcpy(out + 144, e->evidence_reference_id, 16u);
    put_u32(out + 160, e->causal_count);
    for (i = 0; i < RAYA_EVIDENCE_V2_MAX_CAUSAL_REFS; ++i)
        memcpy(out + 164 + (i * 16u), e->causal_event_ids[i], 16u);
    memcpy(out + 228, e->recipient_id, 16u);
    memcpy(out + 244, e->payload_digest, 32u);
    memcpy(out + 276, e->idempotency_key, 16u);
    put_u32(out + 292, e->recipient_protocol_version);
    for (i = 0; i < 4u; ++i) put_u32(out + 296 + (i * 4u), e->reserved[i]);

    *out_length = RAYA_EVIDENCE_EVENT_V2_WIRE_SIZE;
    return 1;
}

int raya_evidence_event_v2_decode(const uint8_t *wire, size_t wire_length,
                                  raya_evidence_event_v2 *out) {
    uint32_t i;
    if (out) memset(out, 0, sizeof(*out));
    if (!wire || !out || wire_length != RAYA_EVIDENCE_EVENT_V2_WIRE_SIZE)
        return 0;

    out->format_version = get_u32(wire + 0);
    memcpy(out->event_id, wire + 4, 16u);
    memcpy(out->operation_id, wire + 20, 16u);
    memcpy(out->operation_incarnation_id, wire + 36, 16u);
    memcpy(out->producer_id, wire + 52, 16u);
    out->producer_role = get_u32(wire + 68);
    memcpy(out->process_instance_id, wire + 72, 16u);
    memcpy(out->boot_id, wire + 88, 16u);
    out->producer_sequence = get_u64(wire + 104);
    out->event_type = get_u32(wire + 112);
    out->effect_plane = get_u32(wire + 116);
    out->outcome = get_u32(wire + 120);
    out->attempt = get_u32(wire + 124);
    memcpy(out->resource_token_id, wire + 128, 16u);
    memcpy(out->evidence_reference_id, wire + 144, 16u);
    out->causal_count = get_u32(wire + 160);
    for (i = 0; i < RAYA_EVIDENCE_V2_MAX_CAUSAL_REFS; ++i)
        memcpy(out->causal_event_ids[i], wire + 164 + (i * 16u), 16u);
    memcpy(out->recipient_id, wire + 228, 16u);
    memcpy(out->payload_digest, wire + 244, 32u);
    memcpy(out->idempotency_key, wire + 276, 16u);
    out->recipient_protocol_version = get_u32(wire + 292);
    for (i = 0; i < 4u; ++i) out->reserved[i] = get_u32(wire + 296 + (i * 4u));

    if (!canonical_shape(out)) {
        memset(out, 0, sizeof(*out));
        return 0;
    }
    return 1;
}
