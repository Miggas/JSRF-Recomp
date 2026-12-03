/* port/host/main.cpp -- the port's entry: what the game's main (JSRF/Jet2.cpp) does, after the host is
   set up. */
#include <stddef.h>
#include <stdlib.h>
#include "../jet2/src/JSRF/Event/Action.hpp"
#include "port_log.h"
#include "host.h"

#define PORT_VERSION "p100"   // each build sent is kept with its PDB under this name

extern CActMan * g_lpActMan;
extern "C" void host_watch(void *a, void *b, void *c, void *d);

int main(int argc, char **argv) {
	(void)argc; (void)argv;
	port_log("JSRF native port %s starting\n", PORT_VERSION);
	host_crash_init();
	if (!host_kernel_init()) return 1;
	host_paths_init();
	host_settings_init();
	// the recomp's renderer: run the push buffer the Direct3D library writes
	// and show its frames in the window (fb_present.c, opened at the first clear)
	_putenv("RECOMP_PB_EXEC=1");
	_putenv("RECOMP_FB_WINDOW=1");
	// diagnostic builds: F9 logs the next draws (the renderer's draw log)
	if (!getenv("RECOMP_GL_DRAWLOG")) _putenv("RECOMP_GL_DRAWLOG=1");
	g_lpActMan = new CActMan(NULL, 0);
	g_lpActMan->Init();
	if (g_lpActMan->m_InitState < 0) port_log("the game's start-up failed: %08lx\n", (unsigned long)g_lpActMan->m_InitState);
	g_lpActMan->Idle();
	delete g_lpActMan;
	port_log("JSRF native port: the game returned\n");
	return 0;
}
