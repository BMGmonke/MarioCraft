package dev.skycraft.link;

import static java.lang.foreign.ValueLayout.ADDRESS;
import static java.lang.foreign.ValueLayout.JAVA_INT;
import static java.lang.foreign.ValueLayout.JAVA_LONG;

import java.lang.foreign.Arena;
import java.lang.foreign.FunctionDescriptor;
import java.lang.foreign.Linker;
import java.lang.foreign.MemorySegment;
import java.lang.foreign.SymbolLookup;
import java.lang.invoke.MethodHandle;
import java.nio.charset.StandardCharsets;
import java.nio.file.Path;

/**
 * Android file-backed mmap endpoint used by SkyLink.
 *
 * <p>Android's public NDK does not provide the POSIX shm_open API. The companion
 * therefore opens the same app-private file path, passed in MARIOCRAFT_SHM_PATH.
 * Both processes must run under the same Android UID.
 */
final class AndroidPosix {
	private static final Arena GLOBAL = Arena.global();
	private static final MethodHandle OPEN;
	private static final MethodHandle MMAP;
	private static final MethodHandle MUNMAP;
	private static final MethodHandle CLOSE;
	private static final MethodHandle GETPID;

	private static int mappingFd = -1;
	private static long mappingAddress;
	private static int markerFd = -1;

	static {
		Linker linker = Linker.nativeLinker();
		SymbolLookup libc = SymbolLookup.libraryLookup("libc.so", GLOBAL);
		OPEN = linker.downcallHandle(
			libc.find("open").orElseThrow(),
			FunctionDescriptor.of(JAVA_INT, ADDRESS, JAVA_INT, JAVA_INT)
		);
		MMAP = linker.downcallHandle(
			libc.find("mmap").orElseThrow(),
			FunctionDescriptor.of(ADDRESS, ADDRESS, JAVA_LONG, JAVA_INT, JAVA_INT, JAVA_INT, JAVA_LONG)
		);
		MUNMAP = linker.downcallHandle(
			libc.find("munmap").orElseThrow(),
			FunctionDescriptor.of(JAVA_INT, ADDRESS, JAVA_LONG)
		);
		CLOSE = linker.downcallHandle(
			libc.find("close").orElseThrow(),
			FunctionDescriptor.of(JAVA_INT, JAVA_INT)
		);
		GETPID = linker.downcallHandle(
			libc.find("getpid").orElseThrow(),
			FunctionDescriptor.of(JAVA_INT)
		);
	}

	private AndroidPosix() {
	}

	static String mappingPath() {
		String explicit = System.getenv("MARIOCRAFT_SHM_PATH");
		if (explicit != null && !explicit.isBlank()) {
			return explicit;
		}
		String temp = System.getenv("TMPDIR");
		if (temp == null || temp.isBlank()) {
			temp = System.getProperty("java.io.tmpdir");
		}
		if (temp == null || temp.isBlank()) {
			throw new IllegalStateException("MJLauncher did not provide an app-private temporary directory");
		}
		return Path.of(temp, "mariocraft-shared.bin").toAbsolutePath().toString();
	}

	static synchronized int openMapping() throws Throwable {
		try (Arena arena = Arena.ofConfined()) {
			MemorySegment name = arena.allocateFrom(mappingPath(), StandardCharsets.UTF_8);
			return (int) OPEN.invokeExact(name, 2, 0); // O_RDWR; native companion creates the file
		}
	}

	static synchronized MemorySegment map(int fd, long bytes) throws Throwable {
		if (mappingAddress != 0) {
			CLOSE.invokeExact(fd);
			return MemorySegment.ofAddress(mappingAddress).reinterpret(bytes);
		}
		long address = ((MemorySegment) MMAP.invokeExact(
			MemorySegment.NULL, bytes, 3, 1, fd, 0L // PROT_READ|PROT_WRITE, MAP_SHARED
		)).address();
		if (address == -1L || address == 0L) {
			CLOSE.invokeExact(fd);
			return null;
		}
		mappingFd = fd;
		mappingAddress = address;
		return MemorySegment.ofAddress(address).reinterpret(bytes);
	}

	static synchronized void closeMapping(long bytes) {
		try {
			if (mappingAddress != 0) {
				MUNMAP.invokeExact(MemorySegment.ofAddress(mappingAddress), bytes);
				mappingAddress = 0;
			}
			if (mappingFd >= 0) {
				CLOSE.invokeExact(mappingFd);
				mappingFd = -1;
			}
		} catch (Throwable ignored) {
			// The caller already reports the mapping/protocol failure.
		}
	}

	static int getPid() throws Throwable {
		return (int) GETPID.invokeExact();
	}

	static synchronized void announceRunning() throws Throwable {
		if (markerFd >= 0) {
			return;
		}
		try (Arena arena = Arena.ofConfined()) {
			MemorySegment marker = arena.allocateFrom(mappingPath() + ".minecraft", StandardCharsets.UTF_8);
			markerFd = (int) OPEN.invokeExact(marker, 0x42, 0600); // O_RDWR|O_CREAT
		}
		if (markerFd < 0) {
			throw new IllegalStateException("open running marker failed");
		}
	}
}
