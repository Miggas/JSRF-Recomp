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

static void AtExit(void) { port_log("the process is exiting\n"); }

extern "C" void host_crash_init(void) {
	SetUnhandledExceptionFilter(OnCrash);
	AddVectoredExceptionHandler(1, OnFault);
	atexit(AtExit);
	DuplicateHandle(GetCurrentProcess(), GetCurrentThread(), GetCurrentProcess(), &g_mainThread, 0, FALSE, DUPLICATE_SAME_ACCESS);
	CreateThread(NULL, 0, Watchdog, NULL, 0, NULL);
}
