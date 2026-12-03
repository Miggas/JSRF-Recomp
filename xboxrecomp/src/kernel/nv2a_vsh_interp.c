/**
 * NV2A vertex program interpreter. See nv2a_vsh_interp.h for why it exists.
 *
 * Encoding. An instruction is four dwords; dword 0 is unused. Fields, as
 * (dword, lowest bit, width):
 *
 *   ILU op        1 25 3      MAC op        1 21 4
 *   const index   1 13 8      input index   1  9 4   (shared by A, B, C)
 *   A negate      1  8 1      A swizzle     1  0 8   (x y z w, 2 bits each,
 *   A temp        2 28 4      A mux         2 26 2    x highest)
 *   B negate      2 25 1      B swizzle     2 17 8
 *   B temp        2 13 4      B mux         2 11 2
 *   C negate      2 10 1      C swizzle     2  2 8
 *   C temp        2 0 2 (high) : 3 30 2 (low)          C mux 3 28 2
 *   MAC temp mask 3 24 4      temp dest     3 20 4
 *   ILU temp mask 3 16 4      out mask      3 12 4
 *   out to o[]    3 11 1      out address   3  3 8   (0: to c[])
 *   out from ILU  3  2 1      a0.x relative 3  1 1   final 3 0 1
 *
 * Masks are x=8 y=4 z=2 w=1. A source mux of 1 reads a temp, 2 an input,
 * 3 a constant. Temp 12 is oPos. When an instruction carries both a MAC and
 * an ILU op, the ILU's temp write goes to R1 whatever the temp field says,
 * and both units read their sources before either writes.
 *
 * The layout is checked against real programs rather than taken on trust:
 * RECOMP_VSH_DUMP disassembles each program the title uploads, and an Xbox
 * D3D program is recognisable -- DP4s against the matrix constants, ending in
 * the runtime's screen-space epilogue (RCC of R12.w, then a MAD into oPos).
 */
#include "nv2a_vsh_interp.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static uint32_t s_program[NV2A_VSH_SLOTS][4];
static float    s_const[NV2A_VSH_CONSTANTS][4];
static uint32_t s_load_slot, s_load_word, s_start_slot;
static uint32_t s_const_load, s_const_word;
static uint32_t s_cxt_write;
static volatile uint32_t s_const_gen = 1;   /* v77: bumped on every constant change */
static uint32_t s_prog_gen = 1;             /* v77: bumped when the decode is rebuilt */
static uint32_t s_cgen[NV2A_VSH_CONSTANTS]; /* v117: s_const_gen of each one's last change */

static uint32_t field(const uint32_t *ins, int dw, int lo, int width)
{
    return (ins[dw] >> lo) & ((1u << width) - 1u);
}

static void dec_invalidate(void);

/* ---- uploads ------------------------------------------------------------ */

void nv2a_vsh_set_load_slot(uint32_t slot)
{
    s_load_slot = slot;
    s_load_word = 0;
}

void nv2a_vsh_program_word(uint32_t word)
{
    if (s_load_slot < NV2A_VSH_SLOTS)
        s_program[s_load_slot][s_load_word] = word;
    dec_invalidate();
    if (++s_load_word == 4) {
        s_load_word = 0;
        s_load_slot++;
    }
}

void nv2a_vsh_set_start_slot(uint32_t slot)
{
    if (slot != s_start_slot)
        dec_invalidate();
    s_start_slot = slot;
}
void nv2a_vsh_set_cxt_write(uint32_t enable) { s_cxt_write = enable; }

void nv2a_vsh_set_constant_load(uint32_t index)
{
    s_const_load = index;
    s_const_word = 0;
}

void nv2a_vsh_constant_word(uint32_t word)
{
    s_const_gen++;
    if (s_const_load < NV2A_VSH_CONSTANTS) {
        memcpy(&s_const[s_const_load][s_const_word], &word, 4);
        s_cgen[s_const_load] = s_const_gen;
    }
    if (++s_const_word == 4) {
        s_const_word = 0;
        s_const_load++;
    }
}

void nv2a_vsh_set_constant(uint32_t index, const float v[4])
{
    s_const_gen++;
    if (index < NV2A_VSH_CONSTANTS) {
        memcpy(s_const[index], v, sizeof s_const[index]);
        s_cgen[index] = s_const_gen;
    }
}

void nv2a_vsh_set_instruction(uint32_t slot, const uint32_t words[4])
{
    if (slot < NV2A_VSH_SLOTS)
        memcpy(s_program[slot], words, sizeof s_program[slot]);
    dec_invalidate();
}

/* ---- disassembly (RECOMP_VSH_DUMP) --------------------------------------- */

static const char *const k_mac[16] = {
    "nop", "mov", "mul", "add", "mad", "dp3", "dph", "dp4",
    "dst", "min", "max", "slt", "sge", "arl", "mac14", "mac15"
};
static const char *const k_ilu[8] = {
    "nop", "mov", "rcp", "rcc", "rsq", "exp", "log", "lit"
};

static void dis_src(char *b, size_t n, const uint32_t *ins, int which)
{
    static const char sw[] = "xyzw";
    uint32_t neg, swz, mux, reg;

    if (which == 0) {
        neg = field(ins, 1, 8, 1); swz = field(ins, 1, 0, 8);
        mux = field(ins, 2, 26, 2); reg = field(ins, 2, 28, 4);
    } else if (which == 1) {
        neg = field(ins, 2, 25, 1); swz = field(ins, 2, 17, 8);
        mux = field(ins, 2, 11, 2); reg = field(ins, 2, 13, 4);
    } else {
        neg = field(ins, 2, 10, 1); swz = field(ins, 2, 2, 8);
        mux = field(ins, 3, 28, 2);
        reg = (field(ins, 2, 0, 2) << 2) | field(ins, 3, 30, 2);
    }
    if (mux == 1)
        snprintf(b, n, "%sR%u", neg ? "-" : "", reg);
    else if (mux == 2)
        snprintf(b, n, "%sv%u", neg ? "-" : "", field(ins, 1, 9, 4));
    else
        snprintf(b, n, "%sc[%s%u]", neg ? "-" : "",
                 field(ins, 3, 1, 1) ? "a0.x+" : "", field(ins, 1, 13, 8));
    {
        size_t l = strlen(b);
        if (l + 6 < n)
            snprintf(b + l, n - l, ".%c%c%c%c", sw[(swz >> 6) & 3],
                     sw[(swz >> 4) & 3], sw[(swz >> 2) & 3], sw[swz & 3]);
    }
}

static void dump_program(uint32_t start)
{
    uint32_t s;
    fprintf(stderr, "  [VSH] program at slot %u:\n", start);
    for (s = start; s < NV2A_VSH_SLOTS; s++) {
        const uint32_t *ins = s_program[s];
        char a[40], bb[40], c[40];
        dis_src(a, sizeof a, ins, 0);
        dis_src(bb, sizeof bb, ins, 1);
        dis_src(c, sizeof c, ins, 2);
        fprintf(stderr, "  [VSH] %3u %-4s %-4s A=%s B=%s C=%s  R%u mac%X ilu%X"
                " out%s%u m%X%s%s\n", s,
                k_mac[field(ins, 1, 21, 4)], k_ilu[field(ins, 1, 25, 3)],
                a, bb, c, field(ins, 3, 20, 4), field(ins, 3, 24, 4),
                field(ins, 3, 16, 4), field(ins, 3, 11, 1) ? "o" : "c",
                field(ins, 3, 3, 8), field(ins, 3, 12, 4),
                field(ins, 3, 2, 1) ? " ilu" : " mac",
                field(ins, 3, 0, 1) ? " FINAL" : "");
        if (field(ins, 3, 0, 1))
            break;
    }
    fflush(stderr);
}

/* v95: for frame traces -- the running program's raw words and every
 * non-zero constant, each distinct program once per trace (reset by
 * nv2a_vsh_trace_reset), so a draw can be replayed off-line exactly. */
static uint32_t s_tr_seen[64];
static int s_tr_n;
void nv2a_vsh_trace_reset(void) { s_tr_n = 0; }
void nv2a_vsh_trace_dump(void)
{
    uint32_t h = 2166136261u, t;
    int i, k;
    for (t = s_start_slot; t < NV2A_VSH_SLOTS; t++) {
        for (i = 0; i < 4; i++)
            h = (h ^ s_program[t][i]) * 16777619u;
        if (field(s_program[t], 3, 0, 1))
            break;
    }
    for (k = 0; k < NV2A_VSH_CONSTANTS; k++)
        for (i = 0; i < 4; i++) {
            uint32_t b;
            memcpy(&b, &s_const[k][i], 4);
            h = (h ^ b) * 16777619u;
        }
    for (i = 0; i < s_tr_n; i++)
        if (s_tr_seen[i] == h) {
            fprintf(stderr, "[FTRACE]     program %08X (as before)\n", h);
            return;
        }
    if (s_tr_n < 64)
        s_tr_seen[s_tr_n++] = h;
    fprintf(stderr, "[FTRACE]     program %08X from slot %u\n", h, s_start_slot);
    for (t = s_start_slot; t < NV2A_VSH_SLOTS; t++) {
        fprintf(stderr, "[FTRACE]       ins %3u %08X %08X %08X %08X\n", t,
                s_program[t][0], s_program[t][1], s_program[t][2], s_program[t][3]);
        if (field(s_program[t], 3, 0, 1))
            break;
    }
    for (k = 0; k < NV2A_VSH_CONSTANTS; k++)
        if (s_const[k][0] != 0.0f || s_const[k][1] != 0.0f || s_const[k][2] != 0.0f
                || s_const[k][3] != 0.0f)
            fprintf(stderr, "[FTRACE]       c%-3d %.9g %.9g %.9g %.9g\n", k,
                    s_const[k][0], s_const[k][1], s_const[k][2], s_const[k][3]);
    dump_program(s_start_slot);
}

/* v97: is the running program D3D's own pass-through for pre-transformed
 * (XYZRHW) vertices (or one starting as it does: the game's own)? The XDK loads it for D3DFVF_XYZRHW draws: oPos = v0 *
 * c[0] + c[1] with w = 1/rhw, colours and texture coordinates copied. Its
 * output is already in screen space; the hardware draws it flat. Matched on
 * its first five instructions, which are the whole computation. */
int nv2a_vsh_program_is_passthrough(const uint32_t (*prog)[4], uint32_t start)
{
    static const uint32_t ref[5][4] = {
        {0x00000000, 0x0020001B, 0x0836106C, 0x2F100FF8},
        {0x00000000, 0x0420061B, 0x083613FC, 0x5011F818},
        {0x00000000, 0x002008FF, 0x0836106C, 0x2070F828},
        {0x00000000, 0x0240081B, 0x1436186C, 0x2F20F824},
        {0x00000000, 0x0060201B, 0x2436106C, 0x3070F800}};
    return start + 5 <= NV2A_VSH_SLOTS && !memcmp(prog[start], ref, sizeof ref);
}

int nv2a_vsh_is_passthrough(void)
{
    static uint32_t gen = 0;
    static int res;
    if (gen == s_prog_gen && gen)
        return res;
    gen = s_prog_gen;
    res = nv2a_vsh_program_is_passthrough((const uint32_t (*)[4])s_program, s_start_slot);
    return res;
}

const float *nv2a_vsh_constant(uint32_t index)
{
    return s_const[index < NV2A_VSH_CONSTANTS ? index : 0];
}

void nv2a_vsh_constant_component(uint32_t index, uint32_t comp, uint32_t word)
{
    s_const_gen++;
    if (index < NV2A_VSH_CONSTANTS && comp < 4) {
        memcpy(&s_const[index][comp], &word, 4);
        s_cgen[index] = s_const_gen;
    }
}

/* ---- execution ----------------------------------------------------------- */

/* The program is decoded once, when it changes, rather than field by field for
 * every vertex: JSRF runs about 1.3 million vertices a second through this,
 * and pulling bit fields out of four dwords per instruction per vertex was
 * most of the cost. The decoded form also makes nv2a_vsh_run reentrant (it
 * only reads shared state), so the executor can transform one batch on
 * several threads at once -- see nv2a_vsh_prepare. */

typedef struct { float v[4]; } vec4;

typedef struct {
    uint8_t  mux;          /* 1 temp, 2 input, else constant */
    uint8_t  neg;
    uint8_t  sw[4];
    uint8_t  rel;          /* constant index + a0.x */
    uint16_t reg;          /* temp (12 = oPos), input, or constant index */
} VshSrc;

typedef struct {
    VshSrc   src[3];
    uint8_t  mac, ilu, mac_mask, ilu_mask, tdst, omask, oaddr;
    uint8_t  out_ilu, out_reg, final;
} VshIns;

static VshIns   s_dec[NV2A_VSH_SLOTS];
static int      s_dec_n;            /* instructions to the FINAL one; 0 none */
static volatile int s_dec_valid;

static void dec_invalidate(void) { s_dec_valid = 0; }

static void dec_src(VshSrc *d, const uint32_t *ins, int which)
{
    uint32_t neg, swz, mux, reg;
    if (which == 0) {
        neg = field(ins, 1, 8, 1); swz = field(ins, 1, 0, 8);
        mux = field(ins, 2, 26, 2); reg = field(ins, 2, 28, 4);
    } else if (which == 1) {
        neg = field(ins, 2, 25, 1); swz = field(ins, 2, 17, 8);
        mux = field(ins, 2, 11, 2); reg = field(ins, 2, 13, 4);
    } else {
        neg = field(ins, 2, 10, 1); swz = field(ins, 2, 2, 8);
        mux = field(ins, 3, 28, 2);
        reg = (field(ins, 2, 0, 2) << 2) | field(ins, 3, 30, 2);
    }
    d->neg = (uint8_t)neg;
    d->sw[0] = (swz >> 6) & 3; d->sw[1] = (swz >> 4) & 3;
    d->sw[2] = (swz >> 2) & 3; d->sw[3] = swz & 3;
    d->rel = 0;
    if (mux == 1) {
        d->mux = 1;
        d->reg = (uint16_t)(reg <= 12 ? reg : 0);   /* 13-15 read R0, as before */
    } else if (mux == 2) {
        d->mux = 2;
        d->reg = (uint16_t)field(ins, 1, 9, 4);
    } else {
        d->mux = 3;
        d->reg = (uint16_t)field(ins, 1, 13, 8);
        d->rel = (uint8_t)field(ins, 3, 1, 1);
    }
}

/* Decode the program that starts at slot `start` up to its FINAL instruction;
 * returns the count, 0 when no instruction is marked final. */
static int decode_from(const uint32_t (*prog)[4], uint32_t start, VshIns *dec)
{
    uint32_t s;
    int n = 0;
    for (s = start; s < NV2A_VSH_SLOTS; s++) {
        const uint32_t *ins = prog[s];
        VshIns *d = &dec[n++];
        int k;
        for (k = 0; k < 3; k++)
            dec_src(&d->src[k], ins, k);
        d->mac = (uint8_t)field(ins, 1, 21, 4);
        d->ilu = (uint8_t)field(ins, 1, 25, 3);
        d->mac_mask = (uint8_t)field(ins, 3, 24, 4);
        d->ilu_mask = (uint8_t)field(ins, 3, 16, 4);
        d->tdst = (uint8_t)field(ins, 3, 20, 4);
        d->omask = (uint8_t)field(ins, 3, 12, 4);
        d->oaddr = (uint8_t)field(ins, 3, 3, 8);
        d->out_ilu = (uint8_t)field(ins, 3, 2, 1);
        d->out_reg = (uint8_t)field(ins, 3, 11, 1);
        d->final = (uint8_t)field(ins, 3, 0, 1);
        if (d->final)
            return n;
    }
    return 0;
}

void nv2a_vsh_prepare(void)
{
    static int dump = -1;
    static uint32_t dumped[16];
    static int ndumped;

    if (s_dec_valid)
        return;
    if (dump < 0)
        dump = getenv("RECOMP_VSH_DUMP") != NULL;
    if (dump && ndumped < 16) {
        /* By content: titles reload different programs into the same slot. */
        uint32_t h = 2166136261u, t;
        int i, seen = 0;
        for (t = s_start_slot; t < NV2A_VSH_SLOTS; t++) {
            for (i = 0; i < 4; i++)
                h = (h ^ s_program[t][i]) * 16777619u;
            if (field(s_program[t], 3, 0, 1))
                break;
        }
        for (i = 0; i < ndumped; i++)
            if (dumped[i] == h) seen = 1;
        if (!seen) {
            dumped[ndumped++] = h;
            dump_program(s_start_slot);
        }
    }
    s_dec_n = decode_from((const uint32_t (*)[4])s_program, s_start_slot, s_dec);
    s_dec_valid = 1;
    s_prog_gen++;
}

/* v77: the program and constants for the GPU's vertex shader (nv2a_render.c),
 * which runs the same decode on the graphics card. */
static uint32_t pack_src(const VshSrc *s)
{
    uint32_t sw = ((uint32_t)s->sw[0] << 6) | ((uint32_t)s->sw[1] << 4)
                | ((uint32_t)s->sw[2] << 2) | s->sw[3];
    return (s->mux & 3u) | ((uint32_t)(s->neg & 1) << 2) | (sw << 3)
         | ((uint32_t)(s->rel & 1) << 11) | ((uint32_t)(s->reg & 0xFF) << 12);
}

static void pack_decoded(const VshIns *dec, int n, uint32_t out[NV2A_VSH_SLOTS][4])
{
    int k;
    for (k = 0; k < n; k++) {
        const VshIns *d = &dec[k];
        out[k][0] = pack_src(&d->src[0]) | ((uint32_t)d->oaddr << 20)
                  | ((uint32_t)(d->out_reg & 1) << 28) | ((uint32_t)(d->out_ilu & 1) << 29);
        out[k][1] = pack_src(&d->src[1]);
        out[k][2] = pack_src(&d->src[2]);
        out[k][3] = (d->mac & 15u) | ((uint32_t)(d->ilu & 7u) << 4)
                  | ((uint32_t)(d->mac_mask & 15u) << 7) | ((uint32_t)(d->ilu_mask & 15u) << 11)
                  | ((uint32_t)(d->tdst & 15u) << 15) | ((uint32_t)(d->omask & 15u) << 19);
    }
}

int nv2a_vsh_gpu_program(uint32_t out[NV2A_VSH_SLOTS][4], uint32_t *gen)
{
    if (!s_dec_valid)
        nv2a_vsh_prepare();
    if (gen) *gen = s_prog_gen;
    if (out)
        pack_decoded(s_dec, s_dec_n, out);
    return s_dec_n;
}

int nv2a_vsh_pack_program(const uint32_t (*prog)[4], uint32_t start,
                          uint32_t out[NV2A_VSH_SLOTS][4])
{
    VshIns dec[NV2A_VSH_SLOTS];
    int n = decode_from(prog, start, dec);
    pack_decoded(dec, n, out);
    return n;
}

/* The inputs (v0..v15) read by the program at slot `start` of any program image: pure. */
uint32_t nv2a_vsh_program_inputs(const uint32_t (*prog)[4], uint32_t start)
{
    VshIns dec[NV2A_VSH_SLOTS];
    uint32_t m = 0;
    int n = decode_from(prog, start, dec), k, j;
    for (k = 0; k < n; k++)
        for (j = 0; j < 3; j++)
            if (dec[k].src[j].mux == 2)
                m |= 1u << (dec[k].src[j].reg & 15);
    return m;
}

uint32_t nv2a_vsh_input_mask(void)
{
    uint32_t m = 0;
    int k, j;
    if (!s_dec_valid)
        nv2a_vsh_prepare();
    for (k = 0; k < s_dec_n; k++)
        for (j = 0; j < 3; j++)
            if (s_dec[k].src[j].mux == 2)
                m |= 1u << (s_dec[k].src[j].reg & 15);
    return m;
}

const float *nv2a_vsh_constants(uint32_t *gen)
{
    if (gen) *gen = s_const_gen;
    return &s_const[0][0];
}

/* v117: the constants changed after generation `since`, as a range
 * [*lo, *hi). Returns 0 when none did. */
int nv2a_vsh_constants_changed(uint32_t since, uint32_t *lo, uint32_t *hi)
{
    uint32_t i, l = NV2A_VSH_CONSTANTS, h = 0;
    for (i = 0; i < NV2A_VSH_CONSTANTS; i++)
        if ((int32_t)(s_cgen[i] - since) > 0) {
            if (i < l) l = i;
            h = i + 1;
        }
    *lo = l; *hi = h;
    return h > l;
}

int nv2a_vsh_writes_constants(void)
{
    return s_cxt_write != 0;
}

static inline vec4 read_src(const VshSrc *d, const float in[NV2A_VSH_INPUTS][4],
                            const vec4 *R, int a0)
{
    const float *s;
    vec4 r;

    if (d->mux == 1)
        s = R[d->reg].v;
    else if (d->mux == 2)
        s = in[d->reg];
    else {
        int ci = (int)d->reg;
        if (d->rel)
            ci += a0;
        if (ci < 0 || ci >= NV2A_VSH_CONSTANTS)
            ci = 0;
        s = s_const[ci];
    }
    r.v[0] = s[d->sw[0]];
    r.v[1] = s[d->sw[1]];
    r.v[2] = s[d->sw[2]];
    r.v[3] = s[d->sw[3]];
    if (d->neg) {
        r.v[0] = -r.v[0]; r.v[1] = -r.v[1];
        r.v[2] = -r.v[2]; r.v[3] = -r.v[3];
    }
    return r;
}

static inline void write_masked(float *dst, const vec4 *src, uint32_t mask)
{
    if (mask & 8) dst[0] = src->v[0];
    if (mask & 4) dst[1] = src->v[1];
    if (mask & 2) dst[2] = src->v[2];
    if (mask & 1) dst[3] = src->v[3];
}

static inline vec4 splat(float f)
{
    vec4 r;
    r.v[0] = r.v[1] = r.v[2] = r.v[3] = f;
    return r;
}

static inline vec4 run_mac(uint32_t op, vec4 a, vec4 b, vec4 c, int *a0)
{
    vec4 r = a;
    int i;

    switch (op) {
    case 1: break;                                            /* mov */
    case 2: for (i = 0; i < 4; i++) r.v[i] = a.v[i] * b.v[i]; break;
    case 3: for (i = 0; i < 4; i++) r.v[i] = a.v[i] + c.v[i]; break;
    case 4: for (i = 0; i < 4; i++) r.v[i] = a.v[i] * b.v[i] + c.v[i]; break;
    case 5: r = splat(a.v[0]*b.v[0] + a.v[1]*b.v[1] + a.v[2]*b.v[2]); break;
    case 6: r = splat(a.v[0]*b.v[0] + a.v[1]*b.v[1] + a.v[2]*b.v[2]
                      + b.v[3]); break;                        /* dph */
    case 7: r = splat(a.v[0]*b.v[0] + a.v[1]*b.v[1] + a.v[2]*b.v[2]
                      + a.v[3]*b.v[3]); break;
    case 8: r.v[0] = 1.0f; r.v[1] = a.v[1] * b.v[1];            /* dst */
            r.v[2] = a.v[2]; r.v[3] = b.v[3]; break;
    case 9: for (i = 0; i < 4; i++) r.v[i] = a.v[i] < b.v[i] ? a.v[i] : b.v[i]; break;
    case 10: for (i = 0; i < 4; i++) r.v[i] = a.v[i] >= b.v[i] ? a.v[i] : b.v[i]; break;
    case 11: for (i = 0; i < 4; i++) r.v[i] = a.v[i] < b.v[i] ? 1.0f : 0.0f; break;
    case 12: for (i = 0; i < 4; i++) r.v[i] = a.v[i] >= b.v[i] ? 1.0f : 0.0f; break;
    case 13: *a0 = (int)floorf(a.v[0] + 0.001f); break;         /* arl */
    default: break;
    }
    return r;
}

static inline vec4 run_ilu(uint32_t op, vec4 c)
{
    float x = c.v[0];
    vec4 r = c;

    switch (op) {
    case 1: break;                                            /* mov */
    case 2: r = splat(x == 0.0f ? INFINITY : 1.0f / x); break;  /* rcp */
    case 3: {                                                  /* rcc */
        float f = 1.0f / x;
        if (fabsf(f) < 5.42101e-20f) f = f < 0 ? -5.42101e-20f : 5.42101e-20f;
        if (fabsf(f) > 1.884467e19f) f = f < 0 ? -1.884467e19f : 1.884467e19f;
        r = splat(f);
        break;
    }
    case 4: r = splat(1.0f / sqrtf(fabsf(x))); break;           /* rsq */
    case 5: {                                                  /* exp */
        float fl = floorf(x);
        r.v[0] = exp2f(fl); r.v[1] = x - fl; r.v[2] = exp2f(x); r.v[3] = 1.0f;
        break;
    }
    case 6: {                                                  /* log */
        float ax = fabsf(x);
        if (ax == 0.0f) {
            r.v[0] = r.v[2] = -INFINITY; r.v[1] = 1.0f;
        } else {
            float e = floorf(log2f(ax));
            r.v[0] = e; r.v[1] = ax / exp2f(e); r.v[2] = log2f(ax);
        }
        r.v[3] = 1.0f;
        break;
    }
    case 7: {                                                  /* lit */
        float nl = c.v[0] > 0.0f ? c.v[0] : 0.0f;
        float nh = c.v[1] > 0.0f ? c.v[1] : 0.0f;
        float p = c.v[3] < -127.9961f ? -127.9961f
                : (c.v[3] > 127.9961f ? 127.9961f : c.v[3]);
        r.v[0] = 1.0f; r.v[1] = nl;
        r.v[2] = c.v[0] > 0.0f ? powf(nh, p) : 0.0f; r.v[3] = 1.0f;
        break;
    }
    default: break;
    }
    return r;
}

int nv2a_vsh_run(const float in[NV2A_VSH_INPUTS][4], Nv2aVshOutput *out)
{
    vec4 R[13];                     /* R0-R11, R12 = oPos */
    float outregs[13][4];
    int a0 = 0, k;

    if (!s_dec_valid)
        nv2a_vsh_prepare();
    if (!s_dec_n)
        return 0;

    memset(R, 0, sizeof R);
    memset(outregs, 0, sizeof outregs);
    outregs[3][3] = outregs[4][3] = 1.0f;      /* colours default opaque */
    /* Unwritten texture coordinates are (0,0,0,1), as xemu initialises them:
     * a projective stage divides by q, and q = 0 would put every texel of an
     * unwritten stage at infinity. */
    outregs[9][3] = outregs[10][3] = outregs[11][3] = outregs[12][3] = 1.0f;

    for (k = 0; k < s_dec_n; k++) {
        const VshIns *d = &s_dec[k];
        vec4 a = read_src(&d->src[0], in, R, a0);
        vec4 b = read_src(&d->src[1], in, R, a0);
        vec4 c = read_src(&d->src[2], in, R, a0);
        vec4 mres = {{0, 0, 0, 0}}, ires = {{0, 0, 0, 0}};

        if (d->mac)
            mres = run_mac(d->mac, a, b, c, &a0);
        if (d->ilu)
            ires = run_ilu(d->ilu, c);

        if (d->mac && d->mac != 13 && d->mac_mask && d->tdst <= 12)
            write_masked(R[d->tdst].v, &mres, d->mac_mask);
        if (d->ilu && d->ilu_mask) {
            /* Paired with any MAC op, the ILU can only write R1 -- even when
             * the MAC half writes no temp at all. The D3D epilogue is exactly
             * that: `mul o[0].xyz` beside `rcc R1.x`, then `mad` with R1.x.
             * Sending the rcc to the temp field (R7 there) left R1.x at 0 and
             * put every vertex of every 3D batch at c[59]. */
            uint32_t it = d->mac ? 1u : d->tdst;
            if (it <= 12)
                write_masked(R[it].v, &ires, d->ilu_mask);
        }
        if (d->omask) {
            const vec4 *src = d->out_ilu ? &ires : &mres;
            if (!d->out_reg) {                            /* to c[] */
                if (s_cxt_write && d->oaddr < NV2A_VSH_CONSTANTS) {
                    write_masked(s_const[d->oaddr], src, d->omask);
                    s_cgen[d->oaddr] = ++s_const_gen;
                }
            } else if (d->oaddr == 0) {
                write_masked(R[12].v, src, d->omask);
            } else if (d->oaddr < 13) {
                write_masked(outregs[d->oaddr], src, d->omask);
            }
        }
    }
    memcpy(out->pos, R[12].v, sizeof out->pos);
    memcpy(out->d0, outregs[3], sizeof out->d0);
    memcpy(out->d1, outregs[4], sizeof out->d1);
    memcpy(out->fog, outregs[5], sizeof out->fog);
    memcpy(out->tex[0], outregs[9], sizeof out->tex[0]);
    memcpy(out->tex[1], outregs[10], sizeof out->tex[1]);
    memcpy(out->tex[2], outregs[11], sizeof out->tex[2]);
    memcpy(out->tex[3], outregs[12], sizeof out->tex[3]);
    return 1;
}

/* The constants the program takes oPos.x, y, z and w from (each by a dp4 against c[k] writing that
 * component of oPos, the projection's rows), or -1 each. Pure. */
void nv2a_vsh_program_pos_rows(const uint32_t (*prog)[4], uint32_t start, int rows[4])
{
    static VshIns dec[NV2A_VSH_SLOTS];
    int n = decode_from(prog, start, dec), i, c;
    rows[0] = rows[1] = rows[2] = rows[3] = -1;
    for (i = 0; i < n; i++) {
        const VshIns *d = &dec[i];
        if (!d->out_reg || d->oaddr != 0)
            continue;
        for (c = 0; c < 4; c++)
            if (d->omask & (8 >> c))
                rows[c] = (!d->out_ilu && d->mac == 7 && d->src[1].mux == 3 && !d->src[1].rel)
                          ? d->src[1].reg : -1;
    }
}
