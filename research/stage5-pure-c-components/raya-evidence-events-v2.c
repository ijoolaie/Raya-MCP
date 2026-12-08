#include "raya-evidence-events-v2.h"
#include <string.h>

static int bytes_nonzero(const uint8_t *p, size_t n) {
    size_t i;
    uint8_t v = 0;
    for (i = 0; i < n; ++i) v |= p[i];
    return v != 0;
}

static int all_zero_u32(const uint32_t *p, size_t count) {
    size_t i;
    for (i = 0; i < count; ++i) if (p[i] != 0u) return 0;
    return 1;
}

static int id_equal(const uint8_t a[16], const uint8_t b[16]) {
    return memcmp(a, b, RAYA_EVIDENCE_V2_ID_BYTES) == 0;
}

static int event_equal(const raya_evidence_event_v2 *a,
                       const raya_evidence_event_v2 *b) {
    if (a->format_version != b->format_version ||
        !id_equal(a->event_id, b->event_id) ||
        !id_equal(a->operation_id, b->operation_id) ||
        !id_equal(a->operation_incarnation_id, b->operation_incarnation_id) ||
        !id_equal(a->producer_id, b->producer_id) ||
        a->producer_role != b->producer_role ||
        !id_equal(a->process_instance_id, b->process_instance_id) ||
        !id_equal(a->boot_id, b->boot_id) ||
        a->producer_sequence != b->producer_sequence ||
        a->event_type != b->event_type || a->effect_plane != b->effect_plane ||
        a->outcome != b->outcome || a->attempt != b->attempt ||
        !id_equal(a->resource_token_id, b->resource_token_id) ||
        !id_equal(a->evidence_reference_id, b->evidence_reference_id) ||
        a->causal_count != b->causal_count ||
        !id_equal(a->recipient_id, b->recipient_id) ||
        memcmp(a->payload_digest, b->payload_digest, RAYA_EVIDENCE_V2_DIGEST_BYTES) != 0 ||
        !id_equal(a->idempotency_key, b->idempotency_key) ||
        a->recipient_protocol_version != b->recipient_protocol_version ||
        memcmp(a->reserved, b->reserved, sizeof(a->reserved)) != 0) return 0;
    if (memcmp(a->causal_event_ids, b->causal_event_ids,
               sizeof(a->causal_event_ids)) != 0) return 0;
    return 1;
}

static uint32_t expected_plane(uint32_t type) {
    switch (type) {
    case RAYA_EVIDENCE_V2_EVENT_OPERATION_ID_RESERVED: return RAYA_EVIDENCE_V2_PLANE_IDENTITY;
    case RAYA_EVIDENCE_V2_EVENT_OPERATION_ACCEPTED: return RAYA_EVIDENCE_V2_PLANE_ADMISSION;
    case RAYA_EVIDENCE_V2_EVENT_ISSUE_ATTEMPT:
    case RAYA_EVIDENCE_V2_EVENT_ISSUE_RESULT: return RAYA_EVIDENCE_V2_PLANE_ISSUE;
    case RAYA_EVIDENCE_V2_EVENT_HANDOFF_ATTEMPT:
    case RAYA_EVIDENCE_V2_EVENT_HANDOFF_RESULT: return RAYA_EVIDENCE_V2_PLANE_HANDOFF;
    case RAYA_EVIDENCE_V2_EVENT_WORKER_STARTED:
    case RAYA_EVIDENCE_V2_EVENT_WORKER_COMPLETION: return RAYA_EVIDENCE_V2_PLANE_WORKER;
    case RAYA_EVIDENCE_V2_EVENT_HANDLE_CLOSE_ATTEMPT:
    case RAYA_EVIDENCE_V2_EVENT_HANDLE_CLOSE_RESULT: return RAYA_EVIDENCE_V2_PLANE_HANDLE;
    case RAYA_EVIDENCE_V2_EVENT_FINALIZER_RESULT: return RAYA_EVIDENCE_V2_PLANE_FINALIZER;
    case RAYA_EVIDENCE_V2_EVENT_OWNER_RELEASE_RESULT: return RAYA_EVIDENCE_V2_PLANE_OWNER;
    case RAYA_EVIDENCE_V2_EVENT_RESERVATION_RELEASE_RESULT: return RAYA_EVIDENCE_V2_PLANE_RESERVATION;
    case RAYA_EVIDENCE_V2_EVENT_REGISTRY_RELEASE_RESULT: return RAYA_EVIDENCE_V2_PLANE_REGISTRY;
    case RAYA_EVIDENCE_V2_EVENT_ACK_ATTEMPT:
    case RAYA_EVIDENCE_V2_EVENT_ACK_RESULT: return RAYA_EVIDENCE_V2_PLANE_ACK;
    case RAYA_EVIDENCE_V2_EVENT_CALLBACK_INVOKED:
    case RAYA_EVIDENCE_V2_EVENT_CALLBACK_RETURNED:
    case RAYA_EVIDENCE_V2_EVENT_CALLBACK_RECEIPT: return RAYA_EVIDENCE_V2_PLANE_CALLBACK;
    case RAYA_EVIDENCE_V2_EVENT_RECIPIENT_WRITE_ATTEMPT:
    case RAYA_EVIDENCE_V2_EVENT_RECIPIENT_WRITE_RECEIPT: return RAYA_EVIDENCE_V2_PLANE_RECIPIENT;
    case RAYA_EVIDENCE_V2_EVENT_ENVELOPE_DISPOSITION: return RAYA_EVIDENCE_V2_PLANE_ENVELOPE;
    default: return 0;
    }
}

static uint32_t expected_producer_role(uint32_t type) {
    switch (type) {
    case RAYA_EVIDENCE_V2_EVENT_OPERATION_ID_RESERVED:
        return RAYA_EVIDENCE_V2_PRODUCER_ID_ALLOCATOR;
    case RAYA_EVIDENCE_V2_EVENT_OPERATION_ACCEPTED:
        return RAYA_EVIDENCE_V2_PRODUCER_ADMISSION_OWNER;
    case RAYA_EVIDENCE_V2_EVENT_ISSUE_ATTEMPT:
    case RAYA_EVIDENCE_V2_EVENT_ISSUE_RESULT:
    case RAYA_EVIDENCE_V2_EVENT_ACK_ATTEMPT:
    case RAYA_EVIDENCE_V2_EVENT_ACK_RESULT:
    case RAYA_EVIDENCE_V2_EVENT_RECIPIENT_WRITE_ATTEMPT:
        return RAYA_EVIDENCE_V2_PRODUCER_SUBMITTER;
    case RAYA_EVIDENCE_V2_EVENT_HANDOFF_ATTEMPT:
    case RAYA_EVIDENCE_V2_EVENT_ENVELOPE_DISPOSITION:
        return RAYA_EVIDENCE_V2_PRODUCER_ADAPTER;
    case RAYA_EVIDENCE_V2_EVENT_HANDOFF_RESULT:
    case RAYA_EVIDENCE_V2_EVENT_WORKER_STARTED:
    case RAYA_EVIDENCE_V2_EVENT_WORKER_COMPLETION:
        return RAYA_EVIDENCE_V2_PRODUCER_WORKER;
    case RAYA_EVIDENCE_V2_EVENT_HANDLE_CLOSE_ATTEMPT:
    case RAYA_EVIDENCE_V2_EVENT_HANDLE_CLOSE_RESULT:
        return RAYA_EVIDENCE_V2_PRODUCER_HANDLE_OWNER;
    case RAYA_EVIDENCE_V2_EVENT_FINALIZER_RESULT:
        return RAYA_EVIDENCE_V2_PRODUCER_FINALIZER;
    case RAYA_EVIDENCE_V2_EVENT_OWNER_RELEASE_RESULT:
        return RAYA_EVIDENCE_V2_PRODUCER_PIPE_OWNER;
    case RAYA_EVIDENCE_V2_EVENT_RESERVATION_RELEASE_RESULT:
        return RAYA_EVIDENCE_V2_PRODUCER_RESERVATION_OWNER;
    case RAYA_EVIDENCE_V2_EVENT_REGISTRY_RELEASE_RESULT:
        return RAYA_EVIDENCE_V2_PRODUCER_REGISTRY_OWNER;
    case RAYA_EVIDENCE_V2_EVENT_CALLBACK_INVOKED:
    case RAYA_EVIDENCE_V2_EVENT_CALLBACK_RETURNED:
        return RAYA_EVIDENCE_V2_PRODUCER_CALLBACK_INVOKER;
    case RAYA_EVIDENCE_V2_EVENT_CALLBACK_RECEIPT:
    case RAYA_EVIDENCE_V2_EVENT_RECIPIENT_WRITE_RECEIPT:
        return RAYA_EVIDENCE_V2_PRODUCER_RECIPIENT;
    default: return 0;
    }
}

static int outcome_allowed(uint32_t type, uint32_t outcome) {
    switch (type) {
    case RAYA_EVIDENCE_V2_EVENT_OPERATION_ID_RESERVED:
        return outcome == RAYA_EVIDENCE_V2_OUTCOME_OPERATION_ID_RESERVED;
    case RAYA_EVIDENCE_V2_EVENT_OPERATION_ACCEPTED:
        return outcome == RAYA_EVIDENCE_V2_OUTCOME_ACCEPTED ||
               outcome == RAYA_EVIDENCE_V2_OUTCOME_REJECTED;
    case RAYA_EVIDENCE_V2_EVENT_ISSUE_ATTEMPT:
    case RAYA_EVIDENCE_V2_EVENT_HANDOFF_ATTEMPT:
    case RAYA_EVIDENCE_V2_EVENT_HANDLE_CLOSE_ATTEMPT:
    case RAYA_EVIDENCE_V2_EVENT_ACK_ATTEMPT:
    case RAYA_EVIDENCE_V2_EVENT_RECIPIENT_WRITE_ATTEMPT:
        return outcome == RAYA_EVIDENCE_V2_OUTCOME_ATTEMPTED;
    case RAYA_EVIDENCE_V2_EVENT_ISSUE_RESULT:
        return outcome == RAYA_EVIDENCE_V2_OUTCOME_OS_ACCEPTED ||
               outcome == RAYA_EVIDENCE_V2_OUTCOME_PROVEN_NOT_SUBMITTED ||
               outcome == RAYA_EVIDENCE_V2_OUTCOME_UNKNOWN;
    case RAYA_EVIDENCE_V2_EVENT_HANDOFF_RESULT:
        return outcome == RAYA_EVIDENCE_V2_OUTCOME_TRANSFERRED ||
               outcome == RAYA_EVIDENCE_V2_OUTCOME_NOT_TRANSFERRED ||
               outcome == RAYA_EVIDENCE_V2_OUTCOME_UNKNOWN;
    case RAYA_EVIDENCE_V2_EVENT_WORKER_STARTED:
        return outcome == RAYA_EVIDENCE_V2_OUTCOME_STARTED;
    case RAYA_EVIDENCE_V2_EVENT_WORKER_COMPLETION:
        return outcome == RAYA_EVIDENCE_V2_OUTCOME_TERMINAL_SUCCESS ||
               outcome == RAYA_EVIDENCE_V2_OUTCOME_TERMINAL_ABORTED ||
               outcome == RAYA_EVIDENCE_V2_OUTCOME_FAILED ||
               outcome == RAYA_EVIDENCE_V2_OUTCOME_UNKNOWN;
    case RAYA_EVIDENCE_V2_EVENT_HANDLE_CLOSE_RESULT:
        return outcome == RAYA_EVIDENCE_V2_OUTCOME_HANDLE_CLOSED ||
               outcome == RAYA_EVIDENCE_V2_OUTCOME_HANDLE_CLOSE_FAILED ||
               outcome == RAYA_EVIDENCE_V2_OUTCOME_UNKNOWN;
    case RAYA_EVIDENCE_V2_EVENT_FINALIZER_RESULT:
        return outcome == RAYA_EVIDENCE_V2_OUTCOME_FINALIZER_COMMITTED ||
               outcome == RAYA_EVIDENCE_V2_OUTCOME_FINALIZER_NOT_COMMITTED ||
               outcome == RAYA_EVIDENCE_V2_OUTCOME_UNKNOWN;
    case RAYA_EVIDENCE_V2_EVENT_OWNER_RELEASE_RESULT:
        return outcome == RAYA_EVIDENCE_V2_OUTCOME_OWNER_RELEASED ||
               outcome == RAYA_EVIDENCE_V2_OUTCOME_OWNER_NOT_RELEASED ||
               outcome == RAYA_EVIDENCE_V2_OUTCOME_UNKNOWN;
    case RAYA_EVIDENCE_V2_EVENT_RESERVATION_RELEASE_RESULT:
        return outcome == RAYA_EVIDENCE_V2_OUTCOME_RESERVATION_RELEASED ||
               outcome == RAYA_EVIDENCE_V2_OUTCOME_RESERVATION_NOT_RELEASED ||
               outcome == RAYA_EVIDENCE_V2_OUTCOME_UNKNOWN;
    case RAYA_EVIDENCE_V2_EVENT_REGISTRY_RELEASE_RESULT:
        return outcome == RAYA_EVIDENCE_V2_OUTCOME_REGISTRY_RELEASED ||
               outcome == RAYA_EVIDENCE_V2_OUTCOME_REGISTRY_NOT_RELEASED ||
               outcome == RAYA_EVIDENCE_V2_OUTCOME_UNKNOWN;
    case RAYA_EVIDENCE_V2_EVENT_ACK_RESULT:
        return outcome == RAYA_EVIDENCE_V2_OUTCOME_ACK_COMMITTED ||
               outcome == RAYA_EVIDENCE_V2_OUTCOME_ACK_NOT_COMMITTED ||
               outcome == RAYA_EVIDENCE_V2_OUTCOME_NOTIFICATION_FAILED_AFTER_COMMIT ||
               outcome == RAYA_EVIDENCE_V2_OUTCOME_UNKNOWN;
    case RAYA_EVIDENCE_V2_EVENT_CALLBACK_INVOKED:
        return outcome == RAYA_EVIDENCE_V2_OUTCOME_INVOKED;
    case RAYA_EVIDENCE_V2_EVENT_CALLBACK_RETURNED:
        return outcome == RAYA_EVIDENCE_V2_OUTCOME_RETURNED ||
               outcome == RAYA_EVIDENCE_V2_OUTCOME_FAILED ||
               outcome == RAYA_EVIDENCE_V2_OUTCOME_UNKNOWN;
    case RAYA_EVIDENCE_V2_EVENT_CALLBACK_RECEIPT:
        return outcome == RAYA_EVIDENCE_V2_OUTCOME_RECEIVED ||
               outcome == RAYA_EVIDENCE_V2_OUTCOME_UNKNOWN;
    case RAYA_EVIDENCE_V2_EVENT_RECIPIENT_WRITE_RECEIPT:
        return outcome == RAYA_EVIDENCE_V2_OUTCOME_RECIPIENT_COMMITTED ||
               outcome == RAYA_EVIDENCE_V2_OUTCOME_RECIPIENT_NOT_COMMITTED ||
               outcome == RAYA_EVIDENCE_V2_OUTCOME_UNKNOWN;
    case RAYA_EVIDENCE_V2_EVENT_ENVELOPE_DISPOSITION:
        return outcome == RAYA_EVIDENCE_V2_OUTCOME_FREED ||
               outcome == RAYA_EVIDENCE_V2_OUTCOME_RETAINED ||
               outcome == RAYA_EVIDENCE_V2_OUTCOME_QUARANTINED ||
               outcome == RAYA_EVIDENCE_V2_OUTCOME_UNKNOWN;
    default: return 0;
    }
}

static int attempt_type_for_result(uint32_t type) {
    switch (type) {
    case RAYA_EVIDENCE_V2_EVENT_ISSUE_RESULT: return RAYA_EVIDENCE_V2_EVENT_ISSUE_ATTEMPT;
    case RAYA_EVIDENCE_V2_EVENT_HANDOFF_RESULT: return RAYA_EVIDENCE_V2_EVENT_HANDOFF_ATTEMPT;
    case RAYA_EVIDENCE_V2_EVENT_HANDLE_CLOSE_RESULT: return RAYA_EVIDENCE_V2_EVENT_HANDLE_CLOSE_ATTEMPT;
    case RAYA_EVIDENCE_V2_EVENT_ACK_RESULT: return RAYA_EVIDENCE_V2_EVENT_ACK_ATTEMPT;
    case RAYA_EVIDENCE_V2_EVENT_RECIPIENT_WRITE_RECEIPT: return RAYA_EVIDENCE_V2_EVENT_RECIPIENT_WRITE_ATTEMPT;
    default: return 0;
    }
}

static uint32_t required_cause_type(uint32_t type) {
    int attempt_type = attempt_type_for_result(type);
    if (attempt_type != 0) return (uint32_t)attempt_type;
    switch (type) {
    case RAYA_EVIDENCE_V2_EVENT_WORKER_COMPLETION:
        return RAYA_EVIDENCE_V2_EVENT_WORKER_STARTED;
    case RAYA_EVIDENCE_V2_EVENT_CALLBACK_RETURNED:
    case RAYA_EVIDENCE_V2_EVENT_CALLBACK_RECEIPT:
        return RAYA_EVIDENCE_V2_EVENT_CALLBACK_INVOKED;
    default: return 0;
    }
}

static int same_producer_required(uint32_t result_type) {
    return result_type == RAYA_EVIDENCE_V2_EVENT_ISSUE_RESULT ||
           result_type == RAYA_EVIDENCE_V2_EVENT_HANDLE_CLOSE_RESULT ||
           result_type == RAYA_EVIDENCE_V2_EVENT_ACK_RESULT ||
           result_type == RAYA_EVIDENCE_V2_EVENT_CALLBACK_RETURNED ||
           result_type == RAYA_EVIDENCE_V2_EVENT_WORKER_COMPLETION;
}

raya_evidence_v2_status raya_evidence_validate_batch_v2(
    const raya_evidence_event_v2 *events, size_t event_count,
    raya_evidence_v2_result *result) {
    raya_evidence_v2_result local;
    size_t i, j, k;
    if (result == NULL) return RAYA_EVIDENCE_V2_INVALID;
    memset(result, 0, sizeof(*result));
    local.status = RAYA_EVIDENCE_V2_INVALID;
    local.events_validated = 0;
    local.duplicate_observations = 0;
    local.unresolved_observations = 0;
    if ((events == NULL && event_count != 0u) || event_count == 0u) {
        result->status = RAYA_EVIDENCE_V2_INVALID;
        return result->status;
    }
    if (event_count > RAYA_EVIDENCE_V2_MAX_EVENTS) {
        result->status = RAYA_EVIDENCE_V2_LIMIT_EXCEEDED;
        return result->status;
    }

    for (i = 0; i < event_count; ++i) {
        const raya_evidence_event_v2 *e = &events[i];
        int duplicate = 0;
        if (!bytes_nonzero(e->event_id, 16)) {
            result->status = RAYA_EVIDENCE_V2_INVALID;
            return result->status;
        }
        for (j = 0; j < i; ++j) {
            if (id_equal(events[j].event_id, e->event_id)) {
                if (!event_equal(&events[j], e)) {
                    result->status = RAYA_EVIDENCE_V2_CONFLICT;
                    return result->status;
                }
                duplicate = 1;
                break;
            }
            if (id_equal(events[j].producer_id, e->producer_id) &&
                id_equal(events[j].process_instance_id, e->process_instance_id) &&
                id_equal(events[j].boot_id, e->boot_id) &&
                events[j].producer_sequence == e->producer_sequence) {
                result->status = RAYA_EVIDENCE_V2_CONFLICT;
                return result->status;
            }
        }
        if (duplicate) {
            ++local.duplicate_observations;
            continue;
        }
        if (e->format_version != RAYA_EVIDENCE_V2_FORMAT ||
            !bytes_nonzero(e->event_id, 16) || !bytes_nonzero(e->operation_id, 16) ||
            !bytes_nonzero(e->operation_incarnation_id, 16) ||
            !bytes_nonzero(e->producer_id, 16) || !bytes_nonzero(e->process_instance_id, 16) ||
            !bytes_nonzero(e->boot_id, 16) || e->producer_sequence == 0u ||
            e->causal_count > RAYA_EVIDENCE_V2_MAX_CAUSAL_REFS ||
            e->event_type < RAYA_EVIDENCE_V2_EVENT_OPERATION_ACCEPTED ||
            e->event_type > RAYA_EVIDENCE_V2_EVENT_OPERATION_ID_RESERVED ||
            e->effect_plane != expected_plane(e->event_type) ||
            e->producer_role != expected_producer_role(e->event_type) ||
            !all_zero_u32(e->reserved, 4) ||
            !outcome_allowed(e->event_type, e->outcome)) {
            result->status = RAYA_EVIDENCE_V2_INVALID;
            return result->status;
        }
        {
            int write_event = e->event_type == RAYA_EVIDENCE_V2_EVENT_RECIPIENT_WRITE_ATTEMPT ||
                              e->event_type == RAYA_EVIDENCE_V2_EVENT_RECIPIENT_WRITE_RECEIPT;
            int callback_event = e->event_type == RAYA_EVIDENCE_V2_EVENT_CALLBACK_INVOKED ||
                                 e->event_type == RAYA_EVIDENCE_V2_EVENT_CALLBACK_RECEIPT;
            int resource_event = e->event_type == RAYA_EVIDENCE_V2_EVENT_HANDLE_CLOSE_ATTEMPT ||
                                 e->event_type == RAYA_EVIDENCE_V2_EVENT_HANDLE_CLOSE_RESULT ||
                                 e->event_type == RAYA_EVIDENCE_V2_EVENT_FINALIZER_RESULT ||
                                 e->event_type == RAYA_EVIDENCE_V2_EVENT_OWNER_RELEASE_RESULT ||
                                 e->event_type == RAYA_EVIDENCE_V2_EVENT_RESERVATION_RELEASE_RESULT ||
                                 e->event_type == RAYA_EVIDENCE_V2_EVENT_REGISTRY_RELEASE_RESULT;
            int evidence_event = e->event_type == RAYA_EVIDENCE_V2_EVENT_WORKER_COMPLETION ||
                                 e->event_type == RAYA_EVIDENCE_V2_EVENT_CALLBACK_RECEIPT ||
                                 e->event_type == RAYA_EVIDENCE_V2_EVENT_RECIPIENT_WRITE_RECEIPT;
            if (write_event) {
                if (!bytes_nonzero(e->recipient_id, 16) ||
                    !bytes_nonzero(e->payload_digest, RAYA_EVIDENCE_V2_DIGEST_BYTES) ||
                    !bytes_nonzero(e->idempotency_key, 16) ||
                    e->recipient_protocol_version == 0u) {
                    result->status = RAYA_EVIDENCE_V2_INVALID;
                    return result->status;
                }
            } else if (callback_event) {
                if (!bytes_nonzero(e->recipient_id, 16) ||
                    bytes_nonzero(e->payload_digest, RAYA_EVIDENCE_V2_DIGEST_BYTES) ||
                    bytes_nonzero(e->idempotency_key, 16) ||
                    e->recipient_protocol_version != 0u) {
                    result->status = RAYA_EVIDENCE_V2_INVALID;
                    return result->status;
                }
            } else if (bytes_nonzero(e->recipient_id, 16) ||
                       bytes_nonzero(e->payload_digest, RAYA_EVIDENCE_V2_DIGEST_BYTES) ||
                       bytes_nonzero(e->idempotency_key, 16) ||
                       e->recipient_protocol_version != 0u) {
                result->status = RAYA_EVIDENCE_V2_INVALID;
                return result->status;
            }
            if (resource_event != bytes_nonzero(e->resource_token_id, 16) ||
                evidence_event != bytes_nonzero(e->evidence_reference_id, 16) ||
                (e->event_type == RAYA_EVIDENCE_V2_EVENT_RECIPIENT_WRITE_ATTEMPT &&
                 bytes_nonzero(e->evidence_reference_id, 16))) {
                result->status = RAYA_EVIDENCE_V2_INVALID;
                return result->status;
            }
        }
        for (j = 0; j < e->causal_count; ++j) {
            int found = 0;
            size_t prior_ref;
            for (prior_ref = 0; prior_ref < j; ++prior_ref) {
                if (id_equal(e->causal_event_ids[prior_ref], e->causal_event_ids[j])) {
                    result->status = RAYA_EVIDENCE_V2_INVALID;
                    return result->status;
                }
            }
            if (!bytes_nonzero(e->causal_event_ids[j], 16) ||
                id_equal(e->causal_event_ids[j], e->event_id)) {
                result->status = RAYA_EVIDENCE_V2_INVALID;
                return result->status;
            }
            for (k = 0; k < i; ++k) {
                if (id_equal(events[k].event_id, e->causal_event_ids[j])) {
                    if (!id_equal(events[k].operation_id, e->operation_id) ||
                        !id_equal(events[k].operation_incarnation_id, e->operation_incarnation_id)) {
                        result->status = RAYA_EVIDENCE_V2_CONFLICT;
                        return result->status;
                    }
                    found = 1;
                    break;
                }
            }
            if (!found) {
                result->status = RAYA_EVIDENCE_V2_INCOMPLETE;
                return result->status;
            }
        }
        for (j = e->causal_count; j < RAYA_EVIDENCE_V2_MAX_CAUSAL_REFS; ++j) {
            if (bytes_nonzero(e->causal_event_ids[j], 16)) {
                result->status = RAYA_EVIDENCE_V2_INVALID;
                return result->status;
            }
        }
        for (j = 0; j < i; ++j) {
            if (id_equal(events[j].event_id, e->event_id)) {
                if (!event_equal(&events[j], e)) {
                    result->status = RAYA_EVIDENCE_V2_CONFLICT;
                    return result->status;
                }
                duplicate = 1;
                break;
            }
            if (id_equal(events[j].producer_id, e->producer_id) &&
                id_equal(events[j].process_instance_id, e->process_instance_id) &&
                id_equal(events[j].boot_id, e->boot_id) &&
                events[j].producer_sequence == e->producer_sequence) {
                result->status = RAYA_EVIDENCE_V2_CONFLICT;
                return result->status;
            }
        }
        if (duplicate) {
            ++local.duplicate_observations;
            continue;
        }
        {
            uint64_t prior_max = 0;
            int has_prior = 0;
            for (j = 0; j < i; ++j) {
                if (id_equal(events[j].producer_id, e->producer_id) &&
                    id_equal(events[j].process_instance_id, e->process_instance_id) &&
                    id_equal(events[j].boot_id, e->boot_id)) {
                    if (events[j].producer_sequence == e->producer_sequence) {
                        result->status = RAYA_EVIDENCE_V2_CONFLICT;
                        return result->status;
                    }
                    if (events[j].producer_sequence > prior_max) {
                        prior_max = events[j].producer_sequence;
                        has_prior = 1;
                    }
                }
            }
            if (has_prior) {
                if (prior_max > e->producer_sequence) {
                    result->status = RAYA_EVIDENCE_V2_CONFLICT;
                    return result->status;
                }
                if (e->producer_sequence - prior_max > 1u) {
                    result->status = RAYA_EVIDENCE_V2_INCOMPLETE;
                    return result->status;
                }
            } else if (e->producer_sequence != 1u) {
                result->status = RAYA_EVIDENCE_V2_INCOMPLETE;
                return result->status;
            }
        }
        {
            uint32_t required_type = required_cause_type(e->event_type);
            if (attempt_type_for_result(e->event_type) != 0u) {
                for (j = 0; j < i; ++j) {
                    const raya_evidence_event_v2 *prior = &events[j];
                    if (prior->event_type == e->event_type &&
                        prior->attempt == e->attempt &&
                        id_equal(prior->operation_id, e->operation_id) &&
                        id_equal(prior->operation_incarnation_id,
                                 e->operation_incarnation_id)) {
                        result->status = RAYA_EVIDENCE_V2_CONFLICT;
                        return result->status;
                    }
                }
            }
            if (e->event_type == RAYA_EVIDENCE_V2_EVENT_WORKER_COMPLETION) {
                for (j = 0; j < i; ++j) {
                    const raya_evidence_event_v2 *prior = &events[j];
                    size_t current_ref, prior_ref, earlier;
                    if (prior->event_type != RAYA_EVIDENCE_V2_EVENT_WORKER_COMPLETION)
                        continue;
                    for (current_ref = 0; current_ref < e->causal_count; ++current_ref) {
                        int references_worker_start = 0;
                        for (earlier = 0; earlier < i; ++earlier) {
                            if (events[earlier].event_type == RAYA_EVIDENCE_V2_EVENT_WORKER_STARTED &&
                                id_equal(events[earlier].event_id,
                                         e->causal_event_ids[current_ref])) {
                                references_worker_start = 1;
                                break;
                            }
                        }
                        if (!references_worker_start) continue;
                        for (prior_ref = 0; prior_ref < prior->causal_count; ++prior_ref) {
                            if (id_equal(e->causal_event_ids[current_ref],
                                         prior->causal_event_ids[prior_ref])) {
                                result->status = RAYA_EVIDENCE_V2_CONFLICT;
                                return result->status;
                            }
                        }
                    }
                }
            }
            if (required_type != 0u) {
                int matched = 0;
                if ((required_type != RAYA_EVIDENCE_V2_EVENT_WORKER_STARTED &&
                     e->attempt == 0u) ||
                    (required_type == RAYA_EVIDENCE_V2_EVENT_WORKER_STARTED &&
                     e->attempt != 0u)) {
                    result->status = RAYA_EVIDENCE_V2_INVALID;
                    return result->status;
                }
                if (e->causal_count == 0u) {
                    result->status = RAYA_EVIDENCE_V2_INCOMPLETE;
                    return result->status;
                }
                if (required_type == RAYA_EVIDENCE_V2_EVENT_WORKER_STARTED) {
                    size_t worker_start_refs = 0;
                    for (j = 0; j < e->causal_count; ++j) {
                        size_t n;
                        for (n = 0; n < i; ++n) {
                            if (events[n].event_type == RAYA_EVIDENCE_V2_EVENT_WORKER_STARTED &&
                                id_equal(events[n].event_id, e->causal_event_ids[j])) {
                                ++worker_start_refs;
                                break;
                            }
                        }
                    }
                    if (worker_start_refs != 1u) {
                        result->status = RAYA_EVIDENCE_V2_INVALID;
                        return result->status;
                    }
                }
                for (j = 0; j < e->causal_count; ++j) {
                    size_t n;
                    for (n = 0; n < i; ++n) {
                        const raya_evidence_event_v2 *a = &events[n];
                        if (!id_equal(a->event_id, e->causal_event_ids[j]) ||
                            a->event_type != required_type) continue;
                        if (required_type != RAYA_EVIDENCE_V2_EVENT_WORKER_STARTED &&
                            a->attempt != e->attempt) continue;
                        if (same_producer_required(e->event_type) &&
                            (!id_equal(a->producer_id, e->producer_id) ||
                             a->producer_role != e->producer_role ||
                             !id_equal(a->process_instance_id, e->process_instance_id) ||
                             !id_equal(a->boot_id, e->boot_id))) {
                            result->status = RAYA_EVIDENCE_V2_CONFLICT;
                            return result->status;
                        }
                        if (e->event_type == RAYA_EVIDENCE_V2_EVENT_HANDLE_CLOSE_RESULT &&
                            !id_equal(a->resource_token_id, e->resource_token_id)) {
                            result->status = RAYA_EVIDENCE_V2_CONFLICT;
                            return result->status;
                        }
                        if (e->event_type == RAYA_EVIDENCE_V2_EVENT_RECIPIENT_WRITE_RECEIPT &&
                            (!id_equal(a->recipient_id, e->recipient_id) ||
                             memcmp(a->payload_digest, e->payload_digest, 32) != 0 ||
                             !id_equal(a->idempotency_key, e->idempotency_key) ||
                             a->recipient_protocol_version != e->recipient_protocol_version)) {
                            result->status = RAYA_EVIDENCE_V2_CONFLICT;
                            return result->status;
                        }
                        if (e->event_type == RAYA_EVIDENCE_V2_EVENT_CALLBACK_RECEIPT &&
                            !id_equal(a->recipient_id, e->recipient_id)) {
                            result->status = RAYA_EVIDENCE_V2_CONFLICT;
                            return result->status;
                        }
                        matched = 1;
                    }
                }
                if (!matched) {
                    result->status = RAYA_EVIDENCE_V2_INVALID;
                    return result->status;
                }
            } else {
                int is_attempt_event =
                    e->event_type == RAYA_EVIDENCE_V2_EVENT_ISSUE_ATTEMPT ||
                    e->event_type == RAYA_EVIDENCE_V2_EVENT_HANDOFF_ATTEMPT ||
                    e->event_type == RAYA_EVIDENCE_V2_EVENT_HANDLE_CLOSE_ATTEMPT ||
                    e->event_type == RAYA_EVIDENCE_V2_EVENT_ACK_ATTEMPT ||
                    e->event_type == RAYA_EVIDENCE_V2_EVENT_RECIPIENT_WRITE_ATTEMPT ||
                    e->event_type == RAYA_EVIDENCE_V2_EVENT_CALLBACK_INVOKED;
                if ((is_attempt_event && e->attempt == 0u) ||
                    (!is_attempt_event && e->attempt != 0u)) {
                    result->status = RAYA_EVIDENCE_V2_INVALID;
                    return result->status;
                }
            }
        }
        if (e->event_type == RAYA_EVIDENCE_V2_EVENT_RECIPIENT_WRITE_RECEIPT ||
            e->event_type == RAYA_EVIDENCE_V2_EVENT_CALLBACK_RECEIPT ||
            e->outcome == RAYA_EVIDENCE_V2_OUTCOME_UNKNOWN) {
            ++local.unresolved_observations;
        }
        ++local.events_validated;
    }
    local.status = local.unresolved_observations ? RAYA_EVIDENCE_V2_INCOMPLETE : RAYA_EVIDENCE_V2_STRUCTURAL_ONLY;
    *result = local;
    return local.status;
}
