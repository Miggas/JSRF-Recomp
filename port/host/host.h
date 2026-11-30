/* port/host/host.h -- what the host's parts share. */
#ifndef PORT_HOST_H
#define PORT_HOST_H
#ifdef __cplusplus
extern "C" {
#endif
void host_paths_init(void);
void host_crash_init(void);
const char *host_game_dir(void);
unsigned long host_title_id(void);
void host_pump_messages(void);   /* the window's messages (d3d_device.cpp) */
#ifdef __cplusplus
}
#endif
#endif
