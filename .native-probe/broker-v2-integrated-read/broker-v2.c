#define UNICODE
#define _UNICODE
#define _WIN32_WINNT 0x0601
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
static RAYA_READ_SNAPSHOT_MANAGER g_snapshot_manager;
static HANDLE g_client_pipe = INVALID_HANDLE_VALUE;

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
        CloseHandle(token);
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
done: CloseHandle(t);return ok;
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
    CloseHandle(h);return ok;
}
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
        !write_file_secure(ROOTS_POLICY_PATH, roots_policy, roots_policy_size, &sa))
        goto done;
    ok = TRUE;
done:
    if (sd) LocalFree(sd);
    if (acl) LocalFree(acl);
    return ok;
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
    char policy[256];int pn=_snprintf_s(policy,sizeof(policy),_TRUNCATE,"%ls\n%lu\n",sidtext,(unsigned long)session);
    if(pn<=0)goto done;
    const char payload[]="Raya isolated Broker v2 pinned-root read-only fixture\n";
    const char payload2[]="Raya isolated Broker v2 second configured root\n";
    const char roots_policy[]="fixture|RayaFsBrokerV2IntegratedRoot-20261128\narchive|RayaFsBrokerV2IntegratedRoot2-20261128\n";
    if(!create_config_directory(svc,sys,admins,policy,(DWORD)pn,roots_policy,(DWORD)(sizeof(roots_policy)-1))||
       !write_file_secure(PAYLOAD_PATH,payload,(DWORD)(sizeof(payload)-1),&sa)||
       !write_file_secure(ROOT2_PATH L"\\payload.txt",payload2,(DWORD)(sizeof(payload2)-1),&sa))goto done;
    wprintf(L"FIXTURE_READY session=%lu\n",session);ok=TRUE;
done:
    if(tok)CloseHandle(tok);if(sidtext)LocalFree(sidtext);if(sd)LocalFree(sd);if(acl)LocalFree(acl);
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
    if(tok)CloseHandle(tok);if(sd)LocalFree(sd);if(acl)LocalFree(acl);if(svc)LocalFree(svc);if(user)LocalFree(user);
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

static HANDLE open_relative_directory(HANDLE parent, const wchar_t *leaf,
                                      ACCESS_MASK access)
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
        &oa, &iosb, NULL, FILE_ATTRIBUTE_DIRECTORY, FILE_SHARE_READ,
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
        CloseHandle(h);
        SetLastError(e == ERROR_SUCCESS ? ERROR_ACCESS_DENIED : e);
        return FALSE;
    }
    g_programdata_handle = h;
    return TRUE;
}

static BOOL open_and_pin_config(HANDLE parent, PSID service_sid)
{
    HANDLE h = open_relative_directory(parent,
        L"RayaFsBrokerV2IntegratedConfig-20261128", FILE_LIST_DIRECTORY | FILE_ADD_FILE | READ_CONTROL);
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
    if(sd)LocalFree(sd); if(h!=INVALID_HANDLE_VALUE)CloseHandle(h);
    if(!ok)SetLastError(e==ERROR_SUCCESS?ERROR_ACCESS_DENIED:e); return ok;
}

static BOOL validate_policy_file_security(HANDLE file, PSID service_sid)
{
    PSID owner=NULL; PACL dacl=NULL; PSECURITY_DESCRIPTOR sd=NULL;
    SECURITY_DESCRIPTOR_CONTROL control=0; DWORD revision=0; ACL_SIZE_INFORMATION info;
    SID_IDENTIFIER_AUTHORITY nt=SECURITY_NT_AUTHORITY; PSID system_sid=NULL,admins_sid=NULL;
    BOOL a=FALSE,b=FALSE,c=FALSE,ok=FALSE;
    DWORD e=GetSecurityInfo(file,SE_FILE_OBJECT,OWNER_SECURITY_INFORMATION|DACL_SECURITY_INFORMATION,&owner,NULL,&dacl,NULL,&sd);
    if(e!=ERROR_SUCCESS||!owner||!EqualSid(owner,service_sid)||!dacl||
       !GetSecurityDescriptorControl(sd,&control,&revision)||!(control&SE_DACL_PROTECTED)||
       !GetAclInformation(dacl,&info,sizeof(info),AclSizeInformation)||info.AceCount!=3)goto done;
    if(!AllocateAndInitializeSid(&nt,1,SECURITY_LOCAL_SYSTEM_RID,0,0,0,0,0,0,0,&system_sid)||
       !AllocateAndInitializeSid(&nt,2,SECURITY_BUILTIN_DOMAIN_RID,DOMAIN_ALIAS_RID_ADMINS,0,0,0,0,0,0,&admins_sid))goto done;
    for(DWORD i=0;i<info.AceCount;++i){ACE_HEADER *h=NULL;ACCESS_ALLOWED_ACE *ace;PSID trustee;BOOL *seen=NULL;
       if(!GetAce(dacl,i,(LPVOID *)&h)||h->AceType!=ACCESS_ALLOWED_ACE_TYPE||h->AceFlags!=(OBJECT_INHERIT_ACE|CONTAINER_INHERIT_ACE))goto done;
       ace=(ACCESS_ALLOWED_ACE *)h;trustee=(PSID)&ace->SidStart;
       if(EqualSid(trustee,service_sid))seen=&a;else if(EqualSid(trustee,system_sid))seen=&b;else if(EqualSid(trustee,admins_sid))seen=&c;else goto done;
       if(*seen||ace->Mask!=FILE_ALL_ACCESS)goto done;*seen=TRUE;
    }
    ok=a&&b&&c;
done:
    if(system_sid)FreeSid(system_sid);if(admins_sid)FreeSid(admins_sid);if(sd)LocalFree(sd);
    if(!ok)SetLastError(e==ERROR_SUCCESS?ERROR_ACCESS_DENIED:e);return ok;
}
static BOOL read_policy_from_config(HANDLE config, PSID service_sid, PSID *sid, DWORD *session)
{
    HANDLE file = open_relative_regular(config, L"client.policy", GENERIC_READ);
    FILE_STANDARD_INFO standard;
    char buffer[256] = {0};
    DWORD n = 0;
    char *newline, *end;
    BOOL ok = FALSE;
    if (file == INVALID_HANDLE_VALUE)
        return FALSE;
    if (!validate_regular_file(file, &standard) ||
        !validate_policy_file_security(file, service_sid) ||
        standard.EndOfFile.QuadPart >= (LONGLONG)sizeof(buffer) ||
        !ReadFile(file, buffer, (DWORD)standard.EndOfFile.QuadPart, &n, NULL) ||
        n != (DWORD)standard.EndOfFile.QuadPart)
        goto done;
    buffer[n] = '\0';
    newline = strchr(buffer, '\n');
    if (!newline)
        goto done;
    *newline++ = '\0';
    end = strchr(newline, '\n');
    if (end)
        *end = '\0';
    if (!ConvertStringSidToSidA(buffer, sid))
        goto done;
    {
        char *parse_end = NULL;
        unsigned long value = strtoul(newline, &parse_end, 10);
        if (!parse_end || *parse_end || value > 0xffffffffUL) {
            LocalFree(*sid);
            *sid = NULL;
            goto done;
        }
        *session = (DWORD)value;
    }
    ok = TRUE;
done:
    CloseHandle(file);
    if (!ok && GetLastError() == ERROR_SUCCESS)
        SetLastError(ERROR_INVALID_DATA);
    return ok;
}

static BOOL read_roots_from_config(HANDLE config, HANDLE programdata, PSID service_sid, PSID client_sid,
    RAYA_ROOT_HANDLE_CONFIG *root_configs, char root_ids[][RAYA_MAX_ROOT_ID_BYTES + 1u], HANDLE *opened_roots, size_t *root_count)
{
    HANDLE file = open_relative_regular(config, L"roots.policy", GENERIC_READ);
    FILE_STANDARD_INFO standard; char buffer[4097]; DWORD n = 0; size_t count = 0; BOOL ok = FALSE;
    if (file == INVALID_HANDLE_VALUE) return FALSE;
    if (!validate_regular_file(file, &standard) || !validate_policy_file_security(file, service_sid) ||
        standard.EndOfFile.QuadPart <= 0 || standard.EndOfFile.QuadPart >= (LONGLONG)sizeof(buffer) ||
        !ReadFile(file, buffer, (DWORD)standard.EndOfFile.QuadPart, &n, NULL) || n != (DWORD)standard.EndOfFile.QuadPart) goto done;
    buffer[n] = '\0'; char *cursor = buffer;
    while (*cursor) {
        char *end = strchr(cursor, '\n'), *sep; size_t idn, leafn; wchar_t leaf[256]; HANDLE root;
        if (end) *end = '\0'; size_t ln = strlen(cursor); if (ln && cursor[ln-1] == '\r') cursor[--ln] = '\0';
        sep = strchr(cursor, '|'); if (!sep || strchr(sep+1, '|') || count >= RAYA_ROOT_REGISTRY_MAX_ROOTS) goto done;
        *sep = '\0'; idn = strlen(cursor); leafn = strlen(sep+1);
        if (!idn || idn > RAYA_MAX_ROOT_ID_BYTES || !leafn || leafn > 255 || !strcmp(cursor,".") || !strcmp(cursor,"..") || !strcmp(sep+1,".") || !strcmp(sep+1,"..")) goto done;
        for (size_t i=0;i<idn;++i) { unsigned char c=(unsigned char)cursor[i]; if (!((c>='a'&&c<='z')||(c>='A'&&c<='Z')||(c>='0'&&c<='9')||c=='_'||c=='-')) goto done; }
        for (size_t i=0;i<leafn;++i) { unsigned char c=(unsigned char)sep[1+i]; if(c<0x21||c>0x7e||c=='/'||c=='\\'||c==':'||c=='|')goto done; leaf[i]=(wchar_t)c; }
        leaf[leafn]=L'\0'; root=open_relative_directory(programdata,leaf,FILE_LIST_DIRECTORY|FILE_TRAVERSE|FILE_ADD_FILE|FILE_ADD_SUBDIRECTORY|READ_CONTROL);
        if(root==INVALID_HANDLE_VALUE||!validate_root_dacl(root,service_sid,client_sid)){if(root!=INVALID_HANDLE_VALUE)CloseHandle(root);goto done;}
        memcpy(root_ids[count],cursor,idn); root_ids[count][idn]=0; root_configs[count].root_id=root_ids[count]; root_configs[count].root_handle=root; opened_roots[count]=root; ++count;
        if(!end)break; cursor=end+1; if(!*cursor)break;
    }
    if(!count)goto done; *root_count=count; ok=TRUE;
done:
    CloseHandle(file);
    if(!ok){for(size_t i=0;i<count;++i)if(opened_roots[i]&&opened_roots[i]!=INVALID_HANDLE_VALUE){CloseHandle(opened_roots[i]);opened_roots[i]=INVALID_HANDLE_VALUE;} SetLastError(ERROR_INVALID_DATA);}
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
        CloseHandle(snapshot);
        if (!delete_marked) ok = FALSE;
    }
    if (sd) LocalFree(sd);
    if (service_text) LocalFree(service_text);
    return ok;
}

static BOOL read_payload_from_registry(const raya_request *request, BYTE *data, DWORD *length)
{
    RAYA_REQUEST_CONTEXT context;
    BYTE *source = NULL;
    DWORD bytes_read = 0;
    SIZE_T requested = 0;
    BOOL context_started = FALSE, ok = FALSE;
    ZeroMemory(&context, sizeof(context));
    if (request == NULL || data == NULL || length == NULL ||
        (request->operation != RAYA_OPERATION_READ_FILE &&
         request->operation != RAYA_OPERATION_READ_FILE_CHUNK &&
         request->operation != RAYA_OPERATION_READ_FILE_TAIL)) {
        SetLastError(ERROR_INVALID_PARAMETER);
        return FALSE;
    }
    if (!raya_request_context_begin(&g_root_registry, request,
            request->operation == RAYA_OPERATION_READ_FILE ? MAX_PAYLOAD : (ULONGLONG)-1,
            &context))
        return FALSE;
    context_started = TRUE;
    requested = request->operation == RAYA_OPERATION_READ_FILE
        ? (SIZE_T)context.file_size : (SIZE_T)context.length;
    const DWORD envelope_bytes =
        (request->operation == RAYA_OPERATION_READ_FILE_CHUNK ||
         request->operation == RAYA_OPERATION_READ_FILE_TAIL) ? 16u : 0u;
    if (requested > MAX_PAYLOAD - envelope_bytes) {
        SetLastError(ERROR_FILE_TOO_LARGE);
        goto done;
    }
    source = (BYTE *)HeapAlloc(GetProcessHeap(), 0, requested != 0 ? requested : 1u);
    if (source == NULL ||
        !raya_request_context_read(&context, source, requested, &bytes_read) ||
        (SIZE_T)bytes_read != requested ||
        !read_from_private_snapshot(g_config_handle, g_service_sid, source, bytes_read,
            data + envelope_bytes))
        goto done;
    if (envelope_bytes != 0) {
        /* Read response v1: total file size:u64 LE, actual byte offset:u64 LE, bytes. */
        ULONGLONG total_size = context.file_size;
        ULONGLONG returned_offset = request->operation == RAYA_OPERATION_READ_FILE_CHUNK
            ? request->offset : context.file_size - bytes_read;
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
    if (context_started && !raya_request_context_close(&context)) ok = FALSE;
    return ok;
}
static BOOL get_file_info_payload_from_registry(const raya_request *request, BYTE *data, DWORD *length)
{
    RAYA_REQUEST_CONTEXT context;
    RAYA_FILE_INFO info;
    BOOL context_started = FALSE, ok = FALSE;
    DWORD flags = 0;
    ZeroMemory(&context, sizeof(context));
    if (request == NULL || data == NULL || length == NULL ||
        request->operation != RAYA_OPERATION_GET_FILE_INFO) {
        SetLastError(ERROR_INVALID_PARAMETER);
        return FALSE;
    }
    if (!raya_request_context_begin(&g_root_registry, request, (ULONGLONG)-1, &context))
        return FALSE;
    context_started = TRUE;
    if (!raya_request_context_get_file_info(&context, &info))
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
    if (context_started && !raya_request_context_close(&context)) ok = FALSE;
    return ok;
}

static void batch_write_u16(BYTE *p, uint16_t value);
static void batch_write_u32(BYTE *p, uint32_t value);
static void write_u64_le(BYTE *buffer, ULONGLONG value);

static BOOL list_directory_payload_from_registry(
    const raya_request *request, BYTE *data, DWORD *length)
{
    RAYA_REQUEST_CONTEXT context;
    DWORD count = 0;
    DWORD cursor = 8u;
    BOOL context_started = FALSE, ok = FALSE, truncated = FALSE;
    BOOL restart = TRUE;
    ZeroMemory(&context, sizeof(context));
    if (request == NULL || data == NULL || length == NULL ||
        request->operation != RAYA_OPERATION_LIST_DIRECTORY ||
        request->length == 0 || request->length > 2000u) {
        SetLastError(ERROR_INVALID_PARAMETER);
        return FALSE;
    }
    if (!raya_request_context_begin(&g_root_registry, request,
            (ULONGLONG)-1, &context)) return FALSE;
    context_started = TRUE;
    batch_write_u16(data, 1u);
    batch_write_u16(data + 2u, 0u);
    batch_write_u32(data + 4u, 0u);
    for (DWORD page_index = 0; page_index < 2001u; ++page_index) {
        RAYA_DIRECTORY_PAGE page;
        ZeroMemory(&page, sizeof(page));
        if (!raya_enumerate_directory_page(context.directory_handle,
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
    if (context_started && !raya_request_context_close(&context)) ok = FALSE;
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
    DWORD expected_session)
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

    ok = EqualSid(pipe_sid, expected) && pipe_session == expected_session;
done:
    if (impersonating && !RevertToSelf()) {
        /* Never reuse a worker thread if impersonation cannot be reverted. */
        TerminateProcess(GetCurrentProcess(), ERROR_CANNOT_IMPERSONATE);
        ExitProcess(ERROR_CANNOT_IMPERSONATE);
    }
    if (pipe_sid != NULL)
        HeapFree(GetProcessHeap(), 0, pipe_sid);
    if (impersonated_token != NULL)
        CloseHandle(impersonated_token);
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
    CloseHandle(ov.hEvent);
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
    CloseHandle(ov.hEvent);
    return ok;
}
static BOOL write_pipe_message(HANDLE pipe, const BYTE *buffer, DWORD length)
{
    OVERLAPPED ov; DWORD n = 0; BOOL ok = FALSE;
    if (!io_event_init(&ov)) return FALSE;
    if (WriteFile(pipe, buffer, length, &n, &ov)) ok = n == length;
    else if (GetLastError() == ERROR_IO_PENDING) ok = wait_io(pipe, &ov, 5000, &n) && n == length;
    CloseHandle(ov.hEvent);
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
    for (DWORD i = 0; i < batch->count; ++i) {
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
    if (!raya_root_registry_acquire_root(&g_root_registry, root_id, &root)) {
        request_error = GetLastError();
        goto done;
    }
    root_acquired = TRUE;
    if (parent_path[0] != L'\0') {
        if (!raya_create_directory_path_relative(root, parent_path, TRUE,
                &created_parents, &existing_parents, &committed)) {
            request_error = GetLastError();
            parent_committed = committed;
            goto done;
        }
        parent_committed = committed;
        committed = FALSE;
        if (!raya_open_directory_chain(root, parent_path, &parent_chain)) {
            request_error = GetLastError();
            goto done;
        }
        parent = parent_chain.handles[parent_chain.count - 1u];
    } else {
        parent = root;
    }

    ok = raya_publish_file_exclusive(root, parent, leaf, content, content_length, &committed);
    request_error = ok ? ERROR_SUCCESS : GetLastError();

done:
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
        (void)send_error_frame(pipe, map_request_error(request_error));
    }

    if (content != NULL) {
        SecureZeroMemory(content, content_length);
        HeapFree(GetProcessHeap(), 0, content);
    }
    raya_close_handle_chain(&parent_chain);
    if (root_acquired) raya_root_registry_release_root(&g_root_registry);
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
        !raya_root_registry_acquire_root(&g_root_registry, root_id, &root))
        goto done;
    root_acquired = TRUE;
    ok = raya_create_directory_path_relative(root, relative_path,
        (flags & 1u) != 0, &created, &existing, &committed);
    error = ok ? ERROR_SUCCESS : GetLastError();
done:
    if (ok || committed) {
        batch_write_u32(response, ok ? 0u : 1u);
        batch_write_u32(response + 4u, created);
        batch_write_u32(response + 8u, existing);
        (void)send_response_frames(pipe, response, sizeof(response));
    } else {
        (void)send_error_frame(pipe, map_request_error(error));
    }
    if (root_acquired) raya_root_registry_release_root(&g_root_registry);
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
        !raya_root_registry_acquire_root(&g_root_registry, root_id, &root))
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
    error = ok ? ERROR_SUCCESS : GetLastError();
done:
    if (ok || committed) {
        batch_write_u32(response, ok ? 0u : 1u);
        (void)send_response_frames(pipe, response, sizeof(response));
    } else {
        (void)send_error_frame(pipe, map_request_error(error));
    }
    raya_close_handle_chain(&source_chain);
    raya_close_handle_chain(&destination_chain);
    if (root_acquired) raya_root_registry_release_root(&g_root_registry);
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
    RAYA_REQUEST_CONTEXT context;
    ULONGLONG snapshot_size = 0;
    BOOL context_started = FALSE, snapshot_created = FALSE, ok = FALSE;
    ZeroMemory(&context, sizeof(context));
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
    if (!raya_request_context_begin(&g_root_registry, &source_request,
            RAYA_SNAPSHOT_MAX_BYTES, &context))
        return FALSE;
    context_started = TRUE;
    if (!raya_snapshot_create(&g_snapshot_manager, context.file_handle,
            client_sid, session, request->root_id, data, &snapshot_size))
        goto done;
    snapshot_created = TRUE;
    write_u64_le(data + RAYA_SNAPSHOT_TOKEN_BYTES, snapshot_size);
    *length = RAYA_SNAPSHOT_TOKEN_BYTES + 8u;
    ok = TRUE;
done:
    if (context_started && !raya_request_context_close(&context)) {
        if (snapshot_created)
            (void)raya_snapshot_close(&g_snapshot_manager, data,
                client_sid, session, request->root_id);
        ok = FALSE;
    }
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

static void serve_one(HANDLE pipe, PSID expected, DWORD session)
{
    BYTE wire[RAYA_FRAME_WIRE_CAPACITY];
    raya_frame_view frame;
    raya_request request;
    BYTE data[MAX_PAYLOAD];
    DWORD length = 0, request_error;
    if (!read_decoded_frame(pipe, wire, sizeof(wire), &frame)) {
        (void)send_error_frame(pipe, RAYA_ERROR_BAD_REQUEST);
        return;
    }
    if (!authenticate_client(pipe, expected, session)) {
        (void)send_error_frame(pipe, RAYA_ERROR_ACCESS_DENIED);
        return;
    }
    if (frame.payload != NULL && frame.payload_length >= 2u &&
        batch_read_u16(frame.payload) == RAYA_OPERATION_READ_MULTIPLE_FILES) {
        RAYA_BATCH_REQUEST batch;
        if (!batch_request_decode(&frame, &batch)) {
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
            (void)send_error_frame(pipe, map_request_error(request_error));
            return;
        }
        (void)send_response_frames(pipe, data, length);
        return;
    }
    if (request.operation == RAYA_OPERATION_READ_SNAPSHOT_CHUNK) {
        if (!read_snapshot_chunk_payload(&request, expected, session, data, &length)) {
            request_error = GetLastError();
            (void)send_error_frame(pipe, map_request_error(request_error));
            return;
        }
        (void)send_response_frames(pipe, data, length);
        return;
    }
    if (request.operation == RAYA_OPERATION_CLOSE_READ_SNAPSHOT) {
        if (!close_read_snapshot(&request, expected, session)) {
            request_error = GetLastError();
            (void)send_error_frame(pipe, map_request_error(request_error));
            return;
        }
        (void)send_response_frames(pipe, data, 0);
        return;
    }
    if (request.operation == RAYA_OPERATION_WORKSPACE_ROOTS) {
        uint8_t roots[2u + RAYA_ROOT_REGISTRY_MAX_ROOTS * (1u + RAYA_MAX_ROOT_ID_BYTES)];
        size_t roots_length = 0;
        if (!raya_root_registry_encode_root_ids(&g_root_registry, roots, sizeof(roots), &roots_length) ||
            roots_length > MAX_PAYLOAD) {
            (void)send_error_frame(pipe, map_request_error(GetLastError()));
            return;
        }
        (void)send_response_frames(pipe, roots, (DWORD)roots_length);
        return;
    }
    if (request.operation == RAYA_OPERATION_LIST_DIRECTORY) {
        if (!list_directory_payload_from_registry(&request, data, &length)) {
            request_error = GetLastError();
            (void)send_error_frame(pipe, map_request_error(request_error));
            return;
        }
    } else if (request.operation == RAYA_OPERATION_GET_FILE_INFO) {
        if (!get_file_info_payload_from_registry(&request, data, &length)) {
            request_error = GetLastError();
            (void)send_error_frame(pipe, map_request_error(request_error));
            return;
        }
    } else if (request.operation == RAYA_OPERATION_READ_FILE ||
               request.operation == RAYA_OPERATION_READ_FILE_CHUNK ||
               request.operation == RAYA_OPERATION_READ_FILE_TAIL) {
        if (!read_payload_from_registry(&request, data, &length)) {
            request_error = GetLastError();
            (void)send_error_frame(pipe, map_request_error(request_error));
            return;
        }
    } else {
        (void)send_error_frame(pipe, RAYA_ERROR_UNSUPPORTED_OPERATION);
        return;
    }
    (void)send_response_frames(pipe, data, length);
}
static void WINAPI control(DWORD c){
    if(c==SERVICE_CONTROL_STOP||c==SERVICE_CONTROL_SHUTDOWN){
        g_status.dwCurrentState=SERVICE_STOP_PENDING;g_status.dwWaitHint=5000;SetServiceStatus(g_status_handle,&g_status);
        if(g_stop_event)SetEvent(g_stop_event);
        if(g_service_thread)CancelSynchronousIo(g_service_thread);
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

static void WINAPI service_main(DWORD argc,LPWSTR *argv){
    (void)argc;(void)argv;g_status_handle=RegisterServiceCtrlHandlerW(SERVICE_NAME,control);if(!g_status_handle)return;
    if(!DuplicateHandle(GetCurrentProcess(),GetCurrentThread(),GetCurrentProcess(),&g_service_thread,THREAD_TERMINATE,FALSE,0))return;
    ZeroMemory(&g_status,sizeof(g_status));g_status.dwServiceType=SERVICE_WIN32_OWN_PROCESS;
    g_status.dwControlsAccepted=SERVICE_ACCEPT_STOP|SERVICE_ACCEPT_SHUTDOWN;g_status.dwCurrentState=SERVICE_START_PENDING;
    g_status.dwWaitHint=10000;SetServiceStatus(g_status_handle,&g_status);
    PSID expected=NULL,svc=NULL;DWORD session=0;PSECURITY_DESCRIPTOR psd=NULL;HANDLE pipe=INVALID_HANDLE_VALUE;
    if(!lookup_sid(SERVICE_ACCOUNT,&svc))goto failed;
    g_service_sid=svc;
    RAYA_ROOT_HANDLE_CONFIG root_configs[RAYA_ROOT_REGISTRY_MAX_ROOTS];
    char root_ids[RAYA_ROOT_REGISTRY_MAX_ROOTS][RAYA_MAX_ROOT_ID_BYTES + 1u];
    HANDLE opened_roots[RAYA_ROOT_REGISTRY_MAX_ROOTS];
    size_t configured_root_count=0;
    ZeroMemory(root_configs,sizeof(root_configs));
    for(size_t i=0;i<RAYA_ROOT_REGISTRY_MAX_ROOTS;++i)opened_roots[i]=INVALID_HANDLE_VALUE;
    if(!verify_service_identity(svc)||!open_and_pin_programdata()||!open_and_pin_config(g_programdata_handle,svc)||
       !read_policy_from_config(g_config_handle,svc,&expected,&session)||
       !read_roots_from_config(g_config_handle,g_programdata_handle,svc,expected,root_configs,root_ids,opened_roots,&configured_root_count))goto failed;
    if(!raya_root_registry_init_secure_handles(&g_root_registry,root_configs,configured_root_count,svc,expected)){
       for(size_t i=0;i<configured_root_count;++i)CloseHandle(opened_roots[i]); goto failed;
    }
    if (!raya_snapshot_manager_init(&g_snapshot_manager, g_config_handle, svc))
        goto failed;
    if (!cleanup_mutation_orphans_all_roots(svc)) goto failed;
    g_root_handle=opened_roots[0];
    for(size_t i=1;i<configured_root_count;++i)CloseHandle(opened_roots[i]);
    LPWSTR svctext=NULL;LPWSTR usertext=NULL;
    if(!ConvertSidToStringSidW(svc,&svctext))goto failed;
    if(!ConvertSidToStringSidW(expected,&usertext)){LocalFree(svctext);goto failed;}
    wchar_t sddl[512];
    _snwprintf_s(sddl,512,_TRUNCATE,L"D:P(A;;GA;;;SY)(A;;GA;;;%ls)(A;;GRGW;;;%ls)",svctext,usertext);
    LocalFree(usertext);LocalFree(svctext);
    if(!ConvertStringSecurityDescriptorToSecurityDescriptorW(sddl,SDDL_REVISION_1,&psd,NULL))goto failed;
    g_stop_event=CreateEventW(NULL,TRUE,FALSE,NULL);if(!g_stop_event)goto failed;
    SECURITY_ATTRIBUTES sa={sizeof(sa),psd,FALSE};
    pipe=CreateNamedPipeW(PIPE_NAME,PIPE_ACCESS_DUPLEX|FILE_FLAG_FIRST_PIPE_INSTANCE|FILE_FLAG_OVERLAPPED,
        PIPE_TYPE_MESSAGE|PIPE_READMODE_MESSAGE|PIPE_WAIT|PIPE_REJECT_REMOTE_CLIENTS,1,RAYA_FRAME_WIRE_CAPACITY,RAYA_FRAME_WIRE_CAPACITY,1000,&sa);
    if(pipe==INVALID_HANDLE_VALUE)goto failed;
    g_status.dwCurrentState=SERVICE_RUNNING;g_status.dwWin32ExitCode=NO_ERROR;g_status.dwWaitHint=0;SetServiceStatus(g_status_handle,&g_status);
    while(WaitForSingleObject(g_stop_event,0)==WAIT_TIMEOUT){
        BOOL connected=connect_with_poll(pipe);
        if(connected&&WaitForSingleObject(g_stop_event,0)==WAIT_TIMEOUT)serve_one(pipe,expected,session);
        DisconnectNamedPipe(pipe);
        raya_snapshot_reap(&g_snapshot_manager);
    }
    if(pipe!=INVALID_HANDLE_VALUE)CloseHandle(pipe);pipe=INVALID_HANDLE_VALUE;
    if (g_snapshot_manager.initialized && !raya_snapshot_manager_shutdown(&g_snapshot_manager))
        err(L"shutdown snapshot manager", GetLastError());
    if(g_root_registry.initialized && !cleanup_mutation_orphans_all_roots(svc))err(L"cleanup mutation staging on shutdown",GetLastError());
    if(g_root_registry.initialized && !raya_root_registry_close(&g_root_registry))err(L"close root registry",GetLastError());
    if(g_stop_event)CloseHandle(g_stop_event);g_stop_event=NULL;
    if(g_service_thread)CloseHandle(g_service_thread);g_service_thread=NULL;
    if(g_root_handle!=INVALID_HANDLE_VALUE)CloseHandle(g_root_handle);g_root_handle=INVALID_HANDLE_VALUE;if(g_config_handle!=INVALID_HANDLE_VALUE)CloseHandle(g_config_handle);g_config_handle=INVALID_HANDLE_VALUE;if(g_programdata_handle!=INVALID_HANDLE_VALUE)CloseHandle(g_programdata_handle);g_programdata_handle=INVALID_HANDLE_VALUE;
    g_service_sid=NULL;if(psd)LocalFree(psd);if(expected)LocalFree(expected);if(svc)LocalFree(svc);
    g_status.dwCurrentState=SERVICE_STOPPED;SetServiceStatus(g_status_handle,&g_status);return;
failed:
    if(pipe!=INVALID_HANDLE_VALUE)CloseHandle(pipe);
    if (g_snapshot_manager.initialized && !raya_snapshot_manager_shutdown(&g_snapshot_manager))
        err(L"shutdown snapshot manager after startup failure", GetLastError());
    if(g_root_registry.initialized && !cleanup_mutation_orphans_all_roots(svc))err(L"cleanup mutation staging on shutdown",GetLastError());
    if(g_root_registry.initialized && !raya_root_registry_close(&g_root_registry))err(L"close root registry after startup failure",GetLastError());
    g_service_sid=NULL;if(psd)LocalFree(psd);if(expected)LocalFree(expected);if(svc)LocalFree(svc);
    if(g_root_handle!=INVALID_HANDLE_VALUE)CloseHandle(g_root_handle);g_root_handle=INVALID_HANDLE_VALUE;if(g_config_handle!=INVALID_HANDLE_VALUE)CloseHandle(g_config_handle);g_config_handle=INVALID_HANDLE_VALUE;if(g_programdata_handle!=INVALID_HANDLE_VALUE)CloseHandle(g_programdata_handle);g_programdata_handle=INVALID_HANDLE_VALUE;
    if(g_service_thread)CloseHandle(g_service_thread);g_service_thread=NULL;
    g_status.dwWin32ExitCode=GetLastError();g_status.dwCurrentState=SERVICE_STOPPED;SetServiceStatus(g_status_handle,&g_status);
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
}static BOOL cleanup_fixture(void){
    HANDLE t=NULL;PSID user=NULL;DWORD s=0;BOOL ok=FALSE;
    if(!current_user(&user,&s)){wprintf(L"cleanup init failed: current_user\\n");err(L"cleanup current_user",GetLastError());goto done;}
    if(!OpenProcessToken(GetCurrentProcess(),TOKEN_ADJUST_PRIVILEGES|TOKEN_QUERY,&t)){wprintf(L"cleanup init failed: OpenProcessToken\\n");err(L"cleanup OpenProcessToken",GetLastError());goto done;}
    if(!set_privilege(t,SE_RESTORE_NAME)){wprintf(L"cleanup init failed: enable SeRestorePrivilege\\n");err(L"cleanup SeRestorePrivilege",GetLastError());goto done;}
    if(GetFileAttributesW(ROOTS_POLICY_PATH)!=INVALID_FILE_ATTRIBUTES&&!cleanup_one(ROOTS_POLICY_PATH,FALSE,user))goto done;
    if(GetFileAttributesW(POLICY_PATH)!=INVALID_FILE_ATTRIBUTES&&!cleanup_one(POLICY_PATH,FALSE,user))goto done;
    if(GetFileAttributesW(CONFIG_PATH)!=INVALID_FILE_ATTRIBUTES){
        if(!cleanup_snapshot_directories(user))goto done;
        if(!cleanup_one(CONFIG_PATH,TRUE,user))goto done;
    }
    if(GetFileAttributesW(PAYLOAD_PATH)!=INVALID_FILE_ATTRIBUTES&&!cleanup_one(PAYLOAD_PATH,FALSE,user))goto done;
    if(!cleanup_known_test_tree(ROOT_PATH L"\\broker-mutation-acceptance",user,0u))goto done;
    if(!cleanup_known_test_tree(ROOT_PATH L"\\mcp-mutation-acceptance",user,0u))goto done;
    if(!cleanup_known_test_tree(ROOT_PATH L"\\search-cap-acceptance",user,0u))goto done;
    if(!cleanup_known_test_tree(ROOT_PATH L"\\search-deadline-acceptance",user,0u))goto done;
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
done:if(t)CloseHandle(t);if(user)LocalFree(user);return ok;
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
      if (!SetNamedPipeHandleState(g_client_pipe, &mode, NULL, NULL)) { CloseHandle(g_client_pipe); return FALSE; } }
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
    CloseHandle(g_client_pipe); g_client_pipe = INVALID_HANDLE_VALUE;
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
          CloseHandle(g_client_pipe); g_client_pipe = INVALID_HANDLE_VALUE; return FALSE;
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
    CloseHandle(g_client_pipe);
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
    OVERLAPPED ov;
    BYTE byte = 0;
    DWORD transferred = 0;
    BOOL ok = FALSE;
    _snwprintf_s(pipe_name, ARRAYSIZE(pipe_name), _TRUNCATE,
        L"\\\\.\\pipe\\RayaIoCancel-%lu-%lu", GetCurrentProcessId(), GetTickCount());
    server = CreateNamedPipeW(pipe_name, PIPE_ACCESS_INBOUND | FILE_FLAG_OVERLAPPED,
        PIPE_TYPE_BYTE | PIPE_WAIT | PIPE_REJECT_REMOTE_CLIENTS, 1, 1, 1, 1000, NULL);
    if (server == INVALID_HANDLE_VALUE) goto done;
    client = CreateFileW(pipe_name, GENERIC_WRITE, 0, NULL, OPEN_EXISTING, 0, NULL);
    if (client == INVALID_HANDLE_VALUE) goto done;
    if (!io_event_init(&ov)) goto done;
    if (ReadFile(server, &byte, sizeof(byte), &transferred, &ov) ||
        GetLastError() != ERROR_IO_PENDING)
        goto done_event;
    if (wait_io(server, &ov, 100, &transferred) || GetLastError() != ERROR_TIMEOUT)
        goto done_event;
    if (WaitForSingleObject(ov.hEvent, 0) != WAIT_OBJECT_0)
        goto done_event;
    if (GetOverlappedResult(server, &ov, &transferred, FALSE) ||
        GetLastError() != ERROR_OPERATION_ABORTED)
        goto done_event;
    ok = TRUE;
done_event:
    CloseHandle(ov.hEvent);
done:
    if (client != INVALID_HANDLE_VALUE) CloseHandle(client);
    if (server != INVALID_HANDLE_VALUE) CloseHandle(server);
    wprintf(L"%ls kernel-backed CancelIoEx pending-read drain\n", ok ? L"PASS" : L"FAIL");
    return ok ? 0 : 1;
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
    for (unsigned i = 0; i < 3; ++i) {
        marker = (BYTE)(0x5Au + i);
        if (!WriteFile(pipe, &marker, sizeof(marker), &written, NULL) ||
            written != sizeof(marker)) {
            CloseHandle(pipe);
            return 11;
        }
    }
    if (!ReadFile(pipe, &ack, sizeof(ack), &received, NULL) ||
        received != sizeof(ack) || ack != 0xA5) {
        CloseHandle(pipe);
        return 12;
    }
    CloseHandle(pipe);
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
    DWORD expected_session = 0;
    DWORD wrong_sid_size = SECURITY_MAX_SID_SIZE;
    DWORD peer_pid = 0;
    DWORD child_exit = STILL_ACTIVE;
    BYTE markers[3] = { 0 };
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
    (void)CloseHandle(token);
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

    for (unsigned i = 0; i < 3; ++i) {
        BOOL read_ok = ReadFile(pipe, &markers[i], sizeof(markers[i]),
            &transferred, NULL) && transferred == sizeof(markers[i]) &&
            markers[i] == (BYTE)(0x5Au + i);
        all_ok &= peer_auth_check(L"receive peer identity challenge marker", read_ok);
        if (!read_ok)
            goto done;

        if (i == 0) {
            all_ok &= peer_auth_check(L"authorized peer SID/session accepted",
                authenticate_client(pipe, expected_sid, expected_session));
        } else if (i == 1) {
            all_ok &= peer_auth_check(L"mismatched peer SID rejected",
                !authenticate_client(pipe, wrong_sid, expected_session));
        } else {
            all_ok &= peer_auth_check(L"mismatched peer session rejected",
                !authenticate_client(pipe, expected_sid, expected_session + 1u));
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
        CloseHandle(child_thread);
    if (child != NULL)
        CloseHandle(child);
    if (pipe != INVALID_HANDLE_VALUE)
        CloseHandle(pipe);
    if (token != NULL)
        CloseHandle(token);
    if (expected_sid != NULL)
        HeapFree(GetProcessHeap(), 0, expected_sid);
    if (wrong_sid != NULL)
        HeapFree(GetProcessHeap(), 0, wrong_sid);
    wprintf(L"PEER_AUTH_INTEGRATION_TESTS: %ls\n",
        all_ok ? L"PASS" : L"FAIL");
    return all_ok ? 0 : 1;
}
int wmain(int argc,wchar_t **argv){
    if(argc==2&&!wcscmp(argv[1],L"--peer-auth-test"))return peer_auth_test();
    if(argc==2&&!wcscmp(argv[1],L"--io-cancel-test"))return io_cancel_test();
    if(argc==3&&!wcscmp(argv[1],L"--peer-auth-client"))return peer_auth_client(argv[2]);
    if(argc==2&&!wcscmp(argv[1],L"--prepare"))return prepare_fixture()?0:1;
    if(argc==2&&!wcscmp(argv[1],L"--install-image"))return install_image()?0:1;
    if(argc==2&&!wcscmp(argv[1],L"--cleanup"))return cleanup_fixture()?0:1;
    if(argc==2&&!wcscmp(argv[1],L"--client-test"))return client_test();
    if(argc==2&&!wcscmp(argv[1],L"--client-snapshot-hold-test"))return client_snapshot_test(TRUE)?0:2;
    if(argc==2&&!wcscmp(argv[1],L"--service")){
        SERVICE_TABLE_ENTRYW table[]={{(LPWSTR)SERVICE_NAME,service_main},{NULL,NULL}};
        if(!StartServiceCtrlDispatcherW(table)){err(L"StartServiceCtrlDispatcher",GetLastError());return 1;}return 0;
    }
    return 64;
}
