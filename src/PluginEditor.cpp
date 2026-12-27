/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 swtdr34mz (SUPERLOVA) */
/* What the panel's parts do: the fonts, the controls (knobs, data knobs, buttons), the VFD and what it shows, the
 * menus' pages, the keypad, the programs (the list, stepping, WRITE, COMPARE), the window (its size kept), the zoom. */
#include "PluginEditor.h"
#include "SwtdGesture.h"
#include "SwtdMidiLearn.h"
#include "SwtdPresets.h"
#include "PatchFolderIO.h"
#include "SyxImport.h"
#include "BinaryData.h"
#include "Art.h"
#include <cmath>

using namespace sn_ui;
using juce::Colour;

namespace {
constexpr float PI = 3.14159265f;
/* the VFD's font: 5 x 7 dots, ASCII 32 .. 126, a column a byte, the top dot the lowest bit */
const uint8_t F57[95][5] = {
    { 0x00, 0x00, 0x00, 0x00, 0x00 }, { 0x00, 0x00, 0x5F, 0x00, 0x00 }, { 0x00, 0x07, 0x00, 0x07, 0x00 }, { 0x14, 0x7F, 0x14, 0x7F, 0x14 },
    { 0x24, 0x2A, 0x7F, 0x2A, 0x12 }, { 0x23, 0x13, 0x08, 0x64, 0x62 }, { 0x36, 0x49, 0x56, 0x20, 0x50 }, { 0x00, 0x08, 0x07, 0x03, 0x00 },
    { 0x00, 0x1C, 0x22, 0x41, 0x00 }, { 0x00, 0x41, 0x22, 0x1C, 0x00 }, { 0x2A, 0x1C, 0x7F, 0x1C, 0x2A }, { 0x08, 0x08, 0x3E, 0x08, 0x08 },
    { 0x00, 0x80, 0x70, 0x30, 0x00 }, { 0x08, 0x08, 0x08, 0x08, 0x08 }, { 0x00, 0x00, 0x60, 0x60, 0x00 }, { 0x20, 0x10, 0x08, 0x04, 0x02 },
    { 0x3E, 0x51, 0x49, 0x45, 0x3E }, { 0x00, 0x42, 0x7F, 0x40, 0x00 }, { 0x72, 0x49, 0x49, 0x49, 0x46 }, { 0x21, 0x41, 0x49, 0x4D, 0x33 },
    { 0x18, 0x14, 0x12, 0x7F, 0x10 }, { 0x27, 0x45, 0x45, 0x45, 0x39 }, { 0x3C, 0x4A, 0x49, 0x49, 0x31 }, { 0x41, 0x21, 0x11, 0x09, 0x07 },
    { 0x36, 0x49, 0x49, 0x49, 0x36 }, { 0x46, 0x49, 0x49, 0x29, 0x1E }, { 0x00, 0x00, 0x14, 0x00, 0x00 }, { 0x00, 0x40, 0x34, 0x00, 0x00 },
    { 0x00, 0x08, 0x14, 0x22, 0x41 }, { 0x14, 0x14, 0x14, 0x14, 0x14 }, { 0x00, 0x41, 0x22, 0x14, 0x08 }, { 0x02, 0x01, 0x59, 0x09, 0x06 },
    { 0x3E, 0x41, 0x5D, 0x59, 0x4E }, { 0x7C, 0x12, 0x11, 0x12, 0x7C }, { 0x7F, 0x49, 0x49, 0x49, 0x36 }, { 0x3E, 0x41, 0x41, 0x41, 0x22 },
    { 0x7F, 0x41, 0x41, 0x41, 0x3E }, { 0x7F, 0x49, 0x49, 0x49, 0x41 }, { 0x7F, 0x09, 0x09, 0x09, 0x01 }, { 0x3E, 0x41, 0x41, 0x51, 0x73 },
    { 0x7F, 0x08, 0x08, 0x08, 0x7F }, { 0x00, 0x41, 0x7F, 0x41, 0x00 }, { 0x20, 0x40, 0x41, 0x3F, 0x01 }, { 0x7F, 0x08, 0x14, 0x22, 0x41 },
    { 0x7F, 0x40, 0x40, 0x40, 0x40 }, { 0x7F, 0x02, 0x1C, 0x02, 0x7F }, { 0x7F, 0x04, 0x08, 0x10, 0x7F }, { 0x3E, 0x41, 0x41, 0x41, 0x3E },
    { 0x7F, 0x09, 0x09, 0x09, 0x06 }, { 0x3E, 0x41, 0x51, 0x21, 0x5E }, { 0x7F, 0x09, 0x19, 0x29, 0x46 }, { 0x26, 0x49, 0x49, 0x49, 0x32 },
    { 0x03, 0x01, 0x7F, 0x01, 0x03 }, { 0x3F, 0x40, 0x40, 0x40, 0x3F }, { 0x1F, 0x20, 0x40, 0x20, 0x1F }, { 0x3F, 0x40, 0x38, 0x40, 0x3F },
    { 0x63, 0x14, 0x08, 0x14, 0x63 }, { 0x03, 0x04, 0x78, 0x04, 0x03 }, { 0x61, 0x59, 0x49, 0x4D, 0x43 }, { 0x00, 0x7F, 0x41, 0x41, 0x41 },
    { 0x02, 0x04, 0x08, 0x10, 0x20 }, { 0x00, 0x41, 0x41, 0x41, 0x7F }, { 0x04, 0x02, 0x01, 0x02, 0x04 }, { 0x40, 0x40, 0x40, 0x40, 0x40 },
    { 0x00, 0x03, 0x07, 0x08, 0x00 }, { 0x20, 0x54, 0x54, 0x78, 0x40 }, { 0x7F, 0x28, 0x44, 0x44, 0x38 }, { 0x38, 0x44, 0x44, 0x44, 0x28 },
    { 0x38, 0x44, 0x44, 0x28, 0x7F }, { 0x38, 0x54, 0x54, 0x54, 0x18 }, { 0x00, 0x08, 0x7E, 0x09, 0x02 }, { 0x18, 0xA4, 0xA4, 0x9C, 0x78 },
    { 0x7F, 0x08, 0x04, 0x04, 0x78 }, { 0x00, 0x44, 0x7D, 0x40, 0x00 }, { 0x20, 0x40, 0x40, 0x3D, 0x00 }, { 0x7F, 0x10, 0x28, 0x44, 0x00 },
    { 0x00, 0x41, 0x7F, 0x40, 0x00 }, { 0x7C, 0x04, 0x78, 0x04, 0x78 }, { 0x7C, 0x08, 0x04, 0x04, 0x78 }, { 0x38, 0x44, 0x44, 0x44, 0x38 },
    { 0xFC, 0x18, 0x24, 0x24, 0x18 }, { 0x18, 0x24, 0x24, 0x18, 0xFC }, { 0x7C, 0x08, 0x04, 0x04, 0x08 }, { 0x48, 0x54, 0x54, 0x54, 0x24 },
    { 0x04, 0x04, 0x3F, 0x44, 0x24 }, { 0x3C, 0x40, 0x40, 0x20, 0x7C }, { 0x1C, 0x20, 0x40, 0x20, 0x1C }, { 0x3C, 0x40, 0x30, 0x40, 0x3C },
    { 0x44, 0x28, 0x10, 0x28, 0x44 }, { 0x4C, 0x90, 0x90, 0x90, 0x7C }, { 0x44, 0x64, 0x54, 0x4C, 0x44 }, { 0x00, 0x08, 0x36, 0x41, 0x00 },
    { 0x00, 0x00, 0x77, 0x00, 0x00 }, { 0x00, 0x41, 0x36, 0x08, 0x00 }, { 0x02, 0x01, 0x02, 0x04, 0x02 },
};
float physScale(juce::Graphics &g) { return juce::jlimit(1.0f, 3.0f, std::ceil(g.getInternalContext().getPhysicalPixelScaleFactor() * 2.0f) / 2.0f); }
} // namespace

/* ------------------------------------------------------------------------------------ fonts --- */
static Fonts *fonts = nullptr;
Fonts &Fonts::get()
{
    if (fonts == nullptr) {
        fonts = new Fonts();
        fonts->label = juce::Typeface::createSystemTypefaceFor(BinaryData::InterMedium_otf, BinaryData::InterMedium_otfSize);
        fonts->title = juce::Typeface::createSystemTypefaceFor(BinaryData::InterBold_otf, BinaryData::InterBold_otfSize);
        fonts->ui = juce::Typeface::createSystemTypefaceFor(BinaryData::BarlowCondensedSemiBold_ttf, BinaryData::BarlowCondensedSemiBold_ttfSize);
        fonts->mono = juce::Typeface::createSystemTypefaceFor(BinaryData::AnonymousProBold_ttf, BinaryData::AnonymousProBold_ttfSize);
    }
    return *fonts;
}
void Fonts::release() { delete fonts; fonts = nullptr; }
UiResources::~UiResources() { Fonts::release(); sn_art::releaseCaches(); releasePanelImages(); }
/* (the panel's print a size up from the original's, so it reads at the window's size - users found it too small) */
juce::Font Fonts::print(float h) const { return juce::Font(juce::FontOptions(label).withHeight(h * 1.42f)).withExtraKerningFactor(0.02f); }   /* (1.5: readable on a 1080p screen, the rack at ~58 %) */
juce::Font Fonts::heading(float h) const { return juce::Font(juce::FontOptions(title).withHeight(h)).withExtraKerningFactor(0.0f); }
juce::Font Fonts::text(float h) const { return juce::Font(juce::FontOptions(ui).withHeight(h)).withExtraKerningFactor(0.03f); }

/* ------------------------------------------------------------------------------------- menus --- */
MenuLook::MenuLook()
{
    using juce::Colour;
    setColour(juce::PopupMenu::backgroundColourId, Colour(0xff1d1e21));
    setColour(juce::PopupMenu::textColourId, Colour(0xffeceee2));
    setColour(juce::PopupMenu::highlightedBackgroundColourId, Colour(0xffc3e236));
    setColour(juce::PopupMenu::highlightedTextColourId, Colour(0xff151b07));
    setColour(juce::PopupMenu::headerTextColourId, Colour(0xff9ea67c));
}
juce::Font MenuLook::getPopupMenuFont() { return juce::Font(juce::FontOptions(Fonts::get().label).withHeight(17.0f)); }
void MenuLook::drawPopupMenuBackground(juce::Graphics &g, int w, int h)
{
    g.fillAll(findColour(juce::PopupMenu::backgroundColourId));
    g.setColour(juce::Colour(0xff4a4d40));
    g.drawRect(0, 0, w, h, 1);
}

/* ---------------------------------------------------------------------------------- control --- */
Control::Control(Shell &s, std::function<int()> t, juce::String l) : label(std::move(l)), target(std::move(t)), shell(s) {}

float Control::value() const { int i = index(); return i >= 0 ? shell.proc.value(i) : 0.5f; }
float Control::norm() const
{
    int i = index();
    if (i < 0) return 0.5f;
    float m = sn_param_max(i);
    return m > 0 ? value() / m : 0.0f;
}
void Control::setValue(float v)
{
    int i = index();
    if (i < 0) return;
    shell.proc.setValue(i, v);
    shell.touched(i);
}
void Control::setNorm(float f)
{
    int i = index();
    if (i < 0) return;
    f = juce::jlimit(0.0f, 1.0f, f);
    float m = sn_param_max(i);
    auto k = sn_param_info(i)->kind;
    setValue(k == PK_CHOICE || k == PK_SWITCH ? std::round(f * m) : f * m);
}
bool Control::hostMenu(const juce::MouseEvent &e)
{
    menuClick = e.mods.isPopupMenu();
    if (!menuClick) return false;
    shell.showHostMenu(index());
    return true;
}
void Control::begin() { int i = index(); if (i >= 0) { swtd::gestureBegin(shell.proc.param(i)); shell.touched(i); } }
void Control::end() { int i = index(); if (i >= 0) swtd::gestureEnd(shell.proc.param(i)); }
bool Control::changed()
{
    float v = value();
    int i = index();
    if (v == drawn && i == drawnIndex) return false;
    drawn = v; drawnIndex = i;
    return true;
}
void Control::resetToDefault()
{
    int i = index();
    if (i < 0) return;
    auto *p = shell.proc.param(i);
    begin();
    setValue(p->convertFrom0to1(p->getDefaultValue()));
    end();
}

/* ------------------------------------------------------------------------------------- knob --- */
Knob::Knob(Shell &s, std::function<int()> t, juce::String l, float d)
    : Control(s, std::move(t), std::move(l)), diameter(d), seed((juce::uint32)label.hashCode() * 2654435761u) {}

void Knob::paint(juce::Graphics &g)
{
    float sc = physScale(g);
    auto img = sn_art::knob(diameter, seed, sc);
    float size = diameter + 30.0f;
    float ox = ((float)getWidth() - size) * 0.5f, oy = ((float)getHeight() - size) * 0.5f;
    g.drawImage(img, juce::Rectangle<float>(ox, oy, size, size));
    /* the line: from near the middle to the edge of its top, white (a little worn) */
    float c = (float)getWidth() * 0.5f, cy = (float)getHeight() * 0.5f, T = diameter * 0.5f * 0.81f;
    float a = (-0.75f + 1.5f * norm()) * PI;
    float sx = std::sin(a), syy = -std::cos(a);
    /* (printed on the cap, flat: no shadow of its own, the ink a little translucent, brighter where the lamp is) */
    juce::Path pl; pl.startNewSubPath(c + sx * T * 0.30f, cy + syy * T * 0.30f); pl.lineTo(c + sx * T * 0.90f, cy + syy * T * 0.90f);
    const float lit = 0.80f + 0.14f * juce::jmax(0.0f, sx * 0.6f - syy * 0.8f);
    g.setColour(Colour(0x30000000)); g.strokePath(pl, juce::PathStrokeType(3.4f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    g.setColour(Colour(0xffe9e5da).withAlpha(lit)); g.strokePath(pl, juce::PathStrokeType(2.4f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
}
void Knob::mouseDown(const juce::MouseEvent &e)
{
    if (index() < 0) { if (onDead) onDead(); return; }
    if (hostMenu(e)) return;
    startV = norm(); begin();
}
void Knob::mouseDrag(const juce::MouseEvent &e)
{
    if (index() < 0 || menuClick) return;
    float range = e.mods.isShiftDown() ? 1400.0f : 300.0f;
    setNorm(startV + (float)(e.getDistanceFromDragStartX() - e.getDistanceFromDragStartY()) / range);
}
void Knob::mouseUp(const juce::MouseEvent &) { if (index() >= 0 && !menuClick) end(); menuClick = false; }
void Knob::mouseDoubleClick(const juce::MouseEvent &e) { if (!e.mods.isPopupMenu()) resetToDefault(); }
void Knob::mouseWheelMove(const juce::MouseEvent &, const juce::MouseWheelDetails &w)
{
    int i = index();
    if (i < 0) return;
    float m = sn_param_max(i);
    auto k = sn_param_info(i)->kind;
    float step = (k == PK_CHOICE || k == PK_SWITCH) ? 1.0f / juce::jmax(1.0f, m) : 1.0f / 127.0f;
    begin(); setNorm(norm() + ((swtd::wheelSteps(this, w) * step)) * (std::abs(w.deltaY) > 0.3f ? 3.0f : 1.0f)); end();
}

/* -------------------------------------------------------------------------------- data knob --- */
void DataKnob::paint(juce::Graphics &g)
{
    float sc = physScale(g);
    auto img = sn_art::knob(diameter, 0xDA7Au + (juce::uint32)which, sc);
    float size = diameter + 30.0f;
    float ox = ((float)getWidth() - size) * 0.5f, oy = ((float)getHeight() - size) * 0.5f;
    g.drawImage(img, juce::Rectangle<float>(ox, oy, size, size));
    float c = (float)getWidth() * 0.5f, cy = (float)getHeight() * 0.5f, T = diameter * 0.5f * 0.8f;
    /* (an encoder: a dimple, not a line) */
    float dx = std::sin(angle) * T * 0.62f, dy = -std::cos(angle) * T * 0.62f;
    g.setColour(Colour(0xff050506)); g.fillEllipse(c + dx - 4.5f, cy + dy - 4.5f, 9.0f, 9.0f);
    g.setColour(Colour(0x30ffffff)); g.drawEllipse(c + dx - 4.5f, cy + dy - 4.0f, 9.0f, 9.0f, 0.7f);
}
void DataKnob::step(int d, bool fine)
{
    angle += (float)d * 0.22f;
    repaint();
    shell.dataStep(which, d, fine);
}
void DataKnob::mouseDown(const juce::MouseEvent &e) { acc = 0; lastY = (float)(e.getDistanceFromDragStartX() - e.getDistanceFromDragStartY()); }
void DataKnob::mouseDrag(const juce::MouseEvent &e)
{
    float y = (float)(e.getDistanceFromDragStartX() - e.getDistanceFromDragStartY());
    acc += y - lastY; lastY = y;
    const float det = e.mods.isShiftDown() ? 30.0f : 10.0f;
    while (acc >= det) { acc -= det; step(1, e.mods.isShiftDown()); }
    while (acc <= -det) { acc += det; step(-1, e.mods.isShiftDown()); }
}
void DataKnob::mouseUp(const juce::MouseEvent &) {}
void DataKnob::mouseWheelMove(const juce::MouseEvent &, const juce::MouseWheelDetails &w) { if (w.deltaY != 0) step(swtd::wheelSteps(this, w), false); }

/* ----------------------------------------------------------------------------------- button --- */
void Button::paint(juce::Graphics &g)
{
    auto b = getLocalBounds().toFloat();
    float l = lit ? lit() : 0.0f;
    /* (only a whole paint counts as shown: the buttons' areas overlap, so a neighbour's repaint paints a strip of
       this one - taking that as shown left a cap or its LED lit after the choice had moved on) */
    if (g.getClipBounds().contains(getLocalBounds())) shown = l;
    sn_art::rubberButton(g, b.getCentre(), 17.0f, l, down, seed);
}
bool Button::refresh()
{
    float l = lit ? lit() : 0.0f;
    if (std::abs(l - shown) < 0.01f) return false;
    shown = l;   /* (a whole repaint is on its way) */
    repaint();
    return true;
}
void Button::mouseDown(const juce::MouseEvent &e)
{
    if (e.mods.isPopupMenu()) { if (onRightClick) onRightClick(*this); return; }
    down = true; repaint();
    if (onPress) onPress();
}
void Button::mouseUp(const juce::MouseEvent &) { down = false; repaint(); }

/* -------------------------------------------------------------------------------------- VFD --- */
static juce::String fit(juce::String a, juce::String b)
{
    /* a left, b right, forty characters */
    a = a.substring(0, Vfd::COLS);
    int room = Vfd::COLS - a.length();
    if (b.length() >= room) b = b.substring(0, juce::jmax(0, room - 1));
    return a + juce::String::repeatedString(" ", juce::jmax(0, room - b.length())) + b;
}

static juce::String lineFor(Shell &sh, int p)
{
    auto &P = sh.proc;
    if (p == -1) return {};
    if (p == V_WHEEL) return fit("Mod wheel", juce::String(sn_u127(P.wheelShown.load())).paddedLeft('0', 3));
    if (p == V_ATOUCH) return fit("Aftertouch", juce::String(sn_u127(P.pressShown.load())).paddedLeft('0', 3));
    if (p == V_BEND) { int b = (int)std::lround(P.bendShown.load() * 64.0f); return fit("Pitch bend", (b >= 0 ? "+" : "") + juce::String(b)); }
    if (p == V_TEMPO) return fit("Host tempo", P.hostBpm > 0 ? juce::String(P.hostBpm, 1) + " BPM" : juce::String("---"));
    if (p == V_VOICES) return fit("Voices playing", juce::String(P.voices.load()));
    if (p < 0 || p >= SN_NPARAM) return {};
    if (p == P_ARP_SPEED) {
        /* synced: the step the knob makes of the SYNC division (a name when there is one, else the division and xN) */
        int sy = (int)std::lround(P.value(P_ARP_SYNC));
        if (sy > 0) {
            float b = sn_arp_beats(P.value(P_ARP_SPEED), sy);
            for (int k = 1; k < SN_NSYNC; k++)
                if (std::abs(SN_SYNC_BEATS[k] - b) < 1e-4f) return fit("Arp speed (sync)", snValueText(P_ARP_SYNC, (float)k));
            float r = SN_SYNC_BEATS[sy] / b;
            return fit("Arp speed (sync)", snValueText(P_ARP_SYNC, (float)sy) + (r > 1 ? " x" + juce::String((int)std::lround(r)) : " /" + juce::String((int)std::lround(1 / r))));
        }
    }
    return fit(sn_param_info(p)->display, snValueText(p, P.value(p)));
}

bool Vfd::refresh()
{
    auto &sh = shell;
    auto &P = sh.proc;
    juce::uint32 now = juce::Time::getMillisecondCounter();
    juce::String a, b;
    if (sh.message.isNotEmpty() && now - sh.messageAt < 1900) { a = sh.message; b = sh.message2; }
    else if (sh.keypadEntry.isNotEmpty() && now - sh.keypadAt < 2500) {
        a = fit("Select program", "");
        b = fit("", juce::String("Prog ") + (sh.bank ? "U" : "A") + (sh.keypadEntry + "___").substring(0, 3));
    } else if (sh.menu != M_NONE) {
        auto pg = sh.pages();
        if (pg.empty()) { a = sh.message; b = {}; }
        else {
            int k = juce::jlimit(0, (int)pg.size() - 1, sh.page);
            a = lineFor(sh, pg[(size_t)k].first);
            b = lineFor(sh, pg[(size_t)k].second);
        }
    } else if (sh.lastTouched >= 0 && now - sh.touchedAt < 2600) {
        a = lineFor(sh, sh.lastTouched);
        b = sh.context(sh.lastTouched);
    } else {
        int prog = P.currentPatch();
        juce::String name = P.getProgramName(prog).substring(0, 16);
        if (P.edited()) name += "*";
        a = fit(name, P.comparing ? "COMPARE" : (P.arpStep.load() >= 0 ? "Arp" : ""));
        juce::String cat = prog < SN_NPRESETS ? juce::String(SN_PRESETS[prog].category) : "User";
        b = fit(cat.toLowerCase(), "Prog " + sh.programNumber(prog));
    }
    lines[0] = a.paddedRight(' ', COLS).substring(0, COLS);
    lines[1] = b.paddedRight(' ', COLS).substring(0, COLS);
    bool cur = sh.menu != M_NONE && ((now / 400) & 1);
    if (lines[0] == shownLines[0] && lines[1] == shownLines[1] && cur == cursor) return false;
    shownLines[0] = lines[0]; shownLines[1] = lines[1]; cursor = cur;
    repaint();
    return true;
}

/* (a soft blur: down, Gaussian, back up - light that spreads like light, not drawn rings) */
static juce::Image bloomOf(const juce::Image &src, int down, float radius)
{
    int w = juce::jmax(1, src.getWidth() / down), h = juce::jmax(1, src.getHeight() / down);
    juce::Image small(juce::Image::ARGB, w, h, true, juce::SoftwareImageType());
    { juce::Graphics sg(small); sg.setImageResamplingQuality(juce::Graphics::mediumResamplingQuality); sg.drawImage(src, small.getBounds().toFloat()); }
    juce::Image out(juce::Image::ARGB, w, h, true, juce::SoftwareImageType());
    /* (first along the rows, then down the columns: the same picture as with a square kernel, a fraction of the work) */
    const int n = juce::jmax(3, (int)std::ceil(radius * 3.0f) | 1), half = n / 2, w4 = w * 4;
    std::vector<float> k((size_t)n), rows((size_t)(w4 * h), 0.0f), sum((size_t)w4);
    float all = 0.0f;
    for (int i = 0; i < n; i++) { const float x = (float)(i - half); all += k[(size_t)i] = std::exp(-x * x / (2.0f * radius * radius)); }
    for (auto &v : k) v /= all;
    const juce::Image::BitmapData a(small, juce::Image::BitmapData::readOnly);
    juce::Image::BitmapData b(out, juce::Image::BitmapData::writeOnly);
    for (int y = 0; y < h; y++) {
        const auto *q = a.getLinePointer(y);
        float *o = &rows[(size_t)(y * w4)];
        for (int i = 0; i < n; i++) {
            const int d = (i - half) * 4, from = juce::jmax(0, -d), to = juce::jmin(w4, w4 - d);
            const float f = k[(size_t)i];
            for (int x = from; x < to; x++) o[x] += f * (float)q[x + d];
        }
    }
    for (int y = 0; y < h; y++) {
        std::fill(sum.begin(), sum.end(), 0.5f);
        float *o = sum.data();
        for (int i = 0; i < n; i++) {
            const int from = y + i - half;
            if (from < 0 || from >= h) continue;
            const float f = k[(size_t)i], *q = &rows[(size_t)(from * w4)];
            for (int x = 0; x < w4; x++) o[x] += f * q[x];
        }
        auto *t = b.getLinePointer(y);
        for (int x = 0; x < w4; x++) t[x] = (unsigned char)juce::jmin(255, (int)o[x]);
    }
    return out;
}

void Vfd::paint(juce::Graphics &g)
{
    auto r = getLocalBounds().toFloat();
    const float sc = physScale(g);
    const int W = juce::jmax(1, (int)std::lround(r.getWidth() * sc)), H = juce::jmax(1, (int)std::lround(r.getHeight() * sc));
    /* behind the glass: the tube's dark, a breath of blue */
    juce::ColourGradient bg(Colour(0xff05060b), r.getX(), r.getY(), Colour(0xff0a0c17), r.getX(), r.getBottom(), false);
    g.setGradientFill(bg); g.fillRect(r);
    const float padX = r.getWidth() * 0.025f, padY = r.getHeight() * 0.14f;
    const float cw = (r.getWidth() - 2 * padX) / (float)COLS;          /* a character: 5 dots and a gap */
    const float dw = cw / 6.0f, lh = (r.getHeight() - 2 * padY) / 2.0f, dh = lh / 9.0f;
    const Colour on(0xffa8baff), core(0xffeef2ff), offc(0x128aa2ff);
    /* the lit dots, on their own layer (at the screen's real pixels): from it the glow is made */
    juce::Image lit(juce::Image::ARGB, W, H, true, juce::SoftwareImageType());
    {
        juce::Graphics lg(lit);
        lg.addTransform(juce::AffineTransform::scale(sc));
        for (int row = 0; row < 2; row++)
            for (int col = 0; col < COLS; col++) {
                /* (before the first refresh the lines are empty: blanks, not whatever lies past their end) */
                juce::juce_wchar ch = col < shownLines[row].length() ? shownLines[row][col] : (juce::juce_wchar)' ';
                if (ch < 32 || ch > 126) ch = '?';
                const uint8_t *bits = F57[ch - 32];
                float x0 = padX + (float)col * cw, y0 = padY + (float)row * lh + dh * 0.5f;
                for (int cx = 0; cx < 5; cx++)
                    for (int cy = 0; cy < 8; cy++) {
                        float x = x0 + (float)cx * dw, y = y0 + (float)cy * dh;
                        if (!((bits[cx] >> cy) & 1)) {
                            /* an unlit dot: the grid shows faintly through the glass */
                            if (cy < 7) { g.setColour(offc); g.fillRoundedRectangle(r.getX() + x + dw * 0.12f, r.getY() + y + dh * 0.12f, dw * 0.76f, dh * 0.76f, dw * 0.3f); }
                            continue;
                        }
                        lg.setColour(on); lg.fillRoundedRectangle(x + dw * 0.05f, y + dh * 0.05f, dw * 0.9f, dh * 0.9f, dw * 0.38f);
                        lg.setColour(core.withAlpha(0.55f)); lg.fillEllipse(x + dw * 0.24f, y + dh * 0.24f, dw * 0.52f, dh * 0.52f);
                    }
            }
        if (cursor) {
            float x = r.getWidth() - padX - cw * 0.9f, y = padY + lh - dh * 1.2f;
            lg.setColour(on.withAlpha(0.7f)); lg.fillRect(x, y, cw * 0.8f, dh * 0.6f);
        }
    }
    /* the phosphor's light: a wide haze and a tight halo (real blurs of the dots), then the dots themselves */
    auto wide = bloomOf(lit, 4, 4.5f), tight = bloomOf(lit, 2, 2.2f);
    g.setOpacity(0.85f); g.drawImage(wide, r);
    g.setOpacity(0.55f); g.drawImage(wide, r);
    g.setOpacity(0.9f); g.drawImage(tight, r);
    g.setOpacity(1.0f); g.drawImage(lit, r);
    /* the glass: a studio lamp's reflection in it (its shade's bright opening, the glow round it, soft as in a
       photo), the bezel's shadow at the top, a fine edge of light, a few specks; made once per size */
    if (!glass.isValid() || glassKey != r.getWidth() * 1000.0f + sc) {
        glassKey = r.getWidth() * 1000.0f + sc;
        juce::Image raw(juce::Image::ARGB, W, H, true, juce::SoftwareImageType());
        {
            juce::Graphics q(raw);
            q.addTransform(juce::AffineTransform::scale(sc));
            const float w = r.getWidth(), h = r.getHeight();
            /* the lamp: an oval opening, brighter at its far rim, a darker inside where the bulb sits */
            /* (seen at a slant through smoked glass: dim, its top cut off by the bezel, its rim brighter than its middle) */
            juce::Point<float> lc(w * 0.74f, -h * 0.02f);
            float lw = w * 0.2f, lhgt = h * 0.5f;
            juce::ColourGradient rim(Colour(0x10fff4e4), lc.x, lc.y, Colour(0x3afff4e4), lc.x + lw * 0.5f, lc.y, true);
            q.setGradientFill(rim); q.fillEllipse(lc.x - lw * 0.5f, lc.y - lhgt * 0.5f, lw, lhgt);
            q.setColour(Colour(0x14fffaf0)); q.fillEllipse(lc.x - lw * 0.75f, lc.y - lhgt * 0.75f, lw * 1.5f, lhgt * 1.5f);
            /* its shade: a darker cone up and out of the glass */
            juce::Path shade;
            shade.startNewSubPath(lc.x - lw * 0.55f, lc.y); shade.lineTo(lc.x - lw * 0.25f, -h * 0.4f);
            shade.lineTo(lc.x + lw * 0.25f, -h * 0.4f); shade.lineTo(lc.x + lw * 0.55f, lc.y); shade.closeSubPath();
            q.setColour(Colour(0x18c8d0e0)); q.fillPath(shade);
            /* the room's light from the left, a broad soft band */
            juce::ColourGradient band(Colour(0x1effffff), w * 0.05f, 0, Colour(0x00ffffff), w * 0.35f, h, false);
            q.setGradientFill(band); q.fillRect(0.0f, 0.0f, w * 0.4f, h);
        }
        auto soft = bloomOf(raw, 2, 5.0f);
        glass = juce::Image(juce::Image::ARGB, W, H, true, juce::SoftwareImageType());
        juce::Graphics q(glass);
        q.drawImage(soft, glass.getBounds().toFloat());
        q.addTransform(juce::AffineTransform::scale(sc));
        const float w = r.getWidth(), h = r.getHeight();
        juce::ColourGradient bezel(Colour(0x90000000), 0, 0, Colour(0x00000000), 0, h * 0.16f, false);
        q.setGradientFill(bezel); q.fillRect(0.0f, 0.0f, w, h * 0.16f);
        juce::Random rn(0x0F0D);
        for (int k = 0; k < 26; k++) {
            float x = rn.nextFloat() * w, y = rn.nextFloat() * h;
            q.setColour(Colour(0xffffffff).withAlpha(0.03f + 0.05f * rn.nextFloat()));
            q.fillEllipse(x, y, 0.5f + rn.nextFloat(), 0.5f + rn.nextFloat() * 0.6f);
        }
    }
    g.drawImage(glass, r);
    sn_art::glassScratch(g, { r.getX() + r.getWidth() * 0.08f, r.getBottom() - 5 }, { r.getX() + r.getWidth() * 0.31f, r.getY() + 8 }, 0.4f, 0x5A11u);
    /* a menu with more than one page: a small light for each at the right edge, the shown one bright */
    if (shell.menu != M_NONE) {
        const int n = (int)shell.pages().size();
        for (int i = 0; n > 1 && i < n; i++) {
            const float d = 5.0f, x = (float)getWidth() - 9.0f, y = (float)getHeight() * 0.5f + ((float)i - (float)(n - 1) * 0.5f) * 10.0f;
            const bool on = i == juce::jlimit(0, n - 1, shell.page);
            if (on) { g.setColour(Colour(0x40a8baff)); g.fillEllipse(x - d, y - d, d * 2, d * 2); }
            g.setColour(on ? Colour(0xffeef2ff) : Colour(0x508aa2ff)); g.fillEllipse(x - d * 0.5f, y - d * 0.5f, d, d);
        }
    }
}

void Vfd::mouseDown(const juce::MouseEvent &e)
{
    if (e.mods.isPopupMenu()) return;
    if (shell.menu != M_NONE) { shell.closeMenu(); return; }
    shell.choosePatch(this);
}
void Vfd::mouseWheelMove(const juce::MouseEvent &, const juce::MouseWheelDetails &w)
{
    if (w.deltaY == 0) return;
    if (shell.menu != M_NONE) shell.stepPage((-swtd::wheelSteps(this, w)));
    else shell.stepPatch((-swtd::wheelSteps(this, w)));
}

/* ------------------------------------------------------------------------------------ shell --- */
Shell::Shell(SnProcessor &p) : proc(p), palette(*this), panel(*this)
{
    addChildComponent(palette);
    addAndMakeVisible(panel);
    proc.uiLayout.store(0);   /* (one view only: the 4:3 one is gone) */
    panel.setLayout(false);
    palette.layout(panel.width(), panel.height());
    palette.setVisible(paletteOpen());
    panel.setVisible(!paletteOpen());
    zoom.setPanelSize(panel.width(), panel.height());
    refreshZoom();
    setSize(layoutW(), layoutH());
    zoom.resized();
    startTimerHz(30);
}

void Shell::refreshZoom() { zoom.setSections(swtd::HelpSettings::zoom() ? panel.zoomSections() : std::vector<szoom::Section>()); }

void Shell::setLayout(bool compact)
{
    zoom.zoomTo(-1);
    closeMenu();
    panel.setLayout(compact);
    palette.layout(panel.width(), panel.height());
    proc.uiLayout.store(compact ? 1 : 0);
    zoom.setPanelSize(panel.width(), panel.height());
    refreshZoom();
    setSize(layoutW(), layoutH());
    zoom.resized();
    if (onLayout) onLayout();
}

void Shell::setPalette(bool open)
{
    zoom.zoomTo(-1);
    proc.uiPalette.store(open ? 1 : 0);
    palette.setVisible(open);
    panel.setVisible(!open);
    setSize(layoutW(), layoutH());
    resized();
    zoom.resized();
    if (onLayout) onLayout();
}

void Shell::resized()
{
    panel.setBounds(panel.getBounds().withSize((int)panel.width(), (int)panel.height()));
    palette.setBounds(0, 0, (int)panel.width(), (int)panel.height());
    zoom.resized();
}
Shell::~Shell() { stopTimer(); }

int Shell::levelTarget() const
{
    if (oscSel < 3) return P_OSC(oscSel, OP_MIX + oscDst);
    if (oscSel < 5) return oscDst == DST_MIX ? P_RING(oscSel - 3, RP_MIX) : -1;
    return oscDst == DST_MIX ? P_NOISE(NP_MIX) : oscDst == DST_HARD ? P_NOISE(NP_HARD) : -1;
}
int Shell::modTarget() const
{
    if (oscSel < 3) return P_OSC(oscSel, OP_MOD + oscDst * NSRC + oscSrc);
    if (oscSel < 5) return oscDst == DST_MIX ? P_RING(oscSel - 3, RP_MOD + oscSrc) : -1;
    return oscDst == DST_MIX ? P_NOISE(NP_MOD_MIX + oscSrc) : oscDst == DST_HARD ? P_NOISE(NP_MOD_HARD + oscSrc) : -1;
}

void Shell::touched(int i)
{
    lastTouched = i; touchedAt = juce::Time::getMillisecondCounter();
    message.clear();
    if (menu != M_NONE) {
        /* (a knob of the panel: the display goes to it; a data knob keeps the menu) */
        bool inMenu = false;
        for (auto &pg : pages()) if (pg.first == i || pg.second == i) inMenu = true;
        if (!inMenu) closeMenu();
    }
}

juce::String Shell::context(int i) const
{
    static const char *const SRCN[NSRC] = { "LFO 1", "LFO 2", "ENV 2", "ENV 3", "wheel" };
    static const char *const DSTN[NDST] = { "mix", "pitch", "width", "sync", "hardness" };
    if (i >= P_OSC(0, 0) && i < P_RING(0, 0)) {
        int o = i / OP_COUNT, p = i % OP_COUNT;
        if (p >= OP_MOD && p < OP_MOD + NDST * NSRC) {
            int d = (p - OP_MOD) / NSRC, s = (p - OP_MOD) % NSRC;
            return juce::String("Osc ") + juce::String(o + 1) + "  " + DSTN[d] + " mod depth from " + SRCN[s];
        }
        return "Oscillator " + juce::String(o + 1);
    }
    if (i >= P_RING(0, 0) && i < P_NOISE(0)) return i < P_RING(1, 0) ? "Ring modulator 1*3" : "Ring modulator 2*3";
    if (i >= P_NOISE(0) && i < P_FILT(0)) return "Noise";
    if (i >= P_FILT(0) && i < P_ENV(0, 0)) return proc.value(P_FILT(FP_SPECIAL)) > 0.5f ? "Filter  (special)" : "Filter";
    if (i >= P_ENV(0, 0) && i < P_LFO(0, 0)) return (i - P_ENV(0, 0)) / EP_COUNT == 0 ? "Envelope 1  (amp)" : "Envelope " + juce::String((i - P_ENV(0, 0)) / EP_COUNT + 1);
    if (i >= P_LFO(0, 0) && i < P_MASTER) return "LFO " + juce::String((i - P_LFO(0, 0)) / LP_COUNT + 1);
    if (i >= P_ARP_ON && i <= P_ARP_VEL) return "Arpeggiator";
    if (i >= P_DIST && i <= P_PAN_DEPTH) return "Effects";
    return {};
}

void Shell::sayEditing(const juce::String &what)
{
    if (what.isNotEmpty()) { say("Editing", what); return; }
    int t = modTarget();
    say("Editing", t >= 0 ? context(t) : juce::String("Osc ") + juce::String(oscSel + 1) + " modulation");
}

void Shell::showHostMenu(int i)
{
    if (i < 0) return;
    swtd::MidiLearn::showMenuFor(*this, proc.param(i));   /* MIDI Learn / Forget MIDI, then the host's menu */
}

juce::String Shell::programNumber(int prog) const
{
    if (prog < SN_NPRESETS) return "A" + juce::String(prog).paddedLeft('0', 3);
    return "U" + juce::String(prog - SN_NPRESETS + 1).paddedLeft('0', 3);
}

void Shell::choosePatch(juce::Component *near)
{
    /* one list, as on TREEGONE: the factory's programs, then the player's own (by category), then MPE */
    juce::PopupMenu m;
    m.setLookAndFeel(&menuLook);
    int cur = proc.currentPatch();
    m.addSectionHeader("SUPERLOVA");
    for (int i = 0; i < SN_NPRESETS; i++)
        m.addItem(i + 1, programNumber(i) + "   " + SN_PRESETS[i].name, true, i == cur);
    m.addSectionHeader("YOUR PROGRAMS");
    swtd::presets::addGrouped(m, proc.userCategories, cur - SN_NPRESETS, [&](juce::PopupMenu &t, int i) {
        t.addItem(SN_NPRESETS + i + 1, programNumber(SN_NPRESETS + i) + "   " + proc.userPresets[(size_t)i].name, true, SN_NPRESETS + i == cur);
    });
    if (proc.userPresets.empty())
        m.addItem(-1, "(WRITE keeps the sound as a program of your own)", false, false);
    m.addSeparator();
    m.addItem(900001, "Open program folder");
    m.addItem(900002, "Import programs... (.slova, .zip, Supernova II .syx / .mid)");
    m.addSeparator();
    m.addItem(900000, "MPE (each note its own bend, pressure, slide)", true, proc.mpeOn.load());
    proc.mpeSlide.addTo(m, 900100, proc.mpeOn.load());
    juce::Component::SafePointer<Shell> self(this);
    m.showMenuAsync(juce::PopupMenu::Options().withTargetComponent(near).withMinimumWidth(280), [self](int r) {
        if (self == nullptr || r <= 0) return;
        if (r == 900000) { self->proc.mpeOn = !self->proc.mpeOn.load(); return; }
        if (self->proc.mpeSlide.handle(r, 900100)) return;
        if (r == 900001) { pfio::open(SnProcessor::presetFolder()); return; }
        if (r == 900002) {
            auto *pr = &self->proc;
            syximport::choose(*self, SnProcessor::presetFolder(), [pr] { pr->loadUserPresets(); });
            return;
        }
        self->proc.loadPatch(r - 1);
        self->closeMenu();
    });
}

void Shell::stepPatch(int d)
{
    int n = proc.numPatches();
    proc.loadPatch(((proc.currentPatch() + d) % n + n) % n);
    closeMenu();
    lastTouched = -1;
}

void Shell::keypad(int k)
{
    juce::uint32 now = juce::Time::getMillisecondCounter();
    if (k == -1) { stepPatch(-1); keypadEntry.clear(); return; }
    if (k == 10) { stepPatch(1); keypadEntry.clear(); return; }
    if (k == 11) {
        bank = bank ? 0 : 1;
        if (bank && proc.userPresets.empty()) { bank = 0; say(fit("Bank U: no programs written yet", ""), fit("", "WRITE stores one")); return; }
        say(fit(bank ? "Bank U  (your programs)" : "Bank A  (factory)", ""));
        return;
    }
    if (now - keypadAt > 2500) keypadEntry.clear();
    keypadEntry += juce::String(k);
    keypadAt = now;
    if (keypadEntry.length() >= 3) {
        int n = keypadEntry.getIntValue();
        int idx = bank ? SN_NPRESETS + n - 1 : n;
        keypadEntry.clear();
        if (idx >= (bank ? SN_NPRESETS : 0) && idx < (bank ? proc.numPatches() : SN_NPRESETS)) { proc.loadPatch(idx); closeMenu(); lastTouched = -1; }
        else say(fit("No such program", ""));
    }
}

void Shell::startWrite()
{
    if (!nameEntry) {
        nameEntry = std::make_unique<juce::TextEditor>();
        nameEntry->setFont(Fonts::get().text(44.0f));
        nameEntry->setColour(juce::TextEditor::backgroundColourId, Colour(0xf00a0b12));
        nameEntry->setColour(juce::TextEditor::outlineColourId, Colour(0xff3a3f55));
        nameEntry->setColour(juce::TextEditor::focusedOutlineColourId, Colour(0xff8aa2ff));
        nameEntry->setColour(juce::TextEditor::textColourId, Colour(0xffdfe6ff));
        nameEntry->setInputRestrictions(16);
        nameEntry->setTextToShowWhenEmpty("program name  (enter: write)", Colour(0xff6c7290));
        nameEntry->setJustification(juce::Justification::centredLeft);
        addChildComponent(*nameEntry);
        nameEntry->onReturnKey = [this] {
            auto name = nameEntry->getText();
            nameEntry->setVisible(false);
            int r = proc.savePreset(name);
            say(r >= 0 ? fit("Program written", "") : fit("Not written", ""), r >= 0 ? fit(name.trim(), "Prog " + programNumber(r)) : juce::String());
        };
        nameEntry->onEscapeKey = [this] { nameEntry->setVisible(false); };
        nameEntry->onFocusLost = [this] { nameEntry->setVisible(false); };
    }
    auto b = getLocalArea(&panel.vfd, panel.vfd.getLocalBounds());
    nameEntry->setBounds(juce::Rectangle<int>(b.getX(), b.getBottom() + 14, b.getWidth(), 76).constrainedWithin(getLocalBounds()));
    juce::String nm = proc.getProgramName(proc.currentPatch());
    nameEntry->setText(nm == "Init Prog" ? "" : nm, false);
    nameEntry->setVisible(true);
    nameEntry->toFront(true);
    nameEntry->grabKeyboardFocus();
    nameEntry->selectAll();
}

/* ------------------------------------------------------------------------------------ menus --- */
std::vector<std::pair<int, int>> Shell::pages() const
{
    using V = std::vector<std::pair<int, int>>;
    int o = oscSel < 3 ? oscSel : 0, l = lfoSel, e = envSel;
    switch (menu) {
    case M_ARP: return V{ { P_ARP_PATTERN, P_ARP_OCT }, { P_ARP_SYNC, P_ARP_VEL }, { P_ARP_SPEED, P_ARP_GATE }, { P_ARP_LATCH, P_ARP_KEYSYNC } };
    case M_OSC: return V{ { P_OSC(o, OP_MW_LFO), P_OSC(o, OP_AT_LFO) }, { P_OSC(o, OP_FORMANT), P_OSC(o, OP_SKEW) },
                          { P_OSC(o, OP_SYNC_KF), P_OSC(o, OP_BEND) } };
    case M_VOICE: return V{ { P_PORTA_TYPE, P_PORTA_MODE }, { P_POLY_MODE, P_OSC_MODE }, { P_GLIDE, P_PORTA }, { P_UNISON, P_UNI_VOICES },
                            { P_UNI_DETUNE, P_DRIFT }, { P_PHASE, P_POLYPHONY }, { P_RESPONSE, P_DRY } };
    case M_FILTER: return V{ { P_FILT(FP_FQ_MW_LFO2), P_FILT(FP_RES_MW_LFO2) }, { P_FILT(FP_FQ_AT_LFO2), P_FILT(FP_RES_AT_LFO2) },
                             { P_FILT(FP_FQ_AT), P_FILT(FP_RES_AT) }, { P_FILT(FP_CURVE), P_FILT(FP_BYPASS) },
                             { P_FILT(FP_SPTYPE), P_FILT(FP_WIDTH) }, { P_FILT(FP_TRACK), P_FILT(FP_QNORM) } };
    case M_SPECIAL: return V{ { P_FILT(FP_SPTYPE), P_FILT(FP_WIDTH) }, { P_FILT(FP_SPECIAL), -1 } };
    case M_LFO: return V{ { P_LFO(l, LP_SLEW), P_LFO(l, LP_ENV3SPD) }, { P_LFO(l, LP_MWSPD), P_LFO(l, LP_ATSPD) },
                          { P_LFO(l, LP_SYNC), P_LFO(l, LP_TRIG) }, { P_LFO(l, LP_FADE), P_LFO(l, LP_DTRIG) } };
    case M_ENV: {
        V v;
        if (e == 0) v.push_back({ P_ENV1_MW, P_ENV1_AT });
        v.push_back({ P_ENV(e, EP_LTRACK), P_ENV(e, EP_LNOTE) });
        v.push_back({ P_ENV(e, EP_REPEAT), P_ENV(e, EP_MULTI) });
        v.push_back({ P_ENV(e, EP_SRATE), P_ENV(e, EP_STIME) });
        if (e > 0) v.push_back({ P_ENV(e, EP_DELAY), P_ENV(e, EP_TRACK) });
        else v.push_back({ P_LEVEL, P_ENV(e, EP_TRACK) });
        return v;
    }
    case M_DIST: return V{ { P_DIST_OUT, P_DIST_COMP }, { P_DIST, -1 } };
    case M_REV: return V{ { P_REV_TYPE, P_REV_DECAY }, { P_REV_EARLY, P_REV_DAMP }, { P_REV_WHEEL, P_REV } };
    case M_CHO: return V{ { P_CHO_TYPE, P_CHO_SPEED }, { P_CHO_DEPTH, P_CHO_FB }, { P_CHO_DELAY, P_CHO_SHAPE },
                          { P_CHO_SPEED2, P_CHO_INERTIA }, { P_CHO_WIDTH, P_CHO_WHEEL } };
    case M_DLY: return V{ { P_DLY_TIME, P_DLY_SYNC }, { P_DLY_FB, P_DLY_RATIO }, { P_DLY_WIDTH, P_DLY_DAMP }, { P_DLY_WHEEL, P_DLY } };
    case M_PAN: return V{ { P_PAN_TYPE, P_PAN_SPEED }, { P_PAN_DEPTH, P_PAN } };
    case M_COMB: return V{ { P_COMB_FREQ, P_COMB }, { P_COMB_SPEED, P_COMB_DEPTH }, { P_COMB_SPREAD, -1 },
                           { P_COMB_FREQ_WH, P_COMB_BOOST_WH }, { P_EQ_BASS, P_EQ_TREBLE } };
    case M_TUNE: return V{ { P_TUNE, P_TRANSPOSE } };
    case M_VEL: return V{ { P_VEL_CURVE, P_ENV(0, EP_VEL) } };
    case M_OUTPUT: return V{ { P_LEVEL, P_VOLUME } };
    case M_MIDI: return V{ { V_WHEEL, V_ATOUCH }, { V_BEND, V_TEMPO } };
    case M_POLY: return V{ { P_POLYPHONY, P_VOICES }, { V_VOICES, -1 } };
    case M_RANGE: return V{ { P_OSC(0, OP_BEND), P_OSC(1, OP_BEND) }, { P_OSC(2, OP_BEND), P_TRANSPOSE } };
    case M_GLOBAL: return V{ { P_VOICES, P_VEL_CURVE }, { P_TUNE, P_TRANSPOSE }, { P_VOLUME, V_TEMPO } };
    default: return {};
    }
}

void Shell::openMenu(Menu m)
{
    message.clear();
    if (m == M_VOCODER) { closeMenu(); say(fit("Vocoder", ""), fit("needs an audio input: a later version", "")); return; }
    if (m == M_INPUT) { closeMenu(); say(fit("Inputs", ""), fit("audio in: a later version", "")); return; }
    if (m == M_OSC && oscSel >= 3) { closeMenu(); say(fit("Menu only available", ""), fit("for Osc 1, 2 or 3", "")); return; }
    if (menu == m && m != M_SPECIAL) {
        /* the same MENU again: its next page (as on the original); after the last one the menu closes */
        if (page + 1 < (int)pages().size()) page++; else closeMenu();
        return;
    }
    menu = m; page = 0;
}

void Shell::stepPage(int d)
{
    if (menu == M_NONE) return;
    int n = (int)pages().size();
    page = juce::jlimit(0, juce::jmax(0, n - 1), page + d);
}

void Shell::dataStep(int which, int d, bool fine)
{
    int p = -1;
    if (menu != M_NONE) {
        auto pg = pages();
        if (pg.empty()) return;
        auto &cur = pg[(size_t)juce::jlimit(0, (int)pg.size() - 1, page)];
        p = which == 0 ? cur.first : cur.second;
    } else if (which == 0) { stepPatch(d); return; }
    else p = lastTouched;
    if (p < 0 || p >= SN_NPARAM) return;
    auto k = sn_param_info(p)->kind;
    float v = proc.value(p);
    if (k == PK_CHOICE || k == PK_SWITCH) v += (float)d;
    else v += (float)d / 127.0f * (fine ? 1.0f : 1.0f);
    auto *par = proc.param(p);
    swtd::gestureBegin(par);
    proc.setValue(p, v);
    swtd::gestureEnd(par);
    if (menu == M_NONE) { lastTouched = p; touchedAt = juce::Time::getMillisecondCounter(); }
}

void Shell::timerCallback() { if (int p = watch.poll(proc); p >= 0 && p < SN_NPARAM) touched(p); if (palette.isVisible()) palette.tick(); else panel.tick(); }

/* ----------------------------------------------------------------------------------- editor --- */
SnEditor::SnEditor(SnProcessor &p) : AudioProcessorEditor(&p), proc(p), shell(p)
{
    addAndMakeVisible(shell);
    setResizable(true, true);
    shell.onLayout = [this] { fitLayout(); };
    fitLayout();
    help.withManual(kManual, juce::String::fromUTF8("SUPERLOVA"));
    addAndMakeVisible(help);
    help.withZoom();
    help.onChange = [this] { shell.refreshZoom(); };
    placeHelp();
    swtd::fitToScreen(*this);   /* never larger than the screen it opens on */
    tips.setFinder([this](juce::Component &c, juce::Point<int> pt) -> swtd::Found {
        juce::ignoreUnused(c, pt);
        swtd::Found f;
        if (auto *k = dynamic_cast<sn_ui::Control *>(&c)) { int i = k->index(); if (i >= 0 && i < (int)proc.getParameters().size()) f.param = proc.param(i); f.label = k->label; }
        return f;
    });
    if (welcome::pending("SUPERLOVA")) {
        welcome::Card::Info wi;
        wi.plugin = "SUPERLOVA";
        wi.title = "SUPERLOVA";
        wi.glow = juce::Colour(0xff2fe3ff);
        for (int i = 1; i < SN_NPRESETS && i <= 3; i++)
            { juce::String n(SN_PRESETS[i].name); wi.signature.add(n.startsWith("SIG ") ? n.substring(4) : n); }
        welcomeCard = std::make_unique<welcome::Card>(wi);
        welcomeCard->onClose = [sp = juce::Component::SafePointer<SnEditor>(this)] {
            if (sp != nullptr)
                sp->welcomeCard.reset();
        };
        addAndMakeVisible(*welcomeCard);
        welcomeCard->setBounds(getLocalBounds());
    }
}

/* the window's shape for the layout (the rack, or 4:3), at the scale kept for it */
void SnEditor::fitLayout()
{
    const bool compact = false;
    const float W = (float)shell.layoutW(), H = (float)shell.layoutH();
    const float kept = compact ? proc.uiScaleCompact.load() : proc.uiScale.load();
    const bool first = kept <= 0.0f;                   /* (never set: 70 % of the screen at most, a DAW puts its own frame round it) */
    float s = first ? 1.0f : juce::jlimit(0.3f, compact ? 1.0f : 1.2f, kept);
    /* (never bigger than the screen) */
    if (auto *d = juce::Desktop::getInstance().getDisplays().getPrimaryDisplay())
        s = juce::jmin(s, (float)d->userArea.getHeight() * (first ? 0.7f : 0.9f) / H, (float)d->userArea.getWidth() * (first ? 0.7f : 0.95f) / W);
    s = juce::jmax(0.25f, s);
    ready = false;
    getConstrainer()->setFixedAspectRatio((double)W / H);
    setResizeLimits((int)(W * 0.25f), (int)(H * 0.25f), (int)(W * (compact ? 1.0f : 1.2f)), (int)(H * (compact ? 1.0f : 1.2f)));
    ready = true;
    setSize((int)std::lround(W * s), (int)std::lround(H * s));
    resized();
}

SnEditor::~SnEditor() { SnProcessor::rememberUi(proc.uiScale.load(), proc.uiScaleCompact.load(), proc.uiLayout.load(), proc.uiPalette.load()); }

/* the "?": right beside the PHONE button (in 4:3 above it) */
void SnEditor::placeHelp()
{
    const float W = shell.panel.width(), H = shell.panel.height();
    /* (PHONE sits under the name at (2080 + 23, 826 + 130); FADERS, PHONE and the "?" are centred under it together) */
    help.placeBesidePhone({2103.0f - 17.0f, 956.0f - 17.0f, 34.0f, 34.0f}, W, H);
}

void SnEditor::resized()
{
    if (welcomeCard != nullptr)
        welcomeCard->setBounds(getLocalBounds());
    placeHelp();
    float s = (float)getWidth() / (float)shell.layoutW();
    shell.setTransform(juce::AffineTransform::scale(s));
    if (ready) (proc.uiLayout.load() == 1 ? proc.uiScaleCompact : proc.uiScale).store(s);
}
