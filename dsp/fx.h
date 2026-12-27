/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 swtdr34mz (SUPERLOVA) */
/* The Supernova's seven effects, one after the other: DISTORTION, EQ (bass, treble), COMB FILTER (its frequency
 * swept by its own LFO), CHORUS / FLANGER, PHASER, QUAD CHORUS, ENSEMBLE or ROTARY speaker, DELAY (two lines, their
 * ratio, the host's tempo), REVERB (eight kinds of room, from a dry chamber to a concert hall, gated, reverse),
 * PAN / TREMOLO. Each reads its parameters straight from the program's. */
#pragma once
#include <stdint.h>

typedef struct { float b0, b1, b2, a1, a2, z1, z2; } sn_bq_t;

typedef struct {
    float sr;
    /* eq */
    sn_bq_t eq[2][2]; float eq_bass, eq_treble;
    /* comb */
    float *comb[2]; int combn, combw; float comb_ph, comb_g;
    /* chorus family */
    float *cho[2]; int chon, chow; float cho_ph, cho_ph2, cho_fb[2], cho_lp[2];
    float ap_z[2][6]; float rot_horn, rot_drum, rot_hs, rot_ds, rot_xl[2];
    float cho_mix;
    /* delay */
    float *dly[2]; int dlyn, dlyw; float dly_lp[2], dly_t[2], dly_dip[2], dly_mix;
    /* reverb */
    float *pre; int pren, prew;
    float *er; int ern, erw;
    float *ap[4]; int apn[4], apw[4];
    float *dl[8]; int dln[8], dlw[8]; float dl_lp[8], mod_ph[8];
    float in_lp, gate_env, rev_mix, rev_hold;
    /* pan */
    float pan_ph, pan_s;
    float dist_s, comb_s;
} sn_fx_t;

int sn_fx_init(sn_fx_t *f, float sr);              /* 0: no memory */
void sn_fx_free(sn_fx_t *f);
void sn_fx_clear(sn_fx_t *f);
/* pv: the program's parameters; wheel 0..1; l, r in place */
void sn_fx_run(sn_fx_t *f, const float *pv, float bpm, float wheel, float *l, float *r, int n);
