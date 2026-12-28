# Android / MJLauncher port

## Android IPC backend

Android's public NDK does not expose \`shm_open()\`, so the Android compatibility layer uses a
file-backed POSIX \`mmap(MAP_SHARED)\` instead. The native side creates the mapping file with
\`open()\` and \`ftruncate()\`; Java opens the same file and maps it with \`mmap()\`. Timing uses
\`clock_gettime(CLOCK_MONOTONIC)\` on the native side and \`System.nanoTime()\` on the Java side.

Both endpoints must use the same app-private path and run under the same Android application UID.
Set \`MARIOCRAFT_SHM_PATH\` to the exact same file path in Minecraft and the companion process.
If it is not set, the C side uses \`TMPDIR\` and Java uses \`TMPDIR\` (then
\`java.io.tmpdir\` as a fallback). The launcher must pass the path to any child companion process.

## Java-side Android backend

\`android/patch-skycraft.py\` patches the pinned SkyCraft \`SkyLink.java\` after the normal
MarioCraft patch is applied. It selects the POSIX backend when launched with
\`-Dmariocraft.android=true\`, opens the shared mapping through Java FFM, and uses
\`System.nanoTime()\` for the monotonic clock shared with the native side. The helper is in
\`android/java/AndroidPosix.java\`.

The JVM must provide Java 25's Foreign Function & Memory API and allow native access to the
unnamed module (for example, \`--enable-native-access=ALL-UNNAMED\`). MJLauncher must pass both
\`-Dmariocraft.android=true\` and \`--enable-native-access=ALL-UNNAMED\` to Minecraft.

## GitHub Actions builds

The Android workflow builds the patched Fabric mod and compiles the native IPC shim for
\`arm64-v8a\` on pushes. The standalone SM64 APK build is opt-in: open Actions, run
**Android MJLauncher build**, and enable the \`build_sm64_apk\` input.

The APK build needs your own legally obtained US ROM. Add a repository Actions secret named
\`SM64_ROM_BASE64\` containing its base64-encoded bytes; the workflow checks the known US ROM SHA-1
before compiling. The ROM is not committed to this repository or included in the build artifacts.

## Important integration boundary

The generated SM64 APK is a separate Android application. Android assigns it a different app UID
from MJLauncher, so the current app-private file mapping cannot connect those two installed apps
directly. The Java and C bridges are designed for same-UID processes, but a real MJLauncher
installation still needs one of these integration paths:

1. Launch the companion process from inside MJLauncher so it inherits MJLauncher's UID and the
   same \`MARIOCRAFT_SHM_PATH\`; or
2. Add an Android Binder/shared-file-descriptor handoff between the companion app and MJLauncher.

The workflow builds the mod and can build the standalone companion APK; it does not claim that the
two apps already communicate on-device.

## Remaining runtime work

1. Implement the MJLauncher-side companion start/stop integration and provide the same mapping path
   to both processes. The separate APK still has a different Android UID and cannot use this path.
2. Verify that Minecraft touch/controller events reach the native input ring and that SM64 consumes
   them correctly; handle pause/resume and activity lifecycle.
3. Test the now-enabled Android HUD overlay polling and DJUI texture uploads through the SDL/OpenGL
   renderer, including scaling, transparency, and frame pacing.
4. Test protocol version, mapping size, heartbeat, seqlock behavior, rendering, and input on the
   Pixel device.
5. Install the generated Fabric JAR into the matching Minecraft version/profile in MJLauncher.

This branch contains the Java POSIX bridge, a file-backed Android IPC shim, an NDK compile check,
and an opt-in Android companion APK build. It is not yet a ready-to-install integrated MJLauncher
package.
