/* port/host/crash.cpp -- a crash is logged with where it happened: the exception, the address as an
   offset in jsrf_port.exe (the build's symbols turn it into a function: llvm-nm -n), the registers
   and the return addresses up the frame chain (the build keeps frame pointers). */
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <string.h>
#include <stdlib.h>
#include "port_log.h"

static DWORD Rva(DWORD a) { return a - (DWORD)(size_t)GetModuleHandleA(NULL); }

static LONG WINAPI OnCrash(EXCEPTION_POINTERS *e) {
	CONTEXT *c = e->ContextRecord;
	DWORD base = (DWORD)(size_t)GetModuleHandleA(NULL);
	port_log("\nCRASH: exception %08lx at %08lx (exe+%08lx)", e->ExceptionRecord->ExceptionCode,
	         (DWORD)(size_t)e->ExceptionRecord->ExceptionAddress, Rva((DWORD)(size_t)e->ExceptionRecord->ExceptionAddress));
	if (e->ExceptionRecord->ExceptionCode == EXCEPTION_ACCESS_VIOLATION)
		port_log(", %s %08lx", e->ExceptionRecord->ExceptionInformation[0] ? "writing" : "reading", (DWORD)e->ExceptionRecord->ExceptionInformation[1]);
	port_log("\n  eax %08lx ebx %08lx ecx %08lx edx %08lx esi %08lx edi %08lx ebp %08lx esp %08lx (image base %08lx)\n",
	         c->Eax, c->Ebx, c->Ecx, c->Edx, c->Esi, c->Edi, c->Ebp, c->Esp, base);
	port_log("  calls:");
	DWORD *fp = (DWORD *)(size_t)c->Ebp;
	for (int i = 0; i < 16 && fp; i++) {
		if (IsBadReadPtr(fp, 8)) break;
		DWORD ret = fp[1];
		port_log(" exe+%08lx", Rva(ret));
		DWORD *next = (DWORD *)(size_t)fp[0];
		if (next <= fp) break;
		fp = next;
	}
	port_log("\n");
	return EXCEPTION_EXECUTE_HANDLER;
}

/* The watchdog: when the game shows no new frame for 5 seconds, where its main thread is is logged
   (the same offsets), every 5 seconds until it shows one again. */
extern "C" long host_swap_count(void);
static HANDLE g_mainThread;

static void LogThread(HANDLE t, const char *what) {
	CONTEXT c;
	memset(&c, 0, sizeof c);
	c.ContextFlags = CONTEXT_CONTROL | CONTEXT_INTEGER;
	if (SuspendThread(t) == (DWORD)-1) return;
	BOOL ok = GetThreadContext(t, &c);
	if (ok) {
		port_log("%s: at exe+%08lx, calls:", what, Rva(c.Eip));
		DWORD *fp = (DWORD *)(size_t)c.Ebp;
		for (int i = 0; i < 16 && fp; i++) {
			if (IsBadReadPtr(fp, 8)) break;
			port_log(" exe+%08lx", Rva(fp[1]));
			DWORD *next = (DWORD *)(size_t)fp[0];
			if (next <= fp) break;
			fp = next;
		}
		port_log("\n");
	}
	ResumeThread(t);
}

static DWORD WINAPI Watchdog(void *arg) {
	(void)arg;
	long last = -1;
	for (;;) {
		Sleep(5000);
		long now = host_swap_count();
		if (now == last) LogThread(g_mainThread, "no new frame for 5 s; the main thread");
		last = now;
	}
	return 0;
}

// Faults are logged where they happen too, in case something catches them before the filter above
static LONG WINAPI OnFault(EXCEPTION_POINTERS *e) {
	static volatile LONG logged;
	DWORD code = e->ExceptionRecord->ExceptionCode;
	if (code == EXCEPTION_ACCESS_VIOLATION || code == EXCEPTION_INT_DIVIDE_BY_ZERO || code == EXCEPTION_ILLEGAL_INSTRUCTION ||
	    code == EXCEPTION_STACK_OVERFLOW || code == EXCEPTION_PRIV_INSTRUCTION) {
		if (InterlockedIncrement(&logged) <= 3) {
			port_log("fault (first chance):");
			OnCrash(e);
		}
	}
	return EXCEPTION_CONTINUE_SEARCH;
}

// Data watchpoints (debug registers) on the main thread: each write to a watched dword is logged
// with the writing instruction's address (the first 16), for memory that something overwrites
static void *g_watch[4];
static int g_watchCount;
// Return-address candidates on the stack: dwords that point into the exe's code
static int StackCallers(DWORD esp, DWORD base, DWORD *out, int max) {
	MEMORY_BASIC_INFORMATION mbi;
	if (!VirtualQuery((void *)esp, &mbi, sizeof mbi) || mbi.State != MEM_COMMIT) return 0;
	DWORD end = (DWORD)mbi.BaseAddress + mbi.RegionSize, n = 0;
	IMAGE_NT_HEADERS *nt = (IMAGE_NT_HEADERS *)(base + ((IMAGE_DOS_HEADER *)base)->e_lfanew);
	DWORD lo = base + nt->OptionalHeader.BaseOfCode, hi = lo + nt->OptionalHeader.SizeOfCode;
	for (DWORD p = esp; p + 4 <= end && p < esp + 0x800 && (int)n < max; p += 4) {
		DWORD v = *(DWORD *)p;
		if (v >= lo && v < hi) out[n++] = v - base;
	}
	return (int)n;
}

static LONG WINAPI OnWatch(EXCEPTION_POINTERS *e) {
	static volatile LONG logged;
	if (e->ExceptionRecord->ExceptionCode != EXCEPTION_SINGLE_STEP) return EXCEPTION_CONTINUE_SEARCH;
	DWORD dr6 = e->ContextRecord->Dr6;
	if (!(dr6 & 0xF)) return EXCEPTION_CONTINUE_SEARCH;
	for (int i = 0; i < 4; i++)
		if ((dr6 & (1u << i)) && InterlockedIncrement(&logged) <= 24) {
			DWORD base = (DWORD)GetModuleHandleA(NULL), st[6] = {0};
			int n = StackCallers(e->ContextRecord->Esp, base, st, 6);
			port_log("watch: %p now %08lx, written by exe+%08lx (stack exe+%08lx exe+%08lx exe+%08lx exe+%08lx exe+%08lx exe+%08lx, %d)\n",
			         g_watch[i], *(unsigned long *)g_watch[i], (unsigned long)(e->ContextRecord->Eip - base),
			         st[0], st[1], st[2], st[3], st[4], st[5], n);
		}
	e->ContextRecord->Dr6 = 0;
	return EXCEPTION_CONTINUE_EXECUTION;
}

static DWORD WINAPI SetWatches(void *) {
	CONTEXT c;
	SuspendThread(g_mainThread);
	memset(&c, 0, sizeof c);
	c.ContextFlags = CONTEXT_DEBUG_REGISTERS;
	GetThreadContext(g_mainThread, &c);
	DWORD dr7 = 0;
	for (int i = 0; i < g_watchCount; i++) {
		(&c.Dr0)[i] = (DWORD)g_watch[i];
		dr7 |= 1u << (2 * i);                 // local enable
		dr7 |= (1u | 3u << 2) << (16 + 4 * i); // write, 4 bytes
	}
	c.Dr7 = dr7;
	SetThreadContext(g_mainThread, &c);
	ResumeThread(g_mainThread);
	return 0;
}

// Watches up to four dwords for writes from the main thread (call from the main thread)
extern "C" void host_watch(void *a, void *b, void *c, void *d) {
	void *all[4] = { a, b, c, d };
	static int handler;
	if (!handler++) AddVectoredExceptionHandler(1, OnWatch);
	g_watchCount = 0;
	for (int i = 0; i < 4; i++) if (all[i]) g_watch[g_watchCount++] = all[i];
	HANDLE t = CreateThread(NULL, 0, SetWatches, NULL, 0, NULL);
	WaitForSingleObject(t, INFINITE);
	CloseHandle(t);
	port_log("watch: %d dwords watched for writes\n", g_watchCount);
}

static void AtExit(void) { port_log("the process is exiting\n"); }

extern "C" void host_crash_init(void) {
	SetUnhandledExceptionFilter(OnCrash);
	AddVectoredExceptionHandler(1, OnFault);
	atexit(AtExit);
	DuplicateHandle(GetCurrentProcess(), GetCurrentThread(), GetCurrentProcess(), &g_mainThread, 0, FALSE, DUPLICATE_SAME_ACCESS);
	CreateThread(NULL, 0, Watchdog, NULL, 0, NULL);
}
