/* port/host/d3d_device.cpp -- Direct3D 8 (Xbox) for the native port, first part: the adapter, the
   device and its window, the frame buffers, Clear and Swap, the vertical blank, and the resources
   (textures, surfaces, vertex and index buffers) with the Xbox's own headers (Common, Data, Format,
   Size), which the game reads and writes itself.

   Resources hold PC pointers in Data. Formats, mip chains and the layout of surfaces within textures
   are the decompilation's PixelJar (src/XDK/D3D/pixeljar.cpp, built as it is), so every size and
   offset is the Xbox's.

   There is no drawing yet: Clear fills the render target in memory and Swap shows the back buffer in
   the window, so start-up, loading and the screens' clear colours can be followed. */
#include <xtl.h>
#include <stdio.h>
#include <string.h>
#include <malloc.h>
#include "port_log.h"
#include "host.h"

extern "C" __declspec(dllimport) UINT WINAPI timeBeginPeriod(UINT);

/* ---- the decompilation's PixelJar and what it takes from the library ---- */
struct _D3DLOCKED_RECT;
struct _D3DLOCKED_BOX;
struct _D3DSURFACE_DESC;
struct _D3DBOX;
enum _D3DFORMAT : int;
enum _D3DCUBEMAP_FACES : int;
namespace D3D {
namespace PixelJar {
DWORD __stdcall EncodeFormat(DWORD Width, DWORD Height, DWORD Depth, DWORD Levels, _D3DFORMAT Format, DWORD Pitch,
                             bool isCubeMap, bool isVolume, DWORD *pFormat, DWORD *pSize);
void __stdcall Get2DSurfaceDesc(D3DPixelContainer *p, UINT Level, _D3DSURFACE_DESC *pDesc);
void __stdcall Lock2DSurface(D3DPixelContainer *p, _D3DCUBEMAP_FACES Face, UINT Level, _D3DLOCKED_RECT *pLocked, const tagRECT *pRect, DWORD Flags);
void __stdcall Lock3DSurface(D3DPixelContainer *p, UINT Level, _D3DLOCKED_BOX *pLocked, const _D3DBOX *pBox, DWORD Flags);
void __stdcall FindSurfaceWithinTexture(D3DPixelContainer *p, _D3DCUBEMAP_FACES Face, UINT Level, BYTE **ppbData,
                                        DWORD *pRowPitch, DWORD *pSlicePitch, DWORD *pFormat, DWORD *pSize);
}

// The data of a resource: PC pointers here
BYTE *__stdcall GetDataFromResource(D3DResource *pResource) { return (BYTE *)pResource->Data; }
// Waiting for the GPU to be done with a resource: nothing to wait for yet
void __stdcall BlockOnResource(D3DResource *pResource) { (void)pResource; }

#define FMT_SWIZZLED 0x01
#define FMT_LINEAR 0x02
#define FMT_4BPP 0x04
#define FMT_8BPP 0x08
#define FMT_16BPP 0x10
#define FMT_32BPP 0x20
#define FMT_DEPTHBUFFER 0x40
#define FMT_RENDERTARGET 0x80
// The pixel format table and the tile pitches (src/XDK/D3D/d3dbase.cpp)
extern const BYTE g_TextureFormat[] = {
	FMT_8BPP | FMT_SWIZZLED, FMT_8BPP | FMT_SWIZZLED, FMT_16BPP | FMT_SWIZZLED, FMT_16BPP | FMT_RENDERTARGET | FMT_SWIZZLED,
	FMT_16BPP | FMT_SWIZZLED, FMT_16BPP | FMT_RENDERTARGET | FMT_SWIZZLED, FMT_32BPP | FMT_RENDERTARGET | FMT_SWIZZLED,
	FMT_32BPP | FMT_RENDERTARGET | FMT_SWIZZLED, 0, 0, 0, FMT_8BPP | FMT_SWIZZLED, FMT_4BPP, 0, FMT_8BPP, FMT_8BPP,
	FMT_16BPP | FMT_LINEAR, FMT_16BPP | FMT_RENDERTARGET | FMT_LINEAR, FMT_32BPP | FMT_RENDERTARGET | FMT_LINEAR,
	FMT_8BPP | FMT_RENDERTARGET | FMT_LINEAR, 0, 0, FMT_16BPP | FMT_LINEAR, FMT_16BPP | FMT_RENDERTARGET | FMT_LINEAR, 0,
	FMT_8BPP | FMT_SWIZZLED, FMT_16BPP | FMT_SWIZZLED, FMT_8BPP | FMT_LINEAR, FMT_16BPP | FMT_RENDERTARGET | FMT_LINEAR,
	FMT_16BPP | FMT_LINEAR, FMT_32BPP | FMT_RENDERTARGET | FMT_LINEAR, FMT_8BPP | FMT_LINEAR, FMT_16BPP | FMT_LINEAR,
	0, 0, 0, FMT_16BPP, FMT_16BPP, 0, FMT_16BPP | FMT_SWIZZLED, FMT_16BPP | FMT_SWIZZLED, FMT_16BPP | FMT_SWIZZLED,
	FMT_32BPP | FMT_DEPTHBUFFER | FMT_SWIZZLED, FMT_32BPP | FMT_DEPTHBUFFER | FMT_SWIZZLED,
	FMT_16BPP | FMT_DEPTHBUFFER | FMT_SWIZZLED, FMT_16BPP | FMT_DEPTHBUFFER | FMT_SWIZZLED,
	FMT_32BPP | FMT_DEPTHBUFFER | FMT_LINEAR, FMT_32BPP | FMT_DEPTHBUFFER | FMT_LINEAR,
	FMT_16BPP | FMT_DEPTHBUFFER | FMT_LINEAR, FMT_16BPP | FMT_DEPTHBUFFER | FMT_LINEAR,
	FMT_16BPP | FMT_SWIZZLED, FMT_32BPP | FMT_SWIZZLED, 0, FMT_16BPP | FMT_LINEAR, 0, FMT_16BPP | FMT_LINEAR,
	FMT_16BPP | FMT_SWIZZLED, FMT_16BPP | FMT_SWIZZLED, FMT_32BPP | FMT_SWIZZLED, FMT_32BPP | FMT_SWIZZLED,
	FMT_32BPP | FMT_SWIZZLED, FMT_16BPP | FMT_LINEAR, FMT_16BPP | FMT_LINEAR, FMT_32BPP | FMT_LINEAR,
	FMT_32BPP | FMT_LINEAR, FMT_32BPP | FMT_LINEAR,
};
extern const DWORD g_TilePitches[] = {
	0x0200, 0x0300, 0x0400, 0x0500, 0x0600, 0x0700, 0x0800, 0x0A00, 0x0C00, 0x0E00, 0x1000, 0x1400, 0x1800,
	0x1C00, 0x2000, 0x2800, 0x3000, 0x3800, 0x4000, 0x5000, 0x6000, 0x7000, 0x8000, 0xA000, 0xC000, 0xE000,
};
class CDevice;
}

// The device as PixelJar reads it: the multisample type at 0x205C and the frame buffers at 0x207C
static __declspec(align(16)) BYTE g_deviceView[0x2100];
namespace D3D8 { D3D::CDevice *D3D_g_pDevice = (D3D::CDevice *)g_deviceView; }

#define COMMON_REFCOUNT_MASK   0x0000FFFF
#define COMMON_TYPE_MASK       0x00070000
#define COMMON_TYPE_VB         0x00000000
#define COMMON_TYPE_IB         0x00010000
#define COMMON_TYPE_PUSHBUFFER 0x00020000
#define COMMON_TYPE_PALETTE    0x00030000
#define COMMON_TYPE_TEXTURE    0x00040000
#define COMMON_TYPE_SURFACE    0x00050000
#define COMMON_TYPE_FIXUP      0x00060000
#define COMMON_INTREF_MASK     0x00780000
#define COMMON_D3DCREATED      0x01000000
#define SURFACE_OWNSMEMORY     0x80000000

static void *AllocData(DWORD size, DWORD align) {
	void *p = _aligned_malloc(size ? size : 1, align < 16 ? 16 : align);
	if (p) memset(p, 0, size);
	return p;
}
static void FreeData(void *p) { if (p) _aligned_free(p); }

static DWORD BytesPerPixel(DWORD fmt) {
	BYTE f = fmt < sizeof D3D::g_TextureFormat ? D3D::g_TextureFormat[fmt] : 0;
	return (f & FMT_32BPP) ? 4 : (f & FMT_16BPP) ? 2 : 1;
}

/* ---- resources ---- */
extern "C" {

ULONG WINAPI D3DResource_AddRef(D3DResource *r) {
	r->Common++;
	return r->Common & COMMON_REFCOUNT_MASK;
}

static void Destroy(D3DResource *r) {
	if (!(r->Common & COMMON_D3DCREATED)) return;   // the game's own header and memory
	DWORD type = r->Common & COMMON_TYPE_MASK;
	if (type == COMMON_TYPE_SURFACE) {
		D3DSurface *s = (D3DSurface *)r;
		if (s->Parent) D3DResource_Release(s->Parent);
		else if (r->Common & SURFACE_OWNSMEMORY) FreeData((void *)r->Data);
	} else {
		FreeData((void *)r->Data);
	}
	free(r);
}

ULONG WINAPI D3DResource_Release(D3DResource *r) {
	if ((r->Common & COMMON_REFCOUNT_MASK) == 0) return 0;
	r->Common--;
	ULONG n = r->Common & COMMON_REFCOUNT_MASK;
	if (n == 0 && !(r->Common & COMMON_INTREF_MASK)) Destroy(r);
	return n;
}

D3DRESOURCETYPE WINAPI D3DResource_GetType(D3DResource *r) {
	switch (r->Common & COMMON_TYPE_MASK) {
	case COMMON_TYPE_VB: return D3DRTYPE_VERTEXBUFFER;
	case COMMON_TYPE_IB: return D3DRTYPE_INDEXBUFFER;
	case COMMON_TYPE_PUSHBUFFER: return D3DRTYPE_PUSHBUFFER;
	case COMMON_TYPE_PALETTE: return D3DRTYPE_PALETTE;
	case COMMON_TYPE_FIXUP: return D3DRTYPE_FIXUP;
	case COMMON_TYPE_TEXTURE: {
		DWORD f = ((D3DPixelContainer *)r)->Format;
		if (f & 4) return D3DRTYPE_CUBETEXTURE;
		if (((f >> 4) & 0xF) == 3) return D3DRTYPE_VOLUMETEXTURE;
		return D3DRTYPE_TEXTURE;
	}
	case COMMON_TYPE_SURFACE: {
		DWORD f = ((D3DPixelContainer *)r)->Format;
		return ((f >> 4) & 0xF) == 3 ? D3DRTYPE_VOLUME : D3DRTYPE_SURFACE;
	}
	}
	return D3DRTYPE_NONE;
}

BOOL WINAPI D3DResource_IsBusy(D3DResource *r) { (void)r; return FALSE; }

// The game's resources (headers in its files): Data is an offset from the memory it loaded them to
VOID WINAPI D3DResource_Register(D3DResource *r, void *base) {
	r->Data = (DWORD)(size_t)((BYTE *)base + r->Data);
}

static HRESULT NewTexture(DWORD w, DWORD h, DWORD d, DWORD levels, DWORD usage, D3DFORMAT fmt, bool cube, bool volume, D3DBaseTexture **pp) {
	DWORD format, size;
	DWORD bytes = D3D::PixelJar::EncodeFormat(w, h, d, levels, (_D3DFORMAT)fmt, 0, cube, volume, &format, &size);
	if (usage & D3DUSAGE_BORDERSOURCE_TEXTURE) format &= ~8u;
	D3DBaseTexture *t = (D3DBaseTexture *)calloc(1, sizeof(D3DBaseTexture));
	void *data = AllocData(bytes, 128);
	if (!t || !data) { free(t); FreeData(data); *pp = NULL; return E_OUTOFMEMORY; }
	t->Common = 1 | COMMON_TYPE_TEXTURE | COMMON_D3DCREATED;
	t->Data = (DWORD)(size_t)data;
	t->Format = format;
	t->Size = size;
	*pp = t;
	return S_OK;
}

HRESULT WINAPI D3DDevice_CreateTexture(UINT w, UINT h, UINT levels, DWORD usage, D3DFORMAT fmt, D3DPOOL pool, D3DTexture **pp) {
	(void)pool;
	return NewTexture(w, h, 1, levels, usage, fmt, false, false, (D3DBaseTexture **)pp);
}

HRESULT WINAPI D3DDevice_CreateVolumeTexture(UINT w, UINT h, UINT d, UINT levels, DWORD usage, D3DFORMAT fmt, D3DPOOL pool, D3DVolumeTexture **pp) {
	(void)pool;
	return NewTexture(w, h, d, levels, usage, fmt, false, true, (D3DBaseTexture **)pp);
}

static HRESULT NewSurface(UINT w, UINT h, D3DFORMAT fmt, D3DSurface **pp) {
	DWORD format, size;
	DWORD bytes = D3D::PixelJar::EncodeFormat(w, h, 1, 1, (_D3DFORMAT)fmt, 0, false, false, &format, &size);
	D3DSurface *s = (D3DSurface *)calloc(1, sizeof(D3DSurface));
	void *data = AllocData(bytes, 64);
	if (!s || !data) { free(s); FreeData(data); *pp = NULL; return E_OUTOFMEMORY; }
	s->Common = 1 | SURFACE_OWNSMEMORY | COMMON_TYPE_SURFACE | COMMON_D3DCREATED;
	s->Data = (DWORD)(size_t)data;
	s->Format = format;
	s->Size = size;
	s->Parent = NULL;
	*pp = s;
	return S_OK;
}

HRESULT WINAPI D3DDevice_CreateImageSurface(UINT w, UINT h, D3DFORMAT fmt, D3DSurface **pp) { return NewSurface(w, h, fmt, pp); }

HRESULT WINAPI D3DDevice_CreateVertexBuffer(UINT length, DWORD usage, DWORD fvf, DWORD pool, D3DVertexBuffer **pp) {
	(void)usage; (void)fvf; (void)pool;
	D3DVertexBuffer *b = (D3DVertexBuffer *)calloc(1, sizeof(D3DVertexBuffer));
	void *data = AllocData(length, 16);
	if (!b || !data) { free(b); FreeData(data); *pp = NULL; return E_OUTOFMEMORY; }
	b->Common = 1 | COMMON_TYPE_VB | COMMON_D3DCREATED;
	b->Data = (DWORD)(size_t)data;
	*pp = b;
	return S_OK;
}

HRESULT WINAPI D3DDevice_CreateIndexBuffer(UINT length, DWORD usage, DWORD format, DWORD pool, D3DIndexBuffer **pp) {
	(void)usage; (void)format; (void)pool;
	D3DIndexBuffer *b = (D3DIndexBuffer *)calloc(1, sizeof(D3DIndexBuffer));
	void *data = AllocData(length, 16);
	if (!b || !data) { free(b); FreeData(data); *pp = NULL; return E_OUTOFMEMORY; }
	b->Common = 1 | COMMON_TYPE_IB | COMMON_D3DCREATED;
	b->Data = (DWORD)(size_t)data;
	*pp = b;
	return S_OK;
}

void WINAPI D3DVertexBuffer_Lock(D3DVertexBuffer *b, UINT offset, UINT size, BYTE **pp, DWORD flags) {
	(void)size; (void)flags;
	*pp = (BYTE *)b->Data + offset;
}

void WINAPI D3DIndexBuffer_Lock(D3DIndexBuffer *b, UINT offset, UINT size, BYTE **pp, DWORD flags) {
	(void)size; (void)flags;
	*pp = (BYTE *)b->Data + offset;
}

void WINAPI D3DSurface_GetDesc(D3DSurface *s, D3DSURFACE_DESC *desc) {
	D3D::PixelJar::Get2DSurfaceDesc(s, 0, (_D3DSURFACE_DESC *)desc);
}

void WINAPI D3DSurface_LockRect(D3DSurface *s, D3DLOCKED_RECT *locked, const RECT *rect, DWORD flags) {
	D3D::PixelJar::Lock2DSurface(s, (_D3DCUBEMAP_FACES)0, 0, (_D3DLOCKED_RECT *)locked, rect, flags);
}

void WINAPI D3DTexture_GetLevelDesc(D3DTexture *t, UINT level, D3DSURFACE_DESC *desc) {
	D3D::PixelJar::Get2DSurfaceDesc(t, level, (_D3DSURFACE_DESC *)desc);
}

void WINAPI D3DTexture_LockRect(D3DTexture *t, UINT level, D3DLOCKED_RECT *locked, const RECT *rect, DWORD flags) {
	D3D::PixelJar::Lock2DSurface(t, (_D3DCUBEMAP_FACES)0, level, (_D3DLOCKED_RECT *)locked, rect, flags);
}

void WINAPI D3DVolumeTexture_LockBox(D3DVolumeTexture *t, UINT level, D3DLOCKED_BOX *locked, const D3DBOX *box, DWORD flags) {
	D3D::PixelJar::Lock3DSurface(t, level, (_D3DLOCKED_BOX *)locked, (const _D3DBOX *)box, flags);
}

HRESULT WINAPI D3DTexture_GetSurfaceLevel(D3DTexture *t, UINT level, D3DSurface **pp) {
	BYTE *data;
	DWORD rowPitch, slicePitch, format, size;
	D3D::PixelJar::FindSurfaceWithinTexture(t, (_D3DCUBEMAP_FACES)0, level, &data, &rowPitch, &slicePitch, &format, &size);
	D3DSurface *s = (D3DSurface *)calloc(1, sizeof(D3DSurface));
	if (!s) { *pp = NULL; return E_OUTOFMEMORY; }
	s->Common = 1 | COMMON_TYPE_SURFACE | COMMON_D3DCREATED;
	s->Data = (DWORD)(size_t)data;
	s->Format = format;
	s->Size = size;
	s->Parent = t;
	D3DResource_AddRef(t);
	*pp = s;
	return S_OK;
}

void *WINAPI D3D_AllocContiguousMemory(SIZE_T size, DWORD alignment) { return AllocData((DWORD)size, alignment); }
void WINAPI D3D_FreeContiguousMemory(void *p) { FreeData(p); }

}

/* ---- the adapter ---- */
static const D3DCAPS8 g_caps = {
	D3DDEVTYPE_HAL, 0, 0x00020000, 0, 0, 0x80000003, 0, 0x007bbef0, 0x00000cf2, 0x00377101, 0xff, 0x1fff, 0x1fff, 0xff,
	0x00084208, 0x0007ec87, 0x1f030700, 0x1f030700, 0, 0x17, 0, 0x1f, 0x1000, 0x1000, 0, 0x2000, 0, 2,
	1.0e10f, -1.0e8f, -1.0e8f, 1.0e8f, 1.0e8f, 0, 0xff, 0x00080004, 0x00ffffff, 8, 4, 0xbb, 8, 0, 4, 0, 64.0f,
	0xffff, 0xffff, 16, 0xff, 0xffff0101, 0x60, 0xffff0101, 1.0f,
};

// The display modes: 640x480 in the three back buffer formats the game looks for
static const struct { UINT w, h; D3DFORMAT f; } g_modes[] = {
	{ 640, 480, D3DFMT_LIN_X8R8G8B8 }, { 640, 480, D3DFMT_LIN_R5G6B5 }, { 640, 480, D3DFMT_LIN_X1R5G5B5 },
};

extern "C" {

DWORD WINAPI Direct3DCreate8(DWORD unused) { (void)unused; return 1; }
UINT WINAPI Direct3D_GetAdapterModeCount(UINT adapter) { (void)adapter; return sizeof g_modes / sizeof g_modes[0]; }

HRESULT WINAPI Direct3D_EnumAdapterModes(UINT adapter, UINT mode, D3DDISPLAYMODE *out) {
	(void)adapter;
	if (mode >= sizeof g_modes / sizeof g_modes[0]) return D3DERR_INVALIDCALL;
	out->Width = g_modes[mode].w;
	out->Height = g_modes[mode].h;
	out->RefreshRate = 60;
	out->Flags = 0;
	out->Format = g_modes[mode].f;
	return S_OK;
}

HRESULT WINAPI Direct3D_GetDeviceCaps(UINT adapter, DWORD type, D3DCAPS8 *caps) { (void)adapter; (void)type; *caps = g_caps; return S_OK; }
void WINAPI D3DDevice_GetDeviceCaps(D3DCAPS8 *caps) { *caps = g_caps; }

HRESULT WINAPI Direct3D_CheckDeviceFormat(UINT a, DWORD t, DWORD adapterFormat, DWORD usage, DWORD rtype, DWORD format) {
	(void)a; (void)t; (void)adapterFormat; (void)rtype;
	if (format >= sizeof D3D::g_TextureFormat || !D3D::g_TextureFormat[format]) return D3DERR_NOTAVAILABLE;
	if ((usage & D3DUSAGE_DEPTHSTENCIL) && !(D3D::g_TextureFormat[format] & FMT_DEPTHBUFFER)) return D3DERR_NOTAVAILABLE;
	if ((usage & D3DUSAGE_RENDERTARGET) && !(D3D::g_TextureFormat[format] & FMT_RENDERTARGET)) return D3DERR_NOTAVAILABLE;
	return S_OK;
}

HRESULT WINAPI Direct3D_CheckDepthStencilMatch(UINT a, DWORD t, DWORD af, DWORD rt, DWORD ds) {
	(void)a; (void)t; (void)af; (void)rt; (void)ds;
	return S_OK;
}

void WINAPI Direct3D_SetPushBufferSize(DWORD size, DWORD kickoff) { (void)size; (void)kickoff; }

}

/* ---- the window ---- */
static HWND g_window;
static D3DSurface *g_frame[3];   // [0] the front buffer, [1...] the back buffers
static UINT g_frameCount;
static D3DSurface *g_depth;
static D3DSurface *g_renderTarget, *g_zTarget;
static D3DVIEWPORT8 g_viewport;
static D3DGAMMARAMP g_gamma;
static D3DPRESENT_PARAMETERS g_pp;
static volatile LONG g_swapCount;
static LONG g_deviceRefs;
extern "C" long host_swap_count(void) { return g_swapCount; }

static LRESULT CALLBACK WindowProc(HWND w, UINT msg, WPARAM wp, LPARAM lp) {
	switch (msg) {
	case WM_CLOSE:
		port_log("window closed\n");
		ExitProcess(0);
	case WM_ERASEBKGND:
		return 1;
	}
	return DefWindowProcA(w, msg, wp, lp);
}

static void CreateGameWindow(UINT w, UINT h) {
	WNDCLASSA wc;
	memset(&wc, 0, sizeof wc);
	wc.style = CS_HREDRAW | CS_VREDRAW;
	wc.lpfnWndProc = WindowProc;
	wc.hInstance = GetModuleHandleA(NULL);
	wc.hCursor = LoadCursorA(NULL, (LPCSTR)IDC_ARROW);
	wc.hbrBackground = (HBRUSH)GetStockObject(BLACK_BRUSH);
	wc.lpszClassName = "JSRFPort";
	RegisterClassA(&wc);
	RECT r = { 0, 0, (LONG)w * 2, (LONG)h * 2 };
	AdjustWindowRect(&r, WS_OVERLAPPEDWINDOW, FALSE);
	g_window = CreateWindowA("JSRFPort", "Jet Set Radio Future (native port)", WS_OVERLAPPEDWINDOW | WS_VISIBLE,
	                         CW_USEDEFAULT, CW_USEDEFAULT, r.right - r.left, r.bottom - r.top, NULL, NULL, wc.hInstance, NULL);
}

extern "C" void host_pump_messages(void) {
	MSG m;
	while (PeekMessageA(&m, NULL, 0, 0, PM_REMOVE)) {
		TranslateMessage(&m);
		DispatchMessageA(&m);
	}
}

static DWORD SurfaceFormat(D3DSurface *s) { return (s->Format >> 8) & 0xFF; }
static void SurfaceSize(D3DSurface *s, UINT *w, UINT *h, UINT *pitch) {
	D3DSURFACE_DESC d;
	D3DSurface_GetDesc(s, &d);
	*w = d.Width; *h = d.Height;
	*pitch = (((s->Size >> 24) & 0xFF) + 1) * 64;
}

// The back buffer to the window, scaled to it with the picture's 4:3 kept
static void Present(D3DSurface *s) {
	if (!g_window || !s) return;
	UINT w, h, pitch;
	SurfaceSize(s, &w, &h, &pitch);
	DWORD fmt = SurfaceFormat(s);
	UINT bpp = BytesPerPixel(fmt);
	struct { BITMAPINFOHEADER h; DWORD masks[3]; } bi;
	memset(&bi, 0, sizeof bi);
	bi.h.biSize = sizeof bi.h;
	bi.h.biWidth = pitch / bpp;
	bi.h.biHeight = -(LONG)h;
	bi.h.biPlanes = 1;
	bi.h.biBitCount = (WORD)(bpp * 8);
	bi.h.biCompression = BI_RGB;
	if (fmt == D3DFMT_LIN_R5G6B5 || fmt == D3DFMT_R5G6B5) {
		bi.h.biCompression = BI_BITFIELDS;
		bi.masks[0] = 0xF800; bi.masks[1] = 0x07E0; bi.masks[2] = 0x001F;
	}
	RECT c;
	GetClientRect(g_window, &c);
	int cw = c.right, ch = c.bottom, dw = cw, dh = ch;
	if (cw * 3 > ch * 4) dw = ch * 4 / 3; else dh = cw * 3 / 4;
	HDC dc = GetDC(g_window);
	SetStretchBltMode(dc, COLORONCOLOR);
	StretchDIBits(dc, (cw - dw) / 2, (ch - dh) / 2, dw, dh, 0, 0, w, h, (void *)s->Data, (BITMAPINFO *)&bi, DIB_RGB_COLORS, SRCCOPY);
	ReleaseDC(g_window, dc);
}

/* ---- the vertical blank: 59.94 Hz from the performance counter ---- */
static LARGE_INTEGER g_freq, g_start;
static D3DVBLANKCALLBACK volatile g_vblankCallback;
static volatile LONG g_vblankCount;

static double FramesSinceStart(void) {
	LARGE_INTEGER now;
	QueryPerformanceCounter(&now);
	return (double)(now.QuadPart - g_start.QuadPart) / (double)g_freq.QuadPart * (60000.0 / 1001.0);
}

static void WaitUntilFrame(double target) {
	for (;;) {
		double now = FramesSinceStart();
		if (now >= target) return;
		double ms = (target - now) * (1001.0 / 60.0);
		if (ms > 2.0) Sleep((DWORD)(ms - 1.5)); else SwitchToThread();
	}
}

static DWORD WINAPI VBlankThread(void *arg) {
	(void)arg;
	SetThreadPriority(GetCurrentThread(), THREAD_PRIORITY_TIME_CRITICAL);
	double next = 1.0;
	for (;;) {
		WaitUntilFrame(next);
		next += 1.0;
		LONG n = InterlockedIncrement(&g_vblankCount);
		D3DVBLANKCALLBACK cb = g_vblankCallback;
		if (cb) {
			D3DVBLANKDATA d = { (DWORD)n, (DWORD)g_swapCount, 0 };
			cb(&d);
		}
	}
	return 0;
}

static void StartVBlank(void) {
	static int started;
	if (started) return;
	started = 1;
	timeBeginPeriod(1);
	QueryPerformanceFrequency(&g_freq);
	QueryPerformanceCounter(&g_start);
	CreateThread(NULL, 0, VBlankThread, NULL, 0, NULL);
}

/* ---- the device ---- */
extern "C" {

HRESULT WINAPI Direct3D_CreateDevice(UINT adapter, DWORD type, void *window, DWORD flags, D3DPRESENT_PARAMETERS *pp, D3DDevice **out) {
	(void)adapter; (void)type; (void)window; (void)flags;
	g_pp = *pp;
	UINT w = pp->BackBufferWidth ? pp->BackBufferWidth : 640, h = pp->BackBufferHeight ? pp->BackBufferHeight : 480;
	D3DFORMAT fmt = pp->BackBufferFormat ? pp->BackBufferFormat : D3DFMT_LIN_X8R8G8B8;
	port_log("device: %ux%u, format %02x, %u back buffer(s), depth format %02x, interval %08lx\n", w, h, (unsigned)fmt,
	         pp->BackBufferCount, (unsigned)pp->AutoDepthStencilFormat, (unsigned long)pp->FullScreen_PresentationInterval);
	g_frameCount = 1 + (pp->BackBufferCount ? pp->BackBufferCount : 1);
	if (g_frameCount > 3) g_frameCount = 3;
	for (UINT i = 0; i < g_frameCount; i++)
		if (NewSurface(w, h, fmt, &g_frame[i]) != S_OK) return E_OUTOFMEMORY;
	if (pp->EnableAutoDepthStencil && NewSurface(w, h, pp->AutoDepthStencilFormat, &g_depth) != S_OK) return E_OUTOFMEMORY;
	g_renderTarget = g_frame[1]; D3DResource_AddRef(g_renderTarget);
	g_zTarget = g_depth; if (g_zTarget) D3DResource_AddRef(g_zTarget);
	*(DWORD *)(g_deviceView + 0x205C) = pp->MultiSampleType;
	for (UINT i = 0; i < 3; i++) *(D3DSurface **)(g_deviceView + 0x207C + 4 * i) = g_frame[i < g_frameCount ? i : 0];
	g_viewport.X = 0; g_viewport.Y = 0; g_viewport.Width = w; g_viewport.Height = h; g_viewport.MinZ = 0; g_viewport.MaxZ = 1;
	for (int i = 0; i < 256; i++) g_gamma.red[i] = g_gamma.green[i] = g_gamma.blue[i] = (BYTE)i;
	CreateGameWindow(w, h);
	StartVBlank();
	g_deviceRefs = 1;
	*out = (D3DDevice *)g_deviceView;
	return S_OK;
}

HRESULT WINAPI D3DDevice_Reset(D3DPRESENT_PARAMETERS *pp) { g_pp = *pp; return S_OK; }
ULONG WINAPI D3DDevice_AddRef(void) { return (ULONG)InterlockedIncrement(&g_deviceRefs); }
ULONG WINAPI D3DDevice_Release(void) {
	LONG n = InterlockedDecrement(&g_deviceRefs);
	if (n <= 0) { g_deviceRefs = 0; return 0; }
	return (ULONG)n;
}
BOOL WINAPI D3DDevice_IsBusy(void) { return FALSE; }

void WINAPI D3DDevice_GetBackBuffer(INT index, DWORD type, D3DSurface **pp) {
	(void)type;
	D3DSurface *s = index < 0 ? g_frame[0] : g_frame[1 + ((UINT)index % (g_frameCount - 1))];
	if (s) D3DResource_AddRef(s);
	*pp = s;
}

HRESULT WINAPI D3DDevice_GetDepthStencilSurface(D3DSurface **pp) {
	*pp = g_zTarget;
	if (!g_zTarget) return D3DERR_NOTFOUND;
	D3DResource_AddRef(g_zTarget);
	return S_OK;
}

void WINAPI D3DDevice_SetRenderTarget(D3DSurface *rt, D3DSurface *z) {
	if (rt) { D3DResource_AddRef(rt); if (g_renderTarget) D3DResource_Release(g_renderTarget); g_renderTarget = rt; }
	if (z) D3DResource_AddRef(z);
	if (g_zTarget) D3DResource_Release(g_zTarget);
	g_zTarget = z;
}

void WINAPI D3DDevice_SetViewport(const D3DVIEWPORT8 *vp) { g_viewport = *vp; }

static void FillRect32(BYTE *base, UINT pitch, LONG x1, LONG y1, LONG x2, LONG y2, DWORD v) {
	for (LONG y = y1; y < y2; y++) {
		DWORD *row = (DWORD *)(base + y * pitch);
		for (LONG x = x1; x < x2; x++) row[x] = v;
	}
}
static void FillRect16(BYTE *base, UINT pitch, LONG x1, LONG y1, LONG x2, LONG y2, WORD v) {
	for (LONG y = y1; y < y2; y++) {
		WORD *row = (WORD *)(base + y * pitch);
		for (LONG x = x1; x < x2; x++) row[x] = v;
	}
}

static void ClearSurface(D3DSurface *s, const D3DRECT *r, DWORD value32, WORD value16) {
	UINT w, h, pitch;
	SurfaceSize(s, &w, &h, &pitch);
	LONG x1 = r->x1 < 0 ? 0 : r->x1, y1 = r->y1 < 0 ? 0 : r->y1;
	LONG x2 = r->x2 > (LONG)w ? (LONG)w : r->x2, y2 = r->y2 > (LONG)h ? (LONG)h : r->y2;
	if (x1 >= x2 || y1 >= y2) return;
	if (BytesPerPixel(SurfaceFormat(s)) == 4) FillRect32((BYTE *)s->Data, pitch, x1, y1, x2, y2, value32);
	else if (BytesPerPixel(SurfaceFormat(s)) == 2) FillRect16((BYTE *)s->Data, pitch, x1, y1, x2, y2, value16);
}

void WINAPI D3DDevice_Clear(DWORD count, const D3DRECT *rects, DWORD flags, D3DCOLOR color, float z, DWORD stencil) {
	D3DRECT whole = { (LONG)g_viewport.X, (LONG)g_viewport.Y, (LONG)(g_viewport.X + g_viewport.Width), (LONG)(g_viewport.Y + g_viewport.Height) };
	if (count == 0 || !rects) { count = 1; rects = &whole; }
	for (DWORD i = 0; i < count; i++) {
		if ((flags & D3DCLEAR_TARGET) && g_renderTarget) {
			WORD c16;
			DWORD fmt = SurfaceFormat(g_renderTarget);
			if (fmt == D3DFMT_LIN_R5G6B5 || fmt == D3DFMT_R5G6B5)
				c16 = (WORD)(((color >> 8) & 0xF800) | ((color >> 5) & 0x07E0) | ((color >> 3) & 0x001F));
			else
				c16 = (WORD)(((color >> 9) & 0x7C00) | ((color >> 6) & 0x03E0) | ((color >> 3) & 0x001F));
			ClearSurface(g_renderTarget, &rects[i], color, c16);
		}
		if ((flags & (D3DCLEAR_ZBUFFER | D3DCLEAR_STENCIL)) && g_zTarget) {
			DWORD d32 = ((DWORD)(z * 16777215.0f) << 8) | (stencil & 0xFF);
			WORD d16 = (WORD)(z * 65535.0f);
			ClearSurface(g_zTarget, &rects[i], d32, d16);
		}
	}
}

DWORD WINAPI D3DDevice_Swap(DWORD flags) {
	if (!(flags & D3DSWAP_FINISH)) {
		// The presentation interval: one waits for the next vertical blank, as the Xbox did
		if (g_pp.FullScreen_PresentationInterval == 1 || g_pp.FullScreen_PresentationInterval == 0) {
			double now = FramesSinceStart();
			WaitUntilFrame((double)(LONG)(now + 1.0));
		}
		Present(g_renderTarget ? g_renderTarget : g_frame[1]);
		InterlockedIncrement(&g_swapCount);
	}
	host_pump_messages();
	return (DWORD)g_swapCount;
}

void WINAPI D3DDevice_Present(const RECT *a, const RECT *b, void *c, void *d) { (void)a; (void)b; (void)c; (void)d; D3DDevice_Swap(0); }

void WINAPI D3DDevice_BlockUntilVerticalBlank(void) {
	StartVBlank();
	LONG n = g_vblankCount;
	while (g_vblankCount == n) Sleep(1);
	host_pump_messages();
}

void WINAPI D3DDevice_SetVerticalBlankCallback(D3DVBLANKCALLBACK cb) { StartVBlank(); g_vblankCallback = cb; }

// The beam: in the blank for the last 45 of the 525 lines of a frame
void WINAPI D3DDevice_GetRasterStatus(D3DRASTER_STATUS *st) {
	StartVBlank();
	double f = FramesSinceStart();
	UINT line = (UINT)((f - (double)(LONG)f) * 525.0);
	st->ScanLine = line;
	st->InVBlank = line >= 480;
	static int pumps;
	if ((++pumps & 255) == 0) host_pump_messages();
}

void WINAPI D3DDevice_SetGammaRamp(DWORD flags, const D3DGAMMARAMP *ramp) { (void)flags; g_gamma = *ramp; }
void WINAPI D3DDevice_GetGammaRamp(D3DGAMMARAMP *ramp) { *ramp = g_gamma; }

}
