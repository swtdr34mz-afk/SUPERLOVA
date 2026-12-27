# Supernova II program dump: what each byte is

Found from the test dumps in `dumps/` (steps in `steps.tsv`, read with `syxdiff.py`). M = main message, offset
after the 16-character name; X = extra message. "64+v": bipolar, display -64..+63. "plain": display 0..127.

## Message layout
- The byte after `01` is 22 or 24 (24 from step 218 on, made with the BlueGiant plugin, and in "arp data.mid"; 22 from the hardware and in the factory programs); the layout is the same.
- `F0 00 20 29 01 22 <dev> 00 <x> <name 16> <270 bytes> F7`: the edit buffer's program (`<dev>` 7F or the
  device id; `<x>` 00 or 09 seen, not part of the data)
- `F0 00 20 29 01 22 <dev> 02 <bank> <slot> <name 16> <270 bytes> F7`: a stored program, banks A-H = 05-0C
- `... <dev> 1E <x> <88 bytes> F7` / `... <dev> 1F <bank> <slot> <88 bytes> F7`: the extra data that follows it

## Oscillators (Osc 2 = Osc 1 + 34, Osc 3 = Osc 1 + 68)
| M (osc 1) | Setting | Value |
|---|---|---|
| 6 | waveform | osc base + 0 Square, 1 Saw, 2 In 1, 3 In 2, 4 Double Saw; base 0 / 10 / 20 |
| 7 | octave | base 32 / 37 / 42 = 0 octaves |
| 8 | semitone | base 57 / 82 / 107 = 0 semis (±12) |
| 9 | cents | 64+v |
| 10 | pitch bend range | 64+semis (INIT 66 = +2) |
| 11 | pitch level (key tracking) | 64+v, INIT 127 = +63 = full tracking |
| 12-16 | pitch mod depth: Wheel, Env 2, Env 3, LFO 1, LFO 2 | 64+v |
| 17 | MWheel LFO amount | 64+v (INIT 70 = +6) |
| 18 | ATouch LFO amount | 64+v (INIT 70 = +6) |
| 19 | hardness / soften | plain |
| 20, 23 | hardness mod depth: Wheel, LFO 1 (so 20-24 in the same source order) | 64+v |
| 25 | pulse width | plain, centre 64 |
| 29 | width mod depth: LFO 1 (so 26-30) | 64+v |
| 31 | sync level | plain |
| 35 | sync mod depth: LFO 1 (so 32-36) | 64+v |
| 37 | sync key follow | 0 / 1 |
| 38 | sync skew | plain, INIT 64 |
| 39 | formant width | plain, INIT 127 |

## Mixer (6 bytes per oscillator: level, then its mod depths)
| M | Setting | Value |
|---|---|---|
| 108 / 114 / 120 | Osc 1 / 2 / 3 mix level | plain (INIT 64) |
| 112 | Osc 1 mix mod depth: LFO 1 (so 109-113 in the pitch order) | 64+v |
| 126 / 132 | Ring 1*3 / Ring 2*3 mix level | plain (INIT 0) |
| 127, 130 / 136 | Ring 1*3 mix mod: Wheel, LFO 1 / Ring 2*3 mix mod: LFO 1 | 64+v |
| 138 | Noise mix level | plain (INIT 0) |
| 139, 142 | Noise mix mod: Wheel, LFO 1 | 64+v |
| 185 | Noise hardness / soften | plain (INIT 127) |
| 186, 189 | Noise hardness mod: Wheel, LFO 1 | 64+v (INIT's 186 really is 0 = -64, the display shows it) |
| X3 | FM switches, bits: 1 Ring 1*3 FM, 2 Ring 2*3 FM, 4 Noise FM | bit field |

## Filter
| M | Setting | Value |
|---|---|---|
| 191 | filter type | Low 3, Band 4, High 5; special filters 6-14 in Superlova's order (Res LPF 6, Res BPF, Res HPF, Notch 9, LPF+LPF, BPF+BPF, HPF+HPF, LPF+BPF, BPF+LPF 14). One byte holds both: special On = 6+ (f_special On, f_sptype = v-6), else f_type = v-3 |
| 192 | filter slope | 0 = 12 dB, 1 = 18 dB, 2 = 24 dB (INIT 12 dB) |
| 193 + X7 | filter width | X7 plain (exact); M193 a coarse copy (100 gave 68): use X7, M193 only without the extra message |
| 194 | overdrive | plain (INIT 16) |
| 195 | frequency | plain (INIT 127) |
| 196-201 | freq mod depth: Wheel, ATouch, Env 2, Env 3, LFO 1, LFO 2 | 64+v |
| 202 / 203 | freq MWheel LFO 2 amount / ATouch LFO 2 amount | 64+v |
| 212 / 213 | res MWheel LFO 2 amount / ATouch LFO 2 amount | 64+v |
| X30 | overdrive curve | plain 0-127, centre 64 (Superlova bipolar: v-64) |
| X3 bit 32 | oscs filter bypass | bit field (with the FM bits) |
| 204 | key tracking | 64+v (INIT 127 = +63) |
| 205 | resonance | plain (INIT 0) |
| 206-211 | res mod depth: Wheel, ATouch, Env 2, Env 3, LFO 1, LFO 2 | 64+v |
| 214 | Q normalise | plain (INIT 0) |

## Envelopes
| M | Setting | Value |
|---|---|---|
| 178-181 | Env 1 attack, decay, sustain, release | plain (INIT 8, 0, 127, 8) |
| 182 | Env 1 velocity | plain 0-127, centre 64 (Superlova bipolar: v-64) |
| - | Env 1 delay | not on the hardware (Env 2 and 3 only) |
| 166-171 | Env 3 attack, decay, sustain, release, velocity, delay | plain (A, R seen; the rest by Env 2's order) |
| 172-177 | Env 2 attack, decay, sustain, release, velocity, delay | plain (INIT 0, 0, 127, 0, 64, 0); velocity centre 64 |
| X4 | Env 1 key track | plain, centre 64 |
| X13 | Env 1 A-D repeat | plain (INIT 0) |
| X16 | Env 1 sustain time | plain (INIT 127) |
| X19 | Env 1 sustain rate | 64+v |
| X22 | Env 1 level track | plain, centre 64 |
| X25 / X27 | Env 1 / Env 3 level track note | MIDI note, C3 = 60 (INIT), C4 = 72 |

Likely (to confirm): X4-6, X13-15, X16-18, X19-21, X22-24, X25-27 are these settings for Env 1, 2, 3.

## LFOs
| M | Setting | Value |
|---|---|---|
| 145 | LFO 1 waveform | 16 + (Square, Saw, Tri, S/H); INIT 18 = Tri |
| 147 | LFO 1 speed | plain (INIT 0) |
| 144 | LFO 1 delay | plain (INIT 0) |
| 148-150 | LFO 1 speed mod: Env 3, MWheel, ATouch | 64+v |
| 151 | LFO 1 sync | 0 Off, then 1 + the hardware's sync list below (8th 7) |
| 152 | LFO 1 triggering | 24 + (Freewheel, Keysync); INIT 25 = Keysync. The hardware has no Freesync (Superlova only) |
| 153 | LFO 1 delay trigger | 124 + (Multi, Single) |
| X0 | LFO 1 slew | plain (INIT 0) |
| X3 bit 8 | LFO 1 delay fade Out | bit field (with the FM and bypass bits) |
| 164 | LFO 1 speed range | 28 + (Slow, Normal, Fast); INIT 28 = Slow |

LFO 2 = LFO 1 + 10: 154 delay, 155 waveform (20 + Square, Saw, Tri, S/H; INIT 22 = Tri), 157 speed (all seen);
likely 158-160 speed mods, 161 sync, 163 delay trigger (126-127), 165 speed range (31-33), X1 slew.
| 162 | LFO 2 triggering | 26 + (Freewheel, Keysync); INIT 27 = Keysync |

## Voice
| M | Setting | Value |
|---|---|---|
| 183 / 184 | Env 1 MWheel / ATouch amount | 64+v |
| 215 | portamento time | plain (INIT 0) |
| 216 | glide type | 42 + Superlova's list (Normal 42, Auto, 2 down, 2 up, 5 down, 5 up 47, ...) |
| 217 | porta type | 120 Portamento (INIT), 121 Glissando |
| 218 | porta mode | 122 Linear, 123 Exponential (INIT) |
| 219 | multi trigger | 34 + 4 (Env 1 single) + 2 (Env 2 single) + 1 (Env 3 single); INIT 34 = all multi |
| 221 | poly mode / osc mode | + 2 Poly mode 2, + 1 Ensemble; INIT 0 = Mode 1, Percussive (factory banks go higher: to check) |
| 222 | voice mode | bits 0-1: 2 Poly, 1 Mono; bits 2-4: unison voices - 2 (4 voice = 8); bit 5 unison on; INIT 66 |
| X2 | unison detune | plain |
| X8 | VCO drift | plain |
| X28 | osc start phase | plain |
| 220 | program level | plain (INIT 63) |

## Arpeggiator
| M | Setting | Value |
|---|---|---|
| 223 | speed | 64 + byte = BPM (64-191, INIT 56 = 120). Superlova: log8(BPM / 40), when its sync is Internal |
| 224 | pattern bank | 76 Mono (INIT), 77 Poly, 78 User(U), so probably 79 User(V), 80 User(W) (OS 1.4 addendum) |
| 225 | pattern number | plain 0-127. "arp data.mid" holds the user banks U, V, W only (0-63 mono, 64-127 poly in each); the Mono and Poly presets are in the synth's ROM |
| 230 | octaves | 1 Oct = 1 (INIT), 3 Oct = 3 |
| 236 | sync | the sync list from 0, no Off (16th 3, 8th T 4 = INIT; heard as 3 notes per beat). Superlova: list index + 1, where it has the same division |
| 226 | velocity | 86 Played, 87 Full, 88 Half, 89 Programmed |
| X32 | gate time | plain, INIT 0 = very short (heard: 0 and 1 alike); ranges from the synth: 0-33 25%, 34-49 50%, 50-67 75%, 68-83 99%, 84-127 Tied |
| 228 | probably fill in | 122 + (Off-Up, On-Up, Off-Down, On-Down, Off-Played, On-Played); INIT 123. Not in Superlova |
| 229 | quantise | 81 + (Off, Mode 1-4); INIT 85 = Mode 4 (confirmed). Not in Superlova |
| 232 | probably latch type | 79 + (Constant, Pattern); INIT 79. Not in Superlova |
| 233 | arp mute | 4 Off (INIT), 5 On |
| 227 | key sync | 74 On, 75 Off (INIT) |
| 231 | latch | 0 Off, 1 On |
| 234 | arp on | 72 On, 73 Off (INIT); the factory "Arp" programs are nearly all 72 |

## Effects
| Byte | Setting | Value |
|---|---|---|
| M238 | distortion level | plain (INIT 0) |
| X58 | distortion output level | plain (INIT 64) |
| X59 | distortion gain compensate | 64+v (INIT 112 = +48) |
| M240 | EQ bass | plain, centre 64 (INIT) |
| M241 | EQ treble | plain, centre 64 (INIT) |
| M242 | comb frequency | plain (INIT 64) |
| M243 | comb boost | 64+v (INIT 0) |
| X64 | comb speed | plain (INIT 30) |
| X65 | comb depth | INIT 64; display -63..+64 (manual p. of EQ/Comb): 63+v or 64-v, the reading for byte 100 decides. + = both combs in phase, - = in anti phase |
| X63 | comb spread | 64+v (manual -64..+63; BlueGiant shows the byte, 0-127) |
| X62 / X61 | comb freq wheel / comb boost wheel | 64+v |
| M254 | chorus level | plain (INIT 0) |
| M256 / M257 | chorus speed / mod depth | plain (INIT 27 / 33) |
| M258 | chorus feedback | 64+v |
| X66 | chorus delay | plain (INIT 0) |
| X67 | chorus LFO wave | 64+v (INIT 0). The display says Sine at -24 and Tri at +24, numbers elsewhere (manual p. 102; 392 factory programs sit on exactly +24). Taken as a blend in between; past the two points not verified, held at Sine / Tri. Superlova: Sine 0, INIT -0.5, Tri -1 |
| M259 | chorus type + other switches | low 2 bits: 0 Quad, 1 Chorus/Flanger (INIT), 2 Phaser; the rest (INIT 36, factory also 32 and 96) unknown |
| X69 / X70 | chorus speed 2 / inertia | plain (INIT 60 / 64) |
| X68 | chorus stereo width | plain (INIT 127) |
| X56 | chorus wheel mode | 0 FX amount (INIT), 2 Threshold |
| M260 | delay level | plain (INIT 0) |
| M262 | delay time | plain (INIT 75) |
| M261 | delay wheel | 64+v |
| M263 | delay feedback | plain (INIT 20) |
| M264 | delay HF damp | plain (INIT 20) |
| M265 | delay ratio | 96 + (1:1, 1:0.75, 0.75:1, 1:0.66, 0.66:1, 1:0.5 INIT, 0.5:1, 1:0.33, 0.33:1, 1:0.25, 0.25:1; OS 2 probably 107 1:Off, 108 Off:1). Superlova has 0-6 and 9-10; 1:0.33 / 0.33:1 (12 factory programs) go to 1:0.25 / 0.25:1 |
| M266 | delay stereo width | plain (INIT 127) |
| M267 | delay sync | 0 Off, then 1 + the sync list (INIT 7 = 8th) |
| M249 | reverb level | plain (INIT 0) |
| M250 | reverb wheel | 64+v |
| M251 | reverb decay | plain (INIT 80) |
| M252 | reverb HF damp | plain (INIT 20) |
| M253 | reverb type + early ref level | 8 * type + early (0-7); INIT 78 = Medium type 2, early 6 |
| M245 | pan position | 64+v (INIT 62 = -2) |
| M246 / M247 | pan speed / depth | plain (INIT 34 / 0) |
| M248 | pan type | 55 Autopan (INIT), 56 Tremolo, by the manual 57 L-R, 58 R-L (17 factory programs; Autopan in Superlova). No Off: that is depth 0 |

Reverb types from 0, with a proposed Superlova type: Gated reverse (Reverse), Gated rising, Gated gentle, Gated falling (Gated), Dry chamber (Dry chamber), Echo chamber, Small room (Small room), Big room, Medium type 1, Medium type 2, Medium plate 1, Medium plate 2 (Medium room), Large type 1 (Large room), Large type 2 (Large type 2), Large plate 1, Large plate 2 (Concert hall).

The manual (OS 1.3, p. 102) also lists Ensemble and Rotary Speaker as chorus types; BlueGiant does not offer them and no factory program seems to use them: steps 260-262, on the hardware.

## The sync list (34, from 0; T triplet, D dotted)
32nd T, 32nd, 16th T, 16th, 8th T, 16th D, 8th, 4th T, 8th D, 4th, 2nd T, 4th D, 2nd, 1 bar T, 2nd D, 1 bar, 2 bar T, 1 bar D, 2 bars, 4 bar T, 3 bars, 5 bar T, 4 bars, 3 bar D, 7 bar T, 5 bars, 8 bar T, 6 bars, 7 bars, 5 bar D, 8 bars, 6 bar D, 7 bar D, 8 bar D

## The synth's curves (P_RESPONSE = 1), measured against an emulation of it, setting by setting
v = the raw value 0-127, d = a depth -1..1. In dsp/sn.c (`nova`) and dsp/fx.c (`nv`).
- LFO rate 6.1e-4 v^2 Hz (Slow), x10 Normal, x100 Fast. Envelope time 0.226 exp(0.0728 (v - 64)) s; Env 1's sustain squared.
- Pitch: LFO 72 d|d| semitones, Env 2/3 141 d|d|, wheel 64 d. Filter: LFO 4.2 d|d| octaves, envelopes and wheel 10.4 d.
- Cutoff 11.47 Hz * 2^(v / 12). Two state-variable stages (12 dB: one, 18 dB: one and a pole), not a ladder: bass and highs keep their level, only the peak grows. Q by table (`nova_res`).
- FM: Osc 1, Osc 2 and the noise bend Osc 3's phase, depth by the level squared. Overdrive 2^(v / 40).
- Velocity: the played one to the power of 2.8. Mix levels linear. Unison spreads 32 cents in all.
- Dry level M244: linear. EQ bass only +-4.5 dB (treble +-15). Delay time 6.6 ms a step. The chorus is added to the direct sound.
- Not looked into: FX configuration (M268), the reverbs' finer character, Double Saw's level.

## Not moved by any step (they vary in the factory banks; guesses only)
- By the pattern: the other oscillators' / envelopes' / LFO 2's bytes, see their sections. 146 / 156 probably LFO 1 / 2 offset (CC 82 / 83), not in Superlova.
- 239 / 255 probably distortion / chorus wheel depth (next to their levels), not in Superlova.
- M1: category, 0 Bass, Hard Bass, Soft Lead, Hard Lead, Porta Lead, Arpeggio, Motion, Bell, Pad, Strings, Keyboard, SFX, Drums, Piano, Organ, Brass, 16-19 User 1-4 (fits the names of all 1024 factory programs).
- By range, INIT and the manual only, not by steps: M244 dry level (INIT 127, lower in 210 factory programs; since confirmed), M268 FX configuration (0-18, the manual's order, 0 = D+R+C), M269 configuration morph (above 0 in 291), M239 distortion wheel; X60 probably distortion curve (centre 64). Superlova has no configuration or morph.
- M2-M5: packed small selections, perhaps the panel's lit buttons (a guess).
- Unknown: M0, M237, X9, X29, X57, the upper bits of M221 and M259.

## Open
- OS 2 added (readme), with no counterpart in Superlova or not yet found: clock sync for pan, chorus speed 1, comb, LFO delay and Env 2/3 delay (Off, then the sync list); LFO delay mode Fade / Gate; drum one-shot; pan effects; delay ratios 1:Off and Off:1. When such a sync is on, the matching speed / delay value has no effect.
- Double Saw is two saws: the width sets / modulates their phase difference (detune); at width 0 it is a saw, twice as loud. 33 of the 1024 factory programs use it, 1 uses an audio input.
- Superlova has only Saw and Square: In 1 / In 2 (audio input) and Double Saw need a nearest choice.
- Pitch level below 0 (inverted tracking) has no counterpart in Superlova (0..1).
- Sync key follow: 0 in 1008 of the 1024 factory programs, so taken as plain sync (Superlova's 1); 127 is Superlova's 0. To confirm by ear.
- Loudness, from the factory programs played in Superlova: PROGRAM LEVEL is linear, 63 = Superlova's 100; the distortion's gain compensate +48 = Superlova's 0.
- The decoder is dsp/snsyx.c, its test tests/syx.c.
