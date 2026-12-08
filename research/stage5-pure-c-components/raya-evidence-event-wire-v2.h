#ifndef RAYA_EVIDENCE_EVENT_WIRE_V2_H
#define RAYA_EVIDENCE_EVENT_WIRE_V2_H

#include <stddef.h>
#include <stdint.h>
#include "raya-evidence-events-v2.h"

#ifdef __cplusplus
extern "C" {
#endif

#define RAYA_EVIDENCE_EVENT_V2_WIRE_SIZE 312u

/*
 * Canonical fixed-size big-endian serialization of one v2 event structure.
 * This is a pure representation codec, not a validator, authenticator,
 * integrity mechanism, journal format, or persistence implementation.
 * Semantic checks remain the responsibility of raya_evidence_validate_batch_v2.
 */
int raya_evidence_event_v2_encode(uint8_t *out, size_t capacity,
                                  size_t *output_length,
                                  const raya_evidence_event_v2 *event);
int raya_evidence_event_v2_decode(const uint8_t *wire, size_t wire_length,
                                  raya_evidence_event_v2 *out);

#ifdef __cplusplus
}
#endif
#endif
