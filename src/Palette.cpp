/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 swtdr34mz (SUPERLOVA) */
/* The fader palette under the rack (as on JD-NEIN and SCHULTZ), folded out with FADERS: every important parameter
 * straight to hand - faders for values (drag, Shift: fine, double-click: its default, the wheel), LEDs for a few
 * choices (a click), small blue windows for long lists (a click: the list; the wheel: the next). Right-click: the
 * host's menu. The sections flow into as many rows as the window's width needs, each row spread to fill it. The panel
 * and the palette always show the same values; the matrix section reaches what the panel's matrix buttons chose. */
#include "PluginEditor.h"
#include "Art.h"
#include <cmath>

using namespace sn_ui;
using juce::Colour;

namespace {
const Colour C_BG(0xff232528), C_PRINT(0xffd9dccf), C_LED(0xffff3b22), C_VFD(0xff8aa2ff);
const Colour C_RED(0xffbd1a10), C_MAG(0xffa40f70), C_TEAL(0xff0b6a95), C_BLUE(0xff2a49b0), C_GREEN(0xff2c6a22), C_ORANGE(0xffc4410c);
constexpr float FW = 58.0f, LW = 92.0f, SW = 150.0f;   /* a fader's column, an LED list's, a window's */
constexpr float ROWH = 232.0f, TOP = 26.0f, SIDE = 40.0f, GAP = 14.0f;
juce::uint32 hashOf(const juce::String &s, int x, int y) { return (juce::uint32)s.hashCode() * 2654435761u ^ (juce::uint32)(x * 73856093 ^ y * 19349663); }
}

/* --------------------------------------------------------------------------------- controls --- */
void PFader::paint(juce::Graphics &g)
{
    auto t = track();
    float y = t.getBottom() - norm() * t.getHeight();
    float sc = juce::jlimit(1.0f, 3.0f, std::ceil(g.getInternalContext().getPhysicalPixelScaleFactor() * 2.0f) / 2.0f);
    auto img = sn_art::cap(hashOf(label, getX(), getY()), sc, (float)getX() + t.getCentreX(), (float)getY() + t.getCentreY() + 830.0f);
    g.drawImage(img, juce::Rectangle<float>(t.getCentreX() - sn_art::CAP_CX, y - sn_art::CAP_CY, sn_art::CAP_W, sn_art::CAP_H),
                juce::RectanglePlacement::stretchToFit);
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
    begin(); setNorm(norm() + (w.deltaY > 0 ? step : -step)); end();
}

void PLeds::paint(juce::Graphics &g)
{
    int sel = (int)std::lround(value());
    g.setFont(Fonts::get().print(14.0f));
    for (int i = 0; i < names.size(); i++) {
        float y = 9.0f + ROW * (float)i;
        sn_art::led(g, { 9.0f, y }, 3.6f, C_LED, i == sel ? 1.0f : 0.0f);
        g.setColour(i == sel ? C_PRINT : C_PRINT.withAlpha(0.55f));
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
    auto r = getLocalBounds().toFloat();
    g.setColour(Colour(0xff040405)); g.fillRoundedRectangle(r, 3.0f);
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
    g.setColour(C_PRINT.withAlpha(0.5f)); g.fillPath(p);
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
    int d = w.deltaY > 0 ? -1 : 1;
    if (current) { if (onPick) onPick(juce::jlimit(0, items.size() - 1, current() + d)); }
    else { begin(); setValue(value() + (float)d); end(); }
    repaint();
}

/* ----------------------------------------------------------------------------------- layout --- */
void Palette::layout(float width)
{
    ctrls.clear(); bands.clear(); labels.clear(); slots.clear();
    bg = {}; bgScale = 0;
    w = width;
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
    secs.push_back({ "RING / NOISE", C_RED, { F(P_RING(0, RP_MIX), "1*3"), L(P_RING(0, RP_FM), "1*3 fm", OFFON), F(P_RING(1, RP_MIX), "2*3"),
                     L(P_RING(1, RP_FM), "2*3 fm", OFFON), F(P_NOISE(NP_MIX), "noise"), F(P_NOISE(NP_HARD), "hardness"), L(P_NOISE(NP_FM), "noise fm", OFFON) } });
    /* the matrix: the same choice as the panel's buttons (source, destination, modulator), its level and depth */
    secs.push_back({ "MATRIX", C_RED, { Col{ 3, {}, "osc / dest / from", {}, {}, {} }, Fd([&S] { return S.levelTarget(); }, "level"),
                                       Fd([&S] { return S.modTarget(); }, "mod") } });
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
                     Sl(P_UNI_VOICES, "unison voices", P_GLIDE, "glide"), F(P_UNI_DETUNE, "detune"), F(P_DRIFT, "drift") } });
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
    float y = TOP;
    for (auto &row : rows) {
        float total = -GAP;
        for (auto i : row) total += secs[i].width() + GAP;
        float stretch = (avail - (float)(row.size() - 1) * GAP) / (total - (float)(row.size() - 1) * GAP);
        if (row.size() < 3 && stretch > 1.4f) stretch = 1.4f;   /* (a short last row: not spread thin) */
        float x = SIDE;
        for (auto i : row) {
            auto &sc = secs[i];
            float sw = sc.width() * stretch;
            bands.push_back({ { x, y, sw, 22.0f }, sc.title, sc.c });
            float cx = x + 7.0f * stretch, cy = y + 34.0f;
            for (auto &c : sc.cols) {
                float cw = (c.kind == 0 ? FW : c.kind == 1 ? LW : SW) * stretch;
                if (c.kind == 0) {
                    auto f = std::make_unique<PFader>(shell, c.p, c.l);
                    f->setBounds((int)std::lround(cx + cw * 0.5f - FW * 0.5f), (int)cy, (int)FW, 150);
                    slots.push_back(f->track().translated((float)f->getX(), (float)f->getY()).expanded(0.0f, 6.0f));
                    labels.push_back({ { cx + cw * 0.5f, cy + 172.0f }, c.l });
                    addAndMakeVisible(*f); ctrls.push_back(std::move(f));
                } else if (c.kind == 1) {
                    auto l = std::make_unique<PLeds>(shell, c.p(), c.l, c.names);
                    l->setBounds((int)(cx + 4), (int)(cy + 26), (int)(cw - 6), (int)(PLeds::ROW * (float)c.names.size()) + 4);
                    labels.push_back({ { cx + cw * 0.5f, cy + 14.0f }, c.l });
                    addAndMakeVisible(*l); ctrls.push_back(std::move(l));
                } else if (c.kind == 2) {
                    auto s1 = std::make_unique<PSelect>(shell, c.p, c.l);
                    s1->setBounds((int)(cx + 6), (int)(cy + 26), (int)(cw - 14), 32);
                    labels.push_back({ { cx + cw * 0.5f, cy + 14.0f }, c.l });
                    addAndMakeVisible(*s1); ctrls.push_back(std::move(s1));
                    if (c.p2) {
                        auto s2 = std::make_unique<PSelect>(shell, c.p2, c.l2);
                        s2->setBounds((int)(cx + 6), (int)(cy + 104), (int)(cw - 14), 32);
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
                        s->setBounds((int)(cx + 6), (int)(cy + 22 + (float)k * 54.0f), (int)(cw - 14), 30);
                        labels.push_back({ { cx + cw * 0.5f, cy + 12.0f + (float)k * 54.0f }, names[k] });
                        addAndMakeVisible(*s); ctrls.push_back(std::move(s));
                    }
                }
                cx += cw;
            }
            x += sw + GAP;
        }
        y += ROWH;
    }
    h = y + 6.0f;
    setSize((int)w, (int)h);
}

void Palette::paint(juce::Graphics &g)
{
    float sc = juce::jlimit(1.0f, 2.5f, std::ceil(g.getInternalContext().getPhysicalPixelScaleFactor() * 2.0f) / 2.0f);
    if (!bg.isValid() || bgScale < sc - 0.01f) {
        /* the palette: a dark, finely grained second panel; the lamp far up over the rack */
        auto L = sn_art::LAMP; L.ly -= 830.0f; L.vy -= 830.0f;
        auto coat = sn_art::paint((int)w, (int)h, sc, C_BG, 0x9A1u, L, {}, {}, nullptr, 1.1f, 0.15f);
        bg = juce::Image(juce::Image::RGB, (int)std::lround(w * sc), (int)std::lround(h * sc), false);
        juce::Graphics b(bg);
        b.addTransform(juce::AffineTransform::scale(sc));
        b.drawImage(coat, { 0, 0, w, h });
        /* the seam under the rack, the edges */
        b.setColour(Colour(0xff050506)); b.fillRect(0.0f, 0.0f, w, 5.0f);
        b.setColour(Colour(0x30ffffff)); b.drawLine(0, 5.5f, w, 5.5f, 1.0f);
        for (auto &bd : bands) {
            sn_art::stripe(b, bd.r, bd.c, (juce::uint32)bd.title.hashCode());
            b.setFont(Fonts::get().heading(16.0f));
            b.setColour(Colour(0xfff4f2ea));
            b.drawText(bd.title, bd.r.reduced(9, 0), juce::Justification::centredLeft);
            /* (a hairline down each side of the section: where it ends) */
            b.setColour(Colour(0x18ffffff));
            b.drawLine(bd.r.getX(), bd.r.getBottom(), bd.r.getX(), bd.r.getBottom() + ROWH - 44.0f, 1.0f);
        }
        for (auto &s : slots) {
            sn_art::sliderSlot(b, s);
            for (int k = 0; k <= 10; k++) {   /* the scale beside it */
                float yy = s.getY() + 6.0f + (s.getHeight() - 12.0f) * (float)k / 10.0f;
                float len = (k % 5 == 0) ? 9.0f : 5.0f;
                b.setColour(C_PRINT.withAlpha(0.45f));
                b.drawLine(s.getX() - 5.0f - len, yy, s.getX() - 5.0f, yy, 1.0f);
            }
        }
        b.setFont(Fonts::get().print(14.5f));
        for (auto &l : labels) {
            float tw = juce::GlyphArrangement::getStringWidth(b.getCurrentFont(), l.s);
            b.setColour(C_PRINT);
            b.drawSingleLineText(l.s, (int)std::lround(l.at.x - tw * 0.5f), (int)std::lround(l.at.y));
        }
        bgScale = sc;
    }
    g.drawImage(bg, { 0, 0, w, h });
}

void Palette::tick()
{
    for (auto &c : ctrls) {
        if (auto *ps = dynamic_cast<PSelect *>(c.get()); ps != nullptr && ps->current) { ps->repaint(); continue; }
        if (c->changed()) c->repaint();
    }
}
