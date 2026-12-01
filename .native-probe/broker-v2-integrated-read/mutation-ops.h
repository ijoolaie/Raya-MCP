#ifndef RAYA_MUTATION_OPS_H
#define RAYA_MUTATION_OPS_H

#include <windows.h>
#include <stdint.h>

#define RAYA_MUTATION_TEST_FAIL_AFTER_TEMP_CREATE 1u
#define RAYA_MUTATION_TEST_FAIL_DURING_TEMP_WRITE 2u
#define RAYA_MUTATION_TEST_FAIL_AFTER_RENAME 3u
#ifdef RAYA_MUTATION_TESTING
void raya_mutation_test_fail_next(DWORD failpoint);
#endif

typedef struct RAYA_PUBLISH_DIAGNOSTIC {
    DWORD native_status;
    ULONG_PTR io_information;
    DWORD temp_volume_serial;
    DWORD temp_file_index_high;
    DWORD temp_file_index_low;
    ULONGLONG temp_size;
    wchar_t temp_leaf[64];
    wchar_t destination_leaf[256];
} RAYA_PUBLISH_DIAGNOSTIC;

BOOL raya_publish_file_exclusive_ex(
    HANDLE staging_parent, HANDLE destination_parent, const wchar_t *destination_leaf,
    const void *data, DWORD data_length, BOOL *committed, const char **failure_stage,
    RAYA_PUBLISH_DIAGNOSTIC *diagnostic);
BOOL raya_publish_file_exclusive(
    HANDLE staging_parent, HANDLE destination_parent, const wchar_t *destination_leaf,
    const void *data, DWORD data_length, BOOL *committed);
BOOL raya_create_directory_path_relative(
    HANDLE root, const wchar_t *relative_path, BOOL recursive,
    DWORD *created_count, DWORD *existing_count, BOOL *committed);
BOOL raya_cleanup_orphan_mutation_files(HANDLE staging_parent, PSID service_sid, DWORD *removed_count);
BOOL raya_move_file_relative(
    HANDLE source_parent, const wchar_t *source_leaf,
    HANDLE destination_parent, const wchar_t *destination_leaf,
    BOOL *committed);

#endif
