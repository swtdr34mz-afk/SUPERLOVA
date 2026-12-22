/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 swtdr34mz (SUPERLOVA) */
/* The rack: the Supernova II's front, every section where it stands, in lime lacquer with metal flake in it - or, in
 * 4:3, the right half (LFOs, envelopes, effects, keypad, part edit) as a third row under the left. The coat, the print,
 * the frames, the knobs' scales, the jacks and the rack ears are one picture (drawn again only when the window grows;
 * under a section zoom the section is drawn again on its own, sharp); the knobs, the buttons and the VFD are drawn as
 * they change. */
#include "PluginEditor.h"
#include "SwtdGesture.h"
#include "BinaryData.h"
#include "Art.h"
#include <cmath>
#include <algorithm>

using namespace sn_ui;
using juce::Colour;

namespace {
constexpr float PI = 3.14159265f;
/* the Supernova's dark metallic blue; print in warm white, the titles in its colours; lime the accent (logo, Filter,
   Envelopes, the LFOs, part edit) */
const Colour C_COAT(0xff28438e), C_INK(0xffe8ecf4), C_RED(0xffff5a45), C_MAG(0xffff5cc0), C_PUR(0xffd08cff),
    C_TEAL(0xff7fd4ff), C_BLUE(0xffc3e236), C_GREEN(0xffc3e236), C_ORANGE(0xffff9a52), C_LIME(0xffc3e236);
constexpr float EAR = 92.0f;
constexpr float KD = 76.0f, KS = 66.0f;          /* the knobs: big, small */
juce::Image *coatImg[2] = { nullptr, nullptr };
float coatScale[2] = { 0, 0 };
/* 4:3: the right half's parts move by these (LFOs, envelopes, effects; keypad and part edit) */
const juce::Point<float> OFF_LOW(-1560.0f, 465.0f), OFF_KEYS(-442.0f, 861.0f);
} // namespace

void sn_ui::releasePanelImages()
{
    for (int k = 0; k < 2; k++) { delete coatImg[k]; coatImg[k] = nullptr; coatScale[k] = 0; }
}

PanelView::PanelView(Shell &s) : vfd(s), shell(s)
{
    setSize((int)W, (int)H);
    build();
    tag = juce::ImageCache::getFromMemory(BinaryData::swtdr34mztag_png, BinaryData::swtdr34mztag_pngSize);
}
PanelView::~PanelView()
{
    abortUpgrade.store(true);
    if (upgrader.joinable()) upgrader.join();
    delete upgraded.exchange(nullptr);
}

void PanelView::place(juce::Component *c, juce::Rectangle<int> r)
{
    placed.push_back({ c, { r, r.translated((int)std::lround(off.x), (int)std::lround(off.y)) } });
    c->setBounds(r);
}

Knob *PanelView::knob(std::function<int()> t, const juce::String &label, float x, float y, float d, Colour c, bool centreDot)
{
    auto *k = new Knob(shell, std::move(t), label, d);
    owned.emplace_back(k); addAndMakeVisible(k); controls.push_back(k);
    int size = (int)(d + 30);
    place(k, { (int)std::lround(x - (float)size * 0.5f), (int)std::lround(y - (float)size * 0.5f), size, size });
    dots.push_back({ { { x, y }, c2(x, y) }, d * 0.5f + 13.0f, c, centreDot });
    if (label.isNotEmpty()) text(x, y + d * 0.5f + 27.0f, label, 18.0f, C_INK);
    return k;
}

Button *PanelView::button(const juce::String &name, float x, float y, const juce::String &label, std::function<void()> press,
                          std::function<float()> lit, int labelPos, juce::Point<float> at43)
{
    /* (at43: its own place in 4:3, where the part's offset is not enough) */
    auto keep = off;
    if (at43.x >= 0) off = at43 - juce::Point<float>(x, y);
    auto *b = new Button(name);
    owned.emplace_back(b); addAndMakeVisible(b); buttons.push_back(b);
    place(b, { (int)std::lround(x - 50), (int)std::lround(y - 50), 100, 100 });
    b->onPress = std::move(press);
    b->lit = std::move(lit);
    if (label.isNotEmpty()) {
        if (labelPos == 0) text(x, y + 38.0f, label, 17.0f, C_INK);
        else if (labelPos == 1) text(x + 30.0f, y + 6.0f, label, 17.0f, C_INK, 0);
        else text(x, y - 28.0f, label, 17.0f, C_INK);
    }
    off = keep;
    return b;
}

void PanelView::section(juce::Rectangle<float> r, const juce::String &name, float tx, float ty, Colour c, float size, bool shaded,
                        juce::Rectangle<float> rc)
{
    if (rc.isEmpty()) rc = r + off;
    frames.push_back({ { r, rc }, shaded ? 1 : 0 });
    if (name.isNotEmpty()) {
        text(tx, ty, name, size, c, 0, true, 0.0f);
        /* (its name: where a click zooms - and room for the magnifier after it) */
        auto tab = szoom::tabFor(name, Fonts::get().heading(size), tx, ty - size * 0.82f, size * 1.05f);
        sections.push_back({ { r, rc }, { tab, tab + off }, name });
    }
}

std::vector<szoom::Section> PanelView::zoomSections() const
{
    std::vector<szoom::Section> v;
    for (auto &x : sections) v.push_back({ x.r.at(compact), x.title.at(compact) });
    return v;
}

juce::Rectangle<float> PanelView::sectionArea(const juce::String &name) const
{
    for (auto &x : sections) if (x.name.equalsIgnoreCase(name)) return x.r.at(compact);
    return {};
}

void PanelView::setLayout(bool k)
{
    compact = k;
    for (auto &p : placed) p.c->setBounds(p.r.at(k));
    setSize((int)width(), (int)height());
    face = {};
    faceScale = 0;
    repaint();
}

/* ----------------------------------------------------------------------------------- layout --- */
void PanelView::build()
{
    auto &S = shell;
    auto &P = S.proc;
    auto val = [&P](int p) { return P.value(p); };
    auto onoff = [&P](int p) { return [&P, p] { return P.value(p) > 0.5f ? 1.0f : 0.0f; }; };
    auto toggle = [&S, &P](int p) {
        return [&S, &P, p] {
            auto *par = P.param(p);
            swtd::gestureBegin(par); P.setValue(p, P.value(p) > 0.5f ? 0.0f : 1.0f); swtd::gestureEnd(par);
            S.touched(p);
        };
    };
    auto setTo = [&S, &P](int p, float v) {
        return [&S, &P, p, v] { auto *par = P.param(p); swtd::gestureBegin(par); P.setValue(p, v); swtd::gestureEnd(par); S.touched(p); };
    };
    auto isMenu = [&S](Menu m) { return [&S, m] { return S.menu == m ? (((juce::Time::getMillisecondCounter() / 350) & 1) ? 1.0f : 0.55f) : 0.0f; }; };
    auto menuBtn = [&S](Menu m) { return [&S, m] { S.openMenu(m); }; };
    (void)val;

    /* ---------------------------------------------------------------- left: the name, volume, phones, inputs */
    section({ EAR, 18, 220, 492 }, {}, 0, 0, C_INK);
    {   /* the POWER switch (drawn on the face; this is where it is pressed) */
        struct PowerSwitch : juce::Component {
            std::function<void()> onPress;
            void mouseDown(const juce::MouseEvent &) override { if (onPress) onPress(); }
        };
        auto *pw = new PowerSwitch();
        owned.emplace_back(pw); addAndMakeVisible(pw);
        pw->setMouseCursor(juce::MouseCursor::PointingHandCursor);
        pw->setTitle("power on/off");
        pw->onPress = [this] { shell.proc.powerOn.store(!shell.proc.powerOn.load()); repaint(); };
        auto keep = off; off = {};
        place(pw, { (int)EAR + 84, 112, 52, 52 });
        off = keep;
    }
    text(EAR + 110, 78, "swtdr34mz", 38.0f, C_INK, 1, true, -0.01f);
    knob([] { return P_VOLUME; }, "master volume", EAR + 110, 285, KD, C_INK);
    section({ EAR, 510, 220, 300 }, "inputs", EAR + 18, 550, C_TEAL, 26.0f, true);
    button("input menu", EAR + 178, 590, "menu", menuBtn(M_INPUT), isMenu(M_INPUT));

    /* ---------------------------------------------------------------- the program modes */
    float mx = EAR + 220;
    section({ mx, 18, 520, 135 }, {}, 0, 0, C_INK);
    {
        const char *names[] = { "perf", "prog", "find", "global", "compare", "write" };
        for (int k = 0; k < 6; k++) {
            float x = mx + 50 + (float)k * 84;
            std::function<void()> f;
            std::function<float()> l = [] { return 0.0f; };
            switch (k) {
            case 0: f = [&S] { S.say("Performances", "SUPERLOVA plays one program at a time"); }; break;
            case 1: f = [&S] { S.closeMenu(); S.lastTouched = -1; S.message.clear(); }; l = [&S] { return S.menu == M_NONE ? 1.0f : 0.0f; }; break;
            case 2: f = [&S, this] { S.choosePatch(&vfd); }; break;
            case 3: f = menuBtn(M_GLOBAL); l = isMenu(M_GLOBAL); break;
            case 4: f = [&S, &P] { P.toggleCompare(); S.closeMenu(); S.lastTouched = -1; }; l = [&P] { return P.comparing ? 1.0f : 0.0f; }; break;
            default: f = [&S] { S.startWrite(); }; break;
            }
            button(names[k], x, 78, names[k], f, l);
        }
        text(mx + 50 + 2 * 84 + 42, 40, "demo tracks", 15.0f, C_TEAL);
        juce::Line<float> l(mx + 50 + 2 * 84 - 6, 48, mx + 50 + 3 * 84 + 6, 48);
        lines.push_back({ { l, l }, 1.4f, C_TEAL });
    }
    /* ---------------------------------------------------------------- the arpeggiator */
    section({ mx, 153, 520, 192 }, "Arpeggiator", mx + 18, 192, C_MAG, 28.0f);
    button("arp menu", mx + 50, 226, "menu", menuBtn(M_ARP), isMenu(M_ARP));
    button("arp on", mx + 134, 226, "on/off", toggle(P_ARP_ON), onoff(P_ARP_ON))->param = [] { return P_ARP_ON; };
    button("arp latch", mx + 218, 226, "latch", toggle(P_ARP_LATCH), onoff(P_ARP_LATCH));
    button("arp mute", mx + 134, 290, "mute", toggle(P_ARP_MUTE), onoff(P_ARP_MUTE));
    button("arp keysync", mx + 218, 290, "key sync", toggle(P_ARP_KEYSYNC), onoff(P_ARP_KEYSYNC));
    knob([] { return P_ARP_SPEED; }, "speed", mx + 330, 252, KD, C_MAG);
    knob([] { return P_ARP_GATE; }, "gate time", mx + 450, 252, KD, C_MAG);

    /* ---------------------------------------------------------------- the vocoder, the page buttons */
    float vx = mx + 520;
    section({ vx, 18, 170, 327 }, "Vocoder", vx + 18, 60, C_PUR, 28.0f);
    button("vocoder menu", vx + 85, 120, "menu", menuBtn(M_VOCODER), isMenu(M_VOCODER));
    {
        auto *b = knob([] { return -1; }, "balance", vx + 85, 252, KD, C_PUR);
        b->onDead = [&S] { S.say("Vocoder balance", "the vocoder needs an audio input: a later version"); };
    }
    float px = vx + 170;
    section({ px, 18, 80, 327 }, {}, 0, 0, C_INK);
    button("page up", px + 40, 122, {}, [&S] { S.stepPage(-1); }, [] { return 0.0f; });
    button("page down", px + 40, 210, {}, [&S] { S.stepPage(1); }, [] { return 0.0f; });
    text(px + 40, 88, "page", 17.0f, C_INK);
    arrows = { { px + 40, 0 }, { px + 40, 0 } };

    /* ---------------------------------------------------------------- the display, its data knobs */
    float dx = px + 80;
    section({ dx, 18, 790, 327 }, {}, 0, 0, C_INK);
    text(dx + 395, 66, "S U P E R L O V A", 34.0f, C_LIME, 1, true, 0.0f);
    text(dx + 395, 94, "p o l y p h o n i c   s y n t h e s i z e r", 15.0f, C_INK);
    addAndMakeVisible(vfd);
    place(&vfd, { (int)(dx + 28), 122, 620, 150 });
    frames.push_back({ { { dx + 18, 112, 640, 170 }, { dx + 18, 112, 640, 170 } }, 2 });
    {
        auto *up = new DataKnob(S, 0, 64), *dn = new DataKnob(S, 1, 64);
        owned.emplace_back(up); owned.emplace_back(dn);
        addAndMakeVisible(up); addAndMakeVisible(dn);
        place(up, { (int)(dx + 720 - 47), 150 - 47, 94, 94 });
        place(dn, { (int)(dx + 720 - 47), 262 - 47, 94, 94 });
        text(dx + 720, 112, "data", 15.0f, C_INK);
    }

    /* ---------------------------------------------------------------- the keypad */
    float kx = dx + 790;
    off = OFF_KEYS;
    section({ kx, 18, 360, 327 }, "programs", kx + 18, 56, C_TEAL, 24.0f, false, { kx + OFF_KEYS.x - 82, 810, 524, 465 });
    button("bank", kx + 50, 118, "bank", [&S] { S.keypad(11); }, [&S] { return S.bank ? 1.0f : 0.0f; });
    {
        const char *keys[12] = { "1", "2", "3", "4", "5", "6", "7", "8", "9", "-1", "0", "+1" };
        const int code[12] = { 1, 2, 3, 4, 5, 6, 7, 8, 9, -1, 0, 10 };
        for (int k = 0; k < 12; k++) {
            float x = kx + 150 + (float)(k % 3) * 75, y = 92 + (float)(k / 3) * 70;
            int c = code[k];
            button(juce::String("key ") + keys[k], x, y, {}, [&S, c] { S.keypad(c); }, [] { return 0.0f; });
            text(x + 27, y - 14, keys[k], 16.0f, C_INK, 0);
        }
    }

    /* ---------------------------------------------------------------- part edit */
    float ex = kx + 360;
    /* (4:3: part edit goes into the gap at the end of the oscillators' row, two columns) */
    off = { 1670.0f - (ex + 18), 383.0f - 56.0f };
    section({ ex, 18, W - EAR - ex, 327 }, "part edit", ex + 18, 56, C_TEAL, 24.0f, false, { 1652, 345, 220, 465 });
    {
        const char *names[6] = { "tune", "velocity", "output", "midi", "polyphony", "range" };
        const Menu ms[6] = { M_TUNE, M_VEL, M_OUTPUT, M_MIDI, M_POLY, M_RANGE };
        for (int k = 0; k < 6; k++) {
            float x = ex + 60 + (float)(k % 3) * 100, y = 132 + (float)(k / 3) * 110;
            button(names[k], x, y, names[k], menuBtn(ms[k]), isMenu(ms[k]), 0, { 1712.0f + (float)(k % 2) * 104, 452.0f + (float)(k / 2) * 112 });
        }
        /* the layout: the rack, or 4:3 for smaller screens (NIQUE D0's way); in 4:3 it sits by the keypad */
        button("layout", ex + 400, 242, "4:3", [&S] { S.setLayout(!S.panel.isCompact()); }, [this] { return compact ? 1.0f : 0.0f; }, 0,
               { 1820.0f, 1200.0f });
        /* the fader page (as on JD-NEIN, SCHULTZ): in the rack's place, the same size; PANEL on it comes back */
        button("faders", ex + 400, 132, "faders", [&S] { S.setPalette(!S.paletteOpen()); }, [&S] { return S.paletteOpen() ? 1.0f : 0.0f; }, 0,
               { 1820.0f, 1090.0f });
        plaque = { { W - EAR - 110, 190 }, { 1580.0f, 1238.0f } };
        /* PHONE: the phone remote's QR code (lit while the remote is on); in 4:3 above FADERS */
        auto *phone = button("phone", W - EAR - 110, 262, "phone", {}, [&S] { return S.proc.remote.isEnabled() ? 1.0f : 0.0f; }, 0,
                             { 1820.0f, 980.0f });
        phone->onPress = [&S, phone] { S.proc.remote.showPanel(*phone); };
    }
    off = {};

    /* ---------------------------------------------------------------- the oscillators */
    float oy = 345;
    float ox = mx;
    section({ ox, oy, 560, 290 }, "Oscillators", ox + 18, oy + 38, C_RED, 30.0f);
    button("osc menu", ox + 50, oy + 85, "menu", menuBtn(M_OSC), isMenu(M_OSC));
    button("solo", ox + 130, oy + 85, "solo", [&S, &P] {
        int now = P.solo.load();
        P.solo.store(now == S.oscSel ? -1 : S.oscSel);
        S.say(P.solo.load() < 0 ? "Solo off" : "Solo on", P.solo.load() < 0 ? juce::String() : "only the chosen source is heard");
    }, [&P] { return P.solo.load() >= 0 ? 1.0f : 0.0f; });
    button("copy", ox + 210, oy + 85, "copy", [&S] {
        if (S.oscSel >= 3) { S.say("Copy", "only an oscillator can be copied"); return; }
        S.copying = !S.copying;
        if (S.copying) S.say("Copy oscillator " + juce::String(S.oscSel + 1), "To ?");
    }, [&S] { return S.copying ? 1.0f : 0.0f; });
    button("unison", ox + 470, oy + 85, "unison", toggle(P_UNISON), onoff(P_UNISON));
    {
        const char *src[6] = { "osc 1", "osc 2", "osc 3", "1*3", "2*3", "noise" };
        for (int k = 0; k < 6; k++) {
            float x = k < 3 ? ox + 50 + (float)k * 80 : ox + 310 + (float)(k - 3) * 80;
            button(src[k], x, oy + 160, src[k], [&S, &P, k] {
                if (S.copying && k < 3) {
                    S.copying = false;
                    if (k != S.oscSel) { P.copyOsc(S.oscSel, k); S.say("Oscillator " + juce::String(S.oscSel + 1) + " copied", "To oscillator " + juce::String(k + 1)); }
                    return;
                }
                S.copying = false;
                S.oscSel = k;
                if (P.solo.load() >= 0) P.solo.store(k);
                if (S.menu == M_OSC && k >= 3) S.closeMenu();
            }, [&P, &S, k] {
                /* the cap: the one being edited; the pilot LED: this source is heard (its mix up) */
                int mix = k < 3 ? P_OSC(k, OP_MIX) : k < 5 ? P_RING(k - 3, RP_MIX) : P_NOISE(NP_MIX);
                bool heard = sn_u127(P.value(mix)) > 0;
                return (S.oscSel == k ? 1.0f : 0.0f) + (heard ? (S.oscSel == k ? 2.0f : -1.0f) : 0.0f);
            });
        }
        /* the waves (the chosen oscillator's), the FM switches */
        auto wave = [&S, &P](int w) {
            return [&S, &P, w] {
                if (S.oscSel >= 3) { S.say("Not Available", "a waveform is an oscillator's"); return; }
                int p = P_OSC(S.oscSel, OP_WAVE);
                auto *par = P.param(p); swtd::gestureBegin(par); P.setValue(p, (float)w); swtd::gestureEnd(par);
                S.touched(p);
            };
        };
        auto waveLit = [&S, &P](int w) { return [&S, &P, w] { return S.oscSel < 3 && (int)std::lround(P.value(P_OSC(S.oscSel, OP_WAVE))) == w ? 1.0f : 0.0f; }; };
        button("square", ox + 50, oy + 235, "square", wave(WAVE_SQUARE), waveLit(WAVE_SQUARE));
        button("saw", ox + 130, oy + 235, "saw", wave(WAVE_SAW), waveLit(WAVE_SAW));
        button("special", ox + 210, oy + 235, "special", [&S] { S.say("Special waveforms", "audio inputs: a later version"); }, [] { return 0.0f; });
        const int fm[3] = { P_RING(0, RP_FM), P_RING(1, RP_FM), P_NOISE(NP_FM) };
        for (int k = 0; k < 3; k++) button("fm " + juce::String(k), ox + 310 + (float)k * 80, oy + 235, "fm", toggle(fm[k]), onoff(fm[k]))->param = [p = fm[k]] { return p; };
        juce::Line<float> l(ox + 265, oy + 130, ox + 265, oy + 278);
        lines.push_back({ { l, l }, 1.6f, Colour(0xc0080c1c) });
    }
    /* tune, voice control */
    section({ ox, oy + 290, 280, 175 }, "tune", ox + 18, oy + 320, C_RED, 24.0f, true);
    knob([&S] { return S.oscSel < 3 ? P_OSC(S.oscSel, OP_SEMI) : -1; }, "oct /semi", ox + 80, oy + 380, KD, C_RED, true)->onDead =
        [&S] { S.say("Not Available", "the ring modulators and the noise have no pitch of their own"); };
    knob([&S] { return S.oscSel < 3 ? P_OSC(S.oscSel, OP_CENTS) : -1; }, "cents", ox + 205, oy + 380, KD, C_RED, true)->onDead =
        [&S] { S.say("Not Available", "the ring modulators and the noise have no pitch of their own"); };
    section({ ox + 280, oy + 290, 280, 175 }, "voice control", ox + 298, oy + 320, C_RED, 24.0f, true);
    button("voice menu", ox + 330, oy + 372, "menu", menuBtn(M_VOICE), isMenu(M_VOICE));
    knob([] { return P_PORTA; }, "portamento", ox + 450, oy + 380, KD, C_RED);

    /* ---------------------------------------------------------------- the oscillators' matrix */
    float qx = ox + 560;
    section({ qx, oy, 260, 465 }, "modulation", qx + 70, oy + 38, C_RED, 24.0f, true);
    text(qx + 42, oy + 74, "destination", 15.0f, C_RED);
    text(qx + 220, oy + 74, "source", 15.0f, C_RED);
    {
        const char *dst[5] = { "mix", "pitch", "width", "sync", "hardness" };
        const char *src[5] = { "lfo 1", "lfo 2", "env 2", "env 3", "wheel" };
        for (int k = 0; k < 5; k++) {
            float y = oy + 118 + (float)k * 72;
            button(juce::String("dst ") + dst[k], qx + 42, y, dst[k], [&S, k] { S.oscDst = k; S.sayEditing(); }, [&S, &P, k] {
                /* the pilot LED: some source modulates this destination (of the chosen oscillator) */
                bool used = false;
                int sd = S.oscDst, ss = S.oscSrc; S.oscDst = k;
                for (int q = 0; q < 5 && !used; q++) { S.oscSrc = q; int t = S.modTarget(); used = t >= 0 && sn_u127(P.value(t)) != 64; }
                S.oscDst = sd; S.oscSrc = ss;
                bool sel = S.oscDst == k;
                return used ? (sel ? 3.0f : -1.0f) : (sel ? 1.0f : 0.0f);
            });
            button(juce::String("src ") + src[k], qx + 220, y, src[k], [&S, k] { S.oscSrc = k; S.sayEditing(); }, [&S, &P, k] {
                /* (a route in use: a pilot LED beside it; the cap: the source being edited) */
                int save = S.oscSrc; S.oscSrc = k; int t = S.modTarget(); S.oscSrc = save;
                bool used = t >= 0 && sn_u127(P.value(t)) != 64, sel = S.oscSrc == k;
                return used ? (sel ? 3.0f : -1.0f) : (sel ? 1.0f : 0.0f);
            });
        }
        knob([&S] { return S.levelTarget(); }, "level", qx + 131, oy + 190, KS, C_RED)->onDead = [&S] { S.say("Not Available", {}); };
        knob([&S] { return S.modTarget(); }, "mod", qx + 131, oy + 370, KS, C_RED, true)->onDead = [&S] { S.say("Not Available", {}); };
    }

    /* ---------------------------------------------------------------- the filter */
    float fx = qx + 260;
    section({ fx, oy, 520, 465 }, "Filter", fx + 18, oy + 38, C_TEAL, 30.0f);
    button("filter menu", fx + 45, oy + 92, "menu", menuBtn(M_FILTER), isMenu(M_FILTER));
    {
        const char *sl[3] = { "12dB", "18dB", "24dB" };
        for (int k = 0; k < 3; k++)
            button(sl[k], fx + 115 + (float)k * 62, oy + 92, sl[k], setTo(P_FILT(FP_SLOPE), (float)k), [&P, k] {
                return P.value(P_FILT(FP_SPECIAL)) < 0.5f && (int)std::lround(P.value(P_FILT(FP_SLOPE))) == k ? 1.0f : 0.0f; });
        button("special", fx + 45, oy + 172, "special", [&S, &P] {
            int p = P_FILT(FP_SPECIAL);
            auto *par = P.param(p);
            bool on = P.value(p) > 0.5f;
            if (on && S.menu != M_SPECIAL) { S.openMenu(M_SPECIAL); return; }
            swtd::gestureBegin(par); P.setValue(p, on ? 0.0f : 1.0f); swtd::gestureEnd(par);
            if (!on) S.openMenu(M_SPECIAL); else S.closeMenu();
        }, onoff(P_FILT(FP_SPECIAL)));
        texts.back().c = C_TEAL;
        const char *ty[3] = { "low", "band", "high" };
        for (int k = 0; k < 3; k++)
            button(ty[k], fx + 115 + (float)k * 62, oy + 172, ty[k], [&S, &P, k] {
                auto *a = P.param(P_FILT(FP_TYPE)), *b = P.param(P_FILT(FP_SPECIAL));
                swtd::gestureBegin(a); swtd::gestureBegin(b);
                P.setValue(P_FILT(FP_TYPE), (float)k); P.setValue(P_FILT(FP_SPECIAL), 0.0f);
                swtd::gestureEnd(a); swtd::gestureEnd(b);
                S.touched(P_FILT(FP_TYPE));
                if (S.menu == M_SPECIAL) S.closeMenu();
            }, [&P, k] { return P.value(P_FILT(FP_SPECIAL)) < 0.5f && (int)std::lround(P.value(P_FILT(FP_TYPE))) == k ? 1.0f : 0.0f; });
        knob([] { return P_FILT(FP_FREQ); }, "frequency", fx + 80, oy + 265, KD, C_TEAL);
        knob([] { return P_FILT(FP_RES); }, "resonance", fx + 215, oy + 265, KD, C_TEAL);
        knob([] { return P_FILT(FP_DRIVE); }, "overdrive", fx + 80, oy + 384, KD, C_TEAL);
        knob([] { return P_FILT(FP_QNORM); }, "Q norm", fx + 215, oy + 384, KD, C_TEAL);
    }
    float gx = fx + 300;
    section({ gx, oy, 220, 465 }, "modulation", gx + 40, oy + 38, C_TEAL, 24.0f, true);
    text(gx + 180, oy + 74, "source", 15.0f, C_TEAL);
    {
        const char *src[5] = { "lfo 1", "lfo 2", "env 2", "env 3", "wheel" };
        for (int k = 0; k < 5; k++)
            button(juce::String("fsrc ") + src[k], gx + 180, oy + 118 + (float)k * 72, src[k], [&S, k] { S.filtSrc = k; static const char *const N[5] = { "LFO 1", "LFO 2", "ENV 2", "ENV 3", "wheel" }; S.sayEditing(juce::String("Filter mod depth from ") + N[k]); }, [&S, &P, k] {
                bool used = sn_u127(P.value(P_FILT(FP_MOD_FREQ + k))) != 64 || sn_u127(P.value(P_FILT(FP_MOD_RES + k))) != 64, sel = S.filtSrc == k;
                return used ? (sel ? 3.0f : -1.0f) : (sel ? 1.0f : 0.0f);
            });
        knob([&S] { return P_FILT(FP_MOD_FREQ + S.filtSrc); }, "freq", gx + 76, oy + 190, KS, C_TEAL, true);
        knob([&S] { return P_FILT(FP_MOD_RES + S.filtSrc); }, "reso/width", gx + 76, oy + 370, KS, C_TEAL, true);
    }

    /* ---------------------------------------------------------------- the LFOs */
    float lx = gx + 220;
    off = OFF_LOW;
    section({ lx, oy, 290, 465 }, "LFOs", lx + 18, oy + 38, C_BLUE, 30.0f);
    button("lfo menu", lx + 50, oy + 92, "menu", menuBtn(M_LFO), isMenu(M_LFO));
    button("lfo1", lx + 140, oy + 92, "lfo 1", [&S] { S.lfoSel = 0; S.sayEditing("LFO 1"); }, [&S] { return S.lfoSel == 0 ? 1.0f : 0.0f; });
    button("lfo2", lx + 225, oy + 92, "lfo 2", [&S] { S.lfoSel = 1; S.sayEditing("LFO 2"); }, [&S] { return S.lfoSel == 1 ? 1.0f : 0.0f; });
    {
        const char *w[4] = { "square", "saw", "tri", "s/h" };
        for (int k = 0; k < 4; k++)
            button(juce::String("lfo ") + w[k], lx + 42 + (float)k * 68, oy + 172, w[k], [&S, &P, k] {
                int p = P_LFO(S.lfoSel, LP_WAVE);
                auto *par = P.param(p); swtd::gestureBegin(par); P.setValue(p, (float)k); swtd::gestureEnd(par); S.touched(p);
            }, [&S, &P, k] { return (int)std::lround(P.value(P_LFO(S.lfoSel, LP_WAVE))) == k ? 1.0f : 0.0f; });
        const char *rg[3] = { "slow", "normal", "fast" };
        for (int k = 0; k < 3; k++)
            button(juce::String("lfo ") + rg[k], lx + 55 + (float)k * 90, oy + 252, rg[k], [&S, &P, k] {
                int p = P_LFO(S.lfoSel, LP_RANGE);
                auto *par = P.param(p); swtd::gestureBegin(par); P.setValue(p, (float)k); swtd::gestureEnd(par); S.touched(p);
            }, [&S, &P, k] { return (int)std::lround(P.value(P_LFO(S.lfoSel, LP_RANGE))) == k ? 1.0f : 0.0f; });
        knob([&S] { return P_LFO(S.lfoSel, LP_SPEED); }, "speed", lx + 80, oy + 378, KD, C_BLUE);
        knob([&S] { return P_LFO(S.lfoSel, LP_DELAY); }, "delay", lx + 210, oy + 378, KD, C_BLUE);
    }

    /* ---------------------------------------------------------------- the envelopes */
    float nx = lx + 290;
    section({ nx, oy, 470, 465 }, "Envelopes", nx + 18, oy + 38, C_GREEN, 30.0f);
    button("env menu", nx + 50, oy + 92, "menu", menuBtn(M_ENV), isMenu(M_ENV));
    {
        const char *en[3] = { "env 1 (amp)", "env 2", "env 3" };
        for (int k = 0; k < 3; k++)
            button(en[k], nx + 145 + (float)k * 90, oy + 92, en[k], [&S, k] { S.envSel = k; if (S.menu == M_ENV) S.page = 0; },
                   [&S, k] { return S.envSel == k ? 1.0f : 0.0f; });
        button("env trigger", nx + 420, oy + 92, "trigger", [&S, &P] {
            int p = P_ENV(S.envSel, EP_MULTI);
            auto *par = P.param(p); swtd::gestureBegin(par); P.setValue(p, P.value(p) > 0.5f ? 0.0f : 1.0f); swtd::gestureEnd(par); S.touched(p);
        }, [&S, &P] { return P.value(P_ENV(S.envSel, EP_MULTI)) > 0.5f ? 1.0f : 0.0f; });
        text(nx + 420, oy + 54, "multi", 15.0f, C_GREEN);
        const char *kn[4] = { "attack", "decay", "sustain", "release" };
        const int ep[4] = { EP_A, EP_D, EP_S, EP_R };
        for (int k = 0; k < 4; k++) {
            int p = ep[k];
            knob([&S, p] { return P_ENV(S.envSel, p); }, kn[k], nx + 70 + (float)k * 110, oy + 225, KD, C_GREEN);
        }
        knob([&S] { return P_ENV(S.envSel, EP_VEL); }, "velocity", nx + 70, oy + 375, KD, C_GREEN, true);
        knob([&S] { return S.envSel == 0 ? P_LEVEL : P_ENV(S.envSel, EP_DELAY); }, "delay / level", nx + 180, oy + 375, KD, C_GREEN);
        knob([&S] { return P_ENV(S.envSel, EP_TRACK); }, "track", nx + 290, oy + 375, KD, C_GREEN, true);
        button("overload", nx + 405, oy + 360, "overload", [&S, &P] {
            S.say("Overload / poly limit", P.overload.load() ? "the program clips: turn its level down" : P.polyLimit.load() ? "voices were taken: more than the polyphony" : "all fine");
        }, [&P] { return P.overload.load() ? 1.0f : P.polyLimit.load() ? 0.5f : 0.0f; });
        text(nx + 405, oy + 418, "(poly limit)", 14.0f, C_INK);
    }

    /* ---------------------------------------------------------------- the effects */
    float fxx = nx + 470;
    section({ fxx, oy, W - EAR - fxx, 465 }, "Effects", fxx + 18, oy + 38, C_ORANGE, 30.0f);
    {
        struct Fx { const char *name; int p; Menu m; bool bip; };
        const Fx f[6] = { { "distortion", P_DIST, M_DIST, false }, { "reverb", P_REV, M_REV, false },
                          { "chorus/phaser", P_CHO, M_CHO, false }, { "delay", P_DLY, M_DLY, false },
                          { "pan / trem", P_PAN, M_PAN, true }, { "comb / EQ", P_COMB, M_COMB, true } };
        for (int k = 0; k < 6; k++) {
            float x = fxx + 70 + (float)(k % 2) * 200, y = oy + 125 + (float)(k / 2) * 125;
            int p = f[k].p;
            text(x + 40, y - 46, f[k].name, 17.0f, C_ORANGE);
            knob([p] { return p; }, {}, x, y + 8, KS, C_ORANGE, f[k].bip);
            button(juce::String("fx menu ") + f[k].name, x + 90, y + 8, "menu", menuBtn(f[k].m), isMenu(f[k].m), 0);
        }
    }

    off = {};
    /* (the panel's bottom edge, the sections' frame) */
    frames.push_back({ { { EAR, 18, W - 2 * EAR, 792 }, { EAR, 18, WC - 2 * EAR, HC - 38 } }, 3 });
}

/* --------------------------------------------------------------------------------- the face --- */
static juce::Image makeCoat(bool compact, float s, const std::atomic<bool> *abort, juce::Rectangle<float> part = {})
{
    /* where hands go: the volume, the filter, the matrix, the data knobs; fingerprints near them, never on a knob */
    std::vector<juce::Rectangle<float>> wear = { { 1290, 560, 380, 200 }, { 150, 220, 200, 140 }, { 1650, 90, 220, 220 }, { 940, 470, 200, 280 } };
    std::vector<sn_art::Print> prints = { { { 1255, 690 }, 8.5f, 0.4f, 11 }, { { 1560, 505 }, 8.0f, -0.3f, 12 }, { { 245, 205 }, 8.0f, 1.2f, 13 },
                                          { { 1790, 300 }, 8.5f, 0.1f, 14 }, { { 905, 790 }, 8.0f, -0.6f, 16 } };
    if (compact) prints.push_back({ { 1010, 1240 }, 9.0f, 0.8f, 15 }), prints.push_back({ { 520, 1120 }, 8.5f, 0.3f, 17 });
    else prints.push_back({ { 2790, 760 }, 9.0f, 0.8f, 15 }), prints.push_back({ { 2210, 655 }, 8.5f, 0.3f, 17 });
    int w = (int)(compact ? PanelView::WC : PanelView::W), h = (int)(compact ? PanelView::HC : PanelView::H);
    return sn_art::paint(w, h, s, C_COAT, 0x5A7u, sn_art::LAMP, wear, prints, abort, 0.9f, 0.95f, part);
}

void PanelView::composeFace(float s)
{
    faceScale = s;
    faceCompact = compact;
    face = juce::Image(juce::Image::ARGB, (int)std::lround(width() * s), (int)std::lround(height() * s), true);
    juce::Graphics fg(face);
    fg.addTransform(juce::AffineTransform::scale(s));
    paintFace(fg, *coatImg[compact ? 1 : 0], { 0, 0, width(), height() });
}

void PanelView::renderFaceNow(float s)
{
    int k = compact ? 1 : 0;
    if (coatImg[k] == nullptr || coatScale[k] < s - 0.01f) { delete coatImg[k]; coatImg[k] = new juce::Image(makeCoat(compact, s, nullptr)); coatScale[k] = s; }
    composeFace(s);
}

void PanelView::startUpgrade(float s)
{
    if (upgrader.joinable()) upgrader.join();
    delete upgraded.exchange(nullptr);
    upgrading = true;
    upgradedScale = s; upgradedCompact = compact;
    bool k = compact;
    upgrader = std::thread([this, s, k] {
        auto *im = new juce::Image(makeCoat(k, s, &abortUpgrade));
        if (abortUpgrade.load() || !im->isValid()) { delete im; return; }
        delete upgraded.exchange(im);
    });
}

/* (on the message thread, from tick: the finer picture, when the thread has it) */
void PanelView::takeUpgrade()
{
    auto *im = upgraded.exchange(nullptr);
    if (im == nullptr) return;
    if (upgrader.joinable()) upgrader.join();
    const int i = upgradedCompact ? 1 : 0;
    const float s = upgradedScale;
    if (s > coatScale[i]) { delete coatImg[i]; coatImg[i] = new juce::Image(*im); coatScale[i] = s; }
    delete im;
    upgrading = false;
    if (compact == upgradedCompact) composeFace(coatScale[i]);
    repaint();
}

void PanelView::paintFace(juce::Graphics &g, const juce::Image &coat, juce::Rectangle<float> coatArea)
{
    auto &F = Fonts::get();
    const bool k = compact;
    const float Wd = width(), Hd = height();
    g.fillAll(Colour(0xff0a0a0b));
    juce::Path panelShape;
    panelShape.addRoundedRectangle(2.0f, 2.0f, Wd - 4.0f, Hd - 6.0f, 7.0f);
    {
        juce::Graphics::ScopedSaveState ss(g);
        g.reduceClipRegion(panelShape);
        g.drawImage(coat, coatArea, juce::RectanglePlacement::stretchToFit);
    }
    /* the edge of the panel: rolled, light along the top, dark under */
    g.setColour(Colour(0x55fffff0)); g.drawLine(10, 3.2f, Wd - 10, 3.2f, 1.2f);
    g.setColour(Colour(0x90000000)); g.strokePath(panelShape, juce::PathStrokeType(1.6f));
    g.setColour(Colour(0x40000000)); g.drawLine(10, Hd - 5.0f, Wd - 10, Hd - 5.0f, 2.0f);

    /* the shaded sub-panels, the VFD's window, the frames */
    for (auto &f : frames) {
        auto r = f.r.at(k);
        if (f.kind == 1) {
            g.setColour(Colour(0x26000818)); g.fillRect(r.reduced(2.0f));
        } else if (f.kind == 2) {
            sn_art::recess(g, r, 4.0f, 5.0f);
            g.setColour(Colour(0xff050507)); g.fillRoundedRectangle(r, 4.0f);
            g.setColour(Colour(0x30ffffff)); g.drawRoundedRectangle(r.expanded(1.0f), 5.0f, 0.8f);
        }
    }
    for (auto &f : frames) {
        if (f.kind == 2) continue;
        auto r = f.r.at(k);
        g.setColour(Colour(0xe0060914));
        g.drawRect(r, f.kind == 3 ? 4.0f : 3.2f);
        g.setColour(Colour(0x18c8d8ff)); g.drawLine(r.getX() + 3, r.getBottom() + 1.8f, r.getRight() - 3, r.getBottom() + 1.8f, 0.6f);
    }
    for (auto &l : lines) { g.setColour(l.c); g.drawLine(l.l.at(k), l.w); }
    /* the page arrows */
    {
        float x = arrows.at(k).x;
        juce::Path a, b;
        a.addTriangle(x - 8, 164, x + 8, 164, x, 152);
        b.addTriangle(x - 8, 252, x + 8, 252, x, 264);
        g.setColour(C_INK); g.fillPath(a); g.fillPath(b);
    }
    /* the knobs' scales: eleven dots, the section's colour (a bigger one at the middle of a bipolar knob) */
    for (auto &d : dots)
        for (int q = 0; q <= 10; q++) {
            auto c = d.c.at(k);
            float a = (-0.75f + 0.15f * (float)q) * PI;
            float x = c.x + std::sin(a) * d.r, y = c.y - std::cos(a) * d.r;
            float rr = (d.centre && q == 5) ? 3.6f : (q == 0 || q == 10) ? 3.0f : 2.4f;
            g.setColour(Colour(0x28000000)); g.fillEllipse(x - rr + 0.4f, y - rr + 0.6f, rr * 2, rr * 2);
            g.setColour(d.col); g.fillEllipse(x - rr, y - rr, rr * 2, rr * 2);
        }
    /* the print: ink on the lacquer, a hair of shadow */
    for (auto &t : texts) {
        auto font = t.bold ? F.heading(t.size) : F.print(t.size);
        font = font.withExtraKerningFactor(t.kern);
        auto at = t.at.at(k);
        float w = juce::GlyphArrangement::getStringWidth(font, t.s);
        if (t.just == 1) {
            /* (a centred name no wider than the room to its neighbours on its line: squeezed a little, never into them) */
            float room = 1.0e6f;
            for (auto &o : texts)
                if (&o != &t && o.just == 1) {
                    auto oa = o.at.at(k);
                    if (std::abs(oa.y - at.y) < 4.0f && std::abs(oa.x - at.x) > 1.0f) room = std::min(room, std::abs(oa.x - at.x) - 8.0f);
                }
            /* (... nor past the edges of the smallest frame it sits in) */
            const juce::Rectangle<float> *in = nullptr;
            for (auto &fr : frames) {
                auto &rr = fr.r.at(k);
                if (fr.kind != 3 && rr.contains(at) && (in == nullptr || rr.getWidth() < in->getWidth())) in = &rr;
            }
            if (in != nullptr) room = std::min(room, 2.0f * std::min(at.x - in->getX(), in->getRight() - at.x) - 8.0f);
            if (w > room && room > 10.0f) { font = font.withHorizontalScale(juce::jmax(0.65f, room / w)); w = juce::GlyphArrangement::getStringWidth(font, t.s); }
        }
        float x = t.just == 1 ? at.x - w * 0.5f : t.just == 2 ? at.x - w : at.x;
        g.setFont(font);
        g.setColour(Colour(0x22000000));
        g.drawSingleLineText(t.s, (int)std::lround(x + 0.5f), (int)std::lround(at.y + 0.6f));
        g.setColour(t.c);
        g.drawSingleLineText(t.s, (int)std::lround(x), (int)std::lround(at.y));
    }
    /* power, phones, the inputs' jacks */
    sn_art::powerButton(g, { EAR + 90, 118, 40, 40 });
    {
        auto f = F.print(17.0f);
        g.setFont(f); g.setColour(C_INK);
        auto ctr = [&](const juce::String &s, float x, float y) { g.drawSingleLineText(s, (int)std::lround(x - juce::GlyphArrangement::getStringWidth(f, s) * 0.5f), (int)y); };
        ctr("power on/off", EAR + 110, 190);
        ctr("headphones", EAR + 110, 485);
        ctr("input/switch 1", EAR + 82, 690);
        ctr("input/switch 2", EAR + 82, 792);
    }
    sn_art::jack(g, { EAR + 110, 430 }, 22.0f);
    sn_art::jack(g, { EAR + 82, 640 }, 20.0f);
    sn_art::jack(g, { EAR + 82, 742 }, 20.0f);
    /* the rack ears: slots each side, a screw in two of them, the scratches screws leave */
    const std::vector<float> slots = k ? std::vector<float>{ 128.0f, 646.0f, 1166.0f } : std::vector<float>{ 128.0f, 700.0f };
    for (int side = 0; side < 2; side++) {
        float x = side ? Wd - EAR * 0.5f : EAR * 0.5f;
        for (float y : slots) sn_art::rackSlot(g, { x - 27, y - 15, 54, 30 });
    }
    sn_art::rackScrew(g, { EAR * 0.5f - 6, 128 }, 11.0f, 0xA11u);
    sn_art::rackScrew(g, { Wd - EAR * 0.5f + 5, slots.back() }, 11.0f, 0xA12u);
    sn_art::scratch(g, { 24, 112 }, -0.25f, 26, 0.3f, 0.55f, 0x51u);
    sn_art::scratch(g, { 30, 150 }, 0.15f, 18, -0.2f, 0.35f, 0x52u);
    sn_art::scratch(g, { Wd - 70, slots.back() - 18 }, 0.4f, 22, 0.2f, 0.5f, 0x53u);
    sn_art::scratch(g, { Wd - 52, slots.back() + 28 }, -0.1f, 16, 0.1f, 0.3f, 0x54u);
    sn_art::scratch(g, { 1680, Hd - 12 }, 0.02f, 34, 0.1f, 0.3f, 0x55u);
    /* the brand's plaque (part edit's corner) */
    if (tag.isValid()) {
        float pw = 150.0f, ph = pw * (float)tag.getHeight() / (float)juce::jmax(1, tag.getWidth());
        auto r = juce::Rectangle<float>(pw, ph).withCentre(plaque.at(k));
        sn_art::recess(g, r.expanded(3), 3.0f, 3.0f);
        g.setColour(Colour(0xff050506)); g.fillRoundedRectangle(r.expanded(3), 3.0f);
        g.drawImage(tag, r);
        g.setColour(Colour(0x16ffffff)); g.fillRect(r.withHeight(r.getHeight() * 0.3f));
    }
}

void PanelView::paint(juce::Graphics &g)
{
    const float density = g.getInternalContext().getPhysicalPixelScaleFactor();
    /* (under a zoom the whole picture stays about the size it has without it; the section is drawn sharp below) */
    const float full = sharp.fullCapped(density, width(), height(), 24.0f);
    const float need = juce::jlimit(1.0f, 2.5f, std::ceil(full * 2.0f) / 2.0f);
    const int k = compact ? 1 : 0;
    if (!face.isValid() || faceCompact != compact) {
        float s0 = juce::jmin(need, 1.0f);
        if (coatImg[k] == nullptr || coatScale[k] < s0 - 0.01f) { delete coatImg[k]; coatImg[k] = new juce::Image(makeCoat(compact, s0, nullptr)); coatScale[k] = s0; }
        composeFace(coatScale[k]);
    }
    if (need > faceScale + 0.01f && !upgrading && !sharp.moving) {
        if (coatScale[k] >= need - 0.01f) composeFace(coatScale[k]);
        else startUpgrade(need);
    }
    g.drawImage(face, juce::Rectangle<float>(0, 0, width(), height()), juce::RectanglePlacement::stretchToFit);
    sharp.draw(g, density, faceScale, [this](juce::Graphics &zg, float zd) {
        /* the shown section's coat made anew at its size (the grain, the oil, the dust where they are on the whole) */
        auto part = sharp.r.expanded(4.0f).getIntersection({ 0, 0, width(), height() });
        auto coat = makeCoat(compact, juce::jmin(zd, 3.5f), nullptr, part);
        paintFace(zg, coat, part);
    });
}

void PanelView::paintOverChildren(juce::Graphics &g)
{
    if (shell.proc.powerOn.load()) return;
    /* POWER off: every light out, the panel in the dark - only the switch itself to be found */
    g.saveState();
    g.excludeClipRegion(juce::Rectangle<int>((int)EAR + 84, 112, 52, 52));
    g.setColour(juce::Colour(0xc0000000));
    g.fillRect(getLocalBounds());
    g.restoreState();
}

void PanelView::tick()
{
    takeUpgrade();
    for (auto *c : controls) if (c->changed()) c->repaint();
    for (auto *b : buttons) b->refresh();
    vfd.refresh();
}
