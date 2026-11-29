/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 swtdr34mz (SUPERLOVA) */
/* SUPERLOVA's face: the Supernova II rack as it stands (drawn at 3000 x 1090 units, scaled to the window), in lime:
 * every section where it is - the program modes, the arpeggiator, the vocoder, the display with its PAGE buttons and
 * its two data knobs, the keypad, part edit; the oscillators with their modulation matrix, the filter with its own,
 * the LFOs, the envelopes, the effects. Under the rack a keyboard with its wheels.
 *
 * It works the Supernova's way: a button chooses what the knobs reach (OSC 1 / 2 / 3, 1*3, 2*3, NOISE; a matrix
 * destination and source; LFO 1 / 2; ENV 1 / 2 / 3); each section's MENU puts its pages in the display (PAGE up / down,
 * the upper and lower data knob for the two lines). A section's name: click it, it comes up to fill the window (click
 * outside it to go back).
 *
 * Every knob: drag (Shift: fine), double-click (its default), the wheel; right-click: the host's own menu for it
 * (MIDI learn, automation). */
#pragma once
#include "PluginProcessor.h"
#include <thread>
#include <atomic>
#include <functional>

juce::String snValueText(int i, float v);

namespace sn_ui {

struct Fonts {
    juce::Typeface::Ptr label, title, ui, mono;
    static Fonts &get();
    static void release();
    juce::Font print(float h) const;       /* the panel's lowercase print */
    juce::Font heading(float h) const;     /* the sections' names */
    juce::Font text(float h) const;        /* the popups */
};

void releasePanelImages();
struct UiResources { UiResources() = default; ~UiResources(); };

class Shell;

/* the menus, the display's pages */
enum Menu { M_NONE, M_ARP, M_VOCODER, M_INPUT, M_OSC, M_VOICE, M_FILTER, M_SPECIAL, M_LFO, M_ENV, M_DIST, M_REV, M_CHO, M_DLY,
            M_PAN, M_COMB, M_TUNE, M_VEL, M_OUTPUT, M_MIDI, M_POLY, M_RANGE, M_GLOBAL };
enum { V_WHEEL = -2, V_ATOUCH = -3, V_BEND = -4, V_TEMPO = -5, V_VOICES = -6 };    /* (read-only lines) */

/* a control: the parameter it moves is asked for when it is used (the buttons choose it) */
class Control : public juce::Component
{
public:
    Control(Shell &s, std::function<int()> target, juce::String label);
    int index() const { return target(); }
    float value() const;
    float norm() const;
    void setValue(float v);
    void setNorm(float f);
    void begin();
    void end();
    bool changed();
    void resetToDefault();
    juce::String label;
    std::function<int()> target;
protected:
    bool hostMenu(const juce::MouseEvent &e);
    bool menuClick = false;
    Shell &shell;
    float drawn = -100.0f;
    int drawnIndex = -2;
};

/* a black knob, its scale of dots printed round it (in the section's colour) */
class Knob : public Control
{
public:
    Knob(Shell &s, std::function<int()> t, juce::String label, float d);
    void paint(juce::Graphics &) override;
    void mouseDown(const juce::MouseEvent &) override;
    void mouseDrag(const juce::MouseEvent &) override;
    void mouseUp(const juce::MouseEvent &) override;
    void mouseDoubleClick(const juce::MouseEvent &) override;
    void mouseWheelMove(const juce::MouseEvent &, const juce::MouseWheelDetails &) override;
    bool hitTest(int x, int y) override { return getLocalBounds().getCentre().getDistanceFrom({ x, y }) < (int)(diameter * 0.5f) + 8; }
    float diameter;
    std::function<void()> onDead;            /* (no parameter here: what to say) */
private:
    float startV = 0;
    juce::uint32 seed;
};

/* a data knob: endless, it steps */
class DataKnob : public juce::Component
{
public:
    DataKnob(Shell &s, int which, float d) : shell(s), which(which), diameter(d) {}
    void paint(juce::Graphics &) override;
    void mouseDown(const juce::MouseEvent &) override;
    void mouseDrag(const juce::MouseEvent &) override;
    void mouseUp(const juce::MouseEvent &) override;
    void mouseWheelMove(const juce::MouseEvent &, const juce::MouseWheelDetails &) override;
    bool hitTest(int x, int y) override { return getLocalBounds().getCentre().getDistanceFrom({ x, y }) < (int)(diameter * 0.5f) + 8; }
    float angle = 0.4f;
private:
    Shell &shell;
    int which;
    float diameter, acc = 0, lastY = 0;
    void step(int d, bool fine);
};

/* a rubber button with the red lamp under it */
class Button : public juce::Component
{
public:
    explicit Button(juce::String name) : name(std::move(name)), seed((juce::uint32)this->name.hashCode()) {}
    std::function<void()> onPress;
    std::function<float()> lit;              /* 0..1 */
    std::function<int()> param;              /* for the host's menu on a right-click (-1: none) */
    std::function<void(Button &)> onRightClick;
    void paint(juce::Graphics &) override;
    void mouseDown(const juce::MouseEvent &) override;
    void mouseUp(const juce::MouseEvent &) override;
    bool hitTest(int x, int y) override { return getLocalBounds().getCentre().getDistanceFrom({ x, y }) < 24; }
    bool refresh();
    juce::String name;
    bool down = false;
    float shown = -1;
    juce::uint32 seed;
};

/* the VFD: two lines of forty characters */
class Vfd : public juce::Component
{
public:
    explicit Vfd(Shell &s) : shell(s) {}
    void paint(juce::Graphics &) override;
    void mouseDown(const juce::MouseEvent &) override;
    void mouseWheelMove(const juce::MouseEvent &, const juce::MouseWheelDetails &) override;
    bool refresh();
    static constexpr int COLS = 40;
private:
    Shell &shell;
    juce::String lines[2], shownLines[2];
    bool cursor = false;
};

/* the rack */
class PanelView : public juce::Component
{
public:
    explicit PanelView(Shell &s);
    ~PanelView() override;
    void paint(juce::Graphics &) override;
    void mouseDown(const juce::MouseEvent &) override;
    void renderFaceNow(float scale);
    void tick();
    Vfd vfd;
    std::vector<Control *> controls;
    std::vector<Button *> buttons;
    struct Section { juce::Rectangle<float> r, title; juce::String name; };
    std::vector<Section> sections;
    static constexpr float PH = 830.0f;      /* the rack's height */
private:
    Shell &shell;
    std::vector<std::unique_ptr<juce::Component>> owned;
    struct Text { juce::Point<float> at; juce::String s; float size; int just; juce::Colour c; bool bold; float kern; };
    std::vector<Text> texts;
    struct Frame { juce::Rectangle<float> r; int kind; };     /* 0: a section's outline, 1: a shaded sub-panel */
    std::vector<Frame> frames;
    struct Dots { juce::Point<float> c; float r; juce::Colour col; bool centre; };
    std::vector<Dots> dots;
    struct Line { juce::Line<float> l; float w; juce::Colour c; };
    std::vector<Line> lines;
    juce::Image face, tag;
    float faceScale = 0;
    std::thread upgrader;
    std::atomic<bool> abortUpgrade{ false };
    bool upgrading = false;
    Knob *knob(std::function<int()> t, const juce::String &label, float x, float y, float d, juce::Colour c, bool centreDot = false);
    Button *button(const juce::String &name, float x, float y, const juce::String &label, std::function<void()> press,
                   std::function<float()> lit, int labelPos = 0);
    void text(float x, float y, juce::String s, float size, juce::Colour c, int just = 1, bool bold = false, float kern = 0.02f)
    { texts.push_back({ { x, y }, std::move(s), size, just, c, bold, kern }); }
    void section(juce::Rectangle<float> r, const juce::String &name, float tx, float ty, juce::Colour c, float size = 30.0f, bool shaded = false);
    void build();
    void composeFace(float s);
    void startUpgrade(float s);
    void paintFace(juce::Graphics &);
};

/* the keyboard under the rack: the wheels, four octaves */
class Keyboard : public juce::Component
{
public:
    explicit Keyboard(Shell &s);
    void paint(juce::Graphics &) override;
    void mouseDown(const juce::MouseEvent &) override;
    void mouseDrag(const juce::MouseEvent &) override;
    void mouseUp(const juce::MouseEvent &) override;
    bool refresh();
    static constexpr int LO = 36, HI = 84;
private:
    Shell &shell;
    juce::Image body;
    float bodyScale = 0;
    int held = -1, dragging = 0;
    float wheelV = 0, bendV = 0, startY = 0, startV = 0;
    bool shownKeys[128] = {};
    float shownWheel = -1, shownBend = -9;
    int keyAt(juce::Point<float> p, float &vel) const;
    juce::Rectangle<float> keysArea() const;
    juce::Rectangle<float> wheelArea(int k) const;
};

/* the whole window */
class Shell : public juce::Component, private juce::Timer
{
public:
    explicit Shell(SnProcessor &p);
    ~Shell() override;
    SnProcessor &proc;
    static constexpr int W = 3000, H = 1090;

    /* what the buttons have chosen */
    int oscSel = 0;          /* 0..2 an oscillator, 3 1*3, 4 2*3, 5 noise */
    int oscDst = DST_MIX, oscSrc = SRC_LFO1, filtSrc = SRC_ENV2, lfoSel = 0, envSel = 0;
    bool copying = false;
    int levelTarget() const;
    int modTarget() const;

    /* the display */
    Menu menu = M_NONE;
    int page = 0;
    std::vector<std::pair<int, int>> pages() const;
    void openMenu(Menu m);
    void closeMenu() { menu = M_NONE; page = 0; }
    void stepPage(int d);
    void dataStep(int which, int d, bool fine);
    juce::String keypadEntry;
    juce::uint32 keypadAt = 0;
    void keypad(int k);       /* 0..9, -1: down, +1 (10): up, 11: bank */
    int bank = 0;
    int lastTouched = -1;
    juce::uint32 touchedAt = 0;
    juce::String message, message2;
    juce::uint32 messageAt = 0;
    void say(const juce::String &m, const juce::String &m2 = {}) { message = m; message2 = m2; messageAt = juce::Time::getMillisecondCounter(); }
    void touched(int index);
    juce::String context(int index) const;
    void showHostMenu(int param);
    void choosePatch(juce::Component *near);
    void stepPatch(int d);
    void startWrite();
    juce::String programNumber(int prog) const;

    /* a section filling the window */
    void zoomTo(juce::Rectangle<float> r, bool instant = false);
    void unzoom();
    bool zoomed() const { return zoomTarget > 0.5f; }
    juce::Rectangle<float> zoomRect;
    void mouseDown(const juce::MouseEvent &) override;
    void paintOverChildren(juce::Graphics &) override;

    PanelView panel;
    Keyboard keys;
    std::unique_ptr<juce::TextEditor> nameEntry;
private:
    float zoomT = 0, zoomTarget = 0;
    void applyZoom();
    void timerCallback() override;
};

} // namespace sn_ui

class SnEditor : public juce::AudioProcessorEditor
{
public:
    explicit SnEditor(SnProcessor &);
    ~SnEditor() override;
    void resized() override;
    void paint(juce::Graphics &g) override { g.fillAll(juce::Colour(0xff0b0b0c)); }
    sn_ui::Shell &getShell() { return shell; }
private:
    SnProcessor &proc;
    juce::SharedResourcePointer<sn_ui::UiResources> resources;
    sn_ui::Shell shell;
    bool ready = false;
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(SnEditor)
};
