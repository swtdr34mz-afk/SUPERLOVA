/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 swtdr34mz (SUPERLOVA) */
/* SUPERLOVA's face: the Supernova II rack as it stands (3000 x 830 units, scaled to the window), in lime:
 * every section where it is - the program modes, the arpeggiator, the vocoder, the display with its PAGE buttons and
 * its two data knobs, the keypad, part edit; the oscillators with their modulation matrix, the filter with its own,
 * the LFOs, the envelopes, the effects. It opens in 4:3 (1964 x 1295: the LFOs, envelopes, effects and keypad as a
 * third row); the 4:3 button (part edit) changes to the long rack and back. FADERS folds out the palette under it: every
 * important parameter on a fader, LED list or small window, without menus (as on JD-NEIN and SCHULTZ).
 *
 * It works the Supernova's way: a button chooses what the knobs reach (OSC 1 / 2 / 3, 1*3, 2*3, NOISE; a matrix
 * destination and source; LFO 1 / 2; ENV 1 / 2 / 3); each section's MENU puts its pages in the display (PAGE up / down,
 * the upper and lower data knob for the two lines). A section's name: click it (a magnifier shows under the mouse), it
 * comes up as large as the window allows, sharp; the X, ESC, a click beside it or on its name again: back.
 *
 * Every knob: drag (Shift: fine), double-click (its default), the wheel; right-click: the host's own menu for it
 * (MIDI learn, automation). */
#pragma once
#include "TipsText.h"
#include "ManualText.h"
#include "PluginProcessor.h"
#include "SectionZoom.h"
#include "SwtdWelcome.h"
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

/* the menus (the program browser, the palette's choices): TREEGONE's dark browser - a large, heavy print in high
 * contrast, the row under the mouse in the panel's lime (users found the plain menu's letters hard to read) */
struct MenuLook : juce::LookAndFeel_V4 {
    MenuLook();
    juce::Font getPopupMenuFont() override;
    void drawPopupMenuBackground(juce::Graphics &, int w, int h) override;
};

/* a big picture brought to the window's size once: a repaint then only copies its spot, instead of scaling it every time (while
 * the window is dragged the last one is stretched) */
struct Fitted {
    juce::Image of(const juce::Image &src, float density, float w, float h, std::function<void()> again)
    {
        if (src.getPixelData().get() != from) { fit = {}; from = src.getPixelData().get(); }
        const int W = juce::jmax(1, (int)std::lround(w * density)), H = juce::jmax(1, (int)std::lround(h * density));
        if (settle.due(fit.isNull(), (float)fit.getWidth(), (float)W, std::move(again))) {
            fit = swtd::picture(src.getFormat(), W, H, true);
            juce::Graphics g(fit);
            g.drawImage(src, juce::Rectangle<float>(0, 0, (float)W, (float)H));
        }
        return fit;
    }
private:
    juce::Image fit;
    const void *from = nullptr;
    swtd::Settle settle;
};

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
    float shown = -100;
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
    static constexpr int COLS = 24;          /* (the Supernova's: big, round characters, not 40 squeezed ones) */
private:
    Shell &shell;
    juce::String lines[2], shownLines[2];
    bool cursor = false;
    juce::Image glass; float glassKey = 0;      /* (the glass and the lamp in it: made once per size) */
};

/* the rack: every part placed twice - where it stands on the rack, where it stands in 4:3 */
class PanelView : public juce::Component
{
public:
    explicit PanelView(Shell &s);
    ~PanelView() override;
    void paint(juce::Graphics &) override;
    void paintOverChildren(juce::Graphics &) override;   /* (POWER off: the panel dark) */
    void renderFaceNow(float scale);
    void setLayout(bool compact);
    bool isCompact() const { return compact; }
    float width() const { return compact ? WC : W; }
    float height() const { return compact ? HC : H; }
    std::vector<szoom::Section> zoomSections() const;
    juce::Rectangle<float> sectionArea(const juce::String &name) const;
    void tick();
    Vfd vfd;
    std::vector<Control *> controls;
    std::vector<Button *> buttons;
    szoom::Sharp sharp;                      /* (the section zoom: the shown section drawn sharp) */
    static constexpr float W = 2552.0f, H = 1080.0f, WC = 2096.0f, HC = 1428.0f;
    void sticker(juce::Graphics &g, juce::Point<float> c);   /* (the fader page wears it too) */
private:
    Shell &shell;
    bool compact = false;
    juce::Point<float> off;                  /* (while building: what 4:3 moves the part being placed by) */
    template <class T> struct Two { T n, c; const T &at(bool k) const { return k ? c : n; } };
    std::vector<std::unique_ptr<juce::Component>> owned;
    struct Placed { juce::Component *c; Two<juce::Rectangle<int>> r; };
    std::vector<Placed> placed;
    struct Text { Two<juce::Point<float>> at; juce::String s; float size; int just; juce::Colour c; bool bold; float kern; };
    std::vector<Text> texts;
    struct Frame { Two<juce::Rectangle<float>> r; int kind; float tw = 0; };   /* (4: a plate, tw its title's width) */     /* 0: a section's outline, 1: a shaded sub-panel, 2: the VFD's window, 3: the outer frame */
    std::vector<Frame> frames;
    struct Dots { Two<juce::Point<float>> c; float r; juce::Colour col; bool centre; };
    std::vector<Dots> dots;
    struct Line { Two<juce::Line<float>> l; float w; juce::Colour c; };
    std::vector<Line> lines;
    struct Section { Two<juce::Rectangle<float>> r, title; juce::String name; };
    std::vector<Section> sections;
    Two<juce::Point<float>> plaque, arrows, logo;
    juce::Image face, tag;
    Fitted fitted;                           /* the face at the window's size */
    float faceScale = 0;
    bool faceCompact = false;
    std::thread upgrader;
    std::atomic<bool> abortUpgrade{ false };
    /* (the thread leaves its picture here; the panel's tick takes it - no message posted that could outlive the plugin) */
    std::atomic<juce::Image *> upgraded{ nullptr };
    float upgradedScale = 0;
    bool upgradedCompact = false;
    void takeUpgrade();
    bool upgrading = false;
    juce::Point<float> c2(float x, float y) const { return { x + off.x, y + off.y }; }
    void place(juce::Component *c, juce::Rectangle<int> r);
    Knob *knob(std::function<int()> t, const juce::String &label, float x, float y, float d, juce::Colour c, bool centreDot = false);
    Button *button(const juce::String &name, float x, float y, const juce::String &label, std::function<void()> press,
                   std::function<float()> lit, int labelPos = 0, juce::Point<float> at43 = { -1, -1 });
    void text(float x, float y, juce::String s, float size, juce::Colour c, int just = 1, bool bold = false, float kern = 0.02f)
    { texts.push_back({ { { x, y }, c2(x, y) }, std::move(s), size, just, c, bold, kern }); }
    void plate(juce::Rectangle<float> r, const juce::String &name, juce::Colour c);
    void section(juce::Rectangle<float> r, const juce::String &name, float tx, float ty, juce::Colour c, float size = 30.0f,
                 bool shaded = false, juce::Rectangle<float> rc = {});
    void build();
    void composeFace(float s);
    void startUpgrade(float s);
    void paintFace(juce::Graphics &, const juce::Image &coat, juce::Rectangle<float> coatArea);
};

/* ---------------------------------------------------------------- the fader palette (as on JD-NEIN and SCHULTZ) --- */
/* under the rack, folded out with the FADERS button: every important parameter at once, no menus, no select buttons -
   faders for values, LEDs for a few choices, small windows for long lists; it flows to the window's width */
class PFader : public Control
{
public:
    PFader(Shell &s, std::function<int()> t, juce::String l) : Control(s, std::move(t), std::move(l)) {}
    void paint(juce::Graphics &) override;
    void mouseDown(const juce::MouseEvent &) override;
    void mouseDrag(const juce::MouseEvent &) override;
    void mouseUp(const juce::MouseEvent &) override;
    void mouseDoubleClick(const juce::MouseEvent &) override;
    void mouseWheelMove(const juce::MouseEvent &, const juce::MouseWheelDetails &) override;
    juce::Rectangle<float> track() const { return { (float)getWidth() * 0.5f - 3.0f, 28.0f, 6.0f, (float)getHeight() - 56.0f }; }
    bool bare = false;                       /* (its cap lost long ago: the bare metal stem) */
private:
    float startV = 0;
};

class PLeds : public Control
{
public:
    PLeds(Shell &s, int p, juce::String l, juce::StringArray n) : Control(s, [p] { return p; }, std::move(l)), names(std::move(n)) {}
    void paint(juce::Graphics &) override;
    void mouseDown(const juce::MouseEvent &) override;
    juce::StringArray names;
    static constexpr float ROW = 21.0f, PAD = 8.0f;   /* (PAD: room round the lights for their glow) */
};

class PSelect : public Control
{
public:
    PSelect(Shell &s, std::function<int()> t, juce::String l, std::function<juce::String(float)> txt = {})
        : Control(s, std::move(t), std::move(l)), textOf(std::move(txt)) {}
    void paint(juce::Graphics &) override;
    void mouseDown(const juce::MouseEvent &) override;
    void mouseWheelMove(const juce::MouseEvent &, const juce::MouseWheelDetails &) override;
    std::function<juce::String(float)> textOf;
    std::function<void(int)> onPick;         /* (a list that is no parameter: the matrix's choices) */
    std::function<int()> current;
    juce::StringArray items;
};

class Palette : public juce::Component
{
public:
    explicit Palette(Shell &s);
    void layout(float width, float height);  /* builds it for the panel's size: it takes the panel's place */
    void paint(juce::Graphics &) override;
    void paintOverChildren(juce::Graphics &) override;   /* (the photograph over it all) */
    void tick();
    float height() const { return h; }
    Vfd vfd;                                 /* (the same display as the panel's) */
    Button back, shape;                      /* PANEL: the rack again; 4:3 */
private:
    Shell &shell;
    float w = 0, h = 0;
    juce::Rectangle<float> head;
    std::vector<std::unique_ptr<Control>> ctrls;
    struct Band { juce::Rectangle<float> r; juce::String title; juce::Colour c; };
    std::vector<Band> bands;
    struct Label { juce::Point<float> at; juce::String s; juce::Colour c = {}; float room = 0; };   /* (c set: a caption in the section's colour) */
    std::vector<Label> labels;
    std::vector<juce::Rectangle<float>> slots;
    std::vector<juce::Colour> slotColour;
    juce::Image bg;
    float bgScale = 0;
    Fitted fitted;
};

/* the whole window */
class Shell : public juce::Component, private juce::Timer
{
public:
    void refreshZoom();   /* Section zoom on / off (the ?): the sections' tabs shown or not */
    explicit Shell(SnProcessor &p);
    ~Shell() override;
    SnProcessor &proc;
    MenuLook menuLook;
    int layoutW() const { return (int)panel.width(); }
    int layoutH() const { return (int)panel.height(); }   /* (the palette takes the panel's place, at its size) */
    void setLayout(bool compact);
    bool paletteOpen() const { return proc.uiPalette.load() == 1; }
    void setPalette(bool open);
    std::function<void()> onLayout;          /* (the editor: its window's shape) */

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
    swtd::ParamWatch watch;  /* (controller and automation moves show in the display too) */
    juce::String context(int index) const;
    /* a select button pressed (mod destination / source): the display says what the knobs now edit - these buttons
       choose, they don't switch anything on or off */
    void sayEditing(const juce::String &what = {});
    void showHostMenu(int param);
    void choosePatch(juce::Component *near);
    void stepPatch(int d);
    void startWrite();
    juce::String programNumber(int prog) const;

    void resized() override;

    Palette palette;                         /* (made before the panel: under it when a section is zoomed) */
    PanelView panel;
    szoom::Driver zoom{ *this, panel, PanelView::W, PanelView::H, juce::Colour(0xffc3e236), juce::Colour(0xff151b07), &panel.sharp };
    std::unique_ptr<juce::TextEditor> nameEntry;
private:
    void timerCallback() override;
};

} // namespace sn_ui

class SnEditor : public juce::AudioProcessorEditor
{
public:
    explicit SnEditor(SnProcessor &);
    ~SnEditor() override;
    void placeHelp();
    void resized() override;
    void paint(juce::Graphics &g) override { g.fillAll(juce::Colour(0xff0b0b0c)); }
    sn_ui::Shell &getShell() { return shell; }
    void fitLayout();
private:
    SnProcessor &proc;
    juce::SharedResourcePointer<sn_ui::UiResources> resources;
    sn_ui::Shell shell;
    bool ready = false;
    /* tooltips (the control under the mouse: its name and the manual's line) and the ? button (SwtdHelp.h) */
    swtd::Tips tips { this, "superlova", kTips };
    swtd::ValueEntry values { this, tips };     /* Cmd/Ctrl-click a control: type its value */
    swtd::HelpButton help { "superlova" };
    std::unique_ptr<welcome::Card> welcomeCard;   /* the first start of a new player (SwtdWelcome.h) */
    swtd::SoftWindow softWindow{*this};          /* Windows: drawn in software (SwtdPicture.h) */
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(SnEditor)
};
