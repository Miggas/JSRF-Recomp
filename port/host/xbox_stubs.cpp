/* port/host/xbox_stubs.cpp -- written by port/tools/stubs.py. Do not edit: implement a function in
   another file of port/host and run the script again. */
#include <xtl.h>
#include <xgraphics.h>
#include "port_log.h"

extern "C" {
void WINAPI D3DDevice_SetSwapCallback(D3DSWAPCALLBACK pCallback) { PORT_STUB("D3DDevice_SetSwapCallback"); }
void WINAPI D3DDevice_SetFlickerFilter(DWORD Filter) { PORT_STUB("D3DDevice_SetFlickerFilter"); }
void WINAPI D3DDevice_SetSoftDisplayFilter(BOOL Enable) { PORT_STUB("D3DDevice_SetSoftDisplayFilter"); }
HRESULT WINAPI D3DDevice_CreateVertexShader(const DWORD *pDeclaration, const DWORD *pFunction, DWORD *pHandle, DWORD Usage) { PORT_STUB("D3DDevice_CreateVertexShader"); return E_FAIL; }
HRESULT WINAPI D3DDevice_CreatePixelShader(const D3DPIXELSHADERDEF *pPSDef, DWORD *pHandle) { PORT_STUB("D3DDevice_CreatePixelShader"); return E_FAIL; }
void WINAPI D3DDevice_DeleteVertexShader(DWORD Handle) { PORT_STUB("D3DDevice_DeleteVertexShader"); }
void WINAPI D3DDevice_DeletePixelShader(DWORD Handle) { PORT_STUB("D3DDevice_DeletePixelShader"); }
void WINAPI D3DDevice_CopyRects(struct D3DSurface *pSourceSurface, const RECT *pSourceRectsArray, UINT cRects, struct D3DSurface *pDestinationSurface, const POINT *pDestPointsArray) { PORT_STUB("D3DDevice_CopyRects"); }
void WINAPI D3DDevice_SetTile(DWORD Index, const D3DTILE *pTile) { PORT_STUB("D3DDevice_SetTile"); }
void WINAPI D3DDevice_GetTile(DWORD Index, D3DTILE *pTile) { PORT_STUB("D3DDevice_GetTile"); }
void WINAPI D3DDevice_SetScissors(DWORD Count, BOOL Exclusive, const D3DRECT *pRects) { PORT_STUB("D3DDevice_SetScissors"); }
void WINAPI D3DDevice_SetScreenSpaceOffset(float x, float y) { PORT_STUB("D3DDevice_SetScreenSpaceOffset"); }
void WINAPI D3DDevice_SetTransform(DWORD State, const D3DMATRIX *pMatrix) { PORT_STUB("D3DDevice_SetTransform"); }
void WINAPI D3DDevice_GetTransform(DWORD State, D3DMATRIX *pMatrix) { PORT_STUB("D3DDevice_GetTransform"); }
void WINAPI D3DDevice_SetMaterial(const D3DMATERIAL8 *pMaterial) { PORT_STUB("D3DDevice_SetMaterial"); }
HRESULT WINAPI D3DDevice_SetLight(DWORD Index, const D3DLIGHT8 *pLight) { PORT_STUB("D3DDevice_SetLight"); return E_FAIL; }
HRESULT WINAPI D3DDevice_LightEnable(DWORD Index, BOOL Enable) { PORT_STUB("D3DDevice_LightEnable"); return E_FAIL; }
void WINAPI D3DDevice_SetTexture(DWORD Stage, struct D3DBaseTexture *pTexture) { PORT_STUB("D3DDevice_SetTexture"); }
void WINAPI D3DDevice_GetTexture2(DWORD Stage, struct D3DBaseTexture **ppTexture) { PORT_STUB("D3DDevice_GetTexture2"); }
void WINAPI D3DDevice_SetStreamSource(UINT StreamNumber, struct D3DResource *pStreamData, UINT Stride) { PORT_STUB("D3DDevice_SetStreamSource"); }
void WINAPI D3DDevice_SetIndices(struct D3DIndexBuffer *pIndexData, UINT BaseVertexIndex) { PORT_STUB("D3DDevice_SetIndices"); }
void WINAPI D3DDevice_SetVertexShader(DWORD Handle) { PORT_STUB("D3DDevice_SetVertexShader"); }
void WINAPI D3DDevice_LoadVertexShader(DWORD Handle, DWORD Address) { PORT_STUB("D3DDevice_LoadVertexShader"); }
void WINAPI D3DDevice_SelectVertexShader(DWORD Handle, DWORD Address) { PORT_STUB("D3DDevice_SelectVertexShader"); }
void WINAPI D3DDevice_SetVertexShaderConstant(INT Register, const void *pConstantData, DWORD ConstantCount) { PORT_STUB("D3DDevice_SetVertexShaderConstant"); }
void WINAPI D3DDevice_SetShaderConstantMode(DWORD Mode) { PORT_STUB("D3DDevice_SetShaderConstantMode"); }
void WINAPI D3DDevice_SetPixelShader(DWORD Handle) { PORT_STUB("D3DDevice_SetPixelShader"); }
void WINAPI D3DDevice_SetPixelShaderConstant(DWORD Register, const void *pConstantData, DWORD ConstantCount) { PORT_STUB("D3DDevice_SetPixelShaderConstant"); }
void WINAPI D3DDevice_DrawVertices(DWORD PrimitiveType, UINT StartVertex, UINT VertexCount) { PORT_STUB("D3DDevice_DrawVertices"); }
void WINAPI D3DDevice_DrawIndexedVertices(DWORD PrimitiveType, UINT VertexCount, const WORD *pIndexData) { PORT_STUB("D3DDevice_DrawIndexedVertices"); }
void WINAPI D3DDevice_DrawVerticesUP(DWORD PrimitiveType, UINT VertexCount, const void *pVertexStreamZeroData, UINT VertexStreamZeroStride) { PORT_STUB("D3DDevice_DrawVerticesUP"); }
void WINAPI D3DDevice_DrawIndexedVerticesUP(DWORD PrimitiveType, UINT VertexCount, const void *pIndexData, const void *pVertexStreamZeroData, UINT VertexStreamZeroStride) { PORT_STUB("D3DDevice_DrawIndexedVerticesUP"); }
void WINAPI D3DDevice_Begin(DWORD PrimitiveType) { PORT_STUB("D3DDevice_Begin"); }
void WINAPI D3DDevice_End(void) { PORT_STUB("D3DDevice_End"); }
void WINAPI D3DDevice_SetVertexData2f(INT Register, FLOAT a, FLOAT b) { PORT_STUB("D3DDevice_SetVertexData2f"); }
void WINAPI D3DDevice_SetVertexData4f(INT Register, FLOAT a, FLOAT b, FLOAT c, FLOAT d) { PORT_STUB("D3DDevice_SetVertexData4f"); }
void WINAPI D3DDevice_SetVertexData4ub(INT Register, BYTE a, BYTE b, BYTE c, BYTE d) { PORT_STUB("D3DDevice_SetVertexData4ub"); }
void WINAPI D3DDevice_SetVertexDataColor(INT Register, D3DCOLOR Color) { PORT_STUB("D3DDevice_SetVertexDataColor"); }
void D3DFASTCALL D3DDevice_SetRenderState_Simple(DWORD Method, DWORD Value) { PORT_STUB("D3DDevice_SetRenderState_Simple"); }
void WINAPI D3DDevice_SetRenderStateNotInline(DWORD State, DWORD Value) { PORT_STUB("D3DDevice_SetRenderStateNotInline"); }
void WINAPI D3DDevice_SetTextureStageStateNotInline(DWORD Stage, DWORD Type, DWORD Value) { PORT_STUB("D3DDevice_SetTextureStageStateNotInline"); }
void WINAPI D3DDevice_SetRenderState_BackFillMode(DWORD Value) { PORT_STUB("D3DDevice_SetRenderState_BackFillMode"); }
void WINAPI D3DDevice_SetRenderState_CullMode(DWORD Value) { PORT_STUB("D3DDevice_SetRenderState_CullMode"); }
void WINAPI D3DDevice_SetRenderState_DoNotCullUncompressed(DWORD Value) { PORT_STUB("D3DDevice_SetRenderState_DoNotCullUncompressed"); }
void WINAPI D3DDevice_SetRenderState_Dxt1NoiseEnable(DWORD Value) { PORT_STUB("D3DDevice_SetRenderState_Dxt1NoiseEnable"); }
void WINAPI D3DDevice_SetRenderState_EdgeAntiAlias(DWORD Value) { PORT_STUB("D3DDevice_SetRenderState_EdgeAntiAlias"); }
void WINAPI D3DDevice_SetRenderState_FillMode(DWORD Value) { PORT_STUB("D3DDevice_SetRenderState_FillMode"); }
void WINAPI D3DDevice_SetRenderState_FogColor(DWORD Value) { PORT_STUB("D3DDevice_SetRenderState_FogColor"); }
void WINAPI D3DDevice_SetRenderState_FrontFace(DWORD Value) { PORT_STUB("D3DDevice_SetRenderState_FrontFace"); }
void WINAPI D3DDevice_SetRenderState_LineWidth(DWORD Value) { PORT_STUB("D3DDevice_SetRenderState_LineWidth"); }
void WINAPI D3DDevice_SetRenderState_LogicOp(DWORD Value) { PORT_STUB("D3DDevice_SetRenderState_LogicOp"); }
void WINAPI D3DDevice_SetRenderState_MultiSampleAntiAlias(DWORD Value) { PORT_STUB("D3DDevice_SetRenderState_MultiSampleAntiAlias"); }
void WINAPI D3DDevice_SetRenderState_MultiSampleMask(DWORD Value) { PORT_STUB("D3DDevice_SetRenderState_MultiSampleMask"); }
void WINAPI D3DDevice_SetRenderState_MultiSampleMode(DWORD Value) { PORT_STUB("D3DDevice_SetRenderState_MultiSampleMode"); }
void WINAPI D3DDevice_SetRenderState_MultiSampleRenderTargetMode(DWORD Value) { PORT_STUB("D3DDevice_SetRenderState_MultiSampleRenderTargetMode"); }
void WINAPI D3DDevice_SetRenderState_NormalizeNormals(DWORD Value) { PORT_STUB("D3DDevice_SetRenderState_NormalizeNormals"); }
void WINAPI D3DDevice_SetRenderState_OcclusionCullEnable(DWORD Value) { PORT_STUB("D3DDevice_SetRenderState_OcclusionCullEnable"); }
void WINAPI D3DDevice_SetRenderState_PSTextureModes(DWORD Value) { PORT_STUB("D3DDevice_SetRenderState_PSTextureModes"); }
void WINAPI D3DDevice_SetRenderState_RopZCmpAlwaysRead(DWORD Value) { PORT_STUB("D3DDevice_SetRenderState_RopZCmpAlwaysRead"); }
void WINAPI D3DDevice_SetRenderState_RopZRead(DWORD Value) { PORT_STUB("D3DDevice_SetRenderState_RopZRead"); }
void WINAPI D3DDevice_SetRenderState_ShadowFunc(DWORD Value) { PORT_STUB("D3DDevice_SetRenderState_ShadowFunc"); }
void WINAPI D3DDevice_SetRenderState_StencilCullEnable(DWORD Value) { PORT_STUB("D3DDevice_SetRenderState_StencilCullEnable"); }
void WINAPI D3DDevice_SetRenderState_StencilEnable(DWORD Value) { PORT_STUB("D3DDevice_SetRenderState_StencilEnable"); }
void WINAPI D3DDevice_SetRenderState_StencilFail(DWORD Value) { PORT_STUB("D3DDevice_SetRenderState_StencilFail"); }
void WINAPI D3DDevice_SetRenderState_TextureFactor(DWORD Value) { PORT_STUB("D3DDevice_SetRenderState_TextureFactor"); }
void WINAPI D3DDevice_SetRenderState_TwoSidedLighting(DWORD Value) { PORT_STUB("D3DDevice_SetRenderState_TwoSidedLighting"); }
void WINAPI D3DDevice_SetRenderState_VertexBlend(DWORD Value) { PORT_STUB("D3DDevice_SetRenderState_VertexBlend"); }
void WINAPI D3DDevice_SetRenderState_YuvEnable(DWORD Value) { PORT_STUB("D3DDevice_SetRenderState_YuvEnable"); }
void WINAPI D3DDevice_SetRenderState_ZBias(DWORD Value) { PORT_STUB("D3DDevice_SetRenderState_ZBias"); }
void WINAPI D3DDevice_SetRenderState_ZEnable(DWORD Value) { PORT_STUB("D3DDevice_SetRenderState_ZEnable"); }
void WINAPI D3DDevice_SetTextureState_BorderColor(DWORD Stage, DWORD Value) { PORT_STUB("D3DDevice_SetTextureState_BorderColor"); }
void WINAPI D3DDevice_SetTextureState_BumpEnv(DWORD Stage, DWORD Type, DWORD Value) { PORT_STUB("D3DDevice_SetTextureState_BumpEnv"); }
void WINAPI D3DDevice_SetTextureState_ColorKeyColor(DWORD Stage, DWORD Value) { PORT_STUB("D3DDevice_SetTextureState_ColorKeyColor"); }
void WINAPI D3DDevice_SetTextureState_TexCoordIndex(DWORD Stage, DWORD Value) { PORT_STUB("D3DDevice_SetTextureState_TexCoordIndex"); }
HRESULT WINAPI DirectSoundCreate(LPVOID pguidDeviceId, LPDIRECTSOUND *ppDirectSound, LPUNKNOWN pUnkOuter) { PORT_STUB("DirectSoundCreate"); return E_FAIL; }
void WINAPI DirectSoundDoWork(void) { PORT_STUB("DirectSoundDoWork"); }
void WINAPI DirectSoundUseFullHRTF(void) { PORT_STUB("DirectSoundUseFullHRTF"); }
void WINAPI DirectSoundUseLightHRTF(void) { PORT_STUB("DirectSoundUseLightHRTF"); }
ULONG WINAPI IDirectSound_AddRef(LPDIRECTSOUND p) { PORT_STUB("IDirectSound_AddRef"); return (ULONG)0; }
ULONG WINAPI IDirectSound_Release(LPDIRECTSOUND p) { PORT_STUB("IDirectSound_Release"); return (ULONG)0; }
HRESULT WINAPI IDirectSound_GetCaps(LPDIRECTSOUND p, LPDSCAPS pdsc) { PORT_STUB("IDirectSound_GetCaps"); return E_FAIL; }
HRESULT WINAPI IDirectSound_CreateSoundBuffer(LPDIRECTSOUND p, LPCDSBUFFERDESC pdsbd, LPDIRECTSOUNDBUFFER *ppBuffer, LPUNKNOWN pUnkOuter) { PORT_STUB("IDirectSound_CreateSoundBuffer"); return E_FAIL; }
HRESULT WINAPI IDirectSound_SetCooperativeLevel(LPDIRECTSOUND p, HWND hWnd, DWORD dwLevel) { PORT_STUB("IDirectSound_SetCooperativeLevel"); return E_FAIL; }
HRESULT WINAPI IDirectSound_Compact(LPDIRECTSOUND p) { PORT_STUB("IDirectSound_Compact"); return E_FAIL; }
HRESULT WINAPI IDirectSound_GetSpeakerConfig(LPDIRECTSOUND p, LPDWORD pdwSpeakerConfig) { PORT_STUB("IDirectSound_GetSpeakerConfig"); return E_FAIL; }
HRESULT WINAPI IDirectSound_DownloadEffectsImage(LPDIRECTSOUND p, LPCVOID pvImageBuffer, DWORD dwImageSize, LPCDSEFFECTIMAGELOC pImageLoc, LPDSEFFECTIMAGEDESC *ppImageDesc) { PORT_STUB("IDirectSound_DownloadEffectsImage"); return E_FAIL; }
HRESULT WINAPI IDirectSound_GetEffectData(LPDIRECTSOUND p, DWORD dwEffectIndex, DWORD dwOffset, LPVOID pvData, DWORD dwDataSize) { PORT_STUB("IDirectSound_GetEffectData"); return E_FAIL; }
HRESULT WINAPI IDirectSound_SetEffectData(LPDIRECTSOUND p, DWORD dwEffectIndex, DWORD dwOffset, LPCVOID pvData, DWORD dwDataSize, DWORD dwApply) { PORT_STUB("IDirectSound_SetEffectData"); return E_FAIL; }
HRESULT WINAPI IDirectSound_CommitEffectData(LPDIRECTSOUND p) { PORT_STUB("IDirectSound_CommitEffectData"); return E_FAIL; }
HRESULT WINAPI IDirectSound_SetMixBinHeadroom(LPDIRECTSOUND p, DWORD dwMixBin, DWORD dwHeadroom) { PORT_STUB("IDirectSound_SetMixBinHeadroom"); return E_FAIL; }
HRESULT WINAPI IDirectSound_SetAllParameters(LPDIRECTSOUND p, LPCDS3DLISTENER pds3dl, DWORD dwApply) { PORT_STUB("IDirectSound_SetAllParameters"); return E_FAIL; }
HRESULT WINAPI IDirectSound_SetOrientation(LPDIRECTSOUND p, FLOAT xFront, FLOAT yFront, FLOAT zFront, FLOAT xTop, FLOAT yTop, FLOAT zTop, DWORD dwApply) { PORT_STUB("IDirectSound_SetOrientation"); return E_FAIL; }
HRESULT WINAPI IDirectSound_SetPosition(LPDIRECTSOUND p, FLOAT x, FLOAT y, FLOAT z, DWORD dwApply) { PORT_STUB("IDirectSound_SetPosition"); return E_FAIL; }
HRESULT WINAPI IDirectSound_SetVelocity(LPDIRECTSOUND p, FLOAT x, FLOAT y, FLOAT z, DWORD dwApply) { PORT_STUB("IDirectSound_SetVelocity"); return E_FAIL; }
HRESULT WINAPI IDirectSound_SetDistanceFactor(LPDIRECTSOUND p, FLOAT f, DWORD dwApply) { PORT_STUB("IDirectSound_SetDistanceFactor"); return E_FAIL; }
HRESULT WINAPI IDirectSound_SetDopplerFactor(LPDIRECTSOUND p, FLOAT f, DWORD dwApply) { PORT_STUB("IDirectSound_SetDopplerFactor"); return E_FAIL; }
HRESULT WINAPI IDirectSound_SetRolloffFactor(LPDIRECTSOUND p, FLOAT f, DWORD dwApply) { PORT_STUB("IDirectSound_SetRolloffFactor"); return E_FAIL; }
HRESULT WINAPI IDirectSound_SetI3DL2Listener(LPDIRECTSOUND p, LPCDSI3DL2LISTENER pds3dl, DWORD dwApply) { PORT_STUB("IDirectSound_SetI3DL2Listener"); return E_FAIL; }
HRESULT WINAPI IDirectSound_CommitDeferredSettings(LPDIRECTSOUND p) { PORT_STUB("IDirectSound_CommitDeferredSettings"); return E_FAIL; }
ULONG WINAPI IDirectSoundBuffer_AddRef(LPDIRECTSOUNDBUFFER b) { PORT_STUB("IDirectSoundBuffer_AddRef"); return (ULONG)0; }
ULONG WINAPI IDirectSoundBuffer_Release(LPDIRECTSOUNDBUFFER b) { PORT_STUB("IDirectSoundBuffer_Release"); return (ULONG)0; }
HRESULT WINAPI IDirectSoundBuffer_SetFrequency(LPDIRECTSOUNDBUFFER b, DWORD dwFrequency) { PORT_STUB("IDirectSoundBuffer_SetFrequency"); return E_FAIL; }
HRESULT WINAPI IDirectSoundBuffer_SetVolume(LPDIRECTSOUNDBUFFER b, LONG lVolume) { PORT_STUB("IDirectSoundBuffer_SetVolume"); return E_FAIL; }
HRESULT WINAPI IDirectSoundBuffer_SetPitch(LPDIRECTSOUNDBUFFER b, LONG lPitch) { PORT_STUB("IDirectSoundBuffer_SetPitch"); return E_FAIL; }
HRESULT WINAPI IDirectSoundBuffer_SetHeadroom(LPDIRECTSOUNDBUFFER b, DWORD dwHeadroom) { PORT_STUB("IDirectSoundBuffer_SetHeadroom"); return E_FAIL; }
HRESULT WINAPI IDirectSoundBuffer_SetLFO(LPDIRECTSOUNDBUFFER b, LPCDSLFODESC pLFODesc) { PORT_STUB("IDirectSoundBuffer_SetLFO"); return E_FAIL; }
HRESULT WINAPI IDirectSoundBuffer_SetEG(LPDIRECTSOUNDBUFFER b, LPCDSENVELOPEDESC pEnvelopeDesc) { PORT_STUB("IDirectSoundBuffer_SetEG"); return E_FAIL; }
HRESULT WINAPI IDirectSoundBuffer_SetFilter(LPDIRECTSOUNDBUFFER b, LPCDSFILTERDESC pFilter) { PORT_STUB("IDirectSoundBuffer_SetFilter"); return E_FAIL; }
HRESULT WINAPI IDirectSoundBuffer_SetOutputBuffer(LPDIRECTSOUNDBUFFER b, LPDIRECTSOUNDBUFFER pOutputBuffer) { PORT_STUB("IDirectSoundBuffer_SetOutputBuffer"); return E_FAIL; }
HRESULT WINAPI IDirectSoundBuffer_SetMixBins(LPDIRECTSOUNDBUFFER b, LPCDSMIXBINS pMixBins) { PORT_STUB("IDirectSoundBuffer_SetMixBins"); return E_FAIL; }
HRESULT WINAPI IDirectSoundBuffer_SetMixBinVolumes(LPDIRECTSOUNDBUFFER b, LPCDSMIXBINS pMixBins) { PORT_STUB("IDirectSoundBuffer_SetMixBinVolumes"); return E_FAIL; }
HRESULT WINAPI IDirectSoundBuffer_SetAllParameters(LPDIRECTSOUNDBUFFER b, LPCDS3DBUFFER pds3db, DWORD dwApply) { PORT_STUB("IDirectSoundBuffer_SetAllParameters"); return E_FAIL; }
HRESULT WINAPI IDirectSoundBuffer_SetConeAngles(LPDIRECTSOUNDBUFFER b, DWORD dwInside, DWORD dwOutside, DWORD dwApply) { PORT_STUB("IDirectSoundBuffer_SetConeAngles"); return E_FAIL; }
HRESULT WINAPI IDirectSoundBuffer_SetConeOrientation(LPDIRECTSOUNDBUFFER b, FLOAT x, FLOAT y, FLOAT z, DWORD dwApply) { PORT_STUB("IDirectSoundBuffer_SetConeOrientation"); return E_FAIL; }
HRESULT WINAPI IDirectSoundBuffer_SetConeOutsideVolume(LPDIRECTSOUNDBUFFER b, LONG lVolume, DWORD dwApply) { PORT_STUB("IDirectSoundBuffer_SetConeOutsideVolume"); return E_FAIL; }
HRESULT WINAPI IDirectSoundBuffer_SetMaxDistance(LPDIRECTSOUNDBUFFER b, FLOAT f, DWORD dwApply) { PORT_STUB("IDirectSoundBuffer_SetMaxDistance"); return E_FAIL; }
HRESULT WINAPI IDirectSoundBuffer_SetMinDistance(LPDIRECTSOUNDBUFFER b, FLOAT f, DWORD dwApply) { PORT_STUB("IDirectSoundBuffer_SetMinDistance"); return E_FAIL; }
HRESULT WINAPI IDirectSoundBuffer_SetMode(LPDIRECTSOUNDBUFFER b, DWORD dwMode, DWORD dwApply) { PORT_STUB("IDirectSoundBuffer_SetMode"); return E_FAIL; }
HRESULT WINAPI IDirectSoundBuffer_SetPosition(LPDIRECTSOUNDBUFFER b, FLOAT x, FLOAT y, FLOAT z, DWORD dwApply) { PORT_STUB("IDirectSoundBuffer_SetPosition"); return E_FAIL; }
HRESULT WINAPI IDirectSoundBuffer_SetVelocity(LPDIRECTSOUNDBUFFER b, FLOAT x, FLOAT y, FLOAT z, DWORD dwApply) { PORT_STUB("IDirectSoundBuffer_SetVelocity"); return E_FAIL; }
HRESULT WINAPI IDirectSoundBuffer_SetDistanceFactor(LPDIRECTSOUNDBUFFER b, FLOAT f, DWORD dwApply) { PORT_STUB("IDirectSoundBuffer_SetDistanceFactor"); return E_FAIL; }
HRESULT WINAPI IDirectSoundBuffer_SetDopplerFactor(LPDIRECTSOUNDBUFFER b, FLOAT f, DWORD dwApply) { PORT_STUB("IDirectSoundBuffer_SetDopplerFactor"); return E_FAIL; }
HRESULT WINAPI IDirectSoundBuffer_SetRolloffFactor(LPDIRECTSOUNDBUFFER b, FLOAT f, DWORD dwApply) { PORT_STUB("IDirectSoundBuffer_SetRolloffFactor"); return E_FAIL; }
HRESULT WINAPI IDirectSoundBuffer_SetI3DL2Source(LPDIRECTSOUNDBUFFER b, LPCDSI3DL2BUFFER pds3db, DWORD dwApply) { PORT_STUB("IDirectSoundBuffer_SetI3DL2Source"); return E_FAIL; }
HRESULT WINAPI IDirectSoundBuffer_Play(LPDIRECTSOUNDBUFFER b, DWORD dwReserved1, DWORD dwReserved2, DWORD dwFlags) { PORT_STUB("IDirectSoundBuffer_Play"); return E_FAIL; }
HRESULT WINAPI IDirectSoundBuffer_Stop(LPDIRECTSOUNDBUFFER b) { PORT_STUB("IDirectSoundBuffer_Stop"); return E_FAIL; }
HRESULT WINAPI IDirectSoundBuffer_SetLoopRegion(LPDIRECTSOUNDBUFFER b, DWORD dwLoopStart, DWORD dwLoopLength) { PORT_STUB("IDirectSoundBuffer_SetLoopRegion"); return E_FAIL; }
HRESULT WINAPI IDirectSoundBuffer_GetStatus(LPDIRECTSOUNDBUFFER b, LPDWORD pdwStatus) { PORT_STUB("IDirectSoundBuffer_GetStatus"); return E_FAIL; }
HRESULT WINAPI IDirectSoundBuffer_GetCurrentPosition(LPDIRECTSOUNDBUFFER b, LPDWORD pdwPlayCursor, LPDWORD pdwWriteCursor) { PORT_STUB("IDirectSoundBuffer_GetCurrentPosition"); return E_FAIL; }
HRESULT WINAPI IDirectSoundBuffer_SetCurrentPosition(LPDIRECTSOUNDBUFFER b, DWORD dwPlayCursor) { PORT_STUB("IDirectSoundBuffer_SetCurrentPosition"); return E_FAIL; }
HRESULT WINAPI IDirectSoundBuffer_SetBufferData(LPDIRECTSOUNDBUFFER b, LPVOID pvBufferData, DWORD dwBufferBytes) { PORT_STUB("IDirectSoundBuffer_SetBufferData"); return E_FAIL; }
HRESULT WINAPI IDirectSoundBuffer_Lock(LPDIRECTSOUNDBUFFER b, DWORD dwOffset, DWORD dwBytes, LPVOID *ppvAudioPtr1, LPDWORD pdwAudioBytes1, LPVOID *ppvAudioPtr2, LPDWORD pdwAudioBytes2, DWORD dwFlags) { PORT_STUB("IDirectSoundBuffer_Lock"); return E_FAIL; }
HRESULT WINAPI IDirectSoundBuffer_Unlock(LPDIRECTSOUNDBUFFER b, LPVOID pvLock1, DWORD dwLockSize1, LPVOID pvLock2, DWORD dwLockSize2) { PORT_STUB("IDirectSoundBuffer_Unlock"); return E_FAIL; }
DWORD WINAPI XLaunchNewImageA(LPCSTR lpTitlePath, PLAUNCH_DATA pLaunchData) { PORT_STUB("XLaunchNewImageA"); return (DWORD)0; }
DWORD WINAPI XGetLaunchInfo(PDWORD pdwLaunchDataType, PLAUNCH_DATA pLaunchData) { PORT_STUB("XGetLaunchInfo"); return (DWORD)0; }
PVOID WINAPI XLoadSectionA(LPCSTR pSectionName) { PORT_STUB("XLoadSectionA"); return (PVOID)0; }
BOOL WINAPI XFreeSectionA(LPCSTR pSectionName) { PORT_STUB("XFreeSectionA"); return (BOOL)0; }
VOID WINAPI XGSetVertexBufferHeader(UINT Length, DWORD Usage, DWORD FVF, D3DPOOL Pool, struct D3DVertexBuffer *pBuffer, UINT Data) { PORT_STUB("XGSetVertexBufferHeader"); }
VOID WINAPI XGSetIndexBufferHeader(UINT Length, DWORD Usage, D3DFORMAT Format, D3DPOOL Pool, struct D3DIndexBuffer *pBuffer, UINT Data) { PORT_STUB("XGSetIndexBufferHeader"); }
VOID WINAPI XGSetSurfaceHeader(UINT Width, UINT Height, D3DFORMAT Format, struct D3DSurface *pSurface, UINT Data, UINT Pitch) { PORT_STUB("XGSetSurfaceHeader"); }
VOID WINAPI XGSetTextureHeader(UINT Width, UINT Height, UINT Levels, DWORD Usage, D3DFORMAT Format, D3DPOOL Pool, struct D3DTexture *pTexture, UINT Data, UINT Pitch) { PORT_STUB("XGSetTextureHeader"); }
HRESULT WINAPI XGCompressRect(LPVOID pDestBuf, D3DFORMAT DestFormat, DWORD dwDestPitch, DWORD dwWidth, DWORD dwHeight,
                              LPVOID pSrcData, D3DFORMAT SrcFormat, DWORD dwSrcPitch, FLOAT fAlphaRef, DWORD dwFlags) { PORT_STUB("XGCompressRect"); return E_FAIL; }
BOOL WINAPI XGIsSwizzledFormat(D3DFORMAT Format) { PORT_STUB("XGIsSwizzledFormat"); return (BOOL)0; }
DWORD WINAPI XGBytesPerPixelFromFormat(D3DFORMAT Format) { PORT_STUB("XGBytesPerPixelFromFormat"); return (DWORD)0; }
VOID WINAPI XGSwizzleRect(LPCVOID pSource, DWORD Pitch, LPCRECT pRect, LPVOID pDest, DWORD Width, DWORD Height, CONST LPPOINT pPoint, DWORD BytesPerPixel) { PORT_STUB("XGSwizzleRect"); }
VOID WINAPI XGUnswizzleRect(LPCVOID pSource, DWORD Width, DWORD Height, LPCRECT pRect, LPVOID pDest, DWORD Pitch, CONST LPPOINT pPoint, DWORD BytesPerPixel) { PORT_STUB("XGUnswizzleRect"); }
}
