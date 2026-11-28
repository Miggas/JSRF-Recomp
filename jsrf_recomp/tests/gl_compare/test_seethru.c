/* v312u: the see-through fix's scene -- glass (blended, alpha test, depth
 * writes), an opaque quad behind it drawn after it, smoke (no depth writes)
 * over both. Without the fix the quad is hidden behind the glass; with it the
 * quad shows. Pixels: (150,150) glass only, (320,230) glass over the quad,
 * (320,265) the smoke. TEST_SEE_STENCIL=1 (v312y): the glass with the stencil
 * test on, as a breakable pane's object. Built like test_vertex_gpu.c. */
#include <stdio.h>
#include <stdlib.h>
#include <stdint.h>
#include <stddef.h>
#include <string.h>
#include <math.h>
#include <sys/mman.h>
#include <time.h>
#include <pthread.h>

/* ---- stubs for the runtime the executor links against ---- */
static uint8_t *g_mem;
ptrdiff_t xbox_GetMemoryOffset(void) { return (ptrdiff_t)g_mem; }
uint32_t g_xbox_image_lo = 0x10000, g_xbox_image_hi = 0x20000;
uint32_t xbox_ContiguousAllocatedBytes(void) { return 0x01000000; }
void xbox_FramebufferWindowFrameStats(uint32_t d) { (void)d; }
void xbox_FramebufferWindowPresent(uint32_t a, uint32_t b) { (void)a; (void)b; }
void xbox_FramebufferWindowSet(uint32_t a, uint32_t b, uint32_t c, uint32_t d) { (void)a;(void)b;(void)c;(void)d; }
void xbox_FramebufferWindowStart(void) {}
static uint32_t *g_cap; static int g_caps;
int xbox_FramebufferWindowAccepts(uint32_t w, uint32_t h) { return getenv("TEST_WIN") && w == 640 && h == 480; }
int xbox_FramebufferWindowPresentPixels(const uint32_t *px, uint32_t w, uint32_t h)
{ uint32_t y; if (!g_cap) g_cap = malloc(640*480*4); for (y = 0; y < h; y++) memcpy(g_cap + y*w, px + (h-1-y)*w, w*4); g_caps++; return 1; }
void xbox_Nv2aFrameCounterFlip(void) {}
typedef union { struct { uint32_t lo; int32_t hi; } u; long long QuadPart; } LI;
int QueryPerformanceCounter(LI *l) { struct timespec t; clock_gettime(CLOCK_MONOTONIC, &t); l->QuadPart = t.tv_sec * 1000000000ll + t.tv_nsec; return 1; }
int QueryPerformanceFrequency(LI *l) { l->QuadPart = 1000000000ll; return 1; }
unsigned long GetCurrentThreadId(void) { return 1; }

void nv2a_pb_exec_method(uint32_t subch, uint32_t method, uint32_t param);

static void M(uint32_t m, uint32_t p) { nv2a_pb_exec_method(0, m, p); }
static void MF(uint32_t m, float f) { uint32_t p; memcpy(&p, &f, 4); M(m, p); }

#define SURF_OFF 0x00100000u      /* -> VA 0x80100000 */
#define TEX_OFF  0x00200000u
#define TEX2_OFF 0x00210000u
#define VB_OFF   0x00300000u
#define VA(o) (0x80000000u + (o))

typedef struct { float x, y, z; uint32_t c; float u, v; } Vtx;

static void put_vtx(int i, float x, float y, float z, uint32_t c, float u, float v)
{
    Vtx *vb = (Vtx *)(g_mem + VA(VB_OFF));
    vb[i].x = x; vb[i].y = y; vb[i].z = z; vb[i].c = c; vb[i].u = u; vb[i].v = v;
}

static void draw(int prim, int first, int count)
{
    M(0x17FC, (uint32_t)prim);
    M(0x1810, (uint32_t)first | ((uint32_t)(count - 1) << 24));
    M(0x17FC, 0);
}


/* v77 test: a vertex program, run by the CPU interpreter or the GPU shader. */
typedef struct { int neg, swz, mux, reg; } Src;
static void enc(uint32_t w[4], int mac, int ilu, int cidx, int vidx, Src A, Src B, Src C,
                int macmask, int tdst, int ilumask, int omask, int out_o, int oaddr,
                int out_ilu, int rel, int final)
{
    w[0] = 0;
    w[1] = (uint32_t)ilu << 25 | (uint32_t)mac << 21 | (uint32_t)cidx << 13 | (uint32_t)vidx << 9
         | (uint32_t)A.neg << 8 | (uint32_t)A.swz;
    w[2] = (uint32_t)A.reg << 28 | (uint32_t)A.mux << 26 | (uint32_t)B.neg << 25
         | (uint32_t)B.swz << 17 | (uint32_t)B.reg << 13 | (uint32_t)B.mux << 11
         | (uint32_t)C.neg << 10 | (uint32_t)C.swz << 2 | ((uint32_t)C.reg >> 2);
    w[3] = ((uint32_t)C.reg & 3) << 30 | (uint32_t)C.mux << 28 | (uint32_t)macmask << 24
         | (uint32_t)tdst << 20 | (uint32_t)ilumask << 16 | (uint32_t)omask << 12
         | (uint32_t)out_o << 11 | (uint32_t)oaddr << 3 | (uint32_t)out_ilu << 2
         | (uint32_t)rel << 1 | (uint32_t)final;
}
#define XYZW 0x1B
#define XXXX 0x00
#define WWWW 0xFF
static void run_program_test(void)
{
    Src none = {0, XYZW, 3, 0};
    uint32_t P[16][4];
    int n = 0, i;
    Src v0 = {0, XYZW, 2, 0}, c = {0, XYZW, 3, 0}, R12 = {0, XYZW, 1, 12}, R12w = {0, WWWW, 1, 12};
    Src R1x = {0, XXXX, 1, 1}, cx = {0, XXXX, 3, 0}, R3 = {0, XYZW, 1, 3}, R4 = {0, XYZW, 1, 4};
    Src R5 = {0, XYZW, 1, 5}, R6 = {0, XYZW, 1, 6}, nc = {1, XYZW, 3, 0};
    for (i = 0; i < 4; i++)                        /* dp4 o[0].? = v0, c[96+i] */
        enc(P[n++], 7, 0, 96 + i, 0, v0, c, none, 0, 0, 0, 8 >> i, 1, 0, 0, 0, 0);
    /* mul o[0].xyz = R12, c58 ; rcc R1.x = R12.w */
    enc(P[n++], 2, 3, 58, 0, R12, c, R12w, 0, 7, 8, 14, 1, 0, 0, 0, 0);
    /* mad o[0].xyz = R12, R1.x, c59 */
    enc(P[n++], 4, 0, 59, 0, R12, R1x, c, 0, 0, 0, 14, 1, 0, 0, 0, 0);
    /* arl a0 = c101.x */
    enc(P[n++], 13, 0, 101, 0, cx, none, none, 0, 0, 0, 0, 0, 0, 0, 0, 0);
    /* mul oD0 = v3, c[a0+102] */
    { Src v3 = {0, XYZW, 2, 3};
      enc(P[n++], 2, 0, 102, 3, v3, c, none, 0, 0, 0, 15, 1, 3, 0, 1, 0); }
    /* exp R3 = c104.x ; log R4 = c105.x ; lit R5 = c106 */
    enc(P[n++], 0, 5, 104, 0, none, none, cx, 0, 3, 15, 0, 0, 0, 0, 0, 0);
    enc(P[n++], 0, 6, 105, 0, none, none, cx, 0, 4, 15, 0, 0, 0, 0, 0, 0);
    enc(P[n++], 0, 7, 106, 0, none, none, c, 0, 5, 15, 0, 0, 0, 0, 0, 0);
    /* mad R6 = R3, c107, R4 ; max R6 = R6, -c107 (dst mask xy) ; rsq R6.z = c105.x */
    enc(P[n++], 4, 0, 107, 0, R3, c, R4, 15, 6, 0, 0, 0, 0, 0, 0, 0);
    enc(P[n++], 10, 0, 107, 0, R6, nc, none, 12, 6, 0, 0, 0, 0, 0, 0, 0);
    /* dp3 R6.w = R5, c107 */
    enc(P[n++], 5, 0, 107, 0, R5, c, none, 1, 6, 0, 0, 0, 0, 0, 0, 0);
    /* mul oT0 = v9, R6 * (scaled via mad: oT0 = v9 * c108 + R6) FINAL */
    { Src v9 = {0, XYZW, 2, 9};
      enc(P[n++], 4, 0, 108, 9, v9, c, R6, 0, 0, 0, 15, 1, 9, 0, 0, 1); }
    M(0x1E9C, 0);                                  /* PROGRAM_LOAD slot 0 */
    for (i = 0; i < n; i++) { int k; for (k = 0; k < 4; k++) M(0x0B00 + (k * 4), P[i][k]); }
    M(0x1EA0, 0);                                  /* PROGRAM_START */
    {
        static const float cs[][4] = {
            {1,0,0,0},{0,1,0,0},{0,0,1,0},{0,0,0,1},           /* 96-99 */
            {0,0,0,0},{2.0f,0,0,0},{0.1f,0.2f,0.3f,1},{0.5f,1.0f,0.75f,1},  /* 100-103 */
            {1.3f,0,0,0},{8.0f,0,0,0},{0.7f,0.5f,0,2.0f},{0.25f,0.5f,1.0f,1.0f}, /* 104-107 */
            {1.0f,1.0f,1,1} };                                  /* 108 */
        float c58[4] = {1,1,1,1}, c59[4] = {0,0,0,0};
        int k;
        M(0x1EA4, 58); for (k = 0; k < 4; k++) MF(0x0B80 + 4*k, c58[k]);
        for (k = 0; k < 4; k++) MF(0x0B80 + 4*k, c59[k]);
        M(0x1EA4, 96);
        for (i = 0; i < 13; i++) for (k = 0; k < 4; k++) MF(0x0B80 + 4*((i*4+k)&31), cs[i][k]);
    }
    M(0x1E94, 2);                                  /* program mode */
}

int main(int argc, char **argv)
{
    int i;
    const char *out = argc > 1 ? argv[1] : "out.raw";
    g_mem = mmap(NULL, 0x100000000ull, PROT_READ | PROT_WRITE,
                 MAP_PRIVATE | MAP_ANONYMOUS | MAP_NORESERVE, -1, 0);
    if (g_mem == MAP_FAILED) { perror("mmap"); return 1; }

    /* Linear 64x64 A8R8G8B8 checker texture, texel coordinates. */
    {
        uint32_t *t = (uint32_t *)(g_mem + VA(TEX_OFF)), x, y;
        for (y = 0; y < 64; y++)
            for (x = 0; x < 64; x++)
                t[y * 64 + x] = ((x / 8 + y / 8) & 1) ? 0xFFFFC000u : 0xFF2040FFu;
    }
    /* Swizzled 32x32 A8R8G8B8 gradient (format 0x06), normalised coords. */
    {
        uint32_t lin[32 * 32], x, y;
        extern void test_swizzle(void *dst, const void *src, uint32_t w, uint32_t h);
        for (y = 0; y < 32; y++)
            for (x = 0; x < 32; x++)
                lin[y * 32 + x] = 0xFF000000u | (x * 8) << 16 | (y * 8) << 8 | 0x40;
        test_swizzle(g_mem + VA(TEX2_OFF), lin, 32, 32);
    }

    /* Surface: 640x480 R5G6B5, pitch 1280, Z24S8. */
    M(0x0200, 0u | (640u << 16));
    M(0x0204, 0u | (480u << 16));
    M(0x0208, 0x03u | (0x2u << 4));
    M(0x020C, 1280u | (2560u << 16));
    M(0x0210, SURF_OFF);
    M(0x0214, 0x00500000u);           /* zeta offset */
    M(0x1D90, 0x000020E4u);           /* packed 565 clear */
    M(0x1D8C, 0xFFFFFF00u);           /* depth far, stencil 0 */
    M(0x1D94, 0xF3u);

    /* Fixed function, composite = identity, viewport offset 0. */
    M(0x1E94, 0);
    for (i = 0; i < 16; i++)
        MF(0x0680 + i * 4, (i % 5 == 0) ? 1.0f : 0.0f);
    for (i = 0; i < 4; i++) MF(0x0A20 + i * 4, 0.0f);
    /* Vertex arrays: pos float3, diffuse D3DCOLOR, uv float2; stride 24. */
    M(0x1720 + 0 * 4, VB_OFF);      M(0x1760 + 0 * 4, 2 | (3 << 4) | (24 << 8));
    M(0x1720 + 3 * 4, VB_OFF + 12); M(0x1760 + 3 * 4, 0 | (4 << 4) | (24 << 8));
    M(0x1720 + 9 * 4, VB_OFF + 16); M(0x1760 + 9 * 4, 2 | (2 << 4) | (24 << 8));
    for (i = 1; i < 16; i++)
        if (i != 3 && i != 9) M(0x1760 + i * 4, 2 | (0 << 4));

    /* Combiners: r0 = t0 * v0, both portions; final combiner off. */
    M(0x0AC0, 0x08040000u); M(0x1E40, 0x000000C0u);
    M(0x0260, 0x18140000u); M(0x0AA0, 0x000000C0u);
    M(0x1E70, 0x00000001u);           /* stage 0: 2D */
    M(0x1E60, 0x00000001u);           /* one stage */

    /* Texture stage 0: linear A8R8G8B8 64x64. */
    M(0x1B00, TEX_OFF);
    M(0x1B04, (0x12u << 8) | (1u << 4));
    M(0x1B08, 0x0101u);               /* wrap u/v */
    M(0x1B10, 256u << 16);            /* pitch */
    M(0x1B1C, (64u << 16) | 64u);
    M(0x1B14, 0x01010000u);           /* nearest */

    {   /* TEST_SEE_FRAMES=n: the scene n times (the see-through fix learns over frames) */
    int fr, nfr = getenv("TEST_SEE_FRAMES") ? atoi(getenv("TEST_SEE_FRAMES")) : 1;
    for (fr = 0; fr < nfr; fr++) {
    if (fr) M(0x1D94, 0xF3u);
    M(0x030C, 1); M(0x0354, 0x203); M(0x035C, 1);   /* depth LEQUAL, write */
    M(0x0AC0, 0x04200000u); M(0x0260, 0x14200000u);   /* r0 = v0 */
    M(0x1E70, 0);
    /* a wall: blended, alpha test, depth writes, but alpha 255 all over (no
     * see-through pixels: learnt and drawn whole) */
    M(0x0304, 1); M(0x0344, 0x302); M(0x0348, 0x303); M(0x0350, 0x8006);
    M(0x0300, 1); M(0x033C, 0x204); M(0x0340, 0);
    put_vtx(12, 560, 420, 2000000, 0xFF808080u, 0, 0);
    put_vtx(13, 620, 420, 2000000, 0xFF808080u, 0, 0);
    put_vtx(14, 620, 470, 2000000, 0xFF808080u, 0, 0);
    draw(5, 12, 3);                   /* a triangle: not the glass's kind */
    M(0x0304, 0); M(0x0300, 0);
    /* glass: half red, blended, alpha test GREATER 0, writes depth, in front */
    M(0x0304, 1); M(0x0344, 0x302); M(0x0348, 0x303); M(0x0350, 0x8006);
    M(0x0300, 1); M(0x033C, 0x204); M(0x0340, 0);
    if (getenv("TEST_SEE_STENCIL")) {   /* the glass with the stencil test, as an object's */
        M(0x032C, 1); M(0x0364, 0x207); M(0x0368, 1); M(0x036C, 0xFF); M(0x0360, 0xFF);
        M(0x0370, 0x1E00); M(0x0374, 0x1E00); M(0x0378, 0x0000);
    }
    put_vtx(0, 100, 100, 4000000, 0x80FF0000u, 0, 0);
    put_vtx(1, 400, 100, 4000000, 0x80FF0000u, 0, 0);
    put_vtx(2, 400, 300, 4000000, 0x80FF0000u, 0, 0);
    put_vtx(3, 100, 300, 4000000, 0x80FF0000u, 0, 0);
    draw(8, 0, 4);
    if (getenv("TEST_SEE_TWO")) {       /* the same glass again, 200 px right (its constants
                                         * changed in between: v313x) */
        MF(0x0680 + 3 * 4, 200.0f);
        draw(8, 0, 4);
        MF(0x0680 + 3 * 4, 0.0f);
    }
    M(0x0304, 0); M(0x0300, 0); M(0x032C, 0);
    /* the crowd: opaque green, behind the glass, drawn after it */
    put_vtx(4, 250, 200, 8000000, 0xFF00FF00u, 0, 0);
    put_vtx(5, 550, 200, 8000000, 0xFF00FF00u, 0, 0);
    put_vtx(6, 550, 400, 8000000, 0xFF00FF00u, 0, 0);
    put_vtx(7, 250, 400, 8000000, 0xFF00FF00u, 0, 0);
    draw(8, 4, 4);
    /* smoke: no depth writes, blended blue, after both, over the overlap */
    M(0x035C, 0);
    M(0x0304, 1);
    put_vtx(8, 300, 250, 1000000, 0x400000FFu, 0, 0);
    put_vtx(9, 350, 250, 1000000, 0x400000FFu, 0, 0);
    put_vtx(10, 350, 280, 1000000, 0x400000FFu, 0, 0);
    put_vtx(11, 300, 280, 1000000, 0x400000FFu, 0, 0);
    draw(8, 8, 4);
    M(0x0304, 0); M(0x035C, 1);
    /* Flip: the GPU path writes the surface back here. */
    M(0x0130, 0);
    if (getenv("TEST_CPUWRITE")) memset(g_mem + VA(SURF_OFF), 0x55, 1280 * 10);
    M(0x0130, 0);
    }
    }

    {
        FILE *f = fopen(out, "wb");
        { extern void nv2a_gl_stats2(uint64_t*,uint64_t*,uint64_t*); uint64_t cwx; extern void nv2a_gl_stats(uint64_t*,uint64_t*,uint64_t*,uint64_t*,uint64_t*); uint64_t c,p,d,t,u,r,x; nv2a_gl_stats2(&c,&p,&cwx); nv2a_gl_stats(&d,&t,&u,&r,&x); fprintf(stderr, "window captures %d gpu copies %llu present reads %llu readbacks %llu texups %llu\n", g_caps,(unsigned long long)c,(unsigned long long)p,(unsigned long long)r,(unsigned long long)x); }
        if (g_cap) { uint16_t *o = (uint16_t *)(g_mem + VA(SURF_OFF)); int i;
            for (i = 0; i < 640*480; i++) { uint32_t c = g_cap[i];
                o[i] = (uint16_t)(((c >> 8) & 0xF800) | ((c >> 5) & 0x07E0) | ((c >> 3) & 0x1F)); } }
        fwrite(g_mem + VA(SURF_OFF), 1, 1280 * 480, f);
        fclose(f);
    }
    return 0;
}

#include "d3d/d3d8_swizzle.h"
void test_swizzle(void *dst, const void *src, uint32_t w, uint32_t h)
{
    xbox_swizzle_rect(dst, src, w, h, 4);
}
