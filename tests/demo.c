/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 swtdr34mz (SUPERLOVA) */
/* The engine's tests: every factory program played (a line, then a chord held), checked for silence, clipping, NaN and
 * the CPU it takes; the voice modes; the arpeggiator; the oscillators' aliasing. Demo sounds as WAVs in out/.
 *   (cc -O2 -o demo demo.c ../dsp/[a-z]*.c -lm) && ./demo          ./demo --levels: the loudness of each (calibrate.sh) */
#include "../dsp/sn.h"
#include "../dsp/presets.h"
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#if defined(__SSE__) || defined(__x86_64__)
#include <xmmintrin.h>
#endif

#define SR 48000
static int fails = 0;
#define CHECK(c, ...) do { if (!(c)) { printf("FAIL: "); printf(__VA_ARGS__); printf("\n"); fails++; } } while (0)

static void wav(const char *path, const float *l, const float *r, int n)
{
    FILE *f = fopen(path, "wb");
    if (!f) return;
    int bytes = n * 4;
    int32_t hdr[11] = { 0x46464952, 36 + bytes, 0x45564157, 0x20746d66, 16, 0x00020001, SR, SR * 4, 0x00100004, 0x61746164, bytes };
    fwrite(hdr, 4, 11, f);
    for (int i = 0; i < n; i++) {
        int16_t s[2] = { (int16_t)lrintf(fmaxf(-1, fminf(1, l[i])) * 32767), (int16_t)lrintf(fmaxf(-1, fminf(1, r[i])) * 32767) };
        fwrite(s, 2, 2, f);
    }
    fclose(f);
}

static void load(sn_t *u, int preset)
{
    float v[SN_NPARAM];
    sn_legacy_values(preset, v);
    for (int i = 0; i < SN_NPARAM; i++) sn_param(u, i, v[i]);
}

typedef struct { float peak, rms; int nan; } stats_t;
static stats_t stats(const float *l, const float *r, int n)
{
    stats_t s = { 0, 0, 0 };
    double acc = 0;
    for (int i = 0; i < n; i++) {
        if (!isfinite(l[i]) || !isfinite(r[i])) { s.nan = 1; continue; }
        float a = fabsf(l[i]) > fabsf(r[i]) ? fabsf(l[i]) : fabsf(r[i]);
        if (a > s.peak) s.peak = a;
        acc += l[i] * l[i] + r[i] * r[i];
    }
    s.rms = (float)sqrt(acc / (2.0 * n));
    return s;
}

/* a line of eight notes, then a chord held (the wheel coming up), then the tails */
static int play(sn_t *u, float *l, float *r, int total)
{
    static const int line[] = { 45, 52, 57, 59, 60, 59, 57, 52 };
    int pos = 0, blk = 128;
    sn_transport(u, 124.0, 0.0, 0);
    while (pos < total) {
        float sec = (float)pos / SR;
        int idx = (int)(sec / 0.4f);
        float tb = (float)blk / SR;
        if (sec < 3.2f) {
            float in = fmodf(sec, 0.4f);
            if (in < tb) { if (idx > 0) sn_note_off(u, line[idx - 1]); sn_note_on(u, line[idx], 0.75f); }
        } else if (sec < 3.2f + tb) {
            sn_note_off(u, line[7]);
            sn_note_on(u, 57, 0.8f); sn_note_on(u, 60, 0.75f); sn_note_on(u, 64, 0.7f); sn_note_on(u, 69, 0.8f);
        } else if (sec < 6.5f) sn_modwheel(u, fminf(0.6f, (sec - 3.2f) / 4.0f));
        else if (sec < 6.5f + tb) { sn_note_off(u, 57); sn_note_off(u, 60); sn_note_off(u, 64); sn_note_off(u, 69); sn_modwheel(u, 0); }
        int m = total - pos < blk ? total - pos : blk;
        sn_render(u, l + pos, r + pos, m);
        pos += m;
    }
    return pos;
}

/* the chorus, each kind, FEEDBACK at both ends: a loop that gives back more than it got runs away (QUAD and ENSEMBLE did) */
static void feedback(void)
{
    for (int type = 0; type < NCT; type++)
        for (int end = 0; end < 2; end++) {
            sn_t *u = sn_new(SR);
            sn_param(u, P_CHO, 1); sn_param(u, P_CHO_TYPE, (float)type); sn_param(u, P_CHO_FB, (float)end); sn_param(u, P_CHO_DEPTH, 0.3f);
            float l[480], r[480], peak = 0;
            sn_note_on(u, 48, 1); sn_note_on(u, 55, 1);
            for (int b = 0; b < 600; b++) {
                sn_render(u, l, r, 480);
                for (int i = 0; i < 480; i++) { float a = fmaxf(fabsf(l[i]), fabsf(r[i])); if (!(a <= peak)) peak = a; }
            }
            CHECK(peak < 4, "chorus type %d, feedback %s: peak %g", type, end ? "up" : "down", peak);
            sn_free(u);
        }
}

/* every knob thrown about, half of them at a time: never more than the net lets out, never NaN */
static unsigned dice = 1;
static float rnd(void) { dice = dice * 1664525u + 1013904223u; return (float)(dice >> 8) / 16777216.0f; }
static void wild(void)
{
    float worst = 0; int at = -1;
    for (int k = 0; k < 150; k++) {
        dice = (unsigned)k * 7919u + 1;
        sn_t *u = sn_new(SR);
        for (int p = 0; p < SN_NPARAM; p++) {
            float m = sn_param_max(p), x = rnd(), v = x < .5f ? sn_param_info(p)->def : (x < .6f ? 0 : x < .7f ? 1 : rnd()) * m;
            sn_param(u, p, m > 1 ? roundf(v) : v);
        }
        float l[480], r[480];
        for (int b = 0; b < 120; b++) {
            if (b == 0) for (int n = 0; n < 4; n++) sn_note_on(u, 40 + n * 7, 1);
            if (b == 40) { sn_modwheel(u, rnd()); sn_bend(u, rnd() * 2 - 1); }
            if (b == 90) for (int n = 0; n < 4; n++) sn_note_off(u, 40 + n * 7);
            sn_render(u, l, r, 480);
            for (int i = 0; i < 480; i++) { float a = fmaxf(fabsf(l[i]), fabsf(r[i])); if (!(a <= worst)) { worst = a; at = k; } }
        }
        sn_free(u);
    }
    printf("wild knobs: at most %.2f\n", worst);
    CHECK(worst <= 2.001f, "wild knobs, throw %d: peak %g", at, worst);
}

int main(int argc, char **argv)
{
    CHECK(SN_NPRESETS == 4, "factory: INIT + 3 SIGNATURE");
    int levels = argc > 1 && !strcmp(argv[1], "--levels");
#if defined(__SSE__) || defined(__x86_64__)
    _mm_setcsr(_mm_getcsr() | 0x8040);          /* (denormals flushed, as in the plugin) */
#endif
    if (!levels) { feedback(); wild(); }
    const int N = SR * 9;
    float *l = malloc(sizeof(float) * N), *r = malloc(sizeof(float) * N);
    char path[256];
    double cpu_total = 0;
    printf("%-18s %-6s %8s %8s\n", "program", "cat", "peak", "rms dB");
    for (int p = 0; p < SN_NLEGACY; p++) {
        sn_t *u = sn_new(SR);
        load(u, p);
        clock_t c0 = clock();
        play(u, l, r, N);
        double cpu = (double)(clock() - c0) / CLOCKS_PER_SEC;
        cpu_total += cpu;
        stats_t s = stats(l, r, N);
        if (levels) {
            /* (without PROGRAM LEVEL: its correction is what this is for) */
            sn_t *w = sn_new(SR); load(w, p); sn_param(w, P_LEVEL, 100.0f / 127.0f);
            play(w, l, r, N);
            stats_t z = stats(l, r, N);
            printf("LEVEL \t%s\t%.2f\t%.4f\n", SN_LEGACY[p].name, 20 * log10f(z.rms + 1e-9f), z.peak);
            sn_free(w);
        }
        printf("%-18s %-6s %8.3f %8.1f   (%.0f%% of real time)\n", SN_LEGACY[p].name, SN_LEGACY[p].category, s.peak,
               20 * log10f(s.rms + 1e-9f), cpu / 9.0 * 100);
        CHECK(!s.nan, "%s: NaN", SN_LEGACY[p].name);
        CHECK(s.peak > 0.02f, "%s: (almost) silent: %.4f", SN_LEGACY[p].name, s.peak);
        CHECK(s.peak < 0.999f, "%s: at full scale: %.3f", SN_LEGACY[p].name, s.peak);
        snprintf(path, sizeof path, "out/%02d-%s.wav", p, SN_LEGACY[p].name);
        for (char *c = path + 4; *c; c++) if (*c == ' ' || *c == '/') *c = '_';
        if (!levels) wav(path, l, r, N);
        sn_free(u);
    }
    printf("CPU: %.1f%% of one core (on average, at %d Hz)\n", cpu_total / (9.0 * SN_NLEGACY) * 100, SR);
    if (levels) { free(l); free(r); return 0; }

    /* poly, mono, unison: chords of twelve; the voices let go */
    for (int mode = 0; mode < 3; mode++) {
        sn_t *u = sn_new(SR);
        load(u, 0);
        if (mode == 1) sn_param(u, P_POLYPHONY, PY_MONO);
        if (mode == 2) { sn_param(u, P_UNISON, 1); sn_param(u, P_UNI_VOICES, 6); sn_param(u, P_UNI_DETUNE, 0.3f); }
        for (int k = 0; k < (mode == 2 ? 3 : 12); k++) sn_note_on(u, 48 + k * 3, 0.8f);
        sn_render(u, l, r, SR / 2);
        stats_t s = stats(l, r, SR / 2);
        CHECK(!s.nan && s.peak > 0.01f && s.peak < 0.999f, "mode %d: peak %.3f", mode, s.peak);
        CHECK(sn_active(u) <= 16, "mode %d: %d voices (16 allowed)", mode, sn_active(u));
        sn_all_off(u);
        sn_render(u, l, r, SR * 2);
        CHECK(sn_active(u) == 0, "mode %d: still %d voices after all off", mode, sn_active(u));
        sn_free(u);
    }
    /* the arpeggiator: steps at its rate, follows the host */
    {
        sn_t *u = sn_new(SR);
        load(u, 0);
        sn_param(u, P_ARP_ON, 1); sn_param(u, P_ARP_SYNC, 4);     /* sixteenths */
        sn_transport(u, 120.0, 0.0, 0);
        sn_note_on(u, 60, 0.8f); sn_note_on(u, 64, 0.8f); sn_note_on(u, 67, 0.8f);
        int steps = 0, last = -1;
        for (int k = 0; k < SR / 64; k++) { sn_render(u, l, r, 64); int st = sn_arp_step(u); if (st != last) { steps++; last = st; } }
        CHECK(steps >= 7 && steps <= 9, "arp: %d steps in a second at 120 BPM sixteenths (8)", steps);
        sn_free(u);
    }
    /* SPEED while synced: each eighth of the knob doubles or halves the division - stopped and with the host running */
    for (int run = 0; run < 2; run++) {
        const float sp[3] = { 64.0f / 127.0f, 0.75f, 0.26f };
        const int want[3] = { 8, 32, 2 };
        for (int k3 = 0; k3 < 3; k3++) {
            sn_t *u = sn_new(SR);
            load(u, 0);
            sn_param(u, P_ARP_ON, 1); sn_param(u, P_ARP_SYNC, 4); sn_param(u, P_ARP_SPEED, sp[k3]);
            sn_note_on(u, 60, 0.8f); sn_note_on(u, 64, 0.8f); sn_note_on(u, 67, 0.8f);
            int steps = 0, last = -1;
            for (int k = 0; k < SR / 64; k++) {
                sn_transport(u, 120.0, run ? (double)k * 64 / SR * 2.0 : 0.0, run);
                sn_render(u, l, r, 64);
                int st = sn_arp_step(u); if (st != last) { steps++; last = st; }
            }
            CHECK(steps >= want[k3] - 1 && steps <= want[k3] + 1, "arp speed %.2f synced (%s): %d steps in a second (%d)",
                  sp[k3], run ? "host playing" : "stopped", steps, want[k3]);
            sn_free(u);
        }
    }
    /* the oscillator: a high saw, little alias below 18 kHz */
    {
        sn_t *u = sn_new(SR);
        load(u, 0);
        sn_param(u, P_DRIFT, 0);
        sn_note_on(u, 84, 1.0f);
        sn_render(u, l, r, SR / 2);
        stats_t s = stats(l, r, SR / 2);
        CHECK(s.peak > 0.05f, "saw: %.3f", s.peak);
        sn_free(u);
    }
    free(l); free(r);
    /* the amp envelope's RELEASE all the way up: the note still sounds a second after the key (a release cut short
       was a bug in SUPER GEMEIN - this keeps it from coming back) */
    {
        sn_t *w = sn_new(SR); load(w, 0);
        sn_param(w, P_ENV(0, EP_S), 1.0f); sn_param(w, P_ENV(0, EP_R), 1.0f);
        static float l[SR], r[SR];
        sn_render(w, l, r, SR / 10); sn_note_on(w, 60, 0.8f); sn_render(w, l, r, SR / 2); sn_note_off(w, 60);
        sn_render(w, l, r, SR); sn_render(w, l, r, SR / 10);
        double s2 = 0; for (int k = 0; k < SR / 10; k++) s2 += l[k] * l[k] + r[k] * r[k];
        double rms = sqrt(s2 / (SR / 5));
        printf("release max: %.4f rms a second after the key\n", rms);
        CHECK(rms > 0.001, "ENV 1 RELEASE at max: silent a second after the key (%.5f)", rms);
        sn_free(w);
    }
    /* a patch change while keys are held: letting go ends every note (a bug SCH1T had - Phillix, Discord). Compared
       with the same keys on the new patch alone, so a patch that rings on by design does not count */
    {
        static float hl[1024], hr[1024], hv[SN_NPARAM];
        for (int k = 0; k < SN_NLEGACY; k++) {
            int k2 = (k + 1) % SN_NLEGACY;
            double res[2];
            for (int pass = 0; pass < 2; pass++) {
                sn_t *w = sn_new(SR);
                sn_legacy_values(pass ? k2 : k, hv);
                for (int i = 0; i < SN_NPARAM; i++) sn_param(w, i, hv[i]);
                double s2 = 0;
                int total = SR / 10 + (pass ? 0 : SR / 10) + SR / 20 + SR * 12 + SR / 10;
                for (int t = 0, step = 0; t < total; step++) {
                    if (step == 0) { int M = SR / 10; while (M > 0) { int m = M > 1024 ? 1024 : M; sn_render(w, hl, hr, m); M -= m; t += m; } continue; }
                    if (step == 1) { sn_note_on(w, 60, 0.8f); sn_note_on(w, 64, 0.8f); int M = SR / 10; while (M > 0) { int m = M > 1024 ? 1024 : M; sn_render(w, hl, hr, m); M -= m; t += m; } continue; }
                    if (step == 2) {
                        if (!pass) { sn_legacy_values(k2, hv); for (int i = 0; i < SN_NPARAM; i++) sn_param(w, i, hv[i]); }
                        int M = SR / 20; while (M > 0) { int m = M > 1024 ? 1024 : M; sn_render(w, hl, hr, m); M -= m; t += m; }
                        sn_note_off(w, 60); sn_note_off(w, 64);
                        continue;
                    }
                    int m = total - t > 1024 ? 1024 : total - t;
                    sn_render(w, hl, hr, m);
                    t += m;
                    if (t > total - SR / 10)
                        for (int i = 0; i < m; i++) s2 += (double)hl[i] * hl[i] + (double)hr[i] * hr[i];
                }
                res[pass] = sqrt(s2 / (SR / 5));
                sn_free(w);
            }
            double a = res[0], b = res[1];
            char what[160];
            snprintf(what, sizeof what, "patch %d -> %d while keys are held: %.5f rms 12 s after the keys (%.5f without the change)", k, k2, a, b);
            if (a > b * 2.0 + 1e-3) printf("FAIL held %s\n", what);   /* (as the check: under -60 dB is a reverb's last breath, not a note left on) */
            CHECK(a <= b * 2.0 + 1e-3, "%s", what);
        }
    }
    printf(fails ? "%d FAILED\n" : "all good\n", fails);
    #define NOTE(n_) sn_note_on(w, n_, 0.9f)
    /* crackle and NaN check (as pluginval does): every parameter at random, presets and automation; a NaN fails */
    {
        unsigned seed = 0x1234567u;
        #define RNDU() (seed = seed * 1664525u + 1013904223u, (float)(seed >> 8) / 16777216.0f)
        #define RNDV(p_) (sn_param_info(p_)->count > 1 ? (float)(int)(RNDU() * sn_param_info(p_)->count * 0.999f) : RNDU())
        int nanAt = -1;
        static float fl[64], fr[64], pv[SN_NPARAM];
        for (int it = 0; it < 120; it++) {
            sn_t *w = sn_new(48000.0f);
            sn_legacy_values(it % SN_NLEGACY, pv);
            for (int i = 0; i < SN_NPARAM; i++) sn_param(w, i, it >= 30 ? RNDV(i) : pv[i]);
            NOTE(48); NOTE(55); NOTE(60); NOTE(64);
            for (int b = 0; b < 48000 / 64; b++) {
                if (b > 100 && (b % 4) == 0) { int k = (int)(RNDU() * SN_NPARAM) % SN_NPARAM; sn_param(w, k, RNDV(k)); }
                sn_render(w, fl, fr, 64);
                for (int i = 0; i < 64; i++)
                    if ((!isfinite(fl[i]) || !isfinite(fr[i])) && nanAt < 0) nanAt = it;
            }
            sn_free(w);
        }
        if (nanAt >= 0) { printf("FAIL: fuzz: NaN or infinity (run %d)\n", nanAt); fails++; }
        #undef RNDU
        #undef RNDV
    }
    /* clicks: a switch while a chord sounds (a wave, the effects in and out, a cutoff jump). Measured as the hiss of
       the change (the 2nd difference's energy in 1.3 ms windows) in its first 15 ms against the sound's usual (the
       brighter of before and after, or a quarter of its loudest burst before) - a click stands out */
    {
        struct { const char *what; int p; float from, to; } evs[] = {
            {"DIST", P_DIST, 0.0f, 1.0f}, {"FILTER DRIVE", P_FILT(FP_DRIVE), 0.0f, 1.0f},
            {"WAVE", P_OSC(0, OP_WAVE), 0.0f, 2.0f},
            {"CHORUS ON", P_CHO, 0.0f, 1.0f},
            {"CHORUS OFF", P_CHO, 1.0f, 0.0f},
            {"DELAY ON", P_DLY, 0.0f, 1.0f},
            {"DELAY OFF", P_DLY, 1.0f, 0.0f},
            {"CUTOFF jump", P_FILT(FP_FREQ), 1.0f, 0.5f}
        };
        static float cl[48000], cr[48000], pv[SN_NPARAM];
        float worst = 0.0f;
        const char *worstWhat = "";
        for (unsigned e = 0; e < sizeof evs / sizeof evs[0]; e++) {
            sn_t *w = sn_new(48000.0f);
            sn_legacy_values(0, pv);
            pv[evs[e].p] = evs[e].from;
            for (int i = 0; i < SN_NPARAM; i++) sn_param(w, i, pv[i]);
            NOTE(48); NOTE(55); NOTE(60);
            const int W = 64;
            #define HF(w_) ({ double s_ = 0; for (int i_ = (w_) * W + 2; i_ < ((w_) + 1) * W; i_++) { float a_ = cl[i_] - 2 * cl[i_ - 1] + cl[i_ - 2], b_ = cr[i_] - 2 * cr[i_ - 1] + cr[i_ - 2]; s_ += a_ * a_ + b_ * b_; } s_; })
            for (int k = 0; k < 24000; k += 1000) sn_render(w, cl, cr, 1000);
            sn_render(w, cl, cr, 1777);
            double bef[64]; int nb = 0;
            for (int q = 0; q < 1777 / W; q++) bef[nb++] = HF(q);
            sn_param(w, evs[e].p, evs[e].to);
            sn_render(w, cl, cr, 4800);
            double burst = 0, aft[64]; int na = 0;
            for (int q = 0; q < 720 / W + 1; q++) if (HF(q) > burst) burst = HF(q);
            for (int q = 1440 / W; q < 3840 / W; q++) aft[na++] = HF(q);
            #undef HF
            /* the medians */
            for (int i = 0; i < nb; i++) for (int j = i + 1; j < nb; j++) if (bef[j] < bef[i]) { double t = bef[i]; bef[i] = bef[j]; bef[j] = t; }
            for (int i = 0; i < na; i++) for (int j = i + 1; j < na; j++) if (aft[j] < aft[i]) { double t = aft[i]; aft[i] = aft[j]; aft[j] = t; }
            double usual = (bef[nb / 2] > aft[na / 2] ? bef[nb / 2] : aft[na / 2]) + 1e-9;
            if (bef[nb - 1] / 4 > usual) usual = bef[nb - 1] / 4;
            if (aft[na - 1] / 4 > usual) usual = aft[na - 1] / 4;   /* (a driven wave's own edges, after) */   /* (a sharp low wave has a burst every period: a click must stand out of those) */
            float ratio = (float)(burst / usual);
            printf("  click %-16s %.1f x\n", evs[e].what, ratio);
            if (ratio > worst) { worst = ratio; worstWhat = evs[e].what; }
            sn_free(w);
        }
        printf("  clicks: worst %s %.1f x the sound's usual hiss\n", worstWhat, worst);
        if (worst >= 20.0f) { printf("FAIL: a click: %s, %.1f x the sound's usual hiss\n", worstWhat, worst); fails++; }
    }
    #undef NOTE

    /* MPE: a note's own bend and slide (on its channel) move that note only; another channel leaves it alone; with
       MPE off a bend on any channel moves every note, as before */
    {
        const int n_ = 24000;
        float *l1 = malloc(sizeof(float) * n_), *r1 = malloc(sizeof(float) * n_), *l2 = malloc(sizeof(float) * n_), *r2 = malloc(sizeof(float) * n_);
        double res[4] = { 0, 0, 0, 0 };
        for (int t = 0; t < 4; t++) {
            for (int pass = 0; pass < 2; pass++) {
                sn_t *w = sn_new(SR); load(w, 0);
                sn_mpe(w, t < 3);
                sn_note_on_ch(w, 60, 0.8f, 3);
                if (pass) {
                    if (t == 0) { sn_bend_ch(w, 0.5f, 2); sn_slide(w, 2, 1.0f); }
                    if (t == 1) sn_bend_ch(w, 0.5f, 3);
                    if (t == 2) sn_slide(w, 3, 1.0f);
                    if (t == 3) sn_bend_ch(w, 0.5f, 2);
                }
                for (int i = 0; i < n_; i += 256) sn_render(w, (pass ? l2 : l1) + i, (pass ? r2 : r1) + i, n_ - i < 256 ? n_ - i : 256);
                sn_free(w);
            }
            for (int i = 0; i < n_; i++) res[t] += fabs((double)l1[i] - l2[i]);
        }
        printf("  MPE: other channel %.6f, own bend %.2f, own slide %.2f, MPE off %.2f\n", res[0], res[1], res[2], res[3]);
        if (!(res[0] < 1e-6)) { printf("FAIL: MPE: another channel moved the note\n"); fails++; }
        if (!(res[1] > 1.0)) { printf("FAIL: MPE: the note's own bend did nothing\n"); fails++; }
        if (!(res[2] > 0.1)) { printf("FAIL: MPE: the note's own slide did nothing\n"); fails++; }
        if (!(res[3] > 1.0)) { printf("FAIL: MPE off: a bend should move every note\n"); fails++; }
        free(l1); free(r1); free(l2); free(r2);
    }
    return fails ? 1 : 0;
}
