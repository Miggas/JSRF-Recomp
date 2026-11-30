/* port/host/main.cpp -- the port's entry: what the game's main (JSRF/Jet2.cpp) does, after the host is
   set up. */
#include <stddef.h>
#include "../jet2/src/JSRF/Event/Action.hpp"
#include "port_log.h"
#include "host.h"

#define PORT_VERSION "p10"   // each build sent is kept with its PDB under this name

extern CActMan * g_lpActMan;

int main(int argc, char **argv) {
	(void)argc; (void)argv;
	port_log("JSRF native port %s starting\n", PORT_VERSION);
	host_crash_init();
	host_paths_init();
	g_lpActMan = new CActMan(NULL, 0);
	g_lpActMan->Init();
	if (g_lpActMan->m_InitState < 0) port_log("the game's start-up failed: %08lx\n", (unsigned long)g_lpActMan->m_InitState);
	g_lpActMan->Idle();
	delete g_lpActMan;
	port_log("JSRF native port: the game returned\n");
	return 0;
}
