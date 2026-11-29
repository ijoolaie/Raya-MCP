#include "read-frame.h"
#include <stdio.h>
#include <string.h>

static int failures = 0;
static void check(int condition, const char *name)
{
    printf("%s %s\n", condition ? "PASS" : "FAIL", name);
    if (!condition) ++failures;
}

static int round_trip(raya_request *source, const char *name)
{
    uint8_t payload[RAYA_MAX_FRAME_PAYLOAD];
    size_t written = 0;
    raya_frame_view frame;
    raya_request decoded;
    memset(&decoded, 0, sizeof(decoded));
    if (!raya_request_encode_payload(source, payload, sizeof(payload), &written))
        return 0;
    frame.type = RAYA_FRAME_REQUEST;
    frame.sequence = 0;
    frame.payload = payload;
    frame.payload_length = (uint32_t)written;
    if (!raya_request_decode_frame(&frame, &decoded))
        return 0;
    if (decoded.operation != source->operation ||
        decoded.offset != source->offset || decoded.length != source->length ||
        strcmp(decoded.root_id, source->root_id) != 0 ||
        wcscmp(decoded.relative_path, source->relative_path) != 0 ||
        memcmp(decoded.snapshot_token, source->snapshot_token, 32u) != 0)
        return 0;
    printf("PASS %s\n", name);
    return 1;
}

int main(void)
{
    raya_request request;
    uint8_t payload[RAYA_MAX_FRAME_PAYLOAD];
    size_t written = 0;
    raya_frame_view frame;
    raya_request decoded;

    memset(&request, 0, sizeof(request));
    request.operation = RAYA_OPERATION_WORKSPACE_ROOTS;
    check(round_trip(&request, "WORKSPACE_ROOTS empty identity round trip"),
        "workspace roots permits empty root and path");
    request.operation = RAYA_OPERATION_CREATE_READ_SNAPSHOT;
    strcpy_s(request.root_id, sizeof(request.root_id), "fixture");
    wcscpy_s(request.relative_path, sizeof(request.relative_path) / sizeof(wchar_t), L"payload.txt");
    check(round_trip(&request, "CREATE_READ_SNAPSHOT strict round trip"), "create round trip");

    memset(&request, 0, sizeof(request));
    request.operation = RAYA_OPERATION_READ_SNAPSHOT_CHUNK;
    strcpy_s(request.root_id, sizeof(request.root_id), "fixture");
    memset(request.snapshot_token, 0xA5, sizeof(request.snapshot_token));
    request.offset = 123;
    request.length = 4096;
    check(round_trip(&request, "READ_SNAPSHOT_CHUNK token/root/offset round trip"), "read round trip");

    request.operation = RAYA_OPERATION_CLOSE_READ_SNAPSHOT;
    request.offset = 0;
    request.length = 0;
    check(round_trip(&request, "CLOSE_READ_SNAPSHOT strict round trip"), "close round trip");

    request.root_id[0] = '\0';
    check(!raya_request_encode_payload(&request, payload, sizeof(payload), &written),
        "snapshot operations reject missing root identity");

    strcpy_s(request.root_id, sizeof(request.root_id), "fixture");
    wcscpy_s(request.relative_path, sizeof(request.relative_path) / sizeof(wchar_t), L"unexpected");
    check(!raya_request_encode_payload(&request, payload, sizeof(payload), &written),
        "snapshot read/close reject caller paths");

    request.relative_path[0] = L'\0';
    memset(request.snapshot_token, 0, sizeof(request.snapshot_token));
    check(!raya_request_encode_payload(&request, payload, sizeof(payload), &written),
        "snapshot read/close reject empty tokens");

    memset(&request, 0, sizeof(request));
    request.operation = RAYA_OPERATION_CREATE_READ_SNAPSHOT;
    strcpy_s(request.root_id, sizeof(request.root_id), "fixture");
    wcscpy_s(request.relative_path, sizeof(request.relative_path) / sizeof(wchar_t), L"payload.txt");
    memset(request.snapshot_token, 0x01, sizeof(request.snapshot_token));
    check(!raya_request_encode_payload(&request, payload, sizeof(payload), &written),
        "snapshot create rejects caller-supplied token");

    memset(&request, 0, sizeof(request));
    request.operation = RAYA_OPERATION_READ_SNAPSHOT_CHUNK;
    strcpy_s(request.root_id, sizeof(request.root_id), "fixture");
    memset(request.snapshot_token, 0xA5, sizeof(request.snapshot_token));
    request.length = 8;
    check(raya_request_encode_payload(&request, payload, sizeof(payload), &written),
        "encode valid snapshot read before truncation test");
    frame.type = RAYA_FRAME_REQUEST;
    frame.sequence = 0;
    frame.payload = payload;
    frame.payload_length = (uint32_t)written - 1u;
    check(!raya_request_decode_frame(&frame, &decoded),
        "snapshot decoder rejects truncated token");

    printf("SNAPSHOT_PROTOCOL_CODEC_ACCEPTANCE %s failures=%d\n",
        failures == 0 ? "PASS" : "FAIL", failures);
    return failures == 0 ? 0 : 1;
}
