#define UNICODE
#define _UNICODE
#include "snapshot-manager.h"

#include <sddl.h>
#include <aclapi.h>
#include <stdio.h>
#include <string.h>

static int failures = 0;
static void check(BOOL condition, const char *name) {
    if (condition) printf("PASS %s\n", name);
    else { printf("FAIL %s error=%lu\n", name, (unsigned long)GetLastError()); ++failures; }
}
static BOOL current_sid(PSID *sid) {
    HANDLE token = NULL;
    DWORD needed = 0;
    TOKEN_USER *user = NULL;
    BOOL ok = FALSE;
    if (!OpenProcessToken(GetCurrentProcess(), TOKEN_QUERY, &token)) goto done;
    (void)GetTokenInformation(token, TokenUser, NULL, 0, &needed);
    if (GetLastError() != ERROR_INSUFFICIENT_BUFFER || needed == 0) goto done;
    user = (TOKEN_USER *)HeapAlloc(GetProcessHeap(), 0, needed);
    if (user == NULL || !GetTokenInformation(token, TokenUser, user, needed, &needed))
        goto done;
    *sid = HeapAlloc(GetProcessHeap(), 0, GetLengthSid(user->User.Sid));
    if (*sid == NULL || !CopySid(GetLengthSid(user->User.Sid), *sid, user->User.Sid))
        goto done;
    ok = TRUE;
done:
    if (!ok && *sid != NULL) { HeapFree(GetProcessHeap(), 0, *sid); *sid = NULL; }
    if (user) HeapFree(GetProcessHeap(), 0, user);
    if (token) CloseHandle(token);
    return ok;
}
static BOOL write_bytes(const wchar_t *path, const BYTE *data, DWORD length) {
    HANDLE h = CreateFileW(path, GENERIC_WRITE, FILE_SHARE_READ, NULL,
        CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL);
    DWORD written = 0;
    BOOL ok = h != INVALID_HANDLE_VALUE &&
        WriteFile(h, data, length, &written, NULL) && written == length;
    if (h != INVALID_HANDLE_VALUE) CloseHandle(h);
    return ok;
}
static HANDLE open_source(const wchar_t *path) {
    return CreateFileW(path, GENERIC_READ, FILE_SHARE_READ, NULL,
        OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, NULL);
}
static BOOL create_one(RAYA_READ_SNAPSHOT_MANAGER *manager, const wchar_t *path,
    PSID sid, DWORD session, BYTE token[32], ULONGLONG *size) {
    HANDLE source = open_source(path);
    BOOL ok = source != INVALID_HANDLE_VALUE &&
        raya_snapshot_create(manager, source, sid, session, "fixture", token, size);
    if (source != INVALID_HANDLE_VALUE) CloseHandle(source);
    return ok;
}
static BOOL count_extra_entries(const wchar_t *directory, DWORD *count) {
    wchar_t pattern[MAX_PATH];
    WIN32_FIND_DATAW data;
    HANDLE find;
    *count = 0;
    if (_snwprintf_s(pattern, MAX_PATH, _TRUNCATE, L"%ls\\*", directory) < 0)
        return FALSE;
    find = FindFirstFileW(pattern, &data);
    if (find == INVALID_HANDLE_VALUE) return FALSE;
    do {
        if (wcscmp(data.cFileName, L".") != 0 &&
            wcscmp(data.cFileName, L"..") != 0 &&
            wcscmp(data.cFileName, L"payload.bin") != 0) ++*count;
    } while (FindNextFileW(find, &data));
    FindClose(find);
    return TRUE;
}
typedef struct RACE_CONTEXT {
    RAYA_READ_SNAPSHOT_MANAGER *manager;
    HANDLE gate;
    PSID sid;
    BYTE token[32];
    BOOL result;
    DWORD error;
    DWORD bytes_read;
    BYTE output[1024];
} RACE_CONTEXT;

typedef struct SHUTDOWN_CONTEXT {
    RAYA_READ_SNAPSHOT_MANAGER *manager;
    HANDLE gate;
    BOOL result;
    DWORD error;
} SHUTDOWN_CONTEXT;

static DWORD WINAPI race_read_thread(void *parameter) {
    RACE_CONTEXT *context = (RACE_CONTEXT *)parameter;
    ULONGLONG total = 0;
    (void)WaitForSingleObject(context->gate, INFINITE);
    context->result = raya_snapshot_read(context->manager, context->token,
        context->sid, 55, "fixture", 0, sizeof(context->output),
        context->output, sizeof(context->output), &context->bytes_read, &total);
    context->error = context->result ? ERROR_SUCCESS : GetLastError();
    return 0;
}
static DWORD WINAPI race_close_thread(void *parameter) {
    RACE_CONTEXT *context = (RACE_CONTEXT *)parameter;
    (void)WaitForSingleObject(context->gate, INFINITE);
    context->result = raya_snapshot_close(context->manager, context->token,
        context->sid, 55, "fixture");
    context->error = context->result ? ERROR_SUCCESS : GetLastError();
    return 0;
}

static DWORD WINAPI race_shutdown_thread(void *parameter) {
    SHUTDOWN_CONTEXT *context = (SHUTDOWN_CONTEXT *)parameter;
    (void)WaitForSingleObject(context->gate, INFINITE);
    context->result = raya_snapshot_manager_shutdown(context->manager);
    context->error = context->result ? ERROR_SUCCESS : GetLastError();
    return 0;
}

static BOOL protected_acl(const wchar_t *path, PSID service_sid) {
    PSID owner = NULL, system_sid = NULL;
    PACL dacl = NULL;
    PSECURITY_DESCRIPTOR descriptor = NULL;
    SECURITY_DESCRIPTOR_CONTROL control = 0;
    DWORD revision = 0;
    SID_IDENTIFIER_AUTHORITY nt_authority = SECURITY_NT_AUTHORITY;
    BOOL seen_system = FALSE, seen_service = FALSE;
    BOOL ok = FALSE;
    if (GetNamedSecurityInfoW((LPWSTR)path, SE_FILE_OBJECT,
            OWNER_SECURITY_INFORMATION | DACL_SECURITY_INFORMATION,
            &owner, NULL, &dacl, NULL, &descriptor) != ERROR_SUCCESS ||
        !GetSecurityDescriptorControl(descriptor, &control, &revision) ||
        !(control & SE_DACL_PROTECTED) || owner == NULL || !EqualSid(owner, service_sid) ||
        dacl == NULL || dacl->AceCount != 2 ||
        !AllocateAndInitializeSid(&nt_authority, 1, SECURITY_LOCAL_SYSTEM_RID,
            0,0,0,0,0,0,0, &system_sid))
        goto done;
    for (DWORD i = 0; i < dacl->AceCount; ++i) {
        void *raw = NULL;
        if (!GetAce(dacl, i, &raw)) goto done;
        ACE_HEADER *header = (ACE_HEADER *)raw;
        if (header->AceType != ACCESS_ALLOWED_ACE_TYPE) goto done;
        ACCESS_ALLOWED_ACE *ace = (ACCESS_ALLOWED_ACE *)raw;
        PSID sid = (PSID)&ace->SidStart;
        if (ace->Mask != FILE_ALL_ACCESS) goto done;
        if (EqualSid(sid, system_sid)) seen_system = TRUE;
        else if (EqualSid(sid, service_sid)) seen_service = TRUE;
        else goto done;
    }
    ok = seen_system && seen_service;
done:
    if (system_sid) FreeSid(system_sid);
    if (descriptor) LocalFree(descriptor);
    return ok;
}
static BOOL find_pattern(const wchar_t *directory, const wchar_t *leaf_pattern,
    wchar_t output[MAX_PATH]) {
    wchar_t pattern[MAX_PATH];
    WIN32_FIND_DATAW data;
    HANDLE find;
    if (_snwprintf_s(pattern, MAX_PATH, _TRUNCATE,
            L"%ls\\%ls", directory, leaf_pattern) < 0) return FALSE;
    find = FindFirstFileW(pattern, &data);
    if (find == INVALID_HANDLE_VALUE) return FALSE;
    BOOL found = TRUE;
    if (found && _snwprintf_s(output, MAX_PATH, _TRUNCATE,
            L"%ls\\%ls", directory, data.cFileName) < 0) found = FALSE;
    FindClose(find);
    return found;
}

int wmain(void) {
    wchar_t temp[MAX_PATH] = {0}, parent[MAX_PATH] = {0}, source_path[MAX_PATH] = {0};
    HANDLE parent_handle = INVALID_HANDLE_VALUE, source = INVALID_HANDLE_VALUE;
    RAYA_READ_SNAPSHOT_MANAGER manager;
    PSID client = NULL, foreign = NULL;
    PSID identities[4] = { NULL, NULL, NULL, NULL };
    BYTE *original = NULL, *mutated = NULL, *received = NULL;
    BYTE token[32], tokens[8][32];
    ULONGLONG total = 0, sizes[8];
    DWORD read_count = 0, extras = 0;
    BOOL manager_ready = FALSE;
    ZeroMemory(&manager, sizeof(manager));
    ZeroMemory(tokens, sizeof(tokens));
    ZeroMemory(sizes, sizeof(sizes));

    if (!GetTempPathW(MAX_PATH, temp) ||
        !GetTempFileNameW(temp, L"rsm", 0, parent)) goto setup_fail;
    DeleteFileW(parent);
    if (!CreateDirectoryW(parent, NULL) ||
        _snwprintf_s(source_path, MAX_PATH, _TRUNCATE, L"%ls\\payload.bin", parent) < 0)
        goto setup_fail;
    parent_handle = CreateFileW(parent, FILE_LIST_DIRECTORY | FILE_ADD_FILE |
        FILE_TRAVERSE | FILE_READ_ATTRIBUTES | READ_CONTROL | DELETE,
        FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, NULL,
        OPEN_EXISTING, FILE_FLAG_BACKUP_SEMANTICS | FILE_FLAG_OPEN_REPARSE_POINT, NULL);
    if (parent_handle == INVALID_HANDLE_VALUE || !current_sid(&client) ||
        !ConvertStringSidToSidW(L"S-1-5-21-111-222-333-444", &foreign))
        goto setup_fail;

    original = (BYTE *)HeapAlloc(GetProcessHeap(), 0, 220000);
    mutated = (BYTE *)HeapAlloc(GetProcessHeap(), 0, 220000);
    received = (BYTE *)HeapAlloc(GetProcessHeap(), 0, 220000);
    if (!original || !mutated || !received) goto setup_fail;
    for (DWORD i = 0; i < 220000; ++i) {
        original[i] = (BYTE)((i * 37u + 11u) & 0xffu);
        mutated[i] = 0x5a;
    }
    check(write_bytes(source_path, original, 220000), "create deterministic source fixture");
    check(raya_snapshot_manager_init(&manager, parent_handle, client),
        "initialize manager with private service-owned directory");
    manager_ready = manager.initialized;
    if (!manager_ready) goto cleanup;

    source = open_source(source_path);
    check(source != INVALID_HANDLE_VALUE, "open source with restrictive read sharing");
    check(raya_snapshot_create(&manager, source, client, 7, "fixture",
        token, &total), "create immutable snapshot");
    check(total == 220000, "snapshot reports exact source size");
    wchar_t private_dir[MAX_PATH] = {0}, private_file[MAX_PATH] = {0};
    check(find_pattern(parent, L"read-snapshots-*", private_dir) &&
        protected_acl(private_dir, client),
        "private snapshot directory has protected service-only DACL");
    check(!find_pattern(private_dir, L"snapshot-*.bin", private_file),
        "delete-on-close snapshot backing object is not externally addressable by path");
    if (source != INVALID_HANDLE_VALUE) { CloseHandle(source); source = INVALID_HANDLE_VALUE; }

    check(write_bytes(source_path, mutated, 220000),
        "mutate original file in place with same byte length after capture");
    BOOL all_original = TRUE;
    ULONGLONG offset = 0;
    while (offset < total) {
        DWORD got = 0;
        DWORD request = 32768;
        if (!raya_snapshot_read(&manager, token, client, 7, "fixture",
            offset, request, received + offset, (DWORD)(220000 - offset),
            &got, &sizes[0]) || got == 0) {
            all_original = FALSE;
            break;
        }
        offset += got;
    }
    check(all_original && memcmp(received, original, 220000) == 0,
        "multiple chunks remain byte-identical after same-size source mutation");
    check(memcmp(received, mutated, 220000) != 0,
        "snapshot does not expose mutated source bytes");

    check(raya_snapshot_read(&manager, token, client, 7, "fixture",
        total, 1024, received, 1024, &read_count, &sizes[0]) &&
        read_count == 0 && sizes[0] == total,
        "offset equal to EOF returns empty completed chunk");
    check(!raya_snapshot_read(&manager, token, client, 7, "fixture",
        total + 1, 1024, received, 1024, &read_count, &sizes[0]),
        "offset beyond EOF rejected");
    check(!raya_snapshot_read(&manager, token, foreign, 7, "fixture",
        0, 1024, received, 1024, &read_count, &sizes[0]),
        "foreign SID cannot read token");
    BYTE unknown_token[32] = {0};
    check(!raya_snapshot_read(&manager, unknown_token, client, 7, "fixture",
        0, 1024, received, 1024, &read_count, &sizes[0]) &&
        GetLastError() == ERROR_ACCESS_DENIED,
        "unknown token returns non-disclosing access denied");
    check(!raya_snapshot_read(&manager, token, client, 8, "fixture",
        0, 1024, received, 1024, &read_count, &sizes[0]),
        "different logon session cannot read token");
    check(!raya_snapshot_read(&manager, token, client, 7, "other-root",
        0, 1024, received, 1024, &read_count, &sizes[0]),
        "different root identity cannot read token");
    check(!raya_snapshot_close(&manager, token, foreign, 7, "fixture"),
        "foreign SID cannot close token");
    check(raya_snapshot_close(&manager, token, client, 7, "fixture"),
        "authorized close releases snapshot");
    check(!raya_snapshot_read(&manager, token, client, 7, "fixture",
        0, 1024, received, 1024, &read_count, &sizes[0]),
        "closed token is no longer usable");

    {
        static const BYTE zero_token[32] = {0};
        BYTE failed_token[32];
        ULONGLONG failed_size = 999;
        DWORD failure_error = ERROR_SUCCESS;
        BOOL failed;
        ZeroMemory(failed_token, sizeof(failed_token));
        memset(failed_token, 0xa5, sizeof(failed_token));
        source = open_source(source_path);
        raya_snapshot_test_fail_next(RAYA_SNAPSHOT_TEST_FAIL_AFTER_PRIVATE_CREATE);
        failed = source != INVALID_HANDLE_VALUE && !raya_snapshot_create(&manager,
            source, client, 71, "fixture", failed_token, &failed_size);
        failure_error = GetLastError();
        if (source != INVALID_HANDLE_VALUE) { CloseHandle(source); source = INVALID_HANDLE_VALUE; }
        check(failed && failure_error == ERROR_WRITE_FAULT && failed_size == 0 &&
            memcmp(failed_token, zero_token, sizeof(failed_token)) == 0,
            "injected failure after private-file acquisition publishes no token and clears outputs");
        check(raya_snapshot_test_active_count(&manager) == 0,
            "private-file acquisition failure leaves no active snapshot entry");

        memset(failed_token, 0xa5, sizeof(failed_token));
        failed_size = 999;
        source = open_source(source_path);
        raya_snapshot_test_fail_next(RAYA_SNAPSHOT_TEST_FAIL_DURING_COPY);
        failed = source != INVALID_HANDLE_VALUE && !raya_snapshot_create(&manager,
            source, client, 72, "fixture", failed_token, &failed_size);
        failure_error = GetLastError();
        if (source != INVALID_HANDLE_VALUE) { CloseHandle(source); source = INVALID_HANDLE_VALUE; }
        check(failed && failure_error == ERROR_WRITE_FAULT && failed_size == 0 &&
            memcmp(failed_token, zero_token, sizeof(failed_token)) == 0,
            "injected mid-copy failure publishes no partial snapshot token");
        check(raya_snapshot_test_active_count(&manager) == 0,
            "mid-copy failure leaves no active partial snapshot entry");

        BYTE recovery_token[32];
        ULONGLONG recovery_size = 0;
        check(create_one(&manager, source_path, client, 73, recovery_token, &recovery_size) &&
            raya_snapshot_close(&manager, recovery_token, client, 73, "fixture"),
            "failed snapshot creations release quota and permit a subsequent create/close");
    }

    {
        BYTE read_token[32];
        ULONGLONG read_size = 0;
        BOOL injected_read_failed;
        DWORD failure_error;
        check(create_one(&manager, source_path, client, 74, read_token, &read_size),
            "create snapshot for injected read failure");
        raya_snapshot_test_fail_next(RAYA_SNAPSHOT_TEST_FAIL_READ_BEFORE_IO);
        read_count = 999;
        injected_read_failed = !raya_snapshot_read(&manager, read_token, client, 74,
            "fixture", 0, 1024, received, 1024, &read_count, &sizes[0]);
        failure_error = GetLastError();
        check(injected_read_failed && failure_error == ERROR_READ_FAULT && read_count == 0,
            "injected chunk-read failure reports no bytes and preserves snapshot ownership");
        check(raya_snapshot_read(&manager, read_token, client, 74, "fixture",
            0, 1024, received, 1024, &read_count, &sizes[0]) &&
            read_count == 1024 && memcmp(received, mutated, 1024) == 0,
            "snapshot remains readable after one failed chunk read");
        check(raya_snapshot_close(&manager, read_token, client, 74, "fixture"),
            "close snapshot after injected read failure");
    }

    {
        BYTE close_retry_token[32];
        ULONGLONG close_retry_size = 0;
        DWORD close_error = ERROR_SUCCESS;
        BOOL first_close_failed;
        check(create_one(&manager, source_path, client, 75,
            close_retry_token, &close_retry_size), "create snapshot for close-failure retry");
        raya_snapshot_test_fail_next(RAYA_SNAPSHOT_TEST_FAIL_CLOSE_ENTRY);
        first_close_failed = !raya_snapshot_close(&manager, close_retry_token,
            client, 75, "fixture");
        close_error = GetLastError();
        check(first_close_failed && close_error == ERROR_BUSY &&
            raya_snapshot_test_active_count(&manager) == 1,
            "failed close retains retired snapshot entry and its resource slot");
        check(raya_snapshot_close(&manager, close_retry_token, client, 75, "fixture") &&
            raya_snapshot_test_active_count(&manager) == 0,
            "authorized close retry releases the retained snapshot entry");

        check(create_one(&manager, source_path, client, 76,
            close_retry_token, &close_retry_size), "create snapshot for retired-read reaper check");
        raya_snapshot_test_fail_next(RAYA_SNAPSHOT_TEST_FAIL_CLOSE_ENTRY);
        check(!raya_snapshot_close(&manager, close_retry_token, client, 76, "fixture") &&
            raya_snapshot_test_active_count(&manager) == 1,
            "second injected close failure retains one retired entry");
        check(!raya_snapshot_read(&manager, close_retry_token, client, 76,
            "fixture", 0, 1024, received, 1024, &read_count, &sizes[0]) &&
            GetLastError() == ERROR_ACCESS_DENIED &&
            raya_snapshot_test_active_count(&manager) == 0,
            "read of retired token is denied and opportunistic reaper retries cleanup");
    }
    BYTE detached_token[32];
    ULONGLONG detached_size = 0;
    wchar_t renamed_path[MAX_PATH];
    _snwprintf_s(renamed_path, MAX_PATH, _TRUNCATE,
        L"%ls\\renamed-payload.bin", parent);
    check(create_one(&manager, source_path, client, 9,
        detached_token, &detached_size), "create snapshot before source rename/delete");
    BOOL renamed = MoveFileExW(source_path, renamed_path, MOVEFILE_WRITE_THROUGH);
    check(renamed, "rename original source after snapshot publication");
    BOOL deleted = renamed && DeleteFileW(renamed_path);
    check(deleted, "delete renamed original source after snapshot publication");
    check(deleted && raya_snapshot_read(&manager, detached_token, client, 9,
        "fixture", 0, 1024, received, 1024, &read_count, &sizes[0]) &&
        read_count == 1024 && memcmp(received, mutated, 1024) == 0,
        "snapshot remains readable after original path is renamed and deleted");
    check(raya_snapshot_close(&manager, detached_token, client, 9, "fixture"),
        "close detached snapshot after source deletion");
    check(write_bytes(source_path, mutated, 220000),
        "restore source fixture for quota and resource tests");


    /* Two snapshots per SID across sessions; eight total across four SIDs. */
    identities[0] = client;
    if (!ConvertStringSidToSidW(L"S-1-5-21-111-222-333-445", &identities[1]) ||
        !ConvertStringSidToSidW(L"S-1-5-21-111-222-333-446", &identities[2]) ||
        !ConvertStringSidToSidW(L"S-1-5-21-111-222-333-447", &identities[3]))
        goto cleanup;
    BYTE per_client_tokens[2][32];
    ZeroMemory(per_client_tokens, sizeof(per_client_tokens));
    ULONGLONG per_client_sizes[2] = {0, 0};
    check(create_one(&manager, source_path, client, 20,
        per_client_tokens[0], &per_client_sizes[0]) &&
        create_one(&manager, source_path, client, 20,
        per_client_tokens[1], &per_client_sizes[1]),
        "per-client quota allows two snapshots in one session");
    BYTE third_session_token[32];
    ULONGLONG third_session_size = 0;
    check(!create_one(&manager, source_path, client, 21,
        third_session_token, &third_session_size),
        "per-client quota is shared across logon sessions");
    check(raya_snapshot_close(&manager, per_client_tokens[0], client, 20, "fixture") &&
        raya_snapshot_close(&manager, per_client_tokens[1], client, 20, "fixture"),
        "close per-client quota fixtures");
    BOOL quota_ok = TRUE;
    for (DWORD i = 0; i < 4; ++i) {
        for (DWORD j = 0; j < 2; ++j) {
            DWORD index = i * 2 + j;
            if (!create_one(&manager, source_path, identities[i], 100 + i,
                tokens[index], &sizes[index])) quota_ok = FALSE;
        }
    }
    check(quota_ok, "per-client quota permits two and global quota permits eight snapshots");
    BYTE overflow_token[32];
    ULONGLONG overflow_size = 0;
    check(!create_one(&manager, source_path, foreign, 999,
        overflow_token, &overflow_size),
        "global active snapshot quota rejects ninth snapshot");

    raya_snapshot_reap_at(&manager, GetTickCount64() + RAYA_SNAPSHOT_IDLE_TTL_MS + 1);
    check(!raya_snapshot_read(&manager, tokens[0], identities[0], 100,
        "fixture", 0, 1024, received, 1024, &read_count, &sizes[0]),
        "idle expiry invalidates token and closes snapshot handle");

    BYTE absolute_token[32];
    ULONGLONG absolute_size = 0;
    const ULONGLONG synthetic_created = 1000;
    const ULONGLONG absolute_expiry = synthetic_created + RAYA_SNAPSHOT_ABSOLUTE_TTL_MS + 1;
    check(create_one(&manager, source_path, client, 501, absolute_token, &absolute_size) &&
        raya_snapshot_test_set_times(&manager, absolute_token, client, 501, "fixture",
            synthetic_created, absolute_expiry - (RAYA_SNAPSHOT_IDLE_TTL_MS / 2)),
        "prepare independently timed absolute-expiry snapshot with fresh idle timestamp");
    raya_snapshot_reap_at(&manager, absolute_expiry);
    check(!raya_snapshot_read(&manager, absolute_token, client, 501, "fixture",
        0, 1024, received, 1024, &read_count, &absolute_size),
        "absolute lifetime expires while idle lifetime remains below its limit");

    BOOL expiry_stress_ok = TRUE;
    for (DWORD i = 0; i < 24; ++i) {
        BYTE stress_token[32];
        ULONGLONG stress_size = 0;
        ULONGLONG created_at = 1000000ULL + ((ULONGLONG)i * 1000000ULL);
        ULONGLONG expires_at = created_at + RAYA_SNAPSHOT_ABSOLUTE_TTL_MS + 1;
        if (!create_one(&manager, source_path, client, 600 + i, stress_token, &stress_size) ||
            !raya_snapshot_test_set_times(&manager, stress_token, client, 600 + i, "fixture",
                created_at, expires_at - (RAYA_SNAPSHOT_IDLE_TTL_MS / 2))) {
            expiry_stress_ok = FALSE;
            break;
        }
        raya_snapshot_reap_at(&manager, expires_at);
        if (raya_snapshot_read(&manager, stress_token, client, 600 + i, "fixture",
            0, 1024, received, 1024, &read_count, &stress_size)) {
            expiry_stress_ok = FALSE;
            break;
        }
    }
    check(expiry_stress_ok,
        "24 repeated absolute-expiry cycles invalidate tokens and release quota slots");

    /* Oversized inputs fail before publishing a token. */
    wchar_t oversized_path[MAX_PATH];
    _snwprintf_s(oversized_path, MAX_PATH, _TRUNCATE, L"%ls\\oversized.bin", parent);
    HANDLE oversized = CreateFileW(oversized_path, GENERIC_READ | GENERIC_WRITE,
        FILE_SHARE_READ, NULL, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL);
    if (oversized != INVALID_HANDLE_VALUE) {
        LARGE_INTEGER end; end.QuadPart = (LONGLONG)RAYA_SNAPSHOT_MAX_BYTES + 1;
        SetFilePointerEx(oversized, end, NULL, FILE_BEGIN);
        SetEndOfFile(oversized);
        check(!raya_snapshot_create(&manager, oversized, client, 77,
            "fixture", overflow_token, &overflow_size),
            "source above configured 16 MiB cap rejected");
        CloseHandle(oversized);
    } else check(FALSE, "create oversized source fixture");
    DeleteFileW(oversized_path);

    BOOL races_ok = TRUE;
    for (DWORD i = 0; i < 25; ++i) {
        RACE_CONTEXT reader, closer;
        HANDLE gate = NULL, read_thread = NULL, close_thread = NULL;
        BYTE race_token[32];
        ULONGLONG race_size = 0;
        ZeroMemory(&reader, sizeof(reader));
        ZeroMemory(&closer, sizeof(closer));
        if (!create_one(&manager, source_path, client, 55,
                race_token, &race_size)) { races_ok = FALSE; break; }
        gate = CreateEventW(NULL, TRUE, FALSE, NULL);
        if (gate == NULL) { races_ok = FALSE; break; }
        reader.manager = &manager; reader.gate = gate; reader.sid = client;
        closer.manager = &manager; closer.gate = gate; closer.sid = client;
        memcpy(reader.token, race_token, sizeof(race_token));
        memcpy(closer.token, race_token, sizeof(race_token));
        read_thread = CreateThread(NULL, 0, race_read_thread, &reader, 0, NULL);
        close_thread = CreateThread(NULL, 0, race_close_thread, &closer, 0, NULL);
        if (read_thread == NULL || close_thread == NULL) {
            races_ok = FALSE;
            SetEvent(gate);
        } else {
            HANDLE threads[2] = { read_thread, close_thread };
            SetEvent(gate);
            if (WaitForMultipleObjects(2, threads, TRUE, 5000) != WAIT_OBJECT_0 ||
                !closer.result ||
                (!reader.result && reader.error != ERROR_ACCESS_DENIED) ||
                (reader.result && reader.bytes_read != sizeof(reader.output)))
                races_ok = FALSE;
        }
        if (read_thread) { WaitForSingleObject(read_thread, INFINITE); CloseHandle(read_thread); }
        if (close_thread) { WaitForSingleObject(close_thread, INFINITE); CloseHandle(close_thread); }
        if (gate) CloseHandle(gate);
        if (!races_ok) break;
    }
    check(races_ok, "25 concurrent read-versus-close races serialize without use-after-close");

    {
        RACE_CONTEXT reader, closer;
        SHUTDOWN_CONTEXT shutdown;
        HANDLE gate = NULL, read_thread = NULL, close_thread = NULL, shutdown_thread = NULL;
        BYTE shutdown_token[32];
        ULONGLONG shutdown_size = 0;
        BOOL threads_joined = FALSE;
        ZeroMemory(&reader, sizeof(reader));
        ZeroMemory(&closer, sizeof(closer));
        ZeroMemory(&shutdown, sizeof(shutdown));
        if (!create_one(&manager, source_path, client, 55,
                shutdown_token, &shutdown_size)) {
            check(FALSE, "create snapshot for concurrent shutdown race");
            races_ok = FALSE;
        } else {
            gate = CreateEventW(NULL, TRUE, FALSE, NULL);
            if (gate == NULL) {
                check(FALSE, "create concurrent shutdown race gate");
                races_ok = FALSE;
            } else {
                reader.manager = &manager; reader.gate = gate; reader.sid = client;
                closer.manager = &manager; closer.gate = gate; closer.sid = client;
                shutdown.manager = &manager; shutdown.gate = gate;
                memcpy(reader.token, shutdown_token, sizeof(shutdown_token));
                memcpy(closer.token, shutdown_token, sizeof(shutdown_token));
                read_thread = CreateThread(NULL, 0, race_read_thread, &reader, 0, NULL);
                close_thread = CreateThread(NULL, 0, race_close_thread, &closer, 0, NULL);
                shutdown_thread = CreateThread(NULL, 0, race_shutdown_thread, &shutdown, 0, NULL);
                if (read_thread == NULL || close_thread == NULL || shutdown_thread == NULL) {
                    races_ok = FALSE;
                    SetEvent(gate);
                } else {
                    HANDLE threads[3] = { read_thread, close_thread, shutdown_thread };
                    SetEvent(gate);
                    threads_joined = WaitForMultipleObjects(3, threads, TRUE, 5000) == WAIT_OBJECT_0;
                    if (!threads_joined) {
                        races_ok = FALSE;
                        (void)WaitForMultipleObjects(3, threads, TRUE, INFINITE);
                        threads_joined = TRUE;
                    }
                    if (!threads_joined || !shutdown.result ||
                        (!reader.result && reader.error != ERROR_ACCESS_DENIED &&
                            reader.error != ERROR_OPERATION_ABORTED && reader.error != ERROR_INVALID_PARAMETER) ||
                        (reader.result && reader.bytes_read != sizeof(reader.output)) ||
                        (!closer.result && closer.error != ERROR_ACCESS_DENIED &&
                            closer.error != ERROR_OPERATION_ABORTED && closer.error != ERROR_INVALID_PARAMETER))
                        races_ok = FALSE;
                }
            }
        }
        if (gate != NULL) SetEvent(gate);
        if (read_thread != NULL) { WaitForSingleObject(read_thread, INFINITE); CloseHandle(read_thread); }
        if (close_thread != NULL) { WaitForSingleObject(close_thread, INFINITE); CloseHandle(close_thread); }
        if (shutdown_thread != NULL) { WaitForSingleObject(shutdown_thread, INFINITE); CloseHandle(shutdown_thread); }
        if (gate != NULL) CloseHandle(gate);
        check(races_ok && shutdown.result,
            "concurrent read/close/shutdown race completes without use-after-close");
        manager_ready = !shutdown.result;
    }
    check(count_extra_entries(parent, &extras) && extras == 0,
        "shutdown leaves no private snapshot directory or orphan files");

    {
        BYTE shutdown_retry_token[32];
        ULONGLONG shutdown_retry_size = 0;
        DWORD shutdown_error = ERROR_SUCCESS;
        BOOL first_shutdown_failed;
        check(raya_snapshot_manager_init(&manager, parent_handle, client),
            "reinitialize manager for shutdown-close failure retry");
        manager_ready = manager.initialized;
        source = open_source(source_path);
        check(manager_ready && source != INVALID_HANDLE_VALUE &&
            raya_snapshot_create(&manager, source, client, 88, "fixture",
                shutdown_retry_token, &shutdown_retry_size),
            "create snapshot for shutdown-close failure retry");
        if (source != INVALID_HANDLE_VALUE) { CloseHandle(source); source = INVALID_HANDLE_VALUE; }
        raya_snapshot_test_fail_next(RAYA_SNAPSHOT_TEST_FAIL_CLOSE_ENTRY);
        first_shutdown_failed = !raya_snapshot_manager_shutdown(&manager);
        shutdown_error = GetLastError();
        check(first_shutdown_failed && shutdown_error == ERROR_BUSY && manager.initialized &&
            manager.private_directory != INVALID_HANDLE_VALUE && manager.sha256 != NULL &&
            raya_snapshot_test_active_count(&manager) == 1,
            "failed shutdown retains manager, provider, directory and entry for retry");
        check(raya_snapshot_manager_shutdown(&manager) && !manager.initialized &&
            manager.private_directory == INVALID_HANDLE_VALUE && manager.sha256 == NULL,
            "shutdown retry closes retained snapshot and manager resources");
        manager_ready = manager.initialized;
        check(count_extra_entries(parent, &extras) && extras == 0,
            "retried shutdown removes the private directory without orphan files");
    }

cleanup:
    if (source != INVALID_HANDLE_VALUE) CloseHandle(source);
    if (manager_ready) raya_snapshot_manager_shutdown(&manager);
    if (parent_handle != INVALID_HANDLE_VALUE) CloseHandle(parent_handle);
    if (client) HeapFree(GetProcessHeap(), 0, client);
    if (foreign) LocalFree(foreign);
    for (DWORD i = 1; i < 4; ++i) if (identities[i]) LocalFree(identities[i]);
    if (original) HeapFree(GetProcessHeap(), 0, original);
    if (mutated) HeapFree(GetProcessHeap(), 0, mutated);
    if (received) HeapFree(GetProcessHeap(), 0, received);
    DeleteFileW(source_path);
    RemoveDirectoryW(parent);
    printf("%s failures=%d\n", failures == 0 ?
        "SNAPSHOT_MANAGER_ACCEPTANCE_PASS" : "SNAPSHOT_MANAGER_ACCEPTANCE_FAIL",
        failures);
    return failures == 0 ? 0 : 1;

setup_fail:
    check(FALSE, "snapshot manager acceptance setup");
    goto cleanup;
}