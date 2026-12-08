#include "raya-producer-envelope-v1.h"
#include <stdio.h>
#include <string.h>

#define CHECK(x) do { ++checks; if (!(x)) { printf("FAIL line %d\n", __LINE__); return 1; } } while (0)
static unsigned checks;

static void fill_id(uint8_t *p, uint8_t value) {
    size_t i;
    for (i = 0; i < RAYA_PRODUCER_V1_ID_BYTES; ++i) p[i] = value;
}

int main(void) {
    uint8_t wire[RAYA_PRODUCER_V1_HEADER_SIZE + RAYA_PRODUCER_V1_MAX_PAYLOAD];
    uint8_t payload[4] = { 0x11u, 0x22u, 0x33u, 0x44u };
    uint8_t saved;
    size_t n = 0;
    raya_producer_envelope_v1 in, out;

    memset(&in, 0, sizeof(in));
    in.request_id = 7u;
    in.producer_sequence = UINT64_C(0x0102030405060708);
    fill_id(in.event_id, 1u);
    fill_id(in.producer_id, 2u);
    fill_id(in.process_instance_id, 3u);
    fill_id(in.boot_id, 4u);
    fill_id(in.operation_id, 5u);
    fill_id(in.operation_incarnation_id, 6u);
    in.event_type = 4u;
    in.producer_role = 4u;
    in.payload = payload;
    in.payload_length = sizeof(payload);

    CHECK(raya_producer_v1_encode(wire, sizeof(wire), &n, &in));
    CHECK(n == RAYA_PRODUCER_V1_HEADER_SIZE + sizeof(payload));
    CHECK(memcmp(wire, "RYPJ", 4u) == 0);
    CHECK(wire[4] == 1u && wire[5] == 1u && wire[6] == 0u && wire[7] == 0u);
    CHECK(wire[8] == 0u && wire[11] == 7u);
    CHECK(wire[12] == 0u && wire[15] == sizeof(payload));
    CHECK(wire[16] == 1u && wire[23] == 8u);
    CHECK(memcmp(wire + 24, in.event_id, 16u) == 0);
    CHECK(memcmp(wire + 40, in.producer_id, 16u) == 0);
    CHECK(memcmp(wire + 56, in.process_instance_id, 16u) == 0);
    CHECK(memcmp(wire + 72, in.boot_id, 16u) == 0);
    CHECK(memcmp(wire + 88, in.operation_id, 16u) == 0);
    CHECK(memcmp(wire + 104, in.operation_incarnation_id, 16u) == 0);
    CHECK(wire[123] == 4u && wire[127] == 4u);
    CHECK(memcmp(wire + RAYA_PRODUCER_V1_HEADER_SIZE, payload, sizeof(payload)) == 0);

    CHECK(raya_producer_v1_decode(wire, n, &out));
    CHECK(out.request_id == in.request_id && out.producer_sequence == in.producer_sequence);
    CHECK(out.event_type == in.event_type && out.producer_role == in.producer_role);
    CHECK(out.payload_length == sizeof(payload));
    CHECK(memcmp(out.payload, payload, sizeof(payload)) == 0);
    CHECK(memcmp(out.event_id, in.event_id, 16u) == 0);
    CHECK(memcmp(out.producer_id, in.producer_id, 16u) == 0);
    CHECK(memcmp(out.process_instance_id, in.process_instance_id, 16u) == 0);
    CHECK(memcmp(out.boot_id, in.boot_id, 16u) == 0);
    CHECK(memcmp(out.operation_id, in.operation_id, 16u) == 0);
    CHECK(memcmp(out.operation_incarnation_id, in.operation_incarnation_id, 16u) == 0);

    CHECK(!raya_producer_v1_decode(wire, RAYA_PRODUCER_V1_HEADER_SIZE - 1u, &out));
    CHECK(!raya_producer_v1_decode(wire, n - 1u, &out));
    CHECK(!raya_producer_v1_decode(wire, n + 1u, &out));
    CHECK(!raya_producer_v1_decode(NULL, n, &out));
    CHECK(!raya_producer_v1_decode(wire, n, NULL));

    saved = wire[0]; wire[0] = 'X'; CHECK(!raya_producer_v1_decode(wire, n, &out)); wire[0] = saved;
    saved = wire[4]; wire[4] = 2u; CHECK(!raya_producer_v1_decode(wire, n, &out)); wire[4] = saved;
    saved = wire[5]; wire[5] = 2u; CHECK(!raya_producer_v1_decode(wire, n, &out)); wire[5] = saved;
    saved = wire[6]; wire[6] = 1u; CHECK(!raya_producer_v1_decode(wire, n, &out)); wire[6] = saved;
    saved = wire[7]; wire[7] = 1u; CHECK(!raya_producer_v1_decode(wire, n, &out)); wire[7] = saved;

    memset(wire + 8, 0, 4u); CHECK(!raya_producer_v1_decode(wire, n, &out));
    wire[11] = 7u;
    memset(wire + 16, 0, 8u); CHECK(!raya_producer_v1_decode(wire, n, &out));
    wire[23] = 8u;
    memset(wire + 24, 0, 16u); CHECK(!raya_producer_v1_decode(wire, n, &out));
    wire[24] = 1u;
    memset(wire + 40, 0, 16u); CHECK(!raya_producer_v1_decode(wire, n, &out));
    wire[40] = 2u;
    memset(wire + 56, 0, 16u); CHECK(!raya_producer_v1_decode(wire, n, &out));
    wire[56] = 3u;
    memset(wire + 72, 0, 16u); CHECK(!raya_producer_v1_decode(wire, n, &out));
    wire[72] = 4u;
    memset(wire + 88, 0, 16u); CHECK(!raya_producer_v1_decode(wire, n, &out));
    wire[88] = 5u;
    memset(wire + 104, 0, 16u); CHECK(!raya_producer_v1_decode(wire, n, &out));
    wire[104] = 6u;
    memset(wire + 120, 0, 4u); CHECK(!raya_producer_v1_decode(wire, n, &out));
    wire[123] = 4u;
    memset(wire + 124, 0, 4u); CHECK(!raya_producer_v1_decode(wire, n, &out));
    wire[127] = 4u;

    memset(wire + 12, 0, 4u); CHECK(!raya_producer_v1_decode(wire, n, &out));
    wire[15] = 4u;
    wire[15] = 0xFFu; CHECK(!raya_producer_v1_decode(wire, n, &out)); wire[15] = 4u;
    memset(wire + 120, 0, 4u); wire[123] = 23u; CHECK(!raya_producer_v1_decode(wire, n, &out)); wire[123] = 4u;
    memset(wire + 124, 0, 4u); wire[127] = 13u; CHECK(!raya_producer_v1_decode(wire, n, &out)); wire[127] = 4u;

    n = 99u;
    CHECK(!raya_producer_v1_encode(wire, 100u, &n, &in) && n == 0u);
    CHECK(!raya_producer_v1_encode(NULL, sizeof(wire), &n, &in));
    CHECK(!raya_producer_v1_encode(wire, sizeof(wire), NULL, &in));
    CHECK(!raya_producer_v1_encode(wire, 100u, &n, &in) && n == 0u);

    in.request_id = 0u; CHECK(!raya_producer_v1_encode(wire, sizeof(wire), &n, &in)); in.request_id = 7u;
    in.producer_sequence = 0u; CHECK(!raya_producer_v1_encode(wire, sizeof(wire), &n, &in)); in.producer_sequence = 1u;
    in.event_type = 23u; CHECK(!raya_producer_v1_encode(wire, sizeof(wire), &n, &in)); in.event_type = 4u;
    in.producer_role = 13u; CHECK(!raya_producer_v1_encode(wire, sizeof(wire), &n, &in)); in.producer_role = 4u;
    in.payload = NULL; CHECK(!raya_producer_v1_encode(wire, sizeof(wire), &n, &in)); in.payload = payload;
    in.payload_length = 0u; CHECK(!raya_producer_v1_encode(wire, sizeof(wire), &n, &in)); in.payload_length = sizeof(payload);
    in.payload_length = RAYA_PRODUCER_V1_MAX_PAYLOAD + 1u; CHECK(!raya_producer_v1_encode(wire, sizeof(wire), &n, &in));

    printf("PASS raya-producer-envelope-v1 assertions: %u\n", checks);
    return 0;
}
