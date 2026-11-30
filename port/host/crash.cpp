/* port/host/crash.cpp -- a crash is logged with where it happened: the exception, the address as an
   offset in jsrf_port.exe (the build's symbols turn it into a function: llvm-nm -n), the registers
   and the return addresses up the frame chain (the build keeps frame pointers). */
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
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

extern "C" void host_crash_init(void) { SetUnhandledExceptionFilter(OnCrash); }
