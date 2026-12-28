# Android / MJLauncher port

## Shared-memory IPC

The SM64-side compatibility layer in \`android/posix\` maps the Win32 mapping/timing calls used
by MarioCraft to Android's POSIX shared memory, \`mmap\`, \`close\`, \`getpid\`, and
\`clock_gettime(CLOCK_MONOTONIC)\`. The Windows build remains unchanged.

The mapping name is \`/Local_MarioCraft_v1\` on Android (the native shim translates the existing
Windows name \`Local\\MarioCraft_v1\`). Minecraft and the native companion must run under the same
Android application UID; Android's per-app shared-memory permissions prevent unrelated apps from
opening the object.

## Java-side Android backend

\`android/patch-skycraft.py\` patches the pinned SkyCraft \`SkyLink.java\` after the normal
MarioCraft patch is applied. It selects the POSIX backend when launched with
\`-Dmariocraft.android=true\`, uses \`shm_open\` + \`mmap\` for the mapping, and uses
\`System.nanoTime()\` for the monotonic clock shared with the native side. The helper is in
\`android/java/AndroidPosix.java\`.

The JVM must provide Java 25's Foreign Function & Memory API and allow native access to the
unnamed module (for example, \`--enable-native-access=ALL-UNNAMED\`). This backend deliberately
does not load \`kernel32\` on Android.

## GitHub Actions

The Android workflow builds the patched Fabric mod with Java 25 and compiles the C IPC shim
against the Android NDK for \`arm64-v8a\`. The NDK step is a compile check for the IPC layer; it
does not yet produce a complete SM64 Android application.

## Still required for a playable MJLauncher installation

1. Build the full SM64 companion with an Android SDL/window/input backend and package its
   \`arm64-v8a\` executable or shared library in the launcher-supported location.
2. Confirm the companion and Minecraft client are spawned under the same Android UID.
3. Add Android touch/controller input mapping and a lifecycle-aware companion start/stop hook.
4. Test the shared-memory protocol, rendering/overlay transfer, and heartbeat on the Pixel device.
5. Install the generated Fabric JAR into the matching Minecraft version/profile in MJLauncher.

This branch contains the Java POSIX bridge and an Android NDK IPC compile check. It is not yet a
ready-to-install APK or a confirmed playable Android port.
