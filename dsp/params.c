/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 swtdr34mz (SUPERLOVA) */
/* The parameters: one table, built once - the three oscillators' blocks, the ring modulators', the noise's, the
 * filter's, the three envelopes', the two LFOs', then the rest. Each: its stable id, its name for the host, its words
 * on the Supernova's display, its kind, its default (INIT PROG), its choices. And the texts the display shows. */
#include "sn.h"
#include <math.h>
#include <stdio.h>
#include <string.h>

/* ---------------------------------------------------------------------------------- choices --- */
static const char *const OFFON[] = { "Off", "On" };
static const char *const WAVES[] = { "Saw", "Square" };
static const char *SEMIS[73];
static const char *BENDS[25];
static const char *NOTES[128];
static const char *TRANSP[49];
static char semi_txt[73][8], bend_txt[25][8], note_txt[128][8], transp_txt[49][8];
static const char *const FTYPE[] = { "Low", "Band", "High" };
static const char *const FSLOPE[] = { "12dB", "18dB", "24dB" };
static const char *const SPTYPE[] = { "Res LPF", "Res BPF", "Res HPF", "Notch", "LPF+LPF", "BPF+BPF", "HPF+HPF", "LPF+BPF", "BPF+LPF" };
static const char *const LWAVE[] = { "Square", "Saw", "Tri", "S/H" };
static const char *const LRANGE[] = { "Slow", "Normal", "Fast" };
static const char *const LTRIG[] = { "Freewheel", "Keysync", "Freesync" };
static const char *const LFADE[] = { "In", "Out" };
static const char *const LDTRIG[] = { "Multi", "Single" };
static const char *const SYNCS[SN_NSYNC] = { "Off", "32nd triplet", "32nd", "16th triplet", "16th", "8th triplet", "16th dotted", "8th",
                                             "4th triplet", "8th dotted", "4th", "2nd triplet", "4th dotted", "2nd", "1 bar",
                                             "2 bar triplet", "1 bar dotted", "2 bars", "3 bars", "4 bars" };
static const char *const ASYNCS[SN_NSYNC] = { "Internal", "32nd triplet", "32nd", "16th triplet", "16th", "8th triplet", "16th dotted", "8th",
                                              "4th triplet", "8th dotted", "4th", "2nd triplet", "4th dotted", "2nd", "1 bar",
                                              "2 bar triplet", "1 bar dotted", "2 bars", "3 bars", "4 bars" };
float sn_arp_beats(float speed, int sync)
{
    if (sync <= 0 || sync >= SN_NSYNC) return 0.0f;
    int steps = (int)lrintf((speed - 64.0f / 127.0f) * 8.0f);   /* -4 .. +4 */
    float b = SN_SYNC_BEATS[sync] * powf(2.0f, (float)-steps);
    return b < 1.0f / 48.0f ? 1.0f / 48.0f : b > 16.0f ? 16.0f : b;
}

const float SN_SYNC_BEATS[SN_NSYNC] = { 0, 1.0f / 12, 1.0f / 8, 1.0f / 6, 1.0f / 4, 1.0f / 3, 3.0f / 8, 1.0f / 2, 2.0f / 3, 3.0f / 4, 1,
                                        4.0f / 3, 1.5f, 2, 4, 16.0f / 3, 6, 8, 12, 16 };
static const char *const PTYPE[] = { "Porta", "Gliss" };
static const char *const PMODE[] = { "Lin", "Exp" };
static const char *const POLYM[] = { "Mode 1", "Mode 2" };
static const char *const OSCM[] = { "Percussive", "Ensemble" };
static const char *const GLIDE[] = { "Normal glide", "Auto glide", "2 semis down", "2 semis up", "5 semis down", "5 semis up",
                                     "7 semis down", "7 semis up", "12 semis down", "12 semis up" };
static const char *const UNIV[] = { "2 voice", "3 voice", "4 voice", "5 voice", "6 voice", "7 voice", "8 voice" };
static const char *const POLYPH[] = { "Poly", "Mono" };
static const char *const APAT[] = { "Up", "Down", "Up/Down 1", "Up/Down 2", "Order", "Random", "Chord" };
static const char *const AOCT[] = { "1 Oct", "2 Oct", "3 Oct", "4 Oct" };
static const char *const AVEL[] = { "Played", "Fixed" };
static const char *const CTYPE[] = { "Chorus/Flanger", "Phaser", "Quad chorus", "Ensemble", "Rotary" };
static const char *const CWHEEL[] = { "Off", "Rotor speed" };
static const char *const RATIO[SN_NRATIO] = { "1:1", "4:3", "3:4", "3:2", "2:3", "2:1", "1:2", "4:1", "1:4" };
const float SN_RATIO_L[SN_NRATIO] = { 1, 1, 0.75f, 1, 0.6667f, 1, 0.5f, 1, 0.25f };
const float SN_RATIO_R[SN_NRATIO] = { 1, 0.75f, 1, 0.6667f, 1, 0.5f, 1, 0.25f, 1 };
static const char *const RTYPE[] = { "Dry chamber", "Small room", "Medium room", "Large room", "Large type 2", "Concert hall", "Gated", "Reverse" };
static const char *const RESPONSE[] = { "Superlova", "Supernova II" };
static const char *const PANT[] = { "Off", "Autopan", "Tremolo" };
static const char *const VOICES[] = { "8", "12", "16", "24", "32" };
static const char *const VCURVE[] = { "Soft", "Normal", "Hard", "Fixed" };
static const char *const SRCN[NSRC] = { "LFO1", "LFO2", "ENV2", "ENV3", "Wheel" };
static const char *const SRCID[NSRC] = { "lfo1", "lfo2", "env2", "env3", "wheel" };
static const char *const DSTN[NDST] = { "mix", "pitch", "width", "sync", "hardness" };

#define U 0.5f
#define MID (64.0f / 127.0f)

/* --------------------------------------------------------------------------------- the table --- */
static sn_param_t table[SN_NPARAM];
static char ids[SN_NPARAM][32], names[SN_NPARAM][64], disp[SN_NPARAM][64];
static int built = 0;

static void set(int p, const char *id, const char *name, const char *display, int kind, float def, const char *const *ch, int count)
{
    snprintf(ids[p], sizeof ids[p], "%s", id);
    snprintf(names[p], sizeof names[p], "%s", name);
    snprintf(disp[p], sizeof disp[p], "%s", display);
    for (char *c = names[p]; *c; c++) if (*c >= 'a' && *c <= 'z') *c = (char)(*c - 32);
    table[p].id = ids[p]; table[p].name = names[p]; table[p].display = disp[p];
    table[p].kind = (uint8_t)kind; table[p].def = def; table[p].choice = ch; table[p].count = (uint8_t)count;
}
#define UNI(p, id, nm, ds, d) set(p, id, nm, ds, PK_UNI, d, 0, 0)
#define BI(p, id, nm, ds, d) set(p, id, nm, ds, PK_BI, sn_from_bip(d), 0, 0)
#define CH(p, id, nm, ds, c, d) set(p, id, nm, ds, PK_CHOICE, d, c, (int)(sizeof c / sizeof c[0]))
#define CHN(p, id, nm, ds, c, n, d) set(p, id, nm, ds, PK_CHOICE, d, c, n)
#define SW(p, id, nm, ds, d) set(p, id, nm, ds, PK_SWITCH, d, OFFON, 2)

static void build(void)
{
    if (built) return;
    for (int i = 0; i < 73; i++) { snprintf(semi_txt[i], 8, "%+d", i - 36); SEMIS[i] = semi_txt[i]; }
    for (int i = 0; i < 25; i++) { snprintf(bend_txt[i], 8, "%+d", i - 12); BENDS[i] = bend_txt[i]; }
    for (int i = 0; i < 49; i++) { snprintf(transp_txt[i], 8, "%+d", i - 24); TRANSP[i] = transp_txt[i]; }
    static const char *const NN[12] = { "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B" };
    for (int i = 0; i < 128; i++) { snprintf(note_txt[i], 8, "%s%d", NN[i % 12], i / 12 - 2); NOTES[i] = note_txt[i]; }

    char id[32], nm[64], ds[64];
    for (int o = 0; o < SN_NOSC; o++) {
        int n = o + 1;
#define OID(s) (snprintf(id, sizeof id, "o%d_%s", n, s), id)
#define ONM(s) (snprintf(nm, sizeof nm, "Osc %d %s", n, s), nm)
#define ODS(s) (snprintf(ds, sizeof ds, "Osc %d %s", n, s), ds)
        CH(P_OSC(o, OP_WAVE), OID("wave"), ONM("wave"), ODS("waveform"), WAVES, WAVE_SAW);
        CHN(P_OSC(o, OP_SEMI), OID("semi"), ONM("oct/semi"), ODS("oct/semi"), SEMIS, 73, 36);
        BI(P_OSC(o, OP_CENTS), OID("cents"), ONM("cents"), ODS("cents"), 0);
        UNI(P_OSC(o, OP_MIX), OID("mix"), ONM("mix level"), ODS("mix level"), o == 0 ? 1.0f : 0.0f);
        UNI(P_OSC(o, OP_PITCH), OID("pitch"), ONM("pitch level"), ODS("pitch level"), 1.0f);
        BI(P_OSC(o, OP_WIDTH), OID("width"), ONM("width level"), ODS("width level"), 0);
        UNI(P_OSC(o, OP_SYNC), OID("sync"), ONM("sync level"), ODS("sync level"), 0.0f);
        UNI(P_OSC(o, OP_HARD), OID("hard"), ONM("hardness level"), ODS("hardness"), 1.0f);
        for (int d = 0; d < NDST; d++)
            for (int s = 0; s < NSRC; s++) {
                char a[24], b[40];
                snprintf(a, sizeof a, "%s_%s", d == DST_HARD ? "hard" : DSTN[d], SRCID[s]);
                snprintf(b, sizeof b, "%s %s", DSTN[d], SRCN[s]);
                BI(P_OSC(o, OP_MOD + d * NSRC + s), OID(a), ONM(b), ODS(b), 0);
            }
        BI(P_OSC(o, OP_MW_LFO), OID("mw_lfo"), ONM("MWheel LFO amt"), "MWheel LFO amt", 0);
        BI(P_OSC(o, OP_AT_LFO), OID("at_lfo"), ONM("ATouch LFO amt"), "ATouch LFO amt", 0);
        UNI(P_OSC(o, OP_FORMANT), OID("formant"), ONM("formant width"), "Formant width", 0.0f);
        BI(P_OSC(o, OP_SKEW), OID("skew"), ONM("sync skew"), "Sync skew", 0);
        UNI(P_OSC(o, OP_SYNC_KF), OID("sync_kf"), ONM("sync key follow"), "Sync key follow", 1.0f);
        CHN(P_OSC(o, OP_BEND), OID("bend"), ONM("pitch bend range"), "Pitch bend range", BENDS, 25, 14);
#undef OID
#undef ONM
#undef ODS
    }
    for (int r = 0; r < 2; r++) {
        const char *rn = r ? "2*3" : "1*3", *ri = r ? "r23" : "r13";
        snprintf(id, sizeof id, "%s_mix", ri); snprintf(nm, sizeof nm, "Ring %s mix level", rn); snprintf(ds, sizeof ds, "Ring %s mix level", rn);
        UNI(P_RING(r, RP_MIX), id, nm, ds, 0.0f);
        for (int s = 0; s < NSRC; s++) {
            snprintf(id, sizeof id, "%s_mix_%s", ri, SRCID[s]); snprintf(nm, sizeof nm, "Ring %s mix %s", rn, SRCN[s]);
            snprintf(ds, sizeof ds, "Ring %s mix %s", rn, SRCN[s]);
            BI(P_RING(r, RP_MOD + s), id, nm, ds, 0);
        }
        snprintf(id, sizeof id, "%s_fm", ri); snprintf(nm, sizeof nm, "%s FM", rn); snprintf(ds, sizeof ds, "%s FM (osc 3 > osc %d)", rn, r + 1);
        SW(P_RING(r, RP_FM), id, nm, ds, 0);
    }
    UNI(P_NOISE(NP_MIX), "n_mix", "Noise mix level", "Noise mix level", 0.0f);
    UNI(P_NOISE(NP_HARD), "n_hard", "Noise hardness", "Noise hardness", 1.0f);
    for (int s = 0; s < NSRC; s++) {
        snprintf(id, sizeof id, "n_mix_%s", SRCID[s]); snprintf(nm, sizeof nm, "Noise mix %s", SRCN[s]);
        BI(P_NOISE(NP_MOD_MIX + s), id, nm, nm, 0);
        snprintf(id, sizeof id, "n_hard_%s", SRCID[s]); snprintf(nm, sizeof nm, "Noise hardness %s", SRCN[s]);
        BI(P_NOISE(NP_MOD_HARD + s), id, nm, nm, 0);
    }
    SW(P_NOISE(NP_FM), "n_fm", "Noise FM", "Noise FM (noise > osc 1)", 0);

    CH(P_FILT(FP_TYPE), "f_type", "Filter type", "Filter type", FTYPE, FT_LOW);
    CH(P_FILT(FP_SLOPE), "f_slope", "Filter slope", "Filter slope", FSLOPE, FS_24);
    SW(P_FILT(FP_SPECIAL), "f_special", "Filter special", "Special filter", 0);
    CH(P_FILT(FP_SPTYPE), "f_sptype", "Special filter type", "Filter type", SPTYPE, SP_RES_LPF);
    UNI(P_FILT(FP_WIDTH), "f_width", "Filter width", "Filter width", 24.0f / 127.0f);
    UNI(P_FILT(FP_FREQ), "f_freq", "Filter frequency", "Filter frequency", 1.0f);
    UNI(P_FILT(FP_RES), "f_res", "Filter resonance", "Filter resonance", 0.0f);
    UNI(P_FILT(FP_DRIVE), "f_drive", "Filter overdrive", "Filter overdrive", 0.0f);
    UNI(P_FILT(FP_QNORM), "f_qnorm", "Filter Q normalise", "Q normalise", 64.0f / 127.0f);
    UNI(P_FILT(FP_TRACK), "f_track", "Filter key track", "Filter key track", 64.0f / 127.0f);
    for (int s = 0; s < NSRC; s++) {
        snprintf(id, sizeof id, "f_freq_%s", SRCID[s]); snprintf(nm, sizeof nm, "Filter freq %s", SRCN[s]);
        BI(P_FILT(FP_MOD_FREQ + s), id, nm, nm, 0);
        snprintf(id, sizeof id, "f_res_%s", SRCID[s]); snprintf(nm, sizeof nm, "Filter reso/width %s", SRCN[s]);
        BI(P_FILT(FP_MOD_RES + s), id, nm, nm, 0);
    }
    BI(P_FILT(FP_FQ_MW_LFO2), "f_fq_mw_lfo2", "Filter freq MWheel LFO2", "Fq Mwh LFO2 amt", 0);
    BI(P_FILT(FP_RES_MW_LFO2), "f_res_mw_lfo2", "Filter res MWheel LFO2", "Res Mwh LFO2 amt", 0);
    BI(P_FILT(FP_FQ_AT_LFO2), "f_fq_at_lfo2", "Filter freq ATouch LFO2", "Fq AT LFO2 amt", 0);
    BI(P_FILT(FP_RES_AT_LFO2), "f_res_at_lfo2", "Filter res ATouch LFO2", "Res AT LFO2 amt", 0);
    BI(P_FILT(FP_FQ_AT), "f_fq_at", "Filter freq ATouch", "Fq AT amt", 0);
    BI(P_FILT(FP_RES_AT), "f_res_at", "Filter res ATouch", "Res AT amt", 0);
    BI(P_FILT(FP_CURVE), "f_curve", "Overdrive curve", "Overdrive curve", 0);
    SW(P_FILT(FP_BYPASS), "f_bypass", "Oscs filter bypass", "Oscs filt bypass", 0);

    for (int e = 0; e < SN_NENV; e++) {
        int n = e + 1;
#define EID(s) (snprintf(id, sizeof id, "e%d_%s", n, s), id)
#define ENM(s) (snprintf(nm, sizeof nm, "Env %d %s", n, s), nm)
        UNI(P_ENV(e, EP_A), EID("a"), ENM("attack"), nm, 0.0f);
        UNI(P_ENV(e, EP_D), EID("d"), ENM("decay"), nm, 64.0f / 127.0f);
        UNI(P_ENV(e, EP_S), EID("s"), ENM("sustain"), nm, e == 0 ? 1.0f : 0.0f);
        UNI(P_ENV(e, EP_R), EID("r"), ENM("release"), nm, 20.0f / 127.0f);
        BI(P_ENV(e, EP_VEL), EID("vel"), ENM("velocity"), nm, e == 0 ? 0 : 0);
        UNI(P_ENV(e, EP_DELAY), EID("delay"), ENM("delay"), nm, 0.0f);
        BI(P_ENV(e, EP_TRACK), EID("track"), ENM("key track"), nm, 0);
        SW(P_ENV(e, EP_MULTI), EID("multi"), ENM("multi trigger"), nm, 1);
        UNI(P_ENV(e, EP_REPEAT), EID("repeat"), ENM("A-D repeat"), nm, 0.0f);
        BI(P_ENV(e, EP_SRATE), EID("srate"), ENM("sust rate"), nm, 0);
        UNI(P_ENV(e, EP_STIME), EID("stime"), ENM("sust time"), nm, 1.0f);
        BI(P_ENV(e, EP_LTRACK), EID("ltrack"), ENM("lev track"), nm, 0);
        CHN(P_ENV(e, EP_LNOTE), EID("lnote"), ENM("lev note"), nm, NOTES, 128, 60);
#undef EID
#undef ENM
    }
    for (int l = 0; l < SN_NLFO; l++) {
        int n = l + 1;
#define LID(s) (snprintf(id, sizeof id, "l%d_%s", n, s), id)
#define LNM(s) (snprintf(nm, sizeof nm, "LFO %d %s", n, s), nm)
        CH(P_LFO(l, LP_WAVE), LID("wave"), LNM("wave"), nm, LWAVE, LW_TRI);
        CH(P_LFO(l, LP_RANGE), LID("range"), LNM("range"), nm, LRANGE, LR_NORMAL);
        UNI(P_LFO(l, LP_SPEED), LID("speed"), LNM("speed"), nm, 64.0f / 127.0f);
        UNI(P_LFO(l, LP_DELAY), LID("delay"), LNM("delay"), nm, 0.0f);
        UNI(P_LFO(l, LP_SLEW), LID("slew"), LNM("slew amount"), "LFO slew amount", 0.0f);
        BI(P_LFO(l, LP_ENV3SPD), LID("env3spd"), LNM("ENV 3 speed mod"), "ENV 3 speed mod", 0);
        BI(P_LFO(l, LP_MWSPD), LID("mwspd"), LNM("MWh speed mod"), "MWh speed mod", 0);
        BI(P_LFO(l, LP_ATSPD), LID("atspd"), LNM("AT speed mod"), "AT speed mod", 0);
        CH(P_LFO(l, LP_SYNC), LID("sync"), LNM("sync"), "Sync", SYNCS, 0);
        CH(P_LFO(l, LP_TRIG), LID("trig"), LNM("triggering"), "Triggering", LTRIG, LT_FREEWHEEL);
        CH(P_LFO(l, LP_FADE), LID("fade"), LNM("delay fade"), "Delay fade", LFADE, 0);
        CH(P_LFO(l, LP_DTRIG), LID("dtrig"), LNM("delay trigger"), "Delay trigger", LDTRIG, 0);
#undef LID
#undef LNM
    }
    UNI(P_LEVEL, "level", "Program level", "Program level", 100.0f / 127.0f);
    BI(P_ENV1_MW, "e1_mw", "Env 1 MWheel", "Env 1 Mwheel", 0);
    BI(P_ENV1_AT, "e1_at", "Env 1 ATouch", "Env 1 Atouch", 0);
    UNI(P_PORTA, "porta", "Portamento", "Portamento", 0.0f);
    CH(P_PORTA_TYPE, "porta_type", "Porta type", "Porta type", PTYPE, 0);
    CH(P_PORTA_MODE, "porta_mode", "Porta mode", "Porta mode", PMODE, 1);
    CH(P_POLY_MODE, "poly_mode", "Poly mode", "Poly mode", POLYM, 0);
    CH(P_OSC_MODE, "osc_mode", "Osc mode", "Osc mode", OSCM, 1);
    CH(P_GLIDE, "glide", "Glide type", "Glide type", GLIDE, GL_NORMAL);
    SW(P_UNISON, "unison", "Unison", "Unison", 0);
    CH(P_UNI_VOICES, "uni_voices", "Unison mode", "Unison mode", UNIV, 0);
    UNI(P_UNI_DETUNE, "uni_detune", "Unison detune", "Unison detune", 8.0f / 127.0f);
    UNI(P_DRIFT, "drift", "VCO drift", "VCO drift", 24.0f / 127.0f);
    UNI(P_PHASE, "phase", "Osc start phase", "Osc start phase", 0.0f);
    CH(P_POLYPHONY, "polyphony", "Polyphony", "Polyphony", POLYPH, PY_POLY);

    SW(P_ARP_ON, "arp_on", "Arp on", "Arpeggiator", 0);
    SW(P_ARP_LATCH, "arp_latch", "Arp latch", "Arp latch", 0);
    SW(P_ARP_MUTE, "arp_mute", "Arp mute", "Arp mute", 0);
    SW(P_ARP_KEYSYNC, "arp_keysync", "Arp key sync", "Arp key sync", 1);
    UNI(P_ARP_SPEED, "arp_speed", "Arp speed", "Arp speed", 64.0f / 127.0f);
    UNI(P_ARP_GATE, "arp_gate", "Arp gate time", "Arp gate time", 64.0f / 127.0f);
    CH(P_ARP_PATTERN, "arp_pattern", "Arp pattern", "Pattern", APAT, AP_UP);
    CH(P_ARP_OCT, "arp_oct", "Arp octaves", "Octaves", AOCT, 0);
    CH(P_ARP_SYNC, "arp_sync", "Arp sync", "Sync", ASYNCS, 4);
    CH(P_ARP_VEL, "arp_vel", "Arp velocity", "Velocity", AVEL, 0);

    UNI(P_DIST, "dist", "Distortion", "Distortion", 0.0f);
    UNI(P_DIST_OUT, "dist_out", "Distortion output level", "Output level", 100.0f / 127.0f);
    BI(P_DIST_COMP, "dist_comp", "Distortion gain compensate", "Gain compensate", 0);
    BI(P_EQ_BASS, "eq_bass", "EQ bass", "EQ bass", 0);
    BI(P_EQ_TREBLE, "eq_treble", "EQ treble", "EQ treble", 0);
    BI(P_COMB, "comb", "Comb boost", "Comb boost", 0);
    UNI(P_COMB_FREQ, "comb_freq", "Comb frequency", "Comb frequency", 69.0f / 127.0f);
    UNI(P_COMB_SPEED, "comb_speed", "Comb speed", "Comb speed", 20.0f / 127.0f);
    UNI(P_COMB_DEPTH, "comb_depth", "Comb depth", "Comb depth", 0.0f);
    BI(P_COMB_SPREAD, "comb_spread", "Comb spread", "Comb spread", 0);
    BI(P_COMB_FREQ_WH, "comb_freq_wh", "Comb freq wheel", "Comb freq wheel", 0);
    BI(P_COMB_BOOST_WH, "comb_boost_wh", "Comb boost wheel", "Comb boost wheel", 0);
    UNI(P_CHO, "cho", "Chorus level", "Chorus level", 0.0f);
    CH(P_CHO_TYPE, "cho_type", "Chorus type", "Chorus type", CTYPE, CT_CHORUS);
    UNI(P_CHO_SPEED, "cho_speed", "Chorus speed", "Chorus speed", 20.0f / 127.0f);
    UNI(P_CHO_DEPTH, "cho_depth", "Chorus mod depth", "Mod depth", 32.0f / 127.0f);
    BI(P_CHO_FB, "cho_fb", "Chorus feedback", "Feedback", 0);
    UNI(P_CHO_DELAY, "cho_delay", "Chorus delay", "Delay", 32.0f / 127.0f);
    BI(P_CHO_SHAPE, "cho_shape", "Chorus LFO waveshape", "LFO waveshape", 0);
    UNI(P_CHO_SPEED2, "cho_speed2", "Rotor speed 2", "Speed 2", 80.0f / 127.0f);
    UNI(P_CHO_INERTIA, "cho_inertia", "Rotor inertia", "Inertia", 32.0f / 127.0f);
    UNI(P_CHO_WIDTH, "cho_width", "Chorus stereo width", "Stereo width", 100.0f / 127.0f);
    CH(P_CHO_WHEEL, "cho_wheel", "Chorus wheel mode", "Wheel mode", CWHEEL, 0);
    UNI(P_DLY, "dly", "Delay level", "Delay level", 0.0f);
    UNI(P_DLY_TIME, "dly_time", "Delay time", "Delay time", 64.0f / 127.0f);
    CH(P_DLY_SYNC, "dly_sync", "Delay sync", "Sync", SYNCS, 0);
    UNI(P_DLY_FB, "dly_fb", "Delay feedback", "Feedback", 40.0f / 127.0f);
    CH(P_DLY_RATIO, "dly_ratio", "Delay ratio", "Delay ratio", RATIO, 0);
    UNI(P_DLY_WIDTH, "dly_width", "Delay stereo width", "Stereo width", 64.0f / 127.0f);
    UNI(P_DLY_DAMP, "dly_damp", "Delay HF damp", "Delay HF damp", 20.0f / 127.0f);
    BI(P_DLY_WHEEL, "dly_wheel", "Delay wheel", "Delay wheel", 0);
    UNI(P_REV, "rev", "Reverb level", "Reverb level", 0.0f);
    CH(P_REV_TYPE, "rev_type", "Reverb type", "Reverb type", RTYPE, RT_LARGE);
    UNI(P_REV_DECAY, "rev_decay", "Reverb decay", "Decay time", 64.0f / 127.0f);
    UNI(P_REV_EARLY, "rev_early", "Reverb early ref level", "Early ref level", 48.0f / 127.0f);
    UNI(P_REV_DAMP, "rev_damp", "Reverb HF damp", "Reverb HF damp", 20.0f / 127.0f);
    BI(P_REV_WHEEL, "rev_wheel", "Reverb wheel", "Reverb wheel", 0);
    BI(P_PAN, "pan", "Pan", "Pan position", 0);
    CH(P_PAN_TYPE, "pan_type", "Pan type", "Pan type", PANT, PT_OFF);
    UNI(P_PAN_SPEED, "pan_speed", "Pan speed", "Pan speed", 40.0f / 127.0f);
    UNI(P_PAN_DEPTH, "pan_depth", "Pan depth", "Pan depth", 80.0f / 127.0f);

    UNI(P_VCM, "vcm", "VCM", "VCM", 0.0f);
    CH(P_RESPONSE, "response", "Response", "Response (the knobs' curves)", RESPONSE, 0);
    UNI(P_DRY, "dry", "Dry level", "Dry level", 1.0f);
    CH(P_VOICES, "voices", "Voices", "Polyphony (voices)", VOICES, 2);
    BI(P_TUNE, "tune", "Master tune", "Master tune", 0);
    CH(P_VEL_CURVE, "vel_curve", "Velocity curve", "Velocity curve", VCURVE, 1);
    UNI(P_VOLUME, "volume", "Master volume", "Master volume", 100.0f / 127.0f);
    CHN(P_TRANSPOSE, "transpose", "Transpose", "Transpose", TRANSP, 49, 24);
    built = 1;
}

const sn_param_t *sn_param_info(int p)
{
    if (p < 0 || p >= SN_NPARAM) return 0;
    build();
    return &table[p];
}

float sn_param_max(int p)
{
    const sn_param_t *i = sn_param_info(p);
    if (!i) return 1;
    return i->kind == PK_CHOICE ? (float)(i->count - 1) : 1.0f;
}

int sn_param_find(const char *id)
{
    build();
    for (int i = 0; i < SN_NPARAM; i++) if (!strcmp(table[i].id, id)) return i;
    return -1;
}

int sn_available(int p) { (void)p; return 1; }

/* --------------------------------------------------------------------------------- the texts --- */
void sn_value_text(int p, float v, char *out, int len)
{
    const sn_param_t *d = sn_param_info(p);
    if (!d) { snprintf(out, (size_t)len, "?"); return; }
    if (d->kind == PK_CHOICE || d->kind == PK_SWITCH) {
        int k = (int)lroundf(v), n = d->count;
        k = k < 0 ? 0 : k >= n ? n - 1 : k;
        if (p >= P_OSC(0, 0) && p < P_RING(0, 0) && (p - P_OSC(0, 0)) % OP_COUNT == OP_SEMI) {
            int s = k - 36, oc = s >= 0 ? s / 12 : -((-s + 11) / 12), se = s - oc * 12;
            snprintf(out, (size_t)len, "Oct %+d Semi %+d", oc, se);
            return;
        }
        snprintf(out, (size_t)len, "%s", d->choice[k]);
        return;
    }
    int i = sn_u127(v);
    if (p >= P_ENV(0, 0) && p < P_ENV(SN_NENV, 0)) {
        int ep = (p - P_ENV(0, 0)) % EP_COUNT;
        if (ep == EP_STIME && i == 127) { snprintf(out, (size_t)len, "Key"); return; }
        if (ep == EP_REPEAT && i == 0) { snprintf(out, (size_t)len, "Off"); return; }
        if (ep == EP_REPEAT && i == 127) { snprintf(out, (size_t)len, "Inf"); return; }
        if (ep == EP_DELAY && i == 0) { snprintf(out, (size_t)len, "Off"); return; }
    }
    if (d->kind == PK_BI) snprintf(out, (size_t)len, "%+03d", i - 64);
    else snprintf(out, (size_t)len, "%03d", i);
}
