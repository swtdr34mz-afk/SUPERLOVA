/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 swtdr34mz (SUPERLOVA) */
/* SUPERLOVA: a polyphonic synthesizer after the Novation Supernova II (its "Analogue Sound Modelling").
 *
 *   a voice      three oscillators (SAW / SQUARE), each with the Supernova's own shaping: HARDNESS (from a sine to
 *                every edge), a virtual SYNC oscillator inside it (its own pitch, SYNC SKEW bending its cycle,
 *                FORMANT WIDTH fading each slave cycle), pulse WIDTH; two ring modulators 1*3 and 2*3 (or FM: osc 3
 *                into 1 or 2), NOISE (its colour by HARDNESS, or FM into osc 1); each with its MODULATION MATRIX
 *                (MIX, PITCH, WIDTH, SYNC, HARDNESS from LFO 1, LFO 2, ENV 2, ENV 3, the WHEEL)
 *   the filter   LOW / BAND / HIGH at 12, 18 or 24 dB (a ladder, run at twice the rate), OVERDRIVE before it (its
 *                curve), Q NORMALISE, or one of nine SPECIAL filters (two filters apart by WIDTH); its matrix (FREQ,
 *                RESO/WIDTH from the same five)
 *   envelopes    ENV 1 (the amplifier), ENV 2, ENV 3: DELAY, A D S R, VELOCITY, key TRACKING of the times, single
 *                or MULTI trigger; the Supernova's extras: A-D REPEAT, SUSTAIN RATE, SUSTAIN TIME, LEVEL TRACK
 *   LFOs         two per voice: TRI SAW SQUARE S/H, SLOW / NORMAL / FAST (into audio), DELAY (fading in or out),
 *                SLEW, tempo SYNC, FREEWHEEL / KEYSYNC / FREESYNC; speed from ENV 3, the wheel, pressure
 *   voice        PORTAMENTO (or GLISSANDO; lin / exp; auto glide; preglide), UNISON (2..8, detuned), VCO DRIFT,
 *                PERCUSSIVE (a start phase) or ENSEMBLE (free) oscillators, poly modes 1 / 2, MONO
 *   arpeggiator  UP, DOWN, UP/DOWN 1 and 2, ORDER, RANDOM, CHORD over 1..4 octaves; its own SPEED or the host's
 *                tempo; GATE TIME, LATCH, KEY SYNC
 *   effects      the Supernova's seven per program: DISTORTION, EQ, COMB FILTER, CHORUS / FLANGER / PHASER /
 *                QUAD CHORUS / ENSEMBLE / ROTARY, DELAY, REVERB, PAN / TREMOLO
 *
 * One sn_t is one instance; parameters are floats: a knob 0..1 (the display shows 000..127, or -64..+63 for a
 * bipolar one, 64/127 its middle), a choice its index, a switch 0 / 1. All calls from one thread (the audio thread). */
#pragma once
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/* the matrix: five sources, an oscillator's five destinations */
enum { SRC_LFO1, SRC_LFO2, SRC_ENV2, SRC_ENV3, SRC_WHEEL, NSRC };
enum { DST_MIX, DST_PITCH, DST_WIDTH, DST_SYNC, DST_HARD, NDST };

/* ---------------------------------------------------------------------- an oscillator (x3) --- */
enum {
    OP_WAVE, OP_SEMI, OP_CENTS,
    OP_MIX, OP_PITCH, OP_WIDTH, OP_SYNC, OP_HARD,          /* the matrix's LEVEL for each destination */
    OP_MOD,                                                 /* OP_MOD + dst * NSRC + src: its MOD DEPTH */
    OP_MW_LFO = OP_MOD + NDST * NSRC, OP_AT_LFO, OP_FORMANT, OP_SKEW, OP_SYNC_KF, OP_BEND,
    OP_COUNT
};
#define SN_NOSC 3
#define P_OSC(o, p) ((o) * OP_COUNT + (p))

/* the two ring modulators (1*3, 2*3) */
enum { RP_MIX, RP_MOD, RP_FM = RP_MOD + NSRC, RP_COUNT };   /* RP_MOD + src: MIX's depth; RP_FM: FM instead */
#define P_RING(r, p) (SN_NOSC * OP_COUNT + (r) * RP_COUNT + (p))
/* noise */
enum { NP_MIX, NP_HARD, NP_MOD_MIX, NP_MOD_HARD = NP_MOD_MIX + NSRC, NP_FM = NP_MOD_HARD + NSRC, NP_COUNT };
#define P_NOISE(p) (SN_NOSC * OP_COUNT + 2 * RP_COUNT + (p))

/* the filter */
enum {
    FP_TYPE, FP_SLOPE, FP_SPECIAL, FP_SPTYPE, FP_WIDTH,
    FP_FREQ, FP_RES, FP_DRIVE, FP_QNORM, FP_TRACK,
    FP_MOD_FREQ, FP_MOD_RES = FP_MOD_FREQ + NSRC,
    FP_FQ_MW_LFO2 = FP_MOD_RES + NSRC, FP_RES_MW_LFO2, FP_FQ_AT_LFO2, FP_RES_AT_LFO2, FP_FQ_AT, FP_RES_AT,
    FP_CURVE, FP_BYPASS,
    FP_COUNT
};
#define P_FILT(p) (P_NOISE(NP_COUNT) + (p))

/* the envelopes (ENV 1: the amplifier) */
enum { EP_A, EP_D, EP_S, EP_R, EP_VEL, EP_DELAY, EP_TRACK, EP_MULTI, EP_REPEAT, EP_SRATE, EP_STIME, EP_LTRACK, EP_LNOTE, EP_COUNT };
#define SN_NENV 3
#define P_ENV(e, p) (P_FILT(FP_COUNT) + (e) * EP_COUNT + (p))

/* the LFOs */
enum { LP_WAVE, LP_RANGE, LP_SPEED, LP_DELAY, LP_SLEW, LP_ENV3SPD, LP_MWSPD, LP_ATSPD, LP_SYNC, LP_TRIG, LP_FADE, LP_DTRIG, LP_COUNT };
#define SN_NLFO 2
#define P_LFO(l, p) (P_ENV(SN_NENV, 0) + (l) * LP_COUNT + (p))

enum {
    P_MASTER = P_LFO(SN_NLFO, 0),
    /* the amplifier */
    P_LEVEL = P_MASTER, P_ENV1_MW, P_ENV1_AT,
    /* voice control */
    P_PORTA, P_PORTA_TYPE, P_PORTA_MODE, P_POLY_MODE, P_OSC_MODE, P_GLIDE, P_UNISON, P_UNI_VOICES, P_UNI_DETUNE,
    P_DRIFT, P_PHASE, P_POLYPHONY,
    /* the arpeggiator */
    P_ARP_ON, P_ARP_LATCH, P_ARP_MUTE, P_ARP_KEYSYNC, P_ARP_SPEED, P_ARP_GATE, P_ARP_PATTERN, P_ARP_OCT, P_ARP_SYNC,
    P_ARP_VEL,
    /* the effects */
    P_DIST, P_DIST_OUT, P_DIST_COMP,
    P_EQ_BASS, P_EQ_TREBLE,
    P_COMB, P_COMB_FREQ, P_COMB_SPEED, P_COMB_DEPTH, P_COMB_SPREAD, P_COMB_FREQ_WH, P_COMB_BOOST_WH,
    P_CHO, P_CHO_TYPE, P_CHO_SPEED, P_CHO_DEPTH, P_CHO_FB, P_CHO_DELAY, P_CHO_SHAPE, P_CHO_SPEED2, P_CHO_INERTIA,
    P_CHO_WIDTH, P_CHO_WHEEL,
    P_DLY, P_DLY_TIME, P_DLY_SYNC, P_DLY_FB, P_DLY_RATIO, P_DLY_WIDTH, P_DLY_DAMP, P_DLY_WHEEL,
    P_REV, P_REV_TYPE, P_REV_DECAY, P_REV_EARLY, P_REV_DAMP, P_REV_WHEEL,
    P_PAN, P_PAN_TYPE, P_PAN_SPEED, P_PAN_DEPTH,
    P_VCM,                               /* VCM: each voice card its own small character (0: off) */
    P_RESPONSE,                          /* what the knobs' numbers mean: Superlova's own curves, or a Supernova II's (imports) */
    P_DRY,                               /* the direct sound beside the chorus, the delay and the reverb (1: all of it) */
    /* the instrument (not the program's) */
    P_VOICES, P_TUNE, P_VEL_CURVE, P_VOLUME, P_TRANSPOSE,
    SN_NPARAM
};
#define P_INSTRUMENT P_VOICES

/* -------------------------------------------------------------------------- the parameters --- */
enum { PK_UNI, PK_BI, PK_CHOICE, PK_SWITCH };
typedef struct {
    const char *id;                      /* stable (the host's, the patch files'): "o1_mix" */
    const char *name;                    /* "OSC 1 MIX LEVEL" */
    const char *display;                 /* the Supernova display's own words: "Osc 1 mix level" */
    uint8_t kind, count;                 /* count: a choice's choices */
    float def;                           /* INIT's value */
    const char *const *choice;
} sn_param_t;
const sn_param_t *sn_param_info(int p);
float sn_param_max(int p);               /* 1 for a knob or a switch, count - 1 for a choice */
int sn_param_find(const char *id);       /* -1: none */
void sn_value_text(int p, float v, char *out, int len);   /* the display's way: "127", "+12", "Saw", "C3" */
int sn_available(int p);                 /* 0: the combination does nothing ("Not Available") */
static inline int sn_u127(float v) { int i = (int)(v * 127.0f + 0.5f); return i < 0 ? 0 : i > 127 ? 127 : i; }
static inline float sn_from127(int i) { return (float)i / 127.0f; }
static inline float sn_bip(float v) { return (float)(sn_u127(v) - 64) / 64.0f; }      /* -1 .. +0.984 */
static inline float sn_from_bip(int i) { return (float)(i + 64) / 127.0f; }          /* -64 .. +63 */

/* the choices */
enum { WAVE_SAW, WAVE_SQUARE, NWAVE };
enum { FT_LOW, FT_BAND, FT_HIGH };
enum { FS_12, FS_18, FS_24 };
enum { SP_RES_LPF, SP_RES_BPF, SP_RES_HPF, SP_NOTCH, SP_LPF_LPF, SP_BPF_BPF, SP_HPF_HPF, SP_LPF_BPF, SP_BPF_LPF, NSP };
enum { LW_SQUARE, LW_SAW, LW_TRI, LW_SH };
enum { LR_SLOW, LR_NORMAL, LR_FAST };
enum { LT_FREEWHEEL, LT_KEYSYNC, LT_FREESYNC };
enum { GL_NORMAL, GL_AUTO, GL_DN2, GL_UP2, GL_DN5, GL_UP5, GL_DN7, GL_UP7, GL_DN12, GL_UP12, NGL };
enum { PY_POLY, PY_MONO };
enum { AP_UP, AP_DOWN, AP_UD1, AP_UD2, AP_ORDER, AP_RANDOM, AP_CHORD, NAP };
enum { CT_CHORUS, CT_PHASER, CT_QUAD, CT_ENSEMBLE, CT_ROTARY, NCT };
enum { RT_DRY, RT_SMALL, RT_MEDIUM, RT_LARGE, RT_LARGE2, RT_HALL, RT_GATED, RT_REVERSE, NRT };
enum { PT_OFF, PT_AUTOPAN, PT_TREMOLO };
#define SN_NSYNC 20                      /* the tempo divisions (Off first) */
extern const float SN_SYNC_BEATS[SN_NSYNC];
/* the arpeggiator's step in beats when synced: the SYNC division, and the SPEED knob doubling or halving it from its
   middle (each eighth of the knob a step: x16 faster .. /16 slower) - so SPEED is never dead */
float sn_arp_beats(float speed, int sync);
#define SN_NRATIO 9
extern const float SN_RATIO_L[SN_NRATIO], SN_RATIO_R[SN_NRATIO];

/* -------------------------------------------------------------------------------- the engine --- */
#define SN_MAXVOICE 32
typedef struct sn sn_t;
sn_t *sn_new(float sample_rate);
void sn_free(sn_t *u);
void sn_set_rate(sn_t *u, float sample_rate);      /* (silences) */
void sn_param(sn_t *u, int p, float v);
float sn_get(const sn_t *u, int p);
void sn_transport(sn_t *u, double bpm, double ppq, int playing);   /* each block, from the host (bpm 0: none) */

void sn_note_on(sn_t *u, int note, float vel);     /* vel 0..1 */
void sn_note_off(sn_t *u, int note);
void sn_pressure(sn_t *u, float v);                /* channel aftertouch 0..1 */
void sn_poly_pressure(sn_t *u, int note, float v);
void sn_bend(sn_t *u, float v);                    /* -1..1 */
void sn_modwheel(sn_t *u, float v);
void sn_brightness(sn_t *u, float v);              /* CC 74, 0..1: moves the cutoff around the knob (0.5: none) */
void sn_sustain(sn_t *u, int on);
void sn_all_off(sn_t *u);
void sn_solo(sn_t *u, int src);                    /* SOLO: 0..2 an oscillator, 3 1*3, 4 2*3, 5 noise; -1 all */
void sn_render(sn_t *u, float *l, float *r, int n);

/* for the panel */
int sn_active(const sn_t *u);                      /* the voices sounding */
float sn_level(const sn_t *u);                     /* the output's level (peak, falling) */
int sn_overload(const sn_t *u);                    /* the program clipped lately */
int sn_poly_limit(const sn_t *u);                  /* voices were stolen lately */
int sn_arp_step(const sn_t *u);                    /* the arpeggiator's step (-1: off) */
float sn_lfo_now(const sn_t *u, int l);            /* the newest voice's LFO, -1..1 */


/* MPE: with it on, channels 2..16 are the notes' own - a note's bend (48 semitones), pressure and slide (CC 74) come
   on its channel; channel 1 stays for everything */
void sn_mpe(sn_t *u, int on);
void sn_note_on_ch(sn_t *u, int note, float vel, int ch);   /* ch: 1..16 (0: none) */
void sn_bend_ch(sn_t *u, float v, int ch);
void sn_pressure_ch(sn_t *u, float v, int ch);
void sn_slide(sn_t *u, int ch, float v);

#ifdef __cplusplus
}
#endif
