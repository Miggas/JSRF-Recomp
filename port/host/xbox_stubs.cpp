/* port/host/xbox_stubs.cpp -- written by port/tools/stubs.py. Do not edit: implement a function in
   another file of port/host and run the script again. */
#include <xtl.h>
#include <xgraphics.h>
#include "port_log.h"

extern "C" {
ULONG WINAPI D3DResource_AddRef(struct D3DResource *pResource) { PORT_STUB("D3DResource_AddRef"); return (ULONG)0; }
ULONG WINAPI D3DResource_Release(struct D3DResource *pResource) { PORT_STUB("D3DResource_Release"); return (ULONG)0; }
D3DRESOURCETYPE WINAPI D3DResource_GetType(struct D3DResource *pResource) { PORT_STUB("D3DResource_GetType"); return (D3DRESOURCETYPE)0; }
BOOL WINAPI D3DResource_IsBusy(struct D3DResource *pResource) { PORT_STUB("D3DResource_IsBusy"); return (BOOL)0; }
VOID WINAPI D3DResource_Register(struct D3DResource *pResource, void *pBase) { PORT_STUB("D3DResource_Register"); }
DWORD WINAPI Direct3DCreate8(DWORD Unused) { PORT_STUB("Direct3DCreate8"); return (DWORD)0; }
HRESULT WINAPI Direct3D_CheckDepthStencilMatch(UINT Adapter, DWORD DeviceType, DWORD AdapterFormat, DWORD RenderTargetFormat, DWORD DepthStencilFormat) { PORT_STUB("Direct3D_CheckDepthStencilMatch"); return (HRESULT)0; }
HRESULT WINAPI Direct3D_CheckDeviceFormat(UINT Adapter, DWORD DeviceType, DWORD AdapterFormat, DWORD Usage, DWORD RType, DWORD CheckFormat) { PORT_STUB("Direct3D_CheckDeviceFormat"); return (HRESULT)0; }
HRESULT WINAPI Direct3D_CreateDevice(UINT Adapter, DWORD DeviceType, void *pUnused, DWORD Flags, D3DPRESENT_PARAMETERS *pPresentationParams, struct D3DDevice **ppNewInterface) { PORT_STUB("Direct3D_CreateDevice"); return (HRESULT)0; }
HRESULT WINAPI Direct3D_EnumAdapterModes(UINT Adapter, UINT Mode, D3DDISPLAYMODE *pModeRet) { PORT_STUB("Direct3D_EnumAdapterModes"); return (HRESULT)0; }
HRESULT WINAPI Direct3D_GetDeviceCaps(UINT Adapter, DWORD DeviceType, D3DCAPS8 *pCaps) { PORT_STUB("Direct3D_GetDeviceCaps"); return (HRESULT)0; }
UINT WINAPI Direct3D_GetAdapterModeCount(UINT Adapter) { PORT_STUB("Direct3D_GetAdapterModeCount"); return (UINT)0; }
void WINAPI Direct3D_SetPushBufferSize(DWORD PushBufferSize, DWORD KickOffSize) { PORT_STUB("Direct3D_SetPushBufferSize"); }
ULONG WINAPI D3DDevice_AddRef(void) { PORT_STUB("D3DDevice_AddRef"); return (ULONG)0; }
ULONG WINAPI D3DDevice_Release(void) { PORT_STUB("D3DDevice_Release"); return (ULONG)0; }
HRESULT WINAPI D3DDevice_Reset(D3DPRESENT_PARAMETERS *pPresentationParams) { PORT_STUB("D3DDevice_Reset"); return (HRESULT)0; }
BOOL WINAPI D3DDevice_IsBusy(void) { PORT_STUB("D3DDevice_IsBusy"); return (BOOL)0; }
void WINAPI D3DDevice_GetDeviceCaps(D3DCAPS8 *pCaps) { PORT_STUB("D3DDevice_GetDeviceCaps"); }
DWORD WINAPI D3DDevice_Swap(DWORD Flags) { PORT_STUB("D3DDevice_Swap"); return (DWORD)0; }
void WINAPI D3DDevice_Present(const RECT *a, const RECT *b, void *c, void *d) { PORT_STUB("D3DDevice_Present"); }
void WINAPI D3DDevice_BlockUntilVerticalBlank(void) { PORT_STUB("D3DDevice_BlockUntilVerticalBlank"); }
void WINAPI D3DDevice_SetVerticalBlankCallback(D3DVBLANKCALLBACK pCallback) { PORT_STUB("D3DDevice_SetVerticalBlankCallback"); }
void WINAPI D3DDevice_SetSwapCallback(D3DSWAPCALLBACK pCallback) { PORT_STUB("D3DDevice_SetSwapCallback"); }
void WINAPI D3DDevice_GetRasterStatus(D3DRASTER_STATUS *pRasterStatus) { PORT_STUB("D3DDevice_GetRasterStatus"); }
void WINAPI D3DDevice_SetGammaRamp(DWORD Flags, const D3DGAMMARAMP *pRamp) { PORT_STUB("D3DDevice_SetGammaRamp"); }
void WINAPI D3DDevice_GetGammaRamp(D3DGAMMARAMP *pRamp) { PORT_STUB("D3DDevice_GetGammaRamp"); }
void WINAPI D3DDevice_SetFlickerFilter(DWORD Filter) { PORT_STUB("D3DDevice_SetFlickerFilter"); }
void WINAPI D3DDevice_SetSoftDisplayFilter(BOOL Enable) { PORT_STUB("D3DDevice_SetSoftDisplayFilter"); }
HRESULT WINAPI D3DDevice_CreateTexture(UINT Width, UINT Height, UINT Levels, DWORD Usage, D3DFORMAT Format, D3DPOOL Pool, struct D3DTexture **ppTexture) { PORT_STUB("D3DDevice_CreateTexture"); return (HRESULT)0; }
HRESULT WINAPI D3DDevice_CreateVolumeTexture(UINT Width, UINT Height, UINT Depth, UINT Levels, DWORD Usage, D3DFORMAT Format, D3DPOOL Pool, struct D3DVolumeTexture **ppVolumeTexture) { PORT_STUB("D3DDevice_CreateVolumeTexture"); return (HRESULT)0; }
HRESULT WINAPI D3DDevice_CreateImageSurface(UINT Width, UINT Height, D3DFORMAT Format, struct D3DSurface **ppSurface) { PORT_STUB("D3DDevice_CreateImageSurface"); return (HRESULT)0; }
HRESULT WINAPI D3DDevice_CreateVertexBuffer(UINT Length, DWORD Usage, DWORD FVF, DWORD Pool, struct D3DVertexBuffer **ppVertexBuffer) { PORT_STUB("D3DDevice_CreateVertexBuffer"); return (HRESULT)0; }
HRESULT WINAPI D3DDevice_CreateIndexBuffer(UINT Length, DWORD Usage, DWORD Format, DWORD Pool, struct D3DIndexBuffer **ppIndexBuffer) { PORT_STUB("D3DDevice_CreateIndexBuffer"); return (HRESULT)0; }
HRESULT WINAPI D3DDevice_CreateVertexShader(const DWORD *pDeclaration, const DWORD *pFunction, DWORD *pHandle, DWORD Usage) { PORT_STUB("D3DDevice_CreateVertexShader"); return (HRESULT)0; }
HRESULT WINAPI D3DDevice_CreatePixelShader(const D3DPIXELSHADERDEF *pPSDef, DWORD *pHandle) { PORT_STUB("D3DDevice_CreatePixelShader"); return (HRESULT)0; }
void WINAPI D3DDevice_DeleteVertexShader(DWORD Handle) { PORT_STUB("D3DDevice_DeleteVertexShader"); }
void WINAPI D3DDevice_DeletePixelShader(DWORD Handle) { PORT_STUB("D3DDevice_DeletePixelShader"); }
void WINAPI D3DDevice_GetBackBuffer(INT BackBuffer, DWORD Type, struct D3DSurface **ppBackBuffer) { PORT_STUB("D3DDevice_GetBackBuffer"); }
HRESULT WINAPI D3DDevice_GetDepthStencilSurface(struct D3DSurface **ppZStencilSurface) { PORT_STUB("D3DDevice_GetDepthStencilSurface"); return (HRESULT)0; }
void WINAPI D3DDevice_SetRenderTarget(struct D3DSurface *pRenderTarget, struct D3DSurface *pZBuffer) { PORT_STUB("D3DDevice_SetRenderTarget"); }
void WINAPI D3DDevice_CopyRects(struct D3DSurface *pSourceSurface, const RECT *pSourceRectsArray, UINT cRects, struct D3DSurface *pDestinationSurface, const POINT *pDestPointsArray) { PORT_STUB("D3DDevice_CopyRects"); }
void WINAPI D3DDevice_Clear(DWORD Count, const D3DRECT *pRects, DWORD Flags, D3DCOLOR Color, float Z, DWORD Stencil) { PORT_STUB("D3DDevice_Clear"); }
void WINAPI D3DDevice_SetTile(DWORD Index, const D3DTILE *pTile) { PORT_STUB("D3DDevice_SetTile"); }
void WINAPI D3DDevice_GetTile(DWORD Index, D3DTILE *pTile) { PORT_STUB("D3DDevice_GetTile"); }
void WINAPI D3DDevice_SetViewport(const D3DVIEWPORT8 *pViewport) { PORT_STUB("D3DDevice_SetViewport"); }
void WINAPI D3DDevice_SetScissors(DWORD Count, BOOL Exclusive, const D3DRECT *pRects) { PORT_STUB("D3DDevice_SetScissors"); }
void WINAPI D3DDevice_SetScreenSpaceOffset(float x, float y) { PORT_STUB("D3DDevice_SetScreenSpaceOffset"); }
void WINAPI D3DDevice_SetTransform(DWORD State, const D3DMATRIX *pMatrix) { PORT_STUB("D3DDevice_SetTransform"); }
void WINAPI D3DDevice_GetTransform(DWORD State, D3DMATRIX *pMatrix) { PORT_STUB("D3DDevice_GetTransform"); }
void WINAPI D3DDevice_SetMaterial(const D3DMATERIAL8 *pMaterial) { PORT_STUB("D3DDevice_SetMaterial"); }
HRESULT WINAPI D3DDevice_SetLight(DWORD Index, const D3DLIGHT8 *pLight) { PORT_STUB("D3DDevice_SetLight"); return (HRESULT)0; }
HRESULT WINAPI D3DDevice_LightEnable(DWORD Index, BOOL Enable) { PORT_STUB("D3DDevice_LightEnable"); return (HRESULT)0; }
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
void WINAPI D3DSurface_GetDesc(struct D3DSurface *pSurface, D3DSURFACE_DESC *pDesc) { PORT_STUB("D3DSurface_GetDesc"); }
void WINAPI D3DSurface_LockRect(struct D3DSurface *pSurface, D3DLOCKED_RECT *pLockedRect, const RECT *pRect, DWORD Flags) { PORT_STUB("D3DSurface_LockRect"); }
void WINAPI D3DTexture_GetLevelDesc(struct D3DTexture *pTexture, UINT Level, D3DSURFACE_DESC *pDesc) { PORT_STUB("D3DTexture_GetLevelDesc"); }
HRESULT WINAPI D3DTexture_GetSurfaceLevel(struct D3DTexture *pTexture, UINT Level, struct D3DSurface **ppSurfaceLevel) { PORT_STUB("D3DTexture_GetSurfaceLevel"); return (HRESULT)0; }
void WINAPI D3DTexture_LockRect(struct D3DTexture *pTexture, UINT Level, D3DLOCKED_RECT *pLockedRect, const RECT *pRect, DWORD Flags) { PORT_STUB("D3DTexture_LockRect"); }
void WINAPI D3DVolumeTexture_LockBox(struct D3DVolumeTexture *pTexture, UINT Level, D3DLOCKED_BOX *pLockedVolume, const D3DBOX *pBox, DWORD Flags) { PORT_STUB("D3DVolumeTexture_LockBox"); }
void WINAPI D3DVertexBuffer_Lock(struct D3DVertexBuffer *pVertexBuffer, UINT OffsetToLock, UINT SizeToLock, BYTE **ppbData, DWORD Flags) { PORT_STUB("D3DVertexBuffer_Lock"); }
void WINAPI D3DIndexBuffer_Lock(struct D3DIndexBuffer *pIndexBuffer, UINT OffsetToLock, UINT SizeToLock, BYTE **ppbData, DWORD Flags) { PORT_STUB("D3DIndexBuffer_Lock"); }
HRESULT WINAPI DirectSoundCreate(LPVOID pguidDeviceId, LPDIRECTSOUND *ppDirectSound, LPUNKNOWN pUnkOuter) { PORT_STUB("DirectSoundCreate"); return (HRESULT)0; }
void WINAPI DirectSoundDoWork(void) { PORT_STUB("DirectSoundDoWork"); }
void WINAPI DirectSoundUseFullHRTF(void) { PORT_STUB("DirectSoundUseFullHRTF"); }
void WINAPI DirectSoundUseLightHRTF(void) { PORT_STUB("DirectSoundUseLightHRTF"); }
ULONG WINAPI IDirectSound_AddRef(LPDIRECTSOUND p) { PORT_STUB("IDirectSound_AddRef"); return (ULONG)0; }
ULONG WINAPI IDirectSound_Release(LPDIRECTSOUND p) { PORT_STUB("IDirectSound_Release"); return (ULONG)0; }
HRESULT WINAPI IDirectSound_GetCaps(LPDIRECTSOUND p, LPDSCAPS pdsc) { PORT_STUB("IDirectSound_GetCaps"); return (HRESULT)0; }
HRESULT WINAPI IDirectSound_CreateSoundBuffer(LPDIRECTSOUND p, LPCDSBUFFERDESC pdsbd, LPDIRECTSOUNDBUFFER *ppBuffer, LPUNKNOWN pUnkOuter) { PORT_STUB("IDirectSound_CreateSoundBuffer"); return (HRESULT)0; }
HRESULT WINAPI IDirectSound_SetCooperativeLevel(LPDIRECTSOUND p, HWND hWnd, DWORD dwLevel) { PORT_STUB("IDirectSound_SetCooperativeLevel"); return (HRESULT)0; }
HRESULT WINAPI IDirectSound_Compact(LPDIRECTSOUND p) { PORT_STUB("IDirectSound_Compact"); return (HRESULT)0; }
HRESULT WINAPI IDirectSound_GetSpeakerConfig(LPDIRECTSOUND p, LPDWORD pdwSpeakerConfig) { PORT_STUB("IDirectSound_GetSpeakerConfig"); return (HRESULT)0; }
HRESULT WINAPI IDirectSound_DownloadEffectsImage(LPDIRECTSOUND p, LPCVOID pvImageBuffer, DWORD dwImageSize, LPCDSEFFECTIMAGELOC pImageLoc, LPDSEFFECTIMAGEDESC *ppImageDesc) { PORT_STUB("IDirectSound_DownloadEffectsImage"); return (HRESULT)0; }
HRESULT WINAPI IDirectSound_GetEffectData(LPDIRECTSOUND p, DWORD dwEffectIndex, DWORD dwOffset, LPVOID pvData, DWORD dwDataSize) { PORT_STUB("IDirectSound_GetEffectData"); return (HRESULT)0; }
HRESULT WINAPI IDirectSound_SetEffectData(LPDIRECTSOUND p, DWORD dwEffectIndex, DWORD dwOffset, LPCVOID pvData, DWORD dwDataSize, DWORD dwApply) { PORT_STUB("IDirectSound_SetEffectData"); return (HRESULT)0; }
HRESULT WINAPI IDirectSound_CommitEffectData(LPDIRECTSOUND p) { PORT_STUB("IDirectSound_CommitEffectData"); return (HRESULT)0; }
HRESULT WINAPI IDirectSound_SetMixBinHeadroom(LPDIRECTSOUND p, DWORD dwMixBin, DWORD dwHeadroom) { PORT_STUB("IDirectSound_SetMixBinHeadroom"); return (HRESULT)0; }
HRESULT WINAPI IDirectSound_SetAllParameters(LPDIRECTSOUND p, LPCDS3DLISTENER pds3dl, DWORD dwApply) { PORT_STUB("IDirectSound_SetAllParameters"); return (HRESULT)0; }
HRESULT WINAPI IDirectSound_SetOrientation(LPDIRECTSOUND p, FLOAT xFront, FLOAT yFront, FLOAT zFront, FLOAT xTop, FLOAT yTop, FLOAT zTop, DWORD dwApply) { PORT_STUB("IDirectSound_SetOrientation"); return (HRESULT)0; }
HRESULT WINAPI IDirectSound_SetPosition(LPDIRECTSOUND p, FLOAT x, FLOAT y, FLOAT z, DWORD dwApply) { PORT_STUB("IDirectSound_SetPosition"); return (HRESULT)0; }
HRESULT WINAPI IDirectSound_SetVelocity(LPDIRECTSOUND p, FLOAT x, FLOAT y, FLOAT z, DWORD dwApply) { PORT_STUB("IDirectSound_SetVelocity"); return (HRESULT)0; }
HRESULT WINAPI IDirectSound_SetDistanceFactor(LPDIRECTSOUND p, FLOAT f, DWORD dwApply) { PORT_STUB("IDirectSound_SetDistanceFactor"); return (HRESULT)0; }
HRESULT WINAPI IDirectSound_SetDopplerFactor(LPDIRECTSOUND p, FLOAT f, DWORD dwApply) { PORT_STUB("IDirectSound_SetDopplerFactor"); return (HRESULT)0; }
HRESULT WINAPI IDirectSound_SetRolloffFactor(LPDIRECTSOUND p, FLOAT f, DWORD dwApply) { PORT_STUB("IDirectSound_SetRolloffFactor"); return (HRESULT)0; }
HRESULT WINAPI IDirectSound_SetI3DL2Listener(LPDIRECTSOUND p, LPCDSI3DL2LISTENER pds3dl, DWORD dwApply) { PORT_STUB("IDirectSound_SetI3DL2Listener"); return (HRESULT)0; }
HRESULT WINAPI IDirectSound_CommitDeferredSettings(LPDIRECTSOUND p) { PORT_STUB("IDirectSound_CommitDeferredSettings"); return (HRESULT)0; }
ULONG WINAPI IDirectSoundBuffer_AddRef(LPDIRECTSOUNDBUFFER b) { PORT_STUB("IDirectSoundBuffer_AddRef"); return (ULONG)0; }
ULONG WINAPI IDirectSoundBuffer_Release(LPDIRECTSOUNDBUFFER b) { PORT_STUB("IDirectSoundBuffer_Release"); return (ULONG)0; }
HRESULT WINAPI IDirectSoundBuffer_SetFrequency(LPDIRECTSOUNDBUFFER b, DWORD dwFrequency) { PORT_STUB("IDirectSoundBuffer_SetFrequency"); return (HRESULT)0; }
HRESULT WINAPI IDirectSoundBuffer_SetVolume(LPDIRECTSOUNDBUFFER b, LONG lVolume) { PORT_STUB("IDirectSoundBuffer_SetVolume"); return (HRESULT)0; }
HRESULT WINAPI IDirectSoundBuffer_SetPitch(LPDIRECTSOUNDBUFFER b, LONG lPitch) { PORT_STUB("IDirectSoundBuffer_SetPitch"); return (HRESULT)0; }
HRESULT WINAPI IDirectSoundBuffer_SetHeadroom(LPDIRECTSOUNDBUFFER b, DWORD dwHeadroom) { PORT_STUB("IDirectSoundBuffer_SetHeadroom"); return (HRESULT)0; }
HRESULT WINAPI IDirectSoundBuffer_SetLFO(LPDIRECTSOUNDBUFFER b, LPCDSLFODESC pLFODesc) { PORT_STUB("IDirectSoundBuffer_SetLFO"); return (HRESULT)0; }
HRESULT WINAPI IDirectSoundBuffer_SetEG(LPDIRECTSOUNDBUFFER b, LPCDSENVELOPEDESC pEnvelopeDesc) { PORT_STUB("IDirectSoundBuffer_SetEG"); return (HRESULT)0; }
HRESULT WINAPI IDirectSoundBuffer_SetFilter(LPDIRECTSOUNDBUFFER b, LPCDSFILTERDESC pFilter) { PORT_STUB("IDirectSoundBuffer_SetFilter"); return (HRESULT)0; }
HRESULT WINAPI IDirectSoundBuffer_SetOutputBuffer(LPDIRECTSOUNDBUFFER b, LPDIRECTSOUNDBUFFER pOutputBuffer) { PORT_STUB("IDirectSoundBuffer_SetOutputBuffer"); return (HRESULT)0; }
HRESULT WINAPI IDirectSoundBuffer_SetMixBins(LPDIRECTSOUNDBUFFER b, LPCDSMIXBINS pMixBins) { PORT_STUB("IDirectSoundBuffer_SetMixBins"); return (HRESULT)0; }
HRESULT WINAPI IDirectSoundBuffer_SetMixBinVolumes(LPDIRECTSOUNDBUFFER b, LPCDSMIXBINS pMixBins) { PORT_STUB("IDirectSoundBuffer_SetMixBinVolumes"); return (HRESULT)0; }
HRESULT WINAPI IDirectSoundBuffer_SetAllParameters(LPDIRECTSOUNDBUFFER b, LPCDS3DBUFFER pds3db, DWORD dwApply) { PORT_STUB("IDirectSoundBuffer_SetAllParameters"); return (HRESULT)0; }
HRESULT WINAPI IDirectSoundBuffer_SetConeAngles(LPDIRECTSOUNDBUFFER b, DWORD dwInside, DWORD dwOutside, DWORD dwApply) { PORT_STUB("IDirectSoundBuffer_SetConeAngles"); return (HRESULT)0; }
HRESULT WINAPI IDirectSoundBuffer_SetConeOrientation(LPDIRECTSOUNDBUFFER b, FLOAT x, FLOAT y, FLOAT z, DWORD dwApply) { PORT_STUB("IDirectSoundBuffer_SetConeOrientation"); return (HRESULT)0; }
HRESULT WINAPI IDirectSoundBuffer_SetConeOutsideVolume(LPDIRECTSOUNDBUFFER b, LONG lVolume, DWORD dwApply) { PORT_STUB("IDirectSoundBuffer_SetConeOutsideVolume"); return (HRESULT)0; }
HRESULT WINAPI IDirectSoundBuffer_SetMaxDistance(LPDIRECTSOUNDBUFFER b, FLOAT f, DWORD dwApply) { PORT_STUB("IDirectSoundBuffer_SetMaxDistance"); return (HRESULT)0; }
HRESULT WINAPI IDirectSoundBuffer_SetMinDistance(LPDIRECTSOUNDBUFFER b, FLOAT f, DWORD dwApply) { PORT_STUB("IDirectSoundBuffer_SetMinDistance"); return (HRESULT)0; }
HRESULT WINAPI IDirectSoundBuffer_SetMode(LPDIRECTSOUNDBUFFER b, DWORD dwMode, DWORD dwApply) { PORT_STUB("IDirectSoundBuffer_SetMode"); return (HRESULT)0; }
HRESULT WINAPI IDirectSoundBuffer_SetPosition(LPDIRECTSOUNDBUFFER b, FLOAT x, FLOAT y, FLOAT z, DWORD dwApply) { PORT_STUB("IDirectSoundBuffer_SetPosition"); return (HRESULT)0; }
HRESULT WINAPI IDirectSoundBuffer_SetVelocity(LPDIRECTSOUNDBUFFER b, FLOAT x, FLOAT y, FLOAT z, DWORD dwApply) { PORT_STUB("IDirectSoundBuffer_SetVelocity"); return (HRESULT)0; }
HRESULT WINAPI IDirectSoundBuffer_SetDistanceFactor(LPDIRECTSOUNDBUFFER b, FLOAT f, DWORD dwApply) { PORT_STUB("IDirectSoundBuffer_SetDistanceFactor"); return (HRESULT)0; }
HRESULT WINAPI IDirectSoundBuffer_SetDopplerFactor(LPDIRECTSOUNDBUFFER b, FLOAT f, DWORD dwApply) { PORT_STUB("IDirectSoundBuffer_SetDopplerFactor"); return (HRESULT)0; }
HRESULT WINAPI IDirectSoundBuffer_SetRolloffFactor(LPDIRECTSOUNDBUFFER b, FLOAT f, DWORD dwApply) { PORT_STUB("IDirectSoundBuffer_SetRolloffFactor"); return (HRESULT)0; }
HRESULT WINAPI IDirectSoundBuffer_SetI3DL2Source(LPDIRECTSOUNDBUFFER b, LPCDSI3DL2BUFFER pds3db, DWORD dwApply) { PORT_STUB("IDirectSoundBuffer_SetI3DL2Source"); return (HRESULT)0; }
HRESULT WINAPI IDirectSoundBuffer_Play(LPDIRECTSOUNDBUFFER b, DWORD dwReserved1, DWORD dwReserved2, DWORD dwFlags) { PORT_STUB("IDirectSoundBuffer_Play"); return (HRESULT)0; }
HRESULT WINAPI IDirectSoundBuffer_Stop(LPDIRECTSOUNDBUFFER b) { PORT_STUB("IDirectSoundBuffer_Stop"); return (HRESULT)0; }
HRESULT WINAPI IDirectSoundBuffer_SetLoopRegion(LPDIRECTSOUNDBUFFER b, DWORD dwLoopStart, DWORD dwLoopLength) { PORT_STUB("IDirectSoundBuffer_SetLoopRegion"); return (HRESULT)0; }
HRESULT WINAPI IDirectSoundBuffer_GetStatus(LPDIRECTSOUNDBUFFER b, LPDWORD pdwStatus) { PORT_STUB("IDirectSoundBuffer_GetStatus"); return (HRESULT)0; }
HRESULT WINAPI IDirectSoundBuffer_GetCurrentPosition(LPDIRECTSOUNDBUFFER b, LPDWORD pdwPlayCursor, LPDWORD pdwWriteCursor) { PORT_STUB("IDirectSoundBuffer_GetCurrentPosition"); return (HRESULT)0; }
HRESULT WINAPI IDirectSoundBuffer_SetCurrentPosition(LPDIRECTSOUNDBUFFER b, DWORD dwPlayCursor) { PORT_STUB("IDirectSoundBuffer_SetCurrentPosition"); return (HRESULT)0; }
HRESULT WINAPI IDirectSoundBuffer_SetBufferData(LPDIRECTSOUNDBUFFER b, LPVOID pvBufferData, DWORD dwBufferBytes) { PORT_STUB("IDirectSoundBuffer_SetBufferData"); return (HRESULT)0; }
HRESULT WINAPI IDirectSoundBuffer_Lock(LPDIRECTSOUNDBUFFER b, DWORD dwOffset, DWORD dwBytes, LPVOID *ppvAudioPtr1, LPDWORD pdwAudioBytes1, LPVOID *ppvAudioPtr2, LPDWORD pdwAudioBytes2, DWORD dwFlags) { PORT_STUB("IDirectSoundBuffer_Lock"); return (HRESULT)0; }
HRESULT WINAPI IDirectSoundBuffer_Unlock(LPDIRECTSOUNDBUFFER b, LPVOID pvLock1, DWORD dwLockSize1, LPVOID pvLock2, DWORD dwLockSize2) { PORT_STUB("IDirectSoundBuffer_Unlock"); return (HRESULT)0; }
VOID WINAPI XInitDevices(DWORD dwPreallocTypeCount, PXDEVICE_PREALLOC_TYPE PreallocTypes) { PORT_STUB("XInitDevices"); }
DWORD WINAPI XGetDevices(PXPP_DEVICE_TYPE DeviceType) { PORT_STUB("XGetDevices"); return (DWORD)0; }
BOOL WINAPI XGetDeviceChanges(PXPP_DEVICE_TYPE DeviceType, PDWORD pdwInsertions, PDWORD pdwRemovals) { PORT_STUB("XGetDeviceChanges"); return (BOOL)0; }
HANDLE WINAPI XInputOpen(PXPP_DEVICE_TYPE DeviceType, DWORD dwPort, DWORD dwSlot, PXINPUT_POLLING_PARAMETERS pPollingParameters) { PORT_STUB("XInputOpen"); return (HANDLE)0; }
VOID WINAPI XInputClose(HANDLE hDevice) { PORT_STUB("XInputClose"); }
DWORD WINAPI XInputPoll(HANDLE hDevice) { PORT_STUB("XInputPoll"); return (DWORD)0; }
DWORD WINAPI XInputGetState(HANDLE hDevice, PXINPUT_STATE pState) { PORT_STUB("XInputGetState"); return (DWORD)0; }
DWORD WINAPI XInputSetState(HANDLE hDevice, PXINPUT_FEEDBACK pFeedback) { PORT_STUB("XInputSetState"); return (DWORD)0; }
DWORD WINAPI XInputGetCapabilities(HANDLE hDevice, PXINPUT_CAPABILITIES pCapabilities) { PORT_STUB("XInputGetCapabilities"); return (DWORD)0; }
DWORD WINAPI XMountMUA(DWORD dwPort, DWORD dwSlot, PCHAR pchDrive) { PORT_STUB("XMountMUA"); return (DWORD)0; }
DWORD WINAPI XUnmountMU(DWORD dwPort, DWORD dwSlot) { PORT_STUB("XUnmountMU"); return (DWORD)0; }
DWORD WINAPI XCreateSaveGame(LPCSTR lpRootPathName, LPCWSTR lpSaveGameName, DWORD dwCreationDisposition, DWORD dwCreateOptions, LPSTR lpPathBuffer, UINT uSize) { PORT_STUB("XCreateSaveGame"); return (DWORD)0; }
DWORD WINAPI XDeleteSaveGame(LPCSTR lpRootPathName, LPCWSTR lpSaveGameName) { PORT_STUB("XDeleteSaveGame"); return (DWORD)0; }
DWORD WINAPI XGetDiskSectorSize(LPCSTR lpRootPathName) { PORT_STUB("XGetDiskSectorSize"); return (DWORD)0; }
DWORD WINAPI XLaunchNewImageA(LPCSTR lpTitlePath, PLAUNCH_DATA pLaunchData) { PORT_STUB("XLaunchNewImageA"); return (DWORD)0; }
DWORD WINAPI XGetLaunchInfo(PDWORD pdwLaunchDataType, PLAUNCH_DATA pLaunchData) { PORT_STUB("XGetLaunchInfo"); return (DWORD)0; }
DWORD WINAPI XGetVideoStandard(void) { PORT_STUB("XGetVideoStandard"); return (DWORD)0; }
DWORD WINAPI XGetVideoFlags(void) { PORT_STUB("XGetVideoFlags"); return (DWORD)0; }
DWORD WINAPI XGetAudioFlags(void) { PORT_STUB("XGetAudioFlags"); return (DWORD)0; }
DWORD WINAPI XGetAVPack(void) { PORT_STUB("XGetAVPack"); return (DWORD)0; }
DWORD WINAPI XGetLanguage(void) { PORT_STUB("XGetLanguage"); return (DWORD)0; }
DWORD WINAPI XGetGameRegion(void) { PORT_STUB("XGetGameRegion"); return (DWORD)0; }
HANDLE WINAPI XCalculateSignatureBegin(DWORD dwFlags) { PORT_STUB("XCalculateSignatureBegin"); return (HANDLE)0; }
DWORD WINAPI XCalculateSignatureUpdate(HANDLE hCalcSig, const BYTE *pbData, ULONG cbData) { PORT_STUB("XCalculateSignatureUpdate"); return (DWORD)0; }
DWORD WINAPI XCalculateSignatureEnd(HANDLE hCalcSig, PXCALCSIG_SIGNATURE pSignature) { PORT_STUB("XCalculateSignatureEnd"); return (DWORD)0; }
PVOID WINAPI XLoadSectionA(LPCSTR pSectionName) { PORT_STUB("XLoadSectionA"); return (PVOID)0; }
BOOL WINAPI XFreeSectionA(LPCSTR pSectionName) { PORT_STUB("XFreeSectionA"); return (BOOL)0; }
VOID WINAPI XGSetVertexBufferHeader(UINT Length, DWORD Usage, DWORD FVF, D3DPOOL Pool, struct D3DVertexBuffer *pBuffer, UINT Data) { PORT_STUB("XGSetVertexBufferHeader"); }
VOID WINAPI XGSetIndexBufferHeader(UINT Length, DWORD Usage, D3DFORMAT Format, D3DPOOL Pool, struct D3DIndexBuffer *pBuffer, UINT Data) { PORT_STUB("XGSetIndexBufferHeader"); }
VOID WINAPI XGSetSurfaceHeader(UINT Width, UINT Height, D3DFORMAT Format, struct D3DSurface *pSurface, UINT Data, UINT Pitch) { PORT_STUB("XGSetSurfaceHeader"); }
VOID WINAPI XGSetTextureHeader(UINT Width, UINT Height, UINT Levels, DWORD Usage, D3DFORMAT Format, D3DPOOL Pool, struct D3DTexture *pTexture, UINT Data, UINT Pitch) { PORT_STUB("XGSetTextureHeader"); }
HRESULT WINAPI XGCompressRect(LPVOID pDestBuf, D3DFORMAT DestFormat, DWORD dwDestPitch, DWORD dwWidth, DWORD dwHeight,
                              LPVOID pSrcData, D3DFORMAT SrcFormat, DWORD dwSrcPitch, FLOAT fAlphaRef, DWORD dwFlags) { PORT_STUB("XGCompressRect"); return (HRESULT)0; }
BOOL WINAPI XGIsSwizzledFormat(D3DFORMAT Format) { PORT_STUB("XGIsSwizzledFormat"); return (BOOL)0; }
DWORD WINAPI XGBytesPerPixelFromFormat(D3DFORMAT Format) { PORT_STUB("XGBytesPerPixelFromFormat"); return (DWORD)0; }
VOID WINAPI XGSwizzleRect(LPCVOID pSource, DWORD Pitch, LPCRECT pRect, LPVOID pDest, DWORD Width, DWORD Height, CONST LPPOINT pPoint, DWORD BytesPerPixel) { PORT_STUB("XGSwizzleRect"); }
VOID WINAPI XGUnswizzleRect(LPCVOID pSource, DWORD Width, DWORD Height, LPCRECT pRect, LPVOID pDest, DWORD Pitch, CONST LPPOINT pPoint, DWORD BytesPerPixel) { PORT_STUB("XGUnswizzleRect"); }
}
