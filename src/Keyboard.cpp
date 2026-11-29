/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 swtdr34mz (SUPERLOVA) */
/* Under the rack, a keyboard to play it with: its black housing, the pitch wheel (springs back) and the mod wheel in
 * their wells, four octaves of keys (where a key is struck: how hard). Keys light as MIDI plays them too. */
#include "PluginEditor.h"
#include "Art.h"
#include <cmath>

using namespace sn_ui;
using juce::Colour;

namespace {
inline bool isBlack(int n) { int k = n % 12; return k == 1 || k == 3 || k == 6 || k == 8 || k == 10; }
int whiteIndex(int n) { int w = 0; for (int k = Keyboard::LO; k < n; k++) if (!isBlack(k)) w++; return w; }
int whites() { return whiteIndex(Keyboard::HI) + 1; }
} // namespace

Keyboard::Keyboard(Shell &s) : shell(s) {}

juce::Rectangle<float> Keyboard::keysArea() const { return { 300.0f, 34.0f, (float)getWidth() - 340.0f, (float)getHeight() - 52.0f }; }
juce::Rectangle<float> Keyboard::wheelArea(int k) const { return { 70.0f + (float)k * 100.0f, 52.0f, 62.0f, (float)getHeight() - 96.0f }; }

int Keyboard::keyAt(juce::Point<float> p, float &vel) const
{
    auto a = keysArea();
    if (!a.contains(p)) return -1;
    float ww = a.getWidth() / (float)whites();
    float bh = a.getHeight() * 0.62f;
    if (p.y < a.getY() + bh)
        for (int n = LO; n <= HI; n++) {
            if (!isBlack(n)) continue;
            float x = a.getX() + (float)whiteIndex(n) * ww - ww * 0.3f;
            if (p.x >= x && p.x < x + ww * 0.6f) { vel = juce::jlimit(0.2f, 1.0f, (p.y - a.getY()) / bh); return n; }
        }
    int w = (int)((p.x - a.getX()) / ww);
    for (int n = LO; n <= HI; n++)
        if (!isBlack(n) && whiteIndex(n) == w) { vel = juce::jlimit(0.2f, 1.0f, (p.y - a.getY()) / a.getHeight()); return n; }
    return -1;
}

void Keyboard::paint(juce::Graphics &g)
{
    auto b = getLocalBounds().toFloat();
    /* the housing: black, finely grained, the lamp along its front edge */
    float sc = juce::jlimit(1.0f, 2.5f, std::ceil(g.getInternalContext().getPhysicalPixelScaleFactor() * 2.0f) / 2.0f);
    if (!body.isValid() || bodyScale < sc - 0.01f) {
        auto L = sn_art::LAMP; L.ly -= PanelView::PH; L.vy -= PanelView::PH;
        body = sn_art::paint(getWidth(), getHeight(), sc, Colour(0xff1c1d20), 0xB0D7u, L, {}, {}, nullptr, 1.2f, 0.0f);
        bodyScale = sc;
    }
    g.fillAll(Colour(0xff060607));
    juce::Rectangle<float> housing(0, 14, b.getWidth(), b.getHeight() - 14);
    g.drawImage(body, housing.withY(14), juce::RectanglePlacement::stretchToFit);
    g.setColour(Colour(0x30ffffff)); g.drawLine(6, 15.5f, b.getWidth() - 6, 15.5f, 1.0f);
    /* the wheels' wells */
    for (int k = 0; k < 2; k++) {
        auto w = wheelArea(k);
        sn_art::recess(g, w.expanded(8), 6.0f, 5.0f);
        g.setColour(Colour(0xff050506)); g.fillRoundedRectangle(w.expanded(8), 6.0f);
        float v = k ? wheelV : bendV * 0.5f + 0.5f;
        /* the wheel: rubber, ribbed, its marker line where it stands */
        juce::ColourGradient rub(Colour(0xff2a2b2e), w.getX(), w.getY(), Colour(0xff0e0e10), w.getRight(), w.getY(), false);
        rub.addColour(0.45, Colour(0xff3c3d41));
        g.setGradientFill(rub); g.fillRoundedRectangle(w, 8.0f);
        for (int r = 0; r < 26; r++) {
            float ph = std::fmod((float)r / 26.0f + v * 0.35f, 1.0f);
            float y = w.getY() + 6 + ph * (w.getHeight() - 12);
            float lit = 1.0f - std::abs(ph - 0.35f) * 1.6f;
            g.setColour(Colour::greyLevel(0.05f + 0.25f * juce::jmax(0.0f, lit)).withAlpha(0.8f));
            g.drawLine(w.getX() + 4, y, w.getRight() - 4, y, 1.2f);
        }
        float my = w.getBottom() - 10 - v * (w.getHeight() - 20);
        g.setColour(Colour(0xffe8e6df)); g.fillRoundedRectangle(w.getX() + 6, my - 2.5f, w.getWidth() - 12, 5.0f, 2.0f);
        g.setColour(Colour(0xff8a8a8a));
        g.setFont(Fonts::get().print(15.0f));
        g.drawText(k ? "mod" : "pitch", juce::Rectangle<float>(w.getX() - 20, w.getBottom() + 10, w.getWidth() + 40, 20), juce::Justification::centred);
    }
    /* the keys */
    auto a = keysArea();
    float ww = a.getWidth() / (float)whites();
    g.setColour(Colour(0xff020203)); g.fillRect(a.expanded(4, 2).withTrimmedTop(-2));
    for (int n = LO; n <= HI; n++) {
        if (isBlack(n)) continue;
        bool down = shownKeys[n];
        juce::Rectangle<float> k(a.getX() + (float)whiteIndex(n) * ww + 1.0f, a.getY(), ww - 2.0f, a.getHeight() - (down ? 0.0f : 5.0f));
        juce::ColourGradient ivory(Colour(down ? 0xffd8d5cc : 0xfff4f1ea), k.getX(), k.getY(), Colour(down ? 0xffbcb8ae : 0xffdedad1), k.getX(), k.getBottom(), false);
        g.setGradientFill(ivory); g.fillRoundedRectangle(k, 3.0f);
        g.setColour(Colour(0x40000000)); g.drawRoundedRectangle(k, 3.0f, 0.8f);
        if (!down) { g.setColour(Colour(0x60000000)); g.fillRect(k.getX(), k.getBottom(), k.getWidth(), 5.0f); }
        if (down) { g.setColour(Colour(0x30ff3018)); g.fillRoundedRectangle(k, 3.0f); }
    }
    for (int n = LO; n <= HI; n++) {
        if (!isBlack(n)) continue;
        bool down = shownKeys[n];
        float x = a.getX() + (float)whiteIndex(n) * ww - ww * 0.3f;
        juce::Rectangle<float> k(x, a.getY(), ww * 0.6f, a.getHeight() * 0.62f);
        g.setColour(Colour(0x90000000)); g.fillRoundedRectangle(k.translated(2.0f, 3.0f), 2.5f);
        juce::ColourGradient eb(Colour(down ? 0xff26262a : 0xff3a3b3f), k.getX(), k.getY(), Colour(0xff080809), k.getX(), k.getBottom(), false);
        g.setGradientFill(eb); g.fillRoundedRectangle(k, 2.5f);
        g.setColour(Colour(0x40ffffff)); g.fillRect(k.getX() + 3, k.getY() + 2, k.getWidth() - 6, down ? 2.0f : 4.0f);
        if (down) { g.setColour(Colour(0x40ff3018)); g.fillRoundedRectangle(k, 2.5f); }
    }
    g.setColour(Colour(0x70000000)); g.fillRect(a.getX(), a.getY(), a.getWidth(), 6.0f);
}

void Keyboard::mouseDown(const juce::MouseEvent &e)
{
    for (int k = 0; k < 2; k++)
        if (wheelArea(k).expanded(8).contains(e.position)) {
            dragging = k + 1; startY = e.position.y; startV = k ? wheelV : bendV;
            return;
        }
    float vel = 0.8f;
    int n = keyAt(e.position, vel);
    if (n >= 0) { held = n; shell.proc.uiNote(n, vel); }
}
void Keyboard::mouseDrag(const juce::MouseEvent &e)
{
    if (dragging) {
        auto w = wheelArea(dragging - 1);
        float d = (startY - e.position.y) / (w.getHeight() - 20);
        if (dragging == 2) { wheelV = juce::jlimit(0.0f, 1.0f, startV + d); shell.proc.uiWheel(wheelV); }
        else { bendV = juce::jlimit(-1.0f, 1.0f, startV + d * 2.0f); shell.proc.uiBend(bendV); }
        repaint();
        return;
    }
    float vel = 0.8f;
    int n = keyAt(e.position, vel);
    if (n != held) {
        if (held >= 0) shell.proc.uiNote(held, 0);
        held = n;
        if (n >= 0) shell.proc.uiNote(n, vel);
    }
}
void Keyboard::mouseUp(const juce::MouseEvent &)
{
    if (dragging == 1) { bendV = 0; shell.proc.uiBend(0); repaint(); }
    dragging = 0;
    if (held >= 0) shell.proc.uiNote(held, 0);
    held = -1;
}

bool Keyboard::refresh()
{
    bool ch = false;
    for (int n = LO; n <= HI; n++) {
        bool d = shell.proc.keyDown[n].load();
        if (d != shownKeys[n]) { shownKeys[n] = d; ch = true; }
    }
    float w = shell.proc.wheelShown.load(), bn = shell.proc.bendShown.load();
    if (!dragging && (std::abs(w - wheelV) > 0.004f || std::abs(bn - bendV) > 0.004f)) { wheelV = w; bendV = bn; ch = true; }
    if (ch) repaint();
    return ch;
}
