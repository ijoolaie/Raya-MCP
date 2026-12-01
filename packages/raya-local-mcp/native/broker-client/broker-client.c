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

static HANDLE open_broker_pipe(const wchar_t *pipe_name, BOOL *wait_failed)
{
    ULONGLONG started = GetTickCount64();
    if (wait_failed != NULL) *wait_failed = FALSE;
    for (;;) {
        ULONGLONG elapsed = GetTickCount64() - started;
        DWORD remaining;
        HANDLE pipe;
        DWORD error;
        if (elapsed >= IO_TIMEOUT_MS) {
            SetLastError(ERROR_SEM_TIMEOUT);
            return INVALID_HANDLE_VALUE;
        }
        remaining = IO_TIMEOUT_MS - (DWORD)elapsed;
        if (!WaitNamedPipeW(pipe_name, remaining)) {
            if (wait_failed != NULL) *wait_failed = TRUE;
            return INVALID_HANDLE_VALUE;
        }
        pipe = CreateFileW(pipe_name, GENERIC_READ | GENERIC_WRITE, 0, NULL,
            OPEN_EXISTING, FILE_FLAG_OVERLAPPED | SECURITY_SQOS_PRESENT |
            SECURITY_IMPERSONATION, NULL);
        if (pipe != INVALID_HANDLE_VALUE) return pipe;
        error = GetLastError();
        if (error != ERROR_PIPE_BUSY) {
            SetLastError(error);
            return INVALID_HANDLE_VALUE;
        }
        /* A competing client won the WaitNamedPipe/CreateFile race.
           Retry connection setup only; no request bytes were dispatched. */
    }
}

static BOOL send_frame(HANDLE pipe, const raya_frame_view *frame)
{
    BYTE wire[RAYA_FRAME_WIRE_CAPACITY];
    size_t written = 0;
    if (!raya_frame_encode(frame, wire, sizeof(wire), &written) || written > MAXDWORD) {
        SecureZeroMemory(wire, sizeof(wire));
        return FALSE;
    }
    BOOL ok = pipe_io(pipe, TRUE, wire, (DWORD)written, NULL);
    SecureZeroMemory(wire, sizeof(wire));
    return ok;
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
                     const wchar_t *length_text, BOOL tail)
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
        requested_length == 0 || requested_length > RAYA_MAX_RESPONSE_BYTES - CHUNK_PREFIX_BYTES || (tail && offset != 0) ||
        !utf8_root_id(root_id, root_ascii, sizeof(root_ascii))) {
        fwprintf(stderr, L"INVALID_ARGUMENT\n");
        return 2;
    }
    ZeroMemory(&request, sizeof(request));
    request.operation = tail ? RAYA_OPERATION_READ_FILE_TAIL : RAYA_OPERATION_READ_FILE_CHUNK;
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

    {
        BOOL wait_failed = FALSE;
        pipe = open_broker_pipe(pipe_name, &wait_failed);
        if (pipe == INVALID_HANDLE_VALUE) {
            fwprintf(stderr, wait_failed ? L"PIPE_UNAVAILABLE:%lu\n" :
                L"PIPE_OPEN_FAILED:%lu\n", GetLastError());
            return 3;
        }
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
        fwprintf(stderr, L"BROKER_READ_ENVELOPE_INVALID\n");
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
        if (tail) {
            if (offset != 0 || returned_offset > total ||
                returned_offset + content_length != total ||
                content_length > requested_length) {
                fwprintf(stderr, L"BROKER_TAIL_RANGE_MISMATCH\n");
                goto done;
            }
        } else {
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
        }
        /* stdout is binary-only: total size, actual byte offset, then content. */
        if (fwrite(response, 1, response_length, stdout) != response_length || fflush(stdout) != 0) {
            fwprintf(stderr, L"STDOUT_WRITE_FAILED\n");
            goto done;
        }
    }    exit_code = 0;
done:
    if (response != NULL) HeapFree(GetProcessHeap(), 0, response);
    if (pipe != INVALID_HANDLE_VALUE) CloseHandle(pipe);
    return exit_code;
}


static ULONGLONG read_u64le_client(const BYTE *bytes)
{
    ULONGLONG value = 0;
    for (unsigned i = 0; i < 8u; ++i)
        value |= ((ULONGLONG)bytes[i]) << (i * 8u);
    return value;
}

static BOOL snapshot_pipe_name_valid(const wchar_t *pipe_name)
{
    if (pipe_name == NULL || wcsncmp(pipe_name, L"\\\\.\\pipe\\", 9u) != 0 ||
        wcslen(pipe_name) <= 9u || wcslen(pipe_name) > 189u)
        return FALSE;
    for (size_t i = 9u; pipe_name[i] != 0; ++i) {
        wchar_t ch = pipe_name[i];
        if (!((ch >= L'A' && ch <= L'Z') || (ch >= L'a' && ch <= L'z') ||
              (ch >= L'0' && ch <= L'9') || ch == L'_' || ch == L'-' || ch == L'.'))
            return FALSE;
    }
    return TRUE;
}

static BOOL read_snapshot_token_stdin(BYTE token[32])
{
    if (_setmode(_fileno(stdin), _O_BINARY) == -1)
        return FALSE;
    if (fread(token, 1, 32u, stdin) != 32u || fgetc(stdin) != EOF || ferror(stdin))
        return FALSE;
    BYTE bits = 0;
    for (unsigned i = 0; i < 32u; ++i) bits |= token[i];
    return bits != 0;
}

static int run_snapshot_operation(
    const wchar_t *pipe_name, uint16_t operation,
    const wchar_t *root_id, const wchar_t *relative_path,
    const wchar_t *offset_text, const wchar_t *length_text)
{
    HANDLE pipe = INVALID_HANDLE_VALUE;
    DWORD mode = PIPE_READMODE_MESSAGE;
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

    if (!snapshot_pipe_name_valid(pipe_name) ||
        !utf8_root_id(root_id, root_ascii, sizeof(root_ascii))) {
        fwprintf(stderr, L"INVALID_ARGUMENT\n");
        return 2;
    }

    ZeroMemory(&request, sizeof(request));
    request.operation = operation;
    if (strcpy_s(request.root_id, sizeof(request.root_id), root_ascii) != 0) {
        fwprintf(stderr, L"INVALID_ROOT_ID\n");
        return 2;
    }
    if (operation == RAYA_OPERATION_CREATE_READ_SNAPSHOT || operation == RAYA_OPERATION_GET_FILE_INFO || operation == RAYA_OPERATION_LIST_DIRECTORY) {
        if (relative_path == NULL ||
            wcsncpy_s(request.relative_path, _countof(request.relative_path),
                relative_path, _TRUNCATE) != 0) {
            fwprintf(stderr, L"INVALID_RELATIVE_PATH\n");
            return 2;
        }

        if (operation == RAYA_OPERATION_LIST_DIRECTORY) {
            ULONGLONG max_entries = 0;
            if (!parse_u64(length_text, &max_entries) ||
                max_entries == 0 || max_entries > 2000u) {
                fwprintf(stderr, L"INVALID_DIRECTORY_LIMIT\n");
                return 2;
            }
            request.length = (uint32_t)max_entries;
        }
} else {
        if (!read_snapshot_token_stdin(request.snapshot_token)) {
            fwprintf(stderr, L"INVALID_SNAPSHOT_TOKEN_INPUT\n");
            SecureZeroMemory(request.snapshot_token, sizeof(request.snapshot_token));
            return 2;
        }
        if (operation == RAYA_OPERATION_READ_SNAPSHOT_CHUNK) {
            ULONGLONG offset = 0, length = 0;
            if (!parse_u64(offset_text, &offset) ||
                !parse_u64(length_text, &length) || length == 0 ||
                length > RAYA_MAX_RESPONSE_BYTES - 16u) {
                fwprintf(stderr, L"INVALID_ARGUMENT\n");
                SecureZeroMemory(request.snapshot_token, sizeof(request.snapshot_token));
                return 2;
            }
            request.offset = offset;
            request.length = (uint32_t)length;
        }
    }

    if (!raya_request_encode_payload(&request, request_payload,
            sizeof(request_payload), &request_length)) {
        fwprintf(stderr, L"INVALID_SNAPSHOT_REQUEST\n");
        SecureZeroMemory(request.snapshot_token, sizeof(request.snapshot_token));
        SecureZeroMemory(request_payload, sizeof(request_payload));
        return 2;
    }
    request_frame.type = RAYA_FRAME_REQUEST;
    request_frame.sequence = 0;
    request_frame.payload = request_payload;
    request_frame.payload_length = (uint32_t)request_length;

    {
        BOOL wait_failed = FALSE;
        pipe = open_broker_pipe(pipe_name, &wait_failed);
        if (pipe == INVALID_HANDLE_VALUE) {
            fwprintf(stderr, wait_failed ? L"PIPE_UNAVAILABLE:%lu\n" :
                L"PIPE_OPEN_FAILED:%lu\n", GetLastError());
            SecureZeroMemory(request.snapshot_token, sizeof(request.snapshot_token));
            SecureZeroMemory(request_payload, sizeof(request_payload));
            return 3;
        }
    }
    if (!SetNamedPipeHandleState(pipe, &mode, NULL, NULL) ||
        !send_frame(pipe, &request_frame)) {
        fwprintf(stderr, L"PIPE_REQUEST_FAILED:%lu\n", GetLastError());
        goto done;
    }

    response = (BYTE *)HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, RAYA_MAX_RESPONSE_BYTES);
    if (response == NULL) {
        fwprintf(stderr, L"OUT_OF_MEMORY\n");
        goto done;
    }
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
            fwprintf(stderr, L"BROKER_ERROR:%lu:%u\n",
                (unsigned long)error.code, error.retryable ? 1u : 0u);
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

    if (operation == RAYA_OPERATION_CREATE_READ_SNAPSHOT) {
        BYTE token_bits = 0;
        if (response_length != 40u) {
            fwprintf(stderr, L"BROKER_SNAPSHOT_CREATE_RESPONSE_INVALID\n");
            goto done;
        }
        for (unsigned i = 0; i < 32u; ++i) token_bits |= response[i];
        if (token_bits == 0 || read_u64le_client(response + 32u) > 16u * 1024u * 1024u) {
            fwprintf(stderr, L"BROKER_SNAPSHOT_CREATE_METADATA_INVALID\n");
            goto done;
        }
    } else if (operation == RAYA_OPERATION_READ_SNAPSHOT_CHUNK) {
        ULONGLONG total, returned_offset, expected;
        DWORD content_length;
        if (response_length < 16u) {
            fwprintf(stderr, L"BROKER_CHUNK_ENVELOPE_INVALID\n");
            goto done;
        }
        total = read_u64le_client(response);
        returned_offset = read_u64le_client(response + 8u);
        content_length = response_length - 16u;
        if (total > 16u * 1024u * 1024u || returned_offset != request.offset ||
            request.offset > total) {
            fwprintf(stderr, L"BROKER_CHUNK_RANGE_MISMATCH\n");
            goto done;
        }
        expected = total - request.offset;
        if (expected > request.length) expected = request.length;
        if (content_length != (DWORD)expected) {
            fwprintf(stderr, L"BROKER_CHUNK_LENGTH_MISMATCH\n");
            goto done;
        }
    } else if (operation == RAYA_OPERATION_LIST_DIRECTORY) {
        if (response_length < 8u || response[0] != 1u ||
            (response[2] & 0xfeu) != 0u) {
            fwprintf(stderr, L"BROKER_DIRECTORY_RESPONSE_INVALID\n");
            goto done;
        }
    } else if (operation == RAYA_OPERATION_GET_FILE_INFO) {
        if (response_length != 48u) {
            fwprintf(stderr, L"BROKER_FILE_INFO_RESPONSE_INVALID\n");
            goto done;
        }
    } else if (operation == RAYA_OPERATION_CLOSE_READ_SNAPSHOT) {
        if (response_length != 0u) {
            fwprintf(stderr, L"BROKER_SNAPSHOT_CLOSE_RESPONSE_INVALID\n");
            goto done;
        }
    } else {
        fwprintf(stderr, L"INVALID_SNAPSHOT_OPERATION\n");
        goto done;
    }

    if (response_length != 0u &&
        (fwrite(response, 1, response_length, stdout) != response_length ||
         fflush(stdout) != 0)) {
        fwprintf(stderr, L"STDOUT_WRITE_FAILED\n");
        goto done;
    }
    exit_code = 0;
done:
    if (response != NULL) {
        SecureZeroMemory(response, response_length);
        HeapFree(GetProcessHeap(), 0, response);
    }
    SecureZeroMemory(request.snapshot_token, sizeof(request.snapshot_token));
    SecureZeroMemory(request_payload, sizeof(request_payload));
    if (pipe != INVALID_HANDLE_VALUE) CloseHandle(pipe);
    return exit_code;
}


static uint16_t batch_read_u16_client(const BYTE *p)
{
    return (uint16_t)((uint16_t)p[0] | ((uint16_t)p[1] << 8));
}

static int run_batch(const wchar_t *pipe_name, const wchar_t *root_id)
{
    HANDLE pipe = INVALID_HANDLE_VALUE;
    DWORD mode = PIPE_READMODE_MESSAGE;
    BYTE input[RAYA_MAX_FRAME_PAYLOAD], payload[RAYA_MAX_FRAME_PAYLOAD];
    BYTE incoming[RAYA_FRAME_WIRE_CAPACITY];
    BYTE *response = NULL;
    raya_frame_view request_frame;
    raya_response_rx rx;
    size_t input_length, payload_length, position;
    DWORD response_length = 0;
    char root_ascii[RAYA_MAX_ROOT_ID_BYTES + 1u];
    uint16_t root_length, count;
    int exit_code = 1;

    if (!snapshot_pipe_name_valid(pipe_name) ||
        !utf8_root_id(root_id, root_ascii, sizeof(root_ascii))) {
        fwprintf(stderr, L"INVALID_ARGUMENT\n");
        return 2;
    }
    if (_setmode(_fileno(stdin), _O_BINARY) == -1) return 2;
    input_length = fread(input, 1, sizeof(input), stdin);
    if (ferror(stdin) || fgetc(stdin) != EOF || input_length < 4u) {
        fwprintf(stderr, L"INVALID_BATCH_INPUT\n");
        return 2;
    }
    count = batch_read_u16_client(input);
    if (count == 0 || count > RAYA_MAX_BATCH_FILES ||
        batch_read_u16_client(input + 2u) != 0) {
        fwprintf(stderr, L"INVALID_BATCH_HEADER\n");
        return 2;
    }
    position = 4u;
    for (uint16_t i = 0; i < count; ++i) {
        uint16_t chars;
        size_t bytes;
        if (position + 2u > input_length) return 2;
        chars = batch_read_u16_client(input + position);
        position += 2u;
        bytes = (size_t)chars * sizeof(wchar_t);
        if (chars == 0 || chars > RAYA_MAX_REQUEST_PATH_CHARS ||
            bytes > input_length - position) return 2;
        for (uint16_t j = 0; j < chars; ++j) {
            if (batch_read_u16_client(input + position + ((size_t)j * 2u)) == 0)
                return 2;
        }
        position += bytes;
    }
    if (position != input_length) return 2;
    root_length = (uint16_t)strlen(root_ascii);
    /* The Broker header already carries count/reserved; append only path records. */
    payload_length = 8u + root_length + (input_length - 4u);
    if (payload_length > sizeof(payload)) return 2;
    payload[0] = (BYTE)RAYA_OPERATION_READ_MULTIPLE_FILES;
    payload[1] = (BYTE)(RAYA_OPERATION_READ_MULTIPLE_FILES >> 8);
    payload[2] = (BYTE)root_length;
    payload[3] = (BYTE)(root_length >> 8);
    payload[4] = (BYTE)count;
    payload[5] = (BYTE)(count >> 8);
    payload[6] = 0;
    payload[7] = 0;
    memcpy(payload + 8u, root_ascii, root_length);
    memcpy(payload + 8u + root_length, input + 4u, input_length - 4u);

    request_frame.type = RAYA_FRAME_REQUEST;
    request_frame.sequence = 0;
    request_frame.payload = payload;
    request_frame.payload_length = (uint32_t)payload_length;
    {
        BOOL wait_failed = FALSE;
        pipe = open_broker_pipe(pipe_name, &wait_failed);
        if (pipe == INVALID_HANDLE_VALUE) {
            fwprintf(stderr, wait_failed ? L"PIPE_UNAVAILABLE:%lu\n" :
                L"PIPE_OPEN_FAILED:%lu\n", GetLastError());
            return 3;
        }
    }
    if (!SetNamedPipeHandleState(pipe, &mode, NULL, NULL) ||
        !send_frame(pipe, &request_frame)) {
        fwprintf(stderr, L"PIPE_BATCH_REQUEST_FAILED:%lu\n", GetLastError());
        goto done;
    }
    response = (BYTE *)HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY,
        RAYA_MAX_BATCH_RESPONSE_BYTES);
    if (response == NULL) goto done;
    raya_response_rx_init(&rx);
    while (!rx.ended) {
        raya_frame_view frame, ack;
        BYTE ack_payload[4];
        if (!receive_frame(pipe, incoming, sizeof(incoming), &frame)) goto done;
        if (frame.type == RAYA_FRAME_ERROR) {
            raya_error_info error;
            if (!raya_error_decode_frame(&frame, &error) ||
                !raya_error_make_ack(&frame, ack_payload, &ack) ||
                !send_frame(pipe, &ack)) goto done;
            fwprintf(stderr, L"BROKER_ERROR:%lu:%u\n",
                (unsigned long)error.code, error.retryable ? 1u : 0u);
            exit_code = 4;
            goto done;
        }
        if (!raya_response_rx_accept_batch(&rx, &frame)) goto done;
        if (frame.type == RAYA_FRAME_DATA) {
            if (frame.payload_length > RAYA_MAX_BATCH_RESPONSE_BYTES - response_length)
                goto done;
            memcpy(response + response_length, frame.payload, frame.payload_length);
            response_length += frame.payload_length;
        }
        if (!raya_response_rx_make_ack(&rx, &ack) || !send_frame(pipe, &ack)) goto done;
    }
    if (response_length < 8u || batch_read_u16_client(response) != count ||
        batch_read_u16_client(response + 2u) != 0) goto done;
    {
        uint32_t declared_total = (uint32_t)response[4] |
            ((uint32_t)response[5] << 8) | ((uint32_t)response[6] << 16) |
            ((uint32_t)response[7] << 24);
        uint32_t observed_total = 0;
        position = 8u;
        for (uint16_t i = 0; i < count; ++i) {
            uint32_t status, length;
            if (position + 8u > response_length) goto done;
            status = (uint32_t)response[position] |
                ((uint32_t)response[position + 1u] << 8) |
                ((uint32_t)response[position + 2u] << 16) |
                ((uint32_t)response[position + 3u] << 24);
            length = (uint32_t)response[position + 4u] |
                ((uint32_t)response[position + 5u] << 8) |
                ((uint32_t)response[position + 6u] << 16) |
                ((uint32_t)response[position + 7u] << 24);
            position += 8u;
            if (status > RAYA_ERROR_INTERNAL || (status != 0 && length != 0) ||
                length > RAYA_MAX_RESPONSE_BYTES || length > response_length - position)
                goto done;
            if (status == 0) observed_total += length;
            position += length;
        }
        if (position != response_length || declared_total != observed_total ||
            declared_total > RAYA_MAX_BATCH_CONTENT_BYTES) goto done;
    }
    if (fwrite(response, 1, response_length, stdout) != response_length || fflush(stdout) != 0)
        goto done;
    exit_code = 0;
done:
    if (response != NULL) {
        SecureZeroMemory(response, response_length);
        HeapFree(GetProcessHeap(), 0, response);
    }
    SecureZeroMemory(input, sizeof(input));
    SecureZeroMemory(payload, sizeof(payload));
    if (pipe != INVALID_HANDLE_VALUE) CloseHandle(pipe);
    return exit_code;
}
static void mutation_write_u16(BYTE *p, uint16_t value)
{
    p[0] = (BYTE)value;
    p[1] = (BYTE)(value >> 8);
}

static void mutation_write_u32(BYTE *p, uint32_t value)
{
    p[0] = (BYTE)value;
    p[1] = (BYTE)(value >> 8);
    p[2] = (BYTE)(value >> 16);
    p[3] = (BYTE)(value >> 24);
}

static int receive_mutation_response(HANDLE pipe, BYTE *response,
    DWORD response_capacity, DWORD *response_length)
{
    BYTE incoming[RAYA_FRAME_WIRE_CAPACITY];
    raya_response_rx rx;
    *response_length = 0;
    raya_response_rx_init(&rx);
    while (!rx.ended) {
        raya_frame_view frame, ack;
        BYTE ack_payload[4];
        if (!receive_frame(pipe, incoming, sizeof(incoming), &frame)) return 0;
        if (frame.type == RAYA_FRAME_ERROR) {
            raya_error_info error;
            if (!raya_error_decode_frame(&frame, &error) ||
                !raya_error_make_ack(&frame, ack_payload, &ack) ||
                !send_frame(pipe, &ack)) return 0;
            fwprintf(stderr, L"BROKER_ERROR:%lu:%u\n",
                (unsigned long)error.code, error.retryable ? 1u : 0u);
            return -1;
        }
        if (!raya_response_rx_accept(&rx, &frame) ||
            rx.total_bytes > response_capacity) return 0;
        if (frame.type == RAYA_FRAME_DATA) {
            if (frame.payload_length > response_capacity - *response_length)
                return 0;
            memcpy(response + *response_length, frame.payload, frame.payload_length);
            *response_length += frame.payload_length;
        }
        if (!raya_response_rx_make_ack(&rx, &ack) || !send_frame(pipe, &ack))
            return 0;
    }
    return 1;
}

static int run_mutation(const wchar_t *pipe_name, uint16_t operation,
    const wchar_t *root_id, const wchar_t *path_one, const wchar_t *path_two,
    BOOL recursive, ULONGLONG content_length)
{
    HANDLE pipe = INVALID_HANDLE_VALUE;
    DWORD mode = PIPE_READMODE_MESSAGE;
    char root_ascii[RAYA_MAX_ROOT_ID_BYTES + 1u];
    size_t root_length, path_one_chars, path_two_chars = 0;
    BYTE payload[RAYA_MAX_FRAME_PAYLOAD];
    size_t payload_length = 0;
    raya_frame_view request_frame;
    BYTE response[64] = { 0 };
    DWORD response_length = 0;
    int response_status = 0;
    int exit_code = 1;

    if (pipe_name == NULL || wcsncmp(pipe_name, L"\\\\.\\pipe\\", 9u) != 0 ||
        wcslen(pipe_name) <= 9u || wcslen(pipe_name) > 189u ||
        !utf8_root_id(root_id, root_ascii, sizeof(root_ascii)) ||
        content_length > 32u * 1024u * 1024u) {
        fwprintf(stderr, L"INVALID_ARGUMENT\n");
        return 2;
    }
    root_length = strlen(root_ascii);
    path_one_chars = wcslen(path_one);
    if (path_one_chars == 0 || path_one_chars > RAYA_MAX_REQUEST_PATH_CHARS)
        return 2;
    if (operation == RAYA_OPERATION_MOVE_FILE) {
        path_two_chars = wcslen(path_two);
        if (path_two_chars == 0 || path_two_chars > RAYA_MAX_REQUEST_PATH_CHARS)
            return 2;
    }
    ZeroMemory(payload, sizeof(payload));
    if (operation == RAYA_OPERATION_FILE_WRITE) {
        payload_length = 12u + root_length + path_one_chars * 2u;
        if (payload_length > sizeof(payload)) return 2;
        mutation_write_u16(payload, operation);
        mutation_write_u16(payload + 2u, (uint16_t)root_length);
        mutation_write_u16(payload + 4u, (uint16_t)path_one_chars);
        mutation_write_u16(payload + 6u, 0u);
        mutation_write_u32(payload + 8u, (uint32_t)content_length);
        memcpy(payload + 12u, root_ascii, root_length);
        memcpy(payload + 12u + root_length, path_one, path_one_chars * 2u);
    } else if (operation == RAYA_OPERATION_CREATE_DIRECTORY) {
        payload_length = 8u + root_length + path_one_chars * 2u;
        if (payload_length > sizeof(payload)) return 2;
        mutation_write_u16(payload, operation);
        mutation_write_u16(payload + 2u, (uint16_t)root_length);
        mutation_write_u16(payload + 4u, (uint16_t)path_one_chars);
        mutation_write_u16(payload + 6u, recursive ? 1u : 0u);
        memcpy(payload + 8u, root_ascii, root_length);
        memcpy(payload + 8u + root_length, path_one, path_one_chars * 2u);
    } else if (operation == RAYA_OPERATION_MOVE_FILE) {
        payload_length = 10u + root_length +
            (path_one_chars + path_two_chars) * 2u;
        if (payload_length > sizeof(payload)) return 2;
        mutation_write_u16(payload, operation);
        mutation_write_u16(payload + 2u, (uint16_t)root_length);
        mutation_write_u16(payload + 4u, (uint16_t)path_one_chars);
        mutation_write_u16(payload + 6u, (uint16_t)path_two_chars);
        mutation_write_u16(payload + 8u, 0u);
        memcpy(payload + 10u, root_ascii, root_length);
        memcpy(payload + 10u + root_length, path_one, path_one_chars * 2u);
        memcpy(payload + 10u + root_length + path_one_chars * 2u,
            path_two, path_two_chars * 2u);
    } else {
        return 2;
    }

    request_frame.type = RAYA_FRAME_REQUEST;
    request_frame.sequence = 0;
    request_frame.payload = payload;
    request_frame.payload_length = (uint32_t)payload_length;
    {
        BOOL wait_failed = FALSE;
        pipe = open_broker_pipe(pipe_name, &wait_failed);
        if (pipe == INVALID_HANDLE_VALUE) {
            fwprintf(stderr, wait_failed ? L"PIPE_UNAVAILABLE:%lu\n" :
                L"PIPE_OPEN_FAILED:%lu\n", GetLastError());
            return 3;
        }
    }
    if (!SetNamedPipeHandleState(pipe, &mode, NULL, NULL) ||
        !send_frame(pipe, &request_frame)) {
        fwprintf(stderr, L"PIPE_REQUEST_FAILED:%lu\n", GetLastError());
        goto done;
    }

    if (operation == RAYA_OPERATION_FILE_WRITE) {
        BYTE chunk[RAYA_MAX_FRAME_PAYLOAD];
        ULONGLONG remaining = content_length;
        uint32_t sequence = 1u;
        while (remaining != 0) {
            DWORD amount = remaining > RAYA_MAX_FRAME_PAYLOAD
                ? RAYA_MAX_FRAME_PAYLOAD : (DWORD)remaining;
            size_t read_count = fread(chunk, 1, amount, stdin);
            raya_frame_view data_frame;
            if (read_count != amount) {
                fwprintf(stderr, L"STDIN_CONTENT_LENGTH_MISMATCH\n");
                SecureZeroMemory(chunk, sizeof(chunk));
                goto done;
            }
            data_frame.type = RAYA_FRAME_DATA;
            data_frame.sequence = sequence++;
            data_frame.payload = chunk;
            data_frame.payload_length = amount;
            if (!send_frame(pipe, &data_frame)) {
                SecureZeroMemory(chunk, sizeof(chunk));
                goto done;
            }
            SecureZeroMemory(chunk, read_count);
            remaining -= read_count;
        }
        {
            BYTE end_payload[4];
            raya_frame_view end_frame;
            mutation_write_u32(end_payload, (uint32_t)content_length);
            end_frame.type = RAYA_FRAME_END;
            end_frame.sequence = sequence;
            end_frame.payload = end_payload;
            end_frame.payload_length = sizeof(end_payload);
            if (!send_frame(pipe, &end_frame)) goto done;
        }
        if (fgetc(stdin) != EOF) {
            fwprintf(stderr, L"STDIN_CONTAINS_EXTRA_BYTES\n");
            goto done;
        }
    }

    response_status = receive_mutation_response(pipe, response,
        sizeof(response), &response_length);
    if (response_status < 0) {
        exit_code = 4;
        goto done;
    }
    if (response_status == 0) {
        fwprintf(stderr, L"BROKER_MUTATION_RESPONSE_INVALID\n");
        goto done;
    }
    if ((operation == RAYA_OPERATION_MOVE_FILE && response_length != 4u) ||
        (operation != RAYA_OPERATION_MOVE_FILE && response_length != 12u)) {
        fwprintf(stderr, L"BROKER_MUTATION_RESPONSE_LENGTH_INVALID\n");
        goto done;
    }
    if (fwrite(response, 1, response_length, stdout) != response_length ||
        fflush(stdout) != 0) goto done;
    exit_code = 0;

done:
    SecureZeroMemory(payload, sizeof(payload));
    SecureZeroMemory(response, sizeof(response));
    if (pipe != INVALID_HANDLE_VALUE) CloseHandle(pipe);
    return exit_code;
}

int wmain(int argc, wchar_t **argv)
{
    const wchar_t *pipe_name = _wgetenv(L"RAYA_BROKER_PIPE");
    if (pipe_name == NULL || *pipe_name == L'\0') {
        fwprintf(stderr, L"USAGE_OR_PIPE_CONFIGURATION_ERROR\n");
        return 2;
    }
    if (_setmode(_fileno(stdout), _O_BINARY) == -1) return 2;

    if (argc == 11 && wcscmp(argv[1], L"--operation") == 0 &&
        wcscmp(argv[2], L"read_file_chunk") == 0 &&
        wcscmp(argv[3], L"--root") == 0 && wcscmp(argv[5], L"--path") == 0 &&
        wcscmp(argv[7], L"--offset") == 0 && wcscmp(argv[9], L"--length") == 0) {
        return run_chunk(pipe_name, argv[4], argv[6], argv[8], argv[10], FALSE);
    }
    if (argc == 9 && wcscmp(argv[1], L"--operation") == 0 &&
        wcscmp(argv[2], L"read_file_tail") == 0 &&
        wcscmp(argv[3], L"--root") == 0 && wcscmp(argv[5], L"--path") == 0 &&
        wcscmp(argv[7], L"--length") == 0) {
        return run_chunk(pipe_name, argv[4], argv[6], L"0", argv[8], TRUE);
    }
    if (argc == 5 && wcscmp(argv[1], L"--operation") == 0 &&
        wcscmp(argv[2], L"read_multiple_files") == 0 &&
        wcscmp(argv[3], L"--root") == 0) {
        return run_batch(pipe_name, argv[4]);
    }
    if (argc == 9 && wcscmp(argv[1], L"--operation") == 0 &&
        wcscmp(argv[2], L"file_write") == 0 &&
        wcscmp(argv[3], L"--root") == 0 && wcscmp(argv[5], L"--path") == 0 &&
        wcscmp(argv[7], L"--length") == 0) {
        ULONGLONG content_length = 0;
        if (!parse_u64(argv[8], &content_length) ||
            _setmode(_fileno(stdin), _O_BINARY) == -1) return 2;
        return run_mutation(pipe_name, RAYA_OPERATION_FILE_WRITE,
            argv[4], argv[6], NULL, FALSE, content_length);
    }
    if (argc == 9 && wcscmp(argv[1], L"--operation") == 0 &&
        wcscmp(argv[2], L"create_directory") == 0 &&
        wcscmp(argv[3], L"--root") == 0 && wcscmp(argv[5], L"--path") == 0 &&
        wcscmp(argv[7], L"--recursive") == 0) {
        BOOL recursive;
        if (wcscmp(argv[8], L"true") == 0) recursive = TRUE;
        else if (wcscmp(argv[8], L"false") == 0) recursive = FALSE;
        else return 2;
        return run_mutation(pipe_name, RAYA_OPERATION_CREATE_DIRECTORY,
            argv[4], argv[6], NULL, recursive, 0);
    }
    if (argc == 9 && wcscmp(argv[1], L"--operation") == 0 &&
        wcscmp(argv[2], L"move_file") == 0 &&
        wcscmp(argv[3], L"--root") == 0 && wcscmp(argv[5], L"--source") == 0 &&
        wcscmp(argv[7], L"--destination") == 0) {
        return run_mutation(pipe_name, RAYA_OPERATION_MOVE_FILE,
            argv[4], argv[6], argv[8], FALSE, 0);
    }
    if (argc == 9 && wcscmp(argv[1], L"--operation") == 0 &&
        wcscmp(argv[2], L"list_directory") == 0 &&
        wcscmp(argv[3], L"--root") == 0 && wcscmp(argv[5], L"--path") == 0 &&
        wcscmp(argv[7], L"--max-entries") == 0) {
        return run_snapshot_operation(pipe_name, RAYA_OPERATION_LIST_DIRECTORY,
            argv[4], argv[6], NULL, argv[8]);
    }
    if (argc == 7 && wcscmp(argv[1], L"--operation") == 0 &&
        wcscmp(argv[2], L"get_file_info") == 0 &&
        wcscmp(argv[3], L"--root") == 0 && wcscmp(argv[5], L"--path") == 0) {
        return run_snapshot_operation(pipe_name, RAYA_OPERATION_GET_FILE_INFO,
            argv[4], argv[6], NULL, NULL);
    }
    if (argc == 7 && wcscmp(argv[1], L"--operation") == 0 &&
        wcscmp(argv[2], L"create_read_snapshot") == 0 &&
        wcscmp(argv[3], L"--root") == 0 && wcscmp(argv[5], L"--path") == 0) {
        return run_snapshot_operation(pipe_name, RAYA_OPERATION_CREATE_READ_SNAPSHOT,
            argv[4], argv[6], NULL, NULL);
    }
    if (argc == 9 && wcscmp(argv[1], L"--operation") == 0 &&
        wcscmp(argv[2], L"read_snapshot_chunk") == 0 &&
        wcscmp(argv[3], L"--root") == 0 && wcscmp(argv[5], L"--offset") == 0 &&
        wcscmp(argv[7], L"--length") == 0) {
        return run_snapshot_operation(pipe_name, RAYA_OPERATION_READ_SNAPSHOT_CHUNK,
            argv[4], NULL, argv[6], argv[8]);
    }
    if (argc == 5 && wcscmp(argv[1], L"--operation") == 0 &&
        wcscmp(argv[2], L"close_read_snapshot") == 0 &&
        wcscmp(argv[3], L"--root") == 0) {
        return run_snapshot_operation(pipe_name, RAYA_OPERATION_CLOSE_READ_SNAPSHOT,
            argv[4], NULL, NULL, NULL);
    }
    fwprintf(stderr, L"USAGE_OR_PIPE_CONFIGURATION_ERROR\n");
    return 2;
}
