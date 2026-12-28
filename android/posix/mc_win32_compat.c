#define _POSIX_C_SOURCE 200809L
#include "mc_win32_compat.h"
#include <fcntl.h>
#include <stdlib.h>
#include <sys/mman.h>
#include <sys/stat.h>
#include <time.h>
#include <unistd.h>
#ifndef MAP_FAILED
#define MAP_FAILED ((void *)-1)
#endif
typedef struct McMappingHandle { int fd; size_t size; } McMappingHandle;
static size_t s_last_mapping_size;
/* Current protocol name is ASCII: Local\\MarioCraft_v1 -> /Local_MarioCraft_v1. */
static int mc_posix_name(const wchar_t *wide, char *out, size_t capacity) {
    if (!wide || !out || capacity < 2) { errno = EINVAL; return 0; }
    size_t used = 0; out[used++] = '/';
    for (size_t i = 0; wide[i] != L'\\0'; ++i) {
        wchar_t ch = wide[i];
        if (ch == L'\\\\' || ch == L'/') ch = L'_';
        if (ch > 0x7f || used + 1 >= capacity) { errno = EINVAL; return 0; }
        out[used++] = (char)ch;
    }
    out[used] = '\\0';
    return used > 1;
}
HANDLE MC_CreateFileMappingW(HANDLE file, void *security, DWORD protect,
                             DWORD high, DWORD low, const wchar_t *name) {
    (void)file; (void)security; (void)protect;
    uint64_t requested = ((uint64_t)high << 32) | low;
    if (!requested || requested > (uint64_t)SIZE_MAX) { errno = EINVAL; return NULL; }
    char posix_name[128];
    if (!mc_posix_name(name, posix_name, sizeof(posix_name))) return NULL;
    int fd = shm_open(posix_name, O_RDWR | O_CREAT | O_EXCL, 0600);
    if (fd >= 0) {
        if (ftruncate(fd, (off_t)requested) != 0) {
            int saved = errno; close(fd); shm_unlink(posix_name); errno = saved; return NULL;
        }
    } else if (errno == EEXIST) {
        fd = shm_open(posix_name, O_RDWR, 0600);
        if (fd < 0) return NULL;
        struct stat st;
        if (fstat(fd, &st) != 0 || st.st_size < (off_t)requested) {
            int saved = errno ? errno : EOVERFLOW; close(fd); errno = saved; return NULL;
        }
    } else return NULL;
    McMappingHandle *h = (McMappingHandle *)calloc(1, sizeof(*h));
    if (!h) { int saved = errno; close(fd); errno = saved ? saved : ENOMEM; return NULL; }
    h->fd = fd; h->size = (size_t)requested; s_last_mapping_size = h->size;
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
    int result = close(h->fd); free(h); return result == 0;
}
size_t MC_VirtualQuery(const void *address, MEMORY_BASIC_INFORMATION *info, size_t size) {
    if (!address || !info || size < sizeof(*info)) { errno = EINVAL; return 0; }
    info->BaseAddress = (void *)address; info->RegionSize = s_last_mapping_size;
    return sizeof(*info);
}
DWORD MC_GetLastError(void) { return (DWORD)errno; }
uint64_t MC_GetTickCount64(void) {
    struct timespec ts; if (clock_gettime(CLOCK_MONOTONIC, &ts) != 0) return 0;
    return (uint64_t)ts.tv_sec * 1000u + (uint64_t)ts.tv_nsec / 1000000u;
}
DWORD MC_GetCurrentProcessId(void) { return (DWORD)getpid(); }
BOOL MC_QueryPerformanceCounter(LARGE_INTEGER *v) {
    if (!v) { errno = EINVAL; return 0; }
    struct timespec ts; if (clock_gettime(CLOCK_MONOTONIC, &ts) != 0) return 0;
    v->QuadPart = (int64_t)ts.tv_sec * 1000000000LL + ts.tv_nsec; return 1;
}
BOOL MC_QueryPerformanceFrequency(LARGE_INTEGER *v) {
    if (!v) { errno = EINVAL; return 0; }
    v->QuadPart = 1000000000LL; return 1;
}
