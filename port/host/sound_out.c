/* port/host/sound_out.c -- the audio device the DirectSound mixer (dsound_host.c) plays through:
   SDL's, 48 kHz stereo, pulling dsh_mix. With no device the mix runs by the clock into scratch,
   so the game's cursors and status still move as they would. RECOMP_APU_GAIN scales the output
   (0.5 by default, as the recomp's). */
#include <windows.h>
#include <stdlib.h>
#include <SDL.h>
#include "../../xboxrecomp/src/apu/dsound_host.h"

void port_log(const char *fmt, ...);

static float g_gain = 0.5f;

static void SDLCALL mix_out(void *ud, Uint8 *stream, int len)
{
	int16_t *out = (int16_t *)stream;
	uint32_t frames = (uint32_t)len / 4u, i;
	(void)ud;
	dsh_mix(out, frames);
	if (g_gain != 1.0f)
		for (i = 0; i < frames * 2u; i++) {
			float x = (float)out[i] * g_gain;
			out[i] = (int16_t)(x > 32767.0f ? 32767.0f : x < -32768.0f ? -32768.0f : x);
		}
}

static double now_s(void)
{
	static LARGE_INTEGER f;
	LARGE_INTEGER c;
	if (!f.QuadPart) QueryPerformanceFrequency(&f);
	QueryPerformanceCounter(&c);
	return (double)c.QuadPart / (double)f.QuadPart;
}

static DWORD WINAPI paced(void *arg)
{
	static int16_t scratch[2 * 4800];
	double t0 = now_s();
	unsigned long long done = 0;
	(void)arg;
	for (;;) {
		Sleep(5);
		unsigned long long owed = (unsigned long long)((now_s() - t0) * 48000.0) - done;
		while (owed) {
			uint32_t n = owed > 4800u ? 4800u : (uint32_t)owed;
			mix_out(NULL, (Uint8 *)scratch, (int)(n * 4u));
			owed -= n; done += n;
		}
	}
	return 0;
}

void port_sound_start(void)
{
	SDL_AudioSpec want, have;
	SDL_AudioDeviceID dev = 0;
	const char *e = getenv("RECOMP_APU_GAIN");
	if (e && *e) {
		g_gain = (float)atof(e);
		if (g_gain < 0.0f) g_gain = 0.0f;
		if (g_gain > 4.0f) g_gain = 4.0f;
	}
	if (SDL_WasInit(SDL_INIT_AUDIO) || SDL_InitSubSystem(SDL_INIT_AUDIO) == 0) {
		SDL_zero(want);
		want.freq = 48000;
		want.format = AUDIO_S16SYS;
		want.channels = 2;
		want.samples = 512;
		want.callback = mix_out;
		dev = SDL_OpenAudioDevice(NULL, 0, &want, &have, 0);
	}
	if (dev) {
		SDL_PauseAudioDevice(dev, 0);
		port_log("sound: mixing to the %s device, %d Hz, %d-frame buffers (RECOMP_APU_GAIN %.2f)\n",
		         SDL_GetCurrentAudioDriver(), have.freq, have.samples, g_gain);
	} else {
		HANDLE t;
		port_log("sound: no audio device (%s): mixed by the clock, unheard\n", SDL_GetError());
		t = CreateThread(NULL, 0, paced, NULL, 0, NULL);
		if (t) CloseHandle(t);
	}
}
