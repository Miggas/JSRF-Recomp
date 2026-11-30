/* port/host/xgraphics.cpp -- the XGraphics helpers the game uses: resource headers for memory it
   owns (as XGraphics' header.cpp writes them; the format and size words from PixelJar, with the
   DMA channel XGraphics gives: B). */
#include <xtl.h>
#include <xgraphics.h>
#include "port_log.h"

enum _D3DFORMAT : int;
namespace D3D { namespace PixelJar {
DWORD __stdcall EncodeFormat(DWORD Width, DWORD Height, DWORD Depth, DWORD Levels, _D3DFORMAT Format, DWORD Pitch,
                             bool isCubeMap, bool isVolume, DWORD *pFormat, DWORD *pSize);
} }

#define DMA_CHANNEL_MASK 3
#define DMA_CHANNEL_B 2

extern "C" {

VOID WINAPI XGSetSurfaceHeader(UINT w, UINT h, D3DFORMAT fmt, D3DSurface *s, UINT data, UINT pitch) {
	D3D::PixelJar::EncodeFormat(w, h, 1, 1, (_D3DFORMAT)fmt, pitch, false, false, &s->Format, &s->Size);
	s->Format = (s->Format & ~DMA_CHANNEL_MASK) | DMA_CHANNEL_B;
	s->Common = 1 | 0x00050000;
	s->Lock = 0;
	s->Data = data;
	s->Parent = 0;
}

VOID WINAPI XGSetTextureHeader(UINT w, UINT h, UINT levels, DWORD usage, D3DFORMAT fmt, D3DPOOL pool, D3DTexture *t, UINT data, UINT pitch) {
	(void)usage; (void)pool;
	D3D::PixelJar::EncodeFormat(w, h, 1, levels, (_D3DFORMAT)fmt, pitch, false, false, &t->Format, &t->Size);
	t->Format = (t->Format & ~DMA_CHANNEL_MASK) | DMA_CHANNEL_B;
	t->Common = 1 | 0x00040000;
	t->Lock = 0;
	t->Data = data;
}

VOID WINAPI XGSetVertexBufferHeader(UINT length, DWORD usage, DWORD fvf, D3DPOOL pool, D3DVertexBuffer *b, UINT data) {
	(void)length; (void)usage; (void)fvf; (void)pool;
	b->Common = 1;
	b->Data = data;
	b->Lock = 0;
}

VOID WINAPI XGSetIndexBufferHeader(UINT length, DWORD usage, D3DFORMAT fmt, D3DPOOL pool, D3DIndexBuffer *b, UINT data) {
	(void)length; (void)usage; (void)fmt; (void)pool;
	b->Common = 1 | 0x00010000;
	b->Data = data;
	b->Lock = 0;
}

/* The GPU's tiles (compressed or tiled regions of memory): only remembered */
static D3DTILE g_tiles[8];

void WINAPI D3DDevice_SetTile(DWORD index, const D3DTILE *tile) {
	if (index >= 8) return;
	if (tile) g_tiles[index] = *tile;
	else memset(&g_tiles[index], 0, sizeof g_tiles[index]);
}

void WINAPI D3DDevice_GetTile(DWORD index, D3DTILE *tile) {
	if (index < 8) *tile = g_tiles[index];
	else memset(tile, 0, sizeof *tile);
}

}
