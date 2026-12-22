/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 swtdr34mz (SUPERLOVA) */
/* The fader page (as on JD-NEIN and SCHULTZ): FADERS swaps the rack for it, at the same size, PANEL swaps back. Every important parameter
 * straight to hand - faders for values (drag, Shift: fine, double-click: its default, the wheel), LEDs for a few
 * choices (a click), small blue windows for long lists (a click: the list; the wheel: the next). Right-click: the
 * host's menu. The sections flow into as many rows as the window's width needs, each row spread to fill it. The panel
 * and the palette always show the same values; the matrix section reaches what the panel's matrix buttons chose. */
#include "PluginEditor.h"
#include "SwtdGesture.h"
#include "Art.h"
#include <cmath>

using namespace sn_ui;
using juce::Colour;

namespace {
/* the same metallic blue as the panel, the same light ink, the same section colours and plates */
const Colour C_COAT(0xff2d4c9c), C_INK(0xffe8ecf4), C_LED(0xffff3b22), C_VFD(0xff8aa2ff), C_LIME(0xffc3e236);
const Colour C_RED(0xffff5a45), C_MAG(0xffff5cc0), C_TEAL(0xff7fd4ff), C_BLUE(0xffc3e236), C_GREEN(0xffc3e236), C_ORANGE(0xffff9a52);
constexpr float FW = 60.0f, LW = 96.0f, SW = 140.0f;   /* a fader's column, an LED list's, a window's */
constexpr float EAR = 92.0f, UTOP = 12.0f, HEADH = 112.0f, BOTTOM = 26.0f, SIDE = EAR, GAP = 0.0f, GAPV = 0.0f;
juce::uint32 hashOf(const juce::String &s, int x, int y) { return (juce::uint32)s.hashCode() * 2654435761u ^ (juce::uint32)(x * 73856093 ^ y * 19349663); }
}

/* --------------------------------------------------------------------------------- controls --- */
void PFader::paint(juce::Graphics &g)
{
    auto t = track();
    float y = t.getBottom() - norm() * t.getHeight();
    float sc = juce::jlimit(1.0f, 3.0f, std::ceil(g.getInternalContext().getPhysicalPixelScaleFactor() * 2.0f) / 2.0f);
    const juce::uint32 hs = hashOf(label, getX(), getY());
    if (bare) {
        /* the stem without its cap: a flat steel tab, a bit of grime at its foot */
        juce::Rectangle<float> st(t.getCentreX() - 4.5f, y - 13.0f, 9.0f, 26.0f);
        g.setColour(Colour(0x55000000)); g.fillRoundedRectangle(st.translated(1.6f, 2.2f).expanded(1.0f), 1.5f);
        juce::ColourGradient m(Colour(0xff6c6f72), st.getX(), 0, Colour(0xff2a2c2e), st.getRight(), 0, false);
        m.addColour(0.35, Colour(0xffc9cdd0)); m.addColour(0.55, Colour(0xff8d9195));
        g.setGradientFill(m); g.fillRoundedRectangle(st, 1.2f);
        g.setColour(Colour(0x60000000)); g.drawRoundedRectangle(st, 1.2f, 0.8f);
        g.setColour(Colour(0x30ffffff)); g.drawLine(st.getX() + 2.0f, st.getY() + 3.0f, st.getX() + 2.0f, st.getBottom() - 3.0f, 0.7f);
        g.setColour(Colour(0x40281e0a)); g.fillRect(st.getX() + 1.0f, st.getBottom() - 5.0f, st.getWidth() - 2.0f, 4.0f);
        return;
    }
    /* no two caps sit quite the same: a hair to one side, one or two a little tilted, the grip of some rubbed shiny */
    const float jx = ((float)(hs % 7u) - 3.0f) * 0.25f, tilt = (hs % 9u == 0) ? ((hs >> 8) % 2u ? 0.03f : -0.025f) : 0.0f;
    auto img = sn_art::cap(hs, sc, (float)getX() + t.getCentreX(), (float)getY() + t.getCentreY());
    juce::Rectangle<float> cr(t.getCentreX() - sn_art::CAP_CX + jx, y - sn_art::CAP_CY, sn_art::CAP_W, sn_art::CAP_H);
    juce::Graphics::ScopedSaveState ss(g);
    if (tilt != 0.0f) g.addTransform(juce::AffineTransform::rotation(tilt, cr.getCentreX(), cr.getCentreY()));
    g.setOpacity(1.0f);   /* (an image takes the last colour's alpha: the part must not be see-through) */
    g.drawImage(img, cr, juce::RectanglePlacement::stretchToFit);
    if (hs % 4u == 1u) {
        /* a thumb's polish on the grip */
        juce::ColourGradient p(Colour(0x1cffffff), cr.getCentreX(), cr.getY() + 18.0f, Colour(0x00ffffff), cr.getCentreX() + 12.0f, cr.getY() + 18.0f, true);
        g.setGradientFill(p); g.fillEllipse(cr.getCentreX() - 12.0f, cr.getY() + 13.0f, 24.0f, 10.0f);
    }
}
void PFader::mouseDown(const juce::MouseEvent &e) { if (hostMenu(e)) return; startV = norm(); begin(); }
void PFader::mouseDrag(const juce::MouseEvent &e)
{
    if (menuClick) return;
    float sens = track().getHeight() * (e.mods.isShiftDown() ? 5.0f : 1.0f);
    setNorm(startV - (float)e.getDistanceFromDragStartY() / sens);
}
void PFader::mouseUp(const juce::MouseEvent &) { if (!menuClick) end(); menuClick = false; }
void PFader::mouseDoubleClick(const juce::MouseEvent &e) { if (!e.mods.isPopupMenu()) resetToDefault(); }
void PFader::mouseWheelMove(const juce::MouseEvent &, const juce::MouseWheelDetails &w)
{
    if (w.deltaY == 0.0f) return;
    int i = index();
    auto k = sn_param_info(i)->kind;
    float step = (k == PK_CHOICE || k == PK_SWITCH) ? 1.0f / juce::jmax(1.0f, sn_param_max(i)) : 1.0f / 127.0f;
    begin(); setNorm(norm() + ((swtd::wheelSteps(this, w) * step))); end();
}

void PLeds::paint(juce::Graphics &g)
{
    int sel = (int)std::lround(value());
    g.setFont(Fonts::get().print(15.0f));
    for (int i = 0; i < names.size(); i++) {
        float y = 9.0f + ROW * (float)i;
        sn_art::led(g, { 9.0f, y }, 4.0f, C_LED, i == sel ? 1.0f : 0.0f);
        g.setColour(i == sel ? C_INK : C_INK.withAlpha(0.6f));
        g.drawText(names[i], juce::Rectangle<float>(20.0f, y - 9.0f, (float)getWidth() - 20.0f, 18.0f), juce::Justification::centredLeft);
    }
}
void PLeds::mouseDown(const juce::MouseEvent &e)
{
    if (hostMenu(e)) return;
    int i = juce::jlimit(0, names.size() - 1, (int)(e.position.y / ROW));
    begin(); setValue((float)i); end();
    repaint();
}

void PSelect::paint(juce::Graphics &g)
{
    /* a small VFD window, set into the lacquer (its bezel black, a hair of light along its lower edge) */
    auto r = getLocalBounds().toFloat().reduced(3.0f);
    g.setColour(Colour(0x55000000)); g.fillRoundedRectangle(r.expanded(2.5f).translated(0, -0.8f), 4.0f);
    g.setColour(Colour(0x40fffff0)); g.drawLine(r.getX() + 3, r.getBottom() + 2.6f, r.getRight() - 3, r.getBottom() + 2.6f, 0.8f);
    g.setColour(Colour(0xff050507)); g.fillRoundedRectangle(r, 3.0f);
    juce::ColourGradient gl(Colour(0xff0b0d18), r.getX(), r.getY(), Colour(0xff06070c), r.getRight(), r.getBottom(), false);
    g.setGradientFill(gl); g.fillRoundedRectangle(r.reduced(2.0f), 2.0f);
    juce::String t;
    if (current) t = items[juce::jlimit(0, juce::jmax(0, items.size() - 1), current())];
    else if (index() >= 0) t = textOf ? textOf(value()) : snValueText(index(), value());
    g.setFont(Fonts::get().text(19.0f));
    g.setColour(C_VFD.withAlpha(0.25f)); g.drawFittedText(t, r.reduced(9, 0).toNearestInt().translated(0, 1), juce::Justification::centredLeft, 1, 0.7f);
    g.setColour(C_VFD); g.drawFittedText(t, r.reduced(9, 0).toNearestInt(), juce::Justification::centredLeft, 1, 0.7f);
    juce::Path p; float x = r.getRight() - 12, y = r.getCentreY();
    p.addTriangle(x - 4, y - 2, x + 4, y - 2, x, y + 3);
    g.setColour(C_VFD.withAlpha(0.45f)); g.fillPath(p);
    juce::ColourGradient refl(Colour(0x14ffffff), r.getX(), r.getY(), Colour(0x00ffffff), r.getX(), r.getCentreY(), false);
    g.setGradientFill(refl); g.fillRoundedRectangle(r.reduced(2.0f), 2.0f);
}
void PSelect::mouseDown(const juce::MouseEvent &e)
{
    juce::PopupMenu m;
    if (current) {
        if (e.mods.isPopupMenu()) return;
        for (int i = 0; i < items.size(); i++) m.addItem(i + 1, items[i], true, i == current());
    } else {
        if (hostMenu(e)) return;
        int p = index();
        auto *d = sn_param_info(p);
        int cur = (int)std::lround(value());
        for (int i = 0; i < d->count; i++) m.addItem(i + 1, snValueText(p, (float)i), true, i == cur);
    }
    m.setLookAndFeel(&shell.menuLook);
    juce::Component::SafePointer<PSelect> self(this);
    m.showMenuAsync(juce::PopupMenu::Options().withTargetComponent(this), [self](int r) {
        if (r <= 0 || !self) return;
        if (self->onPick) self->onPick(r - 1);
        else { self->begin(); self->setValue((float)(r - 1)); self->end(); }
        self->repaint();
    });
}
void PSelect::mouseWheelMove(const juce::MouseEvent &, const juce::MouseWheelDetails &w)
{
    if (w.deltaY == 0.0f) return;
    int d = (-swtd::wheelSteps(this, w));
    if (current) { if (onPick) onPick(juce::jlimit(0, items.size() - 1, current() + d)); }
    else { begin(); setValue(value() + (float)d); end(); }
    repaint();
}

/* ----------------------------------------------------------------------------------- layout --- */
Palette::Palette(Shell &s) : vfd(s), back("panel"), shape("4:3"), shell(s)
{
    addAndMakeVisible(vfd);
    back.onPress = [&s] { s.setPalette(false); };
    back.lit = [] { return 0.0f; };
    addAndMakeVisible(back);
}

void Palette::layout(float width, float height)
{
    ctrls.clear(); bands.clear(); labels.clear(); slots.clear(); slotColour.clear();
    bg = {}; bgScale = 0;
    w = width; h = height;
    /* the head: the name, the display (the same as the rack's: click for the programs, the wheel steps), PANEL, 4:3 */
    head = { SIDE, UTOP + 12.0f, w - 2 * SIDE, HEADH - 8.0f };
    {
        const float vw = juce::jmin(640.0f, head.getWidth() * 0.42f), vh = 86.0f;
        vfd.setBounds((int)std::lround(head.getCentreX() - vw * 0.5f), (int)std::lround(head.getCentreY() - vh * 0.5f), (int)vw, (int)vh);
        float bx = head.getRight() - 70.0f, by = head.getCentreY() - 12.0f;
        back.setBounds((int)(bx - 50), (int)(by - 50), 100, 100);
    }
    auto &S = shell;
    struct Col { int kind; std::function<int()> p; juce::String l; juce::StringArray names; std::function<int()> p2; juce::String l2; };
    auto F = [](int p, const char *l) { return Col{ 0, [p] { return p; }, l, {}, {}, {} }; };
    auto Fd = [](std::function<int()> p, const char *l) { return Col{ 0, std::move(p), l, {}, {}, {} }; };
    auto L = [](int p, const char *l, juce::StringArray n) { return Col{ 1, [p] { return p; }, l, std::move(n), {}, {} }; };
    auto Sl = [](int p, const char *l, int p2 = -1, const char *l2 = "") {
        return Col{ 2, [p] { return p; }, l, {}, p2 >= 0 ? std::function<int()>([p2] { return p2; }) : std::function<int()>(), l2 };
    };
    struct Sec { juce::String title; Colour c; std::vector<Col> cols; float width() const {
        float x = 14.0f; for (auto &c : cols) x += c.kind == 0 ? FW : c.kind == 1 ? LW : c.kind == 3 ? SW : SW; return x; } };
    std::vector<Sec> secs;
    const juce::StringArray WAVE{ "saw", "square" }, OFFON{ "off", "on" };
    for (int o = 0; o < SN_NOSC; o++)
        secs.push_back({ "OSC " + juce::String(o + 1), C_RED, { L(P_OSC(o, OP_WAVE), "wave", WAVE), F(P_OSC(o, OP_SEMI), "semi"), F(P_OSC(o, OP_CENTS), "cents"),
                         F(P_OSC(o, OP_MIX), "mix"), F(P_OSC(o, OP_WIDTH), "width"), F(P_OSC(o, OP_SYNC), "sync"), F(P_OSC(o, OP_HARD), "hardness") } });
    /* the matrix: the same choice as the panel's buttons (source, destination, modulator), its level and depth */
    secs.push_back({ "MATRIX", C_RED, { Col{ 3, {}, "osc / dest / from", {}, {}, {} }, Fd([&S] { return S.levelTarget(); }, "level"),
                                       Fd([&S] { return S.modTarget(); }, "mod") } });
    secs.push_back({ "RING / NOISE", C_RED, { F(P_RING(0, RP_MIX), "1*3"), L(P_RING(0, RP_FM), "1*3 fm", OFFON), F(P_RING(1, RP_MIX), "2*3"),
                     L(P_RING(1, RP_FM), "2*3 fm", OFFON), F(P_NOISE(NP_MIX), "noise"), F(P_NOISE(NP_HARD), "hardness"), L(P_NOISE(NP_FM), "noise fm", OFFON) } });
    secs.push_back({ "FILTER", C_TEAL, { L(P_FILT(FP_TYPE), "type", { "low", "band", "high" }), L(P_FILT(FP_SLOPE), "slope", { "12dB", "18dB", "24dB" }),
                     Sl(P_FILT(FP_SPECIAL), "special", P_FILT(FP_SPTYPE), "special type"), F(P_FILT(FP_FREQ), "freq"), F(P_FILT(FP_RES), "reso"),
                     F(P_FILT(FP_DRIVE), "drive"), F(P_FILT(FP_QNORM), "Q norm"), F(P_FILT(FP_TRACK), "key trk"), F(P_FILT(FP_WIDTH), "width"),
                     F(P_FILT(FP_MOD_FREQ + SRC_ENV2), "env 2"), F(P_FILT(FP_MOD_FREQ + SRC_LFO2), "lfo 2") } });
    const char *EN[3] = { "ENV 1  AMP", "ENV 2", "ENV 3" };
    for (int e = 0; e < SN_NENV; e++)
        secs.push_back({ EN[e], C_GREEN, { F(P_ENV(e, EP_A), "attack"), F(P_ENV(e, EP_D), "decay"), F(P_ENV(e, EP_S), "sustain"), F(P_ENV(e, EP_R), "release"),
                         F(P_ENV(e, EP_VEL), "velocity"), e == 0 ? F(P_LEVEL, "level") : F(P_ENV(e, EP_DELAY), "delay") } });
    for (int l = 0; l < SN_NLFO; l++)
        secs.push_back({ "LFO " + juce::String(l + 1), C_BLUE, { L(P_LFO(l, LP_WAVE), "wave", { "square", "saw", "tri", "s/h" }),
                         L(P_LFO(l, LP_RANGE), "range", { "slow", "normal", "fast" }), F(P_LFO(l, LP_SPEED), "speed"), F(P_LFO(l, LP_DELAY), "delay") } });
    secs.push_back({ "VOICE", C_RED, { F(P_PORTA, "porta"), L(P_POLYPHONY, "voices", { "poly", "mono" }), L(P_UNISON, "unison", OFFON),
                     Sl(P_UNI_VOICES, "unison voices", P_GLIDE, "glide"), F(P_UNI_DETUNE, "detune"), F(P_DRIFT, "drift"), F(P_VCM, "vcm") } });
    secs.push_back({ "ARPEGGIATOR", C_MAG, { L(P_ARP_ON, "arp", OFFON), Sl(P_ARP_PATTERN, "pattern", P_ARP_SYNC, "sync"),
                     L(P_ARP_OCT, "octaves", { "1 oct", "2 oct", "3 oct", "4 oct" }), F(P_ARP_SPEED, "speed"), F(P_ARP_GATE, "gate"),
                     L(P_ARP_LATCH, "latch", OFFON) } });
    secs.push_back({ "EFFECTS", C_ORANGE, { F(P_DIST, "distort"), F(P_COMB, "comb"), F(P_CHO, "chorus"), Sl(P_CHO_TYPE, "chorus type", P_REV_TYPE, "reverb type"),
                     F(P_DLY, "delay"), Sl(P_DLY_SYNC, "delay sync", P_PAN_TYPE, "pan type"), F(P_DLY_FB, "feedback"), F(P_REV, "reverb"),
                     F(P_PAN, "pan") } });

    /* the sections into rows (each as wide as the window lets it), each row spread to fill its width */
    const float avail = w - 2 * SIDE;
    std::vector<std::vector<size_t>> rows(1);
    float used = 0;
    for (size_t i = 0; i < secs.size(); i++) {
        float sw = secs[i].width();
        if (!rows.back().empty() && used + GAP + sw > avail) { rows.emplace_back(); used = 0; }
        used += (rows.back().empty() ? 0 : GAP) + sw;
        rows.back().push_back(i);
    }
    /* the rows share what the head leaves; in each: the title, the controls, their names at the bottom */
    float y = head.getBottom();
    const float rowH = (h - BOTTOM - y) / (float)rows.size();
    const float fh = juce::jlimit(100.0f, 150.0f, rowH - 92.0f);
    for (auto &row : rows) {
        float total = -GAP;
        for (auto i : row) total += secs[i].width() + GAP;
        float stretch = (avail - (float)(row.size() - 1) * GAP) / (total - (float)(row.size() - 1) * GAP);
        float x = SIDE;
        for (auto i : row) {
            auto &sc = secs[i];
            float sw = sc.width() * stretch;
            bands.push_back({ { x, y, sw, rowH }, sc.title, sc.c });
            float cx = x + 7.0f * stretch, cy = y + 46.0f;
            for (auto &c : sc.cols) {
                float cw = (c.kind == 0 ? FW : c.kind == 1 ? LW : SW) * stretch;
                if (c.kind == 0) {
                    auto f = std::make_unique<PFader>(shell, c.p, c.l);
                    /* two caps went missing over the years: OSC 2's sync and the comb */
                    f->bare = (sc.title == "OSC 2" && c.l == "sync") || (sc.title == "EFFECTS" && c.l == "comb");
                    f->setBounds((int)std::lround(cx + cw * 0.5f - FW * 0.5f), (int)cy, (int)FW, (int)fh);
                    slots.push_back(f->track().translated((float)f->getX(), (float)f->getY()).expanded(0.0f, 6.0f));
                    slotColour.push_back(sc.c);
                    labels.push_back({ { cx + cw * 0.5f, cy + fh + 30.0f }, c.l });
                    addAndMakeVisible(*f); ctrls.push_back(std::move(f));
                } else if (c.kind == 1) {
                    auto l = std::make_unique<PLeds>(shell, c.p(), c.l, c.names);
                    l->setBounds((int)(cx + 4), (int)(cy + 26), (int)(cw - 6), (int)(PLeds::ROW * (float)c.names.size()) + 4);
                    labels.push_back({ { cx + cw * 0.5f, cy + 14.0f }, c.l });
                    addAndMakeVisible(*l); ctrls.push_back(std::move(l));
                } else if (c.kind == 2) {
                    auto s1 = std::make_unique<PSelect>(shell, c.p, c.l);
                    s1->setBounds((int)(cx + 6), (int)(cy + 24), (int)(cw - 14), 40);
                    labels.push_back({ { cx + cw * 0.5f, cy + 14.0f }, c.l });
                    addAndMakeVisible(*s1); ctrls.push_back(std::move(s1));
                    if (c.p2) {
                        auto s2 = std::make_unique<PSelect>(shell, c.p2, c.l2);
                        s2->setBounds((int)(cx + 6), (int)(cy + 108), (int)(cw - 14), 40);
                        labels.push_back({ { cx + cw * 0.5f, cy + 92.0f }, c.l2 });
                        addAndMakeVisible(*s2); ctrls.push_back(std::move(s2));
                    }
                } else {
                    /* the matrix's three choices: which source, which destination, from which modulator */
                    const juce::StringArray src{ "osc 1", "osc 2", "osc 3", "ring 1*3", "ring 2*3", "noise" };
                    const juce::StringArray dst{ "mix", "pitch", "width", "sync", "hardness" };
                    const juce::StringArray mod{ "lfo 1", "lfo 2", "env 2", "env 3", "wheel" };
                    int *sel[3] = { &S.oscSel, &S.oscDst, &S.oscSrc };
                    const juce::StringArray *lists[3] = { &src, &dst, &mod };
                    const char *names[3] = { "source", "destination", "mod from" };
                    for (int k = 0; k < 3; k++) {
                        auto s = std::make_unique<PSelect>(shell, [] { return -1; }, names[k]);
                        s->items = *lists[k];
                        int *v = sel[k];
                        s->current = [v] { return *v; };
                        s->onPick = [v, &S, k](int i) { *v = i; if (k == 0 && S.proc.solo.load() >= 0) S.proc.solo.store(i); };
                        const float step = juce::jmin(60.0f, (fh + 22.0f) / 3.0f);
                        s->setBounds((int)(cx + 6), (int)(cy + 14 + (float)k * step), (int)(cw - 14), 34);
                        labels.push_back({ { cx + cw * 0.5f, cy + 7.0f + (float)k * step }, names[k] });
                        addAndMakeVisible(*s); ctrls.push_back(std::move(s));
                    }
                }
                cx += cw;
            }
            x += sw + GAP;
        }
        y += rowH + GAPV;
    }
    setSize((int)w, (int)h);
}

void Palette::paint(juce::Graphics &g)
{
    float sc = juce::jlimit(1.0f, 2.5f, std::ceil(g.getInternalContext().getPhysicalPixelScaleFactor() * 2.0f) / 2.0f);
    if (!bg.isValid() || bgScale < sc - 0.01f) {
        /* a second rack unit under the first: the same lime lacquer with its metal flake, the lamp further away; where
           hands go to the faders, a little polish and a fingerprint or two (never on a cap: the caps are drawn on top) */
        const float top = UTOP;
        auto L = sn_art::LAMP; L.ly -= top; L.vy -= top;
        std::vector<juce::Rectangle<float>> wear;
        std::vector<sn_art::Print> prints;
        for (size_t k = 0; k < bands.size(); k += 3) wear.push_back(bands[k].r.reduced(bands[k].r.getWidth() * 0.3f, 60.0f).translated(0.0f, -top));
        for (size_t k = 1; k < bands.size(); k += 4)
            prints.push_back({ { bands[k].r.getCentreX() + 30.0f, bands[k].r.getBottom() - 30.0f - top }, 8.5f, 0.3f * (float)k, (juce::uint32)(40 + k) });
        const float uh = h - top;
        auto coat = sn_art::paint((int)w, (int)uh, sc, C_COAT, 0x7B3u, L, wear, prints, nullptr, 0.9f, 0.55f);
        bg = juce::Image(juce::Image::RGB, (int)std::lround(w * sc), (int)std::lround(h * sc), false);
        juce::Graphics b(bg);
        b.addTransform(juce::AffineTransform::scale(sc));
        b.fillAll(Colour(0xff0a0a0b));
        juce::Path unit;
        unit.addRoundedRectangle(2.0f, top, w - 4.0f, uh - 6.0f, 7.0f);
        {
            juce::Graphics::ScopedSaveState ss(b);
            b.reduceClipRegion(unit);
            b.drawImage(coat, { 0, top, w, uh });
        }
        b.setColour(Colour(0x55fffff0)); b.drawLine(10, top + 1.2f, w - 10, top + 1.2f, 1.2f);
        b.setColour(Colour(0x90000000)); b.strokePath(unit, juce::PathStrokeType(1.6f));
        /* the rack ears: slots, a screw in two of them */
        for (int side = 0; side < 2; side++) {
            float x = side ? w - EAR * 0.5f : EAR * 0.5f;
            for (float yy : { top + 70.0f, top + uh - 70.0f }) sn_art::rackSlot(b, { x - 27, yy - 15, 54, 30 });
        }
        sn_art::rackScrew(b, { EAR * 0.5f + 4, top + 70.0f }, 11.0f, 0xB11u);
        sn_art::rackScrew(b, { w - EAR * 0.5f - 5, top + uh - 70.0f }, 11.0f, 0xB12u);
        sn_art::scratch(b, { w - 72, top + uh - 92 }, 0.3f, 20, 0.2f, 0.45f, 0x61u);
        /* years of use: the lacquer chipped at a few frame corners, a scratch here and there where a cap was pushed past */
        juce::Random rnd(0x5EEDu);
        for (size_t k = 0; k < bands.size(); k++) {
            if (k % 3 == 1) {
                /* (a small bite at a frame's corner, under the frame's black line) */
                const int cn = (int)((k / 3) % 4);
                auto r = bands[k].r;
                float cw = 16.0f + 10.0f * rnd.nextFloat(), chh = 12.0f + 8.0f * rnd.nextFloat();
                juce::Rectangle<float> cr(cn & 1 ? r.getRight() - cw : r.getX(), cn & 2 ? r.getBottom() - chh : r.getY(), cw, chh);
                juce::ignoreUnused(cr, cn);   /* (no chips: the plates have no black frame for them to sit under) */
            }
            if (k % 4 == 2) sn_art::scratch(b, { bands[k].r.getX() + bands[k].r.getWidth() * (0.25f + 0.5f * rnd.nextFloat()), bands[k].r.getBottom() - 40.0f },
                                             -0.2f + 0.4f * rnd.nextFloat(), 18.0f + 30.0f * rnd.nextFloat(), 0.15f, 0.35f, (juce::uint32)(0x5C0u + k));
        }
        /* the sections: framed in black like the rack's, their names in their colour */
        auto plate = [&b](juce::Rectangle<float> r, float tw) {
            b.setColour(Colour(0x30000818)); b.fillRoundedRectangle(r, 5.0f);
            juce::Path p;
            float cx = r.getCentreX(), gap = tw > 0 ? tw * 0.5f + 14.0f : 0.0f;
            p.startNewSubPath(cx - gap, r.getY());
            p.lineTo(r.getX() + 5, r.getY()); p.quadraticTo(r.getX(), r.getY(), r.getX(), r.getY() + 5);
            p.lineTo(r.getX(), r.getBottom() - 5); p.quadraticTo(r.getX(), r.getBottom(), r.getX() + 5, r.getBottom());
            p.lineTo(r.getRight() - 5, r.getBottom()); p.quadraticTo(r.getRight(), r.getBottom(), r.getRight(), r.getBottom() - 5);
            p.lineTo(r.getRight(), r.getY() + 5); p.quadraticTo(r.getRight(), r.getY(), r.getRight() - 5, r.getY());
            p.lineTo(cx + gap, r.getY());
            b.setColour(Colour(0x40000000)); b.strokePath(p, juce::PathStrokeType(2.4f), juce::AffineTransform::translation(0.6f, 1.0f));
            b.setColour(Colour(0xb8c8d6f0)); b.strokePath(p, juce::PathStrokeType(1.5f));
        };
        for (auto &bd : bands) {
            auto r = bd.r.reduced(7.0f);   /* (the plates side by side with a gap, like the panel's) */
            auto f = Fonts::get().heading(25.0f);
            float tw = juce::GlyphArrangement::getStringWidth(f, bd.title);
            plate(r, tw);
            b.setFont(f);
            int tx = (int)std::lround(r.getCentreX() - tw * 0.5f), ty = (int)std::lround(r.getY() + 25.0f * 0.36f);
            b.setColour(Colour(0x40000000)); b.drawSingleLineText(bd.title, tx + 1, ty + 1);
            b.setColour(bd.c); b.drawSingleLineText(bd.title, tx, ty);
        }
        /* the head: framed like a section; the name left, the display's bezel, the buttons' names */
        {
            auto r = head;
            plate(r.reduced(7.0f, 0.0f), 0);
            auto hf = Fonts::get().heading(40.0f);
            b.setFont(hf);
            b.setColour(Colour(0x22000000)); b.drawSingleLineText("SUPERLOVA", (int)(r.getX() + 30.6f), (int)(r.getCentreY() + 6.6f));
            b.setColour(C_LIME); b.drawSingleLineText("SUPERLOVA", (int)(r.getX() + 30), (int)(r.getCentreY() + 6));
            auto pf = Fonts::get().print(17.0f);
            b.setFont(pf);
            b.setColour(C_INK.withAlpha(0.8f));
            b.drawSingleLineText("fader page", (int)(r.getX() + 32), (int)(r.getCentreY() + 32));
            sn_art::recess(b, vfd.getBounds().toFloat().expanded(9.0f, 8.0f), 6.0f, 5.0f);
            b.setColour(Colour(0xff0b0c0a)); b.fillRoundedRectangle(vfd.getBounds().toFloat().expanded(5.0f, 4.0f), 3.0f);
            for (auto *bt : { &back }) {
                auto c = bt->getBounds().toFloat().getCentre();
                float tw = juce::GlyphArrangement::getStringWidth(pf, bt->name);
                b.setColour(C_INK); b.drawSingleLineText(bt->name, (int)std::lround(c.x - tw * 0.5f), (int)std::lround(c.y + 44.0f));
            }
        }
        if (!bands.empty()) {
            auto all = bands.front().r;
            for (auto &bd : bands) all = all.getUnion(bd.r);
            juce::ignoreUnused(all);
        }
        /* each fader's slot: cut into the lacquer, its scale printed beside it in the section's colour, rubbed thin
           where the thumbs go (the middle) and the lacquer by the slot's ends dulled */
        for (size_t k = 0; k < slots.size(); k++) {
            auto s = slots[k];
            sn_art::recess(b, s.expanded(2.5f, 1.5f), 3.0f, 3.0f);
            sn_art::sliderSlot(b, s);
            Colour c = k < slotColour.size() ? slotColour[k] : C_INK;
            const float worn = 0.55f + 0.45f * rnd.nextFloat();
            for (int q = 0; q <= 10; q++) {
                float yy = s.getY() + 6.0f + (s.getHeight() - 12.0f) * (float)q / 10.0f;
                float len = (q % 5 == 0) ? 10.0f : 6.0f;
                float a = (q >= 3 && q <= 7) ? worn * (0.75f + 0.25f * rnd.nextFloat()) : 0.9f + 0.1f * rnd.nextFloat();
                b.setColour(Colour(0x22000000).withMultipliedAlpha(a)); b.drawLine(s.getX() - 6.0f - len + 0.4f, yy + 0.6f, s.getX() - 6.0f + 0.4f, yy + 0.6f, 1.4f);
                b.setColour(c.withAlpha(a)); b.drawLine(s.getX() - 6.0f - len, yy, s.getX() - 6.0f, yy, (q % 5 == 0) ? 1.8f : 1.2f);
            }
            if (k % 5 == 3) {
                /* a cap's edge dragged over the lacquer beside the slot */
                float yy = s.getY() + s.getHeight() * (0.3f + 0.4f * rnd.nextFloat());
                b.setColour(Colour(0x16ffffff)); b.drawLine(s.getRight() + 5.0f, yy, s.getRight() + 13.0f, yy + 2.0f, 0.8f);
                b.setColour(Colour(0x12000000)); b.drawLine(s.getRight() + 5.0f, yy + 0.8f, s.getRight() + 13.0f, yy + 2.8f, 0.6f);
            }
            /* grime in the slot's ends */
            b.setColour(Colour(0x24301e08));
            b.fillEllipse(s.getCentreX() - 4.0f, s.getBottom() - 6.0f, 8.0f, 5.0f);
        }
        /* the print */
        auto f0 = Fonts::get().print(16.0f);
        for (auto &l : labels) {
            float tw = juce::GlyphArrangement::getStringWidth(f0, l.s);
            auto f = f0;
            if (tw > FW - 4.0f) { float k = juce::jmax(0.8f, (FW - 4.0f) / tw); f = f0.withHorizontalScale(k); tw *= k; }
            b.setFont(f);
            b.setColour(Colour(0x22000000)); b.drawSingleLineText(l.s, (int)std::lround(l.at.x - tw * 0.5f + 0.5f), (int)std::lround(l.at.y + 0.6f));
            b.setColour(C_INK); b.drawSingleLineText(l.s, (int)std::lround(l.at.x - tw * 0.5f), (int)std::lround(l.at.y));
        }
        bgScale = sc;
    }
    g.drawImage(bg, { 0, 0, w, h });
}

void Palette::tick()
{
    vfd.refresh();
    back.refresh();
    for (auto &c : ctrls) {
        if (auto *ps = dynamic_cast<PSelect *>(c.get()); ps != nullptr && ps->current) { ps->repaint(); continue; }
        if (c->changed()) c->repaint();
    }
}
