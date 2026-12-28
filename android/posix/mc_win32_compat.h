#ifndef MARIOCRAFT_MC_WIN32_COMPAT_H
#define MARIOCRAFT_MC_WIN32_COMPAT_H
/* Minimal Win32 IPC/timing compatibility surface for Android. */
#include <errno.h>
#include <stddef.h>
#include <stdint.h>
#include <wchar.h>
#ifdef __cplusplus
extern "C" {
#endif
typedef void *HANDLE;
typedef int BOOL;
typedef uint32_t DWORD;
typedef int64_t LONGLONG;
typedef struct LARGE_INTEGER { int64_t QuadPart; } LARGE_INTEGER;
typedef struct MEMORY_BASIC_INFORMATION { void *BaseAddress; size_t RegionSize; } MEMORY_BASIC_INFORMATION;
#define INVALID_HANDLE_VALUE ((HANDLE)(intptr_t)-1)
#define PAGE_READWRITE 0x04u
#define FILE_MAP_ALL_ACCESS 0x000F001Fu
HANDLE MC_CreateFileMappingW(HANDLE, void *, DWORD, DWORD, DWORD, const wchar_t *);
void *MC_MapViewOfFile(HANDLE, DWORD, DWORD, DWORD, size_t);
BOOL MC_CloseHandle(HANDLE);
size_t MC_VirtualQuery(const void *, MEMORY_BASIC_INFORMATION *, size_t);
DWORD MC_GetLastError(void);
uint64_t MC_GetTickCount64(void);
DWORD MC_GetCurrentProcessId(void);
BOOL MC_QueryPerformanceCounter(LARGE_INTEGER *);
BOOL MC_QueryPerformanceFrequency(LARGE_INTEGER *);
#define CreateFileMappingW MC_CreateFileMappingW
#define MapViewOfFile MC_MapViewOfFile
#define CloseHandle MC_CloseHandle
#define VirtualQuery MC_VirtualQuery
#define GetLastError MC_GetLastError
#define GetTickCount64 MC_GetTickCount64
#define GetCurrentProcessId MC_GetCurrentProcessId
#define QueryPerformanceCounter MC_QueryPerformanceCounter
#define QueryPerformanceFrequency MC_QueryPerformanceFrequency
#include <stdatomic.h>
#define MemoryBarrier() atomic_thread_fence(memory_order_seq_cst)
#ifdef __cplusplus
}
#endif
#endif
