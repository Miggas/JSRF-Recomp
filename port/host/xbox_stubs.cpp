/* port/host/xbox_stubs.cpp -- written by port/tools/stubs.py. Do not edit: implement a function in
   another file of port/host and run the script again. */
#include <xtl.h>
#include <xgraphics.h>
#include "port_log.h"

extern "C" {
void WINAPI D3DDevice_SetSwapCallback(D3DSWAPCALLBACK pCallback) { PORT_STUB("D3DDevice_SetSwapCallback"); }
void WINAPI D3DDevice_SetFlickerFilter(DWORD Filter) { PORT_STUB("D3DDevice_SetFlickerFilter"); }
void WINAPI D3DDevice_SetSoftDisplayFilter(BOOL Enable) { PORT_STUB("D3DDevice_SetSoftDisplayFilter"); }
void WINAPI D3DDevice_CopyRects(struct D3DSurface *pSourceSurface, const RECT *pSourceRectsArray, UINT cRects, struct D3DSurface *pDestinationSurface, const POINT *pDestPointsArray) { PORT_STUB("D3DDevice_CopyRects"); }
void WINAPI D3DDevice_SetScissors(DWORD Count, BOOL Exclusive, const D3DRECT *pRects) { PORT_STUB("D3DDevice_SetScissors"); }
void WINAPI D3DDevice_SetScreenSpaceOffset(float x, float y) { PORT_STUB("D3DDevice_SetScreenSpaceOffset"); }
void WINAPI D3DDevice_LoadVertexShader(DWORD Handle, DWORD Address) { PORT_STUB("D3DDevice_LoadVertexShader"); }
void WINAPI D3DDevice_SelectVertexShader(DWORD Handle, DWORD Address) { PORT_STUB("D3DDevice_SelectVertexShader"); }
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
DWORD WINAPI XLaunchNewImageA(LPCSTR lpTitlePath, PLAUNCH_DATA pLaunchData) { PORT_STUB("XLaunchNewImageA"); return (DWORD)0; }
DWORD WINAPI XGetLaunchInfo(PDWORD pdwLaunchDataType, PLAUNCH_DATA pLaunchData) { PORT_STUB("XGetLaunchInfo"); return (DWORD)0; }
PVOID WINAPI XLoadSectionA(LPCSTR pSectionName) { PORT_STUB("XLoadSectionA"); return (PVOID)0; }
BOOL WINAPI XFreeSectionA(LPCSTR pSectionName) { PORT_STUB("XFreeSectionA"); return (BOOL)0; }
HRESULT WINAPI XGCompressRect(LPVOID pDestBuf, D3DFORMAT DestFormat, DWORD dwDestPitch, DWORD dwWidth, DWORD dwHeight,
                              LPVOID pSrcData, D3DFORMAT SrcFormat, DWORD dwSrcPitch, FLOAT fAlphaRef, DWORD dwFlags) { PORT_STUB("XGCompressRect"); return E_FAIL; }
BOOL WINAPI XGIsSwizzledFormat(D3DFORMAT Format) { PORT_STUB("XGIsSwizzledFormat"); return (BOOL)0; }
DWORD WINAPI XGBytesPerPixelFromFormat(D3DFORMAT Format) { PORT_STUB("XGBytesPerPixelFromFormat"); return (DWORD)0; }
VOID WINAPI XGSwizzleRect(LPCVOID pSource, DWORD Pitch, LPCRECT pRect, LPVOID pDest, DWORD Width, DWORD Height, CONST LPPOINT pPoint, DWORD BytesPerPixel) { PORT_STUB("XGSwizzleRect"); }
VOID WINAPI XGUnswizzleRect(LPCVOID pSource, DWORD Width, DWORD Height, LPCRECT pRect, LPVOID pDest, DWORD Pitch, CONST LPPOINT pPoint, DWORD BytesPerPixel) { PORT_STUB("XGUnswizzleRect"); }
}
