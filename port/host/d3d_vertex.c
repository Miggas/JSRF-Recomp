/* port/host/d3d_vertex.c -- a draw's vertex shader from Direct3D (Xbox): which program runs (packed
   as the renderer takes it), the inputs it reads, the vertex arrays as the library's SetStateVB /
   SetStateUP lay them out, the fog mode and parameters as LazySetSpecFogCombiner derives them, and
   for fixed function the matrices, texture coordinates and lights (port_d3d_ff, XDK/D3D/lazy.cpp).
   Checked against the decoded GPU commands at 200,000 draws (p50-p59) before it was used. */
#include <stdlib.h>
#include "d3d_native.h"

void *__cdecl port_d3d_streams(void);              /* D3D::g_Stream[16] (draw.cpp) */
uint8_t *__cdecl port_d3d_slot_mapping(void);      /* g_SlotMapping[32] */

enum { RS_FOGTABLEMODE = 83, RS_FOGSTART, RS_FOGEND, RS_FOGDENSITY };

/* The programs, packed as the renderer takes them, by content: a draw names its entry. The game
   uses a few dozen; an entry is only ever replaced by a program not seen before. */
#define PROGS 256
typedef struct { uint32_t hash, n, gen; uint32_t w[NV2A_VSH_SLOTS][4]; } Prog;
static Prog *g_progs;
static uint32_t g_prog_next, g_prog_gen;

int d3dn_vertex_init(void)
{
    g_progs = (Prog *)calloc(PROGS, sizeof(Prog));
    return g_progs != NULL;
}

static uint32_t hash_words(const uint32_t *w, size_t n)
{
    uint32_t h = 2166136261u;
    while (n--) h = (h ^ *w++) * 16777619u;
    return h;
}

/* The program at slot `start` of a program image, packed, into the cache; its entry. A program
   starting as the unfogged passthrough program does (the game has its own, for 99th Street's signs
   among others) draws flat with the title's depth (d->flat), as the executor draws it */
static uint16_t program_entry(const uint32_t (*slots)[4], uint32_t start, NativeDraw *d)
{
    static uint32_t pk[NV2A_VSH_SLOTS][4];
    uint32_t i;
    int n = nv2a_vsh_pack_program(slots, start, pk);
    d->dg_start = start;                     /* DIAGNOSIS (p82) */
    if (start < NV2A_VSH_SLOTS)
        memcpy(d->dg_ins, slots[start], 16);
    d->flat = (uint8_t)nv2a_vsh_program_is_passthrough(slots, start);
    d->nins = (uint32_t)(n > 0 ? n : 0);
    d->prog_hash = hash_words(&pk[0][0], d->nins * 4);
    d->need = nv2a_vsh_program_inputs(slots, start);
    if (n <= 0)
        return 0xFFFF;
    for (i = 0; i < PROGS; i++)
        if (g_progs[i].n == (uint32_t)n && g_progs[i].hash == d->prog_hash
                && !memcmp(g_progs[i].w, pk, (size_t)n * 16))
            return (uint16_t)i;
    i = g_prog_next++ % PROGS;
    g_progs[i].n = 0;                        /* not a match while it is being filled */
    memcpy(g_progs[i].w, pk, (size_t)n * 16);
    g_progs[i].hash = d->prog_hash;
    g_progs[i].gen = 0x40000000u + ++g_prog_gen;
    g_progs[i].n = (uint32_t)n;
    return (uint16_t)i;
}

/* The GPU's program memory as the library loads it: LoadVertexShader (ShadowVertexShaderState), the
   passthrough program CommonSetPassthroughProgram loads at slot 0 for the fog in use, and
   RestoreVertexShaders. The device's own copy (m_VertexShaderProgramSlots) does not see the
   passthrough program: a vertex program selected again at slot 0 after a passthrough draw, not
   loaded again, runs the passthrough program on the GPU (99th Street's sign). */
static uint32_t g_slots[NV2A_VSH_SLOTS][4];

void __cdecl port_native_program(uint32_t first, const void *data, uint32_t n)
{
    if (first >= NV2A_VSH_SLOTS * 4)
        return;
    if (first + n > NV2A_VSH_SLOTS * 4)
        n = NV2A_VSH_SLOTS * 4 - first;
    memcpy(&g_slots[0][0] + first, data, n * 4);
}

/* The passthrough program may be loaded while the library flushes its state, so a passthrough
   draw takes its program after (from port_native_draw_vertices) */
void d3dn_passthrough(NativeDraw *d)
{
    if (d->mode == 3)
        d->prog = program_entry((const uint32_t (*)[4])g_slots, 0, d);
}

/* The draw's program as the renderer takes it, and its generation; NULL when the entry has been
   taken by another program since */
const uint32_t (*d3dn_program(const NativeDraw *d, uint32_t *gen))[4]
{
    const Prog *p;
    if (d->prog == 0xFFFF)
        return NULL;
    p = &g_progs[d->prog];
    if (p->hash != d->prog_hash || p->n != d->nins || !p->n)
        return NULL;
    if (gen) *gen = p->gen;
    return (const uint32_t (*)[4])p->w;
}

/* The inputs fixed function reads: position, the colours, fog and texture coordinates, the
   weights when skinning, the normal when lighting or generating from it */
uint32_t d3dn_ff_need(const PortFF *ff)
{
    uint32_t need = (1u << 0) | (1u << 3) | (1u << 4) | (0xFu << 9), a;
    if (ff->skin) need |= 1u << 1;
    if (ff->lighting) need |= 1u << 2;
    for (a = 0; a < 4; a++)
        if (ff->texgen[a][0] == 0x2402 || ff->texgen[a][0] == 0x8511 || ff->texgen[a][0] == 0x8512)
            need |= 1u << 2;
    return need;
}

void d3dn_vertex(void *dev, NativeDraw *d)
{
    const uint32_t *rs = D3D__RenderState;
    const void *vsh = DEV_PTR(dev, DEV_VSHADER);
    uint32_t flags = vsh ? VSH_FLAGS(vsh) : 0, i, kind = d->kind;

    d->mode = (flags & VSHF_PROGRAM) ? NV_GL_VS_PROGRAM : (flags & VSHF_PASSTHROUGH) ? 3 : NV_GL_VS_FF;
    d->prog = 0xFFFF;
    d->nins = d->need = 0;
    d->cxt_write = (flags & VSHF_WRITE) != 0;
    if (d->mode == NV_GL_VS_PROGRAM)
        d->prog = program_entry((const uint32_t (*)[4])g_slots, DEV_U32(dev, DEV_VSSTART), d);
        if (DEV_U32(dev, DEV_VSSTART) < NV2A_VSH_SLOTS)   /* DIAGNOSIS (p82) */
            memcpy(d->dg_dev, (uint8_t *)dev + 0x1798 + DEV_U32(dev, DEV_VSSTART) * 16, 16);
    else if (d->mode == NV_GL_VS_FF)
        port_d3d_ff(&d->ff);

    /* the vertex arrays: attribute i is the shader's slot g_SlotMapping[i] */
    d->layout = 0;
    d->has_off = 0;
    if (vsh && kind >= 1 && kind <= 4 && !(D3D__DirtyFlags & DIRTY_DIRECT_INPUT)) {
        const uint8_t *map = port_d3d_slot_mapping() + (flags & VSHF_PROGRAM);
        const Stream *strm = (const Stream *)port_d3d_streams();
        uint32_t ib = kind == 4 ? DEV_U32(dev, DEV_INDEXBASE) : 0;
        d->layout = kind >= 3 ? 2 : 1;
        for (i = 0; i < 16; i++) {
            const uint32_t *sl = VSH_SLOT(vsh, map[i] & 15);
            const Stream *st = &strm[sl[0] & 15];
            uint32_t sat = sl[2];
            d->fmt[i] = kind >= 3 ? sat + (st->stride << 8) : sat;
            if (kind >= 3 && sat != SIZEANDTYPE_DISABLED && st->vb) {
                d->off[i] = d3dn_gpu_va(st->vb[1] + sl[1] + st->offset + ib * st->stride);
                d->has_off |= 1u << i;
            } else if (kind <= 2 && sat != SIZEANDTYPE_DISABLED) {
                /* an UP draw's vertices are the call's own, stream 0: the offset in a vertex;
                   the stride and the data come with them (port_native_draw_up) */
                if (sl[0] & 15)
                    d->layout = 0;
                d->off[i] = sl[1];
                d->has_off |= 1u << i;
            }
        }
    }

    /* fog */
    d->fog_enable = rs[RS_FOGENABLE] != 0;
    d->fog_mode = 0;
    d->fog_param[0] = d->fog_param[1] = 0.0f;
    if (d->fog_enable) {
        uint32_t tm = rs[RS_FOGTABLEMODE];
        float start = F(rs[RS_FOGSTART]), end = F(rs[RS_FOGEND]), density = F(rs[RS_FOGDENSITY]);
        float bias, scale;
        if (tm == 0) {                       /* D3DFOG_NONE: the vertex's own fog */
            bias = 1.0f;
            scale = 1.0f;
            d->fog_mode = 0x2601;
        } else if (tm == 3) {                /* D3DFOG_LINEAR */
            float ls = end != start ? 1.0f / (end - start) : 8192.0f;
            bias = 1.0f + end * ls;
            scale = -ls;
            d->fog_mode = 0x2601;
        } else if (tm == 1) {                /* D3DFOG_EXP */
            bias = 1.5f;
            scale = -density * (1.0f / (2.0f * 5.5452f));
            d->fog_mode = 0x0800;
        } else {                             /* D3DFOG_EXP2 */
            bias = 1.5f;
            scale = -density * (1.0f / (2.0f * 2.354824834249885f));
            d->fog_mode = 0x0801;
        }
        d->fog_param[0] = bias;
        d->fog_param[1] = scale;
    }
}
