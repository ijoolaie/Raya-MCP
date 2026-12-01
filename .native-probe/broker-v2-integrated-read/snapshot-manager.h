#ifndef RAYA_READ_SNAPSHOT_MANAGER_H
#define RAYA_READ_SNAPSHOT_MANAGER_H

#include <windows.h>
#include <bcrypt.h>
#include <stdint.h>

#define RAYA_SNAPSHOT_TOKEN_BYTES 32u
#define RAYA_SNAPSHOT_MAX_BYTES (16u * 1024u * 1024u)
#define RAYA_SNAPSHOT_MAX_COUNT 8u
#define RAYA_SNAPSHOT_MAX_PER_CLIENT 2u
#define RAYA_SNAPSHOT_IDLE_TTL_MS 60000ULL
#define RAYA_SNAPSHOT_ABSOLUTE_TTL_MS 300000ULL
#define RAYA_SNAPSHOT_MAX_CHUNK (256u * 1024u)

typedef struct RAYA_READ_SNAPSHOT_ENTRY RAYA_READ_SNAPSHOT_ENTRY;

typedef struct RAYA_READ_SNAPSHOT_MANAGER {
    SRWLOCK lock;
    HANDLE private_directory;
    BOOL private_directory_delete_marked;
    BYTE service_sid[SECURITY_MAX_SID_SIZE];
    DWORD service_sid_length;
    BCRYPT_ALG_HANDLE sha256;
    RAYA_READ_SNAPSHOT_ENTRY *entries[RAYA_SNAPSHOT_MAX_COUNT];
    BOOL initialized;
    BOOL closing;
} RAYA_READ_SNAPSHOT_MANAGER;

BOOL raya_snapshot_manager_init(
    RAYA_READ_SNAPSHOT_MANAGER *manager,
    HANDLE pinned_config_directory,
    PSID service_sid);

BOOL raya_snapshot_create(
    RAYA_READ_SNAPSHOT_MANAGER *manager,
    HANDLE validated_source,
    PSID authenticated_client_sid,
    DWORD authenticated_session,
    const char *root_id,
    BYTE token_out[RAYA_SNAPSHOT_TOKEN_BYTES],
    ULONGLONG *size_out);

BOOL raya_snapshot_read(
    RAYA_READ_SNAPSHOT_MANAGER *manager,
    const BYTE token[RAYA_SNAPSHOT_TOKEN_BYTES],
    PSID authenticated_client_sid,
    DWORD authenticated_session,
    const char *root_id,
    ULONGLONG offset,
    DWORD requested_bytes,
    BYTE *output,
    DWORD output_capacity,
    DWORD *bytes_read,
    ULONGLONG *total_size);

BOOL raya_snapshot_close(
    RAYA_READ_SNAPSHOT_MANAGER *manager,
    const BYTE token[RAYA_SNAPSHOT_TOKEN_BYTES],
    PSID authenticated_client_sid,
    DWORD authenticated_session,
    const char *root_id);

/* Exposed for deterministic lifecycle tests; production passes GetTickCount64(). */
void raya_snapshot_reap_at(RAYA_READ_SNAPSHOT_MANAGER *manager, ULONGLONG now_ms);
void raya_snapshot_reap(RAYA_READ_SNAPSHOT_MANAGER *manager);
#ifdef RAYA_SNAPSHOT_TESTING
#define RAYA_SNAPSHOT_TEST_FAIL_AFTER_PRIVATE_CREATE 1u
#define RAYA_SNAPSHOT_TEST_FAIL_DURING_COPY 2u
#define RAYA_SNAPSHOT_TEST_FAIL_READ_BEFORE_IO 3u
#define RAYA_SNAPSHOT_TEST_FAIL_CLOSE_ENTRY 4u
void raya_snapshot_test_fail_next(DWORD failpoint);
SIZE_T raya_snapshot_test_active_count(RAYA_READ_SNAPSHOT_MANAGER *manager);
BOOL raya_snapshot_test_set_times(RAYA_READ_SNAPSHOT_MANAGER *manager, const BYTE token[RAYA_SNAPSHOT_TOKEN_BYTES], PSID client_sid, DWORD session, const char *root_id, ULONGLONG created_ms, ULONGLONG last_access_ms);
#endif
BOOL raya_snapshot_manager_shutdown(RAYA_READ_SNAPSHOT_MANAGER *manager);

#endif
