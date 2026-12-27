/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 swtdr34mz (SUPERLOVA) */
#include "snsyx.h"
#include "presets.h"
#include <math.h>
#include <stdlib.h>
#include <string.h>

/* ----------------------------------------------------------------------------------- reading --- */
typedef struct { sn_syx_prog_t *p; int n, cap, failed; } list_t;

/* the second message as it is in the synth's INIT (a dump from before it existed has none) */
static void extra_init(uint8_t *x)
{
    memset(x, 0, SN_SYX_EXTRA);
    memset(x + 4, 64, 3); x[7] = 64;
    memset(x + 16, 127, 3);
    memset(x + 19, 64, 6);
    memset(x + 25, 60, 3);
    x[30] = 64; x[58] = 64; x[59] = 112;
    memset(x + 60, 64, 4); x[64] = 30; x[65] = 64; x[67] = 64; x[68] = 127; x[69] = 60; x[70] = 64;
}

/* one whole message, F0 .. F7 */
static void message(list_t *l, const uint8_t *d, size_t len)
{
    static const uint8_t HEAD[5] = { 0xF0, 0x00, 0x20, 0x29, 0x01 };   /* Novation, a synth; then the model, the device */
    if (len < 10 || memcmp(d, HEAD, 5) || (d[5] != 0x22 && d[5] != 0x24) || d[len - 1] != 0xF7) return;
    for (size_t i = 1; i + 1 < len; i++) if (d[i] & 0x80) return;       /* (damaged) */
    const int type = d[7], stored = type == 0x02 || type == 0x1F;
    const uint8_t *b = d + (stored ? 10 : 9);
    const size_t n = len - 1 - (size_t)(b - d);
    if (type == 0x00 || type == 0x02) {
        if (n != 16 + SN_SYX_MAIN) return;
        if (l->n == l->cap) {
            int cap = l->cap ? l->cap * 2 : 128;
            sn_syx_prog_t *q = realloc(l->p, (size_t)cap * sizeof *q);
            if (!q) { l->failed = 1; return; }
            l->p = q; l->cap = cap;
        }
        sn_syx_prog_t *p = &l->p[l->n++];
        p->bank = stored && d[8] >= 5 && d[8] <= 12 ? d[8] - 5 : -1;
        p->slot = stored ? d[9] : -1;
        for (int i = 0; i < 16; i++) p->name[i] = b[i] >= 32 && b[i] < 127 ? (char)b[i] : ' ';
        int e = 16, s = 0;
        while (e > 0 && p->name[e - 1] == ' ') e--;
        while (s < e && p->name[s] == ' ') s++;
        memmove(p->name, p->name + s, (size_t)(e - s));
        p->name[e - s] = 0;
        memcpy(p->m, b + 16, SN_SYX_MAIN);
        extra_init(p->x);
    } else if ((type == 0x1E || type == 0x1F) && n == SN_SYX_EXTRA && l->n > 0) {
        sn_syx_prog_t *p = &l->p[l->n - 1];                             /* (it follows its program) */
        if (type == 0x1E ? p->slot < 0 : p->slot == d[9]) memcpy(p->x, b, SN_SYX_EXTRA);
    }
}

static void raw(list_t *l, const uint8_t *d, size_t len)
{
    for (size_t i = 0; i < len; i++) {
        if (d[i] != 0xF0) continue;
        size_t e = i + 1;
        while (e < len && d[e] < 0x80) e++;
        if (e < len && d[e] == 0xF7) message(l, d + i, e - i + 1);
        i = e - (e < len && d[e] == 0xF0);
    }
}

static int vlq(const uint8_t *d, size_t end, size_t *i, uint32_t *v)
{
    *v = 0;
    for (int k = 0; k < 4 && *i < end; k++) {
        uint8_t c = d[(*i)++];
        *v = *v << 7 | (c & 0x7F);
        if (!(c & 0x80)) return 1;
    }
    return 0;
}

/* a MIDI file: each track's SysEx events put together (a long one may come in pieces), then read like a raw dump */
static void midifile(list_t *l, const uint8_t *d, size_t len)
{
    uint8_t *buf = malloc(len);
    if (!buf) { l->failed = 1; return; }
    size_t i = 0;
    while (len - i >= 8) {
        size_t n = (size_t)d[i + 4] << 24 | (size_t)d[i + 5] << 16 | (size_t)d[i + 6] << 8 | d[i + 7];
        const int track = !memcmp(d + i, "MTrk", 4);
        i += 8;
        if (n > len - i) n = len - i;
        const size_t end = i + n;
        size_t j = i, fill = 0;
        uint8_t run = 0;
        uint32_t v;
        while (track && j < end) {
            if (!vlq(d, end, &j, &v) || j >= end) break;
            uint8_t st = d[j];
            if (st == 0xFF) {
                j += 2;
                if (j > end || !vlq(d, end, &j, &v) || v > end - j) break;
                j += v;
            } else if (st == 0xF0 || st == 0xF7) {
                j++;
                if (!vlq(d, end, &j, &v) || v > end - j) break;
                if (st == 0xF0) buf[fill++] = 0xF0;
                memcpy(buf + fill, d + j, v);
                fill += v; j += v;
            } else {
                if (st & 0x80) { run = st; j++; }
                if (!run) break;
                j += (run & 0xE0) == 0xC0 ? 1 : 2;
            }
        }
        raw(l, buf, fill);
        i = end;
    }
    free(buf);
}

static int hexdigit(uint8_t c)
{
    return c >= '0' && c <= '9' ? c - '0' : c >= 'a' && c <= 'f' ? c - 'a' + 10 : c >= 'A' && c <= 'F' ? c - 'A' + 10 : -1;
}

/* hex text: "f0002029..." or "F0 00 20 29 ..." */
static int hextext(list_t *l, const uint8_t *d, size_t len)
{
    uint8_t *buf = malloc(len / 2 + 1);
    if (!buf) { l->failed = 1; return 0; }
    size_t n = 0;
    int hi = -1, ok = 1;
    for (size_t i = 0; i < len && ok; i++) {
        int h = hexdigit(d[i]);
        if (h >= 0) { if (hi < 0) hi = h; else { buf[n++] = (uint8_t)(hi << 4 | h); hi = -1; } }
        else if (!strchr(" \t\r\n,", d[i]) || !d[i] || hi >= 0) ok = 0;
    }
    if (ok && hi < 0 && n && buf[0] == 0xF0) raw(l, buf, n); else ok = 0;
    free(buf);
    return ok;
}

int sn_syx_read(const uint8_t *data, size_t len, sn_syx_prog_t **out)
{
    list_t l = { 0, 0, 0, 0 };
    *out = 0;
    if (!data || !len) return 0;
    if (len >= 4 && !memcmp(data, "MThd", 4)) midifile(&l, data, len);
    else if (!hextext(&l, data, len)) raw(&l, data, len);
    if (l.failed || !l.n) { free(l.p); return 0; }
    *out = l.p;
    return l.n;
}

const char *sn_syx_category(const sn_syx_prog_t *p)
{
    static const char *const CAT[20] = {
        "Bass", "Hard Bass", "Soft Lead", "Hard Lead", "Porta Lead", "Arpeggio", "Motion", "Bell", "Pad", "Strings",
        "Keyboard", "SFX", "Drums", "Piano", "Organ", "Brass", "User 1", "User 2", "User 3", "User 4" };
    return p->m[1] < 20 ? CAT[p->m[1]] : "Supernova II";
}

/* ------------------------------------------------------------------------------------ values --- */
/* the synth's 34 divisions, in beats: 32nd triplet .. 8 bars dotted */
static const float DIVS[34] = {
    1 / 12.0f, 1 / 8.0f, 1 / 6.0f, 1 / 4.0f, 1 / 3.0f, 3 / 8.0f, 1 / 2.0f, 2 / 3.0f, 3 / 4.0f, 1, 4 / 3.0f, 1.5f, 2, 8 / 3.0f, 3, 4,
    16 / 3.0f, 6, 8, 32 / 3.0f, 12, 40 / 3.0f, 16, 18, 56 / 3.0f, 20, 64 / 3.0f, 24, 28, 30, 32, 36, 42, 48 };

/* a division (0 the first) as Superlova's nearest */
static float division(int i)
{
    const float want = DIVS[i < 0 ? 0 : i > 33 ? 33 : i];
    int best = 1;
    for (int k = 2; k < SN_NSYNC; k++)
        if (fabsf(logf(SN_SYNC_BEATS[k] / want)) < fabsf(logf(SN_SYNC_BEATS[best] / want))) best = k;
    return (float)best;
}
static float division_off(int i) { return i <= 0 ? 0.0f : division(i - 1); }   /* (0: Off) */

static float pick(int i, int n) { return (float)(i < 0 ? 0 : i >= n ? n - 1 : i); }
#define N(b) ((float)(b) / 127.0f)       /* a knob, and a bipolar one alike: the byte is 64 + its value */

void sn_syx_values(const sn_syx_prog_t *p, float *v)
{
    const uint8_t *m = p->m, *x = p->x;
    /* the dump's order of the matrix's sources: the wheel, the envelopes, the LFOs */
    static const int SRC[NSRC] = { SRC_WHEEL, SRC_ENV2, SRC_ENV3, SRC_LFO1, SRC_LFO2 };
    static const int FSRC[NSRC] = { 0, 2, 3, 4, 5 };                  /* (the filter's have the aftertouch second) */
    sn_preset_values(0, v);

    for (int o = 0; o < SN_NOSC; o++) {
        const uint8_t *b = m + 34 * o, *mix = m + 108 + 6 * o;
        const int wave = b[6] - 10 * o;                               /* Square, Saw, In 1, In 2, Double Saw */
        v[P_OSC(o, OP_WAVE)] = wave == 0 ? WAVE_SQUARE : WAVE_SAW;
        v[P_OSC(o, OP_SEMI)] = pick((b[7] - 32 - 5 * o) * 12 + b[8] - 57 - 25 * o + 36, 73);
        v[P_OSC(o, OP_CENTS)] = N(b[9]);
        v[P_OSC(o, OP_BEND)] = pick(b[10] - 64 + 12, 25);
        v[P_OSC(o, OP_PITCH)] = N(b[11]);
        v[P_OSC(o, OP_MW_LFO)] = N(b[17]);
        v[P_OSC(o, OP_AT_LFO)] = N(b[18]);
        v[P_OSC(o, OP_HARD)] = N(b[19]);
        v[P_OSC(o, OP_WIDTH)] = N(b[25]);
        v[P_OSC(o, OP_SYNC)] = N(b[31]);
        v[P_OSC(o, OP_SYNC_KF)] = 1.0f - N(b[37]);                    /* (0 is the synth's plain sync, 1 Superlova's) */
        v[P_OSC(o, OP_SKEW)] = N(b[38]);
        v[P_OSC(o, OP_FORMANT)] = 1.0f - N(b[39]);                    /* (the synth's 127 leaves the wave as it is) */
        v[P_OSC(o, OP_MIX)] = N(mix[0]);
        for (int s = 0; s < NSRC; s++) {
            v[P_OSC(o, OP_MOD + DST_PITCH * NSRC + SRC[s])] = N(b[12 + s]);
            v[P_OSC(o, OP_MOD + DST_HARD * NSRC + SRC[s])] = N(b[20 + s]);
            v[P_OSC(o, OP_MOD + DST_WIDTH * NSRC + SRC[s])] = N(b[26 + s]);
            v[P_OSC(o, OP_MOD + DST_SYNC * NSRC + SRC[s])] = N(b[32 + s]);
            v[P_OSC(o, OP_MOD + DST_MIX * NSRC + SRC[s])] = N(mix[1 + s]);
        }
        if (wave == 2 || wave == 3) {                                 /* an audio input: nothing to play */
            v[P_OSC(o, OP_MIX)] = 0.0f;
            for (int s = 0; s < NSRC; s++) v[P_OSC(o, OP_MOD + DST_MIX * NSRC + s)] = N(64);
        }
    }
    for (int r = 0; r < 2; r++) {
        const uint8_t *b = m + 126 + 6 * r;
        v[P_RING(r, RP_MIX)] = N(b[0]);
        for (int s = 0; s < NSRC; s++) v[P_RING(r, RP_MOD + SRC[s])] = N(b[1 + s]);
        v[P_RING(r, RP_FM)] = x[3] >> r & 1;
    }
    v[P_NOISE(NP_MIX)] = N(m[138]);
    v[P_NOISE(NP_HARD)] = N(m[185]);
    for (int s = 0; s < NSRC; s++) {
        v[P_NOISE(NP_MOD_MIX + SRC[s])] = N(m[139 + s]);
        v[P_NOISE(NP_MOD_HARD + SRC[s])] = N(m[186 + s]);
    }
    v[P_NOISE(NP_FM)] = x[3] >> 2 & 1;

    /* the filter: one list for the plain types (from 3) and the special ones (from 6) */
    v[P_FILT(FP_SPECIAL)] = m[191] >= 6;
    if (m[191] >= 6) v[P_FILT(FP_SPTYPE)] = pick(m[191] - 6, NSP);
    else v[P_FILT(FP_TYPE)] = pick(m[191] - 3, 3);
    v[P_FILT(FP_SLOPE)] = pick(m[192], 3);
    v[P_FILT(FP_WIDTH)] = N(x[7]);
    v[P_FILT(FP_DRIVE)] = N(m[194]);
    v[P_FILT(FP_FREQ)] = N(m[195]);
    v[P_FILT(FP_TRACK)] = N(m[204]);
    v[P_FILT(FP_RES)] = N(m[205]);
    v[P_FILT(FP_QNORM)] = N(m[214]);
    for (int s = 0; s < NSRC; s++) {
        v[P_FILT(FP_MOD_FREQ + SRC[s])] = N(m[196 + FSRC[s]]);
        v[P_FILT(FP_MOD_RES + SRC[s])] = N(m[206 + FSRC[s]]);
    }
    v[P_FILT(FP_FQ_AT)] = N(m[197]);
    v[P_FILT(FP_RES_AT)] = N(m[207]);
    v[P_FILT(FP_FQ_MW_LFO2)] = N(m[202]);
    v[P_FILT(FP_FQ_AT_LFO2)] = N(m[203]);
    v[P_FILT(FP_RES_MW_LFO2)] = N(m[212]);
    v[P_FILT(FP_RES_AT_LFO2)] = N(m[213]);
    v[P_FILT(FP_CURVE)] = N(x[30]);
    v[P_FILT(FP_BYPASS)] = x[3] >> 5 & 1;

    for (int e = 0; e < SN_NENV; e++) {
        const uint8_t *b = m + 178 - 6 * e;                           /* (ENV 3 comes first) */
        v[P_ENV(e, EP_A)] = N(b[0]);
        v[P_ENV(e, EP_D)] = N(b[1]);
        v[P_ENV(e, EP_S)] = N(b[2]);
        v[P_ENV(e, EP_R)] = N(b[3]);
        v[P_ENV(e, EP_VEL)] = N(b[4]);
        v[P_ENV(e, EP_DELAY)] = e ? N(b[5]) : 0.0f;                   /* (ENV 1 has none) */
        v[P_ENV(e, EP_TRACK)] = N(x[4 + e]);
        v[P_ENV(e, EP_MULTI)] = m[219] < 34 || !((m[219] - 34) >> (2 - e) & 1);
        v[P_ENV(e, EP_REPEAT)] = N(x[13 + e]);
        v[P_ENV(e, EP_STIME)] = N(x[16 + e]);
        v[P_ENV(e, EP_SRATE)] = N(x[19 + e]);
        v[P_ENV(e, EP_LTRACK)] = N(x[22 + e]);
        v[P_ENV(e, EP_LNOTE)] = pick(x[25 + e], 128);
    }
    for (int l = 0; l < SN_NLFO; l++) {
        const uint8_t *b = m + 144 + 10 * l;
        v[P_LFO(l, LP_DELAY)] = N(b[0]);
        v[P_LFO(l, LP_WAVE)] = pick(b[1] - 16 - 4 * l, 4);
        v[P_LFO(l, LP_SPEED)] = N(b[3]);
        v[P_LFO(l, LP_ENV3SPD)] = N(b[4]);
        v[P_LFO(l, LP_MWSPD)] = N(b[5]);
        v[P_LFO(l, LP_ATSPD)] = N(b[6]);
        v[P_LFO(l, LP_SYNC)] = division_off(b[7]);
        v[P_LFO(l, LP_TRIG)] = b[8] == 24 + 2 * l ? LT_FREEWHEEL : LT_KEYSYNC;
        v[P_LFO(l, LP_DTRIG)] = pick(b[9] - 124 - 2 * l, 2);
        v[P_LFO(l, LP_RANGE)] = pick(m[164 + l] - 28 - 3 * l, 3);
        v[P_LFO(l, LP_SLEW)] = N(x[l]);
        v[P_LFO(l, LP_FADE)] = x[3] >> (3 + l) & 1;
    }

    /* the synth's level is linear, its usual 63 as loud as Superlova's 100 (found on the 1024 factory programs: it evens
     * them out best, and puts them level with Superlova's own) */
    v[P_LEVEL] = m[220] ? N(pick((int)lrintf(100.0f + 40.0f * log10f((float)m[220] / 63.0f)), 128)) : 0.0f;
    v[P_ENV1_MW] = N(m[183]);
    v[P_ENV1_AT] = N(m[184]);
    v[P_PORTA] = N(m[215]);
    v[P_GLIDE] = pick(m[216] - 42, NGL);
    v[P_PORTA_TYPE] = m[217] == 121;
    v[P_PORTA_MODE] = m[218] != 122;
    v[P_OSC_MODE] = m[221] & 1;
    v[P_POLY_MODE] = m[221] >> 1 & 1;
    v[P_POLYPHONY] = (m[222] & 3) == 1 ? PY_MONO : PY_POLY;
    v[P_UNI_VOICES] = pick(m[222] >> 2 & 7, 7);
    v[P_UNISON] = m[222] >> 5 & 1;
    v[P_UNI_DETUNE] = N(x[2]);
    v[P_DRIFT] = N(x[8]);
    v[P_PHASE] = N(x[28]);
    v[P_VCM] = 0.0f;
    v[P_RESPONSE] = 1;

    /* the arpeggiator: always at its division, of the host's tempo (SPEED in the middle leaves it as it is). Of its
     * hundreds of patterns only the chords can be told apart: the Poly bank, a User bank's second half */
    v[P_ARP_ON] = m[234] == 72;
    v[P_ARP_LATCH] = m[231] != 0;
    v[P_ARP_MUTE] = m[233] == 5;
    v[P_ARP_KEYSYNC] = m[227] == 74;
    v[P_ARP_SPEED] = N(64);
    v[P_ARP_SYNC] = division(m[236]);
    v[P_ARP_GATE] = x[32] >= 84 ? 1.0f : x[32] >= 68 ? 0.99f : ((x[32] >= 50 ? 0.75f : x[32] >= 34 ? 0.5f : 0.25f) - 0.05f) / 0.95f;
    v[P_ARP_PATTERN] = m[224] == 77 || (m[224] >= 78 && m[225] >= 64) ? AP_CHORD : AP_UP;
    v[P_ARP_OCT] = pick(m[230] - 1, 4);
    v[P_ARP_VEL] = m[226] != 86;

    v[P_DIST] = N(m[238]);
    v[P_DIST_OUT] = N(x[58]);
    v[P_DIST_COMP] = N(pick(x[59] - 48, 128));                      /* (its usual +48 is neutral here) */
    v[P_EQ_BASS] = N(m[240]);
    v[P_EQ_TREBLE] = N(m[241]);
    v[P_COMB_FREQ] = N(m[242]);
    v[P_COMB] = N(m[243]);
    v[P_COMB_SPEED] = N(x[64]);
    v[P_COMB_DEPTH] = pick(abs(x[65] - 64) * 2, 128) / 127.0f;       /* (below 0 the two combs part: not here) */
    v[P_COMB_SPREAD] = N(x[63]);
    v[P_COMB_FREQ_WH] = N(x[62]);
    v[P_COMB_BOOST_WH] = N(x[61]);

    v[P_CHO] = N(m[254]);
    v[P_CHO_TYPE] = (m[259] & 3) == 0 ? CT_QUAD : (m[259] & 3) == 2 ? CT_PHASER : CT_CHORUS;
    v[P_CHO_SPEED] = N(m[256]);
    v[P_CHO_DEPTH] = N(m[257]);
    v[P_CHO_FB] = N(m[258]);
    v[P_CHO_DELAY] = N(x[66]);
    {   /* -24 a sine, +24 a triangle: 0 and -64 here */
        float w = (float)x[67] - 64.0f;
        w = w < -24.0f ? -24.0f : w > 24.0f ? 24.0f : w;
        v[P_CHO_SHAPE] = sn_from_bip(-(int)lrintf((w + 24.0f) / 48.0f * 64.0f));
    }
    v[P_CHO_WIDTH] = N(x[68]);
    v[P_CHO_SPEED2] = N(x[69]);
    v[P_CHO_INERTIA] = N(x[70]);
    v[P_CHO_WHEEL] = x[56] >> 1 & 1;

    static const uint8_t RATIO[13] = { 0, 1, 2, 3, 4, 5, 6, 7, 8, 7, 8, 0, 0 };   /* (no 1:0.33: 1:0.25; no one-sided) */
    v[P_DLY] = N(m[260]);
    v[P_DLY_WHEEL] = N(m[261]);
    v[P_DLY_TIME] = N(m[262]);
    v[P_DLY_FB] = N(m[263]);
    v[P_DLY_DAMP] = N(m[264]);
    v[P_DLY_RATIO] = m[265] < 96 || m[265] > 108 ? 0 : RATIO[m[265] - 96];
    v[P_DLY_WIDTH] = N(m[266]);
    v[P_DLY_SYNC] = division_off(m[267]);

    static const uint8_t ROOM[16] = { RT_REVERSE, RT_GATED, RT_GATED, RT_GATED, RT_DRY, RT_SMALL, RT_SMALL, RT_MEDIUM,
                                      RT_MEDIUM, RT_MEDIUM, RT_MEDIUM, RT_MEDIUM, RT_LARGE, RT_LARGE2, RT_HALL, RT_HALL };
    v[P_DRY] = N(m[244]);
    v[P_REV] = N(m[249]);
    v[P_REV_WHEEL] = N(m[250]);
    v[P_REV_DECAY] = N(m[251]);
    v[P_REV_DAMP] = N(m[252]);
    v[P_REV_TYPE] = ROOM[m[253] >> 3 & 15];
    v[P_REV_EARLY] = (float)(m[253] & 7) / 7.0f;

    v[P_PAN] = N(m[245]);
    v[P_PAN_SPEED] = N(m[246]);
    v[P_PAN_DEPTH] = N(m[247]);
    v[P_PAN_TYPE] = m[247] == 0 ? PT_OFF : m[248] == 56 ? PT_TREMOLO : PT_AUTOPAN;
}
