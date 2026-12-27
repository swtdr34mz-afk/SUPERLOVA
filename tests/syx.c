/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 swtdr34mz (SUPERLOVA) */
/* The Supernova II import's test.
 *   cc -O2 -o syx syx.c ../dsp/[a-z]*.c -lm
 *   ./syx                      the step dumps (tools/syx): each must change the setting it was made for, and only that;
 *                              then damaged files of every sort (best built with -fsanitize=address,undefined)
 *   ./syx --play a.mid b.syx   every program in the files: its values in range, played, its loudness */
#include "../dsp/snsyx.h"
#include "../dsp/presets.h"
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static int fails = 0;
#define CHECK(c, ...) do { if (!(c)) { printf("FAIL: "); printf(__VA_ARGS__); printf("\n"); fails++; } } while (0)

static uint8_t *load(const char *path, size_t *len)
{
    FILE *f = fopen(path, "rb");
    *len = 0;
    if (!f) return 0;
    fseek(f, 0, SEEK_END);
    long n = ftell(f);
    rewind(f);
    uint8_t *d = malloc((size_t)n + 1);
    if (d) { *len = fread(d, 1, (size_t)n, f); d[*len] = 0; }
    fclose(f);
    return d;
}

static int in_range(const float *v)
{
    for (int i = 0; i < SN_NPARAM; i++) {
        if (!(v[i] >= 0.0f && v[i] <= sn_param_max(i))) return i;
        if (sn_param_info(i)->kind >= PK_CHOICE && v[i] != floorf(v[i])) return i;
    }
    return -1;
}

static void categories(void)
{
    size_t len;
    uint8_t *d = load("../tools/syx/dumps/000.syx", &len);
    sn_syx_prog_t *p = 0;
    int n = d ? sn_syx_read(d, len, &p) : 0;
    free(d);
    CHECK(n == 1 && !strcmp(sn_syx_category(p), "Soft Lead"), "INIT's category");
    for (int i = 0; n == 1 && i < 256; i++) {
        p->m[1] = (uint8_t)i;
        const char *c = sn_syx_category(p);
        CHECK(c && *c && (i < 20) == (strcmp(c, "Supernova II") != 0), "category %d", i);
    }
    free(p);
}

static void steps(void)
{
    static const char *const SUFFIX[] = { "", "b", "c" };
    FILE *f = fopen("../tools/syx/steps.tsv", "r");
    if (!f) { CHECK(0, "no steps.tsv"); return; }
    char line[256];
    float prev[SN_NPARAM], v[SN_NPARAM];
    int have = 0, seen = 0;
    while (fgets(line, sizeof line, f)) {
        int num, part;
        char id[32];
        if (sscanf(line, "%d\t%d\t%31[^\t]", &num, &part, id) != 3 || part > 2) continue;
        for (int k = 0; k < 3; k++) {
            char path[64];
            snprintf(path, sizeof path, "../tools/syx/dumps/%03d%s.syx", num, SUFFIX[k]);
            size_t len;
            uint8_t *d = load(path, &len);
            if (!d) continue;
            sn_syx_prog_t *p;
            int n = sn_syx_read(d, len, &p);
            free(d);
            CHECK(n == 1, "%s: %d programs", path, n);
            if (n != 1) { free(p); continue; }
            sn_syx_values(p, v);
            free(p);
            CHECK(in_range(v) < 0, "%s: %s out of range", path, sn_param_info(in_range(v) < 0 ? 0 : in_range(v))->id);
            if (have) {
                int want = sn_param_find(id), hit = 0;
                printf("%03d%-1s %-14s", num, SUFFIX[k], id);
                for (int i = 0; i < SN_NPARAM; i++)
                    if (v[i] != prev[i]) {
                        char a[32], b[32];
                        sn_value_text(i, prev[i], a, sizeof a); sn_value_text(i, v[i], b, sizeof b);
                        printf("  %s %s > %s", sn_param_info(i)->id, a, b);
                        hit |= i == want;
                    }
                printf("\n");
                /* (the arp's own tempo and its patterns have no counterpart, gate 0 and 30 are both 25%, and at step 248
                 * the pan's depth was still 0: Off) */
                int none = k > 0 || num == 203 || num == 204 || num == 205 || num == 248;
                CHECK(want < 0 || hit || none, "step %03d left %s as it was", num, id);
                CHECK(want >= 0 || !memcmp(v, prev, sizeof v), "step %03d changed something", num);
            }
            memcpy(prev, v, sizeof v);
            have = 1; seen++;
        }
    }
    fclose(f);
    CHECK(seen > 180, "only %d dumps", seen);
}

/* anything may be in a file: cut short, bytes changed, lengths that lie */
static void damaged(void)
{
    size_t len;
    uint8_t *hex = load("../tools/syx/dumps/250.syx", &len);
    if (!hex) return;
    uint8_t syx[1024], mid[1100];
    size_t n = 0;
    for (size_t i = 0; i + 1 < len && n < sizeof syx; i += 2) { unsigned b; if (sscanf((char *)hex + i, "%2x", &b) == 1) syx[n++] = (uint8_t)b; }
    free(hex);
    sn_syx_prog_t *p;
    CHECK(sn_syx_read(syx, n, &p) == 1, "raw"); free(p);
    /* as a MIDI file: the two messages, each an event */
    size_t j = 22, s = 0;
    memcpy(mid, "MThd\0\0\0\6\0\0\0\1\0\140MTrk\0\0\0\0", 22);
    while (s < n) {
        size_t e = s; while (syx[e] != 0xF7) e++;
        size_t k = e - s;
        mid[j++] = 0; mid[j++] = 0xF0; mid[j++] = (uint8_t)(0x80 | k >> 7); mid[j++] = k & 0x7F;
        memcpy(mid + j, syx + s + 1, k); j += k; s = e + 1;
    }
    mid[20] = (uint8_t)((j - 22) >> 8); mid[21] = (uint8_t)(j - 22);
    CHECK(sn_syx_read(mid, j, &p) == 1, "midi file"); free(p);
    uint32_t r = 1;
    for (int t = 0; t < 60000; t++) {
        const uint8_t *src = t & 1 ? mid : syx;
        size_t sl = t & 1 ? j : n;
        r = r * 1664525u + 1013904223u;
        size_t cut = t % 3 ? sl : (r >> 8) % (sl + 1);
        uint8_t *c = malloc(cut ? cut : 1);
        memcpy(c, src, cut);
        for (int k = 0; k < t % 5 && cut; k++) { r = r * 1664525u + 1013904223u; size_t at = (r >> 7) % cut; r = r * 1664525u + 1013904223u; c[at] = (uint8_t)(r >> 13); }
        int got = sn_syx_read(c, cut, &p);
        for (int k = 0; k < got; k++) { float v[SN_NPARAM]; sn_syx_values(p + k, v); int bad = in_range(v); CHECK(bad < 0, "damaged: %s", sn_param_info(bad < 0 ? 0 : bad)->id); if (bad >= 0) t = 60000; }
        free(p); free(c);
    }
    /* every byte value at every place */
    for (int b = 0; b < 128; b++) {
        sn_syx_prog_t q; float v[SN_NPARAM];
        memset(&q, 0, sizeof q); memset(q.m, b, sizeof q.m); memset(q.x, b, sizeof q.x);
        sn_syx_values(&q, v);
        int bad = in_range(v);
        CHECK(bad < 0, "all %d: %s", b, sn_param_info(bad < 0 ? 0 : bad)->id);
    }
}

static float peak_rms(sn_t *u, float *peak)
{
    enum { SR = 48000, N = 480 };
    static float l[N], r[N];
    double acc = 0; int cnt = 0;
    *peak = 0;
    static const int CH[] = { 48, 55, 60, 64 };
    for (int k = 0; k < 4; k++) sn_note_on(u, CH[k], 0.8f);
    for (int b = 0; b < 150; b++) {
        if (b == 100) for (int k = 0; k < 4; k++) sn_note_off(u, CH[k]);
        memset(l, 0, sizeof l); memset(r, 0, sizeof r);
        sn_render(u, l, r, N);
        for (int i = 0; i < N; i++) {
            if (!isfinite(l[i]) || !isfinite(r[i])) return NAN;
            float a = fmaxf(fabsf(l[i]), fabsf(r[i]));
            if (a > *peak) *peak = a;
            if (b < 100) { acc += l[i] * l[i] + r[i] * r[i]; cnt += 2; }
        }
    }
    return (float)sqrt(acc / cnt);
}

static void play(const char *path)
{
    size_t len;
    uint8_t *d = load(path, &len);
    sn_syx_prog_t *p = 0;
    int n = d ? sn_syx_read(d, len, &p) : 0;
    free(d);
    CHECK(n > 0, "%s: no programs", path);
    for (int k = 0; k < n; k++) {
        float v[SN_NPARAM], pk;
        sn_syx_values(p + k, v);
        int bad = in_range(v);
        CHECK(bad < 0, "%s: %s", p[k].name, sn_param_info(bad < 0 ? 0 : bad)->id);
        sn_t *u = sn_new(48000);
        for (int i = 0; i < SN_NPARAM; i++) sn_param(u, i, v[i]);
        float rms = peak_rms(u, &pk);
        CHECK(isfinite(rms), "%s: NaN", p[k].name);
        printf("PLAY\t%d\t%d\t%s\t%.1f\t%.1f\n", p[k].bank, p[k].slot, p[k].name, 20 * log10f(rms + 1e-9f), 20 * log10f(pk + 1e-9f));
        sn_free(u);
    }
    free(p);
}

int main(int argc, char **argv)
{
    if (argc > 2 && !strcmp(argv[1], "--play")) for (int i = 2; i < argc; i++) play(argv[i]);
    else { categories(); steps(); damaged(); }
    printf(fails ? "%d FAILED\n" : "all right\n", fails);
    return fails != 0;
}
