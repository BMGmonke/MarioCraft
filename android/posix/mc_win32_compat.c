#define _POSIX_C_SOURCE 200809L
#include "mc_win32_compat.h"
#include <fcntl.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/mman.h>
#include <sys/stat.h>
#include <time.h>
#include <unistd.h>
#ifndef MAP_FAILED
#define MAP_FAILED ((void *)-1)
#endif
#ifndef O_CLOEXEC
#define O_CLOEXEC 0
#endif

typedef struct McMappingHandle { int fd; size_t size; } McMappingHandle;
static size_t s_last_mapping_size;

/*
 * Android's public NDK does not expose shm_open(). Use a file-backed mmap in the
 * app-private temp directory instead. Both endpoints must run under the same UID.
 * The launcher should set MARIOCRAFT_SHM_PATH for Minecraft and its companion.
 */
static int mc_mapping_path(char *out, size_t capacity) {
    const char *path = getenv("MARIOCRAFT_SHM_PATH");
    if (path && path[0]) {
        size_t n = strlen(path);
        if (n + 1 > capacity) { errno = ENAMETOOLONG; return 0; }
        memcpy(out, path, n + 1);
        return 1;
    }
    const char *tmp = getenv("TMPDIR");
    if (!tmp || !tmp[0]) { errno = ENOENT; return 0; }
    int n = snprintf(out, capacity, "%s/mariocraft-shared.bin", tmp);
    if (n < 0 || (size_t)n >= capacity) { errno = ENAMETOOLONG; return 0; }
    return 1;
}

HANDLE MC_CreateFileMappingW(HANDLE file, void *security, DWORD protect,
                             DWORD high, DWORD low, const wchar_t *name) {
    (void)file; (void)security; (void)protect; (void)name;
    uint64_t requested = ((uint64_t)high << 32) | low;
    if (!requested || requested > (uint64_t)SIZE_MAX) { errno = EINVAL; return NULL; }

    char path[4096];
    if (!mc_mapping_path(path, sizeof(path))) return NULL;

    int fd = open(path, O_RDWR | O_CREAT | O_EXCL | O_CLOEXEC, 0600);
    if (fd >= 0) {
        if (ftruncate(fd, (off_t)requested) != 0) {
            int saved = errno; close(fd); unlink(path); errno = saved; return NULL;
        }
    } else if (errno == EEXIST) {
        fd = open(path, O_RDWR | O_CLOEXEC);
        if (fd < 0) return NULL;
        struct stat st;
        if (fstat(fd, &st) != 0) {
            int saved = errno; close(fd); errno = saved; return NULL;
        }
        if (st.st_size < (off_t)requested && ftruncate(fd, (off_t)requested) != 0) {
            int saved = errno; close(fd); errno = saved; return NULL;
        }
    } else {
        return NULL;
    }

    McMappingHandle *h = (McMappingHandle *)calloc(1, sizeof(*h));
    if (!h) { int saved = errno; close(fd); errno = saved ? saved : ENOMEM; return NULL; }
    h->fd = fd;
    h->size = (size_t)requested;
    s_last_mapping_size = h->size;
    return (HANDLE)h;
}

void *MC_MapViewOfFile(HANDLE opaque, DWORD access, DWORD high, DWORD low, size_t bytes) {
    (void)access; (void)high; (void)low;
    McMappingHandle *h = (McMappingHandle *)opaque;
    if (!h) { errno = EINVAL; return NULL; }
    size_t length = bytes ? bytes : h->size;
    if (length > h->size) { errno = EINVAL; return NULL; }
    void *p = mmap(NULL, length, PROT_READ | PROT_WRITE, MAP_SHARED, h->fd, 0);
    if (p == MAP_FAILED) return NULL;
    s_last_mapping_size = length;
    return p;
}

BOOL MC_CloseHandle(HANDLE opaque) {
    McMappingHandle *h = (McMappingHandle *)opaque;
    if (!h) { errno = EINVAL; return 0; }
    int result = close(h->fd);
    free(h);
    return result == 0;
}

size_t MC_VirtualQuery(const void *address, MEMORY_BASIC_INFORMATION *info, size_t size) {
    if (!address || !info || size < sizeof(*info)) { errno = EINVAL; return 0; }
    info->BaseAddress = (void *)address;
    info->RegionSize = s_last_mapping_size;
    return sizeof(*info);
}

DWORD MC_GetLastError(void) { return (DWORD)errno; }

uint64_t MC_GetTickCount64(void) {
    struct timespec ts;
    if (clock_gettime(CLOCK_MONOTONIC, &ts) != 0) return 0;
    return (uint64_t)ts.tv_sec * 1000u + (uint64_t)ts.tv_nsec / 1000000u;
}

DWORD MC_GetCurrentProcessId(void) { return (DWORD)getpid(); }

BOOL MC_QueryPerformanceCounter(LARGE_INTEGER *v) {
    if (!v) { errno = EINVAL; return 0; }
    struct timespec ts;
    if (clock_gettime(CLOCK_MONOTONIC, &ts) != 0) return 0;
    v->QuadPart = (int64_t)ts.tv_sec * 1000000000LL + ts.tv_nsec;
    return 1;
}

BOOL MC_QueryPerformanceFrequency(LARGE_INTEGER *v) {
    if (!v) { errno = EINVAL; return 0; }
    v->QuadPart = 1000000000LL;
    return 1;
}
