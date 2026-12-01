/* port/host/dsound.cpp -- DirectSound (Xbox) for the native port. Buffers are voices of the recomp's
   host DirectSound mixer (xboxrecomp/src/apu/dsound_host.c, from andeecollard/jsrf-recomp, MIT): PCM and
   Xbox ADPCM, volume, headroom, mix bins, frequency, loop regions and 3D falloff and pan against the
   listener, mixed to 48 kHz stereo and played through SDL's audio device. Handles are the buffer
   objects' own addresses, and the data pointers the game gives are used as they are (a 32-bit
   process: its addresses are the Xbox's). A format the mixer refuses keeps the silent model: its
   cursor moves with time at its frequency, so code that waits on it goes on. The effects image of
   the audio DSP is kept as bytes per effect, so what the game writes with SetEffectData it reads
   back; the DSP itself is not run. */
#include <xtl.h>
#include <string.h>
#include <stdlib.h>
#include <math.h>
#include "port_log.h"
#include "../../xboxrecomp/src/apu/dsound_host.h"

struct PortSound { LONG refs; };
static PortSound *S(LPDIRECTSOUND p) { return (PortSound *)p; }

struct PortBuffer {
	LONG refs;
	DWORD flags;
	BYTE *data;
	DWORD bytes;
	int ownsData;
	WAVEFORMATEX format;
	DWORD frequency;
	int playing, looping;
	double startTime;
	DWORD startPos;
	DWORD loopStart, loopLength;
	LONG volume;
	int mixed;          // a voice of the mixer (else the silent model below)
	int stream;         // its data is its own (a stream CRI writes into): Unlock marks the written end
};

static CRITICAL_SECTION g_lock;
static int g_lockReady;
static LARGE_INTEGER g_freq;

static void Init() {
	if (g_lockReady) return;
	InitializeCriticalSection(&g_lock);
	QueryPerformanceFrequency(&g_freq);
	g_lockReady = 1;
}

static double Now() {
	LARGE_INTEGER t;
	QueryPerformanceCounter(&t);
	return (double)t.QuadPart / (double)g_freq.QuadPart;
}

static PortBuffer *B(LPDIRECTSOUNDBUFFER b) { return (PortBuffer *)b; }

// Bytes per second at the buffer's frequency (the format's rate scaled; ADPCM too)
static double BytesPerSecond(PortBuffer *b) {
	if (!b->format.nSamplesPerSec || !b->format.nAvgBytesPerSec) return 0;
	return (double)b->format.nAvgBytesPerSec * (double)b->frequency / (double)b->format.nSamplesPerSec;
}

// Where the play cursor is now; a one-shot that has reached its end stops
static DWORD Cursor(PortBuffer *b) {
	if (!b->playing || !b->bytes) return b->startPos;
	double pos = (double)b->startPos + (Now() - b->startTime) * BytesPerSecond(b);
	DWORD align = b->format.nBlockAlign ? b->format.nBlockAlign : 1;
	if (b->looping) {
		DWORD start = b->loopLength ? b->loopStart : 0;
		DWORD len = b->loopLength ? b->loopLength : b->bytes;
		if (pos >= start + len) pos = start + fmod(pos - start, (double)len);
	} else if (pos >= b->bytes) {
		b->playing = 0;
		b->startPos = 0;
		return 0;
	}
	DWORD p = (DWORD)pos;
	return p - p % align;
}

static void Restart(PortBuffer *b, DWORD pos) {
	b->startPos = pos;
	b->startTime = Now();
}

/* the effects image: bytes per effect */
#define EFFECTS 64
#define EFFECT_BYTES 0x4000
static BYTE g_effects[EFFECTS][EFFECT_BYTES];

/* ---- the mixer's side ---- */

static const uint8_t *Mem(uint32_t va, uint32_t len) { (void)len; return va ? (const uint8_t *)(uintptr_t)va : NULL; }
static uint32_t H(PortBuffer *b) { return (uint32_t)(uintptr_t)b; }

extern "C" void port_sound_start(void);   // sound_out.c: the device the mixer plays through

/* diagnostic: the stream buffers (CRI's music and voices), reported every 5 s for two minutes */
static PortBuffer *g_streams[16];
static volatile LONG g_streamWrites[16], g_streamPeak[16], g_streamPlays[16];
static int StreamSlot(PortBuffer *b) {
	for (int i = 0; i < 16; i++) if (g_streams[i] == b) return i;
	return -1;
}
static DWORD WINAPI StreamReport(void *) {
	for (int t = 0; t < 24; t++) {
		Sleep(5000);
		dsh_stats st;
		dsh_get_stats(&st);
		port_log("sound: %lu buffers, %lu playing, %lu plays, %lu frames mixed, %lu missing data, %lu underruns\n",
		         st.buffers, st.playing, st.plays, st.frames_mixed, st.missing_data, st.underruns);
		for (int i = 0; i < 16; i++) {
			PortBuffer *b = g_streams[i];
			if (!b) continue;
			uint32_t play = 0;
			dsh_get_current_position(H(b), &play, NULL);
			port_log("  stream %d: %u ch %lu Hz, %lu bytes, status %lx, cursor %lu, volume %ld, plays %ld, writes %ld, peak %ld\n",
			         i, b->format.nChannels, (unsigned long)b->format.nSamplesPerSec, (unsigned long)b->bytes,
			         (unsigned long)dsh_get_status(H(b)), (unsigned long)play, (long)b->volume, (long)g_streamPlays[i],
			         (long)g_streamWrites[i], (long)g_streamPeak[i]);
			g_streamWrites[i] = 0;
			g_streamPeak[i] = 0;
		}
	}
	return 0;
}
static void NotePeak(int slot, const void *p, DWORD n) {
	const int16_t *s = (const int16_t *)p;
	LONG peak = g_streamPeak[slot];
	for (DWORD i = 0; i < n / 2; i++) { LONG v = s[i] < 0 ? -s[i] : s[i]; if (v > peak) peak = v; }
	g_streamPeak[slot] = peak;
}

// diagnostic: the first calls on the stream buffers, with the time and the mixer's view after each
static volatile LONG g_traced;
static void Trace(PortBuffer *b, const char *what, unsigned long a, unsigned long c) {
	int k = StreamSlot(b);
	if (k < 0 || InterlockedIncrement(&g_traced) > 400) return;
	uint32_t play = 0;
	dsh_get_current_position(H(b), &play, NULL);
	port_log("  [%9.3f] stream %d %s %lx %lx -> status %lx cursor %lu\n", Now(), k, what, a, c,
	         (unsigned long)dsh_get_status(H(b)), (unsigned long)play);
}

static void StartOutput() {
	dsh_init(Mem, 48000u);
	dsh_reset();
	port_sound_start();
	CloseHandle(CreateThread(NULL, 0, StreamReport, NULL, 0, NULL));
}

static void MixBinsFrom(PortBuffer *b, LPCDSMIXBINS m) {
	if (!b->mixed || !m) return;
	uint32_t n = m->dwMixBinCount, bins[DSH_MIXBIN_MAX];
	int32_t vols[DSH_MIXBIN_MAX];
	if (n > DSH_MIXBIN_MAX) n = DSH_MIXBIN_MAX;
	for (uint32_t i = 0; i < n && m->lpMixBinVolumePairs; i++) {
		bins[i] = m->lpMixBinVolumePairs[i].dwMixBin;
		vols[i] = m->lpMixBinVolumePairs[i].lVolume;
	}
	dsh_set_mixbins(H(b), m->lpMixBinVolumePairs ? n : 0u, bins, vols);
}

extern "C" {

HRESULT WINAPI DirectSoundCreate(LPVOID guid, LPDIRECTSOUND *pp, LPUNKNOWN outer) {
	(void)guid; (void)outer;
	Init();
	static PortSound s_sound;
	if (s_sound.refs++ == 0) StartOutput();
	*pp = (LPDIRECTSOUND)&s_sound;
	return S_OK;
}

void WINAPI DirectSoundDoWork(void) {}
void WINAPI DirectSoundUseFullHRTF(void) {}
void WINAPI DirectSoundUseLightHRTF(void) {}

ULONG WINAPI IDirectSound_AddRef(LPDIRECTSOUND p) { return (ULONG)InterlockedIncrement(&S(p)->refs); }
ULONG WINAPI IDirectSound_Release(LPDIRECTSOUND p) { LONG n = InterlockedDecrement(&S(p)->refs); return n < 0 ? 0 : (ULONG)n; }

HRESULT WINAPI IDirectSound_GetCaps(LPDIRECTSOUND p, LPDSCAPS caps) {
	(void)p;
	caps->dwFree2DBuffers = 192;
	caps->dwFree3DBuffers = 64;
	caps->dwFreeBufferSGEs = 2047;
	caps->dwMemoryAllocated = 0;
	return S_OK;
}

HRESULT WINAPI IDirectSound_CreateSoundBuffer(LPDIRECTSOUND p, LPCDSBUFFERDESC desc, LPDIRECTSOUNDBUFFER *pp, LPUNKNOWN outer) {
	(void)p; (void)outer;
	Init();
	PortBuffer *b = (PortBuffer *)calloc(1, sizeof(PortBuffer));
	if (!b) { *pp = NULL; return E_OUTOFMEMORY; }
	b->refs = 1;
	b->flags = desc->dwFlags;
	if (desc->lpwfxFormat) b->format = *desc->lpwfxFormat;
	b->frequency = b->format.nSamplesPerSec;
	b->bytes = desc->dwBufferBytes;
	if (b->bytes) {
		b->data = (BYTE *)calloc(1, b->bytes);
		if (!b->data) { free(b); *pp = NULL; return E_OUTOFMEMORY; }
		b->ownsData = 1;
	}
	if (desc->lpwfxFormat) {
		dsh_format f;
		f.tag = b->format.wFormatTag;
		f.channels = b->format.nChannels;
		f.rate = b->format.nSamplesPerSec;
		f.bits = b->format.wBitsPerSample;
		f.block_align = b->format.nBlockAlign;
		if (dsh_buffer_create(H(b), &f, (uint32_t)(uintptr_t)b->data, b->bytes) == 0) {
			b->mixed = 1;
			b->stream = b->ownsData;
			if (b->stream) {
				for (int i = 0; i < 16; i++) if (!g_streams[i]) { g_streams[i] = b; break; }
				port_log("sound: stream buffer %p: %u ch %lu Hz %u bits, %lu bytes, flags %08lx\n", (void *)b,
				         b->format.nChannels, (unsigned long)b->format.nSamplesPerSec, b->format.wBitsPerSample,
				         (unsigned long)b->bytes, (unsigned long)desc->dwFlags);
			}
			MixBinsFrom(b, desc->lpMixBins);
			dsh_set_3d(H(b), (desc->dwFlags & DSBCAPS_CTRL3D) != 0);
		} else {
			static int said;
			if (said++ < 8)
				port_log("sound: format %04x, %u channel(s), %lu Hz, %u bits not mixed (silent)\n", f.tag, f.channels,
				         (unsigned long)f.rate, f.bits);
		}
	}
	*pp = (LPDIRECTSOUNDBUFFER)b;
	return S_OK;
}

HRESULT WINAPI IDirectSound_SetCooperativeLevel(LPDIRECTSOUND p, HWND w, DWORD level) { (void)p; (void)w; (void)level; return S_OK; }
HRESULT WINAPI IDirectSound_Compact(LPDIRECTSOUND p) { (void)p; return S_OK; }
HRESULT WINAPI IDirectSound_GetSpeakerConfig(LPDIRECTSOUND p, LPDWORD config) { (void)p; *config = 0; return S_OK; }

HRESULT WINAPI IDirectSound_DownloadEffectsImage(LPDIRECTSOUND p, LPCVOID image, DWORD size, LPCDSEFFECTIMAGELOC loc, LPDSEFFECTIMAGEDESC *desc) {
	(void)p; (void)image; (void)size; (void)loc;
	static struct { DWORD count, scratch; DSEFFECTMAP maps[EFFECTS]; } s_desc;
	s_desc.count = EFFECTS;
	for (int i = 0; i < EFFECTS; i++) {
		s_desc.maps[i].lpvStateSegment = g_effects[i];
		s_desc.maps[i].dwStateSize = EFFECT_BYTES;
	}
	if (desc) *desc = (LPDSEFFECTIMAGEDESC)&s_desc;
	return S_OK;
}

HRESULT WINAPI IDirectSound_GetEffectData(LPDIRECTSOUND p, DWORD effect, DWORD offset, LPVOID data, DWORD size) {
	(void)p;
	if (effect >= EFFECTS || offset + size > EFFECT_BYTES) { memset(data, 0, size); return S_OK; }
	memcpy(data, g_effects[effect] + offset, size);
	return S_OK;
}

HRESULT WINAPI IDirectSound_SetEffectData(LPDIRECTSOUND p, DWORD effect, DWORD offset, LPCVOID data, DWORD size, DWORD apply) {
	(void)p; (void)apply;
	if (effect < EFFECTS && offset + size <= EFFECT_BYTES) memcpy(g_effects[effect] + offset, data, size);
	return S_OK;
}

HRESULT WINAPI IDirectSound_CommitEffectData(LPDIRECTSOUND p) { (void)p; return S_OK; }
HRESULT WINAPI IDirectSound_SetMixBinHeadroom(LPDIRECTSOUND p, DWORD bin, DWORD headroom) { (void)p; (void)bin; (void)headroom; return S_OK; }

// The listener: deferred and immediate settings both apply at once (the game commits every frame)
HRESULT WINAPI IDirectSound_SetAllParameters(LPDIRECTSOUND p, LPCDS3DLISTENER l, DWORD apply) {
	(void)p; (void)apply;
	if (l) {
		dsh_set_listener_position(l->vPosition.x, l->vPosition.y, l->vPosition.z);
		dsh_set_listener_orientation(l->vOrientFront.x, l->vOrientFront.y, l->vOrientFront.z,
		                             l->vOrientTop.x, l->vOrientTop.y, l->vOrientTop.z);
		dsh_set_listener_factors(l->flDistanceFactor, l->flRolloffFactor);
	}
	return S_OK;
}
HRESULT WINAPI IDirectSound_SetOrientation(LPDIRECTSOUND p, FLOAT a, FLOAT b, FLOAT c, FLOAT d, FLOAT e, FLOAT f, DWORD apply) {
	(void)p; (void)apply;
	dsh_set_listener_orientation(a, b, c, d, e, f);
	return S_OK;
}
HRESULT WINAPI IDirectSound_SetPosition(LPDIRECTSOUND p, FLOAT x, FLOAT y, FLOAT z, DWORD apply) { (void)p; (void)apply; dsh_set_listener_position(x, y, z); return S_OK; }
HRESULT WINAPI IDirectSound_SetVelocity(LPDIRECTSOUND p, FLOAT x, FLOAT y, FLOAT z, DWORD apply) { (void)p; (void)x; (void)y; (void)z; (void)apply; return S_OK; }
HRESULT WINAPI IDirectSound_SetDistanceFactor(LPDIRECTSOUND p, FLOAT f, DWORD apply) { (void)p; (void)apply; dsh_set_listener_factors(f, -1.0f); return S_OK; }
HRESULT WINAPI IDirectSound_SetDopplerFactor(LPDIRECTSOUND p, FLOAT f, DWORD apply) { (void)p; (void)f; (void)apply; return S_OK; }
HRESULT WINAPI IDirectSound_SetRolloffFactor(LPDIRECTSOUND p, FLOAT f, DWORD apply) { (void)p; (void)apply; dsh_set_listener_factors(-1.0f, f); return S_OK; }
HRESULT WINAPI IDirectSound_SetI3DL2Listener(LPDIRECTSOUND p, LPCDSI3DL2LISTENER l, DWORD apply) { (void)p; (void)l; (void)apply; return S_OK; }
HRESULT WINAPI IDirectSound_CommitDeferredSettings(LPDIRECTSOUND p) { (void)p; return S_OK; }

/* ---- buffers ---- */
ULONG WINAPI IDirectSoundBuffer_AddRef(LPDIRECTSOUNDBUFFER b) { return (ULONG)InterlockedIncrement(&B(b)->refs); }

ULONG WINAPI IDirectSoundBuffer_Release(LPDIRECTSOUNDBUFFER b) {
	PortBuffer *pb = B(b);
	LONG n = InterlockedDecrement(&pb->refs);
	if (n == 0) {
		if (pb->mixed) { dsh_stop(H(pb)); dsh_buffer_release(H(pb)); }
		int k = StreamSlot(pb);
		if (k >= 0) g_streams[k] = NULL;
		if (pb->ownsData) free(pb->data);
		free(pb);
	}
	return n < 0 ? 0 : (ULONG)n;
}

HRESULT WINAPI IDirectSoundBuffer_SetFrequency(LPDIRECTSOUNDBUFFER b, DWORD f) {
	PortBuffer *pb = B(b);
	if (pb->mixed) { dsh_set_frequency(H(pb), f); Trace(pb, "SetFrequency", f, 0); return S_OK; }
	EnterCriticalSection(&g_lock);
	DWORD pos = Cursor(pb);
	pb->frequency = f ? f : pb->format.nSamplesPerSec;
	Restart(pb, pos);
	LeaveCriticalSection(&g_lock);
	return S_OK;
}

HRESULT WINAPI IDirectSoundBuffer_SetVolume(LPDIRECTSOUNDBUFFER b, LONG v) {
	B(b)->volume = v;
	if (B(b)->mixed) dsh_set_volume(H(B(b)), v);
	Trace(B(b), "SetVolume", (unsigned long)v, 0);
	return S_OK;
}
HRESULT WINAPI IDirectSoundBuffer_SetPitch(LPDIRECTSOUNDBUFFER b, LONG p) { (void)b; (void)p; return S_OK; }
HRESULT WINAPI IDirectSoundBuffer_SetHeadroom(LPDIRECTSOUNDBUFFER b, DWORD h) { if (B(b)->mixed) dsh_set_headroom(H(B(b)), h); return S_OK; }
HRESULT WINAPI IDirectSoundBuffer_SetLFO(LPDIRECTSOUNDBUFFER b, LPCDSLFODESC d) { (void)b; (void)d; return S_OK; }
HRESULT WINAPI IDirectSoundBuffer_SetEG(LPDIRECTSOUNDBUFFER b, LPCDSENVELOPEDESC d) { (void)b; (void)d; return S_OK; }
HRESULT WINAPI IDirectSoundBuffer_SetFilter(LPDIRECTSOUNDBUFFER b, LPCDSFILTERDESC d) { (void)b; (void)d; return S_OK; }
HRESULT WINAPI IDirectSoundBuffer_SetOutputBuffer(LPDIRECTSOUNDBUFFER b, LPDIRECTSOUNDBUFFER o) { (void)b; (void)o; return S_OK; }
HRESULT WINAPI IDirectSoundBuffer_SetMixBins(LPDIRECTSOUNDBUFFER b, LPCDSMIXBINS m) { MixBinsFrom(B(b), m); return S_OK; }
HRESULT WINAPI IDirectSoundBuffer_SetMixBinVolumes(LPDIRECTSOUNDBUFFER b, LPCDSMIXBINS m) { MixBinsFrom(B(b), m); return S_OK; }

// 3D: position, distances and mode; cones, velocity and doppler are not modelled
HRESULT WINAPI IDirectSoundBuffer_SetAllParameters(LPDIRECTSOUNDBUFFER b, LPCDS3DBUFFER d, DWORD a) {
	(void)a;
	if (B(b)->mixed && d) {
		dsh_set_3d_position(H(B(b)), d->vPosition.x, d->vPosition.y, d->vPosition.z);
		dsh_set_3d_distances(H(B(b)), d->flMinDistance, d->flMaxDistance);
		dsh_set_3d_mode(H(B(b)), d->dwMode);
	}
	return S_OK;
}
HRESULT WINAPI IDirectSoundBuffer_SetConeAngles(LPDIRECTSOUNDBUFFER b, DWORD i, DWORD o, DWORD a) { (void)b; (void)i; (void)o; (void)a; return S_OK; }
HRESULT WINAPI IDirectSoundBuffer_SetConeOrientation(LPDIRECTSOUNDBUFFER b, FLOAT x, FLOAT y, FLOAT z, DWORD a) { (void)b; (void)x; (void)y; (void)z; (void)a; return S_OK; }
HRESULT WINAPI IDirectSoundBuffer_SetConeOutsideVolume(LPDIRECTSOUNDBUFFER b, LONG v, DWORD a) { (void)b; (void)v; (void)a; return S_OK; }
HRESULT WINAPI IDirectSoundBuffer_SetMaxDistance(LPDIRECTSOUNDBUFFER b, FLOAT f, DWORD a) { (void)a; if (B(b)->mixed) dsh_set_3d_distances(H(B(b)), -1.0f, f); return S_OK; }
HRESULT WINAPI IDirectSoundBuffer_SetMinDistance(LPDIRECTSOUNDBUFFER b, FLOAT f, DWORD a) { (void)a; if (B(b)->mixed) dsh_set_3d_distances(H(B(b)), f, -1.0f); return S_OK; }
HRESULT WINAPI IDirectSoundBuffer_SetMode(LPDIRECTSOUNDBUFFER b, DWORD m, DWORD a) { (void)a; if (B(b)->mixed) dsh_set_3d_mode(H(B(b)), m); return S_OK; }
HRESULT WINAPI IDirectSoundBuffer_SetPosition(LPDIRECTSOUNDBUFFER b, FLOAT x, FLOAT y, FLOAT z, DWORD a) { (void)a; if (B(b)->mixed) dsh_set_3d_position(H(B(b)), x, y, z); return S_OK; }
HRESULT WINAPI IDirectSoundBuffer_SetVelocity(LPDIRECTSOUNDBUFFER b, FLOAT x, FLOAT y, FLOAT z, DWORD a) { (void)b; (void)x; (void)y; (void)z; (void)a; return S_OK; }
HRESULT WINAPI IDirectSoundBuffer_SetDistanceFactor(LPDIRECTSOUNDBUFFER b, FLOAT f, DWORD a) { (void)b; (void)f; (void)a; return S_OK; }
HRESULT WINAPI IDirectSoundBuffer_SetDopplerFactor(LPDIRECTSOUNDBUFFER b, FLOAT f, DWORD a) { (void)b; (void)f; (void)a; return S_OK; }
HRESULT WINAPI IDirectSoundBuffer_SetRolloffFactor(LPDIRECTSOUNDBUFFER b, FLOAT f, DWORD a) { (void)b; (void)f; (void)a; return S_OK; }
HRESULT WINAPI IDirectSoundBuffer_SetI3DL2Source(LPDIRECTSOUNDBUFFER b, LPCDSI3DL2BUFFER d, DWORD a) { (void)b; (void)d; (void)a; return S_OK; }

HRESULT WINAPI IDirectSoundBuffer_Play(LPDIRECTSOUNDBUFFER b, DWORD r1, DWORD r2, DWORD flags) {
	(void)r1; (void)r2;
	PortBuffer *pb = B(b);
	{ int k = StreamSlot(pb); if (k >= 0) InterlockedIncrement(&g_streamPlays[k]); }
	if (pb->mixed) {
		if (flags & DSBPLAY_FROMSTART) dsh_set_current_position(H(pb), 0);
		dsh_play(H(pb), flags);
		Trace(pb, "Play", flags, 0);
		return S_OK;
	}
	EnterCriticalSection(&g_lock);
	DWORD pos = (flags & DSBPLAY_FROMSTART) ? 0 : Cursor(pb);
	pb->looping = (flags & DSBPLAY_LOOPING) != 0;
	pb->playing = 1;
	Restart(pb, pos);
	LeaveCriticalSection(&g_lock);
	return S_OK;
}

HRESULT WINAPI IDirectSoundBuffer_Stop(LPDIRECTSOUNDBUFFER b) {
	PortBuffer *pb = B(b);
	if (pb->mixed) {
		Trace(pb, "Stop (before)", 0, 0);
		dsh_stop(H(pb));
		return S_OK;
	}
	EnterCriticalSection(&g_lock);
	pb->startPos = Cursor(pb);
	pb->playing = 0;
	LeaveCriticalSection(&g_lock);
	return S_OK;
}

HRESULT WINAPI IDirectSoundBuffer_SetLoopRegion(LPDIRECTSOUNDBUFFER b, DWORD start, DWORD length) {
	B(b)->loopStart = start;
	B(b)->loopLength = length;
	if (B(b)->mixed) dsh_set_loop_region(H(B(b)), start, length);
	Trace(B(b), "SetLoopRegion", start, length);
	return S_OK;
}

HRESULT WINAPI IDirectSoundBuffer_GetStatus(LPDIRECTSOUNDBUFFER b, LPDWORD status) {
	PortBuffer *pb = B(b);
	if (pb->mixed) { *status = dsh_get_status(H(pb)); return S_OK; }
	EnterCriticalSection(&g_lock);
	Cursor(pb);
	*status = pb->playing ? (DSBSTATUS_PLAYING | (pb->looping ? DSBSTATUS_LOOPING : 0)) : 0;
	LeaveCriticalSection(&g_lock);
	return S_OK;
}

HRESULT WINAPI IDirectSoundBuffer_GetCurrentPosition(LPDIRECTSOUNDBUFFER b, LPDWORD play, LPDWORD write) {
	PortBuffer *pb = B(b);
	if (pb->mixed) {
		uint32_t p = 0, w = 0;
		dsh_get_current_position(H(pb), &p, &w);
		if (play) *play = p;
		if (write) *write = w;
		return S_OK;
	}
	EnterCriticalSection(&g_lock);
	DWORD pos = Cursor(pb);
	LeaveCriticalSection(&g_lock);
	if (play) *play = pos;
	if (write) {
		DWORD ahead = pb->format.nBlockAlign ? pb->format.nBlockAlign * 32 : 128;
		*write = pb->bytes ? (pos + ahead) % pb->bytes : 0;
	}
	return S_OK;
}

HRESULT WINAPI IDirectSoundBuffer_SetCurrentPosition(LPDIRECTSOUNDBUFFER b, DWORD pos) {
	PortBuffer *pb = B(b);
	if (pb->mixed) { dsh_set_current_position(H(pb), pos); Trace(pb, "SetCurrentPosition", pos, 0); return S_OK; }
	EnterCriticalSection(&g_lock);
	Restart(pb, pb->bytes ? pos % pb->bytes : 0);
	LeaveCriticalSection(&g_lock);
	return S_OK;
}

HRESULT WINAPI IDirectSoundBuffer_SetBufferData(LPDIRECTSOUNDBUFFER b, LPVOID data, DWORD bytes) {
	PortBuffer *pb = B(b);
	EnterCriticalSection(&g_lock);
	if (pb->ownsData) free(pb->data);
	pb->ownsData = 0;
	pb->stream = 0;
	pb->data = (BYTE *)data;
	pb->bytes = data ? bytes : 0;
	pb->playing = 0;
	pb->startPos = 0;
	LeaveCriticalSection(&g_lock);
	if (pb->mixed) dsh_set_buffer_data(H(pb), (uint32_t)(uintptr_t)data, pb->bytes);
	Trace(pb, "SetBufferData", (unsigned long)(uintptr_t)data, bytes);
	return S_OK;
}

#define DSBLOCK_FROMWRITECURSOR 1
#define DSBLOCK_ENTIREBUFFER 2

HRESULT WINAPI IDirectSoundBuffer_Lock(LPDIRECTSOUNDBUFFER b, DWORD offset, DWORD bytes, LPVOID *p1, LPDWORD n1, LPVOID *p2, LPDWORD n2, DWORD flags) {
	PortBuffer *pb = B(b);
	if (!pb->bytes) {
		*p1 = NULL; *n1 = 0;
		if (p2) *p2 = NULL;
		if (n2) *n2 = 0;
		return S_OK;
	}
	if (flags & DSBLOCK_ENTIREBUFFER) { offset = 0; bytes = pb->bytes; }
	if (flags & DSBLOCK_FROMWRITECURSOR) { DWORD w; IDirectSoundBuffer_GetCurrentPosition(b, NULL, &w); offset = w; }
	offset %= pb->bytes;
	if (bytes > pb->bytes) bytes = pb->bytes;
	DWORD first = bytes;
	if (offset + bytes > pb->bytes) first = pb->bytes - offset;
	*p1 = pb->data + offset;
	*n1 = first;
	if (p2) *p2 = first < bytes ? pb->data : NULL;
	if (n2) *n2 = bytes - first;
	return S_OK;
}

// For a stream, the end of what was just written: the mixer counts the times its cursor passes it
HRESULT WINAPI IDirectSoundBuffer_Unlock(LPDIRECTSOUNDBUFFER b, LPVOID p1, DWORD n1, LPVOID p2, DWORD n2) {
	PortBuffer *pb = B(b);
	{
		int k = StreamSlot(pb);
		if (k >= 0) {
			Trace(pb, "write", p1 ? (unsigned long)((BYTE *)p1 - pb->data) : 0, n1 + n2);
			InterlockedIncrement(&g_streamWrites[k]);
			if (p1) NotePeak(k, p1, n1);
			if (p2) NotePeak(k, p2, n2);
		}
	}
	if (pb->mixed && pb->stream && pb->data) {
		if (p2 && n2) dsh_stream_mark(H(pb), (uint32_t)((BYTE *)p2 - pb->data) + n2);
		else if (p1 && n1) dsh_stream_mark(H(pb), (uint32_t)((BYTE *)p1 - pb->data) + n1);
	}
	return S_OK;
}

}
