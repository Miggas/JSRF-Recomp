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

   What is taken so far: the colour and depth surfaces and their clip (multisampling, scissors),
   the raster state (depth, stencil, blend, colour mask, cull, alpha test, polygon offset), the fog
   colour, and the register combiners when a pixel shader is set (with the library's own final
   combiner when the shader leaves it). Textures, the fixed-function combiners and the vertex side follow.

   RECOMP_D3D_NATIVE=0 turns it off. */
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <windows.h>
#include "nv2a_gl.h"

void port_log(const char *fmt, ...);

extern uint32_t D3D__RenderState[];                 /* the library's render state array */
extern uint32_t g_nv2a_draw_tag;                    /* nv2a_pb_exec.c */
extern void (*g_nv2a_draw_observer)(const NvGlState *st, uint32_t tag);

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
#define DEV_PTR(d, off)   (*(void **)((uint8_t *)(d) + (off)))
#define DEV_U32(d, off)   (*(uint32_t *)((uint8_t *)(d) + (off)))
#define DEV_F32(d, off)   (*(float *)((uint8_t *)(d) + (off)))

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
    /* A pixel shader's combiner registers are render states 0-56, pushed as they are */
    st->rc_seen = DEV_PTR(dev, DEV_PIXELSHADER) != NULL;
    if (st->rc_seen) {
        for (i = 0; i < 8; i++) {
            st->rc.alpha_icw[i] = rs[0 + i];
            st->rc.factor0[i] = rs[10 + i];
            st->rc.factor1[i] = rs[18 + i];
            st->rc.alpha_ocw[i] = rs[26 + i];
            st->rc.color_icw[i] = rs[34 + i];
            st->rc.color_ocw[i] = rs[45 + i];
        }
        /* the final combiner is the shader's only when it uses the specular/fog stage; otherwise
           the library sets its own (fog, or diffuse plus specular) */
        if (DEV_U32(dev, DEV_SHADERSPECFOG)) {
            st->rc.final0 = rs[8];
            st->rc.final1 = rs[9];
        } else {
            if (rs[RS_FOGENABLE])
                st->rc.final0 = 0x130c0300u + (rs[RS_SPECULARENABLE] ? 0x20000u : 0);
            else
                st->rc.final0 = rs[RS_SPECULARENABLE] ? 0xeu : 0xcu;
            st->rc.final1 = 0x1c80u;
        }
        st->rc.final_c0 = rs[43];
        st->rc.final_c1 = rs[44];
        st->rc.control = rs[53];
        st->rc.other_input = rs[56];
        st->clip_plane_mode = rs[42];
    }
    return 1;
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
    FLD(rc.color_icw, 8, 1), FLD(rc.alpha_icw, 8, 1), FLD(rc.color_ocw, 8, 1), FLD(rc.alpha_ocw, 8, 1),
    FLD(rc.factor0, 8, 1), FLD(rc.factor1, 8, 1), FLD(rc.final0, 1, 1), FLD(rc.final1, 1, 1),
    FLD(rc.final_c0, 1, 1), FLD(rc.final_c1, 1, 1), FLD(rc.control, 1, 1), FLD(rc.other_input, 1, 1),
    FLD(clip_plane_mode, 1, 1), FLD(ws_box, 1, 0), FLD(sclip_w, 1, 0),
};
#define NF (sizeof g_f / sizeof g_f[0])
static unsigned long g_compared, g_untagged, g_lost, g_draws, g_nostate, g_ps_draws;
static unsigned long g_kind[6];
static unsigned long g_next_report = 2000;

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
    port_log("  native: %u of %u fields matched every draw\n", clean, (unsigned)NF);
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
    if (g_compared == g_next_report) {
        report("so far");
        g_next_report *= 10;
    }
}

uint32_t __cdecl port_native_draw(void *dev, uint32_t kind)
{
    Snap *s;
    if (g_on < 0) {
        const char *e = getenv("RECOMP_D3D_NATIVE");
        g_on = !(e && e[0] == '0');
        if (g_on) {
            g_ring = (Snap *)calloc(RING, sizeof(Snap));
            if (!g_ring) g_on = 0;
        }
        if (g_on) {
            g_nv2a_draw_observer = observe;
            atexit(at_exit);
        }
        port_log("native: Direct3D's state checked against the decoded commands at each draw (%s)\n",
                 g_on ? "RECOMP_D3D_NATIVE=0 turns it off" : "off");
    }
    if (!g_on)
        return 0;
    g_draws++;
    if (kind < 6) g_kind[kind]++;
    if (++g_seq > 0x00FFFFFFu) g_seq = 1;
    s = &g_ring[g_seq % RING];
    s->tag = g_seq;
    s->kind = kind;
    s->ok = build_state(dev, &s->st);
    s->has_ps = s->st.rc_seen;
    return 0x7F000000u | g_seq;
}
