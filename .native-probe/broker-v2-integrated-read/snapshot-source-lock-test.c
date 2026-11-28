#define UNICODE
#define _UNICODE
#include <windows.h>
#include <stdio.h>
#include <string.h>

static int failures = 0;
static void check(BOOL condition, const char *name) {
    if (condition) printf("PASS %s\n", name);
    else { printf("FAIL %s error=%lu\n", name, (unsigned long)GetLastError()); ++failures; }
}
static BOOL write_seed(const wchar_t *path) {
    HANDLE h = CreateFileW(path, GENERIC_WRITE, 0, NULL, CREATE_ALWAYS,
        FILE_ATTRIBUTE_NORMAL, NULL);
    DWORD written = 0;
    const char bytes[] = "snapshot-source-lock-test";
    BOOL ok = h != INVALID_HANDLE_VALUE &&
        WriteFile(h, bytes, (DWORD)(sizeof(bytes) - 1), &written, NULL) &&
        written == sizeof(bytes) - 1;
    if (h != INVALID_HANDLE_VALUE) CloseHandle(h);
    return ok;
}
int wmain(void) {
    wchar_t temp_dir[MAX_PATH], path[MAX_PATH];
    HANDLE source = INVALID_HANDLE_VALUE, attempt = INVALID_HANDLE_VALUE;
    HANDLE writer = INVALID_HANDLE_VALUE, mapping = NULL;
    volatile char *view = NULL;
    DWORD error = 0;
    if (!GetTempPathW(MAX_PATH, temp_dir) ||
        !GetTempFileNameW(temp_dir, L"rys", 0, path) ||
        !write_seed(path)) {
        printf("FAIL setup error=%lu\n", (unsigned long)GetLastError());
        return 2;
    }

    source = CreateFileW(path, GENERIC_READ, FILE_SHARE_READ, NULL,
        OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, NULL);
    check(source != INVALID_HANDLE_VALUE, "open validated read-only source with FILE_SHARE_READ");
    if (source == INVALID_HANDLE_VALUE) goto cleanup;

    attempt = CreateFileW(path, GENERIC_WRITE, FILE_SHARE_READ, NULL,
        OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, NULL);
    error = GetLastError();
    check(attempt == INVALID_HANDLE_VALUE && error == ERROR_SHARING_VIOLATION,
        "active source HANDLE blocks a concurrent writer");
    if (attempt != INVALID_HANDLE_VALUE) { CloseHandle(attempt); attempt = INVALID_HANDLE_VALUE; }

    attempt = CreateFileW(path, DELETE, FILE_SHARE_READ, NULL,
        OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, NULL);
    error = GetLastError();
    check(attempt == INVALID_HANDLE_VALUE && error == ERROR_SHARING_VIOLATION,
        "active source HANDLE blocks delete/rename access");
    if (attempt != INVALID_HANDLE_VALUE) { CloseHandle(attempt); attempt = INVALID_HANDLE_VALUE; }
    CloseHandle(source); source = INVALID_HANDLE_VALUE;

    writer = CreateFileW(path, GENERIC_READ | GENERIC_WRITE,
        FILE_SHARE_READ | FILE_SHARE_WRITE, NULL, OPEN_EXISTING,
        FILE_ATTRIBUTE_NORMAL, NULL);
    check(writer != INVALID_HANDLE_VALUE, "open pre-existing shared writer");
    if (writer == INVALID_HANDLE_VALUE) goto cleanup;
    source = CreateFileW(path, GENERIC_READ, FILE_SHARE_READ, NULL,
        OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, NULL);
    error = GetLastError();
    check(source == INVALID_HANDLE_VALUE && error == ERROR_SHARING_VIOLATION,
        "source open fails when a writer already exists");
    if (source != INVALID_HANDLE_VALUE) { CloseHandle(source); source = INVALID_HANDLE_VALUE; }
    CloseHandle(writer); writer = INVALID_HANDLE_VALUE;

    writer = CreateFileW(path, GENERIC_READ | GENERIC_WRITE,
        FILE_SHARE_READ | FILE_SHARE_WRITE, NULL, OPEN_EXISTING,
        FILE_ATTRIBUTE_NORMAL, NULL);
    check(writer != INVALID_HANDLE_VALUE, "open writer for mapped-view test");
    if (writer == INVALID_HANDLE_VALUE) goto cleanup;
    mapping = CreateFileMappingW(writer, NULL, PAGE_READWRITE, 0, 0, NULL);
    check(mapping != NULL, "create writable file mapping");
    if (mapping == NULL) goto cleanup;
    view = (volatile char *)MapViewOfFile(mapping, FILE_MAP_WRITE, 0, 0, 0);
    check(view != NULL, "map writable view");
    if (view == NULL) goto cleanup;

    CloseHandle(writer); writer = INVALID_HANDLE_VALUE;
    source = CreateFileW(path, GENERIC_READ, FILE_SHARE_READ, NULL,
        OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, NULL);
    error = GetLastError();
    if (source == INVALID_HANDLE_VALUE && error == ERROR_SHARING_VIOLATION) {
        check(TRUE, "writable mapped view prevents a conflicting read snapshot open");
    } else if (source != INVALID_HANDLE_VALUE) {
        view[0] = 'X';
        FlushViewOfFile((const void *)view, 1);
        char observed = 0;
        DWORD got = 0;
        BOOL read_ok = ReadFile(source, &observed, 1, &got, NULL) && got == 1;
        check(read_ok && observed == 'X',
            "mapped writer can mutate bytes while read snapshot HANDLE is open");
    } else {
        check(FALSE, "mapped-view sharing result is understood");
    }

cleanup:
    if (source != INVALID_HANDLE_VALUE) CloseHandle(source);
    if (writer != INVALID_HANDLE_VALUE) CloseHandle(writer);
    if (view != NULL) UnmapViewOfFile((const void *)view);
    if (mapping != NULL) CloseHandle(mapping);
    DeleteFileW(path);
    printf("%s failures=%d\n", failures == 0 ? "SNAPSHOT_SOURCE_LOCK_ACCEPTANCE_PASS" :
        "SNAPSHOT_SOURCE_LOCK_ACCEPTANCE_FAIL", failures);
    return failures == 0 ? 0 : 1;
}