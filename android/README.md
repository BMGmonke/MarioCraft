# Android / MJLauncher port

## IPC compatibility layer

The POSIX implementation in android/posix provides the narrow Win32 API subset used by the
SM64-side MarioCraft bridge: named mappings via shm_open/ftruncate, mapped views via mmap,
handle closing via close, mapping-size reporting, process IDs via getpid, and monotonic
millisecond/performance clocks via clock_gettime. MemoryBarrier maps to a C11 sequentially
consistent fence. Windows builds continue to use the Windows SDK.

## Shared-memory name

The existing Windows name Local\\MarioCraft_v1 maps to POSIX /Local_MarioCraft_v1.
The Java side must use exactly the same POSIX name and mapping size. Both processes must run
under the same Android application UID; Android per-app shared-memory permissions do not allow
unrelated apps to attach to this object.

## Remaining port work

1. Wire this compatibility header/source into the Android branch of the SM64 patch.
2. Replace the Windows-only no-op branch in mariocraft.c with the Android implementation.
3. Add the matching POSIX mapping implementation to SkyLink.java (or a JNI library).
4. Build/package the SM64 SDL application for arm64-v8a and launch it from MJLauncher.
5. Verify MJLauncher and the native companion share an app UID and can access the same mapping.
6. Test protocol version, mapping size, heartbeat, and seqlock behavior on-device.

This is an IPC foundation, not yet a playable Android build. The Windows launcher, Windows input
bridge, and GPU interop path also need Android-specific replacements.
