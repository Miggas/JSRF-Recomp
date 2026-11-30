/* port/host/xbox_stubs.cpp -- written by port/tools/stubs.py. Do not edit: implement a function in
   another file of port/host and run the script again. */
#include <xtl.h>
#include <xgraphics.h>
#include "port_log.h"

extern "C" {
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
