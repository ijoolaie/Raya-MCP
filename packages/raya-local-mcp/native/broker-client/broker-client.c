#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <wchar.h>
#include <fcntl.h>
#include <io.h>
#include "read-frame.h"

#define IO_TIMEOUT_MS 5000u
#define CHUNK_PREFIX_BYTES 16u

static BOOL pipe_io(HANDLE pipe, BOOL writing, void *buffer, DWORD length, DWORD *transferred)
{
    OVERLAPPED ov;
    BOOL ok;
    DWORD error = ERROR_SUCCESS;
    DWORD count = 0;
    ZeroMemory(&ov, sizeof(ov));
    ov.hEvent = CreateEventW(NULL, TRUE, FALSE, NULL);
    if (ov.hEvent == NULL) return FALSE;
    ok = writing ? WriteFile(pipe, buffer, length, &count, &ov)
                 : ReadFile(pipe, buffer, length, &count, &ov);
    if (!ok) {
        error = GetLastError();
        if (error == ERROR_IO_PENDING) {
            DWORD wait = WaitForSingleObject(ov.hEvent, IO_TIMEOUT_MS);
            if (wait != WAIT_OBJECT_0) {
                (void)CancelIoEx(pipe, &ov);
                (void)WaitForSingleObject(ov.hEvent, INFINITE);
                (void)GetOverlappedResult(pipe, &ov, &count, FALSE);
                CloseHandle(ov.hEvent);
                SetLastError(wait == WAIT_TIMEOUT ? ERROR_TIMEOUT : ERROR_GEN_FAILURE);
                return FALSE;
            }
            ok = GetOverlappedResult(pipe, &ov, &count, FALSE);
            if (!ok) error = GetLastError();
        } else if (!writing && error == ERROR_MORE_DATA) {
            CloseHandle(ov.hEvent);
            SetLastError(ERROR_INVALID_DATA);
            return FALSE;
        }
    }
    CloseHandle(ov.hEvent);
    if (!ok) { SetLastError(error); return FALSE; }
    if (writing && count != length) { SetLastError(ERROR_WRITE_FAULT); return FALSE; }
    if (transferred != NULL) *transferred = count;
    return TRUE;
}

static BOOL send_frame(HANDLE pipe, const raya_frame_view *frame)
{
    BYTE wire[RAYA_FRAME_WIRE_CAPACITY];
    size_t written = 0;
    if (!raya_frame_encode(frame, wire, sizeof(wire), &written) || written > MAXDWORD)
        return FALSE;
    return pipe_io(pipe, TRUE, wire, (DWORD)written, NULL);
}

static BOOL receive_frame(HANDLE pipe, BYTE *wire, DWORD capacity, raya_frame_view *frame)
{
    DWORD received = 0;
    if (!pipe_io(pipe, FALSE, wire, capacity, &received)) return FALSE;
    return raya_frame_decode(wire, received, frame);
}

static BOOL parse_u64(const wchar_t *text, ULONGLONG *value)
{
    wchar_t *end = NULL;
    unsigned long long parsed;
    if (text == NULL || *text == L'\0' || *text == L'-') return FALSE;
    parsed = _wcstoui64(text, &end, 10);
    if (end == text || *end != L'\0') return FALSE;
    *value = (ULONGLONG)parsed;
    return TRUE;
}

static BOOL utf8_root_id(const wchar_t *wide, char *out, size_t capacity)
{
    int count;
    if (wide == NULL || out == NULL || capacity == 0) return FALSE;
    count = WideCharToMultiByte(CP_UTF8, WC_ERR_INVALID_CHARS, wide, -1, out, (int)capacity, NULL, NULL);
    return count > 1 && count <= (int)capacity;
}

static int run_chunk(const wchar_t *pipe_name, const wchar_t *root_id,
                     const wchar_t *relative_path, const wchar_t *offset_text,
                     const wchar_t *length_text)
{    if (pipe_name == NULL || wcsncmp(pipe_name, L"\\\\.\\pipe\\", 9u) != 0 ||
        wcslen(pipe_name) <= 9u || wcslen(pipe_name) > 189u) {
        fwprintf(stderr, L"INVALID_LOCAL_PIPE_NAME\\n");
        return 2;
    }
    for (size_t i = 9u; pipe_name[i] != 0; ++i) {
        wchar_t ch = pipe_name[i];
        if (!((ch >= L'A' && ch <= L'Z') || (ch >= L'a' && ch <= L'z') ||
              (ch >= L'0' && ch <= L'9') || ch == L'_' || ch == L'-' || ch == L'.')) {
            fwprintf(stderr, L"INVALID_LOCAL_PIPE_NAME\\n");
            return 2;
        }
    }
    HANDLE pipe = INVALID_HANDLE_VALUE;
    DWORD mode = PIPE_READMODE_MESSAGE;
    ULONGLONG offset = 0, requested_length = 0;
    raya_request request;
    BYTE request_payload[RAYA_MAX_FRAME_PAYLOAD];
    size_t request_length = 0;
    raya_frame_view request_frame;
    BYTE incoming[RAYA_FRAME_WIRE_CAPACITY];
    raya_response_rx rx;
    BYTE *response = NULL;
    DWORD response_length = 0;
    int exit_code = 1;
    char root_ascii[RAYA_MAX_ROOT_ID_BYTES + 1u];

    if (!parse_u64(offset_text, &offset) || !parse_u64(length_text, &requested_length) ||
        requested_length == 0 || requested_length > RAYA_MAX_RESPONSE_BYTES - CHUNK_PREFIX_BYTES ||
        !utf8_root_id(root_id, root_ascii, sizeof(root_ascii))) {
        fwprintf(stderr, L"INVALID_ARGUMENT\n");
        return 2;
    }
    ZeroMemory(&request, sizeof(request));
    request.operation = RAYA_OPERATION_READ_FILE_CHUNK;
    request.offset = offset;
    request.length = (uint32_t)requested_length;
    if (strcpy_s(request.root_id, sizeof(request.root_id), root_ascii) != 0 ||
        wcsncpy_s(request.relative_path, _countof(request.relative_path), relative_path, _TRUNCATE) != 0 ||
        !raya_request_encode_payload(&request, request_payload, sizeof(request_payload), &request_length)) {
        fwprintf(stderr, L"INVALID_REQUEST\n");
        return 2;
    }
    request_frame.type = RAYA_FRAME_REQUEST;
    request_frame.sequence = 0;
    request_frame.payload = request_payload;
    request_frame.payload_length = (uint32_t)request_length;

    if (!WaitNamedPipeW(pipe_name, IO_TIMEOUT_MS)) {
        fwprintf(stderr, L"PIPE_UNAVAILABLE:%lu\n", GetLastError());
        return 3;
    }
    pipe = CreateFileW(pipe_name, GENERIC_READ | GENERIC_WRITE, 0, NULL, OPEN_EXISTING,
        FILE_FLAG_OVERLAPPED | SECURITY_SQOS_PRESENT | SECURITY_IMPERSONATION, NULL);
    if (pipe == INVALID_HANDLE_VALUE) {
        fwprintf(stderr, L"PIPE_OPEN_FAILED:%lu\n", GetLastError());
        return 3;
    }
    if (!SetNamedPipeHandleState(pipe, &mode, NULL, NULL) || !send_frame(pipe, &request_frame)) {
        fwprintf(stderr, L"PIPE_REQUEST_FAILED:%lu\n", GetLastError());
        goto done;
    }
    response = (BYTE *)HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, RAYA_MAX_RESPONSE_BYTES);
    if (response == NULL) { fwprintf(stderr, L"OUT_OF_MEMORY\n"); goto done; }
    raya_response_rx_init(&rx);
    while (!rx.ended) {
        raya_frame_view frame, ack;
        BYTE ack_payload[4];
        if (!receive_frame(pipe, incoming, sizeof(incoming), &frame)) {
            fwprintf(stderr, L"PIPE_RESPONSE_INVALID:%lu\n", GetLastError());
            goto done;
        }
        if (frame.type == RAYA_FRAME_ERROR) {
            raya_error_info error;
            if (!raya_error_decode_frame(&frame, &error) ||
                !raya_error_make_ack(&frame, ack_payload, &ack) ||
                !send_frame(pipe, &ack)) {
                fwprintf(stderr, L"BROKER_ERROR_FRAME_INVALID\n");
                goto done;
            }
            fwprintf(stderr, L"BROKER_ERROR:%lu:%u\n", (unsigned long)error.code, error.retryable ? 1u : 0u);
            exit_code = 4;
            goto done;
        }
        if (!raya_response_rx_accept(&rx, &frame)) {
            fwprintf(stderr, L"BROKER_RESPONSE_SEQUENCE_INVALID\n");
            goto done;
        }
        if (frame.type == RAYA_FRAME_DATA) {
            if (frame.payload_length > RAYA_MAX_RESPONSE_BYTES - response_length) {
                fwprintf(stderr, L"BROKER_RESPONSE_LIMIT\n");
                goto done;
            }
            memcpy(response + response_length, frame.payload, frame.payload_length);
            response_length += frame.payload_length;
        }
        if (!raya_response_rx_make_ack(&rx, &ack) || !send_frame(pipe, &ack)) {
            fwprintf(stderr, L"BROKER_ACK_FAILED:%lu\n", GetLastError());
            goto done;
        }
    }
    if (response_length < CHUNK_PREFIX_BYTES) {
        fwprintf(stderr, L"BROKER_CHUNK_ENVELOPE_INVALID\n");
        goto done;
    }
    {
        ULONGLONG total = 0, returned_offset = 0;
        DWORD content_length = response_length - CHUNK_PREFIX_BYTES;
        ULONGLONG expected_length;
        for (unsigned i = 0; i < 8u; ++i) {
            total |= ((ULONGLONG)response[i]) << (i * 8u);
            returned_offset |= ((ULONGLONG)response[8u + i]) << (i * 8u);
        }
        if (returned_offset != offset || offset > total) {
            fwprintf(stderr, L"BROKER_CHUNK_RANGE_MISMATCH\n");
            goto done;
        }
        expected_length = total - offset;
        if (expected_length > requested_length) expected_length = requested_length;
        if (content_length != (DWORD)expected_length) {
            fwprintf(stderr, L"BROKER_CHUNK_LENGTH_MISMATCH\n");
            goto done;
        }
        /* stdout is a binary-only channel: 16-byte LE envelope followed by content. */
        if (fwrite(response, 1, response_length, stdout) != response_length || fflush(stdout) != 0) {
            fwprintf(stderr, L"STDOUT_WRITE_FAILED\n");
            goto done;
        }
    }
    exit_code = 0;
done:
    if (response != NULL) HeapFree(GetProcessHeap(), 0, response);
    if (pipe != INVALID_HANDLE_VALUE) CloseHandle(pipe);
    return exit_code;
}

int wmain(int argc, wchar_t **argv)
{
    const wchar_t *pipe_name = _wgetenv(L"RAYA_BROKER_PIPE");
    const wchar_t *root_id = NULL, *relative_path = NULL, *offset = NULL, *length = NULL;
    if (argc != 11 || wcscmp(argv[1], L"--operation") != 0 || wcscmp(argv[2], L"read_file_chunk") != 0 ||
        wcscmp(argv[3], L"--root") != 0 || wcscmp(argv[5], L"--path") != 0 ||
        wcscmp(argv[7], L"--offset") != 0 || wcscmp(argv[9], L"--length") != 0 ||
        pipe_name == NULL || *pipe_name == L'\0') {
        fwprintf(stderr, L"USAGE_OR_PIPE_CONFIGURATION_ERROR\n");
        return 2;
    }
    if (_setmode(_fileno(stdout), _O_BINARY) == -1) return 2;
    root_id = argv[4]; relative_path = argv[6]; offset = argv[8]; length = argv[10];
    return run_chunk(pipe_name, root_id, relative_path, offset, length);
}
