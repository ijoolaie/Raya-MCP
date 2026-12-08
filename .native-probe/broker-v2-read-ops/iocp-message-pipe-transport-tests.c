#define _WIN32_WINNT 0x0602
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <wchar.h>

#include "read-frame.h"

static unsigned passed;
static unsigned failed;

#define CHECK(label, expression) do { \
    if (expression) { printf("PASS %s\n", label); ++passed; } \
    else { printf("FAIL %s (error=%lu)\n", label, (unsigned long)GetLastError()); ++failed; } \
} while (0)

typedef struct iocp_operation {
    OVERLAPPED overlapped;
    uint8_t *buffer;
    DWORD length;
    DWORD transferred;
    DWORD error;
} iocp_operation;

typedef struct delayed_writer {
    HANDLE pipe;
    const uint8_t *buffer;
    DWORD length;
    DWORD delay_ms;
    BOOL success;
    DWORD error;
} delayed_writer;

static void operation_init(iocp_operation *operation, uint8_t *buffer, DWORD length)
{
    ZeroMemory(operation, sizeof(*operation));
    operation->buffer = buffer;
    operation->length = length;
}

static BOOL create_pipe_pair(HANDLE *server_out, HANDLE *client_out, unsigned suffix)
{
    wchar_t name[128];
    HANDLE server = INVALID_HANDLE_VALUE;
    HANDLE client = INVALID_HANDLE_VALUE;
    OVERLAPPED connect_operation;
    DWORD transferred = 0;
    DWORD error = ERROR_SUCCESS;
    DWORD mode = PIPE_READMODE_MESSAGE;
    BOOL connected = FALSE;

    ZeroMemory(&connect_operation, sizeof(connect_operation));
    (void)swprintf_s(name, 128, L"\\\\.\\pipe\\RayaIocpFrame-%lu-%u",
        (unsigned long)GetCurrentProcessId(), suffix);

    server = CreateNamedPipeW(name,
        PIPE_ACCESS_DUPLEX | FILE_FLAG_OVERLAPPED,
        PIPE_TYPE_MESSAGE | PIPE_READMODE_MESSAGE | PIPE_WAIT,
        1, 65536, 65536, 0, NULL);
    if (server == INVALID_HANDLE_VALUE)
        return FALSE;

    connect_operation.hEvent = CreateEventW(NULL, TRUE, FALSE, NULL);
    if (connect_operation.hEvent == NULL)
        goto fail;

    connected = ConnectNamedPipe(server, &connect_operation);
    if (!connected) {
        error = GetLastError();
        if (error != ERROR_IO_PENDING && error != ERROR_PIPE_CONNECTED)
            goto fail;
    }

    client = CreateFileW(name, GENERIC_READ | GENERIC_WRITE, 0, NULL,
        OPEN_EXISTING, FILE_FLAG_OVERLAPPED, NULL);
    if (client == INVALID_HANDLE_VALUE) {
        error = GetLastError();
        goto fail;
    }

    if (!SetNamedPipeHandleState(client, &mode, NULL, NULL)) {
        error = GetLastError();
        goto fail;
    }

    if (!connected && error == ERROR_IO_PENDING) {
        if (WaitForSingleObject(connect_operation.hEvent, 5000) != WAIT_OBJECT_0 ||
            !GetOverlappedResult(server, &connect_operation, &transferred, FALSE)) {
            error = GetLastError();
            goto fail;
        }
    }

    CloseHandle(connect_operation.hEvent);
    *server_out = server;
    *client_out = client;
    return TRUE;

fail:
    if (connect_operation.hEvent != NULL) {
        if (!connected && error == ERROR_IO_PENDING) {
            (void)CancelIoEx(server, &connect_operation);
            (void)WaitForSingleObject(connect_operation.hEvent, INFINITE);
            (void)GetOverlappedResult(server, &connect_operation, &transferred, FALSE);
        }
        CloseHandle(connect_operation.hEvent);
    }
    if (client != INVALID_HANDLE_VALUE)
        CloseHandle(client);
    if (server != INVALID_HANDLE_VALUE)
        CloseHandle(server);
    SetLastError(error != ERROR_SUCCESS ? error : ERROR_GEN_FAILURE);
    return FALSE;
}

static HANDLE create_port(void)
{
    return CreateIoCompletionPort(INVALID_HANDLE_VALUE, NULL, 0, 0);
}

static BOOL associate_handle(HANDLE port, HANDLE pipe, ULONG_PTR key)
{
    return CreateIoCompletionPort(pipe, port, key, 0) == port;
}

static BOOL start_read(HANDLE pipe, iocp_operation *operation)
{
    BOOL started = ReadFile(pipe, operation->buffer, operation->length,
        NULL, &operation->overlapped);
    if (started)
        return TRUE;
    return GetLastError() == ERROR_IO_PENDING;
}

static BOOL start_write(HANDLE pipe, iocp_operation *operation)
{
    BOOL started = WriteFile(pipe, operation->buffer, operation->length,
        NULL, &operation->overlapped);
    if (started)
        return TRUE;
    return GetLastError() == ERROR_IO_PENDING;
}

static BOOL dequeue(HANDLE port, DWORD timeout_ms, ULONG_PTR *key_out,
    iocp_operation **operation_out, DWORD *bytes_out, DWORD *error_out)
{
    LPOVERLAPPED overlapped = NULL;
    ULONG_PTR key = 0;
    DWORD bytes = 0;
    BOOL ok = GetQueuedCompletionStatus(port, &bytes, &key, &overlapped, timeout_ms);

    if (overlapped == NULL) {
        *error_out = ok ? ERROR_INVALID_DATA : GetLastError();
        return FALSE;
    }

    *key_out = key;
    *operation_out = (iocp_operation *)overlapped;
    *bytes_out = bytes;
    *error_out = ok ? ERROR_SUCCESS : GetLastError();
    return TRUE;
}

static BOOL collect_pair(HANDLE port,
    HANDLE first_pipe, iocp_operation *first, ULONG_PTR first_key,
    HANDLE second_pipe, iocp_operation *second, ULONG_PTR second_key,
    const raya_deadline *deadline, DWORD per_frame_timeout_ms)
{
    BOOL saw_first = FALSE;
    BOOL saw_second = FALSE;
    BOOL valid = TRUE;

    while (!saw_first || !saw_second) {
        ULONG_PTR key = 0;
        iocp_operation *operation = NULL;
        DWORD bytes = 0;
        DWORD error = ERROR_SUCCESS;

        DWORD budget_ms = raya_deadline_frame_budget_ms(
            deadline, GetTickCount64(), per_frame_timeout_ms);
        if (budget_ms == 0 ||
            !dequeue(port, budget_ms, &key, &operation, &bytes, &error)) {
            valid = FALSE;
            break;
        }

        operation->transferred = bytes;
        operation->error = error;
        if (operation == first) {
            if (saw_first || key != first_key)
                valid = FALSE;
            saw_first = TRUE;
        } else if (operation == second) {
            if (saw_second || key != second_key)
                valid = FALSE;
            saw_second = TRUE;
        } else {
            valid = FALSE;
            break;
        }
        if (error != ERROR_SUCCESS)
            valid = FALSE;
    }

    if (!valid || !saw_first || !saw_second) {
        if (!saw_first)
            (void)CancelIoEx(first_pipe, &first->overlapped);
        if (!saw_second)
            (void)CancelIoEx(second_pipe, &second->overlapped);

        /* The stack-owned operations stay alive until both terminal packets
           have been removed from the completion queue. */
        while (!saw_first || !saw_second) {
            ULONG_PTR key = 0;
            iocp_operation *operation = NULL;
            DWORD bytes = 0;
            DWORD error = ERROR_SUCCESS;
            if (!dequeue(port, INFINITE, &key, &operation, &bytes, &error))
                continue;
            operation->transferred = bytes;
            operation->error = error;
            if (operation == first && key == first_key)
                saw_first = TRUE;
            else if (operation == second && key == second_key)
                saw_second = TRUE;
        }
        SetLastError(ERROR_OPERATION_ABORTED);
        return FALSE;
    }

    if (first->error != ERROR_SUCCESS || second->error != ERROR_SUCCESS ||
        first->transferred != first->length ||
        second->transferred != second->length) {
        SetLastError(ERROR_WRITE_FAULT);
        return FALSE;
    }
    return TRUE;
}

static BOOL cancel_and_drain_many(HANDLE port, HANDLE *pipes,
    iocp_operation **operations, size_t count)
{
    BOOL completed[8] = { FALSE };
    size_t remaining = count;

    for (size_t i = 0; i < count; ++i)
        (void)CancelIoEx(pipes[i], &operations[i]->overlapped);

    while (remaining > 0) {
        ULONG_PTR key = 0;
        iocp_operation *operation = NULL;
        DWORD bytes = 0;
        DWORD error = ERROR_SUCCESS;
        BOOL found = FALSE;

        if (!dequeue(port, INFINITE, &key, &operation, &bytes, &error))
            continue;
        for (size_t i = 0; i < count; ++i) {
            if (operations[i] == operation && !completed[i]) {
                completed[i] = TRUE;
                --remaining;
                found = TRUE;
                break;
            }
        }
        if (!found)
            continue;
    }
    return TRUE;
}

static BOOL collect_many(HANDLE port, HANDLE *pipes,
    iocp_operation **operations, ULONG_PTR *keys, size_t count,
    const raya_deadline *deadline, DWORD per_operation_timeout_ms)
{
    BOOL completed[8] = { FALSE };
    size_t remaining = count;
    BOOL valid = count <= 8;

    if (!valid) {
        SetLastError(ERROR_INVALID_PARAMETER);
        return FALSE;
    }

    while (remaining > 0) {
        ULONG_PTR key = 0;
        iocp_operation *operation = NULL;
        DWORD bytes = 0;
        DWORD error = ERROR_SUCCESS;
        DWORD budget_ms = raya_deadline_frame_budget_ms(
            deadline, GetTickCount64(), per_operation_timeout_ms);
        BOOL found = FALSE;

        if (budget_ms == 0 ||
            !dequeue(port, budget_ms, &key, &operation, &bytes, &error)) {
            valid = FALSE;
            break;
        }

        for (size_t i = 0; i < count; ++i) {
            if (operations[i] == operation && !completed[i]) {
                completed[i] = TRUE;
                --remaining;
                found = TRUE;
                if (key != keys[i] || error != ERROR_SUCCESS ||
                    bytes != operation->length)
                    valid = FALSE;
                operation->transferred = bytes;
                operation->error = error;
                break;
            }
        }
        if (!found) {
            valid = FALSE;
            break;
        }
    }

    if (!valid || remaining > 0) {
        for (size_t i = 0; i < count; ++i) {
            if (!completed[i])
                (void)CancelIoEx(pipes[i], &operations[i]->overlapped);
        }
        while (remaining > 0) {
            ULONG_PTR key = 0;
            iocp_operation *operation = NULL;
            DWORD bytes = 0;
            DWORD error = ERROR_SUCCESS;
            BOOL found = FALSE;

            if (!dequeue(port, INFINITE, &key, &operation, &bytes, &error))
                continue;
            for (size_t i = 0; i < count; ++i) {
                if (operations[i] == operation && !completed[i]) {
                    completed[i] = TRUE;
                    --remaining;
                    found = TRUE;
                    operation->transferred = bytes;
                    operation->error = error;
                    break;
                }
            }
            if (!found)
                continue;
        }
        SetLastError(ERROR_OPERATION_ABORTED);
        return FALSE;
    }
    return TRUE;
}

static BOOL exchange_message(HANDLE port, HANDLE server, HANDLE client,
    const uint8_t *server_bytes, DWORD server_length,
    const uint8_t *client_bytes, DWORD client_length)
{
    uint8_t server_receive[256];
    uint8_t client_receive[256];
    iocp_operation server_write;
    iocp_operation client_read;
    iocp_operation client_write;
    iocp_operation server_read;
    raya_deadline deadline;

    if (server_length > sizeof(client_receive) ||
        client_length > sizeof(server_receive)) {
        SetLastError(ERROR_BUFFER_OVERFLOW);
        return FALSE;
    }

    if (!raya_deadline_init(&deadline, GetTickCount64(), 15000))
        return FALSE;
    ZeroMemory(server_receive, sizeof(server_receive));
    ZeroMemory(client_receive, sizeof(client_receive));
    operation_init(&server_write, (uint8_t *)server_bytes, server_length);
    operation_init(&client_read, client_receive, server_length);

    if (!start_write(server, &server_write))
        return FALSE;
    if (!start_read(client, &client_read)) {
        ULONG_PTR key = 0;
        iocp_operation *completed = NULL;
        DWORD bytes = 0;
        DWORD error = ERROR_SUCCESS;
        (void)CancelIoEx(server, &server_write.overlapped);
        if (!dequeue(port, INFINITE, &key, &completed, &bytes, &error) ||
            completed != &server_write || key != 1) {
            SetLastError(ERROR_INVALID_DATA);
        }
        return FALSE;
    }
    if (!collect_pair(port, server, &server_write, 1,
            client, &client_read, 2, &deadline, 3000))
        return FALSE;
    if (memcmp(client_receive, server_bytes, server_length) != 0) {
        SetLastError(ERROR_CRC);
        return FALSE;
    }

    operation_init(&client_write, (uint8_t *)client_bytes, client_length);
    operation_init(&server_read, server_receive, client_length);
    if (!start_write(client, &client_write))
        return FALSE;
    if (!start_read(server, &server_read)) {
        ULONG_PTR key = 0;
        iocp_operation *completed = NULL;
        DWORD bytes = 0;
        DWORD error = ERROR_SUCCESS;
        (void)CancelIoEx(client, &client_write.overlapped);
        if (!dequeue(port, INFINITE, &key, &completed, &bytes, &error) ||
            completed != &client_write || key != 2) {
            SetLastError(ERROR_INVALID_DATA);
        }
        return FALSE;
    }
    if (!collect_pair(port, client, &client_write, 2,
            server, &server_read, 1, &deadline, 3000))
        return FALSE;

    if (memcmp(server_receive, client_bytes, client_length) != 0) {
        SetLastError(ERROR_CRC);
        return FALSE;
    }
    return TRUE;
}

static DWORD WINAPI delayed_writer_thread(void *parameter)
{
    delayed_writer *writer = (delayed_writer *)parameter;
    OVERLAPPED operation;
    DWORD written = 0;
    BOOL started;
    ZeroMemory(&operation, sizeof(operation));
    operation.hEvent = CreateEventW(NULL, TRUE, FALSE, NULL);
    if (operation.hEvent == NULL) {
        writer->success = FALSE;
        writer->error = GetLastError();
        return 0;
    }
    Sleep(writer->delay_ms);
    started = WriteFile(writer->pipe, writer->buffer, writer->length,
        NULL, &operation);
    if (!started && GetLastError() == ERROR_IO_PENDING) {
        DWORD wait_result = WaitForSingleObject(operation.hEvent, 5000);
        if (wait_result == WAIT_OBJECT_0) {
            started = GetOverlappedResult(writer->pipe, &operation, &written, FALSE);
        } else {
            (void)CancelIoEx(writer->pipe, &operation);
            (void)WaitForSingleObject(operation.hEvent, INFINITE);
            started = GetOverlappedResult(writer->pipe, &operation, &written, FALSE);
        }
    } else if (started) {
        started = GetOverlappedResult(writer->pipe, &operation, &written, FALSE);
    }
    writer->success = started && written == writer->length;
    writer->error = writer->success ? ERROR_SUCCESS : GetLastError();
    CloseHandle(operation.hEvent);
    return 0;
}

static void test_full_duplex_iocp_exchange(void)
{
    HANDLE server = INVALID_HANDLE_VALUE;
    HANDLE client = INVALID_HANDLE_VALUE;
    HANDLE port = NULL;
    static const uint8_t header[] = "RESPONSE_HEADER:seq=1";
    static const uint8_t ack_header[] = "ACK:seq=1";
    static const uint8_t data[] = "DATA:0123456789abcdef";
    static const uint8_t ack_data[] = "ACK:seq=2";
    static const uint8_t end[] = "END:bytes=16";
    static const uint8_t ack_end[] = "ACK:seq=3";
    BOOL ok = FALSE;

    if (!create_pipe_pair(&server, &client, 101))
        goto done;
    port = create_port();
    if (port == NULL ||
        !associate_handle(port, server, 1) ||
        !associate_handle(port, client, 2))
        goto done;

    ok = exchange_message(port, server, client, header,
            (DWORD)(sizeof(header) - 1), ack_header,
            (DWORD)(sizeof(ack_header) - 1)) &&
        exchange_message(port, server, client, data,
            (DWORD)(sizeof(data) - 1), ack_data,
            (DWORD)(sizeof(ack_data) - 1)) &&
        exchange_message(port, server, client, end,
            (DWORD)(sizeof(end) - 1), ack_end,
            (DWORD)(sizeof(ack_end) - 1));

done:
    CHECK("IOCP full-duplex message exchange completes header, DATA and END with ACKs", ok);
    if (port != NULL)
        CloseHandle(port);
    if (client != INVALID_HANDLE_VALUE)
        CloseHandle(client);
    if (server != INVALID_HANDLE_VALUE)
        CloseHandle(server);
}

static BOOL transfer_response_with_iocp(
    uint32_t total_bytes, uint32_t chunk_size, unsigned suffix)
{
    uint8_t body[RAYA_MAX_RESPONSE_BYTES];
    uint8_t wire[RAYA_FRAME_WIRE_CAPACITY];
    uint8_t incoming[RAYA_FRAME_WIRE_CAPACITY];
    uint8_t ack_wire[RAYA_FRAME_HEADER_SIZE + 4u];
    HANDLE server = INVALID_HANDLE_VALUE;
    HANDLE client = INVALID_HANDLE_VALUE;
    HANDLE port = NULL;
    raya_response_tx tx;
    raya_response_rx rx;
    raya_deadline deadline;
    raya_frame_view outgoing;
    raya_frame_view received;
    raya_frame_view ack;
    raya_frame_view received_ack;
    uint32_t offset = 0;
    unsigned frames = 0;
    BOOL success = FALSE;

    if (total_bytes > RAYA_MAX_RESPONSE_BYTES ||
        chunk_size == 0 || chunk_size > RAYA_MAX_FRAME_PAYLOAD) {
        SetLastError(ERROR_INVALID_PARAMETER);
        return FALSE;
    }

    for (uint32_t i = 0; i < total_bytes; ++i)
        body[i] = (uint8_t)(i * 17u + 0x53u);

    if (!create_pipe_pair(&server, &client, suffix))
        goto done;
    port = create_port();
    if (port == NULL ||
        !associate_handle(port, server, 1) ||
        !associate_handle(port, client, 2) ||
        !raya_response_tx_init(&tx, total_bytes, chunk_size) ||
        !raya_deadline_init(&deadline, GetTickCount64(), 15000))
        goto done;
    raya_response_rx_init(&rx);

    while (!tx.complete) {
        iocp_operation server_write;
        iocp_operation client_read;
        iocp_operation client_write;
        iocp_operation server_read;
        size_t wire_length = 0;
        size_t ack_length = 0;
        uint32_t data_length = 0;
        const uint8_t *data = NULL;

        if (tx.header_sent && tx.sent_bytes < tx.total_bytes) {
            uint32_t remaining = tx.total_bytes - tx.sent_bytes;
            data_length = remaining < tx.chunk_size ? remaining : tx.chunk_size;
            data = body + offset;
        }

        if (!raya_response_tx_next(&tx, data, data_length, &outgoing) ||
            !raya_frame_encode(&outgoing, wire, sizeof(wire), &wire_length))
            goto done;

        operation_init(&server_write, wire, (DWORD)wire_length);
        operation_init(&client_read, incoming, (DWORD)wire_length);
        if (!start_write(server, &server_write))
            goto done;
        if (!start_read(client, &client_read)) {
            ULONG_PTR key = 0;
            iocp_operation *completed = NULL;
            DWORD bytes = 0;
            DWORD error = ERROR_SUCCESS;
            (void)CancelIoEx(server, &server_write.overlapped);
            if (!dequeue(port, INFINITE, &key, &completed, &bytes, &error) ||
                completed != &server_write || key != 1)
                SetLastError(ERROR_INVALID_DATA);
            goto done;
        }
        if (!collect_pair(port, server, &server_write, 1,
                client, &client_read, 2, &deadline, 3000))
            goto done;

        if (!raya_frame_decode(incoming, client_read.transferred, &received) ||
            !raya_response_rx_accept(&rx, &received))
            goto done;
        if (received.type == RAYA_FRAME_DATA) {
            if (received.payload_length != data_length ||
                memcmp(received.payload, body + offset, data_length) != 0) {
                SetLastError(ERROR_CRC);
                goto done;
            }
            offset += data_length;
        }

        if (!raya_response_rx_make_ack(&rx, &ack) ||
            !raya_frame_encode(&ack, ack_wire, sizeof(ack_wire), &ack_length))
            goto done;

        operation_init(&client_write, ack_wire, (DWORD)ack_length);
        operation_init(&server_read, incoming, (DWORD)ack_length);
        if (!start_write(client, &client_write))
            goto done;
        if (!start_read(server, &server_read)) {
            ULONG_PTR key = 0;
            iocp_operation *completed = NULL;
            DWORD bytes = 0;
            DWORD error = ERROR_SUCCESS;
            (void)CancelIoEx(client, &client_write.overlapped);
            if (!dequeue(port, INFINITE, &key, &completed, &bytes, &error) ||
                completed != &client_write || key != 2)
                SetLastError(ERROR_INVALID_DATA);
            goto done;
        }
        if (!collect_pair(port, client, &client_write, 2,
                server, &server_read, 1, &deadline, 3000))
            goto done;

        if (!raya_frame_decode(incoming, server_read.transferred, &received_ack) ||
            !raya_response_tx_accept_ack(&tx, &received_ack))
            goto done;

        ++frames;
    }

    success = rx.ended && rx.received_bytes == total_bytes &&
        offset == total_bytes && frames <= RAYA_MAX_DATA_FRAMES + 2u &&
        tx.complete && !tx.awaiting_ack;

done:
    if (port != NULL)
        CloseHandle(port);
    if (client != INVALID_HANDLE_VALUE)
        CloseHandle(client);
    if (server != INVALID_HANDLE_VALUE)
        CloseHandle(server);
    return success;
}

static void test_iocp_real_response_frame_protocol(void)
{
    CHECK("IOCP RYA2 RESPONSE_HEADER/END exchange and ACK for zero-byte body",
        transfer_response_with_iocp(0, RAYA_MAX_FRAME_PAYLOAD, 111));
    CHECK("IOCP RYA2 DATA/ACK sequencing for chunk-plus-one body",
        transfer_response_with_iocp(RAYA_MAX_FRAME_PAYLOAD + 1u,
            RAYA_MAX_FRAME_PAYLOAD, 112));
    CHECK("IOCP RYA2 full 256 KiB response with all DATA ACKs",
        transfer_response_with_iocp(RAYA_MAX_RESPONSE_BYTES,
            RAYA_MAX_FRAME_PAYLOAD, 113));
}

static void test_iocp_request_error_and_terminal_ack(void)
{
    HANDLE server = INVALID_HANDLE_VALUE;
    HANDLE client = INVALID_HANDLE_VALUE;
    HANDLE port = NULL;
    uint8_t request_payload[RAYA_MAX_FRAME_PAYLOAD];
    uint8_t error_payload[8];
    uint8_t ack_payload[4];
    uint8_t wire[RAYA_FRAME_WIRE_CAPACITY];
    uint8_t incoming[RAYA_FRAME_WIRE_CAPACITY];
    uint8_t ack_wire[RAYA_FRAME_HEADER_SIZE + 4u];
    size_t payload_length = 0;
    size_t wire_length = 0;
    size_t ack_length = 0;
    raya_request request;
    raya_request decoded_request;
    raya_error_info error_info;
    raya_error_info decoded_error;
    raya_frame_view request_frame;
    raya_frame_view received_frame;
    raya_frame_view error_frame;
    raya_frame_view ack_frame;
    raya_frame_view received_ack;
    raya_deadline deadline;
    iocp_operation client_write;
    iocp_operation server_read;
    iocp_operation server_write;
    iocp_operation client_read;
    iocp_operation client_ack_write;
    iocp_operation server_ack_read;
    BOOL request_ok = FALSE;
    BOOL error_ok = FALSE;
    BOOL ack_ok = FALSE;

    ZeroMemory(&request, sizeof(request));
    request.operation = RAYA_OPERATION_READ_FILE_CHUNK;
    (void)strcpy_s(request.root_id, sizeof(request.root_id), "root-1");
    (void)wcscpy_s(request.relative_path,
        sizeof(request.relative_path) / sizeof(request.relative_path[0]),
        L"reports\\today.txt");
    request.offset = 42;
    request.length = 128;

    if (!create_pipe_pair(&server, &client, 130))
        goto done;
    port = create_port();
    if (port == NULL ||
        !associate_handle(port, server, 1) ||
        !associate_handle(port, client, 2) ||
        !raya_deadline_init(&deadline, GetTickCount64(), 10000))
        goto done;

    if (!raya_request_encode_payload(&request, request_payload,
            sizeof(request_payload), &payload_length))
        goto done;
    request_frame.type = RAYA_FRAME_REQUEST;
    request_frame.sequence = 0;
    request_frame.payload = request_payload;
    request_frame.payload_length = (uint32_t)payload_length;
    if (!raya_frame_encode(&request_frame, wire, sizeof(wire), &wire_length))
        goto done;

    operation_init(&client_write, wire, (DWORD)wire_length);
    operation_init(&server_read, incoming, (DWORD)wire_length);
    if (!start_write(client, &client_write))
        goto done;
    if (!start_read(server, &server_read)) {
        ULONG_PTR key = 0;
        iocp_operation *completed = NULL;
        DWORD bytes = 0;
        DWORD completion_error = ERROR_SUCCESS;
        (void)CancelIoEx(client, &client_write.overlapped);
        (void)dequeue(port, INFINITE, &key, &completed, &bytes, &completion_error);
        goto done;
    }
    if (!collect_pair(port, client, &client_write, 2,
            server, &server_read, 1, &deadline, 3000))
        goto done;
    if (!raya_frame_decode(incoming, server_read.transferred, &received_frame) ||
        !raya_request_decode_frame(&received_frame, &decoded_request))
        goto done;
    request_ok = decoded_request.operation == request.operation &&
        strcmp(decoded_request.root_id, request.root_id) == 0 &&
        wcscmp(decoded_request.relative_path, request.relative_path) == 0 &&
        decoded_request.offset == request.offset &&
        decoded_request.length == request.length;

    error_info.code = RAYA_ERROR_ACCESS_DENIED;
    error_info.retryable = false;
    if (!raya_error_encode_payload(&error_info, error_payload))
        goto done;
    error_frame.type = RAYA_FRAME_ERROR;
    error_frame.sequence = 0;
    error_frame.payload = error_payload;
    error_frame.payload_length = sizeof(error_payload);
    if (!raya_frame_encode(&error_frame, wire, sizeof(wire), &wire_length))
        goto done;

    operation_init(&server_write, wire, (DWORD)wire_length);
    operation_init(&client_read, incoming, (DWORD)wire_length);
    if (!start_write(server, &server_write))
        goto done;
    if (!start_read(client, &client_read)) {
        ULONG_PTR key = 0;
        iocp_operation *completed = NULL;
        DWORD bytes = 0;
        DWORD completion_error = ERROR_SUCCESS;
        (void)CancelIoEx(server, &server_write.overlapped);
        (void)dequeue(port, INFINITE, &key, &completed, &bytes, &completion_error);
        goto done;
    }
    if (!collect_pair(port, server, &server_write, 1,
            client, &client_read, 2, &deadline, 3000))
        goto done;
    if (!raya_frame_decode(incoming, client_read.transferred, &received_frame) ||
        !raya_error_decode_frame(&received_frame, &decoded_error))
        goto done;
    error_ok = received_frame.type == RAYA_FRAME_ERROR &&
        received_frame.sequence == 0 &&
        decoded_error.code == error_info.code &&
        decoded_error.retryable == error_info.retryable;

    if (!raya_error_make_ack(&received_frame, ack_payload, &ack_frame) ||
        !raya_frame_encode(&ack_frame, ack_wire, sizeof(ack_wire), &ack_length))
        goto done;
    operation_init(&client_ack_write, ack_wire, (DWORD)ack_length);
    operation_init(&server_ack_read, incoming, (DWORD)ack_length);
    if (!start_write(client, &client_ack_write))
        goto done;
    if (!start_read(server, &server_ack_read)) {
        ULONG_PTR key = 0;
        iocp_operation *completed = NULL;
        DWORD bytes = 0;
        DWORD completion_error = ERROR_SUCCESS;
        (void)CancelIoEx(client, &client_ack_write.overlapped);
        (void)dequeue(port, INFINITE, &key, &completed, &bytes, &completion_error);
        goto done;
    }
    if (!collect_pair(port, client, &client_ack_write, 2,
            server, &server_ack_read, 1, &deadline, 3000))
        goto done;
    if (!raya_frame_decode(incoming, server_ack_read.transferred, &received_ack))
        goto done;
    ack_ok = received_ack.type == RAYA_FRAME_ACK &&
        received_ack.sequence == 0 &&
        received_ack.payload_length == sizeof(ack_payload) &&
        memcmp(received_ack.payload, ack_payload, sizeof(ack_payload)) == 0;

done:
    CHECK("IOCP REQUEST frame round-trips rootId, path, offset and length", request_ok);
    CHECK("IOCP terminal ERROR frame decodes code and retryable policy", error_ok);
    CHECK("IOCP ERROR acknowledgement returns matching terminal ACK", ack_ok);
    if (port != NULL)
        CloseHandle(port);
    if (client != INVALID_HANDLE_VALUE)
        CloseHandle(client);
    if (server != INVALID_HANDLE_VALUE)
        CloseHandle(server);
}

static void test_iocp_multiple_clients_share_completion_port(void)
{
    enum { CLIENT_COUNT = 4, OPERATION_COUNT = CLIENT_COUNT * 2 };
    HANDLE servers[CLIENT_COUNT];
    HANDLE clients[CLIENT_COUNT];
    HANDLE port = NULL;
    uint8_t server_payloads[CLIENT_COUNT][64];
    uint8_t client_payloads[CLIENT_COUNT][64];
    uint8_t received_client[CLIENT_COUNT][64];
    uint8_t received_server[CLIENT_COUNT][64];
    iocp_operation operations[OPERATION_COUNT];
    iocp_operation *operation_ptrs[OPERATION_COUNT];
    HANDLE operation_pipes[OPERATION_COUNT];
    ULONG_PTR keys[OPERATION_COUNT];
    raya_deadline deadline;
    size_t started = 0;
    BOOL success = FALSE;

    for (size_t i = 0; i < CLIENT_COUNT; ++i) {
        servers[i] = INVALID_HANDLE_VALUE;
        clients[i] = INVALID_HANDLE_VALUE;
        (void)sprintf_s((char *)server_payloads[i], sizeof(server_payloads[i]),
            "RESPONSE_HEADER:client=%u", (unsigned)i);
        (void)sprintf_s((char *)client_payloads[i], sizeof(client_payloads[i]),
            "ACK:client=%u", (unsigned)i);
    }

    for (size_t i = 0; i < CLIENT_COUNT; ++i) {
        if (!create_pipe_pair(&servers[i], &clients[i], (unsigned)(120 + i)))
            goto done;
    }
    port = create_port();
    if (port == NULL)
        goto done;
    for (size_t i = 0; i < CLIENT_COUNT; ++i) {
        if (!associate_handle(port, servers[i], (ULONG_PTR)(100 + i * 2)) ||
            !associate_handle(port, clients[i], (ULONG_PTR)(101 + i * 2)))
            goto done;
    }
    if (!raya_deadline_init(&deadline, GetTickCount64(), 10000))
        goto done;

    for (size_t i = 0; i < CLIENT_COUNT; ++i) {
        DWORD server_length = (DWORD)strlen((const char *)server_payloads[i]);
        operation_init(&operations[i * 2], server_payloads[i], server_length);
        operation_init(&operations[i * 2 + 1], received_client[i], server_length);
        operation_ptrs[i * 2] = &operations[i * 2];
        operation_pipes[i * 2] = servers[i];
        keys[i * 2] = (ULONG_PTR)(100 + i * 2);
        operation_ptrs[i * 2 + 1] = &operations[i * 2 + 1];
        operation_pipes[i * 2 + 1] = clients[i];
        keys[i * 2 + 1] = (ULONG_PTR)(101 + i * 2);

        if (!start_write(servers[i], &operations[i * 2]))
            goto cancel_pending;
        ++started;
        if (!start_read(clients[i], &operations[i * 2 + 1]))
            goto cancel_pending;
        ++started;
    }

    if (!collect_many(port, operation_pipes, operation_ptrs, keys,
            OPERATION_COUNT, &deadline, 3000))
        goto done;
    started = 0;

    for (size_t i = 0; i < CLIENT_COUNT; ++i) {
        DWORD server_length = (DWORD)strlen((const char *)server_payloads[i]);
        if (memcmp(received_client[i], server_payloads[i], server_length) != 0) {
            SetLastError(ERROR_CRC);
            goto done;
        }
    }

    for (size_t i = 0; i < CLIENT_COUNT; ++i) {
        DWORD ack_length = (DWORD)strlen((const char *)client_payloads[i]);
        operation_init(&operations[i * 2], client_payloads[i], ack_length);
        operation_init(&operations[i * 2 + 1], received_server[i], ack_length);
        operation_ptrs[i * 2] = &operations[i * 2];
        operation_pipes[i * 2] = clients[i];
        keys[i * 2] = (ULONG_PTR)(101 + i * 2);
        operation_ptrs[i * 2 + 1] = &operations[i * 2 + 1];
        operation_pipes[i * 2 + 1] = servers[i];
        keys[i * 2 + 1] = (ULONG_PTR)(100 + i * 2);

        if (!start_write(clients[i], &operations[i * 2]))
            goto cancel_pending;
        ++started;
        if (!start_read(servers[i], &operations[i * 2 + 1]))
            goto cancel_pending;
        ++started;
    }

    if (!collect_many(port, operation_pipes, operation_ptrs, keys,
            OPERATION_COUNT, &deadline, 3000))
        goto done;
    started = 0;

    for (size_t i = 0; i < CLIENT_COUNT; ++i) {
        DWORD ack_length = (DWORD)strlen((const char *)client_payloads[i]);
        if (memcmp(received_server[i], client_payloads[i], ack_length) != 0) {
            SetLastError(ERROR_CRC);
            goto done;
        }
    }
    success = TRUE;
    goto done;

cancel_pending:
    if (started > 0) {
        (void)cancel_and_drain_many(port, operation_pipes, operation_ptrs, started);
        started = 0;
    }

done:
    CHECK("four independent clients complete concurrent IOCP response and ACK operations",
        success);
    if (port != NULL)
        CloseHandle(port);
    for (size_t i = 0; i < CLIENT_COUNT; ++i) {
        if (clients[i] != INVALID_HANDLE_VALUE)
            CloseHandle(clients[i]);
        if (servers[i] != INVALID_HANDLE_VALUE)
            CloseHandle(servers[i]);
    }
}

static void test_timeout_then_cancel_and_drain(void)
{
    HANDLE server = INVALID_HANDLE_VALUE;
    HANDLE client = INVALID_HANDLE_VALUE;
    HANDLE port = NULL;
    uint8_t buffer[64];
    iocp_operation read_operation;
    ULONG_PTR key = 0;
    iocp_operation *completed = NULL;
    DWORD bytes = 0;
    DWORD error = ERROR_SUCCESS;
    BOOL timed_out = FALSE;
    BOOL cancelled = FALSE;

    if (!create_pipe_pair(&server, &client, 102))
        goto done;
    port = create_port();
    if (port == NULL || !associate_handle(port, server, 1))
        goto done;

    operation_init(&read_operation, buffer, sizeof(buffer));
    if (!start_read(server, &read_operation))
        goto done;

    timed_out = !dequeue(port, 60, &key, &completed, &bytes, &error) &&
        error == WAIT_TIMEOUT;
    if (!CancelIoEx(server, &read_operation.overlapped) &&
        GetLastError() != ERROR_NOT_FOUND)
        goto done;

    if (!dequeue(port, 5000, &key, &completed, &bytes, &error))
        goto done;
    cancelled = completed == &read_operation && key == 1 &&
        error == ERROR_OPERATION_ABORTED;

done:
    CHECK("IOCP wait deadline expires without fabricating a completion", timed_out);
    CHECK("IOCP cancellation produces one drained terminal completion", cancelled);
    if (port != NULL)
        CloseHandle(port);
    if (client != INVALID_HANDLE_VALUE)
        CloseHandle(client);
    if (server != INVALID_HANDLE_VALUE)
        CloseHandle(server);
}

static void test_cancel_completion_race(void)
{
    HANDLE server = INVALID_HANDLE_VALUE;
    HANDLE client = INVALID_HANDLE_VALUE;
    HANDLE port = NULL;
    HANDLE writer_thread = NULL;
    uint8_t read_buffer[64];
    static const uint8_t payload[] = "race-payload";
    iocp_operation read_operation;
    delayed_writer writer;
    ULONG_PTR key = 0;
    iocp_operation *completed = NULL;
    DWORD bytes = 0;
    DWORD error = ERROR_SUCCESS;
    BOOL terminal = FALSE;
    BOOL writer_ok = FALSE;

    ZeroMemory(&writer, sizeof(writer));
    if (!create_pipe_pair(&server, &client, 103))
        goto done;
    port = create_port();
    if (port == NULL || !associate_handle(port, server, 1))
        goto done;

    writer.pipe = client;
    writer.buffer = payload;
    writer.length = (DWORD)(sizeof(payload) - 1);
    writer.delay_ms = 25;
    operation_init(&read_operation, read_buffer, sizeof(read_buffer));
    if (!start_read(server, &read_operation))
        goto done;

    writer_thread = CreateThread(NULL, 0, delayed_writer_thread, &writer, 0, NULL);
    if (writer_thread == NULL)
        goto done;
    Sleep(25);
    (void)CancelIoEx(server, &read_operation.overlapped);

    if (!dequeue(port, 5000, &key, &completed, &bytes, &error))
        goto done;
    terminal = completed == &read_operation && key == 1 &&
        ((error == ERROR_SUCCESS && bytes == writer.length &&
          memcmp(read_buffer, payload, writer.length) == 0) ||
         error == ERROR_OPERATION_ABORTED);

    (void)WaitForSingleObject(writer_thread, 5000);
    writer_ok = writer.success;

done:
    CHECK("IOCP cancel-versus-arrival race yields one valid terminal result", terminal);
    CHECK("peer writer terminates during IOCP cancellation race", writer_ok);
    if (writer_thread != NULL)
        CloseHandle(writer_thread);
    if (port != NULL)
        CloseHandle(port);
    if (client != INVALID_HANDLE_VALUE)
        CloseHandle(client);
    if (server != INVALID_HANDLE_VALUE)
        CloseHandle(server);
}

static void test_shutdown_after_drain(void)
{
    HANDLE server = INVALID_HANDLE_VALUE;
    HANDLE client = INVALID_HANDLE_VALUE;
    HANDLE port = NULL;
    uint8_t buffer[32];
    iocp_operation pending;
    ULONG_PTR key = 0;
    iocp_operation *completed = NULL;
    DWORD bytes = 0;
    DWORD error = ERROR_SUCCESS;
    BOOL drained = FALSE;
    BOOL closed = FALSE;

    if (!create_pipe_pair(&server, &client, 104))
        goto done;
    port = create_port();
    if (port == NULL || !associate_handle(port, server, 1))
        goto done;

    operation_init(&pending, buffer, sizeof(buffer));
    if (!start_read(server, &pending))
        goto done;
    (void)CancelIoEx(server, &pending.overlapped);
    if (!dequeue(port, 5000, &key, &completed, &bytes, &error))
        goto done;

    drained = completed == &pending && key == 1 &&
        error == ERROR_OPERATION_ABORTED;
    if (!drained)
        goto done;

    closed = CloseHandle(port) != 0;
    port = NULL;

done:
    CHECK("IOCP shutdown waits for outstanding operation to drain", drained);
    CHECK("IOCP completion port closes after operation drain", closed);
    if (port != NULL)
        CloseHandle(port);
    if (client != INVALID_HANDLE_VALUE)
        CloseHandle(client);
    if (server != INVALID_HANDLE_VALUE)
        CloseHandle(server);
}

int main(void)
{
    test_full_duplex_iocp_exchange();
    test_iocp_real_response_frame_protocol();
    test_iocp_request_error_and_terminal_ack();
    test_iocp_multiple_clients_share_completion_port();
    test_timeout_then_cancel_and_drain();
    test_cancel_completion_race();
    test_shutdown_after_drain();

    printf("IOCP assertions: %u passed, %u failed\n", passed, failed);
    return failed == 0 ? 0 : 1;
}
