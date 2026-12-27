/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 swtdr34mz (SUPERLOVA) */
/* The voices run at twice the sample rate (the oscillators' edges band-limited with polyBLEPs, the ladder's resonance
 * clean up high), summed, then brought down by a half-band filter; the effects after that, at the host's rate.
 * Modulation is worked out every 8 samples (the oscillators' and the filter's coefficients glide between). */
#include "sn.h"
#include "fx.h"
#include "swtd_vcm.h"
#include <math.h>
#include <stdlib.h>
#include <string.h>
#ifndef RES_TOP_CUT
#define RES_TOP_CUT 0.4f
#endif

#define TWO_PI 6.28318530718f
#define CHUNK 8                          /* samples (at the host's rate) between the modulation's updates */
#define HB_TAPS 63

enum { ES_IDLE, ES_DELAY, ES_ATTACK, ES_DECAY, ES_SUSTAIN, ES_RELEASE };

typedef struct {
    double p;                            /* the master phase, 0..1 */
    float x;                             /* where the virtual slave stands in this master cycle (continuous) */
    float b2, b1, b0;                    /* the samples owed: two back, the one now, the next (the BLEPs reach over them) */
    float s1, s2, s3, s4;                /* HARDNESS (a 2-pole low-pass that follows the pitch; 4 in the SUPERNOVA II response) */
    float out;                           /* the last output (for the ring modulators, FM) */
    float drift, drift_v;                /* VCO drift: where it is, where it is going (-1..1) */
    uint32_t dseed;                      /* (its own dice: drift takes nothing from the other random things) */
    double inc; float dinc;              /* the phase's step, its glide over the chunk */
} osc_t;

typedef struct { int stage; float lvl, sus, t, ac, dc, rc, rate, delay, stime, depth, alin; int repeats; } env_t;
typedef struct { float ph, out, held, slewed, amp, t, lastph; uint32_t rnd; int wrapped; } lfo_t;

typedef struct {
    int on, gate, held, note, age, uni, nuni;
    float vel, pressure, pan, detune;    /* detune: cents (unison); pan -1..1 */
    float pitch, target, glide_rate;     /* semitones; rate: semitones a sample (lin) or a coefficient (exp) */
    int legato;
    osc_t o[SN_NOSC];
    float fm_a[24], fm_b[24], fm_r; int fm_n;   /* SUPERNOVA II response: OSC 3's harmonics when it is modulated */
    float n_lp, n_state, noise_hp, n_hp;                 /* noise colour */
    float f_s[4];                        /* the ladder's states */
    float sv[2][2];                      /* the special filters' two SVFs */
    float g, dg, k, dk, sg, dsg, sg2, dsg2, sk, sk2, comp, drive, bias, adu;   /* (adu: OVERDRIVE's last input, its ADAA step) */
    float mixg[6], dmixg[6];             /* osc 1-3, ring 1*3, 2*3, noise (their levels this chunk) */
    float pw[3], hard_g[3], hard_k, hard_comp[3], noise_c, ratio[3], fm_idx[3];
    float amp, damp_;                    /* VCA: gain at the chunk's start, its step */
    env_t e[SN_NENV];
    lfo_t l[SN_NLFO];
    int ch;                              /* MPE: its channel; its own bend, pressure, slide (around 0) */
    float mbend, mpress, mslide;
} voice_t;

struct sn {
    float sr, sr2;
    float v[SN_NPARAM];
    float tg[SN_NPARAM], s1[SN_NPARAM];   /* the knobs' targets and the first of two smoothing stages (v: the second) */
    int sm_live;                         /* (rendering: knobs glide from now on) */
    voice_t vo[SN_MAXVOICE];
    swtd_vcm_card_t vcm[SN_MAXVOICE * 2];   /* VCM: two cards per voice (the oscillators take them in turn) */
    float vcm_at;
    int nvoice;                          /* the polyphony chosen */
    int age;
    /* playing */
    int held[128], order[128], norder;   /* keys down (in the order they went down) */
    float hvel[128];
    int sustain, sustained[128];
    float bend, wheel, wheel_s, press, press_s, poly_press[128], bright;
    int mpe, note_ch;                    /* MPE on; the channel of the note being started */
    float ch_bend[17], ch_press[17], ch_slide[17];   /* MPE: each channel's last (slide: around 0) */
    double bpm, ppq; int playing;
    double free_ph[SN_NLFO];             /* FREESYNC: one LFO phase for all voices */
    /* the oscillators' shapes (from the menu) */
    float famp[SN_NOSC][64], skew_a[SN_NOSC];
    /* the arpeggiator */
    int arp_notes[128], arp_n, arp_latched, arp_step, arp_dir, arp_playing[128], arp_nplaying;
    double arp_clock, arp_len; double arp_gate_left; int arp_last_idx; uint32_t arp_rnd; double arp_last_beat;
    int arp_shown;
    /* the half-band, the output */
    float hb[HB_TAPS], hbl[HB_TAPS * 2], hbr[HB_TAPS * 2]; int hbw;
    float out_level, overload_t, steal_t;
    uint32_t rnd;
    int solo;                            /* SOLO: one source heard alone (-1: all) */
    sn_fx_t fx;
    unsigned char kcount[128];   /* how often a key is down: a DAW may start a note again before ending it */
    unsigned kagain[128];   /* when it came again (the old note-off follows at once, in a DAW) */
    unsigned keyclock;
};

/* ---------------------------------------------------------------------------------- helpers --- */
static inline float clampf(float x, float a, float b) { return x < a ? a : x > b ? b : x; }
static inline float u(const sn_t *s, int p) { return s->v[p]; }                       /* 0..1 */
static inline float bp(const sn_t *s, int p) { return sn_bip(s->v[p]); }              /* -1..1 */
static inline int ch(const sn_t *s, int p) { return (int)lrintf(s->v[p]); }
static inline float frand(uint32_t *r) { *r ^= *r << 13; *r ^= *r >> 17; *r ^= *r << 5; return (float)(*r >> 8) / 16777216.0f; }
static inline float logcosh_f(float x)   /* log(cosh x): the antiderivative of tanh (no overflow) */
{
    float a = fabsf(x);
    return a + log1pf(expf(-2.0f * a)) - 0.69314718f;
}
static inline float fast_tanh(float x)
{
    if (x > 4.0f) return 1.0f;
    if (x < -4.0f) return -1.0f;
    float x2 = x * x;
    return x * (27.0f + x2) / (27.0f + 9.0f * x2);
}
static inline float sq(float x) { return x * x; }
static float env_time(float v) { return 0.0005f * powf(40000.0f, v); }               /* 0.5 ms .. 20 s */
/* The SUPERNOVA II response (P_RESPONSE): the same numbers on the knobs, the synth's own curves, measured setting by
 * setting (a program of one saw, one thing changed at a time). Imported programs use it; Superlova's own do not. */
static inline int nova(const sn_t *s) { return s->v[P_RESPONSE] > 0.5f; }
static float nova_env_time(float v) { return 0.226f * expf(0.0728f * (v * 127.0f - 64.0f)); }     /* 2 ms .. 22 s */
static float nova_lfo_hz(float v, int range) { v *= 127.0f; return 6.1e-4f * v * v * (range == LR_SLOW ? 1.0f : range == LR_FAST ? 100.0f : 10.0f); }
static float porta_time(float v) { return v <= 0.0f ? 0.0f : 0.004f * powf(1500.0f, v); }   /* .. 6 s */

/* ---------------------------------------------------------------------------- the oscillator --- */
/* the virtual slave's wave at x (its cycles counted from the master's start: each FORMANT WIDTH quieter) */
static inline float wave_at(const float *amp, int wave, float pw, float x, int left)
{
    float fk = floorf(x);
    float f = x - fk;
    int k = (int)fk;
    if (left && f <= 0.0f) { k -= 1; f = 1.0f; }
    float a = amp[k < 0 ? 0 : k > 63 ? 63 : k];
    if (wave == WAVE_SAW) return a * (2.0f * f - 1.0f);
    return a * (f < pw ? 1.0f : -1.0f);
}

/* the residual of a step smoothed by a cubic B-spline (4 samples wide) less the bare step, x samples from it */
static inline float b3r(float x)
{
    if (x <= -2.0f || x >= 2.0f) return 0.0f;
    if (x < -1.0f) { float t = x + 2.0f; t *= t; return t * t * (1.0f / 24.0f); }
    if (x < 0.0f) { float x3 = x * x * x; return 1.0f / 24.0f + (4.0f * x - 2.0f * x3 - 0.75f * x3 * x + 2.75f) * (1.0f / 6.0f); }
    if (x < 1.0f) { float y = -x, y3 = y * y * y; return -(1.0f / 24.0f + (4.0f * y - 2.0f * y3 - 0.75f * y3 * y + 2.75f) * (1.0f / 6.0f)); }
    float t = 2.0f - x; t *= t; return -t * t * (1.0f / 24.0f);
}

/* one sample: the edges (each slave cycle's, the pulse's, the master's reset) band-limited (cubic B-spline BLEPs, over
   two samples each side); returns the sample two back (nothing can reach it any more) */
static inline float osc_tick(osc_t *o, const float *amp, int wave, float pw, float ratio, float skew_a, double inc)
{
    float cur = o->b0, nxt = 0.0f, b1 = o->b1, b2 = o->b2;
    float x0 = o->x;
#define BLEP(h, d) do { float _bd = (d); _bd = _bd < 0 ? 0 : _bd > 1 ? 1 : _bd; float _bh = (h);              \
        b2 += _bh * b3r(_bd - 2.0f); b1 += _bh * b3r(_bd - 1.0f); cur += _bh * b3r(_bd); nxt += _bh * b3r(_bd + 1.0f); } while (0)
    /* crossings of the slave's edges between x a .. b, in the sample's time ta .. tb */
#define CROSS(xa, xb, ta, tb) do {                                                                  \
        if ((xb) > (xa)) {                                                                          \
            float _span = (xb) - (xa);                                                              \
            int _k0 = (int)floorf(xa), _k1 = (int)floorf(xb), _n = 0;                               \
            for (int _k = _k0; _k <= _k1 && _n < 24; _k++, _n++) {                                  \
                float _c = (float)_k;                                                               \
                if (_c > (xa) && _c < (xb)) {                                                       \
                    float _t = (ta) + (_c - (xa)) / _span * ((tb) - (ta));                          \
                    float _h = wave_at(amp, wave, pw, _c, 0) - wave_at(amp, wave, pw, _c, 1);       \
                    BLEP(_h, 1.0f - _t);                                                            \
                }                                                                                   \
                if (wave == WAVE_SQUARE) {                                                          \
                    float _e = (float)_k + pw;                                                      \
                    if (_e > (xa) && _e < (xb)) {                                                   \
                        float _t = (ta) + (_e - (xa)) / _span * ((tb) - (ta));                      \
                        float _a = amp[_k < 0 ? 0 : _k > 63 ? 63 : _k];                             \
                        BLEP(-2.0f * _a, 1.0f - _t);                                                \
                    }                                                                               \
                }                                                                                   \
            }                                                                                       \
        }                                                                                           \
    } while (0)
    o->p += inc;
    float x1;
    if (o->p >= 1.0 || o->p < 0.0) {
        int fwd = o->p >= 1.0;
        double over = fwd ? o->p - 1.0 : -o->p;
        float dw = inc != 0.0 ? (float)(over / fabs(inc)) : 0.0f;
        if (dw > 1.0f) dw = 1.0f;
        if (fwd) {
            float xend = ratio;
            CROSS(x0, xend, 0.0f, 1.0f - dw);
            float h = wave_at(amp, wave, pw, 0.0f, 0) - wave_at(amp, wave, pw, xend, 1);
            BLEP(h, dw);
            o->p -= 1.0;
        } else {
            o->p += 1.0;
        }
        if (o->p >= 1.0 || o->p < 0.0) o->p = 0.0;
        float pp = (float)o->p;
        x1 = (skew_a == 1.0f ? pp : powf(pp, skew_a)) * ratio;
        if (fwd) CROSS(0.0f, x1, 1.0f - dw, 1.0f);
    } else {
        float pp = (float)o->p;
        x1 = (skew_a == 1.0f ? pp : powf(pp, skew_a)) * ratio;
        CROSS(x0, x1, 0.0f, 1.0f);
    }
    o->x = x1;
    cur += wave_at(amp, wave, pw, x1, 0);
    o->b2 = b1; o->b1 = cur; o->b0 = nxt;
#undef CROSS
#undef BLEP
    return b2;
}

/* --------------------------------------------------------------------------- the engine --- */
static void hb_design(sn_t *s)
{
    const int M = HB_TAPS, c = M / 2;
    float sum = 0;
    for (int i = 0; i < M; i++) {
        int n = i - c;
        float h = n == 0 ? 0.5f : sinf(3.14159265f * 0.5f * (float)n) / (3.14159265f * (float)n);
        float w = 0.42f - 0.5f * cosf(TWO_PI * (float)i / (float)(M - 1)) + 0.08f * cosf(2.0f * TWO_PI * (float)i / (float)(M - 1));
        s->hb[i] = h * w; sum += s->hb[i];
    }
    for (int i = 0; i < M; i++) s->hb[i] /= sum;
}

static void shapes(sn_t *s)
{
    for (int o = 0; o < SN_NOSC; o++) {
        float fw = u(s, P_OSC(o, OP_FORMANT));
        float d = 1.0f - 0.45f * fw * fw - 0.5f * fw;          /* each slave cycle this much of the one before */
        if (d < 0.0f) d = 0.0f;
        float a = 1.0f;
        for (int k = 0; k < 64; k++) { s->famp[o][k] = a; a *= d; }
        /* FORMANT WIDTH also brightens: (the later cycles' loss made up a little) */
        float sk = bp(s, P_OSC(o, OP_SKEW));
        s->skew_a[o] = sk == 0.0f ? 1.0f : exp2f(2.5f * sk);
    }
}

sn_t *sn_new(float sample_rate)
{
    sn_t *s = calloc(1, sizeof *s);
    if (!s) return 0;
    s->rnd = 0x5eed1234u;
    swtd_vcm_make(s->vcm, SN_MAXVOICE, 2, swtd_vcm_seed("superlova"), 0.0f);   /* (VCM off: neutral cards) */
    s->arp_rnd = 0x1234abcdu;
    for (int i = 0; i < SN_NPARAM; i++) s->v[i] = sn_param_info(i)->def;
    for (int i_ = 0; i_ < SN_NPARAM; i_++) s->tg[i_] = s->s1[i_] = s->v[i_];
    s->wheel = 0; s->bright = 0.5f;
    s->bpm = 120.0;
    hb_design(s);
    shapes(s);
    s->nvoice = 16;
    s->solo = -1;
    for (int i = 0; i < SN_MAXVOICE; i++) {
        voice_t *v = &s->vo[i];
        for (int o = 0; o < SN_NOSC; o++) v->o[o].p = frand(&s->rnd);
        for (int l = 0; l < SN_NLFO; l++) { v->l[l].ph = frand(&s->rnd); v->l[l].rnd = 0x9e3779b9u * (uint32_t)(i * 2 + l + 1); }
    }
    s->sr = 0;
    sn_set_rate(s, sample_rate);
    return s;
}

void sn_free(sn_t *s)
{
    if (!s) return;
    sn_fx_free(&s->fx);
    free(s);
}

void sn_set_rate(sn_t *s, float sr)
{
    if (sr < 8000.0f) sr = 44100.0f;
    if (sr != s->sr) {
        sn_fx_free(&s->fx);
        sn_fx_init(&s->fx, sr);
    }
    s->sr = sr; s->sr2 = sr * 2.0f;
    sn_all_off(s);
    for (int i = 0; i < SN_MAXVOICE; i++) {
        voice_t *v = &s->vo[i];
        v->on = 0; v->gate = 0;
        for (int e = 0; e < SN_NENV; e++) { v->e[e].stage = ES_IDLE; v->e[e].lvl = 0; }
        memset(v->f_s, 0, sizeof v->f_s); memset(v->sv, 0, sizeof v->sv);
    }
    memset(s->hbl, 0, sizeof s->hbl); memset(s->hbr, 0, sizeof s->hbr);
    sn_fx_clear(&s->fx);
}

static const int VOICES[] = { 8, 12, 16, 24, 32 };

/* knobs glide (two stages of 12 ms): a host's automation in big blocks and a knob's steps make no stairs, no zipper;
   choices and switches jump */
static int sm_ok(int p)
{
    int k = sn_param_info(p)->kind;
    return (k == PK_UNI || k == PK_BI) && !(p >= P_OSC(0, 0) && p < P_RING(0, 0) && ((p - P_OSC(0, 0)) % OP_COUNT == OP_FORMANT || (p - P_OSC(0, 0)) % OP_COUNT == OP_SKEW));
}
static void sm_set(sn_t *s, int p, float x)
{
    s->tg[p] = x;
    if (!s->sm_live || !sm_ok(p)) s->v[p] = s->s1[p] = x;
}
static void sm_run(sn_t *s, int m)
{
    s->sm_live = 1;
    const float k = 1.0f - expf(-(float)m / (0.012f * s->sr));
    for (int p = 0; p < SN_NPARAM; p++) {
        float t = s->tg[p];
        if (s->v[p] == t && s->s1[p] == t) continue;
        s->s1[p] += (t - s->s1[p]) * k;
        s->v[p] += (s->s1[p] - s->v[p]) * k;
        if (fabsf(s->v[p] - t) < 1e-6f && fabsf(s->s1[p] - t) < 1e-6f) s->v[p] = s->s1[p] = t;
    }
}

void sn_param(sn_t *s, int p, float v)
{
    if (p < 0 || p >= SN_NPARAM) return;
    if (v != v) return;
    float m = sn_param_max(p);
    v = v < 0 ? 0 : v > m ? m : v;
    sm_set(s, p, v);
    if (p >= P_OSC(0, 0) && p < P_RING(0, 0)) {
        int op = (p - P_OSC(0, 0)) % OP_COUNT;
        if (op == OP_FORMANT || op == OP_SKEW) shapes(s);
    }
    if (p == P_VOICES) {
        int k = ch(s, P_VOICES);
        s->nvoice = VOICES[k < 0 ? 0 : k > 4 ? 4 : k];
        for (int i = s->nvoice; i < SN_MAXVOICE; i++) { s->vo[i].on = 0; s->vo[i].gate = 0; }
    }
    if (p == P_ARP_ON && v < 0.5f) {
        /* (the arpeggio's notes stop; the keys still down play as they are) */
        for (int i = 0; i < SN_MAXVOICE; i++) if (s->vo[i].on && s->vo[i].gate) { s->vo[i].gate = 0; for (int e = 0; e < SN_NENV; e++) if (s->vo[i].e[e].stage != ES_IDLE) s->vo[i].e[e].stage = ES_RELEASE; }
        s->arp_nplaying = 0; s->arp_n = 0; s->arp_latched = 0;
    }
}

float sn_get(const sn_t *s, int p) { return p >= 0 && p < SN_NPARAM ? s->tg[p] : 0.0f; }

void sn_transport(sn_t *s, double bpm, double ppq, int playing)
{
    s->bpm = bpm > 1.0 ? bpm : 120.0;
    s->ppq = ppq;
    s->playing = playing && bpm > 1.0;
}

/* --------------------------------------------------------------------------------- voices --- */
static float vel_curve(const sn_t *s, float vel)
{
    switch (ch(s, P_VEL_CURVE)) {
    case 0: return powf(vel, 0.6f);
    case 2: return powf(vel, 1.7f);
    case 3: return 0.8f;
    default: return vel;
    }
}

/* SUPERNOVA II response: how much the resonance does at 0, 20, 40 .. of the knob (measured): the filter's Q and the
 * special filters', in octaves */
static float nova_res(float r, int special)
{
    static const float AT[11] = { 0, 20, 40, 55, 70, 80, 90, 100, 110, 120, 127 };
    static const float K[11] = { -1.0f, -0.74f, -0.32f, 0, 0.32f, 0.58f, 1.0f, 1.43f, 2.0f, 3.0f, 6.9f };
    static const float Q[11] = { -0.51f, -0.2f, 0.1f, 0.33f, 0.58f, 0.9f, 1.3f, 1.72f, 2.14f, 3.3f, 4.46f };
    const float *y = special ? Q : K;
    r = clampf(r, 0.0f, 1.0f) * 127.0f;
    int i = 0;
    while (i < 9 && r > AT[i + 1]) i++;
    return exp2f(y[i] + (y[i + 1] - y[i]) * (r - AT[i]) / (AT[i + 1] - AT[i]));
}

static float vel_scale(float d, float vel, int nv)
{
    if (nv) vel = powf(vel, 2.8f);                       /* (the synth's velocity is far steeper) */
    if (d >= 0.0f) return 1.0f - d + d * vel;
    return 1.0f + d + (-d) * (1.0f - vel);
}

static void env_start(sn_t *s, voice_t *v, int e, int retrig_from_level)
{
    env_t *en = &v->e[e];
    float delay = u(s, P_ENV(e, EP_DELAY));
    if (e == 0) delay = 0.0f;
    en->delay = delay > 0.0f ? 0.001f * powf(10000.0f, delay) : 0.0f;
    if (!retrig_from_level) en->lvl = 0.0f;
    en->t = 0.0f;
    float rep = u(s, P_ENV(e, EP_REPEAT));
    int ri = sn_u127(rep);
    en->repeats = ri == 0 ? 0 : ri == 127 ? -1 : ri;
    en->stage = en->delay > 0.0f ? ES_DELAY : ES_ATTACK;
    /* the depth: velocity, the level tracking */
    float vd = bp(s, P_ENV(e, EP_VEL));
    float depth = vel_scale(vd, v->vel, nova(s));
    float lt = bp(s, P_ENV(e, EP_LTRACK));
    if (lt != 0.0f) {
        int ln = ch(s, P_ENV(e, EP_LNOTE));
        depth *= clampf(1.0f + lt * (float)(v->note - ln) / 12.0f, 0.0f, 1.0f);
    }
    en->depth = depth;
    en->sus = u(s, P_ENV(e, EP_S));
    if (e == 0 && nova(s)) en->sus *= en->sus;
}

static void env_release(voice_t *v)
{
    for (int e = 0; e < SN_NENV; e++)
        if (v->e[e].stage != ES_IDLE) {
            if (v->e[e].stage == ES_DELAY) v->e[e].stage = ES_IDLE;
            else v->e[e].stage = ES_RELEASE;
        }
}

/* the envelopes' coefficients for this voice (its key moves the times) */
static void env_coefs(sn_t *s, voice_t *v)
{
    for (int e = 0; e < SN_NENV; e++) {
        env_t *en = &v->e[e];
        float tr = bp(s, P_ENV(e, EP_TRACK));
        float kt = tr != 0.0f ? exp2f(-tr * (float)(v->note - 60) / 12.0f * 1.5f) : 1.0f;
        float (*const et)(float) = nova(s) ? nova_env_time : env_time;
        float a = et(u(s, P_ENV(e, EP_A))) * kt, d = et(u(s, P_ENV(e, EP_D))) * kt, r = et(u(s, P_ENV(e, EP_R))) * kt;
        float a0 = u(s, P_ENV(e, EP_A));
        en->ac = a0 <= 0.0f ? 1.0f : 1.0f - expf(-1.466f / (a * s->sr2));
        en->alin = nova(s) ? 1.13f / (a * s->sr2) : 0.0f;    /* (the synth's attack is a straight line) */
        en->dc = 1.0f - expf(-3.5f / (d * s->sr2));
        en->rc = 1.0f - expf(-3.5f / (r * s->sr2));
        float sr = bp(s, P_ENV(e, EP_SRATE));
        en->rate = sr == 0.0f ? 0.0f : (sr > 0 ? 1.0f : -1.0f) * 0.03f * powf(600.0f, fabsf(sr)) / s->sr2;
        int st = sn_u127(u(s, P_ENV(e, EP_STIME)));
        en->stime = st >= 127 ? -1.0f : 0.002f * powf(10000.0f, (float)st / 126.0f);
    }
}

static inline float env_tick(env_t *en, float dt)
{
    switch (en->stage) {
    case ES_IDLE: return 0.0f;
    case ES_DELAY:
        en->t += dt;
        if (en->t >= en->delay) { en->stage = ES_ATTACK; en->t = 0; }
        return en->lvl;
    case ES_ATTACK:
        if (en->alin > 0.0f) en->lvl += en->alin; else en->lvl += (1.3f - en->lvl) * en->ac;
        if (en->lvl >= 1.0f) { en->lvl = 1.0f; en->stage = ES_DECAY; }
        return en->lvl;
    case ES_DECAY:
        en->lvl += (en->sus - en->lvl) * en->dc;
        if (en->lvl - en->sus < 0.004f + 0.01f * (1.0f - en->sus)) {
            if (en->repeats != 0) { if (en->repeats > 0) en->repeats--; en->stage = ES_ATTACK; }
            else { en->stage = ES_SUSTAIN; en->t = 0; }
        }
        return en->lvl;
    case ES_SUSTAIN:
        if (en->rate != 0.0f) { en->sus = clampf(en->sus + en->rate, 0.0f, 1.0f); }
        en->lvl += (en->sus - en->lvl) * 0.01f;
        if (fabsf(en->lvl - en->sus) < 1e-6f) en->lvl = en->sus;
        if (en->stime >= 0.0f) { en->t += dt; if (en->t >= en->stime) en->stage = ES_RELEASE; }
        return en->lvl;
    case ES_RELEASE:
        en->lvl += (0.0f - en->lvl) * en->rc;
        if (en->lvl < 0.00002f) { en->lvl = 0.0f; en->stage = ES_IDLE; }
        return en->lvl;
    }
    return 0.0f;
}

static void lfo_start(sn_t *s, voice_t *v, int others_held)
{
    for (int l = 0; l < SN_NLFO; l++) {
        lfo_t *lf = &v->l[l];
        int trig = ch(s, P_LFO(l, LP_TRIG));
        if (trig == LT_KEYSYNC) { lf->ph = 0.0f; lf->wrapped = 1; }
        int single = ch(s, P_LFO(l, LP_DTRIG)) == 1;
        if (!single || !others_held) lf->t = 0.0f;
    }
}

static float lfo_rate(const sn_t *s, const voice_t *v, int l)
{
    int sy = ch(s, P_LFO(l, LP_SYNC));
    if (sy > 0 && sy < SN_NSYNC) return (float)(s->bpm / 60.0) / SN_SYNC_BEATS[sy];
    float sp = u(s, P_LFO(l, LP_SPEED));
    float hz;
    switch (ch(s, P_LFO(l, LP_RANGE))) {
    case LR_SLOW: hz = 0.008f * powf(256.0f, sp); break;
    case LR_FAST: hz = 0.5f * powf(4096.0f, sp); break;
    default: hz = 0.05f * powf(1024.0f, sp); break;
    }
    if (nova(s)) hz = nova_lfo_hz(sp, ch(s, P_LFO(l, LP_RANGE)));
    float m = bp(s, P_LFO(l, LP_ENV3SPD)) * v->e[2].lvl * v->e[2].depth + bp(s, P_LFO(l, LP_MWSPD)) * s->wheel_s
            + bp(s, P_LFO(l, LP_ATSPD)) * fmaxf(s->mpe && v->ch >= 2 ? v->mpress : s->press_s, v->pressure);
    if (m != 0.0f) hz *= exp2f(4.0f * m);
    return hz;
}

/* the LFO over a chunk (n samples at the voice's rate): its value now */
static float lfo_run(sn_t *s, voice_t *v, int l, int n)
{
    lfo_t *lf = &v->l[l];
    float hz = lfo_rate(s, v, l);
    float dt = (float)n / s->sr2;
    int trig = ch(s, P_LFO(l, LP_TRIG));
    float ph;
    if (trig == LT_FREESYNC) ph = (float)s->free_ph[l];
    else {
        lf->ph += hz * dt;
        if (lf->ph >= 1.0f) { lf->ph -= floorf(lf->ph); lf->wrapped = 1; }
        ph = lf->ph;
    }
    float w;
    switch (ch(s, P_LFO(l, LP_WAVE))) {
    case LW_SQUARE: w = ph < 0.5f ? 1.0f : -1.0f; break;
    case LW_SAW: w = 1.0f - 2.0f * ph; break;
    case LW_SH:
        if (lf->wrapped || ph < lf->lastph) lf->held = frand(&lf->rnd) * 2.0f - 1.0f;
        w = lf->held; break;
    default: w = ph < 0.25f ? 4.0f * ph : ph < 0.75f ? 2.0f - 4.0f * ph : 4.0f * ph - 4.0f; break;
    }
    lf->wrapped = 0;
    lf->lastph = ph;
    /* slew */
    float sl = u(s, P_LFO(l, LP_SLEW));
    if (sl > 0.0f) {
        float tau = 0.0005f * powf(2000.0f, sl);
        float c = 1.0f - expf(-dt / tau);
        lf->slewed += (w - lf->slewed) * c;
        w = lf->slewed;
    } else lf->slewed = w;
    /* the delay: fading in (or out) */
    float dl = u(s, P_LFO(l, LP_DELAY));
    float amp = 1.0f;
    if (dl > 0.0f) {
        float T = 0.005f * powf(1600.0f, dl);
        lf->t += dt;
        float f = clampf(lf->t / T, 0.0f, 1.0f);
        amp = ch(s, P_LFO(l, LP_FADE)) == 0 ? f * f : 1.0f - f;
    }
    lf->out = w * amp;
    return lf->out;
}

/* a voice's modulation for the next chunk: the oscillators' steps, the levels, the filter */
static void voice_control(sn_t *s, voice_t *v, int n2)
{
    /* VCM: this voice's cards (made again only when the amount changes) */
    if (u(s, P_VCM) != s->vcm_at) { s->vcm_at = u(s, P_VCM); swtd_vcm_make(s->vcm, SN_MAXVOICE, 2, swtd_vcm_seed("superlova"), s->vcm_at); }
    const swtd_vcm_card_t *vc = &s->vcm[(v - s->vo) * 2];
    float src[NSRC];
    src[SRC_LFO1] = lfo_run(s, v, 0, n2);
    src[SRC_LFO2] = lfo_run(s, v, 1, n2);
    src[SRC_ENV2] = v->e[1].lvl * v->e[1].depth;
    src[SRC_ENV3] = v->e[2].lvl * v->e[2].depth;
    src[SRC_WHEEL] = s->wheel_s;
    float press = fmaxf(s->mpe && v->ch >= 2 ? v->mpress : s->press_s, v->pressure);   /* (MPE: the note's own) */

    /* the glide */
    float glide_target = v->target;
    if (v->pitch != glide_target) {
        int mode = ch(s, P_PORTA_MODE);
        float steps = (float)n2;
        if (mode == 1) v->pitch = glide_target + (v->pitch - glide_target) * powf(1.0f - v->glide_rate, steps);
        else {
            float d = glide_target - v->pitch, st = v->glide_rate * steps;
            v->pitch = fabsf(d) <= st ? glide_target : v->pitch + (d > 0 ? st : -st);
        }
        if (fabsf(v->pitch - glide_target) < 0.001f) v->pitch = glide_target;
    }
    float key = v->pitch;
    if (ch(s, P_PORTA_TYPE) == 1 && key != glide_target) key = glide_target > key ? floorf(key) : ceilf(key);
    float base = key + (float)(ch(s, P_TRANSPOSE) - 24) + bp(s, P_TUNE) * 0.5f + v->detune * 0.01f;

    float drift = u(s, P_DRIFT) * 0.35f;                 /* semitones at the most */
    for (int o = 0; o < SN_NOSC; o++) {
        osc_t *os = &v->o[o];
        const float *md = &s->v[P_OSC(o, OP_MOD)];
#define MD(d, sidx) sn_bip(md[(d) * NSRC + (sidx)])
        /* VCO drift: slow, like a warm oscillator - a new random place about every 1.5 s, glided to over about a second
           (per second, not per block: the same at any buffer size) */
        if (drift > 0.0f) {
            const float dt = (float)n2 / (2.0f * (float)s->sr);
            if (os->dseed == 0) os->dseed = 0x9E3779B9u * (uint32_t)(o + 1) + 0x85EBCA6Bu * (uint32_t)(v - s->vo + 1);   /* (the same every run) */
            os->dseed = os->dseed * 1664525u + 1013904223u;
            if ((float)(os->dseed >> 8) * (1.0f / 16777216.0f) < dt * 0.7f) {
                os->dseed = os->dseed * 1664525u + 1013904223u;
                os->drift_v = (float)(os->dseed >> 8) * (2.0f / 16777216.0f) - 1.0f;
            }
            os->drift += (os->drift_v - os->drift) * (1.0f - expf(-dt / 1.1f));
        }
        float kt = u(s, P_OSC(o, OP_PITCH));
        float semi = (float)(ch(s, P_OSC(o, OP_SEMI)) - 36) + bp(s, P_OSC(o, OP_CENTS)) * 0.984f;
        float pitch = 60.0f + (base - 60.0f) * kt + semi + s->bend * (float)(ch(s, P_OSC(o, OP_BEND)) - 12) + os->drift * drift + swtd_vcm_cents(&vc[o & 1], base) * 0.01f
                    + (s->mpe && v->ch >= 2 ? v->mbend * 48.0f : 0.0f);   /* (MPE: the note's own bend) */
        float pm = 0.0f;
        const float pl_ = nova(s) ? 72.0f : 24.0f, pe_ = nova(s) ? 141.0f : 48.0f, pv_ = nova(s) ? 68.0f : 12.0f;
        for (int k = 0; k < 2; k++) { float d = MD(DST_PITCH, k); pm += d * fabsf(d) * pl_ * src[k]; }
        for (int k = 2; k < 4; k++) { float d = MD(DST_PITCH, k); pm += d * fabsf(d) * pe_ * src[k]; }
        pm += MD(DST_PITCH, SRC_WHEEL) * 64.0f * src[SRC_WHEEL] * (1.0f / 1.0f);
        {   /* the menu's wheel / pressure to LFO 1 vibrato */
            float mw = bp(s, P_OSC(o, OP_MW_LFO)), at = bp(s, P_OSC(o, OP_AT_LFO));
            if (mw != 0.0f) pm += mw * fabsf(mw) * pv_ * s->wheel_s * src[SRC_LFO1];
            if (at != 0.0f) pm += at * fabsf(at) * pv_ * press * src[SRC_LFO1];
        }
        pitch += pm;
        float hz = 440.0f * exp2f((pitch - 69.0f) / 12.0f);
        if (hz > 0.45f * s->sr2) hz = 0.45f * s->sr2;
        double inc = (double)hz / (double)s->sr2;
        if (os->inc <= 0.0) os->inc = inc;
        os->dinc = (float)((inc - os->inc) / (double)n2);
        /* width (a pulse's), sync, hardness */
        float w = bp(s, P_OSC(o, OP_WIDTH));
        for (int k = 0; k < NSRC; k++) w += MD(DST_WIDTH, k) * src[k];
        v->pw[o] = 0.5f + 0.47f * clampf(w, -1.0f, 1.0f);
        float sy = u(s, P_OSC(o, OP_SYNC));
        for (int k = 0; k < NSRC; k++) { float d = MD(DST_SYNC, k); sy += (nova(s) && k < 4 ? d * fabsf(d) * (k < 2 ? 0.53f : 1.06f) : d) * src[k]; }
        sy = clampf(sy, 0.0f, 1.0f);
        float kf = u(s, P_OSC(o, OP_SYNC_KF));
        float ratio = exp2f(sy * 5.0f);
        if (kf < 1.0f) ratio *= exp2f((1.0f - kf) * (60.0f - (pitch - semi)) / 12.0f);
        v->ratio[o] = clampf(ratio, 0.25f, 48.0f);
        float h = u(s, P_OSC(o, OP_HARD));
        for (int k = 0; k < NSRC; k++) h += MD(DST_HARD, k) * src[k];
        h = clampf(h, 0.0f, 1.0f);
        float fc = hz * (0.95f + 0.15f * v->ratio[o]) * exp2f(h * 9.0f);
        if (nova(s)) {
            const float hk7 = h * 127.0f, f = hz * exp2f(0.38f + 0.09f * hk7 - 0.00028f * hk7 * hk7);   /* (steep, from the note itself up) */
            v->hard_g[o] = f >= 0.42f * s->sr2 ? -1.0f : tanf(3.14159265f * f / s->sr2);
            v->hard_comp[o] = 1.0f;
            if (o == 2) v->fm_r = f / hz;
        } else if (fc >= 0.42f * s->sr2) v->hard_g[o] = -1.0f;
        else v->hard_g[o] = tanf(3.14159265f * fc / s->sr2);
        v->hard_comp[o] = nova(s) ? 1.0f : 1.0f + 0.65f * sq(1.0f - h);
        /* the level */
        float mx = u(s, P_OSC(o, OP_MIX));
        for (int k = 0; k < NSRC; k++) mx += MD(DST_MIX, k) * src[k];
        mx = clampf(mx, 0.0f, 1.0f);
        float g = nova(s) ? mx : mx * mx;
        v->dmixg[o] = (g - v->mixg[o]) / (float)n2;
#undef MD
    }
    /* the ring modulators (or FM), the noise */
    v->fm_idx[0] = v->fm_idx[1] = v->fm_idx[2] = 0.0f;
    for (int r = 0; r < 2; r++) {
        float mx = u(s, P_RING(r, RP_MIX));
        for (int k = 0; k < NSRC; k++) mx += sn_bip(s->v[P_RING(r, RP_MOD + k)]) * src[k];
        mx = clampf(mx, 0.0f, 1.0f);
        float g = nova(s) ? mx : mx * mx;
        if (ch(s, P_RING(r, RP_FM))) { v->fm_idx[r] = nova(s) ? mx * mx * 23.0f : g * 8.0f; g = 0.0f; }
        v->dmixg[3 + r] = (g * (nova(s) ? 0.85f : 1.4f) - v->mixg[3 + r]) / (float)n2;
    }
    {
        float mx = u(s, P_NOISE(NP_MIX)), h = u(s, P_NOISE(NP_HARD));
        for (int k = 0; k < NSRC; k++) {
            mx += sn_bip(s->v[P_NOISE(NP_MOD_MIX + k)]) * src[k];
            h += sn_bip(s->v[P_NOISE(NP_MOD_HARD + k)]) * src[k];
        }
        mx = clampf(mx, 0.0f, 1.0f); h = clampf(h, 0.0f, 1.0f);
        float g = nova(s) ? mx : mx * mx;
        if (ch(s, P_NOISE(NP_FM))) { v->fm_idx[2] = nova(s) ? mx * mx * 60.0f : g * 6.0f; g = 0.0f; }
        if (nova(s)) g *= 1.8f;
        v->dmixg[5] = (g * 0.8f - v->mixg[5]) / (float)n2;
        float fc = nova(s) ? 15.0f * exp2f(h * 10.0f) : 60.0f * exp2f(h * 9.5f);
        v->noise_hp = nova(s) && h > 0.7f ? (h - 0.7f) * (1.0f / 0.3f) : 0.0f;
        v->fm_n = 0;
        if (nova(s) && v->fm_idx[0] + v->fm_idx[1] + v->fm_idx[2] > 0.0f && v->ratio[2] < 1.01f) {
            /* the synth hardens the wave first and bends its phase then: the hardened wave as a sum of sines, so its
             * phase may go anywhere (back too) and the new partials are not filtered away */
            const int saw = ch(s, P_OSC(2, OP_WAVE)) == WAVE_SAW;
            const double inc = v->o[2].inc + v->o[2].dinc * n2;
            int n = inc > 0.0 ? (int)(0.4 / inc) : 24;
            v->fm_n = n = n < 1 ? 1 : n > 24 ? 24 : n;
            for (int k = 0; k < n; k++) {
                const float h1 = (float)(k + 1), q = h1 / v->fm_r, w = TWO_PI * h1 * v->pw[2];
                const float d = (1.0f - q * q) * (1.0f - q * q) + 2.56f * q * q, c = 0.63662f / (h1 * d);   /* (HARDNESS's four poles) */
                v->fm_a[k] = saw ? 0.0f : c * sinf(w);
                v->fm_b[k] = saw ? -c : c * (1.0f - cosf(w));
            }
        }
        v->noise_c = fc > 0.4f * s->sr2 ? 1.0f : 1.0f - expf(-TWO_PI * fc / s->sr2);
    }
    /* the filter */
    {
        float oct = u(s, P_FILT(FP_FREQ)) * 10.3f;           /* 16 Hz .. 20 kHz */
        oct += (key - 60.0f) / 12.0f * u(s, P_FILT(FP_TRACK));
        float rm = 0.0f;
        static const float FQ[NSRC] = { 5.0f, 5.0f, 8.0f, 8.0f, 8.0f };
        const int nv = nova(s);                              /* (its LFOs' depths are squared, the rest twice the knob) */
        for (int k = 0; k < NSRC; k++) {
            float fd = sn_bip(s->v[P_FILT(FP_MOD_FREQ + k)]);
            oct += (nv ? (k < 2 ? fd * fabsf(fd) * 4.2f : fd * 10.4f) : fd * FQ[k]) * src[k];
            rm += sn_bip(s->v[P_FILT(FP_MOD_RES + k)]) * src[k];
        }
        oct += bp(s, P_FILT(FP_FQ_MW_LFO2)) * 4.0f * s->wheel_s * src[SRC_LFO2];
        rm += bp(s, P_FILT(FP_RES_MW_LFO2)) * s->wheel_s * src[SRC_LFO2];
        oct += bp(s, P_FILT(FP_FQ_AT_LFO2)) * 4.0f * press * src[SRC_LFO2];
        rm += bp(s, P_FILT(FP_RES_AT_LFO2)) * press * src[SRC_LFO2];
        oct += bp(s, P_FILT(FP_FQ_AT)) * 5.0f * press;
        rm += bp(s, P_FILT(FP_RES_AT)) * press;
        oct += (s->mpe && v->ch >= 2 ? v->mslide : s->bright - 0.5f) * 8.0f + vc[0].cutoff;   /* (MPE: the note's own slide) */
        float fc = nv ? 11.47f * exp2f(oct + u(s, P_FILT(FP_FREQ)) * (0.0833f * 127.0f - 10.3f)) : 16.0f * exp2f(oct);
        fc = clampf(fc, 10.0f, 0.46f * s->sr2);
        float res = clampf(u(s, P_FILT(FP_RES)) + vc[0].reso, 0.0f, 1.0f);
        /* the resonance gives out towards the very top, as an analogue filter's does: no piercing whistle with the
         * cutoff and RESONANCE all the way up (from 10 kHz to 17.5 kHz; below as before) */
        float rtop = clampf((log2f(fc) - 13.29f) * (1.0f / 0.81f), 0.0f, 1.0f);
        rtop = 1.0f - RES_TOP_CUT * rtop * (2.0f - rtop);
        if (ch(s, P_FILT(FP_SPECIAL))) {
            float wd = u(s, P_FILT(FP_WIDTH)) * 127.0f + rm * 48.0f;
            wd = clampf(wd, 0.0f, 127.0f);
            float f1 = clampf(fc * exp2f(-wd / 24.0f), 10.0f, 0.46f * s->sr2), f2 = clampf(fc * exp2f(wd / 24.0f), 10.0f, 0.46f * s->sr2);
            float g1 = tanf(3.14159265f * f1 / s->sr2), g2 = tanf(3.14159265f * f2 / s->sr2);
            int t = ch(s, P_FILT(FP_SPTYPE));
            float q = t <= SP_RES_HPF ? 2.0f + 38.0f * res * res * rtop : 0.6f + 12.0f * res * res * rtop;
            if (nv) q = 0.7f + (nova_res(res, 1) - 0.7f) * rtop;
            v->dsg = (g1 - v->sg) / (float)n2; v->dsg2 = (g2 - v->sg2) / (float)n2;
            v->sk = 1.0f / q;
        } else {
            res = clampf(res + rm, 0.0f, 1.0f);
            float g = tanf(3.14159265f * fc / s->sr2);
            v->dg = (g - v->g) / (float)n2;
            float k = 4.25f * powf(res, 1.3f) * rtop;
            v->dk = (k - v->k) / (float)n2;
            v->comp = powf(1.0f + k, 1.0f - u(s, P_FILT(FP_QNORM)) * 0.85f);
            if (nv) {                                        /* (two state-variable stages, not a ladder: the bass stays, only the peak grows) */
                const float q = 0.5f + (nova_res(res, 0) - 0.5f) * rtop;
                v->sk = 1.0f / q;
                v->sk2 = 1.0f / (0.7f + 0.6f * clampf(res * 1.41f, 0.0f, 1.0f));
                v->dsg = v->dsg2 = (g - v->sg) / (float)n2;
                v->comp = powf(2.0f * q, -0.67f * u(s, P_FILT(FP_QNORM)));
                if (ch(s, P_FILT(FP_TYPE)) == FT_LOW) v->comp *= exp2f(0.133f * clampf(log2f(17600.0f / fc), 0.0f, 7.0f));   /* (closed, it lets more bass by) */
            }
        }
        float dr = u(s, P_FILT(FP_DRIVE));
        v->drive = nv ? exp2f(dr * 3.175f) : 1.0f + 24.0f * dr * dr;
        v->bias = bp(s, P_FILT(FP_CURVE)) < 0 ? -bp(s, P_FILT(FP_CURVE)) * 0.6f : 0.0f;
    }
    /* the amplifier */
    {
        float mw = bp(s, P_ENV1_MW), at = bp(s, P_ENV1_AT);
        float g = 1.0f;
        if (mw != 0.0f) g *= clampf(1.0f + mw * s->wheel_s, 0.0f, 2.0f);
        if (at != 0.0f) g *= clampf(1.0f + at * press, 0.0f, 2.0f);
        v->damp_ = g;
    }
}

/* a voice's samples (at twice the rate) added into l2, r2 */
static void voice_render(sn_t *s, voice_t *v, float *l2, float *r2, int n2)
{
    const int special = ch(s, P_FILT(FP_SPECIAL)), sptype = ch(s, P_FILT(FP_SPTYPE));
    const int ftype = ch(s, P_FILT(FP_TYPE)), slope = ch(s, P_FILT(FP_SLOPE));
    const int bypass = ch(s, P_FILT(FP_BYPASS)), nv = nova(s);
    const int wave[3] = { ch(s, P_OSC(0, OP_WAVE)), ch(s, P_OSC(1, OP_WAVE)), ch(s, P_OSC(2, OP_WAVE)) };
    const float dt = 1.0f / s->sr2 / s->vcm[(v - s->vo) * 2].env;   /* (VCM: its envelopes a shade quicker or slower) */
    const float pl = sqrtf(0.5f * (1.0f - v->pan)), pr = sqrtf(0.5f * (1.0f + v->pan));
    const float hk = 1.6f;
    const float drive = v->drive, bias = v->bias, bias_t = fast_tanh(bias);
    const float curve = bp(s, P_FILT(FP_CURVE));
    const int solo = s->solo;
    for (int i = 0; i < n2; i++) {
        /* the envelopes */
        float e1 = env_tick(&v->e[0], dt);
        env_tick(&v->e[1], dt);
        env_tick(&v->e[2], dt);
        if (v->e[0].stage == ES_IDLE) { v->on = 0; v->gate = 0; break; }
        /* the oscillators: 3 first (it may modulate 1 and 2) */
        float out[3];
        for (int j = 2; j >= 0; j--) {
            const int k = nv ? 2 - j : j;                    /* (the synth's FM goes the other way: 1, 2 and the noise into 3) */
            osc_t *o = &v->o[k];
            double inc = o->inc;
            o->inc += o->dinc;
            if (nv) {
                if (k == 2) inc *= 1.0 + (double)(v->fm_idx[0] * v->o[0].out + v->fm_idx[1] * v->o[1].out + v->fm_idx[2] * v->n_lp);
            } else if (k < 2 && v->fm_idx[k] > 0.0f) inc *= 1.0 + (double)(v->fm_idx[k] * v->o[2].out);
            if (!nv && k == 0 && v->fm_idx[2] > 0.0f) inc *= 1.0 + (double)(v->fm_idx[2] * v->n_lp);
            if (k == 2 && v->fm_n > 0) {
                o->p += inc; o->p -= floor(o->p); o->x = (float)o->p;
                const float ph = TWO_PI * (float)o->p, c1 = cosf(ph), s1 = sinf(ph);
                float c = c1, sn = s1, y = 0.0f;
                for (int i = 0; i < v->fm_n; i++) { y += v->fm_a[i] * c + v->fm_b[i] * sn; const float nc = c * c1 - sn * s1; sn = sn * c1 + c * s1; c = nc; }
                o->out = y; out[k] = y;
                continue;
            }
            float y = osc_tick(o, s->famp[k], wave[k], v->pw[k], v->ratio[k], s->skew_a[k], inc);
            /* HARDNESS */
            float g = v->hard_g[k];
            if (g > 0.0f) {
                float a1 = 1.0f / (1.0f + g * (g + hk)), a2 = g * a1, a3 = g * a2;
                float v3 = y - o->s2, v1 = a1 * o->s1 + a2 * v3, v2 = o->s2 + a2 * o->s1 + a3 * v3;
                o->s1 = 2.0f * v1 - o->s1; o->s2 = 2.0f * v2 - o->s2;
                y = v2 * v->hard_comp[k];
                if (nv) {                                    /* (four poles) */
                    v3 = y - o->s4; v1 = a1 * o->s3 + a2 * v3; v2 = o->s4 + a2 * o->s3 + a3 * v3;
                    o->s3 = 2.0f * v1 - o->s3; o->s4 = 2.0f * v2 - o->s4;
                    y = v2;
                }
            }
            o->out = y;
            out[k] = y;
        }
        /* noise */
        float wn = frand(&s->rnd) * 2.0f - 1.0f;
        v->n_lp += (wn - v->n_lp) * v->noise_c;
        float nz = v->n_lp * (1.0f + 1.5f * (1.0f - v->noise_c));
        if (v->noise_hp > 0.0f) {                            /* (the synth's noise is bright: wide open it rises with the frequency) */
            v->n_hp += (nz - v->n_hp) * 0.41f;
            nz += ((nz - v->n_hp) * 3.0f - nz) * v->noise_hp;
        }
        float osum = 0.0f, nsum;
        if (solo < 0) {
            for (int k = 0; k < 3; k++) { osum += out[k] * v->mixg[k]; v->mixg[k] += v->dmixg[k]; }
            osum += out[0] * out[2] * v->mixg[3] + out[1] * out[2] * v->mixg[4];
            v->mixg[3] += v->dmixg[3]; v->mixg[4] += v->dmixg[4];
            nsum = nz * v->mixg[5]; v->mixg[5] += v->dmixg[5];
        } else {
            /* SOLO: the one source, at its level */
            const float src6[6] = { out[0], out[1], out[2], out[0] * out[2], out[1] * out[2], nz };
            for (int k = 0; k < 6; k++) v->mixg[k] += v->dmixg[k];
            float g = v->mixg[solo];
            if (solo < 3 || solo == 3 || solo == 4) { osum = src6[solo] * g; nsum = 0.0f; } else { nsum = src6[5] * g; }
        }
        float x = bypass ? nsum : osum + nsum;
        x *= 0.5f;
        /* OVERDRIVE (its curve: symmetrical harder, or lopsided) */
        if (drive > 1.001f) {
            float xx = x * drive * (nv ? 0.36f : 1.0f);
            if (curve > 0) xx = xx * (1.0f + curve * 0.5f * xx * xx / (1.0f + xx * xx));
            /* tanh with its antiderivative (ADAA): far less aliasing when driven hard; the level rises evenly, it no
               longer drops at the top */
            float u = xx + bias, du = u - v->adu;
            float t = fabsf(du) > 1e-3f ? (logcosh_f(u) - logcosh_f(v->adu)) / du : fast_tanh(0.5f * (u + v->adu));
            v->adu = u;
            float dm = drive - 1.0f;
            x = nv ? (t - bias_t) * 2.8f : (t - bias_t) / (1.0f + 0.3f * (dm < 4.0f ? dm : 4.0f)) * 1.6f;
        }
        float y;
        if (special) {
            float g1 = v->sg, g2 = v->sg2, k = v->sk;
            v->sg += v->dsg; v->sg2 += v->dsg2;
            float lp1, bp1, hp1, lp2, bp2, hp2;
#define SVF(st, gg, in, LP, BP, HP) do { float _a1 = 1.0f / (1.0f + (gg) * ((gg) + k)), _a2 = (gg) * _a1, _a3 = (gg) * _a2; \
                float _v3 = (in) - (st)[1], _v1 = _a1 * (st)[0] + _a2 * _v3, _v2 = (st)[1] + _a2 * (st)[0] + _a3 * _v3;           \
                (st)[0] = 2.0f * _v1 - (st)[0]; (st)[1] = 2.0f * _v2 - (st)[1];                                                    \
                LP = _v2; BP = _v1; HP = (in) - k * _v1 - _v2; } while (0)
            switch (sptype) {
            case SP_RES_LPF: SVF(v->sv[0], g1, x, lp1, bp1, hp1); SVF(v->sv[1], g2, lp1, lp2, bp2, hp2); y = nv ? lp2 : lp2 * k * 2.0f; break;
            case SP_RES_BPF: SVF(v->sv[0], g1, x, lp1, bp1, hp1); SVF(v->sv[1], g2, bp1, lp2, bp2, hp2); y = nv ? bp2 : bp2 * k * 4.0f; break;
            case SP_RES_HPF: SVF(v->sv[0], g1, x, lp1, bp1, hp1); SVF(v->sv[1], g2, hp1, lp2, bp2, hp2); y = nv ? hp2 : hp2 * k * 2.0f; break;
            case SP_NOTCH: SVF(v->sv[0], g1, x, lp1, bp1, hp1); { float n1 = x - k * bp1; SVF(v->sv[1], g2, n1, lp2, bp2, hp2); y = n1 - k * bp2; } break;
            case SP_LPF_LPF: SVF(v->sv[0], g1, x, lp1, bp1, hp1); SVF(v->sv[1], g2, x, lp2, bp2, hp2); y = 0.6f * (lp1 + lp2); break;
            case SP_BPF_BPF: SVF(v->sv[0], g1, x, lp1, bp1, hp1); SVF(v->sv[1], g2, x, lp2, bp2, hp2); y = (bp1 + bp2) * fmaxf(k, 0.2f) * 1.6f; break;
            case SP_HPF_HPF: SVF(v->sv[0], g1, x, lp1, bp1, hp1); SVF(v->sv[1], g2, x, lp2, bp2, hp2); y = 0.6f * (hp1 + hp2); break;
            case SP_LPF_BPF: SVF(v->sv[0], g1, x, lp1, bp1, hp1); SVF(v->sv[1], g2, x, lp2, bp2, hp2); y = 0.6f * lp1 + bp2 * fmaxf(k, 0.2f) * 1.6f; break;
            default: SVF(v->sv[0], g1, x, lp1, bp1, hp1); SVF(v->sv[1], g2, x, lp2, bp2, hp2); y = nv ? 0.6f * (lp1 - hp2) : bp1 * fmaxf(k, 0.2f) * 1.6f + 0.6f * lp2; break;
            }
#undef SVF
            (void)hp1; (void)hp2; (void)bp1; (void)lp1; (void)lp2; (void)bp2;
            y = nv ? fast_tanh(y * 0.25f) * 4.0f : fast_tanh(y * 0.7f) * 1.43f;
        } else if (nv) {
            const float g = v->sg;
            v->sg += v->dsg;
            y = x;
            for (int st = 0; st < (slope == FS_24 ? 2 : 1); st++) {
                float *z = v->sv[st];
                const float k = st ? v->sk2 : v->sk + 0.03f * z[0] * z[0], a1 = 1.0f / (1.0f + g * (g + k));   /* (a loud peak is held back) */
                const float v3 = y - z[1], bp = a1 * z[0] + g * a1 * v3, lp = z[1] + g * bp;
                z[0] = 2.0f * bp - z[0]; z[1] = 2.0f * lp - z[1];
                y = ftype == FT_LOW ? lp : ftype == FT_BAND ? bp : y - k * bp - lp;
            }
            if (slope == FS_18) {                            /* (and one pole more) */
                float *z = v->sv[1];
                const float w = (y - z[0]) * g / (1.0f + g), lp = z[0] + w;
                z[0] = lp + w;
                y = ftype == FT_LOW ? lp : ftype == FT_BAND ? lp * 1.4f : y - lp;
            }
            y = fast_tanh(y * v->comp * 0.12f) * 8.33f;
        } else {
            /* the ladder: four one-pole stages, the resonance round all four; its taps make the modes */
            float g = v->g, k = v->k;
            v->g += v->dg; v->k += v->dk;
            float G = g / (1.0f + g);
            float *st = v->f_s;
            float S = G * G * G * st[0] + G * G * st[1] + G * st[2] + st[3];
            S *= 1.0f / (1.0f + g);
            float G4 = G * G * G * G;
            /* (the resonance saturates, round the loop; the way in stays clean - OVERDRIVE is for dirt) */
            float ul = (x - k * S) / (1.0f + k * G4);
            float uu = x - k * fast_tanh(G4 * ul + S);
            float y1, y2, y3, y4, vv;
            vv = (uu - st[0]) * G; y1 = vv + st[0]; st[0] = y1 + vv;
            vv = (y1 - st[1]) * G; y2 = vv + st[1]; st[1] = y2 + vv;
            vv = (y2 - st[2]) * G; y3 = vv + st[2]; st[2] = y3 + vv;
            vv = (y3 - st[3]) * G; y4 = vv + st[3]; st[3] = y4 + vv;
            switch (ftype * 3 + slope) {
            case FT_LOW * 3 + FS_12: y = y2; break;
            case FT_LOW * 3 + FS_18: y = y3; break;
            case FT_LOW * 3 + FS_24: y = y4; break;
            case FT_HIGH * 3 + FS_12: y = uu - 2.0f * y1 + y2; break;
            case FT_HIGH * 3 + FS_18: y = uu - 3.0f * y1 + 3.0f * y2 - y3; break;
            case FT_HIGH * 3 + FS_24: y = uu - 4.0f * y1 + 6.0f * y2 - 4.0f * y3 + y4; break;
            case FT_BAND * 3 + FS_12: y = 2.0f * (y1 - y2); break;
            case FT_BAND * 3 + FS_18: y = 2.6f * (y2 - y3); break;
            default: y = 4.0f * (y2 - 2.0f * y3 + y4); break;
            }
            y *= v->comp;
        }
        if (bypass) y += osum * 0.5f;
        /* the amplifier */
        float a = e1 * v->e[0].depth * v->damp_ * s->vcm[(v - s->vo) * 2].level;
        float o = y * a * 0.3f;
        l2[i] += o * pl;
        r2[i] += o * pr;
    }
}

/* ----------------------------------------------------------------------------- notes, voices --- */
static int find_voice(sn_t *s)
{
    int best = -1, bage = 0x7fffffff;
    for (int i = 0; i < s->nvoice; i++) if (!s->vo[i].on) return i;
    /* the oldest released */
    for (int i = 0; i < s->nvoice; i++) if (!s->vo[i].gate && s->vo[i].age < bage) { bage = s->vo[i].age; best = i; }
    if (best >= 0) { s->steal_t = 0.3f; return best; }
    for (int i = 0; i < s->nvoice; i++) if (s->vo[i].age < bage) { bage = s->vo[i].age; best = i; }
    s->steal_t = 0.3f;
    return best < 0 ? 0 : best;
}

static int any_gate(const sn_t *s)
{
    for (int i = 0; i < s->nvoice; i++) if (s->vo[i].on && s->vo[i].gate) return 1;
    return 0;
}

static void voice_glide(sn_t *s, voice_t *v, float from, int legato)
{
    float target = (float)v->note;
    int gl = ch(s, P_GLIDE);
    float t = porta_time(u(s, P_PORTA));
    int glide = t > 0.0f;
    if (gl == GL_AUTO) glide = glide && legato;
    if (gl >= GL_DN2) {
        static const float PRE[] = { 0, 0, -2, 2, -5, 5, -7, 7, -12, 12 };
        from = target + PRE[gl];
        glide = 1;
        if (t < 0.03f) t = 0.03f;
    }
    v->target = target;
    if (!glide || from < 0.0f) { v->pitch = target; return; }
    v->pitch = from;
    if (ch(s, P_PORTA_MODE) == 1) v->glide_rate = 1.0f - expf(-3.0f / (t * s->sr2));
    else v->glide_rate = 12.0f / (t * s->sr2);           /* t: the time for an octave */
}

static void voice_start(sn_t *s, voice_t *v, int note, float vel, int uni, int nuni, float from, int legato, int retrig)
{
    int was_on = v->on;
    v->on = 1; v->gate = 1; v->held = 0; v->note = note; v->vel = vel; v->age = ++s->age;
    {   /* MPE: a note on its own channel starts with that channel's bend, pressure and slide */
        const int c_ = s->note_ch, own_ = s->mpe && c_ >= 2 && c_ <= 16;
        v->ch = c_;
        v->mbend = own_ ? s->ch_bend[c_] : 0.0f;
        v->mpress = own_ ? s->ch_press[c_] : 0.0f;
        v->mslide = own_ ? s->ch_slide[c_] : 0.0f;
    }
    v->uni = uni; v->nuni = nuni;
    v->pressure = s->poly_press[note & 127];
    float spread = u(s, P_UNI_DETUNE);
    if (nuni > 1) {
        float t = (float)uni / (float)(nuni - 1) * 2.0f - 1.0f;
        v->detune = t * spread * spread * 100.0f + t * spread * 12.0f;
        v->pan = t * 0.7f;
        if (nova(s)) { v->detune = t * spread * 16.0f; v->pan = 0.0f; }     /* (32 cents from end to end, in mono) */
    } else { v->detune = 0.0f; v->pan = 0.0f; }
    voice_glide(s, v, from, legato);
    int perc = ch(s, P_OSC_MODE) == 0;
    if (perc && retrig) {
        float ph = u(s, P_PHASE) * 0.98f;
        for (int o = 0; o < SN_NOSC; o++) {
            v->o[o].p = ph; v->o[o].x = (s->skew_a[o] == 1.0f ? ph : powf(ph, s->skew_a[o])) * v->ratio[o]; v->o[o].b0 = v->o[o].b1 = v->o[o].b2 = 0.0f; v->o[o].s1 = v->o[o].s2 = v->o[o].s3 = v->o[o].s4 = 0.0f;
        }
    }
    if (!was_on) {
        memset(v->f_s, 0, sizeof v->f_s); memset(v->sv, 0, sizeof v->sv);
        for (int o = 0; o < SN_NOSC; o++) v->o[o].inc = 0.0;
        for (int k = 0; k < 6; k++) v->mixg[k] = 0.0f;
        v->g = v->dg = v->k = v->dk = 0.0f; v->sg = v->sg2 = 0.0f;
    }
    env_coefs(s, v);
    for (int e = 0; e < SN_NENV; e++) {
        int multi = ch(s, P_ENV(e, EP_MULTI));
        if (retrig || multi || v->e[e].stage == ES_IDLE || v->e[e].stage == ES_RELEASE) env_start(s, v, e, was_on);
        else {
            /* legato on a single-triggered envelope: on it goes; the new key's depth */
            float vd = bp(s, P_ENV(e, EP_VEL));
            v->e[e].depth = vel_scale(vd, v->vel, nova(s));
        }
    }
    lfo_start(s, v, legato);
    if (!was_on) voice_control(s, v, 1);
}

static int unison_n(const sn_t *s) { return ch(s, P_UNISON) ? 2 + ch(s, P_UNI_VOICES) : 1; }

/* a note to the voices (from the keys, or from the arpeggiator) */
static void play_on(sn_t *s, int note, float vel)
{
    int nuni = unison_n(s);
    if (nuni > s->nvoice) nuni = s->nvoice;
    int legato = any_gate(s);
    if (ch(s, P_POLYPHONY) == PY_MONO) {
        /* one note: the same voices, gliding */
        float from = -1.0f;
        for (int k = 0; k < nuni; k++) if (s->vo[k].on) { from = s->vo[k].pitch; break; }
        for (int k = 0; k < nuni; k++) {
            voice_t *v = &s->vo[k];
            voice_start(s, v, note, vel, k, nuni, v->on ? v->pitch : from, legato, !legato);
        }
        for (int i = nuni; i < s->nvoice; i++) if (s->vo[i].on && s->vo[i].gate) { s->vo[i].gate = 0; env_release(&s->vo[i]); }
        return;
    }
    /* POLY MODE 2: the voice playing this key takes it again */
    if (ch(s, P_POLY_MODE) == 1) {
        int done = 0;
        for (int i = 0; i < s->nvoice; i++)
            if (s->vo[i].on && s->vo[i].note == note) { voice_start(s, &s->vo[i], note, vel, s->vo[i].uni, s->vo[i].nuni, s->vo[i].pitch, legato, 1); done++; }
        if (done) return;
    }
    /* the last note's pitch: where a glide starts */
    float from = -1.0f; int newest = -1;
    for (int i = 0; i < s->nvoice; i++) if (s->vo[i].on && (newest < 0 || s->vo[i].age > s->vo[newest].age)) newest = i;
    if (newest >= 0) from = s->vo[newest].pitch;
    for (int k = 0; k < nuni; k++) {
        int i = find_voice(s);
        voice_start(s, &s->vo[i], note, vel, k, nuni, from, legato, 1);
    }
}

static void play_off(sn_t *s, int note)
{
    if (ch(s, P_POLYPHONY) == PY_MONO) {
        /* back to the newest key still down */
        int back = -1;
        for (int k = s->norder - 1; k >= 0; k--) if (s->order[k] != note && s->held[s->order[k]]) { back = s->order[k]; break; }
        if (ch(s, P_ARP_ON)) back = -1;
        if (back >= 0) {
            int nuni = unison_n(s);
            for (int k = 0; k < nuni && k < s->nvoice; k++)
                if (s->vo[k].on) { s->vo[k].note = back; voice_glide(s, &s->vo[k], s->vo[k].pitch, 1); s->vo[k].target = (float)back; }
            return;
        }
        for (int i = 0; i < s->nvoice; i++) if (s->vo[i].on && s->vo[i].gate && s->vo[i].note == note) { s->vo[i].gate = 0; env_release(&s->vo[i]); }
        return;
    }
    for (int i = 0; i < s->nvoice; i++)
        if (s->vo[i].on && s->vo[i].gate && s->vo[i].note == note) {
            if (s->sustain) { s->vo[i].held = 1; continue; }
            s->vo[i].gate = 0; env_release(&s->vo[i]);
        }
}

/* ----------------------------------------------------------------------------- arpeggiator --- */
static void arp_rebuild(sn_t *s, int *list, int *n)
{
    /* the keys: sorted (or as played, ORDER) */
    int k = 0;
    if (ch(s, P_ARP_PATTERN) == AP_ORDER) {
        for (int i = 0; i < s->arp_n; i++) list[k++] = s->arp_notes[i];
    } else {
        for (int nt = 0; nt < 128; nt++)
            for (int i = 0; i < s->arp_n; i++) if (s->arp_notes[i] == nt) { list[k++] = nt; break; }
    }
    *n = k;
}

static void arp_stop_notes(sn_t *s)
{
    for (int i = 0; i < s->arp_nplaying; i++) play_off(s, s->arp_playing[i]);
    s->arp_nplaying = 0;
}

static void arp_fire(sn_t *s)
{
    int keys[128], nk;
    arp_rebuild(s, keys, &nk);
    arp_stop_notes(s);
    if (nk == 0) { s->arp_shown = -1; return; }
    int oct = ch(s, P_ARP_OCT) + 1, pat = ch(s, P_ARP_PATTERN);
    int total = nk * oct;
    int seq[512], ns = 0;
    for (int o = 0; o < oct; o++) for (int i = 0; i < nk; i++) if (ns < 512) seq[ns++] = keys[i] + 12 * o;
    int idx;
    switch (pat) {
    case AP_DOWN: idx = total - 1 - (s->arp_step % total); break;
    case AP_UD1: { int per = total > 1 ? 2 * total - 2 : 1; int t = s->arp_step % per; idx = t < total ? t : per - t; break; }
    case AP_UD2: { int per = 2 * total; int t = s->arp_step % per; idx = t < total ? t : per - 1 - t; break; }
    case AP_RANDOM: idx = (int)(frand(&s->arp_rnd) * (float)total) % total; break;
    default: idx = s->arp_step % total; break;
    }
    float vel = ch(s, P_ARP_VEL) ? 0.8f : 0.0f;
    s->arp_shown = s->arp_step;
    s->arp_step++;
    if (ch(s, P_ARP_MUTE)) return;
    if (pat == AP_CHORD) {
        int o = (s->arp_step - 1) % oct;
        for (int i = 0; i < nk && s->arp_nplaying < 128; i++) {
            int n = keys[i] + 12 * o;
            if (n > 127) continue;
            float vv = vel > 0 ? vel : s->hvel[keys[i]];
            play_on(s, n, vv); s->arp_playing[s->arp_nplaying++] = n;
        }
        return;
    }
    int n = seq[idx];
    if (n > 127) return;
    float vv = vel > 0 ? vel : s->hvel[keys[idx % nk]];
    play_on(s, n, vv);
    s->arp_playing[s->arp_nplaying++] = n;
}

static double arp_step_len(const sn_t *s)
{
    int sy = ch(s, P_ARP_SYNC);
    if (sy > 0 && sy < SN_NSYNC) return sn_arp_beats(u(s, P_ARP_SPEED), sy) * 60.0 / s->bpm * s->sr;
    float bpm = 40.0f * powf(8.0f, u(s, P_ARP_SPEED));    /* 40 .. 320 BPM, sixteenths */
    return 0.25 * 60.0 / bpm * s->sr;
}

/* the arpeggiator over n samples (at the host's rate) */
static void arp_run(sn_t *s, int n)
{
    if (!ch(s, P_ARP_ON)) { s->arp_shown = -1; return; }
    double len = arp_step_len(s);
    if (len < 16.0) len = 16.0;
    float gate = u(s, P_ARP_GATE);
    if (s->arp_n == 0) { if (s->arp_nplaying) arp_stop_notes(s); return; }
    int sy = ch(s, P_ARP_SYNC);
    if (sy > 0 && s->playing) {
        /* locked to the host's bar: a step at each division */
        double beats = sn_arp_beats(u(s, P_ARP_SPEED), sy);
        double b = s->ppq + (double)n / s->sr * s->bpm / 60.0;
        double cur = floor(b / beats), last = floor(s->arp_last_beat / beats);
        if (cur != last || s->arp_last_beat < 0) { arp_fire(s); s->arp_gate_left = gate >= 1.0f ? 1e30 : len * (0.05 + 0.95 * gate); }
        s->arp_last_beat = b;
    } else {
        s->arp_clock -= (double)n;
        if (s->arp_clock <= 0.0) {
            arp_fire(s);
            s->arp_clock += len;
            if (s->arp_clock < 0) s->arp_clock = len;
            s->arp_gate_left = gate >= 1.0f ? 1e30 : len * (0.05 + 0.95 * gate);
        }
    }
    s->arp_gate_left -= (double)n;
    if (s->arp_gate_left <= 0.0 && s->arp_nplaying) arp_stop_notes(s);
}

static void arp_key(sn_t *s, int note, int on)
{
    int latch = ch(s, P_ARP_LATCH);
    if (on) {
        int keys_down = 0;
        for (int i = 0; i < 128; i++) if (s->held[i] && i != note) keys_down++;
        if (latch && keys_down == 0) s->arp_n = 0;            /* a new chord replaces the latched one */
        int fresh = s->arp_n == 0;
        int have = 0;
        for (int i = 0; i < s->arp_n; i++) if (s->arp_notes[i] == note) have = 1;
        if (!have && s->arp_n < 128) s->arp_notes[s->arp_n++] = note;
        if (fresh && ch(s, P_ARP_KEYSYNC)) { s->arp_step = 0; s->arp_clock = 0.0; s->arp_last_beat = -1.0; }
        else if (fresh) s->arp_clock = s->arp_clock > 0 ? s->arp_clock : 0.0;
    } else {
        if (latch) return;
        for (int i = 0; i < s->arp_n; i++)
            if (s->arp_notes[i] == note) { memmove(&s->arp_notes[i], &s->arp_notes[i + 1], sizeof(int) * (size_t)(s->arp_n - i - 1)); s->arp_n--; break; }
    }
}

/* --------------------------------------------------------------------------------- the keys --- */
static void sn_note_off_k(sn_t *s, int note);
static void sn_note_on_k(sn_t *s, int note, float vel)
{
    if (note < 0 || note > 127) return;
    if (vel <= 0.0f) { sn_note_off_k(s, note); return; }
    vel = vel_curve(s, vel);
    s->hvel[note] = vel;
    if (!s->held[note]) {
        s->held[note] = 1;
        if (s->norder < 128) s->order[s->norder++] = note;
    }
    if (ch(s, P_ARP_ON)) { arp_key(s, note, 1); return; }
    play_on(s, note, vel);
}

static void sn_note_off_k(sn_t *s, int note)
{
    if (note < 0 || note > 127) return;
    s->held[note] = 0;
    for (int k = 0; k < s->norder; k++)
        if (s->order[k] == note) { memmove(&s->order[k], &s->order[k + 1], sizeof(int) * (size_t)(s->norder - k - 1)); s->norder--; break; }
    if (ch(s, P_ARP_ON)) {
        if (s->sustain) { s->sustained[note] = 1; return; }
        arp_key(s, note, 0);
    } else
        play_off(s, note);
    /* the last key up: a voice still gated ends too - one a key started under the patch before a patch change
       (poly -> mono or arp, unison ...), which the new patch's key-up does not reach; the pedal and LATCH keep theirs */
    if (s->norder == 0 && !s->sustain && !(ch(s, P_ARP_ON) && ch(s, P_ARP_LATCH)))
        for (int i = 0; i < s->nvoice; i++)
            if (s->vo[i].on && s->vo[i].gate) { s->vo[i].gate = 0; env_release(&s->vo[i]); }
}

void sn_pressure(sn_t *s, float v) { s->press = clampf(v, 0, 1); }
void sn_poly_pressure(sn_t *s, int note, float v)
{
    if (note < 0 || note > 127) return;
    s->poly_press[note] = clampf(v, 0, 1);
    for (int i = 0; i < s->nvoice; i++) if (s->vo[i].on && s->vo[i].note == note) s->vo[i].pressure = s->poly_press[note];
}
void sn_bend(sn_t *s, float v) { s->bend = clampf(v, -1, 1); }
void sn_modwheel(sn_t *s, float v) { s->wheel = clampf(v, 0, 1); }
void sn_brightness(sn_t *s, float v) { s->bright = clampf(v, 0, 1); }

void sn_sustain(sn_t *s, int on)
{
    s->sustain = on;
    if (on) return;
    if (ch(s, P_ARP_ON)) {
        for (int n = 0; n < 128; n++) if (s->sustained[n]) { s->sustained[n] = 0; if (!s->held[n]) arp_key(s, n, 0); }
        return;
    }
    for (int i = 0; i < s->nvoice; i++)
        if (s->vo[i].on && s->vo[i].gate && s->vo[i].held) { s->vo[i].held = 0; s->vo[i].gate = 0; env_release(&s->vo[i]); }
}

void sn_all_off(sn_t *s)
{
    memset(s->kcount, 0, sizeof s->kcount);
    for (int i = 0; i < SN_MAXVOICE; i++) { voice_t *v = &s->vo[i]; if (v->on) { v->gate = 0; v->held = 0; env_release(v); } }
    memset(s->held, 0, sizeof s->held); s->norder = 0;
    memset(s->sustained, 0, sizeof s->sustained);
    s->arp_n = 0; s->arp_nplaying = 0; s->arp_latched = 0; s->sustain = 0;
}

/* --------------------------------------------------------------------------------- the render --- */
void sn_render(sn_t *s, float *l, float *r, int n)
{
    s->keyclock += (unsigned)n;
    float l2[CHUNK * 2], r2[CHUNK * 2];
    int pos = 0;
    const float isr = 1.0f / s->sr;
    while (pos < n) {
        int m = n - pos < CHUNK ? n - pos : CHUNK, m2 = m * 2;
        sm_run(s, m);
        /* the controllers, smoothed */
        float sc = 1.0f - expf(-(float)m * isr / 0.012f);
        s->wheel_s += (s->wheel - s->wheel_s) * sc;
        s->press_s += (s->press - s->press_s) * sc;
        for (int k = 0; k < SN_NLFO; k++) {
            int sy = ch(s, P_LFO(k, LP_SYNC));
            double hz;
            if (sy > 0) hz = (s->bpm / 60.0) / SN_SYNC_BEATS[sy];
            else {
                float sp = u(s, P_LFO(k, LP_SPEED));
                int rg = ch(s, P_LFO(k, LP_RANGE));
                hz = rg == LR_SLOW ? 0.008 * pow(256.0, sp) : rg == LR_FAST ? 0.5 * pow(4096.0, sp) : 0.05 * pow(1024.0, sp);
                if (nova(s)) hz = nova_lfo_hz(sp, rg);
            }
            s->free_ph[k] += hz * (double)m * isr;
            s->free_ph[k] -= floor(s->free_ph[k]);
        }
        arp_run(s, m);
        memset(l2, 0, sizeof(float) * (size_t)m2); memset(r2, 0, sizeof(float) * (size_t)m2);
        for (int i = 0; i < s->nvoice; i++) {
            voice_t *v = &s->vo[i];
            if (!v->on) continue;
            voice_control(s, v, m2);
            voice_render(s, v, l2, r2, m2);
        }
        /* down to the host's rate: the half-band */
        for (int k = 0; k < m; k++) {
            for (int j = 0; j < 2; j++) {
                s->hbl[s->hbw] = s->hbl[s->hbw + HB_TAPS] = l2[2 * k + j];
                s->hbr[s->hbw] = s->hbr[s->hbw + HB_TAPS] = r2[2 * k + j];
                if (++s->hbw >= HB_TAPS) s->hbw = 0;
            }
            float al = 0, ar = 0;
            const float *bl = s->hbl + s->hbw, *br = s->hbr + s->hbw;
            for (int t = 0; t < HB_TAPS; t++) { al += bl[t] * s->hb[t]; ar += br[t] * s->hb[t]; }
            l[pos + k] = al; r[pos + k] = ar;
        }
        pos += m;
    }
    /* the effects, the program's level, the volume */
    sn_fx_run(&s->fx, s->v, (float)s->bpm, s->wheel_s, l, r, n);
    /* PROGRAM LEVEL: 100 is unity, a step 0.5 dB */
    int lvi = sn_u127(u(s, P_LEVEL));
    float g = lvi == 0 ? 0.0f : powf(10.0f, (float)(lvi - 100) * 0.025f);
    float vol = u(s, P_VOLUME) / (100.0f / 127.0f);
    vol = vol * vol;
    float peak = 0.0f;
    for (int i = 0; i < n; i++) {
        float a = l[i] * g, b = r[i] * g;
        float pk = fabsf(a) > fabsf(b) ? fabsf(a) : fabsf(b);
        if (pk > peak) peak = pk;
        l[i] = a * vol; r[i] = b * vol;
    }
    float fall = expf(-(float)n * isr / 0.3f);
    s->out_level = peak > s->out_level * fall ? peak : s->out_level * fall;
    if (peak > 1.0f) s->overload_t = 0.4f;
    s->overload_t -= (float)n * isr; s->steal_t -= (float)n * isr;
}

/* ---------------------------------------------------------------------------------- for the panel --- */
void sn_solo(sn_t *s, int src) { s->solo = src < 0 || src > 5 ? -1 : src; }
int sn_active(const sn_t *s) { int k = 0; for (int i = 0; i < s->nvoice; i++) k += s->vo[i].on; return k; }
float sn_level(const sn_t *s) { return s->out_level; }
int sn_overload(const sn_t *s) { return s->overload_t > 0.0f; }
int sn_poly_limit(const sn_t *s) { return s->steal_t > 0.0f; }
int sn_arp_step(const sn_t *s) { return ch(s, P_ARP_ON) && s->arp_n > 0 ? s->arp_shown : -1; }
float sn_lfo_now(const sn_t *s, int l)
{
    int newest = -1;
    for (int i = 0; i < s->nvoice; i++) if (s->vo[i].on && (newest < 0 || s->vo[i].age > s->vo[newest].age)) newest = i;
    if (newest < 0) {
        float ph = (float)s->free_ph[l & 1];
        return ph < 0.25f ? 4.0f * ph : ph < 0.75f ? 2.0f - 4.0f * ph : 4.0f * ph - 4.0f;
    }
    return s->vo[newest].l[l & 1].out;
}

/* the same note again before its end (a DAW's next chord sharing a note, its note-on before the old note-off): the key
   counts twice, and the old note-off does not cut the new note (in the arpeggio or a voice) */
void sn_note_on(sn_t *s, int note, float vel)
{
    if (vel <= 0.0f) { sn_note_off(s, note); return; }
    if (note < 0 || note > 127) { sn_note_on_k(s, note, vel); return; }
    int k_ = (note);
    if (s->kcount[k_] > 0) s->kagain[k_] = s->keyclock;
    if (s->kcount[k_] < 255) s->kcount[k_]++;
    sn_note_on_k(s, note, vel);
}
void sn_note_off(sn_t *s, int note)
{
    if (note < 0 || note > 127) { sn_note_off_k(s, note); return; }
    int k_ = (note);
    if (s->kcount[k_] > 1 && s->keyclock - s->kagain[k_] < 1024u) { s->kcount[k_]--; return; }
    s->kcount[k_] = 0;
    sn_note_off_k(s, note);
}

/* ------------------------------------------------------------------------------------ MPE --- */
void sn_mpe(sn_t *u, int on) { u->mpe = on ? 1 : 0; }
void sn_note_on_ch(sn_t *u, int note, float vel, int ch)
{
    u->note_ch = ch >= 0 && ch <= 16 ? ch : 0;
    sn_note_on(u, note, vel);
    u->note_ch = 0;                      /* (what the arp starts later is nobody's channel) */
}
void sn_bend_ch(sn_t *u, float x, int ch)
{
    if (!u->mpe || ch < 2 || ch > 16) { sn_bend(u, x); return; }
    u->ch_bend[ch] = x < -1 ? -1 : x > 1 ? 1 : x;
    for (int k = 0; k < SN_MAXVOICE; k++) if (u->vo[k].ch == ch) u->vo[k].mbend = u->ch_bend[ch];
}
void sn_pressure_ch(sn_t *u, float x, int ch)
{
    if (!u->mpe || ch < 2 || ch > 16) { sn_pressure(u, x); return; }
    u->ch_press[ch] = x < 0 ? 0 : x > 1 ? 1 : x;
    for (int k = 0; k < SN_MAXVOICE; k++) if (u->vo[k].ch == ch) u->vo[k].mpress = u->ch_press[ch];
}
void sn_slide(sn_t *u, int ch, float x)
{
    if (!u->mpe || ch < 2 || ch > 16) return;
    u->ch_slide[ch] = (x < 0 ? 0 : x > 1 ? 1 : x) - 0.5f;
    for (int k = 0; k < SN_MAXVOICE; k++) if (u->vo[k].ch == ch) u->vo[k].mslide = u->ch_slide[ch];
}
