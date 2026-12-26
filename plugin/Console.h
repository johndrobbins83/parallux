#pragma once

// The front panel (Stage F-1b): the approved wireframe 1 (design/wireframes/main.html), style A,
// in the palette and IBM Plex Sans chosen in Stage C. Drawn at 1120 x 700, the size the wireframe
// was approved at. The world on the screen is World.h (step 2); the mono hold, the guard's reading and
// the folded dialogue box in step 3; ADVANCED opens the drawer over the screen (step 4, Drawer.h).

#include "PluginProcessor.h"
#include "ParamInfo.h"
#include "Owned.h"
#include "World.h"
#include "UpdateCheck.h"
#include <map>

class Feedback;

namespace px::ui {

// The house font, IBM Plex Sans (SIL OFL 1.1), from the plugin's own data. Weights 500, 600, 700.
juce::Font plex (float size, int weight = 700, float spacing = 0.0f);

// Text centred on y, as the wireframe's printed() draws it; and moulded into the plastic, a dark line
// under the ink.
void text (juce::Graphics&, const juce::String&, float x, float y, float size, juce::Colour,
           juce::Justification = juce::Justification::centred, int weight = 700, float spacing = 0.0f);
void moulded (juce::Graphics&, const juce::String&, float x, float y, float size,
              juce::Justification = juce::Justification::centred);

// One of the files built into the plugin (plugin/resources), by its file name; null if absent.
const void* resource (const char* file, int& size);

// The black shell's colours (wireframe 1, "black"), the accent and the signal colours (palette).
namespace colour {
inline const juce::Colour body0 { 0xff3a3a3e }, body1 { 0xff2b2b2f }, body2 { 0xff1f1f22 }, edge { 0xff111113 };
// The text colours are switched by High Contrast (D-143), so they are not const; use them at paint time.
inline juce::Colour ink { 0xffdddbd3 }, inkSoft { 0xff8c8a84 };
inline const juce::Colour emboss { 0x99000000 };
inline const juce::Colour bezel0 { 0xff18181b }, bezel1 { 0xff101012 }, slot { 0xff0e0e10 };
inline const juce::Colour dial0 { 0xff5c5c62 }, dial1 { 0xff26262a }, pill0 { 0xff4a4a50 }, pill1 { 0xff222226 };
inline const juce::Colour button0 { 0xfff39a3c }, button1 { 0xffa84e0e };
inline const juce::Colour accent { 0xfff0862c }, warn { 0xffffb020 }, cancel { 0xffe8453a }, cancelTag { 0xffc8302a };
inline const juce::Colour lcd { 0xff8fa070 }, lcdInk { 0xff1e2a14 }, glass { 0xff1a1e14 };
inline const juce::Colour gold { 0xffffd27a }, paper { 0xffe8e8f0 };
inline juce::Colour mist { 0xff9ea2c4 };
// The drawer's and the box's text greys, by what they are for: a control's label, a faint note, a
// pale value, a muted caption, the box's soft line, the preset bar's tags, the bright small print.
inline juce::Colour label { 0xff9a9cb0 }, faint { 0xff55586a }, pale { 0xffc8cad8 }, muted { 0xff6a6c80 },
                    boxSoft { 0xffb8bcd8 }, tag { 0xff7e84b0 }, bright { 0xffe6e8f4 };
// How much a control that does nothing as things are set is dimmed (its alpha).
inline float dimmed = 0.35f;
// High Contrast (D-143): every text colour above lighter, dimmed controls less dim. Off, each is
// exactly as it was.
void useHighContrast (bool);
}

// The keys a slider answers to (Stage F-5a, D-142): the arrows move it 1% of its travel (with Shift
// 0.1%), Page Up and Page Down 10%, Home and End to its ends, Delete back to its default. True if
// the key was one of these.
bool stepByKeys (juce::Slider&, const juce::KeyPress&);
bool stepByKeys (juce::Slider&, const juce::KeyPress&, double low, double high);      // between these

// A dial on the panel: its name above, its value below, the ring of ticks lit to where it is.
class Dial final : public juce::Slider
{
public:
    Dial (ParalluxProcessor&, const px::param::Info&, juce::String label, bool big);
    void paint (juce::Graphics&) override;
    // Smaller still, for the drawer's crowded pages (wireframe 2's mini dials): 58 px high, the
    // ring centred 30 px down, the value at the foot; its name is printed by the page.
    void setCompact (bool);
    bool keyPressed (const juce::KeyPress& k) override;
    // For a control that adds to what a place does (the Below page, wireframe 3): the place's own
    // share, 0 to 1. Set, the dial shows the total, 0-100%, which is all the stage takes, with a white
    // dot at the place's own, and turns only as far as that is so: the whole ring is live (D-175).
    // What it sets is still what is added, so nothing saved changes.
    std::function<float()> own;
    void setOwn (std::function<float()>);
    juce::Range<double> live() const;       // of what is added, where turning it does something
    float ringAt() const;                   // where the pointer is, 0 to 1
    juce::String readout() const;           // the value under it
    double proportionOfLengthToValue (double) override;
    double valueToProportionOfLength (double) override;

    // A control the Axis moves (D-165, John's "Takes over"). Free, it shows where the Axis has it
    // (handed in by the drawer's tick) and the first touch takes it over from there, so nothing
    // jumps; owned, it shows as set, with a mark, and stays put whatever the Axis does. A
    // double-click gives it back to the Axis, at its default.
    void setHeard (const px::Params& free);
    bool follows() const noexcept { return entry != nullptr; }
    bool isOwned() const noexcept;
    double shownValue() const noexcept;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDoubleClick (const juce::MouseEvent&) override;
    void mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails&) override;
    void takeOver();

    // One dial for a band control of all three bands (D-182): it shows the mid band's, and by hand the
    // low and the high move with it, keeping how far apart they were. With words of its own.
    void setTogether (const px::param::Info& words, const px::param::Info& low, const px::param::Info& high);
    void valueChanged() override;
    void mouseDrag (const juce::MouseEvent&) override;
    void startedDragging() override;
    void stoppedDragging() override;

private:
    struct Mate { juce::RangedAudioParameter* q; const px::owned::Entry* entry; float heard; double off; };
    std::vector<Mate> mates;
    const px::param::Info* words = nullptr;
    bool byHand = false, held = false;
    void giveBack();                        // to the Axis, the others with it
    void describe();
    ParalluxProcessor& proc;
    const px::param::Info& info;
    const px::owned::Entry* entry = nullptr;
    float heard = 0.0f;
    bool heardSet = false, ownedShown = false;
    juce::String label;
    bool big, compact = false;
    juce::AudioProcessorValueTreeState::SliderAttachment attachment;
};

// A or B (D-126): a small Land/Rand button. A click brings the slot back; a double-click saves
// what is set now into it. The click waits out the double-click time first, so a double-click
// never brings back the old one before saving. Enter brings it back, Shift+Enter saves; a screen
// reader has the same two as its press and its menu.
class SlotBall final : public juce::Button, private juce::Timer
{
public:
    SlotBall (ParalluxProcessor&, const px::param::Info&, int slot);
    void paintButton (juce::Graphics&, bool over, bool down) override;
    void mouseUp (const juce::MouseEvent&) override;
    bool keyPressed (const juce::KeyPress&) override;
    std::unique_ptr<juce::AccessibilityHandler> createAccessibilityHandler() override;
    void save();
    void recall();
    std::function<void()> onChange;          // after either
    double savedAt = -1.0e9;                 // for the flash, ms

private:
    void clicked() override;
    void timerCallback() override;
    ParalluxProcessor& proc;
    const int slot;
    int clicks = 0;
};

// The Axis: one long slider, Heaven at the top, the Below Place at the bottom.
class AxisSlider final : public juce::Slider
{
public:
    explicit AxisSlider (ParalluxProcessor&);
    ~AxisSlider() override;
    void paint (juce::Graphics&) override;
    static constexpr int inset = 14;      // the track runs from here to the height less this
    // The slot it runs in, which never moves: drawn into the panel's backdrop, not each frame.
    static void paintSlot (juce::Graphics&, juce::Rectangle<float> bounds);
    // Takes the Axis's value, if it moved, on the panel's own tick (D-123). Automation sets the
    // parameter at every audio block; followed at once, the cap moved a hundred times a second and
    // the window drew sixty frames a second instead of thirty. On screen it follows at the panel's
    // rate; off screen (and so in the tests) it follows at once.
    void sync();
    bool keyPressed (const juce::KeyPress& k) override { return stepByKeys (*this, k); }

private:
    struct Look;
    std::unique_ptr<Look> look;
    juce::ParameterAttachment attachment;
    double pending = 0.0;
    bool setting = false;
    // The cap, drawn once at the scale it is shown at, lit and unlit, and copied each frame (it
    // moves every frame while the Axis is automated; drawn from shapes it cost more than the rest).
    juce::Image caps[2];
    float capScale = 0.0f;
};

// A button the panel draws itself; what it looks like is given when it is made.
class PanelButton final : public juce::Button
{
public:
    using Face = std::function<void (juce::Graphics&, juce::Rectangle<float>, bool over, bool down, bool on)>;
    PanelButton (const px::param::Info&, Face);
    void paintButton (juce::Graphics&, bool over, bool down) override;

private:
    Face face;
};

// The correlation LCD, read from the output's own measurements. Held, it is the mono check: what
// leaves is the mono fold until it is let go (step 3). A screen reader's press turns it on and off.
class CorrelationLcd final : public juce::Component
{
public:
    explicit CorrelationLcd (ParalluxProcessor&);
    ~CorrelationLcd() override;
    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;
    void refresh();                                   // from the panel's timer
    float shown() const noexcept { return corr; }
    bool playing() const noexcept { return isPlaying; }
    void hold (bool);
    bool isHeld() const noexcept { return held; }
    // Space or Enter turns the mono check on and off, as a screen reader's press does (D-142).
    bool keyPressed (const juce::KeyPress&) override;
    std::unique_ptr<juce::AccessibilityHandler> createAccessibilityHandler() override;

private:
    ParalluxProcessor& proc;
    float corr = 1.0f;
    float drawn = 1.0f;                             // as last drawn, and whether the needle was blinked off then
    bool blinked = false;
    bool blinkOff() const noexcept { return (ticks / 15) % 2 == 0; }
    bool isPlaying = false, held = false;
    unsigned lastBlocks = 0;
    int still = 0, ticks = 0;
};

// The guard light: amber while the correlation guard is pulling the width back, and by how much.
class GuardLight final : public juce::Component
{
public:
    explicit GuardLight (ParalluxProcessor&);
    void paint (juce::Graphics&) override;
    void refresh();
    // How much of the side the guard is taking away now, 0 to 100 (0: not holding).
    int holding() const noexcept { return pulled; }
    std::unique_ptr<juce::AccessibilityHandler> createAccessibilityHandler() override;

private:
    juce::String setting() const;
    ParalluxProcessor& proc;
    int pulled = 0, written = 0, ticks = 0, mode = -1;
};

// The speaker grille: lights up with the level going out.
class Grille final : public juce::Component
{
public:
    explicit Grille (ParalluxProcessor&);
    void paint (juce::Graphics&) override;
    void refresh();
    std::unique_ptr<juce::AccessibilityHandler> createAccessibilityHandler() override;
    float shown() const noexcept { return level; }

private:
    ParalluxProcessor& proc;
    float level = 0.0f;
    int ticks = 0;
    bool stale = false;
};

class Drawer;

// The welcome (Stage F-4, D-141): over the screen the first time the window opens, the Axis in three
// sentences and how to check width, closed with Got It.
class Welcome final : public juce::Component
{
public:
    Welcome();
    std::function<void()> onClose;
    // Its words, as drawn and as a screen reader reads them: the heading, then one line each.
    static juce::StringArray words();
    void paint (juce::Graphics&) override;
    void resized() override;
    std::unique_ptr<juce::AccessibilityHandler> createAccessibilityHandler() override;

private:
    juce::TextButton close;
};

class Console final : public juce::Component, private juce::Timer, private juce::FocusChangeListener
{
public:
    explicit Console (ParalluxProcessor&);
    ~Console() override;

    void paint (juce::Graphics&) override;
    void resized() override;
    void mouseMove (const juce::MouseEvent&) override;
    void mouseExit (const juce::MouseEvent&) override;

    // The drawer (step 4): ADVANCED opens it over the screen, and again or its X closes it.
    void openDrawer (bool);
    bool drawerOpen() const noexcept;
    Drawer& advancedDrawer() noexcept { return *drawer; }

    // The welcome (D-141): opened by itself the first time, or from the presets menu; Got It closes
    // it for good. Null while it is closed.
    void showWelcome (bool);
    // The beta's feedback form over the screen (Stage G, D-158). Closed, it is only hidden, so what
    // was typed is kept until the window closes (D-173). feedbackPanel() is null while it is closed.
    void showFeedback (bool);

    // The keyboard (D-142). Tab shows a ring around what has the keyboard, until the mouse is used;
    // Escape closes the welcome, or else the drawer, and says whether it closed anything.
    void keyboardUsed();
    bool escape();
    void showFocus (juce::Component*);
    juce::Rectangle<int> focusRing() const;
    void mouseDown (const juce::MouseEvent&) override;
    void paintOverChildren (juce::Graphics&) override;
    Welcome* welcomePanel() noexcept { return welcome.get(); }
    ::Feedback* feedbackPanel() noexcept { return feedbackOpen() ? feedback.get() : nullptr; }
    bool feedbackOpen() const noexcept;

    // The dialogue box, open (86 px) or folded to one line, which gives the world 64 px more.
    juce::Rectangle<int> box() const;
    juce::Rectangle<int> whereArea() const;
    int litMarks() const;
    void fold (bool folded);

    // What the dialogue box says now: the heading and the line under it.
    std::pair<juce::String, juce::String> dialogue() const;
    // A mono input while the host is sending, in a mode that cannot widen it (D-45, D-122): the box
    // says to use Ultra.
    bool monoHint() const;
    // What the timer does each frame while the window shows (a test can call it).
    void tick();
    // Where the Axis has taken the sound, as the screen and the box name it.
    juce::String zone() const;
    World& screen() noexcept { return world; }
    // The button under the wordmark, there only while a newer version is out (D-181).
    juce::Button& updateButton() noexcept { return update; }
    void showUpdate();

    static constexpr int width = 1240, height = 820;

private:
    void timerCallback() override;
    void step (const px::param::Info&, float by);
    // Far and near (D-106): the three bands' Distance knobs together, each kept in 0-100%.
    void stepDistance (float by);
    float distance() const;                           // what the LCD shows as D: the mid band's
    void choosePreset (int);
    void showPresets();
    void askPresetName();          // the Save dialog (D-124)
    float value (const px::param::Info&) const;
    bool dpadRecent() const;                          // the D-pad pressed in the last second and a half
    juce::String where() const;                       // "AXIS +40"
    bool readoutShown() const;                        // the D-pad pointed at or pressed

    // The shell and the bezel, which never move, drawn once into an image at the display's own
    // scale and copied after that (step 5b, D-123): every small repaint used to draw them again.
    juce::Image backdrop;
    float backdropScale = 0.0f;
    int backdropRows = 0;
    bool backdropContrast = false, backdropReadable = false;
    void paintShell (juce::Graphics&);
    void paintBezel (juce::Graphics&);
    void paintBox (juce::Graphics&);
    // "AXIS +23", right-aligned at x: laid out once for each position and size and kept here, as
    // JUCE keeps only 128 laid-out lines for the whole window and a sweep passes 201 (D-156).
    void whereText (juce::Graphics&, float x, float y, float size);
    std::map<std::pair<int, int>, juce::GlyphArrangement> whereGlyphs;
    bool whereReadable = false;
    void paintAxisMarks (juce::Graphics&);
    void paintAxisScale (juce::Graphics&);
    void paintDpad (juce::Graphics&);
    void paintLabels (juce::Graphics&);
    void paintSlotLabels (juce::Graphics&);

    ParalluxProcessor& proc;
    Dial shimtex, grains, air, in, mix, out;
    AxisSlider axis;
    PanelButton wider, narrower, farther, nearer, land, rand, advanced, below, keep, prev, next, presets, tipsButton, update;
    juce::SharedResourcePointer<UpdateCheck> updates;
    SlotBall slotA, slotB;
    std::unique_ptr<juce::ButtonParameterAttachment> belowAttachment, keepAttachment;
    World world;
    CorrelationLcd corr;
    GuardLight guardLight;
    Grille grille;
    std::unique_ptr<Drawer> drawer;
    std::unique_ptr<Welcome> welcome;
    std::unique_ptr<::Feedback> feedback;
    juce::Rectangle<int> ringArea;
    bool keyboardShown = false;
    void globalFocusChanged (juce::Component*) override;
    std::unique_ptr<juce::Drawable> wordmark;
    juce::Component* pointedAt = nullptr;
    juce::Random random;
    double dpadAt = -1.0e9;                           // when the D-pad was last pressed, ms
    char dpadDir = 0;                                 // and which way: l r u d
    int ticks = 0;
    struct Seen { float axis = 0, width = 0, depth = 0, mode = 0, keep = 0, guard = 0; int slots = 0, program = 0, holding = 0; bool mono = false, dpad = false, cancels = false, monoIn = false, readout = false; int lit = 0; } seen;
    std::pair<juce::String, juce::String> seenWords;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (Console)
};

} // namespace px::ui
