#include "raya-producer-envelope-v1.h"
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

static int nonzero(const uint8_t *p, size_t n) {
    size_t i;
    uint8_t v = 0;
    for (i = 0; i < n; ++i) v |= p[i];
    return v != 0;
}

static int valid_fields(const raya_producer_envelope_v1 *e) {
    if (!e || e->request_id == 0u || e->producer_sequence == 0u ||
        e->event_type == 0u || e->event_type > RAYA_PRODUCER_V1_EVENT_TYPE_MAX ||
        e->producer_role == 0u || e->producer_role > RAYA_PRODUCER_V1_ROLE_MAX ||
        e->payload_length == 0u ||
        e->payload_length > RAYA_PRODUCER_V1_MAX_PAYLOAD || !e->payload)
        return 0;
    if (!nonzero(e->event_id, RAYA_PRODUCER_V1_ID_BYTES) ||
        !nonzero(e->producer_id, RAYA_PRODUCER_V1_ID_BYTES) ||
        !nonzero(e->process_instance_id, RAYA_PRODUCER_V1_ID_BYTES) ||
        !nonzero(e->boot_id, RAYA_PRODUCER_V1_ID_BYTES) ||
        !nonzero(e->operation_id, RAYA_PRODUCER_V1_ID_BYTES) ||
        !nonzero(e->operation_incarnation_id, RAYA_PRODUCER_V1_ID_BYTES))
        return 0;
    return 1;
}

int raya_producer_v1_encode(uint8_t *out, size_t capacity, size_t *out_length,
                            const raya_producer_envelope_v1 *e) {
    size_t total;
    if (out_length) *out_length = 0;
    if (!out || !out_length || !valid_fields(e)) return 0;
    total = (size_t)RAYA_PRODUCER_V1_HEADER_SIZE + (size_t)e->payload_length;
    if (capacity < total) return 0;

    out[0] = 'R'; out[1] = 'Y'; out[2] = 'P'; out[3] = 'J';
    out[4] = RAYA_PRODUCER_V1_VERSION;
    out[5] = RAYA_PRODUCER_V1_MESSAGE_EVENT;
    out[6] = 0; out[7] = 0;
    put_u32(out + 8, e->request_id);
    put_u32(out + 12, e->payload_length);
    put_u64(out + 16, e->producer_sequence);
    memcpy(out + 24, e->event_id, RAYA_PRODUCER_V1_ID_BYTES);
    memcpy(out + 40, e->producer_id, RAYA_PRODUCER_V1_ID_BYTES);
    memcpy(out + 56, e->process_instance_id, RAYA_PRODUCER_V1_ID_BYTES);
    memcpy(out + 72, e->boot_id, RAYA_PRODUCER_V1_ID_BYTES);
    memcpy(out + 88, e->operation_id, RAYA_PRODUCER_V1_ID_BYTES);
    memcpy(out + 104, e->operation_incarnation_id, RAYA_PRODUCER_V1_ID_BYTES);
    put_u32(out + 120, e->event_type);
    put_u32(out + 124, e->producer_role);
    memcpy(out + RAYA_PRODUCER_V1_HEADER_SIZE, e->payload, e->payload_length);
    *out_length = total;
    return 1;
}

int raya_producer_v1_decode(const uint8_t *wire, size_t wire_length,
                            raya_producer_envelope_v1 *out) {
    uint32_t payload_length;
    if (out) memset(out, 0, sizeof(*out));
    if (!wire || !out || wire_length < RAYA_PRODUCER_V1_HEADER_SIZE) return 0;
    if (wire[0] != 'R' || wire[1] != 'Y' || wire[2] != 'P' || wire[3] != 'J' ||
        wire[4] != RAYA_PRODUCER_V1_VERSION ||
        wire[5] != RAYA_PRODUCER_V1_MESSAGE_EVENT ||
        wire[6] != 0u || wire[7] != 0u)
        return 0;

    payload_length = get_u32(wire + 12);
    if (payload_length == 0u || payload_length > RAYA_PRODUCER_V1_MAX_PAYLOAD ||
        wire_length != (size_t)RAYA_PRODUCER_V1_HEADER_SIZE + (size_t)payload_length)
        return 0;

    out->request_id = get_u32(wire + 8);
    out->payload_length = payload_length;
    out->producer_sequence = get_u64(wire + 16);
    memcpy(out->event_id, wire + 24, RAYA_PRODUCER_V1_ID_BYTES);
    memcpy(out->producer_id, wire + 40, RAYA_PRODUCER_V1_ID_BYTES);
    memcpy(out->process_instance_id, wire + 56, RAYA_PRODUCER_V1_ID_BYTES);
    memcpy(out->boot_id, wire + 72, RAYA_PRODUCER_V1_ID_BYTES);
    memcpy(out->operation_id, wire + 88, RAYA_PRODUCER_V1_ID_BYTES);
    memcpy(out->operation_incarnation_id, wire + 104, RAYA_PRODUCER_V1_ID_BYTES);
    out->event_type = get_u32(wire + 120);
    out->producer_role = get_u32(wire + 124);
    out->payload = wire + RAYA_PRODUCER_V1_HEADER_SIZE;
    if (!valid_fields(out)) {
        memset(out, 0, sizeof(*out));
        return 0;
    }
    return 1;
}
