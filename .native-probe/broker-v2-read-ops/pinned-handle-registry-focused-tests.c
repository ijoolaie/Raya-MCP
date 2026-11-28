#define main root_security_policy_legacy_main
#include "root-security-policy-tests.c"
#undef main

int main(void)
{
    SID_FIXTURES sids;
    wchar_t temp[MAX_PATH];
    wchar_t valid_path[MAX_PATH];
    wchar_t invalid_path[MAX_PATH];
    DWORD temp_length;
    BOOL valid_created = FALSE;
    BOOL invalid_created = FALSE;

    printf("PINNED_HANDLE_REGISTRY_TEST_BEGIN\n");
    CHECK("initialize SID fixtures", init_sid_fixtures(&sids));
    if (failed != 0) {
        free_sid_fixtures(&sids);
        return 1;
    }

    temp_length = GetTempPathW(MAX_PATH, temp);
    CHECK("obtain temp directory", temp_length != 0 && temp_length < MAX_PATH);
    if (temp_length == 0 || temp_length >= MAX_PATH) {
        free_sid_fixtures(&sids);
        return 1;
    }

    (void)swprintf_s(valid_path, MAX_PATH,
        L"%sRayaPinnedRegistry-%lu-%llu-valid", temp,
        (unsigned long)GetCurrentProcessId(),
        (unsigned long long)GetTickCount64());
    (void)swprintf_s(invalid_path, MAX_PATH,
        L"%sRayaPinnedRegistry-%lu-%llu-invalid", temp,
        (unsigned long)GetCurrentProcessId(),
        (unsigned long long)GetTickCount64());
    valid_created = create_policy_directory(valid_path, &sids, 0);
    invalid_created = create_policy_directory(invalid_path, &sids, 1);
    CHECK("create valid and invalid DACL fixtures", valid_created && invalid_created);

    if (valid_created && invalid_created) {
        {
            RAYA_ROOT_REGISTRY registry = { 0 };
            HANDLE original = open_policy_directory(valid_path);
            RAYA_ROOT_HANDLE_CONFIG config = { "pinned", original };
            CHECK("open already-pinned root HANDLE", original != INVALID_HANDLE_VALUE);
            CHECK("secure registry duplicates and accepts pinned HANDLE",
                original != INVALID_HANDLE_VALUE &&
                raya_root_registry_init_secure_handles(&registry, &config, 1,
                    sids.service, sids.client));
            CHECK("registry owns a distinct duplicate HANDLE",
                registry.initialized && registry.count == 1 &&
                registry.entries[0].root_handle != original);
            CHECK("registry close preserves caller-owned HANDLE",
                raya_root_registry_close(&registry) &&
                GetFileType(original) == FILE_TYPE_DISK);
            if (original != INVALID_HANDLE_VALUE)
                CloseHandle(original);
        }

        {
            RAYA_ROOT_REGISTRY registry = { 0 };
            HANDLE valid = open_policy_directory(valid_path);
            HANDLE invalid = open_policy_directory(invalid_path);
            RAYA_ROOT_HANDLE_CONFIG configs[2] = {
                { "first", valid }, { "second", invalid }
            };
            CHECK("atomic initialization rejects later invalid root",
                valid != INVALID_HANDLE_VALUE && invalid != INVALID_HANDLE_VALUE &&
                !raya_root_registry_init_secure_handles(&registry, configs, 2,
                    sids.service, sids.client) &&
                !registry.initialized && registry.count == 0);
            CHECK("failed init preserves both borrowed HANDLEs",
                GetFileType(valid) == FILE_TYPE_DISK &&
                GetFileType(invalid) == FILE_TYPE_DISK);
            if (valid != INVALID_HANDLE_VALUE) CloseHandle(valid);
            if (invalid != INVALID_HANDLE_VALUE) CloseHandle(invalid);
        }

        {
            RAYA_ROOT_REGISTRY registry = { 0 };
            RAYA_ROOT_HANDLE_CONFIG config = { "invalid", INVALID_HANDLE_VALUE };
            CHECK("reject invalid borrowed HANDLE",
                !raya_root_registry_init_secure_handles(&registry, &config, 1,
                    sids.service, sids.client) &&
                !registry.initialized && registry.count == 0);
        }
    }

    if (valid_created) (void)RemoveDirectoryW(valid_path);
    if (invalid_created) (void)RemoveDirectoryW(invalid_path);
    free_sid_fixtures(&sids);
    printf("PINNED_HANDLE_REGISTRY_TESTS: %u passed, %u failed\n", passed, failed);
    return failed == 0 ? 0 : 1;
}
