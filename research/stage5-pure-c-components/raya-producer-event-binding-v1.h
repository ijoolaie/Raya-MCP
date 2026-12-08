#ifndef RAYA_PRODUCER_EVENT_BINDING_V1_H
#define RAYA_PRODUCER_EVENT_BINDING_V1_H

#include "raya-producer-envelope-v1.h"
#include "raya-evidence-event-wire-v2.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef enum {
    RAYA_PRODUCER_BINDING_INVALID = 0,
    RAYA_PRODUCER_BINDING_OK = 1,
    RAYA_PRODUCER_BINDING_PAYLOAD_INVALID = 2,
    RAYA_PRODUCER_BINDING_HEADER_MISMATCH = 3
} raya_producer_binding_result_v1;

/*
 * Decodes the canonical v2 event from the envelope's actual payload bytes,
 * then checks every duplicated identity/sequence/type/role field in the
 * envelope header against that decoded event. It does not authenticate the
 * envelope, authorize the producer, or run the event semantic validator.
 */
raya_producer_binding_result_v1 raya_producer_v1_decode_bound_event(
    const raya_producer_envelope_v1 *envelope,
    raya_evidence_event_v2 *event_out);

#ifdef __cplusplus
}
#endif
#endif
