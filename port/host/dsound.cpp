/* port/host/dsound.cpp -- DirectSound (Xbox) for the native port, silent for now: the objects behave
   as the Xbox's do as far as the game can see, so its sound system and CRI's ADX start and run:
   buffers hold their data (their own or the game's, SetBufferData), Lock gives it, and a playing
   buffer's cursor moves with time at its frequency, wrapping in its loop region and stopping at the
   end of a one-shot, so streaming code that waits on the cursor goes on. Nothing is heard yet: the
   mixing to the PC's audio is stage 4. The effects image is kept as bytes per effect, so what the
   game writes with SetEffectData it reads back. */
#include <xtl.h>
#include <string.h>
#include <stdlib.h>
#include <math.h>
#include "port_log.h"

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

extern "C" {

HRESULT WINAPI DirectSoundCreate(LPVOID guid, LPDIRECTSOUND *pp, LPUNKNOWN outer) {
	(void)guid; (void)outer;
	Init();
	static PortSound s_sound;
	s_sound.refs++;
	*pp = (LPDIRECTSOUND)&s_sound;
	port_log("sound: DirectSound up (silent: no mixing yet)\n");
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
HRESULT WINAPI IDirectSound_SetAllParameters(LPDIRECTSOUND p, LPCDS3DLISTENER l, DWORD apply) { (void)p; (void)l; (void)apply; return S_OK; }
HRESULT WINAPI IDirectSound_SetOrientation(LPDIRECTSOUND p, FLOAT a, FLOAT b, FLOAT c, FLOAT d, FLOAT e, FLOAT f, DWORD apply) { (void)p; (void)a; (void)b; (void)c; (void)d; (void)e; (void)f; (void)apply; return S_OK; }
HRESULT WINAPI IDirectSound_SetPosition(LPDIRECTSOUND p, FLOAT x, FLOAT y, FLOAT z, DWORD apply) { (void)p; (void)x; (void)y; (void)z; (void)apply; return S_OK; }
HRESULT WINAPI IDirectSound_SetVelocity(LPDIRECTSOUND p, FLOAT x, FLOAT y, FLOAT z, DWORD apply) { (void)p; (void)x; (void)y; (void)z; (void)apply; return S_OK; }
HRESULT WINAPI IDirectSound_SetDistanceFactor(LPDIRECTSOUND p, FLOAT f, DWORD apply) { (void)p; (void)f; (void)apply; return S_OK; }
HRESULT WINAPI IDirectSound_SetDopplerFactor(LPDIRECTSOUND p, FLOAT f, DWORD apply) { (void)p; (void)f; (void)apply; return S_OK; }
HRESULT WINAPI IDirectSound_SetRolloffFactor(LPDIRECTSOUND p, FLOAT f, DWORD apply) { (void)p; (void)f; (void)apply; return S_OK; }
HRESULT WINAPI IDirectSound_SetI3DL2Listener(LPDIRECTSOUND p, LPCDSI3DL2LISTENER l, DWORD apply) { (void)p; (void)l; (void)apply; return S_OK; }
HRESULT WINAPI IDirectSound_CommitDeferredSettings(LPDIRECTSOUND p) { (void)p; return S_OK; }

/* ---- buffers ---- */
ULONG WINAPI IDirectSoundBuffer_AddRef(LPDIRECTSOUNDBUFFER b) { return (ULONG)InterlockedIncrement(&B(b)->refs); }

ULONG WINAPI IDirectSoundBuffer_Release(LPDIRECTSOUNDBUFFER b) {
	PortBuffer *pb = B(b);
	LONG n = InterlockedDecrement(&pb->refs);
	if (n == 0) {
		if (pb->ownsData) free(pb->data);
		free(pb);
	}
	return n < 0 ? 0 : (ULONG)n;
}

HRESULT WINAPI IDirectSoundBuffer_SetFrequency(LPDIRECTSOUNDBUFFER b, DWORD f) {
	PortBuffer *pb = B(b);
	EnterCriticalSection(&g_lock);
	DWORD pos = Cursor(pb);
	pb->frequency = f ? f : pb->format.nSamplesPerSec;
	Restart(pb, pos);
	LeaveCriticalSection(&g_lock);
	return S_OK;
}

HRESULT WINAPI IDirectSoundBuffer_SetVolume(LPDIRECTSOUNDBUFFER b, LONG v) { B(b)->volume = v; return S_OK; }
HRESULT WINAPI IDirectSoundBuffer_SetPitch(LPDIRECTSOUNDBUFFER b, LONG p) { (void)b; (void)p; return S_OK; }
HRESULT WINAPI IDirectSoundBuffer_SetHeadroom(LPDIRECTSOUNDBUFFER b, DWORD h) { (void)b; (void)h; return S_OK; }
HRESULT WINAPI IDirectSoundBuffer_SetLFO(LPDIRECTSOUNDBUFFER b, LPCDSLFODESC d) { (void)b; (void)d; return S_OK; }
HRESULT WINAPI IDirectSoundBuffer_SetEG(LPDIRECTSOUNDBUFFER b, LPCDSENVELOPEDESC d) { (void)b; (void)d; return S_OK; }
HRESULT WINAPI IDirectSoundBuffer_SetFilter(LPDIRECTSOUNDBUFFER b, LPCDSFILTERDESC d) { (void)b; (void)d; return S_OK; }
HRESULT WINAPI IDirectSoundBuffer_SetOutputBuffer(LPDIRECTSOUNDBUFFER b, LPDIRECTSOUNDBUFFER o) { (void)b; (void)o; return S_OK; }
HRESULT WINAPI IDirectSoundBuffer_SetMixBins(LPDIRECTSOUNDBUFFER b, LPCDSMIXBINS m) { (void)b; (void)m; return S_OK; }
HRESULT WINAPI IDirectSoundBuffer_SetMixBinVolumes(LPDIRECTSOUNDBUFFER b, LPCDSMIXBINS m) { (void)b; (void)m; return S_OK; }
HRESULT WINAPI IDirectSoundBuffer_SetAllParameters(LPDIRECTSOUNDBUFFER b, LPCDS3DBUFFER d, DWORD a) { (void)b; (void)d; (void)a; return S_OK; }
HRESULT WINAPI IDirectSoundBuffer_SetConeAngles(LPDIRECTSOUNDBUFFER b, DWORD i, DWORD o, DWORD a) { (void)b; (void)i; (void)o; (void)a; return S_OK; }
HRESULT WINAPI IDirectSoundBuffer_SetConeOrientation(LPDIRECTSOUNDBUFFER b, FLOAT x, FLOAT y, FLOAT z, DWORD a) { (void)b; (void)x; (void)y; (void)z; (void)a; return S_OK; }
HRESULT WINAPI IDirectSoundBuffer_SetConeOutsideVolume(LPDIRECTSOUNDBUFFER b, LONG v, DWORD a) { (void)b; (void)v; (void)a; return S_OK; }
HRESULT WINAPI IDirectSoundBuffer_SetMaxDistance(LPDIRECTSOUNDBUFFER b, FLOAT f, DWORD a) { (void)b; (void)f; (void)a; return S_OK; }
HRESULT WINAPI IDirectSoundBuffer_SetMinDistance(LPDIRECTSOUNDBUFFER b, FLOAT f, DWORD a) { (void)b; (void)f; (void)a; return S_OK; }
HRESULT WINAPI IDirectSoundBuffer_SetMode(LPDIRECTSOUNDBUFFER b, DWORD m, DWORD a) { (void)b; (void)m; (void)a; return S_OK; }
HRESULT WINAPI IDirectSoundBuffer_SetPosition(LPDIRECTSOUNDBUFFER b, FLOAT x, FLOAT y, FLOAT z, DWORD a) { (void)b; (void)x; (void)y; (void)z; (void)a; return S_OK; }
HRESULT WINAPI IDirectSoundBuffer_SetVelocity(LPDIRECTSOUNDBUFFER b, FLOAT x, FLOAT y, FLOAT z, DWORD a) { (void)b; (void)x; (void)y; (void)z; (void)a; return S_OK; }
HRESULT WINAPI IDirectSoundBuffer_SetDistanceFactor(LPDIRECTSOUNDBUFFER b, FLOAT f, DWORD a) { (void)b; (void)f; (void)a; return S_OK; }
HRESULT WINAPI IDirectSoundBuffer_SetDopplerFactor(LPDIRECTSOUNDBUFFER b, FLOAT f, DWORD a) { (void)b; (void)f; (void)a; return S_OK; }
HRESULT WINAPI IDirectSoundBuffer_SetRolloffFactor(LPDIRECTSOUNDBUFFER b, FLOAT f, DWORD a) { (void)b; (void)f; (void)a; return S_OK; }
HRESULT WINAPI IDirectSoundBuffer_SetI3DL2Source(LPDIRECTSOUNDBUFFER b, LPCDSI3DL2BUFFER d, DWORD a) { (void)b; (void)d; (void)a; return S_OK; }

HRESULT WINAPI IDirectSoundBuffer_Play(LPDIRECTSOUNDBUFFER b, DWORD r1, DWORD r2, DWORD flags) {
	(void)r1; (void)r2;
	PortBuffer *pb = B(b);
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
	EnterCriticalSection(&g_lock);
	pb->startPos = Cursor(pb);
	pb->playing = 0;
	LeaveCriticalSection(&g_lock);
	return S_OK;
}

HRESULT WINAPI IDirectSoundBuffer_SetLoopRegion(LPDIRECTSOUNDBUFFER b, DWORD start, DWORD length) {
	B(b)->loopStart = start;
	B(b)->loopLength = length;
	return S_OK;
}

HRESULT WINAPI IDirectSoundBuffer_GetStatus(LPDIRECTSOUNDBUFFER b, LPDWORD status) {
	PortBuffer *pb = B(b);
	EnterCriticalSection(&g_lock);
	Cursor(pb);
	*status = pb->playing ? (DSBSTATUS_PLAYING | (pb->looping ? DSBSTATUS_LOOPING : 0)) : 0;
	LeaveCriticalSection(&g_lock);
	return S_OK;
}

HRESULT WINAPI IDirectSoundBuffer_GetCurrentPosition(LPDIRECTSOUNDBUFFER b, LPDWORD play, LPDWORD write) {
	PortBuffer *pb = B(b);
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
	pb->data = (BYTE *)data;
	pb->bytes = data ? bytes : 0;
	pb->playing = 0;
	pb->startPos = 0;
	LeaveCriticalSection(&g_lock);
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

HRESULT WINAPI IDirectSoundBuffer_Unlock(LPDIRECTSOUNDBUFFER b, LPVOID p1, DWORD n1, LPVOID p2, DWORD n2) {
	(void)b; (void)p1; (void)n1; (void)p2; (void)n2;
	return S_OK;
}

}
