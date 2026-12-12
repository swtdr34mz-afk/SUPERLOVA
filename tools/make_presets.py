#!/usr/bin/env python3
# SPDX-License-Identifier: MPL-2.0
# Copyright (C) 2026 swtdr34mz (SUPERLOVA)
"""The factory programs, written the Supernova's way (a knob 000..127, a bipolar one -64..+63, a choice by its name),
made into dsp/presets.c:   python3 tools/make_presets.py > dsp/presets.c
tools/levels.json (tools/calibrate.sh) sets each program's PROGRAM LEVEL so they all play about as loud."""
import json, os, subprocess, sys, tempfile

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))

def table():
    exe = os.path.join(tempfile.gettempdir(), "superlova_params_dump")
    subprocess.run(["cc", "-O1", "-o", exe, os.path.join(ROOT, "tools/params_dump.c"), os.path.join(ROOT, "dsp/params.c"), "-lm"], check=True)
    return {p["id"]: p for p in json.loads(subprocess.run([exe], capture_output=True, text=True, check=True).stdout)}

T = table()
PRESETS = []

def norm(pid, v):
    p = T[pid]
    k = p["kind"]
    if k == 0: return max(0, min(127, int(v))) / 127.0
    if k == 1: return (max(-64, min(63, int(v))) + 64) / 127.0
    if k == 3: return 1.0 if v else 0.0
    if isinstance(v, str):
        if v not in p["choices"]: raise SystemExit(f"{pid}: no choice '{v}' in {p['choices']}")
        return float(p["choices"].index(v))
    return float(v)

def prog(name, cat, *parts, **kv):
    d = {}
    for part in parts: d.update(part)
    d.update(kv)
    for k in d:
        if k not in T: raise SystemExit(f"{name}: no parameter '{k}'")
    PRESETS.append((name, cat, d))

# ------------------------------------------------------------------------------------------- builders ---
SRC = {"lfo1": "lfo1", "lfo2": "lfo2", "env2": "env2", "env3": "env3", "wheel": "wheel"}

def osc(n, wave="Saw", semi=0, cents=0, mix=127, width=0, sync=0, hard=127, pitch=127, **x):
    d = {f"o{n}_wave": wave, f"o{n}_semi": f"{semi:+d}", f"o{n}_cents": cents, f"o{n}_mix": mix, f"o{n}_width": width,
         f"o{n}_sync": sync, f"o{n}_hard": hard, f"o{n}_pitch": pitch}
    for k, v in x.items(): d[f"o{n}_{k}"] = v
    return d

def off(n): return {f"o{n}_mix": 0}

def filt(type="Low", slope="24dB", freq=127, res=0, drive=0, qnorm=64, track=64, **mods):
    d = {"f_type": type, "f_slope": slope, "f_freq": freq, "f_res": res, "f_drive": drive, "f_qnorm": qnorm, "f_track": track}
    for k, v in mods.items(): d[f"f_{k}"] = v
    return d

def special(t, width=24, freq=80, res=40, **mods):
    d = {"f_special": 1, "f_sptype": t, "f_width": width, "f_freq": freq, "f_res": res}
    for k, v in mods.items(): d[f"f_{k}"] = v
    return d

def env(n, a=0, d=64, s=127, r=20, vel=0, **x):
    e = {f"e{n}_a": a, f"e{n}_d": d, f"e{n}_s": s, f"e{n}_r": r, f"e{n}_vel": vel}
    for k, v in x.items(): e[f"e{n}_{k}"] = v
    return e

def lfo(n, wave="Tri", speed=64, range="Normal", delay=0, **x):
    d = {f"l{n}_wave": wave, f"l{n}_speed": speed, f"l{n}_range": range, f"l{n}_delay": delay}
    for k, v in x.items(): d[f"l{n}_{k}"] = v
    return d

def rev(level, type="Large room", decay=64, damp=20, early=48): return {"rev": level, "rev_type": type, "rev_decay": decay, "rev_damp": damp, "rev_early": early}
def dly(level, time=64, sync="Off", fb=40, ratio="1:1", width=64, damp=20): return {"dly": level, "dly_time": time, "dly_sync": sync, "dly_fb": fb, "dly_ratio": ratio, "dly_width": width, "dly_damp": damp}
def cho(level, type="Chorus/Flanger", speed=20, depth=32, fb=0, delay=32, width=100, **x):
    d = {"cho": level, "cho_type": type, "cho_speed": speed, "cho_depth": depth, "cho_fb": fb, "cho_delay": delay, "cho_width": width}
    for k, v in x.items(): d[f"cho_{k}"] = v
    return d
def uni(voices, detune): return {"unison": 1, "uni_voices": f"{voices} voice", "uni_detune": detune}

# ---------------------------------------------------------------------------------------------- INIT ---
prog("Init Prog",
     "INIT",
     drift=0)

# --------------------------------------------------------------------------------------------- PADS ---
prog("Lavalampe Pad",
     "PADS",
     osc(1, cents=-9),
     osc(2, cents=8),
     osc(3, semi=-12, mix=90, cents=3),
     uni(3, 18),
     filt(freq=58, res=22, track=40, freq_env2=16, freq_lfo2=4),
     env(1, a=58, d=80, s=112, r=82, vel=16),
     env(2, a=70, d=96, s=40, r=80),
     lfo(2, speed=28),
     cho(70, "Ensemble", speed=30, depth=70),
     rev(62, "Concert hall", decay=80),
     dly(16, sync="4th dotted", fb=46, ratio="4:3"),
     drift=40,
     level=100)
prog("Lime Strings",
     "PADS",
     osc(1, "Square", width=10, cents=-6, width_lfo1=34),
     osc(2, cents=6),
     osc(3, "Square", semi=12, mix=70, width=-8, width_lfo1=-28),
     filt(slope="12dB", freq=70, res=8, track=70, freq_env2=10),
     env(1, a=50, d=70, s=118, r=76, vel=10),
     env(2, a=60, d=90, s=50, r=70),
     lfo(1, speed=36),
     lfo(2, speed=30, delay=60),
     cho(80, "Ensemble", speed=26, depth=80),
     rev(58, "Concert hall", decay=76),
     o1_pitch_lfo2=4,
     o2_pitch_lfo2=4,
     drift=48)
prog("Glass Formants",
     "PADS",
     osc(1, "Square", sync=34, formant=60, sync_env3=22, hard=110),
     osc(2, semi=12, mix=60, sync=20, formant=40, skew=18),
     off(3),
     special("BPF+BPF", width=30, freq=78, res=56, res_lfo2=18),
     env(1, a=40, d=80, s=100, r=90, vel=20),
     env(3, a=90, d=100, s=30, r=80),
     lfo(2, speed=22),
     rev(70, "Large type 2", decay=90),
     dly(24, sync="8th dotted", fb=50, ratio="3:4"),
     cho(40, "Quad chorus", depth=50))
prog("Ice Choir",
     "PADS",
     osc(1, cents=-5),
     osc(2, cents=5, sync=12),
     osc(3, semi=12, mix=50, hard=60),
     {"n_mix": 30, "n_hard": 70},
     special("BPF+BPF", width=36, freq=72, res=70, res_lfo1=10, freq_lfo2=4),
     env(1, a=64, d=80, s=118, r=86),
     lfo(1, speed=18),
     lfo(2, speed=40, delay=70),
     cho(60, "Ensemble", depth=60),
     rev(80, "Concert hall", decay=96, damp=40),
     o1_pitch_lfo2=5,
     o2_pitch_lfo2=5)
prog("Sweep Horizon",
     "PADS",
     osc(1, cents=-12),
     osc(2, cents=11),
     osc(3, "Square", semi=-12, mix=80),
     uni(2, 22),
     filt(freq=44, res=60, track=50, freq_lfo2=26, freq_env2=12),
     lfo(2, speed=10, range="Slow"),
     env(1, a=70, d=80, s=120, r=86),
     env(2, a=80, d=100, s=60, r=90),
     rev(64, "Large type 2", decay=88),
     dly(28, sync="4th", fb=54, width=110))
prog("Analog Dream",
     "PADS",
     osc(1, cents=-4),
     osc(2, "Square", semi=-12, width=14, width_lfo1=20, mix=96),
     osc(3, cents=7, mix=100),
     filt(slope="18dB", freq=62, res=26, freq_env2=20),
     env(1, a=46, d=80, s=110, r=78, vel=20),
     env(2, a=50, d=90, s=56, r=70, vel=18),
     lfo(1, speed=30),
     cho(50, "Chorus/Flanger", speed=18, depth=48, width=110),
     rev(56, "Large room", decay=80),
     drift=80)
prog("Comb Drone",
     "PADS",
     osc(1, semi=-12),
     osc(2, semi=-12, cents=9),
     osc(3, semi=7, mix=70),
     filt(freq=82, res=12),
     env(1, a=80, d=90, s=127, r=100),
     {"comb": 44, "comb_freq": 60, "comb_speed": 14, "comb_depth": 50, "comb_spread": 20},
     rev(84, "Concert hall", decay=110, damp=30),
     cho(40, "Phaser", speed=10, depth=60, fb=30))

# -------------------------------------------------------------------------------------------- LEADS ---
prog("Trance Lead",
     "LEADS",
     osc(1, cents=0),
     osc(2, semi=12, mix=70, cents=-6),
     off(3),
     uni(7, 40),
     filt(slope="12dB", freq=96, res=14, freq_env2=10),
     env(1, a=0, d=70, s=110, r=40, vel=20),
     env(2, a=0, d=60, s=50, r=40),
     dly(40, sync="8th dotted", fb=56, ratio="4:3", width=110),
     rev(44, "Large room", decay=70),
     level=96)
prog("Sync Screamer",
     "LEADS",
     osc(1, sync=40, sync_env3=34, sync_wheel=30),
     osc(2, "Square", semi=-12, mix=70, width=20),
     off(3),
     filt(freq=88, res=30, drive=40, freq_env2=18),
     env(1, a=0, d=60, s=118, r=32, vel=20),
     env(2, d=60, s=60),
     env(3, a=10, d=70, s=20, r=40),
     lfo(1, speed=70, delay=50),
     dly(34, sync="8th", fb=44),
     rev(30, "Medium room"),
     o1_pitch_lfo1=4,
     o2_pitch_lfo1=4,
     polyphony="Mono",
     porta=30,
     glide="Auto glide",
     dist=20)
prog("Skew Lead",
     "LEADS",
     osc(1, "Square", skew=28, formant=30, sync=18, sync_lfo2=12),
     osc(2, cents=8, skew=-20),
     off(3),
     filt(slope="18dB", freq=84, res=34, freq_env2=20),
     env(1, a=4, d=70, s=110, r=34),
     env(2, d=54, s=40),
     lfo(1, speed=68, delay=60),
     lfo(2, speed=30),
     dly(30, sync="4th triplet", fb=40),
     rev(36, "Large room"),
     o1_pitch_lfo1=5,
     o2_pitch_lfo1=5,
     polyphony="Mono",
     porta=22)
prog("Mono Portamento",
     "LEADS",
     osc(1, "Square", width=-10),
     osc(2, cents=10),
     off(3),
     filt(freq=60, res=56, freq_env2=26),
     env(1, d=70, s=116, r=30, vel=24),
     env(2, d=58, s=46, r=30, vel=20),
     dly(30, sync="8th", fb=36),
     rev(30, "Medium room"),
     polyphony="Mono",
     porta=46,
     porta_mode="Exp",
     glide="Normal glide",
     e1_multi=0,
     e2_multi=0)
prog("Hardness Flute",
     "LEADS",
     osc(1, hard=10, hard_env3=24),
     off(2),
     off(3),
     {"n_mix": 34, "n_hard": 96, "n_mix_env3": 20},
     filt(freq=110, res=0),
     env(1, a=26, d=60, s=118, r=36, vel=30),
     env(3, a=10, d=50, s=0, r=20),
     lfo(1, speed=66, delay=74),
     rev(52, "Large room", decay=74),
     dly(18, sync="8th dotted", fb=30),
     o1_pitch_lfo1=5,
     o1_at_lfo=30)
prog("Ring Bell Lead",
     "LEADS",
     osc(1, hard=70),
     osc(3, semi=19, cents=6, mix=0, hard=90),
     off(2),
     {"r13_mix": 110},
     filt(slope="12dB", freq=100, res=10),
     env(1, d=90, s=70, r=50, vel=30),
     lfo(1, speed=64, delay=60),
     dly(36, sync="8th dotted", fb=50, width=120),
     rev(50, "Large type 2"),
     o1_pitch_lfo1=3)

# --------------------------------------------------------------------------------------------- BASS ---
prog("Nova Bass",
     "BASS",
     osc(1, semi=-12),
     osc(2, "Square", semi=-24, mix=100),
     off(3),
     filt(freq=30, res=34, track=64, freq_env2=34),
     env(1, d=60, s=110, r=14, vel=24),
     env(2, d=44, s=16, r=14, vel=26),
     polyphony="Mono",
     level=104)
prog("Acid Line",
     "BASS",
     osc(1, "Square", semi=-12, width=-4),
     off(2),
     off(3),
     filt(freq=34, res=104, drive=30, track=60, freq_env2=40),
     env(1, d=60, s=120, r=12),
     env(2, d=40, s=0, r=12, vel=30),
     dly(16, sync="8th dotted", fb=30),
     polyphony="Mono",
     porta=26,
     porta_mode="Exp",
     glide="Auto glide",
     e1_multi=0,
     dist=16)
prog("Sub Pressure",
     "BASS",
     osc(1, semi=-12, hard=0),
     osc(2, semi=-12, mix=70, hard=60),
     off(3),
     filt(slope="12dB", freq=50, res=0, freq_env2=20),
     env(1, d=70, s=124, r=18),
     env(2, d=40, s=20),
     polyphony="Mono",
     level=106)
prog("Reese Pulse",
     "BASS",
     osc(1, semi=-12, cents=-9),
     osc(2, semi=-12, cents=9),
     osc(3, "Square", semi=-24, mix=80, width=20, width_lfo2=20),
     filt(freq=42, res=24, drive=50, freq_lfo2=6),
     lfo(2, speed=20),
     env(1, d=70, s=124, r=20),
     cho(26, "Chorus/Flanger", speed=10, depth=40),
     polyphony="Mono")
prog("Rubber FM Bass",
     "BASS",
     osc(1, semi=-12, hard=0),
     osc(3, semi=-12, mix=0, hard=0),
     off(2),
     {"r13_fm": 1, "r13_mix": 70, "r13_mix_env3": 40},
     filt(freq=96, res=0),
     env(1, d=70, s=110, r=14, vel=20),
     env(3, d=40, s=0, r=10, vel=30),
     polyphony="Mono")
prog("Percussive Bass",
     "BASS",
     osc(1, semi=-12, hard=90),
     osc(2, "Square", semi=-12, mix=80, width=24),
     off(3),
     filt(freq=36, res=40, freq_env2=40),
     env(1, d=52, s=60, r=16, vel=30),
     env(2, d=30, s=0, r=10, vel=30),
     osc_mode="Percussive",
     phase=32,
     polyphony="Mono")

# ---------------------------------------------------------------------------------------- KEYS/POLY ---
prog("Nova Stab",
     "KEYS",
     osc(1, cents=-6),
     osc(2, cents=6),
     osc(3, semi=12, mix=80),
     uni(4, 28),
     filt(freq=56, res=28, freq_env2=34),
     env(1, d=60, s=0, r=40, vel=20),
     env(2, d=46, s=0, r=30, vel=26),
     rev(52, "Large room", decay=70),
     dly(30, sync="8th dotted", fb=40, ratio="4:3"))
prog("FM E-Piano",
     "KEYS",
     osc(1, hard=0),
     osc(3, semi=12, mix=0, hard=0),
     off(2),
     {"r13_fm": 1, "r13_mix": 50, "r13_mix_env3": 30},
     filt(freq=110),
     env(1, d=96, s=30, r=56, vel=36),
     env(3, d=60, s=10, r=40, vel=40),
     cho(54, "Chorus/Flanger", speed=24, depth=40, width=120),
     rev(40, "Medium room"),
     {"pan_type": "Autopan", "pan_speed": 34, "pan_depth": 40})
prog("Clav Snap",
     "KEYS",
     osc(1, "Square", width=48),
     osc(2, "Square", semi=12, mix=60, width=40),
     off(3),
     filt(type="Band", slope="12dB", freq=76, res=30, freq_env2=24),
     env(1, d=60, s=20, r=20, vel=30),
     env(2, d=36, s=0, r=20, vel=30),
     {"cho": 30, "cho_type": "Phaser", "cho_speed": 30, "cho_depth": 50},
     osc_mode="Percussive",
     phase=0)
prog("Organ Rotary",
     "KEYS",
     osc(1, hard=0),
     osc(2, semi=12, hard=0, mix=100),
     osc(3, semi=19, hard=0, mix=80),
     filt(freq=127),
     env(1, d=0, s=127, r=10),
     cho(100, "Rotary", speed=10, speed2=80, inertia=40, depth=60, wheel="Rotor speed"),
     rev(30, "Medium room"))
prog("Pluck Hall",
     "KEYS",
     osc(1, cents=-4),
     osc(2, "Square", cents=4, mix=90, width=10),
     off(3),
     filt(freq=48, res=30, freq_env2=40),
     env(1, d=70, s=0, r=60, vel=30),
     env(2, d=40, s=0, r=40, vel=30),
     dly(36, sync="8th dotted", fb=48, ratio="3:4"),
     rev(60, "Concert hall", decay=80))
prog("Brass Section",
     "KEYS",
     osc(1, cents=-7),
     osc(2, cents=7),
     osc(3, semi=-12, mix=70),
     uni(2, 14),
     filt(slope="18dB", freq=54, res=10, freq_env2=30),
     env(1, a=12, d=70, s=110, r=30, vel=30),
     env(2, a=18, d=64, s=54, r=30, vel=34),
     lfo(1, speed=62, delay=80),
     rev(44, "Large room"),
     o1_pitch_lfo1=3,
     o2_pitch_lfo1=3)
prog("Bell Ring",
     "KEYS",
     osc(2, hard=60),
     osc(3, semi=31, cents=-14, mix=0, hard=80),
     off(1),
     {"r23_mix": 120, "o2_mix": 40},
     filt(freq=112),
     env(1, d=104, s=0, r=96, vel=30),
     rev(70, "Concert hall", decay=100),
     dly(26, sync="4th", fb=40, width=127))
prog("Square Poly",
     "KEYS",
     osc(1, "Square", width=8, width_lfo1=30),
     osc(2, "Square", semi=-12, width=-12, width_lfo1=-24, mix=90),
     off(3),
     filt(slope="12dB", freq=72, res=18, freq_env2=20),
     env(1, a=4, d=70, s=110, r=50, vel=20),
     env(2, d=60, s=50),
     lfo(1, speed=34),
     cho(40, "Chorus/Flanger", depth=40),
     rev(46, "Large room"))

# ------------------------------------------------------------------------------------------ ARP/SEQ ---
prog("Arp Nova",
     "ARP",
     osc(1, cents=-5),
     osc(2, "Square", cents=5, mix=90),
     off(3),
     filt(freq=52, res=40, freq_env2=34),
     env(1, d=58, s=0, r=34, vel=20),
     env(2, d=40, s=0, r=30, vel=24),
     dly(36, sync="8th dotted", fb=46, ratio="4:3"),
     rev(40, "Large room"),
     arp_on=1,
     arp_oct="2 Oct",
     arp_sync="16th",
     arp_gate=60,
     arp_pattern="Up")
prog("Gated Pad",
     "ARP",
     osc(1, cents=-8, mix=0, mix_lfo1=63),
     osc(2, cents=8, mix=0, mix_lfo1=63),
     osc(3, semi=-12, mix=0, mix_lfo1=50),
     lfo(1, "Square", sync="16th", trig="Freesync"),
     uni(2, 20),
     filt(freq=66, res=24, track=50),
     env(1, a=40, d=80, s=124, r=70),
     cho(50, "Ensemble"),
     rev(60, "Concert hall"))
prog("Random Glass",
     "ARP",
     osc(1, "Square", sync=30, formant=50, hard=100),
     osc(2, semi=12, mix=70, hard=60),
     off(3),
     special("Res BPF", width=12, freq=84, res=50),
     env(1, d=66, s=0, r=50, vel=30),
     dly(40, sync="8th dotted", fb=56, width=120),
     rev(60, "Large type 2"),
     arp_on=1,
     arp_pattern="Random",
     arp_oct="3 Oct",
     arp_sync="16th",
     arp_gate=40)
prog("A-D Repeat Pulse",
     "ARP",
     osc(1, cents=-6),
     osc(2, cents=6),
     off(3),
     filt(freq=40, res=56, freq_env2=40),
     env(1, a=30, d=80, s=120, r=60),
     env(2, a=6, d=30, s=0, r=30, repeat=127),
     rev(52, "Large room"),
     dly(24, sync="8th", fb=40))
prog("Chord Arp",
     "ARP",
     osc(1, cents=-7),
     osc(2, cents=7),
     osc(3, semi=12, mix=60),
     filt(freq=60, res=26, freq_env2=30),
     env(1, d=52, s=0, r=40, vel=20),
     env(2, d=40, s=0, r=30),
     dly(30, sync="8th dotted", fb=46, ratio="4:3"),
     rev(52, "Large room"),
     arp_on=1,
     arp_pattern="Chord",
     arp_sync="8th",
     arp_gate=50,
     arp_oct="1 Oct")

# ---------------------------------------------------------------------------------------- FX/DRUMS ---
prog("Laser Zap",
     "FX",
     osc(1, "Square", pitch_env3=63, width=20),
     off(2),
     off(3),
     filt(freq=100, res=40),
     env(1, d=60, s=0, r=40),
     env(3, d=40, s=0, r=30),
     dly(40, sync="8th dotted", fb=60),
     osc_mode="Percussive")
prog("Noise Sweep",
     "FX",
     off(1),
     off(2),
     off(3),
     {"n_mix": 127, "n_hard": 127},
     special("Res BPF", width=20, freq=60, res=70, freq_lfo2=30, res_lfo1=20),
     lfo(1, speed=20),
     lfo(2, speed=14, range="Slow"),
     env(1, a=60, d=80, s=127, r=90),
     rev(70, "Concert hall", decay=100))
prog("Kick Drum",
     "FX",
     osc(1, semi=-24, hard=0, pitch_env3=58),
     off(2),
     off(3),
     filt(freq=127),
     env(1, d=58, s=0, r=40, vel=30),
     env(3, d=34, s=0, r=20),
     osc_mode="Percussive",
     phase=32,
     polyphony="Mono",
     level=110)
prog("Snare",
     "FX",
     osc(1, "Square", semi=-12, hard=30, mix=60, pitch_env3=30),
     off(2),
     off(3),
     {"n_mix": 120, "n_hard": 110},
     filt(type="High", slope="12dB", freq=60, res=10),
     env(1, d=48, s=0, r=40, vel=30),
     env(3, d=30, s=0),
     rev(30, "Gated"),
     osc_mode="Percussive",
     phase=32)
prog("Hi Hat",
     "FX",
     off(1),
     off(2),
     off(3),
     {"n_mix": 127, "n_hard": 127},
     filt(type="High", freq=104, res=20),
     env(1, d=36, s=0, r=30, vel=40))
prog("Rotor Sweep",
     "FX",
     osc(1),
     osc(2, cents=12),
     osc(3, semi=-12, mix=90),
     filt(freq=70, res=50, freq_lfo2=20),
     lfo(2, speed=18),
     env(1, a=40, d=80, s=127, r=70),
     cho(100, "Rotary", speed=30, speed2=100, inertia=80, depth=90, wheel="Rotor speed"),
     rev(50, "Large type 2"))
prog("Space Wind",
     "FX",
     off(1),
     off(2),
     off(3),
     {"n_mix": 110, "n_hard": 64, "n_hard_lfo2": 30},
     special("BPF+BPF", width=40, freq=70, res=64, res_lfo1=30, freq_lfo2=14),
     lfo(1, speed=12, range="Slow"),
     lfo(2, speed=20, range="Slow"),
     env(1, a=80, d=90, s=127, r=100),
     rev(90, "Concert hall", decay=120),
     {"pan_type": "Autopan", "pan_speed": 20, "pan_depth": 80})

# ---------------------------------------------------------------------------------------------- out ---
def main():
    levels = {}
    lp = os.path.join(ROOT, "tools/levels.json")
    if os.path.exists(lp) and not os.environ.get("SN_NOLEVELS"):
        levels = json.load(open(lp))
    out = []
    w = out.append
    w("/* SPDX-License-Identifier: MPL-2.0\n * Copyright (C) 2026 swtdr34mz (SUPERLOVA) */")
    w("/* Made by tools/make_presets.py - not to be edited by hand. */")
    w('#include "presets.h"')
    w("#include <string.h>\n")
    w("typedef struct { const char *id; float v; } kv_t;\n")
    for i, (name, cat, d) in enumerate(PRESETS):
        d = dict(d)
        if name in levels:
            d["level"] = int(round(max(20, min(127, d.get("level", 100) + levels[name] / 0.5))))
        w(f"static const kv_t P{i}[] = {{")
        for k, v in d.items():
            w(f'    {{ "{k}", {norm(k, v):.6f}f }},')
        w("    { 0, 0 } };")
    w("\nconst sn_preset_t SN_PRESETS[] = {")
    for name, cat, d in PRESETS: w(f'    {{ "{name}", "{cat}" }},')
    w("};")
    w(f"const int SN_NPRESETS = {len(PRESETS)};")
    w("static const kv_t *const PV[] = { " + ", ".join(f"P{i}" for i in range(len(PRESETS))) + " };\n")
    w("void sn_preset_values(int i, float *v)")
    w("{")
    w("    static int idx[%d][128];" % len(PRESETS))
    w("    static int ready = 0;")
    w("    if (!ready) {")
    w("        for (int p = 0; p < SN_NPRESETS; p++)")
    w("            for (int k = 0; PV[p][k].id && k < 128; k++) idx[p][k] = sn_param_find(PV[p][k].id);")
    w("        ready = 1;")
    w("    }")
    w("    for (int k = 0; k < SN_NPARAM; k++) v[k] = sn_param_info(k)->def;")
    w("    if (i < 0 || i >= SN_NPRESETS) return;")
    w("    for (int k = 0; PV[i][k].id && k < 128; k++) if (idx[i][k] >= 0) v[idx[i][k]] = PV[i][k].v;")
    w("}")
    for name, cat, d in PRESETS:
        if len(d) >= 128: raise SystemExit(f"{name}: too many values")
        if len(name) > 16: raise SystemExit(f"{name}: a name has 16 characters at the most")
    print("\n".join(out))

main()
