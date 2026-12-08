#include "raya-evidence-events-v2.h"
#include <stdio.h>
#include <string.h>

static unsigned checks;
static unsigned failures;
#define CHECK(x, label) do { ++checks; if (!(x)) { ++failures; printf("FAIL: %s\n", label); } } while (0)

static uint32_t producer_role_for_event(unsigned type) {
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

static raya_evidence_event_v2 make_event(unsigned id, unsigned seq, unsigned type,
                                          unsigned plane, unsigned outcome) {
    raya_evidence_event_v2 e;
    memset(&e, 0, sizeof(e));
    e.format_version = RAYA_EVIDENCE_V2_FORMAT;
    memset(e.event_id, (int)id, 16);
    memset(e.operation_id, 0xA1, 16);
    memset(e.operation_incarnation_id, 0xB2, 16);
    memset(e.producer_id, 0xC3, 16);
    e.producer_role = producer_role_for_event(type);
    memset(e.process_instance_id, 0xD4, 16);
    memset(e.boot_id, 0xE5, 16);
    e.producer_sequence = seq;
    e.event_type = type;
    e.effect_plane = plane;
    e.outcome = outcome;
    return e;
}

typedef struct {
    uint32_t before;
    raya_evidence_event_v2 events[RAYA_EVIDENCE_V2_MAX_EVENTS];
    uint32_t after;
} fuzz_storage;

static uint32_t fuzz_state = 0x91E10DA5u;
static uint32_t fuzz_next(void) {
    uint32_t x = fuzz_state;
    x ^= x << 13;
    x ^= x >> 17;
    x ^= x << 5;
    fuzz_state = x;
    return x;
}

static void test_malformed_batch_fuzz(void) {
    static fuzz_storage storage;
    static raya_evidence_event_v2 saved[RAYA_EVIDENCE_V2_MAX_EVENTS];
    raya_evidence_v2_result result;
    unsigned iteration;
    for (iteration = 0; iteration < 256u; ++iteration) {
        size_t count = 1u + (size_t)(fuzz_next() % RAYA_EVIDENCE_V2_MAX_EVENTS);
        size_t i, j;
        uint8_t *bytes;
        raya_evidence_v2_status status;
        storage.before = 0x13579BDFu;
        storage.after = 0x2468ACE0u;
        for (i = 0; i < count; ++i) {
            bytes = (uint8_t *)&storage.events[i];
            for (j = 0; j < sizeof(storage.events[i]); ++j)
                bytes[j] = (uint8_t)fuzz_next();
        }
        memcpy(saved, storage.events, count * sizeof(storage.events[0]));
        status = raya_evidence_validate_batch_v2(storage.events, count, &result);
        CHECK(status <= RAYA_EVIDENCE_V2_LIMIT_EXCEEDED,
              "malformed batch returns a declared status");
        CHECK(result.status == status, "result status matches return status");
        CHECK(memcmp(saved, storage.events, count * sizeof(storage.events[0])) == 0,
              "malformed batch input remains immutable");
        CHECK(storage.before == 0x13579BDFu && storage.after == 0x2468ACE0u,
              "malformed batch cannot overwrite surrounding guards");
    }
}

int main(void) {
    raya_evidence_event_v2 e[4], saved[4];
    raya_evidence_v2_result r;
    raya_evidence_v2_status s;

    memset(e, 0, sizeof(e));
    e[0] = make_event(1, 1, RAYA_EVIDENCE_V2_EVENT_ISSUE_ATTEMPT,
                      RAYA_EVIDENCE_V2_PLANE_ISSUE, RAYA_EVIDENCE_V2_OUTCOME_ATTEMPTED);
    e[0].attempt = 1;
    e[1] = make_event(2, 2, RAYA_EVIDENCE_V2_EVENT_ISSUE_RESULT,
                      RAYA_EVIDENCE_V2_PLANE_ISSUE, RAYA_EVIDENCE_V2_OUTCOME_OS_ACCEPTED);
    e[1].attempt = 1;
    e[1].causal_count = 1;
    memcpy(e[1].causal_event_ids[0], e[0].event_id, 16);
    memcpy(saved, e, sizeof(e));
    s = raya_evidence_validate_batch_v2(e, 2, &r);
    CHECK(s == RAYA_EVIDENCE_V2_STRUCTURAL_ONLY && r.events_validated == 2,
          "valid attempt/result pair accepted");
    CHECK(memcmp(saved, e, sizeof(e)) == 0, "input remains immutable");

    e[0] = make_event(1, 1, RAYA_EVIDENCE_V2_EVENT_ISSUE_ATTEMPT,
                      RAYA_EVIDENCE_V2_PLANE_ISSUE, RAYA_EVIDENCE_V2_OUTCOME_ATTEMPTED);
    e[0].attempt = 1;
    e[1] = make_event(2, 2, RAYA_EVIDENCE_V2_EVENT_ISSUE_RESULT,
                      RAYA_EVIDENCE_V2_PLANE_ISSUE, RAYA_EVIDENCE_V2_OUTCOME_OS_ACCEPTED);
    e[1].attempt = 1;
    e[1].causal_count = 1;
    memcpy(e[1].causal_event_ids[0], e[0].event_id, 16);
    e[2] = make_event(3, 3, RAYA_EVIDENCE_V2_EVENT_ISSUE_RESULT,
                      RAYA_EVIDENCE_V2_PLANE_ISSUE, RAYA_EVIDENCE_V2_OUTCOME_UNKNOWN);
    e[2].attempt = 1;
    e[2].causal_count = 1;
    memcpy(e[2].causal_event_ids[0], e[0].event_id, 16);
    s = raya_evidence_validate_batch_v2(e, 3, &r);
    CHECK(s == RAYA_EVIDENCE_V2_CONFLICT,
          "one issue attempt cannot have two distinct terminal result events");

    e[0] = make_event(1, 1, RAYA_EVIDENCE_V2_EVENT_ISSUE_ATTEMPT,
                      RAYA_EVIDENCE_V2_PLANE_ISSUE, RAYA_EVIDENCE_V2_OUTCOME_ATTEMPTED);
    e[0].attempt = 1;
    e[1] = make_event(2, 2, RAYA_EVIDENCE_V2_EVENT_ISSUE_ATTEMPT,
                      RAYA_EVIDENCE_V2_PLANE_ISSUE, RAYA_EVIDENCE_V2_OUTCOME_ATTEMPTED);
    e[1].attempt = 2;
    e[2] = make_event(3, 3, RAYA_EVIDENCE_V2_EVENT_ISSUE_ATTEMPT,
                      RAYA_EVIDENCE_V2_PLANE_ISSUE, RAYA_EVIDENCE_V2_OUTCOME_ATTEMPTED);
    e[2].attempt = 3;
    s = raya_evidence_validate_batch_v2(e, 3, &r);
    CHECK(s == RAYA_EVIDENCE_V2_STRUCTURAL_ONLY, "contiguous producer sequences across three events remain valid");

    /* Producer sequence is global to the producer incarnation, not per operation. */
    e[0] = make_event(1, 1, RAYA_EVIDENCE_V2_EVENT_ISSUE_ATTEMPT,
                      RAYA_EVIDENCE_V2_PLANE_ISSUE, RAYA_EVIDENCE_V2_OUTCOME_ATTEMPTED);
    e[0].attempt = 1;
    e[1] = make_event(2, 2, RAYA_EVIDENCE_V2_EVENT_ISSUE_ATTEMPT,
                      RAYA_EVIDENCE_V2_PLANE_ISSUE, RAYA_EVIDENCE_V2_OUTCOME_ATTEMPTED);
    e[1].attempt = 1;
    memset(e[1].operation_id, 0xA2, 16);
    memset(e[1].operation_incarnation_id, 0xB3, 16);
    e[2] = make_event(3, 3, RAYA_EVIDENCE_V2_EVENT_ISSUE_ATTEMPT,
                      RAYA_EVIDENCE_V2_PLANE_ISSUE, RAYA_EVIDENCE_V2_OUTCOME_ATTEMPTED);
    e[2].attempt = 2;
    s = raya_evidence_validate_batch_v2(e, 3, &r);
    CHECK(s == RAYA_EVIDENCE_V2_STRUCTURAL_ONLY,
          "interleaved operations share one producer-wide contiguous sequence");
    {
        raya_evidence_event_v2 projection[2];
        projection[0] = e[0];
        projection[1] = e[2];
        s = raya_evidence_validate_batch_v2(projection, 2, &r);
        CHECK(s == RAYA_EVIDENCE_V2_INCOMPLETE,
              "isolated per-operation projection cannot prove producer-wide sequence continuity");
    }
    e[2].producer_sequence = 2;
    s = raya_evidence_validate_batch_v2(e, 3, &r);
    CHECK(s == RAYA_EVIDENCE_V2_CONFLICT,
          "producer sequence reuse across different operations conflicts");

    e[0] = make_event(1, 1, RAYA_EVIDENCE_V2_EVENT_OPERATION_ID_RESERVED,
                      RAYA_EVIDENCE_V2_PLANE_IDENTITY,
                      RAYA_EVIDENCE_V2_OUTCOME_OPERATION_ID_RESERVED);
    s = raya_evidence_validate_batch_v2(e, 1, &r);
    CHECK(s == RAYA_EVIDENCE_V2_STRUCTURAL_ONLY, "operation ID reservation has its own typed identity-plane fact");
    e[0].producer_role = RAYA_EVIDENCE_V2_PRODUCER_SUBMITTER;
    s = raya_evidence_validate_batch_v2(e, 1, &r);
    CHECK(s == RAYA_EVIDENCE_V2_INVALID, "event producer role must match its authoritative owner class");

    e[0] = make_event(1, 1, RAYA_EVIDENCE_V2_EVENT_HANDOFF_ATTEMPT,
                      RAYA_EVIDENCE_V2_PLANE_HANDOFF, RAYA_EVIDENCE_V2_OUTCOME_ATTEMPTED);
    e[0].attempt = 1;
    e[1] = make_event(2, 1, RAYA_EVIDENCE_V2_EVENT_HANDOFF_RESULT,
                      RAYA_EVIDENCE_V2_PLANE_HANDOFF, RAYA_EVIDENCE_V2_OUTCOME_TRANSFERRED);
    e[1].attempt = 1;
    e[1].causal_count = 1;
    memcpy(e[1].causal_event_ids[0], e[0].event_id, 16);
    memset(e[1].producer_id, 0xC4, 16);
    memset(e[1].process_instance_id, 0xD5, 16);
    s = raya_evidence_validate_batch_v2(e, 2, &r);
    CHECK(s == RAYA_EVIDENCE_V2_STRUCTURAL_ONLY, "Worker handoff result may be authored by a different owner process");

    e[1] = e[0];
    s = raya_evidence_validate_batch_v2(e, 2, &r);
    CHECK(s == RAYA_EVIDENCE_V2_STRUCTURAL_ONLY && r.duplicate_observations == 1,
          "byte-identical event ID is an idempotent duplicate");

    e[1] = e[0];
    e[1].outcome = RAYA_EVIDENCE_V2_OUTCOME_UNKNOWN;
    s = raya_evidence_validate_batch_v2(e, 2, &r);
    CHECK(s == RAYA_EVIDENCE_V2_CONFLICT, "same event ID with changed content conflicts");

    e[0] = make_event(1, 1, RAYA_EVIDENCE_V2_EVENT_ISSUE_ATTEMPT,
                      RAYA_EVIDENCE_V2_PLANE_ISSUE, RAYA_EVIDENCE_V2_OUTCOME_ATTEMPTED);
    e[0].attempt = 1;
    e[1] = make_event(2, 3, RAYA_EVIDENCE_V2_EVENT_ISSUE_ATTEMPT,
                      RAYA_EVIDENCE_V2_PLANE_ISSUE, RAYA_EVIDENCE_V2_OUTCOME_ATTEMPTED);
    e[1].attempt = 1;
    s = raya_evidence_validate_batch_v2(e, 2, &r);
    CHECK(s == RAYA_EVIDENCE_V2_INCOMPLETE, "producer sequence gap remains incomplete");

    e[0] = make_event(3, 2, RAYA_EVIDENCE_V2_EVENT_ISSUE_ATTEMPT,
                      RAYA_EVIDENCE_V2_PLANE_ISSUE, RAYA_EVIDENCE_V2_OUTCOME_ATTEMPTED);
    e[0].attempt = 1;
    s = raya_evidence_validate_batch_v2(e, 1, &r);
    CHECK(s == RAYA_EVIDENCE_V2_INCOMPLETE,
          "producer stream segment without an authenticated baseline cannot start above sequence one");

    e[0] = make_event(1, 1, RAYA_EVIDENCE_V2_EVENT_ISSUE_ATTEMPT,
                      RAYA_EVIDENCE_V2_PLANE_ISSUE, RAYA_EVIDENCE_V2_OUTCOME_ATTEMPTED);
    e[0].attempt = 1;
    e[1].producer_sequence = 1;
    s = raya_evidence_validate_batch_v2(e, 2, &r);
    CHECK(s == RAYA_EVIDENCE_V2_CONFLICT, "producer sequence reuse conflicts");

    e[0] = make_event(1, 1, RAYA_EVIDENCE_V2_EVENT_ISSUE_ATTEMPT,
                      RAYA_EVIDENCE_V2_PLANE_ISSUE, RAYA_EVIDENCE_V2_OUTCOME_ATTEMPTED);
    e[0].attempt = 1;
    e[1] = make_event(2, 1, RAYA_EVIDENCE_V2_EVENT_ISSUE_ATTEMPT,
                      RAYA_EVIDENCE_V2_PLANE_ISSUE, RAYA_EVIDENCE_V2_OUTCOME_ATTEMPTED);
    e[1].attempt = 2;
    memset(e[1].process_instance_id, 0xD5, 16);
    s = raya_evidence_validate_batch_v2(e, 2, &r);
    CHECK(s == RAYA_EVIDENCE_V2_STRUCTURAL_ONLY, "process restart begins a distinct producer sequence domain");
    memcpy(e[1].process_instance_id, e[0].process_instance_id, 16);
    memset(e[1].boot_id, 0xE6, 16);
    s = raya_evidence_validate_batch_v2(e, 2, &r);
    CHECK(s == RAYA_EVIDENCE_V2_STRUCTURAL_ONLY, "machine boot incarnation begins a distinct producer sequence domain");

    e[0] = make_event(1, 1, RAYA_EVIDENCE_V2_EVENT_CALLBACK_INVOKED,
                      RAYA_EVIDENCE_V2_PLANE_CALLBACK, RAYA_EVIDENCE_V2_OUTCOME_INVOKED);
    e[0].attempt = 1;
    memset(e[0].recipient_id, 0x61, 16);
    e[1] = make_event(2, 1, RAYA_EVIDENCE_V2_EVENT_CALLBACK_RECEIPT,
                      RAYA_EVIDENCE_V2_PLANE_CALLBACK, RAYA_EVIDENCE_V2_OUTCOME_RECEIVED);
    e[1].attempt = 1;
    memcpy(e[1].recipient_id, e[0].recipient_id, 16);
    memset(e[1].evidence_reference_id, 0x62, 16);
    e[1].causal_count = 1;
    memcpy(e[1].causal_event_ids[0], e[0].event_id, 16);
    /* Distinct producer is allowed; its own sequence starts at one. */
    memset(e[1].producer_id, 0xC4, 16);
    memset(e[1].process_instance_id, 0xD5, 16);
    e[1].producer_sequence = 1;
    s = raya_evidence_validate_batch_v2(e, 2, &r);
    CHECK(s == RAYA_EVIDENCE_V2_INCOMPLETE && r.unresolved_observations == 1,
          "cross-producer callback receipt remains unverified without global ordering");
    e[1].recipient_id[0] ^= 1;
    s = raya_evidence_validate_batch_v2(e, 2, &r);
    CHECK(s == RAYA_EVIDENCE_V2_CONFLICT, "callback receipt bound to wrong recipient conflicts");
    e[1].recipient_id[0] ^= 1;

    e[1].causal_event_ids[0][0] ^= 0x01;
    s = raya_evidence_validate_batch_v2(e, 2, &r);
    CHECK(s == RAYA_EVIDENCE_V2_INCOMPLETE, "missing causal reference remains incomplete");

    e[0] = make_event(1, 1, RAYA_EVIDENCE_V2_EVENT_ISSUE_ATTEMPT,
                      RAYA_EVIDENCE_V2_PLANE_ISSUE, RAYA_EVIDENCE_V2_OUTCOME_ATTEMPTED);
    e[0].effect_plane = RAYA_EVIDENCE_V2_PLANE_HANDOFF;
    s = raya_evidence_validate_batch_v2(e, 1, &r);
    CHECK(s == RAYA_EVIDENCE_V2_INVALID, "event/plane mismatch rejected");

    e[0] = make_event(1, 1, RAYA_EVIDENCE_V2_EVENT_WORKER_COMPLETION,
                      RAYA_EVIDENCE_V2_PLANE_WORKER, 99);
    s = raya_evidence_validate_batch_v2(e, 1, &r);
    CHECK(s == RAYA_EVIDENCE_V2_INVALID, "unknown and generic committed outcomes rejected");

    e[0] = make_event(1, 1, RAYA_EVIDENCE_V2_EVENT_RECIPIENT_WRITE_ATTEMPT,
                      RAYA_EVIDENCE_V2_PLANE_RECIPIENT, RAYA_EVIDENCE_V2_OUTCOME_ATTEMPTED);
    e[0].attempt = 1;
    memset(e[0].recipient_id, 0x51, 16);
    memset(e[0].payload_digest, 0x52, 32);
    memset(e[0].idempotency_key, 0x53, 16);
    e[0].recipient_protocol_version = 1;
    e[1] = make_event(2, 1, RAYA_EVIDENCE_V2_EVENT_RECIPIENT_WRITE_RECEIPT,
                      RAYA_EVIDENCE_V2_PLANE_RECIPIENT, RAYA_EVIDENCE_V2_OUTCOME_RECIPIENT_COMMITTED);
    e[1].attempt = 1;
    e[1].causal_count = 1;
    memcpy(e[1].causal_event_ids[0], e[0].event_id, 16);
    memcpy(e[1].recipient_id, e[0].recipient_id, 16);
    memcpy(e[1].payload_digest, e[0].payload_digest, 32);
    memcpy(e[1].idempotency_key, e[0].idempotency_key, 16);
    e[1].recipient_protocol_version = 1;
    memset(e[1].evidence_reference_id, 0x54, 16);
    memset(e[1].producer_id, 0xC4, 16);
    memset(e[1].process_instance_id, 0xD5, 16);
    s = raya_evidence_validate_batch_v2(e, 2, &r);
    CHECK(s == RAYA_EVIDENCE_V2_INCOMPLETE && r.unresolved_observations == 1,
          "recipient receipt remains UNKNOWN without an authenticated verifier");
    e[1].payload_digest[0] ^= 1;
    s = raya_evidence_validate_batch_v2(e, 2, &r);
    CHECK(s == RAYA_EVIDENCE_V2_CONFLICT, "recipient receipt bound to wrong payload conflicts");
    e[1].payload_digest[0] ^= 1;
    e[1].recipient_id[0] ^= 1;
    s = raya_evidence_validate_batch_v2(e, 2, &r);
    CHECK(s == RAYA_EVIDENCE_V2_CONFLICT, "recipient receipt bound to wrong recipient conflicts");
    e[1].recipient_id[0] ^= 1;
    e[1].idempotency_key[0] ^= 1;
    s = raya_evidence_validate_batch_v2(e, 2, &r);
    CHECK(s == RAYA_EVIDENCE_V2_CONFLICT, "recipient receipt bound to wrong idempotency key conflicts");
    e[1].idempotency_key[0] ^= 1;
    e[1].recipient_protocol_version = 2;
    s = raya_evidence_validate_batch_v2(e, 2, &r);
    CHECK(s == RAYA_EVIDENCE_V2_CONFLICT, "recipient receipt bound to wrong protocol version conflicts");

    e[0] = make_event(1, 1, RAYA_EVIDENCE_V2_EVENT_HANDLE_CLOSE_ATTEMPT,
                      RAYA_EVIDENCE_V2_PLANE_HANDLE, RAYA_EVIDENCE_V2_OUTCOME_ATTEMPTED);
    e[0].attempt = 1;
    memset(e[0].resource_token_id, 0x81, 16);
    e[1] = make_event(2, 2, RAYA_EVIDENCE_V2_EVENT_HANDLE_CLOSE_RESULT,
                      RAYA_EVIDENCE_V2_PLANE_HANDLE, RAYA_EVIDENCE_V2_OUTCOME_HANDLE_CLOSED);
    e[1].attempt = 1;
    memset(e[1].resource_token_id, 0x82, 16);
    e[1].causal_count = 1;
    memcpy(e[1].causal_event_ids[0], e[0].event_id, 16);
    s = raya_evidence_validate_batch_v2(e, 2, &r);
    CHECK(s == RAYA_EVIDENCE_V2_CONFLICT, "handle close result cannot switch resource token");
    memcpy(e[1].resource_token_id, e[0].resource_token_id, 16);
    s = raya_evidence_validate_batch_v2(e, 2, &r);
    CHECK(s == RAYA_EVIDENCE_V2_STRUCTURAL_ONLY, "handle close attempt/result retain exact opaque token");

    e[0] = make_event(1, 1, RAYA_EVIDENCE_V2_EVENT_ISSUE_RESULT,
                      RAYA_EVIDENCE_V2_PLANE_ISSUE, RAYA_EVIDENCE_V2_OUTCOME_OS_ACCEPTED);
    e[0].attempt = 1;
    s = raya_evidence_validate_batch_v2(e, 1, &r);
    CHECK(s == RAYA_EVIDENCE_V2_INCOMPLETE, "result without matching attempt remains unresolved");

    e[0] = make_event(1, 1, RAYA_EVIDENCE_V2_EVENT_ISSUE_ATTEMPT,
                      RAYA_EVIDENCE_V2_PLANE_ISSUE, RAYA_EVIDENCE_V2_OUTCOME_ATTEMPTED);
    s = raya_evidence_validate_batch_v2(e, 1, &r);
    CHECK(s == RAYA_EVIDENCE_V2_INVALID, "zero attempt number rejected");

    e[0] = make_event(1, 1, RAYA_EVIDENCE_V2_EVENT_FINALIZER_RESULT,
                      RAYA_EVIDENCE_V2_PLANE_FINALIZER, RAYA_EVIDENCE_V2_OUTCOME_OWNER_RELEASED);
    s = raya_evidence_validate_batch_v2(e, 1, &r);
    CHECK(s == RAYA_EVIDENCE_V2_INVALID, "cross-plane owner outcome rejected for finalizer");

    e[0] = make_event(1, 1, RAYA_EVIDENCE_V2_EVENT_WORKER_STARTED,
                      RAYA_EVIDENCE_V2_PLANE_WORKER, RAYA_EVIDENCE_V2_OUTCOME_STARTED);
    e[1] = make_event(2, 2, RAYA_EVIDENCE_V2_EVENT_WORKER_COMPLETION,
                      RAYA_EVIDENCE_V2_PLANE_WORKER, RAYA_EVIDENCE_V2_OUTCOME_UNKNOWN);
    memset(e[1].evidence_reference_id, 0x73, 16);
    e[1].causal_count = 1;
    memcpy(e[1].causal_event_ids[0], e[0].event_id, 16);
    s = raya_evidence_validate_batch_v2(e, 2, &r);
    CHECK(s == RAYA_EVIDENCE_V2_INCOMPLETE && r.unresolved_observations == 1,
          "explicit UNKNOWN Worker completion remains unresolved despite matching start evidence");

    e[0] = make_event(1, 1, RAYA_EVIDENCE_V2_EVENT_WORKER_STARTED,
                      RAYA_EVIDENCE_V2_PLANE_WORKER, RAYA_EVIDENCE_V2_OUTCOME_STARTED);
    e[1] = make_event(2, 2, RAYA_EVIDENCE_V2_EVENT_WORKER_COMPLETION,
                      RAYA_EVIDENCE_V2_PLANE_WORKER, RAYA_EVIDENCE_V2_OUTCOME_TERMINAL_SUCCESS);
    memset(e[1].evidence_reference_id, 0x73, 16);
    e[1].causal_count = 1;
    memcpy(e[1].causal_event_ids[0], e[0].event_id, 16);
    e[2] = make_event(3, 3, RAYA_EVIDENCE_V2_EVENT_WORKER_COMPLETION,
                      RAYA_EVIDENCE_V2_PLANE_WORKER, RAYA_EVIDENCE_V2_OUTCOME_FAILED);
    memset(e[2].evidence_reference_id, 0x74, 16);
    e[2].causal_count = 1;
    memcpy(e[2].causal_event_ids[0], e[0].event_id, 16);
    s = raya_evidence_validate_batch_v2(e, 3, &r);
    CHECK(s == RAYA_EVIDENCE_V2_CONFLICT,
          "one Worker start cannot have two distinct terminal completions");

    e[0] = make_event(1, 1, RAYA_EVIDENCE_V2_EVENT_WORKER_STARTED,
                      RAYA_EVIDENCE_V2_PLANE_WORKER, RAYA_EVIDENCE_V2_OUTCOME_STARTED);
    e[1] = make_event(2, 1, RAYA_EVIDENCE_V2_EVENT_WORKER_STARTED,
                      RAYA_EVIDENCE_V2_PLANE_WORKER, RAYA_EVIDENCE_V2_OUTCOME_STARTED);
    memset(e[1].producer_id, 0xA1, 16);
    memset(e[1].process_instance_id, 0xA2, 16);
    memset(e[1].boot_id, 0xA3, 16);
    e[2] = make_event(3, 2, RAYA_EVIDENCE_V2_EVENT_WORKER_COMPLETION,
                      RAYA_EVIDENCE_V2_PLANE_WORKER, RAYA_EVIDENCE_V2_OUTCOME_TERMINAL_SUCCESS);
    memset(e[2].evidence_reference_id, 0x73, 16);
    e[2].causal_count = 1;
    memcpy(e[2].causal_event_ids[0], e[0].event_id, 16);
    e[3] = make_event(4, 2, RAYA_EVIDENCE_V2_EVENT_WORKER_COMPLETION,
                      RAYA_EVIDENCE_V2_PLANE_WORKER, RAYA_EVIDENCE_V2_OUTCOME_FAILED);
    memset(e[3].producer_id, 0xA1, 16);
    memset(e[3].process_instance_id, 0xA2, 16);
    memset(e[3].boot_id, 0xA3, 16);
    memset(e[3].evidence_reference_id, 0x74, 16);
    e[3].causal_count = 1;
    memcpy(e[3].causal_event_ids[0], e[1].event_id, 16);
    s = raya_evidence_validate_batch_v2(e, 4, &r);
    CHECK(s == RAYA_EVIDENCE_V2_STRUCTURAL_ONLY,
          "distinct Worker instances may each complete the same operation incarnation");

    e[2] = make_event(3, 1, RAYA_EVIDENCE_V2_EVENT_WORKER_COMPLETION,
                      RAYA_EVIDENCE_V2_PLANE_WORKER, RAYA_EVIDENCE_V2_OUTCOME_TERMINAL_SUCCESS);
    memset(e[2].producer_id, 0xB1, 16);
    memset(e[2].process_instance_id, 0xB2, 16);
    memset(e[2].boot_id, 0xB3, 16);
    memset(e[2].evidence_reference_id, 0x75, 16);
    e[2].causal_count = 2;
    memcpy(e[2].causal_event_ids[0], e[0].event_id, 16);
    memcpy(e[2].causal_event_ids[1], e[1].event_id, 16);
    s = raya_evidence_validate_batch_v2(e, 3, &r);
    CHECK(s == RAYA_EVIDENCE_V2_INVALID,
          "Worker completion must reference exactly one Worker start");

    e[0] = make_event(1, 1, RAYA_EVIDENCE_V2_EVENT_ISSUE_ATTEMPT,
                      RAYA_EVIDENCE_V2_PLANE_ISSUE, RAYA_EVIDENCE_V2_OUTCOME_ATTEMPTED);
    e[0].attempt = 1;
    e[0].causal_count = 1;
    memcpy(e[0].causal_event_ids[0], e[0].event_id, 16);
    s = raya_evidence_validate_batch_v2(e, 1, &r);
    CHECK(s == RAYA_EVIDENCE_V2_INVALID, "self causal reference rejected");

    e[0] = make_event(1, 1, RAYA_EVIDENCE_V2_EVENT_ISSUE_ATTEMPT,
                      RAYA_EVIDENCE_V2_PLANE_ISSUE, RAYA_EVIDENCE_V2_OUTCOME_ATTEMPTED);
    e[0].attempt = 1;
    e[0].causal_count = 1;
    memset(e[0].causal_event_ids[0], 0x72, 16);
    s = raya_evidence_validate_batch_v2(e, 1, &r);
    CHECK(s == RAYA_EVIDENCE_V2_INCOMPLETE, "missing causal reference is unresolved");

    e[0] = make_event(1, 1, RAYA_EVIDENCE_V2_EVENT_ISSUE_RESULT,
                      RAYA_EVIDENCE_V2_PLANE_ISSUE, RAYA_EVIDENCE_V2_OUTCOME_OS_ACCEPTED);
    e[0].attempt = 1;
    e[0].causal_count = 1;
    e[1] = make_event(2, 2, RAYA_EVIDENCE_V2_EVENT_ISSUE_ATTEMPT,
                      RAYA_EVIDENCE_V2_PLANE_ISSUE, RAYA_EVIDENCE_V2_OUTCOME_ATTEMPTED);
    e[1].attempt = 1;
    memcpy(e[0].causal_event_ids[0], e[1].event_id, 16);
    s = raya_evidence_validate_batch_v2(e, 2, &r);
    CHECK(s == RAYA_EVIDENCE_V2_INCOMPLETE, "forward causal reference is unresolved");

    e[0] = make_event(1, 1, RAYA_EVIDENCE_V2_EVENT_ISSUE_ATTEMPT,
                      RAYA_EVIDENCE_V2_PLANE_ISSUE, RAYA_EVIDENCE_V2_OUTCOME_ATTEMPTED);
    e[0].attempt = 1;
    e[0].format_version = 99;
    s = raya_evidence_validate_batch_v2(e, 1, &r);
    CHECK(s == RAYA_EVIDENCE_V2_INVALID, "unsupported schema version rejected");

    e[0] = make_event(1, 1, RAYA_EVIDENCE_V2_EVENT_ISSUE_ATTEMPT,
                      RAYA_EVIDENCE_V2_PLANE_ISSUE, RAYA_EVIDENCE_V2_OUTCOME_ATTEMPTED);
    e[0].attempt = 1;
    e[0].reserved[0] = 1;
    CHECK(raya_evidence_validate_batch_v2(e, 1, &r) == RAYA_EVIDENCE_V2_INVALID,
          "nonzero reserved fields are rejected");
    e[0].reserved[0] = 0;
    e[0].causal_event_ids[3][0] = 1;
    CHECK(raya_evidence_validate_batch_v2(e, 1, &r) == RAYA_EVIDENCE_V2_INVALID,
          "unused causal-reference slots must remain zero");
    e[0].causal_event_ids[3][0] = 0;
    e[0].causal_count = RAYA_EVIDENCE_V2_MAX_CAUSAL_REFS + 1u;
    CHECK(raya_evidence_validate_batch_v2(e, 1, &r) == RAYA_EVIDENCE_V2_INVALID,
          "causal-reference capacity is enforced");

    e[0] = make_event(1, 1, RAYA_EVIDENCE_V2_EVENT_FINALIZER_RESULT,
                      RAYA_EVIDENCE_V2_PLANE_FINALIZER, RAYA_EVIDENCE_V2_OUTCOME_FINALIZER_COMMITTED);
    memset(e[0].resource_token_id, 0x74, 16);
    e[1] = make_event(2, 2, RAYA_EVIDENCE_V2_EVENT_OWNER_RELEASE_RESULT,
                      RAYA_EVIDENCE_V2_PLANE_OWNER, RAYA_EVIDENCE_V2_OUTCOME_OWNER_RELEASED);
    memset(e[1].resource_token_id, 0x75, 16);
    e[1].causal_count = 1;
    memcpy(e[1].causal_event_ids[0], e[0].event_id, 16);
    memset(e[1].operation_incarnation_id, 0xB3, 16);
    s = raya_evidence_validate_batch_v2(e, 2, &r);
    CHECK(s == RAYA_EVIDENCE_V2_CONFLICT, "causal reference across operation incarnations conflicts");

    e[0] = make_event(1, 1, RAYA_EVIDENCE_V2_EVENT_CALLBACK_INVOKED,
                      RAYA_EVIDENCE_V2_PLANE_CALLBACK, RAYA_EVIDENCE_V2_OUTCOME_INVOKED);
    e[0].attempt = 1;
    memset(e[0].recipient_id, 0x61, 16);
    e[1] = make_event(2, 1, RAYA_EVIDENCE_V2_EVENT_CALLBACK_RECEIPT,
                      RAYA_EVIDENCE_V2_PLANE_CALLBACK, RAYA_EVIDENCE_V2_OUTCOME_RECEIVED);
    e[1].attempt = 1;
    memcpy(e[1].recipient_id, e[0].recipient_id, 16);
    e[1].causal_count = 1;
    memcpy(e[1].causal_event_ids[0], e[0].event_id, 16);
    memset(e[1].producer_id, 0xC4, 16);
    memset(e[1].process_instance_id, 0xD5, 16);
    memset(e[1].evidence_reference_id, 0x62, 16);
    s = raya_evidence_validate_batch_v2(e, 2, &r);
    CHECK(s == RAYA_EVIDENCE_V2_INCOMPLETE, "callback receipt remains unresolved without an authenticated recipient verifier");

    e[0] = make_event(1, 1, RAYA_EVIDENCE_V2_EVENT_CALLBACK_INVOKED,
                      RAYA_EVIDENCE_V2_PLANE_CALLBACK, RAYA_EVIDENCE_V2_OUTCOME_INVOKED);
    e[0].attempt = 1;
    memset(e[0].recipient_id, 0x61, 16);
    e[1] = make_event(2, 2, RAYA_EVIDENCE_V2_EVENT_CALLBACK_RETURNED,
                      RAYA_EVIDENCE_V2_PLANE_CALLBACK, RAYA_EVIDENCE_V2_OUTCOME_RETURNED);
    e[1].attempt = 1;
    e[1].causal_count = 1;
    memcpy(e[1].causal_event_ids[0], e[0].event_id, 16);
    s = raya_evidence_validate_batch_v2(e, 2, &r);
    CHECK(s == RAYA_EVIDENCE_V2_STRUCTURAL_ONLY, "callback return must match its invocation and attempt");

    CHECK(raya_evidence_validate_batch_v2(NULL, 1, &r) == RAYA_EVIDENCE_V2_INVALID,
          "null batch rejected");
    CHECK(raya_evidence_validate_batch_v2(e, RAYA_EVIDENCE_V2_MAX_EVENTS + 1u, &r) ==
          RAYA_EVIDENCE_V2_LIMIT_EXCEEDED, "event capacity enforced");

    test_malformed_batch_fuzz();
    printf("checks=%u failures=%u\n", checks, failures);
    return failures ? 1 : 0;
}
