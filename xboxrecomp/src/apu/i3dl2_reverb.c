/* xboxrecomp/src/apu/i3dl2_reverb.c -- the I3DL2 listener reverb, recreated
 * natively (v115, tuned against the console in v128). Moved here unchanged from
 * apu_dsp.c so the APU model (bin 10) and the host DSOUND model
 * (dsound_host.c) share one reverb. Not part of the xemu-derived code. */
#include "i3dl2_reverb.h"

#include <math.h>
#include <stdatomic.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* ============================================================
 * v115: the I3DL2 reverb, recreated natively.
 *
 * DirectSound runs the listener reverb on the GP DSP from dsstdfx.bin, whose
 * code is encrypted; here the DSP is not emulated at all. Instead the title's
 * own IDirectSound_SetI3DL2Listener call is caught (recomp_manual.c) and its
 * parameters drive a reverb built here from the I3DL2 model: room level and
 * its high-frequency cut, early reflections (level, delay), late reverb
 * (level, delay, decay time, HF decay ratio, diffusion, density). Its input
 * is mixbin 10, DirectSound's I3DL2 send, which used to be mixed in dry.
 * Not bit-exact to the Xbox; the same character, following the same
 * numbers. RECOMP_APU_REVERB=0 turns it off (bin 10 dry, as before);
 * RECOMP_APU_REVERB_GAIN scales the wet output (default 1).
 * ============================================================ */
typedef struct {
    float room, room_hf, rolloff, decay, decay_hf, refl, refl_delay,
          rev, rev_delay, diffusion, density, hf_ref;
} I3dl2Params;
static I3dl2Params s_i3_pending;
static atomic_long s_i3_ver;            /* bumped by every set */
static long s_i3_used = -1;

void i3rv_set(const float p[12])
{
    memcpy(&s_i3_pending, p, sizeof s_i3_pending);
    atomic_fetch_add(&s_i3_ver, 1);
}

#define RV_FS 48000.0f
#define RV_PRE (48000 / 2)               /* up to 0.5 s before the late part */
#define RV_LINES 4
#define RV_LMAX 6000
static struct {
    int on, active;
    float wet_gain, decay_scale;
    float g_room, a_room, lp_room;        /* level and one-pole HF cut */
    float g_refl, g_rev;
    int   refl_tap[4], rev_tap;
    float pre[RV_PRE]; int pre_w;
    float ap_buf[2][1024]; int ap_len[2], ap_w[2]; float ap_g;
    float line[RV_LINES][RV_LMAX]; int len[RV_LINES], w[RV_LINES];
    float fb[RV_LINES], damp_a[RV_LINES], damp_y[RV_LINES];
} s_rv;

static float mb_gain(float mb)
{
    if (mb <= -10000.0f) return 0.0f;
    return powf(10.0f, mb / 2000.0f);
}

/* one-pole lowpass y += a (x - y): the a whose gain at f is g (0 < g <= 1) */
static float onepole_for(float g, float f)
{
    float w = 2.0f * 3.14159265f * f / RV_FS, lo = 0.0001f, hi = 1.0f;
    int k;
    if (g >= 0.999f) return 1.0f;
    if (g < 0.001f) g = 0.001f;
    for (k = 0; k < 40; k++) {
        float a = 0.5f * (lo + hi), b = 1.0f - a;
        float mag = a / sqrtf(1.0f - 2.0f * b * cosf(w) + b * b);
        if (mag > g) hi = a; else lo = a;
    }
    return 0.5f * (lo + hi);
}

static void rv_configure(const I3dl2Params *p)
{
    static const int base[RV_LINES] = {1553, 1709, 1867, 2017};
    float dens = p->density < 0 ? 0 : (p->density > 100 ? 1 : p->density / 100.0f);
    float diff = p->diffusion < 0 ? 0 : (p->diffusion > 100 ? 1 : p->diffusion / 100.0f);
    float decay = (p->decay < 0.1f ? 0.1f : p->decay) * s_rv.decay_scale;
    float hfr = p->decay_hf < 0.1f ? 0.1f : p->decay_hf;
    float hfref = p->hf_ref > 20.0f ? p->hf_ref : 5000.0f;
    float rd = p->refl_delay < 0 ? 0 : (p->refl_delay > 0.3f ? 0.3f : p->refl_delay);
    float vd = p->rev_delay < 0 ? 0 : (p->rev_delay > 0.1f ? 0.1f : p->rev_delay);
    int i;
    s_rv.g_room = mb_gain(p->room);
    s_rv.a_room = onepole_for(mb_gain(p->room_hf), hfref);
    s_rv.g_refl = mb_gain(p->refl);
    s_rv.g_rev = mb_gain(p->rev);
    for (i = 0; i < 4; i++) {
        static const float spread[4] = {1.0f, 1.21f, 1.47f, 1.73f};
        int t = (int)(rd * spread[i] * RV_FS) + 1;
        s_rv.refl_tap[i] = t < RV_PRE - 1 ? t : RV_PRE - 1;
    }
    s_rv.rev_tap = (int)((rd + vd) * RV_FS) + 1;
    if (s_rv.rev_tap > RV_PRE - 1) s_rv.rev_tap = RV_PRE - 1;
    s_rv.ap_len[0] = 225 + (int)(diff * 331); s_rv.ap_len[1] = 341 + (int)(diff * 443);
    s_rv.ap_g = 0.35f + 0.35f * diff;
    for (i = 0; i < RV_LINES; i++) {
        float L = (float)base[i] * (0.6f + 0.8f * dens), g, ghf;
        int n = (int)L;
        if (n >= RV_LMAX) n = RV_LMAX - 1;
        s_rv.len[i] = n;
        g = powf(10.0f, -3.0f * (float)n / (RV_FS * decay));
        ghf = powf(10.0f, -3.0f * (float)n / (RV_FS * decay * hfr));
        s_rv.fb[i] = g;
        s_rv.damp_a[i] = onepole_for(ghf / g > 1.0f ? 1.0f : ghf / g, hfref);
    }
    s_rv.active = s_rv.g_room > 0.0f && (s_rv.g_refl > 0.0f || s_rv.g_rev > 0.0f);
    {
        static unsigned shown;
        if (shown++ < 40)
            fprintf(stderr, "[APU-RV] I3DL2 listener: room %.0f mB (HF %.0f), decay %.2f s (used %.2f s)"
                    " (HF x%.2f), reflections %.0f mB at %.3f s, reverb %.0f mB at +%.3f s,"
                    " diffusion %.0f%%, density %.0f%%, HF ref %.0f Hz -> %s\n",
                    p->room, p->room_hf, p->decay, decay, p->decay_hf, p->refl, p->refl_delay,
                    p->rev, p->rev_delay, p->diffusion, p->density, p->hf_ref,
                    s_rv.active ? "reverb on" : "reverb off");
    }
}

/* one sample of reverb input -> wet left/right */
void i3rv_process(float x, float *ol, float *or_)
{
    float pin, late_in, a, y[RV_LINES], s4 = 0.0f, l, r;
    int i, k;
    s_rv.lp_room += s_rv.a_room * (x * s_rv.g_room - s_rv.lp_room);
    pin = s_rv.lp_room;
    s_rv.pre[s_rv.pre_w] = pin;
#define PRE_AT(d) s_rv.pre[(s_rv.pre_w - (d) + RV_PRE) % RV_PRE]
    l = s_rv.g_refl * (0.80f * PRE_AT(s_rv.refl_tap[0]) + 0.55f * PRE_AT(s_rv.refl_tap[2]));
    r = s_rv.g_refl * (0.75f * PRE_AT(s_rv.refl_tap[1]) + 0.50f * PRE_AT(s_rv.refl_tap[3]));
    late_in = PRE_AT(s_rv.rev_tap);
#undef PRE_AT
    s_rv.pre_w = (s_rv.pre_w + 1) % RV_PRE;
    /* diffusion: two allpasses */
    a = late_in;
    for (k = 0; k < 2; k++) {
        int n = s_rv.ap_len[k], rd = (s_rv.ap_w[k] - n + 1024) % 1024;
        float d = s_rv.ap_buf[k][rd], v = a + s_rv.ap_g * d;
        s_rv.ap_buf[k][s_rv.ap_w[k]] = v;
        a = d - s_rv.ap_g * v;
        s_rv.ap_w[k] = (s_rv.ap_w[k] + 1) % 1024;
    }
    /* four-line feedback delay network, Householder feedback */
    for (i = 0; i < RV_LINES; i++) {
        int rd = (s_rv.w[i] - s_rv.len[i] + RV_LMAX) % RV_LMAX;
        float v = s_rv.line[i][rd];
        s_rv.damp_y[i] += s_rv.damp_a[i] * (v - s_rv.damp_y[i]);
        y[i] = s_rv.damp_y[i] * s_rv.fb[i];
        s4 += y[i];
    }
    s4 *= 0.5f;
    for (i = 0; i < RV_LINES; i++) {
        s_rv.line[i][s_rv.w[i]] = y[i] - s4 + a;
        s_rv.w[i] = (s_rv.w[i] + 1) % RV_LMAX;
    }
    l += s_rv.g_rev * 0.6f * (y[0] - y[2] + 0.5f * y[1]);
    r += s_rv.g_rev * 0.6f * (y[1] - y[3] + 0.5f * y[2]);
    *ol = l * s_rv.wet_gain;
    *or_ = r * s_rv.wet_gain;
}

int i3rv_enabled(void)
{
    if (!s_rv.on) {
        const char *e = getenv("RECOMP_APU_REVERB");
        s_rv.on = (e && e[0] == '0') ? -1 : 1;
        e = getenv("RECOMP_APU_REVERB_GAIN");
        s_rv.wet_gain = e ? (float)atof(e) : 1.0f;
        /* v128: measured on the console (digital out, sewer facility, the
         * title's "sewer pipe" listener, decay 2.81 s): the tail falls
         * 5.5 dB/s, RT60 about 11 s in every band up to 1 kHz, four times
         * the nominal decay, with the same high-frequency shape. Here it
         * fell 22 dB/s, exactly the nominal 2.8 s. So the decay time is
         * scaled by 4; RECOMP_APU_REVERB_DECAY sets another factor. */
        e = getenv("RECOMP_APU_REVERB_DECAY");
        s_rv.decay_scale = e ? (float)atof(e) : 4.0f;
        if (!(s_rv.decay_scale > 0.05f && s_rv.decay_scale < 20.0f))
            s_rv.decay_scale = 4.0f;
        fprintf(stderr, "[APU-RV] decay time x%.2f (RECOMP_APU_REVERB_DECAY)\n", s_rv.decay_scale);
    }
    if (s_rv.on < 0)
        return 0;
    {
        long v = atomic_load(&s_i3_ver);
        if (v != s_i3_used) {
            I3dl2Params p;
            memcpy(&p, &s_i3_pending, sizeof p);
            s_i3_used = v;
            if (v > 0)
                rv_configure(&p);
        }
    }
    return s_i3_used > 0;      /* only once the title has set a listener */
}

int i3rv_active(void) { return s_rv.active; }
