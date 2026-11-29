#ifndef RAYA_MUTATION_OPS_H
#define RAYA_MUTATION_OPS_H

#include <windows.h>
#include <stdint.h>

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
