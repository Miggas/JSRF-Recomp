/* xboxrecomp/src/apu/i3dl2_reverb.h -- the I3DL2 listener reverb (i3dl2_reverb.c). */
#ifndef I3DL2_REVERB_H
#define I3DL2_REVERB_H
#ifdef __cplusplus
extern "C" {
#endif
/* The listener's DSI3DL2LISTENER as 12 floats: room, room HF, room rolloff,
 * decay time, decay HF ratio, reflections, reflections delay, reverb, reverb
 * delay, diffusion, density, HF reference (levels in millibels). Any thread. */
void i3rv_set(const float p[12]);
/* The mixing thread only: picks up a new setting; 0 until the title has set
 * a listener, or with RECOMP_APU_REVERB=0. */
int  i3rv_enabled(void);
int  i3rv_active(void);       /* the current setting makes a reverb (not "off") */
/* One sample of the send (bin 10) in, the wet pair out. */
void i3rv_process(float x, float *ol, float *or_);
#ifdef __cplusplus
}
#endif
#endif
