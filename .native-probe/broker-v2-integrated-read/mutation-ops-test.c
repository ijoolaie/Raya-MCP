#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <objbase.h>
#include <stdio.h>
#include <wchar.h>
#include <stdint.h>
#include <string.h>
#include "mutation-ops.h"
#include "handle-chain.h"
#include "relative-path.h"

#define WORKERS 8

typedef struct RACE_ARGS {
    HANDLE staging_root;
    HANDLE root;
    const wchar_t *path;
    const BYTE *content;
    DWORD length;
    volatile LONG *successes;
} RACE_ARGS;

static DWORD WINAPI publish_race_worker(void *opaque)
{
    RACE_ARGS *args = (RACE_ARGS *)opaque;
    BOOL committed = FALSE;
    if (raya_publish_file_exclusive(args->staging_root, args->root, args->path,
            args->content, args->length, &committed) && committed)
        InterlockedIncrement(args->successes);
    return 0;
}

typedef struct DIRECTORY_RACE_ARGS {
    HANDLE root;
    const wchar_t *path;
    volatile LONG *created;
    volatile LONG *existing;
    volatile LONG *successes;
} DIRECTORY_RACE_ARGS;

static DWORD WINAPI directory_race_worker(void *opaque)
{
    DIRECTORY_RACE_ARGS *args = (DIRECTORY_RACE_ARGS *)opaque;
    DWORD created = 0, existing = 0;
    BOOL committed = FALSE;
    if (raya_create_directory_path_relative(args->root, args->path, TRUE,
            &created, &existing, &committed)) {
        InterlockedAdd(args->created, (LONG)created);
        InterlockedAdd(args->existing, (LONG)existing);
        InterlockedIncrement(args->successes);
    }
    return 0;
}

typedef struct MOVE_RACE_ARGS {
    HANDLE parent;
    wchar_t destination[64];
    volatile LONG *successes;
} MOVE_RACE_ARGS;

static DWORD WINAPI move_race_worker(void *opaque)
{
    MOVE_RACE_ARGS *args = (MOVE_RACE_ARGS *)opaque;
    BOOL committed = FALSE;
    if (raya_move_file_relative(args->parent, L"move-race-source.txt",
            args->parent, args->destination, &committed) && committed)
        InterlockedIncrement(args->successes);
    return 0;
}

static BOOL read_equals(const wchar_t *path, const BYTE *expected, DWORD length)
{
    BYTE buffer[512];
    DWORD read = 0;
    HANDLE file = CreateFileW(path, GENERIC_READ, FILE_SHARE_READ, NULL,
        OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, NULL);
    BOOL ok = FALSE;
    if (file == INVALID_HANDLE_VALUE) return FALSE;
    if (length <= sizeof(buffer) && ReadFile(file, buffer, sizeof(buffer), &read, NULL) &&
        read == length && memcmp(buffer, expected, length) == 0) ok = TRUE;
    CloseHandle(file);
    SecureZeroMemory(buffer, sizeof(buffer));
    return ok;
}

static void remove_file(const wchar_t *path)
{
    (void)SetFileAttributesW(path, FILE_ATTRIBUTE_NORMAL);
    (void)DeleteFileW(path);
}

static void close_threads(HANDLE threads[WORKERS], DWORD count)
{
    for (DWORD i = 0; i < count; ++i) {
        if (threads[i] != NULL) {
            (void)WaitForSingleObject(threads[i], 10000);
            CloseHandle(threads[i]);
        }
    }
}

int wmain(void)
{
    wchar_t temp_path[MAX_PATH], root_path[MAX_PATH], file_path[MAX_PATH];
    wchar_t moved_path[MAX_PATH], race_path[MAX_PATH];
    wchar_t hardlink_path[MAX_PATH], alias_path[MAX_PATH], cleanup_path[MAX_PATH];
    wchar_t orphan_leaf[64] = { 0 }, orphan_path[MAX_PATH] = { 0 };
    HANDLE token = NULL;
    BYTE *token_info = NULL;
    HANDLE root = INVALID_HANDLE_VALUE;
    RAYA_HANDLE_CHAIN chain = { 0 };
    BOOL committed = FALSE;
    DWORD created = 0, existing = 0;
    const BYTE content[] = "atomic UTF-8 test";
    BOOL ok = FALSE;
    const wchar_t *stage = L"startup";

    if (!GetTempPathW(ARRAYSIZE(temp_path), temp_path)) return 2;
    if (_snwprintf_s(root_path, ARRAYSIZE(root_path), _TRUNCATE,
            L"%sRayaMutationOps-%lu", temp_path, (unsigned long)GetCurrentProcessId()) < 0)
        return 2;
    if (!CreateDirectoryW(root_path, NULL)) return 2;
    root = CreateFileW(root_path,
        FILE_LIST_DIRECTORY | FILE_ADD_FILE | FILE_ADD_SUBDIRECTORY |
            FILE_READ_ATTRIBUTES | SYNCHRONIZE,
        FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, NULL,
        OPEN_EXISTING, FILE_FLAG_BACKUP_SEMANTICS | FILE_FLAG_OPEN_REPARSE_POINT, NULL);
    if (root == INVALID_HANDLE_VALUE) goto done;

    if (!raya_create_directory_path_relative(root, L"one\\two", TRUE,
            &created, &existing, &committed) || created != 2 || existing != 0 || !committed)
        goto done;
    if (!raya_create_directory_path_relative(root, L"one\\two", TRUE,
            &created, &existing, &committed) || created != 0 || existing != 2 || committed)
        goto done;
    if (raya_create_directory_path_relative(root, L"missing\\child", FALSE,
            &created, &existing, &committed)) goto done;
    if (raya_validate_relative_path(L".raya-00000000000000000000000000000000.tmp", NULL)) goto done;
    if (!raya_is_reserved_mutation_temp_name(L".raya-00000000000000000000000000000000.tmp")) goto done;
    stage = L"open nested directory chain";
    if (!raya_open_directory_chain(root, L"one\\two", &chain)) goto done;

    stage = L"atomic publish created.txt";
    if (!raya_publish_file_exclusive(root, chain.handles[chain.count - 1],
            L"created.txt", content, (DWORD)(sizeof(content) - 1u), &committed) ||
        !committed) goto done;
    if (raya_publish_file_exclusive(root, chain.handles[chain.count - 1],
            L"created.txt", content, (DWORD)(sizeof(content) - 1u), &committed))
        goto done;
    if (_snwprintf_s(file_path, ARRAYSIZE(file_path), _TRUNCATE,
            L"%s\\one\\two\\created.txt", root_path) < 0 ||
        !read_equals(file_path, content, (DWORD)(sizeof(content) - 1u)) ||
        (GetFileAttributesW(file_path) & (FILE_ATTRIBUTE_HIDDEN | FILE_ATTRIBUTE_TEMPORARY)) != 0) goto done;

    stage = L"move created.txt";
    if (!raya_move_file_relative(chain.handles[chain.count - 1], L"created.txt",
            chain.handles[chain.count - 1], L"moved.txt", &committed) || !committed)
        goto done;
    if (_snwprintf_s(moved_path, ARRAYSIZE(moved_path), _TRUNCATE,
            L"%s\\one\\two\\moved.txt", root_path) < 0 ||
        !read_equals(moved_path, content, (DWORD)(sizeof(content) - 1u))) goto done;
    if (!raya_publish_file_exclusive(root, chain.handles[chain.count - 1],
            L"destination-exists.txt", content, (DWORD)(sizeof(content) - 1u), &committed))
        goto done;
    if (raya_move_file_relative(chain.handles[chain.count - 1], L"moved.txt",
            chain.handles[chain.count - 1], L"destination-exists.txt", &committed))
        goto done;
    if (!read_equals(moved_path, content, (DWORD)(sizeof(content) - 1u))) goto done;

    if (_snwprintf_s(hardlink_path, ARRAYSIZE(hardlink_path), _TRUNCATE,
            L"%s\\one\\two\\hardlink-source.txt", root_path) < 0 ||
        _snwprintf_s(alias_path, ARRAYSIZE(alias_path), _TRUNCATE,
            L"%s\\one\\two\\hardlink-alias.txt", root_path) < 0) goto done;
    if (!raya_publish_file_exclusive(root, chain.handles[chain.count - 1],
            L"hardlink-source.txt", content, (DWORD)(sizeof(content) - 1u), &committed))
        goto done;
    stage = L"hard-link creation and rejection";
    if (!CreateHardLinkW(alias_path, hardlink_path, NULL)) goto done;
    if (raya_move_file_relative(chain.handles[chain.count - 1], L"hardlink-source.txt",
            chain.handles[chain.count - 1], L"hardlink-moved.txt", &committed)) goto done;

    if (_snwprintf_s(race_path, ARRAYSIZE(race_path), _TRUNCATE,
            L"%s\\one\\two\\race.txt", root_path) < 0) goto done;
    {
        HANDLE threads[WORKERS] = { 0 };
        stage = L"concurrent publish race";
        volatile LONG successes = 0;
        BYTE values[WORKERS][24];
        RACE_ARGS args[WORKERS];
        for (DWORD i = 0; i < WORKERS; ++i) {
            ZeroMemory(values[i], sizeof(values[i]));
            (void)_snprintf_s((char *)values[i], sizeof(values[i]), _TRUNCATE, "writer-%lu", (unsigned long)i);
            args[i].staging_root = root;
            args[i].root = chain.handles[chain.count - 1];
            args[i].path = L"race.txt";
            args[i].content = values[i];
            args[i].length = (DWORD)strlen((const char *)values[i]);
            args[i].successes = &successes;
            threads[i] = CreateThread(NULL, 0, publish_race_worker, &args[i], 0, NULL);
            if (threads[i] == NULL) goto done;
        }
        close_threads(threads, WORKERS);
        if (successes != 1) goto done;
    }

    {
        HANDLE threads[WORKERS] = { 0 };
        stage = L"concurrent directory creation race";
        volatile LONG created_total = 0, existing_total = 0, successes = 0;
        DIRECTORY_RACE_ARGS args;
        args.root = root;
        args.path = L"directory-race\\nested";
        args.created = &created_total;
        args.existing = &existing_total;
        args.successes = &successes;
        for (DWORD i = 0; i < WORKERS; ++i) {
            threads[i] = CreateThread(NULL, 0, directory_race_worker, &args, 0, NULL);
            if (threads[i] == NULL) goto done;
        }
        close_threads(threads, WORKERS);
        if (successes != WORKERS || created_total != 2 ||
            existing_total != (LONG)((WORKERS - 1u) * 2u)) goto done;
    }

    stage = L"prepare concurrent move race";
    raya_close_handle_chain(&chain);
    if (!raya_create_directory_path_relative(root, L"move-race", TRUE,
            &created, &existing, &committed)) goto done;
    if (!raya_open_directory_chain(root, L"move-race", &chain)) goto done;
    if (!raya_publish_file_exclusive(root, chain.handles[chain.count - 1],
            L"move-race-source.txt", content, (DWORD)(sizeof(content) - 1u), &committed))
        goto done;
    {
        HANDLE threads[WORKERS] = { 0 };
        volatile LONG successes = 0;
        MOVE_RACE_ARGS args[WORKERS];
        for (DWORD i = 0; i < WORKERS; ++i) {
            args[i].parent = chain.handles[chain.count - 1];
            (void)_snwprintf_s(args[i].destination, ARRAYSIZE(args[i].destination),
                _TRUNCATE, L"move-winner-%lu.txt", (unsigned long)i);
            args[i].successes = &successes;
            threads[i] = CreateThread(NULL, 0, move_race_worker, &args[i], 0, NULL);
            if (threads[i] == NULL) goto done;
        }
        close_threads(threads, WORKERS);
        if (successes != 1) goto done;
    }

    {
        stage = L"orphan mutation temp cleanup";
        GUID guid;
        DWORD token_bytes = 0, removed = 0;
        HANDLE orphan = INVALID_HANDLE_VALUE;
        if (CoCreateGuid(&guid) != S_OK ||
            _snwprintf_s(orphan_leaf, ARRAYSIZE(orphan_leaf), _TRUNCATE,
                L".raya-%08lX%04X%04X%02X%02X%02X%02X%02X%02X%02X%02X.tmp",
                guid.Data1, guid.Data2, guid.Data3,
                guid.Data4[0], guid.Data4[1], guid.Data4[2], guid.Data4[3],
                guid.Data4[4], guid.Data4[5], guid.Data4[6], guid.Data4[7]) < 0 ||
            _snwprintf_s(orphan_path, ARRAYSIZE(orphan_path), _TRUNCATE,
                L"%s\\%s", root_path, orphan_leaf) < 0) goto done;
        orphan = CreateFileW(orphan_path, GENERIC_WRITE | DELETE | READ_CONTROL,
            FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, NULL,
            CREATE_NEW, FILE_ATTRIBUTE_HIDDEN | FILE_ATTRIBUTE_TEMPORARY, NULL);
        if (orphan == INVALID_HANDLE_VALUE) goto done;
        CloseHandle(orphan);
        if (!OpenProcessToken(GetCurrentProcess(), TOKEN_QUERY, &token)) goto done;
        (void)GetTokenInformation(token, TokenOwner, NULL, 0, &token_bytes);
        if (token_bytes == 0) goto done;
        token_info = (BYTE *)HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, token_bytes);
        if (token_info == NULL ||
            !GetTokenInformation(token, TokenOwner, token_info, token_bytes, &token_bytes))
            goto done;
        if (!raya_cleanup_orphan_mutation_files(root,
                ((TOKEN_OWNER *)token_info)->Owner, &removed)) {
            goto done;
        }
        if (removed != 1) goto done;
        if (GetFileAttributesW(orphan_path) != INVALID_FILE_ATTRIBUTES) goto done;
        removed = 99;
        if (!raya_cleanup_orphan_mutation_files(root, ((TOKEN_OWNER *)token_info)->Owner, &removed) || removed != 0) goto done;
        orphan_path[0] = L'\0';
    }
    ok = TRUE;
done:
    raya_close_handle_chain(&chain);
    if (root != INVALID_HANDLE_VALUE) CloseHandle(root);
    if (token_info != NULL) HeapFree(GetProcessHeap(), 0, token_info);
    if (token != NULL) CloseHandle(token);
    if (orphan_path[0] != L'\0') remove_file(orphan_path);
    if (ok) {
        wprintf(L"MUTATION_OPS_ACCEPTANCE_PASS\n");
    } else {
        wprintf(L"MUTATION_OPS_ACCEPTANCE_FAIL stage=%ls error=%lu\n", stage, GetLastError());
    }
    /* This process owns the unique test tree; remove only its known artifacts. */
    if (_snwprintf_s(file_path, ARRAYSIZE(file_path), _TRUNCATE,
            L"%s\\one\\two\\created.txt", root_path) >= 0) remove_file(file_path);
    if (_snwprintf_s(moved_path, ARRAYSIZE(moved_path), _TRUNCATE,
            L"%s\\one\\two\\moved.txt", root_path) >= 0) remove_file(moved_path);
    if (_snwprintf_s(cleanup_path, ARRAYSIZE(cleanup_path), _TRUNCATE,
            L"%s\\one\\two\\destination-exists.txt", root_path) >= 0) remove_file(cleanup_path);
    if (_snwprintf_s(hardlink_path, ARRAYSIZE(hardlink_path), _TRUNCATE,
            L"%s\\one\\two\\hardlink-source.txt", root_path) >= 0) remove_file(hardlink_path);
    if (_snwprintf_s(alias_path, ARRAYSIZE(alias_path), _TRUNCATE,
            L"%s\\one\\two\\hardlink-alias.txt", root_path) >= 0) remove_file(alias_path);
    if (_snwprintf_s(race_path, ARRAYSIZE(race_path), _TRUNCATE,
            L"%s\\one\\two\\race.txt", root_path) >= 0) remove_file(race_path);
    (void)_snwprintf_s(cleanup_path, ARRAYSIZE(cleanup_path), _TRUNCATE,
        L"%s\\move-race\\move-race-source.txt", root_path);
    remove_file(cleanup_path);
    for (DWORD i = 0; i < WORKERS; ++i) {
        (void)_snwprintf_s(cleanup_path, ARRAYSIZE(cleanup_path), _TRUNCATE,
            L"%s\\move-race\\move-winner-%lu.txt", root_path, (unsigned long)i);
        remove_file(cleanup_path);
    }
    (void)_snwprintf_s(cleanup_path, ARRAYSIZE(cleanup_path), _TRUNCATE,
        L"%s\\one\\two", root_path); (void)RemoveDirectoryW(cleanup_path);
    (void)_snwprintf_s(cleanup_path, ARRAYSIZE(cleanup_path), _TRUNCATE,
        L"%s\\one", root_path); (void)RemoveDirectoryW(cleanup_path);
    (void)_snwprintf_s(cleanup_path, ARRAYSIZE(cleanup_path), _TRUNCATE,
        L"%s\\directory-race\\nested", root_path); (void)RemoveDirectoryW(cleanup_path);
    (void)_snwprintf_s(cleanup_path, ARRAYSIZE(cleanup_path), _TRUNCATE,
        L"%s\\directory-race", root_path); (void)RemoveDirectoryW(cleanup_path);
    (void)_snwprintf_s(cleanup_path, ARRAYSIZE(cleanup_path), _TRUNCATE,
        L"%s\\move-race", root_path); (void)RemoveDirectoryW(cleanup_path);
    (void)RemoveDirectoryW(root_path);
    return ok ? 0 : 1;
}
