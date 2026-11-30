/* port/src/XDK/nv2a_bridge.cpp -- the GPU, as the Xbox's Direct3D library sees it, for the native port.

   The library (the decompilation's src/XDK/D3D, built as it is) drives the NV2A through its registers
   and a push buffer in contiguous memory. Here the registers are a block of ordinary memory at the
   NV2A's own address (0xFD000000, kept by host/xbox_kernel.cpp), and every access the library makes
   through REG_RD32/REG_WR32 comes through these hooks:

   - a write of the channel's PUT runs the push buffer from GET to PUT at once, through the recomp's
     command decoder and renderer (nv2a_pb_run: xboxrecomp/src/kernel), then sets GET to PUT, as a GPU
     that has caught up would;
   - status the library waits on reads as idle (FIFO empty, PGRAPH not busy, the write-combine flush
     done, no interrupt pending);
   - everything else is kept as written.

   The vertical blank is a thread calling the library's own CMiniport::VBlank 59.94 times a second,
   as the interrupt's DPC did: it counts blanks, performs queued flips, signals the blank event and
   calls the title's vertical blank callback. */
#include "../../jet2/src/XDK/D3D/device.h"

extern "C" void port_log(const char *fmt, ...);
extern "C" void __cdecl nv2a_pb_run(unsigned int get_va, unsigned int put_va);
extern "C" void __cdecl xbox_Nv2aSetSemaphoreVA(unsigned int va);

extern "C" {
__declspec(dllimport) void WINAPI Sleep(DWORD ms);
__declspec(dllimport) void *WINAPI CreateThread(void *sa, DWORD stack, DWORD (WINAPI *fn)(void *), void *arg, DWORD flags, DWORD *id);
__declspec(dllimport) BOOL WINAPI SetThreadPriority(void *thread, int priority);
__declspec(dllimport) void *WINAPI GetCurrentThread(void);
__declspec(dllimport) BOOL WINAPI QueryPerformanceCounter(LARGE_INTEGER *t);
__declspec(dllimport) BOOL WINAPI QueryPerformanceFrequency(LARGE_INTEGER *f);
__declspec(dllimport) BOOL WINAPI SwitchToThread(void);
}

#define NV_PMC_INTR_0                         0x00000100
#define NV_PFIFO_CACHES                       0x00002500
#define NV_PFIFO_CACHES_DMA_SUSPEND_BUSY      0x00000010
#define NV_PFIFO_CACHE1_STATUS                0x00003214
#define NV_PFIFO_CACHE1_STATUS_LOW_MARK_EMPTY 0x00000010
#define NV_PFIFO_CACHE1_DMA_PUSH              0x00003220
#define NV_PFIFO_CACHE1_DMA_PUSH_STATE_BUSY   0x00000010
#define NV_PFIFO_RUNOUT_STATUS                0x00002400
#define NV_PFIFO_RUNOUT_STATUS_LOW_MARK_EMPTY 0x00000010
#define NV_PGRAPH_INTR                        0x00400100
#define NV_PFB_WBC                            0x00100410
#define NV_PFB_WBC_FLUSH                      0x00010000
#define NV_PGRAPH_STATUS                      0x00400700
#define NV_PCRTC_INTR_0                       0x00600100
#define NV_USER_PUT                           0x40
#define NV_USER_GET                           0x44

#define NV2A_REGISTERS 0xFD000000u
#define NV2A_USER      0x00800000u     /* the channels' control pages */
#define CONTIG_BASE    0x80000000u

static volatile LONG g_running;   // a push buffer run in progress (the vertical blank thread waits)

static void RunPushBuffer(volatile BYTE *control, DWORD put) {
	DWORD get = *(volatile DWORD *)(control + NV_USER_GET);
	static int semaphoreSet;
	if (!semaphoreSet && D3D8::D3D_g_pDevice && D3D8::D3D_g_pDevice->m_pGpuTime) {
		// the fences the push buffer releases land in the library's GPU time word
		xbox_Nv2aSetSemaphoreVA((unsigned int)(DWORD)D3D8::D3D_g_pDevice->m_pGpuTime);
		semaphoreSet = 1;
	}
	g_running = 1;
	if (get != put) nv2a_pb_run(CONTIG_BASE | get, CONTIG_BASE | put);
	*(volatile DWORD *)(control + NV_USER_GET) = put;
	g_running = 0;
}

extern "C" ULONG __stdcall port_nv2a_read32(void *ptr, ULONG addr) {
	DWORD a = (DWORD)ptr + addr;
	DWORD v = *(volatile DWORD *)a;
	switch (a - NV2A_REGISTERS) {
	case NV_PMC_INTR_0: return 0;
	case NV_PFIFO_CACHES: return v & ~NV_PFIFO_CACHES_DMA_SUSPEND_BUSY;
	case NV_PFIFO_CACHE1_STATUS: return v | NV_PFIFO_CACHE1_STATUS_LOW_MARK_EMPTY;
	case NV_PFIFO_CACHE1_DMA_PUSH: return v & ~NV_PFIFO_CACHE1_DMA_PUSH_STATE_BUSY;
	case NV_PFB_WBC: return v & ~NV_PFB_WBC_FLUSH;
	case NV_PGRAPH_STATUS: return 0;
	case NV_PGRAPH_INTR: return 0;
	case NV_PFIFO_RUNOUT_STATUS: return v | NV_PFIFO_RUNOUT_STATUS_LOW_MARK_EMPTY;
	}
	return v;
}

extern "C" void __stdcall port_nv2a_write32(void *ptr, ULONG addr, ULONG val) {
	DWORD a = (DWORD)ptr + addr;
	DWORD off = a - NV2A_REGISTERS;
	if (off >= NV2A_USER && off < NV2A_USER + 0x00200000u && (off & 0xFFFF) == NV_USER_PUT) {
		*(volatile DWORD *)a = val;
		RunPushBuffer((volatile BYTE *)(a - NV_USER_PUT), val);
		return;
	}
	if (off == NV_PFB_WBC) val &= ~NV_PFB_WBC_FLUSH;   // the flush is done at once
	*(volatile DWORD *)a = val;
}

extern "C" BYTE __stdcall port_nv2a_read8(void *ptr, ULONG addr) { return *(volatile BYTE *)((DWORD)ptr + addr); }
extern "C" void __stdcall port_nv2a_write8(void *ptr, ULONG addr, BYTE val) { *(volatile BYTE *)((DWORD)ptr + addr) = val; }

/* ---- the interrupt: only the vertical blank, from a thread ---- */
static D3D::CMiniport *g_miniport;
static LARGE_INTEGER g_freq, g_start;

static double Frames() {
	LARGE_INTEGER now;
	QueryPerformanceCounter(&now);
	return (double)(now.QuadPart - g_start.QuadPart) / (double)g_freq.QuadPart * (60000.0 / 1001.0);
}

static DWORD WINAPI VBlankThread(void *arg) {
	(void)arg;
	SetThreadPriority(GetCurrentThread(), 15);   // THREAD_PRIORITY_TIME_CRITICAL
	double next = 1.0;
	for (;;) {
		for (;;) {
			double now = Frames();
			if (now >= next) break;
			double ms = (next - now) * (1001.0 / 60.0);
			if (ms > 2.0) Sleep((DWORD)(ms - 1.5)); else SwitchToThread();
		}
		next += 1.0;
		if (g_miniport) g_miniport->VBlank();
	}
	return 0;
}

#define PORT_KERNEL(ret, name, decorated, params) \
	extern "C" ret WINAPI port_##name params __asm__("_" #name "@" #decorated); \
	extern "C" void *port_imp_##name __asm__("__imp__" #name "@" #decorated) = (void *)port_##name; \
	extern "C" ret WINAPI port_##name params

PORT_KERNEL(void, KeInitializeInterrupt, 28, (void *interrupt, BYTE (WINAPI *isr)(void *, void *), void *context, ULONG vector, BYTE irql, int mode, BOOL share)) {
	(void)interrupt; (void)isr; (void)vector; (void)irql; (void)mode; (void)share;
	g_miniport = (D3D::CMiniport *)context;   // the GPU's interrupt: its context is the miniport
}

PORT_KERNEL(BYTE, KeConnectInterrupt, 4, (void *interrupt)) {
	(void)interrupt;
	static int started;
	if (!started) {
		started = 1;
		QueryPerformanceFrequency(&g_freq);
		QueryPerformanceCounter(&g_start);
		CreateThread(0, 0, VBlankThread, 0, 0, 0);
		port_log("gpu: vertical blank at 59.94 Hz\n");
	}
	return TRUE;
}

PORT_KERNEL(BOOL, KeDisconnectInterrupt, 4, (void *interrupt)) { (void)interrupt; g_miniport = 0; return TRUE; }
PORT_KERNEL(void, KeInitializeDpc, 12, (void *dpc, void (WINAPI *routine)(void *, void *, void *, void *), void *context)) { (void)dpc; (void)routine; (void)context; }
PORT_KERNEL(BYTE, KeInsertQueueDpc, 12, (void *dpc, void *a, void *b)) { (void)dpc; (void)a; (void)b; return TRUE; }

// Frames presented so far (the watchdog in host/crash.cpp)
extern "C" long __cdecl host_swap_count(void) {
	return D3D8::D3D_g_pDevice ? (long)D3D8::D3D_g_pDevice->m_SwapCount : 0;
}
