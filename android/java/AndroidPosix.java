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

/**
 * Android POSIX implementation of the shared-memory endpoint used by SkyLink.
 *
 * <p>The native SM64 companion creates /Local_MarioCraft_v1 with shm_open(0600).
 * Minecraft must run under the same Android UID to open that object.
 */
final class AndroidPosix {
	private static final Arena GLOBAL = Arena.global();
	private static final MethodHandle SHM_OPEN;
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
		SHM_OPEN = linker.downcallHandle(
			libc.find("shm_open").orElseThrow(),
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

	static synchronized int openMapping() throws Throwable {
		try (Arena arena = Arena.ofConfined()) {
			MemorySegment name = arena.allocateFrom("/Local_MarioCraft_v1", StandardCharsets.UTF_8);
			return (int) SHM_OPEN.invokeExact(name, 2, 0); // O_RDWR; SM64 creates the object first
		}
	}

	static synchronized MemorySegment map(int fd, long bytes) throws Throwable {
		if (mappingAddress != 0) {
			return MemorySegment.ofAddress(mappingAddress).reinterpret(bytes);
		}
		long address = ((MemorySegment) MMAP.invokeExact(
			MemorySegment.NULL, bytes, 3, 1, fd, 0L // PROT_READ|PROT_WRITE, MAP_SHARED
		)).address();
		if (address == -1L || address == 0L) {
			(int) CLOSE.invokeExact(fd);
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
			MemorySegment name = arena.allocateFrom("/Local_MarioCraft_v1_minecraft", StandardCharsets.UTF_8);
			markerFd = (int) SHM_OPEN.invokeExact(name, 0x42, 0600); // O_RDWR|O_CREAT
		}
		if (markerFd < 0) {
			throw new IllegalStateException("shm_open running marker failed");
		}
	}
}
