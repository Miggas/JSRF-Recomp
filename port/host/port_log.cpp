/* port/host/port_log.cpp -- the port's log, jsrf_port.log in the working directory. The renderer (the
   recomp's C code) writes to stderr and stdout, so both are sent to the same file: one log with
   everything in order. */
#include <stdio.h>
#include <stdarg.h>
#include <io.h>
#include "port_log.h"

static int g_logOpen;

static void port_log_open(void) {
	g_logOpen = 1;
	if (freopen("jsrf_port.log", "w", stderr)) {
		_dup2(_fileno(stderr), _fileno(stdout));
		setvbuf(stdout, NULL, _IONBF, 0);
	}
	setvbuf(stderr, NULL, _IONBF, 0);
}

extern "C" void port_log(const char *fmt, ...) {
	va_list ap;
	if (!g_logOpen) port_log_open();
	va_start(ap, fmt);
	vfprintf(stderr, fmt, ap);
	va_end(ap);
}
