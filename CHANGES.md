# Changes

The newest first. Pull requests put their notes under "## Unreleased", each point on one line (the notes go into the
Discord post as they are; `[minor]` / `[major]` on a line for a bigger version step, `<!-- no-announce -->` for no
post), and leave VERSION alone. After the merge into main the release is made by itself (auto-release.yml): it
raises the version, renames "## Unreleased" to it, builds the downloads into the release, and the website and the
Discord post follow.

## Unreleased

## 2.5
- A safety net at the output: extreme settings (COMB resonance and both EQs at their ends) could get up to 90 times louder than full level. It never gets beyond +6 dB now, normal sounds are untouched <!-- no-announce -->

## 2.4
- Fixed: CHORUS as QUAD or ENSEMBLE with FEEDBACK turned far up or down ran away: louder and louder within half a second, far beyond full level. It stays in bounds now, every other setting sounds as before

## 2.3
- Fix: when a DAW resets all controllers (CC 121) the sustain pedal is up again, no note stays held. <!-- no-announce -->

## 2.2
- The filter envelope now opens the filter all the way: with CUTOFF closed and the envelope amount at its end it used to stop short of the top. The lower half of the amount knob is as before, the upper half reaches further. Your projects and presets sound as they did. <!-- no-announce -->

## 2.1
- Turning a knob or automating it is smooth now: levels, effects and modulation amounts no longer move in small steps <!-- no-announce -->

## 2.0
- MPE: the slide (CC 74) no longer shuts the filter on controllers that start it at 0 (like the Osmose). New MPE SLIDE menu: UP ONLY (new default), AROUND KNOB (the old way, kept by older projects) or OFF, plus its depth. <!-- no-announce -->

## 1.9
- Windows: dragging the window's corner is smooth again. One picture is stretched, and drawn sharp the moment you stop. <!-- no-announce -->

## 1.8
- The display's glow is worked out with a fraction of the effort, and a repaint only copies its spot of the panel. <!-- no-announce -->
- Windows: the open window needs less CPU while knobs move, by automation or MIDI. It looks the same as before. <!-- no-announce -->
- While you drag the window's corner the panel is only stretched, and drawn sharp again the moment you stop. <!-- no-announce -->

## 1.7
- Fix: the echo no longer chirps when its TIME is thrown from one end to the other, and the first echo after a program change is in tune at once. <!-- no-announce -->

## 1.6
- A completely new look, closer to the original: dark metallic blue with lime names, everything in clear, centred plates, and a display with big characters that really glow
- Knobs, buttons and fader caps are rendered from their real shape and lit by one lamp; the buttons glow from inside
- The fader page got the same treatment: new fader caps, slots with depth, the same plates and print as the panel
- One view instead of two: the 4:3 layout is gone, and so are the program keypad and the buttons without a function (vocoder, inputs, power, phones). Programs: click the display, or FIND
- Menus: press MENU again for the next page, little lights in the display show where you are (the mouse wheel over the display works too)
- One FM switch for the chosen ring modulator or the noise; the main volume, FADERS and PHONE sit by the name

## 1.5
- The window opens smaller the first time: at most 70 % of the screen, so it fits inside a DAW's own frame; a size you have set yourself stays as it is <!-- no-announce -->

## 1.4
- MIDI Learn keeps the channel: the same CC on two channels can drive two controls (CH1 CC45 and CH2 CC45); CCs learned before still answer on every channel <!-- no-announce -->
- Fix: a knob turned with the mouse wheel just before the window closes no longer loses its automation in the DAW <!-- no-announce -->

## 1.3
- Fix: knobs and the mouse wheel send the DAW one clean automation move each (no stuck touch, no jagged curve); trackpad scrolling no longer races; the phone remote keeps the order of quick moves. <!-- no-announce -->

## 1.2
- New: the program menu opens your program folder (Explorer, Finder or file manager) and imports programs: .slova files or a .zip of them. (Thanks Wikter for the idea!) <!-- no-announce -->

## 1.1
- Fix: the window opens again at once - the drawn panel stays ready while the plugin is loaded instead of being drawn anew every time <!-- no-announce -->

## 1.0
- Version 1.0: version numbers are now the same scheme across all plugins. <!-- no-announce -->

## 0.8
- Panel buttons: a cap or its LED no longer stays lit (or dark) after the choice has moved on, e.g. the oscillator buttons, 1*3 and 2*3
- Select buttons (modulation destination and source, filter modulation source, LFO 1/2): the display now shows what the knobs edit, so it is clear they select and don't switch anything on or off

## 0.7
- Windows: no longer needs the Visual C++ runtime installed – fixes the plugin not showing up in some DAWs (e.g. Ableton Live on Windows 10). <!-- no-announce -->

## 0.6.20
- Sound: VCM key follow - each voice card now also has its own slight tuning scale, spot on at middle C and a few cents sharp or flat towards the ends of the keyboard, like the expo converters of real voice cards. <!-- no-announce -->

## 0.6.19
- Look: the Ko-fi cup has a rim now. <!-- no-announce -->

## 0.6.18
- New: a small Ko-fi button beside the ? (and "Support me on Ko-fi" in its menu). <!-- no-announce -->
- New: the Mac app has its own icon. <!-- no-announce -->
- Fix: built with JUCE 8.0.15 (window under Wine). <!-- no-announce -->

## 0.6.17
- Filter: the resonance gives out towards the very top, as an analogue filter's does - no piercing whistle with CUTOFF and RESONANCE all the way up. Self-oscillation below 10 kHz plays as before. <!-- no-announce -->

## 0.6.16
- Fix: a fast swipe on the phone remote could crash the DAW; a wrong key from one device no longer locks out your phone. <!-- no-announce -->
- Fix: program changes no longer click for a moment; MPE no longer switches itself on after a stuck note; MIDI Learn now writes clean automation; a project keeps its program by name. <!-- no-announce -->

## 0.6.15
- Fix: presets you moved or deleted (e.g. the Legacy folder) no longer come back on the next start or update. <!-- no-announce -->

## 0.6.14
- Smoother knobs (two smoothing stages, so DAW automation and the knob's steps glide without stairs): filter sweeps without zipper noise <!-- no-announce -->

## 0.6.13
- MIDI Learn in the plugin itself: right click on a control, "MIDI Learn", move a knob on your controller - works in every DAW (Ableton too) and the Standalone; "Forget MIDI" removes it; saved with the project <!-- no-announce -->

## 0.6.12
- HiDPI screens (Cubase on Windows at 150 % or 200 %): the window fits the screen, resize corner included <!-- no-announce -->

## 0.6.11
- Fixed: old hover-tip texts could stay on screen over the panel after the tip faded out (Windows, e.g. Studio One) until the window was resized. <!-- no-announce -->

## 0.6.10
- Drive gets louder evenly instead of dropping at the top, with anti-aliasing (ADAA) when driven hard <!-- no-announce -->

## 0.6.9
- MPE now switches itself on as soon as an MPE controller plays (or sends its MPE message) - no setting needed. The MPE switch still forces it on. <!-- no-announce -->

## 0.6.8
- Mac: the standalone app no longer crashes when you press "Bluetooth MIDI" in the Audio/MIDI settings - macOS now asks once for Bluetooth access and Bluetooth MIDI devices work <!-- no-announce -->

## 0.6.7
- VCO drift is slow and smooth now (a few cents over seconds, like a warm oscillator) instead of a fast pitch wobble
- Init Prog starts with drift at 0: a clean, stable oscillator

## 0.6.6
- Your own files (presets, settings) now live together in one main folder, Documents/swtdr34mz/<plugin>, instead of a folder per plugin directly in Documents. An existing folder moves in by itself on the first start. <!-- no-announce -->

## 0.6.5
- Your own presets come back: sounds saved in another place (an older name of the plugin's folder, or Documents/AppData when one of them was blocked on a start) are gathered once into your presets, folders included; nothing is overwritten or deleted <!-- no-announce -->

## 0.6.4
- New: the manual is now inside the plugin. "?" → Manual opens it right on the panel, no internet needed (Esc or X closes it). The online manual with pictures is still one click away. <!-- no-announce -->

## 0.6.3
- The power switch works now: off, the synth goes silent with a short fade, the panel goes dark and it stops using CPU; saved with the project <!-- no-announce -->

## 0.6.2
- Program browser: one clear list (factory programs, then your own), in a larger, high-contrast print that is easy to read

## 0.6.1
- Your own presets can live in folders now: every subfolder of your preset folder (Bass, Pluck, Pads ...) shows up as its own category in the preset menu <!-- no-announce -->

## 0.6.0
- A fresh start: the factory is now the INIT PATCH plus three SIGNATURE sounds to learn from - Lavalampe Pad (pad), Brass Section (poly) and Nova Bass (bass). SUPERLOVA is an instrument to learn, not a preset dispenser
- Already had SUPERLOVA? Your own programs stay right where they are, and the old factory programs are kept for you in Programs/Legacy
- New players get a short welcome card on the first start: start from INIT, learn from the SIGNATURE sounds, share your best sound on Discord - the Preset of the Month ships in the next update

## 0.5.3
- Fix: knobs and caps are fully solid - nothing shows through them anymore.

## 0.5.2
- MPE: switch it on in the patch menu - each note its own pitch bend (48 semitones), pressure and slide (CC 74); saved with the project

## 0.5.1
- Tests: the patch-change check no longer reports a reverb tail at -75 dB as a hanging note. <!-- no-announce -->

## 0.5.0
- New: VCM (the fader view, VOICE, also on the phone): every voice gets its own small, fixed character - its oscillators a few cents off, its filter a little brighter or darker, its envelopes a shade quicker or slower - like a real instrument built from voice cards. 0 = off, so existing sounds stay as they are.
- More air for the print: the arpeggiator's keys and the filter's lower knobs moved up, so no label sits on a line any more.
- The ? now sits right beside PHONE, and Section zoom can be switched on or off there (off by default).

## 0.4.17
- Fix: the oscillator buttons no longer leave you guessing what is on. A lit button is the one you are editing; a small LED next to it shows what is in use: a source that is heard (osc 1-3, 1*3, 2*3, noise), a destination that is modulated (mix, pitch, width, sync, hardness) and a mod source with a route (osc and filter).

## 0.4.16
<!-- no-announce -->
- Mac installer: the VST3 now goes into /Library/Audio/Plug-Ins/VST3/SWTDR34MZ (same as P0RT4L); an older copy right in VST3 is removed, so the DAW does not list it twice.

## 0.4.15
- Tests: the click test also moves the drives and the distortion. <!-- no-announce -->

## 0.4.14
- Tests: a click test (wave, the effects in and out, a cutoff jump while a chord sounds) and a NaN test with every parameter at random run on every build. <!-- no-announce -->

## 0.4.13
- Type a value: Cmd-click (Ctrl-click on Windows/Linux) a knob or fader, type the number (units as shown: k, Hz, ms, s ...) or a switch's setting, Enter. Esc or a click elsewhere closes the box.

## 0.4.12
- Fix: chord changes written in the DAW keep every note - a note shared by both chords (its new start arriving before the old end) no longer drops out of the arpeggio or gets cut.

## 0.4.11
- Fix: no more hanging notes when you change the program while holding keys (e.g. to a program with the arpeggiator or unison on, or back). Letting go of the keys now always ends the notes.

## 0.4.10
- Tests: the amp envelope's longest release is checked on every build. <!-- no-announce -->

## 0.4.9
- Fix: your own patches stay selected. After WRITE (or loading one of yours) the panel no longer jumps back to the last factory patch, and a project or DAW preset now remembers which patch was open, yours included (Cubase). (Thanks for the reports on Discord!)

## 0.4.8
- The display now also shows what you turn on a MIDI controller (MIDI learn) or what host automation moves: name and value, just like turning a knob with the mouse.

## 0.4.7
- Fix: Phone remote times out on some Windows PCs. The QR code could carry the address of Windows' Mobile Hotspot instead of your Wi-Fi. The plugin now picks the Wi-Fi first, and a new Network button in the PHONE panel switches to the next address if your PC has several. (Thanks Mywpmusic for the report!)
- Fix: Fast swipes on the phone remote no longer make a knob jump back and forth on a busy Wi-Fi.

## 0.4.6
- Fix: the window opens at the size you left it at again. The screen check from the last update shrank it too eagerly; now it only steps in when the window really would not fit on your screen. (Thanks Mywpmusic for the report!)

## 0.4.5
- Fix: the window no longer opens larger than your screen. A fresh install (or a size kept from a bigger screen) now opens at most about 86 % of the screen wide and 78 % high, so the title bar and the resize corner stay in reach - e.g. in Cubase. (Thanks jptoojptoo for the report!)

## 0.4.4
- Fix: the reverb's early reflections no longer pull to the left - both sides now get the same level. (Thanks MichealW WA for the report!)

## 0.4.3
<!-- no-announce -->
- A preset has a new name (same sound): Lavalampe Pad.

## 0.4.2
- Larger print on the panel, easier to read, also on a 1080p screen (and there the 4:3 button gives an even larger, more compact view). Long names get a little narrower instead of running into their neighbours or the frame.

## 0.4.1
<!-- no-announce -->
Fix: the phone remote connects at once - a phone browser's spare connections no longer hold it up, so no more scanning the QR code twice. The PHONE panel now says that Windows and the phone each ask once about network access.

## 0.4.0
New: TOOLTIPS. Hold the mouse over any knob, fader or button: its name and one line on what it does (the same words as in the new manual). New: the ? button: it opens the manual, and switches the tooltips off and on again (for all swtdr34mz plugins at once).

## 0.3.0
New: PHONE REMOTE. Click PHONE (part edit, under the plaque; in 4:3 above FADERS), switch it on and scan the QR code with your phone (same Wi-Fi). The phone gets the filter, the envelopes, the oscillator mix, the effects, Arp / Latch, detune, glide, ALL OFF and the programs - nothing to install. Windows may ask once about network access: allow it for private networks.
New: your own phone page: tap EDIT on the phone to choose what is on it - hide controls, add any other control of the plugin, move and rename them, pick knob, fader or list and make your own tabs. Saved on this computer; DEFAULT brings the original page back.

## 0.2.3
<!-- no-announce -->
New: a Mac installer (.pkg). Double-click it and the VST3, the AU and the standalone app go into the right folders - no copying and no Terminal (xattr) step any more. The first time, macOS asks once: System Settings -> Privacy & Security -> Open Anyway. Under Customize you can leave parts out.
Based on the installer Adrian Dantas (github.com/adriandantas) built for HYDRATE - thank you!

## 0.2.2

- Larger print on the panel, easier to read (users found it too small).
- The window opens as large as fits the screen the first time; after that it keeps the size you left it at.
- Fixed: the display could show garbage for a moment when the window opened (it read past its empty lines).

## 0.2.1

- Arp SPEED works with SYNC on too (the factory programs all sync the arp to the host): from its middle the knob
  doubles or halves the SYNC division, x16 faster to /16 slower; the display shows the step it makes ("Arp speed
  (sync)  32nd"). SYNC on Internal still runs free at 40-320 BPM.

## 0.2.0

- **FADERS** (part edit): switches to a fader page, as on JD-NEIN and SCHULTZ - in the rack's lime, at the panel's own
  size (the window does not grow), with the display on top and PANEL to switch back. Every important
  parameter straight to hand, no menus: the three oscillators, ring mod and noise, the matrix (the same choice as the
  panel's buttons), the filter, the three envelopes, both LFOs, voice, arpeggiator and effects. Faders for values, LEDs
  for a few choices, small windows for long lists; right-click: the DAW's menu (MIDI learn).
- Opens in 4:3 now (not so wide); the 4:3 button still switches to the long rack.

## 0.1.0

- First version: the Supernova II's voice - three oscillators with HARDNESS, virtual SYNC, SYNC SKEW, FORMANT WIDTH and
  pulse width; ring modulators 1*3 / 2*3 or FM; noise with its colour; the oscillators' and the filter's modulation
  matrices (LFO 1, LFO 2, ENV 2, ENV 3, wheel); the filter at 12 / 18 / 24 dB low / band / high, nine SPECIAL dual
  filters, OVERDRIVE with its curve, Q NORMALISE; three envelopes with A-D REPEAT, SUSTAIN RATE, SUSTAIN TIME, level and
  time tracking; two LFOs (slow / normal / fast into audio, delay fading in or out, slew, tempo sync); portamento,
  glissando, auto glide and preglide, unison up to 8, VCO drift; up to 32 voices.
- The arpeggiator (up, down, up/down 1 and 2, order, random, chord; 1-4 octaves; its own speed or the host's tempo).
- The seven effects: distortion, EQ, comb filter, chorus / phaser / quad chorus / ensemble / rotary, delay, reverb
  (eight rooms), pan / tremolo.
- The panel: the Supernova II rack in lime metallic lacquer, worked the Supernova's way (select buttons, menu pages in
  the VFD, data knobs, keypad, COMPARE, COPY, SOLO); the section zoom (a click on a section's name: it comes up
  sharp, the X / ESC / a click beside it goes back); 4:3 (part edit's button) for smaller screens, each layout keeping
  its own window size.
- 40 factory programs: pads, leads, basses, keys, arpeggios, effects and drums.
- VST3 (Windows, Mac, Linux), AU (Mac), LV2 and Standalone (Linux).
