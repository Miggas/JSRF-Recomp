/* port/host/port_log.cpp -- the port's log: stderr and jsrf_port.log in the working directory. */
#include <stdio.h>
#include <stdarg.h>
#include "port_log.h"

static FILE *g_logFile;

extern "C" void port_log(const char *fmt, ...) {
	va_list ap;
	if (!g_logFile) g_logFile = fopen("jsrf_port.log", "w");
	va_start(ap, fmt);
	vfprintf(stderr, fmt, ap);
	va_end(ap);
	if (g_logFile) {
		va_start(ap, fmt);
		vfprintf(g_logFile, fmt, ap);
		va_end(ap);
		fflush(g_logFile);
	}
}
