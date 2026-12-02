/* port/host/d3d_draw.c -- a draw straight to the renderer, from Direct3D's description of it.

   A draw (DrawVertices, DrawIndexedVertices, and the UP draws, their vertices copied at the call
   by d3d_native.c) whose vertex shader the renderer runs:
   the state (d3d_state.c), the program or fixed-function pipeline, the constants and the attributes'
   values (d3d_vertex.c, d3d_constants.c), and the vertex arrays copied as the game stored them
   into the renderer's vertex ring (nv2a_gl_map_native), then nv2a_gl_draw_raw. The executor only
   keeps the order (the 0x7C tag) and its counts.

   Not yet here: the executor's picture adjustments (widescreen, HUD scale, the menus' depth); the
   see-through fix is the renderer's own and applies. A draw this cannot take returns why, and the
   executor draws it as before. Points and lines are not drawn (nor were they by the executor). */
#include <stddef.h>
#include <stdio.h>
#include "d3d_native.h"

#define MAX_IDX 131072u
static uint32_t g_tri[MAX_IDX * 3];

/* bytes one element of an array input takes (NV097 types: 0 D3DCOLOR, 2 float, 4 unsigned byte,
   5 short) */
static uint32_t elem_bytes(uint32_t type, uint32_t size)
{
    switch (type) {
    case 0:  return 4;
    case 2:  return 4 * size;
    case 4:  return size;
    default: return 2 * size;
    }
}

/* The primitive as a triangle list over idx - lo, wound as the GPU winds it */
static uint32_t triangles(uint32_t prim, const uint32_t *idx, uint32_t n, uint32_t lo)
{
    uint32_t i, m = 0;
#define TRI(a, b, c) do { g_tri[m++] = idx[a] - lo; g_tri[m++] = idx[b] - lo; \
                          g_tri[m++] = idx[c] - lo; } while (0)
    switch (prim) {
    case 5:                                  /* triangles */
        for (i = 0; i + 2 < n; i += 3) TRI(i, i + 1, i + 2);
        break;
    case 6:                                  /* triangle strip */
        for (i = 0; i + 2 < n; i++) {
            if (i & 1) TRI(i + 1, i, i + 2);
            else       TRI(i, i + 1, i + 2);
        }
        break;
    case 7: case 10:                         /* triangle fan, polygon */
        for (i = 1; i + 1 < n; i++) TRI(0, i, i + 1);
        break;
    case 8:                                  /* quads */
        for (i = 0; i + 3 < n; i += 4) {
            TRI(i, i + 1, i + 2);
            TRI(i, i + 2, i + 3);
        }
        break;
    case 9:                                  /* quad strip */
        for (i = 0; i + 3 < n; i += 2) {
            TRI(i, i + 1, i + 3);
            TRI(i, i + 3, i + 2);
        }
        break;
    default:                                 /* points and lines: the executor's */
        break;
    }
#undef TRI
    return m;
}

/* GL's depth for 3D, the title's own for flat layers: a program starting as the unfogged
   passthrough does (d->flat), and a
   fixed-function composite with no perspective (w row 0 0 0 c) (the executor's zdirect_wanted) */
static int title_depth(const NativeDraw *d)
{
    const float *m = d->ff.composite;
    if (d->mode != NV_GL_VS_FF)
        return d->flat;
    return d->mode == NV_GL_VS_FF && m[12] == 0.0f && m[13] == 0.0f && m[14] == 0.0f && m[15] != 0.0f;
}

static void vs_ff(const PortFF *ff, NvGlVsState *vs)
{
    static const float ident[16] = { 1,0,0,0, 0,1,0,0, 0,0,1,0, 0,0,0,1 };
    unsigned i;
    vs->ff.skin_mode = (int32_t)ff->skin;
    memcpy(vs->ff.mv[0], ff->mv[0], sizeof vs->ff.mv[0]);
    if (ff->skin) memcpy(vs->ff.mv[1], ff->mv[1], 3 * sizeof vs->ff.mv[0]);
    memcpy(vs->ff.composite, ff->composite, sizeof vs->ff.composite);
    if (ff->inverse == 1) memcpy(vs->ff.inv_mv0, ff->inv_mv0, sizeof ff->inv_mv0);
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

/* Everything a draw needs from the renderer's side, before anything is sent */
typedef struct {
    NvGlState st;
    NvGlVsState vs;
    uint8_t slots[16];
    uint32_t k, m, ns, len[16], str[16];
    const uint8_t *src[16];
    NvGlNatAttr at[16];
    float cval[16][4];
} Built;

static int build(const NativeDraw *d, const uint32_t *idx, uint32_t n, Built *b)
{
    const uint32_t (*prog)[4] = NULL;
    const float (*aval)[4];
    const uint8_t *gm = (const uint8_t *)xbox_GetMemoryOffset(), *base = gm;
    uint32_t need, present = 0, aever, a, i, k = 0, lo = 0xFFFFFFFFu, hi = 0, span, ns = 0, nk = 0;
    uint32_t ord[16], boff[16], ext[16];
    uint8_t *slots = b->slots;
    NvGlNatAttr *at = b->at;

    if (!d->ok || d->layout != 2 || !nv2a_gl_active() || !nv2a_gl_gpu_vs_ok())
        return D3DN_NO_GPU;
    for (i = 0; i < n; i++) {
        if (idx[i] < lo) lo = idx[i];
        if (idx[i] > hi) hi = idx[i];
    }
    b->m = triangles(d->prim, idx, n, lo);
    if (b->m < 3)                            /* points, lines, too few vertices: no triangle */
        return D3DN_EMPTY;
    if (d->mode == NV_GL_VS_PROGRAM || d->mode == 3) {
        if (d->cxt_write)
            return D3DN_CXT_WRITE;           /* runs on the CPU */
        if (!(prog = d3dn_program(d, NULL)) || !nv2a_gl_prepare_vsh(prog, (int)d->nins))
            return D3DN_PROGRAM;
        need = d->need;
    } else if (d->mode == NV_GL_VS_FF) {
        if (!d->ff.matrices)
            return D3DN_FF_DIRECT;           /* SetModelView: the executor's matrices */
        need = d3dn_ff_need(&d->ff);
    } else
        return D3DN_PROGRAM;

    /* the inputs: an array, or one value for the whole draw */
    if (!d3dn_constants_apply(d->cpos))
        return D3DN_LOST;
    aval = d3dn_attributes(&aever);
    for (a = 0; a < 16; a++) {
        if (d->has_off & (1u << a))
            present |= 1u << a;
        else if ((aever >> a) & 1)
            present |= 1u << a;
    }
    for (a = 0; a < 16; a++)
        if (need & present & (1u << a))
            slots[k++] = (uint8_t)a;
    if (!k)
        slots[k++] = 0;
    b->k = k;
    span = hi - lo + 1;
    if (span > 2 * n + 64)
        return D3DN_SPREAD;                  /* the CPU sorts out the vertices used */

    /* array inputs by address, one stream per run of inputs a stride apart (the executor's
       nat_try) */
    for (i = 0; i < k; i++) {
        uint32_t f = d->fmt[slots[i]], type = f & 15, size = (f >> 4) & 15, j = nk;
        at[i].loc = slots[i];
        if (!(d->has_off & (1u << slots[i]))) {
            if (!((aever >> slots[i]) & 1))
                return D3DN_FORMAT;          /* slot 0 with nothing: the executor's case */
            memcpy(b->cval[i], aval[slots[i]], sizeof b->cval[i]);
            at[i].type = NV_GL_NAT_CONST;
            at[i].size = 4;
            at[i].stream = 0;
            at[i].rel = 0;
            continue;
        }
        if (size > 4 || (type != 0 && type != 2 && type != 4 && type != 5))
            return D3DN_FORMAT;
        while (j > 0 && d->off[slots[ord[j - 1]]] > d->off[slots[i]]) {
            ord[j] = ord[j - 1];
            j--;
        }
        ord[j] = i;
        nk++;
    }
    if (!nk)
        return D3DN_FORMAT;
    for (i = 0; i < nk; i++) {
        uint32_t q = ord[i], f = d->fmt[slots[q]], off = d->off[slots[q]];
        uint32_t type = f & 15, size = (f >> 4) & 15, stride = (f >> 8) & 0xFF, e = elem_bytes(type, size);
        at[q].type = (uint8_t)type;
        at[q].size = (uint8_t)size;
        if (ns && b->str[ns - 1] == stride && off - boff[ns - 1] < stride) {
            at[q].stream = (uint8_t)(ns - 1);
            at[q].rel = off - boff[ns - 1];
            if (at[q].rel + e > ext[ns - 1])
                ext[ns - 1] = at[q].rel + e;
        } else {
            at[q].stream = (uint8_t)ns;
            at[q].rel = 0;
            boff[ns] = off;
            b->str[ns] = stride;
            ext[ns] = e;
            ns++;
        }
    }
    b->ns = ns;
    if (d->up && !(base = d3dn_up_data(d)))
        return D3DN_LOST;
    for (i = 0; i < ns; i++) {
        if (!b->str[i])
            return D3DN_FORMAT;
        b->src[i] = base + boff[i] + (size_t)lo * b->str[i];
        b->len[i] = (span - 1) * b->str[i] + ext[i];
    }

    /* the state */
    b->st = d->st;
    b->st.surf_host = (uint8_t *)gm + b->st.surf_va;
    b->st.zdirect_off = !title_depth(d);
    b->st.screen_space = d->mode != NV_GL_VS_FF && d->flat;   /* positions already on the screen */
    memset(&b->vs, 0, sizeof b->vs);
    b->vs.mode = d->mode == 3 ? NV_GL_VS_PROGRAM : d->mode;
    b->vs.present = present;
    b->vs.consts = d3dn_constants(&b->vs.const_gen);
    b->vs.const_changed = d3dn_constants_changed;
    b->vs.fog_enable = d->fog_enable;
    b->vs.fog_mode = d->fog_mode;
    b->vs.fog_param[0] = d->fog_param[0];
    b->vs.fog_param[1] = d->fog_param[1];
    if (d->mode != NV_GL_VS_FF) {
        b->vs.prog = d3dn_program(d, &b->vs.prog_gen);
        b->vs.nins = (int)d->nins;
    } else
        vs_ff(&d->ff, &b->vs);
    return D3DN_DRAWN;
}

int d3dn_draw(const NativeDraw *d, const uint32_t *idx, uint32_t n, uint32_t *tris)
{
    static Built b;
    int why = build(d, idx, n, &b);
    *tris = 0;
    if (why != D3DN_DRAWN)
        return why;
    if (!nv2a_gl_map_native(b.k, b.at, (const float (*)[4])b.cval, b.ns, b.src, b.len, b.str))
        return D3DN_RING;
    if (d->up && !d3dn_up_data(d)) {         /* overwritten while it was copied */
        nv2a_gl_unmap_raw();
        return D3DN_LOST;
    }
    nv2a_gl_draw_raw(&b.st, &b.vs, b.slots, b.k, g_tri, b.m);
    *tris = b.m / 3;
    return D3DN_DRAWN;
}

/* DIAGNOSIS (p80, to be removed): a draw the executor draws, against what this would draw it with */
#define SF(f) { #f, offsetof(NvGlState, f), sizeof(((NvGlState *)0)->f) }
static const struct { const char *name; size_t off, size; } g_sf[] = {
    SF(surf_va), SF(pitch), SF(bpp), SF(width), SF(height), SF(surf_has_alpha), SF(clip_x), SF(clip_y),
    SF(clip_w), SF(clip_h), SF(zeta_key), SF(zmax), SF(depth_test), SF(depth_func), SF(depth_mask),
    SF(stencil_test), SF(stencil_wmask), SF(stencil_func), SF(stencil_ref), SF(stencil_mask),
    SF(stencil_fail), SF(stencil_zfail), SF(stencil_zpass), SF(blend_enable), SF(blend_sfactor),
    SF(blend_dfactor), SF(blend_equation), SF(blend_color), SF(color_mask), SF(cull_enable),
    SF(cull_face), SF(front_face), SF(poly_offset), SF(poly_factor), SF(poly_units), SF(zdirect_off),
    SF(screen_space), SF(alpha_test), SF(alpha_func), SF(alpha_ref), SF(ws_k), SF(ws_c), SF(ws_2d),
    SF(ws_edge), SF(hud), SF(rc_seen), SF(rc), SF(clip_plane_mode), SF(fog_color), SF(tex), SF(bg_far),
    SF(ws_stretch), SF(ws_box), SF(sclip_x), SF(sclip_w), SF(ws_cut), SF(sun), SF(sun_z), SF(sun_w),
};
#define NSF (sizeof g_sf / sizeof g_sf[0])
static unsigned long g_sf_n[NSF + 8], g_cmp;

void d3dn_diag_compare(const NativeDraw *d, const uint32_t *idx, uint32_t n, const NvGlState *st,
                       const NvGlVsState *vs, const uint8_t *slots, uint32_t k, const uint32_t (*attr)[4],
                       const float (*cval)[4], uint32_t m)
{
    static Built b;
    static int shown[NSF + 8];
    uint32_t i;
    int why = build(d, idx, n, &b);
    if (why != D3DN_DRAWN)
        return;
    g_cmp++;
#define BAD(i, ...) do { g_sf_n[i]++; if (shown[i]++ < 4) port_log(__VA_ARGS__); } while (0)
    if (st->screen_space != b.st.screen_space) {     /* p82 */
        static int sh;
        extern void nv2a_vsh_diag(uint32_t *start, uint32_t ins[4], int *valid, uint32_t *gen);
        uint32_t es, ei[4], eg;
        int ev;
        nv2a_vsh_diag(&es, ei, &ev, &eg);
        {
            extern void nv2a_vsh_diag_dump(void);
            static uint32_t dumped[8];
            static int nd;
            int j, seen = 0;
            for (j = 0; j < nd; j++)
                if (dumped[j] == (ei[1] ^ ei[2] * 3u ^ ei[3] * 7u)) seen = 1;
            if (!seen && nd < 8) {
                dumped[nd++] = ei[1] ^ ei[2] * 3u ^ ei[3] * 7u;
                port_log("diag: tag %u: the executor's program, drawn in screen space:\n", d->tag);
                nv2a_vsh_diag_dump();
            }
        }
        if (sh++ < 12)
            port_log("diag: tag %u screen space: executor %u (start %u, %08x %08x %08x %08x, decode %s, gen %u),"
                     " native %u (start %u, ours %08x %08x %08x %08x, device's %08x %08x %08x %08x)\n",
                     d->tag, st->screen_space, es, ei[0], ei[1], ei[2], ei[3], ev ? "current" : "stale", eg,
                     b.st.screen_space, d->dg_start, d->dg_ins[0], d->dg_ins[1], d->dg_ins[2], d->dg_ins[3],
                     d->dg_dev[0], d->dg_dev[1], d->dg_dev[2], d->dg_dev[3]);
    }
    for (i = 0; i < NSF; i++)
        if (memcmp((const uint8_t *)st + g_sf[i].off, (const uint8_t *)&b.st + g_sf[i].off, g_sf[i].size))
            BAD(i, "diag: tag %u mode %u field %s differs (executor %08x native %08x)\n", d->tag, d->mode,
                g_sf[i].name, *(const uint32_t *)((const uint8_t *)st + g_sf[i].off),
                *(const uint32_t *)((const uint8_t *)&b.st + g_sf[i].off));
    if (vs->mode != b.vs.mode || vs->nins != b.vs.nins || vs->prog_gen != b.vs.prog_gen)
        BAD(NSF, "diag: tag %u program: executor mode %d nins %d gen %08x, native %d %d %08x\n", d->tag,
            vs->mode, vs->nins, vs->prog_gen, b.vs.mode, b.vs.nins, b.vs.prog_gen);
    if (vs->present != b.vs.present)
        BAD(NSF + 1, "diag: tag %u present executor %04x native %04x\n", d->tag, vs->present, b.vs.present);
    if (k != b.k || memcmp(slots, b.slots, k))
        BAD(NSF + 2, "diag: tag %u inputs: executor %u, native %u\n", d->tag, k, b.k);
    else
        for (i = 0; i < k; i++) {
            uint32_t a = slots[i];
            if (d->has_off & (1u << a)) {
                uint32_t f = d->fmt[a];
                if (attr[a][0] != d->off[a] || attr[a][1] != (f & 15) || attr[a][2] != ((f >> 4) & 15)
                        || attr[a][3] != ((f >> 8) & 0xFF))
                    BAD(NSF + 3, "diag: tag %u input %u array: executor %08x %u %u %u, native %08x %u %u %u\n",
                        d->tag, a, attr[a][0], attr[a][1], attr[a][2], attr[a][3], d->off[a], f & 15,
                        (f >> 4) & 15, (f >> 8) & 0xFF);
            } else if (memcmp(cval[a], b.cval[i], 16))
                BAD(NSF + 4, "diag: tag %u input %u value: executor %g %g %g %g, native %g %g %g %g\n", d->tag,
                    a, cval[a][0], cval[a][1], cval[a][2], cval[a][3], b.cval[i][0], b.cval[i][1],
                    b.cval[i][2], b.cval[i][3]);
        }
    if (m != b.m)
        BAD(NSF + 5, "diag: tag %u indices: executor %u, native %u\n", d->tag, m, b.m);
    if (vs->fog_enable != b.vs.fog_enable || vs->fog_mode != b.vs.fog_mode)
        BAD(NSF + 6, "diag: tag %u fog differs\n", d->tag);
#undef BAD
}

int d3dn_diag_report(char *buf, int size)
{
    static const char *const more[7] = { "program", "present", "inputs", "arrays", "values", "indices", "fog" };
    int o = 0;
    uint32_t i;
    if (!g_cmp)
        return 0;
    o += snprintf(buf + o, (size_t)(size - o), "; diag: %lu compared", g_cmp);
    for (i = 0; i < NSF + 7 && o < size; i++)
        if (g_sf_n[i])
            o += snprintf(buf + o, (size_t)(size - o), ", %s %lu", i < NSF ? g_sf[i].name : more[i - NSF],
                          g_sf_n[i]);
    return o;
}
