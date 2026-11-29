/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 swtdr34mz (SUPERLOVA) */
/* The panel's workings without a DAW: the window's size kept (closed and opened again, with the project); the
 * buttons choose what the knobs reach; a menu's pages and the data knobs; COMPARE; COPY; a new program keeps the
 * instrument's settings.        sn_ui_test                                                                           */
#include "../../src/PluginEditor.h"
#include <cstdio>

static int fails = 0;
static void check(bool ok, const char *what) { std::printf("  [%s] %s\n", ok ? " ok " : "FAIL", what); if (!ok) fails++; }

int main()
{
    juce::ScopedJuceInitialiser_GUI gui;
    const int W = sn_ui::Shell::W, H = sn_ui::Shell::H;
    juce::MemoryBlock state;
    {
        SnProcessor proc;
        { SnEditor ed(proc); ed.setSize(W * 8 / 10, H * 8 / 10); }
        { SnEditor ed(proc); check(std::abs(ed.getWidth() - W * 8 / 10) <= 2, "opened again: the size it was left at (80 %)"); }
        { SnEditor ed(proc); ed.setSize(W / 2, H / 2); }
        proc.getStateInformation(state);
    }
    {
        SnProcessor proc;
        proc.setStateInformation(state.getData(), (int)state.getSize());
        SnEditor ed(proc);
        check(std::abs(ed.getWidth() - W / 2) <= 2, "a project loaded: its size (50 %)");
    }
    {
        SnProcessor proc;
        SnEditor ed(proc);
        auto &sh = ed.getShell();
        sh.oscSel = 1; sh.oscDst = DST_PITCH; sh.oscSrc = SRC_ENV3;
        check(sh.levelTarget() == P_OSC(1, OP_PITCH), "osc 2 + pitch: LEVEL is osc 2's pitch level");
        check(sh.modTarget() == P_OSC(1, OP_MOD + DST_PITCH * NSRC + SRC_ENV3), "osc 2 + pitch + env 3: MOD is that depth");
        sh.oscSel = 5; sh.oscDst = DST_WIDTH;
        check(sh.levelTarget() == -1, "noise + width: not available");
        sh.oscDst = DST_HARD;
        check(sh.levelTarget() == P_NOISE(NP_HARD), "noise + hardness: the noise's hardness");
        sh.openMenu(sn_ui::M_FILTER);
        check(sh.pages().size() >= 5, "the filter menu: its pages");
        sh.stepPage(3);
        float before = proc.value(P_FILT(FP_BYPASS));
        sh.dataStep(1, 1, false);
        check(proc.value(P_FILT(FP_BYPASS)) != before, "page 4, the lower data knob: oscs filt bypass");
        sh.closeMenu();
        float lv = proc.value(P_OSC(0, OP_MIX));
        proc.setValue(P_OSC(0, OP_MIX), 0.1f);
        check(proc.edited(), "an edit: the program is marked");
        proc.toggleCompare();
        check(std::abs(proc.value(P_OSC(0, OP_MIX)) - lv) < 0.01f, "COMPARE: the program as stored");
        proc.toggleCompare();
        check(std::abs(proc.value(P_OSC(0, OP_MIX)) - 0.1f) < 0.01f, "COMPARE again: the edit back");
        proc.setValue(P_OSC(0, OP_SYNC), 0.7f);
        proc.copyOsc(0, 2);
        check(std::abs(proc.value(P_OSC(2, OP_SYNC)) - 0.7f) < 0.01f, "COPY osc 1 to osc 3");
        proc.setValue(P_VOICES, 4);
        int before2 = proc.getCurrentProgram();
        sh.stepPatch(1);
        check(proc.getCurrentProgram() == before2 + 1, "the next program");
        check((int)proc.value(P_VOICES) == 4, "a new program keeps the polyphony");
        sh.keypad(0); sh.keypad(0); sh.keypad(5);
        check(proc.getCurrentProgram() == 5, "the keypad: 0 0 5 is program A005");
    }
    std::printf(fails ? "%d FAILED\n" : "all ok\n", fails);
    return fails ? 1 : 0;
}
