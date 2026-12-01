#ifndef RAYA_ROOT_REGISTRY_H
#define RAYA_ROOT_REGISTRY_H

#include <windows.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "handle-chain.h"
#include "read-frame.h"

#define RAYA_ROOT_REGISTRY_MAX_ROOTS 8u

typedef struct RAYA_ROOT_CONFIG {
    const char *root_id;
    const wchar_t *absolute_path;
} RAYA_ROOT_CONFIG;

typedef struct RAYA_ROOT_HANDLE_CONFIG {
    const char *root_id;
    HANDLE root_handle; /* Borrowed input; registry duplicates and owns its copy. */
} RAYA_ROOT_HANDLE_CONFIG;

typedef struct RAYA_ROOT_ENTRY {
    char root_id[RAYA_MAX_ROOT_ID_BYTES + 1u];
    HANDLE root_handle;
} RAYA_ROOT_ENTRY;

typedef struct RAYA_REQUEST_CONTEXT RAYA_REQUEST_CONTEXT;
typedef struct RAYA_ROOT_REGISTRY {
    SRWLOCK lock;
    SRWLOCK deferred_context_lock;
    RAYA_REQUEST_CONTEXT *deferred_contexts;
    RAYA_ROOT_ENTRY entries[RAYA_ROOT_REGISTRY_MAX_ROOTS];
    size_t count;
    size_t active_contexts;
    bool initialized;
    bool closing;
} RAYA_ROOT_REGISTRY;

#define RAYA_WORKSPACE_LIST_MAX_ENTRIES_PER_ROOT 64u

typedef struct RAYA_WORKSPACE_ROOT_LIST {
    char root_id[RAYA_MAX_ROOT_ID_BYTES + 1u];
    uint32_t error_code; /* raya_error_code; zero means success. */
    bool truncated;
    RAYA_DIRECTORY_PAGE page;
} RAYA_WORKSPACE_ROOT_LIST;

typedef struct RAYA_WORKSPACE_LIST {
    size_t count;
    RAYA_WORKSPACE_ROOT_LIST roots[RAYA_ROOT_REGISTRY_MAX_ROOTS];
} RAYA_WORKSPACE_LIST;
typedef struct RAYA_FILE_INFO {
    ULONGLONG size;
    ULONGLONG link_count;
    DWORD attributes;
    FILETIME creation_time;
    FILETIME last_access_time;
    FILETIME last_write_time;
    bool directory;
    bool reparse_point;
    bool delete_pending;
} RAYA_FILE_INFO;

struct RAYA_REQUEST_CONTEXT {
    RAYA_ROOT_REGISTRY *registry;
    RAYA_REQUEST_CONTEXT *deferred_next;
    bool deferred;
    HANDLE root_handle;       /* Borrowed from registry while active. */
    HANDLE directory_handle;  /* Borrowed root or last HANDLE in directory_chain. */
    HANDLE file_handle;       /* Owned by this context for file reads or metadata. */
    ULONGLONG file_size;
    uint64_t offset;
    uint32_t length;
    uint16_t operation;
    SRWLOCK io_lock;
    RAYA_HANDLE_CHAIN directory_chain;
    bool active;
};

/* Configured paths are trusted service configuration, never request input.
   Registry and context objects must be zero-initialized before first use. */
BOOL raya_root_registry_init(
    RAYA_ROOT_REGISTRY *registry,
    const RAYA_ROOT_CONFIG *configs,
    size_t config_count);

/* Enforces the protected root policy: service SID owns the root; exactly four
   inheritable allow ACEs exist for service, SYSTEM, Administrators and the
   authorized client (read-only). */
BOOL raya_validate_root_security(HANDLE root, PSID service_sid, PSID client_sid);

/* Opens configured roots, then validates owner and exact protected DACL before
   returning a usable registry. The caller must independently authenticate the
   service identity and authorized client SID supplied to this test-only API. */
BOOL raya_root_registry_init_secure(
    RAYA_ROOT_REGISTRY *registry,
    const RAYA_ROOT_CONFIG *configs,
    size_t config_count,
    PSID service_sid,
    PSID client_sid);
/* Initializes from already pinned root HANDLEs. Inputs remain caller-owned;
   the registry duplicates each HANDLE and validates the duplicate's type,
   reparse/delete state, owner and exact protected DACL before publication. */
BOOL raya_root_registry_init_secure_handles(
    RAYA_ROOT_REGISTRY *registry,
    const RAYA_ROOT_HANDLE_CONFIG *configs,
    size_t config_count,
    PSID service_sid,
    PSID client_sid);
/* Refuses to close while any request context is active. */
BOOL raya_root_registry_close(RAYA_ROOT_REGISTRY *registry);
/* Pins registry lifetime while returning a borrowed configured root HANDLE. */
BOOL raya_root_registry_acquire_root(RAYA_ROOT_REGISTRY *registry, const char *root_id, HANDLE *root_handle);
void raya_root_registry_release_root(RAYA_ROOT_REGISTRY *registry);
/* Opens a mutation-capable view of the same pinned directory HANDLE without
   reopening by path. The returned HANDLE is owned by the caller and must be
   released with raya_root_registry_release_mutation_root. */
BOOL raya_root_registry_acquire_mutation_root(
    RAYA_ROOT_REGISTRY *registry, const char *root_id, HANDLE *root_handle);
void raya_root_registry_release_mutation_root(
    RAYA_ROOT_REGISTRY *registry, HANDLE root_handle);

/* Encodes configured root IDs only: u16 count, then repeated u8 length + ASCII ID.
   Absolute filesystem paths are never returned by this protocol operation. */
BOOL raya_root_registry_encode_root_ids(
    RAYA_ROOT_REGISTRY *registry,
    uint8_t *payload,
    size_t payload_capacity,
    size_t *written);

/* Lists one bounded first page for each configured root, isolating per-root
   failures. Uses independent identity-verified root HANDLE views, returns
   rootIds and relative entry names only, and holds a registry reference until
   every enumeration finishes. This is a test-only workspace_list adapter. */
BOOL raya_root_registry_list_roots(
    RAYA_ROOT_REGISTRY *registry,
    size_t max_entries_per_root,
    RAYA_WORKSPACE_LIST *result);
void raya_workspace_list_free(RAYA_WORKSPACE_LIST *result);
/* Resolves request.root_id to a configured pinned root HANDLE, then acquires
   request-scoped directory/file HANDLEs relative to that root. READ_FILE,
   GET_FILE_INFO, READ_FILE_CHUNK and READ_FILE_TAIL open the final regular file;
   LIST_DIRECTORY pins the requested directory. Root-level LIST_DIRECTORY gets
   an independent root HANDLE view validated by volume serial and file ID. */
BOOL raya_request_context_begin(
    RAYA_ROOT_REGISTRY *registry,
    const raya_request *request,
    ULONGLONG maximum_file_size,
    RAYA_REQUEST_CONTEXT *context);

/* Reads READ_FILE, READ_FILE_CHUNK or READ_FILE_TAIL using the same validated
   file HANDLE. READ_FILE_CHUNK clamps its requested length to bytes remaining
   at EOF and rejects offsets beyond EOF. All reads are bounded by the 256 KiB
   response limit. Calls on one context are serialized. */
BOOL raya_request_context_read(
    RAYA_REQUEST_CONTEXT *context,
    void *buffer,
    size_t buffer_capacity,
    DWORD *bytes_read);

/* Returns metadata queried from the same validated file HANDLE. */
BOOL raya_request_context_get_file_info(
    RAYA_REQUEST_CONTEXT *context,
    RAYA_FILE_INFO *info);

/* Closes owned file/chain HANDLEs and releases the registry active-context ref.
   The caller must stop and join all users of this context before close; the
   per-context lock serializes read/metadata calls, not context destruction. */
BOOL raya_request_context_close(RAYA_REQUEST_CONTEXT *context);
BOOL raya_request_context_defer_close(RAYA_REQUEST_CONTEXT *context);
BOOL raya_root_registry_drain_deferred_contexts(RAYA_ROOT_REGISTRY *registry);

#endif
