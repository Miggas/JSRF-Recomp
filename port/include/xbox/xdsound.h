/* port/include/xbox/xdsound.h -- DirectSound as the Xbox titles see it: C entry points that take the
   object first, the mix bins, I3DL2 and the effects image of the audio DSP. Written for the native port. */
#ifndef PORT_XDSOUND_H
#define PORT_XDSOUND_H

#ifndef _WAVEFORMATEX_
#define _WAVEFORMATEX_
#pragma pack(push, 1)
typedef struct tWAVEFORMATEX {
	WORD wFormatTag; WORD nChannels; DWORD nSamplesPerSec; DWORD nAvgBytesPerSec;
	WORD nBlockAlign; WORD wBitsPerSample; WORD cbSize;
} WAVEFORMATEX, *PWAVEFORMATEX, *LPWAVEFORMATEX;
typedef const WAVEFORMATEX *LPCWAVEFORMATEX;
#pragma pack(pop)
#endif
#ifndef WAVE_FORMAT_PCM
#define WAVE_FORMAT_PCM 1
#endif
#define WAVE_FORMAT_XBOX_ADPCM 0x0069

typedef struct DSMIXBINVOLUMEPAIR { DWORD dwMixBin; LONG lVolume; } DSMIXBINVOLUMEPAIR, *LPDSMIXBINVOLUMEPAIR;
typedef const DSMIXBINVOLUMEPAIR *LPCDSMIXBINVOLUMEPAIR;
typedef struct DSMIXBINS { DWORD dwMixBinCount; LPCDSMIXBINVOLUMEPAIR lpMixBinVolumePairs; } DSMIXBINS, *LPDSMIXBINS;
typedef const DSMIXBINS *LPCDSMIXBINS;

typedef struct DSBUFFERDESC {
	DWORD dwSize; DWORD dwFlags; DWORD dwBufferBytes; LPWAVEFORMATEX lpwfxFormat;
	LPCDSMIXBINS lpMixBins; DWORD dwInputMixBin;
} DSBUFFERDESC, *LPDSBUFFERDESC;
typedef const DSBUFFERDESC *LPCDSBUFFERDESC;

typedef struct DSCAPS { DWORD dwFree2DBuffers, dwFree3DBuffers, dwFreeBufferSGEs, dwMemoryAllocated; } DSCAPS, *LPDSCAPS;

typedef struct DS3DBUFFER {
	DWORD dwSize; D3DVECTOR vPosition; D3DVECTOR vVelocity;
	DWORD dwInsideConeAngle; DWORD dwOutsideConeAngle; D3DVECTOR vConeOrientation;
	LONG lConeOutsideVolume; FLOAT flMinDistance; FLOAT flMaxDistance; DWORD dwMode;
	FLOAT flDistanceFactor; FLOAT flRolloffFactor; FLOAT flDopplerFactor;
} DS3DBUFFER, *LPDS3DBUFFER;
typedef const DS3DBUFFER *LPCDS3DBUFFER;
typedef struct DS3DLISTENER {
	DWORD dwSize; D3DVECTOR vPosition; D3DVECTOR vVelocity; D3DVECTOR vOrientFront; D3DVECTOR vOrientTop;
	FLOAT flDistanceFactor; FLOAT flRolloffFactor; FLOAT flDopplerFactor;
} DS3DLISTENER, *LPDS3DLISTENER;
typedef const DS3DLISTENER *LPCDS3DLISTENER;

typedef struct DSI3DL2LISTENER {
	LONG lRoom, lRoomHF; FLOAT flRoomRolloffFactor, flDecayTime, flDecayHFRatio;
	LONG lReflections; FLOAT flReflectionsDelay; LONG lReverb; FLOAT flReverbDelay;
	FLOAT flDiffusion, flDensity, flHFReference;
} DSI3DL2LISTENER, *LPDSI3DL2LISTENER;
typedef const DSI3DL2LISTENER *LPCDSI3DL2LISTENER;
typedef struct DSI3DL2OBSTRUCTION { LONG lHFLevel; FLOAT flLFRatio; } DSI3DL2OBSTRUCTION;
typedef struct DSI3DL2OCCLUSION { LONG lHFLevel; FLOAT flLFRatio; } DSI3DL2OCCLUSION;
typedef struct DSI3DL2BUFFER {
	LONG lDirect, lDirectHF, lRoom, lRoomHF; FLOAT flRoomRolloffFactor;
	DSI3DL2OBSTRUCTION Obstruction; DSI3DL2OCCLUSION Occlusion;
} DSI3DL2BUFFER, *LPDSI3DL2BUFFER;
typedef const DSI3DL2BUFFER *LPCDSI3DL2BUFFER;

typedef struct DSLFODESC { DWORD dwLFO, dwDelay, dwDelta; LONG lPitchModulation, lFilterCutOffRange, lAmplitudeModulation; } DSLFODESC;
typedef const DSLFODESC *LPCDSLFODESC;
typedef struct DSENVELOPEDESC {
	DWORD dwEG, dwMode, dwDelay, dwAttack, dwHold, dwDecay, dwRelease, dwSustain; LONG lPitchScale, lFilterCutOff;
} DSENVELOPEDESC;
typedef const DSENVELOPEDESC *LPCDSENVELOPEDESC;
typedef struct DSFILTERDESC { DWORD dwMode, dwQCoefficient, adwCoefficients[4]; } DSFILTERDESC;
typedef const DSFILTERDESC *LPCDSFILTERDESC;

typedef struct DSEFFECTMAP {
	LPVOID lpvCodeSegment; DWORD dwCodeSize; LPVOID lpvStateSegment; DWORD dwStateSize;
	LPVOID lpvYMemorySegment; DWORD dwYMemorySize; LPVOID lpvScratchSegment; DWORD dwScratchSize;
} DSEFFECTMAP;
typedef struct DSEFFECTIMAGEDESC { DWORD dwEffectCount; DWORD dwTotalScratchSize; DSEFFECTMAP aEffectMaps[1]; } DSEFFECTIMAGEDESC, *LPDSEFFECTIMAGEDESC;
typedef struct DSEFFECTIMAGELOC { DWORD dwI3DL2ReverbIndex; DWORD dwCrosstalkIndex; } DSEFFECTIMAGELOC;
typedef const DSEFFECTIMAGELOC *LPCDSEFFECTIMAGELOC;

#define DSBCAPS_CTRL3D           0x00000010
#define DSBCAPS_CTRLFREQUENCY    0x00000020
#define DSBCAPS_CTRLVOLUME       0x00000080
#define DSBCAPS_CTRLPOSITIONNOTIFY 0x00000100
#define DSBCAPS_MIXIN            0x00002000
#define DSBCAPS_MUTE3DATMAXDISTANCE 0x00020000
#define DSBCAPS_LOCDEFER         0x00040000
#define DSBCAPS_FXIN             0x00080000
#define DSBPLAY_LOOPING          0x00000001
#define DSBPLAY_FROMSTART        0x00000002
#define DSBPLAY_SYNCHPLAYBACK    0x00000004
#define DSBSTATUS_PLAYING        0x00000001
#define DSBSTATUS_LOOPING        0x00000004
#define DSBVOLUME_MIN            -10000
#define DSBVOLUME_MAX            0
#define DS3D_IMMEDIATE           0x00000000
#define DS3D_DEFERRED            0x00000001
#define DSFX_IMMEDIATE           0x00000000
#define DSFX_DEFERRED            0x00000001

struct IDirectSound;
struct IDirectSoundBuffer;
typedef struct IDirectSound IDirectSound, *LPDIRECTSOUND;
typedef struct IDirectSoundBuffer IDirectSoundBuffer, *LPDIRECTSOUNDBUFFER;
typedef struct IDirectSoundBuffer IDirectSoundBuffer8, *LPDIRECTSOUNDBUFFER8;
typedef struct IDirectSound IDirectSound8, *LPDIRECTSOUND8;

#ifdef __cplusplus
extern "C" {
#endif
HRESULT WINAPI DirectSoundCreate(LPVOID pguidDeviceId, LPDIRECTSOUND *ppDirectSound, LPUNKNOWN pUnkOuter);
void    WINAPI DirectSoundDoWork(void);
void    WINAPI DirectSoundUseFullHRTF(void);
void    WINAPI DirectSoundUseLightHRTF(void);

ULONG   WINAPI IDirectSound_AddRef(LPDIRECTSOUND p);
ULONG   WINAPI IDirectSound_Release(LPDIRECTSOUND p);
HRESULT WINAPI IDirectSound_GetCaps(LPDIRECTSOUND p, LPDSCAPS pdsc);
HRESULT WINAPI IDirectSound_CreateSoundBuffer(LPDIRECTSOUND p, LPCDSBUFFERDESC pdsbd, LPDIRECTSOUNDBUFFER *ppBuffer, LPUNKNOWN pUnkOuter);
HRESULT WINAPI IDirectSound_SetCooperativeLevel(LPDIRECTSOUND p, HWND hWnd, DWORD dwLevel);
HRESULT WINAPI IDirectSound_Compact(LPDIRECTSOUND p);
HRESULT WINAPI IDirectSound_GetSpeakerConfig(LPDIRECTSOUND p, LPDWORD pdwSpeakerConfig);
HRESULT WINAPI IDirectSound_DownloadEffectsImage(LPDIRECTSOUND p, LPCVOID pvImageBuffer, DWORD dwImageSize, LPCDSEFFECTIMAGELOC pImageLoc, LPDSEFFECTIMAGEDESC *ppImageDesc);
HRESULT WINAPI IDirectSound_GetEffectData(LPDIRECTSOUND p, DWORD dwEffectIndex, DWORD dwOffset, LPVOID pvData, DWORD dwDataSize);
HRESULT WINAPI IDirectSound_SetEffectData(LPDIRECTSOUND p, DWORD dwEffectIndex, DWORD dwOffset, LPCVOID pvData, DWORD dwDataSize, DWORD dwApply);
HRESULT WINAPI IDirectSound_CommitEffectData(LPDIRECTSOUND p);
HRESULT WINAPI IDirectSound_SetMixBinHeadroom(LPDIRECTSOUND p, DWORD dwMixBin, DWORD dwHeadroom);
HRESULT WINAPI IDirectSound_SetAllParameters(LPDIRECTSOUND p, LPCDS3DLISTENER pds3dl, DWORD dwApply);
HRESULT WINAPI IDirectSound_SetOrientation(LPDIRECTSOUND p, FLOAT xFront, FLOAT yFront, FLOAT zFront, FLOAT xTop, FLOAT yTop, FLOAT zTop, DWORD dwApply);
HRESULT WINAPI IDirectSound_SetPosition(LPDIRECTSOUND p, FLOAT x, FLOAT y, FLOAT z, DWORD dwApply);
HRESULT WINAPI IDirectSound_SetVelocity(LPDIRECTSOUND p, FLOAT x, FLOAT y, FLOAT z, DWORD dwApply);
HRESULT WINAPI IDirectSound_SetDistanceFactor(LPDIRECTSOUND p, FLOAT f, DWORD dwApply);
HRESULT WINAPI IDirectSound_SetDopplerFactor(LPDIRECTSOUND p, FLOAT f, DWORD dwApply);
HRESULT WINAPI IDirectSound_SetRolloffFactor(LPDIRECTSOUND p, FLOAT f, DWORD dwApply);
HRESULT WINAPI IDirectSound_SetI3DL2Listener(LPDIRECTSOUND p, LPCDSI3DL2LISTENER pds3dl, DWORD dwApply);
HRESULT WINAPI IDirectSound_CommitDeferredSettings(LPDIRECTSOUND p);

ULONG   WINAPI IDirectSoundBuffer_AddRef(LPDIRECTSOUNDBUFFER b);
ULONG   WINAPI IDirectSoundBuffer_Release(LPDIRECTSOUNDBUFFER b);
HRESULT WINAPI IDirectSoundBuffer_SetFrequency(LPDIRECTSOUNDBUFFER b, DWORD dwFrequency);
HRESULT WINAPI IDirectSoundBuffer_SetVolume(LPDIRECTSOUNDBUFFER b, LONG lVolume);
HRESULT WINAPI IDirectSoundBuffer_SetPitch(LPDIRECTSOUNDBUFFER b, LONG lPitch);
HRESULT WINAPI IDirectSoundBuffer_SetHeadroom(LPDIRECTSOUNDBUFFER b, DWORD dwHeadroom);
HRESULT WINAPI IDirectSoundBuffer_SetLFO(LPDIRECTSOUNDBUFFER b, LPCDSLFODESC pLFODesc);
HRESULT WINAPI IDirectSoundBuffer_SetEG(LPDIRECTSOUNDBUFFER b, LPCDSENVELOPEDESC pEnvelopeDesc);
HRESULT WINAPI IDirectSoundBuffer_SetFilter(LPDIRECTSOUNDBUFFER b, LPCDSFILTERDESC pFilter);
HRESULT WINAPI IDirectSoundBuffer_SetOutputBuffer(LPDIRECTSOUNDBUFFER b, LPDIRECTSOUNDBUFFER pOutputBuffer);
HRESULT WINAPI IDirectSoundBuffer_SetMixBins(LPDIRECTSOUNDBUFFER b, LPCDSMIXBINS pMixBins);
HRESULT WINAPI IDirectSoundBuffer_SetMixBinVolumes(LPDIRECTSOUNDBUFFER b, LPCDSMIXBINS pMixBins);
HRESULT WINAPI IDirectSoundBuffer_SetAllParameters(LPDIRECTSOUNDBUFFER b, LPCDS3DBUFFER pds3db, DWORD dwApply);
HRESULT WINAPI IDirectSoundBuffer_SetConeAngles(LPDIRECTSOUNDBUFFER b, DWORD dwInside, DWORD dwOutside, DWORD dwApply);
HRESULT WINAPI IDirectSoundBuffer_SetConeOrientation(LPDIRECTSOUNDBUFFER b, FLOAT x, FLOAT y, FLOAT z, DWORD dwApply);
HRESULT WINAPI IDirectSoundBuffer_SetConeOutsideVolume(LPDIRECTSOUNDBUFFER b, LONG lVolume, DWORD dwApply);
HRESULT WINAPI IDirectSoundBuffer_SetMaxDistance(LPDIRECTSOUNDBUFFER b, FLOAT f, DWORD dwApply);
HRESULT WINAPI IDirectSoundBuffer_SetMinDistance(LPDIRECTSOUNDBUFFER b, FLOAT f, DWORD dwApply);
HRESULT WINAPI IDirectSoundBuffer_SetMode(LPDIRECTSOUNDBUFFER b, DWORD dwMode, DWORD dwApply);
HRESULT WINAPI IDirectSoundBuffer_SetPosition(LPDIRECTSOUNDBUFFER b, FLOAT x, FLOAT y, FLOAT z, DWORD dwApply);
HRESULT WINAPI IDirectSoundBuffer_SetVelocity(LPDIRECTSOUNDBUFFER b, FLOAT x, FLOAT y, FLOAT z, DWORD dwApply);
HRESULT WINAPI IDirectSoundBuffer_SetDistanceFactor(LPDIRECTSOUNDBUFFER b, FLOAT f, DWORD dwApply);
HRESULT WINAPI IDirectSoundBuffer_SetDopplerFactor(LPDIRECTSOUNDBUFFER b, FLOAT f, DWORD dwApply);
HRESULT WINAPI IDirectSoundBuffer_SetRolloffFactor(LPDIRECTSOUNDBUFFER b, FLOAT f, DWORD dwApply);
HRESULT WINAPI IDirectSoundBuffer_SetI3DL2Source(LPDIRECTSOUNDBUFFER b, LPCDSI3DL2BUFFER pds3db, DWORD dwApply);
HRESULT WINAPI IDirectSoundBuffer_Play(LPDIRECTSOUNDBUFFER b, DWORD dwReserved1, DWORD dwReserved2, DWORD dwFlags);
HRESULT WINAPI IDirectSoundBuffer_Stop(LPDIRECTSOUNDBUFFER b);
HRESULT WINAPI IDirectSoundBuffer_SetLoopRegion(LPDIRECTSOUNDBUFFER b, DWORD dwLoopStart, DWORD dwLoopLength);
HRESULT WINAPI IDirectSoundBuffer_GetStatus(LPDIRECTSOUNDBUFFER b, LPDWORD pdwStatus);
HRESULT WINAPI IDirectSoundBuffer_GetCurrentPosition(LPDIRECTSOUNDBUFFER b, LPDWORD pdwPlayCursor, LPDWORD pdwWriteCursor);
HRESULT WINAPI IDirectSoundBuffer_SetCurrentPosition(LPDIRECTSOUNDBUFFER b, DWORD dwPlayCursor);
HRESULT WINAPI IDirectSoundBuffer_SetBufferData(LPDIRECTSOUNDBUFFER b, LPVOID pvBufferData, DWORD dwBufferBytes);
HRESULT WINAPI IDirectSoundBuffer_Lock(LPDIRECTSOUNDBUFFER b, DWORD dwOffset, DWORD dwBytes, LPVOID *ppvAudioPtr1, LPDWORD pdwAudioBytes1, LPVOID *ppvAudioPtr2, LPDWORD pdwAudioBytes2, DWORD dwFlags);
HRESULT WINAPI IDirectSoundBuffer_Unlock(LPDIRECTSOUNDBUFFER b, LPVOID pvLock1, DWORD dwLockSize1, LPVOID pvLock2, DWORD dwLockSize2);
#ifdef __cplusplus
}

struct IDirectSound {
	ULONG WINAPI AddRef() { return IDirectSound_AddRef(this); }
	ULONG WINAPI Release() { return IDirectSound_Release(this); }
	HRESULT WINAPI CreateSoundBuffer(LPCDSBUFFERDESC d, LPDIRECTSOUNDBUFFER *pp, LPUNKNOWN u) { return IDirectSound_CreateSoundBuffer(this, d, pp, u); }
	HRESULT WINAPI SetEffectData(DWORD i, DWORD o, LPCVOID p, DWORD n, DWORD f) { return IDirectSound_SetEffectData(this, i, o, p, n, f); }
	HRESULT WINAPI GetEffectData(DWORD i, DWORD o, LPVOID p, DWORD n) { return IDirectSound_GetEffectData(this, i, o, p, n); }
	HRESULT WINAPI CommitDeferredSettings() { return IDirectSound_CommitDeferredSettings(this); }
};
struct IDirectSoundBuffer {
	ULONG WINAPI AddRef() { return IDirectSoundBuffer_AddRef(this); }
	ULONG WINAPI Release() { return IDirectSoundBuffer_Release(this); }
	HRESULT WINAPI SetFrequency(DWORD dwFrequency) { return IDirectSoundBuffer_SetFrequency(this, dwFrequency); }
	HRESULT WINAPI SetVolume(LONG lVolume) { return IDirectSoundBuffer_SetVolume(this, lVolume); }
	HRESULT WINAPI SetPitch(LONG lPitch) { return IDirectSoundBuffer_SetPitch(this, lPitch); }
	HRESULT WINAPI SetHeadroom(DWORD dwHeadroom) { return IDirectSoundBuffer_SetHeadroom(this, dwHeadroom); }
	HRESULT WINAPI SetLFO(LPCDSLFODESC pLFODesc) { return IDirectSoundBuffer_SetLFO(this, pLFODesc); }
	HRESULT WINAPI SetEG(LPCDSENVELOPEDESC pEnvelopeDesc) { return IDirectSoundBuffer_SetEG(this, pEnvelopeDesc); }
	HRESULT WINAPI SetFilter(LPCDSFILTERDESC pFilter) { return IDirectSoundBuffer_SetFilter(this, pFilter); }
	HRESULT WINAPI SetOutputBuffer(LPDIRECTSOUNDBUFFER pOutputBuffer) { return IDirectSoundBuffer_SetOutputBuffer(this, pOutputBuffer); }
	HRESULT WINAPI SetMixBins(LPCDSMIXBINS pMixBins) { return IDirectSoundBuffer_SetMixBins(this, pMixBins); }
	HRESULT WINAPI SetMixBinVolumes(LPCDSMIXBINS pMixBins) { return IDirectSoundBuffer_SetMixBinVolumes(this, pMixBins); }
	HRESULT WINAPI SetAllParameters(LPCDS3DBUFFER pds3db, DWORD dwApply) { return IDirectSoundBuffer_SetAllParameters(this, pds3db, dwApply); }
	HRESULT WINAPI SetConeAngles(DWORD dwInside, DWORD dwOutside, DWORD dwApply) { return IDirectSoundBuffer_SetConeAngles(this, dwInside, dwOutside, dwApply); }
	HRESULT WINAPI SetConeOrientation(FLOAT x, FLOAT y, FLOAT z, DWORD dwApply) { return IDirectSoundBuffer_SetConeOrientation(this, x, y, z, dwApply); }
	HRESULT WINAPI SetConeOutsideVolume(LONG lVolume, DWORD dwApply) { return IDirectSoundBuffer_SetConeOutsideVolume(this, lVolume, dwApply); }
	HRESULT WINAPI SetMaxDistance(FLOAT f, DWORD dwApply) { return IDirectSoundBuffer_SetMaxDistance(this, f, dwApply); }
	HRESULT WINAPI SetMinDistance(FLOAT f, DWORD dwApply) { return IDirectSoundBuffer_SetMinDistance(this, f, dwApply); }
	HRESULT WINAPI SetMode(DWORD dwMode, DWORD dwApply) { return IDirectSoundBuffer_SetMode(this, dwMode, dwApply); }
	HRESULT WINAPI SetPosition(FLOAT x, FLOAT y, FLOAT z, DWORD dwApply) { return IDirectSoundBuffer_SetPosition(this, x, y, z, dwApply); }
	HRESULT WINAPI SetVelocity(FLOAT x, FLOAT y, FLOAT z, DWORD dwApply) { return IDirectSoundBuffer_SetVelocity(this, x, y, z, dwApply); }
	HRESULT WINAPI SetDistanceFactor(FLOAT f, DWORD dwApply) { return IDirectSoundBuffer_SetDistanceFactor(this, f, dwApply); }
	HRESULT WINAPI SetDopplerFactor(FLOAT f, DWORD dwApply) { return IDirectSoundBuffer_SetDopplerFactor(this, f, dwApply); }
	HRESULT WINAPI SetRolloffFactor(FLOAT f, DWORD dwApply) { return IDirectSoundBuffer_SetRolloffFactor(this, f, dwApply); }
	HRESULT WINAPI SetI3DL2Source(LPCDSI3DL2BUFFER pds3db, DWORD dwApply) { return IDirectSoundBuffer_SetI3DL2Source(this, pds3db, dwApply); }
	HRESULT WINAPI Play(DWORD dwReserved1, DWORD dwReserved2, DWORD dwFlags) { return IDirectSoundBuffer_Play(this, dwReserved1, dwReserved2, dwFlags); }
	HRESULT WINAPI Stop() { return IDirectSoundBuffer_Stop(this); }
	HRESULT WINAPI SetLoopRegion(DWORD dwLoopStart, DWORD dwLoopLength) { return IDirectSoundBuffer_SetLoopRegion(this, dwLoopStart, dwLoopLength); }
	HRESULT WINAPI GetStatus(LPDWORD pdwStatus) { return IDirectSoundBuffer_GetStatus(this, pdwStatus); }
	HRESULT WINAPI GetCurrentPosition(LPDWORD pdwPlayCursor, LPDWORD pdwWriteCursor) { return IDirectSoundBuffer_GetCurrentPosition(this, pdwPlayCursor, pdwWriteCursor); }
	HRESULT WINAPI SetCurrentPosition(DWORD dwPlayCursor) { return IDirectSoundBuffer_SetCurrentPosition(this, dwPlayCursor); }
	HRESULT WINAPI SetBufferData(LPVOID pvBufferData, DWORD dwBufferBytes) { return IDirectSoundBuffer_SetBufferData(this, pvBufferData, dwBufferBytes); }
	HRESULT WINAPI Lock(DWORD dwOffset, DWORD dwBytes, LPVOID *ppvAudioPtr1, LPDWORD pdwAudioBytes1, LPVOID *ppvAudioPtr2, LPDWORD pdwAudioBytes2, DWORD dwFlags) { return IDirectSoundBuffer_Lock(this, dwOffset, dwBytes, ppvAudioPtr1, pdwAudioBytes1, ppvAudioPtr2, pdwAudioBytes2, dwFlags); }
	HRESULT WINAPI Unlock(LPVOID pvLock1, DWORD dwLockSize1, LPVOID pvLock2, DWORD dwLockSize2) { return IDirectSoundBuffer_Unlock(this, pvLock1, dwLockSize1, pvLock2, dwLockSize2); }
};
#endif

#endif
