/*
 * jsrf_sun.c -- v315b (diagnostic): where the stage's sun is.
 *
 * Towards a sun that causes lens flare (and later the stage shadows): each
 * stage's .bin holds, in every area record of its third block (340 bytes an
 * area), a direction at +160 (found by the mod tool), the light's, it seems:
 * the shadow volumes are stretched along one fixed direction. When the game
 * opens a StgNN_.bin it is read here and its areas' directions logged.
 *
 * With RECOMP_SUN_DEBUG=1 the picture gets two marks where that direction
 * meets the sky (a point infinitely far away): yellow "-dir" (towards where
 * the light would come from, if the direction is the light's travel) and
 * cyan "+dir"; a mark off the screen sits at its edge, a mark behind the
 * camera is hidden. The top right shows the stage and the direction. The
 * camera is the game's follow camera as published for drawing (its eye
 * +0x44 and the point it looks at +0x5C, the eye after v312z and the right
 * stick), the view's width from the camera device (jsrf_camwall.c), world y
 * up, Direct3D's left-handed look-at. Once every 2 s the log gets the eye,
 * the direction and the marks' places, in the overlay's 640 x 480 units and
 * in the game's own (squeezed in widescreen: those of the F9 draw log's
 * boxes, RECOMP_GL_DRAWLOG=1), so the game's sun draw can be found among
 * the draws near them.
 *
 * v315c: the game holds the stage's .bin open while it loads it (no sharing),
 * so it's read once the game has let go: tried again each second from the
 * camera's frames. And the game's own sun is found among the draws (the
 * renderer's sunspot_check: a far, additive 256x256 quad facing the camera):
 * a magenta mark "game sun" on it, and the direction it lies in from the
 * camera (the mark's place turned back into a ray), averaged, logged beside
 * the stage's direction with the angle between them.
 */

#include <math.h>
#include <stdio.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#if defined(_WIN32)
#include <windows.h>            /* before recomp_types.h: it #defines eax, esp, ... */
#else
#include "win32_compat.h"
#endif
#include "gen/recomp_types.h"
#include "../../xboxrecomp/src/kernel/xbox_marks.h"

extern size_t xbox_GetMappedSize(void);
extern double xbox_WidescreenK(void);
int jsrf_cam_tan(double *t);    /* jsrf_camwall.c */

#define SUN_AREA      340u
#define SUN_AREA_DIR  160u

static int sun_on = -1;
static volatile int sun_have;
static float sun_dir[3];
static char sun_stage[16];
static char sun_pending[1024];   /* v315c: a stage's .bin not read yet */
static int sun_tries;
static double sun_game[3];       /* v315c: the game's sun's direction, summed */
static int sun_game_n;

static int sun_enabled(void)
{
    if (sun_on < 0) {
        const char *e = getenv("RECOMP_SUN_DEBUG");
        sun_on = e && e[0] == '1';
        if (sun_on)
            fprintf(stderr, "[SUN] diagnostic on: marks where the stage's light direction meets the sky\n");
    }
    return sun_on;
}

static uint32_t rd32(const uint8_t *p) { return (uint32_t)p[0] | (uint32_t)p[1] << 8 | (uint32_t)p[2] << 16 | (uint32_t)p[3] << 24; }
static float rdf(const uint8_t *p) { float f; uint32_t u = rd32(p); memcpy(&f, &u, 4); return f; }

/* the whole file, or NULL */
static uint8_t *sun_read(const char *path, size_t *n)
{
    uint8_t *b = NULL;
#if defined(_WIN32)
    WCHAR w[MAX_PATH];
    HANDLE h;
    DWORD sz, got = 0;
    if (MultiByteToWideChar(CP_UTF8, 0, path, -1, w, MAX_PATH) <= 0)
        return NULL;
    h = CreateFileW(w, GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, NULL,
                    OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, NULL);
    if (h == INVALID_HANDLE_VALUE)
        return NULL;
    sz = GetFileSize(h, NULL);
    if (sz != INVALID_FILE_SIZE && sz > 0 && sz < (64u << 20) && (b = (uint8_t *)malloc(sz)) != NULL
            && (!ReadFile(h, b, sz, &got, NULL) || got != sz)) {
        free(b);
        b = NULL;
    }
    CloseHandle(h);
    *n = sz;
#else
    FILE *f = fopen(path, "rb");
    long sz;
    if (!f)
        return NULL;
    if (fseek(f, 0, SEEK_END) == 0 && (sz = ftell(f)) > 0 && sz < (64L << 20) && fseek(f, 0, SEEK_SET) == 0
            && (b = (uint8_t *)malloc((size_t)sz)) != NULL) {
        if (fread(b, 1, (size_t)sz, f) != (size_t)sz) {
            free(b);
            b = NULL;
        }
        *n = (size_t)sz;
    }
    fclose(f);
#endif
    return b;
}

/* a file the game opened: a stage's .bin (StgNN_.bin) is read for its areas'
 * directions */
static void sun_opened(const char *path)
{
    const char *nm = path, *p;
    uint8_t *b;
    size_t n = 0, o2, s2, ao, na, i, k, best = 0;
    float dirs[16][3];
    int cnt[16], nd = 0;
    for (p = path; *p; p++)
        if (*p == '/' || *p == '\\') nm = p + 1;
    if (strlen(nm) != 10 || (nm[0] | 32) != 's' || (nm[1] | 32) != 't' || (nm[2] | 32) != 'g'
            || nm[3] < '0' || nm[3] > '9' || nm[4] < '0' || nm[4] > '9' || nm[5] != '_'
            || nm[6] != '.' || (nm[7] | 32) != 'b' || (nm[8] | 32) != 'i' || (nm[9] | 32) != 'n')
        return;
    b = sun_read(path, &n);
    if (!b) {   /* v315c: the game has it open; again from the frames */
        if (strcmp(sun_pending, path)) {
            snprintf(sun_pending, sizeof sun_pending, "%s", path);
            sun_tries = 0;
            fprintf(stderr, "[SUN] %s: open in the game, read when it's let go\n", nm);
        }
        return;
    }
    if (!strcmp(sun_pending, path))
        sun_pending[0] = 0;
    o2 = rd32(b + 16);
    s2 = rd32(b + 20);
    if (n < 24 || o2 + 12 > n || o2 + s2 > n || s2 < 12) {
        fprintf(stderr, "[SUN] %s: no areas block\n", nm);
        free(b);
        return;
    }
    ao = rd32(b + o2 + 4);
    na = rd32(b + o2 + 8);
    if (na == 0 || na > 4096 || ao + na * SUN_AREA > s2) {
        fprintf(stderr, "[SUN] %s: %u areas at %u don't fit\n", nm, (unsigned)na, (unsigned)ao);
        free(b);
        return;
    }
    for (i = 0; i < na; i++) {
        const uint8_t *a = b + o2 + ao + i * SUN_AREA + SUN_AREA_DIR;
        float d[3] = { rdf(a), rdf(a + 4), rdf(a + 8) }, l = sqrtf(d[0] * d[0] + d[1] * d[1] + d[2] * d[2]);
        if (!(l > 1e-6f && l < 1e6f))
            continue;
        for (k = 0; k < 3; k++) d[k] /= l;
        for (k = 0; k < (size_t)nd; k++)
            if (fabsf(dirs[k][0] - d[0]) + fabsf(dirs[k][1] - d[1]) + fabsf(dirs[k][2] - d[2]) < 1e-3f)
                break;
        if (k < (size_t)nd) cnt[k]++;
        else if (nd < 16) { memcpy(dirs[nd], d, sizeof d); cnt[nd++] = 1; }
    }
    fprintf(stderr, "[SUN] %.5s: %u areas, %d direction(s) at +%u (normalised):", nm, (unsigned)na, nd, SUN_AREA_DIR);
    for (k = 0; k < (size_t)nd; k++) {
        fprintf(stderr, " (%.3f %.3f %.3f) x%d", dirs[k][0], dirs[k][1], dirs[k][2], cnt[k]);
        if (cnt[k] > cnt[best]) best = k;
    }
    fprintf(stderr, "\n");
    {   /* the raw words too, area 0, from +144 to +176 */
        const uint8_t *a = b + o2 + ao;
        fprintf(stderr, "[SUN] %.5s area 0 +144..+175:", nm);
        for (k = 144; k < 176; k += 4)
            fprintf(stderr, " %08X(%g)", rd32(a + k), (double)rdf(a + k));
        fprintf(stderr, "\n");
    }
    if (nd) {
        memcpy(sun_dir, dirs[best], sizeof sun_dir);
        memcpy(sun_stage, nm, 5);
        sun_stage[5] = 0;
        sun_have = 1;
        sun_game[0] = sun_game[1] = sun_game[2] = 0.0;   /* v315c: a new stage */
        sun_game_n = 0;
    }
    free(b);
}

void jsrf_sun_init(void)
{
    if (sun_enabled())
        g_xbox_on_open = sun_opened;
}

static void sub3(double *o, const double *a, const double *b) { o[0] = a[0] - b[0]; o[1] = a[1] - b[1]; o[2] = a[2] - b[2]; }
static double dot3(const double *a, const double *b) { return a[0] * b[0] + a[1] * b[1] + a[2] * b[2]; }
static void cross3(double *o, const double *a, const double *b)
{
    o[0] = a[1] * b[2] - a[2] * b[1];
    o[1] = a[2] * b[0] - a[0] * b[2];
    o[2] = a[0] * b[1] - a[1] * b[0];
}
static int norm3(double *a)
{
    double l = sqrt(dot3(a, a));
    if (!(l > 1e-9)) return 0;
    a[0] /= l; a[1] /= l; a[2] /= l;
    return 1;
}

/* a direction's point on the sky, in the overlay's 640 x 480 units: 1 in
 * front of the camera (clamped to the picture's edge when off it), 0 behind */
static int sun_project(const double *d, const double *xa, const double *ya, const double *za,
                       double t, double k, float *x, float *y, int *off)
{
    double cx = dot3(d, xa), cy = dot3(d, ya), cz = dot3(d, za), sx, sy, half = 320.0 / k;
    if (cz <= 1e-4)
        return 0;
    sx = 320.0 + 320.0 * (cx / cz) / t;
    sy = 240.0 - 240.0 * (cy / cz) / (t * 0.75);
    *off = sx < 320.0 - half || sx > 320.0 + half || sy < 0.0 || sy > 480.0;
    if (sx < 320.0 - half + 30.0) sx = 320.0 - half + 30.0;
    if (sx > 320.0 + half - 30.0) sx = 320.0 + half - 30.0;
    if (sy < 30.0) sy = 30.0;
    if (sy > 450.0) sy = 450.0;
    *x = (float)sx;
    *y = (float)sy;
    return 1;
}

/* After the camera's publication for drawing (recomp_manual.c) */
void jsrf_sun_frame(uint32_t cam)
{
    static DWORD next_log, next_try;
    double eye[3], tgt[3], za[3], xa[3], ya[3], up[3] = { 0, 1, 0 }, t, k, d[2][3], gd[3] = { 0, 0, 0 };
    int i, j, off[2] = { 0, 0 }, vis[2], seen = 0, nm = 2;
    float mx[2], my[2], gx = 0, gy = 0;
    if (!sun_enabled())
        return;
    if (sun_pending[0] && (int32_t)(GetTickCount() - next_try) >= 0) {   /* v315c */
        char p[1024];
        next_try = GetTickCount() + 1000;
        memcpy(p, sun_pending, sizeof p);
        if (++sun_tries > 30) {
            const char *nm2 = strrchr(p, '\\') ? strrchr(p, '\\') + 1 : strrchr(p, '/') ? strrchr(p, '/') + 1 : p;
            fprintf(stderr, "[SUN] %s: still can't be read, given up\n", nm2);
            sun_pending[0] = 0;
        } else {
            sun_opened(p);
        }
    }
    if (cam < 0x10000u || cam + 0x68u > (uint32_t)xbox_GetMappedSize())
        return;
    if (!jsrf_cam_tan(&t) || !(t > 0.05 && t < 10.0))
        return;
    for (i = 0; i < 3; i++) {
        eye[i] = MEMF(cam + 0x44u + 4u * (uint32_t)i);
        tgt[i] = MEMF(cam + 0x5Cu + 4u * (uint32_t)i);
    }
    sub3(za, tgt, eye);
    if (!norm3(za))
        return;
    cross3(xa, up, za);                 /* Direct3D's LookAtLH: x = up x z, y = z x x */
    if (!norm3(xa))
        return;
    cross3(ya, za, xa);
    k = xbox_WidescreenK();
    if (!(k > 0.2 && k <= 1.0))
        k = 1.0;
    if ((unsigned)(GetTickCount() - g_xbox_sunspot_tick) < 200u) {
        /* v315c: the game's sun drawn lately: its place on the screen (the
         * overlay's units) and back into the direction it lies in */
        double cx, cy, l;
        gx = (float)(320.0 + ((double)g_xbox_sunspot[0] - 320.0) / k);
        gy = g_xbox_sunspot[1];
        cx = ((double)gx - 320.0) / 320.0 * t;
        cy = -((double)gy - 240.0) / 240.0 * t * 0.75;
        for (j = 0; j < 3; j++)
            gd[j] = xa[j] * cx + ya[j] * cy + za[j];
        l = sqrt(dot3(gd, gd));
        if (l > 1e-9) {
            for (j = 0; j < 3; j++) {
                gd[j] /= l;
                sun_game[j] += gd[j];
            }
            sun_game_n++;
            seen = 1;
        }
    }
    {
        XboxMark *m = &g_xbox_marks[2];
        m->on = seen;
        m->x = gx;
        m->y = gy;
        m->rgba = 0xFF40FFFFu;
        snprintf(m->label, sizeof m->label, "game sun");
        nm = 3;
    }
    if (!sun_have) {   /* no stage direction yet: the game's sun alone */
        g_xbox_marks[0].on = g_xbox_marks[1].on = 0;
        g_xbox_nmarks = nm;
        snprintf(g_xbox_marks_title, sizeof g_xbox_marks_title, "stage direction not read yet");
        g_xbox_marks_tick = GetTickCount();
        return;
    }
    for (j = 0; j < 3; j++) {
        d[0][j] = -sun_dir[j];
        d[1][j] = sun_dir[j];
    }
    for (i = 0; i < 2; i++)
        vis[i] = sun_project(d[i], xa, ya, za, t, k, &mx[i], &my[i], &off[i]);
    for (i = 0; i < 2; i++) {
        XboxMark *m = &g_xbox_marks[i];
        m->on = vis[i];
        m->x = mx[i];
        m->y = my[i];
        m->rgba = i ? 0x40E0F0FFu : 0xFFD020FFu;
        snprintf(m->label, sizeof m->label, "%s%s", i ? "+dir" : "-dir", off[i] ? " (off screen)" : "");
    }
    g_xbox_nmarks = nm;
    snprintf(g_xbox_marks_title, sizeof g_xbox_marks_title, "%s  dir %.2f %.2f %.2f", sun_stage,
             (double)sun_dir[0], (double)sun_dir[1], (double)sun_dir[2]);
    g_xbox_marks_tick = GetTickCount();
    if ((int32_t)(GetTickCount() - next_log) >= 0) {
        next_log = GetTickCount() + 2000;
        fprintf(stderr, "[SUN] %s cam %08X mode %u eye %.1f %.1f %.1f looks %.2f %.2f %.2f; view 4:3 %.0f deg, k %.3f;"
                " -dir %s %.0f,%.0f (game %.0f,%.0f); +dir %s %.0f,%.0f (game %.0f,%.0f)\n",
                sun_stage, cam, MEM32(cam + 0x208u), eye[0], eye[1], eye[2], za[0], za[1], za[2],
                2.0 * atan(t) * 57.29578, k,
                vis[0] ? (off[0] ? "edge" : "at") : "behind", mx[0], my[0], 320.0 + (mx[0] - 320.0) * k, my[0],
                vis[1] ? (off[1] ? "edge" : "at") : "behind", mx[1], my[1], 320.0 + (mx[1] - 320.0) * k, my[1]);
        if (sun_game_n > 0) {   /* v315c: the game's sun, its direction averaged so far */
            double a[3] = { sun_game[0], sun_game[1], sun_game[2] }, s[3] = { sun_dir[0], sun_dir[1], sun_dir[2] }, c;
            norm3(a);
            c = dot3(a, s);
            fprintf(stderr, "[SUN] %s game sun (tex %08X, %.0f wide)%s: direction %.3f %.3f %.3f from %d frames;"
                    " %.1f deg from +dir, %.1f deg from -dir\n", sun_stage, g_xbox_sunspot_tex,
                    (double)g_xbox_sunspot[2], seen ? " on screen" : " (not now)", a[0], a[1], a[2], sun_game_n,
                    acos(c > 1 ? 1 : c < -1 ? -1 : c) * 57.29578, acos(-c > 1 ? 1 : -c < -1 ? -1 : -c) * 57.29578);
        }
    }
}
