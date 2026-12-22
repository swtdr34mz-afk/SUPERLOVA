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
const Colour C_COAT(0xff2d4c9c), C_INK(0xffe8ecf4), C_RED(0xffff5a45), C_MAG(0xffff5cc0), C_PUR(0xffd08cff),
    C_TEAL(0xff7fd4ff), C_BLUE(0xffc3e236), C_GREEN(0xffc3e236), C_ORANGE(0xffff9a52), C_LIME(0xffc3e236);
constexpr float EAR = 92.0f;
constexpr float KD = 76.0f, KS = 66.0f;          /* the knobs: big, small */
constexpr float X0 = EAR + 20.0f, Y1 = 30.0f, Y2 = Y1 + 346.0f, Y3 = Y2 + 346.0f, Y4 = Y3 + 346.0f;   /* the plates' rows */
juce::Image *coatImg[2] = { nullptr, nullptr };
float coatScale[2] = { 0, 0 };
/* 4:3: the right half's parts move by these (LFOs, envelopes, effects; keypad and part edit) */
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

void PanelView::plate(juce::Rectangle<float> r, const juce::String &name, Colour c)
{
    /* a plate (PROBLEM 10's way): a darker field, a thin line round it, the name centred in its top line */
    const float size = 25.0f;
    auto rc = r + off;
    float tw = name.isEmpty() ? 0.0f : juce::GlyphArrangement::getStringWidth(Fonts::get().heading(size), name);
    frames.push_back({ { r, rc }, 4, tw });
    if (name.isNotEmpty()) {
        text(r.getCentreX(), r.getY() + size * 0.36f, name, size, Colour(0xff07080c), 1, true, 0.02f);   /* (the plates' names printed black) */
        auto tab = szoom::tabFor(name, Fonts::get().heading(size), r.getCentreX() - tw * 0.5f, r.getY() - size * 0.46f, size * 1.05f);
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

    /* The panel: plates in three rows (four in 4:3), each group of the Supernova's where the original has it - the
       programmer and the arpeggiator on top, the sound's path below (oscillators, their matrix, the filter), the
       shaping last (tune, envelopes, effects). A plate is placed once; `at` moves it for 4:3. */
    auto at = [this](float xw, float yw, float xc, float yc) { off = { xc - xw, yc - yw }; return juce::Point<float>(xw, yw); };
    const float RH = 330.0f;                              /* a row's height */
    /* Every group is centred in its plate from what really shows: a button is its cap (17 up) and its name (42 down),
       a knob its dots (54 up for the big one, 49 for the small) and its name (69 / 64 down). So in a plate 330 high
       (centre 165): 3 rows of buttons 85 apart start at 67.5, 2 rows 110 apart at 97.5; 2 rows of knobs 130 apart at
       92.5 (big and small alike). */

    /* ---------------------------------------------------------------- the programmer: name, display, data, volume */
    {
        auto o = at(X0, Y1, X0, Y1);
        float x = o.x, y = o.y;
        plate({ x, y, 800, RH }, "Program", C_TEAL);
        addAndMakeVisible(vfd);
        place(&vfd, { (int)(x + 45), (int)(y + 47), 580, 150 });
        frames.push_back({ { { x + 35, y + 37, 600, 170 }, { x + 35 + off.x, y + 37 + off.y, 600, 170 } }, 2 });
        auto *up = new DataKnob(S, 0, 64), *dn = new DataKnob(S, 1, 64);
        owned.emplace_back(up); owned.emplace_back(dn);
        addAndMakeVisible(up); addAndMakeVisible(dn);
        place(up, { (int)(x + 718 - 47), (int)(y + 90 - 47), 94, 94 });
        place(dn, { (int)(x + 718 - 47), (int)(y + 215 - 47), 94, 94 });
        text(x + 718, y + 146, "data", 16.0f, C_INK);
        text(x + 718, y + 271, "value", 16.0f, C_INK);
        const char *names[5] = { "prog", "find", "global", "compare", "write" };
        for (int k = 0; k < 5; k++) {
            std::function<void()> f;
            std::function<float()> l = [] { return 0.0f; };
            switch (k) {
            case 0: f = [&S] { S.closeMenu(); S.lastTouched = -1; S.message.clear(); }; l = [&S] { return S.menu == M_NONE ? 1.0f : 0.0f; }; break;
            case 1: f = [&S, this] { S.choosePatch(&vfd); }; break;
            case 2: f = menuBtn(M_GLOBAL); l = isMenu(M_GLOBAL); break;
            case 3: f = [&S, &P] { P.toggleCompare(); S.closeMenu(); S.lastTouched = -1; }; l = [&P] { return P.comparing ? 1.0f : 0.0f; }; break;
            default: f = [&S] { S.startWrite(); }; break;
            }
            button(names[k], x + 115 + (float)k * 110, y + 252, names[k], f, l);
        }
    }
    /* ---------------------------------------------------------------- the arpeggiator */
    {
        auto o = at(X0 + 816, Y1, X0 + 816, Y1);
        float x = o.x, y = o.y;
        plate({ x, y, 500, RH }, "Arpeggiator", C_MAG);
        button("arp menu", x + 80, y + 97.5f, "menu", menuBtn(M_ARP), isMenu(M_ARP));
        button("arp on", x + 170, y + 97.5f, "on/off", toggle(P_ARP_ON), onoff(P_ARP_ON))->param = [] { return P_ARP_ON; };
        button("arp latch", x + 260, y + 97.5f, "latch", toggle(P_ARP_LATCH), onoff(P_ARP_LATCH));
        button("arp mute", x + 125, y + 207.5f, "mute", toggle(P_ARP_MUTE), onoff(P_ARP_MUTE));
        button("arp keysync", x + 215, y + 207.5f, "key sync", toggle(P_ARP_KEYSYNC), onoff(P_ARP_KEYSYNC));
        knob([] { return P_ARP_SPEED; }, "speed", x + 410, y + 92.5f, KD, C_MAG);
        knob([] { return P_ARP_GATE; }, "gate time", x + 410, y + 222.5f, KD, C_MAG);
    }
    /* ---------------------------------------------------------------- part edit */
    {
        auto o = at(X0 + 1332, Y1, X0 + 1332, Y1);
        float x = o.x, y = o.y;
        plate({ x, y, 340, RH }, "Part Edit", C_TEAL);
        const char *names[6] = { "tune", "velocity", "output", "midi", "polyphony", "range" };
        const Menu ms[6] = { M_TUNE, M_VEL, M_OUTPUT, M_MIDI, M_POLY, M_RANGE };
        for (int k = 0; k < 6; k++)
            button(names[k], x + 70 + (float)(k % 3) * 100, y + 97.5f + (float)(k / 3) * 110, names[k], menuBtn(ms[k]), isMenu(ms[k]));
    }
    /* ---------------------------------------------------------------- the LFOs */
    {
        auto o = at(X0 + 1688, Y1, X0 + 1232, Y2);
        float x = o.x, y = o.y;
        plate({ x, y, 640, RH }, "LFOs", C_LIME);
        button("lfo menu", x + 149.5f, y + 67.5f, "menu", menuBtn(M_LFO), isMenu(M_LFO));
        button("lfo1", x + 234.5f, y + 67.5f, "lfo 1", [&S] { S.lfoSel = 0; S.sayEditing("LFO 1"); }, [&S] { return S.lfoSel == 0 ? 1.0f : 0.0f; });
        button("lfo2", x + 319.5f, y + 67.5f, "lfo 2", [&S] { S.lfoSel = 1; S.sayEditing("LFO 2"); }, [&S] { return S.lfoSel == 1 ? 1.0f : 0.0f; });
        const char *w[4] = { "square", "saw", "tri", "s/h" };
        for (int k = 0; k < 4; k++)
            button(juce::String("lfo ") + w[k], x + 107 + (float)k * 85, y + 152.5f, w[k], [&S, &P, k] {
                int p = P_LFO(S.lfoSel, LP_WAVE);
                auto *par = P.param(p); swtd::gestureBegin(par); P.setValue(p, (float)k); swtd::gestureEnd(par); S.touched(p);
            }, [&S, &P, k] { return (int)std::lround(P.value(P_LFO(S.lfoSel, LP_WAVE))) == k ? 1.0f : 0.0f; });
        const char *rg[3] = { "slow", "normal", "fast" };
        for (int k = 0; k < 3; k++)
            button(juce::String("lfo ") + rg[k], x + 149.5f + (float)k * 85, y + 237.5f, rg[k], [&S, &P, k] {
                int p = P_LFO(S.lfoSel, LP_RANGE);
                auto *par = P.param(p); swtd::gestureBegin(par); P.setValue(p, (float)k); swtd::gestureEnd(par); S.touched(p);
            }, [&S, &P, k] { return (int)std::lround(P.value(P_LFO(S.lfoSel, LP_RANGE))) == k ? 1.0f : 0.0f; });
        knob([&S] { return P_LFO(S.lfoSel, LP_SPEED); }, "speed", x + 522, y + 92.5f, KD, C_LIME);
        knob([&S] { return P_LFO(S.lfoSel, LP_DELAY); }, "delay", x + 522, y + 222.5f, KD, C_LIME);
    }

    /* ---------------------------------------------------------------- the oscillators */
    {
        auto o = at(X0, Y2, X0, Y2);
        float x = o.x, y = o.y;
        plate({ x, y, 640, RH }, "Oscillators", C_RED);
        button("osc menu", x + 75, y + 67.5f, "menu", menuBtn(M_OSC), isMenu(M_OSC));
        button("solo", x + 160, y + 67.5f, "solo", [&S, &P] {
            int now = P.solo.load();
            P.solo.store(now == S.oscSel ? -1 : S.oscSel);
            S.say(P.solo.load() < 0 ? "Solo off" : "Solo on", P.solo.load() < 0 ? juce::String() : "only the chosen source is heard");
        }, [&P] { return P.solo.load() >= 0 ? 1.0f : 0.0f; });
        button("copy", x + 245, y + 67.5f, "copy", [&S] {
            if (S.oscSel >= 3) { S.say("Copy", "only an oscillator can be copied"); return; }
            S.copying = !S.copying;
            if (S.copying) S.say("Copy oscillator " + juce::String(S.oscSel + 1), "To ?");
        }, [&S] { return S.copying ? 1.0f : 0.0f; });
        button("unison", x + 480, y + 67.5f, "unison", toggle(P_UNISON), onoff(P_UNISON));
        const char *src[6] = { "osc 1", "osc 2", "osc 3", "1*3", "2*3", "noise" };
        for (int k = 0; k < 6; k++) {
            float bx = k < 3 ? x + 75 + (float)k * 85 : x + 395 + (float)(k - 3) * 85;
            button(src[k], bx, y + 152.5f, src[k], [&S, &P, k] {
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
                int mix = k < 3 ? P_OSC(k, OP_MIX) : k < 5 ? P_RING(k - 3, RP_MIX) : P_NOISE(NP_MIX);
                bool heard = sn_u127(P.value(mix)) > 0;
                return (S.oscSel == k ? 1.0f : 0.0f) + (heard ? (S.oscSel == k ? 2.0f : -1.0f) : 0.0f);
            });
        }
        auto wave = [&S, &P](int w) {
            return [&S, &P, w] {
                if (S.oscSel >= 3) { S.say("Not Available", "a waveform is an oscillator's"); return; }
                int p = P_OSC(S.oscSel, OP_WAVE);
                auto *par = P.param(p); swtd::gestureBegin(par); P.setValue(p, (float)w); swtd::gestureEnd(par);
                S.touched(p);
            };
        };
        auto waveLit = [&S, &P](int w) { return [&S, &P, w] { return S.oscSel < 3 && (int)std::lround(P.value(P_OSC(S.oscSel, OP_WAVE))) == w ? 1.0f : 0.0f; }; };
        button("square", x + 75, y + 237.5f, "square", wave(WAVE_SQUARE), waveLit(WAVE_SQUARE));
        button("saw", x + 160, y + 237.5f, "saw", wave(WAVE_SAW), waveLit(WAVE_SAW));
        button("special", x + 245, y + 237.5f, "special", [&S] { S.say("Special waveforms", "audio inputs: a later version"); }, [] { return 0.0f; });
        /* one FM switch, for the chosen ring modulator or the noise (the waves are the chosen oscillator's the same way) */
        auto fmOf = [&S] { return S.oscSel == 3 ? P_RING(0, RP_FM) : S.oscSel == 4 ? P_RING(1, RP_FM) : S.oscSel == 5 ? P_NOISE(NP_FM) : -1; };
        button("fm", x + 480, y + 237.5f, "fm", [&S, &P, fmOf] {
            int p = fmOf();
            if (p < 0) { S.say("Not Available", "FM is the ring modulators' and the noise's: choose one"); return; }
            auto *par = P.param(p); swtd::gestureBegin(par); P.setValue(p, P.value(p) > 0.5f ? 0.0f : 1.0f); swtd::gestureEnd(par); S.touched(p);
        }, [&P, fmOf] { int p = fmOf(); return p >= 0 && P.value(p) > 0.5f ? 1.0f : 0.0f; })->param = fmOf;
        juce::Line<float> l(x + 320, y + 40, x + 320, y + 290);
        lines.push_back({ { l, { l.getStart() + off, l.getEnd() + off } }, 1.6f, Colour(0x90080c1c) });
    }
    /* ---------------------------------------------------------------- the oscillators' matrix */
    {
        auto o = at(X0 + 656, Y2, X0 + 656, Y2);
        float x = o.x, y = o.y;
        plate({ x, y, 560, RH }, "Modulation", C_RED);
        text(x + 30, y + 72, "destination", 15.0f, C_RED, 0);
        text(x + 30, y + 192, "source", 15.0f, C_RED, 0);
        const char *dst[5] = { "mix", "pitch", "width", "sync", "hardness" };
        const char *src[5] = { "lfo 1", "lfo 2", "env 2", "env 3", "wheel" };
        for (int k = 0; k < 5; k++) {
            float bx = x + 68.5f + (float)k * 72;
            button(juce::String("dst ") + dst[k], bx, y + 112.5f, dst[k], [&S, k] { S.oscDst = k; S.sayEditing(); }, [&S, &P, k] {
                bool used = false;
                int sd = S.oscDst, ss = S.oscSrc; S.oscDst = k;
                for (int q = 0; q < 5 && !used; q++) { S.oscSrc = q; int t = S.modTarget(); used = t >= 0 && sn_u127(P.value(t)) != 64; }
                S.oscDst = sd; S.oscSrc = ss;
                bool sel = S.oscDst == k;
                return used ? (sel ? 3.0f : -1.0f) : (sel ? 1.0f : 0.0f);
            });
            button(juce::String("src ") + src[k], bx, y + 232.5f, src[k], [&S, k] { S.oscSrc = k; S.sayEditing(); }, [&S, &P, k] {
                int save = S.oscSrc; S.oscSrc = k; int t = S.modTarget(); S.oscSrc = save;
                bool used = t >= 0 && sn_u127(P.value(t)) != 64, sel = S.oscSrc == k;
                return used ? (sel ? 3.0f : -1.0f) : (sel ? 1.0f : 0.0f);
            });
        }
        knob([&S] { return S.levelTarget(); }, "level", x + 486.5f, y + 92.5f, KS, C_RED)->onDead = [&S] { S.say("Not Available", {}); };
        knob([&S] { return S.modTarget(); }, "mod", x + 486.5f, y + 222.5f, KS, C_RED, true)->onDead = [&S] { S.say("Not Available", {}); };
    }
    /* ---------------------------------------------------------------- the filter */
    {
        auto o = at(X0 + 1232, Y2, X0, Y3);
        float x = o.x, y = o.y;
        plate({ x, y, 660, RH }, "Filter", C_TEAL);
        button("filter menu", x + 75, y + 97.5f, "menu", menuBtn(M_FILTER), isMenu(M_FILTER));
        const char *sl[3] = { "12dB", "18dB", "24dB" };
        for (int k = 0; k < 3; k++)
            button(sl[k], x + 150 + (float)k * 75, y + 97.5f, sl[k], setTo(P_FILT(FP_SLOPE), (float)k), [&P, k] {
                return P.value(P_FILT(FP_SPECIAL)) < 0.5f && (int)std::lround(P.value(P_FILT(FP_SLOPE))) == k ? 1.0f : 0.0f; });
        button("special", x + 75, y + 207.5f, "special", [&S, &P] {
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
            button(ty[k], x + 150 + (float)k * 75, y + 207.5f, ty[k], [&S, &P, k] {
                auto *a = P.param(P_FILT(FP_TYPE)), *b = P.param(P_FILT(FP_SPECIAL));
                swtd::gestureBegin(a); swtd::gestureBegin(b);
                P.setValue(P_FILT(FP_TYPE), (float)k); P.setValue(P_FILT(FP_SPECIAL), 0.0f);
                swtd::gestureEnd(a); swtd::gestureEnd(b);
                S.touched(P_FILT(FP_TYPE));
                if (S.menu == M_SPECIAL) S.closeMenu();
            }, [&P, k] { return P.value(P_FILT(FP_SPECIAL)) < 0.5f && (int)std::lround(P.value(P_FILT(FP_TYPE))) == k ? 1.0f : 0.0f; });
        knob([] { return P_FILT(FP_FREQ); }, "frequency", x + 450, y + 92.5f, KD, C_TEAL);
        knob([] { return P_FILT(FP_RES); }, "resonance", x + 575, y + 92.5f, KD, C_TEAL);
        knob([] { return P_FILT(FP_DRIVE); }, "overdrive", x + 450, y + 222.5f, KD, C_TEAL);
        knob([] { return P_FILT(FP_QNORM); }, "Q norm", x + 575, y + 222.5f, KD, C_TEAL);
    }
    /* ---------------------------------------------------------------- the filter's modulation */
    {
        auto o = at(X0 + 1908, Y2, X0 + 676, Y3);
        float x = o.x, y = o.y;
        plate({ x, y, 420, RH }, "Modulation", C_TEAL);
        text(x + 30, y + 54, "source", 15.0f, C_TEAL, 0);
        const char *src[5] = { "lfo 1", "lfo 2", "env 2", "env 3", "wheel" };
        for (int k = 0; k < 5; k++)
            button(juce::String("fsrc ") + src[k], x + 66 + (float)k * 72, y + 94, src[k], [&S, k] { S.filtSrc = k; static const char *const N[5] = { "LFO 1", "LFO 2", "ENV 2", "ENV 3", "wheel" }; S.sayEditing(juce::String("Filter mod depth from ") + N[k]); }, [&S, &P, k] {
                bool used = sn_u127(P.value(P_FILT(FP_MOD_FREQ + k))) != 64 || sn_u127(P.value(P_FILT(FP_MOD_RES + k))) != 64, sel = S.filtSrc == k;
                return used ? (sel ? 3.0f : -1.0f) : (sel ? 1.0f : 0.0f);
            });
        knob([&S] { return P_FILT(FP_MOD_FREQ + S.filtSrc); }, "freq", x + 150, y + 219, KD, C_TEAL, true);
        knob([&S] { return P_FILT(FP_MOD_RES + S.filtSrc); }, "reso/width", x + 270, y + 219, KD, C_TEAL, true);
    }

    /* ---------------------------------------------------------------- tune, voice control */
    {
        auto o = at(X0, Y3, X0, Y4);
        float x = o.x, y = o.y;
        plate({ x, y, 330, RH }, "Tune / Voice", C_RED);
        knob([&S] { return S.oscSel < 3 ? P_OSC(S.oscSel, OP_SEMI) : -1; }, "oct / semi", x + 65, y + 103.5f, KD, C_RED, true)->onDead =
            [&S] { S.say("Not Available", "the ring modulators and the noise have no pitch of their own"); };
        knob([&S] { return S.oscSel < 3 ? P_OSC(S.oscSel, OP_CENTS) : -1; }, "cents", x + 165, y + 103.5f, KD, C_RED, true)->onDead =
            [&S] { S.say("Not Available", "the ring modulators and the noise have no pitch of their own"); };
        knob([] { return P_PORTA; }, "portamento", x + 265, y + 103.5f, KD, C_RED);
        button("voice menu", x + 165, y + 238.5f, "voice menu", menuBtn(M_VOICE), isMenu(M_VOICE));
    }
    /* ---------------------------------------------------------------- the envelopes */
    {
        auto o = at(X0 + 346, Y3, X0 + 346, Y4);
        float x = o.x, y = o.y;
        plate({ x, y, 760, RH }, "Envelopes", C_LIME);
        button("env menu", x + 160, y + 79, "menu", menuBtn(M_ENV), isMenu(M_ENV));
        const char *en[3] = { "env 1 (amp)", "env 2", "env 3" };
        for (int k = 0; k < 3; k++)
            button(en[k], x + 270 + (float)k * 110, y + 79, en[k], [&S, k] { S.envSel = k; if (S.menu == M_ENV) S.page = 0; },
                   [&S, k] { return S.envSel == k ? 1.0f : 0.0f; });
        button("env trigger", x + 600, y + 79, "multi trig", [&S, &P] {
            int p = P_ENV(S.envSel, EP_MULTI);
            auto *par = P.param(p); swtd::gestureBegin(par); P.setValue(p, P.value(p) > 0.5f ? 0.0f : 1.0f); swtd::gestureEnd(par); S.touched(p);
        }, [&S, &P] { return P.value(P_ENV(S.envSel, EP_MULTI)) > 0.5f ? 1.0f : 0.0f; });
        const char *kn[7] = { "attack", "decay", "sustain", "release", "velocity", "delay / level", "track" };
        for (int k = 0; k < 7; k++) {
            float kx = x + 80 + (float)k * 100.0f;
            int p = k == 0 ? EP_A : k == 1 ? EP_D : k == 2 ? EP_S : k == 3 ? EP_R : k == 4 ? EP_VEL : k == 5 ? EP_DELAY : EP_TRACK;
            std::function<int()> t = k == 5 ? std::function<int()>([&S] { return S.envSel == 0 ? P_LEVEL : P_ENV(S.envSel, EP_DELAY); })
                                            : std::function<int()>([&S, p] { return P_ENV(S.envSel, p); });
            knob(t, kn[k], kx, y + 204, KS, C_LIME, k == 4 || k == 6);
        }
    }
    /* ---------------------------------------------------------------- the effects */
    {
        auto o = at(X0 + 1122, Y3, X0 + 1122, Y4);
        float x = o.x, y = o.y;
        plate({ x, y, 640, RH }, "Effects", C_ORANGE);
        struct Fx { const char *name; int p; Menu m; bool bip; };
        const Fx f[6] = { { "distortion", P_DIST, M_DIST, false }, { "chorus/phaser", P_CHO, M_CHO, false }, { "delay", P_DLY, M_DLY, false },
                          { "reverb", P_REV, M_REV, false }, { "pan / trem", P_PAN, M_PAN, true }, { "comb / EQ", P_COMB, M_COMB, true } };
        for (int k = 0; k < 6; k++) {
            float kx = x + 71.5f + (float)(k % 3) * 205, ky = y + 92.5f + (float)(k / 3) * 135;
            int p = f[k].p;
            text(kx + 42, ky - 50, f[k].name, 16.0f, C_ORANGE);
            knob([p] { return p; }, {}, kx, ky + 8, KS, C_ORANGE, f[k].bip);
            button(juce::String("fx menu ") + f[k].name, kx + 92, ky + 8, "menu", menuBtn(f[k].m), isMenu(f[k].m), 0);
        }
    }
    /* ---------------------------------------------------------------- the free corner: the name, the views, the volume */
    {
        /* wide: after the effects (550 wide); 4:3: after the filter's modulation (680) - the group (sticker 300, a gap,
           the knob) centred in it, the sticker's buttons under it */
        const float Lw = X0 + 1778, Ww = 550, Lc = X0 + 1112, Wc = 760;
        auto o = at(Lw, Y3, Lc, Y3);
        float x = o.x, y = o.y;
        float sx = x + (Ww - 470.0f) * 0.5f + 150.0f, sy = y + 104.0f;
        logo = { { sx, sy }, { sx + off.x + (Wc - Ww) * 0.5f, sy + off.y } };
        off.x += (Wc - Ww) * 0.5f;
        button("faders", sx - 67, sy + 130, "faders", [&S] { S.setPalette(!S.paletteOpen()); }, [&S] { return S.paletteOpen() ? 1.0f : 0.0f; });
        auto *phone = button("phone", sx + 23, sy + 130, "phone", {}, [&S] { return S.proc.remote.isEnabled() ? 1.0f : 0.0f; });
        phone->onPress = [&S, phone] { S.proc.remote.showPanel(*phone); };
        knob([] { return P_VOLUME; }, "main volume", sx + 265, y + 157.5f, KD, C_INK);
    }
    /* the maker's tag: white, in the corner inside the frame (the same distance from its two lines) */
    plaque = { { W - EAR - 24 - 75, H - 18 - 24 - 9 }, { WC - EAR - 24 - 75, HC - 18 - 24 - 9 } };
    off = {};
    frames.push_back({ { { EAR, 18, W - 2 * EAR, H - 36 }, { EAR, 18, WC - 2 * EAR, HC - 36 } }, 3 });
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
    return sn_art::paint(w, h, s, C_COAT, 0x5A7u, sn_art::LAMP, wear, prints, abort, 0.9f, 0.12f, part);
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
            g.setColour(Colour(0x1a9ab4ff)); g.fillRect(r.reduced(2.0f));
        } else if (f.kind == 4) {
            /* the plate: a shade darker, its edge, a gap in the top line for the name */
            g.setColour(Colour(0x30000818)); g.fillRoundedRectangle(r, 5.0f);
            juce::Path p;
            float cx = r.getCentreX(), gap = f.tw > 0 ? f.tw * 0.5f + 14.0f : 0.0f;
            p.startNewSubPath(cx - gap, r.getY());
            p.lineTo(r.getX() + 5, r.getY()); p.quadraticTo(r.getX(), r.getY(), r.getX(), r.getY() + 5);
            p.lineTo(r.getX(), r.getBottom() - 5); p.quadraticTo(r.getX(), r.getBottom(), r.getX() + 5, r.getBottom());
            p.lineTo(r.getRight() - 5, r.getBottom()); p.quadraticTo(r.getRight(), r.getBottom(), r.getRight(), r.getBottom() - 5);
            p.lineTo(r.getRight(), r.getY() + 5); p.quadraticTo(r.getRight(), r.getY(), r.getRight() - 5, r.getY());
            p.lineTo(cx + gap, r.getY());
            g.setColour(Colour(0x40000000)); g.strokePath(p, juce::PathStrokeType(2.4f), juce::AffineTransform::translation(0.6f, 1.0f));
            g.setColour(Colour(0xb8c8d6f0)); g.strokePath(p, juce::PathStrokeType(1.5f));
        } else if (f.kind == 2) {
            sn_art::recess(g, r, 4.0f, 5.0f);
            g.setColour(Colour(0xff050507)); g.fillRoundedRectangle(r, 4.0f);
            g.setColour(Colour(0x30ffffff)); g.drawRoundedRectangle(r.expanded(1.0f), 5.0f, 0.8f);
        }
    }
    for (auto &f : frames) {
        if (f.kind == 2 || f.kind == 4) continue;
        auto r = f.r.at(k);
        g.setColour(Colour(0xe0060914));
        g.drawRect(r, f.kind == 3 ? 3.0f : 2.2f);
        g.setColour(Colour(0x18c8d8ff)); g.drawLine(r.getX() + 3, r.getBottom() + 1.8f, r.getRight() - 3, r.getBottom() + 1.8f, 0.6f);
    }
    for (auto &l : lines) { g.setColour(l.c); g.drawLine(l.l.at(k), l.w); }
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
    /* the print: ink on the lacquer, a hair of shadow - drawn on its own layer, then made silkscreen */
    const float ps = juce::jmax(1.0f, g.getInternalContext().getPhysicalPixelScaleFactor());
    juce::Image printLayer(juce::Image::ARGB, (int)std::ceil(Wd * ps), (int)std::ceil(Hd * ps), true, juce::SoftwareImageType());
    {
    juce::Graphics pg(printLayer);
    pg.addTransform(juce::AffineTransform::scale(ps));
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
        pg.setFont(font);
        pg.setColour(Colour(0x22000000));
        pg.drawSingleLineText(t.s, (int)std::lround(x + 0.5f), (int)std::lround(at.y + 0.6f));
        pg.setColour(t.c);
        pg.drawSingleLineText(t.s, (int)std::lround(x), (int)std::lround(at.y));
    }
    }
    sn_art::ink(printLayer, ps, 0x1A7u);
    g.setOpacity(1.0f); g.drawImage(printLayer, { 0, 0, Wd, Hd });
    /* the rack ears: slots each side, a screw in two of them, the scratches screws leave */
    const std::vector<float> slots = k ? std::vector<float>{ 128.0f, 712.0f, 1296.0f } : std::vector<float>{ 128.0f, 540.0f, 952.0f };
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
    sn_art::scratch(g, { 1480, Hd - 12 }, 0.02f, 34, 0.1f, 0.3f, 0x55u);
    /* the name: a worn vinyl sticker, a hair askew */
    sticker(g, logo.at(k));
    /* the brand's plaque (part edit's corner) */
    if (tag.isValid()) {
        float pw = 150.0f, ph = pw * (float)tag.getHeight() / (float)juce::jmax(1, tag.getWidth());
        auto r = juce::Rectangle<float>(pw, ph).withCentre(plaque.at(k));
        g.setOpacity(0.35f); g.drawImage(tag, r.translated(0.8f, 1.2f), juce::RectanglePlacement::stretchToFit, true);
        g.setOpacity(0.92f); g.drawImage(tag, r);
        g.setOpacity(1.0f);
    }
}

/* the name: a black vinyl sticker, a hair askew - its cut edge catching the lamp, one corner lifting, the print worn
   at the letters' feet, dust along its edges */
void PanelView::sticker(juce::Graphics &g, juce::Point<float> c)
{
    auto &F = Fonts::get();
    const float w = 300.0f, h = 100.0f;
    juce::Graphics::ScopedSaveState ss(g);
    g.addTransform(juce::AffineTransform::rotation(-0.018f, c.x, c.y));
    auto r = juce::Rectangle<float>(w, h).withCentre(c);
    g.setColour(Colour(0x50000000)); g.fillRoundedRectangle(r.translated(1.5f, 2.5f), 6.0f);
    juce::ColourGradient vinyl(Colour(0xff17181c), r.getX(), r.getY(), Colour(0xff0b0b0e), r.getX(), r.getBottom(), false);
    g.setGradientFill(vinyl); g.fillRoundedRectangle(r, 6.0f);
    g.setColour(Colour(0x40ffffff)); g.drawRoundedRectangle(r.reduced(0.5f), 6.0f, 0.8f);
    /* the lifting corner (bottom right): a sliver of its underside, its shadow */
    {
        juce::Path lift;
        lift.addTriangle(r.getRight() - 26, r.getBottom(), r.getRight(), r.getBottom() - 22, r.getRight() - 4, r.getBottom() + 2);
        g.setColour(Colour(0x60000000)); g.fillPath(lift, juce::AffineTransform::translation(2, 3));
        g.setColour(Colour(0xff2a2c33)); g.fillPath(lift);
    }
    /* the print */
    auto f = F.heading(44.0f).withExtraKerningFactor(0.05f);
    g.setFont(f);
    const juce::String name = "SUPERLOVA";
    float tw = juce::GlyphArrangement::getStringWidth(f, name);
    float tx = c.x - tw * 0.5f, ty = r.getY() + 58.0f;
    g.setColour(C_LIME.withAlpha(0.92f)); g.drawSingleLineText(name, (int)tx, (int)ty);
    auto f2 = F.print(12.0f).withExtraKerningFactor(0.28f);
    g.setFont(f2);
    const juce::String sub = "POLYPHONIC SYNTHESIZER";
    float sw = juce::GlyphArrangement::getStringWidth(f2, sub);
    g.setColour(Colour(0xd8e8e4da)); g.drawSingleLineText(sub, (int)(c.x - sw * 0.5f), (int)(ty + 26));
    /* worn: the letters' feet rubbed, fine scratches, pin-holes */
    juce::Random rn(0x57CEu);
    for (int i = 0; i < 90; i++) {
        float x = tx + rn.nextFloat() * tw, y = ty - 4 + rn.nextFloat() * 6;
        g.setColour(Colour(0xff121317).withAlpha(0.55f + 0.4f * rn.nextFloat()));
        g.fillEllipse(x, y, 1.0f + 2.5f * rn.nextFloat(), 0.8f + 1.2f * rn.nextFloat());
    }
    for (int i = 0; i < 4; i++) {
        float x = r.getX() + 20 + rn.nextFloat() * (w - 40), y = r.getY() + 8 + rn.nextFloat() * (h - 16);
        g.setColour(Colour(0x14ffffff)); g.drawLine(x, y, x + 18 + 30 * rn.nextFloat(), y + (rn.nextFloat() - 0.5f) * 6, 0.5f);
    }
    for (int i = 0; i < 40; i++) {   /* dust along the edges */
        float t = rn.nextFloat();
        bool top = rn.nextBool();
        float x = r.getX() + t * w, y = top ? r.getY() + 1.5f : r.getBottom() - 1.5f;
        g.setColour(Colour(0x70c8c2b4)); g.fillEllipse(x, y + (rn.nextFloat() - 0.5f) * 2, 1.2f, 1.0f);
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
    {   /* the photograph over it all: the lamp's falloff, the lens, the grain */
        float sc = juce::jlimit(1.0f, 2.5f, std::ceil(g.getInternalContext().getPhysicalPixelScaleFactor() * 2.0f) / 2.0f);
        g.setOpacity(1.0f); g.drawImage(sn_art::photo((float)getWidth(), (float)getHeight(), sc), getLocalBounds().toFloat());
    }
    if (shell.proc.powerOn.load()) return;
    if (true) return;   /* (no POWER switch on this panel any more) */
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
