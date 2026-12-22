/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 swtdr34mz (SUPERLOVA) */
/* Frames for a video, from a script: the real panel, its knobs turned, its display showing what is touched.
 *   sn_film script.txt > frames.rgb        (1920x1080 RGB, one after another)
 * The script, a line each; "frame" or "framep" or "framev" ends a frame:
 *   prog N                 a program (as chosen on the panel)
 *   set P V                a parameter to V (engine units), shown in the display as touched
 *   touch P                the display keeps showing P this frame
 *   sel osc|dst|env|lfo|filt K   what the panel's select buttons chose
 *   press NAME             a button held down this frame
 *   faders 0|1             the fader page or the panel
 *   say A|B                a message in the display
 *   frame X Y W            the camera: centre X Y (panel units), W wide (16:9)
 *   framep P Z DX DY       the camera on parameter P's knob/fader, the panel's width / Z, moved by DX DY
 *   frameb NAME Z DX DY    the camera on a button (spaces in its name as _)
 *   framev Z DX DY         the camera on the display                                                                     */
#include "../../src/PluginEditor.h"
#include <cstdio>
#include <fstream>
#include <iostream>
#include <sstream>

using namespace sn_ui;

static juce::Component *findParam(juce::Component &root, int p)
{
    for (auto *c : root.getChildren()) {
        if (!c->isVisible()) continue;
        if (auto *k = dynamic_cast<Control *>(c); k != nullptr && k->index() == p) return c;
        if (auto *f = findParam(*c, p)) return f;
    }
    return nullptr;
}

int main(int argc, char **argv)
{
    juce::ScopedJuceInitialiser_GUI gui;
    if (argc < 2) { std::cerr << "sn_film script.txt\n"; return 1; }
    std::ifstream in(argv[1]);
    const int OW = 1920, OH = 1080;
    std::vector<unsigned char> buf((size_t)OW * OH * 3);
    {
        SnProcessor proc;
        proc.uiLayout.store(1);
        proc.uiPalette.store(0);
        SnEditor ed(proc);
        auto &sh = ed.getShell();
        sh.setTransform({});
        sh.panel.renderFaceNow(2.5f);
        Button *held = nullptr;
        bool touchedNow = false;
        std::string line;
        int frames = 0;
        while (std::getline(in, line)) {
            std::istringstream ss(line);
            std::string cmd;
            ss >> cmd;
            if (cmd == "prog") { int n; ss >> n; proc.setCurrentProgram(n); sh.lastTouched = -1; }
            else if (cmd == "set") { int p; float v; ss >> p >> v; proc.setValue(p, v); sh.lastTouched = p; touchedNow = true; }
            else if (cmd == "touch") { int p; ss >> p; sh.lastTouched = p; touchedNow = true; }
            else if (cmd == "sel") {
                std::string w; int k; ss >> w >> k;
                if (w == "osc") sh.oscSel = k; else if (w == "dst") sh.oscDst = k; else if (w == "env") sh.envSel = k;
                else if (w == "lfo") sh.lfoSel = k; else if (w == "filt") sh.filtSrc = k;
            } else if (cmd == "press") {
                std::string nm; ss >> nm;
                for (auto &ch : nm) if (ch == '_') ch = ' ';
                for (auto *b : sh.panel.buttons) if (b->name == juce::String(nm)) { held = b; b->down = true; b->repaint(); }
            } else if (cmd == "faders") { int f; ss >> f; if ((f == 1) != sh.paletteOpen()) sh.setPalette(f == 1); }
            else if (cmd == "say") {
                std::string rest; std::getline(ss, rest);
                juce::String r(rest); r = r.trim();
                sh.say(r.upToFirstOccurrenceOf("|", false, false), r.fromFirstOccurrenceOf("|", false, false));
            } else if (cmd == "frame" || cmd == "framep" || cmd == "framev" || cmd == "frameb") {
                float cx = 0, cy = 0, w = 0;
                if (cmd == "frame") ss >> cx >> cy >> w;
                else {
                    float z, dx, dy;
                    juce::Component *c = nullptr;
                    if (cmd == "framep") { int p; ss >> p >> z >> dx >> dy; c = findParam(sh.paletteOpen() ? (juce::Component &)sh.palette : (juce::Component &)sh.panel, p); }
                    else if (cmd == "frameb") {
                        std::string nm; ss >> nm >> z >> dx >> dy;
                        for (auto &ch : nm) if (ch == '_') ch = ' ';
                        for (auto *b : sh.panel.buttons) if (b->name == juce::String(nm)) c = b;
                    }
                    else { ss >> z >> dx >> dy; c = &(sh.paletteOpen() ? sh.palette.vfd : sh.panel.vfd); }
                    auto r = c ? sh.getLocalArea(c, c->getLocalBounds()).toFloat() : sh.getLocalBounds().toFloat();
                    cx = r.getCentreX() + dx; cy = r.getCentreY() + dy; w = (float)sh.getWidth() / z;
                }
                float h = w * OH / OW;
                cx = juce::jlimit(w * 0.5f, (float)sh.getWidth() - w * 0.5f, cx);
                cy = juce::jlimit(h * 0.5f, (float)sh.getHeight() - h * 0.5f, cy);
                if (!touchedNow) sh.lastTouched = -1;
                sh.touchedAt = juce::Time::getMillisecondCounter();
                if (sh.paletteOpen()) sh.palette.tick(); else sh.panel.tick();
                auto area = juce::Rectangle<float>(cx - w * 0.5f, cy - h * 0.5f, w, h);
                float sc = (float)OW / w;
                auto img = sh.createComponentSnapshot(area.getSmallestIntegerContainer(), true, sc);
                if (img.getWidth() != OW || img.getHeight() != OH) img = img.rescaled(OW, OH, juce::Graphics::highResamplingQuality);
                juce::Image::BitmapData bd(img, juce::Image::BitmapData::readOnly);
                for (int y = 0; y < OH; y++)
                    for (int x = 0; x < OW; x++) {
                        auto px = bd.getPixelColour(x, y);
                        unsigned char *o = &buf[((size_t)y * OW + x) * 3];
                        o[0] = px.getRed(); o[1] = px.getGreen(); o[2] = px.getBlue();
                    }
                fwrite(buf.data(), 1, buf.size(), stdout);
                fflush(stdout);
                if (held) { held->down = false; held->repaint(); held = nullptr; }
                touchedNow = false;
                if (++frames % 100 == 0) std::cerr << frames << " frames\n";
            }
        }
    }
    return 0;
}
