/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 swtdr34mz (SUPERLOVA) */
#include "fx.h"
#include "sn.h"
#include <math.h>
#include <stdlib.h>
#include <string.h>
#include "../common/swtd_delay.h"

#define TWO_PI 6.28318530718f
#define COMB_S 0.06f
#define CHO_S 0.06f
#define DLY_S 2.2f
#define PRE_S 0.1f
#define ER_S 0.2f
#define SIZE_TOP 1.6f

static const int AP_LEN[4] = { 142, 107, 379, 277 };
static const float AP_G[4] = { 0.7f, 0.7f, 0.62f, 0.62f };
static const float DL_MS[8] = { 29.7f, 37.1f, 41.9f, 47.3f, 53.1f, 59.9f, 67.3f, 73.7f };
static const float MOD_HZ[8] = { 0.31f, 0.47f, 0.23f, 0.61f, 0.37f, 0.53f, 0.29f, 0.43f };
static const float ER_MS[6] = { 7.1f, 11.3f, 17.9f, 23.3f, 31.7f, 43.1f };
static const float ER_G[6] = { 0.85f, -0.7f, 0.62f, -0.5f, 0.42f, -0.33f };
/* the rooms: size, decay (s, at DECAY 64), pre-delay (ms), damping, early reflections' weight */
static const float RV_SIZE[NRT] = { 0.3f, 0.45f, 0.65f, 0.9f, 1.15f, 1.45f, 0.85f, 1.0f };
static const float RV_DEC[NRT] = { 0.35f, 0.7f, 1.2f, 2.0f, 3.4f, 5.0f, 2.5f, 1.6f };
static const float RV_PRE[NRT] = { 1.0f, 4.0f, 9.0f, 14.0f, 22.0f, 32.0f, 4.0f, 10.0f };
static const float RV_DAMP[NRT] = { 0.55f, 0.4f, 0.35f, 0.3f, 0.25f, 0.2f, 0.3f, 0.3f };

static inline float clampf(float x, float a, float b) { return x < a ? a : x > b ? b : x; }
static inline float U(const float *pv, int p) { return pv[p]; }
static inline float B(const float *pv, int p) { return sn_bip(pv[p]); }
static inline int C(const float *pv, int p) { return (int)lrintf(pv[p]); }

int sn_fx_init(sn_fx_t *f, float sr)
{
    memset(f, 0, sizeof *f);
    f->sr = sr;
    float k = sr / 44100.0f;
    f->combn = (int)(COMB_S * sr) + 8;
    f->chon = (int)(CHO_S * sr) + 8;
    f->dlyn = (int)(DLY_S * sr) + 8;
    f->pren = (int)(PRE_S * sr) + 8;
    f->ern = (int)(ER_S * sr) + 8;
    int ok = 1;
    for (int c = 0; c < 2; c++) {
        f->comb[c] = calloc((size_t)f->combn, sizeof(float));
        f->cho[c] = calloc((size_t)f->chon, sizeof(float));
        f->dly[c] = calloc((size_t)f->dlyn, sizeof(float));
        ok = ok && f->comb[c] && f->cho[c] && f->dly[c];
    }
    f->pre = calloc((size_t)f->pren, sizeof(float));
    f->er = calloc((size_t)f->ern, sizeof(float));
    ok = ok && f->pre && f->er;
    for (int i = 0; i < 4; i++) {
        f->apn[i] = (int)(AP_LEN[i] * k) + 1;
        f->ap[i] = calloc((size_t)f->apn[i], sizeof(float));
        ok = ok && f->ap[i];
    }
    for (int i = 0; i < 8; i++) {
        f->dln[i] = (int)(DL_MS[i] * 0.001f * sr * SIZE_TOP) + 64;
        f->dl[i] = calloc((size_t)f->dln[i], sizeof(float));
        ok = ok && f->dl[i];
        f->mod_ph[i] = (float)i * 0.71f;
    }
    f->eq_bass = f->eq_treble = 1e9f;
    if (!ok) { sn_fx_free(f); return 0; }
    return 1;
}

void sn_fx_free(sn_fx_t *f)
{
    for (int c = 0; c < 2; c++) { free(f->comb[c]); free(f->cho[c]); free(f->dly[c]); }
    free(f->pre); free(f->er);
    for (int i = 0; i < 4; i++) free(f->ap[i]);
    for (int i = 0; i < 8; i++) free(f->dl[i]);
    memset(f, 0, sizeof *f);
}

void sn_fx_clear(sn_fx_t *f)
{
    for (int c = 0; c < 2; c++) {
        if (f->comb[c]) memset(f->comb[c], 0, sizeof(float) * (size_t)f->combn);
        if (f->cho[c]) memset(f->cho[c], 0, sizeof(float) * (size_t)f->chon);
        if (f->dly[c]) memset(f->dly[c], 0, sizeof(float) * (size_t)f->dlyn);
        f->cho_fb[c] = f->cho_lp[c] = f->dly_lp[c] = 0; f->rot_xl[c] = 0;
        for (int k = 0; k < 2; k++) f->eq[c][k].z1 = f->eq[c][k].z2 = 0;
        memset(f->ap_z[c], 0, sizeof f->ap_z[c]);
    }
    if (f->pre) memset(f->pre, 0, sizeof(float) * (size_t)f->pren);
    if (f->er) memset(f->er, 0, sizeof(float) * (size_t)f->ern);
    for (int i = 0; i < 4; i++) if (f->ap[i]) memset(f->ap[i], 0, sizeof(float) * (size_t)f->apn[i]);
    for (int i = 0; i < 8; i++) { if (f->dl[i]) memset(f->dl[i], 0, sizeof(float) * (size_t)f->dln[i]); f->dl_lp[i] = 0; }
    f->in_lp = 0; f->gate_env = 0;
}

static inline float rd(const float *b, int n, int w, float delay)
{
    float p = (float)w - delay;
    while (p < 0) p += (float)n;
    int i0 = (int)p; float fr = p - (float)i0;
    if (i0 >= n) i0 -= n;
    int i1 = i0 + 1 >= n ? 0 : i0 + 1;
    return b[i0] + (b[i1] - b[i0]) * fr;
}

static void shelf(sn_bq_t *q, float sr, float f0, float db, int high)
{
    /* RBJ's shelves, S = 1 */
    float A = powf(10.0f, db / 40.0f), w0 = TWO_PI * f0 / sr, cs = cosf(w0), sn = sinf(w0);
    float al = sn / 2.0f * sqrtf(2.0f), sa = 2.0f * sqrtf(A) * al;
    float b0, b1, b2, a0, a1, a2;
    if (!high) {
        b0 = A * ((A + 1) - (A - 1) * cs + sa); b1 = 2 * A * ((A - 1) - (A + 1) * cs); b2 = A * ((A + 1) - (A - 1) * cs - sa);
        a0 = (A + 1) + (A - 1) * cs + sa; a1 = -2 * ((A - 1) + (A + 1) * cs); a2 = (A + 1) + (A - 1) * cs - sa;
    } else {
        b0 = A * ((A + 1) + (A - 1) * cs + sa); b1 = -2 * A * ((A - 1) + (A + 1) * cs); b2 = A * ((A + 1) + (A - 1) * cs - sa);
        a0 = (A + 1) - (A - 1) * cs + sa; a1 = 2 * ((A - 1) - (A + 1) * cs); a2 = (A + 1) - (A - 1) * cs - sa;
    }
    q->b0 = b0 / a0; q->b1 = b1 / a0; q->b2 = b2 / a0; q->a1 = a1 / a0; q->a2 = a2 / a0;
}
static inline float bq(sn_bq_t *q, float x)
{
    float y = q->b0 * x + q->z1;
    q->z1 = q->b1 * x - q->a1 * y + q->z2;
    q->z2 = q->b2 * x - q->a2 * y;
    return y;
}

static inline float tanh_s(float x) { if (x > 4) return 1; if (x < -4) return -1; float x2 = x * x; return x * (27 + x2) / (27 + 9 * x2); }

static inline float lfo_shape(float ph, float shape)
{
    /* -1: a triangle, 0: a sine, +1: nearly square */
    float s = sinf(TWO_PI * ph);
    float t = ph < 0.25f ? 4 * ph : ph < 0.75f ? 2 - 4 * ph : 4 * ph - 4;
    if (shape < 0) return s + (t - s) * -shape;
    return tanh_s(s * (1.0f + 6.0f * shape)) / tanh_s(1.0f + 6.0f * shape);
}

void sn_fx_run(sn_fx_t *f, const float *pv, float bpm, float wheel, float *l, float *r, int n)
{
    const float sr = f->sr, isr = 1.0f / sr;
    const float smooth = 1.0f - expf(-isr / 0.02f);
    const int nv = pv[P_RESPONSE] > 0.5f;       /* the SUPERNOVA II response (sn.c) */
    if (bpm < 1.0f) bpm = 120.0f;
    const float dry = U(pv, P_DRY);
    float dl[256], dr[256];                     /* the direct sound, to take some of it away again after the effects */
    if (dry < 0.999f && n > 256) {
        for (int i = 0; i < n; i += 256) sn_fx_run(f, pv, bpm, wheel, l + i, r + i, n - i < 256 ? n - i : 256);
        return;
    }

    /* ----------------------------------------------------------- DISTORTION --- */
    float dist = U(pv, P_DIST);
    if (dist > 0.0f || f->dist_s > 0.0005f) {
        float dout = U(pv, P_DIST_OUT) / (100.0f / 127.0f), comp = exp2f(B(pv, P_DIST_COMP) * 2.0f);
        for (int i = 0; i < n; i++) {
            f->dist_s += (dist - f->dist_s) * smooth;
            float g = 1.0f + 70.0f * f->dist_s * f->dist_s, wet = clampf(f->dist_s * 10.0f, 0.0f, 1.0f);
            float norm = dout * comp / (1.0f + 0.06f * g);
            if (nv) { g = 1.0f + 5.0f * f->dist_s * f->dist_s * f->dist_s; norm = dout * comp / 0.9f; }
            float a = tanh_s(l[i] * g) * norm, b = tanh_s(r[i] * g) * norm;
            l[i] += (a * 1.4f - l[i]) * wet; r[i] += (b * 1.4f - r[i]) * wet;
        }
    }
    /* ------------------------------------------------------------------ EQ --- */
    float eb = B(pv, P_EQ_BASS) * (nv ? 4.5f : 15.0f), et = B(pv, P_EQ_TREBLE) * 15.0f;
    if (eb != f->eq_bass || et != f->eq_treble) {
        for (int c = 0; c < 2; c++) { shelf(&f->eq[c][0], sr, nv ? 500.0f : 180.0f, eb, 0); shelf(&f->eq[c][1], sr, 5000.0f, et, 1); }
        f->eq_bass = eb; f->eq_treble = et;
    }
    if (eb != 0.0f || et != 0.0f)
        for (int i = 0; i < n; i++) {
            if (eb != 0.0f) { l[i] = bq(&f->eq[0][0], l[i]); r[i] = bq(&f->eq[1][0], r[i]); }
            if (et != 0.0f) { l[i] = bq(&f->eq[0][1], l[i]); r[i] = bq(&f->eq[1][1], r[i]); }
        }
    /* --------------------------------------------------------- COMB FILTER --- */
    {
        float g = B(pv, P_COMB) + B(pv, P_COMB_BOOST_WH) * wheel;
        g = clampf(g, -1.0f, 1.0f) * 0.96f;
        if (g != 0.0f || fabsf(f->comb_s) > 0.0005f) {
            float oct = U(pv, P_COMB_FREQ) * 9.0f + B(pv, P_COMB_FREQ_WH) * wheel * 4.0f;
            float hz = 0.03f * powf(400.0f, U(pv, P_COMB_SPEED)), depth = U(pv, P_COMB_DEPTH) * 2.0f;
            float spread = B(pv, P_COMB_SPREAD) * 1.5f;
            for (int i = 0; i < n; i++) {
                f->comb_s += (g - f->comb_s) * smooth;
                f->comb_ph += hz * isr; if (f->comb_ph >= 1.0f) f->comb_ph -= 1.0f;
                float m = sinf(TWO_PI * f->comb_ph) * depth;
                float fl = 30.0f * exp2f(oct + m), fr = fl * exp2f(spread);
                float dl_ = clampf(sr / fl, 2.0f, (float)f->combn - 4), dr_ = clampf(sr / fr, 2.0f, (float)f->combn - 4);
                float yl = l[i] + f->comb_s * rd(f->comb[0], f->combn, f->combw, dl_);
                float yr = r[i] + f->comb_s * rd(f->comb[1], f->combn, f->combw, dr_);
                f->comb[0][f->combw] = yl; f->comb[1][f->combw] = yr;
                if (++f->combw >= f->combn) f->combw = 0;
                float k = 1.0f - 0.55f * fabsf(f->comb_s);
                l[i] = yl * k; r[i] = yr * k;
            }
        }
    }
    /* ------------------------------------------------------- CHORUS family --- */
    if (dry < 0.999f) { memcpy(dl, l, sizeof(float) * (size_t)n); memcpy(dr, r, sizeof(float) * (size_t)n); }
    {
        float mix = U(pv, P_CHO);
        if (mix > 0.0f || f->cho_mix > 0.0005f) {
            int type = C(pv, P_CHO_TYPE);
            float hz = 0.03f * powf(500.0f, U(pv, P_CHO_SPEED));
            float depth = U(pv, P_CHO_DEPTH), fb = B(pv, P_CHO_FB) * 0.93f, shape = B(pv, P_CHO_SHAPE);
            /* several taps together give back more than one: the loop stays under 1 (it ran away from about +50) */
            const float fbm = type == CT_QUAD ? 0.93f / 1.2f : type == CT_ENSEMBLE ? 0.93f / 1.35f : 0.93f;
            fb = clampf(fb, -fbm, fbm);
            float width = U(pv, P_CHO_WIDTH);
            float base_ms = 0.3f + 24.0f * U(pv, P_CHO_DELAY) * U(pv, P_CHO_DELAY);
            float base = base_ms * 0.001f * sr;
            float dep = fminf(base * 0.9f, 0.008f * sr) * depth;
            if (nv) {                               /* (its delay knob does next to nothing, the depth is the sweep: 10 ms) */
                float sp = U(pv, P_CHO_SPEED) * 127.0f;
                hz = 3.6e-4f * sp * (sp + 43.0f); base = 0.002f * sr; dep = 0.01f * sr * depth;
            }
            /* the rotary: slow / fast (the wheel switches when asked), the rotors' inertia */
            float slow = 0.3f + 3.0f * U(pv, P_CHO_SPEED), fast = 2.0f + 8.0f * U(pv, P_CHO_SPEED2);
            int fastOn = C(pv, P_CHO_WHEEL) == 1 && wheel > 0.5f;
            float want = fastOn ? fast : slow;
            float inert = 1.0f - expf(-isr / (0.15f + 4.0f * U(pv, P_CHO_INERTIA)));
            const float lpc = expf(-TWO_PI * 800.0f * isr);
            for (int i = 0; i < n; i++) {
                f->cho_mix += (mix - f->cho_mix) * smooth;
                float xl = l[i], xr = r[i], wl, wr;
                if (type == CT_PHASER) {
                    f->cho_ph += hz * isr; if (f->cho_ph >= 1.0f) f->cho_ph -= 1.0f;
                    float ml = lfo_shape(f->cho_ph, shape), mr = lfo_shape(fmodf(f->cho_ph + 0.5f * width, 1.0f), shape);
                    float ol[2];
                    for (int c = 0; c < 2; c++) {
                        float m = c ? mr : ml;
                        float fc = 120.0f * exp2f(1.5f + 3.0f * U(pv, P_CHO_DELAY) + m * depth * 2.5f);
                        float t = tanf(3.14159265f * clampf(fc, 20.0f, 0.45f * sr) * isr), a = (t - 1.0f) / (t + 1.0f);
                        float x = (c ? xr : xl) + f->cho_fb[c] * fb;
                        for (int s = 0; s < 6; s++) { float y = a * x + f->ap_z[c][s]; f->ap_z[c][s] = x - a * y; x = y; }
                        f->cho_fb[c] = x; ol[c] = x;
                    }
                    wl = ol[0]; wr = ol[1];
                } else if (type == CT_ROTARY) {
                    f->rot_hs += (want - f->rot_hs) * inert;
                    f->rot_ds += (want * 0.85f - f->rot_ds) * inert * 0.6f;
                    f->rot_horn += f->rot_hs * isr; if (f->rot_horn >= 1.0f) f->rot_horn -= 1.0f;
                    f->rot_drum += f->rot_ds * isr; if (f->rot_drum >= 1.0f) f->rot_drum -= 1.0f;
                    float mono = 0.5f * (xl + xr);
                    f->rot_xl[0] = mono + (f->rot_xl[0] - mono) * lpc;
                    float lo = f->rot_xl[0], hi = mono - lo;
                    f->cho[0][f->chow] = hi;
                    float hs = sinf(TWO_PI * f->rot_horn), hc = cosf(TWO_PI * f->rot_horn), ds = sinf(TWO_PI * f->rot_drum);
                    float d0 = 0.0012f * sr * (1.0f + 0.6f * depth * hs), d1 = 0.0012f * sr * (1.0f - 0.6f * depth * hs);
                    float hl = rd(f->cho[0], f->chon, f->chow, d0) * (1.0f + 0.45f * hc * (0.5f + width * 0.5f));
                    float hr = rd(f->cho[0], f->chon, f->chow, d1) * (1.0f - 0.45f * hc * (0.5f + width * 0.5f));
                    if (++f->chow >= f->chon) f->chow = 0;
                    wl = hl + lo * (1.0f + 0.2f * ds); wr = hr + lo * (1.0f - 0.2f * ds);
                    l[i] = xl + (wl * 1.1f - xl) * f->cho_mix; r[i] = xr + (wr * 1.1f - xr) * f->cho_mix;
                    continue;
                } else {
                    f->cho_ph += hz * isr; if (f->cho_ph >= 1.0f) f->cho_ph -= 1.0f;
                    f->cho[0][f->chow] = xl + f->cho_fb[0] * fb;
                    f->cho[1][f->chow] = xr + f->cho_fb[1] * fb;
                    if (type == CT_QUAD) {
                        float t[4];
                        for (int k = 0; k < 4; k++) {
                            float m = lfo_shape(fmodf(f->cho_ph + 0.25f * (float)k, 1.0f), shape);
                            t[k] = rd(f->cho[k & 1], f->chon, f->chow, base + 0.002f * sr + dep * (0.5f + 0.5f * m));
                        }
                        wl = 0.6f * (t[0] + t[2]); wr = 0.6f * (t[1] + t[3]);
                    } else if (type == CT_ENSEMBLE) {
                        f->cho_ph2 += 6.3f * isr * (0.5f + U(pv, P_CHO_SPEED)); if (f->cho_ph2 >= 1.0f) f->cho_ph2 -= 1.0f;
                        float tl = 0, tr = 0;
                        for (int k = 0; k < 3; k++) {
                            float o = (float)k / 3.0f;
                            float m = 0.75f * sinf(TWO_PI * (f->cho_ph + o)) + 0.25f * sinf(TWO_PI * (f->cho_ph2 + o));
                            float mr2 = 0.75f * sinf(TWO_PI * (f->cho_ph + o + 0.5f * width)) + 0.25f * sinf(TWO_PI * (f->cho_ph2 + o + 0.25f));
                            tl += rd(f->cho[0], f->chon, f->chow, 0.007f * sr + 0.0035f * sr * depth * (1.0f + m));
                            tr += rd(f->cho[1], f->chon, f->chow, 0.007f * sr + 0.0035f * sr * depth * (1.0f + mr2));
                        }
                        wl = tl * 0.45f; wr = tr * 0.45f;
                    } else {
                        float ml = lfo_shape(f->cho_ph, shape), mr = lfo_shape(fmodf(f->cho_ph + 0.5f * width, 1.0f), shape);
                        wl = rd(f->cho[0], f->chon, f->chow, base + dep * (0.5f + 0.5f * ml));
                        wr = rd(f->cho[1], f->chon, f->chow, base + dep * (0.5f + 0.5f * mr));
                    }
                    f->cho_fb[0] = wl; f->cho_fb[1] = wr;
                    if (++f->chow >= f->chon) f->chow = 0;
                }
                const float dk = nv ? 1.0f : 1.0f - 0.45f * f->cho_mix;      /* (the synth adds its chorus to the direct sound) */
                l[i] = xl * dk + wl * f->cho_mix * 0.9f;
                r[i] = xr * dk + wr * f->cho_mix * 0.9f;
            }
        }
    }
    /* --------------------------------------------------------------- DELAY --- */
    {
        float mix = clampf(U(pv, P_DLY) + B(pv, P_DLY_WHEEL) * wheel, 0.0f, 1.0f);
        if (mix > 0.0f || f->dly_mix > 0.0005f) {
            int sy = C(pv, P_DLY_SYNC);
            float T = sy > 0 && sy < SN_NSYNC ? SN_SYNC_BEATS[sy] * 60.0f / bpm : nv ? 0.0066f * (127.0f * U(pv, P_DLY_TIME)) : 0.005f * powf(300.0f, U(pv, P_DLY_TIME));
            int ra = C(pv, P_DLY_RATIO);
            ra = ra < 0 ? 0 : ra >= SN_NRATIO ? SN_NRATIO - 1 : ra;
            float tl = clampf(T * SN_RATIO_L[ra] * sr, 4.0f, (float)f->dlyn - 8), tr = clampf(T * SN_RATIO_R[ra] * sr, 4.0f, (float)f->dlyn - 8);
            if (f->dly_t[0] <= 0) { f->dly_t[0] = tl; f->dly_t[1] = tr; }
            float fb = U(pv, P_DLY_FB) * 0.96f, w = U(pv, P_DLY_WIDTH);
            float dc = expf(-TWO_PI * (18000.0f * powf(0.05f, U(pv, P_DLY_DAMP))) * isr);
            const float tc = 1.0f - expf(-isr / 0.08f);
            for (int i = 0; i < n; i++) {
                f->dly_mix += (mix - f->dly_mix) * smooth;
                const float ga = swtd_dl_move(&f->dly_t[0], &f->dly_dip[0], tl, tc, 1.0f, sr), gb = swtd_dl_move(&f->dly_t[1], &f->dly_dip[1], tr, tc, 1.0f, sr);   /* (a jump dips and is there: no chirp, no bent echo) */
                float in = 0.5f * (l[i] + r[i]);
                float a = ga * rd(f->dly[0], f->dlyn, f->dlyw, f->dly_t[0]), b = gb * rd(f->dly[1], f->dlyn, f->dlyw, f->dly_t[1]);
                f->dly_lp[0] = a + (f->dly_lp[0] - a) * dc; f->dly_lp[1] = b + (f->dly_lp[1] - b) * dc;
                f->dly[0][f->dlyw] = in + f->dly_lp[0] * fb;
                f->dly[1][f->dlyw] = in + f->dly_lp[1] * fb;
                if (++f->dlyw >= f->dlyn) f->dlyw = 0;
                float ol = f->dly_lp[0] * (0.5f + 0.5f * w) + f->dly_lp[1] * (0.5f - 0.5f * w);
                float orr = f->dly_lp[1] * (0.5f + 0.5f * w) + f->dly_lp[0] * (0.5f - 0.5f * w);
                l[i] += ol * f->dly_mix; r[i] += orr * f->dly_mix;
            }
        }
    }
    /* -------------------------------------------------------------- REVERB --- */
    {
        float mix = clampf(U(pv, P_REV) + B(pv, P_REV_WHEEL) * wheel, 0.0f, 1.0f);
        if (mix > 0.0f || f->rev_mix > 0.0005f) {
            int t = C(pv, P_REV_TYPE);
            t = t < 0 ? 0 : t >= NRT ? NRT - 1 : t;
            float size = RV_SIZE[t];
            float decay = RV_DEC[t] * exp2f((U(pv, P_REV_DECAY) - 0.5f) * 3.0f);
            if (nv) { static const float K[NRT] = { 1.0f, 1.35f, 1.7f, 2.5f, 0.87f, 0.8f, 1.0f, 0.4f }; decay *= K[t]; }
            float lens[8], gains[8];
            for (int i = 0; i < 8; i++) {
                lens[i] = DL_MS[i] * 0.001f * sr * size;
                gains[i] = powf(10.0f, -3.0f * lens[i] / (decay * sr));
                if (gains[i] > 0.9995f) gains[i] = 0.9995f;
            }
            float damp = expf(-TWO_PI * (14000.0f * powf(0.05f, clampf(RV_DAMP[t] * 0.5f + U(pv, P_REV_DAMP), 0.0f, 1.0f))) * isr);
            const float inc = expf(-TWO_PI * 10000.0f * isr);
            float pre = RV_PRE[t] * 0.001f * sr;
            float er = U(pv, P_REV_EARLY) * 1.2f;
            int gated = t == RT_GATED, rev = t == RT_REVERSE;
            /* the early reflections alternate left and right, the first (the loudest) on the left: each side scaled to
             * the same energy, so the room doesn't pull to the left (or to the right, reversed) */
            float eeL = 0.0f, eeR = 0.0f;
            for (int k = 0; k < 6; k++) {
                float g = rev ? ER_G[5 - k] * 0.9f : ER_G[k];
                if (k & 1) eeR += g * g; else eeL += g * g;
            }
            const float erGL = sqrtf(0.5f * (eeL + eeR) / eeL), erGR = sqrtf(0.5f * (eeL + eeR) / eeR);
            const float gat = 1.0f - expf(-isr / 0.005f), grel = 1.0f - expf(-isr / 0.02f);
            for (int i = 0; i < n; i++) {
                f->rev_mix += (mix - f->rev_mix) * smooth;
                float mono = 0.5f * (l[i] + r[i]);
                f->pre[f->prew] = mono;
                float p = rd(f->pre, f->pren, f->prew, pre + 1.0f);
                if (++f->prew >= f->pren) f->prew = 0;
                /* early reflections (REVERSE: rising instead of falling) */
                f->er[f->erw] = p;
                float el = 0, erl = 0;
                for (int k = 0; k < 6; k++) {
                    float g = rev ? ER_G[5 - k] * 0.9f : ER_G[k];
                    float d = ER_MS[k] * 0.001f * sr * size * (rev ? 3.0f : 1.0f);
                    float v = rd(f->er, f->ern, f->erw, clampf(d, 1.0f, (float)f->ern - 4));
                    if (k & 1) erl += v * g; else el += v * g;
                }
                if (++f->erw >= f->ern) f->erw = 0;
                f->in_lp = p + (f->in_lp - p) * inc;
                float d = f->in_lp;
                for (int k = 0; k < 4; k++) {
                    float *b = f->ap[k];
                    float z = b[f->apw[k]];
                    float v = d + AP_G[k] * z;
                    b[f->apw[k]] = v;
                    d = z - AP_G[k] * v;
                    if (++f->apw[k] >= f->apn[k]) f->apw[k] = 0;
                }
                float o[8];
                for (int k = 0; k < 8; k++) {
                    f->mod_ph[k] += MOD_HZ[k] * isr; if (f->mod_ph[k] >= 1.0f) f->mod_ph[k] -= 1.0f;
                    float len = lens[k] + 7.0f * sinf(TWO_PI * f->mod_ph[k]);
                    float v = rd(f->dl[k], f->dln[k], f->dlw[k], len);
                    f->dl_lp[k] = v + (f->dl_lp[k] - v) * damp;
                    o[k] = f->dl_lp[k] * gains[k];
                }
                for (int h = 1; h < 8; h <<= 1)
                    for (int a = 0; a < 8; a += h << 1)
                        for (int j = a; j < a + h; j++) { float x = o[j], y = o[j + h]; o[j] = x + y; o[j + h] = x - y; }
                for (int k = 0; k < 8; k++) {
                    float v = o[k] * 0.35355339f + d * ((k & 1) ? -0.5f : 0.5f);
                    f->dl[k][f->dlw[k]] = v;
                    if (++f->dlw[k] >= f->dln[k]) f->dlw[k] = 0;
                }
                float wl = f->dl_lp[0] + f->dl_lp[2] - f->dl_lp[4] + f->dl_lp[6];
                float wr = f->dl_lp[1] - f->dl_lp[3] + f->dl_lp[5] + f->dl_lp[7];
                if (gated) {
                    /* open while there is sound, shut hard after it */
                    float lvl = fabsf(mono);
                    if (lvl > 0.02f) f->rev_hold = 0.22f;
                    f->rev_hold -= isr;
                    float want = f->rev_hold > 0 ? 1.0f : 0.0f;
                    f->gate_env += (want - f->gate_env) * (want > f->gate_env ? gat : grel);
                    wl *= f->gate_env; wr *= f->gate_env;
                }
                float wet = f->rev_mix * (nv ? 1.1f : 0.55f);
                l[i] += (wl * 0.5f + el * er * erGL) * wet;
                r[i] += (wr * 0.5f + erl * er * erGR) * wet;
            }
        }
    }
    if (dry < 0.999f) for (int i = 0; i < n; i++) { l[i] -= (1.0f - dry) * dl[i]; r[i] -= (1.0f - dry) * dr[i]; }
    /* --------------------------------------------------------- PAN / TREMOLO --- */
    {
        float pos = B(pv, P_PAN);
        int type = C(pv, P_PAN_TYPE);
        if (pos != 0.0f || type != PT_OFF || fabsf(f->pan_s) > 0.0005f) {
            float hz = 0.05f * powf(256.0f, U(pv, P_PAN_SPEED)), depth = U(pv, P_PAN_DEPTH);
            for (int i = 0; i < n; i++) {
                float p = pos, g = 1.0f;
                if (type != PT_OFF) {
                    f->pan_ph += hz * isr; if (f->pan_ph >= 1.0f) f->pan_ph -= 1.0f;
                    float m = sinf(TWO_PI * f->pan_ph);
                    if (type == PT_AUTOPAN) p += m * depth;
                    else g = 1.0f - depth * 0.5f * (1.0f + m);
                }
                f->pan_s += (p - f->pan_s) * smooth;
                float q = clampf(f->pan_s, -1.0f, 1.0f);
                float gl = q > 0 ? sqrtf(1.0f - q) : 1.0f, gr = q < 0 ? sqrtf(1.0f + q) : 1.0f;
                l[i] *= gl * g; r[i] *= gr * g;
            }
        }
    }
}
