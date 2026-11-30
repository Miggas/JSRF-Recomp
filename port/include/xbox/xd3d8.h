/* port/include/xbox/xd3d8.h -- Direct3D 8 as the Xbox titles see it: the types, the Xbox numbering of
   the enums, the flat D3DDevice_* functions and the state arrays that the game writes into directly.
   Written for the native port; the layouts follow the decompilation's library (src/XDK/D3D). */
#ifndef PORT_XD3D8_H
#define PORT_XD3D8_H

#ifndef D3DFASTCALL
#define D3DFASTCALL __fastcall
#endif
#ifndef D3DINLINE
#define D3DINLINE static __inline
#endif

typedef DWORD D3DCOLOR;
#define D3DCOLOR_ARGB(a,r,g,b) ((D3DCOLOR)((((a)&0xff)<<24)|(((r)&0xff)<<16)|(((g)&0xff)<<8)|((b)&0xff)))
#define D3DCOLOR_RGBA(r,g,b,a) D3DCOLOR_ARGB(a,r,g,b)
#define D3DCOLOR_XRGB(r,g,b)   D3DCOLOR_ARGB(0xff,r,g,b)

#ifndef D3DVECTOR_DEFINED
typedef struct D3DVECTOR { float x, y, z; } D3DVECTOR;
#define D3DVECTOR_DEFINED
#endif
typedef struct D3DCOLORVALUE { float r, g, b, a; } D3DCOLORVALUE;
#ifndef D3DRECT_DEFINED
typedef struct D3DRECT { LONG x1, y1, x2, y2; } D3DRECT;
#define D3DRECT_DEFINED
#endif
#ifndef D3DMATRIX_DEFINED
typedef struct D3DMATRIX {
	union {
		struct {
			float _11, _12, _13, _14;
			float _21, _22, _23, _24;
			float _31, _32, _33, _34;
			float _41, _42, _43, _44;
		};
		float m[4][4];
	};
} D3DMATRIX;
#define D3DMATRIX_DEFINED
#endif

typedef struct D3DVIEWPORT8 { DWORD X, Y, Width, Height; float MinZ, MaxZ; } D3DVIEWPORT8;
typedef struct D3DMATERIAL8 {
	D3DCOLORVALUE Diffuse, Ambient, Specular, Emissive;
	float Power;
} D3DMATERIAL8;

typedef enum D3DLIGHTTYPE {
	D3DLIGHT_POINT = 1, D3DLIGHT_SPOT = 2, D3DLIGHT_DIRECTIONAL = 3,
	D3DLIGHT_FORCE_DWORD = 0x7fffffff
} D3DLIGHTTYPE;
typedef struct D3DLIGHT8 {
	D3DLIGHTTYPE  Type;
	D3DCOLORVALUE Diffuse, Specular, Ambient;
	D3DVECTOR     Position, Direction;
	float Range, Falloff, Attenuation0, Attenuation1, Attenuation2, Theta, Phi;
} D3DLIGHT8;

typedef struct D3DGAMMARAMP { BYTE red[256], green[256], blue[256]; } D3DGAMMARAMP;
typedef struct D3DRASTER_STATUS { BOOL InVBlank; UINT ScanLine; } D3DRASTER_STATUS;
typedef struct D3DVBLANKDATA { DWORD VBlank; DWORD Swap; DWORD Flags; } D3DVBLANKDATA;
typedef void (__cdecl *D3DVBLANKCALLBACK)(D3DVBLANKDATA *pData);
typedef struct D3DSWAPDATA { DWORD Swap, SwapVBlank, MissedVBlanks, TimeUntilSwapVBlank, TimeBetweenSwapVBlanks; } D3DSWAPDATA;
typedef void (__cdecl *D3DSWAPCALLBACK)(D3DSWAPDATA *pData);

typedef struct D3DTILE {
	DWORD Flags; void *pMemory; DWORD Size; DWORD Pitch; DWORD ZStartTag; DWORD ZOffset;
} D3DTILE;
#define D3DTILE_FLAGS_ZBUFFER     0x00000001
#define D3DTILE_FLAGS_ZCOMPRESS   0x80000000
#define D3DTILE_FLAGS_Z32BITS     0x40000000
#define D3DTILE_FLAGS_Z16BITS     0x00000000

/* ---- enums, Xbox numbering ---- */
typedef enum D3DPOOL { D3DPOOL_DEFAULT = 0, D3DPOOL_MANAGED = 1, D3DPOOL_SYSTEMMEM = 2 } D3DPOOL;

typedef enum D3DFORMAT {
	D3DFMT_UNKNOWN = 0xFFFFFFFF,
	D3DFMT_A8R8G8B8 = 0x06, D3DFMT_X8R8G8B8 = 0x07, D3DFMT_R5G6B5 = 0x05, D3DFMT_R6G5B5 = 0x27,
	D3DFMT_X1R5G5B5 = 0x03, D3DFMT_A1R5G5B5 = 0x02, D3DFMT_A4R4G4B4 = 0x04, D3DFMT_A8 = 0x19,
	D3DFMT_A8B8G8R8 = 0x3A, D3DFMT_B8G8R8A8 = 0x3B, D3DFMT_R4G4B4A4 = 0x39, D3DFMT_R5G5B5A1 = 0x38,
	D3DFMT_R8G8B8A8 = 0x3C, D3DFMT_R8B8 = 0x29, D3DFMT_G8B8 = 0x28, D3DFMT_P8 = 0x0B,
	D3DFMT_L8 = 0x00, D3DFMT_A8L8 = 0x1A, D3DFMT_AL8 = 0x01, D3DFMT_L16 = 0x32,
	D3DFMT_V8U8 = 0x28, D3DFMT_L6V5U5 = 0x27, D3DFMT_X8L8V8U8 = 0x07, D3DFMT_Q8W8V8U8 = 0x3A,
	D3DFMT_V16U16 = 0x33,
	D3DFMT_D16_LOCKABLE = 0x2C, D3DFMT_D16 = 0x2C, D3DFMT_D24S8 = 0x2A, D3DFMT_F16 = 0x2D, D3DFMT_F24S8 = 0x2B,
	D3DFMT_YUY2 = 0x24, D3DFMT_UYVY = 0x25,
	D3DFMT_DXT1 = 0x0C, D3DFMT_DXT2 = 0x0E, D3DFMT_DXT3 = 0x0E, D3DFMT_DXT4 = 0x0F, D3DFMT_DXT5 = 0x0F,
	D3DFMT_LIN_A1R5G5B5 = 0x10, D3DFMT_LIN_A4R4G4B4 = 0x1D, D3DFMT_LIN_A8 = 0x1F, D3DFMT_LIN_A8B8G8R8 = 0x3F,
	D3DFMT_LIN_A8R8G8B8 = 0x12, D3DFMT_LIN_B8G8R8A8 = 0x40, D3DFMT_LIN_G8B8 = 0x17, D3DFMT_LIN_R4G4B4A4 = 0x3E,
	D3DFMT_LIN_R5G5B5A1 = 0x3D, D3DFMT_LIN_R5G6B5 = 0x11, D3DFMT_LIN_R6G5B5 = 0x37, D3DFMT_LIN_R8B8 = 0x16,
	D3DFMT_LIN_R8G8B8A8 = 0x41, D3DFMT_LIN_X1R5G5B5 = 0x1C, D3DFMT_LIN_X8R8G8B8 = 0x1E,
	D3DFMT_LIN_A8L8 = 0x20, D3DFMT_LIN_AL8 = 0x1B, D3DFMT_LIN_L16 = 0x35, D3DFMT_LIN_L8 = 0x13,
	D3DFMT_LIN_V16U16 = 0x36, D3DFMT_LIN_V8U8 = 0x17, D3DFMT_LIN_L6V5U5 = 0x37, D3DFMT_LIN_X8L8V8U8 = 0x1E,
	D3DFMT_LIN_Q8W8V8U8 = 0x12,
	D3DFMT_LIN_D24S8 = 0x2E, D3DFMT_LIN_F24S8 = 0x2F, D3DFMT_LIN_D16 = 0x30, D3DFMT_LIN_F16 = 0x31,
	D3DFMT_VERTEXDATA = 100, D3DFMT_INDEX16 = 101,
	D3DFMT_FORCE_DWORD = 0x7fffffff
} D3DFORMAT;

typedef enum D3DDEVTYPE { D3DDEVTYPE_HAL = 1, D3DDEVTYPE_REF = 2, D3DDEVTYPE_SW = 3, D3DDEVTYPE_FORCE_DWORD = 0x7fffffff } D3DDEVTYPE;
typedef enum D3DRESOURCETYPE {
	D3DRTYPE_NONE = 0, D3DRTYPE_SURFACE = 1, D3DRTYPE_VOLUME = 2, D3DRTYPE_TEXTURE = 3,
	D3DRTYPE_VOLUMETEXTURE = 4, D3DRTYPE_CUBETEXTURE = 5, D3DRTYPE_VERTEXBUFFER = 6,
	D3DRTYPE_INDEXBUFFER = 7, D3DRTYPE_PUSHBUFFER = 8, D3DRTYPE_PALETTE = 9, D3DRTYPE_FIXUP = 10,
	D3DRTYPE_FORCE_DWORD = 0x7fffffff
} D3DRESOURCETYPE;
typedef enum D3DPRIMITIVETYPE {
	D3DPT_POINTLIST = 1, D3DPT_LINELIST = 2, D3DPT_LINELOOP = 3, D3DPT_LINESTRIP = 4,
	D3DPT_TRIANGLELIST = 5, D3DPT_TRIANGLESTRIP = 6, D3DPT_TRIANGLEFAN = 7, D3DPT_QUADLIST = 8,
	D3DPT_QUADSTRIP = 9, D3DPT_POLYGON = 10, D3DPT_MAX = 11, D3DPT_INVALID = 0x7fffffff
} D3DPRIMITIVETYPE;
typedef enum D3DBACKBUFFER_TYPE { D3DBACKBUFFER_TYPE_MONO = 0, D3DBACKBUFFER_TYPE_LEFT = 1, D3DBACKBUFFER_TYPE_RIGHT = 2 } D3DBACKBUFFER_TYPE;
typedef enum D3DSWAPEFFECT { D3DSWAPEFFECT_DISCARD = 1, D3DSWAPEFFECT_FLIP = 2, D3DSWAPEFFECT_COPY = 3, D3DSWAPEFFECT_COPY_VSYNC = 4 } D3DSWAPEFFECT;
typedef enum D3DMULTISAMPLE_TYPE { D3DMULTISAMPLE_NONE = 0x0011 } D3DMULTISAMPLE_TYPE;
typedef enum D3DCMPFUNC {
	D3DCMP_NEVER = 0x200, D3DCMP_LESS = 0x201, D3DCMP_EQUAL = 0x202, D3DCMP_LESSEQUAL = 0x203,
	D3DCMP_GREATER = 0x204, D3DCMP_NOTEQUAL = 0x205, D3DCMP_GREATEREQUAL = 0x206, D3DCMP_ALWAYS = 0x207
} D3DCMPFUNC;
typedef enum D3DTRANSFORMSTATETYPE {
	D3DTS_VIEW = 0, D3DTS_PROJECTION = 1, D3DTS_TEXTURE0 = 2, D3DTS_TEXTURE1 = 3, D3DTS_TEXTURE2 = 4,
	D3DTS_TEXTURE3 = 5, D3DTS_WORLD = 6, D3DTS_WORLD1 = 7, D3DTS_WORLD2 = 8, D3DTS_WORLD3 = 9,
	D3DTS_MAX = 10, D3DTS_FORCE_DWORD = 0x7fffffff
} D3DTRANSFORMSTATETYPE;
#define D3DTS_WORLDMATRIX(i) ((D3DTRANSFORMSTATETYPE)(D3DTS_WORLD + (i)))

/* Texture stage states: the deferred ones first, then the ones that go straight to the GPU. */
typedef enum D3DTEXTURESTAGESTATETYPE {
	D3DTSS_ADDRESSU = 0, D3DTSS_ADDRESSV, D3DTSS_ADDRESSW, D3DTSS_MAGFILTER, D3DTSS_MINFILTER,
	D3DTSS_MIPFILTER, D3DTSS_MIPMAPLODBIAS, D3DTSS_MAXMIPLEVEL, D3DTSS_MAXANISOTROPY,
	D3DTSS_COLORKEYOP, D3DTSS_COLORSIGN, D3DTSS_ALPHAKILL, D3DTSS_COLOROP, D3DTSS_COLORARG0,
	D3DTSS_COLORARG1, D3DTSS_COLORARG2, D3DTSS_ALPHAOP, D3DTSS_ALPHAARG0, D3DTSS_ALPHAARG1,
	D3DTSS_ALPHAARG2, D3DTSS_RESULTARG, D3DTSS_TEXTURETRANSFORMFLAGS,
	D3DTSS_DEFERRED_MAX,
	D3DTSS_BUMPENVMAT00 = D3DTSS_DEFERRED_MAX, D3DTSS_BUMPENVMAT01, D3DTSS_BUMPENVMAT11, D3DTSS_BUMPENVMAT10,
	D3DTSS_BUMPENVLSCALE, D3DTSS_BUMPENVLOFFSET, D3DTSS_TEXCOORDINDEX, D3DTSS_BORDERCOLOR,
	D3DTSS_COLORKEYCOLOR, D3DTSS_UNSUPPORTED, D3DTSS_MAX,
	D3DTSS_FORCE_DWORD = 0x7fffffff
} D3DTEXTURESTAGESTATETYPE;

/* Render states: the game uses the raw indices into D3D__RenderState; the names are the XDK's order. */
typedef enum D3DRENDERSTATETYPE {
	D3DRS_PSALPHAINPUTS0 = 0, D3DRS_PSFINALCOMBINERINPUTSABCD = 8, D3DRS_PSFINALCOMBINERINPUTSEFG = 9,
	D3DRS_PSCONSTANT0_0 = 10, D3DRS_PSCONSTANT1_0 = 18, D3DRS_PSALPHAOUTPUTS0 = 26, D3DRS_PSRGBINPUTS0 = 34,
	D3DRS_PSCOMPAREMODE = 42, D3DRS_PSFINALCOMBINERCONSTANT0 = 43, D3DRS_PSFINALCOMBINERCONSTANT1 = 44,
	D3DRS_PSRGBOUTPUTS0 = 45, D3DRS_PSCOMBINERCOUNT = 53, D3DRS_PS_RESERVED = 54,
	D3DRS_PSDOTMAPPING = 55, D3DRS_PSINPUTTEXTURE = 56,
	D3DRS_ZFUNC = 57, D3DRS_ALPHAFUNC, D3DRS_ALPHABLENDENABLE, D3DRS_ALPHATESTENABLE, D3DRS_ALPHAREF,
	D3DRS_SRCBLEND, D3DRS_DESTBLEND, D3DRS_ZWRITEENABLE, D3DRS_DITHERENABLE, D3DRS_SHADEMODE,
	D3DRS_COLORWRITEENABLE, D3DRS_STENCILZFAIL, D3DRS_STENCILPASS, D3DRS_STENCILFUNC, D3DRS_STENCILREF,
	D3DRS_STENCILMASK, D3DRS_STENCILWRITEMASK, D3DRS_BLENDOP, D3DRS_BLENDCOLOR, D3DRS_SWATHWIDTH,
	D3DRS_POLYGONOFFSETZSLOPESCALE, D3DRS_POLYGONOFFSETZOFFSET, D3DRS_POINTOFFSETENABLE,
	D3DRS_WIREFRAMEOFFSETENABLE, D3DRS_SOLIDOFFSETENABLE,
	D3DRS_SIMPLE_MAX = 82,
	D3DRS_FORCE_DWORD = 0x7fffffff
} D3DRENDERSTATETYPE;

#define D3DCREATE_PUREDEVICE                0x00000010
#define D3DCREATE_SOFTWARE_VERTEXPROCESSING 0x00000020
#define D3DCREATE_HARDWARE_VERTEXPROCESSING 0x00000040
#define D3DCREATE_MIXED_VERTEXPROCESSING    0x00000080

#define D3DUSAGE_RENDERTARGET   0x00000001
#define D3DUSAGE_DEPTHSTENCIL   0x00000002
#define D3DUSAGE_WRITEONLY      0x00000008
#define D3DUSAGE_POINTS         0x00000040
#define D3DUSAGE_RTPATCHES      0x00000080
#define D3DUSAGE_NPATCHES       0x00000100
#define D3DUSAGE_PERSISTENTDIFFUSE  0x00000400
#define D3DUSAGE_PERSISTENTSPECULAR 0x00000800
#define D3DUSAGE_BORDERSOURCE_COLOR 0x00000000
#define D3DUSAGE_BORDERSOURCE_TEXTURE 0x00010000

#define D3DERR_NOTFOUND      ((HRESULT)0x88760866)
#define D3DERR_NOTAVAILABLE  ((HRESULT)0x8876086A)
#define D3DERR_INVALIDCALL   ((HRESULT)0x8876086C)
#define D3DERR_OUTOFVIDEOMEMORY ((HRESULT)0x8876017C)

#define D3DCLEAR_TARGET   0x000000f0
#define D3DCLEAR_ZBUFFER  0x00000001
#define D3DCLEAR_STENCIL  0x00000002

#define D3DLOCK_NOOVERWRITE 0x00000020
#define D3DLOCK_NOSYSLOCK   0x00000000
#define D3DLOCK_READONLY    0x00000000
#define D3DLOCK_TILED       0x00000040
#define D3DLOCK_DISCARD     0x00000000

#define D3DSWAP_DEFAULT       0x00000000
#define D3DSWAP_COPY          0x00000001
#define D3DSWAP_BYPASSCOPY    0x00000002
#define D3DSWAP_FINISH        0x00000004

#define D3DFVF_XYZ       0x002
#define D3DFVF_XYZRHW    0x004
#define D3DFVF_NORMAL    0x010
#define D3DFVF_DIFFUSE   0x040
#define D3DFVF_SPECULAR  0x080
#define D3DFVF_TEX0      0x000
#define D3DFVF_TEX1      0x100
#define D3DFVF_TEX2      0x200
#define D3DFVF_TEX3      0x300
#define D3DFVF_TEX4      0x400

#define D3DSCM_96CONSTANTS 0x00
#define D3DSCM_192CONSTANTS 0x01
#define D3DSCM_192CONSTANTSANDFIXEDPIPELINE 0x02
#define D3DSCM_NORESERVEDCONSTANTS 0x10

/* ---- resources: 0x0C bytes of header, 0x14 for pixel containers, 0x18 for a surface ---- */
struct D3DResource;
struct D3DBaseTexture;
struct D3DSurface;
#ifdef __cplusplus
extern "C" {
#endif
ULONG WINAPI D3DResource_AddRef(struct D3DResource *pResource);
ULONG WINAPI D3DResource_Release(struct D3DResource *pResource);
D3DRESOURCETYPE WINAPI D3DResource_GetType(struct D3DResource *pResource);
BOOL  WINAPI D3DResource_IsBusy(struct D3DResource *pResource);
VOID  WINAPI D3DResource_Register(struct D3DResource *pResource, void *pBase);
#ifdef __cplusplus
}
#endif

#ifdef __cplusplus
struct D3DResource {
	DWORD Common;
	DWORD Data;
	DWORD Lock;
	ULONG WINAPI AddRef() { return D3DResource_AddRef(this); }
	ULONG WINAPI Release() { return D3DResource_Release(this); }
	D3DRESOURCETYPE WINAPI GetType() { return D3DResource_GetType(this); }
	BOOL WINAPI IsBusy() { return D3DResource_IsBusy(this); }
	void WINAPI Register(void *pBase) { D3DResource_Register(this, pBase); }
};
struct D3DPixelContainer : D3DResource { DWORD Format; DWORD Size; };
struct D3DBaseTexture : D3DPixelContainer {};
struct D3DTexture : D3DBaseTexture {};
struct D3DVolumeTexture : D3DBaseTexture {};
struct D3DCubeTexture : D3DBaseTexture {};
struct D3DSurface : D3DPixelContainer { D3DBaseTexture *Parent; };
struct D3DVolume : D3DPixelContainer { D3DBaseTexture *Parent; };
struct D3DVertexBuffer : D3DResource {};
struct D3DIndexBuffer : D3DResource {};
struct D3DPalette : D3DResource {};
struct D3DPushBuffer : D3DResource { DWORD Size; DWORD AllocationSize; };
struct D3DFixup : D3DResource { DWORD Run; DWORD Next; DWORD Size; };
struct D3DDevice;
struct Direct3D;
#else
typedef struct D3DResource { DWORD Common, Data, Lock; } D3DResource;
typedef struct D3DPixelContainer { DWORD Common, Data, Lock, Format, Size; } D3DPixelContainer;
typedef D3DPixelContainer D3DBaseTexture, D3DTexture, D3DVolumeTexture, D3DCubeTexture;
typedef struct D3DSurface { DWORD Common, Data, Lock, Format, Size; D3DBaseTexture *Parent; } D3DSurface;
typedef D3DResource D3DVertexBuffer, D3DIndexBuffer, D3DPalette;
typedef struct D3DDevice D3DDevice;
typedef struct Direct3D Direct3D;
#endif

typedef struct D3DResource       IDirect3DResource8;
typedef struct D3DBaseTexture    IDirect3DBaseTexture8;
typedef struct D3DTexture        IDirect3DTexture8;
typedef struct D3DVolumeTexture  IDirect3DVolumeTexture8;
typedef struct D3DCubeTexture    IDirect3DCubeTexture8;
typedef struct D3DSurface        IDirect3DSurface8;
typedef struct D3DVertexBuffer   IDirect3DVertexBuffer8;
typedef struct D3DIndexBuffer    IDirect3DIndexBuffer8;
typedef struct D3DDevice         IDirect3DDevice8;
typedef struct Direct3D          IDirect3D8;
typedef struct D3DTexture       *LPDIRECT3DTEXTURE8;
typedef struct D3DSurface       *LPDIRECT3DSURFACE8;
typedef struct D3DVertexBuffer  *LPDIRECT3DVERTEXBUFFER8;
typedef struct D3DIndexBuffer   *LPDIRECT3DINDEXBUFFER8;
typedef struct D3DDevice        *LPDIRECT3DDEVICE8;
typedef struct Direct3D         *LPDIRECT3D8;

typedef struct D3DSURFACE_DESC {
	D3DFORMAT Format; D3DRESOURCETYPE Type; DWORD Usage; UINT Size;
	D3DMULTISAMPLE_TYPE MultiSampleType; UINT Width; UINT Height;
} D3DSURFACE_DESC;
typedef struct D3DVOLUME_DESC {
	D3DFORMAT Format; D3DRESOURCETYPE Type; DWORD Usage; UINT Size; UINT Width, Height, Depth;
} D3DVOLUME_DESC;
typedef struct D3DLOCKED_RECT { INT Pitch; void *pBits; } D3DLOCKED_RECT;
typedef struct D3DLOCKED_BOX { INT RowPitch; INT SlicePitch; void *pBits; } D3DLOCKED_BOX;
typedef struct D3DBOX { UINT Left, Top, Right, Bottom, Front, Back; } D3DBOX;
typedef struct D3DDISPLAYMODE { UINT Width, Height, RefreshRate; DWORD Flags; D3DFORMAT Format; } D3DDISPLAYMODE;
typedef struct D3DPRESENT_PARAMETERS {
	UINT BackBufferWidth, BackBufferHeight;
	D3DFORMAT BackBufferFormat;
	UINT BackBufferCount;
	DWORD MultiSampleType;   /* D3DMULTISAMPLE_TYPE */
	DWORD SwapEffect;        /* D3DSWAPEFFECT */
	HWND hDeviceWindow;
	BOOL Windowed;
	BOOL EnableAutoDepthStencil;
	D3DFORMAT AutoDepthStencilFormat;
	DWORD Flags;
	UINT FullScreen_RefreshRateInHz;
	UINT FullScreen_PresentationInterval;
	struct D3DSurface *BufferSurfaces[3];
	struct D3DSurface *DepthStencilSurface;
} D3DPRESENT_PARAMETERS;

typedef struct D3DCAPS8 {
	D3DDEVTYPE DeviceType; UINT AdapterOrdinal;
	DWORD Caps, Caps2, Caps3, PresentationIntervals, CursorCaps, DevCaps;
	DWORD PrimitiveMiscCaps, RasterCaps, ZCmpCaps, SrcBlendCaps, DestBlendCaps, AlphaCmpCaps, ShadeCaps;
	DWORD TextureCaps, TextureFilterCaps, CubeTextureFilterCaps, VolumeTextureFilterCaps;
	DWORD TextureAddressCaps, VolumeTextureAddressCaps, LineCaps;
	DWORD MaxTextureWidth, MaxTextureHeight, MaxVolumeExtent, MaxTextureRepeat, MaxTextureAspectRatio, MaxAnisotropy;
	float MaxVertexW, GuardBandLeft, GuardBandTop, GuardBandRight, GuardBandBottom, ExtentsAdjust;
	DWORD StencilCaps, FVFCaps, TextureOpCaps, MaxTextureBlendStages, MaxSimultaneousTextures;
	DWORD VertexProcessingCaps, MaxActiveLights, MaxUserClipPlanes, MaxVertexBlendMatrices, MaxVertexBlendMatrixIndex;
	float MaxPointSize;
	DWORD MaxPrimitiveCount, MaxVertexIndex, MaxStreams, MaxStreamStride, VertexShaderVersion, MaxVertexShaderConst;
	DWORD PixelShaderVersion;
	float MaxPixelShaderValue;
} D3DCAPS8;

typedef struct D3DPIXELSHADERDEF {
	DWORD PSAlphaInputs[8];
	DWORD PSFinalCombinerInputsABCD, PSFinalCombinerInputsEFG;
	DWORD PSConstant0[8], PSConstant1[8], PSAlphaOutputs[8], PSRGBInputs[8];
	DWORD PSCompareMode, PSFinalCombinerConstant0, PSFinalCombinerConstant1;
	DWORD PSRGBOutputs[8];
	DWORD PSCombinerCount, PSTextureModes, PSDotMapping, PSInputTexture, PSC0Mapping, PSC1Mapping;
	DWORD PSFinalCombinerConstants;
} D3DPIXELSHADERDEF;

/* vertex declaration tokens */
#define D3DVSD_TOKEN_NOP        0
#define D3DVSD_TOKEN_STREAM     1
#define D3DVSD_TOKEN_STREAMDATA 2
#define D3DVSD_TOKEN_TESSELLATOR 3
#define D3DVSD_TOKEN_CONSTMEM   4
#define D3DVSD_TOKEN_EXT        5
#define D3DVSD_TOKEN_END        7
#define D3DVSD_TOKENTYPESHIFT   29
#define D3DVSD_MAKETOKENTYPE(t) (((t) & 7) << D3DVSD_TOKENTYPESHIFT)
#define D3DVSD_STREAM(s)        (D3DVSD_MAKETOKENTYPE(D3DVSD_TOKEN_STREAM) | (s))
#define D3DVSD_REG(r, t)        (D3DVSD_MAKETOKENTYPE(D3DVSD_TOKEN_STREAMDATA) | ((t) << 16) | (r))
#define D3DVSD_SKIP(n)          (D3DVSD_MAKETOKENTYPE(D3DVSD_TOKEN_STREAMDATA) | 0x10000000 | ((n) << 16))
#define D3DVSD_END()            0xFFFFFFFF
#define D3DVSDT_FLOAT1 0x12
#define D3DVSDT_FLOAT2 0x22
#define D3DVSDT_FLOAT3 0x32
#define D3DVSDT_FLOAT4 0x42
#define D3DVSDT_D3DCOLOR 0x40
#define D3DVSDT_SHORT2 0x25
#define D3DVSDT_SHORT4 0x45
#define D3DVSDT_NORMSHORT1 0x11
#define D3DVSDT_NORMSHORT2 0x21
#define D3DVSDT_NORMSHORT3 0x31
#define D3DVSDT_NORMSHORT4 0x41
#define D3DVSDT_NORMPACKED3 0x16
#define D3DVSDT_SHORT1 0x15
#define D3DVSDT_SHORT3 0x35
#define D3DVSDT_PBYTE1 0x14
#define D3DVSDT_PBYTE2 0x24
#define D3DVSDT_PBYTE3 0x34
#define D3DVSDT_PBYTE4 0x44
#define D3DVSDT_FLOAT2H 0x72
#define D3DVSDT_NONE 0x02

/* ---- the API ---- */
#ifdef __cplusplus
extern "C" {
#endif

/* state the titles write straight into */
extern DWORD D3D__RenderState[146];   /* every state, D3DRS_MAX of them */
extern DWORD D3D__TextureState[4][32];
extern DWORD D3D__DirtyFlags;
extern WORD *D3D__IndexData;
extern const DWORD D3DSIMPLERENDERSTATEENCODE[82];
extern const DWORD D3DDIRTYFROMRENDERSTATE[36];
extern const DWORD D3DDIRTYFROMTEXTURESTATE[22];

DWORD   WINAPI Direct3DCreate8(DWORD Unused);
HRESULT WINAPI Direct3D_CheckDepthStencilMatch(UINT Adapter, DWORD DeviceType, DWORD AdapterFormat, DWORD RenderTargetFormat, DWORD DepthStencilFormat);
HRESULT WINAPI Direct3D_CheckDeviceFormat(UINT Adapter, DWORD DeviceType, DWORD AdapterFormat, DWORD Usage, DWORD RType, DWORD CheckFormat);
HRESULT WINAPI Direct3D_CreateDevice(UINT Adapter, DWORD DeviceType, void *pUnused, DWORD Flags, D3DPRESENT_PARAMETERS *pPresentationParams, struct D3DDevice **ppNewInterface);
HRESULT WINAPI Direct3D_EnumAdapterModes(UINT Adapter, UINT Mode, D3DDISPLAYMODE *pModeRet);
HRESULT WINAPI Direct3D_GetDeviceCaps(UINT Adapter, DWORD DeviceType, D3DCAPS8 *pCaps);
UINT    WINAPI Direct3D_GetAdapterModeCount(UINT Adapter);
void    WINAPI Direct3D_SetPushBufferSize(DWORD PushBufferSize, DWORD KickOffSize);

void *WINAPI D3D_AllocContiguousMemory(SIZE_T Size, DWORD Alignment);
void  WINAPI D3D_FreeContiguousMemory(void *pMemory);

ULONG   WINAPI D3DDevice_AddRef(void);
ULONG   WINAPI D3DDevice_Release(void);
HRESULT WINAPI D3DDevice_Reset(D3DPRESENT_PARAMETERS *pPresentationParams);
BOOL    WINAPI D3DDevice_IsBusy(void);
void    WINAPI D3DDevice_GetDeviceCaps(D3DCAPS8 *pCaps);
DWORD   WINAPI D3DDevice_Swap(DWORD Flags);
void    WINAPI D3DDevice_Present(const RECT *a, const RECT *b, void *c, void *d);
void    WINAPI D3DDevice_BlockUntilVerticalBlank(void);
void    WINAPI D3DDevice_SetVerticalBlankCallback(D3DVBLANKCALLBACK pCallback);
void    WINAPI D3DDevice_SetSwapCallback(D3DSWAPCALLBACK pCallback);
void    WINAPI D3DDevice_GetRasterStatus(D3DRASTER_STATUS *pRasterStatus);
void    WINAPI D3DDevice_SetGammaRamp(DWORD Flags, const D3DGAMMARAMP *pRamp);
void    WINAPI D3DDevice_GetGammaRamp(D3DGAMMARAMP *pRamp);
void    WINAPI D3DDevice_SetFlickerFilter(DWORD Filter);
void    WINAPI D3DDevice_SetSoftDisplayFilter(BOOL Enable);

HRESULT WINAPI D3DDevice_CreateTexture(UINT Width, UINT Height, UINT Levels, DWORD Usage, D3DFORMAT Format, D3DPOOL Pool, struct D3DTexture **ppTexture);
HRESULT WINAPI D3DDevice_CreateVolumeTexture(UINT Width, UINT Height, UINT Depth, UINT Levels, DWORD Usage, D3DFORMAT Format, D3DPOOL Pool, struct D3DVolumeTexture **ppVolumeTexture);
HRESULT WINAPI D3DDevice_CreateImageSurface(UINT Width, UINT Height, D3DFORMAT Format, struct D3DSurface **ppSurface);
HRESULT WINAPI D3DDevice_CreateVertexBuffer(UINT Length, DWORD Usage, DWORD FVF, DWORD Pool, struct D3DVertexBuffer **ppVertexBuffer);
HRESULT WINAPI D3DDevice_CreateIndexBuffer(UINT Length, DWORD Usage, DWORD Format, DWORD Pool, struct D3DIndexBuffer **ppIndexBuffer);
HRESULT WINAPI D3DDevice_CreateVertexShader(const DWORD *pDeclaration, const DWORD *pFunction, DWORD *pHandle, DWORD Usage);
HRESULT WINAPI D3DDevice_CreatePixelShader(const D3DPIXELSHADERDEF *pPSDef, DWORD *pHandle);
void    WINAPI D3DDevice_DeleteVertexShader(DWORD Handle);
void    WINAPI D3DDevice_DeletePixelShader(DWORD Handle);

void    WINAPI D3DDevice_GetBackBuffer(INT BackBuffer, DWORD Type, struct D3DSurface **ppBackBuffer);
HRESULT WINAPI D3DDevice_GetDepthStencilSurface(struct D3DSurface **ppZStencilSurface);
void    WINAPI D3DDevice_SetRenderTarget(struct D3DSurface *pRenderTarget, struct D3DSurface *pZBuffer);
void    WINAPI D3DDevice_CopyRects(struct D3DSurface *pSourceSurface, const RECT *pSourceRectsArray, UINT cRects, struct D3DSurface *pDestinationSurface, const POINT *pDestPointsArray);
void    WINAPI D3DDevice_Clear(DWORD Count, const D3DRECT *pRects, DWORD Flags, D3DCOLOR Color, float Z, DWORD Stencil);
void    WINAPI D3DDevice_SetTile(DWORD Index, const D3DTILE *pTile);
void    WINAPI D3DDevice_GetTile(DWORD Index, D3DTILE *pTile);

void    WINAPI D3DDevice_SetViewport(const D3DVIEWPORT8 *pViewport);
void    WINAPI D3DDevice_SetScissors(DWORD Count, BOOL Exclusive, const D3DRECT *pRects);
void    WINAPI D3DDevice_SetScreenSpaceOffset(float x, float y);
void    WINAPI D3DDevice_SetTransform(DWORD State, const D3DMATRIX *pMatrix);
void    WINAPI D3DDevice_GetTransform(DWORD State, D3DMATRIX *pMatrix);
void    WINAPI D3DDevice_SetMaterial(const D3DMATERIAL8 *pMaterial);
HRESULT WINAPI D3DDevice_SetLight(DWORD Index, const D3DLIGHT8 *pLight);
HRESULT WINAPI D3DDevice_LightEnable(DWORD Index, BOOL Enable);

void    WINAPI D3DDevice_SetTexture(DWORD Stage, struct D3DBaseTexture *pTexture);
void    WINAPI D3DDevice_GetTexture2(DWORD Stage, struct D3DBaseTexture **ppTexture);
void    WINAPI D3DDevice_SetStreamSource(UINT StreamNumber, struct D3DResource *pStreamData, UINT Stride);
void    WINAPI D3DDevice_SetIndices(struct D3DIndexBuffer *pIndexData, UINT BaseVertexIndex);
void    WINAPI D3DDevice_SetVertexShader(DWORD Handle);
void    WINAPI D3DDevice_LoadVertexShader(DWORD Handle, DWORD Address);
void    WINAPI D3DDevice_SelectVertexShader(DWORD Handle, DWORD Address);
void    WINAPI D3DDevice_SetVertexShaderConstant(INT Register, const void *pConstantData, DWORD ConstantCount);
void    WINAPI D3DDevice_SetShaderConstantMode(DWORD Mode);
void    WINAPI D3DDevice_SetPixelShader(DWORD Handle);
void    WINAPI D3DDevice_SetPixelShaderConstant(DWORD Register, const void *pConstantData, DWORD ConstantCount);

void    WINAPI D3DDevice_DrawVertices(DWORD PrimitiveType, UINT StartVertex, UINT VertexCount);
void    WINAPI D3DDevice_DrawIndexedVertices(DWORD PrimitiveType, UINT VertexCount, const WORD *pIndexData);
void    WINAPI D3DDevice_DrawVerticesUP(DWORD PrimitiveType, UINT VertexCount, const void *pVertexStreamZeroData, UINT VertexStreamZeroStride);
void    WINAPI D3DDevice_DrawIndexedVerticesUP(DWORD PrimitiveType, UINT VertexCount, const void *pIndexData, const void *pVertexStreamZeroData, UINT VertexStreamZeroStride);
void    WINAPI D3DDevice_Begin(DWORD PrimitiveType);
void    WINAPI D3DDevice_End(void);
void    WINAPI D3DDevice_SetVertexData2f(INT Register, FLOAT a, FLOAT b);
void    WINAPI D3DDevice_SetVertexData4f(INT Register, FLOAT a, FLOAT b, FLOAT c, FLOAT d);
void    WINAPI D3DDevice_SetVertexData4ub(INT Register, BYTE a, BYTE b, BYTE c, BYTE d);
void    WINAPI D3DDevice_SetVertexDataColor(INT Register, D3DCOLOR Color);

void    D3DFASTCALL D3DDevice_SetRenderState_Simple(DWORD Method, DWORD Value);
void    WINAPI D3DDevice_SetRenderStateNotInline(DWORD State, DWORD Value);
void    WINAPI D3DDevice_SetTextureStageStateNotInline(DWORD Stage, DWORD Type, DWORD Value);
void    WINAPI D3DDevice_SetRenderState_BackFillMode(DWORD Value);
void    WINAPI D3DDevice_SetRenderState_CullMode(DWORD Value);
void    WINAPI D3DDevice_SetRenderState_DoNotCullUncompressed(DWORD Value);
void    WINAPI D3DDevice_SetRenderState_Dxt1NoiseEnable(DWORD Value);
void    WINAPI D3DDevice_SetRenderState_EdgeAntiAlias(DWORD Value);
void    WINAPI D3DDevice_SetRenderState_FillMode(DWORD Value);
void    WINAPI D3DDevice_SetRenderState_FogColor(DWORD Value);
void    WINAPI D3DDevice_SetRenderState_FrontFace(DWORD Value);
void    WINAPI D3DDevice_SetRenderState_LineWidth(DWORD Value);
void    WINAPI D3DDevice_SetRenderState_LogicOp(DWORD Value);
void    WINAPI D3DDevice_SetRenderState_MultiSampleAntiAlias(DWORD Value);
void    WINAPI D3DDevice_SetRenderState_MultiSampleMask(DWORD Value);
void    WINAPI D3DDevice_SetRenderState_MultiSampleMode(DWORD Value);
void    WINAPI D3DDevice_SetRenderState_MultiSampleRenderTargetMode(DWORD Value);
void    WINAPI D3DDevice_SetRenderState_NormalizeNormals(DWORD Value);
void    WINAPI D3DDevice_SetRenderState_OcclusionCullEnable(DWORD Value);
void    WINAPI D3DDevice_SetRenderState_PSTextureModes(DWORD Value);
void    WINAPI D3DDevice_SetRenderState_RopZCmpAlwaysRead(DWORD Value);
void    WINAPI D3DDevice_SetRenderState_RopZRead(DWORD Value);
void    WINAPI D3DDevice_SetRenderState_ShadowFunc(DWORD Value);
void    WINAPI D3DDevice_SetRenderState_StencilCullEnable(DWORD Value);
void    WINAPI D3DDevice_SetRenderState_StencilEnable(DWORD Value);
void    WINAPI D3DDevice_SetRenderState_StencilFail(DWORD Value);
void    WINAPI D3DDevice_SetRenderState_TextureFactor(DWORD Value);
void    WINAPI D3DDevice_SetRenderState_TwoSidedLighting(DWORD Value);
void    WINAPI D3DDevice_SetRenderState_VertexBlend(DWORD Value);
void    WINAPI D3DDevice_SetRenderState_YuvEnable(DWORD Value);
void    WINAPI D3DDevice_SetRenderState_ZBias(DWORD Value);
void    WINAPI D3DDevice_SetRenderState_ZEnable(DWORD Value);
void    WINAPI D3DDevice_SetTextureState_BorderColor(DWORD Stage, DWORD Value);
void    WINAPI D3DDevice_SetTextureState_BumpEnv(DWORD Stage, DWORD Type, DWORD Value);
void    WINAPI D3DDevice_SetTextureState_ColorKeyColor(DWORD Stage, DWORD Value);
void    WINAPI D3DDevice_SetTextureState_TexCoordIndex(DWORD Stage, DWORD Value);

void    WINAPI D3DSurface_GetDesc(struct D3DSurface *pSurface, D3DSURFACE_DESC *pDesc);
void    WINAPI D3DSurface_LockRect(struct D3DSurface *pSurface, D3DLOCKED_RECT *pLockedRect, const RECT *pRect, DWORD Flags);
void    WINAPI D3DTexture_GetLevelDesc(struct D3DTexture *pTexture, UINT Level, D3DSURFACE_DESC *pDesc);
HRESULT WINAPI D3DTexture_GetSurfaceLevel(struct D3DTexture *pTexture, UINT Level, struct D3DSurface **ppSurfaceLevel);
void    WINAPI D3DTexture_LockRect(struct D3DTexture *pTexture, UINT Level, D3DLOCKED_RECT *pLockedRect, const RECT *pRect, DWORD Flags);
void    WINAPI D3DVolumeTexture_LockBox(struct D3DVolumeTexture *pTexture, UINT Level, D3DLOCKED_BOX *pLockedVolume, const D3DBOX *pBox, DWORD Flags);
void    WINAPI D3DVertexBuffer_Lock(struct D3DVertexBuffer *pVertexBuffer, UINT OffsetToLock, UINT SizeToLock, BYTE **ppbData, DWORD Flags);
void    WINAPI D3DIndexBuffer_Lock(struct D3DIndexBuffer *pIndexBuffer, UINT OffsetToLock, UINT SizeToLock, BYTE **ppbData, DWORD Flags);

#ifdef __cplusplus
}

/* The generic setter of the XDK is an inline switch; ours goes to one function. */
static __inline void D3DDevice_SetRenderState(DWORD State, DWORD Value) { D3DDevice_SetRenderStateNotInline(State, Value); }
static __inline void D3DDevice_SetTextureStageState(DWORD Stage, DWORD Type, DWORD Value) { D3DDevice_SetTextureStageStateNotInline(Stage, Type, Value); }

/* The static faces of d3d8.h */
struct Direct3D {
	static HRESULT WINAPI CheckDeviceFormat(UINT a, D3DDEVTYPE t, D3DFORMAT af, DWORD u, D3DRESOURCETYPE r, D3DFORMAT f)
		{ return Direct3D_CheckDeviceFormat(a, t, af, u, r, f); }
	static HRESULT WINAPI CheckDepthStencilMatch(UINT a, D3DDEVTYPE t, D3DFORMAT af, D3DFORMAT rf, D3DFORMAT df)
		{ return Direct3D_CheckDepthStencilMatch(a, t, af, rf, df); }
	static UINT WINAPI GetAdapterModeCount(UINT a) { return Direct3D_GetAdapterModeCount(a); }
	static HRESULT WINAPI EnumAdapterModes(UINT a, UINT m, D3DDISPLAYMODE *p) { return Direct3D_EnumAdapterModes(a, m, p); }
	static HRESULT WINAPI GetDeviceCaps(UINT a, D3DDEVTYPE t, D3DCAPS8 *p) { return Direct3D_GetDeviceCaps(a, t, p); }
	static HRESULT WINAPI CreateDevice(UINT a, D3DDEVTYPE t, void *w, DWORD f, D3DPRESENT_PARAMETERS *pp, D3DDevice **d)
		{ return Direct3D_CreateDevice(a, t, w, f, pp, d); }
};
struct D3DDevice {};
#endif

#endif
