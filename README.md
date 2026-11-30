# SUPERLOVA

A polyphonic synthesizer by **swtdr34mz**, after the Novation Supernova II and its "Analogue Sound Modelling" – in
lime. Three oscillators per voice with the Supernova's own shaping (HARDNESS from a sine to every edge, a virtual SYNC
oscillator inside each one, SYNC SKEW, FORMANT WIDTH, pulse width), two ring modulators 1*3 and 2*3 (or FM), noise,
a filter at 12 / 18 / 24 dB (low, band, high) or one of nine SPECIAL dual filters, OVERDRIVE, three envelopes with
A-D REPEAT, SUSTAIN RATE and SUSTAIN TIME, two LFOs up into audio, both modulation matrices, unison up to 8, an
arpeggiator, and the seven effects of every Supernova program (distortion, EQ, comb filter, chorus / phaser / quad
chorus / ensemble / rotary, delay, reverb, pan / tremolo). Up to 32 voices.
VST3 for Windows, VST3 / AU for the Mac, VST3 / LV2 / Standalone for Linux.

![SUPERLOVA, 4:3](docs/panel-4x3.jpg)

SUPERLOVA öffnet in **4:3** (LFOs, Hüllkurven, Effekte und Keypad als dritte Reihe). Der **4:3**-Taster (in
*part edit*) schaltet auf das lange Rack und zurück; beide Größen merkt sich das Plugin getrennt.

**FADERS** (ebenfalls in *part edit*) schaltet auf eine Fader-Seite um – wie bei JD-NEIN und SCHULTZ, im selben
Limettengrün und in derselben Fenstergröße wie das Panel (das Plugin wird also nicht größer):
alle wichtigen Parameter direkt, ohne Menüs und ohne Auswahl-Taster. Fader für Werte (ziehen, Shift: fein,
Doppelklick: Grundwert, Mausrad), LEDs für wenige Auswahlwerte, kleine Fenster für lange Listen (Klick: Liste,
Mausrad: weiter), Rechtsklick: das DAW-Menü (MIDI Learn). Panel und Fader zeigen immer dieselben Werte. Oben
das Display wie am Panel (Klick: Programme), **PANEL** schaltet zurück, **4:3** wechselt das Format.

![SUPERLOVA mit Fadern](docs/panel-faders.jpg)


## Download

[Releases](https://github.com/swtdr34mz-afk/SUPERLOVA/releases) → the newest → **SUPERLOVA-Windows.zip**,
**SUPERLOVA-macOS.zip** or **SUPERLOVA-Linux.tar.gz**.

## Installieren

- **Windows:** Zip entpacken, den Ordner `SUPERLOVA.vst3` nach `C:\Program Files\Common Files\VST3\` kopieren, in der
  DAW die Plugins neu einlesen. Hersteller: swtdr34mz.
- **Mac:** Zip entpacken. `SUPERLOVA.vst3` nach `~/Library/Audio/Plug-Ins/VST3/`, `SUPERLOVA.component` nach
  `~/Library/Audio/Plug-Ins/Components/`. Beim ersten Start meldet macOS ggf., dass der Entwickler nicht verifiziert
  ist: Systemeinstellungen → Datenschutz & Sicherheit → *Trotzdem öffnen*.
- **Linux:** `tar xzf SUPERLOVA-Linux.tar.gz`; `SUPERLOVA.vst3` nach `~/.vst3/`, `SUPERLOVA.lv2` nach `~/.lv2/`.
  `SUPERLOVA` ist die Standalone-App.

## Bedienung – wie am Supernova

- **Taster wählen, Regler stellen:** OSC 1 / 2 / 3, 1*3, 2*3, NOISE wählen, was TUNE und die Matrix bedienen. In der
  **modulation**-Matrix links das Ziel (mix, pitch, width, sync, hardness), rechts die Quelle (LFO 1, LFO 2, ENV 2,
  ENV 3, wheel): **level** stellt den Grundwert, **mod** die Modulationstiefe. Benutzte Wege leuchten schwach. Beim
  Filter genauso (Quelle wählen, **freq** und **reso/width**). LFO 1 / 2 und ENV 1 / 2 / 3 wählen, was ihre Regler
  stellen; bei ENV 1 ist *delay / level* die Programmlautstärke.
- **menu** jeder Sektion zeigt ihre Seiten im Display: **page** ▲▼ blättert, die beiden **data**-Knöpfe stellen die
  obere und untere Zeile. Ohne Menü: oberer data-Knopf = Programm wählen, unterer = zuletzt bewegter Parameter.
- **Programme:** Keypad (drei Ziffern, -1 / +1, *bank* A = Werk / U = eigene), **find** = Liste, **write** = speichern
  (Dokumente/SUPERLOVA/Programs), **compare** = gespeicherte Fassung gegen die bearbeitete. Klick aufs Display: Liste.
- **Section-Zoom:** Auf den Namen einer Sektion klicken (unter der Maus erscheint eine Lupe) – sie kommt so groß wie
  möglich und scharf nach vorn, voll bedienbar. Zurück: das X, ESC, ein Klick daneben oder nochmal auf den Namen.

![Section-Zoom](docs/zoom.jpg)
- **Regler:** ziehen (Shift: fein), Doppelklick: Grundwert, Mausrad. **Rechtsklick:** das Menü der DAW (MIDI Learn,
  Automation). **CC 74** verschiebt den Cutoff um die Reglerstellung herum, ohne ihn festzuhalten. Mod-Rad, Pitchbend,
  Aftertouch (auch polyphon), Sustain.
- **Tooltips:** mit der Maus über einem Regler stehen bleiben: sein Name und eine Zeile, was er tut. Das **?** öffnet das Handbuch und schaltet die Tooltips aus und wieder an (für alle swtdr34mz-Plugins).
- **Noch nicht drin:** Vocoder und Audio-Eingänge (brauchen einen Audio-Eingang am Plugin), Performances/Multitimbral,
  die 128 Arp-Pattern-Bänke (statt dessen Up, Down, Up/Down 1 und 2, Order, Random, Chord über 1–4 Oktaven).

## Phone remote

**PHONE** (in part edit under the swtdr34mz plaque; in 4:3 above FADERS): switch it on and scan the QR code with your phone (same Wi-Fi). The phone gets the filter, the amp env and env 2, the oscillators' and noise mix, width, sync, the LFO speeds, distortion, chorus, delay, reverb, comb and level, ARP / LATCH, arp speed, detune, glide, ALL OFF and the programs (< >).
Nothing to install; *New link* makes old codes stop working. Windows may ask once about network access: allow it for
private networks.
**EDIT** on the phone makes it your own page: hide controls, add any other control of the plugin, move and rename them, pick knob / fader / list and make your own tabs (saved on this computer; **DEFAULT** brings the original back).

## Building

    cmake -B build -DCMAKE_BUILD_TYPE=Release && cmake --build build --config Release

JUCE 8 comes from GitHub (or `-DSN_JUCE_DIR=/path/to/JUCE`). The engine (`dsp/`) is plain C; its tests:

    cd tests && mkdir -p out && cc -O2 -o demo demo.c ../dsp/[a-z]*.c -lm && ./demo

The factory programs are written in `tools/make_presets.py` (`python3 tools/make_presets.py > dsp/presets.c`;
`tools/calibrate.sh` evens out their levels).

Supernova is a trademark of Novation; SUPERLOVA is not affiliated with Novation or Focusrite.
Fonts: Poppins, Barlow Condensed, Anonymous Pro (SIL Open Font License).
