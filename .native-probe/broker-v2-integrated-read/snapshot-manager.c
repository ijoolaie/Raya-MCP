#define UNICODE
#define _UNICODE
#include "snapshot-manager.h"
#include "handle-chain.h"

#include <sddl.h>
#include <aclapi.h>
#include <winternl.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#ifndef RAYA_SNAPSHOT_TEST_FAIL_AFTER_PRIVATE_CREATE
#define RAYA_SNAPSHOT_TEST_FAIL_AFTER_PRIVATE_CREATE 1u
#define RAYA_SNAPSHOT_TEST_FAIL_DURING_COPY 2u
#define RAYA_SNAPSHOT_TEST_FAIL_READ_BEFORE_IO 3u
#define RAYA_SNAPSHOT_TEST_FAIL_CLOSE_ENTRY 4u
#endif

typedef NTSTATUS (NTAPI *RayaNtCreateFileFn)(
    PHANDLE, ACCESS_MASK, POBJECT_ATTRIBUTES, PIO_STATUS_BLOCK,
    PLARGE_INTEGER, ULONG, ULONG, ULONG, ULONG, PVOID, ULONG);

struct RAYA_READ_SNAPSHOT_ENTRY {
    HANDLE file;
    BYTE token_hash[32];
    BYTE client_sid[SECURITY_MAX_SID_SIZE];
    DWORD client_sid_length;
    DWORD session_id;
    char root_id[65];
    ULONGLONG total_size;
    ULONGLONG created_ms;
    ULONGLONG last_access_ms;
    BOOL retired;
};

#ifdef RAYA_SNAPSHOT_TESTING
static volatile LONG g_snapshot_test_failpoint;
void raya_snapshot_test_fail_next(DWORD failpoint)
{
    InterlockedExchange(&g_snapshot_test_failpoint, (LONG)failpoint);
}
static BOOL snapshot_test_fail(DWORD failpoint)
{
    return InterlockedCompareExchange(&g_snapshot_test_failpoint, 0,
        (LONG)failpoint) == (LONG)failpoint;
}
#else
static BOOL snapshot_test_fail(DWORD failpoint)
{
    (void)failpoint;
    return FALSE;
}
#endif

#ifdef RAYA_SNAPSHOT_TESTING
SIZE_T raya_snapshot_test_active_count(RAYA_READ_SNAPSHOT_MANAGER *m)
{
    SIZE_T count = 0;
    if (m == NULL || !m->initialized) return 0;
    AcquireSRWLockExclusive(&m->lock);
    for (SIZE_T i = 0; i < RAYA_SNAPSHOT_MAX_COUNT; ++i)
        if (m->entries[i] != NULL) ++count;
    ReleaseSRWLockExclusive(&m->lock);
    return count;
}
#endif

static BOOL sid_copy(PSID sid, BYTE output[SECURITY_MAX_SID_SIZE], DWORD *length)
{
    DWORD n;
    if (sid == NULL || !IsValidSid(sid)) return FALSE;
    n = GetLengthSid(sid);
    if (n == 0 || n > SECURITY_MAX_SID_SIZE ||
        !CopySid(SECURITY_MAX_SID_SIZE, output, sid)) return FALSE;
    *length = n;
    return TRUE;
}

static BOOL hash_token(RAYA_READ_SNAPSHOT_MANAGER *m,
                       const BYTE token[RAYA_SNAPSHOT_TOKEN_BYTES],
                       BYTE digest[32])
{
    BCRYPT_HASH_HANDLE hash = NULL;
    PUCHAR object = NULL;
    DWORD object_length = 0, result_length = 0;
    BOOL ok = FALSE;
    if (BCryptGetProperty(m->sha256, BCRYPT_OBJECT_LENGTH,
            (PUCHAR)&object_length, sizeof(object_length), &result_length, 0) < 0 ||
        object_length == 0 || result_length != sizeof(object_length)) goto done;
    object = (PUCHAR)HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, object_length);
    if (object == NULL ||
        BCryptCreateHash(m->sha256, &hash, object, object_length, NULL, 0, 0) < 0 ||
        BCryptHashData(hash, (PUCHAR)token, RAYA_SNAPSHOT_TOKEN_BYTES, 0) < 0 ||
        BCryptFinishHash(hash, digest, 32, 0) < 0) goto done;
    ok = TRUE;
done:
    if (hash) BCryptDestroyHash(hash);
    if (object) HeapFree(GetProcessHeap(), 0, object);
    return ok;
}

static BOOL secure_equal(const BYTE *a, const BYTE *b, SIZE_T length)
{
    BYTE difference = 0;
    for (SIZE_T i = 0; i < length; ++i) difference |= (BYTE)(a[i] ^ b[i]);
    return difference == 0;
}

static BOOL random_bytes(BYTE *buffer, ULONG length)
{
    return BCryptGenRandom(NULL, buffer, length,
        BCRYPT_USE_SYSTEM_PREFERRED_RNG) >= 0;
}

static BOOL create_relative(
    HANDLE parent, PSID service_sid, const wchar_t *leaf,
    BOOL directory, BOOL delete_on_close, HANDLE *out)
{
    HMODULE ntdll = GetModuleHandleW(L"ntdll.dll");
    RayaNtCreateFileFn nt = ntdll
        ? (RayaNtCreateFileFn)GetProcAddress(ntdll, "NtCreateFile") : NULL;
    LPWSTR sid_text = NULL;
    wchar_t sddl[512];
    PSECURITY_DESCRIPTOR sd = NULL;
    UNICODE_STRING name;
    OBJECT_ATTRIBUTES attributes;
    IO_STATUS_BLOCK iosb;
    HANDLE handle = INVALID_HANDLE_VALUE;
    NTSTATUS status;
    ACCESS_MASK access = FILE_READ_ATTRIBUTES | READ_CONTROL | SYNCHRONIZE | DELETE;
    ULONG options = FILE_SYNCHRONOUS_IO_NONALERT | FILE_OPEN_REPARSE_POINT;
    BOOL ok = FALSE;

    *out = INVALID_HANDLE_VALUE;
    if (!nt || parent == INVALID_HANDLE_VALUE ||
        !ConvertSidToStringSidW(service_sid, &sid_text)) goto done;
    if (_snwprintf_s(sddl, ARRAYSIZE(sddl), _TRUNCATE,
            L"O:%lsD:P(A;;FA;;;SY)(A;;FA;;;%ls)",
            sid_text, sid_text) < 0 ||
        !ConvertStringSecurityDescriptorToSecurityDescriptorW(
            sddl, SDDL_REVISION_1, &sd, NULL)) goto done;

    if (directory) {
        access |= FILE_LIST_DIRECTORY | FILE_ADD_FILE | FILE_ADD_SUBDIRECTORY |
            FILE_TRAVERSE | FILE_READ_DATA | FILE_WRITE_DATA;
        options |= FILE_DIRECTORY_FILE;
    } else {
        access |= FILE_READ_DATA | FILE_WRITE_DATA | FILE_WRITE_ATTRIBUTES;
        options |= FILE_NON_DIRECTORY_FILE;
    }
    if (delete_on_close) options |= FILE_DELETE_ON_CLOSE;

    name.Buffer = (PWSTR)leaf;
    name.Length = (USHORT)(wcslen(leaf) * sizeof(wchar_t));
    name.MaximumLength = name.Length;
    InitializeObjectAttributes(&attributes, &name,
        OBJ_CASE_INSENSITIVE | OBJ_DONT_REPARSE, parent, sd);

    status = nt(&handle, access, &attributes, &iosb, NULL,
        directory ? FILE_ATTRIBUTE_DIRECTORY : FILE_ATTRIBUTE_TEMPORARY,
        0, FILE_CREATE, options, NULL, 0);
    if (status < 0) {
        SetLastError(ERROR_ACCESS_DENIED);
        goto done;
    }
    FILE_ATTRIBUTE_TAG_INFO tag;
    if (!GetFileInformationByHandleEx(handle, FileAttributeTagInfo,
            &tag, sizeof(tag)) ||
        (directory && !(tag.FileAttributes & FILE_ATTRIBUTE_DIRECTORY)) ||
        (!directory && (tag.FileAttributes & FILE_ATTRIBUTE_DIRECTORY)) ||
        (tag.FileAttributes & FILE_ATTRIBUTE_REPARSE_POINT)) {
        goto done;
    }
    *out = handle;
    handle = INVALID_HANDLE_VALUE;
    ok = TRUE;
done:
    if (handle != INVALID_HANDLE_VALUE) (void)raya_close_owned_handle(&handle);
    if (sd) LocalFree(sd);
    if (sid_text) LocalFree(sid_text);
    return ok;
}


static BOOL validate_private_object_acl(HANDLE object, PSID service_sid)
{
    PSID owner = NULL, system_sid = NULL;
    PACL dacl = NULL;
    PSECURITY_DESCRIPTOR descriptor = NULL;
    SECURITY_DESCRIPTOR_CONTROL control = 0;
    DWORD revision = 0;
    SID_IDENTIFIER_AUTHORITY nt_authority = SECURITY_NT_AUTHORITY;
    BOOL seen_system = FALSE, seen_service = FALSE, ok = FALSE;
    if (object == INVALID_HANDLE_VALUE || service_sid == NULL ||
        !IsValidSid(service_sid) ||
        GetSecurityInfo(object, SE_FILE_OBJECT,
            OWNER_SECURITY_INFORMATION | DACL_SECURITY_INFORMATION,
            &owner, NULL, &dacl, NULL, &descriptor) != ERROR_SUCCESS ||
        !GetSecurityDescriptorControl(descriptor, &control, &revision) ||
        !(control & SE_DACL_PROTECTED) || owner == NULL ||
        !EqualSid(owner, service_sid) || dacl == NULL || dacl->AceCount != 2 ||
        !AllocateAndInitializeSid(&nt_authority, 1, SECURITY_LOCAL_SYSTEM_RID,
            0,0,0,0,0,0,0, &system_sid)) goto done;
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
static BOOL snapshot_hex_name(const wchar_t *name, const wchar_t *prefix, const wchar_t *suffix)
{
    size_t p = wcslen(prefix), z = wcslen(suffix), n = wcslen(name);
    if (n != p + 32u + z || wcsncmp(name, prefix, p) != 0 || (z && wcscmp(name + p + 32u, suffix) != 0)) return FALSE;
    for (size_t i = 0; i < 32u; ++i) { wchar_t c = name[p + i]; if (!((c >= L'0' && c <= L'9') || (c >= L'a' && c <= L'f') || (c >= L'A' && c <= L'F'))) return FALSE; }
    return TRUE;
}
static BOOL mark_delete_on_close(HANDLE h)
{
    FILE_DISPOSITION_INFO d; d.DeleteFile = TRUE;
    return SetFileInformationByHandle(h, FileDispositionInfo, &d, sizeof(d));
}
static HANDLE open_existing_relative(HANDLE parent, const wchar_t *leaf, BOOL directory)
{
    HMODULE ntdll = GetModuleHandleW(L"ntdll.dll");
    RayaNtCreateFileFn nt = ntdll ? (RayaNtCreateFileFn)GetProcAddress(ntdll, "NtCreateFile") : NULL;
    UNICODE_STRING name; OBJECT_ATTRIBUTES oa; IO_STATUS_BLOCK iosb; HANDLE h = INVALID_HANDLE_VALUE; NTSTATUS status;
    ACCESS_MASK access = DELETE | READ_CONTROL | FILE_READ_ATTRIBUTES | SYNCHRONIZE;
    ULONG options = FILE_SYNCHRONOUS_IO_NONALERT | FILE_OPEN_REPARSE_POINT;
    if (!nt || parent == INVALID_HANDLE_VALUE || !leaf || wcslen(leaf) > 255u) goto denied;
    if (directory) { access |= FILE_LIST_DIRECTORY; options |= FILE_DIRECTORY_FILE; } else options |= FILE_NON_DIRECTORY_FILE;
    name.Buffer = (PWSTR)leaf; name.Length = (USHORT)(wcslen(leaf) * sizeof(wchar_t)); name.MaximumLength = name.Length;
    InitializeObjectAttributes(&oa, &name, OBJ_CASE_INSENSITIVE | OBJ_DONT_REPARSE, parent, NULL);
    status = nt(&h, access, &oa, &iosb, NULL, FILE_ATTRIBUTE_NORMAL, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, FILE_OPEN, options, NULL, 0);
    if (status >= 0) return h;
denied:
    SetLastError(ERROR_ACCESS_DENIED); return INVALID_HANDLE_VALUE;
}
static BOOL reap_one_orphan(HANDLE config, const wchar_t *dirname, PSID service_sid)
{
    HANDLE dir = INVALID_HANDLE_VALUE; BOOL ok = FALSE;
    __declspec(align(8)) BYTE buffer[64u * 1024u]; FILE_ATTRIBUTE_TAG_INFO tag; FILE_STANDARD_INFO standard;
    dir = open_existing_relative(config, dirname, TRUE);
    if (dir == INVALID_HANDLE_VALUE || !GetFileInformationByHandleEx(dir, FileAttributeTagInfo, &tag, sizeof(tag)) ||
        !GetFileInformationByHandleEx(dir, FileStandardInfo, &standard, sizeof(standard)) ||
        !(tag.FileAttributes & FILE_ATTRIBUTE_DIRECTORY) || (tag.FileAttributes & FILE_ATTRIBUTE_REPARSE_POINT) ||
        !standard.Directory || standard.DeletePending || !validate_private_object_acl(dir, service_sid)) goto done;
    for (;;) {
        FILE_ID_BOTH_DIR_INFO *entry; DWORD offset = 0;
        if (!GetFileInformationByHandleEx(dir, FileIdBothDirectoryInfo, buffer, sizeof(buffer))) { if (GetLastError() == ERROR_NO_MORE_FILES) break; goto done; }
        do {
            wchar_t leaf[64]; HANDLE file = INVALID_HANDLE_VALUE; FILE_ATTRIBUTE_TAG_INFO ft; FILE_STANDARD_INFO fs;
            entry = (FILE_ID_BOTH_DIR_INFO *)(buffer + offset);
            if (entry->FileNameLength % sizeof(wchar_t) || entry->FileNameLength / sizeof(wchar_t) >= ARRAYSIZE(leaf)) goto done;
            memcpy(leaf, entry->FileName, entry->FileNameLength); leaf[entry->FileNameLength / sizeof(wchar_t)] = L'\0';
            if (wcscmp(leaf, L".") && wcscmp(leaf, L"..")) {
                if (!snapshot_hex_name(leaf, L"snapshot-", L".bin") || (entry->FileAttributes & (FILE_ATTRIBUTE_DIRECTORY | FILE_ATTRIBUTE_REPARSE_POINT))) goto done;
                file = open_existing_relative(dir, leaf, FALSE);
                if (file == INVALID_HANDLE_VALUE || !GetFileInformationByHandleEx(file, FileAttributeTagInfo, &ft, sizeof(ft)) ||
                    !GetFileInformationByHandleEx(file, FileStandardInfo, &fs, sizeof(fs)) ||
                    (ft.FileAttributes & (FILE_ATTRIBUTE_DIRECTORY | FILE_ATTRIBUTE_REPARSE_POINT)) || fs.Directory ||
                    fs.DeletePending || fs.NumberOfLinks != 1 || !validate_private_object_acl(file, service_sid) || !mark_delete_on_close(file)) {
                    if (file != INVALID_HANDLE_VALUE) (void)raya_close_owned_handle(&file); goto done;
                }
                (void)raya_close_owned_handle(&file);
            }
            if (!entry->NextEntryOffset) break; offset += entry->NextEntryOffset;
        } while (offset < sizeof(buffer));
    }
    if (!mark_delete_on_close(dir)) goto done; ok = TRUE;
done:
    if (dir != INVALID_HANDLE_VALUE) (void)raya_close_owned_handle(&dir);
    if (!ok && GetLastError() == ERROR_SUCCESS) SetLastError(ERROR_ACCESS_DENIED);
    return ok;
}
static BOOL reap_orphaned_snapshot_directories(HANDLE config, PSID service_sid)
{
    __declspec(align(8)) BYTE buffer[64u * 1024u];
    if (config == INVALID_HANDLE_VALUE || !service_sid || !IsValidSid(service_sid)) { SetLastError(ERROR_INVALID_PARAMETER); return FALSE; }
    for (;;) {
        FILE_ID_BOTH_DIR_INFO *entry; DWORD offset = 0;
        if (!GetFileInformationByHandleEx(config, FileIdBothDirectoryInfo, buffer, sizeof(buffer))) { if (GetLastError() == ERROR_NO_MORE_FILES) break; return FALSE; }
        do {
            wchar_t name[64]; entry = (FILE_ID_BOTH_DIR_INFO *)(buffer + offset);
            if (entry->FileNameLength % sizeof(wchar_t) || entry->FileNameLength / sizeof(wchar_t) >= ARRAYSIZE(name)) { SetLastError(ERROR_INVALID_DATA); return FALSE; }
            memcpy(name, entry->FileName, entry->FileNameLength); name[entry->FileNameLength / sizeof(wchar_t)] = L'\0';
            if (wcsncmp(name, L"read-snapshots-", 15u) == 0) {
                if (!snapshot_hex_name(name, L"read-snapshots-", L"") || !(entry->FileAttributes & FILE_ATTRIBUTE_DIRECTORY) ||
                    (entry->FileAttributes & FILE_ATTRIBUTE_REPARSE_POINT) || !reap_one_orphan(config, name, service_sid)) return FALSE;
            }
            if (!entry->NextEntryOffset) break; offset += entry->NextEntryOffset;
        } while (offset < sizeof(buffer));
    }
    return TRUE;
}
static BOOL destroy_entry(RAYA_READ_SNAPSHOT_ENTRY *entry)
{
    if (entry == NULL) return TRUE;
    if (snapshot_test_fail(RAYA_SNAPSHOT_TEST_FAIL_CLOSE_ENTRY)) {
        SetLastError(ERROR_BUSY);
        return FALSE;
    }
    if (entry->file != INVALID_HANDLE_VALUE &&
        !raya_close_owned_handle(&entry->file)) return FALSE;
    SecureZeroMemory(entry, sizeof(*entry));
    HeapFree(GetProcessHeap(), 0, entry);
    return TRUE;
}

static void reap_locked(RAYA_READ_SNAPSHOT_MANAGER *m, ULONGLONG now)
{
    for (SIZE_T i = 0; i < RAYA_SNAPSHOT_MAX_COUNT; ++i) {
        RAYA_READ_SNAPSHOT_ENTRY *entry = m->entries[i];
        if (entry == NULL) continue;
        if (entry->retired || now - entry->last_access_ms >= RAYA_SNAPSHOT_IDLE_TTL_MS ||
            now - entry->created_ms >= RAYA_SNAPSHOT_ABSOLUTE_TTL_MS) {
            if (destroy_entry(entry)) m->entries[i] = NULL;
            else entry->retired = TRUE;
        }
    }
}

static BOOL identity_matches(
    const RAYA_READ_SNAPSHOT_ENTRY *entry, PSID sid,
    DWORD session, const char *root_id)
{
    if (sid == NULL || !IsValidSid(sid) ||
        entry->session_id != session || root_id == NULL ||
        strcmp(entry->root_id, root_id) != 0 ||
        entry->client_sid_length != GetLengthSid(sid)) return FALSE;
    return EqualSid((PSID)entry->client_sid, sid);
}

static RAYA_READ_SNAPSHOT_ENTRY **find_entry(
    RAYA_READ_SNAPSHOT_MANAGER *m, const BYTE digest[32])
{
    for (SIZE_T i = 0; i < RAYA_SNAPSHOT_MAX_COUNT; ++i) {
        RAYA_READ_SNAPSHOT_ENTRY *entry = m->entries[i];
        if (entry != NULL && secure_equal(entry->token_hash, digest, 32))
            return &m->entries[i];
    }
    return NULL;
}

BOOL raya_snapshot_manager_init(
    RAYA_READ_SNAPSHOT_MANAGER *m,
    HANDLE pinned_config_directory,
    PSID service_sid)
{
    BYTE random[16];
    wchar_t leaf[64];
    BOOL ok = FALSE;
    if (m == NULL || pinned_config_directory == INVALID_HANDLE_VALUE ||
        service_sid == NULL || !IsValidSid(service_sid)) {
        SetLastError(ERROR_INVALID_PARAMETER);
        return FALSE;
    }
    ZeroMemory(m, sizeof(*m));
    InitializeSRWLock(&m->lock);
    m->private_directory = INVALID_HANDLE_VALUE;
    if (!sid_copy(service_sid, m->service_sid, &m->service_sid_length) ||
        BCryptOpenAlgorithmProvider(&m->sha256, BCRYPT_SHA256_ALGORITHM,
            NULL, 0) < 0 ||
        !random_bytes(random, sizeof(random))) goto done;

    if (!reap_orphaned_snapshot_directories(pinned_config_directory, service_sid) ||
        _snwprintf_s(leaf, ARRAYSIZE(leaf), _TRUNCATE,
        L"read-snapshots-%02x%02x%02x%02x%02x%02x%02x%02x%02x%02x%02x%02x%02x%02x%02x%02x",
        random[0], random[1], random[2], random[3], random[4], random[5], random[6], random[7],
        random[8], random[9], random[10], random[11], random[12], random[13], random[14], random[15]) < 0 ||
        !create_relative(pinned_config_directory, service_sid, leaf,
            TRUE, FALSE, &m->private_directory) ||
        !validate_private_object_acl(m->private_directory, service_sid)) goto done;

    m->initialized = TRUE;
    ok = TRUE;
done:
    SecureZeroMemory(random, sizeof(random));
    if (!ok) {
        if (m->private_directory != INVALID_HANDLE_VALUE) {
            if (!m->private_directory_delete_marked &&
                mark_delete_on_close(m->private_directory))
                m->private_directory_delete_marked = TRUE;
            if (m->private_directory_delete_marked)
                (void)raya_close_owned_handle(&m->private_directory);
        }
        if (m->sha256 != NULL &&
            BCryptCloseAlgorithmProvider(m->sha256, 0) >= 0)
            m->sha256 = NULL;
        SecureZeroMemory(m->service_sid, sizeof(m->service_sid));
        m->service_sid_length = 0;
    }
    return ok;
}

BOOL raya_snapshot_create(
    RAYA_READ_SNAPSHOT_MANAGER *m,
    HANDLE source,
    PSID client_sid,
    DWORD session,
    const char *root_id,
    BYTE token_out[RAYA_SNAPSHOT_TOKEN_BYTES],
    ULONGLONG *size_out)
{
    FILE_STANDARD_INFO before_standard, after_standard, private_standard;
    FILE_BASIC_INFO before_basic, after_basic;
    FILE_ID_INFO before_id, after_id;
    FILE_ATTRIBUTE_TAG_INFO source_tag;
    BYTE token[RAYA_SNAPSHOT_TOKEN_BYTES], digest[32], random[16];
    wchar_t leaf[64];
    LARGE_INTEGER zero;
    RAYA_READ_SNAPSHOT_ENTRY *entry = NULL;
    HANDLE private_file = INVALID_HANDLE_VALUE;
    BYTE buffer[64u * 1024u];
    ULONGLONG copied = 0;
    BOOL ok = FALSE;
    SIZE_T free_slot = RAYA_SNAPSHOT_MAX_COUNT;
    SIZE_T client_count = 0;

    if (m == NULL || !m->initialized || source == INVALID_HANDLE_VALUE ||
        token_out == NULL || size_out == NULL || root_id == NULL ||
        root_id[0] == '\0' || strlen(root_id) > 64 ||
        client_sid == NULL || !IsValidSid(client_sid) ||
        GetLengthSid(client_sid) > SECURITY_MAX_SID_SIZE) {
        SetLastError(ERROR_INVALID_PARAMETER);
        return FALSE;
    }
    SecureZeroMemory(token_out, RAYA_SNAPSHOT_TOKEN_BYTES);
    *size_out = 0;
    AcquireSRWLockExclusive(&m->lock);
    if (m->closing) { SetLastError(ERROR_OPERATION_ABORTED); goto done; }
    reap_locked(m, GetTickCount64());
    for (SIZE_T i = 0; i < RAYA_SNAPSHOT_MAX_COUNT; ++i) {
        RAYA_READ_SNAPSHOT_ENTRY *current = m->entries[i];
        if (current == NULL) { if (free_slot == RAYA_SNAPSHOT_MAX_COUNT) free_slot = i; }
        else if (current->client_sid_length == GetLengthSid(client_sid) &&
            EqualSid((PSID)current->client_sid, client_sid)) ++client_count;
    }
    if (free_slot == RAYA_SNAPSHOT_MAX_COUNT ||
        client_count >= RAYA_SNAPSHOT_MAX_PER_CLIENT) {
        SetLastError(ERROR_TOO_MANY_OPEN_FILES);
        goto done;
    }
    if (!GetFileInformationByHandleEx(source, FileStandardInfo,
            &before_standard, sizeof(before_standard)) ||
        !GetFileInformationByHandleEx(source, FileBasicInfo,
            &before_basic, sizeof(before_basic)) ||
        !GetFileInformationByHandleEx(source, FileIdInfo,
            &before_id, sizeof(before_id)) ||
        !GetFileInformationByHandleEx(source, FileAttributeTagInfo,
            &source_tag, sizeof(source_tag)) ||
        before_standard.Directory || before_standard.DeletePending ||
        before_standard.NumberOfLinks == 0 ||
        (source_tag.FileAttributes & (FILE_ATTRIBUTE_DIRECTORY | FILE_ATTRIBUTE_REPARSE_POINT)) ||
        before_standard.EndOfFile.QuadPart < 0 ||
        (ULONGLONG)before_standard.EndOfFile.QuadPart > RAYA_SNAPSHOT_MAX_BYTES) {
        SetLastError(ERROR_FILE_TOO_LARGE);
        goto done;
    }

    entry = (RAYA_READ_SNAPSHOT_ENTRY *)HeapAlloc(
        GetProcessHeap(), HEAP_ZERO_MEMORY, sizeof(*entry));
    if (entry == NULL) goto done;
    entry->file = INVALID_HANDLE_VALUE;
    if (!random_bytes(token, sizeof(token)) ||
        !hash_token(m, token, digest) ||
        !random_bytes(random, sizeof(random))) goto done;
    if (_snwprintf_s(leaf, ARRAYSIZE(leaf), _TRUNCATE,
        L"snapshot-%02x%02x%02x%02x%02x%02x%02x%02x%02x%02x%02x%02x%02x%02x%02x%02x.bin",
        random[0], random[1], random[2], random[3], random[4], random[5], random[6], random[7],
        random[8], random[9], random[10], random[11], random[12], random[13], random[14], random[15]) < 0 ||
        !create_relative(m->private_directory,
            (PSID)m->service_sid, leaf, FALSE, TRUE, &private_file) ||
        !validate_private_object_acl(private_file, (PSID)m->service_sid)) goto done;
    if (snapshot_test_fail(RAYA_SNAPSHOT_TEST_FAIL_AFTER_PRIVATE_CREATE)) {
        SetLastError(ERROR_WRITE_FAULT);
        goto done;
    }

    zero.QuadPart = 0;
    if (!SetFilePointerEx(source, zero, NULL, FILE_BEGIN)) goto done;
    while (copied < (ULONGLONG)before_standard.EndOfFile.QuadPart) {
        DWORD want = (DWORD)(((ULONGLONG)sizeof(buffer) <
            (ULONGLONG)before_standard.EndOfFile.QuadPart - copied)
            ? sizeof(buffer) : (ULONGLONG)before_standard.EndOfFile.QuadPart - copied);
        DWORD got = 0, written = 0;
        if (!ReadFile(source, buffer, want, &got, NULL) || got != want ||
            !WriteFile(private_file, buffer, got, &written, NULL) || written != got)
            goto done;
        copied += got;
        if (snapshot_test_fail(RAYA_SNAPSHOT_TEST_FAIL_DURING_COPY)) {
            SetLastError(ERROR_WRITE_FAULT);
            goto done;
        }
    }
    {
        BYTE extra;
        DWORD extra_read = 0;
        if (!ReadFile(source, &extra, 1, &extra_read, NULL) || extra_read != 0)
            goto done;
    }
    if (!FlushFileBuffers(private_file) ||
        !GetFileInformationByHandleEx(source, FileStandardInfo,
            &after_standard, sizeof(after_standard)) ||
        !GetFileInformationByHandleEx(source, FileBasicInfo,
            &after_basic, sizeof(after_basic)) ||
        !GetFileInformationByHandleEx(source, FileIdInfo,
            &after_id, sizeof(after_id)) ||
        after_standard.EndOfFile.QuadPart != before_standard.EndOfFile.QuadPart ||
        after_standard.NumberOfLinks != before_standard.NumberOfLinks ||
        before_basic.LastWriteTime.QuadPart != after_basic.LastWriteTime.QuadPart ||
        before_basic.ChangeTime.QuadPart != after_basic.ChangeTime.QuadPart ||
        before_id.VolumeSerialNumber != after_id.VolumeSerialNumber ||
        memcmp(before_id.FileId.Identifier, after_id.FileId.Identifier,
            sizeof(before_id.FileId.Identifier)) != 0 ||
        !GetFileInformationByHandleEx(private_file, FileStandardInfo,
            &private_standard, sizeof(private_standard)) ||
        private_standard.Directory ||
        private_standard.EndOfFile.QuadPart != before_standard.EndOfFile.QuadPart)
        goto done;

    if (!sid_copy(client_sid, entry->client_sid, &entry->client_sid_length))
        goto done;
    entry->session_id = session;
    strcpy_s(entry->root_id, sizeof(entry->root_id), root_id);
    memcpy(entry->token_hash, digest, sizeof(digest));
    entry->total_size = copied;
    entry->created_ms = GetTickCount64();
    entry->last_access_ms = entry->created_ms;
    entry->file = private_file;
    private_file = INVALID_HANDLE_VALUE;
    m->entries[free_slot] = entry;
    entry = NULL;
    memcpy(token_out, token, sizeof(token));
    *size_out = copied;
    ok = TRUE;
done:
    if (private_file != INVALID_HANDLE_VALUE) (void)raya_close_owned_handle(&private_file);
    if (entry != NULL) destroy_entry(entry);
    SecureZeroMemory(buffer, sizeof(buffer));
    SecureZeroMemory(token, sizeof(token));
    SecureZeroMemory(digest, sizeof(digest));
    SecureZeroMemory(random, sizeof(random));
    ReleaseSRWLockExclusive(&m->lock);
    return ok;
}

BOOL raya_snapshot_read(
    RAYA_READ_SNAPSHOT_MANAGER *m,
    const BYTE token[RAYA_SNAPSHOT_TOKEN_BYTES],
    PSID client_sid,
    DWORD session,
    const char *root_id,
    ULONGLONG offset,
    DWORD requested,
    BYTE *output,
    DWORD capacity,
    DWORD *bytes_read,
    ULONGLONG *total_size)
{
    BYTE digest[32];
    RAYA_READ_SNAPSHOT_ENTRY **slot;
    RAYA_READ_SNAPSHOT_ENTRY *entry;
    LARGE_INTEGER position;
    DWORD amount, got = 0;
    BOOL ok = FALSE;
    if (m == NULL || !m->initialized || token == NULL ||
        output == NULL || bytes_read == NULL || total_size == NULL ||
        requested == 0 || requested > RAYA_SNAPSHOT_MAX_CHUNK ||
        capacity == 0 || client_sid == NULL || root_id == NULL) {
        SetLastError(ERROR_INVALID_PARAMETER);
        return FALSE;
    }
    *bytes_read = 0;
    *total_size = 0;
    AcquireSRWLockExclusive(&m->lock);
    if (m->closing) { SetLastError(ERROR_OPERATION_ABORTED); goto done; }
    if (!hash_token(m, token, digest)) goto done;
    reap_locked(m, GetTickCount64());
    slot = find_entry(m, digest);
    if (slot == NULL || !identity_matches(*slot, client_sid, session, root_id)) {
        SetLastError(ERROR_ACCESS_DENIED);
        goto done;
    }
    entry = *slot;
    if (entry->retired) { SetLastError(ERROR_ACCESS_DENIED); goto done; }
    if (offset > entry->total_size) {
        SetLastError(ERROR_INVALID_PARAMETER);
        goto done;
    }
    *total_size = entry->total_size;
    if (offset == entry->total_size) {
        entry->last_access_ms = GetTickCount64();
        ok = TRUE;
        goto done;
    }
    amount = requested;
    if ((ULONGLONG)amount > entry->total_size - offset)
        amount = (DWORD)(entry->total_size - offset);
    if (capacity < amount) { SetLastError(ERROR_INSUFFICIENT_BUFFER); goto done; }
    if (snapshot_test_fail(RAYA_SNAPSHOT_TEST_FAIL_READ_BEFORE_IO)) {
        SetLastError(ERROR_READ_FAULT);
        goto done;
    }
    position.QuadPart = (LONGLONG)offset;
    if (!SetFilePointerEx(entry->file, position, NULL, FILE_BEGIN) ||
        !ReadFile(entry->file, output, amount, &got, NULL) || got != amount) {
        SetLastError(ERROR_READ_FAULT);
        goto done;
    }
    *bytes_read = got;
    entry->last_access_ms = GetTickCount64();
    ok = TRUE;
done:
    SecureZeroMemory(digest, sizeof(digest));
    ReleaseSRWLockExclusive(&m->lock);
    return ok;
}

BOOL raya_snapshot_close(
    RAYA_READ_SNAPSHOT_MANAGER *m,
    const BYTE token[RAYA_SNAPSHOT_TOKEN_BYTES],
    PSID client_sid,
    DWORD session,
    const char *root_id)
{
    BYTE digest[32];
    RAYA_READ_SNAPSHOT_ENTRY **slot;
    BOOL ok = FALSE;
    if (m == NULL || !m->initialized || token == NULL ||
        client_sid == NULL || root_id == NULL) {
        SetLastError(ERROR_INVALID_PARAMETER);
        return FALSE;
    }
    AcquireSRWLockExclusive(&m->lock);
    if (m->closing) { SetLastError(ERROR_OPERATION_ABORTED); goto done; }
    if (!hash_token(m, token, digest)) goto done;
    slot = find_entry(m, digest);
    if (slot == NULL || !identity_matches(*slot, client_sid, session, root_id)) {
        SetLastError(ERROR_ACCESS_DENIED);
        goto done;
    }
    if (!destroy_entry(*slot)) {
        (*slot)->retired = TRUE;
        goto done;
    }
    *slot = NULL;
    ok = TRUE;
done:
    SecureZeroMemory(digest, sizeof(digest));
    ReleaseSRWLockExclusive(&m->lock);
    return ok;
}

void raya_snapshot_reap_at(RAYA_READ_SNAPSHOT_MANAGER *m, ULONGLONG now)
{
    if (m == NULL || !m->initialized) return;
    AcquireSRWLockExclusive(&m->lock);
    reap_locked(m, now);
    ReleaseSRWLockExclusive(&m->lock);
}

#ifdef RAYA_SNAPSHOT_TESTING
BOOL raya_snapshot_test_set_times(
    RAYA_READ_SNAPSHOT_MANAGER *m,
    const BYTE token[RAYA_SNAPSHOT_TOKEN_BYTES],
    PSID client_sid,
    DWORD session,
    const char *root_id,
    ULONGLONG created_ms,
    ULONGLONG last_access_ms)
{
    BYTE digest[32];
    RAYA_READ_SNAPSHOT_ENTRY **slot;
    BOOL ok = FALSE;
    if (m == NULL || !m->initialized || token == NULL ||
        client_sid == NULL || root_id == NULL) return FALSE;
    AcquireSRWLockExclusive(&m->lock);
    if (!hash_token(m, token, digest)) goto done;
    slot = find_entry(m, digest);
    if (slot == NULL || !identity_matches(*slot, client_sid, session, root_id)) goto done;
    (*slot)->created_ms = created_ms;
    (*slot)->last_access_ms = last_access_ms;
    ok = TRUE;
done:
    SecureZeroMemory(digest, sizeof(digest));
    ReleaseSRWLockExclusive(&m->lock);
    return ok;
}
#endif
void raya_snapshot_reap(RAYA_READ_SNAPSHOT_MANAGER *m)
{
    raya_snapshot_reap_at(m, GetTickCount64());
}

BOOL raya_snapshot_manager_shutdown(RAYA_READ_SNAPSHOT_MANAGER *m)
{
    BOOL ok = TRUE;
    if (m == NULL) return TRUE;
    if (!m->initialized &&
        (m->private_directory == NULL || m->private_directory == INVALID_HANDLE_VALUE) &&
        m->sha256 == NULL) return TRUE;
    AcquireSRWLockExclusive(&m->lock);
    m->closing = TRUE;
    for (SIZE_T i = 0; i < RAYA_SNAPSHOT_MAX_COUNT; ++i) {
        if (m->entries[i] != NULL) {
            if (destroy_entry(m->entries[i])) m->entries[i] = NULL;
            else { m->entries[i]->retired = TRUE; ok = FALSE; }
        }
    }
    if (ok && m->private_directory != INVALID_HANDLE_VALUE) {
        if (!m->private_directory_delete_marked) {
            if (!mark_delete_on_close(m->private_directory)) ok = FALSE;
            else m->private_directory_delete_marked = TRUE;
        }
        if (ok && !raya_close_owned_handle(&m->private_directory)) ok = FALSE;
    }
    if (m->sha256 != NULL) {
        if (ok && m->private_directory == INVALID_HANDLE_VALUE) {
            if (BCryptCloseAlgorithmProvider(m->sha256, 0) < 0) ok = FALSE;
            else m->sha256 = NULL;
        }
    }
    if (ok && m->private_directory == INVALID_HANDLE_VALUE && m->sha256 == NULL) {
        SecureZeroMemory(m->service_sid, sizeof(m->service_sid));
        m->service_sid_length = 0;
        m->initialized = FALSE;
    }
    ReleaseSRWLockExclusive(&m->lock);
    return ok;
}
