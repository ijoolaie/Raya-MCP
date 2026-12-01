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
            if (WaitForSingleObject(threads[i], 10000) != WAIT_OBJECT_0)
                (void)WaitForSingleObject(threads[i], INFINITE);
            CloseHandle(threads[i]);
        }
    }
}


static BOOL test_pinned_parent_relocation(HANDLE root, const wchar_t *root_path)
{
    wchar_t parent[MAX_PATH], moved[MAX_PATH], child[MAX_PATH];
    wchar_t original_path[MAX_PATH], decoy_path[MAX_PATH];
    HANDLE parent_handle = INVALID_HANDLE_VALUE;
    RAYA_HANDLE_CHAIN pinned = { 0 }, replacement = { 0 };
    HANDLE original_file = NULL, decoy_file = NULL;
    FILE_ID_INFO original_id, decoy_id;
    ULONGLONG original_size = 0, decoy_size = 0;
    BYTE actual[64];
    DWORD read = 0, failure_error = ERROR_SUCCESS;
    BOOL ok = FALSE, committed = FALSE;
    const wchar_t *stage = L"build paths";
    const BYTE original[] = "pinned-parent-original";
    const BYTE decoy[] = "replacement-parent-decoy";

    ZeroMemory(&original_id, sizeof(original_id));
    ZeroMemory(&decoy_id, sizeof(decoy_id));
    if (_snwprintf_s(parent, ARRAYSIZE(parent), _TRUNCATE,
            L"%s\\relocation-parent", root_path) < 0 ||
        _snwprintf_s(moved, ARRAYSIZE(moved), _TRUNCATE,
            L"%s\\relocation-parent-moved", root_path) < 0 ||
        _snwprintf_s(child, ARRAYSIZE(child), _TRUNCATE,
            L"%s\\relocation-parent\\child", root_path) < 0 ||
        _snwprintf_s(original_path, ARRAYSIZE(original_path), _TRUNCATE,
            L"%s\\relocation-parent-moved\\child\\identity.txt", root_path) < 0 ||
        _snwprintf_s(decoy_path, ARRAYSIZE(decoy_path), _TRUNCATE,
            L"%s\\relocation-parent\\child\\identity.txt", root_path) < 0)
        goto done;

    stage = L"create original parent";
    if (!CreateDirectoryW(parent, NULL) || !CreateDirectoryW(child, NULL))
        goto done;
    stage = L"pin parent before relocation";
    parent_handle = CreateFileW(parent,
        FILE_LIST_DIRECTORY | FILE_ADD_FILE | FILE_ADD_SUBDIRECTORY |
            FILE_READ_ATTRIBUTES | SYNCHRONIZE,
        FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, NULL,
        OPEN_EXISTING, FILE_FLAG_BACKUP_SEMANTICS | FILE_FLAG_OPEN_REPARSE_POINT, NULL);
    if (parent_handle == INVALID_HANDLE_VALUE)
        goto done;

    stage = L"relocate pinned parent";
    if (!MoveFileExW(parent, moved, MOVEFILE_WRITE_THROUGH))
        goto done;
    stage = L"create replacement parent";
    if (!CreateDirectoryW(parent, NULL) || !CreateDirectoryW(child, NULL))
        goto done;

    stage = L"open original child relative to relocated parent HANDLE";
    if (!raya_open_directory_chain(parent_handle, L"child", &pinned))
        goto done;
    stage = L"publish original file";
    if (!raya_publish_file_exclusive(root, pinned.handles[pinned.count - 1],
            L"identity.txt", original, (DWORD)(sizeof(original) - 1u), &committed) ||
        !committed)
        goto done;

    stage = L"open replacement child";
    if (!raya_open_directory_chain(root, L"relocation-parent\\child", &replacement))
        goto done;
    stage = L"publish replacement decoy";
    committed = FALSE;
    if (!raya_publish_file_exclusive(root, replacement.handles[replacement.count - 1],
            L"identity.txt", decoy, (DWORD)(sizeof(decoy) - 1u), &committed) ||
        !committed)
        goto done;

    stage = L"read original through relocated pinned parent";
    if (!raya_open_single_link_regular_file(pinned.handles[pinned.count - 1],
            L"identity.txt", 64u, &original_file, &original_size) ||
        original_size != sizeof(original) - 1u ||
        !ReadFile(original_file, actual, sizeof(actual), &read, NULL) ||
        read != sizeof(original) - 1u ||
        memcmp(actual, original, sizeof(original) - 1u) != 0 ||
        !GetFileInformationByHandleEx(original_file, FileIdInfo,
            &original_id, sizeof(original_id)))
        goto done;

    stage = L"verify replacement has distinct file identity";
    if (!raya_open_single_link_regular_file(replacement.handles[replacement.count - 1],
            L"identity.txt", 64u, &decoy_file, &decoy_size) ||
        decoy_size != sizeof(decoy) - 1u ||
        !GetFileInformationByHandleEx(decoy_file, FileIdInfo,
            &decoy_id, sizeof(decoy_id)) ||
        original_id.VolumeSerialNumber != decoy_id.VolumeSerialNumber ||
        memcmp(&original_id.FileId, &decoy_id.FileId, sizeof(original_id.FileId)) == 0)
        goto done;
    ok = TRUE;

done:
    failure_error = GetLastError();
    (void)raya_close_owned_handle(&original_file);
    (void)raya_close_owned_handle(&decoy_file);
    (void)raya_close_handle_chain(&replacement);
    (void)raya_close_handle_chain(&pinned);
    (void)raya_close_owned_handle(&parent_handle);
    remove_file(original_path);
    remove_file(decoy_path);
    (void)RemoveDirectoryW(child);
    (void)RemoveDirectoryW(parent);
    {
        wchar_t moved_child[MAX_PATH];
        if (_snwprintf_s(moved_child, ARRAYSIZE(moved_child), _TRUNCATE,
                L"%s\\relocation-parent-moved\\child", root_path) >= 0)
            (void)RemoveDirectoryW(moved_child);
    }
    (void)RemoveDirectoryW(moved);
    if (ok)
        printf("PASS pinned parent HANDLE remains authoritative after parent relocation and path replacement\n");
    else
        wprintf(L"FAIL parent relocation stage=%ls error=%lu\n", stage, failure_error);
    return ok;
}

static BOOL create_test_junction(const wchar_t *link_path, const wchar_t *target_path)
{
    wchar_t command[2u * MAX_PATH + 96u];
    STARTUPINFOW startup;
    PROCESS_INFORMATION process;
    DWORD exit_code = 1;
    ZeroMemory(&startup, sizeof(startup));
    ZeroMemory(&process, sizeof(process));
    startup.cb = sizeof(startup);
    if (_snwprintf_s(command, ARRAYSIZE(command), _TRUNCATE,
            L"cmd.exe /d /c mklink /J \"%s\" \"%s\" >nul",
            link_path, target_path) < 0)
        return FALSE;
    if (!CreateProcessW(NULL, command, NULL, NULL, FALSE,
            CREATE_NO_WINDOW, NULL, NULL, &startup, &process))
        return FALSE;
    if (WaitForSingleObject(process.hProcess, 10000) == WAIT_OBJECT_0)
        (void)GetExitCodeProcess(process.hProcess, &exit_code);
    else
        (void)TerminateProcess(process.hProcess, ERROR_TIMEOUT);
    CloseHandle(process.hThread);
    CloseHandle(process.hProcess);
    return exit_code == 0;
}

static BOOL test_pinned_parent_reparse_substitution(HANDLE root, const wchar_t *root_path)
{
    wchar_t parent[MAX_PATH], moved[MAX_PATH], outside[MAX_PATH];
    wchar_t child[MAX_PATH], outside_child[MAX_PATH], original_file[MAX_PATH], outside_file[MAX_PATH];
    HANDLE parent_handle = INVALID_HANDLE_VALUE;
    RAYA_HANDLE_CHAIN pinned = { 0 }, redirected = { 0 };
    DWORD failure_error = ERROR_SUCCESS;
    BOOL ok = FALSE;
    const wchar_t *stage = L"build paths";
    const BYTE sentinel[] = "pinned-object-not-reparse-target";
    BOOL committed = FALSE;

    if (_snwprintf_s(parent, ARRAYSIZE(parent), _TRUNCATE,
            L"%s\\reparse-parent", root_path) < 0 ||
        _snwprintf_s(moved, ARRAYSIZE(moved), _TRUNCATE,
            L"%s\\reparse-parent-moved", root_path) < 0 ||
        _snwprintf_s(outside, ARRAYSIZE(outside), _TRUNCATE,
            L"%s\\reparse-outside", root_path) < 0 ||
        _snwprintf_s(child, ARRAYSIZE(child), _TRUNCATE,
            L"%s\\reparse-parent\\child", root_path) < 0 ||
        _snwprintf_s(outside_child, ARRAYSIZE(outside_child), _TRUNCATE,
            L"%s\\reparse-outside\\child", root_path) < 0 ||
        _snwprintf_s(original_file, ARRAYSIZE(original_file), _TRUNCATE,
            L"%s\\reparse-parent-moved\\child\\sentinel.txt", root_path) < 0 ||
        _snwprintf_s(outside_file, ARRAYSIZE(outside_file), _TRUNCATE,
            L"%s\\reparse-outside\\child\\sentinel.txt", root_path) < 0)
        goto done;

    stage = L"create original and outside trees";
    if (!CreateDirectoryW(parent, NULL) || !CreateDirectoryW(child, NULL) ||
        !CreateDirectoryW(outside, NULL) || !CreateDirectoryW(outside_child, NULL))
        goto done;

    stage = L"pin original parent HANDLE";
    parent_handle = CreateFileW(parent,
        FILE_LIST_DIRECTORY | FILE_ADD_FILE | FILE_ADD_SUBDIRECTORY |
            FILE_READ_ATTRIBUTES | DELETE | SYNCHRONIZE,
        FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, NULL,
        OPEN_EXISTING, FILE_FLAG_BACKUP_SEMANTICS | FILE_FLAG_OPEN_REPARSE_POINT, NULL);
    if (parent_handle == INVALID_HANDLE_VALUE)
        goto done;

    stage = L"relocate original parent";
    if (!MoveFileExW(parent, moved, MOVEFILE_WRITE_THROUGH))
        goto done;
    if (_snwprintf_s(child, ARRAYSIZE(child), _TRUNCATE,
            L"%s\\reparse-parent-moved\\child", root_path) < 0)
        goto done;
    stage = L"replace original path with directory junction";
    if (!create_test_junction(parent, outside))
        goto done;

    stage = L"open child relative to retained original parent HANDLE";
    if (!raya_open_directory_chain(parent_handle, L"child", &pinned))
        goto done;
    stage = L"publish sentinel through pinned original object";
    if (!raya_publish_file_exclusive(root, pinned.handles[pinned.count - 1],
            L"sentinel.txt", sentinel, (DWORD)(sizeof(sentinel) - 1u), &committed) ||
        !committed)
        goto done;

    stage = L"reject path traversal through substituted junction";
    if (raya_open_directory_chain(root, L"reparse-parent\\child", &redirected)) {
        SetLastError(ERROR_INVALID_REPARSE_DATA);
        goto done;
    }
    stage = L"verify original object reached and junction target untouched";
    if (!read_equals(original_file, sentinel, (DWORD)(sizeof(sentinel) - 1u)) ||
        GetFileAttributesW(outside_file) != INVALID_FILE_ATTRIBUTES)
        goto done;
    ok = TRUE;

done:
    failure_error = GetLastError();
    (void)raya_close_handle_chain(&redirected);
    (void)raya_close_handle_chain(&pinned);
    if (parent_handle != INVALID_HANDLE_VALUE) CloseHandle(parent_handle);
    remove_file(original_file);
    (void)RemoveDirectoryW(parent); /* Removes only the junction itself. */
    (void)RemoveDirectoryW(child);
    (void)RemoveDirectoryW(moved);
    (void)RemoveDirectoryW(outside_child);
    (void)RemoveDirectoryW(outside);
    if (ok)
        printf("PASS pinned parent HANDLE resists intermediate directory-junction substitution\n");
    else
        wprintf(L"FAIL reparse substitution stage=%ls error=%lu\n", stage, failure_error);
    return ok;
}
static BOOL test_delete_pending_leaf_rejected(
    HANDLE staging_root, HANDLE parent, const wchar_t *parent_path)
{
    wchar_t file_path[MAX_PATH];
    HANDLE delete_handle = INVALID_HANDLE_VALUE;
    HANDLE opened = INVALID_HANDLE_VALUE;
    ULONGLONG size = 0;
    DWORD failure_error = ERROR_SUCCESS;
    FILE_DISPOSITION_INFO disposition;
    BOOL ok = FALSE, committed = FALSE;
    const wchar_t *stage = L"build path";
    const BYTE content[] = "delete-pending-target";

    if (_snwprintf_s(file_path, ARRAYSIZE(file_path), _TRUNCATE,
            L"%s\\delete-pending.txt", parent_path) < 0)
        goto done;
    stage = L"publish test leaf";
    if (!raya_publish_file_exclusive(staging_root, parent,
            L"delete-pending.txt", content, (DWORD)(sizeof(content) - 1u), &committed) ||
        !committed)
        goto done;
    stage = L"open delete-pending HANDLE";
    delete_handle = CreateFileW(file_path, DELETE | FILE_READ_ATTRIBUTES | SYNCHRONIZE,
        FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, NULL,
        OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL | FILE_FLAG_OPEN_REPARSE_POINT, NULL);
    if (delete_handle == INVALID_HANDLE_VALUE)
        goto done;
    disposition.DeleteFile = TRUE;
    stage = L"mark original leaf delete-pending";
    if (!SetFileInformationByHandle(delete_handle, FileDispositionInfo,
            &disposition, sizeof(disposition)))
        goto done;

    stage = L"reject new open of delete-pending leaf";
    if (raya_open_single_link_regular_file(parent, L"delete-pending.txt",
            64u, &opened, &size)) {
        SetLastError(ERROR_INVALID_DATA);
        goto done;
    }
    if (GetLastError() == ERROR_SUCCESS) {
        SetLastError(ERROR_INVALID_DATA);
        goto done;
    }
    (void)raya_close_owned_handle(&opened);
    stage = L"close delete-pending owner and verify deletion";
    if (!CloseHandle(delete_handle)) {
        delete_handle = INVALID_HANDLE_VALUE;
        goto done;
    }
    delete_handle = INVALID_HANDLE_VALUE;
    if (GetFileAttributesW(file_path) != INVALID_FILE_ATTRIBUTES)
        goto done;
    ok = TRUE;

done:
    failure_error = GetLastError();
    (void)raya_close_owned_handle(&opened);
    if (delete_handle != INVALID_HANDLE_VALUE) CloseHandle(delete_handle);
    if (!ok) remove_file(file_path);
    if (ok)
        printf("PASS delete-pending leaf cannot be reopened through the authorized parent HANDLE\n");
    else
        wprintf(L"FAIL delete-pending leaf stage=%ls error=%lu\n", stage, failure_error);
    return ok;
}
static BOOL test_metadata_leaf_replacement(
    HANDLE staging_root, HANDLE parent, const wchar_t *parent_path)
{
    wchar_t original_path[MAX_PATH], moved_path[MAX_PATH];
    HANDLE pinned_metadata = NULL, replacement_metadata = NULL;
    FILE_ID_INFO original_id, replacement_id;
    ULONGLONG original_size = 0, replacement_size = 0;
    BOOL committed = FALSE, ok = FALSE;
    DWORD failure_error = ERROR_SUCCESS;
    const wchar_t *stage = L"build metadata paths";
    const BYTE original[] = "metadata-original-object";
    const BYTE replacement[] = "metadata-replacement-object";

    ZeroMemory(&original_id, sizeof(original_id));
    ZeroMemory(&replacement_id, sizeof(replacement_id));
    if (_snwprintf_s(original_path, ARRAYSIZE(original_path), _TRUNCATE,
            L"%s\\metadata-race.txt", parent_path) < 0 ||
        _snwprintf_s(moved_path, ARRAYSIZE(moved_path), _TRUNCATE,
            L"%s\\metadata-race-moved.txt", parent_path) < 0)
        goto done;

    stage = L"publish original metadata object";
    if (!raya_publish_file_exclusive(staging_root, parent,
            L"metadata-race.txt", original, (DWORD)(sizeof(original) - 1u),
            &committed) || !committed)
        goto done;

    stage = L"pin metadata HANDLE";
    if (!raya_open_metadata_entry(parent, L"metadata-race.txt",
            &pinned_metadata, &original_size) ||
        original_size != sizeof(original) - 1u)
        goto done;

    stage = L"replace leaf path while metadata HANDLE remains open";
    if (!MoveFileExW(original_path, moved_path, MOVEFILE_WRITE_THROUGH))
        goto done;
    committed = FALSE;
    if (!raya_publish_file_exclusive(staging_root, parent,
            L"metadata-race.txt", replacement,
            (DWORD)(sizeof(replacement) - 1u), &committed) || !committed)
        goto done;

    stage = L"revalidate original metadata HANDLE identity";
    if (!GetFileInformationByHandleEx(pinned_metadata, FileIdInfo,
            &original_id, sizeof(original_id)))
        goto done;
    stage = L"open replacement metadata HANDLE";
    if (!raya_open_metadata_entry(parent, L"metadata-race.txt",
            &replacement_metadata, &replacement_size) ||
        replacement_size != sizeof(replacement) - 1u ||
        !GetFileInformationByHandleEx(replacement_metadata, FileIdInfo,
            &replacement_id, sizeof(replacement_id)) ||
        original_id.VolumeSerialNumber != replacement_id.VolumeSerialNumber ||
        memcmp(&original_id.FileId, &replacement_id.FileId,
            sizeof(original_id.FileId)) == 0)
        goto done;
    ok = TRUE;

done:
    failure_error = GetLastError();
    (void)raya_close_owned_handle(&pinned_metadata);
    (void)raya_close_owned_handle(&replacement_metadata);
    remove_file(original_path);
    remove_file(moved_path);
    if (ok)
        printf("PASS metadata HANDLE retains original leaf identity after path replacement\n");
    else
        wprintf(L"FAIL metadata leaf replacement stage=%ls error=%lu\n",
            stage, failure_error);
    return ok;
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
    RAYA_HANDLE_CHAIN protected_chain = { 0 };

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
    if (!raya_open_directory_chain(root, L"one\\two", &protected_chain) ||
        !SetHandleInformation(protected_chain.handles[protected_chain.count - 1],
            HANDLE_FLAG_PROTECT_FROM_CLOSE, HANDLE_FLAG_PROTECT_FROM_CLOSE) ||
        !raya_close_handle_chain(&protected_chain) ||
        protected_chain.handles != NULL || protected_chain.count != 0) goto done;
    printf("PASS handle-chain cleanup clears an owned protected-from-close flag and releases every HANDLE\n");
    if (_snwprintf_s(file_path, ARRAYSIZE(file_path), _TRUNCATE, L"%s\\one\\two", root_path) < 0 ||
        !test_metadata_leaf_replacement(root, chain.handles[chain.count - 1], file_path)) goto done;
    if (!test_pinned_parent_relocation(root, root_path)) goto done;
    if (!test_pinned_parent_reparse_substitution(root, root_path)) goto done;
    if (!test_delete_pending_leaf_rejected(root, chain.handles[chain.count - 1], file_path)) goto done;

    {
        RAYA_HANDLE_CHAIN injected = { 0 };
        raya_handle_chain_test_fail_next(RAYA_HANDLE_CHAIN_TEST_FAIL_AFTER_ALLOC);
        if (raya_open_directory_chain(root, L"one\\two", &injected) ||
            injected.handles != NULL || injected.count != 0 ||
            GetLastError() != ERROR_NOT_ENOUGH_MEMORY) goto done;
        printf("PASS handle-chain allocation failure leaves no owned allocation or HANDLE\n");

        raya_handle_chain_test_fail_next(RAYA_HANDLE_CHAIN_TEST_FAIL_AFTER_COMPONENT_OPEN);
        if (raya_open_directory_chain(root, L"one\\two", &injected) ||
            injected.handles != NULL || injected.count != 0 ||
            GetLastError() != ERROR_OPERATION_ABORTED) goto done;
        printf("PASS partial component acquisition failure closes every earlier HANDLE\n");

        if (!raya_open_directory_chain(root, L"one\\two", &injected)) goto done;
        raya_handle_chain_test_fail_next(RAYA_HANDLE_CHAIN_TEST_FAIL_CLOSE_ONCE);
        if (raya_close_handle_chain(&injected) ||
            injected.handles == NULL || injected.count != 2 ||
            GetLastError() != ERROR_GEN_FAILURE) goto done;
        printf("PASS injected close failure retains the chain ownership record for retry\n");
        if (!raya_close_handle_chain(&injected) ||
            injected.handles != NULL || injected.count != 0) goto done;
        printf("PASS close retry releases all retained chain resources exactly once\n");

        {
            RAYA_HANDLE_CHAIN deferred = { 0 };
            if (!raya_open_directory_chain(root, L"one\\two", &deferred)) goto done;
            raya_handle_chain_test_fail_close_attempts(5u);
            if (raya_close_handle_chain_deferred(&deferred) ||
                deferred.handles != NULL || deferred.count != 0)
                goto done;
            if (raya_drain_deferred_handle_cleanup() ||
                GetLastError() != ERROR_BUSY)
                goto done;
            if (!raya_drain_deferred_handle_cleanup())
                goto done;
            printf("PASS persistent close failures transfer chain ownership to deferred queue and drain on retry\n");
            {
                HANDLE owned = OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, FALSE, GetCurrentProcessId());
                HANDLE original = owned;
                DWORD flags = 0;
                if (owned == NULL) goto done;
                raya_handle_chain_test_fail_close_attempts(3u);
                if (raya_close_owned_handle_deferred(&owned) ||
                    owned != INVALID_HANDLE_VALUE ||
                    raya_drain_deferred_handle_cleanup() ||
                    !raya_drain_deferred_handle_cleanup())
                    goto done;
                if (GetHandleInformation(original, &flags) ||
                    GetLastError() != ERROR_INVALID_HANDLE)
                    goto done;
                printf("PASS persistent owned-HANDLE close failures retain and drain a standalone HANDLE\n");
            }
        }
    }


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

    {
        wchar_t parent_path[MAX_PATH], precommit_path[MAX_PATH];
        wchar_t postcommit_path[MAX_PATH];
        const wchar_t *last_separator;
        BYTE large_content[150000];
        const char *failure_stage = NULL;
        RAYA_PUBLISH_DIAGNOSTIC diagnostic;
        BOOL injected_committed = FALSE;
        DWORD attributes;
        if (wcscpy_s(parent_path, ARRAYSIZE(parent_path), file_path) != 0 ||
            (last_separator = wcsrchr(parent_path, (wchar_t)0x5c)) == NULL) goto done;
        parent_path[last_separator - parent_path] = 0;
        if (_snwprintf_s(precommit_path, ARRAYSIZE(precommit_path), _TRUNCATE,
                L"%ls\\precommit-fail.txt", parent_path) < 0 ||
            _snwprintf_s(postcommit_path, ARRAYSIZE(postcommit_path), _TRUNCATE,
                L"%ls\\postcommit-fail.txt", parent_path) < 0) goto done;
        memset(large_content, 0x6d, sizeof(large_content));

        ZeroMemory(&diagnostic, sizeof(diagnostic));
        raya_mutation_test_fail_next(RAYA_MUTATION_TEST_FAIL_AFTER_TEMP_CREATE);
        if (raya_publish_file_exclusive_ex(root, chain.handles[chain.count - 1],
                L"precommit-fail.txt", content, (DWORD)(sizeof(content) - 1u),
                &injected_committed, &failure_stage, &diagnostic) || injected_committed ||
            failure_stage == NULL || strcmp(failure_stage, "test-after-temp-create") != 0 ||
            _snwprintf_s(temp_path, ARRAYSIZE(temp_path), _TRUNCATE,
                L"%ls%c%ls", root_path, (wchar_t)0x5c, diagnostic.temp_leaf) < 0 ||
            GetFileAttributesW(precommit_path) != INVALID_FILE_ATTRIBUTES ||
            GetFileAttributesW(temp_path) != INVALID_FILE_ATTRIBUTES) goto done;
        printf("PASS pre-commit failure deletes private temp and leaves destination absent\n");

        ZeroMemory(&diagnostic, sizeof(diagnostic));
        failure_stage = NULL;
        injected_committed = FALSE;
        raya_mutation_test_fail_next(RAYA_MUTATION_TEST_FAIL_DURING_TEMP_WRITE);
        if (raya_publish_file_exclusive_ex(root, chain.handles[chain.count - 1],
                L"precommit-fail.txt", large_content, (DWORD)sizeof(large_content),
                &injected_committed, &failure_stage, &diagnostic) || injected_committed ||
            failure_stage == NULL || strcmp(failure_stage, "test-during-temp-write") != 0 ||
            _snwprintf_s(temp_path, ARRAYSIZE(temp_path), _TRUNCATE,
                L"%ls%c%ls", root_path, (wchar_t)0x5c, diagnostic.temp_leaf) < 0 ||
            GetFileAttributesW(precommit_path) != INVALID_FILE_ATTRIBUTES ||
            GetFileAttributesW(temp_path) != INVALID_FILE_ATTRIBUTES) goto done;
        printf("PASS mid-write failure deletes partial temp and leaves destination absent\n");

        ZeroMemory(&diagnostic, sizeof(diagnostic));
        failure_stage = NULL;
        injected_committed = FALSE;
        raya_mutation_test_fail_next(RAYA_MUTATION_TEST_FAIL_AFTER_RENAME);
        if (raya_publish_file_exclusive_ex(root, chain.handles[chain.count - 1],
                L"postcommit-fail.txt", content, (DWORD)(sizeof(content) - 1u),
                &injected_committed, &failure_stage, &diagnostic) || !injected_committed ||
            failure_stage == NULL || strcmp(failure_stage, "test-after-rename") != 0 ||
            !read_equals(postcommit_path, content, (DWORD)(sizeof(content) - 1u))) goto done;
        attributes = GetFileAttributesW(postcommit_path);
        if (attributes == INVALID_FILE_ATTRIBUTES ||
            (attributes & (FILE_ATTRIBUTE_HIDDEN | FILE_ATTRIBUTE_TEMPORARY)) !=
                (FILE_ATTRIBUTE_HIDDEN | FILE_ATTRIBUTE_TEMPORARY)) goto done;
        printf("PASS post-rename failure preserves committed destination and reports committed=true\n");
        remove_file(postcommit_path);
        SecureZeroMemory(large_content, sizeof(large_content));
    }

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
    committed = FALSE;
    if (raya_move_file_relative(chain.handles[chain.count - 1], L"hardlink-source.txt",
            chain.handles[chain.count - 1], L"hardlink-moved.txt", &committed) || committed)
        goto done;
    if (!read_equals(hardlink_path, content, (DWORD)(sizeof(content) - 1u)) ||
        !read_equals(alias_path, content, (DWORD)(sizeof(content) - 1u)))
        goto done;
    printf("PASS move rejects a multiply-linked leaf without changing either link\n");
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
            if (threads[i] == NULL) { close_threads(threads, i); goto done; }
        }
        close_threads(threads, WORKERS);
        {
            BOOL winner_bytes_match = FALSE;
            for (DWORD i = 0; i < WORKERS; ++i) {
                if (read_equals(race_path, values[i], args[i].length)) {
                    winner_bytes_match = TRUE;
                    break;
                }
            }
            if (successes != 1 || !winner_bytes_match) goto done;
        }
        printf("PASS eight concurrent publishers yield exactly one intact writer payload\n");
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
            if (threads[i] == NULL) { close_threads(threads, i); goto done; }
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
            if (threads[i] == NULL) { close_threads(threads, i); goto done; }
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


    (void)raya_close_handle_chain(&protected_chain);
    (void)raya_close_handle_chain(&chain);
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