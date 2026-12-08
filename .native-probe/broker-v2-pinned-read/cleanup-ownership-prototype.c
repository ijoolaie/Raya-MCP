#define UNICODE
#define _UNICODE
#define _WIN32_WINNT 0x0601
#include <windows.h>
#include <winternl.h>
#include <aclapi.h>
#include <sddl.h>
#include <objbase.h>
#include <stdio.h>
#include <wchar.h>
#include <string.h>

#ifndef OBJ_DONT_REPARSE
#define OBJ_DONT_REPARSE 0x00001000L
#endif

typedef NTSTATUS (NTAPI *NtCreateFileFn)(
    PHANDLE, ACCESS_MASK, POBJECT_ATTRIBUTES, PIO_STATUS_BLOCK,
    PLARGE_INTEGER, ULONG, ULONG, ULONG, ULONG, PVOID, ULONG);
typedef ULONG (WINAPI *RtlNtStatusToDosErrorFn)(NTSTATUS);

typedef enum OWNED_RESULT {
    OWNED_RESULT_OK = 0,
    OWNED_RESULT_COLLISION,
    OWNED_RESULT_INVALID,
    OWNED_RESULT_IO_ERROR,
    OWNED_RESULT_RETAINED_ORPHAN
} OWNED_RESULT;

typedef enum WRITE_FAULT {
    WRITE_FAULT_NONE = 0,
    WRITE_FAULT_BEFORE_WRITE,
    WRITE_FAULT_BEFORE_FLUSH
} WRITE_FAULT;

typedef struct OWNED_FILE {
    HANDLE handle;
    DWORD volume_serial;
    DWORD file_index_high;
    DWORD file_index_low;
    DWORD attributes;
    PSID owner_sid;
    DWORD owner_sid_bytes;
    PACL dacl;
    DWORD dacl_bytes;
} OWNED_FILE;

static void set_nt_error(NTSTATUS status)
{
    HMODULE ntdll = GetModuleHandleW(L"ntdll.dll");
    RtlNtStatusToDosErrorFn convert = ntdll
        ? (RtlNtStatusToDosErrorFn)GetProcAddress(ntdll, "RtlNtStatusToDosError")
        : NULL;
    SetLastError(convert ? convert(status) : ERROR_GEN_FAILURE);
}

static BOOL valid_leaf(const wchar_t *leaf)
{
    size_t n, i;
    if (leaf == NULL)
        return FALSE;
    n = wcslen(leaf);
    if (n == 0 || n > 255 || leaf[n - 1] == L'.')
        return FALSE;
    if (wcscmp(leaf, L".") == 0 || wcscmp(leaf, L"..") == 0)
        return FALSE;
    for (i = 0; i < n; ++i) {
        wchar_t ch = leaf[i];
        BOOL allowed = (ch >= L'a' && ch <= L'z') ||
            (ch >= L'A' && ch <= L'Z') ||
            (ch >= L'0' && ch <= L'9') ||
            ch == L'.' || ch == L'_' || ch == L'-';
        if (!allowed)
            return FALSE;
    }
    return TRUE;
}

static BOOL validate_parent(HANDLE parent)
{
    FILE_ATTRIBUTE_TAG_INFO tag;
    FILE_STANDARD_INFO standard;
    return parent != INVALID_HANDLE_VALUE &&
        GetFileType(parent) == FILE_TYPE_DISK &&
        GetFileInformationByHandleEx(parent, FileAttributeTagInfo, &tag, sizeof(tag)) &&
        GetFileInformationByHandleEx(parent, FileStandardInfo, &standard, sizeof(standard)) &&
        standard.Directory && !standard.DeletePending &&
        !(tag.FileAttributes & FILE_ATTRIBUTE_REPARSE_POINT);
}

static void free_owned_file(OWNED_FILE *owned)
{
    if (owned->owner_sid != NULL)
        LocalFree(owned->owner_sid);
    if (owned->dacl != NULL)
        LocalFree(owned->dacl);
    owned->owner_sid = NULL;
    owned->owner_sid_bytes = 0;
    owned->dacl = NULL;
    owned->dacl_bytes = 0;
}

static BOOL capture_owned_identity(OWNED_FILE *owned)
{
    BY_HANDLE_FILE_INFORMATION basic;
    FILE_ATTRIBUTE_TAG_INFO tag;
    FILE_STANDARD_INFO standard;
    PSECURITY_DESCRIPTOR descriptor = NULL;
    PSID owner = NULL;
    PACL dacl = NULL;
    BOOL dacl_present = FALSE, dacl_defaulted = FALSE;
    DWORD error;

    if (GetFileType(owned->handle) != FILE_TYPE_DISK ||
        !GetFileInformationByHandle(owned->handle, &basic) ||
        !GetFileInformationByHandleEx(owned->handle, FileAttributeTagInfo,
                                      &tag, sizeof(tag)) ||
        !GetFileInformationByHandleEx(owned->handle, FileStandardInfo,
                                      &standard, sizeof(standard)) ||
        standard.Directory || standard.DeletePending ||
        (tag.FileAttributes & FILE_ATTRIBUTE_REPARSE_POINT) ||
        standard.NumberOfLinks != 1) {
        SetLastError(ERROR_ACCESS_DENIED);
        return FALSE;
    }

    error = GetSecurityInfo(owned->handle, SE_FILE_OBJECT,
        OWNER_SECURITY_INFORMATION | DACL_SECURITY_INFORMATION,
        &owner, NULL, &dacl, NULL, &descriptor);
    if (error != ERROR_SUCCESS) {
        SetLastError(error);
        return FALSE;
    }
    if (owner == NULL ||
        !GetSecurityDescriptorDacl(descriptor, &dacl_present, &dacl, &dacl_defaulted) ||
        !dacl_present || dacl == NULL) {
        if (descriptor != NULL)
            LocalFree(descriptor);
        SetLastError(ERROR_ACCESS_DENIED);
        return FALSE;
    }

    owned->owner_sid_bytes = GetLengthSid(owner);
    owned->owner_sid = (PSID)LocalAlloc(LMEM_FIXED, owned->owner_sid_bytes);
    if (owned->owner_sid == NULL ||
        !CopySid(owned->owner_sid_bytes, owned->owner_sid, owner)) {
        if (descriptor != NULL)
            LocalFree(descriptor);
        free_owned_file(owned);
        return FALSE;
    }

    ACL_SIZE_INFORMATION acl_info;
    if (!GetAclInformation(dacl, &acl_info, sizeof(acl_info), AclSizeInformation) ||
        acl_info.AclBytesInUse == 0) {
        if (descriptor != NULL)
            LocalFree(descriptor);
        free_owned_file(owned);
        SetLastError(ERROR_INVALID_ACL);
        return FALSE;
    }
    owned->dacl_bytes = acl_info.AclBytesInUse;
    owned->dacl = (PACL)LocalAlloc(LMEM_FIXED, owned->dacl_bytes);
    if (owned->dacl == NULL) {
        if (descriptor != NULL)
            LocalFree(descriptor);
        free_owned_file(owned);
        return FALSE;
    }
    CopyMemory(owned->dacl, dacl, owned->dacl_bytes);
    owned->volume_serial = basic.dwVolumeSerialNumber;
    owned->file_index_high = basic.nFileIndexHigh;
    owned->file_index_low = basic.nFileIndexLow;
    owned->attributes = basic.dwFileAttributes;
    LocalFree(descriptor);
    return TRUE;
}

static BOOL verify_owned_identity(const OWNED_FILE *owned, DWORD expected_size,
                                  BOOL check_size)
{
    BY_HANDLE_FILE_INFORMATION basic;
    FILE_ATTRIBUTE_TAG_INFO tag;
    FILE_STANDARD_INFO standard;
    PSECURITY_DESCRIPTOR descriptor = NULL;
    PSID owner = NULL;
    PACL dacl = NULL;
    BOOL dacl_present = FALSE, dacl_defaulted = FALSE;
    ACL_SIZE_INFORMATION acl_info;
    DWORD error;
    BOOL ok = FALSE;

    if (owned == NULL || owned->handle == INVALID_HANDLE_VALUE ||
        !GetFileInformationByHandle(owned->handle, &basic) ||
        !GetFileInformationByHandleEx(owned->handle, FileAttributeTagInfo,
                                      &tag, sizeof(tag)) ||
        !GetFileInformationByHandleEx(owned->handle, FileStandardInfo,
                                      &standard, sizeof(standard)) ||
        standard.Directory || standard.DeletePending ||
        (tag.FileAttributes & FILE_ATTRIBUTE_REPARSE_POINT) ||
        standard.NumberOfLinks != 1 ||
        basic.dwVolumeSerialNumber != owned->volume_serial ||
        basic.nFileIndexHigh != owned->file_index_high ||
        basic.nFileIndexLow != owned->file_index_low ||
        (check_size && (standard.EndOfFile.QuadPart < 0 ||
          (ULONGLONG)standard.EndOfFile.QuadPart != expected_size))) {
        SetLastError(ERROR_ACCESS_DENIED);
        return FALSE;
    }

    error = GetSecurityInfo(owned->handle, SE_FILE_OBJECT,
        OWNER_SECURITY_INFORMATION | DACL_SECURITY_INFORMATION,
        &owner, NULL, &dacl, NULL, &descriptor);
    if (error != ERROR_SUCCESS) {
        SetLastError(error);
        return FALSE;
    }
    if (owner != NULL && dacl != NULL &&
        GetSecurityDescriptorDacl(descriptor, &dacl_present, &dacl, &dacl_defaulted) &&
        dacl_present && dacl != NULL &&
        EqualSid(owner, owned->owner_sid) &&
        GetAclInformation(dacl, &acl_info, sizeof(acl_info), AclSizeInformation) &&
        acl_info.AclBytesInUse == owned->dacl_bytes &&
        memcmp(dacl, owned->dacl, owned->dacl_bytes) == 0)
        ok = TRUE;
    LocalFree(descriptor);
    if (!ok)
        SetLastError(ERROR_ACCESS_DENIED);
    return ok;
}

/* The caller retains the returned HANDLE until delete or explicit orphan handling. */
static OWNED_RESULT owned_file_create(HANDLE parent, const wchar_t *leaf,
                                      PSECURITY_DESCRIPTOR security,
                                      OWNED_FILE *owned)
{
    HMODULE ntdll = GetModuleHandleW(L"ntdll.dll");
    NtCreateFileFn nt = ntdll
        ? (NtCreateFileFn)GetProcAddress(ntdll, "NtCreateFile") : NULL;
    UNICODE_STRING name;
    OBJECT_ATTRIBUTES attributes;
    IO_STATUS_BLOCK iosb;
    NTSTATUS status;

    BOOL dacl_present = FALSE, dacl_defaulted = FALSE;
    BOOL owner_defaulted = FALSE;
    PSID security_owner = NULL;
    PACL security_dacl = NULL;
    SECURITY_DESCRIPTOR_CONTROL control = 0;
    DWORD revision = 0;
    if (owned == NULL || !valid_leaf(leaf) || security == NULL ||
        !validate_parent(parent) ||
        !GetSecurityDescriptorOwner(security, &security_owner, &owner_defaulted) ||
        security_owner == NULL ||
        !GetSecurityDescriptorDacl(security, &dacl_present, &security_dacl,
                                   &dacl_defaulted) ||
        !dacl_present || security_dacl == NULL ||
        !GetSecurityDescriptorControl(security, &control, &revision) ||
        !(control & SE_DACL_PROTECTED)) {
        SetLastError(ERROR_INVALID_PARAMETER);
        return OWNED_RESULT_INVALID;
    }
    ZeroMemory(owned, sizeof(*owned));
    owned->handle = INVALID_HANDLE_VALUE;
    if (nt == NULL) {
        SetLastError(ERROR_PROC_NOT_FOUND);
        return OWNED_RESULT_IO_ERROR;
    }

    name.Buffer = (PWSTR)leaf;
    name.Length = (USHORT)(wcslen(leaf) * sizeof(wchar_t));
    name.MaximumLength = name.Length;
    InitializeObjectAttributes(&attributes, &name,
        OBJ_CASE_INSENSITIVE | OBJ_DONT_REPARSE, parent, security);

    status = nt(&owned->handle,
        FILE_READ_DATA | FILE_WRITE_DATA | FILE_READ_ATTRIBUTES |
        READ_CONTROL | DELETE | SYNCHRONIZE,
        &attributes, &iosb, NULL, FILE_ATTRIBUTE_NORMAL, 0, FILE_CREATE,
        FILE_SYNCHRONOUS_IO_NONALERT | FILE_OPEN_REPARSE_POINT |
        FILE_NON_DIRECTORY_FILE, NULL, 0);
    if (status < 0) {
        owned->handle = INVALID_HANDLE_VALUE;
        set_nt_error(status);
        if (GetLastError() == ERROR_FILE_EXISTS ||
            GetLastError() == ERROR_ALREADY_EXISTS)
            return OWNED_RESULT_COLLISION;
        return OWNED_RESULT_IO_ERROR;
    }

    if (!capture_owned_identity(owned)) {
        FILE_DISPOSITION_INFO disposition;
        disposition.DeleteFile = TRUE;
        if (SetFileInformationByHandle(owned->handle, FileDispositionInfo,
                                        &disposition, sizeof(disposition)) &&
            CloseHandle(owned->handle)) {
            owned->handle = INVALID_HANDLE_VALUE;
            return OWNED_RESULT_IO_ERROR;
        }
        return OWNED_RESULT_RETAINED_ORPHAN;
    }
    return OWNED_RESULT_OK;
}

static BOOL owned_file_write_verify(OWNED_FILE *owned, const void *data,
                                    DWORD length, WRITE_FAULT fault)
{
    DWORD written = 0, read = 0;
    BYTE *readback = NULL;
    LARGE_INTEGER zero;
    BOOL ok = FALSE;
    if (owned == NULL || owned->handle == INVALID_HANDLE_VALUE ||
        (data == NULL && length != 0) || length > 65536) {
        SetLastError(ERROR_INVALID_PARAMETER);
        return FALSE;
    }
    if (fault == WRITE_FAULT_BEFORE_WRITE) {
        SetLastError(ERROR_WRITE_FAULT);
        return FALSE;
    }
    if (!WriteFile(owned->handle, data, length, &written, NULL) ||
        written != length)
        return FALSE;
    if (fault == WRITE_FAULT_BEFORE_FLUSH) {
        SetLastError(ERROR_WRITE_FAULT);
        return FALSE;
    }
    if (!FlushFileBuffers(owned->handle))
        return FALSE;
    readback = (BYTE *)HeapAlloc(GetProcessHeap(), 0, length ? length : 1);
    if (readback == NULL)
        return FALSE;
    zero.QuadPart = 0;
    if (!SetFilePointerEx(owned->handle, zero, NULL, FILE_BEGIN) ||
        !ReadFile(owned->handle, readback, length, &read, NULL) ||
        read != length || (length != 0 && memcmp(readback, data, length) != 0))
        goto done;
    ok = verify_owned_identity(owned, length, TRUE);
done:
    HeapFree(GetProcessHeap(), 0, readback);
    return ok;
}

/* On failure the HANDLE remains open and no path-based fallback is attempted. */
static OWNED_RESULT owned_file_delete(OWNED_FILE *owned, BOOL inject_failure)
{
    FILE_DISPOSITION_INFO disposition;
    if (owned == NULL || owned->handle == INVALID_HANDLE_VALUE)
        return OWNED_RESULT_INVALID;
    if (!verify_owned_identity(owned, 0, FALSE))
        return OWNED_RESULT_RETAINED_ORPHAN;
    if (inject_failure) {
        SetLastError(ERROR_ACCESS_DENIED);
        return OWNED_RESULT_RETAINED_ORPHAN;
    }
    disposition.DeleteFile = TRUE;
    if (!SetFileInformationByHandle(owned->handle, FileDispositionInfo,
                                    &disposition, sizeof(disposition)))
        return OWNED_RESULT_RETAINED_ORPHAN;
    if (!CloseHandle(owned->handle))
        return OWNED_RESULT_RETAINED_ORPHAN;
    owned->handle = INVALID_HANDLE_VALUE;
    free_owned_file(owned);
    return OWNED_RESULT_OK;
}

static BOOL close_orphan_handle(OWNED_FILE *owned)
{
    BOOL ok = TRUE;
    if (owned->handle != INVALID_HANDLE_VALUE) {
        ok = CloseHandle(owned->handle);
        if (ok)
            owned->handle = INVALID_HANDLE_VALUE;
    }
    free_owned_file(owned);
    return ok;
}

static BOOL current_user_security(PSECURITY_DESCRIPTOR *security_out)
{
    HANDLE token = NULL;
    TOKEN_USER *user = NULL;
    DWORD bytes = 0;
    LPWSTR sid_text = NULL;
    wchar_t sddl[512];
    BOOL ok = FALSE;

    *security_out = NULL;
    if (!OpenProcessToken(GetCurrentProcess(), TOKEN_QUERY, &token))
        goto done;
    (void)GetTokenInformation(token, TokenUser, NULL, 0, &bytes);
    if (GetLastError() != ERROR_INSUFFICIENT_BUFFER || bytes == 0)
        goto done;
    user = (TOKEN_USER *)LocalAlloc(LMEM_FIXED, bytes);
    if (user == NULL ||
        !GetTokenInformation(token, TokenUser, user, bytes, &bytes) ||
        !ConvertSidToStringSidW(user->User.Sid, &sid_text))
        goto done;
    if (_snwprintf_s(sddl, ARRAYSIZE(sddl), _TRUNCATE,
        L"O:%lsD:P(A;;FA;;;%ls)(A;;FA;;;SY)(A;;FA;;;BA)",
        sid_text, sid_text) < 0)
        goto done;
    if (!ConvertStringSecurityDescriptorToSecurityDescriptorW(
        sddl, SDDL_REVISION_1, security_out, NULL))
        goto done;
    ok = TRUE;
done:
    if (sid_text != NULL)
        LocalFree(sid_text);
    if (user != NULL)
        LocalFree(user);
    if (token != NULL)
        CloseHandle(token);
    return ok;
}

static BOOL open_parent_path_for_reparse_test(const wchar_t *path, HANDLE *parent)
{
    *parent = CreateFileW(path,
        DELETE | FILE_LIST_DIRECTORY | FILE_TRAVERSE | FILE_READ_ATTRIBUTES,
        FILE_SHARE_READ | FILE_SHARE_WRITE,
        NULL, OPEN_EXISTING,
        FILE_FLAG_BACKUP_SEMANTICS | FILE_FLAG_OPEN_REPARSE_POINT, NULL);
    if (*parent == INVALID_HANDLE_VALUE)
        return FALSE;
    if (!validate_parent(*parent)) {
        CloseHandle(*parent);
        *parent = INVALID_HANDLE_VALUE;
        SetLastError(ERROR_REPARSE_TAG_INVALID);
        return FALSE;
    }
    return TRUE;
}

static BOOL path_exists(const wchar_t *path)
{
    DWORD attributes = GetFileAttributesW(path);
    return attributes != INVALID_FILE_ATTRIBUTES;
}

static BOOL check(const wchar_t *label, BOOL ok)
{
    wprintf(L"%ls %ls\n", ok ? L"PASS" : L"FAIL", label);
    return ok;
}

static BOOL create_test_directory(wchar_t *directory, size_t capacity,
                                   PSECURITY_DESCRIPTOR security,
                                   HANDLE *directory_handle)
{
    wchar_t temp[MAX_PATH];
    wchar_t leaf[64];
    GUID id;
    wchar_t guid[40];
    HANDLE temp_parent = INVALID_HANDLE_VALUE;
    HMODULE ntdll = GetModuleHandleW(L"ntdll.dll");
    NtCreateFileFn nt = ntdll
        ? (NtCreateFileFn)GetProcAddress(ntdll, "NtCreateFile") : NULL;
    UNICODE_STRING name;
    OBJECT_ATTRIBUTES attributes;
    IO_STATUS_BLOCK iosb;
    NTSTATUS status;
    DWORD n;

    *directory_handle = INVALID_HANDLE_VALUE;
    n = GetTempPathW(ARRAYSIZE(temp), temp);
    if (n == 0 || n >= ARRAYSIZE(temp) || FAILED(CoCreateGuid(&id)) ||
        StringFromGUID2(&id, guid, ARRAYSIZE(guid)) == 0 || nt == NULL)
        return FALSE;

    /* StringFromGUID2 emits braces; keep only the validated GUID payload. */
    guid[37] = L'\0';
    if (_snwprintf_s(leaf, ARRAYSIZE(leaf), _TRUNCATE,
        L"RayaOwnedProbe-%ls", guid + 1) < 0 ||
        !valid_leaf(leaf) ||
        _snwprintf_s(directory, capacity, _TRUNCATE,
            L"%ls%ls", temp, leaf) < 0)
        return FALSE;

    temp_parent = CreateFileW(temp,
        FILE_ADD_SUBDIRECTORY | FILE_TRAVERSE | FILE_READ_ATTRIBUTES,
        FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE,
        NULL, OPEN_EXISTING,
        FILE_FLAG_BACKUP_SEMANTICS | FILE_FLAG_OPEN_REPARSE_POINT, NULL);
    if (temp_parent == INVALID_HANDLE_VALUE)
        return FALSE;
    if (!validate_parent(temp_parent)) {
        CloseHandle(temp_parent);
        SetLastError(ERROR_REPARSE_TAG_INVALID);
        return FALSE;
    }

    name.Buffer = leaf;
    name.Length = (USHORT)(wcslen(leaf) * sizeof(wchar_t));
    name.MaximumLength = name.Length;
    InitializeObjectAttributes(&attributes, &name,
        OBJ_CASE_INSENSITIVE | OBJ_DONT_REPARSE, temp_parent, security);

    status = nt(directory_handle,
        DELETE | FILE_LIST_DIRECTORY | FILE_TRAVERSE | FILE_READ_ATTRIBUTES |
        READ_CONTROL | SYNCHRONIZE,
        &attributes, &iosb, NULL, FILE_ATTRIBUTE_DIRECTORY,
        FILE_SHARE_READ | FILE_SHARE_WRITE, FILE_CREATE,
        FILE_DIRECTORY_FILE | FILE_OPEN_REPARSE_POINT |
        FILE_SYNCHRONOUS_IO_NONALERT, NULL, 0);
    CloseHandle(temp_parent);
    if (status < 0) {
        *directory_handle = INVALID_HANDLE_VALUE;
        set_nt_error(status);
        return FALSE;
    }

    /* The HANDLE returned by the atomic relative create is the only cleanup
       authority; never reopen the diagnostic pathname. */
    if (!validate_parent(*directory_handle)) {
        SetLastError(ERROR_ACCESS_DENIED);
        return FALSE; /* retain HANDLE for caller's orphan report */
    }
    return TRUE;
}

static BOOL test_invalid_leaf_names(HANDLE parent, PSECURITY_DESCRIPTOR security)
{
    static const wchar_t *invalid_names[] = {
        L"stream-target.bin:payload",
        L"nested\\child.bin",
        L"nested/child.bin",
        L"trailing-dot.",
        L"trailing-space ",
        L"wildcard?.bin",
        L"pipe|name.bin",
        L"quote\"name.bin",
        L".."
    };
    size_t i;
    BOOL ok = TRUE;
    for (i = 0; i < ARRAYSIZE(invalid_names); ++i) {
        OWNED_FILE owned;
        ZeroMemory(&owned, sizeof(owned));
        owned.handle = INVALID_HANDLE_VALUE;
        if (owned_file_create(parent, invalid_names[i], security, &owned) !=
            OWNED_RESULT_INVALID) {
            ok = FALSE;
            if (owned.handle != INVALID_HANDLE_VALUE)
                (void)close_orphan_handle(&owned);
            break;
        }
    }
    return check(L"ADS, path separators, and ambiguous leaf names rejected", ok);
}

static BOOL test_collision(HANDLE parent, const wchar_t *directory,
                           PSECURITY_DESCRIPTOR security)
{
    const char sentinel[] = "pre-existing-object-must-not-change";
    char observed[sizeof(sentinel)] = { 0 };
    wchar_t path[MAX_PATH];
    HANDLE h = INVALID_HANDLE_VALUE;
    OWNED_FILE owned, baseline;
    DWORD written = 0, read = 0;
    BOOL ok = FALSE;
    ZeroMemory(&baseline, sizeof(baseline));
    if (_snwprintf_s(path, ARRAYSIZE(path), _TRUNCATE,
        L"%ls\\collision.bin", directory) < 0)
        return FALSE;
    h = CreateFileW(path, GENERIC_READ | GENERIC_WRITE | DELETE, 0, NULL,
        CREATE_NEW, FILE_ATTRIBUTE_NORMAL, NULL);
    if (h == INVALID_HANDLE_VALUE ||
        !WriteFile(h, sentinel, (DWORD)(sizeof(sentinel) - 1), &written, NULL) ||
        written != (DWORD)(sizeof(sentinel) - 1) || !FlushFileBuffers(h))
        goto done;
    ZeroMemory(&baseline, sizeof(baseline));
    baseline.handle = h;
    if (!capture_owned_identity(&baseline))
        goto done;
    ZeroMemory(&owned, sizeof(owned));
    OWNED_RESULT result = owned_file_create(parent, L"collision.bin", security, &owned);
    if (result != OWNED_RESULT_COLLISION)
        goto done;
    LARGE_INTEGER zero;
    zero.QuadPart = 0;
    if (!SetFilePointerEx(h, zero, NULL, FILE_BEGIN) ||
        !ReadFile(h, observed, sizeof(observed) - 1, &read, NULL) ||
        read != (DWORD)(sizeof(sentinel) - 1) ||
        memcmp(observed, sentinel, sizeof(sentinel) - 1) != 0 ||
        !verify_owned_identity(&baseline, (DWORD)(sizeof(sentinel) - 1), TRUE))
        goto done;
    ok = TRUE;
done:
    free_owned_file(&baseline);
    if (h != INVALID_HANDLE_VALUE) {
        FILE_DISPOSITION_INFO disposition;
        disposition.DeleteFile = TRUE;
        (void)SetFileInformationByHandle(h, FileDispositionInfo,
                                         &disposition, sizeof(disposition));
        CloseHandle(h);
    }
    return check(L"pre-existing collision preserved", ok);
}

static BOOL test_one_owned_file(HANDLE parent, const wchar_t *directory,
                                PSECURITY_DESCRIPTOR security,
                                const wchar_t *leaf, WRITE_FAULT fault)
{
    wchar_t path[MAX_PATH];
    const char payload[] = "same-handle-owned-file";
    OWNED_FILE owned;
    BOOL ok = FALSE;
    OWNED_RESULT result;
    if (_snwprintf_s(path, ARRAYSIZE(path), _TRUNCATE,
        L"%ls\\%ls", directory, leaf) < 0)
        return FALSE;
    ZeroMemory(&owned, sizeof(owned));
    result = owned_file_create(parent, leaf, security, &owned);
    if (result != OWNED_RESULT_OK)
        goto done;

    if (fault == WRITE_FAULT_NONE) {
        HANDLE replacement = CreateFileW(path, GENERIC_WRITE | DELETE,
            FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE,
            NULL, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, NULL);
        BOOL blocked = replacement == INVALID_HANDLE_VALUE &&
            (GetLastError() == ERROR_SHARING_VIOLATION ||
             GetLastError() == ERROR_ACCESS_DENIED);
        if (replacement != INVALID_HANDLE_VALUE)
            CloseHandle(replacement);
        if (!check(L"same-name open/replacement blocked while owned HANDLE is pinned",
                   blocked))
            goto done;
    }

    if (owned_file_write_verify(&owned, payload,
        (DWORD)(sizeof(payload) - 1), fault)) {
        if (fault != WRITE_FAULT_NONE)
            goto done;
    } else if (fault == WRITE_FAULT_NONE) {
        goto done;
    }

    result = owned_file_delete(&owned, FALSE);
    if (result != OWNED_RESULT_OK)
        goto done;
    ok = !path_exists(path);
done:
    if (owned.handle != INVALID_HANDLE_VALUE)
        (void)close_orphan_handle(&owned);
    return check(L"same-handle cleanup path", ok);
}

static BOOL test_disposition_failure(HANDLE parent, const wchar_t *directory,
                                     PSECURITY_DESCRIPTOR security)
{
    const char payload[] = "retained-orphan-test";
    wchar_t path[MAX_PATH];
    OWNED_FILE owned;
    BOOL ok = FALSE;
    if (_snwprintf_s(path, ARRAYSIZE(path), _TRUNCATE,
        L"%ls\\disposition-fault.bin", directory) < 0)
        return FALSE;
    ZeroMemory(&owned, sizeof(owned));
    if (owned_file_create(parent, L"disposition-fault.bin", security, &owned) !=
        OWNED_RESULT_OK)
        goto done;
    if (!owned_file_write_verify(&owned, payload,
        (DWORD)(sizeof(payload) - 1), WRITE_FAULT_NONE))
        goto done;
    if (owned_file_delete(&owned, TRUE) != OWNED_RESULT_RETAINED_ORPHAN ||
        !path_exists(path))
        goto done;
    /* Explicit same-HANDLE retry after observing the retained-orphan result. */
    if (owned_file_delete(&owned, FALSE) != OWNED_RESULT_OK || path_exists(path))
        goto done;
    ok = TRUE;
done:
    if (owned.handle != INVALID_HANDLE_VALUE)
        (void)close_orphan_handle(&owned);
    return check(L"disposition failure reports retained orphan; no path fallback", ok);
}

static BOOL test_hardlink_rejection(HANDLE parent, const wchar_t *directory,
                                    PSECURITY_DESCRIPTOR security)
{
    const char payload[] = "hardlink-policy-test";
    wchar_t original[MAX_PATH], alias[MAX_PATH];
    OWNED_FILE owned;
    BOOL ok = FALSE, alias_created = FALSE;
    if (_snwprintf_s(original, ARRAYSIZE(original), _TRUNCATE,
        L"%ls\\hardlink.bin", directory) < 0 ||
        _snwprintf_s(alias, ARRAYSIZE(alias), _TRUNCATE,
        L"%ls\\hardlink-alias.bin", directory) < 0)
        return FALSE;
    ZeroMemory(&owned, sizeof(owned));
    if (owned_file_create(parent, L"hardlink.bin", security, &owned) !=
        OWNED_RESULT_OK ||
        !owned_file_write_verify(&owned, payload,
            (DWORD)(sizeof(payload) - 1), WRITE_FAULT_NONE))
        goto done;

    alias_created = CreateHardLinkW(alias, original, NULL);
    if (alias_created) {
        if (owned_file_delete(&owned, FALSE) != OWNED_RESULT_RETAINED_ORPHAN)
            goto done;
        if (!close_orphan_handle(&owned))
            goto done;
        /* Test-harness cleanup: reopen each known test link and disposition that HANDLE. */
        HANDLE alias_handle = CreateFileW(alias, DELETE | FILE_READ_ATTRIBUTES,
            FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE,
            NULL, OPEN_EXISTING, FILE_FLAG_OPEN_REPARSE_POINT, NULL);
        if (alias_handle == INVALID_HANDLE_VALUE)
            goto done;
        FILE_DISPOSITION_INFO disposition;
        disposition.DeleteFile = TRUE;
        BOOL removed = SetFileInformationByHandle(alias_handle, FileDispositionInfo,
            &disposition, sizeof(disposition));
        CloseHandle(alias_handle);
        if (!removed)
            goto done;
        alias_created = FALSE;
        HANDLE original_handle = CreateFileW(original, DELETE | FILE_READ_ATTRIBUTES,
            FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE,
            NULL, OPEN_EXISTING, FILE_FLAG_OPEN_REPARSE_POINT, NULL);
        if (original_handle == INVALID_HANDLE_VALUE)
            goto done;
        disposition.DeleteFile = TRUE;
        removed = SetFileInformationByHandle(original_handle, FileDispositionInfo,
            &disposition, sizeof(disposition));
        CloseHandle(original_handle);
        if (!removed)
            goto done;
    } else {
        DWORD error = GetLastError();
        if (error != ERROR_SHARING_VIOLATION && error != ERROR_ACCESS_DENIED &&
            error != ERROR_PRIVILEGE_NOT_HELD)
            goto done;
        if (owned_file_delete(&owned, FALSE) != OWNED_RESULT_OK)
            goto done;
    }
    if (path_exists(original) || path_exists(alias))
        goto done;
    ok = TRUE;
done:
    if (owned.handle != INVALID_HANDLE_VALUE)
        (void)close_orphan_handle(&owned);
    return check(L"hard-link condition fails closed or is blocked by sharing", ok);
}

static BOOL dispose_reparse_link(const wchar_t *path, BOOL directory)
{
    HANDLE h = CreateFileW(path, DELETE | FILE_READ_ATTRIBUTES,
        FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE,
        NULL, OPEN_EXISTING,
        FILE_FLAG_OPEN_REPARSE_POINT | (directory ? FILE_FLAG_BACKUP_SEMANTICS : 0),
        NULL);
    FILE_DISPOSITION_INFO disposition;
    BOOL ok;
    if (h == INVALID_HANDLE_VALUE)
        return FALSE;
    disposition.DeleteFile = TRUE;
    ok = SetFileInformationByHandle(h, FileDispositionInfo,
                                    &disposition, sizeof(disposition));
    if (!CloseHandle(h))
        ok = FALSE;
    return ok;
}

static BOOL test_reparse_rejection(HANDLE parent, const wchar_t *directory,
                                   PSECURITY_DESCRIPTOR security)
{
    const char target_data[] = "reparse-target-must-remain";
    char observed[sizeof(target_data)] = { 0 };
    wchar_t target[MAX_PATH], leaf_link[MAX_PATH], parent_link[MAX_PATH];
    HANDLE h = INVALID_HANDLE_VALUE, linked_parent = INVALID_HANDLE_VALUE;
    DWORD written = 0, read = 0, attributes;
    BOOL leaf_created = FALSE, parent_created = FALSE, ok = FALSE;
    int stage = 0;
    OWNED_FILE owned;

    if (_snwprintf_s(target, ARRAYSIZE(target), _TRUNCATE,
        L"%ls\\reparse-target.bin", directory) < 0 ||
        _snwprintf_s(leaf_link, ARRAYSIZE(leaf_link), _TRUNCATE,
        L"%ls\\reparse-leaf.bin", directory) < 0 ||
        _snwprintf_s(parent_link, ARRAYSIZE(parent_link), _TRUNCATE,
        L"%ls\\reparse-parent", directory) < 0)
        return FALSE;

    stage = 1;
    h = CreateFileW(target, GENERIC_READ | GENERIC_WRITE | DELETE, 0, NULL,
        CREATE_NEW, FILE_ATTRIBUTE_NORMAL, NULL);
    if (h == INVALID_HANDLE_VALUE ||
        !WriteFile(h, target_data, (DWORD)(sizeof(target_data) - 1), &written, NULL) ||
        written != (DWORD)(sizeof(target_data) - 1) || !FlushFileBuffers(h))
        goto done;
    if (!CloseHandle(h)) {
        h = INVALID_HANDLE_VALUE;
        goto done;
    }
    h = INVALID_HANDLE_VALUE;

    stage = 2;
    if (!CreateSymbolicLinkW(leaf_link, target,
            SYMBOLIC_LINK_FLAG_ALLOW_UNPRIVILEGED_CREATE)) {
        DWORD link_error = GetLastError();
        if (link_error == ERROR_PRIVILEGE_NOT_HELD ||
            link_error == ERROR_NOT_SUPPORTED ||
            link_error == ERROR_INVALID_PARAMETER) {
            wprintf(L"SKIP reparse tests: symbolic-link creation unavailable (error=%lu)\n",
                    link_error);
            if (path_exists(target))
                (void)dispose_reparse_link(target, FALSE);
            return TRUE;
        }
        goto done;
    }
    leaf_created = TRUE;
    stage = 3;
    attributes = GetFileAttributesW(leaf_link);
    if (attributes == INVALID_FILE_ATTRIBUTES ||
        !(attributes & FILE_ATTRIBUTE_REPARSE_POINT))
        goto done;

    stage = 4;
    ZeroMemory(&owned, sizeof(owned));
    if (owned_file_create(parent, L"reparse-leaf.bin", security, &owned) !=
        OWNED_RESULT_COLLISION)
        goto done;

    stage = 5;
    h = CreateFileW(target, GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE |
        FILE_SHARE_DELETE, NULL, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, NULL);
    if (h == INVALID_HANDLE_VALUE ||
        !ReadFile(h, observed, sizeof(observed) - 1, &read, NULL) ||
        read != (DWORD)(sizeof(target_data) - 1) ||
        memcmp(observed, target_data, sizeof(target_data) - 1) != 0)
        goto done;
    CloseHandle(h);
    h = INVALID_HANDLE_VALUE;

    stage = 6;
    if (!CreateSymbolicLinkW(parent_link, directory,
            SYMBOLIC_LINK_FLAG_DIRECTORY |
            SYMBOLIC_LINK_FLAG_ALLOW_UNPRIVILEGED_CREATE))
        goto done;
    parent_created = TRUE;
    stage = 7;
    if (open_parent_path_for_reparse_test(parent_link, &linked_parent))
        goto done;
    if (linked_parent != INVALID_HANDLE_VALUE)
        goto done;

    stage = 8;
    ok = TRUE;
done:
    if (!ok) wprintf(L"REPARSE_TEST_FAIL stage=%d error=%lu\\n", stage, GetLastError());
    if (h != INVALID_HANDLE_VALUE)
        CloseHandle(h);
    if (linked_parent != INVALID_HANDLE_VALUE)
        CloseHandle(linked_parent);
    if (parent_created && !dispose_reparse_link(parent_link, TRUE))
        ok = FALSE;
    if (leaf_created && !dispose_reparse_link(leaf_link, FALSE))
        ok = FALSE;
    if (!path_exists(target))
        ok = FALSE;
    if (path_exists(target)) {
        HANDLE target_handle = CreateFileW(target, DELETE | FILE_READ_ATTRIBUTES,
            FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE,
            NULL, OPEN_EXISTING, FILE_FLAG_OPEN_REPARSE_POINT, NULL);
        if (target_handle != INVALID_HANDLE_VALUE) {
            FILE_DISPOSITION_INFO disposition;
            disposition.DeleteFile = TRUE;
            (void)SetFileInformationByHandle(target_handle, FileDispositionInfo,
                &disposition, sizeof(disposition));
            CloseHandle(target_handle);
        }
    }
    return check(L"reparse leaf collision and reparse parent rejection", ok);
}

static BOOL remove_test_directory(HANDLE parent)
{
    FILE_DISPOSITION_INFO disposition;
    if (!validate_parent(parent)) {
        SetLastError(ERROR_ACCESS_DENIED);
        return FALSE;
    }
    disposition.DeleteFile = TRUE;
    return SetFileInformationByHandle(parent, FileDispositionInfo,
                                      &disposition, sizeof(disposition));
}

static BOOL test_parent_rename_blocked(const wchar_t *directory)
{
    wchar_t renamed[MAX_PATH];
    BOOL moved;
    DWORD error;
    if (_snwprintf_s(renamed, ARRAYSIZE(renamed), _TRUNCATE,
        L"%ls-rename-attempt", directory) < 0)
        return FALSE;
    if (path_exists(renamed))
        return check(L"parent rename test destination absent", FALSE);
    moved = MoveFileExW(directory, renamed, MOVEFILE_WRITE_THROUGH);
    error = moved ? ERROR_SUCCESS : GetLastError();
    if (moved) {
        /* Restore the test name if the platform unexpectedly allowed rename. */
        (void)MoveFileExW(renamed, directory, MOVEFILE_WRITE_THROUGH);
        return check(L"parent rename blocked while directory HANDLE is pinned",
                     FALSE);
    }
    return check(L"parent rename blocked while directory HANDLE is pinned",
        (error == ERROR_SHARING_VIOLATION || error == ERROR_ACCESS_DENIED) &&
        path_exists(directory) && !path_exists(renamed));
}

int wmain(void)
{
    wchar_t directory[MAX_PATH];
    HANDLE parent = INVALID_HANDLE_VALUE;
    PSECURITY_DESCRIPTOR security = NULL;
    BOOL ok = TRUE;
    if (!current_user_security(&security)) {
        wprintf(L"SETUP_FAIL security error=%lu\n", GetLastError());
        return 2;
    }
    if (!create_test_directory(directory, ARRAYSIZE(directory), security,
                               &parent)) {
        DWORD error = GetLastError();
        if (parent != INVALID_HANDLE_VALUE) {
            wprintf(L"SETUP_FAIL atomic-parent-validation error=%lu; "
                    L"directory HANDLE retained path=%ls\n", error, directory);
            CloseHandle(parent);
        } else {
            wprintf(L"SETUP_FAIL atomic-directory-create error=%lu\n", error);
        }
        LocalFree(security);
        return 2;
    }

    ok &= test_invalid_leaf_names(parent, security);
    ok &= test_collision(parent, directory, security);
    ok &= test_one_owned_file(parent, directory, security,
                              L"success.bin", WRITE_FAULT_NONE);
    ok &= test_one_owned_file(parent, directory, security,
                              L"write-fault.bin", WRITE_FAULT_BEFORE_WRITE);
    ok &= test_one_owned_file(parent, directory, security,
                              L"flush-fault.bin", WRITE_FAULT_BEFORE_FLUSH);
    ok &= test_disposition_failure(parent, directory, security);
    ok &= test_hardlink_rejection(parent, directory, security);
    ok &= test_reparse_rejection(parent, directory, security);
    ok &= test_parent_rename_blocked(directory);

    if (remove_test_directory(parent)) {
        wprintf(L"TEST_DIRECTORY_DISPOSITION_SET_ON_PINNED_HANDLE\n");
    } else {
        ok = FALSE;
        wprintf(L"TEST_DIRECTORY_RETAINED path=%ls error=%lu\n",
                directory, GetLastError());
    }
    CloseHandle(parent);
    LocalFree(security);
    wprintf(L"CLEANUP_OWNERSHIP_PROTOTYPE: %ls\n", ok ? L"PASS" : L"FAIL");
    return ok ? 0 : 1;
}