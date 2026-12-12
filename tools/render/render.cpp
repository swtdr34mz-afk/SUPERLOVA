/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 swtdr34mz (SUPERLOVA) */
/* The panel as a picture (for the README, the website, checking the look without a DAW):
 *   sn_render out.png [program] [scale] [layout: rack, 43, rack+faders, 43+faders (the fader page)] [zoom: a section's name]                                  */
#include "../../src/PluginEditor.h"
#include <iostream>

int main(int argc, char **argv)
{
    juce::ScopedJuceInitialiser_GUI gui;
    juce::String out = argc > 1 ? argv[1] : "panel.png";
    int preset = argc > 2 ? juce::String(argv[2]).getIntValue() : 1;
    float scale = argc > 3 ? juce::String(argv[3]).getFloatValue() : 1.0f;
    juce::String lay = argc > 4 ? juce::String(argv[4]) : juce::String("43");
    bool compact = lay.startsWith("43"), faders = lay.endsWith("+faders");
    juce::String zoom = argc > 5 ? juce::String(argv[5]) : juce::String();
    {
        SnProcessor proc;
        proc.setCurrentProgram(preset);
        proc.uiLayout.store(compact ? 1 : 0);
        proc.uiPalette.store(faders ? 1 : 0);
        SnEditor ed(proc);
        auto &shell = ed.getShell();
        shell.setTransform({});
        shell.panel.renderFaceNow(juce::jlimit(1.0f, 2.5f, std::ceil(scale * 2.0f) / 2.0f));
        if (zoom.isNotEmpty()) {
            auto secs = shell.panel.zoomSections();
            auto area = shell.panel.sectionArea(zoom);
            for (int i = 0; i < (int)secs.size(); i++)
                if (secs[(size_t)i].area == area) shell.zoom.zoomTo(i);   /* (not on screen: at once) */
        }
        if (out.contains("menu")) {   /* the program browser's rows, drawn by its look (a popup can't open headless) */
            auto &ml = shell.menuLook;
            juce::StringArray rows { "#SUPERLOVA" };
            for (int i = 0; i < SN_NPRESETS; i++) rows.add(shell.programNumber(i) + "   " + SN_PRESETS[i].name);
            rows.add("#YOUR PROGRAMS"); rows.add("!(WRITE keeps the sound as a program of your own)"); rows.add("-");
            rows.add("MPE (each note its own bend, pressure, slide)");
            const int W = 380, RH = 30; juce::Image im(juce::Image::ARGB, W, RH * rows.size() + 8, true);
            juce::Graphics g(im); ml.drawPopupMenuBackground(g, W, im.getHeight());
            int y = 4;
            for (int k = 0; k < rows.size(); k++, y += RH) {
                auto r = rows[k]; juce::Rectangle<int> a(0, y, W, RH);
                juce::Graphics::ScopedSaveState ss(g); g.setOrigin(a.getPosition());
                if (r.startsWith("#")) ml.drawPopupMenuSectionHeader(g, a.withPosition(0, 0), r.substring(1));
                else ml.drawPopupMenuItem(g, a.withPosition(0, 0), r == "-", !r.startsWith("!"), k == 2, k == 1, false,
                                          r.trimCharactersAtStart("!"), {}, nullptr, nullptr);
            }
            juce::File f = juce::File::getCurrentWorkingDirectory().getChildFile(out); f.deleteFile();
            juce::FileOutputStream os(f); juce::PNGImageFormat().writeImageToStream(im, os);
            std::cout << "wrote " << out << "\n"; return 0;
        }
        shell.panel.tick();
        shell.palette.tick();
        auto img = shell.createComponentSnapshot(shell.getLocalBounds(), true, scale);
        juce::File f = juce::File::getCurrentWorkingDirectory().getChildFile(out);
        f.deleteFile();
        juce::FileOutputStream os(f);
        juce::PNGImageFormat png;
        if (!png.writeImageToStream(img, os)) { std::cerr << "could not write " << out << "\n"; return 1; }
        std::cout << "wrote " << out << " (" << img.getWidth() << " x " << img.getHeight() << ")\n";
    }
    return 0;
}
