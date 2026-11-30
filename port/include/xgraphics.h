/* port/include/xgraphics.h -- the XGraphics helpers the titles link: resource headers and DXT compression. */
#ifndef PORT_XGRAPHICS_H
#define PORT_XGRAPHICS_H
#include <xtl.h>
#ifdef __cplusplus
extern "C" {
#endif
VOID    WINAPI XGSetVertexBufferHeader(UINT Length, DWORD Usage, DWORD FVF, D3DPOOL Pool, struct D3DVertexBuffer *pBuffer, UINT Data);
VOID    WINAPI XGSetIndexBufferHeader(UINT Length, DWORD Usage, D3DFORMAT Format, D3DPOOL Pool, struct D3DIndexBuffer *pBuffer, UINT Data);
VOID    WINAPI XGSetSurfaceHeader(UINT Width, UINT Height, D3DFORMAT Format, struct D3DSurface *pSurface, UINT Data, UINT Pitch);
VOID    WINAPI XGSetTextureHeader(UINT Width, UINT Height, UINT Levels, DWORD Usage, D3DFORMAT Format, D3DPOOL Pool, struct D3DTexture *pTexture, UINT Data, UINT Pitch);
HRESULT WINAPI XGCompressRect(LPVOID pDestBuf, D3DFORMAT DestFormat, DWORD dwDestPitch, DWORD dwWidth, DWORD dwHeight,
                              LPVOID pSrcData, D3DFORMAT SrcFormat, DWORD dwSrcPitch, FLOAT fAlphaRef, DWORD dwFlags);
BOOL    WINAPI XGIsSwizzledFormat(D3DFORMAT Format);
DWORD   WINAPI XGBytesPerPixelFromFormat(D3DFORMAT Format);
VOID    WINAPI XGSwizzleRect(LPCVOID pSource, DWORD Pitch, LPCRECT pRect, LPVOID pDest, DWORD Width, DWORD Height, CONST LPPOINT pPoint, DWORD BytesPerPixel);
VOID    WINAPI XGUnswizzleRect(LPCVOID pSource, DWORD Width, DWORD Height, LPCRECT pRect, LPVOID pDest, DWORD Pitch, CONST LPPOINT pPoint, DWORD BytesPerPixel);
#ifdef __cplusplus
}
#endif
#endif
