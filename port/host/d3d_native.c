/* port/host/d3d_native.c -- the native drawing path: the game's Direct3D state turned straight into
   the renderer's draw description (NvGlState, nv2a_gl.h), with no GPU commands in between.

   Stage 1, the shadow check. Nothing is drawn from here yet. At each of the game's draws (the
   library's draw entries call port_native_draw, XDK/D3D/draw.cpp) the state is taken from
   Direct3D as the game set it -- the render state array, the device's render target, depth buffer
   and pixel shader -- and kept under a number. The library then pushes a NO_OPERATION tag with
   that number ahead of the draw's methods, and when the executor builds its own state for the
   draw from the decoded methods (nv2a_pb_exec.c, gl_state) it hands it to the observer here with
   the tag. The two are compared field by field: every field that always matches is a part of the
   translation proven against the path that draws today. The counts go to the log.

   What is taken so far: the textures of the four stages (address, format, size, filter, address
   modes, enable), the colour and depth surfaces and their clip (multisampling, scissors),
   the raster state (depth, stencil, blend, colour mask, cull, alpha test, polygon offset), the fog
   colour, and the register combiners: a pixel shader's (with the library's own final combiner
   when the shader leaves it), or the fixed-function texture stages built into combiner stages.

   The vertex side has its own observer (the executor's GPU vertex path): which program runs,
   packed as the renderer takes it (nv2a_vsh_pack_program on the device's copy of the program
   slots), the game's constants c[96..191], the vertex arrays as SetStateVB/SetStateUP lay them
   out (type, size, stride, address) and the fog mode and parameters; and for the fixed-function
   pipeline the matrices, texture coordinate generation and matrices, and the lights, as
   port_d3d_ff (XDK/D3D/lazy.cpp) derives them.

   RECOMP_D3D_NATIVE=0 turns it off. */
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <windows.h>
#include "nv2a_gl.h"
#include "nv2a_vsh_interp.h"
#include "../include/port_ff.h"
#include "d3d/d3d8_swizzle.h"
#include <math.h>
#include <stdarg.h>

void port_log(const char *fmt, ...);

extern uint32_t D3D__RenderState[];                 /* the library's render state array */
extern uint32_t D3D__TextureState[4][32];           /* ...and its texture stage states */
extern uint32_t g_nv2a_draw_tag;                    /* nv2a_pb_exec.c */
extern void (*g_nv2a_draw_observer)(const NvGlState *st, uint32_t tag);
extern void (*g_nv2a_vertex_observer)(const NvGlVsState *vs, const uint32_t (*attr)[4], uint32_t prim,
                                      const uint32_t *idx, uint32_t nidx, uint32_t tag);
extern uint32_t D3D__DirtyFlags;
extern int (*g_nv2a_native_state)(uint32_t tag, NvGlState *st, NvGlVsState *vs);
extern int (*g_nv2a_native_clear)(uint32_t tag, NvGlState *st, NvGlClearOp *c);
extern void (*g_nv2a_native_flip)(uint32_t tag, uint32_t *surf_va, uint32_t *pitch);
extern int (*g_nv2a_native_vertices)(uint32_t tag, uint32_t *prim, uint32_t *idx, uint32_t max, uint32_t *n);
extern int (*g_nv2a_native_layout)(uint32_t tag, uint32_t (*attr)[4], int *mode, const uint32_t (**prog)[4],
                                   int *nins, uint32_t *need, float (*cval)[4], uint32_t *cever);
void nv2a_exec_native_stats(unsigned long *drawn, unsigned long *need_differs, unsigned long *kind_differs);
void nv2a_exec_native_stats2(unsigned long *cval_differs);
void *__cdecl port_d3d_streams(void);              /* D3D::g_Stream[16] (draw.cpp) */
uint8_t *__cdecl port_d3d_slot_mapping(void);      /* g_SlotMapping[32] */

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
#define DEV_VSSLOTS       0x1798    /* m_VertexShaderProgramSlots[136][4] */
#define DEV_PTR(d, off)   (*(void **)((uint8_t *)(d) + (off)))
#define DEV_U32(d, off)   (*(uint32_t *)((uint8_t *)(d) + (off)))
#define DEV_F32(d, off)   (*(float *)((uint8_t *)(d) + (off)))

/* A vertex shader (XDK/D3D/device.h): RefCount, Flags, ProgramSize, ProgramAndConstantsDwords,
   Dimensionality, then Slot[16] of { StreamIndex, Offset, SizeAndType, Flags, Source } (16 bytes) */
#define VSH_FLAGS(v)      (*(const uint32_t *)((const uint8_t *)(v) + 4))
#define VSH_SLOT(v, i)    ((const uint32_t *)((const uint8_t *)(v) + 20 + (i) * 16))
#define VSHF_PASSTHROUGH  0x2
#define VSHF_PROGRAM      0x10
#define SIZEANDTYPE_DISABLED 2
/* A stream (SetStreamSource): Stride, Offset, the vertex buffer (a resource: Common, Data, ...) */
typedef struct { uint32_t stride, offset; const uint32_t *vb; } Stream;
#define DIRTY_DIRECT_INPUT 0x40000000u

/* A surface (D3DPixelContainer): Common, Data, Lock, Format, Size */
typedef struct { uint32_t common, data, lock, format, size; } Surface;

static float F(uint32_t u) { float f; memcpy(&f, &u, 4); return f; }

/* ---- the state of a draw, from Direct3D ---- */

static int surface_bpp(uint32_t fmt)
{
    switch (fmt) {
    case 0x06: case 0x07: case 0x12: case 0x1E: return 4;    /* (LIN_)A8R8G8B8, (LIN_)X8R8G8B8 */
    case 0x05: case 0x03: case 0x11: case 0x1C: return 2;    /* (LIN_)R5G6B5, (LIN_)X1R5G5B5 */
    default: return 0;
    }
}

static uint32_t gpu_va(uint32_t data)
{
    /* the Xbox's RAM is the window at 0x80000000; a surface's Data is its offset in it */
    return data < 0x04000000u ? 0x80000000u + data : data;
}

static void surface_size(const Surface *s, uint32_t *w, uint32_t *h)
{
    if (s->size) {
        *w = (s->size & 0xFFF) + 1;
        *h = ((s->size >> 12) & 0xFFF) + 1;
    } else {
        *w = 1u << ((s->format >> 20) & 0xF);
        *h = 1u << ((s->format >> 24) & 0xF);
    }
}

static uint32_t round_f(float x) { return (uint32_t)(int)(x + 0.5f); }

/* Texture stage states (Xbox numbering) */
enum { TS_ADDRESSU, TS_ADDRESSV, TS_ADDRESSW, TS_MAGFILTER, TS_MINFILTER, TS_MIPFILTER, TS_MIPMAPLODBIAS,
       TS_MAXMIPLEVEL, TS_MAXANISOTROPY, TS_COLORKEYOP, TS_COLORSIGN, TS_ALPHAKILL, TS_COLOROP,
       TS_TEXCOORDINDEX = 28 };

static uint32_t texel_bytes(uint32_t fmt)
{
    switch (fmt) {
    case 0x00: case 0x01: case 0x0B: case 0x13: case 0x19: case 0x1F: return 1;
    case 0x02: case 0x03: case 0x04: case 0x05: case 0x10: case 0x11: case 0x1C: case 0x1D: return 2;
    default: return 4;
    }
}

static int size_from_format(uint32_t fmt)
{
    return d3d8_format_is_swizzled(fmt) || d3d8_format_dxt_block_bytes(fmt);
}

/* One stage's texture, as SetTexture and the library's lazy texture state set the registers: the
   texture's own Data, Format (and a linear one's pitch and size), the address modes and the filter
   from the stage states, enabled when the stage has a texture */
static void build_texture(void *dev, int stage, NvGlTexture *g)
{
    static const uint32_t min_filter[2][3] = {
        { 0x00010000, 0x00030000, 0x00050000 }, { 0x00020000, 0x00040000, 0x00060000 } };
    const Surface *t = ((const Surface **)((uint8_t *)dev + DEV_TEXTURES))[stage];
    const Surface *pal = ((const Surface **)((uint8_t *)dev + DEV_PALETTES))[stage];
    const uint32_t *ts = D3D__TextureState[stage];
    uint32_t address, minf, magf, kernel = 0x2000, color_sign, block, lv, levels;
    int lod;

    memset(g, 0, sizeof *g);
    if (!t)
        return;
    g->offset = gpu_va(t->data);
    g->color = (t->format >> 8) & 0xFF;
    g->cube = (t->format >> 2) & 1;
    g->levels = (t->format >> 16) & 0xF;
    g->normalised = size_from_format(g->color);
    if (g->normalised) {
        g->width = 1u << ((t->format >> 20) & 0xF);
        g->height = 1u << ((t->format >> 24) & 0xF);
    } else if (t->size) {
        g->width = (t->size & 0xFFF) + 1;
        g->height = ((t->size >> 12) & 0xFFF) + 1;
        g->pitch = ((t->size >> 24) + 1) * 64;
    }
    g->palette = pal ? gpu_va(pal->data & ~0x3Fu) : 0;

    address = ts[TS_ADDRESSU] | (ts[TS_ADDRESSV] << 8) | (ts[TS_ADDRESSW] << 16)
            | D3D__RenderState[88 + (ts[TS_TEXCOORDINDEX] & 0xFFFF)];
    g->addr_u = address & 0xF;
    g->addr_v = (address >> 8) & 0xF;

    minf = ts[TS_MINFILTER];
    magf = ts[TS_MAGFILTER];
    if (minf >= 3 || magf >= 3) {              /* anisotropic, or the convolution filters */
        if (minf > 3 || magf > 3) {
            if (minf == 5 || magf == 5) kernel = 0x4000;
            kernel |= 0x00070000;
            minf = 2;
            magf = 4;
        } else if (ts[TS_MAXANISOTROPY] == 0) {
            minf = magf = 1;
        } else
            minf = magf = 2;
    }
    /* the library's Round: + 0.5, then the fraction dropped (towards zero) */
    lod = (int)(256.0f * (F(ts[TS_MIPMAPLODBIAS]) + DEV_F32(dev, DEV_SSLODBIAS)) + 0.5f);
    if (lod < -0x1000) lod = -0x1000;
    if (lod > 0xfff) lod = 0xfff;
    color_sign = ts[TS_COLOROP] >= 25 ? 0xc0000000u : ts[TS_COLORSIGN];
    {
        uint32_t mi = minf - 1 >= 2 ? 2 : minf, mp = ts[TS_MIPFILTER] >= 3 ? 0 : ts[TS_MIPFILTER];
        g->filter = ((uint32_t)lod & 0x1fff) | kernel | min_filter[mi - 1][mp] | (magf << 24) | color_sign;
    }

    /* the executor's bytes and face spacing (tex_bytes, tex_face_stride) */
    block = d3d8_format_dxt_block_bytes(g->color);
    levels = g->levels ? g->levels : 1;
    if (!g->normalised)
        g->face_stride = (g->pitch * g->height + 127u) & ~127u;
    else {
        uint32_t total = 0;
        for (lv = 0; lv < levels; lv++) {
            uint32_t lw = (g->width >> lv) ? (g->width >> lv) : 1, lh = (g->height >> lv) ? (g->height >> lv) : 1;
            total += block ? ((lw + 3) / 4) * ((lh + 3) / 4) * block : lw * lh * texel_bytes(g->color);
        }
        g->face_stride = (total + 127u) & ~127u;
    }
    if (g->cube)
        g->bytes = g->face_stride * 6;
    else if (block)
        g->bytes = ((g->width + 3) / 4) * ((g->height + 3) / 4) * block;
    else if (g->normalised)
        g->bytes = g->width * g->height * texel_bytes(g->color);
    else
        g->bytes = g->pitch * g->height;
    if (!g->cube)
        g->face_stride = 0;
    g->valid = g->offset && g->width && g->height && (g->normalised || g->pitch);
}

/* ---- the fixed-function texture stages as register combiners (no pixel shader) ----
   Each enabled stage is a combiner stage, colour and alpha alike: A*B + C*D into the result
   register (R0, or the temp register R1 with RESULTARG TEMP). An input word is source (bits 0-3),
   alpha (bit 4) and mapping (bits 5-7: 1 = unsigned invert, 2 = expand normal); A is the top byte
   of the input word, D the bottom. Sources: 1 the texture factor, 4 diffuse, 5 specular, 8+i
   texture i, 0xC the previous stage's result (R0), 0xD the temp register. */
enum { TS_COLORARG0 = 13, TS_COLORARG1, TS_COLORARG2, TS_ALPHAOP, TS_ALPHAARG0, TS_ALPHAARG1,
       TS_ALPHAARG2, TS_RESULTARG };
enum { RS_POINTSPRITEENABLE = 108, RS_TEXTUREFACTOR = 129 };
enum { IN_A = 24, IN_B = 16, IN_C = 8, IN_D = 0 };
#define M_INVERT 0x20      /* unsigned invert: 1 - x */
#define M_EXPAND 0x40      /* expand normal: 2x - 1 */
#define M_ALPHA  0x10

typedef struct { int stage, first, alpha, missing; uint32_t needs_specular; void *dev; } FfCtx;

/* one input: a D3DTA argument (with its COMPLEMENT 0x10 and ALPHAREPLICATE 0x20 bits), or a
   constant one (arg -1: 1, arg -2: -1); inv / rep / expand as the operation asks */
static uint32_t ff_in(FfCtx *c, int slot, int arg, int inv, int rep, int expand)
{
    uint32_t v;
    if (arg < 0)
        v = arg == -1 ? M_INVERT : M_EXPAND;    /* 1 - 0, and 2*0 - 1 */
    else {
        switch (arg & 0xF) {
        case 2: {                             /* TEXTURE */
            const void *t = ((void **)((uint8_t *)c->dev + DEV_TEXTURES))[c->stage];
            if (!t) { c->missing = 1; v = 0; } else v = 8 + (uint32_t)c->stage;
            break;
        }
        case 3: v = 0x1; break;                /* TFACTOR */
        case 4: v = 0x5; c->needs_specular = 1; break;   /* SPECULAR */
        case 5: v = 0xD; break;                /* TEMP */
        case 1: if (!c->first) { v = 0xC; break; }       /* CURRENT; on the first stage, diffuse */
        /* fall through */
        default: v = 0x4; break;               /* DIFFUSE */
        }
        if (rep || c->alpha || (arg & 0x20)) v |= M_ALPHA;
        if ((inv != 0) != ((arg & 0x10) != 0)) v |= M_INVERT;
        if (expand) v |= M_EXPAND;
    }
    return v << slot;
}

/* one half (colour or alpha) of a stage: the input word, and the output word (*ocw, which comes
   in holding the result register); 0 when the op leaves the half off */
static uint32_t ff_half(FfCtx *c, uint32_t op, int a0, int a1, int a2, uint32_t *ocw, int *dot)
{
    switch (op) {
    case 1:                                    /* DISABLE (an alpha op, the colour one on) */
        *ocw = 0;
        return 0;
    case 2: return ff_in(c, IN_A, a1, 0, 0, 0) | ff_in(c, IN_B, -1, 0, 0, 0);            /* SELECTARG1 */
    case 3: return ff_in(c, IN_C, -1, 0, 0, 0) | ff_in(c, IN_D, a2, 0, 0, 0);            /* SELECTARG2 */
    case 6: *ocw |= 0x20000;                   /* MODULATE4X */
        return ff_in(c, IN_A, a1, 0, 0, 0) | ff_in(c, IN_B, a2, 0, 0, 0);
    case 5: *ocw |= 0x10000;                   /* MODULATE2X */
    /* fall through */
    case 4: return ff_in(c, IN_A, a1, 0, 0, 0) | ff_in(c, IN_B, a2, 0, 0, 0);            /* MODULATE */
    case 9: *ocw |= 0x18000;                   /* ADDSIGNED2X (then ADDSIGNED's bias too) */
    /* fall through */
    case 8: *ocw |= 0x8000;                    /* ADDSIGNED */
    /* fall through */
    case 7: return ff_in(c, IN_A, a1, 0, 0, 0) | ff_in(c, IN_B, -1, 0, 0, 0)            /* ADD */
                 | ff_in(c, IN_C, -1, 0, 0, 0) | ff_in(c, IN_D, a2, 0, 0, 0);
    case 10: return ff_in(c, IN_A, a1, 0, 0, 0) | ff_in(c, IN_B, -1, 0, 0, 0)           /* SUBTRACT */
                  | ff_in(c, IN_C, -2, 0, 0, 0) | ff_in(c, IN_D, a2, 0, 0, 0);
    case 11: return ff_in(c, IN_A, a1, 0, 0, 0) | ff_in(c, IN_B, -1, 0, 0, 0)           /* ADDSMOOTH */
                  | ff_in(c, IN_C, a1, 1, 0, 0) | ff_in(c, IN_D, a2, 0, 0, 0);
    case 12: case 13: case 14: case 15: {      /* BLEND{DIFFUSE,CURRENT,TEXTURE,FACTOR}ALPHA */
        int w = (int)(op - 12);                /* DIFFUSE 0, CURRENT 1, TEXTURE 2, TFACTOR 3 */
        return ff_in(c, IN_A, a1, 0, 0, 0) | ff_in(c, IN_B, w, 0, 1, 0)
             | ff_in(c, IN_C, w, 1, 1, 0) | ff_in(c, IN_D, a2, 0, 0, 0);
    }
    case 16: return ff_in(c, IN_A, a1, 0, 0, 0) | ff_in(c, IN_B, -1, 0, 0, 0)           /* BLENDTEXTUREALPHAPM */
                  | ff_in(c, IN_C, 2, 1, 1, 0) | ff_in(c, IN_D, a2, 0, 0, 0);
    case 17:                                   /* PREMODULATE */
        return c->first ? ff_in(c, IN_A, a1, 0, 0, 0) | ff_in(c, IN_B, 2, 0, 0, 0)
                        : ff_in(c, IN_A, a1, 0, 0, 0) | ff_in(c, IN_B, -1, 0, 0, 0);
    case 18: case 20:                          /* MODULATE(INV)ALPHA_ADDCOLOR */
        return ff_in(c, IN_A, a1, 0, 0, 0) | ff_in(c, IN_B, -1, 0, 0, 0)
             | ff_in(c, IN_C, a1, op == 20, 1, 0) | ff_in(c, IN_D, a2, 0, 0, 0);
    case 19: case 21:                          /* MODULATE(INV)COLOR_ADDALPHA */
        return ff_in(c, IN_A, a1, op == 21, 0, 0) | ff_in(c, IN_B, a2, 0, 0, 0)
             | ff_in(c, IN_C, a1, 0, 1, 0) | ff_in(c, IN_D, -1, 0, 0, 0);
    case 25: case 26:                          /* BUMPENVMAP(LUMINANCE): the stage passes current on */
        return ff_in(c, IN_A, 1, 0, 0, 0) | ff_in(c, IN_B, -1, 0, 0, 0);
    case 22:                                   /* DOTPRODUCT3: into all four channels, no alpha half */
        *ocw = (*ocw >> 4) | 0x00082000;
        *dot = 1;
        return ff_in(c, IN_A, a1, 0, 0, 1) | ff_in(c, IN_B, a2, 0, 0, 1);
    case 23: return ff_in(c, IN_A, a0, 0, 0, 0) | ff_in(c, IN_B, -1, 0, 0, 0)           /* MULTIPLYADD */
                  | ff_in(c, IN_C, a1, 0, 0, 0) | ff_in(c, IN_D, a2, 0, 0, 0);
    case 24: return ff_in(c, IN_A, a0, 0, 0, 0) | ff_in(c, IN_B, a1, 0, 0, 0)           /* LERP */
                  | ff_in(c, IN_C, a0, 1, 0, 0) | ff_in(c, IN_D, a2, 0, 0, 0);
    default: return 0;
    }
}

static void build_ff_combiners(void *dev, Nv2aCombiner *rc)
{
    const uint32_t *rs = D3D__RenderState;
    int start = rs[RS_POINTSPRITEENABLE] ? 3 : 0, stage, used = 0;
    FfCtx c;
    uint32_t i;

    memset(&c, 0, sizeof c);
    c.dev = dev;
    for (stage = start; stage < 4; stage++) {
        const uint32_t *ts = D3D__TextureState[stage];
        uint32_t res = ts[TS_RESULTARG] == 5 ? 0x0d00u : 0x0c00u;
        int k = used, dot = 0, half;
        c.stage = stage;
        c.first = stage == start;
        if (ts[TS_COLOROP] == 1) {
            if (c.first) {                     /* nothing enabled: diffuse through one stage */
                rc->color_icw[k] = (0x4u << 24) | (M_INVERT << 16);
                rc->alpha_icw[k] = rc->color_icw[k] | (M_ALPHA << 24);
                rc->color_ocw[k] = rc->alpha_ocw[k] = res;
                used++;
            }
            break;
        }
        for (half = 0; half < 2 && !dot; half++) {
            uint32_t op = half ? ts[TS_ALPHAOP] : ts[TS_COLOROP], ocw = res, icw;
            int base = half ? TS_ALPHAARG0 : TS_COLORARG0;
            c.alpha = half;
            c.missing = 0;
            if (half && op == 1 && c.first) {  /* first stage, alpha off: diffuse alpha */
                icw = (0x4u << 24) | (M_INVERT << 16) | (M_ALPHA << 24);
            } else {
                icw = ff_half(&c, op, (int)ts[base], (int)ts[base + 1], (int)ts[base + 2], &ocw, &dot);
                if (c.missing)                 /* an argument names an empty texture: current */
                    icw = ((c.first ? 0x4u : 0xCu) << 24) | (M_INVERT << 16) | (half ? M_ALPHA << 24 : 0);
            }
            if (half) { rc->alpha_icw[k] = icw; rc->alpha_ocw[k] = ocw; }
            else { rc->color_icw[k] = icw; rc->color_ocw[k] = ocw; }
        }
        used++;
    }
    rc->control = (uint32_t)used;
    for (i = 0; i < 8; i++)
        rc->factor0[i] = rc->factor1[i] = rs[RS_TEXTUREFACTOR];
}

static int build_state(void *dev, NvGlState *st)
{
    const uint32_t *rs = D3D__RenderState;
    const Surface *rt = (const Surface *)DEV_PTR(dev, DEV_RENDERTARGET);
    const Surface *zb = (const Surface *)DEV_PTR(dev, DEV_ZBUFFER);
    uint32_t fmt, bpp, w, h, pitch, i;

    memset(st, 0, sizeof *st);
    if (!rt)
        return 0;
    fmt = (rt->format >> 8) & 0xFF;
    bpp = surface_bpp(fmt);
    if (!bpp)
        return 0;
    surface_size(rt, &w, &h);
    pitch = rt->size ? ((rt->size >> 24) + 1) * 64 : w * bpp;
    st->surf_va = gpu_va(rt->data);
    st->bpp = bpp;
    st->pitch = pitch;
    st->width = pitch / bpp;
    {
        /* The surface clip, as SetRenderTarget gives it: the back buffer's is the size after the
           anti-aliasing filter times its scale (no bigger than the buffer); multisampling halves
           it, in x (2x) or both (4x) */
        uint32_t cw = w, ch = h, ms;
        const Surface *fb0 = (const Surface *)DEV_PTR(dev, DEV_FRAMEBUFFER0);
        const Surface *fb1 = (const Surface *)DEV_PTR(dev, DEV_FRAMEBUFFER1);
        if (rt == fb0 && fb1) {
            uint32_t w1, h1;
            surface_size(fb1, &w1, &h1);
            ms = rs[RS_MULTISAMPLEMODE];
            cw = round_f(DEV_F32(dev, DEV_AASCALEX) * (float)w1);
            ch = round_f(DEV_F32(dev, DEV_AASCALEY) * (float)h1);
            if (cw > w) cw = w;
            if (ch > h) ch = h;
        } else
            ms = rs[RS_MULTISAMPLERENDERTARGETMODE];
        if (ms != 0) {
            cw = (cw + 1) >> 1;
            if (ms == 2)
                ch = (ch + 1) >> 1;
        }
        st->clip_x = 0; st->clip_y = 0; st->clip_w = cw; st->clip_h = ch;
        st->height = ch;
        if (st->width == 640 && st->height < 480)   /* as the executor keeps the screen */
            st->height = 480;
        st->sclip_x = 0; st->sclip_w = cw ? cw : st->width;
        /* narrowed to the first scissor rectangle (inclusive scissors only), as the executor does
           with window clip 0 (gl_state) */
        if (DEV_U32(dev, DEV_SCISSORCOUNT) && !DEV_U32(dev, DEV_SCISSOREXCL)) {
            const int32_t *r = (const int32_t *)((uint8_t *)dev + DEV_SCISSORRECTS);
            float xs = DEV_F32(dev, DEV_SSSCALEX), ys = DEV_F32(dev, DEV_SSSCALEY);
            uint32_t wx0 = round_f(xs * (float)r[0]), wx1 = round_f(xs * (float)r[2]) - 1;
            uint32_t wy0 = round_f(ys * (float)r[1]), wy1 = round_f(ys * (float)r[3]) - 1;
            uint32_t cx1 = cw ? cw - 1 : st->width - 1, cy1 = ch ? ch - 1 : st->height - 1;
            uint32_t x0 = wx0, x1 = wx1 < cx1 ? wx1 : cx1, y0 = wy0, y1 = wy1 < cy1 ? wy1 : cy1;
            if (x1 >= x0 && y1 >= y0 && (x0 != 0 || x1 != cx1 || y0 != 0 || y1 != cy1)) {
                st->clip_x = x0; st->clip_w = x1 - x0 + 1;
                st->clip_y = y0; st->clip_h = y1 - y0 + 1;
                st->ws_box = (float)st->clip_h < 0.45f * (float)st->height;
            }
        }
    }
    st->surf_has_alpha = fmt == 0x06 || fmt == 0x12;
    st->zeta_key = zb ? zb->data : 0;
    {
        uint32_t zf = zb ? (zb->format >> 8) & 0xFF : 0;
        /* D16, F16 and their linear forms: 16-bit depth */
        st->zmax = (zf == 0x2C || zf == 0x2D || zf == 0x30 || zf == 0x31) ? 65535.0f : 16777215.0f;
    }

    st->depth_test = rs[RS_ZENABLE] != 0 && zb != NULL;
    st->depth_func = rs[RS_ZFUNC];
    st->depth_mask = rs[RS_ZWRITEENABLE];
    st->stencil_test = rs[RS_STENCILENABLE] && zb != NULL;
    st->stencil_wmask = rs[RS_STENCILWRITEMASK];
    st->stencil_func = rs[RS_STENCILFUNC];
    st->stencil_ref = rs[RS_STENCILREF];
    st->stencil_mask = rs[RS_STENCILMASK];
    st->stencil_fail = rs[RS_STENCILFAIL];
    st->stencil_zfail = rs[RS_STENCILZFAIL];
    st->stencil_zpass = rs[RS_STENCILPASS];
    st->blend_enable = rs[RS_ALPHABLENDENABLE] && !(rs[RS_SRCBLEND] == 1 && rs[RS_DESTBLEND] == 0);
    st->blend_sfactor = rs[RS_SRCBLEND];
    st->blend_dfactor = rs[RS_DESTBLEND];
    st->blend_equation = rs[RS_BLENDOP];
    st->blend_color = rs[RS_BLENDCOLOR];
    st->color_mask = rs[RS_COLORWRITEENABLE];
    st->cull_enable = rs[RS_CULLMODE] != 0;
    st->cull_face = rs[RS_CULLMODE] == rs[RS_FRONTFACE] ? 0x404 : 0x405;
    st->front_face = rs[RS_FRONTFACE];
    st->poly_offset = rs[RS_SOLIDOFFSETENABLE];
    st->poly_factor = F(rs[RS_POLYGONOFFSETZSLOPESCALE]);
    st->poly_units = F(rs[RS_POLYGONOFFSETZOFFSET]);
    st->alpha_test = rs[RS_ALPHATESTENABLE];
    st->alpha_func = rs[RS_ALPHAFUNC];
    st->alpha_ref = rs[RS_ALPHAREF];
    {
        /* the register holds R in bits 0-7 (the library swaps R and B); as the executor reads it */
        uint32_t c = rs[RS_FOGCOLOR], v = (c & 0xFF00FF00u) | ((c >> 16) & 0xFF) | ((c & 0xFF) << 16);
        float f[4];
        nv2a_rc_unpack(v, f);
        st->fog_color[0] = f[2]; st->fog_color[1] = f[1];
        st->fog_color[2] = f[0]; st->fog_color[3] = f[3];
    }
    for (i = 0; i < 4; i++)
        build_texture(dev, (int)i, &st->tex[i]);
    /* A pixel shader's combiner registers are render states 0-56, pushed as they are; without
       one the library builds them from the texture stages */
    st->rc_seen = 1;
    if (DEV_PTR(dev, DEV_PIXELSHADER) != NULL) {
        for (i = 0; i < 8; i++) {
            st->rc.alpha_icw[i] = rs[0 + i];
            st->rc.factor0[i] = rs[10 + i];
            st->rc.factor1[i] = rs[18 + i];
            st->rc.alpha_ocw[i] = rs[26 + i];
            st->rc.color_icw[i] = rs[34 + i];
            st->rc.color_ocw[i] = rs[45 + i];
        }
        st->rc.final_c0 = rs[43];
        st->rc.final_c1 = rs[44];
        st->rc.control = rs[53];
        st->rc.other_input = rs[56];
        st->clip_plane_mode = rs[42];
    } else
        build_ff_combiners(dev, &st->rc);
    /* the final combiner is the shader's only when it uses the specular/fog stage; otherwise
       the library sets its own (fog, or diffuse plus specular) */
    if (DEV_PTR(dev, DEV_PIXELSHADER) != NULL && DEV_U32(dev, DEV_SHADERSPECFOG)) {
        st->rc.final0 = rs[8];
        st->rc.final1 = rs[9];
    } else {
        if (rs[RS_FOGENABLE])
            st->rc.final0 = 0x130c0300u + (rs[RS_SPECULARENABLE] ? 0x20000u : 0);
        else
            st->rc.final0 = rs[RS_SPECULARENABLE] ? 0xeu : 0xcu;
        st->rc.final1 = 0x1c80u;
    }
    return 1;
}

/* ---- the vertex side ---- */

enum { RS_FOGTABLEMODE = 83, RS_FOGSTART, RS_FOGEND, RS_FOGDENSITY, RS_RANGEFOGENABLE };
#define VS_GROUPS 12                 /* the game's constants c[96..191], in groups of 8 */

/* The programs, packed as the renderer takes them, by content: a draw names its entry. The
   game uses a few dozen; an entry is only ever replaced by a program not seen before. */
#define PROGS 256
typedef struct { uint32_t hash, n, gen; uint32_t w[NV2A_VSH_SLOTS][4]; } Prog;
static Prog *g_progs;
static uint32_t g_prog_next, g_prog_gen;

typedef struct {
    uint32_t tag, kind;
    uint16_t prog;                   /* g_progs entry, 0xFFFF none */
    uint8_t  mode;                   /* NV_GL_VS_FF, NV_GL_VS_PROGRAM, or 3: the passthrough program */
    uint8_t  layout;                 /* 0 not taken, 1 type and size, 2 also stride and offset */
    uint16_t nins;
    uint32_t prog_hash, const_hash[VS_GROUPS];
    uint32_t fmt[16], off[16], has_off;
    int32_t  fog_enable;
    uint32_t fog_mode;
    float    fog_param[2];
    PortFF   ff;                     /* fixed function only */
    uint32_t rsv_set;                /* port_d3d_reserved: c[58], c[59], c[0], c[1] */
    uint32_t prim, count, idx_hash;  /* the call's primitive, vertex count, its indices' hash */
    uint32_t first_idx;
    uint32_t vdata_hash, vdata_attr;  /* the first array's vertices as they were at the call */
    uint8_t  has_vdata;
    uint8_t  taken;                  /* the native path holds the vertices (port_native_draw_vertices) */
    uint32_t cpos;                   /* the constant log's end at the call */
    uint32_t need;                   /* the vertex inputs the draw reads */
    uint32_t c58_src, c58_at;        /* diagnosis: c[58]'s last writer into the log, and where */
    float    c58_last[4];
    uint32_t idx_pos;                /* where its indices are in g_idx (indexed draws) */
    uint8_t  has_idx;
    float    rsv[16];
} VSnap;

static uint32_t hash_words(const uint32_t *w, size_t n)
{
    uint32_t h = 2166136261u;
    while (n--) h = (h ^ *w++) * 16777619u;
    return h;
}

/* The bytes of vertices lo..hi of an array at addr with the stride given (whole records). The
   port's view of Xbox memory is at the GPU addresses themselves (0x80000000 up). */
static uint32_t vdata_hash(uint32_t addr, uint32_t stride, uint32_t lo, uint32_t hi)
{
    const uint8_t *p = (const uint8_t *)(uintptr_t)(addr + lo * stride);
    size_t n = (size_t)(hi - lo + 1) * (stride ? stride : 16), i;
    uint32_t h = 2166136261u;
    if (addr < 0x80000000u || addr + (hi + 1) * stride > 0x84000000u) return 0;
    for (i = 0; i < n; i++) h = (h ^ p[i]) * 16777619u;
    return h;
}

/* The draw's vertex state from Direct3D: which program (packed as the renderer takes it), the
   game's constants, the vertex arrays as SetStateVB / SetStateUP lay them out, and the fog the
   library's LazySetSpecFogCombiner derives from the render states. */
static void build_vertex(void *dev, uint32_t kind, VSnap *v)
{
    static uint32_t pk[NV2A_VSH_SLOTS][4];
    const uint32_t *rs = D3D__RenderState;
    const void *vsh = DEV_PTR(dev, DEV_VSHADER);
    uint32_t flags = vsh ? VSH_FLAGS(vsh) : 0, i;

    v->mode = (flags & VSHF_PROGRAM) ? NV_GL_VS_PROGRAM : (flags & VSHF_PASSTHROUGH) ? 3 : NV_GL_VS_FF;
    v->prog = 0xFFFF;
    v->nins = 0;
    v->prog_hash = 0;
    if (v->mode == NV_GL_VS_PROGRAM) {
        int n = nv2a_vsh_pack_program((const uint32_t (*)[4])((uint8_t *)dev + DEV_VSSLOTS),
                                      DEV_U32(dev, DEV_VSSTART), pk);
        v->nins = (uint16_t)n;
        v->prog_hash = hash_words(&pk[0][0], (size_t)n * 4);
        v->prog = 0xFFFF;
        if (g_progs && n > 0) {
            for (i = 0; i < PROGS; i++)
                if (g_progs[i].n == (uint32_t)n && g_progs[i].hash == v->prog_hash
                        && !memcmp(g_progs[i].w, pk, (size_t)n * 16)) break;
            if (i == PROGS) {
                i = g_prog_next++ % PROGS;
                g_progs[i].n = 0;                    /* not a match while it is being filled */
                memcpy(g_progs[i].w, pk, (size_t)n * 16);
                g_progs[i].hash = v->prog_hash;
                g_progs[i].gen = 0x40000000u + ++g_prog_gen;
                g_progs[i].n = (uint32_t)n;
            }
            v->prog = (uint16_t)i;
        }
        for (i = 0; i < VS_GROUPS; i++)
            v->const_hash[i] = hash_words((const uint32_t *)((uint8_t *)dev + DEV_VSCONSTS) + (96 + i * 8) * 4, 32);
    }
    if (v->mode == NV_GL_VS_FF)
        port_d3d_ff(&v->ff);
    v->rsv_set = vsh ? (uint32_t)port_d3d_reserved(v->rsv) : 0;
    v->layout = 0;
    v->has_off = 0;
    if (vsh && kind >= 1 && kind <= 4 && !(D3D__DirtyFlags & DIRTY_DIRECT_INPUT)) {
        const uint8_t *map = port_d3d_slot_mapping() + (flags & VSHF_PROGRAM);
        const Stream *strm = (const Stream *)port_d3d_streams();
        uint32_t ib = kind == 4 ? DEV_U32(dev, DEV_INDEXBASE) : 0;
        v->layout = kind >= 3 ? 2 : 1;
        for (i = 0; i < 16; i++) {
            const uint32_t *sl = VSH_SLOT(vsh, map[i] & 15);
            const Stream *st = &strm[sl[0] & 15];
            uint32_t sat = sl[2];
            v->fmt[i] = kind >= 3 ? sat + (st->stride << 8) : sat;
            if (kind >= 3 && sat != SIZEANDTYPE_DISABLED && st->vb) {
                v->off[i] = gpu_va(st->vb[1] + sl[1] + st->offset + ib * st->stride);
                v->has_off |= 1u << i;
            }
        }
    }
    v->fog_enable = rs[RS_FOGENABLE] != 0;
    v->fog_mode = 0;
    v->fog_param[0] = v->fog_param[1] = 0.0f;
    if (v->fog_enable) {
        uint32_t tm = rs[RS_FOGTABLEMODE];
        float start = F(rs[RS_FOGSTART]), end = F(rs[RS_FOGEND]), density = F(rs[RS_FOGDENSITY]);
        float bias, scale;
        if (tm == 0) {                       /* D3DFOG_NONE: the vertex's own fog */
            bias = 1.0f;
            scale = 1.0f;
            v->fog_mode = 0x2601;
        } else if (tm == 3) {                /* D3DFOG_LINEAR */
            float ls = end != start ? 1.0f / (end - start) : 8192.0f;
            bias = 1.0f + end * ls;
            scale = -ls;
            v->fog_mode = 0x2601;
        } else if (tm == 1) {                /* D3DFOG_EXP */
            bias = 1.5f;
            scale = -density * (1.0f / (2.0f * 5.5452f));
            v->fog_mode = 0x0800;
        } else {                             /* D3DFOG_EXP2 */
            bias = 1.5f;
            scale = -density * (1.0f / (2.0f * 2.354824834249885f));
            v->fog_mode = 0x0801;
        }
        v->fog_param[0] = bias;
        v->fog_param[1] = scale;
    }
}

static void native_init(void);
static int g_on;
static int g_use_layout = -1;   /* step 1 (below) */

/* ---- the constants, in the order they are set ----

   The library hands each constant write here as it sends it: SetVertexShaderConstant and
   ShadowVertexShaderState, the fixed-function table SetShaderConstantMode loads, the passthrough
   program's c[0] and c[1], and the viewport's c[58] and c[59] from CommonSetViewport (vshader.cpp,
   state.cpp). p63-p65 added the reserved ones at the draws instead, worked out from the state
   then, and the image kept a stale c[58] at fixed-function draws, whose state sets only c[59].
   The executor's thread applies the log, up to each draw's place in it, to an image of its own
   with a generation per register as the executor keeps (the renderer sends a program only the
   registers changed since it last ran). Compared with the executor's constant memory at each
   draw. */
#define CLOG (1u << 20)              /* dwords: 4 MB */
static uint32_t *g_clog;
static volatile uint32_t g_cput;     /* dwords written, all told */
static uint32_t g_cget;              /* ...applied (the executor's thread) */
static float g_cimg[208][4];          /* the 192 constants, then the 16 attributes' current values */
static uint32_t g_aever;              /* attributes given a value so far */
static uint32_t g_cimg_gen[192], g_cimg_now = 0x80000000u;   /* far from the executor's generations:
                                                                 a program moving between the two gets all of them */
static int g_cimg_bad;               /* the log was overrun: the image is not to be trusted */
static uint32_t g_clast[208 * 4];   /* the game's thread: what the log last gave each register */
/* diagnosis (p65): who last wrote c[58] into the log, and constant writes from other threads */
static uint32_t g_c58_src, g_c58_at, g_cthread, g_cother;
static unsigned long g_cother_n;

static void clog_put_src(uint32_t first, const void *data, uint32_t n, uint32_t src);
#define clog_put(f, d, n) clog_put_src(f, d, n, 3)
static void clog_put_src(uint32_t first, const void *data, uint32_t n, uint32_t src)
{
    uint32_t p, i, t = (uint32_t)GetCurrentThreadId();
    const uint32_t *w = (const uint32_t *)data;
    if (!g_clog || !n || first >= 208 * 4) return;
    if (first + n > 208 * 4) n = 208 * 4 - first;
    if (!g_cthread) g_cthread = t;
    else if (t != g_cthread) {
        g_cother_n++;
        if (g_cother != t) {
            g_cother = t;
            port_log("native: constants written from thread %u as well as %u (source %u, c[%u..])\n", t,
                     g_cthread, src, first / 4);
        }
    }
    if (first <= 58 * 4 + 3 && first + n > 58 * 4) { g_c58_src = src; g_c58_at = g_cput; }
    memcpy(g_clast + first, w, n * 4);
    p = g_cput;
    g_clog[p & (CLOG - 1)] = first | (n << 16);
    for (i = 0; i < n; i++)
        g_clog[(p + 1 + i) & (CLOG - 1)] = w[i];
    g_cput = p + 1 + n;
}

void __cdecl port_native_constants(uint32_t first, const void *data, uint32_t dwords)
{
    if (g_on < 0)
        native_init();
    if (g_on > 0)
        clog_put_src(first, data, dwords, first == 60 * 4 && dwords == 12 ? 4 : 1);
}

/* The executor's thread: the writes up to `upto` into the image. */
static void clog_apply(uint32_t upto)
{
    while (g_cget != upto && !g_cimg_bad) {
        uint32_t h, first, n, i;
        if (g_cput - g_cget > CLOG) { g_cimg_bad = 1; port_log("native: the constant log was overrun\n"); break; }
        h = g_clog[g_cget & (CLOG - 1)];
        first = h & 0xFFFF; n = h >> 16;
        g_cimg_now++;
        for (i = 0; i < n; i++) {
            uint32_t d = first + i;
            ((uint32_t *)g_cimg)[d] = g_clog[(g_cget + 1 + i) & (CLOG - 1)];
            if (d < 192 * 4) g_cimg_gen[d >> 2] = g_cimg_now;
            else g_aever |= 1u << ((d - 192 * 4) >> 2);
        }
        g_cget += 1 + n;
    }
}

/* For the renderer: the registers changed after generation `since` (NvGlVsState.const_changed). */
static int native_const_changed(uint32_t since, uint32_t *lo, uint32_t *hi)
{
    uint32_t i, l = 192, h = 0;
    for (i = 0; i < 192; i++)
        if ((int32_t)(g_cimg_gen[i] - since) > 0) {
            if (i < l) l = i;
            h = i + 1;
        }
    *lo = l; *hi = h;
    return h > l;
}


/* ---- the shadow check ---- */

#define RING 8192
typedef struct { uint32_t tag, kind, ok, has_ps; NvGlState st; } Snap;
static Snap *g_ring;
static uint32_t g_seq;
static int g_on = -1;

/* the fields compared: name, offset, size in words, and which group (1: only with a pixel shader) */
typedef struct { const char *name; uint32_t off, words, ps_only; unsigned long bad, seen; uint32_t shown; } Field;
#define FLD(n, w, ps) { #n, offsetof(NvGlState, n), w, ps, 0, 0, 0 }
static Field g_f[] = {
    FLD(surf_va, 1, 0), FLD(bpp, 1, 0), FLD(pitch, 1, 0), FLD(width, 1, 0), FLD(height, 1, 0),
    FLD(surf_has_alpha, 1, 0), FLD(clip_x, 1, 0), FLD(clip_y, 1, 0), FLD(clip_w, 1, 0), FLD(clip_h, 1, 0),
    FLD(zeta_key, 1, 0), FLD(zmax, 1, 0),
    FLD(depth_test, 1, 0), FLD(depth_func, 1, 0), FLD(depth_mask, 1, 0),
    FLD(stencil_test, 1, 0), FLD(stencil_wmask, 1, 0), FLD(stencil_func, 1, 0), FLD(stencil_ref, 1, 0),
    FLD(stencil_mask, 1, 0), FLD(stencil_fail, 1, 0), FLD(stencil_zfail, 1, 0), FLD(stencil_zpass, 1, 0),
    FLD(blend_enable, 1, 0), FLD(blend_sfactor, 1, 0), FLD(blend_dfactor, 1, 0), FLD(blend_equation, 1, 0),
    FLD(blend_color, 1, 0), FLD(color_mask, 1, 0),
    FLD(cull_enable, 1, 0), FLD(cull_face, 1, 0), FLD(front_face, 1, 0),
    FLD(poly_offset, 1, 0), FLD(poly_factor, 1, 0), FLD(poly_units, 1, 0),
    FLD(alpha_test, 1, 0), FLD(alpha_func, 1, 0), FLD(alpha_ref, 1, 0),
    FLD(fog_color, 4, 0),
    FLD(rc.color_icw, 8, 0), FLD(rc.alpha_icw, 8, 0), FLD(rc.color_ocw, 8, 0), FLD(rc.alpha_ocw, 8, 0),
    FLD(rc.factor0, 8, 0), FLD(rc.factor1, 8, 0), FLD(rc.final0, 1, 0), FLD(rc.final1, 1, 0),
    FLD(rc.final_c0, 1, 1), FLD(rc.final_c1, 1, 1), FLD(rc.control, 1, 0), FLD(rc.other_input, 1, 1),
    FLD(clip_plane_mode, 1, 1), FLD(ws_box, 1, 0), FLD(sclip_w, 1, 0),
};
#define NF (sizeof g_f / sizeof g_f[0])

/* the texture stages: valid always; the rest when both have a texture (pitch only for a linear
   one, the palette only for a paletted one: the executor keeps the last value otherwise) */
typedef struct { const char *name; uint32_t off; unsigned long bad[4], seen[4]; uint32_t shown; } TexField;
#define TFLD(n) { #n, offsetof(NvGlTexture, n), {0}, {0}, 0 }
static TexField g_tf[] = {
    TFLD(valid), TFLD(offset), TFLD(width), TFLD(height), TFLD(pitch), TFLD(color), TFLD(palette),
    TFLD(levels), TFLD(filter), TFLD(addr_u), TFLD(addr_v), TFLD(cube), TFLD(normalised), TFLD(bytes),
    TFLD(face_stride),
};
#define NTF (sizeof g_tf / sizeof g_tf[0])
static unsigned long g_compared, g_untagged, g_lost, g_draws, g_nostate, g_ps_draws;
static unsigned long g_kind[6];
static unsigned long g_next_report = 2000;

static void vreport(void);
static void ireport(void);
static void creport(void);
static void freport(void);
static void report(const char *why)
{
    unsigned i, clean = 0;
    port_log("native: %s: %lu game draws (UP %lu, indexed UP %lu, arrays %lu, indexed %lu, begin/end %lu),"
             " %lu decoded draws compared (%lu with a pixel shader), %lu without a tag, %lu tags too old,"
             " %lu draws with no state taken\n", why, g_draws, g_kind[1], g_kind[2], g_kind[3], g_kind[4],
             g_kind[5], g_compared, g_ps_draws, g_untagged, g_lost, g_nostate);
    for (i = 0; i < NF; i++) {
        if (!g_f[i].seen) continue;
        if (!g_f[i].bad) { clean++; continue; }
        port_log("  native: %-18s differs in %lu of %lu\n", g_f[i].name, g_f[i].bad, g_f[i].seen);
    }
    {
        unsigned st, tclean = 0, tseen = 0;
        for (i = 0; i < NTF; i++)
            for (st = 0; st < 4; st++) {
                if (!g_tf[i].seen[st]) continue;
                tseen++;
                if (!g_tf[i].bad[st]) { tclean++; continue; }
                port_log("  native: tex%u.%-12s differs in %lu of %lu\n", st, g_tf[i].name, g_tf[i].bad[st],
                         g_tf[i].seen[st]);
            }
        port_log("  native: %u of %u fields matched every draw, and %u of %u texture stage fields\n", clean,
                 (unsigned)NF, tclean, tseen);
    }
    vreport();
    ireport();
    creport();
    freport();
}

static void at_exit(void) { if (g_on > 0 && g_draws) report("at exit"); }

static void observe(const NvGlState *dec, uint32_t tag)
{
    const Snap *s;
    unsigned i;
    if (!tag) { g_untagged++; return; }
    s = &g_ring[tag % RING];
    if (s->tag != tag) { g_lost++; return; }
    if (!s->ok) { g_nostate++; return; }
    g_compared++;
    if (s->has_ps) g_ps_draws++;
    for (i = 0; i < NF; i++) {
        Field *f = &g_f[i];
        const uint32_t *a, *b;
        if (f->ps_only && !(s->has_ps && dec->rc_seen)) continue;
        a = (const uint32_t *)((const uint8_t *)&s->st + f->off);
        b = (const uint32_t *)((const uint8_t *)dec + f->off);
        f->seen++;
        if (!memcmp(a, b, f->words * 4)) continue;
        f->bad++;
        if (f->shown < 4) {
            unsigned k;
            char buf[200];
            int n = 0;
            f->shown++;
            for (k = 0; k < f->words && n < 180; k++)
                if (a[k] != b[k])
                    n += snprintf(buf + n, sizeof buf - n, " [%u] native %08x decoded %08x", k, a[k], b[k]);
            port_log("native: draw %u (kind %u): %s:%s\n", tag, s->kind, f->name, buf);
        }
    }
    for (i = 0; i < 4; i++) {
        const NvGlTexture *a = &s->st.tex[i], *b = &dec->tex[i];
        unsigned k;
        for (k = 0; k < NTF; k++) {
            TexField *f = &g_tf[k];
            uint32_t va = *(const uint32_t *)((const uint8_t *)a + f->off);
            uint32_t vb = *(const uint32_t *)((const uint8_t *)b + f->off);
            if (k > 0 && !(a->valid && b->valid)) break;
            if (k == 4 && a->normalised) continue;           /* pitch */
            if (k == 6 && a->color != 0x0B) continue;        /* palette */
            f->seen[i]++;
            if (va == vb) continue;
            f->bad[i]++;
            if (f->shown < 6) {
                f->shown++;
                port_log("native: draw %u (kind %u): tex%u.%s: native %08x decoded %08x (format %02x, %ux%u)\n",
                         tag, s->kind, i, f->name, va, vb, b->color, b->width, b->height);
            }
        }
    }
    if (g_compared == g_next_report) {
        report("so far");
        g_next_report *= 10;
    }
}

/* the vertex side: one entry per thing compared */
enum { V_MODE, V_NINS, V_PROG, V_CONST, V_ATTR, V_STRIDE, V_OFFSET, V_FOGON, V_FOGMODE, V_FOGBIAS,
       V_FOGSCALE, V_SKIN, V_MV, V_COMPOSITE, V_INVMV, V_TEXMATON, V_TEXMAT, V_TEXGEN, V_TEXPLANE,
       V_LIGHTING, V_LIGHTSETUP, V_AMBIENT, V_LIGHTCOLOUR, V_LIGHTPLACE, V_VIEWPORT, V_PASSCONST, V_PRIM, V_COUNT, V_INDICES, V_VDATA, V_CIMAGE, V_N };
static const char *const g_vname[V_N] = {
    "mode", "program length", "program", "constants", "attr type/size", "attr stride", "attr offset",
    "fog enable", "fog mode", "fog bias", "fog scale",
    "skin mode", "model-view", "composite", "inverse mv", "texmat on", "texmat", "texgen", "texgen plane",
    "lighting", "light setup", "ambient", "light colour", "light place", "viewport c58/59",
    "passthrough c0/1", "primitive", "index count", "indices", "vertex data", "constant image",
};
static unsigned long g_vff, g_vff_direct;
static unsigned long g_used, g_used_vs, g_not_used;   /* stage 2 (below) */
static int g_use_consts = -1;
static unsigned long g_cused_draws;
static unsigned long g_vbad[V_N], g_vseen[V_N], g_vcompared, g_vpass, g_vlost;
static uint32_t g_vshown[V_N];
static VSnap *g_vring;

static void vnote(int f, int same, uint32_t tag, uint32_t kind, const char *fmt, ...)
{
    g_vseen[f]++;
    if (same) return;
    g_vbad[f]++;
    if (g_vshown[f] < 6) {
        char buf[200];
        va_list ap;
        g_vshown[f]++;
        va_start(ap, fmt);
        vsnprintf(buf, sizeof buf, fmt, ap);
        va_end(ap);
        port_log("native: draw %u (kind %u): vertex %s: %s\n", tag, kind, g_vname[f], buf);
    }
}

static void vreport(void)
{
    unsigned i, clean = 0, seen = 0;
    port_log("  native: vertex side: %lu draws compared, %lu with the passthrough program, %lu fixed function"
             " (%lu after SetModelView), %lu tags too old\n", g_vcompared, g_vpass, g_vff, g_vff_direct, g_vlost);
    for (i = 0; i < V_N; i++) {
        if (!g_vseen[i]) continue;
        seen++;
        if (!g_vbad[i]) { clean++; continue; }
        port_log("  native: vertex %-15s differs in %lu of %lu\n", g_vname[i], g_vbad[i], g_vseen[i]);
    }
    port_log("  native: %u of %u vertex fields matched every draw\n", clean, seen);
    if (g_cother_n)
        port_log("  native: %lu constant writes from a second thread\n", g_cother_n);
    port_log("  native: %lu draws drawn with Direct3D's state (%lu with its vertex state too, %lu with its"
             " constants), %lu with the decoded state\n", g_used, g_used_vs, g_cused_draws, g_not_used);
}

/* n words of a and b: equal, or a note naming the first that differs */
static void vcmpw(int f, const void *pa, const void *pb, unsigned n, uint32_t tag, uint32_t k, const char *what,
                  int idx)
{
    const uint32_t *a = (const uint32_t *)pa, *b = (const uint32_t *)pb;
    unsigned i;
    for (i = 0; i < n && a[i] == b[i]; i++) ;
    if (i == n) { vnote(f, 1, tag, k, ""); return; }
    {
        float fa, fb;
        memcpy(&fa, &a[i], 4); memcpy(&fb, &b[i], 4);
        vnote(f, 0, tag, k, "%s %d [%u]: native %08x (%g) decoded %08x (%g)", what, idx, i, a[i], fa, b[i], fb);
    }
}

static void observe_ff(const VSnap *v, const NvGlVsState *vs, uint32_t tag, uint32_t k)
{
    static const float ident[16] = { 1,0,0,0, 0,1,0,0, 0,0,1,0, 0,0,0,1 };
    const PortFF *ff = &v->ff;
    unsigned i;
    g_vff++;
    vnote(V_SKIN, (uint32_t)vs->ff.skin_mode == ff->skin, tag, k, "native %u decoded %d", ff->skin, vs->ff.skin_mode);
    if (!ff->matrices) g_vff_direct++;
    else {
        vcmpw(V_MV, ff->mv[0], vs->ff.mv[0], 16, tag, k, "matrix", 0);
        if (ff->skin)
            for (i = 1; i < 4; i++) vcmpw(V_MV, ff->mv[i], vs->ff.mv[i], 16, tag, k, "matrix", (int)i);
        vcmpw(V_COMPOSITE, ff->composite, vs->ff.composite, 16, tag, k, "matrix", 0);
        if (ff->inverse == 1) vcmpw(V_INVMV, ff->inv_mv0, vs->ff.inv_mv0, 12, tag, k, "matrix", 0);
    }
    for (i = 0; i < 4; i++) {
        uint32_t on = ff->texmat_on[i] != 0;
        vnote(V_TEXMATON, on == (uint32_t)vs->ff.texmat_on[i], tag, k, "stage %u: native %u decoded %d", i, on,
              vs->ff.texmat_on[i]);
        if (ff->texmat_on[i] == 1 && vs->ff.texmat_on[i])
            vcmpw(V_TEXMAT, ff->texmat[i], vs->ff.texmat[i], 16, tag, k, "stage", (int)i);
        vcmpw(V_TEXGEN, ff->texgen[i], vs->ff.texgen[i], 3, tag, k, "stage", (int)i);
        vcmpw(V_TEXPLANE, ident, vs->ff.texplane[i], 16, tag, k, "stage", (int)i);
    }
    vnote(V_LIGHTING, ff->lighting == (uint32_t)(vs->ff.lighting != 0), tag, k, "native %u decoded %d",
          ff->lighting, vs->ff.lighting);
    if (!ff->lighting || !vs->ff.lighting) return;
    vnote(V_LIGHTSETUP, ff->specular_on == vs->ff.specular_on && ff->color_material == vs->ff.color_material
          && ff->enable_mask == vs->ff.light_enable, tag, k,
          "specular %u/%u, colour material %x/%x, lights %x/%x (native/decoded)", ff->specular_on,
          vs->ff.specular_on, ff->color_material, vs->ff.color_material, ff->enable_mask, vs->ff.light_enable);
    vcmpw(V_AMBIENT, ff->scene_ambient, vs->ff.scene_ambient, 3, tag, k, "scene", 0);
    vcmpw(V_AMBIENT, ff->emission, vs->ff.emission, 3, tag, k, "emission", 0);
    vcmpw(V_AMBIENT, &ff->mat_alpha, &vs->ff.mat_alpha, 1, tag, k, "alpha", 0);
    for (i = 0; i < ff->nlights; i++) {
        uint32_t type = (ff->enable_mask >> (2 * i)) & 3;
        vcmpw(V_LIGHTCOLOUR, ff->l_amb[i], vs->ff.l_amb[i], 3, tag, k, "ambient of light", (int)i);
        vcmpw(V_LIGHTCOLOUR, ff->l_dif[i], vs->ff.l_dif[i], 3, tag, k, "diffuse of light", (int)i);
        vcmpw(V_LIGHTCOLOUR, ff->l_spc[i], vs->ff.l_spc[i], 3, tag, k, "specular of light", (int)i);
        vcmpw(V_LIGHTPLACE, &ff->l_range[i], &vs->ff.l_range[i], 1, tag, k, "range of light", (int)i);
        if (type == 1) {
            vcmpw(V_LIGHTPLACE, ff->l_half[i], vs->ff.l_half[i], 3, tag, k, "half vector of light", (int)i);
            vcmpw(V_LIGHTPLACE, ff->l_dir[i], vs->ff.l_dir[i], 3, tag, k, "direction of light", (int)i);
        } else {
            vcmpw(V_LIGHTPLACE, ff->l_pos[i], vs->ff.l_pos[i], 3, tag, k, "position of light", (int)i);
            vcmpw(V_LIGHTPLACE, ff->l_att[i], vs->ff.l_att[i], 3, tag, k, "attenuation of light", (int)i);
        }
    }
}

static void observe_vertex(const NvGlVsState *vs, const uint32_t (*attr)[4], uint32_t prim, const uint32_t *idx,
                           uint32_t nidx, uint32_t tag)
{
    const VSnap *v;
    uint32_t i, k;
    if (!tag) return;
    v = &g_vring[tag % RING];
    if (v->tag != tag) { g_vlost++; return; }
    k = v->kind;
    g_vcompared++;
    if (v->kind >= 1 && v->kind <= 4) {    /* the primitive and its vertices */
        vnote(V_PRIM, v->prim == prim, tag, k, "native %u decoded %u", v->prim, prim);
        vnote(V_COUNT, v->count == nidx, tag, k, "native %u decoded %u", v->count, nidx);
        if (v->has_idx && v->count == nidx) {
            uint32_t h = hash_words(idx, nidx);
            vnote(V_INDICES, h == v->idx_hash, tag, k, "%u indices, the first native %u decoded %u", nidx,
                  v->first_idx, nidx ? idx[0] : 0);
        }
        if (v->has_vdata && v->count == nidx && nidx) {
            /* the same vertices now, when the executor draws them: a difference is the game having
               changed them after its call, which a draw made at the call would not see */
            uint32_t lo = 0xFFFFFFFFu, hi = 0, i, a = v->vdata_attr, h;
            for (i = 0; i < nidx; i++) { if (idx[i] < lo) lo = idx[i]; if (idx[i] > hi) hi = idx[i]; }
            h = vdata_hash(attr[a][0], attr[a][3], lo, hi);
            vnote(V_VDATA, h == v->vdata_hash, tag, k, "attr %u at %08x, vertices %u..%u (stride %u) changed"
                  " after the call", a, attr[a][0], lo, hi, attr[a][3]);
        }
    }
    if (vs->consts) {                    /* the reserved constants the library sets */
        const float *c = (const float *)vs->consts;
        if (v->rsv_set & 1) {
            vcmpw(V_VIEWPORT, &v->rsv[0], c + 58 * 4, 4, tag, k, "c", 58);
            vcmpw(V_VIEWPORT, &v->rsv[4], c + 59 * 4, 4, tag, k, "c", 59);
        } else if (v->rsv_set & 2)
            vcmpw(V_VIEWPORT, &v->rsv[4], c + 59 * 4, 4, tag, k, "c", 59);
        if (v->rsv_set & 4)
            vcmpw(V_PASSCONST, &v->rsv[8], c, 8, tag, k, "c", 0);
    }
    if (v->mode == 3) { g_vpass++; return; }
    vnote(V_MODE, v->mode == vs->mode, tag, k, "native %u decoded %d", v->mode, vs->mode);
    clog_apply(v->cpos);
    if (v->mode == (uint8_t)vs->mode && vs->consts && !g_cimg_bad) {
        const uint32_t *a = (const uint32_t *)g_cimg, *b = (const uint32_t *)vs->consts;
        char list[120];
        unsigned nl = 0, nreg = 0, first = 0xFFFF;
        list[0] = 0;
        for (i = 0; i < 192; i++)
            if (memcmp(a + i * 4, b + i * 4, 16)) {
                if (first == 0xFFFF) first = i;
                nreg++;
                if (nl < sizeof list - 8) nl += (unsigned)snprintf(list + nl, sizeof list - nl, " %u", i);
            }
        if (!nreg) vnote(V_CIMAGE, 1, tag, k, "");
        else {
            float fa[4], fb[4];
            memcpy(fa, a + first * 4, 16); memcpy(fb, b + first * 4, 16);
            vnote(V_CIMAGE, 0, tag, k, "%u registers differ:%s; c[%u] native (%g %g %g %g) decoded (%g %g %g %g);"
                  " reserved set %u (%g %g), c[58] last logged (%g %g) by source %u at %u, this draw at %u",
                  nreg, list, first, fa[0], fa[1], fa[2], fa[3], fb[0], fb[1], fb[2], fb[3], v->rsv_set, v->rsv[0],
                  v->rsv[1], v->c58_last[0], v->c58_last[1], v->c58_src, v->c58_at, v->cpos);
        }
    }
    if (v->mode == NV_GL_VS_PROGRAM && vs->mode == NV_GL_VS_PROGRAM) {
        uint32_t h = hash_words(vs->prog ? &vs->prog[0][0] : NULL, vs->prog ? (size_t)vs->nins * 4 : 0);
        vnote(V_NINS, v->nins == vs->nins, tag, k, "native %u decoded %d", v->nins, vs->nins);
        if (v->nins == vs->nins)
            vnote(V_PROG, v->prog_hash == h, tag, k, "%u instructions, hash native %08x decoded %08x",
                  v->nins, v->prog_hash, h);
        for (i = 0; i < VS_GROUPS; i++) {
            uint32_t hc = hash_words((const uint32_t *)vs->consts + (96 + i * 8) * 4, 32);
            vnote(V_CONST, v->const_hash[i] == hc, tag, k, "c[%u..%u]", 96 + i * 8, 103 + i * 8);
        }
    }
    if (v->mode == NV_GL_VS_FF && vs->mode == NV_GL_VS_FF)
        observe_ff(v, vs, tag, k);
    if (v->layout) {
        for (i = 0; i < 16; i++) {
            uint32_t t = v->fmt[i] & 15, n = (v->fmt[i] >> 4) & 15, str = (v->fmt[i] >> 8) & 0xFF;
            vnote(V_ATTR, attr[i][1] == t && attr[i][2] == n, tag, k,
                  "attr %u: native type %u size %u, decoded type %u size %u", i, t, n, attr[i][1], attr[i][2]);
            if (v->layout < 2 || !n) continue;
            vnote(V_STRIDE, attr[i][3] == str, tag, k, "attr %u: native %u decoded %u", i, str, attr[i][3]);
            if (v->has_off & (1u << i))
                vnote(V_OFFSET, attr[i][0] == v->off[i], tag, k, "attr %u: native %08x decoded %08x", i,
                      v->off[i], attr[i][0]);
        }
    }
    vnote(V_FOGON, v->fog_enable == (vs->fog_enable != 0), tag, k, "native %d decoded %d", v->fog_enable,
          vs->fog_enable);
    if (v->fog_enable && vs->fog_enable) {
        uint32_t a, b;
        vnote(V_FOGMODE, v->fog_mode == vs->fog_mode, tag, k, "native %x decoded %x", v->fog_mode, vs->fog_mode);
        memcpy(&a, &v->fog_param[0], 4); memcpy(&b, &vs->fog_param[0], 4);
        vnote(V_FOGBIAS, a == b, tag, k, "native %g decoded %g", v->fog_param[0], vs->fog_param[0]);
        memcpy(&a, &v->fog_param[1], 4); memcpy(&b, &vs->fog_param[1], 4);
        vnote(V_FOGSCALE, a == b, tag, k, "native %g decoded %g", v->fog_param[1], vs->fog_param[1]);
    }
}

/* ---- stage 2: the decoder draws with the native state ----

   For each tagged draw the executor's own state is replaced by the one taken from Direct3D: the
   fields the shadow check compares, the textures, and on the vertex side the program (from the
   packed copy above), the fixed-function matrices, texture coordinates and lights, and the fog.
   What stays the executor's: the vertex arrays and constants (it streams those to the GPU), the
   values the check does not compare because the library leaves them stale (a swizzled texture's
   pitch, a palette that is not used, a singular matrix's inverse) and the executor's own
   adjustments made after it (widescreen, the HUD, the sun). RECOMP_D3D_NATIVE_DRAW=0: off. */
static int g_use = -1, g_no_ff_light;

static int native_state(uint32_t tag, NvGlState *st, NvGlVsState *vs)
{
    const Snap *s;
    const VSnap *v;
    NvGlState n;
    unsigned i;
    if (!g_use || !tag) return 0;
    s = &g_ring[tag % RING];
    if (s->tag != tag || !s->ok) { g_not_used++; return 0; }
    n = s->st;                                   /* copied first, checked after: the game may */
    if (s->tag != tag) { g_not_used++; return 0; }   /* be writing the slot for a newer draw */
    for (i = 0; i < NF; i++) {
        const Field *f = &g_f[i];
        if (f->ps_only && !(s->has_ps && st->rc_seen)) continue;
        memcpy((uint8_t *)st + f->off, (const uint8_t *)&n + f->off, f->words * 4);
    }
    for (i = 0; i < 4; i++) {
        NvGlTexture t = n.tex[i];
        if (t.valid && st->tex[i].valid) {
            if (t.normalised) t.pitch = st->tex[i].pitch;
            if (t.color != 0x0B) t.palette = st->tex[i].palette;
        }
        st->tex[i] = t;
    }
    g_used++;
    if (!vs) return 1;
    v = &g_vring[tag % RING];
    if (v->tag != tag || v->mode != (uint8_t)vs->mode) return 1;
    if (g_use_consts < 0) {
        const char *e = getenv("RECOMP_D3D_NATIVE_CONSTANTS");
        g_use_consts = !(e && e[0] == '0');
        port_log("native: vertex constants from the game's calls (%s)\n",
                 g_use_consts ? "RECOMP_D3D_NATIVE_CONSTANTS=0 for the executor's" : "off");
    }
    clog_apply(v->cpos);
    if (g_use_consts && !g_cimg_bad && vs->consts) {
        vs->consts = &g_cimg[0][0];
        vs->const_gen = g_cimg_now;
        vs->const_changed = native_const_changed;
        g_cused_draws++;
    }
    if (v->mode == NV_GL_VS_PROGRAM) {
        const Prog *p;
        if (v->prog == 0xFFFF) return 1;
        p = &g_progs[v->prog];
        if (p->hash != v->prog_hash || p->n != v->nins) return 1;
        vs->prog = (const uint32_t (*)[4])p->w;
        vs->nins = (int)p->n;
        vs->prog_gen = p->gen;
    } else {
        PortFF ff = v->ff;
        vs->ff.skin_mode = (int32_t)ff.skin;
        if (ff.matrices) {
            memcpy(vs->ff.mv[0], ff.mv[0], sizeof vs->ff.mv[0]);
            if (ff.skin) memcpy(vs->ff.mv[1], ff.mv[1], 3 * sizeof vs->ff.mv[0]);
            memcpy(vs->ff.composite, ff.composite, sizeof vs->ff.composite);
            if (ff.inverse == 1) memcpy(vs->ff.inv_mv0, ff.inv_mv0, sizeof ff.inv_mv0);
        }
        for (i = 0; i < 4; i++) {
            static const float ident[16] = { 1,0,0,0, 0,1,0,0, 0,0,1,0, 0,0,0,1 };
            vs->ff.texmat_on[i] = ff.texmat_on[i] != 0;
            if (ff.texmat_on[i] == 1) memcpy(vs->ff.texmat[i], ff.texmat[i], sizeof vs->ff.texmat[i]);
            vs->ff.texgen[i][0] = (int32_t)ff.texgen[i][0];
            vs->ff.texgen[i][1] = (int32_t)ff.texgen[i][1];
            vs->ff.texgen[i][2] = (int32_t)ff.texgen[i][2];
            memcpy(vs->ff.texplane[i], ident, sizeof ident);
        }
        vs->ff.lighting = ff.lighting && !g_no_ff_light;
        if (vs->ff.lighting) {
            memcpy(vs->ff.scene_ambient, ff.scene_ambient, 12);
            memcpy(vs->ff.emission, ff.emission, 12);
            vs->ff.mat_alpha = ff.mat_alpha;
            vs->ff.color_material = ff.color_material;
            vs->ff.light_enable = ff.enable_mask;
            vs->ff.specular_on = ff.specular_on;
            for (i = 0; i < ff.nlights; i++) {
                memcpy(vs->ff.l_amb[i], ff.l_amb[i], 12);
                memcpy(vs->ff.l_dif[i], ff.l_dif[i], 12);
                memcpy(vs->ff.l_spc[i], ff.l_spc[i], 12);
                vs->ff.l_range[i] = ff.l_range[i];
                if (((ff.enable_mask >> (2 * i)) & 3) == 1) {
                    memcpy(vs->ff.l_half[i], ff.l_half[i], 12);
                    memcpy(vs->ff.l_dir[i], ff.l_dir[i], 12);
                } else {
                    memcpy(vs->ff.l_pos[i], ff.l_pos[i], 12);
                    memcpy(vs->ff.l_att[i], ff.l_att[i], 12);
                }
            }
        }
    }
    vs->fog_enable = v->fog_enable;
    if (v->fog_enable) {
        vs->fog_mode = v->fog_mode;
        vs->fog_param[0] = v->fog_param[0];
        vs->fog_param[1] = v->fog_param[1];
    }
    if (v->tag != tag) return 1;                 /* overwritten meanwhile: too late to undo; counted */
    g_used_vs++;
    return 1;
}

/* ---- clears ----

   D3D's Clear hands each rectangle it clears here (XDK/D3D/clear.cpp): the flags, the colour in the
   target's format, the depth and stencil word and the rectangle, as it pushes them. The colour,
   depth and stencil are turned into the units the executor's clear takes, the surface is the one
   build_state takes for a draw, and the executor's clear is compared with it and then replaced by
   it. RECOMP_D3D_NATIVE_DRAW=0 keeps the executor's. */
#define CRING 1024
typedef struct { uint32_t tag, ok; NvGlState st; NvGlClearOp c; } CSnap;
static CSnap *g_cring;
static uint32_t g_cseq;
static unsigned long g_cdraws, g_ccompared, g_cused, g_cuntagged, g_clost;
enum { C_SURFACE, C_CLIP, C_ZETA, C_FLAGS, C_COLOUR, C_DEPTH, C_STENCIL, C_RECT, C_N };
static const char *const g_cname[C_N] = { "surface", "clip", "depth buffer", "flags", "colour", "depth",
                                          "stencil", "rectangle" };
static unsigned long g_cbad[C_N], g_cseen[C_N];
static uint32_t g_cshown[C_N];

static void cnote(int f, int same, uint32_t tag, const char *fmt, ...)
{
    g_cseen[f]++;
    if (same) return;
    g_cbad[f]++;
    if (g_cshown[f] < 6) {
        char buf[200];
        va_list ap;
        g_cshown[f]++;
        va_start(ap, fmt);
        vsnprintf(buf, sizeof buf, fmt, ap);
        va_end(ap);
        port_log("native: clear %u: %s: %s\n", tag, g_cname[f], buf);
    }
}

static void creport(void)
{
    unsigned i, clean = 0, seen = 0;
    port_log("  native: clears: %lu asked for, %lu compared, %lu done with Direct3D's values, %lu without a tag,"
             " %lu tags too old\n", g_cdraws, g_ccompared, g_cused, g_cuntagged, g_clost);
    for (i = 0; i < C_N; i++) {
        if (!g_cseen[i]) continue;
        seen++;
        if (!g_cbad[i]) { clean++; continue; }
        port_log("  native: clear %-12s differs in %lu of %lu\n", g_cname[i], g_cbad[i], g_cseen[i]);
    }
    port_log("  native: %u of %u clear fields matched every clear\n", clean, seen);
}

static void native_init(void);
static void native_flip(uint32_t tag, uint32_t *surf_va, uint32_t *pitch);
static int native_vertices(uint32_t tag, uint32_t *prim, uint32_t *idx, uint32_t max, uint32_t *n);
static int native_layout(uint32_t tag, uint32_t (*attr)[4], int *mode, const uint32_t (**prog)[4], int *nins,
                         uint32_t *need, float (*cval)[4], uint32_t *cever);
static int native_clear(uint32_t tag, NvGlState *st, NvGlClearOp *op);

uint32_t __cdecl port_native_clear(void *dev, uint32_t flags, uint32_t color, uint32_t zs, uint32_t rh,
                                   uint32_t rv)
{
    CSnap *c;
    if (g_on < 0)
        native_init();
    if (g_on <= 0 || !g_cring)
        return 0;
    g_cdraws++;
    if (++g_cseq > 0x00FFFFFFu) g_cseq = 1;
    c = &g_cring[g_cseq % CRING];
    c->tag = g_cseq;
    c->ok = build_state(dev, &c->st);
    c->c.param = flags;
    c->c.argb = color;
    /* the executor's own widening of a 5:6:5 clear colour */
    if (c->st.bpp == 2 && !(color & 0xFFFF0000u)) {
        uint32_t r = (color >> 11) & 31, g = (color >> 5) & 63, b = color & 31;
        c->c.argb = 0xFF000000u | (((r << 3) | (r >> 2)) << 16) | (((g << 2) | (g >> 4)) << 8)
                  | ((b << 3) | (b >> 2));
    }
    c->c.z = c->st.zmax == 65535.0f ? (float)(zs & 0xFFFF) : (float)(zs >> 8);
    c->c.stencil = zs & 0xFF;
    c->c.rect = 1;
    c->c.x0 = (int)(rh & 0xFFFF); c->c.x1 = (int)(rh >> 16);
    c->c.y0 = (int)(rv & 0xFFFF); c->c.y1 = (int)(rv >> 16);
    return 0x7E000000u | g_cseq;
}

static int native_clear(uint32_t tag, NvGlState *st, NvGlClearOp *op)
{
    CSnap n;
    const CSnap *c;
    if (!tag) { g_cuntagged++; return 0; }
    c = &g_cring[tag % CRING];
    n = *c;
    if (c->tag != tag || n.tag != tag) { g_clost++; return 0; }
    if (!n.ok) return 0;
    g_ccompared++;
    cnote(C_SURFACE, n.st.surf_va == st->surf_va && n.st.bpp == st->bpp && n.st.pitch == st->pitch
          && n.st.width == st->width && n.st.height == st->height && n.st.surf_has_alpha == st->surf_has_alpha,
          tag, "native %08x %ubpp pitch %u %ux%u, decoded %08x %ubpp pitch %u %ux%u", n.st.surf_va, n.st.bpp,
          n.st.pitch, n.st.width, n.st.height, st->surf_va, st->bpp, st->pitch, st->width, st->height);
    cnote(C_CLIP, n.st.clip_x == st->clip_x && n.st.clip_y == st->clip_y && n.st.clip_w == st->clip_w
          && n.st.clip_h == st->clip_h, tag, "native %u,%u %ux%u decoded %u,%u %ux%u", n.st.clip_x, n.st.clip_y,
          n.st.clip_w, n.st.clip_h, st->clip_x, st->clip_y, st->clip_w, st->clip_h);
    cnote(C_ZETA, n.st.zeta_key == st->zeta_key && n.st.zmax == st->zmax, tag, "native %08x decoded %08x",
          n.st.zeta_key, st->zeta_key);
    cnote(C_FLAGS, n.c.param == op->param, tag, "native %x decoded %x", n.c.param, op->param);
    if (op->param & 0xF0)
        cnote(C_COLOUR, n.c.argb == op->argb, tag, "native %08x decoded %08x", n.c.argb, op->argb);
    if (op->param & 1)
        cnote(C_DEPTH, n.c.z == op->z, tag, "native %g decoded %g", n.c.z, op->z);
    if (op->param & 2)
        cnote(C_STENCIL, n.c.stencil == op->stencil, tag, "native %u decoded %u", n.c.stencil, op->stencil);
    cnote(C_RECT, op->rect && n.c.x0 == op->x0 && n.c.x1 == op->x1 && n.c.y0 == op->y0 && n.c.y1 == op->y1, tag,
          "native %d..%d, %d..%d decoded %d..%d, %d..%d%s", n.c.x0, n.c.x1, n.c.y0, n.c.y1, op->x0, op->x1, op->y0,
          op->y1, op->rect ? "" : " (none)");
    if (!g_use)
        return 0;
    st->surf_va = n.st.surf_va; st->bpp = n.st.bpp; st->pitch = n.st.pitch;
    st->width = n.st.width; st->height = n.st.height; st->surf_has_alpha = n.st.surf_has_alpha;
    st->clip_x = n.st.clip_x; st->clip_y = n.st.clip_y; st->clip_w = n.st.clip_w; st->clip_h = n.st.clip_h;
    st->zeta_key = n.st.zeta_key; st->zmax = n.st.zmax;
    *op = n.c;
    g_cused++;
    return 1;
}

static void native_init(void)
{
    const char *e = getenv("RECOMP_D3D_NATIVE");
    g_on = !(e && e[0] == '0');
    if (g_on) {
        g_ring = (Snap *)calloc(RING, sizeof(Snap));
        g_vring = (VSnap *)calloc(RING, sizeof(VSnap));
        g_progs = (Prog *)calloc(PROGS, sizeof(Prog));
        g_cring = (CSnap *)calloc(CRING, sizeof(CSnap));
        g_clog = (uint32_t *)malloc(CLOG * sizeof(uint32_t));
        { int a; for (a = 0; a < 16; a++) g_cimg[192 + a][3] = 1.0f; }   /* as the GPU resets them */
        if (!g_ring || !g_vring || !g_progs || !g_cring) g_on = 0;
    }
    if (g_on) {
        g_nv2a_draw_observer = observe;
        g_nv2a_vertex_observer = observe_vertex;
        e = getenv("RECOMP_D3D_NATIVE_DRAW");
        g_use = !(e && e[0] == '0');
        g_no_ff_light = getenv("RECOMP_NO_FF_LIGHTING") != NULL;
        if (g_use) g_nv2a_native_state = native_state;
        g_nv2a_native_clear = native_clear;
        g_nv2a_native_flip = native_flip;
        g_nv2a_native_vertices = native_vertices;
        g_nv2a_native_layout = native_layout;
        atexit(at_exit);
    }
    port_log("native: Direct3D's state checked against the decoded commands at each draw (%s)\n",
             g_on ? "RECOMP_D3D_NATIVE=0 turns it off" : "off");
    if (g_on)
        port_log("native: draws, clears and flips use the state taken from Direct3D (%s)\n",
                 g_use ? "RECOMP_D3D_NATIVE_DRAW=0 for the decoded state" : "off");
}

/* ---- flips ----

   D3D's Swap names the frame it shows: the render target it is called with, the frame the game
   just finished. The executor shows the surface last drawn into; the two are compared at its
   FLIP_STALL, and the executor then shows Swap's (RECOMP_D3D_NATIVE_FLIP=0: its own). p55 had
   them agree on every flip but the first eight: frames with no draw, where the last surface
   drawn into is still the previous frame's copy to the display buffer.

   Textures: the renderer decodes a texture from its own description (NvGlTexture, which here
   comes from Direct3D) through nv2a_exec_decode_gl_texture, no longer from the decoder's. */
#define FRING 64
typedef struct { uint32_t tag, ok, surf_va, pitch; } FSnap;
static FSnap g_fring[FRING];
static uint32_t g_fseq;
static unsigned long g_fasked, g_fcompared, g_fsame, g_fused, g_funtagged;
static uint32_t g_fshown;
static int g_use_flip = -1;   /* RECOMP_D3D_NATIVE_FLIP=0: the executor's choice */

uint32_t __cdecl port_native_flip(void *dev)
{
    FSnap *f;
    NvGlState st;
    if (g_on < 0)
        native_init();
    if (g_on <= 0)
        return 0;
    g_fasked++;
    if (++g_fseq > 0x00FFFFFFu) g_fseq = 1;
    f = &g_fring[g_fseq % FRING];
    f->tag = g_fseq;
    f->ok = build_state(dev, &st);
    f->surf_va = st.surf_va;
    f->pitch = st.pitch;
    return 0x7D000000u | g_fseq;
}

static void native_flip(uint32_t tag, uint32_t *surf_va, uint32_t *pitch)
{
    FSnap f;
    if (!tag) { g_funtagged++; return; }
    f = g_fring[tag % FRING];
    if (f.tag != tag || !f.ok) return;
    g_fcompared++;
    if (f.surf_va == *surf_va && f.pitch == *pitch)
        g_fsame++;
    else if (g_fshown < 8) {
        g_fshown++;
        port_log("native: flip %u: Swap shows %08x (pitch %u), the executor %08x (pitch %u)\n", tag, f.surf_va,
                 f.pitch, *surf_va, *pitch);
    }
    if (g_use_flip < 0) {
        const char *e = getenv("RECOMP_D3D_NATIVE_FLIP");
        g_use_flip = !(e && e[0] == '0');
    }
    if (!g_use || !g_use_flip || !f.surf_va) return;
    *surf_va = f.surf_va;
    *pitch = f.pitch;
    g_fused++;
}

static void freport(void)
{
    port_log("  native: flips: %lu swaps, %lu compared, %lu the same frame, %lu shown as Swap named it,"
             " %lu without a tag\n", g_fasked, g_fcompared, g_fsame, g_fused, g_funtagged);
}

/* ---- step 3: the draw's vertices from the call ----

   After SetStateVB, DrawVertices and DrawIndexedVertices ask port_native_draw_vertices whether the
   native path takes the draw's vertices. If it does, the call's indices are copied here (an
   indexed draw's; a vertex buffer draw's run is its start and count) and the library pushes one
   NO_OPERATION (0x7C and the draw's number) in place of BEGIN_END and the indices; the executor
   then draws with what native_vertices gives it. The vertex arrays are still set by SetStateVB
   (checked equal to Direct3D's at every draw since p50). RECOMP_D3D_NATIVE_VERTICES=0: off. */
#define IDX_RING (1u << 22)          /* indices kept for draws not yet drawn: 16 MB */
static uint32_t *g_idx;
static uint32_t g_idx_put;           /* indices written, all told (wraps with the ring) */
static int g_use_vertices = -1;
static unsigned long g_vtaken, g_vtoo_many, g_vlost_idx, g_vdrawn;

uint32_t __cdecl port_native_draw_vertices(uint32_t kind, uint32_t count, uint32_t start, const void *pindex)
{
    VSnap *v;
    if (g_on <= 0 || !g_use)
        return 0;
    if (g_use_vertices < 0) {
        const char *e = getenv("RECOMP_D3D_NATIVE_VERTICES");
        g_use_vertices = !(e && e[0] == '0');
        if (g_use_vertices && !g_idx) g_idx = (uint32_t *)malloc(IDX_RING * sizeof(uint32_t));
        if (!g_idx) g_use_vertices = 0;
        port_log("native: draws' vertices from the game's calls (%s)\n",
                 g_use_vertices ? "RECOMP_D3D_NATIVE_VERTICES=0 for the library's indices" : "off");
    }
    if (!g_use_vertices)
        return 0;
    v = &g_vring[g_seq % RING];
    if (v->tag != g_seq || v->kind != kind || !count)
        return 0;
    if (count > 131072u) { g_vtoo_many++; return 0; }
    if (kind == 4) {
        const uint16_t *w = (const uint16_t *)pindex;
        uint32_t i, p = g_idx_put;
        if (!w) return 0;
        for (i = 0; i < count; i++)
            g_idx[(p + i) & (IDX_RING - 1)] = w[i];
        v->idx_pos = p;
        g_idx_put = p + count;
    } else
        v->first_idx = start;
    v->count = count;
    v->taken = 1;
    g_vtaken++;
    return 0x7C000000u | g_seq;
}

static int native_vertices(uint32_t tag, uint32_t *prim, uint32_t *idx, uint32_t max, uint32_t *n)
{
    const VSnap *v = &g_vring[tag % RING];
    uint32_t i, count, pos, kind, first;
    if (v->tag != tag || !v->taken) return 0;
    count = v->count; pos = v->idx_pos; kind = v->kind; first = v->first_idx;
    *prim = v->prim;
    if (count > max) count = max;
    if (kind == 4) {
        if (g_idx_put - pos > IDX_RING) { g_vlost_idx++; return 0; }
        for (i = 0; i < count; i++)
            idx[i] = g_idx[(pos + i) & (IDX_RING - 1)];
        if (g_idx_put - pos > IDX_RING) { g_vlost_idx++; return 0; }   /* overwritten while copied */
    } else
        for (i = 0; i < count; i++)
            idx[i] = first + i;
    if (v->tag != tag) return 0;
    *n = count;
    g_vdrawn++;
    return 1;
}

static void ireport(void)
{
    if (g_use_layout > 0) {
        unsigned long d, nd, kd;
        nv2a_exec_native_stats(&d, &nd, &kd);
        unsigned long cd = 0;
        nv2a_exec_native_stats2(&cd);
        port_log("  native: layout: %lu draws on Direct3D's layout and program, inputs differing from the"
                 " decoded in %lu, the executor's own reading of the draw different in %lu, attribute values"
                 " differing in %lu\n", d, nd, kd, cd);
    }
    if (g_use_vertices > 0)
        port_log("  native: vertices: %lu draws took them from the call, %lu drawn so, %lu too many indices,"
                 " %lu indices overwritten before drawn\n", g_vtaken, g_vdrawn, g_vtoo_many, g_vlost_idx);
}


/* ---- step 1 of drawing without the push buffer: the draw's own description ----

   At a draw the native path holds the vertices of (0x7C), the executor's GPU vertex path takes
   the vertex arrays, the program and the inputs to fetch from here, not from the methods it
   decoded. The rest of its path (the vertex ring, the renderer, its picture adjustments) is
   unchanged. RECOMP_D3D_NATIVE_LAYOUT=0: the decoded ones. */

static uint32_t ff_need(const PortFF *ff)
{
    uint32_t need = (1u << 0) | (1u << 3) | (1u << 4) | (0xFu << 9), a;
    if (ff->skin) need |= 1u << 1;
    if (ff->lighting && !g_no_ff_light) need |= 1u << 2;
    for (a = 0; a < 4; a++)
        if (ff->texgen[a][0] == 0x2402 || ff->texgen[a][0] == 0x8511 || ff->texgen[a][0] == 0x8512)
            need |= 1u << 2;
    return need;
}

static int native_layout(uint32_t tag, uint32_t (*attr)[4], int *mode, const uint32_t (**prog)[4], int *nins,
                         uint32_t *need, float (*cval)[4], uint32_t *cever)
{
    const VSnap *v = &g_vring[tag % RING];
    uint32_t i;
    if (g_use_layout < 0) {
        const char *e = getenv("RECOMP_D3D_NATIVE_LAYOUT");
        g_use_layout = !(e && e[0] == '0');
        port_log("native: the executor's vertex path takes the draw's layout and program from Direct3D (%s)\n",
                 g_use_layout ? "RECOMP_D3D_NATIVE_LAYOUT=0 for the decoded ones" : "off");
    }
    if (!g_use_layout || v->tag != tag || v->layout != 2) return 0;
    if (v->mode == NV_GL_VS_PROGRAM) {
        const Prog *p;
        if (v->prog == 0xFFFF) return 0;
        p = &g_progs[v->prog];
        if (p->hash != v->prog_hash || p->n != v->nins || !p->n) return 0;
        *prog = (const uint32_t (*)[4])p->w;
        *nins = (int)p->n;
        *need = v->need;
    } else if (v->mode == NV_GL_VS_FF) {
        *prog = NULL;
        *nins = 0;
        *need = ff_need(&v->ff);
    } else
        return 0;
    for (i = 0; i < 16; i++) {
        uint32_t f = v->fmt[i];
        attr[i][0] = (v->has_off & (1u << i)) ? v->off[i] : 0;
        attr[i][1] = f & 15;
        attr[i][2] = (f >> 4) & 15;
        attr[i][3] = (f >> 8) & 0xFF;
    }
    clog_apply(v->cpos);                 /* the attributes' values as they stood at the call */
    memcpy(cval, &g_cimg[192][0], 16 * 4 * sizeof(float));
    *cever = g_aever;
    *mode = v->mode;
    return v->tag == tag;
}

uint32_t __cdecl port_native_draw(void *dev, uint32_t kind, uint32_t prim, uint32_t count, uint32_t start,
                                  const void *pindex)
{
    Snap *s;
    VSnap *v;
    if (g_on < 0)
        native_init();
    if (!g_on)
        return 0;
    g_draws++;
    if (kind < 6) g_kind[kind]++;
    if (++g_seq > 0x00FFFFFFu) g_seq = 1;
    s = &g_ring[g_seq % RING];
    s->tag = g_seq;
    s->kind = kind;
    s->ok = build_state(dev, &s->st);
    s->has_ps = DEV_PTR(dev, DEV_PIXELSHADER) != NULL;
    g_vring[g_seq % RING].tag = g_seq;
    g_vring[g_seq % RING].kind = kind;
    v = &g_vring[g_seq % RING];
    build_vertex(dev, kind, v);
    v->cpos = g_cput;
    v->need = v->mode == NV_GL_VS_PROGRAM
        ? nv2a_vsh_program_inputs((const uint32_t (*)[4])((uint8_t *)dev + DEV_VSSLOTS), DEV_U32(dev, DEV_VSSTART))
        : 0;
    v->c58_src = g_c58_src; v->c58_at = g_c58_at;
    memcpy(v->c58_last, g_clast + 58 * 4, 16);
    /* the vertices as the executor numbers them: a vertex buffer draw's run from StartVertex, an
       indexed draw's 16-bit indices (the base goes into the arrays' addresses) */
    v->prim = prim;
    v->count = count;
    v->taken = 0;
    v->has_idx = 0;
    if (kind == 3 || (kind == 4 && pindex)) {
        uint32_t h = 2166136261u, i;
        const uint16_t *w = (const uint16_t *)pindex;
        for (i = 0; i < count; i++)
            h = (h ^ (kind == 3 ? start + i : w[i])) * 16777619u;
        v->idx_hash = h;
        v->first_idx = count ? (kind == 3 ? start : w[0]) : 0;
        v->has_idx = 1;
    }
    v->has_vdata = 0;
    if (v->has_idx && count && v->layout == 2 && v->has_off) {
        uint32_t lo = 0xFFFFFFFFu, hi = 0, i, a = 0;
        const uint16_t *w = (const uint16_t *)pindex;
        if (kind == 3) { lo = start; hi = start + count - 1; }
        else for (i = 0; i < count; i++) { if (w[i] < lo) lo = w[i]; if (w[i] > hi) hi = w[i]; }
        while (!(v->has_off & (1u << a))) a++;
        v->vdata_attr = a;
        v->vdata_hash = vdata_hash(v->off[a], (v->fmt[a] >> 8) & 0xFF, lo, hi);
        v->has_vdata = 1;
    }
    return 0x7F000000u | g_seq;
}
