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
unnamed module (for example, \`--enable-native-access=ALL-UNNAMED\`). The MJLauncher runtime must
pass both \`-Dmariocraft.android=true\` and \`--enable-native-access=ALL-UNNAMED\` to Minecraft.
This backend deliberately does not load \`kernel32\` on Android.

## GitHub Actions builds

The Android workflow now has three jobs:

- Build the patched Fabric mod with Java 25.
- Build the SM64 1.5.1 Android APK for \`arm64-v8a\`, using the Android-capable fork's SDL/NDK
  project and MarioCraft's native patch.
- Compile the POSIX IPC shim with the Android NDK as a separate smoke check.

The SM64 build needs your own legally obtained US ROM. Add a repository Actions secret named
\`SM64_ROM_BASE64\` containing its base64-encoded bytes; the workflow checks the known US ROM SHA-1
before compiling. The ROM is not committed to this repository or included in the build artifacts.

## Important integration boundary

The generated SM64 APK is a separate Android application. Android assigns it a different app UID
from MJLauncher, so the current POSIX shared-memory mapping cannot connect those two installed
apps directly. The Java and C bridges are ready for same-UID processes, but a real MJLauncher
installation still needs one of these integration paths:

1. Launch the companion process from inside MJLauncher so it inherits MJLauncher's UID and
   app-private access; or
2. Add an Android Binder/shared-file-descriptor handoff between the companion app and MJLauncher.

The workflow builds the mod and the Android companion APK; it does not claim that the two apps
already communicate on-device.

## Remaining runtime work

1. Implement the MJLauncher-side companion start/stop integration and the cross-process mapping
   ownership strategy.
2. Route Android touch/controller input into SM64 and handle pause/resume/activity lifecycle.
3. Replace the Windows-only overlay/GPU transfer path with an Android surface or shared-texture
   path; the current shared-memory transport does not itself display the companion over Minecraft.
4. Test protocol version, mapping size, heartbeat, seqlock behavior, rendering, and input on the
   Pixel device.
5. Install the generated Fabric JAR into the matching Minecraft version/profile in MJLauncher.

This branch contains the Java POSIX bridge, an NDK-based SM64 Android APK build, and an Android
NDK IPC compile check. It is not yet a ready-to-install integrated MJLauncher package.
