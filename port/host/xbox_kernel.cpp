/* port/host/xbox_kernel.cpp -- the Xbox kernel the Direct3D library calls, for the native port.

   Memory: the Xbox's 64 MB of RAM is mapped at 0x80000000, where the kernel maps its contiguous memory
   (virtual 0x80000000 + physical), so the library's "physical address = virtual & 0x03FFFFFF" holds and
   the GPU's addresses are the CPU's. Contiguous allocations come from it (first fit), never the first 64 KB: the library writes a
   jump into physical 0 while it starts the GPU (the Xbox kernel owns that memory), and with its GPU
   time word given that address the jump and then 0xDEADBEEF landed on the time, so every wait for
   the GPU hung; the top 0x5000
   bytes are the GPU's instance memory. The NV2A's registers are 16 MB of memory at 0xFD000000 (see
   src/XDK/nv2a_bridge.cpp). Both need a 32-bit program that may use the upper 2 GB (linked
   large-address-aware) on 64-bit Windows.

   Also: kernel events (a Windows event per KEVENT, made when first used), the system time, and the
   HAL and AV calls of the library's start-up, which have nothing to do on a PC. */
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <string.h>
#include <stdlib.h>
#include "port_log.h"

#define ARENA_BASE  0x80000000u
#define ARENA_SIZE  0x04000000u            /* 64 MB, as the retail Xbox */
#define INSTANCE    0x5000u                /* the GPU's instance memory, at the top */
#define LOW_KEPT    0x10000u               /* physical 0 up is the kernel's on the Xbox: never handed out */
#define NV2A_BASE   0xFD000000u
#define NV2A_SIZE   0x01000000u

struct Block { DWORD start, size; };
static Block *g_blocks;                    /* sorted by start */
static int g_blockCount, g_blockCap;
static DWORD g_highWater;
static CRITICAL_SECTION g_memLock;
static int g_ready;

extern "C" int host_kernel_init(void) {
	if (g_ready) return 1;
	void *arena = VirtualAlloc((void *)ARENA_BASE, ARENA_SIZE, MEM_RESERVE | MEM_COMMIT, PAGE_READWRITE);
	void *regs = VirtualAlloc((void *)NV2A_BASE, NV2A_SIZE, MEM_RESERVE | MEM_COMMIT, PAGE_READWRITE);
	if (arena != (void *)ARENA_BASE || regs != (void *)NV2A_BASE) {
		port_log("memory: could not map the Xbox's RAM at 0x80000000 (%p) and the GPU's registers at"
		         " 0xFD000000 (%p): this needs 64-bit Windows\n", arena, regs);
		return 0;
	}
	InitializeCriticalSection(&g_memLock);
	g_blockCap = 4096;
	g_blocks = (Block *)malloc(g_blockCap * sizeof(Block));
	g_ready = 1;
	// what the library reads about the chip: an NV2A (PMC_BOOT_0, PCI id 0x02A0 by NVIDIA), 64 MB
	*(volatile ULONG *)(NV2A_BASE + 0x000000) = 0x02A000A1;
	*(volatile ULONG *)(NV2A_BASE + 0x001800) = 0x02A010DE;
	*(volatile ULONG *)(NV2A_BASE + 0x001808) = 0x030000A1;
	*(volatile ULONG *)(NV2A_BASE + 0x10020C) = 0x04000000;
	port_log("memory: Xbox RAM at 0x80000000 (64 MB), GPU registers at 0xFD000000\n");
	return 1;
}

extern "C" DWORD xbox_ContiguousAllocatedBytes(void) { return g_highWater; }

static void *ContigAlloc(DWORD size, DWORD alignment) {
	if (!g_ready || !size) return NULL;
	if (alignment < 16) alignment = 16;
	size = (size + 15) & ~15u;
	EnterCriticalSection(&g_memLock);
	DWORD limit = ARENA_SIZE - INSTANCE, at = LOW_KEPT;
	int slot = -1;
	for (int i = 0; i <= g_blockCount; i++) {
		DWORD gapEnd = i < g_blockCount ? g_blocks[i].start : limit;
		DWORD start = (at + alignment - 1) & ~(alignment - 1);
		if (start + size <= gapEnd) { slot = i; at = start; break; }
		if (i < g_blockCount) at = g_blocks[i].start + g_blocks[i].size;
	}
	void *p = NULL;
	if (slot >= 0) {
		if (g_blockCount == g_blockCap) {
			g_blockCap *= 2;
			g_blocks = (Block *)realloc(g_blocks, g_blockCap * sizeof(Block));
		}
		memmove(&g_blocks[slot + 1], &g_blocks[slot], (g_blockCount - slot) * sizeof(Block));
		g_blocks[slot].start = at;
		g_blocks[slot].size = size;
		g_blockCount++;
		if (at + size > g_highWater) g_highWater = at + size;
		p = (void *)(size_t)(ARENA_BASE + at);
		memset(p, 0, size);
	}
	LeaveCriticalSection(&g_memLock);
	if (!p) port_log("memory: contiguous memory exhausted (%lu bytes asked)\n", (unsigned long)size);
	return p;
}

static int FindBlock(DWORD off) {
	int lo = 0, hi = g_blockCount - 1;
	while (lo <= hi) {
		int mid = (lo + hi) / 2;
		if (g_blocks[mid].start == off) return mid;
		if (g_blocks[mid].start < off) lo = mid + 1; else hi = mid - 1;
	}
	return -1;
}

#define PORT_KERNEL(ret, name, decorated, params) \
	extern "C" ret WINAPI port_##name params __asm__("_" #name "@" #decorated); \
	extern "C" void *port_imp_##name __asm__("__imp__" #name "@" #decorated) = (void *)port_##name; \
	extern "C" ret WINAPI port_##name params

PORT_KERNEL(void *, MmAllocateContiguousMemoryEx, 20, (SIZE_T size, ULONG_PTR lowest, ULONG_PTR highest, ULONG_PTR alignment, ULONG protect)) {
	(void)lowest; (void)highest; (void)protect;
	return ContigAlloc((DWORD)size, alignment ? (DWORD)alignment : 4096);
}

PORT_KERNEL(void *, MmAllocateContiguousMemory, 4, (SIZE_T size)) { return ContigAlloc((DWORD)size, 4096); }

PORT_KERNEL(void, MmFreeContiguousMemory, 4, (void *p)) {
	if (!p) return;
	EnterCriticalSection(&g_memLock);
	int i = FindBlock((DWORD)(size_t)p - ARENA_BASE);
	if (i >= 0) {
		memmove(&g_blocks[i], &g_blocks[i + 1], (g_blockCount - i - 1) * sizeof(Block));
		g_blockCount--;
	}
	LeaveCriticalSection(&g_memLock);
}

PORT_KERNEL(SIZE_T, MmQueryAllocationSize, 4, (void *p)) {
	EnterCriticalSection(&g_memLock);
	int i = FindBlock((DWORD)(size_t)p - ARENA_BASE);
	SIZE_T n = i >= 0 ? g_blocks[i].size : 0;
	LeaveCriticalSection(&g_memLock);
	return n;
}

PORT_KERNEL(void, MmPersistContiguousMemory, 12, (void *p, SIZE_T n, BOOLEAN persist)) { (void)p; (void)n; (void)persist; }

// The GPU's instance memory: the top of RAM; the library takes the bytes below the address returned
PORT_KERNEL(ULONG, MmClaimGpuInstanceMemory, 8, (ULONG bytes, ULONG *padding)) {
	(void)bytes;
	if (padding) *padding = 0;
	return ARENA_BASE + ARENA_SIZE;
}

/* ---- kernel events: KEVENT { Type, Absolute, Size, Inserted, SignalState, WaitListHead } ---- */
struct EventMap { void *ev; HANDLE h; };
static EventMap g_events[64];
static int g_eventCount;
static CRITICAL_SECTION g_eventLock;
static int g_eventLockReady;

static HANDLE EventOf(void *ev) {
	if (!g_eventLockReady) { InitializeCriticalSection(&g_eventLock); g_eventLockReady = 1; }
	EnterCriticalSection(&g_eventLock);
	HANDLE h = NULL;
	for (int i = 0; i < g_eventCount; i++) if (g_events[i].ev == ev) { h = g_events[i].h; break; }
	if (!h && g_eventCount < 64) {
		BYTE type = *(BYTE *)ev;   // 0 notification (manual reset), 1 synchronization (auto)
		h = CreateEventA(NULL, type == 0, *(LONG *)((BYTE *)ev + 4) != 0, NULL);
		g_events[g_eventCount].ev = ev;
		g_events[g_eventCount].h = h;
		g_eventCount++;
	}
	LeaveCriticalSection(&g_eventLock);
	return h;
}

PORT_KERNEL(LONG, KeSetEvent, 12, (void *ev, LONG increment, BOOLEAN wait)) {
	(void)increment; (void)wait;
	LONG old = *(volatile LONG *)((BYTE *)ev + 4);
	*(volatile LONG *)((BYTE *)ev + 4) = 1;
	SetEvent(EventOf(ev));
	return old;
}

PORT_KERNEL(LONG, KeResetEvent, 4, (void *ev)) {
	LONG old = *(volatile LONG *)((BYTE *)ev + 4);
	*(volatile LONG *)((BYTE *)ev + 4) = 0;
	ResetEvent(EventOf(ev));
	return old;
}

// Timeout: NULL forever, else 100 ns units, negative meaning relative
PORT_KERNEL(LONG, KeWaitForSingleObject, 20, (void *object, int reason, int mode, BOOLEAN alertable, LARGE_INTEGER *timeout)) {
	(void)reason; (void)mode; (void)alertable;
	DWORD ms = INFINITE;
	if (timeout) {
		LONGLONG t = timeout->QuadPart;
		ms = t < 0 ? (DWORD)((-t + 9999) / 10000) : 0;
	}
	// The Xbox's code may clear an event by writing its SignalState itself (the Direct3D library's
	// BlockUntilVerticalBlank does): the Windows event follows the KEVENT's word before the wait.
	// Without this a vertical blank wait returned at once ever after, and CRI's server, paced by it,
	// ran thousands of times a second and took the waiting decoder for a stuck one (no music).
	HANDLE h = EventOf(object);
	if (*(volatile LONG *)((BYTE *)object + 4) == 0) {
		ResetEvent(h);
		if (*(volatile LONG *)((BYTE *)object + 4) != 0) SetEvent(h);   // set meanwhile
	}
	DWORD r = WaitForSingleObject(h, ms);
	if (r == WAIT_OBJECT_0) {
		if (*(BYTE *)object == 1) *(volatile LONG *)((BYTE *)object + 4) = 0;   // auto reset
		return 0;               // STATUS_SUCCESS
	}
	return 0x102;               // STATUS_TIMEOUT
}

/* ---- time ---- */
PORT_KERNEL(void, KeQuerySystemTime, 4, (LARGE_INTEGER *t)) {
	FILETIME ft;
	GetSystemTimeAsFileTime(&ft);
	t->LowPart = ft.dwLowDateTime;
	t->HighPart = (LONG)ft.dwHighDateTime;
}

struct XTimeFields { SHORT Year, Month, Day, Hour, Minute, Second, Milliseconds, Weekday; };
PORT_KERNEL(void, RtlTimeToTimeFields, 8, (LARGE_INTEGER *t, XTimeFields *f)) {
	FILETIME ft;
	SYSTEMTIME st;
	ft.dwLowDateTime = t->LowPart;
	ft.dwHighDateTime = (DWORD)t->HighPart;
	FileTimeToSystemTime(&ft, &st);
	f->Year = (SHORT)st.wYear; f->Month = (SHORT)st.wMonth; f->Day = (SHORT)st.wDay;
	f->Hour = (SHORT)st.wHour; f->Minute = (SHORT)st.wMinute; f->Second = (SHORT)st.wSecond;
	f->Milliseconds = (SHORT)st.wMilliseconds; f->Weekday = (SHORT)st.wDayOfWeek;
}

/* ---- the HAL and the AV pack: nothing to do on a PC ---- */
PORT_KERNEL(ULONG, HalGetInterruptVector, 8, (ULONG level, BYTE *irql)) { if (irql) *irql = (BYTE)level; return level + 0x30; }
PORT_KERNEL(void, HalRegisterShutdownNotification, 8, (void *reg, BOOL on)) { (void)reg; (void)on; }
PORT_KERNEL(LONG, HalReadWritePCISpace, 24, (ULONG bus, ULONG slot, ULONG reg, void *buf, ULONG len, BOOL write)) {
	(void)bus; (void)slot; (void)reg;
	if (!write && buf) memset(buf, 0, len);
	return 0;
}
/* The display mode: the frame buffer to show and its pitch. The recomp's window starts here (as its
   kernel does), pointed at the frame buffer as the CPU sees it (physical P is 0x80000000 + P). */
extern "C" void xbox_FramebufferWindowSet(unsigned int fb_va, unsigned int pitch);
extern "C" void xbox_FramebufferWindowStart(void);
PORT_KERNEL(ULONG, AvSetDisplayMode, 24, (void *regs, ULONG step, ULONG mode, ULONG format, ULONG pitch, ULONG fb)) {
	(void)regs; (void)step;
	static int said;
	if (said++ < 4) port_log("display: mode %08lx format %08lx pitch %lu frame buffer %08lx\n",
	                         (unsigned long)mode, (unsigned long)format, (unsigned long)pitch, (unsigned long)fb);
	if (fb && fb < ARENA_SIZE) fb += ARENA_BASE;
	if (fb) xbox_FramebufferWindowSet((unsigned int)fb, (unsigned int)pitch);
	xbox_FramebufferWindowStart();
	return 0;
}
/* The AV pack, video standard and refresh rate in one word (option 6), as the recomp's kernel answers:
   an HDTV pack, NTSC-M, 60 Hz. The library keys its display-mode table on all three; 0 matched no row,
   so there were no modes and the device was never made. Option 1 gives back the mode set with 2. */
static ULONG g_avMode;
PORT_KERNEL(ULONG, AvSendTVEncoderOption, 16, (void *regs, ULONG option, ULONG value, ULONG *result)) {
	(void)regs;
	if (option == 2) g_avMode = value;
	if (result) {
		switch (option) {
		case 6: *result = 0x04 | (0x01 << 8) | 0x00400000; break;
		case 1: *result = g_avMode; break;
		case 8: *result = 4; break;   // the encoder: a Conexant
		case 9: case 14: *result = 0x01 | 0x02 | 0x04 | 0x10 | 0x40; break;   // 480i/p, 720p, wide, 60 Hz
		default: *result = 0; break;
		}
	}
	return 0;
}
PORT_KERNEL(void *, AvGetSavedDataAddress, 0, (void)) { return NULL; }
PORT_KERNEL(void, AvSetSavedDataAddress, 4, (void *p)) { (void)p; }

/* Port I/O and the debug print of the library's start-up */
extern "C" int __cdecl _inp(unsigned short port) { (void)port; return 0; }
extern "C" int __cdecl _outp(unsigned short port, int value) { (void)port; return value; }
extern "C" ULONG __cdecl DbgPrint(const char *fmt, ...) { (void)fmt; return 0; }
