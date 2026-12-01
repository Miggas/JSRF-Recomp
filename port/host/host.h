/* port/host/host.h -- what the host's parts share. */
#ifndef PORT_HOST_H
#define PORT_HOST_H
#ifdef __cplusplus
extern "C" {
#endif
void host_paths_init(void);
void host_settings_init(void);   /* jsrf_port.ini: scale, full screen, volume (settings.cpp) */
void host_crash_init(void);
const char *host_game_dir(void);
unsigned long host_title_id(void);
int host_kernel_init(void);      /* the Xbox's memory and the GPU's registers (xbox_kernel.cpp) */
#ifdef __cplusplus
}
#endif
#endif
