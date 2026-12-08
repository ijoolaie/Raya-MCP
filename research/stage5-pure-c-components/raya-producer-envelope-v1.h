#ifndef RAYA_PRODUCER_ENVELOPE_V1_H
#define RAYA_PRODUCER_ENVELOPE_V1_H

#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

#define RAYA_PRODUCER_V1_HEADER_SIZE 128u
#define RAYA_PRODUCER_V1_MAX_PAYLOAD 16384u
#define RAYA_PRODUCER_V1_VERSION 1u
#define RAYA_PRODUCER_V1_MESSAGE_EVENT 1u
#define RAYA_PRODUCER_V1_EVENT_TYPE_MAX 22u
#define RAYA_PRODUCER_V1_ROLE_MAX 12u
#define RAYA_PRODUCER_V1_ID_BYTES 16u

typedef struct {
    uint32_t request_id;
    uint64_t producer_sequence;
    uint8_t event_id[RAYA_PRODUCER_V1_ID_BYTES];
    uint8_t producer_id[RAYA_PRODUCER_V1_ID_BYTES];
    uint8_t process_instance_id[RAYA_PRODUCER_V1_ID_BYTES];
    uint8_t boot_id[RAYA_PRODUCER_V1_ID_BYTES];
    uint8_t operation_id[RAYA_PRODUCER_V1_ID_BYTES];
    uint8_t operation_incarnation_id[RAYA_PRODUCER_V1_ID_BYTES];
    uint32_t event_type;
    uint32_t producer_role;
    const uint8_t *payload;
    uint32_t payload_length;
} raya_producer_envelope_v1;

/*
 * Pure bounded envelope codec. Producer identity, role, sequence, and payload
 * are caller claims. This codec does not authenticate peers, authorize events,
 * persist records, establish sequence completeness, or provide integrity.
 * The payload is opaque metadata bytes; callers must apply the separately
 * versioned event-schema validator before any future writer may consider it.
 */
int raya_producer_v1_encode(uint8_t *out, size_t capacity, size_t *output_length,
                            const raya_producer_envelope_v1 *envelope);
int raya_producer_v1_decode(const uint8_t *wire, size_t wire_length,
                            raya_producer_envelope_v1 *out);

#ifdef __cplusplus
}
#endif
#endif
