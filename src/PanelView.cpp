/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 swtdr34mz (SUPERLOVA) */
/* The rack: the Supernova II's front, every section where it stands, in lime lacquer with metal flake in it. The coat,
 * the print, the frames, the knobs' scales, the jacks and the rack ears are one picture (drawn again only when the
 * window grows); the knobs, the buttons and the VFD are drawn as they change. */
#include "PluginEditor.h"
#include "BinaryData.h"
#include "Art.h"
#include <cmath>
#include <algorithm>

using namespace sn_ui;
using juce::Colour;

namespace {
constexpr float PI = 3.14159265f;
const Colour C_COAT(0xffc3e236), C_INK(0xff151b07), C_RED(0xffbd1a10), C_MAG(0xffa40f70), C_PUR(0xff7d1a95),
    C_TEAL(0xff075a80), C_BLUE(0xff1c3994), C_GREEN(0xff1d5016), C_ORANGE(0xffbb3606);
constexpr float EAR = 92.0f;
constexpr float KD = 76.0f, KS = 66.0f;          /* the knobs: big, small */
juce::Image *coatImg = nullptr;
float coatScale = 0;
} // namespace

void sn_ui::releasePanelImages() { delete coatImg; coatImg = nullptr; coatScale = 0; }

PanelView::PanelView(Shell &s) : vfd(s), shell(s)
{
    setSize(Shell::W, (int)PH);
    build();
    tag = juce::ImageCache::getFromMemory(BinaryData::swtdr34mztag_png, BinaryData::swtdr34mztag_pngSize);
}
PanelView::~PanelView()
{
    abortUpgrade.store(true);
    if (upgrader.joinable()) upgrader.join();
}

Knob *PanelView::knob(std::function<int()> t, const juce::String &label, float x, float y, float d, Colour c, bool centreDot)
{
    auto *k = new Knob(shell, std::move(t), label, d);
    owned.emplace_back(k); addAndMakeVisible(k); controls.push_back(k);
    int size = (int)(d + 30);
    k->setBounds((int)std::lround(x - (float)size * 0.5f), (int)std::lround(y - (float)size * 0.5f), size, size);
    dots.push_back({ { x, y }, d * 0.5f + 13.0f, c, centreDot });
    if (label.isNotEmpty()) text(x, y + d * 0.5f + 27.0f, label, 18.0f, C_INK);
    return k;
}

Button *PanelView::button(const juce::String &name, float x, float y, const juce::String &label, std::function<void()> press,
                          std::function<float()> lit, int labelPos)
{
    auto *b = new Button(name);
    owned.emplace_back(b); addAndMakeVisible(b); buttons.push_back(b);
    b->setBounds((int)std::lround(x - 50), (int)std::lround(y - 50), 100, 100);
    b->onPress = std::move(press);
    b->lit = std::move(lit);
    if (label.isNotEmpty()) {
        if (labelPos == 0) text(x, y + 38.0f, label, 17.0f, C_INK);
        else if (labelPos == 1) text(x + 30.0f, y + 6.0f, label, 17.0f, C_INK, 0);
        else text(x, y - 28.0f, label, 17.0f, C_INK);
    }
    return b;
}

void PanelView::section(juce::Rectangle<float> r, const juce::String &name, float tx, float ty, Colour c, float size, bool shaded)
{
    frames.push_back({ r, shaded ? 1 : 0 });
    if (name.isNotEmpty()) {
        text(tx, ty, name, size, c, 0, true, 0.0f);
        float w = juce::GlyphArrangement::getStringWidth(Fonts::get().heading(size), name);
        sections.push_back({ r, juce::Rectangle<float>(tx - 6, ty - size * 0.8f, w + 12, size * 1.1f), name });
    }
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
            par->beginChangeGesture(); P.setValue(p, P.value(p) > 0.5f ? 0.0f : 1.0f); par->endChangeGesture();
            S.touched(p);
        };
    };
    auto setTo = [&S, &P](int p, float v) {
        return [&S, &P, p, v] { auto *par = P.param(p); par->beginChangeGesture(); P.setValue(p, v); par->endChangeGesture(); S.touched(p); };
    };
    auto isMenu = [&S](Menu m) { return [&S, m] { return S.menu == m ? (((juce::Time::getMillisecondCounter() / 350) & 1) ? 1.0f : 0.55f) : 0.0f; }; };
    auto menuBtn = [&S](Menu m) { return [&S, m] { S.openMenu(m); }; };
    (void)val;

    /* ---------------------------------------------------------------- left: the name, volume, phones, inputs */
    section({ EAR, 18, 220, 492 }, {}, 0, 0, C_INK);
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
        lines.push_back({ { mx + 50 + 2 * 84 - 6, 48, mx + 50 + 3 * 84 + 6, 48 }, 1.4f, C_TEAL });
    }
    /* ---------------------------------------------------------------- the arpeggiator */
    section({ mx, 153, 520, 192 }, "Arpeggiator", mx + 18, 192, C_MAG, 28.0f);
    button("arp menu", mx + 50, 238, "menu", menuBtn(M_ARP), isMenu(M_ARP));
    button("arp on", mx + 134, 238, "on/off", toggle(P_ARP_ON), onoff(P_ARP_ON))->param = [] { return P_ARP_ON; };
    button("arp latch", mx + 218, 238, "latch", toggle(P_ARP_LATCH), onoff(P_ARP_LATCH));
    button("arp mute", mx + 134, 302, "mute", toggle(P_ARP_MUTE), onoff(P_ARP_MUTE));
    button("arp keysync", mx + 218, 302, "key sync", toggle(P_ARP_KEYSYNC), onoff(P_ARP_KEYSYNC));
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

    /* ---------------------------------------------------------------- the display, its data knobs */
    float dx = px + 80;
    section({ dx, 18, 790, 327 }, {}, 0, 0, C_INK);
    text(dx + 395, 66, "S U P E R L O V A", 34.0f, C_INK, 1, true, 0.0f);
    text(dx + 395, 94, "p o l y p h o n i c   s y n t h e s i z e r", 15.0f, C_INK);
    addAndMakeVisible(vfd);
    vfd.setBounds((int)(dx + 28), 122, 620, 150);
    frames.push_back({ { dx + 18, 112, 640, 170 }, 2 });
    {
        auto *up = new DataKnob(S, 0, 64), *dn = new DataKnob(S, 1, 64);
        owned.emplace_back(up); owned.emplace_back(dn);
        addAndMakeVisible(up); addAndMakeVisible(dn);
        up->setBounds((int)(dx + 720 - 47), 150 - 47, 94, 94);
        dn->setBounds((int)(dx + 720 - 47), 262 - 47, 94, 94);
        text(dx + 720, 112, "data", 15.0f, C_INK);
    }

    /* ---------------------------------------------------------------- the keypad */
    float kx = dx + 790;
    section({ kx, 18, 360, 327 }, "programs", kx + 18, 56, C_TEAL, 24.0f);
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
    section({ ex, 18, Shell::W - EAR - ex, 327 }, "part edit", ex + 18, 56, C_TEAL, 24.0f);
    {
        const char *names[6] = { "tune", "velocity", "output", "midi", "polyphony", "range" };
        const Menu ms[6] = { M_TUNE, M_VEL, M_OUTPUT, M_MIDI, M_POLY, M_RANGE };
        for (int k = 0; k < 6; k++) {
            float x = ex + 60 + (float)(k % 3) * 100, y = 132 + (float)(k / 3) * 110;
            button(names[k], x, y, names[k], menuBtn(ms[k]), isMenu(ms[k]));
        }
    }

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
            }, [&S, k] { return S.oscSel == k ? 1.0f : 0.0f; });
        }
        /* the waves (the chosen oscillator's), the FM switches */
        auto wave = [&S, &P](int w) {
            return [&S, &P, w] {
                if (S.oscSel >= 3) { S.say("Not Available", "a waveform is an oscillator's"); return; }
                int p = P_OSC(S.oscSel, OP_WAVE);
                auto *par = P.param(p); par->beginChangeGesture(); P.setValue(p, (float)w); par->endChangeGesture();
                S.touched(p);
            };
        };
        auto waveLit = [&S, &P](int w) { return [&S, &P, w] { return S.oscSel < 3 && (int)std::lround(P.value(P_OSC(S.oscSel, OP_WAVE))) == w ? 1.0f : 0.0f; }; };
        button("square", ox + 50, oy + 235, "square", wave(WAVE_SQUARE), waveLit(WAVE_SQUARE));
        button("saw", ox + 130, oy + 235, "saw", wave(WAVE_SAW), waveLit(WAVE_SAW));
        button("special", ox + 210, oy + 235, "special", [&S] { S.say("Special waveforms", "audio inputs: a later version"); }, [] { return 0.0f; });
        const int fm[3] = { P_RING(0, RP_FM), P_RING(1, RP_FM), P_NOISE(NP_FM) };
        for (int k = 0; k < 3; k++) button("fm " + juce::String(k), ox + 310 + (float)k * 80, oy + 235, "fm", toggle(fm[k]), onoff(fm[k]))->param = [p = fm[k]] { return p; };
        lines.push_back({ { ox + 265, oy + 130, ox + 265, oy + 278 }, 1.6f, C_INK.withAlpha(0.7f) });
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
            button(juce::String("dst ") + dst[k], qx + 42, y, dst[k], [&S, k] { S.oscDst = k; }, [&S, k] { return S.oscDst == k ? 1.0f : 0.0f; });
            button(juce::String("src ") + src[k], qx + 220, y, src[k], [&S, k] { S.oscSrc = k; }, [&S, &P, k] {
                if (S.oscSrc == k) return 1.0f;
                /* (a route in use, dimly) */
                int save = S.oscSrc; S.oscSrc = k; int t = S.modTarget(); S.oscSrc = save;
                return t >= 0 && sn_u127(P.value(t)) != 64 ? 0.22f : 0.0f;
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
            par->beginChangeGesture(); P.setValue(p, on ? 0.0f : 1.0f); par->endChangeGesture();
            if (!on) S.openMenu(M_SPECIAL); else S.closeMenu();
        }, onoff(P_FILT(FP_SPECIAL)));
        texts.back().c = C_TEAL;
        const char *ty[3] = { "low", "band", "high" };
        for (int k = 0; k < 3; k++)
            button(ty[k], fx + 115 + (float)k * 62, oy + 172, ty[k], [&S, &P, k] {
                auto *a = P.param(P_FILT(FP_TYPE)), *b = P.param(P_FILT(FP_SPECIAL));
                a->beginChangeGesture(); b->beginChangeGesture();
                P.setValue(P_FILT(FP_TYPE), (float)k); P.setValue(P_FILT(FP_SPECIAL), 0.0f);
                a->endChangeGesture(); b->endChangeGesture();
                S.touched(P_FILT(FP_TYPE));
                if (S.menu == M_SPECIAL) S.closeMenu();
            }, [&P, k] { return P.value(P_FILT(FP_SPECIAL)) < 0.5f && (int)std::lround(P.value(P_FILT(FP_TYPE))) == k ? 1.0f : 0.0f; });
        knob([] { return P_FILT(FP_FREQ); }, "frequency", fx + 80, oy + 265, KD, C_TEAL);
        knob([] { return P_FILT(FP_RES); }, "resonance", fx + 215, oy + 265, KD, C_TEAL);
        knob([] { return P_FILT(FP_DRIVE); }, "overdrive", fx + 80, oy + 392, KD, C_TEAL);
        knob([] { return P_FILT(FP_QNORM); }, "Q norm", fx + 215, oy + 392, KD, C_TEAL);
    }
    float gx = fx + 300;
    section({ gx, oy, 220, 465 }, "modulation", gx + 40, oy + 38, C_TEAL, 24.0f, true);
    text(gx + 180, oy + 74, "source", 15.0f, C_TEAL);
    {
        const char *src[5] = { "lfo 1", "lfo 2", "env 2", "env 3", "wheel" };
        for (int k = 0; k < 5; k++)
            button(juce::String("fsrc ") + src[k], gx + 180, oy + 118 + (float)k * 72, src[k], [&S, k] { S.filtSrc = k; }, [&S, &P, k] {
                if (S.filtSrc == k) return 1.0f;
                return sn_u127(P.value(P_FILT(FP_MOD_FREQ + k))) != 64 || sn_u127(P.value(P_FILT(FP_MOD_RES + k))) != 64 ? 0.22f : 0.0f;
            });
        knob([&S] { return P_FILT(FP_MOD_FREQ + S.filtSrc); }, "freq", gx + 76, oy + 190, KS, C_TEAL, true);
        knob([&S] { return P_FILT(FP_MOD_RES + S.filtSrc); }, "reso/width", gx + 76, oy + 370, KS, C_TEAL, true);
    }

    /* ---------------------------------------------------------------- the LFOs */
    float lx = gx + 220;
    section({ lx, oy, 290, 465 }, "LFOs", lx + 18, oy + 38, C_BLUE, 30.0f);
    button("lfo menu", lx + 50, oy + 92, "menu", menuBtn(M_LFO), isMenu(M_LFO));
    button("lfo1", lx + 140, oy + 92, "lfo 1", [&S] { S.lfoSel = 0; }, [&S] { return S.lfoSel == 0 ? 1.0f : 0.0f; });
    button("lfo2", lx + 225, oy + 92, "lfo 2", [&S] { S.lfoSel = 1; }, [&S] { return S.lfoSel == 1 ? 1.0f : 0.0f; });
    {
        const char *w[4] = { "square", "saw", "tri", "s/h" };
        for (int k = 0; k < 4; k++)
            button(juce::String("lfo ") + w[k], lx + 42 + (float)k * 68, oy + 172, w[k], [&S, &P, k] {
                int p = P_LFO(S.lfoSel, LP_WAVE);
                auto *par = P.param(p); par->beginChangeGesture(); P.setValue(p, (float)k); par->endChangeGesture(); S.touched(p);
            }, [&S, &P, k] { return (int)std::lround(P.value(P_LFO(S.lfoSel, LP_WAVE))) == k ? 1.0f : 0.0f; });
        const char *rg[3] = { "slow", "normal", "fast" };
        for (int k = 0; k < 3; k++)
            button(juce::String("lfo ") + rg[k], lx + 55 + (float)k * 90, oy + 252, rg[k], [&S, &P, k] {
                int p = P_LFO(S.lfoSel, LP_RANGE);
                auto *par = P.param(p); par->beginChangeGesture(); P.setValue(p, (float)k); par->endChangeGesture(); S.touched(p);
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
            auto *par = P.param(p); par->beginChangeGesture(); P.setValue(p, P.value(p) > 0.5f ? 0.0f : 1.0f); par->endChangeGesture(); S.touched(p);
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
    section({ fxx, oy, Shell::W - EAR - fxx, 465 }, "Effects", fxx + 18, oy + 38, C_ORANGE, 30.0f);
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

    /* (the panel's bottom edge, the sections' frame) */
    frames.push_back({ { EAR, 18, Shell::W - 2 * EAR, 792 }, 3 });
}

/* --------------------------------------------------------------------------------- the face --- */
static juce::Image makeCoat(float s, const std::atomic<bool> *abort)
{
    /* where hands go: the volume, the filter, the matrix, the data knobs; fingerprints near them, never on a knob */
    std::vector<juce::Rectangle<float>> wear = { { 1290, 560, 380, 200 }, { 150, 220, 200, 140 }, { 1650, 90, 220, 220 }, { 940, 470, 200, 280 } };
    std::vector<sn_art::Print> prints = { { { 1255, 690 }, 8.5f, 0.4f, 11 }, { { 1560, 505 }, 8.0f, -0.3f, 12 }, { { 245, 205 }, 8.0f, 1.2f, 13 },
                                          { { 1790, 300 }, 8.5f, 0.1f, 14 }, { { 2790, 760 }, 9.0f, 0.8f, 15 }, { { 905, 790 }, 8.0f, -0.6f, 16 },
                                          { { 2210, 655 }, 8.5f, 0.3f, 17 } };
    return sn_art::paint(Shell::W, (int)PanelView::PH, s, C_COAT, 0x5A7u, sn_art::LAMP, wear, prints, abort, 0.9f, 0.55f);
}

void PanelView::composeFace(float s)
{
    faceScale = s;
    face = juce::Image(juce::Image::ARGB, (int)std::lround(Shell::W * s), (int)std::lround(PH * s), true);
    juce::Graphics fg(face);
    fg.addTransform(juce::AffineTransform::scale(s));
    paintFace(fg);
}

void PanelView::renderFaceNow(float s)
{
    if (coatImg == nullptr || coatScale < s - 0.01f) { delete coatImg; coatImg = new juce::Image(makeCoat(s, nullptr)); coatScale = s; }
    composeFace(s);
}

void PanelView::startUpgrade(float s)
{
    if (upgrader.joinable()) upgrader.join();
    upgrading = true;
    juce::Component::SafePointer<PanelView> self(this);
    upgrader = std::thread([this, self, s] {
        auto *im = new juce::Image(makeCoat(s, &abortUpgrade));
        if (abortUpgrade.load() || !im->isValid()) { delete im; return; }
        juce::MessageManager::callAsync([self, im, s] {
            if (self != nullptr) {
                if (s > coatScale) { delete coatImg; coatImg = new juce::Image(*im); coatScale = s; }
                self->composeFace(coatScale);
                self->upgrading = false;
                self->repaint();
            }
            delete im;
        });
    });
}

void PanelView::paintFace(juce::Graphics &g)
{
    auto &F = Fonts::get();
    g.fillAll(Colour(0xff0a0a0b));
    juce::Path panelShape;
    panelShape.addRoundedRectangle(2.0f, 2.0f, (float)Shell::W - 4.0f, PH - 6.0f, 7.0f);
    {
        juce::Graphics::ScopedSaveState ss(g);
        g.reduceClipRegion(panelShape);
        g.drawImage(*coatImg, juce::Rectangle<float>(0, 0, (float)Shell::W, PH), juce::RectanglePlacement::stretchToFit);
    }
    /* the edge of the panel: rolled, light along the top, dark under */
    g.setColour(Colour(0x55fffff0)); g.drawLine(10, 3.2f, (float)Shell::W - 10, 3.2f, 1.2f);
    g.setColour(Colour(0x90000000)); g.strokePath(panelShape, juce::PathStrokeType(1.6f));
    g.setColour(Colour(0x40000000)); g.drawLine(10, PH - 5.0f, (float)Shell::W - 10, PH - 5.0f, 2.0f);

    /* the shaded sub-panels, the VFD's window, the frames */
    for (auto &f : frames) {
        if (f.kind == 1) {
            g.setColour(Colour(0x16304000)); g.fillRect(f.r.reduced(2.0f));
            g.setColour(Colour(0x10000000)); g.fillRect(f.r.reduced(2.0f));
        } else if (f.kind == 2) {
            /* the window the VFD sits in: a black bezel, a recess */
            sn_art::recess(g, f.r, 4.0f, 5.0f);
            g.setColour(Colour(0xff050507)); g.fillRoundedRectangle(f.r, 4.0f);
            g.setColour(Colour(0x30ffffff)); g.drawRoundedRectangle(f.r.expanded(1.0f), 5.0f, 0.8f);
        }
    }
    for (auto &f : frames) {
        if (f.kind == 2) continue;
        g.setColour(Colour(0xe0101208));
        g.drawRect(f.r, f.kind == 3 ? 4.0f : 3.2f);
        /* (a printed line: a hair of light under its lower edge) */
        g.setColour(Colour(0x1effffe0)); g.drawLine(f.r.getX() + 3, f.r.getBottom() + 1.8f, f.r.getRight() - 3, f.r.getBottom() + 1.8f, 0.6f);
    }
    for (auto &l : lines) { g.setColour(l.c); g.drawLine(l.l, l.w); }
    /* the page arrows */
    {
        float x = EAR + 220 + 520 + 170 + 40;
        juce::Path a, b;
        a.addTriangle(x - 8, 164, x + 8, 164, x, 152);
        b.addTriangle(x - 8, 252, x + 8, 252, x, 264);
        g.setColour(C_INK); g.fillPath(a); g.fillPath(b);
    }
    /* the knobs' scales: eleven dots, the section's colour (a bigger one at the middle of a bipolar knob) */
    for (auto &d : dots)
        for (int k = 0; k <= 10; k++) {
            float a = (-0.75f + 0.15f * (float)k) * PI;
            float x = d.c.x + std::sin(a) * d.r, y = d.c.y - std::cos(a) * d.r;
            float rr = (d.centre && k == 5) ? 3.6f : (k == 0 || k == 10) ? 3.0f : 2.4f;
            g.setColour(Colour(0x28000000)); g.fillEllipse(x - rr + 0.4f, y - rr + 0.6f, rr * 2, rr * 2);
            g.setColour(d.col); g.fillEllipse(x - rr, y - rr, rr * 2, rr * 2);
        }
    /* the print: ink on the lacquer, a hair of shadow */
    for (auto &t : texts) {
        auto font = t.bold ? F.heading(t.size) : F.print(t.size);
        font = font.withExtraKerningFactor(t.kern);
        float w = juce::GlyphArrangement::getStringWidth(font, t.s);
        float x = t.just == 1 ? t.at.x - w * 0.5f : t.just == 2 ? t.at.x - w : t.at.x;
        g.setFont(font);
        g.setColour(Colour(0x22000000));
        g.drawSingleLineText(t.s, (int)std::lround(x + 0.5f), (int)std::lround(t.at.y + 0.6f));
        g.setColour(t.c);
        g.drawSingleLineText(t.s, (int)std::lround(x), (int)std::lround(t.at.y));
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
    /* the rack ears: two slots each side, a screw in two of them (one a little crooked), the scratches screws leave */
    for (int side = 0; side < 2; side++) {
        float x = side ? (float)Shell::W - EAR * 0.5f : EAR * 0.5f;
        for (int k = 0; k < 2; k++) {
            float y = k ? 700.0f : 128.0f;
            sn_art::rackSlot(g, { x - 27, y - 15, 54, 30 });
        }
    }
    sn_art::rackScrew(g, { EAR * 0.5f - 6, 128 }, 11.0f, 0xA11u);
    sn_art::rackScrew(g, { (float)Shell::W - EAR * 0.5f + 5, 700 }, 11.0f, 0xA12u);
    sn_art::scratch(g, { 24, 112 }, -0.25f, 26, 0.3f, 0.55f, 0x51u);
    sn_art::scratch(g, { 30, 150 }, 0.15f, 18, -0.2f, 0.35f, 0x52u);
    sn_art::scratch(g, { (float)Shell::W - 70, 682 }, 0.4f, 22, 0.2f, 0.5f, 0x53u);
    sn_art::scratch(g, { (float)Shell::W - 52, 728 }, -0.1f, 16, 0.1f, 0.3f, 0x54u);
    sn_art::scratch(g, { 1880, 818 }, 0.02f, 34, 0.1f, 0.3f, 0x55u);
    /* the brand's plaque (part edit's corner) */
    if (tag.isValid()) {
        float ex = EAR + 220 + 520 + 170 + 80 + 790 + 360;
        juce::Rectangle<float> r(ex + 330, 70, 150, 150.0f * (float)tag.getHeight() / (float)juce::jmax(1, tag.getWidth()));
        r = r.withCentre({ (ex + Shell::W - EAR) * 0.5f + 150, 182 });
        sn_art::recess(g, r.expanded(3), 3.0f, 3.0f);
        g.setColour(Colour(0xff050506)); g.fillRoundedRectangle(r.expanded(3), 3.0f);
        g.drawImage(tag, r);
        g.setColour(Colour(0x16ffffff)); g.fillRect(r.withHeight(r.getHeight() * 0.3f));
    }
}

void PanelView::paint(juce::Graphics &g)
{
    float phys = g.getInternalContext().getPhysicalPixelScaleFactor();
    float need = juce::jlimit(1.0f, 2.5f, std::ceil(phys * 2.0f) / 2.0f);
    if (!face.isValid()) {
        float s0 = juce::jmin(need, 1.0f);
        if (coatImg == nullptr || coatScale < s0 - 0.01f) { delete coatImg; coatImg = new juce::Image(makeCoat(s0, nullptr)); coatScale = s0; }
        composeFace(coatScale);
    }
    if (need > faceScale + 0.01f && !upgrading) {
        if (coatScale >= need - 0.01f) composeFace(coatScale);
        else startUpgrade(need);
    }
    g.drawImage(face, juce::Rectangle<float>(0, 0, (float)Shell::W, PH), juce::RectanglePlacement::stretchToFit);
}

void PanelView::mouseDown(const juce::MouseEvent &e)
{
    auto p = e.position;
    if (shell.zoomed()) {
        if (!shell.zoomRect.contains(p)) shell.unzoom();
        return;
    }
    for (auto &s : sections)
        if (s.title.contains(p)) { shell.zoomTo(s.r); return; }
}

void PanelView::tick()
{
    for (auto *c : controls) if (c->changed()) c->repaint();
    for (auto *b : buttons) b->refresh();
    vfd.refresh();
}
