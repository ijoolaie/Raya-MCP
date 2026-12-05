#define _WIN32_WINNT 0x0602
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <aclapi.h>
#include <stdio.h>
#include <string.h>

#include "root-registry.h"

#pragma comment(lib, "Advapi32.lib")

static unsigned passed;
static unsigned failed;

#define CHECK(label, expression) do { \
    if (expression) { printf("PASS %s\n", label); ++passed; } \
    else { printf("FAIL %s (error=%lu)\n", label, (unsigned long)GetLastError()); ++failed; } \
} while (0)

typedef struct SID_FIXTURES {
    HANDLE token;
    BYTE *token_user;
    PSID service;
    PSID system;
    PSID admins;
    PSID client;
    PSID everyone;
} SID_FIXTURES;

static void free_sid_fixtures(SID_FIXTURES *sids)
{
    if (sids->token_user != NULL) HeapFree(GetProcessHeap(), 0, sids->token_user);
    if (sids->token != NULL) CloseHandle(sids->token);
    if (sids->client != NULL) HeapFree(GetProcessHeap(), 0, sids->client);
    if (sids->system != NULL) HeapFree(GetProcessHeap(), 0, sids->system);
    if (sids->admins != NULL) HeapFree(GetProcessHeap(), 0, sids->admins);
    if (sids->everyone != NULL) HeapFree(GetProcessHeap(), 0, sids->everyone);
    ZeroMemory(sids, sizeof(*sids));
}

static BOOL init_sid_fixtures(SID_FIXTURES *sids)
{
    DWORD needed = 0;
    DWORD sid_size;
    ZeroMemory(sids, sizeof(*sids));
    if (!OpenProcessToken(GetCurrentProcess(), TOKEN_QUERY, &sids->token))
        return FALSE;
    (void)GetTokenInformation(sids->token, TokenUser, NULL, 0, &needed);
    if (needed == 0)
        return FALSE;
    sids->token_user = (BYTE *)HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, needed);
    if (sids->token_user == NULL ||
        !GetTokenInformation(sids->token, TokenUser, sids->token_user,
            needed, &needed))
        return FALSE;
    sids->service = ((TOKEN_USER *)sids->token_user)->User.Sid;

    sid_size = SECURITY_MAX_SID_SIZE;
    sids->client = (PSID)HeapAlloc(GetProcessHeap(), 0, sid_size);
    if (sids->client == NULL || !CreateWellKnownSid(WinLocalServiceSid, NULL,
            sids->client, &sid_size))
        return FALSE;
    sid_size = SECURITY_MAX_SID_SIZE;
    sids->system = (PSID)HeapAlloc(GetProcessHeap(), 0, sid_size);
    if (sids->system == NULL || !CreateWellKnownSid(WinLocalSystemSid, NULL,
            sids->system, &sid_size))
        return FALSE;
    sid_size = SECURITY_MAX_SID_SIZE;
    sids->admins = (PSID)HeapAlloc(GetProcessHeap(), 0, sid_size);
    if (sids->admins == NULL || !CreateWellKnownSid(WinBuiltinAdministratorsSid,
            NULL, sids->admins, &sid_size))
        return FALSE;
    sid_size = SECURITY_MAX_SID_SIZE;
    sids->everyone = (PSID)HeapAlloc(GetProcessHeap(), 0, sid_size);
    if (sids->everyone == NULL || !CreateWellKnownSid(WinWorldSid, NULL,
            sids->everyone, &sid_size))
        return FALSE;
    return TRUE;
}
static BOOL create_policy_directory(
    const wchar_t *path,
    SID_FIXTURES *sids,
    unsigned variant)
{
    PACL acl = NULL;
    PSECURITY_DESCRIPTOR sd = NULL;
    DWORD acl_size = sizeof(ACL);
    DWORD inherit = OBJECT_INHERIT_ACE | CONTAINER_INHERIT_ACE;
    DWORD client_flags = inherit;
    ACCESS_MASK client_mask = FILE_READ_DATA | FILE_READ_ATTRIBUTES |
        READ_CONTROL | SYNCHRONIZE | FILE_LIST_DIRECTORY | FILE_TRAVERSE;
    SECURITY_ATTRIBUTES sa;
    BOOL ok = FALSE;
    if (variant == 5)
        return CreateDirectoryW(path, NULL);

    acl_size += sizeof(ACCESS_ALLOWED_ACE) + GetLengthSid(sids->service) - sizeof(DWORD);
    acl_size += sizeof(ACCESS_ALLOWED_ACE) + GetLengthSid(sids->system) - sizeof(DWORD);
    acl_size += sizeof(ACCESS_ALLOWED_ACE) + GetLengthSid(sids->admins) - sizeof(DWORD);
    acl_size += sizeof(ACCESS_ALLOWED_ACE) +
        ((variant == 3 ? GetLengthSid(sids->service) : GetLengthSid(sids->client)) - sizeof(DWORD));
    if (variant == 1)
        acl_size += sizeof(ACCESS_ALLOWED_ACE) + GetLengthSid(sids->everyone) - sizeof(DWORD);

    acl = (PACL)LocalAlloc(LMEM_FIXED, acl_size);
    sd = (PSECURITY_DESCRIPTOR)LocalAlloc(LMEM_FIXED, SECURITY_DESCRIPTOR_MIN_LENGTH);
    if (acl == NULL || sd == NULL || !InitializeAcl(acl, acl_size, ACL_REVISION))
        goto done;

    if (!AddAccessAllowedAceEx(acl, ACL_REVISION, inherit, FILE_ALL_ACCESS, sids->service) ||
        !AddAccessAllowedAceEx(acl, ACL_REVISION, inherit, FILE_ALL_ACCESS, sids->system) ||
        !AddAccessAllowedAceEx(acl, ACL_REVISION, inherit, FILE_ALL_ACCESS, sids->admins))
        goto done;

    if (variant == 2)
        client_mask = FILE_ALL_ACCESS;
    if (variant == 3) {
        if (!AddAccessAllowedAceEx(acl, ACL_REVISION, inherit,
                FILE_ALL_ACCESS, sids->service))
            goto done;
    } else {
        if (variant == 4)
            client_flags = OBJECT_INHERIT_ACE;
        if (!AddAccessAllowedAceEx(acl, ACL_REVISION, client_flags,
                client_mask, sids->client))
            goto done;
    }

    if (variant == 1 &&
        !AddAccessAllowedAceEx(acl, ACL_REVISION, inherit,
            FILE_READ_DATA | FILE_READ_ATTRIBUTES, sids->everyone))
        goto done;

    if (!InitializeSecurityDescriptor(sd, SECURITY_DESCRIPTOR_REVISION) ||
        !SetSecurityDescriptorOwner(sd, sids->service, FALSE) ||
        !SetSecurityDescriptorDacl(sd, TRUE, acl, FALSE))
        goto done;
    if (variant != 5 &&
        !SetSecurityDescriptorControl(sd, SE_DACL_PROTECTED, SE_DACL_PROTECTED))
        goto done;

    sa.nLength = sizeof(sa);
    sa.lpSecurityDescriptor = sd;
    sa.bInheritHandle = FALSE;
    ok = CreateDirectoryW(path, &sa);
    if (ok && variant == 5) {
        DWORD error = SetNamedSecurityInfoW((LPWSTR)path, SE_FILE_OBJECT,
            UNPROTECTED_DACL_SECURITY_INFORMATION, NULL, NULL, NULL, NULL);
        if (error != ERROR_SUCCESS) {
            (void)RemoveDirectoryW(path);
            SetLastError(error);
            ok = FALSE;
        }
    }

done:
    if (sd != NULL) LocalFree(sd);
    if (acl != NULL) LocalFree(acl);
    return ok;
}

static HANDLE open_policy_directory(const wchar_t *path)
{
    return CreateFileW(path,
        FILE_LIST_DIRECTORY | FILE_READ_ATTRIBUTES | READ_CONTROL,
        FILE_SHARE_READ, NULL, OPEN_EXISTING,
        FILE_FLAG_BACKUP_SEMANTICS | FILE_FLAG_OPEN_REPARSE_POINT, NULL);
}

static BOOL create_client_writable_destination(
    const wchar_t *path,
    SID_FIXTURES *sids)
{
    DWORD acl_size = sizeof(ACL);
    DWORD inherit = OBJECT_INHERIT_ACE | CONTAINER_INHERIT_ACE;
    PACL acl = NULL;
    PSECURITY_DESCRIPTOR sd = NULL;
    SECURITY_ATTRIBUTES sa;
    BOOL ok = FALSE;

    acl_size += sizeof(ACCESS_ALLOWED_ACE) +
        GetLengthSid(sids->service) - sizeof(DWORD);
    acl_size += sizeof(ACCESS_ALLOWED_ACE) +
        GetLengthSid(sids->client) - sizeof(DWORD);
    acl = (PACL)LocalAlloc(LMEM_FIXED, acl_size);
    sd = (PSECURITY_DESCRIPTOR)LocalAlloc(LMEM_FIXED,
        SECURITY_DESCRIPTOR_MIN_LENGTH);
    if (acl == NULL || sd == NULL ||
        !InitializeAcl(acl, acl_size, ACL_REVISION) ||
        !AddAccessAllowedAceEx(acl, ACL_REVISION, inherit,
            FILE_ALL_ACCESS, sids->service) ||
        !AddAccessAllowedAceEx(acl, ACL_REVISION, inherit,
            FILE_ALL_ACCESS, sids->client) ||
        !InitializeSecurityDescriptor(sd, SECURITY_DESCRIPTOR_REVISION) ||
        !SetSecurityDescriptorOwner(sd, sids->service, FALSE) ||
        !SetSecurityDescriptorDacl(sd, TRUE, acl, FALSE) ||
        !SetSecurityDescriptorControl(sd, SE_DACL_PROTECTED, SE_DACL_PROTECTED))
        goto done;

    sa.nLength = sizeof(sa);
    sa.lpSecurityDescriptor = sd;
    sa.bInheritHandle = FALSE;
    ok = CreateDirectoryW(path, &sa);

done:
    if (sd != NULL) LocalFree(sd);
    if (acl != NULL) LocalFree(acl);
    return ok;
}
static void test_client_read_only_and_hardlink(
    const wchar_t *root_path,
    const wchar_t *temp,
    SID_FIXTURES *sids)
{
    wchar_t file_path[MAX_PATH];
    wchar_t link_path[MAX_PATH];
    wchar_t destination_path[MAX_PATH];
    wchar_t dummy_path[MAX_PATH];
    HANDLE file = INVALID_HANDLE_VALUE;
    HANDLE token = NULL;
    HANDLE restricted = NULL;
    SID_AND_ATTRIBUTES restricted_sid;
    const char payload[] = "root-policy-inheritance";
    DWORD written = 0;
    DWORD read_count = 0;
    char readback[sizeof(payload)] = { 0 };
    FILE_STANDARD_INFO standard;
    BOOL linked;
    DWORD link_error;

    (void)swprintf_s(file_path, MAX_PATH, L"%s\\payload.txt", root_path);
    (void)swprintf_s(destination_path, MAX_PATH, L"%s\\RayaHardlinkDestination-%lu", temp, (unsigned long)GetCurrentProcessId());
    (void)swprintf_s(link_path, MAX_PATH, L"%s\\client-link.txt", destination_path);
    (void)swprintf_s(dummy_path, MAX_PATH, L"%s\\client-write-test.txt", destination_path);
    CHECK("create client-writable external destination directory", create_client_writable_destination(destination_path, sids));
    file = CreateFileW(file_path, GENERIC_WRITE, 0, NULL, CREATE_NEW,
        FILE_ATTRIBUTE_NORMAL, NULL);
    CHECK("create child file under protected configured root",
        file != INVALID_HANDLE_VALUE);
    if (file == INVALID_HANDLE_VALUE)
        return;
    CHECK("write child fixture before client impersonation",
        WriteFile(file, payload, (DWORD)(sizeof(payload) - 1u), &written, NULL) &&
        written == sizeof(payload) - 1u);
    CloseHandle(file);

    if (!OpenProcessToken(GetCurrentProcess(),
            TOKEN_DUPLICATE | TOKEN_QUERY | TOKEN_IMPERSONATE, &token)) {
        CHECK("open process token for restricted client", FALSE);
        return;
    }
    restricted_sid.Sid = sids->client;
    restricted_sid.Attributes = 0;
    CHECK("create restricted client token requiring client SID access",
        CreateRestrictedToken(token, DISABLE_MAX_PRIVILEGE,
            0, NULL, 0, NULL, 1, &restricted_sid, &restricted));
    if (restricted == NULL) {
        CloseHandle(token);
        return;
    }
    CHECK("impersonate read-only configured-root client",
        ImpersonateLoggedOnUser(restricted));
    if (!OpenThreadToken(GetCurrentThread(), TOKEN_QUERY, TRUE, &file)) {
        CHECK("verify impersonation token is active", FALSE);
        RevertToSelf();
        CloseHandle(restricted);
        CloseHandle(token);
        return;
    }
    CloseHandle(file);
    file = CreateFileW(file_path, FILE_READ_DATA | FILE_READ_ATTRIBUTES | READ_CONTROL | SYNCHRONIZE,
        FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE,
        NULL, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, NULL);
    CHECK("authorized client can read inherited child file",
        file != INVALID_HANDLE_VALUE);
    CHECK("authorized client reads exact inherited file content",
        file != INVALID_HANDLE_VALUE &&
        ReadFile(file, readback, (DWORD)(sizeof(payload) - 1u), &read_count, NULL) &&
        read_count == sizeof(payload) - 1u &&
        memcmp(readback, payload, read_count) == 0);
    if (file != INVALID_HANDLE_VALUE)
        CloseHandle(file);

    file = CreateFileW(file_path, GENERIC_WRITE, FILE_SHARE_READ,
        NULL, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, NULL);
    CHECK("authorized client cannot open child file for write",
        file == INVALID_HANDLE_VALUE && GetLastError() == ERROR_ACCESS_DENIED);
    if (file != INVALID_HANDLE_VALUE)
        CloseHandle(file);

    file = CreateFileW(dummy_path, GENERIC_WRITE, 0, NULL, CREATE_NEW,
        FILE_ATTRIBUTE_NORMAL, NULL);
    CHECK("authorized client can create an unrelated file in external destination",
        file != INVALID_HANDLE_VALUE);
    if (file != INVALID_HANDLE_VALUE) {
        (void)WriteFile(file, payload, (DWORD)(sizeof(payload) - 1u), &written, NULL);
        CloseHandle(file);
        (void)DeleteFileW(dummy_path);
    }

    linked = CreateHardLinkW(link_path, file_path, NULL);
    link_error = linked ? ERROR_SUCCESS : GetLastError();
    CHECK("authorized client cannot create a hard link into configured root",
        !linked && link_error == ERROR_ACCESS_DENIED);
    if (linked)
        (void)DeleteFileW(link_path);
    file = CreateFileW(file_path, FILE_READ_ATTRIBUTES | READ_CONTROL,
        FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE,
        NULL, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, NULL);
    CHECK("denied hard-link attempt leaves exactly one file link",
        file != INVALID_HANDLE_VALUE &&
        GetFileInformationByHandleEx(file, FileStandardInfo, &standard, sizeof(standard)) &&
        standard.NumberOfLinks == 1);
    if (file != INVALID_HANDLE_VALUE)
        CloseHandle(file);

    CHECK("revert from restricted client impersonation", RevertToSelf());
    CloseHandle(restricted);
    CloseHandle(token);
    (void)DeleteFileW(file_path);
    (void)RemoveDirectoryW(destination_path);
    (void)sids;
}
static BOOL set_path_owner(
    const wchar_t *path, PSID owner_sid, BOOL directory)
{
    HANDLE object;
    DWORD error;

    object = CreateFileW(path, WRITE_OWNER | READ_CONTROL,
        FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE,
        NULL, OPEN_EXISTING,
        directory ? FILE_FLAG_BACKUP_SEMANTICS : FILE_ATTRIBUTE_NORMAL,
        NULL);
    if (object == INVALID_HANDLE_VALUE)
        return FALSE;

    error = SetSecurityInfo(object, SE_FILE_OBJECT,
        OWNER_SECURITY_INFORMATION, owner_sid, NULL, NULL, NULL);
    CloseHandle(object);
    if (error != ERROR_SUCCESS) {
        SetLastError(error);
        return FALSE;
    }
    return TRUE;
}

static BOOL write_policy_text_file(
    const wchar_t *path, const char *contents, PSID owner_sid)
{
    HANDLE file;
    DWORD length = (DWORD)strlen(contents);
    DWORD written = 0;
    BOOL ok;

    file = CreateFileW(path, GENERIC_WRITE, FILE_SHARE_READ, NULL,
        CREATE_NEW, FILE_ATTRIBUTE_NORMAL, NULL);
    if (file == INVALID_HANDLE_VALUE)
        return FALSE;
    ok = WriteFile(file, contents, length, &written, NULL) &&
        written == length;
    CloseHandle(file);
    return ok && set_path_owner(path, owner_sid, FALSE);
}

static BOOL add_unexpected_everyone_ace(const wchar_t *path, PSID everyone_sid)
{
    HANDLE file = INVALID_HANDLE_VALUE;

    PACL old_dacl = NULL;
    PACL new_dacl = NULL;
    PSECURITY_DESCRIPTOR sd = NULL;
    EXPLICIT_ACCESSW entry;
    DWORD error;
    BOOL ok = FALSE;

    file = CreateFileW(path, READ_CONTROL | WRITE_DAC,
        FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE,
        NULL, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, NULL);
    if (file == INVALID_HANDLE_VALUE)
        return FALSE;

    error = GetSecurityInfo(file, SE_FILE_OBJECT, DACL_SECURITY_INFORMATION,
        NULL, NULL, &old_dacl, NULL, &sd);
    if (error != ERROR_SUCCESS)
        goto done;

    ZeroMemory(&entry, sizeof(entry));
    entry.grfAccessPermissions = FILE_READ_DATA;
    entry.grfAccessMode = GRANT_ACCESS;
    entry.grfInheritance = NO_INHERITANCE;
    BuildTrusteeWithSidW(&entry.Trustee, everyone_sid);
    error = SetEntriesInAclW(1, &entry, old_dacl, &new_dacl);
    if (error != ERROR_SUCCESS)
        goto done;

    error = SetSecurityInfo(file, SE_FILE_OBJECT, DACL_SECURITY_INFORMATION,
        NULL, NULL, new_dacl, NULL);
    if (error == ERROR_SUCCESS)
        ok = TRUE;

done:
    if (sd != NULL)
        LocalFree(sd);
    if (new_dacl != NULL)
        LocalFree(new_dacl);
    CloseHandle(file);
    if (!ok)
        SetLastError(error);
    return ok;
}

static BOOL protect_file_dacl(const wchar_t *path)
{
    HANDLE file = CreateFileW(path, READ_CONTROL | WRITE_DAC,
        FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE,
        NULL, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, NULL);
    PACL dacl = NULL;
    PSECURITY_DESCRIPTOR sd = NULL;
    DWORD error;
    BOOL ok = FALSE;

    if (file == INVALID_HANDLE_VALUE)
        return FALSE;
    error = GetSecurityInfo(file, SE_FILE_OBJECT, DACL_SECURITY_INFORMATION,
        NULL, NULL, &dacl, NULL, &sd);
    if (error == ERROR_SUCCESS) {
        error = SetSecurityInfo(file, SE_FILE_OBJECT,
            DACL_SECURITY_INFORMATION | PROTECTED_DACL_SECURITY_INFORMATION,
            NULL, NULL, dacl, NULL);
        ok = error == ERROR_SUCCESS;
    }
    if (sd != NULL)
        LocalFree(sd);
    CloseHandle(file);
    if (!ok)
        SetLastError(error);
    return ok;
}

static void test_descendant_security_policy(
    const wchar_t *root_path,
    const wchar_t *temp,
    SID_FIXTURES *sids)
{
    wchar_t nested_path[MAX_PATH];
    wchar_t nested_file[MAX_PATH];
    wchar_t protected_path[MAX_PATH];
    wchar_t protected_file[MAX_PATH];
    wchar_t unexpected_file[MAX_PATH];
    wchar_t protected_leaf[MAX_PATH];
    RAYA_ROOT_REGISTRY registry = { 0 };
    RAYA_ROOT_CONFIG config = { "secure-descendants", root_path };
    RAYA_REQUEST_CONTEXT context = { 0 };
    raya_request request;
    HANDLE directory = INVALID_HANDLE_VALUE;
    HANDLE file = INVALID_HANDLE_VALUE;
    BOOL registry_ready = FALSE;

    (void)temp;
    (void)swprintf_s(nested_path, MAX_PATH, L"%s\\nested-valid", root_path);
    (void)swprintf_s(nested_file, MAX_PATH, L"%s\\nested-valid\\payload.txt", root_path);
    (void)swprintf_s(protected_path, MAX_PATH, L"%s\\protected-child", root_path);
    (void)swprintf_s(protected_file, MAX_PATH, L"%s\\protected-child\\payload.txt", root_path);
    (void)swprintf_s(unexpected_file, MAX_PATH, L"%s\\unexpected-trustee.txt", root_path);
    (void)swprintf_s(protected_leaf, MAX_PATH, L"%s\\protected-leaf.txt", root_path);

    CHECK("create inherited nested descendant directory",
        CreateDirectoryW(nested_path, NULL));
    CHECK("assign service owner to nested descendant directory",
        set_path_owner(nested_path, sids->service, TRUE));
    CHECK("create inherited nested descendant file",
        write_policy_text_file(nested_file, "nested-policy", sids->service));
    CHECK("create child directory with protected explicit DACL",
        create_policy_directory(protected_path, sids, 0));
    CHECK("create file below protected child directory",
        write_policy_text_file(protected_file, "protected-parent", sids->service));
    CHECK("create child file for unexpected trustee test",
        write_policy_text_file(unexpected_file, "unexpected-trustee", sids->service));
    CHECK("add unexpected Everyone ACE to existing child file",
        add_unexpected_everyone_ace(unexpected_file, sids->everyone));
    CHECK("create child file for protected DACL test",
        write_policy_text_file(protected_leaf, "protected-leaf", sids->service));
    CHECK("protect existing child file DACL",
        protect_file_dacl(protected_leaf));

    directory = CreateFileW(nested_path,
        FILE_LIST_DIRECTORY | FILE_TRAVERSE | FILE_READ_ATTRIBUTES | READ_CONTROL,
        FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE,
        NULL, OPEN_EXISTING, FILE_FLAG_BACKUP_SEMANTICS, NULL);
    CHECK("open inherited nested directory by HANDLE",
        directory != INVALID_HANDLE_VALUE);
    if (directory != INVALID_HANDLE_VALUE) {
        CHECK("accept exact inherited DACL on nested directory",
            raya_validate_descendant_security(
                directory, sids->service, sids->client, TRUE));
        CloseHandle(directory);
        directory = INVALID_HANDLE_VALUE;
    }

    file = CreateFileW(nested_file, FILE_READ_DATA | FILE_READ_ATTRIBUTES | READ_CONTROL,
        FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE,
        NULL, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, NULL);
    CHECK("open inherited nested file by HANDLE",
        file != INVALID_HANDLE_VALUE);
    if (file != INVALID_HANDLE_VALUE) {
        CHECK("accept exact inherited DACL on nested file",
            raya_validate_descendant_security(
                file, sids->service, sids->client, FALSE));
        CloseHandle(file);
        file = INVALID_HANDLE_VALUE;
    }

    directory = CreateFileW(protected_path,
        FILE_LIST_DIRECTORY | FILE_TRAVERSE | FILE_READ_ATTRIBUTES | READ_CONTROL,
        FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE,
        NULL, OPEN_EXISTING, FILE_FLAG_BACKUP_SEMANTICS, NULL);
    CHECK("open protected child directory by HANDLE",
        directory != INVALID_HANDLE_VALUE);
    if (directory != INVALID_HANDLE_VALUE) {
        CHECK("reject protected DACL on existing child directory",
            !raya_validate_descendant_security(
                directory, sids->service, sids->client, TRUE) &&
            GetLastError() == ERROR_ACCESS_DENIED);
        CloseHandle(directory);
        directory = INVALID_HANDLE_VALUE;
    }

    file = CreateFileW(unexpected_file, FILE_READ_DATA | FILE_READ_ATTRIBUTES | READ_CONTROL,
        FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE,
        NULL, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, NULL);
    CHECK("open child file with unexpected trustee by HANDLE",
        file != INVALID_HANDLE_VALUE);
    if (file != INVALID_HANDLE_VALUE) {
        CHECK("reject unexpected trustee in existing child DACL",
            !raya_validate_descendant_security(
                file, sids->service, sids->client, FALSE) &&
            GetLastError() == ERROR_ACCESS_DENIED);
        CloseHandle(file);
        file = INVALID_HANDLE_VALUE;
    }

    file = CreateFileW(protected_leaf, FILE_READ_DATA | FILE_READ_ATTRIBUTES | READ_CONTROL,
        FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE,
        NULL, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, NULL);
    CHECK("open child file with protected DACL by HANDLE",
        file != INVALID_HANDLE_VALUE);
    if (file != INVALID_HANDLE_VALUE) {
        CHECK("reject protected DACL on existing child file",
            !raya_validate_descendant_security(
                file, sids->service, sids->client, FALSE) &&
            GetLastError() == ERROR_ACCESS_DENIED);
        CloseHandle(file);
        file = INVALID_HANDLE_VALUE;
    }

    CHECK("initialize secure registry with copied service/client SIDs",
        raya_root_registry_init_secure(&registry, &config, 1,
            sids->service, sids->client));
    registry_ready = registry.initialized;
    {
        HANDLE root_view = NULL;
        CHECK("reopen secure configured root as independent HANDLE view",
            registry_ready && raya_reopen_pinned_directory(
                registry.entries[0].root_handle, &root_view));
        CHECK("validate protected DACL on reopened root HANDLE view",
            root_view != NULL && raya_validate_root_security(
                root_view, sids->service, sids->client));
        if (root_view != NULL)
            CloseHandle(root_view);
    }
    CHECK("secure registry retains valid copied SID policy",
        registry.secure_policy_enabled &&
        IsValidSid(registry.service_sid) && IsValidSid(registry.client_sid) &&
        EqualSid(registry.service_sid, sids->service) &&
        EqualSid(registry.client_sid, sids->client));

    directory = CreateFileW(nested_path,
        FILE_LIST_DIRECTORY | FILE_TRAVERSE | FILE_READ_ATTRIBUTES | READ_CONTROL,
        FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE,
        NULL, OPEN_EXISTING, FILE_FLAG_BACKUP_SEMANTICS, NULL);
    CHECK("revalidate nested directory with registry-owned SID copies",
        directory != INVALID_HANDLE_VALUE &&
        raya_validate_descendant_security(directory,
            registry.service_sid, registry.client_sid, TRUE));
    if (directory != INVALID_HANDLE_VALUE) {
        CloseHandle(directory);
        directory = INVALID_HANDLE_VALUE;
    }
    file = CreateFileW(nested_file,
        FILE_READ_DATA | FILE_READ_ATTRIBUTES | READ_CONTROL,
        FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE,
        NULL, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, NULL);
    CHECK("revalidate nested file with registry-owned SID copies",
        file != INVALID_HANDLE_VALUE &&
        raya_validate_descendant_security(file,
            registry.service_sid, registry.client_sid, FALSE));
    if (file != INVALID_HANDLE_VALUE) {
        CloseHandle(file);
        file = INVALID_HANDLE_VALUE;
    }

    ZeroMemory(&request, sizeof(request));
    request.operation = RAYA_OPERATION_READ_FILE;
    strcpy_s(request.root_id, sizeof(request.root_id), "secure-descendants");
    wcscpy_s(request.relative_path, (sizeof(request.relative_path) / sizeof(request.relative_path[0])),
        L"nested-valid\\payload.txt");
    CHECK("secure request accepts inherited nested directory and file",
        registry_ready &&
        raya_request_context_begin(&registry, &request, 1024u, &context));
    if (context.active)
        CHECK("close valid secure descendant request",
            raya_request_context_close(&context));

    request.operation = RAYA_OPERATION_LIST_DIRECTORY;
    wcscpy_s(request.relative_path,
        (sizeof(request.relative_path) / sizeof(request.relative_path[0])),
        L"nested-valid");
    CHECK("secure nested directory listing accepts inherited descendant DACL",
        registry_ready &&
        raya_request_context_begin(&registry, &request, 1024u, &context));
    if (context.active)
        CHECK("close secure nested directory listing",
            raya_request_context_close(&context));

    wcscpy_s(request.relative_path,
        (sizeof(request.relative_path) / sizeof(request.relative_path[0])),
        L"protected-child");
    CHECK("secure nested directory listing rejects protected child DACL",
        registry_ready &&
        !raya_request_context_begin(&registry, &request, 1024u, &context) &&
        GetLastError() == ERROR_ACCESS_DENIED);

    request.relative_path[0] = L'\0';
    CHECK("secure root listing revalidates the protected root HANDLE",
        registry_ready &&
        raya_request_context_begin(&registry, &request, 1024u, &context));
    if (context.active)
        CHECK("close secure root directory listing",
            raya_request_context_close(&context));

    request.operation = RAYA_OPERATION_READ_FILE;
    wcscpy_s(request.relative_path, (sizeof(request.relative_path) / sizeof(request.relative_path[0])),
        L"protected-child\\payload.txt");
    CHECK("secure request rejects protected descendant directory",
        registry_ready &&
        !raya_request_context_begin(&registry, &request, 1024u, &context) &&
        GetLastError() == ERROR_ACCESS_DENIED);

    wcscpy_s(request.relative_path, (sizeof(request.relative_path) / sizeof(request.relative_path[0])),
        L"unexpected-trustee.txt");
    CHECK("secure request rejects unexpected descendant trustee",
        registry_ready &&
        !raya_request_context_begin(&registry, &request, 1024u, &context) &&
        GetLastError() == ERROR_ACCESS_DENIED);

    wcscpy_s(request.relative_path, (sizeof(request.relative_path) / sizeof(request.relative_path[0])),
        L"protected-leaf.txt");
    CHECK("secure request rejects protected descendant file DACL",
        registry_ready &&
        !raya_request_context_begin(&registry, &request, 1024u, &context) &&
        GetLastError() == ERROR_ACCESS_DENIED);

    if (registry.initialized)
        CHECK("close secure descendant registry", raya_root_registry_close(&registry));

    (void)DeleteFileW(nested_file);
    (void)DeleteFileW(protected_file);
    (void)DeleteFileW(unexpected_file);
    (void)DeleteFileW(protected_leaf);
    (void)RemoveDirectoryW(nested_path);
    (void)RemoveDirectoryW(protected_path);
}

int main(void)
{
    SID_FIXTURES sids;
    wchar_t temp[MAX_PATH];
    wchar_t paths[6][MAX_PATH];
    DWORD temp_length;
    const unsigned variants[] = { 0, 1, 2, 3, 4, 5 };
    const char *labels[] = {
        "accept exact protected owner/DACL policy",
        "reject additional Everyone ACE",
        "reject overbroad client rights",
        "reject duplicate service ACE in place of client",
        "reject incorrect ACE inheritance flags",
        "reject default inherited DACL"
    };
    BOOL fixtures_ok = TRUE;

    printf("ROOT_SECURITY_POLICY_TEST_BEGIN\n");
    CHECK("initialize service/client/system/admin SID fixtures",
        init_sid_fixtures(&sids));
    if (failed != 0) {
        free_sid_fixtures(&sids);
        return 1;
    }

    temp_length = GetTempPathW(MAX_PATH, temp);
    CHECK("obtain temp directory for root DACL fixtures",
        temp_length != 0 && temp_length < MAX_PATH);
    if (temp_length == 0 || temp_length >= MAX_PATH) {
        free_sid_fixtures(&sids);
        return 1;
    }

    for (size_t i = 0; i < (sizeof(variants) / sizeof(variants[0])); ++i) {
        (void)swprintf_s(paths[i], MAX_PATH,
            L"%sRayaRootSecurity-%lu-%llu-%u", temp,
            (unsigned long)GetCurrentProcessId(),
            (unsigned long long)GetTickCount64(), (unsigned)i);
        if (!create_policy_directory(paths[i], &sids, variants[i])) {
            printf("FATAL create security fixture %u failed: %lu\n",
                (unsigned)i, (unsigned long)GetLastError());
            fixtures_ok = FALSE;
            break;
        }
    }
    CHECK("create all protected/untrusted DACL fixtures", fixtures_ok);

    if (fixtures_ok) {
        test_client_read_only_and_hardlink(paths[0], temp, &sids);
        for (size_t i = 0; i < (sizeof(variants) / sizeof(variants[0])); ++i) {
            HANDLE root = open_policy_directory(paths[i]);
            CHECK("open root security fixture with READ_CONTROL",
                root != INVALID_HANDLE_VALUE);
            if (root == INVALID_HANDLE_VALUE)
                continue;
            CHECK(labels[i], raya_validate_root_security(
                root, sids.service, sids.client) == (variants[i] == 0));
            CloseHandle(root);
        }

        {
            RAYA_ROOT_REGISTRY registry = { 0 };
            RAYA_ROOT_CONFIG config = { "secure", paths[0] };
            CHECK("secure registry init accepts exact root policy",
                raya_root_registry_init_secure(&registry, &config, 1,
                    sids.service, sids.client));
            CHECK("secure registry retains validated root",
                registry.initialized && registry.count == 1);
            CHECK("close secure registry after policy validation",
                raya_root_registry_close(&registry));
        }

        test_descendant_security_policy(paths[0], temp, &sids);

        {
            RAYA_ROOT_REGISTRY registry = { 0 };
            RAYA_ROOT_CONFIG config = { "untrusted", paths[1] };
            CHECK("secure registry init rejects overbroad root DACL",
                !raya_root_registry_init_secure(&registry, &config, 1,
                    sids.service, sids.client) &&
                !registry.initialized && registry.count == 0);
        }
    }

    for (size_t i = 0; i < (sizeof(variants) / sizeof(variants[0])); ++i)
        (void)RemoveDirectoryW(paths[i]);
    free_sid_fixtures(&sids);

    printf("ROOT_SECURITY_POLICY_TESTS: %u passed, %u failed\n",
        passed, failed);
    return failed == 0 ? 0 : 1;
}