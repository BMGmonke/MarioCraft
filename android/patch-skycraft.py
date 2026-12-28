#!/usr/bin/env python3
"""Apply the Android POSIX backend to the pinned SkyCraft checkout."""
from pathlib import Path
import sys

if len(sys.argv) != 2:
    raise SystemExit("usage: patch-skycraft.py PATH/TO/SkyCraft")
root = Path(sys.argv[1])
path = root / "fabric/src/main/java/dev/skycraft/link/SkyLink.java"
source = path.read_text(encoding="utf-8")

if "AndroidPosix" in source:
    print("SkyLink Android backend already applied")
    raise SystemExit(0)

start = source.index("\tstatic {\n\t\tLinker linker = Linker.nativeLinker();")
marker = "\n\t}\n\n\t/**\n\t * Holds a named mutex"
end = source.index(marker, start) + len("\n\t}")
old_block = source[start:end]
body = old_block[len("\tstatic {\n"):-len("\n\t}")]
indented = "\n".join(("\t" + line if line else line) for line in body.splitlines())
new_block = (
    "\tprivate static boolean isAndroid() {\n"
    "\t\treturn Boolean.getBoolean(\"mariocraft.android\") || System.getProperty(\"os.name\", \"\").toLowerCase().contains(\"android\");\n"
    "\t}\n\n"
    "\tstatic {\n"
    "\t\tif (isAndroid()) {\n"
    "\t\t\tOPEN_FILE_MAPPING = null;\n"
    "\t\t\tMAP_VIEW_OF_FILE = null;\n"
    "\t\t\tGET_TICK_COUNT64 = null;\n"
    "\t\t\tGET_CURRENT_PROCESS_ID = null;\n"
    "\t\t\tQUERY_PERFORMANCE_COUNTER = null;\n"
    "\t\t\tQUERY_PERFORMANCE_FREQUENCY = null;\n"
    "\t\t\tCREATE_MUTEX = null;\n"
    "\t\t} else {\n" + indented + "\n"
    "\t\t}\n"
    "\t}"
)
source = source[:start] + new_block + source[end:]

needle = "\tpublic static synchronized void announceRunning() {\n\t\tif (runningMutex != null) {\n\t\t\treturn;\n\t\t}\n"
replacement = needle + (
    "\t\tif (isAndroid()) {\n"
    "\t\t\ttry {\n"
    "\t\t\t\tAndroidPosix.announceRunning();\n"
    "\t\t\t\trunningMutex = MemorySegment.ofAddress(1L); // non-null sentinel; AndroidPosix owns the fd\n"
    "\t\t\t} catch (Throwable t) {\n"
    "\t\t\t\tSkyCraft.LOG.warn(\"SkyCraft: couldn't create the Android running-Minecraft marker\", t);\n"
    "\t\t\t}\n"
    "\t\t\treturn;\n"
    "\t\t}\n"
)
if needle not in source:
    raise SystemExit("announceRunning insertion point not found")
source = source.replace(needle, replacement, 1)

needle = "\tpublic static void poll() {\n"
if needle not in source:
    raise SystemExit("poll insertion point not found")
source = source.replace(needle, needle + "\t\tif (isAndroid()) {\n\t\t\tpollAndroid();\n\t\t\treturn;\n\t\t}\n", 1)

poll_android = r'''
	private static void pollAndroid() {
		if (shm != null) {
			LONG.setRelease(shm, OFF_HEADER + H_MC_HEARTBEAT, tickCount());
			int pid = shm.get(JAVA_INT, OFF_HEADER + H_SKYRIM_PID);
			if (pid != skyrimPid) {
				skyrimPid = pid;
				overlayBack = 1;
				generation++;
				SkyCraft.LOG.info("SkyCraft: Android companion instance changed (pid {})", pid);
			}
			return;
		}
		long now = System.currentTimeMillis();
		if (now - lastOpenAttempt < 1000) {
			return;
		}
		lastOpenAttempt = now;
		try {
			int fd = AndroidPosix.openMapping();
			if (fd < 0) {
				if (lastOpenError != 2) {
					lastOpenError = 2;
					SkyCraft.LOG.info("SkyCraft: waiting for the Android SM64 companion shared memory");
				}
				return;
			}
			MemorySegment seg = AndroidPosix.map(fd, MAPPING_BYTES);
			if (seg == null) {
				AndroidPosix.closeMapping(MAPPING_BYTES);
				SkyCraft.LOG.error("SkyCraft: Android mmap failed for MarioCraft shared memory");
				return;
			}
			int magic = seg.get(JAVA_INT, OFF_HEADER + H_MAGIC);
			int version = seg.get(JAVA_INT, OFF_HEADER + H_VERSION);
			if (magic != MAGIC || version != VERSION) {
				AndroidPosix.closeMapping(MAPPING_BYTES);
				SkyCraft.LOG.error("SkyCraft: Android protocol mismatch (magic {} version {}); expected version {}",
					Integer.toHexString(magic), version, VERSION);
				return;
			}
			seg.set(JAVA_INT, OFF_HEADER + H_MC_PID, AndroidPosix.getPid());
			LONG.setRelease(seg, OFF_HEADER + H_MC_HEARTBEAT, tickCount());
			skyrimPid = seg.get(JAVA_INT, OFF_HEADER + H_SKYRIM_PID);
			generation++;
			shm = seg;
			SkyCraft.LOG.info("SkyCraft: linked to Android SM64 companion (pid {})", skyrimPid);
		} catch (Throwable t) {
			SkyCraft.LOG.error("SkyCraft: failed to open Android shared memory", t);
		}
	}

'''
anchor = "\t/** QueryPerformanceCounter: the same clock Skyrim reads, so tick timestamps line up across processes. */"
if anchor not in source:
    raise SystemExit("qpc insertion point not found")
source = source.replace(anchor, poll_android + anchor, 1)

source = source.replace(
    "\tpublic static synchronized long qpc() {\n\t\ttry {",
    "\tpublic static synchronized long qpc() {\n\t\tif (isAndroid()) { return System.nanoTime(); }\n\t\ttry {", 1
)
source = source.replace(
    "\tpublic static synchronized long qpcFrequency() {\n\t\ttry {",
    "\tpublic static synchronized long qpcFrequency() {\n\t\tif (isAndroid()) { return 1_000_000_000L; }\n\t\ttry {", 1
)
source = source.replace(
    "\tpublic static long tickCount() {\n\t\ttry {",
    "\tpublic static long tickCount() {\n\t\tif (isAndroid()) { return System.nanoTime() / 1_000_000L; }\n\t\ttry {", 1
)
path.write_text(source, encoding="utf-8")
print("Patched", path)
