#define _WIN32_WINNT 0x0602
#define WIN32_LEAN_AND_MEAN
#include "mutation-ops.h"
#include "handle-chain.h"
#include "relative-path.h"
#include <aclapi.h>

#include <winternl.h>
#include <objbase.h>
#include <string.h>
#include <stdlib.h>
#include <wchar.h>

#ifndef OBJ_DONT_REPARSE
#define OBJ_DONT_REPARSE 0x00001000L
#endif

#ifdef RAYA_MUTATION_TESTING
static volatile LONG g_mutation_test_failpoint;
void raya_mutation_test_fail_next(DWORD failpoint)
{
    InterlockedExchange(&g_mutation_test_failpoint, (LONG)failpoint);
}
static BOOL mutation_test_fail(DWORD failpoint)
{
    return InterlockedCompareExchange(&g_mutation_test_failpoint, 0,
        (LONG)failpoint) == (LONG)failpoint;
}
#else
static BOOL mutation_test_fail(DWORD failpoint)
{
    (void)failpoint;
    return FALSE;
}
#endif

typedef NTSTATUS (NTAPI *RayaNtCreateFileFn)(
    PHANDLE, ACCESS_MASK, POBJECT_ATTRIBUTES, PIO_STATUS_BLOCK,
    PLARGE_INTEGER, ULONG, ULONG, ULONG, ULONG, PVOID, ULONG);
typedef NTSTATUS (NTAPI *RayaNtSetInformationFileFn)(
    HANDLE, PIO_STATUS_BLOCK, PVOID, ULONG, FILE_INFORMATION_CLASS);
typedef ULONG (WINAPI *RayaRtlNtStatusToDosErrorFn)(NTSTATUS);

typedef struct RAYA_FILE_RENAME_INFORMATION_LOCAL {
    BOOLEAN ReplaceIfExists;
    HANDLE RootDirectory;
    ULONG FileNameLength;
    WCHAR FileName[1];
} RAYA_FILE_RENAME_INFORMATION_LOCAL;

static RayaNtCreateFileFn get_nt_create_file(void)
{
    HMODULE ntdll = GetModuleHandleW(L"ntdll.dll");
    return ntdll ? (RayaNtCreateFileFn)GetProcAddress(ntdll, "NtCreateFile") : NULL;
}

static RayaNtSetInformationFileFn get_nt_set_information_file(void)
{
    HMODULE ntdll = GetModuleHandleW(L"ntdll.dll");
    return ntdll ? (RayaNtSetInformationFileFn)GetProcAddress(ntdll, "NtSetInformationFile") : NULL;
}

static DWORD ntstatus_error(NTSTATUS status)
{
    HMODULE ntdll = GetModuleHandleW(L"ntdll.dll");
    RayaRtlNtStatusToDosErrorFn convert = ntdll
        ? (RayaRtlNtStatusToDosErrorFn)GetProcAddress(ntdll, "RtlNtStatusToDosError")
        : NULL;
    return convert ? convert(status) : ERROR_GEN_FAILURE;
}

static BOOL safe_leaf(const wchar_t *name)
{
    size_t count = 0;
    return name != NULL && raya_validate_relative_path(name, &count) && count == 1;
}

static BOOL validate_plain_directory(HANDLE directory)
{
    FILE_STANDARD_INFO standard;
    FILE_ATTRIBUTE_TAG_INFO tag;
    if (directory == NULL || directory == INVALID_HANDLE_VALUE ||
        GetFileType(directory) != FILE_TYPE_DISK ||
        !GetFileInformationByHandleEx(directory, FileStandardInfo,
            &standard, sizeof(standard)) ||
        !GetFileInformationByHandleEx(directory, FileAttributeTagInfo,
            &tag, sizeof(tag))) {
        if (GetLastError() == ERROR_SUCCESS) SetLastError(ERROR_INVALID_HANDLE);
        return FALSE;
    }
    if (!standard.Directory || standard.DeletePending ||
        (tag.FileAttributes & (FILE_ATTRIBUTE_DIRECTORY | FILE_ATTRIBUTE_REPARSE_POINT))
            != FILE_ATTRIBUTE_DIRECTORY) {
        SetLastError(ERROR_REPARSE_TAG_INVALID);
        return FALSE;
    }
    return TRUE;
}

static BOOL open_or_create_directory(
    HANDLE parent, const wchar_t *name, BOOL allow_existing,
    HANDLE *child, BOOL *created)
{
    RayaNtCreateFileFn nt = get_nt_create_file();
    UNICODE_STRING object_name;
    OBJECT_ATTRIBUTES attributes;
    IO_STATUS_BLOCK io;
    HANDLE result = INVALID_HANDLE_VALUE;
    NTSTATUS status;
    size_t chars;

    if (child == NULL || created == NULL || *child != NULL ||
        !validate_plain_directory(parent) || !safe_leaf(name)) {
        SetLastError(ERROR_INVALID_NAME);
        return FALSE;
    }
    if (nt == NULL) {
        SetLastError(ERROR_PROC_NOT_FOUND);
        return FALSE;
    }
    chars = wcslen(name);
    object_name.Buffer = (PWSTR)name;
    object_name.Length = (USHORT)(chars * sizeof(wchar_t));
    object_name.MaximumLength = object_name.Length;
    InitializeObjectAttributes(&attributes, &object_name,
        OBJ_CASE_INSENSITIVE | OBJ_DONT_REPARSE, parent, NULL);

    status = nt(&result,
        FILE_LIST_DIRECTORY | FILE_READ_ATTRIBUTES | FILE_ADD_FILE |
            FILE_ADD_SUBDIRECTORY | SYNCHRONIZE,
        &attributes, &io, NULL, FILE_ATTRIBUTE_DIRECTORY,
        FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE,
        FILE_CREATE,
        FILE_SYNCHRONOUS_IO_NONALERT | FILE_OPEN_REPARSE_POINT | FILE_DIRECTORY_FILE,
        NULL, 0);
    if (status >= 0) {
        *created = TRUE;
    } else if ((ULONG)status == 0xC0000035UL && allow_existing) {
        status = nt(&result,
            FILE_LIST_DIRECTORY | FILE_READ_ATTRIBUTES | SYNCHRONIZE,
            &attributes, &io, NULL, FILE_ATTRIBUTE_NORMAL,
            FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE,
            FILE_OPEN,
            FILE_SYNCHRONOUS_IO_NONALERT | FILE_OPEN_REPARSE_POINT | FILE_DIRECTORY_FILE,
            NULL, 0);
        if (status < 0) {
            SetLastError(ntstatus_error(status));
            return FALSE;
        }
        *created = FALSE;
    } else {
        SetLastError(ntstatus_error(status));
        return FALSE;
    }
    if (!validate_plain_directory(result)) {
        DWORD error = GetLastError();
        (void)raya_close_owned_handle_deferred(&result);
        SetLastError(error);
        return FALSE;
    }
    *child = result;
    return TRUE;
}

static BOOL split_relative_path(
    const wchar_t *relative_path,
    wchar_t parent_path[32761],
    wchar_t leaf[256])
{
    size_t components = 0;
    size_t length;
    size_t leaf_start = 0;
    if (!raya_validate_relative_path(relative_path, &components) ||
        components == 0) {
        SetLastError(ERROR_INVALID_NAME);
        return FALSE;
    }
    length = wcslen(relative_path);
    for (size_t i = length; i > 0; --i) {
        if (relative_path[i - 1] == L'\\') {
            leaf_start = i;
            break;
        }
    }
    size_t parent_length = leaf_start == 0 ? 0 : leaf_start - 1;
    size_t leaf_length = length - leaf_start;
    if (leaf_length == 0 || leaf_length > 255 || parent_length >= 32761) {
        SetLastError(ERROR_INVALID_NAME);
        return FALSE;
    }
    if (parent_length != 0)
        memcpy(parent_path, relative_path, parent_length * sizeof(wchar_t));
    parent_path[parent_length] = L'\0';
    memcpy(leaf, relative_path + leaf_start, leaf_length * sizeof(wchar_t));
    leaf[leaf_length] = L'\0';
    return TRUE;
}

static BOOL mark_delete(HANDLE file)
{
    FILE_DISPOSITION_INFO disposition;
    disposition.DeleteFile = TRUE;
    return SetFileInformationByHandle(file, FileDispositionInfo,
        &disposition, sizeof(disposition));
}

BOOL raya_publish_file_exclusive_ex(
    HANDLE staging_parent, HANDLE destination_parent,
    const wchar_t *destination_leaf, const void *data,
    DWORD data_length, BOOL *committed, const char **failure_stage,
    RAYA_PUBLISH_DIAGNOSTIC *diagnostic)
{
    RayaNtCreateFileFn nt_create = get_nt_create_file();
    RayaNtSetInformationFileFn nt_set = get_nt_set_information_file();
    GUID guid;
    wchar_t temp_leaf[64];
    UNICODE_STRING temp_name;
    OBJECT_ATTRIBUTES attributes;
    IO_STATUS_BLOCK io;
    HANDLE temp = INVALID_HANDLE_VALUE;
    FILE_STANDARD_INFO standard;
    FILE_ATTRIBUTE_TAG_INFO tag;
    BOOL ok = FALSE;
    BOOL delete_marked = FALSE;
    DWORD error = ERROR_SUCCESS;
    size_t rename_bytes = 0;
    RAYA_FILE_RENAME_INFORMATION_LOCAL *rename_info = NULL;

    if (committed != NULL) *committed = FALSE;
    if (diagnostic != NULL) ZeroMemory(diagnostic, sizeof(*diagnostic));
    if (failure_stage != NULL) *failure_stage = "validate";
    if (committed == NULL || !validate_plain_directory(staging_parent) ||
        !validate_plain_directory(destination_parent) || !safe_leaf(destination_leaf) || (data_length != 0 && data == NULL) ||
        data_length > 32u * 1024u * 1024u) {
        SetLastError(ERROR_INVALID_PARAMETER);
        return FALSE;
    }
    if (nt_create == NULL || nt_set == NULL) {
        SetLastError(ERROR_PROC_NOT_FOUND);
        return FALSE;
    }
    if (CoCreateGuid(&guid) != S_OK) {
        SetLastError(ERROR_GEN_FAILURE);
        return FALSE;
    }
    if (_snwprintf_s(temp_leaf, ARRAYSIZE(temp_leaf), _TRUNCATE,
        L".raya-%08lX%04X%04X%02X%02X%02X%02X%02X%02X%02X%02X.tmp",
        (unsigned long)guid.Data1, (unsigned int)guid.Data2,
        (unsigned int)guid.Data3, (unsigned int)guid.Data4[0],
        (unsigned int)guid.Data4[1], (unsigned int)guid.Data4[2],
        (unsigned int)guid.Data4[3], (unsigned int)guid.Data4[4],
        (unsigned int)guid.Data4[5], (unsigned int)guid.Data4[6],
        (unsigned int)guid.Data4[7]) < 0) {
        SetLastError(ERROR_INVALID_NAME);
        return FALSE;
    }
    if (diagnostic != NULL) {
        (void)wcscpy_s(diagnostic->temp_leaf, ARRAYSIZE(diagnostic->temp_leaf), temp_leaf);
        (void)wcscpy_s(diagnostic->destination_leaf,
            ARRAYSIZE(diagnostic->destination_leaf), destination_leaf);
    }
    temp_name.Buffer = temp_leaf;
    temp_name.Length = (USHORT)(wcslen(temp_leaf) * sizeof(wchar_t));
    temp_name.MaximumLength = temp_name.Length;
    InitializeObjectAttributes(&attributes, &temp_name,
        OBJ_CASE_INSENSITIVE | OBJ_DONT_REPARSE, staging_parent, NULL);

    if (failure_stage != NULL) *failure_stage = "create-temp";
    NTSTATUS status = nt_create(&temp,
        FILE_WRITE_DATA | FILE_READ_ATTRIBUTES | FILE_WRITE_ATTRIBUTES | DELETE | SYNCHRONIZE,
        &attributes, &io, NULL, FILE_ATTRIBUTE_HIDDEN | FILE_ATTRIBUTE_TEMPORARY,
        FILE_SHARE_READ, FILE_CREATE,
        FILE_SYNCHRONOUS_IO_NONALERT | FILE_OPEN_REPARSE_POINT | FILE_NON_DIRECTORY_FILE,
        NULL, 0);
    if (status < 0) {
        SetLastError(ntstatus_error(status));
        return FALSE;
    }

    {
        if (mutation_test_fail(RAYA_MUTATION_TEST_FAIL_AFTER_TEMP_CREATE)) {
            if (failure_stage != NULL) *failure_stage = "test-after-temp-create";
            error = ERROR_WRITE_FAULT;
            goto done;
        }
        if (failure_stage != NULL) *failure_stage = "write-temp";
        const BYTE *cursor = (const BYTE *)data;
        DWORD remaining = data_length;
        while (remaining != 0) {
            DWORD written = 0;
            DWORD amount = remaining > 65536u ? 65536u : remaining;
            if (!WriteFile(temp, cursor, amount, &written, NULL) ||
                written != amount) {
                error = GetLastError();
                if (error == ERROR_SUCCESS) error = ERROR_WRITE_FAULT;
                goto done;
            }
            cursor += written;
            remaining -= written;
            if (mutation_test_fail(RAYA_MUTATION_TEST_FAIL_DURING_TEMP_WRITE)) {
                if (failure_stage != NULL) *failure_stage = "test-during-temp-write";
                error = ERROR_WRITE_FAULT;
                goto done;
            }
        }
    }
    if (failure_stage != NULL) *failure_stage = "flush-temp-and-validate";
    if (!FlushFileBuffers(temp) ||
        !GetFileInformationByHandleEx(temp, FileStandardInfo,
            &standard, sizeof(standard)) ||
        !GetFileInformationByHandleEx(temp, FileAttributeTagInfo,
            &tag, sizeof(tag))) {
        error = GetLastError();
        goto done;
    }
    if (standard.Directory || standard.DeletePending ||
        standard.NumberOfLinks != 1 ||
        standard.EndOfFile.QuadPart != (LONGLONG)data_length ||
        (tag.FileAttributes & (FILE_ATTRIBUTE_DIRECTORY | FILE_ATTRIBUTE_REPARSE_POINT)) != 0) {
        error = ERROR_ACCESS_DENIED;
        goto done;
    }

    rename_bytes = FIELD_OFFSET(RAYA_FILE_RENAME_INFORMATION_LOCAL, FileName) +
        wcslen(destination_leaf) * sizeof(wchar_t);
    rename_info = (RAYA_FILE_RENAME_INFORMATION_LOCAL *)calloc(rename_bytes, 1);
    if (rename_info == NULL) {
        error = ERROR_OUTOFMEMORY;
        goto done;
    }
    rename_info->ReplaceIfExists = FALSE;
    rename_info->RootDirectory = destination_parent;
    rename_info->FileNameLength = (ULONG)(wcslen(destination_leaf) * sizeof(wchar_t));
    memcpy(rename_info->FileName, destination_leaf, rename_info->FileNameLength);
    if (failure_stage != NULL) *failure_stage = "rename-temp-to-destination";
    /* Diagnostic-only capture of the exact source object before rename. */
    if (diagnostic != NULL) {
        BY_HANDLE_FILE_INFORMATION id_info;
        FILE_STANDARD_INFO source_info;
        if (GetFileInformationByHandle(temp, &id_info)) {
            diagnostic->temp_volume_serial = id_info.dwVolumeSerialNumber;
            diagnostic->temp_file_index_high = id_info.nFileIndexHigh;
            diagnostic->temp_file_index_low = id_info.nFileIndexLow;
        }
        if (GetFileInformationByHandleEx(temp, FileStandardInfo, &source_info, sizeof(source_info)) &&
            source_info.EndOfFile.QuadPart >= 0)
            diagnostic->temp_size = (ULONGLONG)source_info.EndOfFile.QuadPart;
    }
    ZeroMemory(&io, sizeof(io));
    status = nt_set(temp, &io, rename_info, (ULONG)rename_bytes,
        (FILE_INFORMATION_CLASS)10);
    if (status < 0) {
        if (diagnostic != NULL) {
            diagnostic->native_status = (DWORD)status;
            diagnostic->io_information = (ULONG_PTR)io.Information;
        }
        error = ntstatus_error(status);
        goto done;
    }
    *committed = TRUE;
    {
        if (mutation_test_fail(RAYA_MUTATION_TEST_FAIL_AFTER_RENAME)) {
            if (failure_stage != NULL) *failure_stage = "test-after-rename";
            error = ERROR_WRITE_FAULT;
            goto done;
        }
        if (failure_stage != NULL) *failure_stage = "clear-temp-attributes";
        FILE_BASIC_INFO basic;
        if (!GetFileInformationByHandleEx(temp, FileBasicInfo, &basic, sizeof(basic))) {
            error = GetLastError();
            goto done;
        }
        basic.FileAttributes &= ~(FILE_ATTRIBUTE_HIDDEN | FILE_ATTRIBUTE_TEMPORARY);
        if (basic.FileAttributes == 0) basic.FileAttributes = FILE_ATTRIBUTE_NORMAL;
        if (!SetFileInformationByHandle(temp, FileBasicInfo, &basic, sizeof(basic))) {
            error = GetLastError();
            goto done;
        }
    }
    ok = TRUE;

done:
    if (!ok && !*committed && temp != INVALID_HANDLE_VALUE) {
        delete_marked = mark_delete(temp);
        if (!delete_marked && error == ERROR_SUCCESS) error = GetLastError();
    }
    if (temp != INVALID_HANDLE_VALUE && !raya_close_owned_handle_deferred(&temp)) {
        if (error == ERROR_SUCCESS) error = GetLastError();
        ok = FALSE;
    }
    if (rename_info != NULL) {
        SecureZeroMemory(rename_info, rename_bytes);
        free(rename_info);
    }
    if (!ok) {
        SetLastError(error != ERROR_SUCCESS ? error : ERROR_GEN_FAILURE);
        return FALSE;
    }
    return TRUE;
}

BOOL raya_publish_file_exclusive(HANDLE staging_parent, HANDLE destination_parent, const wchar_t *destination_leaf, const void *data, DWORD data_length, BOOL *committed)
{
    return raya_publish_file_exclusive_ex(staging_parent, destination_parent, destination_leaf, data, data_length, committed, NULL, NULL);
}

BOOL raya_create_directory_path_relative(
    HANDLE root, const wchar_t *relative_path, BOOL recursive,
    DWORD *created_count, DWORD *existing_count, BOOL *committed)
{
    wchar_t *path_copy = NULL;
    HANDLE current = INVALID_HANDLE_VALUE;
    HANDLE pending_child = INVALID_HANDLE_VALUE;
    RAYA_HANDLE_CHAIN chain = { 0 };
    BOOL current_owned = FALSE;
    BOOL ok = FALSE;
    DWORD error = ERROR_SUCCESS;
    size_t components = 0;
    DWORD created = 0, existing = 0;

    if (created_count != NULL) *created_count = 0;
    if (existing_count != NULL) *existing_count = 0;
    if (committed != NULL) *committed = FALSE;
    if (created_count == NULL || existing_count == NULL || committed == NULL ||
        !validate_plain_directory(root) ||
        !raya_validate_relative_path(relative_path, &components) ||
        components == 0 || components > 256u) {
        SetLastError(ERROR_INVALID_NAME);
        return FALSE;
    }
    path_copy = _wcsdup(relative_path);
    if (path_copy == NULL) {
        SetLastError(ERROR_OUTOFMEMORY);
        return FALSE;
    }

    if (!recursive && components > 1u) {
        wchar_t *last = wcsrchr(path_copy, L'\\');
        if (last == NULL) {
            SetLastError(ERROR_INVALID_NAME);
            goto done;
        }
        *last = L'\0';
        if (!raya_open_directory_chain(root, path_copy, &chain)) goto done;
        current = chain.handles[chain.count - 1];
        chain.handles[chain.count - 1] = INVALID_HANDLE_VALUE;
        current_owned = TRUE;
        if (!raya_close_handle_chain_deferred(&chain)) { error = GetLastError(); goto done; }
        wchar_t *leaf = last + 1;
        HANDLE child = NULL;
        BOOL was_created = FALSE;
        if (!open_or_create_directory(current, leaf, FALSE, &child, &was_created))
            goto done;
        if (was_created) created++; else existing++;
        *committed = was_created;
        if (current_owned && !raya_close_owned_handle_deferred(&current)) {
            error = GetLastError();
            pending_child = child;
            goto done;
        }
        current_owned = FALSE;
        current = child;
        current_owned = TRUE;
        ok = TRUE;
        goto done;
    }

    current = root;
    wchar_t *part = path_copy;
    for (;;) {
        wchar_t *separator = wcschr(part, L'\\');
        BOOL final_component = separator == NULL;
        if (separator != NULL) *separator = L'\0';
        HANDLE child = NULL;
        BOOL was_created = FALSE;
        if (!open_or_create_directory(current, part, recursive ? TRUE : FALSE,
                &child, &was_created)) {
            goto done;
        }
        if (was_created) created++; else existing++;
        if (current_owned && !raya_close_owned_handle_deferred(&current)) {
            error = GetLastError();
            pending_child = child;
            goto done;
        }
        current_owned = FALSE;
        current = child;
        current_owned = TRUE;
        if (final_component) break;
        part = separator + 1;
    }
    *committed = created != 0;
    ok = TRUE;

done:
    if (!ok && error == ERROR_SUCCESS) error = GetLastError();
    if (pending_child != INVALID_HANDLE_VALUE &&
        !raya_close_owned_handle_deferred(&pending_child)) {
        if (ok) ok = FALSE;
        if (error == ERROR_SUCCESS) error = GetLastError();
    }
    if (current_owned && current != INVALID_HANDLE_VALUE &&
        !raya_close_owned_handle_deferred(&current)) {
        if (ok) ok = FALSE;
        if (error == ERROR_SUCCESS) error = GetLastError();
    }
    if (!raya_close_handle_chain_deferred(&chain)) {
        if (ok) ok = FALSE;
        if (error == ERROR_SUCCESS) error = GetLastError();
    }
    free(path_copy);
    *created_count = created;
    *existing_count = existing;
    if (!ok && created != 0) *committed = TRUE;
    if (!ok) SetLastError(error != ERROR_SUCCESS ? error : ERROR_GEN_FAILURE);
    return ok;
}

static BOOL mutation_temp_name(const wchar_t *name)
{
    if (name == NULL || wcslen(name) != 42u ||
        wcsncmp(name, L".raya-", 6u) != 0 ||
        wcscmp(name + 38u, L".tmp") != 0) return FALSE;
    for (size_t i = 6u; i < 38u; ++i) {
        wchar_t ch = name[i];
        if (!((ch >= L'0' && ch <= L'9') ||
              (ch >= L'a' && ch <= L'f') ||
              (ch >= L'A' && ch <= L'F'))) return FALSE;
    }
    return TRUE;
}

BOOL raya_cleanup_orphan_mutation_files(
    HANDLE staging_parent, PSID service_sid, DWORD *removed_count)
{
    RayaNtCreateFileFn nt = get_nt_create_file();
    BOOL restart = TRUE;
    DWORD removed = 0;
    if (removed_count != NULL) *removed_count = 0;
    if (removed_count == NULL || service_sid == NULL ||
        !IsValidSid(service_sid) || !validate_plain_directory(staging_parent) || nt == NULL) {
        SetLastError(ERROR_INVALID_PARAMETER);
        return FALSE;
    }

    for (;;) {
        RAYA_DIRECTORY_PAGE page = { 0 };
        BOOL done;
        if (!raya_enumerate_directory_page(staging_parent, 1024u, restart, &page)) {
            DWORD enum_error = GetLastError();
            raya_free_directory_page(&page);
            SetLastError(enum_error);
            return FALSE;
        }
        restart = FALSE;
        done = page.done;
        for (size_t i = 0; i < page.count; ++i) {
            const RAYA_DIRECTORY_ENTRY *entry = &page.entries[i];
            UNICODE_STRING name;
            OBJECT_ATTRIBUTES attributes;
            IO_STATUS_BLOCK io;
            HANDLE file = INVALID_HANDLE_VALUE;
            FILE_STANDARD_INFO standard;
            FILE_ATTRIBUTE_TAG_INFO tag;
            PSECURITY_DESCRIPTOR descriptor = NULL;
            PSID owner = NULL;
            DWORD security_status;
            NTSTATUS status;
            BOOL deleted;
            DWORD error;

            if (!mutation_temp_name(entry->name)) continue;
            if ((entry->attributes & (FILE_ATTRIBUTE_DIRECTORY | FILE_ATTRIBUTE_REPARSE_POINT)) != 0 ||
                (entry->attributes & (FILE_ATTRIBUTE_HIDDEN | FILE_ATTRIBUTE_TEMPORARY)) !=
                    (FILE_ATTRIBUTE_HIDDEN | FILE_ATTRIBUTE_TEMPORARY)) {
                raya_free_directory_page(&page);
                SetLastError(ERROR_ACCESS_DENIED);
                return FALSE;
            }
            name.Buffer = (PWSTR)entry->name;
            name.Length = (USHORT)(wcslen(entry->name) * sizeof(wchar_t));
            name.MaximumLength = name.Length;
            InitializeObjectAttributes(&attributes, &name,
                OBJ_CASE_INSENSITIVE | OBJ_DONT_REPARSE, staging_parent, NULL);
            status = nt(&file,
                DELETE | READ_CONTROL | FILE_READ_ATTRIBUTES | SYNCHRONIZE,
                &attributes, &io, NULL, FILE_ATTRIBUTE_NORMAL,
                FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE,
                FILE_OPEN,
                FILE_SYNCHRONOUS_IO_NONALERT | FILE_OPEN_REPARSE_POINT | FILE_NON_DIRECTORY_FILE,
                NULL, 0);
            if (status < 0) {
                raya_free_directory_page(&page);
                SetLastError(ntstatus_error(status));
                return FALSE;
            }
            if (!GetFileInformationByHandleEx(file, FileStandardInfo,
                    &standard, sizeof(standard)) ||
                !GetFileInformationByHandleEx(file, FileAttributeTagInfo,
                    &tag, sizeof(tag))) {
                error = GetLastError();
                (void)raya_close_owned_handle_deferred(&file);
                raya_free_directory_page(&page);
                SetLastError(error);
                return FALSE;
            }
            if (standard.Directory || standard.DeletePending ||
                standard.NumberOfLinks != 1 || standard.EndOfFile.QuadPart < 0 ||
                standard.EndOfFile.QuadPart > 32LL * 1024LL * 1024LL ||
                (tag.FileAttributes & (FILE_ATTRIBUTE_DIRECTORY | FILE_ATTRIBUTE_REPARSE_POINT)) != 0 ||
                (tag.FileAttributes & (FILE_ATTRIBUTE_HIDDEN | FILE_ATTRIBUTE_TEMPORARY)) !=
                    (FILE_ATTRIBUTE_HIDDEN | FILE_ATTRIBUTE_TEMPORARY)) {
                (void)raya_close_owned_handle_deferred(&file);
                raya_free_directory_page(&page);
                SetLastError(ERROR_ACCESS_DENIED);
                return FALSE;
            }
            security_status = GetSecurityInfo(file, SE_FILE_OBJECT,
                OWNER_SECURITY_INFORMATION, &owner, NULL, NULL, NULL, &descriptor);
            if (security_status != ERROR_SUCCESS || owner == NULL ||
                !EqualSid(owner, service_sid)) {
                if (descriptor != NULL) LocalFree(descriptor);
                (void)raya_close_owned_handle_deferred(&file);
                raya_free_directory_page(&page);
                SetLastError(security_status != ERROR_SUCCESS
                    ? security_status : ERROR_ACCESS_DENIED);
                return FALSE;
            }
            LocalFree(descriptor);
            {
                FILE_DISPOSITION_INFO disposition;
                disposition.DeleteFile = TRUE;
                deleted = SetFileInformationByHandle(file, FileDispositionInfo,
                    &disposition, sizeof(disposition));
            }
            if (!deleted) {
                error = GetLastError();
                (void)raya_close_owned_handle_deferred(&file);
                raya_free_directory_page(&page);
                SetLastError(error);
                return FALSE;
            }
            if (!raya_close_owned_handle_deferred(&file)) {
                error = GetLastError();
                raya_free_directory_page(&page);
                SetLastError(error);
                return FALSE;
            }
            ++removed;
        }
        raya_free_directory_page(&page);
        if (done) break;
    }
    *removed_count = removed;
    return TRUE;
}

BOOL raya_move_file_relative(
    HANDLE source_parent, const wchar_t *source_leaf,
    HANDLE destination_parent, const wchar_t *destination_leaf,
    BOOL *committed)
{
    RayaNtCreateFileFn nt_create = get_nt_create_file();
    RayaNtSetInformationFileFn nt_set = get_nt_set_information_file();
    FILE_ID_INFO source_volume, destination_volume;
    FILE_STANDARD_INFO standard;
    FILE_ATTRIBUTE_TAG_INFO tag;
    UNICODE_STRING source_name;
    OBJECT_ATTRIBUTES attributes;
    IO_STATUS_BLOCK io;
    HANDLE source = INVALID_HANDLE_VALUE;
    RAYA_FILE_RENAME_INFORMATION_LOCAL *rename_info = NULL;
    size_t rename_bytes = 0;
    BOOL ok = FALSE;
    DWORD error = ERROR_SUCCESS;
    NTSTATUS status;

    if (committed != NULL) *committed = FALSE;
    if (committed == NULL || !validate_plain_directory(source_parent) ||
        !validate_plain_directory(destination_parent) ||
        !safe_leaf(source_leaf) || !safe_leaf(destination_leaf)) {
        SetLastError(ERROR_INVALID_PARAMETER);
        return FALSE;
    }
    if (nt_create == NULL || nt_set == NULL) {
        SetLastError(ERROR_PROC_NOT_FOUND);
        return FALSE;
    }
    if (!GetFileInformationByHandleEx(source_parent, FileIdInfo,
            &source_volume, sizeof(source_volume)) ||
        !GetFileInformationByHandleEx(destination_parent, FileIdInfo,
            &destination_volume, sizeof(destination_volume))) return FALSE;
    if (source_volume.VolumeSerialNumber != destination_volume.VolumeSerialNumber) {
        SetLastError(ERROR_NOT_SAME_DEVICE);
        return FALSE;
    }

    source_name.Buffer = (PWSTR)source_leaf;
    source_name.Length = (USHORT)(wcslen(source_leaf) * sizeof(wchar_t));
    source_name.MaximumLength = source_name.Length;
    InitializeObjectAttributes(&attributes, &source_name,
        OBJ_CASE_INSENSITIVE | OBJ_DONT_REPARSE, source_parent, NULL);
    status = nt_create(&source,
        DELETE | FILE_READ_ATTRIBUTES | SYNCHRONIZE,
        &attributes, &io, NULL, FILE_ATTRIBUTE_NORMAL,
        FILE_SHARE_READ | FILE_SHARE_WRITE, FILE_OPEN,
        FILE_SYNCHRONOUS_IO_NONALERT | FILE_OPEN_REPARSE_POINT | FILE_NON_DIRECTORY_FILE,
        NULL, 0);
    if (status < 0) {
        SetLastError(ntstatus_error(status));
        return FALSE;
    }
    if (!GetFileInformationByHandleEx(source, FileAttributeTagInfo,
            &tag, sizeof(tag)) ||
        !GetFileInformationByHandleEx(source, FileStandardInfo,
            &standard, sizeof(standard))) {
        error = GetLastError();
        goto done;
    }
    if (standard.Directory || standard.DeletePending || standard.NumberOfLinks != 1 ||
        (tag.FileAttributes & (FILE_ATTRIBUTE_DIRECTORY | FILE_ATTRIBUTE_REPARSE_POINT)) != 0) {
        error = ERROR_ACCESS_DENIED;
        goto done;
    }

    rename_bytes = FIELD_OFFSET(RAYA_FILE_RENAME_INFORMATION_LOCAL, FileName) +
        wcslen(destination_leaf) * sizeof(wchar_t);
    rename_info = (RAYA_FILE_RENAME_INFORMATION_LOCAL *)calloc(rename_bytes, 1);
    if (rename_info == NULL) {
        error = ERROR_OUTOFMEMORY;
        goto done;
    }
    rename_info->ReplaceIfExists = FALSE;
    rename_info->RootDirectory = destination_parent;
    rename_info->FileNameLength = (ULONG)(wcslen(destination_leaf) * sizeof(wchar_t));
    memcpy(rename_info->FileName, destination_leaf, rename_info->FileNameLength);
    status = nt_set(source, &io, rename_info, (ULONG)rename_bytes,
        (FILE_INFORMATION_CLASS)10);
    if (status < 0) {
        error = ntstatus_error(status);
        goto done;
    }
    *committed = TRUE;
    ok = TRUE;

done:
    if (source != INVALID_HANDLE_VALUE && !raya_close_owned_handle_deferred(&source)) {
        if (error == ERROR_SUCCESS) error = GetLastError();
        ok = FALSE;
    }
    if (rename_info != NULL) {
        SecureZeroMemory(rename_info, rename_bytes);
        free(rename_info);
    }
    if (!ok) SetLastError(error != ERROR_SUCCESS ? error : ERROR_GEN_FAILURE);
    return ok;
}
