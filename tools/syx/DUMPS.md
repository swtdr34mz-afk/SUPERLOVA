# Supernova II test dumps

These dumps teach Superlova where each setting sits in a Supernova II program dump. Each dump changes **one**
setting, and `tools/syx/syxdiff.py` then shows which bytes moved.

## How to make them

1. Start from an **INIT program** in the edit buffer. Nothing needs saving, and no stored program is touched.
2. Make each dump the same way you made `Unisyn.syx`: a SysEx dump of the **current (edit buffer) program**.
   Record it with SysEx Librarian or any SysEx recorder.
3. Work **down the list in order**, making **exactly one change per step**. Leave the earlier changes as they are.
   Every dump is compared with the one before it, so the changes add up and you never reset.
4. Save each dump as `tools/syx/dumps/NNN.syx`, where NNN is the step number (`000.syx`, `001.syx`, ...).
   Or record all of a part in one SysEx Librarian session, strictly in order, and save that as one file
   (`part1.syx`). The tool splits it.
5. If a setting doesn't exist on the synth, or the value can't be reached, **skip the step** (no file) and pick up
   at the next one. If you change something by mistake, just note the step number.
6. Values: `100`, `50` and `30` are positions on a 0-127 knob. `+20` and `-20` are positions on a bipolar knob
   (centre 0). Named values are the choices the display shows. If the exact value isn't offered, take the closest
   one and note it.

**Part 1** (000-140) covers the sound itself: oscillators, mixer, filter, envelopes, LFOs and voice settings.
It's the important part. **Part 2** (200-250) covers the arpeggiator and effects, and can come later.

## Part 1: the sound

| Step | Change | Set to | Done |
|---|---|---|---|
| 000 | INIT program (start here) | - | ☐ |
| 001 | Nothing changed: dump INIT again | - | ☐ |
| 002 | Osc 1 waveform | Pulse/Square | ☐ |
| 003 | Osc 1 semitone | +7 | ☐ |
| 004 | Osc 1 semitone | -24 | ☐ |
| 005 | Osc 1 cents (fine) | +20 | ☐ |
| 006 | Osc 1 cents (fine) | -50 | ☐ |
| 007 | Osc 1 mix level | 100 | ☐ |
| 008 | Osc 1 pitch level | 50 | ☐ |
| 009 | Osc 1 pulse width level | +20 | ☐ |
| 010 | Osc 1 sync level | 100 | ☐ |
| 011 | Osc 1 hardness / soften | 50 | ☐ |
| 012 | Osc 1 pitch mod depth: LFO 1 | +20 | ☐ |
| 013 | Osc 1 pitch mod depth: LFO 2 | +20 | ☐ |
| 014 | Osc 1 pitch mod depth: Env 2 | +20 | ☐ |
| 015 | Osc 1 pitch mod depth: Env 3 | +20 | ☐ |
| 016 | Osc 1 pitch mod depth: Mod wheel | +20 | ☐ |
| 017 | Osc 1 mix mod depth: LFO 1 | +20 | ☐ |
| 018 | Osc 1 width mod depth: LFO 1 | +20 | ☐ |
| 019 | Osc 1 sync mod depth: LFO 1 | +20 | ☐ |
| 020 | Osc 1 hardness mod depth: LFO 1 | +20 | ☐ |
| 021 | Osc 1 hardness mod depth: Mod wheel | +20 | ☐ |
| 022 | Osc 1 MWheel LFO amount | +20 | ☐ |
| 023 | Osc 1 ATouch LFO amount | +20 | ☐ |
| 024 | Osc 1 formant width | 100 | ☐ |
| 025 | Osc 1 sync skew | +20 | ☐ |
| 026 | Osc 1 sync key follow | 50 | ☐ |
| 027 | Osc 1 pitch bend range | +7 | ☐ |
| 028 | Osc 2 waveform | Pulse/Square | ☐ |
| 029 | Osc 2 semitone | +7 | ☐ |
| 030 | Osc 2 cents (fine) | +20 | ☐ |
| 031 | Osc 2 mix level | 100 | ☐ |
| 032 | Osc 2 pulse width level | +20 | ☐ |
| 033 | Osc 2 hardness mod depth: Mod wheel | +20 | ☐ |
| 034 | Osc 2 pitch mod depth: LFO 1 | +20 | ☐ |
| 035 | Osc 2 pitch bend range | +7 | ☐ |
| 036 | Osc 3 waveform | Pulse/Square | ☐ |
| 037 | Osc 3 semitone | +7 | ☐ |
| 038 | Osc 3 cents (fine) | +20 | ☐ |
| 039 | Osc 3 mix level | 100 | ☐ |
| 040 | Osc 3 pulse width level | +20 | ☐ |
| 041 | Osc 3 hardness mod depth: Mod wheel | +20 | ☐ |
| 042 | Osc 3 pitch mod depth: LFO 1 | +20 | ☐ |
| 043 | Osc 3 pitch bend range | +7 | ☐ |
| 044 | Ring 1*3 mix level | 100 | ☐ |
| 045 | Ring 1*3 mix mod depth: LFO 1 | +20 | ☐ |
| 046 | Ring 1*3 mix mod depth: Mod wheel | +20 | ☐ |
| 047 | Ring 1*3 FM instead of ring mod | On | ☐ |
| 048 | Ring 2*3 mix level | 100 | ☐ |
| 049 | Ring 2*3 mix mod depth: LFO 1 | +20 | ☐ |
| 050 | Ring 2*3 FM instead of ring mod | On | ☐ |
| 051 | Noise mix level | 100 | ☐ |
| 052 | Noise hardness / soften | 50 | ☐ |
| 053 | Noise mix mod depth: LFO 1 | +20 | ☐ |
| 054 | Noise mix mod depth: Mod wheel | +20 | ☐ |
| 055 | Noise hardness mod depth: LFO 1 | +20 | ☐ |
| 056 | Noise hardness mod depth: Mod wheel | +20 | ☐ |
| 057 | Noise FM (noise > osc 1) | On | ☐ |
| 058 | Filter type | Band | ☐ |
| 059 | Filter type | High | ☐ |
| 060 | Filter slope | 24dB | ☐ |
| 061 | Special filter | On | ☐ |
| 062 | Special filter type | Notch | ☐ |
| 063 | Filter width | 100 | ☐ |
| 064 | Filter frequency | 100 | ☐ |
| 065 | Filter frequency | 30 | ☐ |
| 066 | Filter resonance | 100 | ☐ |
| 067 | Filter overdrive | 100 | ☐ |
| 068 | Filter Q normalise | 100 | ☐ |
| 069 | Filter key tracking | +20 | ☐ |
| 070 | Filter freq mod depth: LFO 1 | +20 | ☐ |
| 071 | Filter freq mod depth: LFO 2 | +20 | ☐ |
| 072 | Filter freq mod depth: Env 2 | +20 | ☐ |
| 073 | Filter freq mod depth: Env 3 | +20 | ☐ |
| 074 | Filter freq mod depth: Mod wheel | +20 | ☐ |
| 075 | Filter res mod depth: LFO 1 | +20 | ☐ |
| 076 | Filter res mod depth: Mod wheel | +20 | ☐ |
| 077 | Filter freq MWheel LFO 2 amount | +20 | ☐ |
| 078 | Filter res MWheel LFO 2 amount | +20 | ☐ |
| 079 | Filter freq ATouch LFO 2 amount | +20 | ☐ |
| 080 | Filter res ATouch LFO 2 amount | +20 | ☐ |
| 081 | Filter freq ATouch amount | +20 | ☐ |
| 082 | Filter res ATouch amount | +20 | ☐ |
| 083 | Overdrive curve | +20 | ☐ |
| 084 | Oscs filter bypass | On | ☐ |
| 085 | Env 1 attack | 100 | ☐ |
| 086 | Env 1 decay | 30 | ☐ |
| 087 | Env 1 sustain | 50 | ☐ |
| 088 | Env 1 release | 100 | ☐ |
| 089 | Env 1 velocity | +20 | ☐ |
| 090 | ~~Env 1 delay~~ (not on the hardware: skip) | — | — |
| 091 | Env 1 key track | +20 | ☐ |
| 092 | Env 1 multi trigger | Off (single) | ☐ |
| 093 | Env 1 A-D repeat | 100 | ☐ |
| 094 | Env 1 sustain rate | +20 | ☐ |
| 095 | Env 1 sustain time | 50 | ☐ |
| 096 | Env 1 level track | +20 | ☐ |
| 097 | Env 1 level track note | C4 | ☐ |
| 098 | Env 2 attack | 100 | ☐ |
| 099 | Env 2 decay | 30 | ☐ |
| 100 | Env 2 sustain | 50 | ☐ |
| 101 | Env 2 release | 100 | ☐ |
| 102 | Env 2 velocity | +20 | ☐ |
| 103 | Env 2 delay | 100 | ☐ |
| 104 | Env 3 attack | 100 | ☐ |
| 105 | Env 3 release | 100 | ☐ |
| 106 | Env 3 level track note | C4 | ☐ |
| 107 | LFO 1 waveform | Saw | ☐ |
| 108 | LFO 1 waveform | S/H | ☐ |
| 109 | LFO 1 speed range | Fast | ☐ |
| 110 | LFO 1 speed | 100 | ☐ |
| 111 | LFO 1 delay | 100 | ☐ |
| 112 | LFO 1 slew | 100 | ☐ |
| 113 | LFO 1 Env 3 speed mod | +20 | ☐ |
| 114 | LFO 1 MWheel speed mod | +20 | ☐ |
| 115 | LFO 1 ATouch speed mod | +20 | ☐ |
| 116 | LFO 1 sync | 8th | ☐ |
| 117 | LFO 1 triggering | Freewheel | ☐ |
| 118 | LFO 1 delay fade | Out | ☐ |
| 119 | LFO 1 delay trigger | Single | ☐ |
| 120 | LFO 2 waveform | Square | ☐ |
| 121 | LFO 2 speed | 100 | ☐ |
| 122 | LFO 2 delay | 100 | ☐ |
| 123 | LFO 2 triggering | Freewheel | ☐ |
| 124 | Program level | 100 | ☐ |
| 125 | Env 1 MWheel amount | +20 | ☐ |
| 126 | Env 1 ATouch amount | +20 | ☐ |
| 127 | Portamento time | 100 | ☐ |
| 128 | Porta type | Glissando | ☐ |
| 129 | Porta mode | Exp | ☐ |
| 130 | Poly mode | Mode 2 | ☐ |
| 131 | Osc mode | Ensemble | ☐ |
| 132 | Glide type | 5 semis up | ☐ |
| 133 | Unison | On | ☐ |
| 134 | Unison mode | 4 voice | ☐ |
| 135 | Unison detune | 100 | ☐ |
| 136 | VCO drift | 100 | ☐ |
| 137 | Osc start phase | 100 | ☐ |
| 138 | Polyphony | Mono | ☐ |
| 139 | Env 2 multi trigger | Off (single) | ☐ |
| 140 | Env 3 multi trigger | Off (single) | ☐ |

## Part 2: arpeggiator and effects

| Step | Change | Set to | Done |
|---|---|---|---|
| 200 | Arpeggiator | On | ☐ |
| 201 | Arp latch | On | ☐ |
| 202 | Arp key sync | On | ☐ |
| 203 | Arp speed | 164 BPM | ☐ |
| 204 | Arp gate time | 30 | ☐ |
| 205 | Arp pattern number (same bank) | 100 | ☐ |
| 205b | Arp pattern bank (save as `205b.syx`) | Poly | ☐ |
| 206 | Arp octaves | 3 Oct | ☐ |
| 207 | Arp sync | 16th | ☐ |
| 208 | Arp velocity | Full | ☐ |
| 208b | Arp velocity (save as `208b.syx`) | Programmed | ☐ |
| 209 | Distortion level | 100 | ☐ |
| 209b | Arp gate time (save as `209b.syx`) | 60 | ☐ |
| 209c | Arp mute, the other way from INIT (save as `209c.syx`) | On | ☐ |
| 210 | Distortion output level | 50 | ☐ |
| 211 | Distortion gain compensate | +20 | ☐ |
| 212 | EQ bass | 20 | ☐ |
| 213 | EQ treble | 100 | ☐ |
| 214 | Comb boost | +20 | ☐ |
| 215 | Comb frequency | 100 | ☐ |
| 216 | Comb speed | 100 | ☐ |
| 217 | Comb depth | 100 | ☐ |
| 218 | Comb spread | +20 | ☐ |
| 219 | Comb freq wheel | +20 | ☐ |
| 220 | Comb boost wheel | +20 | ☐ |
| 221 | Chorus level | 100 | ☐ |
| 222 | Chorus type | Phaser | ☐ |
| 223 | Chorus type | Quad Chorus | ☐ |
| 224 | Chorus speed | 100 | ☐ |
| 225 | Chorus mod depth | 100 | ☐ |
| 226 | Chorus feedback | +20 | ☐ |
| 227 | Chorus delay | 100 | ☐ |
| 228 | Chorus LFO waveshape | +20 | ☐ |
| 229 | Rotor speed 2 | 100 | ☐ |
| 230 | Rotor inertia | 100 | ☐ |
| 231 | Chorus stereo width | 50 | ☐ |
| 232 | Chorus wheel mode | Threshold | ☐ |
| 233 | Delay level | 100 | ☐ |
| 234 | Delay time | 100 | ☐ |
| 235 | Delay sync | 16th | ☐ |
| 236 | Delay feedback | 100 | ☐ |
| 237 | Delay ratio | 1:0.66 | ☐ |
| 238 | Delay stereo width | 50 | ☐ |
| 239 | Delay HF damp | 100 | ☐ |
| 240 | Delay mod wheel depth | +20 | ☐ |
| 241 | Reverb level | 100 | ☐ |
| 242 | Reverb type | Large plate 2 | ☐ |
| 243 | Reverb decay | 100 | ☐ |
| 244 | Reverb early ref level | 7 | ☐ |
| 245 | Reverb HF damp | 100 | ☐ |
| 246 | Reverb mod wheel depth | +20 | ☐ |
| 247 | Pan position | +20 | ☐ |
| 248 | Pan type | Tremolo | ☐ |
| 249 | Pan speed | 100 | ☐ |
| 250 | Pan depth | 100 | ☐ |

## Part 3: on the hardware (BlueGiant does not offer these)

| Step | Change | Set to | Done |
|---|---|---|---|
| 260 | INIT program, loaded fresh | - | ☐ |
| 261 | Chorus type (Chorus menu, page 1) | Ensemble | ☐ |
| 262 | Chorus type | Rotary Speaker | ☐ |
