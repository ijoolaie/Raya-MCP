#define UNICODE
#define _UNICODE
#define _WIN32_WINNT 0x0602
#include <windows.h>
#include <objbase.h>
#include <winternl.h>
#include <winsvc.h>
#include <aclapi.h>
#include <sddl.h>
#include <wtsapi32.h>
#include <stdio.h>
#include <wchar.h>
#include <string.h>
#include <stdlib.h>
#include "root-registry.h"
#include "mutation-ops.h"
#include "relative-path.h"
#include "snapshot-manager.h"

#define SERVICE_NAME L"RayaFsBrokerV2Integrated20261128"
#define SERVICE_ACCOUNT L"NT SERVICE\\" SERVICE_NAME
#define ROOT_PATH L"C:\\ProgramData\\RayaFsBrokerV2IntegratedRoot-20261128"
#define ROOT2_PATH L"C:\\ProgramData\\RayaFsBrokerV2IntegratedRoot2-20261128"
#define ROOT_OLD_PATH L"C:\\ProgramData\\RayaFsBrokerV2IntegratedRoot-20261128-original"
#define OLD_PAYLOAD_PATH ROOT_OLD_PATH L"\\payload.txt"
#define PAYLOAD_PATH ROOT_PATH L"\\payload.txt"
#define CONFIG_PATH L"C:\\ProgramData\\RayaFsBrokerV2IntegratedConfig-20261128"
#define POLICY_PATH CONFIG_PATH L"\\client.policy"
#define ROOTS_POLICY_PATH CONFIG_PATH L"\\roots.policy"
#define BIN_PATH L"C:\\ProgramData\\RayaFsBrokerV2IntegratedBin-20261128"
#define BIN_EXE_PATH BIN_PATH L"\\broker-v2.exe"
#define PIPE_NAME L"\\\\.\\pipe\\RayaFsBrokerV2IntegratedPipe20261128"
#define MAX_REQUEST 256
#define MAX_PAYLOAD RAYA_MAX_RESPONSE_BYTES

static SERVICE_STATUS_HANDLE g_status_handle;
static SERVICE_STATUS g_status;
static HANDLE g_stop_event;
static HANDLE g_service_thread;
static HANDLE g_root_handle = INVALID_HANDLE_VALUE;
static HANDLE g_programdata_handle = INVALID_HANDLE_VALUE;
static HANDLE g_config_handle = INVALID_HANDLE_VALUE;
static PSID g_service_sid = NULL;
static RAYA_ROOT_REGISTRY g_root_registry;
static ULONGLONG g_root_registry_generation;
static RAYA_READ_SNAPSHOT_MANAGER g_snapshot_manager;
static HANDLE g_client_pipe = INVALID_HANDLE_VALUE;
#ifdef RAYA_BROKER_TEST_TOKEN_QUERY_FAILURE
static BOOL g_test_fail_token_session_query;
#endif

typedef BOOL (WINAPI *RayaSetServiceStatusFn)(
    SERVICE_STATUS_HANDLE, LPSERVICE_STATUS);

static SRWLOCK g_status_lock = SRWLOCK_INIT;
static DWORD g_status_checkpoint;
static RayaSetServiceStatusFn g_set_service_status;

static BOOL report_service_status(DWORD state, DWORD win32_exit, DWORD wait_hint)
{
    BOOL ok;
    DWORD error = ERROR_SUCCESS;

    AcquireSRWLockExclusive(&g_status_lock);
    if (g_status_handle == NULL) {
        ReleaseSRWLockExclusive(&g_status_lock);
        SetLastError(ERROR_INVALID_HANDLE);
        return FALSE;
    }

    if (state == SERVICE_START_PENDING || state == SERVICE_STOP_PENDING) {
        if (g_status.dwCurrentState != state)
            g_status_checkpoint = 0;
        if (++g_status_checkpoint == 0)
            g_status_checkpoint = 1;
        g_status.dwCheckPoint = g_status_checkpoint;
        g_status.dwWaitHint = wait_hint != 0 ? wait_hint : 1000;
        g_status.dwControlsAccepted = 0;
    } else {
        g_status_checkpoint = 0;
        g_status.dwCheckPoint = 0;
        g_status.dwWaitHint = 0;
        g_status.dwControlsAccepted = state == SERVICE_RUNNING
            ? SERVICE_ACCEPT_STOP | SERVICE_ACCEPT_SHUTDOWN : 0;
    }

    g_status.dwCurrentState = state;
    g_status.dwWin32ExitCode = win32_exit;
    g_status.dwServiceSpecificExitCode = 0;
    ok = g_set_service_status != NULL
        ? g_set_service_status(g_status_handle, &g_status)
        : SetServiceStatus(g_status_handle, &g_status);
    if (!ok)
        error = GetLastError();
    ReleaseSRWLockExclusive(&g_status_lock);

    if (!ok)
        SetLastError(error != ERROR_SUCCESS ? error : ERROR_GEN_FAILURE);
    return ok;
}

static SERVICE_STATUS g_service_status_test_records[8];
static DWORD g_service_status_test_count;
static BOOL g_service_status_test_fail;

static BOOL WINAPI capture_service_status_test(
    SERVICE_STATUS_HANDLE handle, LPSERVICE_STATUS status)
{
    if (handle == NULL || status == NULL) {
        SetLastError(ERROR_INVALID_PARAMETER);
        return FALSE;
    }
    if (g_service_status_test_count < ARRAYSIZE(g_service_status_test_records))
        g_service_status_test_records[g_service_status_test_count] = *status;
    ++g_service_status_test_count;
    if (g_service_status_test_fail) {
        SetLastError(ERROR_ACCESS_DENIED);
        return FALSE;
    }
    return TRUE;
}

static BOOL service_status_test_check(const wchar_t *label, BOOL condition)
{
    wprintf(L"%ls %ls\n", condition ? L"PASS" : L"FAIL", label);
    return condition;
}

/*
 * A single global mutex serializes Broker startup with offline roots.policy
 * maintenance. The service owns it from before config reads until shutdown.
 * The updater must acquire the same object before checking SCM STOPPED.
 */
#define RAYA_ROOTS_POLICY_GATE_NAME L"Global\\RayaFsBrokerV2IntegratedRootsPolicyGate20261128"
#define RAYA_ROOTS_POLICY_GATE_WAIT_MS 30000u

static BOOL validate_roots_policy_gate_security(HANDLE gate, PSID service_sid)
{
    PACL dacl = NULL;
    PSECURITY_DESCRIPTOR sd = NULL;
    PSID admins_sid = NULL;
    BYTE system_buffer[SECURITY_MAX_SID_SIZE];
    DWORD system_size = sizeof(system_buffer);
    PSID system_sid = (PSID)system_buffer;
    SID_IDENTIFIER_AUTHORITY nt = SECURITY_NT_AUTHORITY;
    SECURITY_DESCRIPTOR_CONTROL control = 0;
    DWORD revision = 0;
    BOOL seen_service = FALSE, seen_system = FALSE, seen_admins = FALSE;
    BOOL ok = FALSE;

    if (gate == NULL || gate == INVALID_HANDLE_VALUE || service_sid == NULL)
        goto done;
    if (!AllocateAndInitializeSid(&nt, 2, SECURITY_BUILTIN_DOMAIN_RID,
            DOMAIN_ALIAS_RID_ADMINS, 0, 0, 0, 0, 0, 0, &admins_sid) ||
        !CreateWellKnownSid(WinLocalSystemSid, NULL, system_sid, &system_size))
        goto done;
    if (GetSecurityInfo(gate, SE_KERNEL_OBJECT,
            DACL_SECURITY_INFORMATION, NULL, NULL, &dacl, NULL, &sd) != ERROR_SUCCESS ||
        dacl == NULL ||
        !GetSecurityDescriptorControl(sd, &control, &revision) ||
        (control & SE_DACL_PROTECTED) == 0 ||
        !IsValidAcl(dacl) || dacl->AceCount != 3)
        goto done;

    for (DWORD i = 0; i < dacl->AceCount; ++i) {
        ACE_HEADER *header = NULL;
        ACCESS_ALLOWED_ACE *ace;
        PSID trustee;
        BOOL *seen;
        if (!GetAce(dacl, i, (LPVOID *)&header) ||
            header->AceType != ACCESS_ALLOWED_ACE_TYPE ||
            header->AceFlags != 0)
            goto done;
        ace = (ACCESS_ALLOWED_ACE *)header;
        trustee = (PSID)&ace->SidStart;
        if (ace->Mask != MUTEX_ALL_ACCESS)
            goto done;
        if (EqualSid(trustee, service_sid))
            seen = &seen_service;
        else if (EqualSid(trustee, admins_sid))
            seen = &seen_admins;
        else if (EqualSid(trustee, system_sid))
            seen = &seen_system;
        else
            goto done;
        if (*seen)
            goto done;
        *seen = TRUE;
    }
    ok = seen_service && seen_system && seen_admins;

done:
    if (sd != NULL) LocalFree(sd);
    if (admins_sid != NULL) FreeSid(admins_sid);
    if (!ok) SetLastError(ERROR_ACCESS_DENIED);
    return ok;
}

static BOOL acquire_roots_policy_gate(
    PSID service_sid, HANDLE *gate_out, BOOL *abandoned_out)
{
    LPWSTR service_text = NULL;
    wchar_t sddl[512];
    PSECURITY_DESCRIPTOR sd = NULL;
    SECURITY_ATTRIBUTES sa;
    HANDLE gate = NULL;
    DWORD wait_result, error = ERROR_SUCCESS;
    ULONGLONG deadline;
    BOOL ok = FALSE;

    if (gate_out == NULL || abandoned_out == NULL || service_sid == NULL) {
        SetLastError(ERROR_INVALID_PARAMETER);
        return FALSE;
    }
    *gate_out = NULL;
    *abandoned_out = FALSE;
    if (!ConvertSidToStringSidW(service_sid, &service_text) ||
        _snwprintf_s(sddl, ARRAYSIZE(sddl), _TRUNCATE,
            L"D:P(A;;GA;;;SY)(A;;GA;;;BA)(A;;GA;;;%ls)",
            service_text) < 0 ||
        !ConvertStringSecurityDescriptorToSecurityDescriptorW(
            sddl, SDDL_REVISION_1, &sd, NULL)) {
        error = GetLastError();
        goto done;
    }
    sa.nLength = sizeof(sa);
    sa.lpSecurityDescriptor = sd;
    sa.bInheritHandle = FALSE;
    gate = CreateMutexW(&sa, FALSE, RAYA_ROOTS_POLICY_GATE_NAME);
    if (gate == NULL) {
        error = GetLastError();
        goto done;
    }
    if (!validate_roots_policy_gate_security(gate, service_sid)) {
        error = GetLastError();
        goto done;
    }
    deadline = GetTickCount64() + RAYA_ROOTS_POLICY_GATE_WAIT_MS;
    for (;;) {
        wait_result = WaitForSingleObject(gate, 1000u);
        if (wait_result == WAIT_OBJECT_0) {
            ok = TRUE;
            break;
        }
        if (wait_result == WAIT_ABANDONED) {
            *abandoned_out = TRUE;
            ok = TRUE;
            break;
        }
        if (wait_result != WAIT_TIMEOUT) {
            error = GetLastError();
            if (error == ERROR_SUCCESS) error = ERROR_GEN_FAILURE;
            break;
        }
        if (g_status_handle != NULL &&
            !report_service_status(SERVICE_START_PENDING, NO_ERROR,
                RAYA_ROOTS_POLICY_GATE_WAIT_MS + 5000u)) {
            error = GetLastError();
            if (error == ERROR_SUCCESS) error = ERROR_GEN_FAILURE;
            break;
        }
        if (GetTickCount64() >= deadline) {
            error = ERROR_TIMEOUT;
            break;
        }
    }

done:
    if (sd != NULL) LocalFree(sd);
    if (service_text != NULL) LocalFree(service_text);
    if (ok) {
        *gate_out = gate;
        if (*abandoned_out)
            OutputDebugStringW(L"Raya Broker roots.policy gate was abandoned; startup inventory remains fail-closed.\n");
    } else {
        if (gate != NULL) (void)raya_close_owned_handle_deferred(&gate);
        SetLastError(error == ERROR_SUCCESS ? ERROR_GEN_FAILURE : error);
    }
    return ok;
}

static BOOL release_roots_policy_gate(HANDLE *gate_ptr)
{
    HANDLE gate;
    DWORD error = ERROR_SUCCESS;
    BOOL released;
    if (gate_ptr == NULL || *gate_ptr == NULL)
        return TRUE;
    gate = *gate_ptr;
    *gate_ptr = NULL;
    released = ReleaseMutex(gate);
    if (!released) error = GetLastError();
    if (!raya_close_owned_handle_deferred(&gate) && error == ERROR_SUCCESS)
        error = GetLastError();
    if (error != ERROR_SUCCESS) {
        SetLastError(error);
        return FALSE;
    }
    return TRUE;
}

static int service_status_test(void)
{
    BOOL ok = TRUE;
    ZeroMemory(&g_status, sizeof(g_status));
    ZeroMemory(g_service_status_test_records, sizeof(g_service_status_test_records));
    g_status.dwServiceType = SERVICE_WIN32_OWN_PROCESS;
    g_status_checkpoint = 0;
    g_service_status_test_count = 0;
    g_service_status_test_fail = FALSE;
    g_status_handle = (SERVICE_STATUS_HANDLE)(ULONG_PTR)1u;
    g_set_service_status = capture_service_status_test;

    ok &= service_status_test_check(L"first START_PENDING reports checkpoint 1",
        report_service_status(SERVICE_START_PENDING, NO_ERROR, 10000) &&
        g_service_status_test_records[0].dwCheckPoint == 1 &&
        g_service_status_test_records[0].dwWaitHint == 10000 &&
        g_service_status_test_records[0].dwControlsAccepted == 0);
    ok &= service_status_test_check(L"repeated START_PENDING advances checkpoint",
        report_service_status(SERVICE_START_PENDING, NO_ERROR, 10000) &&
        g_service_status_test_records[1].dwCheckPoint == 2);
    ok &= service_status_test_check(L"RUNNING resets checkpoint and enables stop controls",
        report_service_status(SERVICE_RUNNING, NO_ERROR, 0) &&
        g_service_status_test_records[2].dwCheckPoint == 0 &&
        g_service_status_test_records[2].dwWaitHint == 0 &&
        g_service_status_test_records[2].dwControlsAccepted ==
            (SERVICE_ACCEPT_STOP | SERVICE_ACCEPT_SHUTDOWN));
    ok &= service_status_test_check(L"STOP_PENDING starts a fresh checkpoint and disables controls",
        report_service_status(SERVICE_STOP_PENDING, NO_ERROR, 5000) &&
        g_service_status_test_records[3].dwCheckPoint == 1 &&
        g_service_status_test_records[3].dwWaitHint == 5000 &&
        g_service_status_test_records[3].dwControlsAccepted == 0);
    ok &= service_status_test_check(L"STOPPED resets pending metadata and preserves exit code",
        report_service_status(SERVICE_STOPPED, ERROR_INVALID_DATA, 0) &&
        g_service_status_test_records[4].dwCheckPoint == 0 &&
        g_service_status_test_records[4].dwWaitHint == 0 &&
        g_service_status_test_records[4].dwWin32ExitCode == ERROR_INVALID_DATA);

    g_service_status_test_fail = TRUE;
    ok &= service_status_test_check(L"SetServiceStatus failure is propagated",
        !report_service_status(SERVICE_RUNNING, NO_ERROR, 0) &&
        GetLastError() == ERROR_ACCESS_DENIED);
    g_service_status_test_fail = FALSE;
    g_set_service_status = NULL;
    g_status_handle = NULL;
    g_status_checkpoint = 0;
    wprintf(L"SERVICE_STATUS_TESTS: %ls\n", ok ? L"PASS" : L"FAIL");
    return ok ? 0 : 1;
}

static void err(const wchar_t *where, DWORD e) {
    fwprintf(stderr, L"%ls: %lu\n", where, e);
}
static BOOL lookup_sid(const wchar_t *name, PSID *out) {
    DWORD ns=0, nd=0; SID_NAME_USE use;
    LookupAccountNameW(NULL,name,NULL,&ns,NULL,&nd,&use);
    if(GetLastError()!=ERROR_INSUFFICIENT_BUFFER) return FALSE;
    PSID s=(PSID)LocalAlloc(LMEM_FIXED,ns);
    wchar_t *d=(wchar_t*)LocalAlloc(LMEM_FIXED,(nd?nd:1)*sizeof(wchar_t));
    if(!s||!d){if(s)LocalFree(s);if(d)LocalFree(d);SetLastError(ERROR_OUTOFMEMORY);return FALSE;}
    if(!LookupAccountNameW(NULL,name,s,&ns,d,&nd,&use)){DWORD e=GetLastError();LocalFree(s);LocalFree(d);SetLastError(e);return FALSE;}
    LocalFree(d);*out=s;return TRUE;
}
static BOOL privilege_enabled(HANDLE token, const wchar_t *name)
{
    LUID target;
    DWORD bytes = 0;
    TOKEN_PRIVILEGES *privileges = NULL;
    BOOL enabled = FALSE;
    if (!LookupPrivilegeValueW(NULL, name, &target))
        return TRUE; /* fail closed if the privilege cannot be identified */
    (void)GetTokenInformation(token, TokenPrivileges, NULL, 0, &bytes);
    if (GetLastError() != ERROR_INSUFFICIENT_BUFFER || bytes == 0)
        return TRUE;
    privileges = (TOKEN_PRIVILEGES *)HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, bytes);
    if (privileges == NULL)
        return TRUE;
    if (!GetTokenInformation(token, TokenPrivileges, privileges, bytes, &bytes)) {
        HeapFree(GetProcessHeap(), 0, privileges);
        return TRUE;
    }
    for (DWORD i = 0; i < privileges->PrivilegeCount; ++i) {
        if (privileges->Privileges[i].Luid.LowPart == target.LowPart &&
            privileges->Privileges[i].Luid.HighPart == target.HighPart &&
            (privileges->Privileges[i].Attributes & SE_PRIVILEGE_ENABLED)) {
            enabled = TRUE;
            break;
        }
    }
    HeapFree(GetProcessHeap(), 0, privileges);
    return enabled;
}

static BOOL verify_service_identity(PSID expected_service_sid)
{
    HANDLE token = NULL;
    TOKEN_USER *user = NULL;
    TOKEN_GROUPS *groups = NULL;
    DWORD bytes = 0;
    BOOL member = FALSE;
    BOOL ok = FALSE;
    if (!OpenProcessToken(GetCurrentProcess(), TOKEN_QUERY, &token))
        return FALSE;
    (void)GetTokenInformation(token, TokenUser, NULL, 0, &bytes);
    if (GetLastError() != ERROR_INSUFFICIENT_BUFFER || bytes == 0)
        goto done;
    user = (TOKEN_USER *)HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, bytes);
    if (user == NULL ||
        !GetTokenInformation(token, TokenUser, user, bytes, &bytes))
        goto done;
    member = EqualSid(user->User.Sid, expected_service_sid);
    if (!member) {
        bytes = 0;
        (void)GetTokenInformation(token, TokenGroups, NULL, 0, &bytes);
        if (GetLastError() != ERROR_INSUFFICIENT_BUFFER || bytes == 0)
            goto done;
        groups = (TOKEN_GROUPS *)HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, bytes);
        if (groups == NULL ||
            !GetTokenInformation(token, TokenGroups, groups, bytes, &bytes))
            goto done;
        for (DWORD i = 0; i < groups->GroupCount; ++i) {
            if (EqualSid(groups->Groups[i].Sid, expected_service_sid) &&
                (groups->Groups[i].Attributes & SE_GROUP_ENABLED)) {
                member = TRUE;
                break;
            }
        }
    }
    if (!member)
        goto done;
    if (privilege_enabled(token, SE_BACKUP_NAME) ||
        privilege_enabled(token, SE_RESTORE_NAME) ||
        privilege_enabled(token, SE_TAKE_OWNERSHIP_NAME) ||
        privilege_enabled(token, SE_DEBUG_NAME))
        goto done;
    ok = TRUE;
done:
    if (groups != NULL)
        HeapFree(GetProcessHeap(), 0, groups);
    if (user != NULL)
        HeapFree(GetProcessHeap(), 0, user);
    if (token != NULL)
        (void)raya_close_owned_handle_deferred(&token);
    if (!ok)
        SetLastError(ERROR_ACCESS_DENIED);
    return ok;
}

static BOOL current_user(PSID *out, DWORD *session) {
    HANDLE t=NULL;DWORD n=0;BOOL ok=FALSE;
    if(!OpenProcessToken(GetCurrentProcess(),TOKEN_QUERY,&t))return FALSE;
    GetTokenInformation(t,TokenUser,NULL,0,&n);
    if(GetLastError()!=ERROR_INSUFFICIENT_BUFFER)goto done;
    TOKEN_USER *u=(TOKEN_USER*)LocalAlloc(LMEM_FIXED,n);
    if(!u)goto done;
    if(GetTokenInformation(t,TokenUser,u,n,&n)){
        DWORD z=GetLengthSid(u->User.Sid);*out=LocalAlloc(LMEM_FIXED,z);
        if(*out&&CopySid(z,*out,u->User.Sid)&&ProcessIdToSessionId(GetCurrentProcessId(),session))ok=TRUE;
    }
    LocalFree(u);
done: (void)raya_close_owned_handle_deferred(&t);return ok;
}
static BOOL set_privilege(HANDLE t,const wchar_t *name){
    TOKEN_PRIVILEGES p;LUID l;
    if(!LookupPrivilegeValueW(NULL,name,&l))return FALSE;
    p.PrivilegeCount=1;p.Privileges[0].Luid=l;p.Privileges[0].Attributes=SE_PRIVILEGE_ENABLED;
    if(!AdjustTokenPrivileges(t,FALSE,&p,sizeof(p),NULL,NULL))return FALSE;
    return GetLastError()!=ERROR_NOT_ALL_ASSIGNED;
}
static BOOL write_file_secure(const wchar_t *path,const void *data,DWORD size,SECURITY_ATTRIBUTES *sa){
    HANDLE h=CreateFileW(path,GENERIC_WRITE,0,sa,CREATE_NEW,FILE_ATTRIBUTE_NORMAL,NULL);
    if(h==INVALID_HANDLE_VALUE)return FALSE;
    DWORD n=0;BOOL ok=WriteFile(h,data,size,&n,NULL)&&n==size&&FlushFileBuffers(h);
    (void)raya_close_owned_handle_deferred(&h);return ok;
}
static BOOL publish_initial_roots_policy(
    const void *roots_policy, DWORD roots_policy_size,
    SECURITY_ATTRIBUTES *sa, PSID service_sid);

static BOOL create_config_directory(PSID svc, PSID sys, PSID admins,
                                    const void *policy, DWORD policy_size, const void *roots_policy, DWORD roots_policy_size)
{
    DWORD acl_size = sizeof(ACL) +
        (DWORD)sizeof(ACCESS_ALLOWED_ACE) + GetLengthSid(svc) - sizeof(DWORD) +
        (DWORD)sizeof(ACCESS_ALLOWED_ACE) + GetLengthSid(sys) - sizeof(DWORD) +
        (DWORD)sizeof(ACCESS_ALLOWED_ACE) + GetLengthSid(admins) - sizeof(DWORD);
    PACL acl = (PACL)LocalAlloc(LMEM_FIXED, acl_size);
    PSECURITY_DESCRIPTOR sd = (PSECURITY_DESCRIPTOR)LocalAlloc(
        LMEM_FIXED, SECURITY_DESCRIPTOR_MIN_LENGTH);
    BOOL ok = FALSE;
    if (!acl || !sd || !InitializeAcl(acl, acl_size, ACL_REVISION))
        goto done;
    DWORD inherit = OBJECT_INHERIT_ACE | CONTAINER_INHERIT_ACE;
    if (!AddAccessAllowedAceEx(acl, ACL_REVISION, inherit, FILE_ALL_ACCESS, svc) ||
        !AddAccessAllowedAceEx(acl, ACL_REVISION, inherit, FILE_ALL_ACCESS, sys) ||
        !AddAccessAllowedAceEx(acl, ACL_REVISION, inherit, FILE_ALL_ACCESS, admins) ||
        !InitializeSecurityDescriptor(sd, SECURITY_DESCRIPTOR_REVISION) ||
        !SetSecurityDescriptorOwner(sd, svc, FALSE) ||
        !SetSecurityDescriptorDacl(sd, TRUE, acl, FALSE) ||
        !SetSecurityDescriptorControl(sd, SE_DACL_PROTECTED, SE_DACL_PROTECTED))
        goto done;
    SECURITY_ATTRIBUTES sa = { sizeof(sa), sd, FALSE };
    if (!CreateDirectoryW(CONFIG_PATH, &sa) ||
        !write_file_secure(POLICY_PATH, policy, policy_size, &sa) ||
        !publish_initial_roots_policy(roots_policy, roots_policy_size, &sa, svc))
        goto done;
    ok = TRUE;
done:
    if (sd) LocalFree(sd);
    if (acl) LocalFree(acl);
    return ok;
}
static BOOL roots_is_supported_ntfs_volume(HANDLE root);
static BOOL validate_root_dacl(HANDLE root, PSID service_sid, PSID client_sid);

static BOOL append_fixture_root_policy_record(
    char *output, size_t capacity, size_t *used,
    const char *root_id, const char *leaf, const wchar_t *absolute_path,
    PSID service_sid, PSID client_sid)
{
    HANDLE root = INVALID_HANDLE_VALUE;
    FILE_ID_INFO identity;
    FILE_ATTRIBUTE_TAG_INFO tag;
    FILE_STANDARD_INFO standard;
    int written;

    if (output == NULL || used == NULL || root_id == NULL || leaf == NULL ||
        absolute_path == NULL || ((service_sid == NULL) != (client_sid == NULL)) ||
        *used >= capacity) {
        SetLastError(ERROR_INVALID_PARAMETER);
        return FALSE;
    }
    root = CreateFileW(absolute_path, FILE_READ_ATTRIBUTES | READ_CONTROL,
        FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, NULL,
        OPEN_EXISTING, FILE_FLAG_BACKUP_SEMANTICS | FILE_FLAG_OPEN_REPARSE_POINT,
        NULL);
    if (root == INVALID_HANDLE_VALUE) return FALSE;

    if (GetFileType(root) != FILE_TYPE_DISK ||
        !roots_is_supported_ntfs_volume(root) ||
        !GetFileInformationByHandleEx(root, FileIdInfo, &identity, sizeof(identity)) ||
        !GetFileInformationByHandleEx(root, FileAttributeTagInfo, &tag, sizeof(tag)) ||
        !GetFileInformationByHandleEx(root, FileStandardInfo, &standard, sizeof(standard)) ||
        (service_sid != NULL && !validate_root_dacl(root, service_sid, client_sid)) ||
        !standard.Directory || standard.DeletePending ||
        (tag.FileAttributes & (FILE_ATTRIBUTE_DIRECTORY | FILE_ATTRIBUTE_REPARSE_POINT)) !=
            FILE_ATTRIBUTE_DIRECTORY) {
        DWORD error = GetLastError();
        (void)raya_close_owned_handle_deferred(&root);
        SetLastError(error == ERROR_SUCCESS ? ERROR_INVALID_DATA : error);
        return FALSE;
    }
    (void)raya_close_owned_handle_deferred(&root);

    written = _snprintf_s(output + *used, capacity - *used, _TRUNCATE,
        "%s|%s|%016llx|", root_id, leaf,
        (unsigned long long)identity.VolumeSerialNumber);
    if (written < 0) {
        SetLastError(ERROR_INSUFFICIENT_BUFFER);
        return FALSE;
    }
    *used += (size_t)written;
    for (size_t i = 0; i < sizeof(identity.FileId.Identifier); ++i) {
        written = _snprintf_s(output + *used, capacity - *used, _TRUNCATE,
            "%02x", identity.FileId.Identifier[i]);
        if (written != 2) {
            SetLastError(ERROR_INSUFFICIENT_BUFFER);
            return FALSE;
        }
        *used += 2u;
    }
    if (*used + 1u >= capacity) {
        SetLastError(ERROR_INSUFFICIENT_BUFFER);
        return FALSE;
    }
    output[(*used)++] = '\n';
    output[*used] = '\0';
    return TRUE;
}

static BOOL build_fixture_roots_policy(
    char *output, size_t capacity, DWORD *output_size,
    PSID service_sid, PSID client_sid)
{
    FILETIME now;
    ULARGE_INTEGER generation;
    int written;
    size_t used = 0;

    if (output == NULL || output_size == NULL || service_sid == NULL ||
        client_sid == NULL || capacity < 64u) {
        SetLastError(ERROR_INVALID_PARAMETER);
        return FALSE;
    }
    *output_size = 0;
    GetSystemTimeAsFileTime(&now);
    generation.LowPart = now.dwLowDateTime;
    generation.HighPart = now.dwHighDateTime;
    if (generation.QuadPart == 0) generation.QuadPart = 1;

    written = _snprintf_s(output, capacity, _TRUNCATE,
        "v2\ngeneration|%016llx\n",
        (unsigned long long)generation.QuadPart);
    if (written < 0) {
        SetLastError(ERROR_INSUFFICIENT_BUFFER);
        return FALSE;
    }
    used = (size_t)written;
    if (!append_fixture_root_policy_record(output, capacity, &used,
            "fixture", "RayaFsBrokerV2IntegratedRoot-20261128", ROOT_PATH,
            service_sid, client_sid) ||
        !append_fixture_root_policy_record(output, capacity, &used,
            "archive", "RayaFsBrokerV2IntegratedRoot2-20261128", ROOT2_PATH,
            service_sid, client_sid))
        return FALSE;

    *output_size = (DWORD)used;
    return TRUE;
}

static BOOL prepare_fixture(void){
    PSID svc=NULL,user=NULL,sys=NULL,admins=NULL;PACL acl=NULL;PSECURITY_DESCRIPTOR sd=NULL;
    HANDLE tok=NULL;BOOL ok=FALSE;DWORD session=0;LPWSTR sidtext=NULL;DWORD asz;
    SID_IDENTIFIER_AUTHORITY nt=SECURITY_NT_AUTHORITY;
    if(!lookup_sid(SERVICE_ACCOUNT,&svc)||!current_user(&user,&session))goto done;
    if(!AllocateAndInitializeSid(&nt,1,SECURITY_LOCAL_SYSTEM_RID,0,0,0,0,0,0,0,&sys))goto done;
    if(!AllocateAndInitializeSid(&nt,2,SECURITY_BUILTIN_DOMAIN_RID,DOMAIN_ALIAS_RID_ADMINS,0,0,0,0,0,0,&admins))goto done;
    asz=sizeof(ACL);
    asz+=(DWORD)sizeof(ACCESS_ALLOWED_ACE)+GetLengthSid(svc)-sizeof(DWORD);
    asz+=(DWORD)sizeof(ACCESS_ALLOWED_ACE)+GetLengthSid(sys)-sizeof(DWORD);
    asz+=(DWORD)sizeof(ACCESS_ALLOWED_ACE)+GetLengthSid(admins)-sizeof(DWORD);
    asz+=(DWORD)sizeof(ACCESS_ALLOWED_ACE)+GetLengthSid(user)-sizeof(DWORD);
    acl=(PACL)LocalAlloc(LMEM_FIXED,asz);sd=(PSECURITY_DESCRIPTOR)LocalAlloc(LMEM_FIXED,SECURITY_DESCRIPTOR_MIN_LENGTH);
    if(!acl||!sd||!InitializeAcl(acl,asz,ACL_REVISION))goto done;
    DWORD inh=OBJECT_INHERIT_ACE|CONTAINER_INHERIT_ACE;
    DWORD ur=FILE_READ_DATA|FILE_READ_ATTRIBUTES|READ_CONTROL|SYNCHRONIZE|FILE_LIST_DIRECTORY|FILE_TRAVERSE;
    if(!AddAccessAllowedAceEx(acl,ACL_REVISION,inh,FILE_ALL_ACCESS,svc)||
       !AddAccessAllowedAceEx(acl,ACL_REVISION,inh,FILE_ALL_ACCESS,sys)||
       !AddAccessAllowedAceEx(acl,ACL_REVISION,inh,FILE_ALL_ACCESS,admins)||
       !AddAccessAllowedAceEx(acl,ACL_REVISION,inh,ur,user))goto done;
    if(!InitializeSecurityDescriptor(sd,SECURITY_DESCRIPTOR_REVISION)||
       !SetSecurityDescriptorOwner(sd,svc,FALSE)||
       !SetSecurityDescriptorDacl(sd,TRUE,acl,FALSE)||
       !SetSecurityDescriptorControl(sd,SE_DACL_PROTECTED,SE_DACL_PROTECTED))goto done;
    SECURITY_ATTRIBUTES sa={sizeof(sa),sd,FALSE};
    if(!OpenProcessToken(GetCurrentProcess(),TOKEN_ADJUST_PRIVILEGES|TOKEN_QUERY,&tok)||
       !set_privilege(tok,SE_RESTORE_NAME))goto done;
    if(!CreateDirectoryW(ROOT_PATH,&sa)){err(L"CreateDirectory fixture",GetLastError());goto done;}
    if(!CreateDirectoryW(ROOT2_PATH,&sa)){err(L"CreateDirectory second fixture",GetLastError());goto done;}
    if(!ConvertSidToStringSidW(user,&sidtext))goto done;
    char policy[256];int pn=_snprintf_s(policy,sizeof(policy),_TRUNCATE,"v2\n%ls\n",sidtext);
    if(pn<=0)goto done;
    const char payload[]="Raya isolated Broker v2 pinned-root read-only fixture\n";
    const char payload2[]="Raya isolated Broker v2 second configured root\n";
    char roots_policy[1024]; DWORD roots_policy_size=0;
    if(!build_fixture_roots_policy(roots_policy,sizeof(roots_policy),
            &roots_policy_size,svc,user))goto done;
    if(!create_config_directory(svc,sys,admins,policy,(DWORD)pn,roots_policy,roots_policy_size)||
       !write_file_secure(PAYLOAD_PATH,payload,(DWORD)(sizeof(payload)-1),&sa)||
       !write_file_secure(ROOT2_PATH L"\\payload.txt",payload2,(DWORD)(sizeof(payload2)-1),&sa))goto done;
    wprintf(L"FIXTURE_READY session=%lu\n",session);ok=TRUE;
done:
    if(tok)(void)raya_close_owned_handle_deferred(&tok);if(sidtext)LocalFree(sidtext);if(sd)LocalFree(sd);if(acl)LocalFree(acl);
    if(svc)LocalFree(svc);if(user)LocalFree(user);if(sys)FreeSid(sys);if(admins)FreeSid(admins);return ok;
}
static BOOL install_image(void){
    PSID svc=NULL,user=NULL,sys=NULL,admins=NULL;PACL acl=NULL;PSECURITY_DESCRIPTOR sd=NULL;HANDLE tok=NULL;BOOL ok=FALSE;
    SID_IDENTIFIER_AUTHORITY nt=SECURITY_NT_AUTHORITY;wchar_t src[MAX_PATH];DWORD z,as;
    if(!lookup_sid(SERVICE_ACCOUNT,&svc)||!current_user(&user,&z))goto done;
    if(!AllocateAndInitializeSid(&nt,1,SECURITY_LOCAL_SYSTEM_RID,0,0,0,0,0,0,0,&sys)||
       !AllocateAndInitializeSid(&nt,2,SECURITY_BUILTIN_DOMAIN_RID,DOMAIN_ALIAS_RID_ADMINS,0,0,0,0,0,0,&admins))goto done;
    as=sizeof(ACL);
    as+=(DWORD)sizeof(ACCESS_ALLOWED_ACE)+GetLengthSid(svc)-sizeof(DWORD);
    as+=(DWORD)sizeof(ACCESS_ALLOWED_ACE)+GetLengthSid(sys)-sizeof(DWORD);
    as+=(DWORD)sizeof(ACCESS_ALLOWED_ACE)+GetLengthSid(admins)-sizeof(DWORD);
    as+=(DWORD)sizeof(ACCESS_ALLOWED_ACE)+GetLengthSid(user)-sizeof(DWORD);
    acl=(PACL)LocalAlloc(LMEM_FIXED,as);sd=(PSECURITY_DESCRIPTOR)LocalAlloc(LMEM_FIXED,SECURITY_DESCRIPTOR_MIN_LENGTH);
    if(!acl||!sd||!InitializeAcl(acl,as,ACL_REVISION))goto done;
    DWORD inh=OBJECT_INHERIT_ACE|CONTAINER_INHERIT_ACE;
    if(!AddAccessAllowedAceEx(acl,ACL_REVISION,inh,FILE_ALL_ACCESS,svc)||
       !AddAccessAllowedAceEx(acl,ACL_REVISION,inh,FILE_ALL_ACCESS,sys)||
       !AddAccessAllowedAceEx(acl,ACL_REVISION,inh,FILE_ALL_ACCESS,admins)||
       !AddAccessAllowedAceEx(acl,ACL_REVISION,inh,FILE_GENERIC_READ|FILE_GENERIC_EXECUTE|READ_CONTROL|SYNCHRONIZE,user)||
       !InitializeSecurityDescriptor(sd,SECURITY_DESCRIPTOR_REVISION)||
       !SetSecurityDescriptorOwner(sd,svc,FALSE)||!SetSecurityDescriptorDacl(sd,TRUE,acl,FALSE)||
       !SetSecurityDescriptorControl(sd,SE_DACL_PROTECTED,SE_DACL_PROTECTED))goto done;
    SECURITY_ATTRIBUTES sa={sizeof(sa),sd,FALSE};
    if(!OpenProcessToken(GetCurrentProcess(),TOKEN_ADJUST_PRIVILEGES|TOKEN_QUERY,&tok)||!set_privilege(tok,SE_RESTORE_NAME))goto done;
    if(!CreateDirectoryW(BIN_PATH,&sa)){err(L"CreateDirectory image",GetLastError());goto done;}
    z=GetModuleFileNameW(NULL,src,MAX_PATH);if(!z||z>=MAX_PATH||!CopyFileW(src,BIN_EXE_PATH,TRUE))goto done;
    DWORD e=SetNamedSecurityInfoW(BIN_EXE_PATH,SE_FILE_OBJECT,OWNER_SECURITY_INFORMATION,svc,NULL,NULL,NULL);
    if(e!=ERROR_SUCCESS){err(L"Set image owner",e);goto done;}
    wprintf(L"IMAGE_READY\n");ok=TRUE;
done:
    if(tok)(void)raya_close_owned_handle_deferred(&tok);if(sd)LocalFree(sd);if(acl)LocalFree(acl);if(svc)LocalFree(svc);if(user)LocalFree(user);
    if(sys)FreeSid(sys);if(admins)FreeSid(admins);return ok;
}
#ifndef OBJ_DONT_REPARSE
#define OBJ_DONT_REPARSE 0x00001000L
#endif

typedef NTSTATUS (NTAPI *NtCreateFileFn)(
    PHANDLE, ACCESS_MASK, POBJECT_ATTRIBUTES, PIO_STATUS_BLOCK,
    PLARGE_INTEGER, ULONG, ULONG, ULONG, ULONG, PVOID, ULONG);

static HANDLE open_relative_regular(HANDLE root, const wchar_t *leaf,
                                    ACCESS_MASK access)
{
    HMODULE ntdll = GetModuleHandleW(L"ntdll.dll");
    NtCreateFileFn nt = ntdll ? (NtCreateFileFn)GetProcAddress(ntdll, "NtCreateFile") : NULL;
    UNICODE_STRING name;
    OBJECT_ATTRIBUTES oa;
    IO_STATUS_BLOCK iosb;
    HANDLE file = INVALID_HANDLE_VALUE;
    size_t chars = wcslen(leaf);
    if (!nt || root == INVALID_HANDLE_VALUE || chars == 0 || chars > 255 ||
        wcschr(leaf, L'\\') != NULL || wcschr(leaf, L'/') != NULL ||
        wcscmp(leaf, L".") == 0 || wcscmp(leaf, L"..") == 0) {
        SetLastError(ERROR_INVALID_NAME);
        return INVALID_HANDLE_VALUE;
    }
    name.Buffer = (PWSTR)leaf;
    name.Length = (USHORT)(chars * sizeof(wchar_t));
    name.MaximumLength = name.Length;
    InitializeObjectAttributes(&oa, &name, OBJ_CASE_INSENSITIVE | OBJ_DONT_REPARSE,
                               root, NULL);
    NTSTATUS status = nt(&file, access | FILE_READ_ATTRIBUTES | SYNCHRONIZE,
        &oa, &iosb, NULL, FILE_ATTRIBUTE_NORMAL, FILE_SHARE_READ,
        FILE_OPEN, FILE_SYNCHRONOUS_IO_NONALERT | FILE_OPEN_REPARSE_POINT |
        FILE_NON_DIRECTORY_FILE, NULL, 0);
    if (status < 0) {
        SetLastError(ERROR_ACCESS_DENIED);
        return INVALID_HANDLE_VALUE;
    }
    return file;
}

static void write_mutation_diagnostic(
    const char *stage, DWORD error,
    const RAYA_PUBLISH_DIAGNOSTIC *publish)
{
    HANDLE file = open_relative_regular(g_config_handle,
        L"mutation-diagnostic.txt", FILE_WRITE_DATA);
    char line[768];
    char temp_name[160] = { 0 };
    char destination_name[520] = { 0 };
    int length;
    LARGE_INTEGER zero;
    DWORD written = 0;
    if (file == INVALID_HANDLE_VALUE) return;
    if (publish != NULL) {
        (void)WideCharToMultiByte(CP_UTF8, 0, publish->temp_leaf, -1,
            temp_name, (int)sizeof(temp_name), NULL, NULL);
        (void)WideCharToMultiByte(CP_UTF8, 0, publish->destination_leaf, -1,
            destination_name, (int)sizeof(destination_name), NULL, NULL);
        length = _snprintf_s(line, sizeof(line), _TRUNCATE,
            "stage=%s win32=%lu hex=0x%08lX ntstatus=0x%08lX io_information=%llu temp=%s destination=%s temp_size=%llu volume=%08lX file_index=%08lX%08lX\r\n",
            stage != NULL ? stage : "unknown",
            (unsigned long)error, (unsigned long)error,
            (unsigned long)publish->native_status,
            (unsigned long long)publish->io_information,
            temp_name, destination_name,
            (unsigned long long)publish->temp_size,
            (unsigned long)publish->temp_volume_serial,
            publish->temp_file_index_high, publish->temp_file_index_low);
    } else {
        length = _snprintf_s(line, sizeof(line), _TRUNCATE,
            "stage=%s win32=%lu hex=0x%08lX\r\n",
            stage != NULL ? stage : "unknown",
            (unsigned long)error, (unsigned long)error);
    }
    zero.QuadPart = 0;
    if (length > 0 && SetFilePointerEx(file, zero, NULL, FILE_BEGIN) &&
        SetEndOfFile(file) &&
        WriteFile(file, line, (DWORD)length, &written, NULL) &&
        written == (DWORD)length)
        (void)FlushFileBuffers(file);
    (void)raya_close_owned_handle_deferred(&file);
}

static HANDLE open_relative_directory(HANDLE parent, const wchar_t *leaf,
                                      ACCESS_MASK access, ULONG share_access)
{
    HMODULE ntdll = GetModuleHandleW(L"ntdll.dll");
    NtCreateFileFn nt = ntdll ? (NtCreateFileFn)GetProcAddress(ntdll, "NtCreateFile") : NULL;
    UNICODE_STRING name;
    OBJECT_ATTRIBUTES oa;
    IO_STATUS_BLOCK iosb;
    HANDLE directory = INVALID_HANDLE_VALUE;
    size_t chars = wcslen(leaf);
    if (!nt || parent == INVALID_HANDLE_VALUE || chars == 0 || chars > 255 ||
        wcschr(leaf, L'\\') != NULL || wcschr(leaf, L'/') != NULL ||
        wcscmp(leaf, L".") == 0 || wcscmp(leaf, L"..") == 0) {
        SetLastError(ERROR_INVALID_NAME);
        return INVALID_HANDLE_VALUE;
    }
    name.Buffer = (PWSTR)leaf;
    name.Length = (USHORT)(chars * sizeof(wchar_t));
    name.MaximumLength = name.Length;
    InitializeObjectAttributes(&oa, &name, OBJ_CASE_INSENSITIVE | OBJ_DONT_REPARSE,
                               parent, NULL);
    NTSTATUS status = nt(&directory, access | FILE_READ_ATTRIBUTES | SYNCHRONIZE,
        &oa, &iosb, NULL, FILE_ATTRIBUTE_DIRECTORY, share_access,
        FILE_OPEN, FILE_SYNCHRONOUS_IO_NONALERT | FILE_OPEN_REPARSE_POINT |
        FILE_DIRECTORY_FILE, NULL, 0);
    if (status < 0) {
        SetLastError(ERROR_ACCESS_DENIED);
        return INVALID_HANDLE_VALUE;
    }
    return directory;
}
static BOOL validate_regular_file(HANDLE file, FILE_STANDARD_INFO *standard)
{
    FILE_ATTRIBUTE_TAG_INFO tag;
    if (GetFileType(file) != FILE_TYPE_DISK ||
        !GetFileInformationByHandleEx(file, FileAttributeTagInfo, &tag, sizeof(tag)) ||
        !GetFileInformationByHandleEx(file, FileStandardInfo, standard, sizeof(*standard)) ||
        (tag.FileAttributes & FILE_ATTRIBUTE_REPARSE_POINT) ||
        standard->Directory || standard->DeletePending ||
        standard->NumberOfLinks != 1 || standard->EndOfFile.QuadPart < 0 ||
        (ULONGLONG)standard->EndOfFile.QuadPart > MAX_PAYLOAD) {
        SetLastError(ERROR_ACCESS_DENIED);
        return FALSE;
    }
    return TRUE;
}

/*
 * A protected-DACL bit is not itself a security policy. Require exactly the
 * four ACEs provisioned by the fixture: service/SYSTEM/Administrators full
 * control and the authorized client read-only. Reject broad or unknown ACEs.
 */
static BOOL validate_root_dacl(HANDLE root, PSID service_sid, PSID client_sid)
{
    PSID owner = NULL;
    PACL dacl = NULL;
    PSECURITY_DESCRIPTOR sd = NULL;
    SECURITY_DESCRIPTOR_CONTROL control = 0;
    DWORD revision = 0;
    ACL_SIZE_INFORMATION info;
    SID_IDENTIFIER_AUTHORITY nt = SECURITY_NT_AUTHORITY;
    PSID system_sid = NULL;
    PSID admins_sid = NULL;
    BOOL seen_service = FALSE, seen_system = FALSE;
    BOOL seen_admins = FALSE, seen_client = FALSE;
    BOOL ok = FALSE;
    DWORD e = GetSecurityInfo(root, SE_FILE_OBJECT,
        OWNER_SECURITY_INFORMATION | DACL_SECURITY_INFORMATION,
        &owner, NULL, &dacl, NULL, &sd);
    if (e != ERROR_SUCCESS || owner == NULL || !EqualSid(owner, service_sid) ||
        dacl == NULL || !GetSecurityDescriptorControl(sd, &control, &revision) ||
        !(control & SE_DACL_PROTECTED) ||
        !GetAclInformation(dacl, &info, sizeof(info), AclSizeInformation) ||
        info.AceCount != 4)
        goto done;
    if (!AllocateAndInitializeSid(&nt, 1, SECURITY_LOCAL_SYSTEM_RID,
            0, 0, 0, 0, 0, 0, 0, &system_sid) ||
        !AllocateAndInitializeSid(&nt, 2, SECURITY_BUILTIN_DOMAIN_RID,
            DOMAIN_ALIAS_RID_ADMINS, 0, 0, 0, 0, 0, 0, &admins_sid))
        goto done;
    for (DWORD i = 0; i < info.AceCount; ++i) {
        ACE_HEADER *header = NULL;
        ACCESS_ALLOWED_ACE *ace;
        PSID trustee;
        BOOL *seen = NULL;
        ACCESS_MASK expected_mask = 0;
        if (!GetAce(dacl, i, (LPVOID *)&header) ||
            header->AceType != ACCESS_ALLOWED_ACE_TYPE ||
            header->AceFlags != (OBJECT_INHERIT_ACE | CONTAINER_INHERIT_ACE))
            goto done;
        ace = (ACCESS_ALLOWED_ACE *)header;
        trustee = (PSID)&ace->SidStart;
        if (EqualSid(trustee, service_sid)) {
            seen = &seen_service;
            expected_mask = FILE_ALL_ACCESS;
        } else if (EqualSid(trustee, system_sid)) {
            seen = &seen_system;
            expected_mask = FILE_ALL_ACCESS;
        } else if (EqualSid(trustee, admins_sid)) {
            seen = &seen_admins;
            expected_mask = FILE_ALL_ACCESS;
        } else if (EqualSid(trustee, client_sid)) {
            seen = &seen_client;
            expected_mask = FILE_READ_DATA | FILE_READ_ATTRIBUTES |
                READ_CONTROL | SYNCHRONIZE | FILE_LIST_DIRECTORY | FILE_TRAVERSE;
        } else {
            goto done;
        }
        if (*seen || ace->Mask != expected_mask)
            goto done;
        *seen = TRUE;
    }
    ok = seen_service && seen_system && seen_admins && seen_client;
done:
    if (system_sid) FreeSid(system_sid);
    if (admins_sid) FreeSid(admins_sid);
    if (sd) LocalFree(sd);
    if (!ok) SetLastError(e == ERROR_SUCCESS ? ERROR_ACCESS_DENIED : e);
    return ok;
}

static BOOL open_and_pin_programdata(void)
{
    HANDLE h = CreateFileW(L"C:\\ProgramData",
        FILE_LIST_DIRECTORY | FILE_READ_ATTRIBUTES | READ_CONTROL | SYNCHRONIZE,
        FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, NULL, OPEN_EXISTING,
        FILE_FLAG_BACKUP_SEMANTICS | FILE_FLAG_OPEN_REPARSE_POINT, NULL);
    FILE_ATTRIBUTE_TAG_INFO tag;
    FILE_STANDARD_INFO standard;
    if (h == INVALID_HANDLE_VALUE) return FALSE;
    if (GetFileType(h) != FILE_TYPE_DISK ||
        !GetFileInformationByHandleEx(h, FileAttributeTagInfo, &tag, sizeof(tag)) ||
        !GetFileInformationByHandleEx(h, FileStandardInfo, &standard, sizeof(standard)) ||
        !(tag.FileAttributes & FILE_ATTRIBUTE_DIRECTORY) ||
        (tag.FileAttributes & FILE_ATTRIBUTE_REPARSE_POINT) ||
        !standard.Directory || standard.DeletePending) {
        DWORD e = GetLastError();
        (void)raya_close_owned_handle_deferred(&h);
        SetLastError(e == ERROR_SUCCESS ? ERROR_ACCESS_DENIED : e);
        return FALSE;
    }
    g_programdata_handle = h;
    return TRUE;
}

static BOOL open_and_pin_config(HANDLE parent, PSID service_sid)
{
    HANDLE h = open_relative_directory(parent,
        L"RayaFsBrokerV2IntegratedConfig-20261128",
        FILE_LIST_DIRECTORY | FILE_ADD_FILE | FILE_READ_ATTRIBUTES | READ_CONTROL,
        FILE_SHARE_READ | FILE_SHARE_WRITE);
    FILE_ATTRIBUTE_TAG_INFO tag; FILE_STANDARD_INFO standard;
    PSID owner = NULL; PACL dacl = NULL; PSECURITY_DESCRIPTOR sd = NULL;
    SECURITY_DESCRIPTOR_CONTROL control = 0; DWORD revision = 0;
    ACL_SIZE_INFORMATION info; SID_IDENTIFIER_AUTHORITY nt = SECURITY_NT_AUTHORITY;
    PSID system_sid = NULL, admins_sid = NULL;
    BOOL seen_svc = FALSE, seen_sys = FALSE, seen_admin = FALSE, ok = FALSE;
    DWORD e = ERROR_ACCESS_DENIED;
    if (h == INVALID_HANDLE_VALUE) return FALSE;
    if (GetFileType(h) != FILE_TYPE_DISK ||
        !GetFileInformationByHandleEx(h, FileAttributeTagInfo, &tag, sizeof(tag)) ||
        !GetFileInformationByHandleEx(h, FileStandardInfo, &standard, sizeof(standard)) ||
        !(tag.FileAttributes & FILE_ATTRIBUTE_DIRECTORY) ||
        (tag.FileAttributes & FILE_ATTRIBUTE_REPARSE_POINT) ||
        !standard.Directory || standard.DeletePending) goto done;
    e = GetSecurityInfo(h, SE_FILE_OBJECT,
        OWNER_SECURITY_INFORMATION | DACL_SECURITY_INFORMATION,
        &owner, NULL, &dacl, NULL, &sd);
    if (e != ERROR_SUCCESS || !owner || !EqualSid(owner, service_sid) || !dacl ||
        !GetSecurityDescriptorControl(sd, &control, &revision) ||
        !(control & SE_DACL_PROTECTED) ||
        !GetAclInformation(dacl, &info, sizeof(info), AclSizeInformation) ||
        info.AceCount != 3) goto done;
    if (!AllocateAndInitializeSid(&nt, 1, SECURITY_LOCAL_SYSTEM_RID,0,0,0,0,0,0,0,&system_sid) ||
        !AllocateAndInitializeSid(&nt, 2, SECURITY_BUILTIN_DOMAIN_RID,DOMAIN_ALIAS_RID_ADMINS,0,0,0,0,0,0,&admins_sid)) goto done;
    for (DWORD i=0; i<info.AceCount; ++i) {
        ACE_HEADER *header=NULL; ACCESS_ALLOWED_ACE *ace; PSID trustee; BOOL *seen=NULL;
        if (!GetAce(dacl,i,(LPVOID *)&header) || header->AceType != ACCESS_ALLOWED_ACE_TYPE ||
            header->AceFlags != (OBJECT_INHERIT_ACE|CONTAINER_INHERIT_ACE)) goto done;
        ace=(ACCESS_ALLOWED_ACE *)header; trustee=(PSID)&ace->SidStart;
        if (EqualSid(trustee,service_sid)) seen=&seen_svc;
        else if (EqualSid(trustee,system_sid)) seen=&seen_sys;
        else if (EqualSid(trustee,admins_sid)) seen=&seen_admin;
        else goto done;
        if (*seen || ace->Mask != FILE_ALL_ACCESS) goto done;
        *seen=TRUE;
    }
    ok=seen_svc&&seen_sys&&seen_admin;
    if (ok) { g_config_handle=h; h=INVALID_HANDLE_VALUE; }
done:
    if(system_sid)FreeSid(system_sid); if(admins_sid)FreeSid(admins_sid);
    if(sd)LocalFree(sd); if(h!=INVALID_HANDLE_VALUE)(void)raya_close_owned_handle_deferred(&h);
    if(!ok)SetLastError(e==ERROR_SUCCESS?ERROR_ACCESS_DENIED:e); return ok;
}

static BOOL validate_policy_file_security(HANDLE file, PSID service_sid)
{
    PSID owner = NULL;
    PACL dacl = NULL;
    PSECURITY_DESCRIPTOR sd = NULL;
    SECURITY_DESCRIPTOR_CONTROL control = 0;
    DWORD revision = 0;
    ACL_SIZE_INFORMATION info;
    SID_IDENTIFIER_AUTHORITY nt = SECURITY_NT_AUTHORITY;
    PSID system_sid = NULL, admins_sid = NULL;
    BOOL service_seen = FALSE, system_seen = FALSE, admins_seen = FALSE;
    BOOL ok = FALSE;
    DWORD error = ERROR_SUCCESS;
    DWORD status = GetSecurityInfo(file, SE_FILE_OBJECT,
        OWNER_SECURITY_INFORMATION | DACL_SECURITY_INFORMATION,
        &owner, NULL, &dacl, NULL, &sd);
    if (status != ERROR_SUCCESS) {
        error = status;
        wprintf(L"POLICY_SECURITY_GETINFO_FAILED win32=%lu\n", error);
        goto done;
    }
    if (owner == NULL || !EqualSid(owner, service_sid)) {
        wprintf(L"POLICY_SECURITY_OWNER_MISMATCH\n");
        goto done;
    }
    if (dacl == NULL) {
        wprintf(L"POLICY_SECURITY_DACL_MISSING\n");
        goto done;
    }
    if (!GetSecurityDescriptorControl(sd, &control, &revision)) {
        error = GetLastError();
        wprintf(L"POLICY_SECURITY_CONTROL_FAILED win32=%lu\n", error);
        goto done;
    }
    if ((control & SE_DACL_PROTECTED) == 0) {
        wprintf(L"POLICY_SECURITY_DACL_NOT_PROTECTED control=0x%04x\n", control);
        goto done;
    }
    if (!GetAclInformation(dacl, &info, sizeof(info), AclSizeInformation)) {
        error = GetLastError();
        wprintf(L"POLICY_SECURITY_ACL_INFO_FAILED win32=%lu\n", error);
        goto done;
    }
    if (info.AceCount != 3) {
        wprintf(L"POLICY_SECURITY_ACE_COUNT count=%lu\n", info.AceCount);
        goto done;
    }
    if (!AllocateAndInitializeSid(&nt, 1, SECURITY_LOCAL_SYSTEM_RID,
            0, 0, 0, 0, 0, 0, 0, &system_sid) ||
        !AllocateAndInitializeSid(&nt, 2, SECURITY_BUILTIN_DOMAIN_RID,
            DOMAIN_ALIAS_RID_ADMINS, 0, 0, 0, 0, 0, 0, &admins_sid)) {
        error = GetLastError();
        wprintf(L"POLICY_SECURITY_SID_INIT_FAILED win32=%lu\n", error);
        goto done;
    }
    for (DWORD i = 0; i < info.AceCount; ++i) {
        ACE_HEADER *header = NULL;
        ACCESS_ALLOWED_ACE *ace;
        PSID trustee;
        BOOL *seen;
        if (!GetAce(dacl, i, (LPVOID *)&header)) {
            error = GetLastError();
            wprintf(L"POLICY_SECURITY_GETACE_FAILED index=%lu win32=%lu\n", i, error);
            goto done;
        }
        if (header->AceType != ACCESS_ALLOWED_ACE_TYPE) {
            wprintf(L"POLICY_SECURITY_ACE_TYPE index=%lu type=%u\n", i, header->AceType);
            goto done;
        }
        /* ReplaceFileW may normalize file ACE inheritance flags to zero. */
        if (header->AceFlags != 0 && header->AceFlags != (OBJECT_INHERIT_ACE | CONTAINER_INHERIT_ACE)) {
            wprintf(L"POLICY_SECURITY_ACE_FLAGS index=%lu flags=0x%02x expected=0x00-or-0x03\n",
                i, header->AceFlags);
            goto done;
        }
        ace = (ACCESS_ALLOWED_ACE *)header;
        trustee = (PSID)&ace->SidStart;
        if (EqualSid(trustee, service_sid)) seen = &service_seen;
        else if (EqualSid(trustee, system_sid)) seen = &system_seen;
        else if (EqualSid(trustee, admins_sid)) seen = &admins_seen;
        else {
            wprintf(L"POLICY_SECURITY_ACE_UNKNOWN index=%lu\n", i);
            goto done;
        }
        if (*seen) {
            wprintf(L"POLICY_SECURITY_ACE_DUPLICATE index=%lu\n", i);
            goto done;
        }
        if (ace->Mask != FILE_ALL_ACCESS) {
            wprintf(L"POLICY_SECURITY_ACE_MASK index=%lu mask=0x%08lx expected=0x%08lx\n",
                i, ace->Mask, FILE_ALL_ACCESS);
            goto done;
        }
        *seen = TRUE;
    }
    ok = service_seen && system_seen && admins_seen;
    if (!ok) {
        wprintf(L"POLICY_SECURITY_ACE_SET_INVALID service=%u system=%u admins=%u\n",
            service_seen ? 1u : 0u, system_seen ? 1u : 0u, admins_seen ? 1u : 0u);
    }
done:
    if (system_sid != NULL) FreeSid(system_sid);
    if (admins_sid != NULL) FreeSid(admins_sid);
    if (sd != NULL) LocalFree(sd);
    if (!ok) SetLastError(error == ERROR_SUCCESS ? ERROR_ACCESS_DENIED : error);
    return ok;
}
static BOOL parse_client_policy_text(char *buffer, DWORD length, PSID *sid)
{
    char *sid_line, *end;
    if (sid == NULL) {
        SetLastError(ERROR_INVALID_PARAMETER);
        return FALSE;
    }
    *sid = NULL;
    if (buffer == NULL || length < 11u || length >= 256u ||
        buffer[0] != 'v' || buffer[1] != '2' || buffer[2] != '\n' ||
        buffer[length] != '\0') {
        SetLastError(ERROR_INVALID_DATA);
        return FALSE;
    }
    sid_line = buffer + 3;
    end = strchr(sid_line, '\n');
    if (end == NULL || end[1] != '\0' || end == sid_line) {
        SetLastError(ERROR_INVALID_DATA);
        return FALSE;
    }
    *end = '\0';
    if (!ConvertStringSidToSidA(sid_line, sid) || !IsValidSid(*sid)) {
        if (*sid != NULL) LocalFree(*sid);
        *sid = NULL;
        SetLastError(ERROR_INVALID_DATA);
        return FALSE;
    }
    return TRUE;
}

static BOOL client_policy_test_case(const wchar_t *label, const char *input, BOOL expected)
{
    char buffer[256];
    size_t length = strlen(input);
    PSID sid = NULL;
    BOOL parsed = FALSE, ok;
    if (length >= sizeof(buffer)) return FALSE;
    memcpy(buffer, input, length + 1u);
    parsed = parse_client_policy_text(buffer, (DWORD)length, &sid);
    ok = parsed == expected && ((sid != NULL) == expected);
    if (sid != NULL) LocalFree(sid);
    wprintf(L"%ls %ls\n", ok ? L"PASS" : L"FAIL", label);
    return ok;
}

static int client_policy_parser_test(void)
{
    BOOL ok = TRUE;
    ok &= client_policy_test_case(L"v2 policy accepts one valid SID",
        "v2\nS-1-5-18\n", TRUE);
    ok &= client_policy_test_case(L"legacy SID plus Session ID is rejected",
        "S-1-5-18\n1\n", FALSE);
    ok &= client_policy_test_case(L"unknown policy version is rejected",
        "v3\nS-1-5-18\n", FALSE);
    ok &= client_policy_test_case(L"invalid SID text is rejected",
        "v2\nnot-a-sid\n", FALSE);
    ok &= client_policy_test_case(L"missing final newline is rejected",
        "v2\nS-1-5-18", FALSE);
    ok &= client_policy_test_case(L"extra trailing data is rejected",
        "v2\nS-1-5-18\nextra", FALSE);
    ok &= client_policy_test_case(L"empty SID is rejected",
        "v2\n\n", FALSE);
    ok &= client_policy_test_case(L"CRLF policy is rejected by strict LF schema",
        "v2\r\nS-1-5-18\r\n", FALSE);
    wprintf(L"CLIENT_POLICY_PARSER_TESTS: %ls\n", ok ? L"PASS" : L"FAIL");
    return ok ? 0 : 1;
}

static BOOL read_policy_from_config(HANDLE config, PSID service_sid, PSID *sid)
{
    HANDLE file = open_relative_regular(config, L"client.policy", GENERIC_READ);
    FILE_STANDARD_INFO standard;
    char buffer[256] = {0};
    DWORD n = 0;
    BOOL ok = FALSE;
    if (sid != NULL) *sid = NULL;
    if (file == INVALID_HANDLE_VALUE || sid == NULL)
        return FALSE;
    if (!validate_regular_file(file, &standard) ||
        !validate_policy_file_security(file, service_sid) ||
        standard.EndOfFile.QuadPart <= 0 ||
        standard.EndOfFile.QuadPart >= (LONGLONG)sizeof(buffer) ||
        !ReadFile(file, buffer, (DWORD)standard.EndOfFile.QuadPart, &n, NULL) ||
        n != (DWORD)standard.EndOfFile.QuadPart)
        goto done;
    buffer[n] = '\0';
    if (!parse_client_policy_text(buffer, n, sid))
        goto done;
    ok = TRUE;
done:
    {
        DWORD error = ok ? ERROR_SUCCESS : GetLastError();
        (void)raya_close_owned_handle_deferred(&file);
        if (!ok) {
            if (*sid != NULL) { LocalFree(*sid); *sid = NULL; }
            SetLastError(error == ERROR_SUCCESS ? ERROR_INVALID_DATA : error);
        }
    }
    return ok;
}
#define RAYA_ROOTS_POLICY_MAX_BYTES 4096u

typedef struct RAYA_ROOTS_POLICY_RECORD {
    char root_id[RAYA_MAX_ROOT_ID_BYTES + 1u];
    wchar_t leaf[256];
    FILE_ID_INFO expected_identity;
} RAYA_ROOTS_POLICY_RECORD;

static int roots_hex_value(char value)
{
    if (value >= '0' && value <= '9') return value - '0';
    if (value >= 'a' && value <= 'f') return value - 'a' + 10;
    return -1;
}

static BOOL roots_parse_hex_u64(const char *text, size_t length, ULONGLONG *value)
{
    ULONGLONG parsed = 0;
    if (text == NULL || value == NULL || length != 16u) return FALSE;
    for (size_t i = 0; i < length; ++i) {
        int digit = roots_hex_value(text[i]);
        if (digit < 0) return FALSE;
        parsed = (parsed << 4) | (ULONGLONG)digit;
    }
    *value = parsed;
    return TRUE;
}

static BOOL roots_parse_file_id(const char *text, BYTE identifier[16])
{
    if (text == NULL || identifier == NULL || strlen(text) != 32u) return FALSE;
    for (size_t i = 0; i < 16u; ++i) {
        int high = roots_hex_value(text[i * 2u]);
        int low = roots_hex_value(text[i * 2u + 1u]);
        if (high < 0 || low < 0) return FALSE;
        identifier[i] = (BYTE)((high << 4) | low);
    }
    return TRUE;
}

static BOOL roots_is_supported_ntfs_volume(HANDLE root)
{
    wchar_t final_path[32768];
    wchar_t volume_root[MAX_PATH];
    wchar_t filesystem_name[32];
    DWORD length;

    if (root == NULL || root == INVALID_HANDLE_VALUE) {
        SetLastError(ERROR_INVALID_HANDLE);
        return FALSE;
    }
    length = GetFinalPathNameByHandleW(root, final_path,
        ARRAYSIZE(final_path), FILE_NAME_NORMALIZED | VOLUME_NAME_GUID);
    if (length == 0 || length >= ARRAYSIZE(final_path)) return FALSE;
    if (!GetVolumePathNameW(final_path, volume_root, ARRAYSIZE(volume_root)))
        return FALSE;
    if (!GetVolumeInformationW(volume_root, NULL, 0, NULL, NULL, NULL,
            filesystem_name, ARRAYSIZE(filesystem_name)))
        return FALSE;
    if (_wcsicmp(filesystem_name, L"NTFS") != 0) {
        SetLastError(ERROR_NOT_SUPPORTED);
        return FALSE;
    }
    return TRUE;
}

static BOOL roots_identity_matches(
    const FILE_ID_INFO *expected, const FILE_ID_INFO *actual)
{
    return expected != NULL && actual != NULL &&
        expected->VolumeSerialNumber == actual->VolumeSerialNumber &&
        memcmp(expected->FileId.Identifier, actual->FileId.Identifier, 16u) == 0;
}

static BOOL roots_leaf_equal_ci(const wchar_t *left, const wchar_t *right)
{
    size_t i = 0;
    while (left[i] != L'\0' && right[i] != L'\0') {
        wchar_t a = left[i], b = right[i];
        if (a >= L'A' && a <= L'Z') a = (wchar_t)(a - L'A' + L'a');
        if (b >= L'A' && b <= L'Z') b = (wchar_t)(b - L'A' + L'a');
        if (a != b) return FALSE;
        ++i;
    }
    return left[i] == right[i];
}

static BOOL parse_roots_policy_text(
    char *buffer, DWORD length, RAYA_ROOTS_POLICY_RECORD *records,
    size_t *record_count, ULONGLONG *generation)
{
    char *cursor, *line_end;
    size_t count = 0;
    ULONGLONG parsed_generation = 0;

    if (record_count != NULL) *record_count = 0;
    if (generation != NULL) *generation = 0;
    if (buffer == NULL || records == NULL || record_count == NULL ||
        generation == NULL || length < 43u ||
        length > RAYA_ROOTS_POLICY_MAX_BYTES || buffer[length] != '\0' ||
        memchr(buffer, '\0', length) != NULL ||
        memchr(buffer, '\r', length) != NULL || buffer[length - 1u] != '\n') {
        SetLastError(ERROR_INVALID_DATA);
        return FALSE;
    }

    cursor = buffer;
    line_end = strchr(cursor, '\n');
    if (line_end == NULL || (size_t)(line_end - cursor) != 2u ||
        cursor[0] != 'v' || cursor[1] != '2') goto invalid;
    cursor = line_end + 1;

    line_end = strchr(cursor, '\n');
    if (line_end == NULL || (size_t)(line_end - cursor) != 27u ||
        memcmp(cursor, "generation|", 11u) != 0 ||
        !roots_parse_hex_u64(cursor + 11u, 16u, &parsed_generation) ||
        parsed_generation == 0) goto invalid;
    cursor = line_end + 1;

    while (cursor < buffer + length) {
        char *field1, *field2, *field3, *field4;
        size_t id_length, leaf_length;
        RAYA_ROOTS_POLICY_RECORD record;
        if (count >= RAYA_ROOT_REGISTRY_MAX_ROOTS) goto invalid;
        line_end = strchr(cursor, '\n');
        if (line_end == NULL || line_end == cursor) goto invalid;
        *line_end = '\0';

        field1 = cursor;
        field2 = strchr(field1, '|');
        if (field2 == NULL) goto invalid;
        *field2++ = '\0';
        field3 = strchr(field2, '|');
        if (field3 == NULL) goto invalid;
        *field3++ = '\0';
        field4 = strchr(field3, '|');
        if (field4 == NULL) goto invalid;
        *field4++ = '\0';
        if (strchr(field4, '|') != NULL) goto invalid;

        id_length = strlen(field1);
        leaf_length = strlen(field2);
        if (id_length == 0 || id_length > RAYA_MAX_ROOT_ID_BYTES ||
            leaf_length == 0 || leaf_length > 255u ||
            (leaf_length == 1u && field2[0] == '.') ||
            (leaf_length == 2u && field2[0] == '.' && field2[1] == '.'))
            goto invalid;

        ZeroMemory(&record, sizeof(record));
        for (size_t i = 0; i < id_length; ++i) {
            unsigned char ch = (unsigned char)field1[i];
            if (!((ch >= 'a' && ch <= 'z') ||
                  (ch >= '0' && ch <= '9') || ch == '_' || ch == '-'))
                goto invalid;
        }
        memcpy(record.root_id, field1, id_length);
        record.root_id[id_length] = '\0';

        for (size_t i = 0; i < leaf_length; ++i) {
            unsigned char ch = (unsigned char)field2[i];
            if (ch < 0x21u || ch > 0x7eu ||
                ch == '/' || ch == '\\' || ch == ':' || ch == '|')
                goto invalid;
            record.leaf[i] = (wchar_t)ch;
        }
        record.leaf[leaf_length] = L'\0';

        if (!roots_parse_hex_u64(field3, strlen(field3),
                &record.expected_identity.VolumeSerialNumber) ||
            !roots_parse_file_id(field4,
                record.expected_identity.FileId.Identifier))
            goto invalid;

        for (size_t i = 0; i < count; ++i) {
            if (strcmp(records[i].root_id, record.root_id) == 0 ||
                roots_leaf_equal_ci(records[i].leaf, record.leaf) ||
                (records[i].expected_identity.VolumeSerialNumber ==
                    record.expected_identity.VolumeSerialNumber &&
                 memcmp(records[i].expected_identity.FileId.Identifier,
                    record.expected_identity.FileId.Identifier, 16u) == 0))
                goto invalid;
        }
        records[count++] = record;
        cursor = line_end + 1;
    }

    if (count == 0) goto invalid;
    *record_count = count;
    *generation = parsed_generation;
    return TRUE;

invalid:
    SetLastError(ERROR_INVALID_DATA);
    return FALSE;
}

static BOOL publish_initial_roots_policy(
    const void *roots_policy, DWORD roots_policy_size,
    SECURITY_ATTRIBUTES *sa, PSID service_sid)
{
    wchar_t candidate_path[MAX_PATH];
    HANDLE candidate = INVALID_HANDLE_VALUE;
    HANDLE verify = INVALID_HANDLE_VALUE;
    char readback[RAYA_ROOTS_POLICY_MAX_BYTES + 1u];
    char parser_copy[RAYA_ROOTS_POLICY_MAX_BYTES + 1u];
    RAYA_ROOTS_POLICY_RECORD records[RAYA_ROOT_REGISTRY_MAX_ROOTS];
    size_t record_count = 0;
    ULONGLONG generation = 0;
    DWORD written = 0, read = 0;
    FILE_STANDARD_INFO standard;
    BOOL candidate_created = FALSE, ok = FALSE;

    if (roots_policy == NULL || roots_policy_size == 0 ||
        roots_policy_size > RAYA_ROOTS_POLICY_MAX_BYTES ||
        sa == NULL || service_sid == NULL) {
        SetLastError(ERROR_INVALID_PARAMETER);
        return FALSE;
    }
    memcpy(parser_copy, roots_policy, roots_policy_size);
    parser_copy[roots_policy_size] = '\0';
    if (!parse_roots_policy_text(parser_copy, roots_policy_size,
            records, &record_count, &generation) ||
        record_count == 0 || generation == 0)
        return FALSE;

    if (_snwprintf_s(candidate_path, ARRAYSIZE(candidate_path), _TRUNCATE,
            L"%ls.candidate", ROOTS_POLICY_PATH) < 0) {
        SetLastError(ERROR_INSUFFICIENT_BUFFER);
        return FALSE;
    }
    candidate = CreateFileW(candidate_path, GENERIC_WRITE, 0, sa,
        CREATE_NEW, FILE_ATTRIBUTE_NORMAL, NULL);
    if (candidate == INVALID_HANDLE_VALUE)
        return FALSE;
    candidate_created = TRUE;
    if (!WriteFile(candidate, roots_policy, roots_policy_size, &written, NULL) ||
        written != roots_policy_size || !FlushFileBuffers(candidate))
        goto done;
    if (!raya_close_owned_handle_deferred(&candidate))
        goto done;
    candidate = INVALID_HANDLE_VALUE;

    verify = CreateFileW(candidate_path, GENERIC_READ | READ_CONTROL,
        FILE_SHARE_READ, NULL, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, NULL);
    if (verify == INVALID_HANDLE_VALUE ||
        !validate_regular_file(verify, &standard) ||
        !validate_policy_file_security(verify, service_sid) ||
        standard.EndOfFile.QuadPart != (LONGLONG)roots_policy_size ||
        !ReadFile(verify, readback, roots_policy_size, &read, NULL) ||
        read != roots_policy_size ||
        memcmp(readback, roots_policy, roots_policy_size) != 0)
        goto done;
    memcpy(parser_copy, readback, read);
    parser_copy[read] = '\0';
    if (!parse_roots_policy_text(parser_copy, read,
            records, &record_count, &generation) ||
        record_count == 0 || generation == 0)
        goto done;
    if (!raya_close_owned_handle_deferred(&verify))
        goto done;
    verify = INVALID_HANDLE_VALUE;

    /* Candidate and destination are siblings: same-volume, no-replace publication. */
    if (!MoveFileExW(candidate_path, ROOTS_POLICY_PATH, MOVEFILE_WRITE_THROUGH))
        goto done;
    candidate_created = FALSE;
    ok = TRUE;

done:
    if (candidate != INVALID_HANDLE_VALUE) (void)raya_close_owned_handle_deferred(&candidate);
    if (verify != INVALID_HANDLE_VALUE) (void)raya_close_owned_handle_deferred(&verify);
    if (candidate_created) (void)DeleteFileW(candidate_path);
    return ok;
}

/*
 * ReplaceFileW is called only with a non-NULL backup path by the future
 * policy-update transaction. These outcomes are deliberately conservative:
 * ERROR_UNABLE_TO_MOVE_REPLACEMENT_2 can leave the old active file at the
 * backup name while the candidate remains at its candidate name. Recovery
 * must inventory and validate all names by HANDLE; never blindly retry.
 */
typedef enum RAYA_POLICY_REPLACE_OUTCOME {
    RAYA_POLICY_REPLACE_SUCCEEDED = 0,
    RAYA_POLICY_REPLACE_NOT_PUBLISHED = 1,
    RAYA_POLICY_REPLACE_REQUIRES_INVENTORY = 2
} RAYA_POLICY_REPLACE_OUTCOME;

static RAYA_POLICY_REPLACE_OUTCOME classify_roots_policy_replace_result(
    BOOL api_succeeded, DWORD error)
{
    if (api_succeeded)
        return RAYA_POLICY_REPLACE_SUCCEEDED;
    if (error == ERROR_UNABLE_TO_MOVE_REPLACEMENT_2)
        return RAYA_POLICY_REPLACE_REQUIRES_INVENTORY;
    /*
     * With lpBackupFileName supplied, Microsoft documents 1175, 1176 and
     * other errors as retaining the original active/candidate names.
     * This is not permission to delete either file; callers still validate.
     */
    return RAYA_POLICY_REPLACE_NOT_PUBLISHED;
}

static int roots_policy_replace_outcome_test(void)
{
    BOOL ok = TRUE;
    ok &= service_status_test_check(
        L"ReplaceFileW success is classified as published",
        classify_roots_policy_replace_result(TRUE, ERROR_SUCCESS) ==
            RAYA_POLICY_REPLACE_SUCCEEDED);
    ok &= service_status_test_check(
        L"ERROR_UNABLE_TO_REMOVE_REPLACED retains original names with backup",
        classify_roots_policy_replace_result(FALSE,
            ERROR_UNABLE_TO_REMOVE_REPLACED) ==
            RAYA_POLICY_REPLACE_NOT_PUBLISHED);
    ok &= service_status_test_check(
        L"ERROR_UNABLE_TO_MOVE_REPLACEMENT retains original names with backup",
        classify_roots_policy_replace_result(FALSE,
            ERROR_UNABLE_TO_MOVE_REPLACEMENT) ==
            RAYA_POLICY_REPLACE_NOT_PUBLISHED);
    ok &= service_status_test_check(
        L"ERROR_UNABLE_TO_MOVE_REPLACEMENT_2 requires filesystem inventory",
        classify_roots_policy_replace_result(FALSE,
            ERROR_UNABLE_TO_MOVE_REPLACEMENT_2) ==
            RAYA_POLICY_REPLACE_REQUIRES_INVENTORY);
    ok &= service_status_test_check(
        L"generic ReplaceFileW failure is classified as not published",
        classify_roots_policy_replace_result(FALSE, ERROR_ACCESS_DENIED) ==
            RAYA_POLICY_REPLACE_NOT_PUBLISHED);
    wprintf(L"ROOTS_POLICY_REPLACE_OUTCOME_TESTS: %ls\n",
        ok ? L"PASS" : L"FAIL");
    return ok ? 0 : 1;
}

static BOOL roots_policy_test_case(
    const wchar_t *label, const char *input, BOOL expected)
{
    char buffer[RAYA_ROOTS_POLICY_MAX_BYTES + 1u];
    RAYA_ROOTS_POLICY_RECORD records[RAYA_ROOT_REGISTRY_MAX_ROOTS];
    size_t count = 0;
    ULONGLONG generation = 0;
    size_t length = strlen(input);
    BOOL parsed, ok;
    if (length > RAYA_ROOTS_POLICY_MAX_BYTES) return FALSE;
    memcpy(buffer, input, length + 1u);
    parsed = parse_roots_policy_text(buffer, (DWORD)length, records,
        &count, &generation);
    ok = parsed == expected &&
        (!expected || (count != 0 && generation == 1u));
    wprintf(L"%ls %ls\n", ok ? L"PASS" : L"FAIL", label);
    return ok;
}

static int roots_policy_parser_test(void)
{
    static const char valid_two[] =
        "v2\ngeneration|0000000000000001\n"
        "alpha|RootA|0000000000000001|000102030405060708090a0b0c0d0e0f\n"
        "beta|RootB|0000000000000002|101112131415161718191a1b1c1d1e1f\n";
    static const char duplicate_id[] =
        "v2\ngeneration|0000000000000001\n"
        "alpha|RootA|0000000000000001|000102030405060708090a0b0c0d0e0f\n"
        "alpha|RootB|0000000000000002|101112131415161718191a1b1c1d1e1f\n";
    static const char duplicate_leaf[] =
        "v2\ngeneration|0000000000000001\n"
        "alpha|RootA|0000000000000001|000102030405060708090a0b0c0d0e0f\n"
        "beta|roota|0000000000000002|101112131415161718191a1b1c1d1e1f\n";
    static const char duplicate_identity[] =
        "v2\ngeneration|0000000000000001\n"
        "alpha|RootA|0000000000000001|000102030405060708090a0b0c0d0e0f\n"
        "beta|RootB|0000000000000001|000102030405060708090a0b0c0d0e0f\n";
    BOOL ok = TRUE;
    ok &= roots_policy_test_case(L"v2 policy accepts two distinct pinned roots", valid_two, TRUE);
    ok &= roots_policy_test_case(L"legacy unversioned policy is rejected",
        "fixture|RootA\n", FALSE);
    ok &= roots_policy_test_case(L"unknown policy version is rejected",
        "v3\ngeneration|0000000000000001\nalpha|RootA|0000000000000001|000102030405060708090a0b0c0d0e0f\n", FALSE);
    ok &= roots_policy_test_case(L"malformed generation is rejected",
        "v2\ngeneration|000000000000000g\nalpha|RootA|0000000000000001|000102030405060708090a0b0c0d0e0f\n", FALSE);
    ok &= roots_policy_test_case(L"zero generation is rejected",
        "v2\ngeneration|0000000000000000\nalpha|RootA|0000000000000001|000102030405060708090a0b0c0d0e0f\n", FALSE);
    ok &= roots_policy_test_case(L"missing final newline is rejected",
        "v2\ngeneration|0000000000000001\nalpha|RootA|0000000000000001|000102030405060708090a0b0c0d0e0f", FALSE);
    ok &= roots_policy_test_case(L"extra trailing record data is rejected",
        "v2\ngeneration|0000000000000001\nalpha|RootA|0000000000000001|000102030405060708090a0b0c0d0e0f\nextra\n", FALSE);
    ok &= roots_policy_test_case(L"extra record field is rejected",
        "v2\ngeneration|0000000000000001\nalpha|RootA|0000000000000001|000102030405060708090a0b0c0d0e0f|extra\n", FALSE);
    ok &= roots_policy_test_case(L"duplicate root ID is rejected", duplicate_id, FALSE);
    ok &= roots_policy_test_case(L"case-insensitive duplicate leaf is rejected", duplicate_leaf, FALSE);
    ok &= roots_policy_test_case(L"duplicate physical identity is rejected", duplicate_identity, FALSE);
    ok &= roots_policy_test_case(L"noncanonical uppercase root ID is rejected",
        "v2\ngeneration|0000000000000001\nAlpha|RootA|0000000000000001|000102030405060708090a0b0c0d0e0f\n", FALSE);
    ok &= roots_policy_test_case(L"root leaf path traversal is rejected",
        "v2\ngeneration|0000000000000001\nalpha|..|0000000000000001|000102030405060708090a0b0c0d0e0f\n", FALSE);
    ok &= roots_policy_test_case(L"malformed volume serial is rejected",
        "v2\ngeneration|0000000000000001\nalpha|RootA|000000000000000z|000102030405060708090a0b0c0d0e0f\n", FALSE);
    ok &= roots_policy_test_case(L"malformed 128-bit file ID is rejected",
        "v2\ngeneration|0000000000000001\nalpha|RootA|0000000000000001|000102030405060708090a0b0c0d0e0g\n", FALSE);
    ok &= roots_policy_test_case(L"CRLF policy is rejected by strict LF schema",
        "v2\r\ngeneration|0000000000000001\r\nalpha|RootA|0000000000000001|000102030405060708090a0b0c0d0e0f\r\n", FALSE);
    ok &= roots_policy_test_case(L"extra blank trailing line is rejected",
        "v2\ngeneration|0000000000000001\nalpha|RootA|0000000000000001|000102030405060708090a0b0c0d0e0f\n\n", FALSE);
    {
        char too_many[RAYA_ROOTS_POLICY_MAX_BYTES + 1u];
        int used = _snprintf_s(too_many, sizeof(too_many), _TRUNCATE,
            "v2\ngeneration|0000000000000001\n");
        BOOL built = used >= 0;
        for (unsigned i = 0; built && i < RAYA_ROOT_REGISTRY_MAX_ROOTS + 1u; ++i) {
            int added = _snprintf_s(too_many + used, sizeof(too_many) - (size_t)used,
                _TRUNCATE, "r%u|Root%u|%016llx|%032llx\n",
                i, i, (unsigned long long)(i + 1u),
                (unsigned long long)(i + 1u));
            if (added < 0) built = FALSE;
            else used += added;
        }
        if (built) {
            RAYA_ROOTS_POLICY_RECORD records[RAYA_ROOT_REGISTRY_MAX_ROOTS];
            size_t count = 0;
            ULONGLONG generation = 0;
            BOOL rejected = !parse_roots_policy_text(too_many, (DWORD)used,
                records, &count, &generation);
            wprintf(L"%ls policy root-count limit is enforced\n",
                rejected ? L"PASS" : L"FAIL");
            ok &= rejected;
        } else {
            ok = FALSE;
        }
    }
    {
        FILE_ID_INFO expected_identity, actual_identity;
        BOOL exact_match, volume_mismatch_rejected, file_id_mismatch_rejected;
        ZeroMemory(&expected_identity, sizeof(expected_identity));
        ZeroMemory(&actual_identity, sizeof(actual_identity));
        expected_identity.VolumeSerialNumber = 0x1122334455667788ULL;
        actual_identity.VolumeSerialNumber = expected_identity.VolumeSerialNumber;
        for (size_t i = 0; i < 16u; ++i) {
            expected_identity.FileId.Identifier[i] = (BYTE)i;
            actual_identity.FileId.Identifier[i] = (BYTE)i;
        }
        exact_match = roots_identity_matches(&expected_identity, &actual_identity);
        actual_identity.VolumeSerialNumber++;
        volume_mismatch_rejected =
            !roots_identity_matches(&expected_identity, &actual_identity);
        actual_identity.VolumeSerialNumber--;
        actual_identity.FileId.Identifier[15] ^= 0x01u;
        file_id_mismatch_rejected =
            !roots_identity_matches(&expected_identity, &actual_identity);
        wprintf(L"%ls exact root identity and volume/file-ID mismatch rejection\n",
            exact_match && volume_mismatch_rejected && file_id_mismatch_rejected
                ? L"PASS" : L"FAIL");
        ok &= exact_match && volume_mismatch_rejected && file_id_mismatch_rejected;
    }
    wprintf(L"ROOTS_POLICY_PARSER_TESTS: %ls\n", ok ? L"PASS" : L"FAIL");
    return ok ? 0 : 1;
}

static int roots_policy_filesystem_identity_test(void)
{
    wchar_t temp_path[MAX_PATH], parent[MAX_PATH], root_a[MAX_PATH], root_b[MAX_PATH];
    wchar_t guid_text[40];
    GUID guid;
    char policy[RAYA_ROOTS_POLICY_MAX_BYTES + 1u];
    size_t used;
    DWORD temp_length, policy_size;
    int header_length;
    RAYA_ROOTS_POLICY_RECORD records[RAYA_ROOT_REGISTRY_MAX_ROOTS];
    size_t count = 0;
    ULONGLONG generation = 0;
    HANDLE handle_a = INVALID_HANDLE_VALUE, handle_b = INVALID_HANDLE_VALUE;
    FILE_ID_INFO identity_a, identity_b;
    BOOL created_parent = FALSE, created_a = FALSE, created_b = FALSE;
    BOOL ok = FALSE;

    temp_length = GetTempPathW(ARRAYSIZE(temp_path), temp_path);
    if (temp_length == 0 || temp_length >= ARRAYSIZE(temp_path) ||
        FAILED(CoCreateGuid(&guid)) ||
        StringFromGUID2(&guid, guid_text, ARRAYSIZE(guid_text)) == 0)
        goto done;
    if (_snwprintf_s(parent, ARRAYSIZE(parent), _TRUNCATE,
            L"%lsRayaRootsPolicyTest-%ls", temp_path, guid_text) < 0 ||
        _snwprintf_s(root_a, ARRAYSIZE(root_a), _TRUNCATE,
            L"%ls\\root-a", parent) < 0 ||
        _snwprintf_s(root_b, ARRAYSIZE(root_b), _TRUNCATE,
            L"%ls\\root-b", parent) < 0)
        goto done;
    if (!CreateDirectoryW(parent, NULL)) goto done;
    created_parent = TRUE;
    if (!CreateDirectoryW(root_a, NULL)) goto done;
    created_a = TRUE;
    if (!CreateDirectoryW(root_b, NULL)) goto done;
    created_b = TRUE;

    header_length = _snprintf_s(policy, sizeof(policy), _TRUNCATE,
        "v2\ngeneration|0000000000000001\n");
    if (header_length < 0) goto done;
    used = (size_t)header_length;
    if (!append_fixture_root_policy_record(policy, sizeof(policy), &used,
            "alpha", "root-a", root_a, NULL, NULL))
        goto done;
    policy_size = (DWORD)used;
    if (!parse_roots_policy_text(policy, policy_size, records, &count,
            &generation) || count != 1u || generation != 1u)
        goto done;

    handle_a = CreateFileW(root_a, FILE_READ_ATTRIBUTES,
        FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, NULL,
        OPEN_EXISTING, FILE_FLAG_BACKUP_SEMANTICS | FILE_FLAG_OPEN_REPARSE_POINT,
        NULL);
    handle_b = CreateFileW(root_b, FILE_READ_ATTRIBUTES,
        FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, NULL,
        OPEN_EXISTING, FILE_FLAG_BACKUP_SEMANTICS | FILE_FLAG_OPEN_REPARSE_POINT,
        NULL);
    if (handle_a == INVALID_HANDLE_VALUE || handle_b == INVALID_HANDLE_VALUE ||
        !roots_is_supported_ntfs_volume(handle_a) ||
        !roots_is_supported_ntfs_volume(handle_b) ||
        !GetFileInformationByHandleEx(handle_a, FileIdInfo,
            &identity_a, sizeof(identity_a)) ||
        !GetFileInformationByHandleEx(handle_b, FileIdInfo,
            &identity_b, sizeof(identity_b)))
        goto done;

    ok = roots_identity_matches(&records[0].expected_identity, &identity_a) &&
        !roots_identity_matches(&records[0].expected_identity, &identity_b);
    wprintf(L"%ls real filesystem root identity matches its policy record and rejects a different directory\n",
        ok ? L"PASS" : L"FAIL");

done:
    if (handle_a != INVALID_HANDLE_VALUE) (void)raya_close_owned_handle_deferred(&handle_a);
    if (handle_b != INVALID_HANDLE_VALUE) (void)raya_close_owned_handle_deferred(&handle_b);
    if (created_b && !RemoveDirectoryW(root_b)) ok = FALSE;
    if (created_a && !RemoveDirectoryW(root_a)) ok = FALSE;
    if (created_parent && !RemoveDirectoryW(parent)) ok = FALSE;
    if (!ok) wprintf(L"FAIL real filesystem root identity acceptance\n");
    return ok ? 0 : 1;
}

static int roots_policy_registry_duplicate_test(void)
{
    PSID service_sid = NULL, client_sid = NULL;
    DWORD session = 0;
    HANDLE root = INVALID_HANDLE_VALUE;
    RAYA_ROOT_HANDLE_CONFIG configs[2];
    RAYA_ROOT_REGISTRY registry;
    BOOL initialized;
    DWORD error;
    int result = 1;

    ZeroMemory(&registry, sizeof(registry));
    if (!lookup_sid(SERVICE_ACCOUNT, &service_sid) ||
        !current_user(&client_sid, &session))
        goto done;
    root = CreateFileW(ROOT_PATH,
        FILE_LIST_DIRECTORY | FILE_TRAVERSE | FILE_READ_ATTRIBUTES |
            FILE_ADD_FILE | FILE_ADD_SUBDIRECTORY | READ_CONTROL | SYNCHRONIZE,
        FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE,
        NULL, OPEN_EXISTING,
        FILE_FLAG_BACKUP_SEMANTICS | FILE_FLAG_OPEN_REPARSE_POINT, NULL);
    if (root == INVALID_HANDLE_VALUE) goto done;

    configs[0].root_id = "alpha";
    configs[0].root_handle = root;
    configs[1].root_id = "beta";
    configs[1].root_handle = root;
    initialized = raya_root_registry_init_secure_handles(&registry,
        configs, ARRAYSIZE(configs), service_sid, client_sid);
    error = GetLastError();
    if (initialized) {
        (void)raya_root_registry_close(&registry);
        wprintf(L"FAIL registry accepted two IDs for the same physical root HANDLE\n");
        goto done;
    }
    if (error != ERROR_DUP_NAME) {
        wprintf(L"FAIL registry duplicate physical root returned error %lu, expected %lu\n",
            (unsigned long)error, (unsigned long)ERROR_DUP_NAME);
        goto done;
    }
    wprintf(L"PASS registry rejects duplicate physical root HANDLEs under distinct IDs\n");
    result = 0;

done:
    if (root != INVALID_HANDLE_VALUE) (void)raya_close_owned_handle_deferred(&root);
    if (service_sid != NULL) LocalFree(service_sid);
    if (client_sid != NULL) LocalFree(client_sid);
    if (result != 0) wprintf(L"ROOT_REGISTRY_DUPLICATE_IDENTITY_TEST: FAIL\n");
    return result;
}


typedef enum RAYA_POLICY_FILE_STATE {
    RAYA_POLICY_FILE_ABSENT = 0,
    RAYA_POLICY_FILE_VALID = 1,
    RAYA_POLICY_FILE_INVALID = 2
} RAYA_POLICY_FILE_STATE;

typedef struct RAYA_POLICY_FILE_INVENTORY {
    RAYA_POLICY_FILE_STATE state;
    HANDLE file;
    FILE_ID_INFO identity;
    ULONGLONG generation;
    DWORD byte_length;
} RAYA_POLICY_FILE_INVENTORY;

typedef enum RAYA_POLICY_RECOVERY_PLAN {
    RAYA_POLICY_PLAN_FAIL_CLOSED = 0,
    RAYA_POLICY_PLAN_ACTIVE_ONLY = 1,
    RAYA_POLICY_PLAN_KEEP_ACTIVE_CANDIDATE_PENDING = 2,
    RAYA_POLICY_PLAN_KEEP_ACTIVE_WITH_BACKUP = 3,
    RAYA_POLICY_PLAN_PROMOTION_REQUIRES_EXPLICIT_RECOVERY = 4
} RAYA_POLICY_RECOVERY_PLAN;

#define RAYA_STATUS_OBJECT_NAME_NOT_FOUND ((NTSTATUS)0xC0000034L)
#define RAYA_STATUS_OBJECT_PATH_NOT_FOUND ((NTSTATUS)0xC000003AL)

static RAYA_POLICY_FILE_STATE inventory_one_roots_policy_file(
    HANDLE config, const wchar_t *leaf, PSID service_sid,
    RAYA_POLICY_FILE_INVENTORY *entry)
{
    HMODULE ntdll = GetModuleHandleW(L"ntdll.dll");
    NtCreateFileFn nt = ntdll
        ? (NtCreateFileFn)GetProcAddress(ntdll, "NtCreateFile") : NULL;
    UNICODE_STRING name;
    OBJECT_ATTRIBUTES oa;
    IO_STATUS_BLOCK iosb;
    HANDLE file = INVALID_HANDLE_VALUE;
    char buffer[RAYA_ROOTS_POLICY_MAX_BYTES + 1u];
    RAYA_ROOTS_POLICY_RECORD records[RAYA_ROOT_REGISTRY_MAX_ROOTS];
    FILE_STANDARD_INFO standard;
    size_t count = 0;
    DWORD bytes_read = 0;
    ULONGLONG generation = 0;
    size_t chars;

    if (entry == NULL) {
        SetLastError(ERROR_INVALID_PARAMETER);
        return RAYA_POLICY_FILE_INVALID;
    }
    ZeroMemory(entry, sizeof(*entry));
    entry->state = RAYA_POLICY_FILE_INVALID;
    if (config == INVALID_HANDLE_VALUE || service_sid == NULL || leaf == NULL ||
        nt == NULL) {
        SetLastError(ERROR_INVALID_PARAMETER);
        return entry->state;
    }
    chars = wcslen(leaf);
    if (chars == 0 || chars > 255u || wcschr(leaf, L'\\') != NULL ||
        wcschr(leaf, L'/') != NULL || wcscmp(leaf, L".") == 0 ||
        wcscmp(leaf, L"..") == 0) {
        SetLastError(ERROR_INVALID_NAME);
        return entry->state;
    }

    name.Buffer = (PWSTR)leaf;
    name.Length = (USHORT)(chars * sizeof(wchar_t));
    name.MaximumLength = name.Length;
    InitializeObjectAttributes(&oa, &name,
        OBJ_CASE_INSENSITIVE | OBJ_DONT_REPARSE, config, NULL);
    ZeroMemory(&iosb, sizeof(iosb));
    {
        NTSTATUS status = nt(&file, GENERIC_READ | READ_CONTROL |
            FILE_READ_ATTRIBUTES | SYNCHRONIZE, &oa, &iosb, NULL,
            FILE_ATTRIBUTE_NORMAL, FILE_SHARE_READ, FILE_OPEN,
            FILE_SYNCHRONOUS_IO_NONALERT | FILE_OPEN_REPARSE_POINT |
                FILE_NON_DIRECTORY_FILE, NULL, 0);
        if (status == RAYA_STATUS_OBJECT_NAME_NOT_FOUND ||
            status == RAYA_STATUS_OBJECT_PATH_NOT_FOUND) {
            entry->state = RAYA_POLICY_FILE_ABSENT;
            return entry->state;
        }
        if (status < 0) {
            wprintf(L"ROOTS_POLICY_INVENTORY_OPEN_FAILED leaf=%ls ntstatus=0x%08lx\\n", leaf, (unsigned long)status);
            SetLastError(ERROR_ACCESS_DENIED);
            return entry->state;
        }
    }

    if (!validate_regular_file(file, &standard)) {
        DWORD error = GetLastError();
        wprintf(L"ROOTS_POLICY_INVENTORY_REJECT_REGULAR leaf=%ls win32=%lu\\n", leaf, error);
        (void)raya_close_owned_handle_deferred(&file);
        SetLastError(error == ERROR_SUCCESS ? ERROR_INVALID_DATA : error);
        return entry->state;
    }
    if (!validate_policy_file_security(file, service_sid)) {
        DWORD error = GetLastError();
        wprintf(L"ROOTS_POLICY_INVENTORY_REJECT_SECURITY leaf=%ls win32=%lu\\n", leaf, error);
        (void)raya_close_owned_handle_deferred(&file);
        SetLastError(error == ERROR_SUCCESS ? ERROR_INVALID_DATA : error);
        return entry->state;
    }
    if (standard.EndOfFile.QuadPart <= 0 ||
        standard.EndOfFile.QuadPart > (LONGLONG)RAYA_ROOTS_POLICY_MAX_BYTES) {
        wprintf(L"ROOTS_POLICY_INVENTORY_REJECT_LENGTH leaf=%ls length=%lld\\n", leaf, standard.EndOfFile.QuadPart);
        (void)raya_close_owned_handle_deferred(&file);
        SetLastError(ERROR_INVALID_DATA);
        return entry->state;
    }
    if (!GetFileInformationByHandleEx(file, FileIdInfo, &entry->identity, sizeof(entry->identity))) {
        DWORD error = GetLastError();
        wprintf(L"ROOTS_POLICY_INVENTORY_REJECT_ID leaf=%ls win32=%lu\\n", leaf, error);
        (void)raya_close_owned_handle_deferred(&file);
        SetLastError(error);
        return entry->state;
    }
    if (!ReadFile(file, buffer, (DWORD)standard.EndOfFile.QuadPart, &bytes_read, NULL) ||
        bytes_read != (DWORD)standard.EndOfFile.QuadPart) {
        DWORD error = GetLastError();
        wprintf(L"ROOTS_POLICY_INVENTORY_REJECT_READ leaf=%ls win32=%lu read=%lu expected=%lld\\n", leaf, error, bytes_read, standard.EndOfFile.QuadPart);
        (void)raya_close_owned_handle_deferred(&file);
        SetLastError(error == ERROR_SUCCESS ? ERROR_INVALID_DATA : error);
        return entry->state;
    }
    buffer[bytes_read] = '\0';
    if (!parse_roots_policy_text(buffer, bytes_read, records, &count,
            &generation) || count == 0 || generation == 0) {
        DWORD error = GetLastError();
        (void)raya_close_owned_handle_deferred(&file);
        SetLastError(error == ERROR_SUCCESS ? ERROR_INVALID_DATA : error);
        return entry->state;
    }
    entry->file = file;
    entry->generation = generation;
    entry->byte_length = bytes_read;
    entry->state = RAYA_POLICY_FILE_VALID;
    return entry->state;
}

static BOOL roots_policy_inventory(
    HANDLE config, PSID service_sid, RAYA_POLICY_FILE_INVENTORY entries[3])
{
    static const wchar_t *names[3] = {
        L"roots.policy", L"roots.policy.candidate", L"roots.policy.backup"
    };
    if (entries == NULL || config == INVALID_HANDLE_VALUE ||
        service_sid == NULL) {
        SetLastError(ERROR_INVALID_PARAMETER);
        return FALSE;
    }
    ZeroMemory(entries, sizeof(RAYA_POLICY_FILE_INVENTORY) * 3u);
    for (size_t i = 0; i < 3u; ++i)
        entries[i].file = INVALID_HANDLE_VALUE;
    for (size_t i = 0; i < 3u; ++i) {
        if (inventory_one_roots_policy_file(config, names[i], service_sid,
                &entries[i]) == RAYA_POLICY_FILE_INVALID) {
            DWORD error = GetLastError();
            wprintf(L"ROOTS_POLICY_INVENTORY_FAILED leaf=%ls index=%u win32=%lu\\n",
                names[i], (unsigned)i, error);
            for (size_t j = 0; j <= i; ++j) {
                if (entries[j].file != INVALID_HANDLE_VALUE) {
                    (void)raya_close_owned_handle_deferred(&entries[j].file);
                    entries[j].file = INVALID_HANDLE_VALUE;
                }
            }
            SetLastError(error == ERROR_SUCCESS ? ERROR_INVALID_DATA : error);
            return FALSE;
        }
    }
    return TRUE;
}

static void reset_roots_policy_inventory(RAYA_POLICY_FILE_INVENTORY entries[3])
{
    ZeroMemory(entries, sizeof(RAYA_POLICY_FILE_INVENTORY) * 3u);
    for (size_t i = 0; i < 3u; ++i)
        entries[i].file = INVALID_HANDLE_VALUE;
}

static BOOL close_roots_policy_inventory(RAYA_POLICY_FILE_INVENTORY entries[3])
{
    BOOL ok = TRUE;
    DWORD error = ERROR_SUCCESS;
    if (entries == NULL) { SetLastError(ERROR_INVALID_PARAMETER); return FALSE; }
    for (size_t i = 0; i < 3u; ++i) {
        if (entries[i].file == INVALID_HANDLE_VALUE) continue;
        if (!raya_close_owned_handle_deferred(&entries[i].file) &&
            !raya_close_owned_handle_deferred(&entries[i].file)) {
            if (error == ERROR_SUCCESS) error = GetLastError();
            ok = FALSE;
        }
    }
    if (!ok) SetLastError(error == ERROR_SUCCESS ? ERROR_GEN_FAILURE : error);
    return ok;
}

static BOOL roots_policy_build_file_path(
    HANDLE config, const wchar_t *leaf, wchar_t *path, DWORD path_chars)
{
    wchar_t directory[MAX_PATH];
    DWORD length;
    if (config == NULL || config == INVALID_HANDLE_VALUE || leaf == NULL ||
        path == NULL || path_chars == 0) {
        SetLastError(ERROR_INVALID_PARAMETER);
        return FALSE;
    }
    length = GetFinalPathNameByHandleW(config, directory, ARRAYSIZE(directory),
        FILE_NAME_NORMALIZED | VOLUME_NAME_DOS);
    if (length == 0) {
        DWORD error = GetLastError();
        wprintf(L"ROOTS_POLICY_PATH_RESOLVE_FAILED leaf=%ls win32=%lu\\n",
            leaf, error);
        SetLastError(error);
        return FALSE;
    }
    if (length >= ARRAYSIZE(directory)) {
        SetLastError(ERROR_INSUFFICIENT_BUFFER);
        return FALSE;
    }
    while (length != 0 &&
        (directory[length - 1u] == L'\\' || directory[length - 1u] == L'/'))
        directory[--length] = L'\0';
    if (_snwprintf_s(path, path_chars, _TRUNCATE, L"%s\\%s",
            directory, leaf) < 0) {
        SetLastError(ERROR_FILENAME_EXCED_RANGE);
        return FALSE;
    }
    return TRUE;
}

static BOOL wait_service_state(HANDLE service, DWORD target_state, DWORD timeout_ms)
{
    ULONGLONG deadline = GetTickCount64() + timeout_ms;
    do {
        SERVICE_STATUS_PROCESS status;
        DWORD needed = 0;
        ZeroMemory(&status, sizeof(status));
        if (!QueryServiceStatusEx(service, SC_STATUS_PROCESS_INFO,
                (LPBYTE)&status, sizeof(status), &needed))
            return FALSE;
        if (status.dwCurrentState == target_state &&
            (target_state != SERVICE_STOPPED || status.dwProcessId == 0))
            return TRUE;
        Sleep(100);
    } while (GetTickCount64() < deadline);
    SetLastError(ERROR_TIMEOUT);
    return FALSE;
}

static BOOL roots_policy_test_start_stop_service(HANDLE service)
{
    SERVICE_STATUS status;
    DWORD error;
    if (!StartServiceW(service, 0, NULL)) {
        error = GetLastError();
        if (error != ERROR_SERVICE_ALREADY_RUNNING) {
            SetLastError(error);
            return FALSE;
        }
    }
    if (!wait_service_state(service, SERVICE_RUNNING, 20000u)) {
        error = GetLastError();
        ZeroMemory(&status, sizeof(status));
        if (ControlService(service, SERVICE_CONTROL_STOP, &status))
            (void)wait_service_state(service, SERVICE_STOPPED, 20000u);
        SetLastError(error);
        return FALSE;
    }
    ZeroMemory(&status, sizeof(status));
    if (!ControlService(service, SERVICE_CONTROL_STOP, &status)) {
        error = GetLastError();
        if (error != ERROR_SERVICE_NOT_ACTIVE) {
            SetLastError(error);
            return FALSE;
        }
    }
    return wait_service_state(service, SERVICE_STOPPED, 20000u);
}

static BOOL roots_policy_same_file(
    const RAYA_POLICY_FILE_INVENTORY *left,
    const RAYA_POLICY_FILE_INVENTORY *right)
{
    return left->identity.VolumeSerialNumber ==
            right->identity.VolumeSerialNumber &&
        memcmp(left->identity.FileId.Identifier,
            right->identity.FileId.Identifier, 16u) == 0;
}

static RAYA_POLICY_RECOVERY_PLAN plan_roots_policy_recovery(
    const RAYA_POLICY_FILE_INVENTORY entries[3])
{
    const RAYA_POLICY_FILE_INVENTORY *active, *candidate, *backup;
    if (entries == NULL)
        return RAYA_POLICY_PLAN_FAIL_CLOSED;
    active = &entries[0];
    candidate = &entries[1];
    backup = &entries[2];
    for (size_t i = 0; i < 3u; ++i) {
        if (entries[i].state != RAYA_POLICY_FILE_ABSENT &&
            entries[i].state != RAYA_POLICY_FILE_VALID)
            return RAYA_POLICY_PLAN_FAIL_CLOSED;
    }
    if ((active->state == RAYA_POLICY_FILE_VALID &&
            candidate->state == RAYA_POLICY_FILE_VALID &&
            roots_policy_same_file(active, candidate)) ||
        (active->state == RAYA_POLICY_FILE_VALID &&
            backup->state == RAYA_POLICY_FILE_VALID &&
            roots_policy_same_file(active, backup)) ||
        (candidate->state == RAYA_POLICY_FILE_VALID &&
            backup->state == RAYA_POLICY_FILE_VALID &&
            roots_policy_same_file(candidate, backup)))
        return RAYA_POLICY_PLAN_FAIL_CLOSED;

    if (active->state == RAYA_POLICY_FILE_VALID &&
        candidate->state == RAYA_POLICY_FILE_ABSENT &&
        backup->state == RAYA_POLICY_FILE_ABSENT)
        return RAYA_POLICY_PLAN_ACTIVE_ONLY;

    if (active->state == RAYA_POLICY_FILE_VALID &&
        candidate->state == RAYA_POLICY_FILE_VALID &&
        backup->state == RAYA_POLICY_FILE_ABSENT &&
        candidate->generation > active->generation)
        return RAYA_POLICY_PLAN_KEEP_ACTIVE_CANDIDATE_PENDING;

    if (active->state == RAYA_POLICY_FILE_VALID &&
        candidate->state == RAYA_POLICY_FILE_ABSENT &&
        backup->state == RAYA_POLICY_FILE_VALID &&
        active->generation > backup->generation)
        return RAYA_POLICY_PLAN_KEEP_ACTIVE_WITH_BACKUP;

    if (active->state == RAYA_POLICY_FILE_ABSENT &&
        candidate->state == RAYA_POLICY_FILE_VALID &&
        backup->state == RAYA_POLICY_FILE_VALID &&
        candidate->generation > backup->generation)
        return RAYA_POLICY_PLAN_PROMOTION_REQUIRES_EXPLICIT_RECOVERY;

    return RAYA_POLICY_PLAN_FAIL_CLOSED;
}

static int roots_policy_inventory_planner_test(void)
{
    RAYA_POLICY_FILE_INVENTORY entries[3];
    BOOL ok = TRUE;
    ZeroMemory(entries, sizeof(entries));
    entries[0].state = RAYA_POLICY_FILE_VALID;
    entries[0].generation = 10;
    entries[0].identity.VolumeSerialNumber = 1;
    entries[0].identity.FileId.Identifier[0] = 1;
    ok &= service_status_test_check(L"inventory planner accepts active-only generation",
        plan_roots_policy_recovery(entries) == RAYA_POLICY_PLAN_ACTIVE_ONLY);

    entries[1].state = RAYA_POLICY_FILE_VALID;
    entries[1].generation = 11;
    entries[1].identity.VolumeSerialNumber = 1;
    entries[1].identity.FileId.Identifier[0] = 2;
    ok &= service_status_test_check(L"inventory planner keeps active when newer candidate is pending",
        plan_roots_policy_recovery(entries) == RAYA_POLICY_PLAN_KEEP_ACTIVE_CANDIDATE_PENDING);

    entries[1].state = RAYA_POLICY_FILE_ABSENT;
    entries[2].state = RAYA_POLICY_FILE_VALID;
    entries[2].generation = 9;
    entries[2].identity.VolumeSerialNumber = 1;
    entries[2].identity.FileId.Identifier[0] = 3;
    ok &= service_status_test_check(L"inventory planner keeps newer active with valid backup",
        plan_roots_policy_recovery(entries) == RAYA_POLICY_PLAN_KEEP_ACTIVE_WITH_BACKUP);

    entries[0].state = RAYA_POLICY_FILE_ABSENT;
    entries[1].state = RAYA_POLICY_FILE_VALID;
    entries[1].generation = 12;
    ok &= service_status_test_check(L"1177-shaped state requires explicit separate promotion",
        plan_roots_policy_recovery(entries) == RAYA_POLICY_PLAN_PROMOTION_REQUIRES_EXPLICIT_RECOVERY);

    entries[2].state = RAYA_POLICY_FILE_INVALID;
    ok &= service_status_test_check(L"invalid or unreadable inventory entry fails closed",
        plan_roots_policy_recovery(entries) == RAYA_POLICY_PLAN_FAIL_CLOSED);

    entries[2].state = RAYA_POLICY_FILE_VALID;
    entries[2].generation = 13;
    ok &= service_status_test_check(L"stale candidate/backup generation fails closed",
        plan_roots_policy_recovery(entries) == RAYA_POLICY_PLAN_FAIL_CLOSED);

    entries[1].generation = 12;
    entries[2].generation = 9;
    entries[1].identity.FileId.Identifier[0] = 3;
    ok &= service_status_test_check(L"duplicate physical file identity fails closed",
        plan_roots_policy_recovery(entries) == RAYA_POLICY_PLAN_FAIL_CLOSED);

    ZeroMemory(entries, sizeof(entries));
    entries[1].state = RAYA_POLICY_FILE_VALID;
    entries[2].state = RAYA_POLICY_FILE_VALID;
    ok &= service_status_test_check(L"missing active without complete valid recovery pair fails closed",
        plan_roots_policy_recovery(entries) == RAYA_POLICY_PLAN_FAIL_CLOSED);

    wprintf(L"ROOTS_POLICY_INVENTORY_PLANNER_TESTS: %ls\n",
        ok ? L"PASS" : L"FAIL");
    return ok ? 0 : 1;
}



static int roots_policy_inventory_fixture_test(void)
{
    PSID service_sid = NULL;
    RAYA_POLICY_FILE_INVENTORY entries[3];
    RAYA_POLICY_RECOVERY_PLAN plan;
    BOOL ok = FALSE;
    DWORD error = ERROR_SUCCESS;

    ZeroMemory(entries, sizeof(entries));
    for (size_t i = 0; i < 3u; ++i)
        entries[i].file = INVALID_HANDLE_VALUE;

    if (!lookup_sid(SERVICE_ACCOUNT, &service_sid)) {
        error = GetLastError();
        goto done;
    }
    if (!open_and_pin_programdata()) {
        error = GetLastError();
        goto done;
    }
    if (!open_and_pin_config(g_programdata_handle, service_sid)) {
        error = GetLastError();
        goto done;
    }
    if (!roots_policy_inventory(g_config_handle, service_sid, entries)) {
        error = GetLastError();
        goto done;
    }

    plan = plan_roots_policy_recovery(entries);
    wprintf(L"INVENTORY active=%u generation=%016llx candidate=%u backup=%u plan=%u\n",
        (unsigned)entries[0].state,
        (unsigned long long)entries[0].generation,
        (unsigned)entries[1].state, (unsigned)entries[2].state,
        (unsigned)plan);
    ok = entries[0].state == RAYA_POLICY_FILE_VALID &&
        entries[1].state == RAYA_POLICY_FILE_ABSENT &&
        entries[2].state == RAYA_POLICY_FILE_ABSENT &&
        plan == RAYA_POLICY_PLAN_ACTIVE_ONLY;
    if (!ok)
        error = ERROR_INVALID_DATA;

done:
    for (size_t i = 0; i < 3u; ++i) {
        if (entries[i].file != INVALID_HANDLE_VALUE)
            (void)raya_close_owned_handle_deferred(&entries[i].file);
    }
    if (g_config_handle != INVALID_HANDLE_VALUE) {
        (void)raya_close_owned_handle_deferred(&g_config_handle);
        g_config_handle = INVALID_HANDLE_VALUE;
    }
    if (g_programdata_handle != INVALID_HANDLE_VALUE) {
        (void)raya_close_owned_handle_deferred(&g_programdata_handle);
        g_programdata_handle = INVALID_HANDLE_VALUE;
    }
    if (service_sid != NULL)
        LocalFree(service_sid);
    if (!ok) {
        SetLastError(error == ERROR_SUCCESS ? ERROR_GEN_FAILURE : error);
        err(L"roots.policy fixture inventory diagnostic", GetLastError());
    }
    wprintf(L"ROOTS_POLICY_INVENTORY_FIXTURE_TEST: %ls\n",
        ok ? L"PASS" : L"FAIL");
    return ok ? 0 : 1;
}


/*
 * Read-only updater preflight. It proves the maintenance caller can serialize
 * with service startup, observe SCM STOPPED while holding the shared gate,
 * and inventory the pinned config directory. It never mutates policy names.
 */
static int roots_policy_update_preflight(void)
{
    PSID service_sid = NULL;
    HANDLE gate = NULL, scm = NULL, service = NULL;
    BOOL abandoned = FALSE, ok = FALSE;
    SERVICE_STATUS_PROCESS status;
    DWORD needed = 0, error = ERROR_SUCCESS;
    RAYA_POLICY_FILE_INVENTORY entries[3];
    RAYA_POLICY_RECOVERY_PLAN plan = RAYA_POLICY_PLAN_FAIL_CLOSED;

    ZeroMemory(entries, sizeof(entries));
    for (size_t i = 0; i < 3u; ++i)
        entries[i].file = INVALID_HANDLE_VALUE;

    if (!lookup_sid(SERVICE_ACCOUNT, &service_sid)) {
        error = GetLastError();
        goto done;
    }
    if (!acquire_roots_policy_gate(service_sid, &gate, &abandoned)) {
        error = GetLastError();
        goto done;
    }

    scm = OpenSCManagerW(NULL, NULL, SC_MANAGER_CONNECT);
    if (scm == NULL) {
        error = GetLastError();
        goto done;
    }
    service = OpenServiceW(scm, SERVICE_NAME, SERVICE_QUERY_STATUS);
    if (service == NULL) {
        error = GetLastError();
        goto done;
    }
    ZeroMemory(&status, sizeof(status));
    if (!QueryServiceStatusEx(service, SC_STATUS_PROCESS_INFO,
            (LPBYTE)&status, sizeof(status), &needed)) {
        error = GetLastError();
        goto done;
    }
    if (status.dwCurrentState != SERVICE_STOPPED || status.dwProcessId != 0) {
        error = ERROR_SERVICE_ALREADY_RUNNING;
        wprintf(L"UPDATE_PREFLIGHT serviceState=%lu processId=%lu\n",
            status.dwCurrentState, status.dwProcessId);
        goto done;
    }
    wprintf(L"PASS updater holds shared gate while SCM reports STOPPED\n");

    if (!open_and_pin_programdata() ||
        !open_and_pin_config(g_programdata_handle, service_sid)) {
        error = GetLastError();
        goto done;
    }
    if (!roots_policy_inventory(g_config_handle, service_sid, entries)) {
        error = GetLastError();
        goto done;
    }
    plan = plan_roots_policy_recovery(entries);
    wprintf(L"UPDATE_PREFLIGHT active=%u generation=%016llx candidate=%u backup=%u plan=%u abandoned=%u\n",
        (unsigned)entries[0].state,
        (unsigned long long)entries[0].generation,
        (unsigned)entries[1].state, (unsigned)entries[2].state,
        (unsigned)plan, abandoned ? 1u : 0u);
    ok = plan == RAYA_POLICY_PLAN_ACTIVE_ONLY &&
        entries[0].state == RAYA_POLICY_FILE_VALID &&
        entries[1].state == RAYA_POLICY_FILE_ABSENT &&
        entries[2].state == RAYA_POLICY_FILE_ABSENT;
    if (!ok)
        error = ERROR_INVALID_DATA;

done:
    for (size_t i = 0; i < 3u; ++i) {
        if (entries[i].file != INVALID_HANDLE_VALUE)
            (void)raya_close_owned_handle_deferred(&entries[i].file);
    }
    if (g_config_handle != INVALID_HANDLE_VALUE) {
        (void)raya_close_owned_handle_deferred(&g_config_handle);
        g_config_handle = INVALID_HANDLE_VALUE;
    }
    if (g_programdata_handle != INVALID_HANDLE_VALUE) {
        (void)raya_close_owned_handle_deferred(&g_programdata_handle);
        g_programdata_handle = INVALID_HANDLE_VALUE;
    }
    if (service != NULL) CloseServiceHandle(service);
    if (scm != NULL) CloseServiceHandle(scm);
    if (gate != NULL && !release_roots_policy_gate(&gate) && error == ERROR_SUCCESS)
        error = GetLastError();
    if (service_sid != NULL) LocalFree(service_sid);
    if (error != ERROR_SUCCESS) {
        SetLastError(error);
        err(L"roots.policy updater preflight", error);
        ok = FALSE;
    }
    wprintf(L"ROOTS_POLICY_UPDATE_PREFLIGHT: %ls\n", ok ? L"PASS" : L"FAIL");
    return ok ? 0 : 1;
}

/*
 * Disposable-fixture candidate publication test. The candidate is derived from
 * the active policy with only its generation incremented; it is inventoried
 * as pending, then removed by a handle-relative delete. Active is never changed.
 */
static BOOL advance_roots_policy_generation(
    char *policy, DWORD length, ULONGLONG *old_generation,
    ULONGLONG *new_generation)
{
    char parser_copy[RAYA_ROOTS_POLICY_MAX_BYTES + 1u];
    char generation_hex[17];
    char *generation_line, *generation_end;
    RAYA_ROOTS_POLICY_RECORD records[RAYA_ROOT_REGISTRY_MAX_ROOTS];
    size_t record_count = 0;
    ULONGLONG old_value = 0, new_value;
    int formatted;

    if (policy == NULL || old_generation == NULL || new_generation == NULL ||
        length == 0 || length > RAYA_ROOTS_POLICY_MAX_BYTES ||
        policy[length] != '\0') {
        SetLastError(ERROR_INVALID_PARAMETER);
        return FALSE;
    }

    /* The strict parser mutates record delimiters; never pass it the source bytes. */
    memcpy(parser_copy, policy, (size_t)length + 1u);
    if (!parse_roots_policy_text(parser_copy, length, records,
            &record_count, &old_value) || old_value == ULLONG_MAX) {
        SetLastError(ERROR_INVALID_DATA);
        return FALSE;
    }

    generation_line = strchr(policy, '\n');
    if (generation_line == NULL) goto invalid;
    ++generation_line;
    if (strncmp(generation_line, "generation|", 11u) != 0) goto invalid;
    generation_end = strchr(generation_line, '\n');
    if (generation_end == NULL || generation_end - generation_line != 27)
        goto invalid;

    new_value = old_value + 1u;
    formatted = _snprintf_s(generation_hex, sizeof(generation_hex), _TRUNCATE,
        "%016llx", (unsigned long long)new_value);
    if (formatted != 16) goto invalid;
    memcpy(generation_line + 11u, generation_hex, 16u);

    memcpy(parser_copy, policy, (size_t)length + 1u);
    record_count = 0;
    {
        ULONGLONG verified_generation = 0;
        if (!parse_roots_policy_text(parser_copy, length, records,
                &record_count, &verified_generation) ||
            verified_generation != new_value)
            goto invalid;
    }

    *old_generation = old_value;
    *new_generation = new_value;
    return TRUE;

invalid:
    SetLastError(ERROR_INVALID_DATA);
    return FALSE;
}

static int roots_policy_candidate_generation_test(void)
{
    static const char original[] =
        "v2\ngeneration|0000000000000001\n"
        "fixture|RootA|0000000000000001|000102030405060708090a0b0c0d0e0f\n";
    char candidate[sizeof(original)];
    ULONGLONG old_generation = 0, new_generation = 0;
    BOOL ok;

    memcpy(candidate, original, sizeof(original));
    ok = advance_roots_policy_generation(candidate,
            (DWORD)(sizeof(candidate) - 1u),
            &old_generation, &new_generation) &&
        old_generation == 1u && new_generation == 2u &&
        memcmp(candidate, original, 3u + 27u) != 0 &&
        candidate[3u + 27u] == '\n' &&
        memcmp(candidate + 3u + 28u, original + 3u + 28u,
            sizeof(candidate) - (3u + 28u)) == 0 &&
        candidate[sizeof(candidate) - 2u] == '\n' &&
        candidate[sizeof(candidate) - 1u] == '\0';

    wprintf(L"%ls candidate generation update preserves LF and record bytes\n",
        ok ? L"PASS" : L"FAIL");
    wprintf(L"ROOTS_POLICY_CANDIDATE_GENERATION_TEST: %ls\n",
        ok ? L"PASS" : L"FAIL");
    return ok ? 0 : 1;
}

static BOOL run_roots_policy_maintenance_child(const wchar_t *mode)
{
    wchar_t executable[MAX_PATH];
    wchar_t command_line[MAX_PATH * 2u];
    DWORD length, wait_result, exit_code = 0;
    STARTUPINFOW startup;
    PROCESS_INFORMATION process;
    SECURITY_ATTRIBUTES pipe_security;
    HANDLE output_read = INVALID_HANDLE_VALUE;
    HANDLE output_write = INVALID_HANDLE_VALUE;
    HANDLE child_process = INVALID_HANDLE_VALUE;
    HANDLE child_thread = INVALID_HANDLE_VALUE;
    char child_output[4096];
    DWORD output_length = 0;

    if (mode == NULL) { SetLastError(ERROR_INVALID_PARAMETER); return FALSE; }
    length = GetModuleFileNameW(NULL, executable, ARRAYSIZE(executable));
    if (length == 0 || length >= ARRAYSIZE(executable)) {
        if (length >= ARRAYSIZE(executable)) SetLastError(ERROR_INSUFFICIENT_BUFFER);
        return FALSE;
    }
    if (_snwprintf_s(command_line, ARRAYSIZE(command_line), _TRUNCATE,
            L"\"%s\" %s", executable, mode) < 0) {
        SetLastError(ERROR_FILENAME_EXCED_RANGE);
        return FALSE;
    }

    ZeroMemory(&pipe_security, sizeof(pipe_security));
    pipe_security.nLength = sizeof(pipe_security);
    pipe_security.bInheritHandle = TRUE;
    if (!CreatePipe(&output_read, &output_write, &pipe_security, 0) ||
        !SetHandleInformation(output_read, HANDLE_FLAG_INHERIT, 0)) {
        DWORD error = GetLastError();
        if (output_read != INVALID_HANDLE_VALUE) (void)raya_close_owned_handle_deferred(&output_read);
        if (output_write != INVALID_HANDLE_VALUE) (void)raya_close_owned_handle_deferred(&output_write);
        SetLastError(error);
        return FALSE;
    }

    ZeroMemory(&startup, sizeof(startup));
    startup.cb = sizeof(startup);
    startup.dwFlags = STARTF_USESTDHANDLES;
    startup.hStdInput = GetStdHandle(STD_INPUT_HANDLE);
    startup.hStdOutput = output_write;
    startup.hStdError = output_write;
    ZeroMemory(&process, sizeof(process));
    if (!CreateProcessW(executable, command_line, NULL, NULL, TRUE,
            CREATE_NO_WINDOW, NULL, NULL, &startup, &process)) {
        DWORD error = GetLastError();
        wprintf(L"ROOTS_POLICY_CHILD_CREATE_FAILED mode=%ls win32=%lu image=%ls\n",
            mode, error, executable);
        (void)raya_close_owned_handle_deferred(&output_read);
        (void)raya_close_owned_handle_deferred(&output_write);
        SetLastError(error);
        return FALSE;
    }
    (void)raya_close_owned_handle_deferred(&output_write);
    output_write = INVALID_HANDLE_VALUE;
    child_process = process.hProcess;
    child_thread = process.hThread;
    wait_result = WaitForSingleObject(child_process, 60000u);
    if (wait_result != WAIT_OBJECT_0) {
        DWORD error = wait_result == WAIT_TIMEOUT ? ERROR_TIMEOUT : GetLastError();
        (void)TerminateProcess(child_process, error);
        (void)WaitForSingleObject(child_process, 5000u);
        (void)raya_close_owned_handle_deferred(&child_thread);
        (void)raya_close_owned_handle_deferred(&child_process);
        (void)raya_close_owned_handle_deferred(&output_read);
        SetLastError(error);
        return FALSE;
    }
    if (!GetExitCodeProcess(child_process, &exit_code)) {
        DWORD error = GetLastError();
        (void)raya_close_owned_handle_deferred(&child_thread);
        (void)raya_close_owned_handle_deferred(&child_process);
        (void)raya_close_owned_handle_deferred(&output_read);
        SetLastError(error);
        return FALSE;
    }
    (void)raya_close_owned_handle_deferred(&child_thread);
    (void)raya_close_owned_handle_deferred(&child_process);

    while (output_length < sizeof(child_output) - 1u) {
        DWORD received = 0;
        if (!ReadFile(output_read, child_output + output_length,
                (DWORD)(sizeof(child_output) - 1u - output_length),
                &received, NULL) || received == 0)
            break;
        output_length += received;
    }
    child_output[output_length] = '\0';
    (void)raya_close_owned_handle_deferred(&output_read);
    if (output_length != 0) {
        wprintf(L"ROOTS_POLICY_CHILD_OUTPUT_BEGIN mode=%ls\n", mode);
        fwprintf(stdout, L"%hs", child_output);
        wprintf(L"ROOTS_POLICY_CHILD_OUTPUT_END mode=%ls\n", mode);
        fflush(stdout);
    }
    if (exit_code != 0) {
        wprintf(L"ROOTS_POLICY_CHILD_EXIT mode=%ls code=%lu\n", mode, exit_code);
        SetLastError(ERROR_GEN_FAILURE);
        return FALSE;
    }
    return TRUE;
}

static BOOL roots_policy_run_child_maintenance_with_gate(
    PSID service_sid, HANDLE *gate, const wchar_t *mode, HANDLE config,
    BOOL *candidate_created, BOOL *backup_created, BOOL expect_abandoned)
{
    BOOL child_ok, abandoned = FALSE;
    DWORD child_error = ERROR_SUCCESS, wait_result;
    HANDLE anchor = INVALID_HANDLE_VALUE;
    RAYA_POLICY_FILE_INVENTORY inventory[3];
    if (service_sid == NULL || gate == NULL || *gate == NULL ||
        mode == NULL || config == NULL || candidate_created == NULL ||
        backup_created == NULL) {
        SetLastError(ERROR_INVALID_PARAMETER);
        return FALSE;
    }

    /*
     * Keep a non-owning reference to the named mutex while the child runs.
     * Without this anchor, closing the parent's last handle can destroy the
     * kernel mutex object; the child would then create a different object and
     * the parent could not observe WAIT_ABANDONED after the child exits.
     */
    if (!DuplicateHandle(GetCurrentProcess(), *gate, GetCurrentProcess(),
            &anchor, MUTEX_ALL_ACCESS, FALSE, 0))
        return FALSE;
    if (!ReleaseMutex(*gate)) {
        DWORD error = GetLastError();
        (void)raya_close_owned_handle_deferred(&anchor);
        SetLastError(error);
        return FALSE;
    }
    if (!raya_close_owned_handle_deferred(gate)) {
        DWORD error = GetLastError();
        (void)raya_close_owned_handle_deferred(&anchor);
        SetLastError(error);
        return FALSE;
    }

    child_ok = run_roots_policy_maintenance_child(mode);
    if (!child_ok) child_error = GetLastError();

    wait_result = WaitForSingleObject(anchor, RAYA_ROOTS_POLICY_GATE_WAIT_MS);
    wprintf(L"ROOTS_POLICY_CHILD_GATE_RESULT mode=%ls childOk=%u childError=%lu wait=%lu\\n",
        mode, child_ok ? 1u : 0u, child_error, wait_result);
    if (wait_result == WAIT_ABANDONED) {
        abandoned = TRUE;
    } else if (wait_result != WAIT_OBJECT_0) {
        DWORD error = wait_result == WAIT_TIMEOUT ? ERROR_TIMEOUT : GetLastError();
        (void)raya_close_owned_handle_deferred(&anchor);
        *backup_created = TRUE;
        SetLastError(error == ERROR_SUCCESS ? ERROR_GEN_FAILURE : error);
        return FALSE;
    }
    *gate = anchor;
    anchor = INVALID_HANDLE_VALUE;

    reset_roots_policy_inventory(inventory);
    if (!roots_policy_inventory(config, service_sid, inventory)) {
        DWORD inventory_error = GetLastError();
        *backup_created = TRUE;
        SetLastError(inventory_error);
        return FALSE;
    }
    *candidate_created = inventory[1].state == RAYA_POLICY_FILE_VALID;
    *backup_created = inventory[2].state == RAYA_POLICY_FILE_VALID;
    if (!close_roots_policy_inventory(inventory)) {
        DWORD close_error = GetLastError();
        *backup_created = TRUE;
        SetLastError(close_error);
        return FALSE;
    }

    if (expect_abandoned) {
        if (child_ok || !abandoned) {
            SetLastError(!child_ok && child_error != ERROR_SUCCESS
                ? child_error : ERROR_INVALID_STATE);
            return FALSE;
        }
        return TRUE;
    }
    if (abandoned) {
        SetLastError(ERROR_INVALID_STATE);
        return FALSE;
    }
    if (!child_ok) {
        SetLastError(child_error);
        return FALSE;
    }
    return TRUE;
}

static int roots_policy_candidate_fixture_test(void)
{
    HMODULE ntdll = GetModuleHandleW(L"ntdll.dll");
    NtCreateFileFn nt = ntdll
        ? (NtCreateFileFn)GetProcAddress(ntdll, "NtCreateFile") : NULL;
    typedef ULONG (WINAPI *RayaRtlNtStatusToDosErrorFn)(NTSTATUS);
    RayaRtlNtStatusToDosErrorFn ntstatus_to_error = ntdll
        ? (RayaRtlNtStatusToDosErrorFn)GetProcAddress(
            ntdll, "RtlNtStatusToDosError") : NULL;
    PSID service_sid = NULL;
    LPWSTR service_text = NULL;
    PSECURITY_DESCRIPTOR sd = NULL;
    HANDLE gate = NULL, scm = NULL, service = NULL, service_control = NULL;
    HANDLE privilege_token = NULL;
    HANDLE candidate = INVALID_HANDLE_VALUE;
    HANDLE delete_handle = INVALID_HANDLE_VALUE;
    BOOL abandoned = FALSE, candidate_created = FALSE, ok = FALSE;
    SERVICE_STATUS_PROCESS status;
    DWORD needed = 0, error = ERROR_SUCCESS, written = 0, read = 0;
    RAYA_POLICY_FILE_INVENTORY before[3], after[3], cleaned[3];
    RAYA_POLICY_RECOVERY_PLAN before_plan, after_plan, clean_plan;
    char candidate_bytes[RAYA_ROOTS_POLICY_MAX_BYTES + 1u];
    char readback[RAYA_ROOTS_POLICY_MAX_BYTES + 1u];
    char parser_copy[RAYA_ROOTS_POLICY_MAX_BYTES + 1u];
    RAYA_ROOTS_POLICY_RECORD records[RAYA_ROOT_REGISTRY_MAX_ROOTS];
    size_t record_count = 0;
    ULONGLONG active_generation = 0, candidate_generation = 0;
    LARGE_INTEGER zero;
    UNICODE_STRING name;
    OBJECT_ATTRIBUTES oa;
    IO_STATUS_BLOCK iosb;
    wchar_t leaf[] = L"roots.policy.candidate";
    wchar_t sddl[512];
    wchar_t active_path[MAX_PATH] = { 0 }, candidate_path[MAX_PATH] = { 0 };
    wchar_t backup_path[MAX_PATH] = { 0 };
    BOOL update_service_ok = FALSE, pending_service_ok = FALSE;
    BOOL backup_created = FALSE;
    DWORD service_error = ERROR_SUCCESS;
    FILE_STANDARD_INFO standard;
    FILE_ID_INFO candidate_identity;

    ZeroMemory(before, sizeof(before));
    ZeroMemory(after, sizeof(after));
    ZeroMemory(cleaned, sizeof(cleaned));
    for (size_t i = 0; i < 3u; ++i) {
        before[i].file = INVALID_HANDLE_VALUE;
        after[i].file = INVALID_HANDLE_VALUE;
        cleaned[i].file = INVALID_HANDLE_VALUE;
    }
    if (nt == NULL) { error = ERROR_PROC_NOT_FOUND; goto done; }
    if (!lookup_sid(SERVICE_ACCOUNT, &service_sid)) { error = GetLastError(); goto done; }
    if (!acquire_roots_policy_gate(service_sid, &gate, &abandoned)) {
        error = GetLastError(); goto done;
    }
    scm = OpenSCManagerW(NULL, NULL, SC_MANAGER_CONNECT);
    if (scm == NULL) { error = GetLastError(); goto done; }
    service = OpenServiceW(scm, SERVICE_NAME, SERVICE_QUERY_STATUS);
    if (service == NULL) { error = GetLastError(); goto done; }
    service_control = OpenServiceW(scm, SERVICE_NAME,
        SERVICE_QUERY_STATUS | SERVICE_START | SERVICE_STOP);
    if (service_control == NULL) { error = GetLastError(); goto done; }
    ZeroMemory(&status, sizeof(status));
    if (!QueryServiceStatusEx(service, SC_STATUS_PROCESS_INFO,
            (LPBYTE)&status, sizeof(status), &needed)) {
        error = GetLastError(); goto done;
    }
    if (status.dwCurrentState != SERVICE_STOPPED || status.dwProcessId != 0) {
        error = ERROR_SERVICE_ALREADY_RUNNING; goto done;
    }
    if (!open_and_pin_programdata() ||
        !open_and_pin_config(g_programdata_handle, service_sid)) {
        error = GetLastError(); goto done;
    }
    if (!roots_policy_build_file_path(g_config_handle, L"roots.policy",
            active_path, ARRAYSIZE(active_path)) ||
        !roots_policy_build_file_path(g_config_handle, L"roots.policy.candidate",
            candidate_path, ARRAYSIZE(candidate_path)) ||
        !roots_policy_build_file_path(g_config_handle, L"roots.policy.backup",
            backup_path, ARRAYSIZE(backup_path))) {
        error = GetLastError(); goto done;
    }
    if (!roots_policy_inventory(g_config_handle, service_sid, before)) {
        error = GetLastError(); goto done;
    }
    before_plan = plan_roots_policy_recovery(before);
    if (before_plan != RAYA_POLICY_PLAN_ACTIVE_ONLY ||
        before[0].state != RAYA_POLICY_FILE_VALID ||
        before[1].state != RAYA_POLICY_FILE_ABSENT ||
        before[2].state != RAYA_POLICY_FILE_ABSENT) {
        error = ERROR_INVALID_DATA; goto done;
    }

    zero.QuadPart = 0;
    if (!SetFilePointerEx(before[0].file, zero, NULL, FILE_BEGIN) ||
        !ReadFile(before[0].file, candidate_bytes,
            before[0].byte_length, &read, NULL) ||
        read != before[0].byte_length) {
        error = GetLastError(); goto done;
    }
    candidate_bytes[read] = '\0';
    if (!advance_roots_policy_generation(candidate_bytes, read,
            &active_generation, &candidate_generation) ||
        !ConvertSidToStringSidW(service_sid, &service_text)) {
        error = GetLastError();
        if (error == ERROR_SUCCESS) error = ERROR_INVALID_DATA;
        goto done;
    }
    if (!close_roots_policy_inventory(before)) { error = GetLastError(); goto done; }
    if (_snwprintf_s(sddl, ARRAYSIZE(sddl), _TRUNCATE,
            L"O:%lsD:P(A;OICI;FA;;;SY)(A;OICI;FA;;;%ls)(A;OICI;FA;;;BA)",
            service_text, service_text) < 0 ||
        !ConvertStringSecurityDescriptorToSecurityDescriptorW(
            sddl, SDDL_REVISION_1, &sd, NULL)) {
        error = GetLastError(); goto done;
    }

    name.Buffer = leaf;
    name.Length = (USHORT)(wcslen(leaf) * sizeof(wchar_t));
    name.MaximumLength = name.Length;
    InitializeObjectAttributes(&oa, &name,
        OBJ_CASE_INSENSITIVE | OBJ_DONT_REPARSE, g_config_handle, sd);
    ZeroMemory(&iosb, sizeof(iosb));
    /*
     * The fixture assigns the service SID as file owner. An elevated
     * provisioner needs SeRestorePrivilege for that owner assignment;
     * production service code does not enable this privilege.
     */
    if (!OpenProcessToken(GetCurrentProcess(),
            TOKEN_ADJUST_PRIVILEGES | TOKEN_QUERY, &privilege_token) ||
        !set_privilege(privilege_token, SE_RESTORE_NAME)) {
        error = GetLastError(); goto done;
    }
    {
        NTSTATUS native_status = nt(&candidate,
            FILE_READ_DATA | FILE_WRITE_DATA | DELETE | FILE_READ_ATTRIBUTES |
                READ_CONTROL | SYNCHRONIZE,
            &oa, &iosb, NULL, FILE_ATTRIBUTE_NORMAL, 0, FILE_CREATE,
            FILE_SYNCHRONOUS_IO_NONALERT | FILE_OPEN_REPARSE_POINT |
                FILE_NON_DIRECTORY_FILE, NULL, 0);
        if (native_status < 0) {
            error = ntstatus_to_error != NULL
                ? ntstatus_to_error(native_status) : ERROR_GEN_FAILURE;
            goto done;
        }
    }
    candidate_created = TRUE;
    if (!WriteFile(candidate, candidate_bytes, read, &written, NULL) ||
        written != read || !FlushFileBuffers(candidate) ||
        !GetFileInformationByHandleEx(candidate, FileStandardInfo,
            &standard, sizeof(standard)) ||
        !validate_regular_file(candidate, &standard) ||
        !validate_policy_file_security(candidate, service_sid) ||
        !GetFileInformationByHandleEx(candidate, FileIdInfo,
            &candidate_identity, sizeof(candidate_identity)) ||
        standard.EndOfFile.QuadPart != (LONGLONG)read) {
        error = GetLastError();
        if (error == ERROR_SUCCESS) error = ERROR_INVALID_DATA;
        goto done;
    }
    zero.QuadPart = 0;
    if (!SetFilePointerEx(candidate, zero, NULL, FILE_BEGIN) ||
        !ReadFile(candidate, readback, read, &written, NULL) ||
        written != read || memcmp(readback, candidate_bytes, read) != 0) {
        error = GetLastError();
        if (error == ERROR_SUCCESS) error = ERROR_INVALID_DATA;
        goto done;
    }
    memcpy(parser_copy, readback, read);
    parser_copy[read] = '\0';
    if (!parse_roots_policy_text(parser_copy, read, records,
            &record_count, &candidate_generation) ||
        candidate_generation <= active_generation) {
        error = ERROR_INVALID_DATA; goto done;
    }
    if (!raya_close_owned_handle_deferred(&candidate)) { candidate = INVALID_HANDLE_VALUE; error = GetLastError(); goto done; }
    candidate = INVALID_HANDLE_VALUE;

    if (!roots_policy_inventory(g_config_handle, service_sid, after)) {
        error = GetLastError(); goto done;
    }
    after_plan = plan_roots_policy_recovery(after);
    if (after_plan != RAYA_POLICY_PLAN_KEEP_ACTIVE_CANDIDATE_PENDING ||
        after[0].generation != active_generation ||
        after[1].generation != candidate_generation ||
        after[2].state != RAYA_POLICY_FILE_ABSENT ||
        roots_policy_same_file(&after[0], &after[1])) {
        error = ERROR_INVALID_DATA; goto done;
    }
    wprintf(L"PASS candidate is published as newer pending generation without changing active\n");
    if (!close_roots_policy_inventory(after)) {
        error = GetLastError(); goto done;
    }
    if (!roots_policy_run_child_maintenance_with_gate(service_sid, &gate,
            L"--roots-policy-test-crash-after-apply", g_config_handle,
            &candidate_created, &backup_created, TRUE)) {
        error = GetLastError(); goto done;
    }
    reset_roots_policy_inventory(after);
    if (!roots_policy_inventory(g_config_handle, service_sid, after)) {
        error = GetLastError(); goto done;
    }
    after_plan = plan_roots_policy_recovery(after);
    if (after_plan != RAYA_POLICY_PLAN_KEEP_ACTIVE_WITH_BACKUP ||
        after[0].generation != candidate_generation ||
        after[1].state != RAYA_POLICY_FILE_ABSENT ||
        after[2].generation != active_generation ||
        roots_policy_same_file(&after[0], &after[2])) {
        error = ERROR_INVALID_DATA; goto done;
    }
    if (!close_roots_policy_inventory(after)) { error = GetLastError(); goto done; }
    wprintf(L"PASS updater process termination after ReplaceFileW leaves a valid active-plus-backup state\n");

    if (!ReleaseMutex(gate)) { error = GetLastError(); goto done; }
    if (!raya_close_owned_handle_deferred(&gate)) { error = GetLastError(); goto done; }
    update_service_ok = roots_policy_test_start_stop_service(service_control);
    if (!update_service_ok) service_error = GetLastError();
    if (!acquire_roots_policy_gate(service_sid, &gate, &abandoned)) {
        error = GetLastError(); goto done;
    }
    if (update_service_ok)
        wprintf(L"PASS service starts and stops with the new active generation and valid backup\n");

    if (!roots_policy_run_child_maintenance_with_gate(service_sid, &gate,
            L"--roots-policy-rollback", g_config_handle,
            &candidate_created, &backup_created, FALSE)) {
        error = GetLastError(); goto done;
    }
    reset_roots_policy_inventory(after);
    if (!roots_policy_inventory(g_config_handle, service_sid, after)) {
        error = GetLastError(); goto done;
    }
    after_plan = plan_roots_policy_recovery(after);
    if (after_plan != RAYA_POLICY_PLAN_KEEP_ACTIVE_CANDIDATE_PENDING ||
        after[0].generation != active_generation ||
        after[1].generation != candidate_generation ||
        after[2].state != RAYA_POLICY_FILE_ABSENT) {
        error = ERROR_INVALID_DATA; goto done;
    }
    if (!close_roots_policy_inventory(after)) { error = GetLastError(); goto done; }
    wprintf(L"PASS separate rollback command restores the prior active generation and retains the newer candidate\n");

    if (!ReleaseMutex(gate)) { error = GetLastError(); goto done; }
    if (!raya_close_owned_handle_deferred(&gate)) { error = GetLastError(); goto done; }
    pending_service_ok = roots_policy_test_start_stop_service(service_control);
    if (!pending_service_ok && service_error == ERROR_SUCCESS)
        service_error = GetLastError();
    if (!acquire_roots_policy_gate(service_sid, &gate, &abandoned)) {
        error = GetLastError(); goto done;
    }
    if (pending_service_ok)
        wprintf(L"PASS service starts and stops while a newer candidate remains pending\n");

    if (!roots_policy_run_child_maintenance_with_gate(service_sid, &gate,
            L"--roots-policy-test-crash-1177", g_config_handle,
            &candidate_created, &backup_created, TRUE)) {
        error = GetLastError(); goto done;
    }
    reset_roots_policy_inventory(after);
    if (!roots_policy_inventory(g_config_handle, service_sid, after)) {
        error = GetLastError(); goto done;
    }
    after_plan = plan_roots_policy_recovery(after);
    if (after_plan != RAYA_POLICY_PLAN_PROMOTION_REQUIRES_EXPLICIT_RECOVERY ||
        after[0].state != RAYA_POLICY_FILE_ABSENT ||
        after[1].generation != candidate_generation ||
        after[2].generation != active_generation) {
        error = ERROR_INVALID_DATA; goto done;
    }
    if (!close_roots_policy_inventory(after)) { error = GetLastError(); goto done; }
    wprintf(L"PASS 1177-shaped inventory is preserved for explicit recovery; no automatic promotion occurs\n");

    if (!roots_policy_run_child_maintenance_with_gate(service_sid, &gate,
            L"--roots-policy-promote-recovery", g_config_handle,
            &candidate_created, &backup_created, FALSE)) {
        error = GetLastError(); goto done;
    }
    reset_roots_policy_inventory(after);
    if (!roots_policy_inventory(g_config_handle, service_sid, after)) {
        error = GetLastError(); goto done;
    }
    after_plan = plan_roots_policy_recovery(after);
    if (after_plan != RAYA_POLICY_PLAN_KEEP_ACTIVE_WITH_BACKUP ||
        after[0].generation != candidate_generation ||
        after[1].state != RAYA_POLICY_FILE_ABSENT ||
        after[2].generation != active_generation) {
        error = ERROR_INVALID_DATA; goto done;
    }
    if (!close_roots_policy_inventory(after)) { error = GetLastError(); goto done; }
    wprintf(L"PASS separate explicit recovery command promotes the candidate without replacing an active file\n");

    if (!roots_policy_run_child_maintenance_with_gate(service_sid, &gate,
            L"--roots-policy-rollback", g_config_handle,
            &candidate_created, &backup_created, FALSE)) {
        error = GetLastError(); goto done;
    }
    reset_roots_policy_inventory(after);
    if (!roots_policy_inventory(g_config_handle, service_sid, after)) {
        error = GetLastError(); goto done;
    }
    after_plan = plan_roots_policy_recovery(after);
    if (after_plan != RAYA_POLICY_PLAN_KEEP_ACTIVE_CANDIDATE_PENDING ||
        after[0].generation != active_generation ||
        after[1].generation != candidate_generation ||
        after[2].state != RAYA_POLICY_FILE_ABSENT) {
        error = ERROR_INVALID_DATA; goto done;
    }
    if (!close_roots_policy_inventory(after)) { error = GetLastError(); goto done; }
    wprintf(L"PASS rollback command restores the original active generation after recovery promotion\n");

    if (!roots_policy_run_child_maintenance_with_gate(service_sid, &gate,
            L"--roots-policy-apply-candidate", g_config_handle,
            &candidate_created, &backup_created, FALSE)) {
        error = GetLastError(); goto done;
    }
    reset_roots_policy_inventory(after);
    if (!roots_policy_inventory(g_config_handle, service_sid, after)) {
        error = GetLastError(); goto done;
    }
    after_plan = plan_roots_policy_recovery(after);
    if (after_plan != RAYA_POLICY_PLAN_KEEP_ACTIVE_WITH_BACKUP ||
        after[0].generation != candidate_generation ||
        after[1].state != RAYA_POLICY_FILE_ABSENT ||
        after[2].generation != active_generation) {
        error = ERROR_INVALID_DATA; goto done;
    }
    if (!close_roots_policy_inventory(after)) { error = GetLastError(); goto done; }
    active_generation = candidate_generation;
    wprintf(L"PASS update command can be repeated after an explicit rollback\n");

    if (!roots_policy_run_child_maintenance_with_gate(service_sid, &gate,
            L"--roots-policy-discard-backup", g_config_handle,
            &candidate_created, &backup_created, FALSE)) {
        error = GetLastError(); goto done;
    }
    reset_roots_policy_inventory(after);
    if (!roots_policy_inventory(g_config_handle, service_sid, after)) {
        error = GetLastError(); goto done;
    }
    after_plan = plan_roots_policy_recovery(after);
    if (after_plan != RAYA_POLICY_PLAN_ACTIVE_ONLY ||
        after[0].generation != active_generation ||
        after[1].state != RAYA_POLICY_FILE_ABSENT ||
        after[2].state != RAYA_POLICY_FILE_ABSENT) {
        error = ERROR_INVALID_DATA; goto done;
    }
    if (!close_roots_policy_inventory(after)) { error = GetLastError(); goto done; }
    candidate_created = FALSE;
    backup_created = FALSE;
    wprintf(L"PASS explicit backup discard leaves a validated active-only policy\n");

    if (!roots_policy_inventory(g_config_handle, service_sid, cleaned)) {
        error = GetLastError(); goto done;
    }
    clean_plan = plan_roots_policy_recovery(cleaned);
    ok = clean_plan == RAYA_POLICY_PLAN_ACTIVE_ONLY &&
        cleaned[0].generation == active_generation &&
        cleaned[1].state == RAYA_POLICY_FILE_ABSENT &&
        cleaned[2].state == RAYA_POLICY_FILE_ABSENT &&
        !backup_created && update_service_ok && pending_service_ok;
    if (!ok && error == ERROR_SUCCESS)
        error = service_error != ERROR_SUCCESS ? service_error : ERROR_INVALID_DATA;

done:
    (void)close_roots_policy_inventory(before);
    (void)close_roots_policy_inventory(after);
    (void)close_roots_policy_inventory(cleaned);
    if (candidate != INVALID_HANDLE_VALUE) {
        FILE_DISPOSITION_INFO remove_candidate;
        remove_candidate.DeleteFile = TRUE;
        if (SetFileInformationByHandle(candidate, FileDispositionInfo,
                &remove_candidate, sizeof(remove_candidate)))
            candidate_created = FALSE;
        (void)raya_close_owned_handle_deferred(&candidate);
    }
    if (candidate_created && !backup_created && candidate == INVALID_HANDLE_VALUE &&
        g_config_handle != INVALID_HANDLE_VALUE && nt != NULL) {
        NTSTATUS native_status;
        ZeroMemory(&oa, sizeof(oa));
        InitializeObjectAttributes(&oa, &name,
            OBJ_CASE_INSENSITIVE | OBJ_DONT_REPARSE, g_config_handle, NULL);
        ZeroMemory(&iosb, sizeof(iosb));
        native_status = nt(&delete_handle,
            DELETE | FILE_READ_ATTRIBUTES | SYNCHRONIZE,
            &oa, &iosb, NULL, FILE_ATTRIBUTE_NORMAL, 0, FILE_OPEN,
            FILE_SYNCHRONOUS_IO_NONALERT | FILE_OPEN_REPARSE_POINT |
                FILE_NON_DIRECTORY_FILE, NULL, 0);
        if (native_status >= 0) {
            FILE_DISPOSITION_INFO remove_candidate;
            remove_candidate.DeleteFile = TRUE;
            if (SetFileInformationByHandle(delete_handle, FileDispositionInfo,
                    &remove_candidate, sizeof(remove_candidate)))
                candidate_created = FALSE;
            (void)raya_close_owned_handle_deferred(&delete_handle);
        }
    }
    if (delete_handle != INVALID_HANDLE_VALUE) (void)raya_close_owned_handle_deferred(&delete_handle);
    if (candidate_created && !backup_created && g_config_handle != INVALID_HANDLE_VALUE) {
        /* If disposition failed, leave the unexpected candidate for fail-closed inventory. */
        OutputDebugStringW(L"roots.policy candidate cleanup did not complete; manual inventory required.\n");
    }
    if (sd != NULL) LocalFree(sd);
    if (service_text != NULL) LocalFree(service_text);
    if (backup_created)
        OutputDebugStringW(L"roots.policy backup retained after incomplete transaction; manual inventory/recovery required.\\n");
    if (g_config_handle != INVALID_HANDLE_VALUE)
        (void)raya_close_owned_handle_deferred(&g_config_handle);
    if (g_programdata_handle != INVALID_HANDLE_VALUE)
        (void)raya_close_owned_handle_deferred(&g_programdata_handle);
    if (service_control != NULL) CloseServiceHandle(service_control);
    if (service != NULL) CloseServiceHandle(service);
    if (scm != NULL) CloseServiceHandle(scm);
    if (privilege_token != NULL) (void)raya_close_owned_handle_deferred(&privilege_token);
    if (gate != NULL && !release_roots_policy_gate(&gate) && error == ERROR_SUCCESS)
        error = GetLastError();
    if (service_sid != NULL) LocalFree(service_sid);
    if (error != ERROR_SUCCESS) {
        SetLastError(error);
        err(L"roots.policy candidate fixture test", error);
        ok = FALSE;
    }
    wprintf(L"ROOTS_POLICY_CANDIDATE_FIXTURE_TEST: %ls\n", ok ? L"PASS" : L"FAIL");
    return ok ? 0 : 1;
}

typedef enum RAYA_ROOTS_POLICY_MAINTENANCE_ACTION {
    RAYA_ROOTS_POLICY_APPLY_CANDIDATE = 1,
    RAYA_ROOTS_POLICY_ROLLBACK_BACKUP = 2,
    RAYA_ROOTS_POLICY_PROMOTE_RECOVERY = 3,
    RAYA_ROOTS_POLICY_DISCARD_BACKUP = 4,
    RAYA_ROOTS_POLICY_TEST_1177_CRASH = 5
} RAYA_ROOTS_POLICY_MAINTENANCE_ACTION;

static int roots_policy_maintenance_command_ex(
    RAYA_ROOTS_POLICY_MAINTENANCE_ACTION action, BOOL crash_after_action)
{
    HANDLE gate = NULL, scm = NULL, service = NULL;
    PSID service_sid = NULL;
    BOOL abandoned = FALSE, ok = FALSE;
    DWORD error = ERROR_SUCCESS, needed = 0;
    const wchar_t *failure_stage = L"initialize";
    SERVICE_STATUS_PROCESS status;
    RAYA_POLICY_FILE_INVENTORY before[3], after[3];
    uint64_t old_active_generation = 0, replacement_generation = 0;
    wchar_t active_path[MAX_PATH] = { 0 };
    wchar_t candidate_path[MAX_PATH] = { 0 };
    wchar_t backup_path[MAX_PATH] = { 0 };
    reset_roots_policy_inventory(before);
    reset_roots_policy_inventory(after);

    if (action < RAYA_ROOTS_POLICY_APPLY_CANDIDATE ||
        action > RAYA_ROOTS_POLICY_TEST_1177_CRASH ||
        (action == RAYA_ROOTS_POLICY_TEST_1177_CRASH && !crash_after_action)) {
        SetLastError(ERROR_INVALID_PARAMETER);
        return 2;
    }
    failure_stage = L"lookup service SID";
    if (!lookup_sid(SERVICE_ACCOUNT, &service_sid)) {
        error = GetLastError(); goto done;
    }
    failure_stage = L"acquire maintenance gate";
    if (!acquire_roots_policy_gate(service_sid, &gate, &abandoned)) {
        error = GetLastError(); goto done;
    }
    failure_stage = L"open SCM";
    scm = OpenSCManagerW(NULL, NULL, SC_MANAGER_CONNECT);
    if (scm == NULL) { error = GetLastError(); goto done; }
    failure_stage = L"open service";
    service = OpenServiceW(scm, SERVICE_NAME, SERVICE_QUERY_STATUS);
    if (service == NULL) { error = GetLastError(); goto done; }
    failure_stage = L"query service status";
    ZeroMemory(&status, sizeof(status));
    if (!QueryServiceStatusEx(service, SC_STATUS_PROCESS_INFO,
            (LPBYTE)&status, sizeof(status), &needed)) {
        error = GetLastError(); goto done;
    }
    if (status.dwCurrentState != SERVICE_STOPPED || status.dwProcessId != 0) {
        error = ERROR_SERVICE_NOT_ACTIVE; goto done;
    }
    failure_stage = L"open and pin config directories";
    if (!open_and_pin_programdata() ||
        !open_and_pin_config(g_programdata_handle, service_sid)) {
        error = GetLastError(); goto done;
    }
    failure_stage = L"build policy paths";
    if (!roots_policy_build_file_path(g_config_handle, L"roots.policy",
            active_path, ARRAYSIZE(active_path)) ||
        !roots_policy_build_file_path(g_config_handle, L"roots.policy.candidate",
            candidate_path, ARRAYSIZE(candidate_path)) ||
        !roots_policy_build_file_path(g_config_handle, L"roots.policy.backup",
            backup_path, ARRAYSIZE(backup_path))) {
        error = GetLastError(); goto done;
    }
    failure_stage = L"inventory policy files";
    if (!roots_policy_inventory(g_config_handle, service_sid, before)) {
        error = GetLastError(); goto done;
    }

    switch (action) {
    case RAYA_ROOTS_POLICY_APPLY_CANDIDATE:
        if (plan_roots_policy_recovery(before) != RAYA_POLICY_PLAN_KEEP_ACTIVE_CANDIDATE_PENDING ||
            before[1].generation <= before[0].generation ||
            before[2].state != RAYA_POLICY_FILE_ABSENT) {
            error = ERROR_INVALID_DATA; goto done;
        }
        old_active_generation = before[0].generation;
        replacement_generation = before[1].generation;
        break;
    case RAYA_ROOTS_POLICY_ROLLBACK_BACKUP:
        if (plan_roots_policy_recovery(before) != RAYA_POLICY_PLAN_KEEP_ACTIVE_WITH_BACKUP ||
            before[0].generation <= before[2].generation ||
            before[1].state != RAYA_POLICY_FILE_ABSENT) {
            error = ERROR_INVALID_DATA; goto done;
        }
        old_active_generation = before[2].generation;
        replacement_generation = before[0].generation;
        break;
    case RAYA_ROOTS_POLICY_PROMOTE_RECOVERY:
        if (plan_roots_policy_recovery(before) != RAYA_POLICY_PLAN_PROMOTION_REQUIRES_EXPLICIT_RECOVERY ||
            before[0].state != RAYA_POLICY_FILE_ABSENT ||
            before[1].generation <= before[2].generation) {
            error = ERROR_INVALID_DATA; goto done;
        }
        old_active_generation = before[2].generation;
        replacement_generation = before[1].generation;
        break;
    case RAYA_ROOTS_POLICY_DISCARD_BACKUP:
        if (plan_roots_policy_recovery(before) != RAYA_POLICY_PLAN_KEEP_ACTIVE_WITH_BACKUP ||
            before[0].generation <= before[2].generation ||
            before[1].state != RAYA_POLICY_FILE_ABSENT) {
            error = ERROR_INVALID_DATA; goto done;
        }
        old_active_generation = before[0].generation;
        replacement_generation = before[2].generation;
        break;
    case RAYA_ROOTS_POLICY_TEST_1177_CRASH:
        if (plan_roots_policy_recovery(before) != RAYA_POLICY_PLAN_KEEP_ACTIVE_CANDIDATE_PENDING ||
            before[1].generation <= before[0].generation ||
            before[2].state != RAYA_POLICY_FILE_ABSENT) {
            error = ERROR_INVALID_DATA; goto done;
        }
        old_active_generation = before[0].generation;
        replacement_generation = before[1].generation;
        break;
    default:
        error = ERROR_INVALID_PARAMETER; goto done;
    }
    if (!close_roots_policy_inventory(before)) {
        error = GetLastError(); goto done;
    }
    if (action == RAYA_ROOTS_POLICY_TEST_1177_CRASH) {
        if (!MoveFileExW(active_path, backup_path, MOVEFILE_WRITE_THROUGH)) {
            error = GetLastError(); goto inspect_failed_replace;
        }
        ExitProcess(0xE002u);
    }

    failure_stage = L"ReplaceFileW publish";
    if (action == RAYA_ROOTS_POLICY_APPLY_CANDIDATE) {
        if (!ReplaceFileW(active_path, candidate_path, backup_path, 0, NULL, NULL)) {
            error = GetLastError();
            goto inspect_failed_replace;
        }
    } else if (action == RAYA_ROOTS_POLICY_ROLLBACK_BACKUP) {
        if (!ReplaceFileW(active_path, backup_path, candidate_path, 0, NULL, NULL)) {
            error = GetLastError();
            goto inspect_failed_replace;
        }
    } else if (action == RAYA_ROOTS_POLICY_PROMOTE_RECOVERY) {
        /* This is an explicit operator action, never an automatic startup repair. */
        if (!MoveFileExW(candidate_path, active_path, MOVEFILE_WRITE_THROUGH)) {
            error = GetLastError();
            goto inspect_failed_replace;
        }
    } else {
        /* Discarding the rollback point is a separate, explicit operator action. */
        if (!DeleteFileW(backup_path)) {
            error = GetLastError();
            goto inspect_failed_replace;
        }
    }
    if (crash_after_action) ExitProcess(0xE001u);

    if (!roots_policy_inventory(g_config_handle, service_sid, after)) {
        error = GetLastError(); goto done;
    }
    if (action == RAYA_ROOTS_POLICY_ROLLBACK_BACKUP) {
        ok = plan_roots_policy_recovery(after) == RAYA_POLICY_PLAN_KEEP_ACTIVE_CANDIDATE_PENDING &&
            after[0].generation == old_active_generation &&
            after[1].generation == replacement_generation &&
            after[2].state == RAYA_POLICY_FILE_ABSENT;
    } else if (action == RAYA_ROOTS_POLICY_DISCARD_BACKUP) {
        ok = plan_roots_policy_recovery(after) == RAYA_POLICY_PLAN_ACTIVE_ONLY &&
            after[0].generation == old_active_generation &&
            after[1].state == RAYA_POLICY_FILE_ABSENT &&
            after[2].state == RAYA_POLICY_FILE_ABSENT;
    } else {
        ok = plan_roots_policy_recovery(after) == RAYA_POLICY_PLAN_KEEP_ACTIVE_WITH_BACKUP &&
            after[0].generation == replacement_generation &&
            after[1].state == RAYA_POLICY_FILE_ABSENT &&
            after[2].generation == old_active_generation;
    }
    if (!ok) { error = ERROR_INVALID_DATA; goto done; }
    if (!close_roots_policy_inventory(after)) {
        error = GetLastError(); ok = FALSE; goto done;
    }
    if (action == RAYA_ROOTS_POLICY_APPLY_CANDIDATE)
        wprintf(L"ROOTS_POLICY_UPDATE_TRANSACTION_PASS generation=%016llx backup=%016llx abandoned=%u\n",
            (unsigned long long)replacement_generation,
            (unsigned long long)old_active_generation, abandoned ? 1u : 0u);
    else if (action == RAYA_ROOTS_POLICY_ROLLBACK_BACKUP)
        wprintf(L"ROOTS_POLICY_ROLLBACK_TRANSACTION_PASS generation=%016llx candidate=%016llx abandoned=%u\n",
            (unsigned long long)old_active_generation,
            (unsigned long long)replacement_generation, abandoned ? 1u : 0u);
    else if (action == RAYA_ROOTS_POLICY_PROMOTE_RECOVERY)
        wprintf(L"ROOTS_POLICY_EXPLICIT_RECOVERY_PROMOTION_PASS generation=%016llx backup=%016llx abandoned=%u\n",
            (unsigned long long)replacement_generation,
            (unsigned long long)old_active_generation, abandoned ? 1u : 0u);
    else
        wprintf(L"ROOTS_POLICY_DISCARD_BACKUP_PASS active=%016llx discarded=%016llx abandoned=%u\n",
            (unsigned long long)old_active_generation,
            (unsigned long long)replacement_generation, abandoned ? 1u : 0u);
    goto done;

inspect_failed_replace:
    {
        DWORD replace_error = error;
        if (roots_policy_inventory(g_config_handle, service_sid, after)) {
            wprintf(L"ROOTS_POLICY_REPLACE_FAILED win32=%lu inventoryPlan=%u\n",
                replace_error, (unsigned)plan_roots_policy_recovery(after));
            (void)close_roots_policy_inventory(after);
        }
        error = replace_error;
    }

done:
    if (error != ERROR_SUCCESS)
        wprintf(L"ROOTS_POLICY_MAINTENANCE_STAGE stage=%ls win32=%lu\\n",
            failure_stage, error);
    (void)close_roots_policy_inventory(before);
    (void)close_roots_policy_inventory(after);
    if (gate != NULL && gate != INVALID_HANDLE_VALUE) {
        if (!ReleaseMutex(gate) && error == ERROR_SUCCESS) error = GetLastError();
        if (!raya_close_owned_handle_deferred(&gate) && error == ERROR_SUCCESS) error = GetLastError();
    }
    if (service != NULL) CloseServiceHandle(service);
    if (scm != NULL) CloseServiceHandle(scm);
    if (g_config_handle != INVALID_HANDLE_VALUE)
        (void)raya_close_owned_handle_deferred(&g_config_handle);
    if (g_programdata_handle != INVALID_HANDLE_VALUE)
        (void)raya_close_owned_handle_deferred(&g_programdata_handle);
    if (service_sid != NULL) LocalFree(service_sid);
    if (error != ERROR_SUCCESS) {
        wprintf(L"ROOTS_POLICY_MAINTENANCE_FAILED win32=%lu\n", error);
        SetLastError(error);
        return 1;
    }
    return ok ? 0 : 1;
}

static int roots_policy_maintenance_command(RAYA_ROOTS_POLICY_MAINTENANCE_ACTION action)
{
    if (action < RAYA_ROOTS_POLICY_APPLY_CANDIDATE ||
        action > RAYA_ROOTS_POLICY_DISCARD_BACKUP) {
        SetLastError(ERROR_INVALID_PARAMETER);
        return 2;
    }
    return roots_policy_maintenance_command_ex(action, FALSE);
}

static BOOL read_roots_from_config(
    HANDLE config, HANDLE programdata, PSID service_sid, PSID client_sid,
    RAYA_ROOT_HANDLE_CONFIG *root_configs,
    char root_ids[][RAYA_MAX_ROOT_ID_BYTES + 1u],
    HANDLE *opened_roots, size_t *root_count, ULONGLONG *generation)
{
    HANDLE file = INVALID_HANDLE_VALUE;
    FILE_STANDARD_INFO standard;
    char buffer[RAYA_ROOTS_POLICY_MAX_BYTES + 1u];
    RAYA_ROOTS_POLICY_RECORD records[RAYA_ROOT_REGISTRY_MAX_ROOTS];
    DWORD bytes_read = 0;
    LARGE_INTEGER file_offset;
    size_t count = 0;
    ULONGLONG parsed_generation = 0;
    BOOL ok = FALSE;

    if (root_count != NULL) *root_count = 0;
    if (generation != NULL) *generation = 0;
    if (config == INVALID_HANDLE_VALUE || programdata == INVALID_HANDLE_VALUE ||
        service_sid == NULL || client_sid == NULL || root_configs == NULL ||
        root_ids == NULL || opened_roots == NULL || root_count == NULL ||
        generation == NULL) {
        SetLastError(ERROR_INVALID_PARAMETER);
        return FALSE;
    }

    {
        RAYA_POLICY_FILE_INVENTORY inventory[3];
        RAYA_POLICY_RECOVERY_PLAN plan;
        if (!roots_policy_inventory(config, service_sid, inventory))
            return FALSE;
        plan = plan_roots_policy_recovery(inventory);
        if (plan != RAYA_POLICY_PLAN_ACTIVE_ONLY &&
            plan != RAYA_POLICY_PLAN_KEEP_ACTIVE_CANDIDATE_PENDING &&
            plan != RAYA_POLICY_PLAN_KEEP_ACTIVE_WITH_BACKUP) {
            for (size_t i = 0; i < 3u; ++i) {
                if (inventory[i].file != INVALID_HANDLE_VALUE)
                    (void)raya_close_owned_handle_deferred(&inventory[i].file);
            }
            SetLastError(ERROR_INVALID_DATA);
            return FALSE;
        }
        file = inventory[0].file;
        inventory[0].file = INVALID_HANDLE_VALUE;
        for (size_t i = 1; i < 3u; ++i) {
            if (inventory[i].file != INVALID_HANDLE_VALUE)
                (void)raya_close_owned_handle_deferred(&inventory[i].file);
        }
    }
    if (file == INVALID_HANDLE_VALUE) {
        SetLastError(ERROR_INVALID_DATA);
        return FALSE;
    }
    file_offset.QuadPart = 0;
    if (!SetFilePointerEx(file, file_offset, NULL, FILE_BEGIN))
        goto done;
    if (!validate_regular_file(file, &standard) ||
        !validate_policy_file_security(file, service_sid) ||
        standard.EndOfFile.QuadPart <= 0 ||
        standard.EndOfFile.QuadPart > (LONGLONG)RAYA_ROOTS_POLICY_MAX_BYTES ||
        !ReadFile(file, buffer, (DWORD)standard.EndOfFile.QuadPart,
            &bytes_read, NULL) ||
        bytes_read != (DWORD)standard.EndOfFile.QuadPart)
        goto done;
    buffer[bytes_read] = '\0';
    if (!parse_roots_policy_text(buffer, bytes_read, records, &count,
            &parsed_generation))
        goto done;

    for (size_t i = 0; i < count; ++i) {
        HANDLE root;
        FILE_ID_INFO actual_identity;
        root = open_relative_directory(programdata, records[i].leaf,
            FILE_LIST_DIRECTORY | FILE_TRAVERSE | FILE_ADD_FILE |
                FILE_ADD_SUBDIRECTORY | READ_CONTROL,
            FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE);
        if (root == INVALID_HANDLE_VALUE) goto done;
        if (!roots_is_supported_ntfs_volume(root)) {
            DWORD error = GetLastError();
            (void)raya_close_owned_handle_deferred(&root);
            SetLastError(error);
            goto done;
        }
        if (!GetFileInformationByHandleEx(root, FileIdInfo,
                &actual_identity, sizeof(actual_identity))) {
            DWORD error = GetLastError();
            (void)raya_close_owned_handle_deferred(&root);
            SetLastError(error);
            goto done;
        }
        if (!roots_identity_matches(&records[i].expected_identity,
                &actual_identity)) {
            (void)raya_close_owned_handle_deferred(&root);
            SetLastError(ERROR_ACCESS_DENIED);
            goto done;
        }
        if (!validate_root_dacl(root, service_sid, client_sid)) {
            DWORD error = GetLastError();
            (void)raya_close_owned_handle_deferred(&root);
            SetLastError(error == ERROR_SUCCESS ? ERROR_ACCESS_DENIED : error);
            goto done;
        }
        memcpy(root_ids[i], records[i].root_id,
            strlen(records[i].root_id) + 1u);
        root_configs[i].root_id = root_ids[i];
        root_configs[i].root_handle = root;
        opened_roots[i] = root;
    }

    *root_count = count;
    *generation = parsed_generation;
    ok = TRUE;

done:
    {
        DWORD error = ok ? ERROR_SUCCESS : GetLastError();
        if (file != INVALID_HANDLE_VALUE) (void)raya_close_owned_handle_deferred(&file);
        if (!ok) {
            for (size_t i = 0; i < count; ++i) {
                if (opened_roots[i] != NULL &&
                    opened_roots[i] != INVALID_HANDLE_VALUE) {
                    (void)raya_close_owned_handle_deferred(&opened_roots[i]);
                    opened_roots[i] = INVALID_HANDLE_VALUE;
                }
            }
            SetLastError(error == ERROR_SUCCESS ? ERROR_INVALID_DATA : error);
        }
    }
    return ok;
}
/*
 * Copy the admitted workspace object into a random, service-private file.
 * FileLinkInformation does not require specific access on its source handle,
 * so the workspace file's link count is only an admission check. The bytes
 * actually returned to the client are read from this private single-link
 * snapshot, created relative to the independently pinned config directory.
 */
static BOOL read_from_private_snapshot(HANDLE config, PSID service_sid,
                                       const BYTE *source, DWORD length,
                                       BYTE *output)
{
    HMODULE ntdll = GetModuleHandleW(L"ntdll.dll");
    NtCreateFileFn nt = ntdll ? (NtCreateFileFn)GetProcAddress(ntdll, "NtCreateFile") : NULL;
    GUID id;
    wchar_t guid[40], leaf[64], sddl[512];
    UNICODE_STRING name;
    OBJECT_ATTRIBUTES oa;
    IO_STATUS_BLOCK iosb;
    HANDLE snapshot = INVALID_HANDLE_VALUE;
    PSECURITY_DESCRIPTOR sd = NULL;
    LPWSTR service_text = NULL;
    FILE_STANDARD_INFO standard;
    LARGE_INTEGER zero;
    DWORD written = 0, read = 0;
    BOOL ok = FALSE, delete_marked = FALSE;
    if (!nt || config == INVALID_HANDLE_VALUE || !service_sid || length > MAX_PAYLOAD ||
        FAILED(CoCreateGuid(&id)) || StringFromGUID2(&id, guid, ARRAYSIZE(guid)) == 0 ||
        !ConvertSidToStringSidW(service_sid, &service_text))
        goto done;
    if (_snwprintf_s(leaf, ARRAYSIZE(leaf), _TRUNCATE, L"snapshot-%ls.tmp", guid) < 0 ||
        _snwprintf_s(sddl, ARRAYSIZE(sddl), _TRUNCATE,
            L"O:%lsD:P(A;OICI;FA;;;SY)(A;OICI;FA;;;%ls)(A;OICI;FA;;;BA)",
            service_text, service_text) < 0 ||
        !ConvertStringSecurityDescriptorToSecurityDescriptorW(
            sddl, SDDL_REVISION_1, &sd, NULL))
        goto done;
    name.Buffer = leaf;
    name.Length = (USHORT)(wcslen(leaf) * sizeof(wchar_t));
    name.MaximumLength = name.Length;
    InitializeObjectAttributes(&oa, &name, OBJ_CASE_INSENSITIVE | OBJ_DONT_REPARSE,
                               config, sd);
    NTSTATUS status = nt(&snapshot,
        FILE_READ_DATA | FILE_WRITE_DATA | DELETE | FILE_READ_ATTRIBUTES |
        READ_CONTROL | SYNCHRONIZE,
        &oa, &iosb, NULL, FILE_ATTRIBUTE_NORMAL, 0, FILE_CREATE,
        FILE_SYNCHRONOUS_IO_NONALERT | FILE_OPEN_REPARSE_POINT |
        FILE_NON_DIRECTORY_FILE, NULL, 0);
    if (status < 0) {
        SetLastError(ERROR_ACCESS_DENIED);
        goto done;
    }
    if (!WriteFile(snapshot, source, length, &written, NULL) || written != length ||
        !FlushFileBuffers(snapshot) ||
        !GetFileInformationByHandleEx(snapshot, FileStandardInfo, &standard, sizeof(standard)) ||
        !validate_regular_file(snapshot, &standard) ||
        !validate_policy_file_security(snapshot, service_sid))
        goto done;
    zero.QuadPart = 0;
    if (!SetFilePointerEx(snapshot, zero, NULL, FILE_BEGIN) ||
        !ReadFile(snapshot, output, length, &read, NULL) || read != length)
        goto done;
    ok = TRUE;
done:
    if (snapshot != INVALID_HANDLE_VALUE) {
        FILE_DISPOSITION_INFO disposition;
        disposition.DeleteFile = TRUE;
        delete_marked = SetFileInformationByHandle(snapshot, FileDispositionInfo,
                                                     &disposition, sizeof(disposition));
        (void)raya_close_owned_handle_deferred(&snapshot);
        if (!delete_marked) ok = FALSE;
    }
    if (sd) LocalFree(sd);
    if (service_text) LocalFree(service_text);
    return ok;
}

#ifndef RAYA_BROKER_TEST_REQUEST_CONTEXT_STOP_DELAY_MS
#define RAYA_BROKER_TEST_REQUEST_CONTEXT_STOP_DELAY_MS 0
#endif
#if RAYA_BROKER_TEST_REQUEST_CONTEXT_STOP_DELAY_MS > 0
#define RAYA_CONTEXT_TEST_READY_EVENT L"Global\\RayaBrokerRequestContextReadyV2"
#define RAYA_CONTEXT_TEST_DONE_EVENT L"Global\\RayaBrokerRequestContextDoneV2"
#define RAYA_CONTEXT_TEST_STOP_EVENT L"Global\\RayaBrokerRequestContextStopObservedV2"
static BOOL request_context_test_stop_matches(const raya_request *request)
{
    const wchar_t *path;
    if (request == NULL) return FALSE;
    path = request->relative_path;
    if (wcsncmp(path, L"disconnect-context-read_tail-", 29u) == 0)
        return request->operation == RAYA_OPERATION_READ_FILE_TAIL;
    if (wcsncmp(path, L"disconnect-context-get_file_info-", 33u) == 0)
        return request->operation == RAYA_OPERATION_GET_FILE_INFO;
    if (request->operation == RAYA_OPERATION_LIST_DIRECTORY)
        return TRUE;
    if (wcsncmp(path, L"disconnect-context-read_multiple_files-", 39u) == 0)
        return request->operation == RAYA_OPERATION_READ_FILE;
    if (wcsncmp(path, L"disconnect-context-create_snapshot-", 35u) == 0)
        return request->operation == RAYA_OPERATION_CREATE_READ_SNAPSHOT;
    return FALSE;
}
static BOOL request_context_test_stop_wait(const raya_request *request)
{
    HANDLE ready;
    DWORD wait_result;
    if (!request_context_test_stop_matches(request)) return TRUE;
    ready = OpenEventW(EVENT_MODIFY_STATE, FALSE, RAYA_CONTEXT_TEST_READY_EVENT);
    if (ready == NULL) return TRUE;
    (void)SetEvent(ready);
    (void)raya_close_owned_handle_deferred(&ready);
    if (g_stop_event == NULL) {
        Sleep(RAYA_BROKER_TEST_REQUEST_CONTEXT_STOP_DELAY_MS);
        return TRUE;
    }
    wait_result = WaitForSingleObject(g_stop_event, RAYA_BROKER_TEST_REQUEST_CONTEXT_STOP_DELAY_MS);
    if (wait_result == WAIT_OBJECT_0) {
        HANDLE observed = OpenEventW(EVENT_MODIFY_STATE, FALSE,
            RAYA_CONTEXT_TEST_STOP_EVENT);
        if (observed != NULL) {
            (void)SetEvent(observed);
            (void)raya_close_owned_handle_deferred(&observed);
        }
        return FALSE;
    }
    if (wait_result != WAIT_TIMEOUT) return FALSE;
    return TRUE;
}
static void request_context_test_stop_done(const raya_request *request)
{
    HANDLE done;
    if (!request_context_test_stop_matches(request)) return;
    done = OpenEventW(EVENT_MODIFY_STATE, FALSE, RAYA_CONTEXT_TEST_DONE_EVENT);
    if (done != NULL) { (void)SetEvent(done); (void)raya_close_owned_handle_deferred(&done); }
}
static int client_request_context_stop_event_watcher(void)
{
    SECURITY_ATTRIBUTES attributes;
    PSECURITY_DESCRIPTOR descriptor = NULL;
    HANDLE ready = NULL, done = NULL, stop_observed = NULL;
    int result = 2;
    if (!ConvertStringSecurityDescriptorToSecurityDescriptorW(
            L"D:P(A;;GA;;;SY)(A;;GA;;;AU)", SDDL_REVISION_1, &descriptor, NULL)) goto cleanup;
    attributes.nLength = sizeof(attributes);
    attributes.lpSecurityDescriptor = descriptor;
    attributes.bInheritHandle = FALSE;
    ready = CreateEventW(&attributes, TRUE, FALSE, RAYA_CONTEXT_TEST_READY_EVENT);
    done = CreateEventW(&attributes, TRUE, FALSE, RAYA_CONTEXT_TEST_DONE_EVENT);
    stop_observed = CreateEventW(&attributes, TRUE, FALSE, RAYA_CONTEXT_TEST_STOP_EVENT);
    if (ready == NULL || done == NULL || stop_observed == NULL ||
            !ResetEvent(ready) || !ResetEvent(done) || !ResetEvent(stop_observed)) goto cleanup;
    wprintf(L"REQUEST_CONTEXT_TEST_EVENTS_READY%c", (wchar_t)10); fflush(stdout);
    if (WaitForSingleObject(ready, 15000) != WAIT_OBJECT_0) goto cleanup;
    wprintf(L"REQUEST_CONTEXT_STOP_READY%c", (wchar_t)10); fflush(stdout);
    if (WaitForSingleObject(done, 15000) != WAIT_OBJECT_0) goto cleanup;
    wprintf(L"REQUEST_CONTEXT_STOP_DONE%c", (wchar_t)10); fflush(stdout);
    wprintf(L"%ls%c", WaitForSingleObject(stop_observed, 0) == WAIT_OBJECT_0
        ? L"REQUEST_CONTEXT_STOP_EVENT_OBSERVED"
        : L"REQUEST_CONTEXT_STOP_EVENT_TIMEOUT", (wchar_t)10); fflush(stdout);
    result = 0;
cleanup:
    if (ready != NULL) (void)raya_close_owned_handle_deferred(&ready);
    if (done != NULL) (void)raya_close_owned_handle_deferred(&done);
    if (stop_observed != NULL) (void)raya_close_owned_handle_deferred(&stop_observed);
    if (descriptor != NULL) LocalFree(descriptor);
    return result;
}
#else
static BOOL request_context_test_stop_wait(const raya_request *request) { (void)request; return TRUE; }
static void request_context_test_stop_done(const raya_request *request) { (void)request; }
#endif
static BOOL close_request_context_owner(RAYA_REQUEST_CONTEXT *context)
{
    if (context == NULL) return TRUE;
    if (context->active && !raya_request_context_close(context)) {
        DWORD error = GetLastError();
        if (!raya_request_context_defer_close(context))
            error = GetLastError();
        SetLastError(error);
        return FALSE;
    }
    free(context);
    return TRUE;
}
static BOOL read_payload_from_registry(const raya_request *request, BYTE *data, DWORD *length)
{
    RAYA_REQUEST_CONTEXT *context = NULL;
    BYTE *source = NULL;
    DWORD bytes_read = 0;
    SIZE_T requested = 0;
    BOOL context_started = FALSE, ok = FALSE, stop_requested = FALSE;
    if (request == NULL || data == NULL || length == NULL ||
        (request->operation != RAYA_OPERATION_READ_FILE &&
         request->operation != RAYA_OPERATION_READ_FILE_CHUNK &&
         request->operation != RAYA_OPERATION_READ_FILE_TAIL)) {
        SetLastError(ERROR_INVALID_PARAMETER);
        return FALSE;
    }
    context = (RAYA_REQUEST_CONTEXT *)calloc(1, sizeof(*context));
    if (context == NULL) { SetLastError(ERROR_OUTOFMEMORY); return FALSE; }
    if (!raya_request_context_begin(&g_root_registry, request,
            request->operation == RAYA_OPERATION_READ_FILE ? MAX_PAYLOAD : (ULONGLONG)-1,
            context))
        { (void)close_request_context_owner(context); return FALSE; }
    context_started = TRUE;
    requested = request->operation == RAYA_OPERATION_READ_FILE
        ? (SIZE_T)context->file_size : (SIZE_T)context->length;
    const DWORD envelope_bytes =
        (request->operation == RAYA_OPERATION_READ_FILE_CHUNK ||
         request->operation == RAYA_OPERATION_READ_FILE_TAIL) ? 16u : 0u;
    if (requested > MAX_PAYLOAD - envelope_bytes) {
        SetLastError(ERROR_FILE_TOO_LARGE);
        goto done;
    }
    source = (BYTE *)HeapAlloc(GetProcessHeap(), 0, requested != 0 ? requested : 1u);
    if (source == NULL ||
        !raya_request_context_read(context, source, requested, &bytes_read) ||
        (SIZE_T)bytes_read != requested ||
        !read_from_private_snapshot(g_config_handle, g_service_sid, source, bytes_read,
            data + envelope_bytes))
        goto done;
    if (envelope_bytes != 0) {
        /* Read response v1: total file size:u64 LE, actual byte offset:u64 LE, bytes. */
        ULONGLONG total_size = context->file_size;
        ULONGLONG returned_offset = request->operation == RAYA_OPERATION_READ_FILE_CHUNK
            ? request->offset : context->file_size - bytes_read;
        for (unsigned i = 0; i < 8u; ++i) {
            data[i] = (BYTE)(total_size >> (i * 8u));
            data[8u + i] = (BYTE)(returned_offset >> (i * 8u));
        }
        *length = bytes_read + envelope_bytes;
    } else {
        *length = bytes_read;
    }
    ok = TRUE;
done:
    if (source != NULL) HeapFree(GetProcessHeap(), 0, source);
    stop_requested = !request_context_test_stop_wait(request);
    if (context_started && !close_request_context_owner(context)) ok = FALSE;
    if (stop_requested) { SetLastError(ERROR_OPERATION_ABORTED); ok = FALSE; }
    request_context_test_stop_done(request);
    return ok;
}
static BOOL get_file_info_payload_from_registry(const raya_request *request, BYTE *data, DWORD *length)
{
    RAYA_REQUEST_CONTEXT *context = NULL;
    RAYA_FILE_INFO info;
    BOOL context_started = FALSE, ok = FALSE, stop_requested = FALSE;
    DWORD flags = 0;
    if (request == NULL || data == NULL || length == NULL ||
        request->operation != RAYA_OPERATION_GET_FILE_INFO) {
        SetLastError(ERROR_INVALID_PARAMETER);
        return FALSE;
    }
    context = (RAYA_REQUEST_CONTEXT *)calloc(1, sizeof(*context));
    if (context == NULL) { SetLastError(ERROR_OUTOFMEMORY); return FALSE; }
    if (!raya_request_context_begin(&g_root_registry, request, (ULONGLONG)-1, context))
        { (void)close_request_context_owner(context); return FALSE; }
    context_started = TRUE;
    if (!raya_request_context_get_file_info(context, &info))
        goto done;
    /* Wire v1: size:u64, links:u64, attributes:u32, three FILETIMEs, flags:u32. */
    memcpy(data, &info.size, sizeof(info.size));
    memcpy(data + 8u, &info.link_count, sizeof(info.link_count));
    memcpy(data + 16u, &info.attributes, sizeof(info.attributes));
    memcpy(data + 20u, &info.creation_time, sizeof(info.creation_time));
    memcpy(data + 28u, &info.last_access_time, sizeof(info.last_access_time));
    memcpy(data + 36u, &info.last_write_time, sizeof(info.last_write_time));
    if (info.directory) flags |= 1u;
    if (info.reparse_point) flags |= 2u;
    if (info.delete_pending) flags |= 4u;
    memcpy(data + 44u, &flags, sizeof(flags));
    *length = 48u;
    ok = TRUE;
done:
    stop_requested = !request_context_test_stop_wait(request);
    if (context_started && !close_request_context_owner(context)) ok = FALSE;
    if (stop_requested) { SetLastError(ERROR_OPERATION_ABORTED); ok = FALSE; }
    request_context_test_stop_done(request);
    return ok;
}

static void batch_write_u16(BYTE *p, uint16_t value);
static void batch_write_u32(BYTE *p, uint32_t value);
static void write_u64_le(BYTE *buffer, ULONGLONG value);

static BOOL list_directory_payload_from_registry(
    const raya_request *request, BYTE *data, DWORD *length)
{
    RAYA_REQUEST_CONTEXT *context = NULL;
    DWORD count = 0;
    DWORD cursor = 8u;
    BOOL context_started = FALSE, ok = FALSE, truncated = FALSE, stop_requested = FALSE;
    BOOL restart = TRUE;
    if (request == NULL || data == NULL || length == NULL ||
        request->operation != RAYA_OPERATION_LIST_DIRECTORY ||
        request->length == 0 || request->length > 2000u) {
        SetLastError(ERROR_INVALID_PARAMETER);
        return FALSE;
    }
    context = (RAYA_REQUEST_CONTEXT *)calloc(1, sizeof(*context));
    if (context == NULL) { SetLastError(ERROR_OUTOFMEMORY); return FALSE; }
    if (!raya_request_context_begin(&g_root_registry, request,
            (ULONGLONG)-1, context)) { (void)close_request_context_owner(context); return FALSE; }
    context_started = TRUE;
    batch_write_u16(data, 1u);
    batch_write_u16(data + 2u, 0u);
    batch_write_u32(data + 4u, 0u);
    for (DWORD page_index = 0; page_index < 2001u; ++page_index) {
        RAYA_DIRECTORY_PAGE page;
        ZeroMemory(&page, sizeof(page));
        if (!raya_enumerate_directory_page(context->directory_handle,
                1024u, restart, &page)) {
            raya_free_directory_page(&page);
            goto done;
        }
        size_t page_count = page.count;
        restart = FALSE;
        for (size_t i = 0; i < page.count; ++i) {
            RAYA_DIRECTORY_ENTRY *entry = &page.entries[i];
            size_t chars;
            if (wcscmp(entry->name, L".") == 0 || wcscmp(entry->name, L"..") == 0)
                continue;
            chars = wcslen(entry->name);
            DWORD record_bytes;
            if (count >= request->length) {
                truncated = TRUE;
                break;
            }
            if (chars == 0 || chars > 255u) {
                raya_free_directory_page(&page);
                SetLastError(ERROR_INVALID_DATA);
                goto done;
            }
            record_bytes = 38u + (DWORD)(chars * sizeof(wchar_t));
            if (record_bytes > MAX_PAYLOAD - cursor) {
                truncated = TRUE;
                break;
            }
            batch_write_u16(data + cursor, (uint16_t)chars);
            batch_write_u32(data + cursor + 2u, entry->attributes);
            write_u64_le(data + cursor + 6u, entry->size);
            write_u64_le(data + cursor + 14u, (ULONGLONG)entry->creation_time);
            write_u64_le(data + cursor + 22u, (ULONGLONG)entry->last_access_time);
            write_u64_le(data + cursor + 30u, (ULONGLONG)entry->last_write_time);
            for (size_t j = 0; j < chars; ++j) {
                uint16_t ch = (uint16_t)entry->name[j];
                data[cursor + 38u + (j * 2u)] = (BYTE)ch;
                data[cursor + 39u + (j * 2u)] = (BYTE)(ch >> 8);
            }
            cursor += record_bytes;
            count++;
        }
        {
            BOOL page_done = page.done;
            raya_free_directory_page(&page);
            if (truncated) break;
            if (page_done) break;
            if (page_count == 0) {
                SetLastError(ERROR_INVALID_DATA);
                goto done;
            }
        }
        if (count >= request->length) {
            truncated = TRUE;
            break;
        }

    }
    batch_write_u16(data + 2u, truncated ? 1u : 0u);
    batch_write_u32(data + 4u, count);
    *length = cursor;
    ok = TRUE;
done:
    stop_requested = !request_context_test_stop_wait(request);
    if (context_started && !close_request_context_owner(context)) ok = FALSE;
    if (stop_requested) { SetLastError(ERROR_OPERATION_ABORTED); ok = FALSE; }
    request_context_test_stop_done(request);
    return ok;
}
typedef BOOL (WINAPI *RayaGetNamedPipeClientProcessIdFn)(HANDLE, PULONG);

static BOOL query_token_identity(
    HANDLE token,
    PSID *sid_out,
    DWORD *session_out)
{
    TOKEN_USER *user = NULL;
    DWORD bytes = 0;
    BOOL ok = FALSE;

    *sid_out = NULL;
    (void)GetTokenInformation(token, TokenUser, NULL, 0, &bytes);
    if (GetLastError() != ERROR_INSUFFICIENT_BUFFER || bytes == 0)
        return FALSE;
    user = (TOKEN_USER *)HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, bytes);
    if (user == NULL)
        return FALSE;
    if (!GetTokenInformation(token, TokenUser, user, bytes, &bytes))
        goto done;
    *sid_out = HeapAlloc(GetProcessHeap(), 0, GetLengthSid(user->User.Sid));
    if (*sid_out == NULL ||
        !CopySid(GetLengthSid(user->User.Sid), *sid_out, user->User.Sid))
        goto done;
#ifdef RAYA_BROKER_TEST_TOKEN_QUERY_FAILURE
    if (g_test_fail_token_session_query) {
        SetLastError(ERROR_ACCESS_DENIED);
        goto done;
    }
#endif
    bytes = sizeof(*session_out);
    if (!GetTokenInformation(token, TokenSessionId, session_out, bytes, &bytes))
        goto done;
    ok = TRUE;

done:
    if (!ok && *sid_out != NULL) {
        HeapFree(GetProcessHeap(), 0, *sid_out);
        *sid_out = NULL;
    }
    if (user != NULL)
        HeapFree(GetProcessHeap(), 0, user);
    return ok;
}

static BOOL authenticate_client(
    HANDLE pipe,
    PSID expected,
    DWORD *authenticated_session)
{
    HMODULE kernel32 = GetModuleHandleW(L"kernel32.dll");
    RayaGetNamedPipeClientProcessIdFn get_client_pid =
        kernel32 ? (RayaGetNamedPipeClientProcessIdFn)
            GetProcAddress(kernel32, "GetNamedPipeClientProcessId") : NULL;
    HANDLE impersonated_token = NULL;
    PSID pipe_sid = NULL;
    DWORD pipe_session = 0;
    ULONG peer_pid = 0;
    BOOL impersonating = FALSE;
    BOOL ok = FALSE;

    /* Require an OS-reported local pipe peer PID, but do not open its process
       or depend on cross-process access to derive the security identity. */
    if (expected == NULL || !IsValidSid(expected) ||
        get_client_pid == NULL || !get_client_pid(pipe, &peer_pid) ||
        peer_pid == 0)
        goto done;

    /* The impersonated pipe token is authoritative for SID and session. */
    if (!ImpersonateNamedPipeClient(pipe))
        goto done;
    impersonating = TRUE;
    if (!OpenThreadToken(GetCurrentThread(), TOKEN_QUERY, TRUE,
            &impersonated_token))
        goto done;
    if (!query_token_identity(impersonated_token, &pipe_sid, &pipe_session))
        goto done;

    ok = EqualSid(pipe_sid, expected);
    if (ok && authenticated_session != NULL)
        *authenticated_session = pipe_session;
done:
    if (impersonating && !RevertToSelf()) {
        /* Never reuse a worker thread if impersonation cannot be reverted. */
        TerminateProcess(GetCurrentProcess(), ERROR_CANNOT_IMPERSONATE);
        ExitProcess(ERROR_CANNOT_IMPERSONATE);
    }
    if (pipe_sid != NULL)
        HeapFree(GetProcessHeap(), 0, pipe_sid);
    if (impersonated_token != NULL)
        (void)raya_close_owned_handle_deferred(&impersonated_token);
    if (!ok)
        SetLastError(ERROR_ACCESS_DENIED);
    return ok;
}
#define IO_CANCEL_DRAIN_MS 5000

/*
 * A pending OVERLAPPED and its event/buffer/pipe HANDLE remain owned by the
 * caller until completion is observed. If the kernel does not signal within
 * the bounded drain interval, terminate this disposable service process:
 * process teardown is the final ownership boundary and we never free a live
 * OVERLAPPED or close its event/pipe while the I/O may still reference them.
 */
static BOOL cancel_and_drain_io(HANDLE pipe, OVERLAPPED *ov, DWORD *transferred)
{
    DWORD wr;
    (void)CancelIoEx(pipe, ov); /* ERROR_NOT_FOUND is a completion race; still drain. */
    wr = WaitForSingleObject(ov->hEvent, IO_CANCEL_DRAIN_MS);
    if (wr != WAIT_OBJECT_0) {
        DWORD e = (wr == WAIT_TIMEOUT) ? ERROR_TIMEOUT : GetLastError();
        err(L"overlapped I/O failed to drain; terminating isolated broker", e);
        (void)TerminateProcess(GetCurrentProcess(), e ? e : ERROR_OPERATION_ABORTED);
        ExitProcess(e ? e : ERROR_OPERATION_ABORTED);
    }
    return GetOverlappedResult(pipe, ov, transferred, FALSE);
}

static BOOL wait_io(HANDLE pipe,OVERLAPPED *ov,DWORD timeout,DWORD *transferred){
    HANDLE waits[2];DWORD count=0,wr;
    if(g_stop_event)waits[count++]=g_stop_event;
    waits[count++]=ov->hEvent;
    wr=WaitForMultipleObjects(count,waits,FALSE,timeout);
    if((g_stop_event&&wr==WAIT_OBJECT_0)||wr==WAIT_TIMEOUT){
        BOOL completed = cancel_and_drain_io(pipe,ov,transferred);
        if (completed) return TRUE; /* Completion won the cancellation race. */
        SetLastError(wr==WAIT_TIMEOUT?ERROR_TIMEOUT:ERROR_OPERATION_ABORTED);
        return FALSE;
    }
    if(wr!=WAIT_OBJECT_0+(g_stop_event?1:0)){
        DWORD wait_error = GetLastError();
        BOOL completed = cancel_and_drain_io(pipe,ov,transferred);
        if (completed) return TRUE;
        SetLastError(wait_error ? wait_error : ERROR_GEN_FAILURE);
        return FALSE;
    }
    return GetOverlappedResult(pipe,ov,transferred,FALSE);
}
static BOOL broker_stop_requested(void)
{
    return g_stop_event != NULL &&
        WaitForSingleObject(g_stop_event, 0) == WAIT_OBJECT_0;
}

static BOOL io_event_init(OVERLAPPED *ov){
    ZeroMemory(ov,sizeof(*ov));
    ov->hEvent=CreateEventW(NULL,TRUE,FALSE,NULL);
    return ov->hEvent!=NULL;
}
static BOOL connect_with_poll(HANDLE pipe)
{
    OVERLAPPED ov; DWORD ignored = 0; BOOL ok = FALSE;
    if (!io_event_init(&ov)) return FALSE;
    if (ConnectNamedPipe(pipe, &ov)) ok = TRUE;
    else {
        DWORD error = GetLastError();
        if (error == ERROR_PIPE_CONNECTED) ok = TRUE;
        else if (error == ERROR_IO_PENDING) ok = wait_io(pipe, &ov, 10000, &ignored);
    }
    (void)raya_close_owned_handle_deferred(&ov.hEvent);
    return ok;
}
static BOOL read_pipe_message(HANDLE pipe, BYTE *buffer, DWORD capacity, DWORD *received)
{
    OVERLAPPED ov; DWORD n = 0; BOOL ok = FALSE;
    if (!io_event_init(&ov)) return FALSE;
    if (ReadFile(pipe, buffer, capacity, &n, &ov)) ok = n != 0;
    else if (GetLastError() == ERROR_IO_PENDING) ok = wait_io(pipe, &ov, 5000, &n) && n != 0;
    else if (GetLastError() == ERROR_MORE_DATA) SetLastError(ERROR_BAD_LENGTH);
    if (ok) *received = n;
    (void)raya_close_owned_handle_deferred(&ov.hEvent);
    return ok;
}
static BOOL write_pipe_message(HANDLE pipe, const BYTE *buffer, DWORD length)
{
    OVERLAPPED ov; DWORD n = 0; BOOL ok = FALSE;
    if (!io_event_init(&ov)) return FALSE;
    if (WriteFile(pipe, buffer, length, &n, &ov)) ok = n == length;
    else if (GetLastError() == ERROR_IO_PENDING) ok = wait_io(pipe, &ov, 5000, &n) && n == length;
    (void)raya_close_owned_handle_deferred(&ov.hEvent);
    return ok;
}
static BOOL read_decoded_frame(HANDLE pipe, BYTE *wire, DWORD capacity, raya_frame_view *frame)
{
    DWORD received = 0;
    return read_pipe_message(pipe, wire, capacity, &received) &&
        raya_frame_decode(wire, received, frame);
}
static BOOL send_error_frame(HANDLE pipe, uint32_t code)
{
    uint8_t payload[8], wire[RAYA_FRAME_HEADER_SIZE + 8u];
    size_t wire_length = 0;
    DWORD received = 0;
    raya_error_info error = { code, false };
    raya_frame_view frame = { RAYA_FRAME_ERROR, 0, payload, sizeof(payload) };
    raya_frame_view ack;
    BYTE incoming[RAYA_FRAME_HEADER_SIZE + 4u];
    if (!raya_error_encode_payload(&error, payload) ||
        !raya_frame_encode(&frame, wire, sizeof(wire), &wire_length) ||
        !write_pipe_message(pipe, wire, (DWORD)wire_length) ||
        !read_pipe_message(pipe, incoming, sizeof(incoming), &received) ||
        !raya_frame_decode(incoming, received, &ack) ||
        ack.type != RAYA_FRAME_ACK || ack.sequence != 0 || ack.payload_length != 4 ||
        ack.payload[0] != 0 || ack.payload[1] != 0 || ack.payload[2] != 0 || ack.payload[3] != 0)
        return FALSE;
    return TRUE;
}
static BOOL send_response_frames_internal(HANDLE pipe, const BYTE *data, DWORD length, BOOL batch)
{
    raya_response_tx tx;
    BYTE wire[RAYA_FRAME_WIRE_CAPACITY], incoming[RAYA_FRAME_HEADER_SIZE + 4u];
    size_t wire_length = 0;
    BOOL initialized = batch
        ? raya_response_tx_init_batch(&tx, length, RAYA_MAX_FRAME_PAYLOAD)
        : raya_response_tx_init(&tx, length, RAYA_MAX_FRAME_PAYLOAD);
    if (!initialized) return FALSE;
    while (!tx.complete) {
        raya_frame_view outgoing, ack;
        DWORD chunk = 0, received = 0;
        if (tx.header_sent && tx.sent_bytes < tx.total_bytes) {
            chunk = tx.total_bytes - tx.sent_bytes;
            if (chunk > tx.chunk_size) chunk = tx.chunk_size;
        }
        if (!raya_response_tx_next(&tx, chunk ? data + tx.sent_bytes : NULL, chunk, &outgoing) ||
            !raya_frame_encode(&outgoing, wire, sizeof(wire), &wire_length) ||
            !write_pipe_message(pipe, wire, (DWORD)wire_length) ||
            !read_pipe_message(pipe, incoming, sizeof(incoming), &received) ||
            !raya_frame_decode(incoming, received, &ack) ||
            !raya_response_tx_accept_ack(&tx, &ack))
            return FALSE;
    }
    return TRUE;
}

static BOOL send_response_frames(HANDLE pipe, const BYTE *data, DWORD length)
{
    return send_response_frames_internal(pipe, data, length, FALSE);
}

static BOOL send_batch_response_frames(HANDLE pipe, const BYTE *data, DWORD length)
{
    return send_response_frames_internal(pipe, data, length, TRUE);
}
static uint32_t map_request_error(DWORD error)
{
    if (error == ERROR_FILE_NOT_FOUND || error == ERROR_PATH_NOT_FOUND || error == ERROR_NOT_FOUND)
        return RAYA_ERROR_NOT_FOUND;
    if (error == ERROR_HANDLE_EOF || error == ERROR_INVALID_PARAMETER)
        return RAYA_ERROR_BAD_REQUEST;
    if (error == ERROR_ACCESS_DENIED || error == ERROR_CANT_ACCESS_FILE)
        return RAYA_ERROR_ACCESS_DENIED;
    if (error == ERROR_FILE_TOO_LARGE || error == ERROR_BUFFER_OVERFLOW ||
        error == ERROR_TOO_MANY_OPEN_FILES)
        return RAYA_ERROR_RESOURCE_LIMIT;
    return RAYA_ERROR_INTERNAL;
}
static void write_u64_le(BYTE *output, ULONGLONG value)
{
    for (unsigned i = 0; i < 8u; ++i)
        output[i] = (BYTE)(value >> (i * 8u));
}


typedef struct RAYA_BATCH_REQUEST {
    char root_id[RAYA_MAX_ROOT_ID_BYTES + 1u];
    DWORD count;
    wchar_t *paths[RAYA_MAX_BATCH_FILES];
} RAYA_BATCH_REQUEST;

static uint16_t batch_read_u16(const BYTE *p)
{
    return (uint16_t)((uint16_t)p[0] | ((uint16_t)p[1] << 8));
}

static uint32_t batch_read_u32(const BYTE *p)
{
    return (uint32_t)p[0] | ((uint32_t)p[1] << 8) |
        ((uint32_t)p[2] << 16) | ((uint32_t)p[3] << 24);
}



static void batch_write_u16(BYTE *p, uint16_t value)
{
    p[0] = (BYTE)value;
    p[1] = (BYTE)(value >> 8);
}

static void batch_write_u32(BYTE *p, uint32_t value)
{
    p[0] = (BYTE)value;
    p[1] = (BYTE)(value >> 8);
    p[2] = (BYTE)(value >> 16);
    p[3] = (BYTE)(value >> 24);
}

static void batch_request_destroy(RAYA_BATCH_REQUEST *batch)
{
    if (batch == NULL) return;
    for (DWORD i = 0; i < RAYA_MAX_BATCH_FILES; ++i) {
        if (batch->paths[i] != NULL) {
            SecureZeroMemory(batch->paths[i],
                (wcslen(batch->paths[i]) + 1u) * sizeof(wchar_t));
            HeapFree(GetProcessHeap(), 0, batch->paths[i]);
            batch->paths[i] = NULL;
        }
    }
    SecureZeroMemory(batch, sizeof(*batch));
}

static BOOL batch_request_decode(
    const raya_frame_view *frame,
    RAYA_BATCH_REQUEST *batch)
{
    const BYTE *payload;
    size_t position = 8u;
    uint16_t root_length, count, reserved;
    raya_request validation;
    BYTE *validation_payload = NULL;
    size_t validation_length = 0;
    BOOL ok = FALSE;
    if (batch == NULL) return FALSE;
    ZeroMemory(batch, sizeof(*batch));
    if (frame == NULL || frame->type != RAYA_FRAME_REQUEST ||
        frame->sequence != 0 || frame->payload == NULL ||
        frame->payload_length < 8u) return FALSE;
    payload = frame->payload;
    if (batch_read_u16(payload) != RAYA_OPERATION_READ_MULTIPLE_FILES)
        return FALSE;
    root_length = batch_read_u16(payload + 2u);
    count = batch_read_u16(payload + 4u);
    reserved = batch_read_u16(payload + 6u);
    if (root_length == 0 || root_length > RAYA_MAX_ROOT_ID_BYTES ||
        count == 0 || count > RAYA_MAX_BATCH_FILES || reserved != 0 ||
        position + root_length > frame->payload_length) goto done;
    validation_payload = (BYTE *)HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY,
        RAYA_MAX_FRAME_PAYLOAD);
    if (validation_payload == NULL) goto done;
    for (uint16_t i = 0; i < root_length; ++i) {
        BYTE ch = payload[position + i];
        if (!((ch >= 'A' && ch <= 'Z') || (ch >= 'a' && ch <= 'z') ||
              (ch >= '0' && ch <= '9') || ch == '_' || ch == '-')) goto done;
        batch->root_id[i] = (char)ch;
    }
    batch->root_id[root_length] = '\0';
    position += root_length;
    batch->count = count;
    for (DWORD i = 0; i < count; ++i) {
        uint16_t path_chars;
        size_t path_bytes;
        if (position + 2u > frame->payload_length) goto done;
        path_chars = batch_read_u16(payload + position);
        position += 2u;
        path_bytes = (size_t)path_chars * sizeof(wchar_t);
        if (path_chars == 0 || path_chars > RAYA_MAX_REQUEST_PATH_CHARS ||
            path_bytes > frame->payload_length - position) goto done;
        batch->paths[i] = (wchar_t *)HeapAlloc(GetProcessHeap(),
            HEAP_ZERO_MEMORY, path_bytes + sizeof(wchar_t));
        if (batch->paths[i] == NULL) goto done;
        for (uint16_t j = 0; j < path_chars; ++j) {
            batch->paths[i][j] = (wchar_t)batch_read_u16(payload + position + ((size_t)j * 2u));
            if (batch->paths[i][j] == L'\0') goto done;
        }
        position += path_bytes;
        ZeroMemory(&validation, sizeof(validation));
        validation.operation = RAYA_OPERATION_READ_FILE;
        if (strcpy_s(validation.root_id, sizeof(validation.root_id), batch->root_id) != 0)
            goto done;
        memcpy(validation.relative_path, batch->paths[i], path_bytes + sizeof(wchar_t));
        if (!raya_request_encode_payload(&validation, validation_payload,
                RAYA_MAX_FRAME_PAYLOAD, &validation_length)) goto done;
        SecureZeroMemory(validation_payload, RAYA_MAX_FRAME_PAYLOAD);
    }
    if (position != frame->payload_length) goto done;
    ok = TRUE;
done:
    if (validation_payload != NULL) {
        SecureZeroMemory(validation_payload, RAYA_MAX_FRAME_PAYLOAD);
        HeapFree(GetProcessHeap(), 0, validation_payload);
    }
    if (!ok) batch_request_destroy(batch);
    return ok;
}

static void serve_batch_request(HANDLE pipe, const RAYA_BATCH_REQUEST *batch)
{
    BYTE *response = NULL;
    BYTE *file_data = NULL;
    DWORD response_length = 8u, total_bytes = 0;
    if (batch == NULL || batch->count == 0 || batch->count > RAYA_MAX_BATCH_FILES)
        return;
    response = (BYTE *)HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY,
        RAYA_MAX_BATCH_RESPONSE_BYTES);
    if (response == NULL) {
        (void)send_error_frame(pipe, RAYA_ERROR_RESOURCE_LIMIT);
        return;
    }
    file_data = (BYTE *)HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, MAX_PAYLOAD);
    if (file_data == NULL) {
        HeapFree(GetProcessHeap(), 0, response);
        (void)send_error_frame(pipe, RAYA_ERROR_RESOURCE_LIMIT);
        return;
    }
    batch_write_u16(response, (uint16_t)batch->count);
    batch_write_u16(response + 2u, 0);
    batch_write_u32(response + 4u, 0);
    for (DWORD i = 0; i < batch->count && !broker_stop_requested(); ++i) {
        raya_request request;
        DWORD file_length = 0;
        uint32_t status = 0;
        ZeroMemory(&request, sizeof(request));
        request.operation = RAYA_OPERATION_READ_FILE;
        if (strcpy_s(request.root_id, sizeof(request.root_id), batch->root_id) != 0 ||
            wcsncpy_s(request.relative_path, ARRAYSIZE(request.relative_path),
                batch->paths[i], _TRUNCATE) != 0) {
            status = RAYA_ERROR_BAD_REQUEST;
        } else if (!read_payload_from_registry(&request, file_data, &file_length)) {
            status = map_request_error(GetLastError());
        } else if (file_length > RAYA_MAX_BATCH_CONTENT_BYTES - total_bytes ||
            response_length + 8u + file_length > RAYA_MAX_BATCH_RESPONSE_BYTES) {
            status = RAYA_ERROR_RESOURCE_LIMIT;
            file_length = 0;
        }
        batch_write_u32(response + response_length, status);
        batch_write_u32(response + response_length + 4u, status == 0 ? file_length : 0u);
        response_length += 8u;
        if (status == 0) {
            if (file_length != 0) memcpy(response + response_length, file_data, file_length);
            response_length += file_length;
            total_bytes += file_length;
        }
        SecureZeroMemory(file_data, MAX_PAYLOAD);
    }
    batch_write_u32(response + 4u, total_bytes);
    if (!broker_stop_requested())
        (void)send_batch_response_frames(pipe, response, response_length);
    SecureZeroMemory(response, response_length);
    HeapFree(GetProcessHeap(), 0, response);
    SecureZeroMemory(file_data, MAX_PAYLOAD);
    HeapFree(GetProcessHeap(), 0, file_data);
}
static BOOL mutation_decode_root_path(
    const BYTE *payload, size_t payload_length, size_t *position,
    uint16_t root_length, uint16_t path_chars,
    char root_id[RAYA_MAX_ROOT_ID_BYTES + 1u], wchar_t **path_out)
{
    size_t path_bytes = (size_t)path_chars * sizeof(wchar_t);
    wchar_t *path = NULL;
    if (payload == NULL || position == NULL || path_out == NULL ||
        root_length == 0 || root_length > RAYA_MAX_ROOT_ID_BYTES ||
        path_chars == 0 || path_chars > RAYA_MAX_REQUEST_PATH_CHARS ||
        *position > payload_length ||
        (size_t)root_length + path_bytes > payload_length - *position)
        return FALSE;
    for (uint16_t i = 0; i < root_length; ++i) {
        BYTE ch = payload[*position + i];
        if (!((ch >= 'A' && ch <= 'Z') || (ch >= 'a' && ch <= 'z') ||
              (ch >= '0' && ch <= '9') || ch == '_' || ch == '-'))
            return FALSE;
        root_id[i] = (char)ch;
    }
    root_id[root_length] = '\0';
    *position += root_length;
    path = (wchar_t *)HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY,
        path_bytes + sizeof(wchar_t));
    if (path == NULL) return FALSE;
    for (uint16_t i = 0; i < path_chars; ++i) {
        path[i] = (wchar_t)batch_read_u16(payload + *position + ((size_t)i * 2u));
        if (path[i] == L'\0') {
            HeapFree(GetProcessHeap(), 0, path);
            return FALSE;
        }
    }
    *position += path_bytes;
    *path_out = path;
    return TRUE;
}

static BOOL mutation_split_path(
    const wchar_t *path, wchar_t parent_path[RAYA_MAX_REQUEST_PATH_CHARS + 1u],
    wchar_t leaf[256])
{
    size_t length = wcslen(path), leaf_start = 0, parent_length, leaf_length;
    size_t components = 0;
    if (!raya_validate_relative_path(path, &components) || components == 0)
        return FALSE;
    for (size_t i = length; i > 0; --i) {
        if (path[i - 1] == L'\\') {
            leaf_start = i;
            break;
        }
    }
    parent_length = leaf_start == 0 ? 0 : leaf_start - 1;
    leaf_length = length - leaf_start;
    if (leaf_length == 0 || leaf_length > 255) return FALSE;
    if (parent_length != 0)
        memcpy(parent_path, path, parent_length * sizeof(wchar_t));
    parent_path[parent_length] = L'\0';
    memcpy(leaf, path + leaf_start, leaf_length * sizeof(wchar_t));
    leaf[leaf_length] = L'\0';
    return TRUE;
}

#ifndef RAYA_BROKER_TEST_MUTATION_RESPONSE_DELAY_MS
#define RAYA_BROKER_TEST_MUTATION_RESPONSE_DELAY_MS 0
#endif
#if RAYA_BROKER_TEST_MUTATION_RESPONSE_DELAY_MS > 0
#define RAYA_MUTATION_TEST_READY_EVENT L"Global\\RayaBrokerMutationResponseReadyV2"
#define RAYA_MUTATION_TEST_DONE_EVENT L"Global\\RayaBrokerMutationResponseDoneV2"
static void mutation_test_signal_event(const wchar_t *name)
{
    HANDLE event_handle = OpenEventW(EVENT_MODIFY_STATE, FALSE, name);
    if (event_handle != NULL) {
        (void)SetEvent(event_handle);
        (void)raya_close_owned_handle_deferred(&event_handle);
    }
}
#endif
static void mutation_test_response_delay(const wchar_t *relative_path)
{
#if RAYA_BROKER_TEST_MUTATION_RESPONSE_DELAY_MS > 0
    /* Test-only hold after commit, interruptible by the real SCM stop event. */
    if (relative_path != NULL &&
        wcsncmp(relative_path, L"disconnect-", 11u) == 0) {
        mutation_test_signal_event(RAYA_MUTATION_TEST_READY_EVENT);
        if (g_stop_event != NULL)
            (void)WaitForSingleObject(g_stop_event,
                RAYA_BROKER_TEST_MUTATION_RESPONSE_DELAY_MS);
        else
            Sleep(RAYA_BROKER_TEST_MUTATION_RESPONSE_DELAY_MS);
        mutation_test_signal_event(RAYA_MUTATION_TEST_DONE_EVENT);
    }
#else
    (void)relative_path;
#endif
}

#ifndef RAYA_BROKER_TEST_SNAPSHOT_RESPONSE_DELAY_MS
#define RAYA_BROKER_TEST_SNAPSHOT_RESPONSE_DELAY_MS 0
#endif
#define RAYA_SNAPSHOT_TEST_READY_EVENT L"Global\\RayaBrokerSnapshotResponseReadyV2"
#define RAYA_SNAPSHOT_TEST_DONE_EVENT L"Global\\RayaBrokerSnapshotResponseDoneV2"
static BOOL is_snapshot_disconnect_test_request(const raya_request *request)
{
#if RAYA_BROKER_TEST_SNAPSHOT_RESPONSE_DELAY_MS > 0
    if (request == NULL) return FALSE;
    if (request->operation == RAYA_OPERATION_CREATE_READ_SNAPSHOT)
        return wcsncmp(request->relative_path, L"disconnect-snapshot", 19u) == 0 &&
            request->relative_path[19] == L'\\';
    return request->operation == RAYA_OPERATION_READ_SNAPSHOT_CHUNK &&
        request->offset == 0 && request->length == 65535u;
#else
    (void)request;
    return FALSE;
#endif
}
static void snapshot_test_response_delay(const raya_request *request)
{
#if RAYA_BROKER_TEST_SNAPSHOT_RESPONSE_DELAY_MS > 0
    if (is_snapshot_disconnect_test_request(request)) {
        HANDLE ready = OpenEventW(EVENT_MODIFY_STATE, FALSE,
            RAYA_SNAPSHOT_TEST_READY_EVENT);
        /* No watcher means this is an ordinary request, not a held test schedule. */
        if (ready == NULL) return;
        (void)SetEvent(ready);
        (void)raya_close_owned_handle_deferred(&ready);
        if (g_stop_event != NULL)
            (void)WaitForSingleObject(g_stop_event,
                RAYA_BROKER_TEST_SNAPSHOT_RESPONSE_DELAY_MS);
        else
            Sleep(RAYA_BROKER_TEST_SNAPSHOT_RESPONSE_DELAY_MS);
    }
#else
    (void)request;
#endif
}
static void snapshot_test_response_done(const raya_request *request)
{
#if RAYA_BROKER_TEST_SNAPSHOT_RESPONSE_DELAY_MS > 0
    if (is_snapshot_disconnect_test_request(request)) {
        HANDLE done = OpenEventW(EVENT_MODIFY_STATE, FALSE,
            RAYA_SNAPSHOT_TEST_DONE_EVENT);
        if (done != NULL) { (void)SetEvent(done); (void)raya_close_owned_handle_deferred(&done); }
    }
#else
    (void)request;
#endif
}

static void serve_file_write_request(HANDLE pipe, const raya_frame_view *frame)
{
    const BYTE *payload = frame != NULL ? frame->payload : NULL;
    char root_id[RAYA_MAX_ROOT_ID_BYTES + 1u] = { 0 };
    wchar_t *relative_path = NULL;
    wchar_t parent_path[RAYA_MAX_REQUEST_PATH_CHARS + 1u] = { 0 };
    wchar_t leaf[256] = { 0 };
    HANDLE root = NULL, parent = NULL;
    RAYA_HANDLE_CHAIN parent_chain = { 0 };
    BYTE *content = NULL;
    size_t position = 12u;
    uint16_t root_length, path_chars, flags;
    uint32_t content_length = 0;
    DWORD created_parents = 0, existing_parents = 0;
    BOOL committed = FALSE, parent_committed = FALSE;
    BOOL root_acquired = FALSE, ok = FALSE;
    BYTE response[12] = { 0 };
    BYTE wire[RAYA_FRAME_WIRE_CAPACITY];
    raya_frame_view incoming;
    uint32_t received_total = 0, expected_sequence = 1u;
    DWORD request_error = ERROR_INVALID_DATA;
    const char *failure_stage = "receive-payload";
    RAYA_PUBLISH_DIAGNOSTIC publish_diagnostic;
    ZeroMemory(&publish_diagnostic, sizeof(publish_diagnostic));
    ULONGLONG request_started = GetTickCount64();

    if (frame == NULL || payload == NULL || frame->payload_length < 12u ||
        batch_read_u16(payload) != RAYA_OPERATION_FILE_WRITE) goto done;
    root_length = batch_read_u16(payload + 2u);
    path_chars = batch_read_u16(payload + 4u);
    flags = batch_read_u16(payload + 6u);
    content_length = batch_read_u32(payload + 8u);
    if (flags != 0 || content_length > 32u * 1024u * 1024u ||
        !mutation_decode_root_path(payload, frame->payload_length, &position,
            root_length, path_chars, root_id, &relative_path) ||
        position != frame->payload_length) goto done;

    content = (BYTE *)HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY,
        content_length != 0 ? content_length : 1u);
    if (content == NULL) {
        request_error = ERROR_OUTOFMEMORY;
        goto done;
    }
    while (received_total < content_length) {
        DWORD remaining = content_length - received_total;
        if (GetTickCount64() - request_started > 120000u) {
            request_error = ERROR_TIMEOUT;
            goto done;
        }
        if (!read_decoded_frame(pipe, wire, sizeof(wire), &incoming) ||
            incoming.type != RAYA_FRAME_DATA ||
            incoming.sequence != expected_sequence ||
            incoming.payload_length == 0 ||
            incoming.payload_length > remaining) {
            request_error = ERROR_INVALID_DATA;
            goto done;
        }
        memcpy(content + received_total, incoming.payload, incoming.payload_length);
        received_total += incoming.payload_length;
        ++expected_sequence;
    }
    if (GetTickCount64() - request_started > 120000u) {
        request_error = ERROR_TIMEOUT;
        goto done;
    }
    if (!read_decoded_frame(pipe, wire, sizeof(wire), &incoming) ||
        incoming.type != RAYA_FRAME_END ||
        incoming.sequence != expected_sequence || incoming.payload_length != 4u ||
        batch_read_u32(incoming.payload) != content_length) {
        request_error = ERROR_INVALID_DATA;
        goto done;
    }

    if (!raya_validate_relative_path(relative_path, NULL) ||
        !mutation_split_path(relative_path, parent_path, leaf)) {
        request_error = ERROR_INVALID_NAME;
        goto done;
    }
    failure_stage = "acquire-mutation-root";
    if (!raya_root_registry_acquire_mutation_root(&g_root_registry, root_id, &root)) {
        request_error = GetLastError();
        goto done;
    }
    root_acquired = TRUE;
    failure_stage = "create-parent-directories";
    if (parent_path[0] != L'\0') {
        if (!raya_create_directory_path_relative(root, parent_path, TRUE,
                &created_parents, &existing_parents, &committed)) {
            request_error = GetLastError();
            parent_committed = committed;
            goto done;
        }
        parent_committed = committed;
        committed = FALSE;
        failure_stage = "open-parent-chain";
        if (!raya_open_directory_chain(root, parent_path, &parent_chain)) {
            request_error = GetLastError();
            goto done;
        }
        parent = parent_chain.handles[parent_chain.count - 1u];
    } else {
        parent = root;
    }

    failure_stage = "publish-file-exclusive";
    ok = raya_publish_file_exclusive_ex(root, parent, leaf, content, content_length,
        &committed, &failure_stage, &publish_diagnostic);
    request_error = ok ? ERROR_SUCCESS : GetLastError();

done:
    if (ok || committed) mutation_test_response_delay(relative_path);
    if (!broker_stop_requested()) {
        if (!ok && committed) {
            batch_write_u32(response, 1u); /* File is published; HANDLE cleanup/status failed. */
            batch_write_u32(response + 4u, content_length);
            batch_write_u32(response + 8u, created_parents);
            (void)send_response_frames(pipe, response, sizeof(response));
        } else if (!ok && parent_committed) {
            batch_write_u32(response, 2u); /* Parent directories committed; file was not published. */
            batch_write_u32(response + 4u, 0u);
            batch_write_u32(response + 8u, created_parents);
            (void)send_response_frames(pipe, response, sizeof(response));
        } else if (ok) {
            batch_write_u32(response, 0u);
            batch_write_u32(response + 4u, content_length);
            batch_write_u32(response + 8u, created_parents);
            (void)send_response_frames(pipe, response, sizeof(response));
        } else {
            write_mutation_diagnostic(failure_stage, request_error,
                strcmp(failure_stage, "rename-temp-to-destination") == 0
                    ? &publish_diagnostic : NULL);
            (void)send_error_frame(pipe, map_request_error(request_error));
        }
    }

    if (content != NULL) {
        SecureZeroMemory(content, content_length);
        HeapFree(GetProcessHeap(), 0, content);
    }
    if (!raya_close_handle_chain_deferred(&parent_chain))
        err(L"file-write parent HANDLE cleanup failed", GetLastError());
    if (root_acquired) raya_root_registry_release_mutation_root(&g_root_registry, root);
    if (relative_path != NULL) {
        SecureZeroMemory(relative_path, (wcslen(relative_path) + 1u) * sizeof(wchar_t));
        HeapFree(GetProcessHeap(), 0, relative_path);
    }
}

static void serve_create_directory_request(HANDLE pipe, const raya_frame_view *frame)
{
    const BYTE *payload = frame->payload;
    char root_id[RAYA_MAX_ROOT_ID_BYTES + 1u] = { 0 };
    wchar_t *relative_path = NULL;
    size_t position = 8u;
    uint16_t root_length, path_chars, flags;
    HANDLE root = NULL;
    BOOL root_acquired = FALSE, committed = FALSE, ok = FALSE;
    DWORD created = 0, existing = 0, error = ERROR_INVALID_DATA;
    BYTE response[12] = { 0 };
    if (frame == NULL || frame->payload_length < 8u ||
        batch_read_u16(payload) != RAYA_OPERATION_CREATE_DIRECTORY) goto done;
    root_length = batch_read_u16(payload + 2u);
    path_chars = batch_read_u16(payload + 4u);
    flags = batch_read_u16(payload + 6u);
    if ((flags & ~1u) != 0 ||
        !mutation_decode_root_path(payload, frame->payload_length, &position,
            root_length, path_chars, root_id, &relative_path) ||
        position != frame->payload_length ||
        !raya_root_registry_acquire_mutation_root(&g_root_registry, root_id, &root))
        goto done;
    root_acquired = TRUE;
    ok = raya_create_directory_path_relative(root, relative_path,
        (flags & 1u) != 0, &created, &existing, &committed);
    error = ok ? ERROR_SUCCESS : GetLastError();
done:
    if (ok || committed) {
        batch_write_u32(response, ok ? 0u : 1u);
        batch_write_u32(response + 4u, created);
        mutation_test_response_delay(relative_path);
        batch_write_u32(response + 8u, existing);
        if (!broker_stop_requested())
            (void)send_response_frames(pipe, response, sizeof(response));
    } else if (!broker_stop_requested()) {
        (void)send_error_frame(pipe, map_request_error(error));
    }
    if (root_acquired) raya_root_registry_release_mutation_root(&g_root_registry, root);
    if (relative_path != NULL) HeapFree(GetProcessHeap(), 0, relative_path);
}

static void serve_move_file_request(HANDLE pipe, const raya_frame_view *frame)
{
    const BYTE *payload = frame->payload;
    char root_id[RAYA_MAX_ROOT_ID_BYTES + 1u] = { 0 };
    wchar_t *source_path = NULL, *destination_path = NULL;
    wchar_t source_parent_path[RAYA_MAX_REQUEST_PATH_CHARS + 1u] = { 0 };
    wchar_t destination_parent_path[RAYA_MAX_REQUEST_PATH_CHARS + 1u] = { 0 };
    wchar_t source_leaf[256] = { 0 }, destination_leaf[256] = { 0 };
    HANDLE root = NULL, source_parent = NULL, destination_parent = NULL;
    RAYA_HANDLE_CHAIN source_chain = { 0 }, destination_chain = { 0 };
    size_t position = 10u;
    uint16_t root_length, source_chars, destination_chars, reserved;
    BOOL root_acquired = FALSE, committed = FALSE, ok = FALSE;
    DWORD error = ERROR_INVALID_DATA;
    BYTE response[4] = { 0 };
    if (frame == NULL || frame->payload_length < 10u ||
        batch_read_u16(payload) != RAYA_OPERATION_MOVE_FILE) goto done;
    root_length = batch_read_u16(payload + 2u);
    source_chars = batch_read_u16(payload + 4u);
    destination_chars = batch_read_u16(payload + 6u);
    reserved = batch_read_u16(payload + 8u);
    if (reserved != 0 || root_length == 0 || root_length > RAYA_MAX_ROOT_ID_BYTES ||
        source_chars == 0 || destination_chars == 0 ||
        source_chars > RAYA_MAX_REQUEST_PATH_CHARS ||
        destination_chars > RAYA_MAX_REQUEST_PATH_CHARS ||
        position + root_length + ((size_t)source_chars + destination_chars) * 2u !=
            frame->payload_length) goto done;
    for (uint16_t i = 0; i < root_length; ++i) {
        BYTE ch = payload[position + i];
        if (!((ch >= 'A' && ch <= 'Z') || (ch >= 'a' && ch <= 'z') ||
              (ch >= '0' && ch <= '9') || ch == '_' || ch == '-')) goto done;
        root_id[i] = (char)ch;
    }
    root_id[root_length] = '\0';
    position += root_length;
    source_path = (wchar_t *)HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY,
        ((size_t)source_chars + 1u) * sizeof(wchar_t));
    destination_path = (wchar_t *)HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY,
        ((size_t)destination_chars + 1u) * sizeof(wchar_t));
    if (source_path == NULL || destination_path == NULL) {
        error = ERROR_OUTOFMEMORY;
        goto done;
    }
    for (uint16_t i = 0; i < source_chars; ++i) {
        source_path[i] = (wchar_t)batch_read_u16(payload + position + ((size_t)i * 2u));
        if (source_path[i] == L'\0') goto done;
    }
    position += (size_t)source_chars * 2u;
    for (uint16_t i = 0; i < destination_chars; ++i) {
        destination_path[i] = (wchar_t)batch_read_u16(payload + position + ((size_t)i * 2u));
        if (destination_path[i] == L'\0') goto done;
    }
    if (!mutation_split_path(source_path, source_parent_path, source_leaf) ||
        !mutation_split_path(destination_path, destination_parent_path, destination_leaf) ||
        !raya_root_registry_acquire_mutation_root(&g_root_registry, root_id, &root))
        goto done;
    root_acquired = TRUE;
    if (source_parent_path[0] != L'\0') {
        if (!raya_open_directory_chain(root, source_parent_path, &source_chain)) goto done;
        source_parent = source_chain.handles[source_chain.count - 1u];
    } else source_parent = root;
    if (destination_parent_path[0] != L'\0') {
        if (!raya_open_directory_chain(root, destination_parent_path, &destination_chain)) goto done;
        destination_parent = destination_chain.handles[destination_chain.count - 1u];
    } else destination_parent = root;
    ok = raya_move_file_relative(source_parent, source_leaf,
        destination_parent, destination_leaf, &committed);
    if (ok || committed) mutation_test_response_delay(source_path);
    error = ok ? ERROR_SUCCESS : GetLastError();
done:
    if (ok || committed) {
        batch_write_u32(response, ok ? 0u : 1u);
        if (!broker_stop_requested())
            (void)send_response_frames(pipe, response, sizeof(response));
    } else if (!broker_stop_requested()) {
        (void)send_error_frame(pipe, map_request_error(error));
    }
    if (!raya_close_handle_chain_deferred(&source_chain))
        err(L"move source parent HANDLE cleanup failed", GetLastError());
    if (!raya_close_handle_chain_deferred(&destination_chain))
        err(L"move destination parent HANDLE cleanup failed", GetLastError());
    if (root_acquired) raya_root_registry_release_mutation_root(&g_root_registry, root);
    if (source_path != NULL) HeapFree(GetProcessHeap(), 0, source_path);
    if (destination_path != NULL) HeapFree(GetProcessHeap(), 0, destination_path);
}

static void serve_mutation_request(HANDLE pipe, const raya_frame_view *frame)
{
    if (frame == NULL || frame->payload == NULL || frame->payload_length < 2u) {
        (void)send_error_frame(pipe, RAYA_ERROR_BAD_REQUEST);
        return;
    }
    switch (batch_read_u16(frame->payload)) {
    case RAYA_OPERATION_FILE_WRITE:
        serve_file_write_request(pipe, frame);
        break;
    case RAYA_OPERATION_CREATE_DIRECTORY:
        serve_create_directory_request(pipe, frame);
        break;
    case RAYA_OPERATION_MOVE_FILE:
        serve_move_file_request(pipe, frame);
        break;
    default:
        (void)send_error_frame(pipe, RAYA_ERROR_UNSUPPORTED_OPERATION);
        break;
    }
}

static BOOL create_read_snapshot_payload(
    const raya_request *request, PSID client_sid, DWORD session,
    BYTE *data, DWORD *length)
{
    raya_request source_request;
    RAYA_REQUEST_CONTEXT *context = NULL;
    ULONGLONG snapshot_size = 0;
    BOOL context_started = FALSE, snapshot_created = FALSE, ok = FALSE, stop_requested = FALSE;
    if (request == NULL || data == NULL || length == NULL ||
        request->operation != RAYA_OPERATION_CREATE_READ_SNAPSHOT) {
        SetLastError(ERROR_INVALID_PARAMETER);
        return FALSE;
    }
    source_request = *request;
    source_request.operation = RAYA_OPERATION_READ_FILE;
    source_request.offset = 0;
    source_request.length = 0;
    ZeroMemory(source_request.snapshot_token, sizeof(source_request.snapshot_token));
    context = (RAYA_REQUEST_CONTEXT *)calloc(1, sizeof(*context));
    if (context == NULL) { SetLastError(ERROR_OUTOFMEMORY); return FALSE; }
    if (!raya_request_context_begin(&g_root_registry, &source_request,
            RAYA_SNAPSHOT_MAX_BYTES, context))
        { (void)close_request_context_owner(context); return FALSE; }
    context_started = TRUE;
    if (!raya_snapshot_create(&g_snapshot_manager, context->file_handle,
            client_sid, session, request->root_id, data, &snapshot_size))
        goto done;
    snapshot_created = TRUE;
    write_u64_le(data + RAYA_SNAPSHOT_TOKEN_BYTES, snapshot_size);
    *length = RAYA_SNAPSHOT_TOKEN_BYTES + 8u;
    ok = TRUE;
done:
    stop_requested = !request_context_test_stop_wait(request);
    if (stop_requested && snapshot_created) {
        if (raya_snapshot_close(&g_snapshot_manager, data,
                client_sid, session, request->root_id))
            snapshot_created = FALSE;
        else
            ok = FALSE;
    }
    if (context_started && !close_request_context_owner(context)) {
        if (snapshot_created)
            (void)raya_snapshot_close(&g_snapshot_manager, data,
                client_sid, session, request->root_id);
        ok = FALSE;
    }
    if (stop_requested) { SetLastError(ERROR_OPERATION_ABORTED); ok = FALSE; }
    request_context_test_stop_done(request);
    return ok;
}

static BOOL read_snapshot_chunk_payload(
    const raya_request *request, PSID client_sid, DWORD session,
    BYTE *data, DWORD *length)
{
    DWORD bytes_read = 0;
    ULONGLONG total_size = 0;
    if (request == NULL || data == NULL || length == NULL ||
        request->operation != RAYA_OPERATION_READ_SNAPSHOT_CHUNK ||
        request->length > RAYA_MAX_RESPONSE_BYTES - 16u) {
        SetLastError(ERROR_INVALID_PARAMETER);
        return FALSE;
    }
    if (!raya_snapshot_read(&g_snapshot_manager, request->snapshot_token,
            client_sid, session, request->root_id, request->offset,
            request->length, data + 16u, RAYA_MAX_RESPONSE_BYTES - 16u,
            &bytes_read, &total_size))
        return FALSE;
    write_u64_le(data, total_size);
    write_u64_le(data + 8u, request->offset);
    *length = bytes_read + 16u;
    return TRUE;
}

static BOOL close_read_snapshot(
    const raya_request *request, PSID client_sid, DWORD session)
{
    if (request == NULL || request->operation != RAYA_OPERATION_CLOSE_READ_SNAPSHOT) {
        SetLastError(ERROR_INVALID_PARAMETER);
        return FALSE;
    }
    return raya_snapshot_close(&g_snapshot_manager, request->snapshot_token,
        client_sid, session, request->root_id);
}

static void serve_one(HANDLE pipe, PSID expected)
{
    BYTE wire[RAYA_FRAME_WIRE_CAPACITY];
    raya_frame_view frame;
    raya_request request;
    BYTE data[MAX_PAYLOAD];
    DWORD length = 0, request_error, session = 0;
    if (!read_decoded_frame(pipe, wire, sizeof(wire), &frame)) {
        (void)send_error_frame(pipe, RAYA_ERROR_BAD_REQUEST);
        return;
    }
    if (!authenticate_client(pipe, expected, &session)) {
        (void)send_error_frame(pipe, RAYA_ERROR_ACCESS_DENIED);
        return;
    }
    if (frame.payload != NULL && frame.payload_length >= 2u &&
        batch_read_u16(frame.payload) == RAYA_OPERATION_READ_MULTIPLE_FILES) {
        RAYA_BATCH_REQUEST batch;
        if (!batch_request_decode(&frame, &batch)) {
            if (!broker_stop_requested())
                (void)send_error_frame(pipe, RAYA_ERROR_BAD_REQUEST);
            return;
        }
        serve_batch_request(pipe, &batch);
        batch_request_destroy(&batch);
        return;
    }
    if (frame.payload != NULL && frame.payload_length >= 2u &&
        batch_read_u16(frame.payload) >= RAYA_OPERATION_FILE_WRITE &&
        batch_read_u16(frame.payload) <= RAYA_OPERATION_MOVE_FILE) {
        serve_mutation_request(pipe, &frame);
        return;
    }
    if (!raya_request_decode_frame(&frame, &request)) {
        (void)send_error_frame(pipe, RAYA_ERROR_BAD_REQUEST);
        return;
    }
    if (request.operation == RAYA_OPERATION_CREATE_READ_SNAPSHOT) {
        if (!create_read_snapshot_payload(&request, expected, session, data, &length)) {
            request_error = GetLastError();
            if (!broker_stop_requested())
                (void)send_error_frame(pipe, map_request_error(request_error));
            return;
        }
        snapshot_test_response_delay(&request);
        if (broker_stop_requested() || !send_response_frames(pipe, data, length)) {
            DWORD send_error = GetLastError();
            if (!raya_snapshot_close(&g_snapshot_manager, data,
                    expected, session, request.root_id))
                err(L"close undisclosed snapshot after failed CREATE response", GetLastError());
            SetLastError(send_error);
        }
        snapshot_test_response_done(&request);
        return;
    }
    if (request.operation == RAYA_OPERATION_READ_SNAPSHOT_CHUNK) {
        if (!read_snapshot_chunk_payload(&request, expected, session, data, &length)) {
            request_error = GetLastError();
            if (!broker_stop_requested())
                (void)send_error_frame(pipe, map_request_error(request_error));
            return;
        }
        snapshot_test_response_delay(&request);
        if (!broker_stop_requested())
            (void)send_response_frames(pipe, data, length);
        snapshot_test_response_done(&request);
        return;
    }
    if (request.operation == RAYA_OPERATION_CLOSE_READ_SNAPSHOT) {
        if (!close_read_snapshot(&request, expected, session)) {
            request_error = GetLastError();
            if (!broker_stop_requested())
                (void)send_error_frame(pipe, map_request_error(request_error));
            return;
        }
        if (!broker_stop_requested())
            (void)send_response_frames(pipe, data, 0);
        return;
    }
    if (request.operation == RAYA_OPERATION_WORKSPACE_ROOTS) {
        uint8_t roots[2u + RAYA_ROOT_REGISTRY_MAX_ROOTS * (1u + RAYA_MAX_ROOT_ID_BYTES)];
        size_t roots_length = 0;
        if (!raya_root_registry_encode_root_ids(&g_root_registry, roots, sizeof(roots), &roots_length) ||
            roots_length > MAX_PAYLOAD) {
            if (!broker_stop_requested())
                (void)send_error_frame(pipe, map_request_error(GetLastError()));
            return;
        }
        if (!broker_stop_requested())
            (void)send_response_frames(pipe, roots, (DWORD)roots_length);
        return;
    }
    if (request.operation == RAYA_OPERATION_LIST_DIRECTORY) {
        if (!list_directory_payload_from_registry(&request, data, &length)) {
            request_error = GetLastError();
            if (!broker_stop_requested())
                (void)send_error_frame(pipe, map_request_error(request_error));
            return;
        }
    } else if (request.operation == RAYA_OPERATION_GET_FILE_INFO) {
        if (!get_file_info_payload_from_registry(&request, data, &length)) {
            request_error = GetLastError();
            if (!broker_stop_requested())
                (void)send_error_frame(pipe, map_request_error(request_error));
            return;
        }
    } else if (request.operation == RAYA_OPERATION_READ_FILE ||
               request.operation == RAYA_OPERATION_READ_FILE_CHUNK ||
               request.operation == RAYA_OPERATION_READ_FILE_TAIL) {
        if (!read_payload_from_registry(&request, data, &length)) {
            request_error = GetLastError();
            if (!broker_stop_requested())
                (void)send_error_frame(pipe, map_request_error(request_error));
            return;
        }
    } else {
        if (!broker_stop_requested())
            (void)send_error_frame(pipe, RAYA_ERROR_UNSUPPORTED_OPERATION);
        return;
    }
    if (!broker_stop_requested())
        (void)send_response_frames(pipe, data, length);
}
static void WINAPI control(DWORD c)
{
    if (c == SERVICE_CONTROL_STOP || c == SERVICE_CONTROL_SHUTDOWN) {
        if (!report_service_status(SERVICE_STOP_PENDING, NO_ERROR, 15000))
            err(L"report STOP_PENDING", GetLastError());

        if (g_service_thread != NULL && !CancelSynchronousIo(g_service_thread)) {
            DWORD error = GetLastError();
            if (error != ERROR_NOT_FOUND && error != ERROR_OPERATION_ABORTED)
                err(L"cancel service thread I/O", error);
        }
        if (g_stop_event != NULL && !SetEvent(g_stop_event))
            err(L"signal service stop event", GetLastError());
    }
}

static BOOL cleanup_mutation_orphans_all_roots(PSID service_sid)
{
    if (service_sid == NULL || !IsValidSid(service_sid) ||
        !g_root_registry.initialized) {
        SetLastError(ERROR_INVALID_PARAMETER);
        return FALSE;
    }
    for (size_t i = 0; i < g_root_registry.count; ++i) {
        HANDLE root = NULL;
        DWORD removed = 0;
        BOOL ok;
        if (!raya_root_registry_acquire_root(&g_root_registry,
                g_root_registry.entries[i].root_id, &root)) return FALSE;
        ok = raya_cleanup_orphan_mutation_files(root, service_sid, &removed);
        raya_root_registry_release_root(&g_root_registry);
        if (!ok) {
            err(L"cleanup orphan mutation files", GetLastError());
            return FALSE;
        }
        if (removed != 0) {
            wprintf(L"Recovered %lu orphan mutation staging file(s) for root %S\n",
                (unsigned long)removed, g_root_registry.entries[i].root_id);
        }
    }
    return TRUE;
}

static void WINAPI service_main(DWORD argc, LPWSTR *argv)
{
    PSID expected = NULL, svc = NULL;
    PSECURITY_DESCRIPTOR psd = NULL;
    HANDLE pipe = INVALID_HANDLE_VALUE;
    HANDLE roots_policy_gate = NULL;
    BOOL roots_policy_gate_abandoned = FALSE;
    RAYA_ROOT_HANDLE_CONFIG root_configs[RAYA_ROOT_REGISTRY_MAX_ROOTS];
    char root_ids[RAYA_ROOT_REGISTRY_MAX_ROOTS][RAYA_MAX_ROOT_ID_BYTES + 1u];
    HANDLE opened_roots[RAYA_ROOT_REGISTRY_MAX_ROOTS];
    size_t configured_root_count = 0;
    ULONGLONG configured_root_generation = 0;
    DWORD startup_error = ERROR_GEN_FAILURE;
    DWORD shutdown_error = NO_ERROR;

    (void)argc;
    (void)argv;
    g_status_handle = RegisterServiceCtrlHandlerW(SERVICE_NAME, control);
    if (g_status_handle == NULL) {
        err(L"RegisterServiceCtrlHandlerW", GetLastError());
        return;
    }

    ZeroMemory(&g_status, sizeof(g_status));
    g_status.dwServiceType = SERVICE_WIN32_OWN_PROCESS;
    ZeroMemory(root_configs, sizeof(root_configs));
    for (size_t i = 0; i < RAYA_ROOT_REGISTRY_MAX_ROOTS; ++i)
        opened_roots[i] = INVALID_HANDLE_VALUE;

    if (!report_service_status(SERVICE_START_PENDING, NO_ERROR, 10000))
        goto failed;
    if (!DuplicateHandle(GetCurrentProcess(), GetCurrentThread(),
            GetCurrentProcess(), &g_service_thread, THREAD_TERMINATE, FALSE, 0))
        goto failed;

    if (!lookup_sid(SERVICE_ACCOUNT, &svc))
        goto failed;
    g_service_sid = svc;
    if (!verify_service_identity(svc))
        goto failed;
    if (!acquire_roots_policy_gate(svc, &roots_policy_gate,
            &roots_policy_gate_abandoned))
        goto failed;
    (void)roots_policy_gate_abandoned;
    if (!report_service_status(SERVICE_START_PENDING, NO_ERROR, 10000))
        goto failed;

    if (!open_and_pin_programdata() ||
        !open_and_pin_config(g_programdata_handle, svc))
        goto failed;
    if (!report_service_status(SERVICE_START_PENDING, NO_ERROR, 10000))
        goto failed;

    if (!read_policy_from_config(g_config_handle, svc, &expected) ||
        !read_roots_from_config(g_config_handle, g_programdata_handle, svc,
            expected, root_configs, root_ids, opened_roots,
            &configured_root_count, &configured_root_generation))
        goto failed;

    if (!raya_root_registry_init_secure_handles(&g_root_registry,
            root_configs, configured_root_count, svc, expected)) {
        DWORD error = GetLastError();
        for (size_t i = 0; i < configured_root_count; ++i) {
            if (opened_roots[i] != INVALID_HANDLE_VALUE) {
                (void)raya_close_owned_handle_deferred(&opened_roots[i]);
                opened_roots[i] = INVALID_HANDLE_VALUE;
            }
        }
        SetLastError(error);
        goto failed;
    }

    g_root_registry_generation = configured_root_generation;
    {
        wchar_t generation_message[96];
        _snwprintf_s(generation_message, ARRAYSIZE(generation_message), _TRUNCATE,
            L"Raya Broker roots.policy generation=%016llx\\n",
            (unsigned long long)g_root_registry_generation);
        OutputDebugStringW(generation_message);
    }
    if (!raya_snapshot_manager_init(&g_snapshot_manager, g_config_handle, svc))
        goto failed;
    if (!cleanup_mutation_orphans_all_roots(svc))
        goto failed;

    g_root_handle = opened_roots[0];
    opened_roots[0] = INVALID_HANDLE_VALUE;
    for (size_t i = 1; i < configured_root_count; ++i) {
        if (opened_roots[i] != INVALID_HANDLE_VALUE) {
            (void)raya_close_owned_handle_deferred(&opened_roots[i]);
            opened_roots[i] = INVALID_HANDLE_VALUE;
        }
    }

    LPWSTR svctext = NULL, usertext = NULL;
    if (!ConvertSidToStringSidW(svc, &svctext))
        goto failed;
    if (!ConvertSidToStringSidW(expected, &usertext)) {
        LocalFree(svctext);
        goto failed;
    }
    wchar_t sddl[512];
    _snwprintf_s(sddl, ARRAYSIZE(sddl), _TRUNCATE,
        L"D:P(A;;GA;;;SY)(A;;GA;;;%ls)(A;;GRGW;;;%ls)", svctext, usertext);
    LocalFree(usertext);
    LocalFree(svctext);
    if (!ConvertStringSecurityDescriptorToSecurityDescriptorW(
            sddl, SDDL_REVISION_1, &psd, NULL))
        goto failed;

    g_stop_event = CreateEventW(NULL, TRUE, FALSE, NULL);
    if (g_stop_event == NULL)
        goto failed;
    SECURITY_ATTRIBUTES sa = { sizeof(sa), psd, FALSE };
    pipe = CreateNamedPipeW(PIPE_NAME,
        PIPE_ACCESS_DUPLEX | FILE_FLAG_FIRST_PIPE_INSTANCE | FILE_FLAG_OVERLAPPED,
        PIPE_TYPE_MESSAGE | PIPE_READMODE_MESSAGE | PIPE_WAIT |
            PIPE_REJECT_REMOTE_CLIENTS,
        1, RAYA_FRAME_WIRE_CAPACITY, RAYA_FRAME_WIRE_CAPACITY, 1000, &sa);
    if (pipe == INVALID_HANDLE_VALUE)
        goto failed;

    if (!report_service_status(SERVICE_RUNNING, NO_ERROR, 0))
        goto failed;

    while (WaitForSingleObject(g_stop_event, 0) == WAIT_TIMEOUT) {
        BOOL connected = connect_with_poll(pipe);
        if (connected && WaitForSingleObject(g_stop_event, 0) == WAIT_TIMEOUT)
            serve_one(pipe, expected);
        if (!raya_drain_deferred_handle_cleanup())
            err(L"reap deferred Broker HANDLE cleanup", GetLastError());
        if (!raya_root_registry_drain_deferred_contexts(&g_root_registry))
            err(L"reap deferred Broker request contexts", GetLastError());
        DisconnectNamedPipe(pipe);
        raya_snapshot_reap(&g_snapshot_manager);
    }

    if (pipe != INVALID_HANDLE_VALUE) {
        (void)raya_close_owned_handle_deferred(&pipe);
        pipe = INVALID_HANDLE_VALUE;
    }
    if (!report_service_status(SERVICE_STOP_PENDING, NO_ERROR, 15000)) {
        DWORD error = GetLastError();
        if (error == NO_ERROR) error = ERROR_GEN_FAILURE;
        if (shutdown_error == NO_ERROR) shutdown_error = error;
        err(L"report STOP_PENDING during shutdown", error);
    }

    if (g_snapshot_manager.initialized &&
        !raya_snapshot_manager_shutdown(&g_snapshot_manager)) {
        DWORD error = GetLastError();
        if (error == NO_ERROR) error = ERROR_GEN_FAILURE;
        if (shutdown_error == NO_ERROR) shutdown_error = error;
        err(L"shutdown snapshot manager", error);
    }
    if (!report_service_status(SERVICE_STOP_PENDING, NO_ERROR, 15000)) {
        DWORD error = GetLastError();
        if (error == NO_ERROR) error = ERROR_GEN_FAILURE;
        if (shutdown_error == NO_ERROR) shutdown_error = error;
        err(L"report STOP_PENDING after snapshot shutdown", error);
    }

    if (g_root_registry.initialized && !cleanup_mutation_orphans_all_roots(svc)) {
        DWORD error = GetLastError();
        if (error == NO_ERROR) error = ERROR_GEN_FAILURE;
        if (shutdown_error == NO_ERROR) shutdown_error = error;
        err(L"cleanup mutation staging on shutdown", error);
    }
    if (!raya_drain_deferred_handle_cleanup()) {
        DWORD error = GetLastError();
        if (error == NO_ERROR) error = ERROR_GEN_FAILURE;
        if (shutdown_error == NO_ERROR) shutdown_error = error;
        err(L"drain deferred mutation HANDLE cleanup", error);
    }
    if (g_root_registry.initialized && !raya_root_registry_close(&g_root_registry)) {
        DWORD error = GetLastError();
        if (error == NO_ERROR) error = ERROR_GEN_FAILURE;
        if (shutdown_error == NO_ERROR) shutdown_error = error;
        err(L"close root registry", error);
    }

    if (g_stop_event != NULL) (void)raya_close_owned_handle_deferred(&g_stop_event);
    g_stop_event = NULL;
    if (g_service_thread != NULL) (void)raya_close_owned_handle_deferred(&g_service_thread);
    g_service_thread = NULL;
    if (g_root_handle != INVALID_HANDLE_VALUE) (void)raya_close_owned_handle_deferred(&g_root_handle);
    g_root_handle = INVALID_HANDLE_VALUE;
    if (g_config_handle != INVALID_HANDLE_VALUE) (void)raya_close_owned_handle_deferred(&g_config_handle);
    g_config_handle = INVALID_HANDLE_VALUE;
    if (g_programdata_handle != INVALID_HANDLE_VALUE) (void)raya_close_owned_handle_deferred(&g_programdata_handle);
    g_programdata_handle = INVALID_HANDLE_VALUE;
    if (psd != NULL) LocalFree(psd);
    if (expected != NULL) LocalFree(expected);
    if (svc != NULL) LocalFree(svc);
    g_service_sid = NULL;
    if (!release_roots_policy_gate(&roots_policy_gate)) {
        DWORD error = GetLastError();
        if (shutdown_error == NO_ERROR)
            shutdown_error = error != ERROR_SUCCESS ? error : ERROR_GEN_FAILURE;
        err(L"release roots.policy startup/update gate", error);
    }

    if (!report_service_status(SERVICE_STOPPED, shutdown_error, 0))
        err(L"report STOPPED after shutdown", GetLastError());
    return;

failed:
    startup_error = GetLastError();
    if (startup_error == ERROR_SUCCESS)
        startup_error = ERROR_GEN_FAILURE;
    if (pipe != INVALID_HANDLE_VALUE)
        (void)raya_close_owned_handle_deferred(&pipe);
    if (g_snapshot_manager.initialized &&
        !raya_snapshot_manager_shutdown(&g_snapshot_manager))
        err(L"shutdown snapshot manager after startup failure", GetLastError());
    if (g_root_registry.initialized &&
        !cleanup_mutation_orphans_all_roots(svc))
        err(L"cleanup mutation staging after startup failure", GetLastError());
    if (!raya_drain_deferred_handle_cleanup()) {
        DWORD error = GetLastError();
        if (error == NO_ERROR) error = ERROR_GEN_FAILURE;
        if (shutdown_error == NO_ERROR) shutdown_error = error;
        err(L"drain deferred mutation HANDLE cleanup", error);
    }
    if (g_root_registry.initialized &&
        !raya_root_registry_close(&g_root_registry))
        err(L"close root registry after startup failure", GetLastError());

    for (size_t i = 0; i < RAYA_ROOT_REGISTRY_MAX_ROOTS; ++i) {
        if (opened_roots[i] != INVALID_HANDLE_VALUE) {
            (void)raya_close_owned_handle_deferred(&opened_roots[i]);
            opened_roots[i] = INVALID_HANDLE_VALUE;
        }
    }
    if (g_stop_event != NULL) (void)raya_close_owned_handle_deferred(&g_stop_event);
    g_stop_event = NULL;
    if (g_root_handle != INVALID_HANDLE_VALUE) (void)raya_close_owned_handle_deferred(&g_root_handle);
    g_root_handle = INVALID_HANDLE_VALUE;
    if (g_config_handle != INVALID_HANDLE_VALUE) (void)raya_close_owned_handle_deferred(&g_config_handle);
    g_config_handle = INVALID_HANDLE_VALUE;
    if (g_programdata_handle != INVALID_HANDLE_VALUE) (void)raya_close_owned_handle_deferred(&g_programdata_handle);
    g_programdata_handle = INVALID_HANDLE_VALUE;
    if (g_service_thread != NULL) (void)raya_close_owned_handle_deferred(&g_service_thread);
    g_service_thread = NULL;
    if (psd != NULL) LocalFree(psd);
    if (expected != NULL) LocalFree(expected);
    if (svc != NULL) LocalFree(svc);
    g_service_sid = NULL;
    if (!release_roots_policy_gate(&roots_policy_gate))
        err(L"release roots.policy gate after startup failure", GetLastError());

    if (!report_service_status(SERVICE_STOPPED, startup_error, 0))
        err(L"report STOPPED after startup failure", GetLastError());
}

static BOOL cleanup_set_access(const wchar_t *path,PSID user){
    DWORD e=SetNamedSecurityInfoW((LPWSTR)path,SE_FILE_OBJECT,OWNER_SECURITY_INFORMATION,user,NULL,NULL,NULL);
    if(e!=ERROR_SUCCESS){wprintf(L"cleanup failed owner: %ls\\n",path);err(L"cleanup owner",e);return FALSE;}
    DWORD z=sizeof(ACL)+(DWORD)sizeof(ACCESS_ALLOWED_ACE)+GetLengthSid(user)-sizeof(DWORD);
    PACL a=(PACL)LocalAlloc(LMEM_FIXED,z);
    if(!a||!InitializeAcl(a,z,ACL_REVISION)||!AddAccessAllowedAce(a,ACL_REVISION,FILE_ALL_ACCESS,user)){
        if(a)LocalFree(a);wprintf(L"cleanup failed ACL allocation: %ls\\n",path);return FALSE;
    }
    e=SetNamedSecurityInfoW((LPWSTR)path,SE_FILE_OBJECT,DACL_SECURITY_INFORMATION,NULL,NULL,a,NULL);
    LocalFree(a);
    if(e!=ERROR_SUCCESS){wprintf(L"cleanup failed DACL: %ls\\n",path);err(L"cleanup DACL",e);return FALSE;}
    return TRUE;
}
static BOOL cleanup_one(const wchar_t *path,BOOL dir,PSID user){
    if(!cleanup_set_access(path,user))return FALSE;
    BOOL removed=dir?RemoveDirectoryW(path):DeleteFileW(path);
    if(!removed){wprintf(L"cleanup failed remove: %ls\\n",path);err(L"cleanup remove",GetLastError());return FALSE;}
    return TRUE;
}
/* Only remove the known private snapshot layout. Never recurse through
   directories or reparse points found inside a snapshot directory. */
static BOOL cleanup_snapshot_directory(const wchar_t *path,PSID user){
    wchar_t pattern[MAX_PATH],child[MAX_PATH];
    WIN32_FIND_DATAW data;HANDLE find=INVALID_HANDLE_VALUE;BOOL ok=FALSE;
    if(!cleanup_set_access(path,user))return FALSE;
    if(swprintf_s(pattern,ARRAYSIZE(pattern),L"%ls\\*",path)<0)goto done;
    find=FindFirstFileW(pattern,&data);
    if(find==INVALID_HANDLE_VALUE){err(L"cleanup enumerate snapshot directory",GetLastError());goto done;}
    do{
        if(wcscmp(data.cFileName,L".")==0||wcscmp(data.cFileName,L"..")==0)continue;
        if((data.dwFileAttributes&(FILE_ATTRIBUTE_DIRECTORY|FILE_ATTRIBUTE_REPARSE_POINT))!=0 ||
           wcsncmp(data.cFileName,L"snapshot-",9)!=0 ||
           wcslen(data.cFileName)!=9+32+4 ||
           _wcsicmp(data.cFileName+wcslen(data.cFileName)-4,L".bin")!=0){
            wprintf(L"cleanup refused unexpected snapshot entry: %ls\\n",data.cFileName);goto done;
        }
        for(size_t i=9;i<9+32;i++){
            wchar_t c=data.cFileName[i];
            if(!((c>=L'0'&&c<=L'9')||(c>=L'a'&&c<=L'f')||(c>=L'A'&&c<=L'F'))){
                wprintf(L"cleanup refused invalid snapshot filename: %ls\\n",data.cFileName);goto done;
            }
        }
        if(swprintf_s(child,ARRAYSIZE(child),L"%ls\\%ls",path,data.cFileName)<0)goto done;
        if(!cleanup_one(child,FALSE,user))goto done;
    }while(FindNextFileW(find,&data));
    if(GetLastError()!=ERROR_NO_MORE_FILES){err(L"cleanup enumerate snapshot entries",GetLastError());goto done;}
    if(!FindClose(find)){find=INVALID_HANDLE_VALUE;err(L"cleanup close snapshot enumeration",GetLastError());goto done;}
    find=INVALID_HANDLE_VALUE;
    if(!RemoveDirectoryW(path)){err(L"cleanup remove snapshot directory",GetLastError());goto done;}
    ok=TRUE;
done:
    if(find!=INVALID_HANDLE_VALUE)FindClose(find);
    return ok;
}
static BOOL cleanup_snapshot_directories(PSID user){
    wchar_t pattern[MAX_PATH],path[MAX_PATH];WIN32_FIND_DATAW data;
    HANDLE find=INVALID_HANDLE_VALUE;BOOL ok=FALSE;
    if(swprintf_s(pattern,ARRAYSIZE(pattern),L"%ls\\read-snapshots-*",CONFIG_PATH)<0)return FALSE;
    find=FindFirstFileW(pattern,&data);
    if(find==INVALID_HANDLE_VALUE){
        DWORD e=GetLastError();
        if(e==ERROR_FILE_NOT_FOUND||e==ERROR_PATH_NOT_FOUND)return TRUE;
        err(L"cleanup find snapshot directories",e);return FALSE;
    }
    do{
        if((data.dwFileAttributes&FILE_ATTRIBUTE_DIRECTORY)==0 ||
           (data.dwFileAttributes&FILE_ATTRIBUTE_REPARSE_POINT)!=0 ||
           wcslen(data.cFileName)!=15+32 ||
           wcsncmp(data.cFileName,L"read-snapshots-",15)!=0){
            wprintf(L"cleanup refused unexpected config entry: %ls\\n",data.cFileName);goto done;
        }
        for(size_t i=15;i<15+32;i++){
            wchar_t c=data.cFileName[i];
            if(!((c>=L'0'&&c<=L'9')||(c>=L'a'&&c<=L'f')||(c>=L'A'&&c<=L'F'))){
                wprintf(L"cleanup refused invalid snapshot directory name: %ls\\n",data.cFileName);goto done;
            }
        }
        if(swprintf_s(path,ARRAYSIZE(path),L"%ls\\%ls",CONFIG_PATH,data.cFileName)<0)goto done;
        if(!cleanup_snapshot_directory(path,user))goto done;
    }while(FindNextFileW(find,&data));
    if(GetLastError()!=ERROR_NO_MORE_FILES){err(L"cleanup enumerate snapshot directories",GetLastError());goto done;}
    ok=TRUE;
done:
    if(find!=INVALID_HANDLE_VALUE)FindClose(find);
    return ok;
}
/* Remove only the two fixed disposable acceptance trees. Never follow reparse
   points; enforce a depth bound and delete entries one at a time. */
static BOOL cleanup_known_test_tree(const wchar_t *path, PSID user, unsigned depth)
{
    DWORD attrs = GetFileAttributesW(path);
    wchar_t pattern[MAX_PATH], child[MAX_PATH];
    WIN32_FIND_DATAW data;
    HANDLE find = INVALID_HANDLE_VALUE;
    BOOL ok = FALSE;
    if (attrs == INVALID_FILE_ATTRIBUTES) {
        DWORD e = GetLastError();
        return e == ERROR_FILE_NOT_FOUND || e == ERROR_PATH_NOT_FOUND;
    }
    if (depth > 12u || (attrs & FILE_ATTRIBUTE_REPARSE_POINT) != 0) {
        SetLastError(ERROR_ACCESS_DENIED);
        return FALSE;
    }
    if ((attrs & FILE_ATTRIBUTE_DIRECTORY) == 0)
        return cleanup_one(path, FALSE, user);
    if (!cleanup_set_access(path, user) ||
        swprintf_s(pattern, ARRAYSIZE(pattern), L"%ls\\*", path) < 0)
        return FALSE;
    find = FindFirstFileW(pattern, &data);
    if (find == INVALID_HANDLE_VALUE) {
        DWORD e = GetLastError();
        if (e == ERROR_FILE_NOT_FOUND) return cleanup_one(path, TRUE, user);
        SetLastError(e);
        return FALSE;
    }
    do {
        if (wcscmp(data.cFileName, L".") == 0 ||
            wcscmp(data.cFileName, L"..") == 0)
            continue;
        if (swprintf_s(child, ARRAYSIZE(child), L"%ls\\%ls", path,
                data.cFileName) < 0)
            goto done;
        if (!cleanup_known_test_tree(child, user, depth + 1u))
            goto done;
    } while (FindNextFileW(find, &data));
    if (GetLastError() != ERROR_NO_MORE_FILES)
        goto done;
    if (!FindClose(find)) { find = INVALID_HANDLE_VALUE; goto done; }
    find = INVALID_HANDLE_VALUE;
    ok = cleanup_one(path, TRUE, user);
done:
    if (find != INVALID_HANDLE_VALUE) FindClose(find);
    return ok;
}
static BOOL cleanup_guid_name(const wchar_t *name, const wchar_t *prefix,
    const wchar_t *suffix)
{
    size_t prefix_length = wcslen(prefix);
    size_t suffix_length = wcslen(suffix);
    size_t name_length = wcslen(name);
    const wchar_t *guid;
    if (name_length != prefix_length + 36u + suffix_length ||
        wcsncmp(name, prefix, prefix_length) != 0 ||
        (suffix_length != 0u &&
            _wcsicmp(name + prefix_length + 36u, suffix) != 0))
        return FALSE;
    guid = name + prefix_length;
    for (size_t i = 0; i < 36u; ++i) {
        wchar_t c = guid[i];
        if (i == 8u || i == 13u || i == 18u || i == 23u) {
            if (c != L'-') return FALSE;
        } else if (!((c >= L'0' && c <= L'9') ||
                     (c >= L'a' && c <= L'f') ||
                     (c >= L'A' && c <= L'F'))) {
            return FALSE;
        }
    }
    return TRUE;
}

static BOOL cleanup_context_name(const wchar_t *name)
{
    static const wchar_t *const operations[] = {
        L"read_tail", L"get_file_info", L"list_directory",
        L"read_multiple_files", L"create_snapshot"
    };
    wchar_t prefix[64];
    for (size_t i = 0; i < ARRAYSIZE(operations); ++i) {
        if (swprintf_s(prefix, ARRAYSIZE(prefix),
                L"disconnect-context-%ls-", operations[i]) < 0)
            return FALSE;
        if (cleanup_guid_name(name, prefix, L""))
            return TRUE;
    }
    return FALSE;
}

/* Clean only exact UUID-named outputs produced by the real-service
   disconnect acceptance. Unknown disconnect entries and reparse points
   remain untouched and make cleanup fail closed. */
static BOOL cleanup_disconnect_acceptance_artifacts(PSID user)
{
    wchar_t pattern[MAX_PATH], child[MAX_PATH];
    WIN32_FIND_DATAW data;
    HANDLE find = INVALID_HANDLE_VALUE;
    BOOL ok = FALSE;
    if (swprintf_s(pattern, ARRAYSIZE(pattern), L"%ls\\disconnect-*",
            ROOT_PATH) < 0)
        return FALSE;
    find = FindFirstFileW(pattern, &data);
    if (find == INVALID_HANDLE_VALUE) {
        DWORD e = GetLastError();
        return e == ERROR_FILE_NOT_FOUND || e == ERROR_PATH_NOT_FOUND;
    }
    do {
        BOOL is_snapshot = _wcsicmp(data.cFileName, L"disconnect-snapshot") == 0;
        BOOL is_create = cleanup_guid_name(data.cFileName,
            L"disconnect-create-", L"");
        BOOL is_write = cleanup_guid_name(data.cFileName,
            L"disconnect-write-", L".txt");
        BOOL is_chunk = cleanup_guid_name(data.cFileName,
            L"disconnect-chunk-", L".txt");
        BOOL is_read = cleanup_guid_name(data.cFileName,
            L"disconnect-read-", L".bin");
        BOOL is_move_source = cleanup_guid_name(data.cFileName,
            L"disconnect-move-source-", L".txt");
        BOOL is_move_destination = cleanup_guid_name(data.cFileName,
            L"disconnect-move-destination-", L".txt");
        BOOL is_context = cleanup_context_name(data.cFileName);
        DWORD attrs = data.dwFileAttributes;
        if (!(is_snapshot || is_create || is_write || is_chunk || is_read || is_move_source || is_move_destination || is_context)) {
            if (wcsncmp(data.cFileName, L"disconnect-", 11u) == 0) {
                wprintf(L"cleanup refused unexpected disconnect entry: %ls\\n",
                    data.cFileName);
                goto done;
            }
            continue;
        }
        if ((attrs & FILE_ATTRIBUTE_REPARSE_POINT) != 0 ||
            (((is_create || is_snapshot || is_context) && (attrs & FILE_ATTRIBUTE_DIRECTORY) == 0) ||
             (!(is_create || is_snapshot || is_context) && (attrs & FILE_ATTRIBUTE_DIRECTORY) != 0))) {
            wprintf(L"cleanup refused disconnect entry with unexpected type: %ls\\n",
                data.cFileName);
            SetLastError(ERROR_ACCESS_DENIED);
            goto done;
        }
        if (swprintf_s(child, ARRAYSIZE(child), L"%ls\\%ls",
                ROOT_PATH, data.cFileName) < 0)
            goto done;
        if (is_create || is_snapshot || is_context) {
            if (!cleanup_known_test_tree(child, user, 0u))
                goto done;
        } else if (!cleanup_one(child, FALSE, user)) {
            goto done;
        }
    } while (FindNextFileW(find, &data));
    if (GetLastError() != ERROR_NO_MORE_FILES)
        goto done;
    ok = TRUE;
done:
    if (find != INVALID_HANDLE_VALUE) FindClose(find);
    return ok;
}
static BOOL cleanup_fixture(void){
    HANDLE t=NULL;PSID user=NULL;DWORD s=0;BOOL ok=FALSE;
    if(!current_user(&user,&s)){wprintf(L"cleanup init failed: current_user\\n");err(L"cleanup current_user",GetLastError());goto done;}
    if(!OpenProcessToken(GetCurrentProcess(),TOKEN_ADJUST_PRIVILEGES|TOKEN_QUERY,&t)){wprintf(L"cleanup init failed: OpenProcessToken\\n");err(L"cleanup OpenProcessToken",GetLastError());goto done;}
    if(!set_privilege(t,SE_RESTORE_NAME)){wprintf(L"cleanup init failed: enable SeRestorePrivilege\\n");err(L"cleanup SeRestorePrivilege",GetLastError());goto done;}
    if(GetFileAttributesW(ROOTS_POLICY_PATH)!=INVALID_FILE_ATTRIBUTES&&!cleanup_one(ROOTS_POLICY_PATH,FALSE,user))goto done;
    if(GetFileAttributesW(POLICY_PATH)!=INVALID_FILE_ATTRIBUTES&&!cleanup_one(POLICY_PATH,FALSE,user))goto done;
    if(GetFileAttributesW(CONFIG_PATH)!=INVALID_FILE_ATTRIBUTES){
        /* Remove only the two fixed roots.policy transaction artifacts. */
        if(GetFileAttributesW(CONFIG_PATH L"\\roots.policy.candidate")!=INVALID_FILE_ATTRIBUTES &&
           !cleanup_one(CONFIG_PATH L"\\roots.policy.candidate",FALSE,user))goto done;
        if(GetFileAttributesW(CONFIG_PATH L"\\roots.policy.backup")!=INVALID_FILE_ATTRIBUTES &&
           !cleanup_one(CONFIG_PATH L"\\roots.policy.backup",FALSE,user))goto done;
        if(!cleanup_snapshot_directories(user))goto done;
        /* Remove only the fixed diagnostic file created by this acceptance runner. */
        if(GetFileAttributesW(CONFIG_PATH L"\\mutation-diagnostic.txt")!=INVALID_FILE_ATTRIBUTES &&
           !cleanup_one(CONFIG_PATH L"\\mutation-diagnostic.txt",FALSE,user))goto done;
        if(!cleanup_one(CONFIG_PATH,TRUE,user))goto done;
    }
    if(GetFileAttributesW(PAYLOAD_PATH)!=INVALID_FILE_ATTRIBUTES&&!cleanup_one(PAYLOAD_PATH,FALSE,user))goto done;
    if(!cleanup_known_test_tree(ROOT_PATH L"\\broker-mutation-acceptance",user,0u))goto done;
    if(!cleanup_known_test_tree(ROOT_PATH L"\\mcp-mutation-acceptance",user,0u))goto done;
    if(!cleanup_known_test_tree(ROOT_PATH L"\\search-cap-acceptance",user,0u))goto done;
    if(!cleanup_known_test_tree(ROOT_PATH L"\\search-deadline-acceptance",user,0u))goto done;
    if(!cleanup_disconnect_acceptance_artifacts(user))goto done;
    if(GetFileAttributesW(ROOT_PATH L"\\batch-second.txt")!=INVALID_FILE_ATTRIBUTES&&!cleanup_one(ROOT_PATH L"\\batch-second.txt",FALSE,user))goto done;
    for (unsigned i = 0; i < 5u; ++i) {
        wchar_t batch_path[MAX_PATH];
        if (swprintf_s(batch_path, ARRAYSIZE(batch_path), L"%ls\\batch-limit-%u.bin", ROOT_PATH, i) < 0)
            goto done;
        if (GetFileAttributesW(batch_path) != INVALID_FILE_ATTRIBUTES &&
            !cleanup_one(batch_path, FALSE, user))
            goto done;
    }
    if(GetFileAttributesW(ROOT_PATH L"\\batch-oversized.bin")!=INVALID_FILE_ATTRIBUTES&&!cleanup_one(ROOT_PATH L"\\batch-oversized.bin",FALSE,user))goto done;
    /* Remove the disposable junction itself; never recurse into its target. */
    if(GetFileAttributesW(ROOT_PATH L"\\dir-test\\reparse-link")!=INVALID_FILE_ATTRIBUTES &&
       !RemoveDirectoryW(ROOT_PATH L"\\dir-test\\reparse-link")) goto done;
    if(GetFileAttributesW(ROOT_PATH L"\\dir-test\\nested\\deep.txt")!=INVALID_FILE_ATTRIBUTES &&
       !cleanup_one(ROOT_PATH L"\\dir-test\\nested\\deep.txt",FALSE,user))goto done;
    if(GetFileAttributesW(ROOT_PATH L"\\dir-test\\.hidden-only.txt")!=INVALID_FILE_ATTRIBUTES &&
       !cleanup_one(ROOT_PATH L"\\dir-test\\.hidden-only.txt",FALSE,user))goto done;
    if(GetFileAttributesW(ROOT_PATH L"\\dir-test\\extension-only.log")!=INVALID_FILE_ATTRIBUTES &&
       !cleanup_one(ROOT_PATH L"\\dir-test\\extension-only.log",FALSE,user))goto done;
    if(GetFileAttributesW(ROOT_PATH L"\\dir-test\\denied")!=INVALID_FILE_ATTRIBUTES &&
       !cleanup_one(ROOT_PATH L"\\dir-test\\denied",TRUE,user))goto done;
    if(GetFileAttributesW(ROOT_PATH L"\\dir-test\\nested")!=INVALID_FILE_ATTRIBUTES &&
       !cleanup_one(ROOT_PATH L"\\dir-test\\nested",TRUE,user))goto done;
    if(GetFileAttributesW(ROOT_PATH L"\\dir-test")!=INVALID_FILE_ATTRIBUTES &&
       !cleanup_one(ROOT_PATH L"\\dir-test",TRUE,user))goto done;
    if(GetFileAttributesW(ROOT2_PATH L"\\search-reparse-target\\marker.txt")!=INVALID_FILE_ATTRIBUTES &&
       !cleanup_one(ROOT2_PATH L"\\search-reparse-target\\marker.txt",FALSE,user))goto done;
    if(GetFileAttributesW(ROOT2_PATH L"\\search-reparse-target")!=INVALID_FILE_ATTRIBUTES &&
       !cleanup_one(ROOT2_PATH L"\\search-reparse-target",TRUE,user))goto done;
    if(GetFileAttributesW(ROOT_PATH L"\\search-hardlink-alias.txt")!=INVALID_FILE_ATTRIBUTES &&
       !cleanup_one(ROOT_PATH L"\\search-hardlink-alias.txt",FALSE,user))goto done;
    if(GetFileAttributesW(ROOT_PATH L"\\search-hardlink.txt")!=INVALID_FILE_ATTRIBUTES &&
       !cleanup_one(ROOT_PATH L"\\search-hardlink.txt",FALSE,user))goto done;
    if(GetFileAttributesW(ROOT_PATH L"\\search-oversized.txt")!=INVALID_FILE_ATTRIBUTES &&
       !cleanup_one(ROOT_PATH L"\\search-oversized.txt",FALSE,user))goto done;
    if(GetFileAttributesW(ROOT_PATH L"\\search-continuation.txt")!=INVALID_FILE_ATTRIBUTES &&
       !cleanup_one(ROOT_PATH L"\\search-continuation.txt",FALSE,user))goto done;
    if(GetFileAttributesW(ROOT_PATH L"\\tail-empty.txt")!=INVALID_FILE_ATTRIBUTES &&
       !cleanup_one(ROOT_PATH L"\\tail-empty.txt",FALSE,user))goto done;
    if(GetFileAttributesW(ROOT_PATH L"\\tail-boundary.txt")!=INVALID_FILE_ATTRIBUTES &&
       !cleanup_one(ROOT_PATH L"\\tail-boundary.txt",FALSE,user))goto done;
    if(GetFileAttributesW(ROOT_PATH L"\\batch-empty.txt")!=INVALID_FILE_ATTRIBUTES &&
       !cleanup_one(ROOT_PATH L"\\batch-empty.txt",FALSE,user))goto done;
    if(GetFileAttributesW(ROOT_PATH)!=INVALID_FILE_ATTRIBUTES&&!cleanup_one(ROOT_PATH,TRUE,user))goto done;
    if(GetFileAttributesW(ROOT2_PATH L"\\payload.txt")!=INVALID_FILE_ATTRIBUTES&&!cleanup_one(ROOT2_PATH L"\\payload.txt",FALSE,user))goto done;
    if(GetFileAttributesW(ROOT2_PATH)!=INVALID_FILE_ATTRIBUTES&&!cleanup_one(ROOT2_PATH,TRUE,user))goto done;
    if(GetFileAttributesW(OLD_PAYLOAD_PATH)!=INVALID_FILE_ATTRIBUTES&&!cleanup_one(OLD_PAYLOAD_PATH,FALSE,user))goto done;
    if(GetFileAttributesW(ROOT_OLD_PATH)!=INVALID_FILE_ATTRIBUTES&&!cleanup_one(ROOT_OLD_PATH,TRUE,user))goto done;
    if(GetFileAttributesW(BIN_EXE_PATH)!=INVALID_FILE_ATTRIBUTES&&!cleanup_one(BIN_EXE_PATH,FALSE,user))goto done;
    if(GetFileAttributesW(BIN_PATH)!=INVALID_FILE_ATTRIBUTES&&!cleanup_one(BIN_PATH,TRUE,user))goto done;
    wprintf(L"CLEANUP_COMPLETE\n");ok=TRUE;
done:if(t)(void)raya_close_owned_handle_deferred(&t);if(user)LocalFree(user);return ok;
}

static BOOL client_send_request(const raya_request *request)
{
    uint8_t payload[RAYA_MAX_FRAME_PAYLOAD], wire[RAYA_FRAME_WIRE_CAPACITY];
    size_t payload_length = 0, wire_length = 0;
    raya_frame_view frame;
    if (!raya_request_encode_payload(request, payload, sizeof(payload), &payload_length)) return FALSE;
    frame = (raya_frame_view){ RAYA_FRAME_REQUEST, 0, payload, (uint32_t)payload_length };
    return raya_frame_encode(&frame, wire, sizeof(wire), &wire_length) &&
        write_pipe_message(g_client_pipe, wire, (DWORD)wire_length);
}
static BOOL client_case(uint16_t operation, const char *root_id, const wchar_t *path,
                       uint32_t expected_error, BOOL valid_read, BOOL valid_roots)
{
    raya_request request; raya_response_rx rx;
    BYTE incoming[RAYA_FRAME_WIRE_CAPACITY], ack_wire[RAYA_FRAME_HEADER_SIZE + 4u];
    BYTE payload[MAX_PAYLOAD]; DWORD payload_length = 0;
    BOOL ok = TRUE;
    if (!WaitNamedPipeW(PIPE_NAME, 5000)) return FALSE;
    g_client_pipe = CreateFileW(PIPE_NAME, GENERIC_READ | GENERIC_WRITE, 0, NULL,
        OPEN_EXISTING, FILE_FLAG_OVERLAPPED | SECURITY_SQOS_PRESENT | SECURITY_IMPERSONATION, NULL);
    if (g_client_pipe == INVALID_HANDLE_VALUE) return FALSE;
    { DWORD mode = PIPE_READMODE_MESSAGE;
      if (!SetNamedPipeHandleState(g_client_pipe, &mode, NULL, NULL)) { (void)raya_close_owned_handle_deferred(&g_client_pipe); return FALSE; } }
    ZeroMemory(&request, sizeof(request)); request.operation = operation;
    if (root_id != NULL && strcpy_s(request.root_id, sizeof(request.root_id), root_id) != 0) ok = FALSE;
    if (path != NULL && wcscpy_s(request.relative_path, ARRAYSIZE(request.relative_path), path) != 0) ok = FALSE;
    if (operation == RAYA_OPERATION_READ_FILE_CHUNK) {
        if (root_id != NULL && strcmp(root_id, "archive") == 0) { request.offset = 40u; request.length = 64u; }
        else { request.offset = 7u; request.length = 13u; }
    }
    if (operation == RAYA_OPERATION_READ_FILE_TAIL) { request.length = 16u; }
    if (ok) ok = client_send_request(&request);
    raya_response_rx_init(&rx);
    while (ok) {
        raya_frame_view frame, ack; DWORD received = 0; size_t ack_length = 0;
        if (!read_pipe_message(g_client_pipe, incoming, sizeof(incoming), &received) ||
            !raya_frame_decode(incoming, received, &frame)) { ok = FALSE; break; }
        if (frame.type == RAYA_FRAME_ERROR) {
            raya_error_info error;
            uint8_t ack_payload[4];
            if (!raya_error_decode_frame(&frame, &error) || error.code != expected_error ||
                !raya_error_make_ack(&frame, ack_payload, &ack)) { ok = FALSE; break; }
            if (!raya_frame_encode(&ack, ack_wire, sizeof(ack_wire), &ack_length) ||
                !write_pipe_message(g_client_pipe, ack_wire, (DWORD)ack_length)) ok = FALSE;
            break;
        }
        if ((!valid_read && !valid_roots) || !raya_response_rx_accept(&rx, &frame)) { ok = FALSE; break; }
        if (frame.type == RAYA_FRAME_DATA) {
            if (payload_length + frame.payload_length > sizeof(payload)) { ok = FALSE; break; }
            memcpy(payload + payload_length, frame.payload, frame.payload_length);
            payload_length += frame.payload_length;
        }
        if (!raya_response_rx_make_ack(&rx, &ack) ||
            !raya_frame_encode(&ack, ack_wire, sizeof(ack_wire), &ack_length) ||
            !write_pipe_message(g_client_pipe, ack_wire, (DWORD)ack_length)) { ok = FALSE; break; }
        if (rx.ended) break;
    }
    if ((valid_read || valid_roots) && ok) {
        if (valid_read) {
            static const BYTE expected_payload[] = "Raya isolated Broker v2 pinned-root read-only fixture\n";
            static const BYTE expected_payload2[] = "Raya isolated Broker v2 second configured root\n";
            const BYTE *expected = (root_id != NULL && strcmp(root_id, "archive") == 0) ? expected_payload2 : expected_payload;
            size_t expected_length = (root_id != NULL && strcmp(root_id, "archive") == 0) ? sizeof(expected_payload2) - 1u : sizeof(expected_payload) - 1u;
            if (operation == RAYA_OPERATION_READ_FILE_CHUNK) {
                ULONGLONG chunk_total = 0, chunk_offset = 0;
                ULONGLONG requested = (root_id != NULL && strcmp(root_id, "archive") == 0) ? 64u : 13u;
                ULONGLONG expected_offset = (root_id != NULL && strcmp(root_id, "archive") == 0) ? 40u : 7u;
                size_t expected_chunk = expected_length - (size_t)expected_offset;
                if ((ULONGLONG)expected_chunk > requested) expected_chunk = (size_t)requested;
                if (payload_length >= 16u) {
                    memcpy(&chunk_total, payload, sizeof(chunk_total));
                    memcpy(&chunk_offset, payload + 8u, sizeof(chunk_offset));
                }
                ok = rx.ended && payload_length == 16u + expected_chunk && chunk_total == expected_length &&
                    chunk_offset == expected_offset && memcmp(payload + 16u, expected + expected_offset, expected_chunk) == 0;
            } else if (operation == RAYA_OPERATION_READ_FILE_TAIL) {
                ULONGLONG tail_total = 0, tail_offset = 0;
                if (payload_length == 32u) {
                    memcpy(&tail_total, payload, sizeof(tail_total));
                    memcpy(&tail_offset, payload + 8u, sizeof(tail_offset));
                }
                ok = rx.ended && payload_length == 32u &&
                    tail_total == expected_length && tail_offset == expected_length - 16u &&
                    memcmp(payload + 16u, expected + expected_length - 16u, 16u) == 0;
            } else if (operation == RAYA_OPERATION_GET_FILE_INFO) {
                ULONGLONG metadata_size = 0, metadata_links = 0;
                DWORD metadata_attributes = 0, metadata_flags = 0;
                if (payload_length == 48u) {
                    memcpy(&metadata_size, payload, sizeof(metadata_size));
                    memcpy(&metadata_links, payload + 8u, sizeof(metadata_links));
                    memcpy(&metadata_attributes, payload + 16u, sizeof(metadata_attributes));
                    memcpy(&metadata_flags, payload + 44u, sizeof(metadata_flags));
                }
                /* A regular file may also carry benign attributes such as
                 * NOT_CONTENT_INDEXED; reject only directory/reparse types. */
                ok = rx.ended && payload_length == 48u && metadata_size == expected_length &&
                    metadata_links == 1u &&
                    (metadata_attributes & (FILE_ATTRIBUTE_DIRECTORY | FILE_ATTRIBUTE_REPARSE_POINT)) == 0u &&
                    metadata_flags == 0u;
                if (!ok) {
                    wprintf(L"METADATA_DIAG ended=%u length=%lu size=%llu expected=%llu links=%llu attributes=0x%08lx flags=0x%08lx\\n",
                        rx.ended ? 1u : 0u, (unsigned long)payload_length,
                        (unsigned long long)metadata_size, (unsigned long long)expected_length,
                        (unsigned long long)metadata_links, (unsigned long)metadata_attributes,
                        (unsigned long)metadata_flags);
                }
            } else {
                ok = rx.ended && payload_length == expected_length && memcmp(payload, expected, expected_length) == 0;
            }
        } else {
            ok = rx.ended && payload_length == 18u && payload[0] == 2u &&
                payload[1] == 0u && payload[2] == 7u && memcmp(payload + 3, "fixture", 7u) == 0 &&
                payload[10] == 7u && memcmp(payload + 11, "archive", 7u) == 0;
        }
    }
    (void)raya_close_owned_handle_deferred(&g_client_pipe); g_client_pipe = INVALID_HANDLE_VALUE;
    return ok;
}
static BOOL client_snapshot_rpc(
    const raya_request *request, uint32_t expected_error,
    BYTE *payload, DWORD payload_capacity, DWORD *payload_length)
{
    raya_response_rx rx;
    BYTE incoming[RAYA_FRAME_WIRE_CAPACITY];
    BYTE ack_wire[RAYA_FRAME_HEADER_SIZE + 4u];
    BOOL ok = TRUE, saw_error = FALSE;
    DWORD collected = 0;
    if (payload_length) *payload_length = 0;
    if (!WaitNamedPipeW(PIPE_NAME, 5000)) return FALSE;
    g_client_pipe = CreateFileW(PIPE_NAME, GENERIC_READ | GENERIC_WRITE, 0, NULL,
        OPEN_EXISTING, FILE_FLAG_OVERLAPPED | SECURITY_SQOS_PRESENT | SECURITY_IMPERSONATION, NULL);
    if (g_client_pipe == INVALID_HANDLE_VALUE) return FALSE;
    { DWORD mode = PIPE_READMODE_MESSAGE;
      if (!SetNamedPipeHandleState(g_client_pipe, &mode, NULL, NULL)) {
          (void)raya_close_owned_handle_deferred(&g_client_pipe); g_client_pipe = INVALID_HANDLE_VALUE; return FALSE;
      } }
    ok = client_send_request(request);
    raya_response_rx_init(&rx);
    while (ok) {
        raya_frame_view frame, ack;
        DWORD received = 0;
        size_t ack_length = 0;
        if (!read_pipe_message(g_client_pipe, incoming, sizeof(incoming), &received) ||
            !raya_frame_decode(incoming, received, &frame)) { ok = FALSE; break; }
        if (frame.type == RAYA_FRAME_ERROR) {
            raya_error_info error;
            uint8_t ack_payload[4];
            if (!raya_error_decode_frame(&frame, &error) ||
                error.code != expected_error ||
                !raya_error_make_ack(&frame, ack_payload, &ack) ||
                !raya_frame_encode(&ack, ack_wire, sizeof(ack_wire), &ack_length) ||
                !write_pipe_message(g_client_pipe, ack_wire, (DWORD)ack_length)) {
                ok = FALSE;
            } else {
                saw_error = TRUE;
            }
            break;
        }
        if (expected_error != 0 || !raya_response_rx_accept(&rx, &frame)) {
            ok = FALSE; break;
        }
        if (frame.type == RAYA_FRAME_DATA) {
            if (frame.payload_length > payload_capacity - collected) {
                ok = FALSE; break;
            }
            memcpy(payload + collected, frame.payload, frame.payload_length);
            collected += frame.payload_length;
        }
        if (!raya_response_rx_make_ack(&rx, &ack) ||
            !raya_frame_encode(&ack, ack_wire, sizeof(ack_wire), &ack_length) ||
            !write_pipe_message(g_client_pipe, ack_wire, (DWORD)ack_length)) {
            ok = FALSE; break;
        }
        if (rx.ended) break;
    }
    if (expected_error != 0) ok = ok && saw_error;
    else ok = ok && rx.ended && !saw_error;
    if (ok && payload_length) *payload_length = collected;
    (void)raya_close_owned_handle_deferred(&g_client_pipe);
    g_client_pipe = INVALID_HANDLE_VALUE;
    return ok;
}

static BOOL client_snapshot_test(BOOL leave_open)
{
    static const BYTE expected[] =
        "Raya isolated Broker v2 pinned-root read-only fixture\n";
    raya_request request;
    BYTE response[MAX_PAYLOAD], token[RAYA_SNAPSHOT_TOKEN_BYTES];
    DWORD response_length = 0;
    ULONGLONG total_size = 0, response_size = 0, response_offset = 0;
    BOOL ok = TRUE;

    ZeroMemory(&request, sizeof(request));
    request.operation = RAYA_OPERATION_CREATE_READ_SNAPSHOT;
    strcpy_s(request.root_id, sizeof(request.root_id), "fixture");
    wcscpy_s(request.relative_path, ARRAYSIZE(request.relative_path), L"payload.txt");
    ok = client_snapshot_rpc(&request, 0, response, sizeof(response), &response_length) &&
        response_length == RAYA_SNAPSHOT_TOKEN_BYTES + 8u;
    if (!ok) goto done;
    memcpy(token, response, sizeof(token));
    memcpy(&total_size, response + RAYA_SNAPSHOT_TOKEN_BYTES, sizeof(total_size));
    if (total_size != sizeof(expected) - 1u) { ok = FALSE; goto done; }

    ZeroMemory(&request, sizeof(request));
    request.operation = RAYA_OPERATION_READ_SNAPSHOT_CHUNK;
    strcpy_s(request.root_id, sizeof(request.root_id), "archive");
    memcpy(request.snapshot_token, token, sizeof(token));
    request.offset = 0;
    request.length = 7;
    ok = client_snapshot_rpc(&request, RAYA_ERROR_ACCESS_DENIED,
        response, sizeof(response), &response_length);
    if (!ok) goto done;

    strcpy_s(request.root_id, sizeof(request.root_id), "fixture");
    ok = client_snapshot_rpc(&request, 0, response, sizeof(response), &response_length);
    if (!ok || response_length != 23u) { ok = FALSE; goto done; }
    memcpy(&response_size, response, sizeof(response_size));
    memcpy(&response_offset, response + 8u, sizeof(response_offset));
    ok = response_size == total_size && response_offset == 0 &&
        memcmp(response + 16u, expected, 7u) == 0;
    if (!ok) goto done;

    request.offset = 7;
    request.length = 11;
    ok = client_snapshot_rpc(&request, 0, response, sizeof(response), &response_length);
    if (!ok || response_length != 27u) { ok = FALSE; goto done; }
    memcpy(&response_size, response, sizeof(response_size));
    memcpy(&response_offset, response + 8u, sizeof(response_offset));
    ok = response_size == total_size && response_offset == 7 &&
        memcmp(response + 16u, expected + 7u, 11u) == 0;
    if (!ok) goto done;

    request.offset = total_size - 3u;
    request.length = 16;
    ok = client_snapshot_rpc(&request, 0, response, sizeof(response), &response_length);
    if (!ok || response_length != 19u) { ok = FALSE; goto done; }
    memcpy(&response_size, response, sizeof(response_size));
    memcpy(&response_offset, response + 8u, sizeof(response_offset));
    ok = response_size == total_size && response_offset == total_size - 3u &&
        memcmp(response + 16u, expected + total_size - 3u, 3u) == 0;
    if (!ok) goto done;

    request.offset = total_size;
    request.length = 16;
    ok = client_snapshot_rpc(&request, 0, response, sizeof(response), &response_length);
    if (!ok || response_length != 16u) { ok = FALSE; goto done; }
    memcpy(&response_size, response, sizeof(response_size));
    memcpy(&response_offset, response + 8u, sizeof(response_offset));
    ok = response_size == total_size && response_offset == total_size;
    if (!ok) goto done;

    request.offset = total_size + 1u;
    request.length = 1;
    ok = client_snapshot_rpc(&request, RAYA_ERROR_BAD_REQUEST,
        response, sizeof(response), &response_length);
    if (!ok) goto done;

    if (leave_open) {
        SecureZeroMemory(token, sizeof(token));
        wprintf(L"PASS authenticated Broker snapshot retained for forced-termination cleanup test\n");
        return TRUE;
    }

    ZeroMemory(&request, sizeof(request));
    request.operation = RAYA_OPERATION_CLOSE_READ_SNAPSHOT;
    strcpy_s(request.root_id, sizeof(request.root_id), "fixture");
    memcpy(request.snapshot_token, token, sizeof(token));
    ok = client_snapshot_rpc(&request, 0, response, sizeof(response), &response_length) &&
        response_length == 0;
    if (!ok) goto done;

    request.operation = RAYA_OPERATION_READ_SNAPSHOT_CHUNK;
    request.offset = 0;
    request.length = 1;
    ok = client_snapshot_rpc(&request, RAYA_ERROR_ACCESS_DENIED,
        response, sizeof(response), &response_length);
done:
    SecureZeroMemory(token, sizeof(token));
    wprintf(L"%ls authenticated Broker CREATE/READ/CLOSE immutable snapshot protocol\n",
        ok ? L"PASS" : L"FAIL");
    return ok;
}

#if RAYA_BROKER_TEST_MUTATION_RESPONSE_DELAY_MS > 0
static int client_mutation_response_event_watcher(void)
{
    SECURITY_ATTRIBUTES attributes;
    PSECURITY_DESCRIPTOR descriptor = NULL;
    HANDLE ready = NULL, done = NULL;
    int result = 2;
    if (!ConvertStringSecurityDescriptorToSecurityDescriptorW(
            L"D:P(A;;GA;;;SY)(A;;GA;;;AU)", SDDL_REVISION_1, &descriptor, NULL))
        goto cleanup;
    attributes.nLength = sizeof(attributes);
    attributes.lpSecurityDescriptor = descriptor;
    attributes.bInheritHandle = FALSE;
    ready = CreateEventW(&attributes, TRUE, FALSE, RAYA_MUTATION_TEST_READY_EVENT);
    done = CreateEventW(&attributes, TRUE, FALSE, RAYA_MUTATION_TEST_DONE_EVENT);
    if (ready == NULL || done == NULL || !ResetEvent(ready) || !ResetEvent(done))
        goto cleanup;
    wprintf(L"MUTATION_TEST_EVENTS_READY%c", (wchar_t)10);
    fflush(stdout);
    if (WaitForSingleObject(ready, 15000) != WAIT_OBJECT_0) goto cleanup;
    wprintf(L"MUTATION_RESPONSE_READY%c", (wchar_t)10);
    fflush(stdout);
    if (WaitForSingleObject(done, 15000) != WAIT_OBJECT_0) goto cleanup;
    wprintf(L"MUTATION_RESPONSE_DONE%c", (wchar_t)10);
    fflush(stdout);
    result = 0;
cleanup:
    if (ready != NULL) (void)raya_close_owned_handle_deferred(&ready);
    if (done != NULL) (void)raya_close_owned_handle_deferred(&done);
    if (descriptor != NULL) LocalFree(descriptor);
    return result;
}
#endif
#if RAYA_BROKER_TEST_SNAPSHOT_RESPONSE_DELAY_MS > 0
static int client_snapshot_response_event_watcher(void)
{
    SECURITY_ATTRIBUTES attributes;
    PSECURITY_DESCRIPTOR descriptor = NULL;
    HANDLE ready = NULL, done = NULL;
    int result = 2;
    if (!ConvertStringSecurityDescriptorToSecurityDescriptorW(
            L"D:P(A;;GA;;;SY)(A;;GA;;;AU)", SDDL_REVISION_1, &descriptor, NULL))
        goto cleanup;
    attributes.nLength = sizeof(attributes);
    attributes.lpSecurityDescriptor = descriptor;
    attributes.bInheritHandle = FALSE;
    ready = CreateEventW(&attributes, TRUE, FALSE, RAYA_SNAPSHOT_TEST_READY_EVENT);
    done = CreateEventW(&attributes, TRUE, FALSE, RAYA_SNAPSHOT_TEST_DONE_EVENT);
    if (ready == NULL || done == NULL || !ResetEvent(ready) || !ResetEvent(done))
        goto cleanup;
    wprintf(L"SNAPSHOT_TEST_EVENTS_READY%c", (wchar_t)10);
    fflush(stdout);
    if (WaitForSingleObject(ready, 15000) != WAIT_OBJECT_0) goto cleanup;
    wprintf(L"SNAPSHOT_RESPONSE_READY%c", (wchar_t)10);
    fflush(stdout);
    if (WaitForSingleObject(done, 15000) != WAIT_OBJECT_0) goto cleanup;
    wprintf(L"SNAPSHOT_RESPONSE_DONE%c", (wchar_t)10);
    fflush(stdout);
    result = 0;
cleanup:
    if (ready != NULL) (void)raya_close_owned_handle_deferred(&ready);
    if (done != NULL) (void)raya_close_owned_handle_deferred(&done);
    if (descriptor != NULL) LocalFree(descriptor);
    return result;
}
#endif

#if RAYA_BROKER_TEST_SNAPSHOT_RESPONSE_DELAY_MS > 0
static BOOL client_snapshot_drop_create_response_test(void)
{
    SECURITY_ATTRIBUTES attributes;
    PSECURITY_DESCRIPTOR descriptor = NULL;
    HANDLE ready = NULL, done = NULL;
    raya_request request;
    BOOL ok = FALSE;
    if (!ConvertStringSecurityDescriptorToSecurityDescriptorW(
            L"D:P(A;;GA;;;SY)(A;;GA;;;AU)", SDDL_REVISION_1, &descriptor, NULL))
        goto cleanup;
    attributes.nLength = sizeof(attributes);
    attributes.lpSecurityDescriptor = descriptor;
    attributes.bInheritHandle = FALSE;
    ready = CreateEventW(&attributes, TRUE, FALSE, RAYA_SNAPSHOT_TEST_READY_EVENT);
    done = CreateEventW(&attributes, TRUE, FALSE, RAYA_SNAPSHOT_TEST_DONE_EVENT);
    if (ready == NULL || done == NULL || !ResetEvent(ready) || !ResetEvent(done) ||
        !WaitNamedPipeW(PIPE_NAME, 5000)) goto cleanup;
    g_client_pipe = CreateFileW(PIPE_NAME, GENERIC_READ | GENERIC_WRITE, 0, NULL,
        OPEN_EXISTING, FILE_FLAG_OVERLAPPED | SECURITY_SQOS_PRESENT | SECURITY_IMPERSONATION, NULL);
    if (g_client_pipe == INVALID_HANDLE_VALUE) goto cleanup;
    {
        DWORD mode = PIPE_READMODE_MESSAGE;
        if (!SetNamedPipeHandleState(g_client_pipe, &mode, NULL, NULL)) goto cleanup;
    }
    ZeroMemory(&request, sizeof(request));
    request.operation = RAYA_OPERATION_CREATE_READ_SNAPSHOT;
    strcpy_s(request.root_id, sizeof(request.root_id), "fixture");
    wcscpy_s(request.relative_path, ARRAYSIZE(request.relative_path),
        L"disconnect-snapshot\\payload.txt");
    if (!client_send_request(&request) ||
        WaitForSingleObject(ready, 5000) != WAIT_OBJECT_0) goto cleanup;
    (void)raya_close_owned_handle_deferred(&g_client_pipe);
    g_client_pipe = INVALID_HANDLE_VALUE;
    if (WaitForSingleObject(done, 10000) != WAIT_OBJECT_0) goto cleanup;
    ok = TRUE;
cleanup:
    if (g_client_pipe != INVALID_HANDLE_VALUE) {
        (void)raya_close_owned_handle_deferred(&g_client_pipe);
        g_client_pipe = INVALID_HANDLE_VALUE;
    }
    if (ready != NULL) (void)raya_close_owned_handle_deferred(&ready);
    if (done != NULL) (void)raya_close_owned_handle_deferred(&done);
    if (descriptor != NULL) LocalFree(descriptor);
    wprintf(L"%ls Broker closes an undisclosed snapshot when CREATE response delivery fails\\n",
        ok ? L"PASS" : L"FAIL");
    return ok;
}

#endif
static int client_test(void)
{
    BOOL a = client_case(RAYA_OPERATION_READ_FILE, "fixture", L"payload.txt", 0, TRUE, FALSE);
    wprintf(L"%ls binary framed read-only configured root\\n", a ? L"PASS" : L"FAIL");
    BOOL b = client_case(RAYA_OPERATION_READ_FILE, "archive", L"payload.txt", 0, TRUE, FALSE);
    wprintf(L"%ls binary framed read-only second configured root\n", b ? L"PASS" : L"FAIL");
    BOOL chunk = client_case(RAYA_OPERATION_READ_FILE_CHUNK, "fixture", L"payload.txt", 0, TRUE, FALSE);
    wprintf(L"%ls binary framed bounded file chunk\n", chunk ? L"PASS" : L"FAIL");
    BOOL chunk_eof = client_case(RAYA_OPERATION_READ_FILE_CHUNK, "archive", L"payload.txt", 0, TRUE, FALSE);
    wprintf(L"%ls binary framed short final chunk clamps at EOF\\n", chunk_eof ? L"PASS" : L"FAIL");
    BOOL tail = client_case(RAYA_OPERATION_READ_FILE_TAIL, "fixture", L"payload.txt", 0, TRUE, FALSE);
    wprintf(L"%ls binary framed bounded file tail\\n", tail ? L"PASS" : L"FAIL");
    BOOL metadata = client_case(RAYA_OPERATION_GET_FILE_INFO, "fixture", L"payload.txt", 0, TRUE, FALSE);
    wprintf(L"%ls binary framed regular-file metadata\\n", metadata ? L"PASS" : L"FAIL");
    BOOL unknown = client_case(RAYA_OPERATION_READ_FILE, "unknown", L"payload.txt", RAYA_ERROR_NOT_FOUND, FALSE, FALSE);
    wprintf(L"%ls binary framed unknown root rejected\n", unknown ? L"PASS" : L"FAIL");
    BOOL d = client_case(RAYA_OPERATION_WORKSPACE_ROOTS, NULL, NULL, 0, FALSE, TRUE);
    wprintf(L"%ls WORKSPACE_ROOTS exposes exactly two configured IDs\n", d ? L"PASS" : L"FAIL");
    BOOL snapshots = client_snapshot_test(FALSE);
    return a && b && chunk && chunk_eof && tail && metadata && unknown && d && snapshots ? 0 : 2;
}

static int io_cancel_test(void)
{
    wchar_t pipe_name[160];
    HANDLE server = INVALID_HANDLE_VALUE, client = INVALID_HANDLE_VALUE;
    HANDLE stop_event = NULL, previous_stop_event = g_stop_event;
    OVERLAPPED timeout_ov, stop_ov, completion_ov;
    BOOL timeout_event_ready = FALSE, stop_event_ready = FALSE;
    BOOL completion_event_ready = FALSE;
    BYTE byte = 0, completion_byte = 0xA7;
    DWORD transferred = 0, written = 0;
    BOOL timeout_ok = FALSE, stop_ok = FALSE, completion_ok = FALSE;
    ZeroMemory(&timeout_ov, sizeof(timeout_ov));
    ZeroMemory(&stop_ov, sizeof(stop_ov));
    ZeroMemory(&completion_ov, sizeof(completion_ov));
    _snwprintf_s(pipe_name, ARRAYSIZE(pipe_name), _TRUNCATE,
        L"\\\\.\\pipe\\RayaIoCancel-%lu-%lu", GetCurrentProcessId(), GetTickCount());
    server = CreateNamedPipeW(pipe_name, PIPE_ACCESS_INBOUND | FILE_FLAG_OVERLAPPED,
        PIPE_TYPE_BYTE | PIPE_WAIT | PIPE_REJECT_REMOTE_CLIENTS, 1, 1, 1, 1000, NULL);
    if (server == INVALID_HANDLE_VALUE) goto done;
    client = CreateFileW(pipe_name, GENERIC_WRITE, 0, NULL, OPEN_EXISTING, 0, NULL);
    if (client == INVALID_HANDLE_VALUE) goto done;

    if (!io_event_init(&timeout_ov)) goto done;
    timeout_event_ready = TRUE;
    if (!ReadFile(server, &byte, sizeof(byte), &transferred, &timeout_ov) &&
        GetLastError() == ERROR_IO_PENDING &&
        !wait_io(server, &timeout_ov, 100, &transferred) &&
        GetLastError() == ERROR_TIMEOUT &&
        WaitForSingleObject(timeout_ov.hEvent, 0) == WAIT_OBJECT_0 &&
        !GetOverlappedResult(server, &timeout_ov, &transferred, FALSE) &&
        GetLastError() == ERROR_OPERATION_ABORTED) {
        timeout_ok = TRUE;
    }
    wprintf(L"%ls timeout cancellation drains pending pipe read before releasing OVERLAPPED\n",
        timeout_ok ? L"PASS" : L"FAIL");

    stop_event = CreateEventW(NULL, TRUE, FALSE, NULL);
    if (stop_event == NULL || !io_event_init(&stop_ov)) goto done;
    stop_event_ready = TRUE;
    g_stop_event = stop_event;
    transferred = 0;
    if (!ReadFile(server, &byte, sizeof(byte), &transferred, &stop_ov) &&
        GetLastError() == ERROR_IO_PENDING &&
        SetEvent(stop_event) &&
        !wait_io(server, &stop_ov, 5000, &transferred) &&
        GetLastError() == ERROR_OPERATION_ABORTED &&
        WaitForSingleObject(stop_ov.hEvent, 0) == WAIT_OBJECT_0 &&
        !GetOverlappedResult(server, &stop_ov, &transferred, FALSE) &&
        GetLastError() == ERROR_OPERATION_ABORTED) {
        stop_ok = TRUE;
    }
    g_stop_event = previous_stop_event;
    wprintf(L"%ls service-stop event cancels and drains pending pipe read\n",
        stop_ok ? L"PASS" : L"FAIL");

    if (!io_event_init(&completion_ov)) goto done;
    completion_event_ready = TRUE;
    transferred = 0;
    written = 0;
    if (!ReadFile(server, &byte, sizeof(byte), &transferred, &completion_ov) &&
        GetLastError() == ERROR_IO_PENDING &&
        WriteFile(client, &completion_byte, sizeof(completion_byte), &written, NULL) &&
        written == sizeof(completion_byte) &&
        wait_io(server, &completion_ov, 5000, &transferred) &&
        transferred == sizeof(completion_byte) && byte == completion_byte) {
        completion_ok = TRUE;
    }
    wprintf(L"%ls completed I/O wins over cancellation wait path\n",
        completion_ok ? L"PASS" : L"FAIL");

done:
    g_stop_event = previous_stop_event;
    if (timeout_event_ready) (void)raya_close_owned_handle_deferred(&timeout_ov.hEvent);
    if (stop_event_ready) (void)raya_close_owned_handle_deferred(&stop_ov.hEvent);
    if (completion_event_ready) (void)raya_close_owned_handle_deferred(&completion_ov.hEvent);
    if (stop_event != NULL) (void)raya_close_owned_handle_deferred(&stop_event);
    if (client != INVALID_HANDLE_VALUE) (void)raya_close_owned_handle_deferred(&client);
    if (server != INVALID_HANDLE_VALUE) (void)raya_close_owned_handle_deferred(&server);
    wprintf(L"IO_CANCEL_ACCEPTANCE %ls failures=%u\n",
        timeout_ok && stop_ok && completion_ok ? L"PASS" : L"FAIL",
        (timeout_ok ? 0u : 1u) + (stop_ok ? 0u : 1u) +
            (completion_ok ? 0u : 1u));
    return timeout_ok && stop_ok && completion_ok ? 0 : 1;
}
static int peer_auth_client(const wchar_t *pipe_name)
{
    HANDLE pipe = INVALID_HANDLE_VALUE;
    BYTE marker = 0x5A;
    BYTE ack = 0;
    DWORD written = 0;
    DWORD received = 0;

    pipe = CreateFileW(pipe_name, GENERIC_READ | GENERIC_WRITE, 0, NULL,
        OPEN_EXISTING, FILE_FLAG_OVERLAPPED | SECURITY_SQOS_PRESENT | SECURITY_IMPERSONATION, NULL);
    if (pipe == INVALID_HANDLE_VALUE)
        return 10;
    for (unsigned i = 0; i < 4; ++i) {
        marker = (BYTE)(0x5Au + i);
        if (!WriteFile(pipe, &marker, sizeof(marker), &written, NULL) ||
            written != sizeof(marker)) {
            (void)raya_close_owned_handle_deferred(&pipe);
            return 11;
        }
    }
    if (!ReadFile(pipe, &ack, sizeof(ack), &received, NULL) ||
        received != sizeof(ack) || ack != 0xA5) {
        (void)raya_close_owned_handle_deferred(&pipe);
        return 12;
    }
    (void)raya_close_owned_handle_deferred(&pipe);
    return 0;
}

static BOOL peer_auth_check(const wchar_t *label, BOOL condition)
{
    wprintf(L"%ls %ls\n", condition ? L"PASS" : L"FAIL", label);
    return condition;
}

static int peer_auth_test(void)
{
    wchar_t exe[MAX_PATH];
    wchar_t pipe_name[256];
    wchar_t command[1024];
    DWORD exe_length;
    DWORD pid = GetCurrentProcessId();
    DWORD tick = GetTickCount();
    HANDLE pipe = INVALID_HANDLE_VALUE;
    HANDLE child = NULL;
    HANDLE child_thread = NULL;
    HANDLE token = NULL;
    PSID expected_sid = NULL;
    PSID wrong_sid = NULL;
    DWORD expected_session = 0, authenticated_session = 0;
    DWORD wrong_sid_size = SECURITY_MAX_SID_SIZE;
    DWORD peer_pid = 0;
    DWORD child_exit = STILL_ACTIVE;
    BYTE markers[4] = { 0 };
    BYTE ack = 0xA5;
    DWORD transferred = 0;
    STARTUPINFOW si;
    PROCESS_INFORMATION pi;
    BOOL connected = FALSE;
    BOOL all_ok = TRUE;
    HMODULE kernel32 = GetModuleHandleW(L"kernel32.dll");
    RayaGetNamedPipeClientProcessIdFn get_client_pid =
        kernel32 ? (RayaGetNamedPipeClientProcessIdFn)
            GetProcAddress(kernel32, "GetNamedPipeClientProcessId") : NULL;

    if (!OpenProcessToken(GetCurrentProcess(), TOKEN_QUERY, &token) ||
        !query_token_identity(token, &expected_sid, &expected_session)) {
        all_ok = peer_auth_check(L"query expected local token identity", FALSE);
        goto done;
    }
    (void)(void)raya_close_owned_handle_deferred(&token);
    token = NULL;

    wrong_sid = HeapAlloc(GetProcessHeap(), 0, wrong_sid_size);
    if (wrong_sid == NULL ||
        !CreateWellKnownSid(WinLocalServiceSid, NULL, wrong_sid, &wrong_sid_size)) {
        all_ok = peer_auth_check(L"create non-matching expected SID", FALSE);
        goto done;
    }

    exe_length = GetModuleFileNameW(NULL, exe, _countof(exe));
    if (exe_length == 0 || exe_length >= _countof(exe) ||
        swprintf_s(pipe_name, _countof(pipe_name),
            L"\\\\.\\pipe\\RayaPeerAuth-%lu-%lu",
            (unsigned long)pid, (unsigned long)tick) < 0) {
        all_ok = peer_auth_check(L"construct disposable peer-auth fixture", FALSE);
        goto done;
    }

    pipe = CreateNamedPipeW(pipe_name,
        PIPE_ACCESS_DUPLEX | FILE_FLAG_FIRST_PIPE_INSTANCE,
        PIPE_TYPE_BYTE | PIPE_READMODE_BYTE | PIPE_WAIT |
            PIPE_REJECT_REMOTE_CLIENTS,
        1, 64, 64, 5000, NULL);
    if (pipe == INVALID_HANDLE_VALUE) {
        all_ok = peer_auth_check(L"create disposable local named pipe", FALSE);
        goto done;
    }

    ZeroMemory(&si, sizeof(si));
    ZeroMemory(&pi, sizeof(pi));
    si.cb = sizeof(si);
    if (swprintf_s(command, _countof(command),
            L"\"%ls\" --peer-auth-client \"%ls\"", exe, pipe_name) < 0 ||
        !CreateProcessW(exe, command, NULL, NULL, FALSE,
            CREATE_NO_WINDOW, NULL, NULL, &si, &pi)) {
        all_ok = peer_auth_check(L"launch disposable local pipe client", FALSE);
        goto done;
    }
    child = pi.hProcess;
    child_thread = pi.hThread;

    if (ConnectNamedPipe(pipe, NULL))
        connected = TRUE;
    else
        connected = GetLastError() == ERROR_PIPE_CONNECTED;
    all_ok &= peer_auth_check(L"local peer connected", connected);
    if (!connected)
        goto done;

    if (get_client_pid != NULL)
        connected = get_client_pid(pipe, &peer_pid) && peer_pid == pi.dwProcessId;
    else
        connected = FALSE;
    all_ok &= peer_auth_check(L"OS-reported pipe client PID matches created child",
        connected);

    for (unsigned i = 0; i < 4; ++i) {
        BOOL read_ok = ReadFile(pipe, &markers[i], sizeof(markers[i]),
            &transferred, NULL) && transferred == sizeof(markers[i]) &&
            markers[i] == (BYTE)(0x5Au + i);
        all_ok &= peer_auth_check(L"receive peer identity challenge marker", read_ok);
        if (!read_ok)
            goto done;

        if (i == 0) {
            all_ok &= peer_auth_check(L"authorized peer SID/session accepted",
                authenticate_client(pipe, expected_sid, &authenticated_session));
        } else if (i == 1) {
            all_ok &= peer_auth_check(L"mismatched peer SID rejected",
                !authenticate_client(pipe, wrong_sid, NULL));
        } else if (i == 2) {
            all_ok &= peer_auth_check(L"runtime session comes from authenticated pipe token",
                authenticate_client(pipe, expected_sid, &authenticated_session) &&
                authenticated_session == expected_session);
        } else {
#ifdef RAYA_BROKER_TEST_TOKEN_QUERY_FAILURE
            g_test_fail_token_session_query = TRUE;
            {
                BOOL rejected = !authenticate_client(pipe, expected_sid, NULL);
                g_test_fail_token_session_query = FALSE;
                all_ok &= peer_auth_check(L"TokenSessionId query failure rejects peer authentication", rejected);
            }
#else
            all_ok &= peer_auth_check(L"token query failure injection unavailable in this build", FALSE);
#endif
        }
    }

    if (!WriteFile(pipe, &ack, sizeof(ack), &transferred, NULL) ||
        transferred != sizeof(ack)) {
        all_ok &= peer_auth_check(L"release peer-auth child", FALSE);
        goto done;
    }
    if (WaitForSingleObject(child, 5000) != WAIT_OBJECT_0 ||
        !GetExitCodeProcess(child, &child_exit) || child_exit != 0) {
        all_ok &= peer_auth_check(L"peer-auth child exits successfully", FALSE);
        goto done;
    }
    all_ok &= peer_auth_check(L"peer-auth child exits successfully", TRUE);

done:
    if (child != NULL && WaitForSingleObject(child, 0) == WAIT_TIMEOUT) {
        TerminateProcess(child, 99);
        (void)WaitForSingleObject(child, 5000);
    }
    if (child_thread != NULL)
        (void)raya_close_owned_handle_deferred(&child_thread);
    if (child != NULL)
        (void)raya_close_owned_handle_deferred(&child);
    if (pipe != INVALID_HANDLE_VALUE)
        (void)raya_close_owned_handle_deferred(&pipe);
    if (token != NULL)
        (void)raya_close_owned_handle_deferred(&token);
    if (expected_sid != NULL)
        HeapFree(GetProcessHeap(), 0, expected_sid);
    if (wrong_sid != NULL)
        HeapFree(GetProcessHeap(), 0, wrong_sid);
    wprintf(L"PEER_AUTH_INTEGRATION_TESTS: %ls\n",
        all_ok ? L"PASS" : L"FAIL");
    return all_ok ? 0 : 1;
}
typedef struct RAYA_GATE_TEST_CONTEXT {
    HANDLE gate;
    DWORD wait_result;
} RAYA_GATE_TEST_CONTEXT;

static DWORD WINAPI roots_policy_gate_timeout_thread(void *parameter)
{
    RAYA_GATE_TEST_CONTEXT *context = (RAYA_GATE_TEST_CONTEXT *)parameter;
    context->wait_result = WaitForSingleObject(context->gate, 100u);
    if (context->wait_result == WAIT_OBJECT_0)
        (void)ReleaseMutex(context->gate);
    return 0;
}

static DWORD WINAPI roots_policy_gate_abandon_thread(void *parameter)
{
    RAYA_GATE_TEST_CONTEXT *context = (RAYA_GATE_TEST_CONTEXT *)parameter;
    context->wait_result = WaitForSingleObject(context->gate, 5000u);
    /* Deliberately exit while owning the mutex to exercise WAIT_ABANDONED. */
    return 0;
}

static int roots_policy_gate_test(void)
{
    PSID service_sid = NULL;
    HANDLE gate = NULL, thread = NULL;
    BOOL abandoned = FALSE, ok = TRUE;
    DWORD thread_exit = 0, wait_result;
    RAYA_GATE_TEST_CONTEXT context;

    if (!lookup_sid(SERVICE_ACCOUNT, &service_sid)) {
        err(L"roots.policy gate test service SID", GetLastError());
        return 1;
    }
    if (!acquire_roots_policy_gate(service_sid, &gate, &abandoned)) {
        err(L"roots.policy gate test acquire", GetLastError());
        LocalFree(service_sid);
        return 1;
    }
    ok &= service_status_test_check(
        L"named roots.policy gate has protected service/SYSTEM/Administrators DACL",
        gate != NULL);
    ok &= service_status_test_check(
        L"gate acquisition returns an owned mutex handle",
        gate != NULL);

    context.gate = gate;
    context.wait_result = WAIT_FAILED;
    thread = CreateThread(NULL, 0, roots_policy_gate_timeout_thread,
        &context, 0, NULL);
    if (thread == NULL || WaitForSingleObject(thread, 5000u) != WAIT_OBJECT_0 ||
        !GetExitCodeThread(thread, &thread_exit) || thread_exit != 0) {
        ok &= service_status_test_check(L"contending thread completes bounded gate wait", FALSE);
        if (thread != NULL) (void)raya_close_owned_handle_deferred(&thread);
        thread = NULL;
        goto done;
    }
    (void)raya_close_owned_handle_deferred(&thread);
    thread = NULL;
    ok &= service_status_test_check(
        L"second thread cannot enter while service/update gate is held",
        context.wait_result == WAIT_TIMEOUT);

    if (!release_roots_policy_gate(&gate)) {
        err(L"roots.policy gate test release before abandonment", GetLastError());
        ok = FALSE;
        goto done;
    }
    gate = CreateMutexW(NULL, FALSE, RAYA_ROOTS_POLICY_GATE_NAME);
    if (gate == NULL) {
        err(L"roots.policy gate test reopen", GetLastError());
        ok = FALSE;
        goto done;
    }
    context.gate = gate;
    context.wait_result = WAIT_FAILED;
    thread = CreateThread(NULL, 0, roots_policy_gate_abandon_thread,
        &context, 0, NULL);
    if (thread == NULL || WaitForSingleObject(thread, 7000u) != WAIT_OBJECT_0 ||
        !GetExitCodeThread(thread, &thread_exit) || thread_exit != 0) {
        ok &= service_status_test_check(L"abandonment worker completes", FALSE);
        goto done;
    }
    (void)raya_close_owned_handle_deferred(&thread);
    thread = NULL;
    wait_result = WaitForSingleObject(gate, 1000u);
    ok &= service_status_test_check(
        L"abandoned gate is explicitly observable and recoverable by next owner",
        context.wait_result == WAIT_OBJECT_0 && wait_result == WAIT_ABANDONED);
    if (wait_result == WAIT_ABANDONED || wait_result == WAIT_OBJECT_0)
        (void)ReleaseMutex(gate);

done:
    if (thread != NULL) (void)raya_close_owned_handle_deferred(&thread);
    if (gate != NULL) (void)raya_close_owned_handle_deferred(&gate);
    if (service_sid != NULL) LocalFree(service_sid);
    wprintf(L"ROOTS_POLICY_GATE_TESTS: %ls\n", ok ? L"PASS" : L"FAIL");
    return ok ? 0 : 1;
}

#ifdef RAYA_HANDLE_CHAIN_TESTING
static int request_context_deferred_cleanup_test(void)
{
    RAYA_ROOT_REGISTRY registry;
    RAYA_REQUEST_CONTEXT *context = NULL;
    wchar_t temp_dir[MAX_PATH + 1u] = { 0 };
    wchar_t temp_file[MAX_PATH + 1u] = { 0 };
    HANDLE file = INVALID_HANDLE_VALUE;
    DWORD flags = 0;
    BOOL ok = FALSE;

    ZeroMemory(&registry, sizeof(registry));
    InitializeSRWLock(&registry.lock);
    InitializeSRWLock(&registry.deferred_context_lock);
    registry.initialized = true;
    registry.active_contexts = 1u;
    if (GetTempPathW(ARRAYSIZE(temp_dir), temp_dir) == 0 ||
        GetTempFileNameW(temp_dir, L"rctx", 0, temp_file) == 0)
        goto done;
    file = CreateFileW(temp_file, GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE |
        FILE_SHARE_DELETE, NULL, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, NULL);
    if (file == INVALID_HANDLE_VALUE) goto done;

    context = (RAYA_REQUEST_CONTEXT *)calloc(1, sizeof(*context));
    if (context == NULL) goto done;
    context->registry = &registry;
    context->file_handle = file;
    context->active = true;
    InitializeSRWLock(&context->io_lock);

    raya_handle_chain_test_fail_close_attempts(4u);
    if (raya_request_context_close(context) || !context->active ||
        context->file_handle != file || registry.active_contexts != 1u)
        goto done;
    if (!raya_request_context_defer_close(context) ||
        registry.deferred_contexts != context || !context->deferred)
        goto done;
    context = NULL; /* Registry now owns the heap context. */

    if (raya_root_registry_close(&registry) ||
        registry.deferred_contexts == NULL || registry.active_contexts != 1u)
        goto done;
    if (!raya_root_registry_close(&registry) ||
        registry.deferred_contexts != NULL || registry.active_contexts != 0u ||
        registry.initialized)
        goto done;
    if (GetHandleInformation(file, &flags) || GetLastError() != ERROR_INVALID_HANDLE)
        goto done;
    file = INVALID_HANDLE_VALUE;
    ok = TRUE;

done:
    if (context != NULL) {
        if (context->active) (void)raya_request_context_close(context);
        free(context);
    }
    if (file != INVALID_HANDLE_VALUE) (void)raya_close_owned_handle_deferred(&file);
    if (temp_file[0] != L'\0') DeleteFileW(temp_file);
    if (ok) {
        wprintf(L"REQUEST_CONTEXT_DEFERRED_CLEANUP_ACCEPTANCE_PASS\n");
        return 0;
    }
    wprintf(L"REQUEST_CONTEXT_DEFERRED_CLEANUP_ACCEPTANCE_FAIL error=%lu\n", GetLastError());
    return 1;
}
#endif
int wmain(int argc,wchar_t **argv){
#ifdef RAYA_HANDLE_CHAIN_TESTING
if(argc==2&&!wcscmp(argv[1],L"--request-context-deferred-cleanup-test"))return request_context_deferred_cleanup_test();
#endif
    if(argc==2&&!wcscmp(argv[1],L"--service-status-test"))return service_status_test();
    if(argc==2&&!wcscmp(argv[1],L"--roots-policy-parser-test"))return roots_policy_parser_test();
    if(argc==2&&!wcscmp(argv[1],L"--roots-policy-replace-outcome-test"))return roots_policy_replace_outcome_test();
    if(argc==2&&!wcscmp(argv[1],L"--roots-policy-candidate-generation-test"))return roots_policy_candidate_generation_test();
    if(argc==2&&!wcscmp(argv[1],L"--roots-policy-inventory-planner-test"))return roots_policy_inventory_planner_test();
    if(argc==2&&!wcscmp(argv[1],L"--roots-policy-inventory-fixture-test"))return roots_policy_inventory_fixture_test();
   if(argc==2&&!wcscmp(argv[1],L"--roots-policy-gate-test"))return roots_policy_gate_test();
    if(argc==2&&!wcscmp(argv[1],L"--roots-policy-update-preflight"))return roots_policy_update_preflight();
    if(argc==2&&!wcscmp(argv[1],L"--roots-policy-apply-candidate"))return roots_policy_maintenance_command(RAYA_ROOTS_POLICY_APPLY_CANDIDATE);
    if(argc==2&&!wcscmp(argv[1],L"--roots-policy-rollback"))return roots_policy_maintenance_command(RAYA_ROOTS_POLICY_ROLLBACK_BACKUP);
    if(argc==2&&!wcscmp(argv[1],L"--roots-policy-promote-recovery"))return roots_policy_maintenance_command(RAYA_ROOTS_POLICY_PROMOTE_RECOVERY);
    if(argc==2&&!wcscmp(argv[1],L"--roots-policy-discard-backup"))return roots_policy_maintenance_command(RAYA_ROOTS_POLICY_DISCARD_BACKUP);
#if RAYA_BROKER_TEST_SNAPSHOT_RESPONSE_DELAY_MS > 0
    if(argc==2&&!wcscmp(argv[1],L"--roots-policy-test-crash-after-apply"))return roots_policy_maintenance_command_ex(RAYA_ROOTS_POLICY_APPLY_CANDIDATE,TRUE);
    if(argc==2&&!wcscmp(argv[1],L"--roots-policy-test-crash-1177"))return roots_policy_maintenance_command_ex(RAYA_ROOTS_POLICY_TEST_1177_CRASH,TRUE);
#endif
    if(argc==2&&!wcscmp(argv[1],L"--roots-policy-candidate-fixture-test"))return roots_policy_candidate_fixture_test();
    if(argc==2&&!wcscmp(argv[1],L"--roots-policy-identity-test"))return roots_policy_filesystem_identity_test();
    if(argc==2&&!wcscmp(argv[1],L"--roots-policy-registry-duplicate-test"))return roots_policy_registry_duplicate_test();
    if(argc==2&&!wcscmp(argv[1],L"--client-policy-parser-test"))return client_policy_parser_test();
    if(argc==2&&!wcscmp(argv[1],L"--peer-auth-test"))return peer_auth_test();
    if(argc==2&&!wcscmp(argv[1],L"--io-cancel-test"))return io_cancel_test();
    if(argc==3&&!wcscmp(argv[1],L"--peer-auth-client"))return peer_auth_client(argv[2]);
    if(argc==2&&!wcscmp(argv[1],L"--prepare"))return prepare_fixture()?0:1;
    if(argc==2&&!wcscmp(argv[1],L"--install-image"))return install_image()?0:1;
    if(argc==2&&!wcscmp(argv[1],L"--cleanup"))return cleanup_fixture()?0:1;
    #if RAYA_BROKER_TEST_MUTATION_RESPONSE_DELAY_MS > 0
    if(argc==2&&!wcscmp(argv[1],L"--mutation-response-event-watcher"))return client_mutation_response_event_watcher();
    #endif
    #if RAYA_BROKER_TEST_SNAPSHOT_RESPONSE_DELAY_MS > 0
    if(argc==2&&!wcscmp(argv[1],L"--snapshot-response-event-watcher"))return client_snapshot_response_event_watcher();
#if RAYA_BROKER_TEST_REQUEST_CONTEXT_STOP_DELAY_MS > 0
    if(argc==2&&!wcscmp(argv[1],L"--request-context-stop-event-watcher"))return client_request_context_stop_event_watcher();
#endif
#endif
    if(argc==2&&!wcscmp(argv[1],L"--client-test"))return client_test();
    #if RAYA_BROKER_TEST_SNAPSHOT_RESPONSE_DELAY_MS > 0
    if(argc==2&&!wcscmp(argv[1],L"--client-snapshot-drop-create-response-test"))return client_snapshot_drop_create_response_test()?0:2;
#endif
    if(argc==2&&!wcscmp(argv[1],L"--client-snapshot-hold-test"))return client_snapshot_test(TRUE)?0:2;
    if(argc==2&&!wcscmp(argv[1],L"--service")){
        SERVICE_TABLE_ENTRYW table[]={{(LPWSTR)SERVICE_NAME,service_main},{NULL,NULL}};
        if(!StartServiceCtrlDispatcherW(table)){err(L"StartServiceCtrlDispatcher",GetLastError());return 1;}return 0;
    }
    return 64;
}