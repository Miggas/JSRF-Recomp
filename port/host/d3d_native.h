/* port/host/d3d_native.h -- the native drawing path's own header (d3d_*.c only).

   The game's Direct3D (Xbox) state is turned straight into the renderer's description of a draw
   (NvGlState, NvGlVsState: nv2a_gl.h). The files:
     d3d_state.c      the render target, raster state, textures and combiners (NvGlState)
     d3d_vertex.c     the vertex shader: program, vertex arrays, fog, fixed function
     d3d_constants.c  the vertex constants and the attributes' current values, in call order
     d3d_native.c     the draws, clears and flips handed from the library to the executor
   The library calls in through port_native_* (XDK/D3D: draw.cpp, clear.cpp, present.cpp,
   vshader.cpp, state.cpp, via jet2.patch); the executor (nv2a_pb_exec.c) calls back through the
   g_nv2a_native_* hooks d3d_native.c installs. */
#ifndef PORT_D3D_NATIVE_H
#define PORT_D3D_NATIVE_H
#include <stddef.h>
#include <stdint.h>
#include <string.h>
#include "nv2a_gl.h"
#include "nv2a_vsh_interp.h"
#include "../include/port_ff.h"

ptrdiff_t xbox_GetMemoryOffset(void);       /* the Xbox memory's host base */

void port_log(const char *fmt, ...);

extern uint32_t D3D__RenderState[];                 /* the library's render state array */
extern uint32_t D3D__TextureState[4][32];           /* ...and its texture stage states */
extern uint32_t D3D__DirtyFlags;

/* Render states (Xbox numbering: 0-81 are pushed as they are, to the method in
   D3DSIMPLERENDERSTATEENCODE) */
enum {
    RS_ZFUNC = 57, RS_ALPHAFUNC, RS_ALPHABLENDENABLE, RS_ALPHATESTENABLE, RS_ALPHAREF,
    RS_SRCBLEND, RS_DESTBLEND, RS_ZWRITEENABLE, RS_DITHERENABLE, RS_SHADEMODE,
    RS_COLORWRITEENABLE, RS_STENCILZFAIL, RS_STENCILPASS, RS_STENCILFUNC, RS_STENCILREF,
    RS_STENCILMASK, RS_STENCILWRITEMASK, RS_BLENDOP, RS_BLENDCOLOR, RS_SWATHWIDTH,
    RS_POLYGONOFFSETZSLOPESCALE, RS_POLYGONOFFSETZOFFSET, RS_POINTOFFSETENABLE,
    RS_WIREFRAMEOFFSETENABLE, RS_SOLIDOFFSETENABLE,
    RS_FOGCOLOR = 119, RS_ZENABLE = 124, RS_STENCILENABLE = 125, RS_STENCILFAIL = 126,
    RS_FRONTFACE = 127, RS_CULLMODE = 128
};

enum { RS_FOGENABLE = 82, RS_SPECULARENABLE = 93, RS_MULTISAMPLEMODE = 135, RS_MULTISAMPLERENDERTARGETMODE = 136 };

/* The device (XDK/D3D/device.h): the fields read here, by offset */
#define DEV_PIXELSHADER   0x370
#define DEV_SHADERSPECFOG 0x374
#define DEV_SSSCALEX      0x454     /* m_SuperSampleScaleX, Y */
#define DEV_SSLODBIAS     0x460     /* m_SuperSampleLODBias */
#define DEV_TEXTURES      0xa78     /* m_Textures[4] */
#define DEV_PALETTES      0xa88     /* m_Palettes[4] */
#define DEV_SSSCALEY      0x458
#define DEV_AASCALEX      0x464     /* m_AntiAliasScaleX, Y */
#define DEV_AASCALEY      0x468
#define DEV_RENDERTARGET  0x2070
#define DEV_ZBUFFER       0x2074
#define DEV_FRAMEBUFFER0  0x207c    /* m_pFrameBuffer[0], [1] */
#define DEV_FRAMEBUFFER1  0x2080
#define DEV_SCISSORRECTS  0x21dc    /* D3DRECT[8]: x1, y1, x2, y2 */
#define DEV_SCISSORCOUNT  0x225c
#define DEV_SCISSOREXCL   0x2260
#define DEV_INDEXBASE     0x01c     /* m_IndexBase */
#define DEV_VSHADER       0x380     /* m_pVertexShader */
#define DEV_VSSTART       0x388     /* m_VertexShaderStart */
#define DEV_VSCONSTS      0xb98     /* m_VertexShaderConstants[192][4] */
#define DEV_PTR(d, off)   (*(void **)((uint8_t *)(d) + (off)))
#define DEV_U32(d, off)   (*(uint32_t *)((uint8_t *)(d) + (off)))
#define DEV_F32(d, off)   (*(float *)((uint8_t *)(d) + (off)))

/* A vertex shader (XDK/D3D/device.h): RefCount, Flags, ProgramSize, ProgramAndConstantsDwords,
   Dimensionality, then Slot[16] of { StreamIndex, Offset, SizeAndType, Flags, Source } (16 bytes) */
#define VSH_FLAGS(v)      (*(const uint32_t *)((const uint8_t *)(v) + 4))
#define VSH_SLOT(v, i)    ((const uint32_t *)((const uint8_t *)(v) + 20 + (i) * 16))
#define VSHF_PASSTHROUGH  0x2
#define VSHF_PROGRAM      0x10
#define VSHF_WRITE        0x1
#define SIZEANDTYPE_DISABLED 2
/* A stream (SetStreamSource): Stride, Offset, the vertex buffer (a resource: Common, Data, ...) */
typedef struct { uint32_t stride, offset; const uint32_t *vb; } Stream;
#define DIRTY_DIRECT_INPUT 0x40000000u

/* A surface (D3DPixelContainer): Common, Data, Lock, Format, Size */
typedef struct { uint32_t common, data, lock, format, size; } Surface;

static inline float F(uint32_t u) { float f; memcpy(&f, &u, 4); return f; }

/* One draw as Direct3D describes it, taken at the game's call */
typedef struct {
    uint32_t tag, kind;              /* kind: 1 DrawVerticesUP ... 5 Begin (draw.cpp) */
    int      ok, has_ps;
    NvGlState st;                    /* d3d_state.c */
    /* the vertex side (d3d_vertex.c) */
    uint8_t  mode;                   /* NV_GL_VS_FF, NV_GL_VS_PROGRAM, or 3: the passthrough program */
    uint8_t  layout;                 /* 0 none, 1 type, size and offset (UP), 2 also stride and address */
    uint16_t prog;                   /* the program cache's entry, 0xFFFF none */
    uint32_t prog_hash, nins, need;  /* the program, its length, the inputs the draw reads */
    uint32_t fmt[16], off[16], has_off;
    int32_t  fog_enable;
    uint32_t fog_mode;
    float    fog_param[2];
    PortFF   ff;                     /* fixed function only */
    /* the call (d3d_native.c) */
    uint32_t prim, count, first, idx_pos, cpos;
    uint8_t  taken;                  /* the native path holds its vertices */
    uint8_t  cxt_write;              /* the program may write constants (VERTEXSHADER_WRITE) */
    uint8_t  up;                     /* an UP draw: its vertices copied here, off[] within one */
    uint8_t  flat;                   /* the program starts as the unfogged passthrough: screen-space */
    uint32_t dg_start, dg_ins[4], dg_dev[4]; /* DIAGNOSIS (p82): the program's start, its first instruction (ours, the device's) */
    uint32_t up_pos;                 /* ...where in the copy ring (d3dn_up_data) */
} NativeDraw;

/* d3d_state.c */
int  d3dn_state(void *dev, NvGlState *st);
uint32_t d3dn_gpu_va(uint32_t data);

/* d3d_vertex.c */
int  d3dn_vertex_init(void);
void d3dn_vertex(void *dev, NativeDraw *d);
const uint32_t (*d3dn_program(const NativeDraw *d, uint32_t *gen))[4];
uint32_t d3dn_ff_need(const PortFF *ff);
void d3dn_passthrough(NativeDraw *d);              /* the game's thread, after SetStateVB */

/* d3d_constants.c */
int  d3dn_constants_init(void);
uint32_t d3dn_constants_mark(void);                 /* the game's thread: the log's end */
int  d3dn_constants_apply(uint32_t upto);           /* the executor's: 0 when the log was overrun */
const float *d3dn_constants(uint32_t *gen);         /* the 192 constants */
int  d3dn_constants_changed(uint32_t since, uint32_t *lo, uint32_t *hi);
const float (*d3dn_attributes(uint32_t *ever))[4];  /* the 16 attributes' values */

/* d3d_draw.c: D3DN_DRAWN or D3DN_EMPTY (no triangle: nothing to draw), or why the executor draws it */
enum { D3DN_DRAWN, D3DN_NO_GPU, D3DN_CXT_WRITE, D3DN_PROGRAM, D3DN_FF_DIRECT,
       D3DN_LOST, D3DN_SPREAD, D3DN_FORMAT, D3DN_RING, D3DN_EMPTY, D3DN_WHY };
int  d3dn_draw(const NativeDraw *d, const uint32_t *idx, uint32_t n, uint32_t *tris);
void d3dn_diag_compare(const NativeDraw *d, const uint32_t *idx, uint32_t n, const NvGlState *st,
                       const NvGlVsState *vs, const uint8_t *slots, uint32_t k, const uint32_t (*attr)[4],
                       const float (*cval)[4], uint32_t m);   /* DIAGNOSIS (p80) */
int  d3dn_diag_report(char *buf, int size);

/* d3d_native.c */
const uint8_t *d3dn_up_data(const NativeDraw *d);  /* an UP draw's vertices; NULL: overwritten */
int  d3dn_on(void);                                 /* set up on first use; 0: RECOMP_D3D_NATIVE=0 */

#endif
