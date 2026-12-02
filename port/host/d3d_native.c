/* port/host/d3d_native.c -- the draws, clears and flips, handed from the library to the executor.

   At each of the game's draws, clears and swaps the library calls in here (port_native_draw,
   port_native_clear, port_native_flip: XDK/D3D/draw.cpp, clear.cpp, present.cpp). The call's state
   is taken from Direct3D (d3d_state.c, d3d_vertex.c) and kept in a ring under a number, and the
   library pushes a NO_OPERATION with the number in place of what the executor would otherwise
   decode: 0x7F a draw, 0x7E a clear, 0x7D a swap, 0x7C a draw whose vertices are held here
   (port_native_draw_vertices, in place of BEGIN_END and the indices). When the executor reaches
   the number it takes the description from here through its g_nv2a_native_* hooks; a 0x7C draw
   goes from here to the renderer (d3d_draw.c), or back to the executor when it cannot.

   RECOMP_D3D_NATIVE=0: the executor's decoding of the commands throughout. */
#include <stddef.h>
#include <stdio.h>
#include <stdlib.h>
#include "d3d_native.h"

extern int (*g_nv2a_native_state)(uint32_t tag, NvGlState *st, NvGlVsState *vs);
extern int (*g_nv2a_native_clear)(uint32_t tag, NvGlState *st, NvGlClearOp *c);
extern void (*g_nv2a_native_flip)(uint32_t tag, uint32_t *surf_va, uint32_t *pitch);
extern int (*g_nv2a_native_draw)(uint32_t tag, uint32_t *tris);
extern int (*g_nv2a_native_vertices)(uint32_t tag, uint32_t *prim, uint32_t *idx, uint32_t max, uint32_t *n);
extern int (*g_nv2a_native_layout)(uint32_t tag, uint32_t (*attr)[4], int *mode, const uint32_t (**prog)[4],
                                   int *nins, uint32_t *need);

#define TAG_DRAW     0x7F000000u
#define TAG_CLEAR    0x7E000000u
#define TAG_FLIP     0x7D000000u
#define TAG_VERTICES 0x7C000000u
#define SEQ_MAX      0x00FFFFFFu

#define RING 8192                            /* draws not yet reached by the executor */
static NativeDraw *g_ring;
static uint32_t g_seq;

typedef struct { uint32_t tag, ok; NvGlState st; NvGlClearOp c; } Clear;
#define CRING 1024
static Clear *g_cring;
static uint32_t g_cseq;

typedef struct { uint32_t tag, ok, surf_va, pitch; } Flip;
#define FRING 64
static Flip g_fring[FRING];
static uint32_t g_fseq;

#define IDX_RING (1u << 22)                  /* indices of draws not yet drawn: 16 MB */
static uint32_t *g_idx;
static uint32_t g_idx_put;                   /* indices written, all told */

/* UP draws' vertices, copied at the call (the game's buffer is its own again once the call
   returns); a draw's copy is one piece, never across the end */
#define UP_RING  (4u << 20)
#define UP_CHUNK (UP_RING / 4)                /* the largest copy */
static uint8_t *g_up;
static volatile uint32_t g_up_put;           /* bytes written, all told (the game's thread) */

static int g_on = -1;
static unsigned long g_draws, g_lost, g_clears, g_flips, g_left;
static unsigned long g_why[D3DN_WHY];      /* draws at the 0x7C tag: drawn here, or why not */

static uint32_t next_seq(uint32_t *seq)
{
    if (++*seq > SEQ_MAX)
        *seq = 1;
    return *seq;
}

/* ---- the executor's side ---- */

/* The NvGlState fields taken from Direct3D: everything but what the executor still adjusts after
   (widescreen, the HUD); those marked 1 only with a pixel shader whose final combiner it saw */
typedef struct { uint16_t off, words, ps_only; } Field;
#define FLD(n, w, ps) { (uint16_t)offsetof(NvGlState, n), w, ps }
static const Field g_fields[] = {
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

/* The draw's NativeDraw, copied out: the game may be filling the slot for a newer draw */
static int take(uint32_t tag, NativeDraw *d)
{
    const NativeDraw *s = &g_ring[tag % RING];
    if (!tag || s->tag != tag)
        return 0;
    *d = *s;
    if (s->tag != tag) {
        g_lost++;
        return 0;
    }
    return 1;
}

static void vertex_ff(const PortFF *ff, NvGlVsState *vs)
{
    static const float ident[16] = { 1,0,0,0, 0,1,0,0, 0,0,1,0, 0,0,0,1 };
    unsigned i;
    vs->ff.skin_mode = (int32_t)ff->skin;
    if (ff->matrices) {
        memcpy(vs->ff.mv[0], ff->mv[0], sizeof vs->ff.mv[0]);
        if (ff->skin) memcpy(vs->ff.mv[1], ff->mv[1], 3 * sizeof vs->ff.mv[0]);
        memcpy(vs->ff.composite, ff->composite, sizeof vs->ff.composite);
        if (ff->inverse == 1) memcpy(vs->ff.inv_mv0, ff->inv_mv0, sizeof ff->inv_mv0);
    }
    for (i = 0; i < 4; i++) {
        vs->ff.texmat_on[i] = ff->texmat_on[i] != 0;
        if (ff->texmat_on[i] == 1) memcpy(vs->ff.texmat[i], ff->texmat[i], sizeof vs->ff.texmat[i]);
        vs->ff.texgen[i][0] = (int32_t)ff->texgen[i][0];
        vs->ff.texgen[i][1] = (int32_t)ff->texgen[i][1];
        vs->ff.texgen[i][2] = (int32_t)ff->texgen[i][2];
        memcpy(vs->ff.texplane[i], ident, sizeof ident);
    }
    vs->ff.lighting = ff->lighting;
    if (!ff->lighting)
        return;
    memcpy(vs->ff.scene_ambient, ff->scene_ambient, 12);
    memcpy(vs->ff.emission, ff->emission, 12);
    vs->ff.mat_alpha = ff->mat_alpha;
    vs->ff.color_material = ff->color_material;
    vs->ff.light_enable = ff->enable_mask;
    vs->ff.specular_on = ff->specular_on;
    for (i = 0; i < ff->nlights; i++) {
        memcpy(vs->ff.l_amb[i], ff->l_amb[i], 12);
        memcpy(vs->ff.l_dif[i], ff->l_dif[i], 12);
        memcpy(vs->ff.l_spc[i], ff->l_spc[i], 12);
        vs->ff.l_range[i] = ff->l_range[i];
        if (((ff->enable_mask >> (2 * i)) & 3) == 1) {
            memcpy(vs->ff.l_half[i], ff->l_half[i], 12);
            memcpy(vs->ff.l_dir[i], ff->l_dir[i], 12);
        } else {
            memcpy(vs->ff.l_pos[i], ff->l_pos[i], 12);
            memcpy(vs->ff.l_att[i], ff->l_att[i], 12);
        }
    }
}

/* A draw's state and vertex shader, over the executor's own */
/* DIAGNOSIS (p78, to be removed with RECOMP_D3D_NATIVE_ONLY): a program draw left to the executor,
   what it decoded against what the native path would draw it with */
static unsigned long g_dx[8];
static const char *const g_dx_name[8] = { "stage program", "bump", "combiners", "textures", "present",
                                          "constants", "fog", "draws compared" };
static void diag_compare(const NativeDraw *d, const NvGlState *st, const NvGlVsState *vs)
{
    static int shown[8];
    uint32_t aever, present = 0, a, k;
    const float *c;
    int bad[8] = { 0 }, i;
    NvGlTexture t0, t1;
    Nv2aCombiner r0 = st->rc, r1 = d->st.rc;
    if (!vs || d->mode != NV_GL_VS_PROGRAM || vs->mode != NV_GL_VS_PROGRAM)
        return;
    g_dx[7]++;
    bad[0] = st->rc.stage_program != d->st.rc.stage_program;
    bad[1] = memcmp(st->rc.bump_mat[1], d->st.rc.bump_mat[1], 3 * 16) != 0
          || memcmp(st->rc.bump_ls[1], d->st.rc.bump_ls[1], 3 * 8) != 0;
    r0.stage_program = r1.stage_program = 0;
    memset(r0.bump_mat, 0, sizeof r0.bump_mat); memset(r1.bump_mat, 0, sizeof r1.bump_mat);
    memset(r0.bump_ls, 0, sizeof r0.bump_ls); memset(r1.bump_ls, 0, sizeof r1.bump_ls);
    bad[2] = memcmp(&r0, &r1, sizeof r0) != 0;
    for (i = 0; i < 4; i++) {
        t0 = st->tex[i]; t1 = d->st.tex[i];
        if (!t0.valid && !t1.valid) continue;
        t0.pitch = t1.pitch = 0; t0.palette = t1.palette = 0;
        if (memcmp(&t0, &t1, sizeof t0)) bad[3] = 1;
    }
    d3dn_attributes(&aever);
    present = d->has_off | aever;
    bad[4] = ((present ^ vs->present) & d->need) != 0;
    d3dn_constants_apply(d->cpos);
    c = d3dn_constants(NULL);
    for (k = 0; k < 192 && vs->consts; k++)
        if (memcmp(c + k * 4, vs->consts + k * 4, 16)) { bad[5] = 1; break; }
    bad[6] = vs->fog_enable != d->fog_enable
          || (d->fog_enable && (vs->fog_mode != d->fog_mode || vs->fog_param[0] != d->fog_param[0]
                                || vs->fog_param[1] != d->fog_param[1]));
    for (i = 0; i < 7; i++)
        if (bad[i]) {
            g_dx[i]++;
            if (shown[i]++ < 6) {
                if (i == 0)
                    port_log("diag: tag %u stage program executor %08x native %08x\n", d->tag,
                             st->rc.stage_program, d->st.rc.stage_program);
                else if (i == 4)
                    port_log("diag: tag %u present executor %04x native %04x need %04x arrays %04x\n",
                             d->tag, vs->present, present, d->need, d->has_off);
                else if (i == 5)
                    port_log("diag: tag %u constant c%u executor %g %g %g %g native %g %g %g %g\n", d->tag, k,
                             vs->consts[k * 4], vs->consts[k * 4 + 1], vs->consts[k * 4 + 2], vs->consts[k * 4 + 3],
                             c[k * 4], c[k * 4 + 1], c[k * 4 + 2], c[k * 4 + 3]);
                else
                    port_log("diag: tag %u %s differ\n", d->tag, g_dx_name[i]);
            }
        }
    (void)a;
}

static int native_state(uint32_t tag, NvGlState *st, NvGlVsState *vs)
{
    static NativeDraw d;                     /* the executor's thread only */
    unsigned i;
    if (!take(tag, &d) || !d.ok)
        return 0;
    if (getenv("RECOMP_D3D_NATIVE_ONLY"))
        diag_compare(&d, st, vs);
    for (i = 0; i < sizeof g_fields / sizeof g_fields[0]; i++) {
        const Field *f = &g_fields[i];
        if (f->ps_only && !(d.has_ps && st->rc_seen))
            continue;
        memcpy((uint8_t *)st + f->off, (const uint8_t *)&d.st + f->off, f->words * 4u);
    }
    for (i = 0; i < 4; i++) {
        NvGlTexture t = d.st.tex[i];
        if (t.valid && st->tex[i].valid) {   /* what the renderer does not read: the executor's */
            if (t.normalised) t.pitch = st->tex[i].pitch;
            if (t.color != 0x0B) t.palette = st->tex[i].palette;
        }
        st->tex[i] = t;
    }
    if (!vs || d.mode != (uint8_t)vs->mode)
        return 1;
    if (d3dn_constants_apply(d.cpos) && vs->consts) {
        vs->consts = d3dn_constants(&vs->const_gen);
        vs->const_changed = d3dn_constants_changed;
    }
    if (d.mode == NV_GL_VS_PROGRAM) {
        uint32_t gen;
        const uint32_t (*p)[4] = d3dn_program(&d, &gen);
        if (p) {
            vs->prog = p;
            vs->nins = (int)d.nins;
            vs->prog_gen = gen;
        }
    } else
        vertex_ff(&d.ff, vs);
    vs->fog_enable = d.fog_enable;
    if (d.fog_enable) {
        vs->fog_mode = d.fog_mode;
        vs->fog_param[0] = d.fog_param[0];
        vs->fog_param[1] = d.fog_param[1];
    }
    return 1;
}

/* A draw's vertex arrays, program and inputs, for the GPU vertex path */
static int native_layout(uint32_t tag, uint32_t (*attr)[4], int *mode, const uint32_t (**prog)[4], int *nins,
                         uint32_t *need)
{
    static NativeDraw d;
    uint32_t i;
    if (!take(tag, &d) || d.layout != 2)
        return 0;
    if (d.mode == NV_GL_VS_PROGRAM) {
        if (!(*prog = d3dn_program(&d, NULL)))
            return 0;
        *nins = (int)d.nins;
        *need = d.need;
    } else if (d.mode == NV_GL_VS_FF) {
        *prog = NULL;
        *nins = 0;
        *need = d3dn_ff_need(&d.ff);
    } else
        return 0;
    for (i = 0; i < 16; i++) {
        uint32_t f = d.fmt[i];
        attr[i][0] = (d.has_off & (1u << i)) ? d.off[i] : 0;
        attr[i][1] = f & 15;
        attr[i][2] = (f >> 4) & 15;
        attr[i][3] = (f >> 8) & 0xFF;
    }
    *mode = d.mode;
    return 1;
}

/* A draw's vertex numbers: an indexed draw's indices, a vertex buffer draw's run */
static int vertex_numbers(const NativeDraw *d, uint32_t *idx, uint32_t max, uint32_t *n)
{
    uint32_t i, count = d->count < max ? d->count : max;
    if (d->kind == 4) {
        if (g_idx_put - d->idx_pos > IDX_RING)
            goto lost;
        for (i = 0; i < count; i++)
            idx[i] = g_idx[(d->idx_pos + i) & (IDX_RING - 1)];
        if (g_idx_put - d->idx_pos > IDX_RING)   /* overwritten while copied */
            goto lost;
    } else
        for (i = 0; i < count; i++)
            idx[i] = d->first + i;
    *n = count;
    return 1;
lost:
    g_lost++;
    return 0;
}

/* A draw at the 0x7C tag, to the renderer (d3d_draw.c); 0: the executor draws it */
static int native_draw(uint32_t tag, uint32_t *tris)
{
    static NativeDraw d;
    static uint32_t idx[131072];
    uint32_t n;
    int why;
    if (!take(tag, &d) || !d.taken)
        return 0;
    if (!vertex_numbers(&d, idx, 131072u, &n) || !n)
        return 0;
    {
        /* DIAGNOSIS (p77, to be removed): RECOMP_D3D_NATIVE_ONLY=fzpt -- only these draws here,
           the rest back to the executor: f fixed function, z fixed function with a flat composite
           (the title's depth), p a program, t the passthrough program */
        static const char *only = (const char *)-1;
        const float *m = d.ff.composite;
        char c = d.mode == NV_GL_VS_FF ? (m[12] == 0.0f && m[13] == 0.0f && m[14] == 0.0f && m[15] != 0.0f
                                          ? 'z' : 'f')
               : d.mode == 3 ? 't' : 'p';
        if (only == (const char *)-1) {
            only = getenv("RECOMP_D3D_NATIVE_ONLY");
            if (only)
                port_log("native: RECOMP_D3D_NATIVE_ONLY=%s (diagnosis)\n", only);
        }
        if (only && !d.up && !strchr(only, c)) {
            g_left++;
            return 0;
        }
    }
    why = d3dn_draw(&d, idx, n, tris);
    g_why[why]++;
    if (d.up)                                /* nothing else to draw it from: not drawn */
        return 1;
    return why == D3DN_DRAWN || why == D3DN_EMPTY;
}

/* ...the executor drawing it: its primitive and vertex numbers */
static int native_vertices(uint32_t tag, uint32_t *prim, uint32_t *idx, uint32_t max, uint32_t *n)
{
    static NativeDraw d;
    if (!take(tag, &d) || !d.taken || d.up || !vertex_numbers(&d, idx, max, n))
        return 0;
    *prim = d.prim;
    return 1;
}

static int native_clear(uint32_t tag, NvGlState *st, NvGlClearOp *op)
{
    const Clear *s = &g_cring[tag % CRING];
    Clear c;
    if (!tag || s->tag != tag)
        return 0;
    c = *s;
    if (c.tag != tag || s->tag != tag || !c.ok)
        return 0;
    st->surf_va = c.st.surf_va; st->bpp = c.st.bpp; st->pitch = c.st.pitch;
    st->width = c.st.width; st->height = c.st.height; st->surf_has_alpha = c.st.surf_has_alpha;
    st->clip_x = c.st.clip_x; st->clip_y = c.st.clip_y; st->clip_w = c.st.clip_w; st->clip_h = c.st.clip_h;
    st->zeta_key = c.st.zeta_key; st->zmax = c.st.zmax;
    *op = c.c;
    return 1;
}

static void native_flip(uint32_t tag, uint32_t *surf_va, uint32_t *pitch)
{
    Flip f;
    if (!tag)
        return;
    f = g_fring[tag % FRING];
    if (f.tag != tag || !f.ok || !f.surf_va)
        return;
    *surf_va = f.surf_va;
    *pitch = f.pitch;
}

/* The counts, once a minute of frames: closing the window ends the process without atexit */
static void report(void)
{
    static const char *const why[D3DN_WHY] = { "drawn", "no GPU", "constant writes",
        "program", "SetModelView", "constants lost", "spread", "format", "ring full", "no triangles" };
    char b[512];
    int i, o;
    o = snprintf(b, sizeof b, "native: %lu draws, %lu clears, %lu swaps, %lu taken too late; at the"
                 " 0x7C tag", g_draws, g_clears, g_flips, g_lost);
    if (g_left && o < (int)sizeof b)
        o += snprintf(b + o, sizeof b - (size_t)o, " left to the executor %lu", g_left);
    for (i = 0; i < 8 && g_dx[7] && o < (int)sizeof b; i++)
        o += snprintf(b + o, sizeof b - (size_t)o, "%s %s %lu", i ? "," : "; diag:", g_dx_name[i], g_dx[i]);
    for (i = 0; i < D3DN_WHY && o < (int)sizeof b; i++)
        if (g_why[i])
            o += snprintf(b + o, sizeof b - (size_t)o, " %s %lu", why[i], g_why[i]);
    port_log("%s\n", b);
}

int d3dn_on(void)
{
    const char *e;
    if (g_on >= 0)
        return g_on;
    e = getenv("RECOMP_D3D_NATIVE");
    g_on = !(e && e[0] == '0');
    if (g_on) {
        g_ring = (NativeDraw *)calloc(RING, sizeof(NativeDraw));
        g_cring = (Clear *)calloc(CRING, sizeof(Clear));
        g_idx = (uint32_t *)malloc(IDX_RING * sizeof(uint32_t));
        g_up = (uint8_t *)malloc(UP_RING);
        if (!g_ring || !g_cring || !g_idx || !g_up || !d3dn_vertex_init() || !d3dn_constants_init())
            g_on = 0;
    }
    if (g_on) {
        g_nv2a_native_state = native_state;
        g_nv2a_native_layout = native_layout;
        g_nv2a_native_draw = native_draw;
        g_nv2a_native_vertices = native_vertices;
        g_nv2a_native_clear = native_clear;
        g_nv2a_native_flip = native_flip;
    }
    port_log("native: draws, clears and swaps described by Direct3D (%s)\n",
             g_on ? "RECOMP_D3D_NATIVE=0 for the decoded commands" : "off");
    return g_on;
}

/* ---- the game's side ---- */

/* What the library computes while it flushes its state (SetStateVB), after port_native_draw: the
   shader stage program (LazySetShaderStageProgram) and the bump environment it sent, kept here
   as sent and given to the draw at port_native_draw_vertices */
static uint32_t g_stage_program, g_bump[4][6];

void __cdecl port_native_stage_program(uint32_t program)
{
    g_stage_program = program;
}

void __cdecl port_native_bump_env(uint32_t unit, uint32_t first, const uint32_t *v, uint32_t n)
{
    uint32_t i;
    for (i = 0; i < n && unit < 4 && first + i < 6; i++)
        g_bump[unit][first + i] = v[i];
}

uint32_t __cdecl port_native_draw(void *dev, uint32_t kind, uint32_t prim, uint32_t count, uint32_t start,
                                  const void *pindex)
{
    NativeDraw *d;
    uint32_t seq;
    (void)pindex;
    if (!d3dn_on())
        return 0;
    g_draws++;
    seq = next_seq(&g_seq);
    d = &g_ring[seq % RING];
    d->tag = 0;                              /* not a match while it is being filled */
    d->kind = kind;
    d->up = 0;
    d->flat = 0;
    d->ok = d3dn_state(dev, &d->st);
    d->has_ps = DEV_PTR(dev, DEV_PIXELSHADER) != NULL;
    d3dn_vertex(dev, d);
    d->cpos = d3dn_constants_mark();
    d->prim = prim;
    d->count = count;
    d->first = start;
    d->taken = 0;
    d->tag = seq;
    return TAG_DRAW | seq;
}

/* After SetStateVB: the draw's vertex numbers kept here, for the library to push the 0x7C tag in
   place of BEGIN_END and the indices; 0 to push them itself */
/* What the draw takes after the library's state flush */
static void after_state(NativeDraw *d)
{
    uint32_t i;
    d3dn_passthrough(d);
    d->st.rc.stage_program = g_stage_program;
    for (i = 0; i < 4; i++) {
        memcpy(d->st.rc.bump_mat[i], g_bump[i], 16);
        memcpy(d->st.rc.bump_ls[i], &g_bump[i][4], 8);
    }
}

uint32_t __cdecl port_native_draw_vertices(uint32_t kind, uint32_t count, uint32_t start, const void *pindex)
{
    NativeDraw *d;
    uint32_t i;
    if (g_on <= 0)
        return 0;
    d = &g_ring[g_seq % RING];
    if (d->tag != g_seq || d->kind != kind || !count || count > 131072u)
        return 0;
    if (kind == 4) {
        const uint16_t *w = (const uint16_t *)pindex;
        uint32_t p = g_idx_put;
        if (!w)
            return 0;
        for (i = 0; i < count; i++)
            g_idx[(p + i) & (IDX_RING - 1)] = w[i];
        d->idx_pos = p;
        g_idx_put = p + count;
    } else
        d->first = start;
    d->count = count;
    after_state(d);
    d->taken = 1;
    return TAG_VERTICES | g_seq;
}

/* After SetStateUP: an UP draw's vertices copied here (an indexed one's in index order, so it
   draws as a run), for the library to push the 0x7C tag in place of BEGIN_END and the inline
   vertices; 0 to push them itself */
uint32_t __cdecl port_native_draw_up(uint32_t kind, uint32_t count, const void *pindex, const void *data,
                                     uint32_t stride)
{
    NativeDraw *d;
    uint32_t i, bytes, p;
    uint8_t *dst;
    if (g_on <= 0)
        return 0;
    d = &g_ring[g_seq % RING];
    bytes = count * stride;
    if (d->tag != g_seq || d->kind != kind || d->layout != 1 || !count || count > 131072u
            || !data || !stride || stride > 255 || bytes > UP_CHUNK || (kind == 2 && !pindex))
        return 0;
    p = g_up_put;
    if ((p % UP_RING) + bytes > UP_RING)
        p += UP_RING - p % UP_RING;          /* to the start: one piece */
    dst = g_up + p % UP_RING;
    if (kind == 1)
        memcpy(dst, data, bytes);
    else
        for (i = 0; i < count; i++)
            memcpy(dst + i * stride, (const uint8_t *)data + ((const uint16_t *)pindex)[i] * stride, stride);
    g_up_put = p + bytes;
    for (i = 0; i < 16; i++)
        d->fmt[i] = (d->fmt[i] & 0xFF) | (stride << 8);
    d->up = 1;
    d->up_pos = p;
    d->layout = 2;
    d->first = 0;
    d->count = count;
    after_state(d);
    d->taken = 1;
    return TAG_VERTICES | g_seq;
}

const uint8_t *d3dn_up_data(const NativeDraw *d)
{
    if (g_up_put - d->up_pos > UP_RING - UP_CHUNK)   /* the copies since may have reached it */
        return NULL;
    return g_up + d->up_pos % UP_RING;
}

uint32_t __cdecl port_native_clear(void *dev, uint32_t flags, uint32_t color, uint32_t zs, uint32_t rh,
                                   uint32_t rv)
{
    Clear *c;
    uint32_t seq;
    if (!d3dn_on())
        return 0;
    g_clears++;
    seq = next_seq(&g_cseq);
    c = &g_cring[seq % CRING];
    c->tag = 0;
    c->ok = d3dn_state(dev, &c->st);
    c->c.param = flags;
    c->c.argb = color;
    if (c->st.bpp == 2 && !(color & 0xFFFF0000u)) {   /* a 5:6:5 colour, widened */
        uint32_t r = (color >> 11) & 31, g = (color >> 5) & 63, b = color & 31;
        c->c.argb = 0xFF000000u | (((r << 3) | (r >> 2)) << 16) | (((g << 2) | (g >> 4)) << 8)
                  | ((b << 3) | (b >> 2));
    }
    c->c.z = c->st.zmax == 65535.0f ? (float)(zs & 0xFFFF) : (float)(zs >> 8);
    c->c.stencil = zs & 0xFF;
    c->c.rect = 1;
    c->c.x0 = (int)(rh & 0xFFFF); c->c.x1 = (int)(rh >> 16);
    c->c.y0 = (int)(rv & 0xFFFF); c->c.y1 = (int)(rv >> 16);
    c->tag = seq;
    return TAG_CLEAR | seq;
}

/* Swap: the frame shown is the render target it is called with */
uint32_t __cdecl port_native_flip(void *dev)
{
    Flip *f;
    NvGlState st;
    uint32_t seq;
    if (!d3dn_on())
        return 0;
    if (++g_flips % 3600 == 0)
        report();
    seq = next_seq(&g_fseq);
    f = &g_fring[seq % FRING];
    f->tag = 0;
    f->ok = d3dn_state(dev, &st);
    f->surf_va = st.surf_va;
    f->pitch = st.pitch;
    f->tag = seq;
    return TAG_FLIP | seq;
}
