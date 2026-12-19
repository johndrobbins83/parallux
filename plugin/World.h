#pragma once

// The world on the front panel's screen (Stage F-1 step 2): the 8-bit column from design/zones,
// scrolled by the Axis, with the figure, the NPCs, the celestial fire, the hole, the splash and the
// depths, as wireframe 1 (design/wireframes/main.html, world()) draws them. Everything is drawn at
// the art's own size, 160 x 104, into one small image, which is then shown four times as big with
// no smoothing: the pixels stay hard and the work per frame is tiny.

#include "PluginProcessor.h"

namespace px::ui {

class World final : public juce::Component, private juce::Timer
{
public:
    explicit World (ParalluxProcessor&);

    void paint (juce::Graphics&) override;
    std::unique_ptr<juce::AccessibilityHandler> createAccessibilityHandler() override;

    static constexpr int artWidth = 160, artHeight = 104;
    static constexpr float scale = 4.5f;      // 720 px wide; every other art pixel one wider (D-126)

    // Which of the column's six tiles the window's centre is in at an Axis value, the same
    // reckoning the picture uses: 0 Heaven, 1 Space, 2 Sky, 3 Land, 4 Underground or Underwater,
    // 5 Hell or Deep Sea. At exactly 0 it is Land.
    static int zoneAt (float axis, int rows = artHeight);
    static juce::String zoneName (float axis, bool water, int rows = artHeight);
    // How far down the column the window's top is, in art pixels, at an Axis value, for a window
    // this many art pixels tall (104, or 120 with the dialogue box folded).
    static float scrollAt (float axis, int rows = artHeight);
    void setRows (int);
    int rows() const noexcept { return frame.getHeight(); }

    // One frame forward, as the timer does it; the tests call it to move time on.
    void advance();
    float shownAxis() const noexcept { return axis; }
    bool shownWater() const noexcept { return water; }
    juce::String shownZone() const { return zoneName (axis, water, rows()); }
    // For the tests (D-151): the figure's form as last drawn ("land", "underground", "hell" ...), whether
    // he has broken through the crust over Hell, and whether he is in the middle of changing form.
    juce::String shownForm() const { return form; }
    bool brokenThrough() const noexcept { return broken; }
    bool holeShown() const noexcept { return holeOpen; }
    // Land's studio (D-178): whether he is through its ceiling or its floor, and how far he has rotted,
    // 0 the man to 1 the bones.
    bool throughCeiling() const noexcept { return ceiling.open; }
    bool throughFloor() const noexcept { return ground.open; }
    float rottenness() const noexcept { return float (rotStep) / float (kRotSteps); }
    bool changing() const noexcept { return changeAt > -999 && t - changeAt < kChangeSteps; }

    // The crust over Hell: the join of the fifth and sixth tiles. He stands on it from about -45,
    // breaks it at -70 where Hell comes into the sound (D-99); above -68 he is back on it, mended.
    static constexpr float kBreakAt = -70.0f, kMendAt = -68.0f;
    // The studio's ceiling and floor: where each breaks, and where it mends on the way back (D-178).
    static constexpr float kUpAt = 12.0f, kUpMend = 10.0f, kDownAt = -4.0f, kDownMend = -2.0f;
    // All bones from here down.
    static constexpr float kRottenAt = -45.0f;
    static constexpr int kChangeSteps = 24;     // a change of form, in the wireframe's 60 Hz steps

private:
    struct Mover { float x, y, v, p; };
    // Something falling: the crust's pieces glow (hot) or are rock; anything else has its own colour. It
    // is gone below end, or when its steps run out.
    struct Bit { float x, y, vx, vy; bool hot; int size; juce::uint32 colour; float end; float pull; int steps; };
    struct Breach { bool open = false; int at = -99999, mended = -99999; };
    struct Eye { int x, y; juce::Colour under; };
    void timerCallback() override;
    void update (bool show);
    void render();
    void figure (juce::Graphics&, const juce::String& key, int x, int y, bool idle, bool white);
    void crust (juce::Graphics&, int sy, float press, int shake);
    void critters (int sy);
    void studio (int sy);                  // the ceiling's and the floor's cracks and holes (D-178)
    void rot (float amount, int x, int y, bool show);

    ParalluxProcessor& proc;
    // In memory, not on the graphics card (JUCE 9's own kind on Windows): it is built pixel by pixel
    // every frame and compared with the last, which on the card means a copy each way (D-123).
    juce::Image frame { juce::Image::ARGB, artWidth, artHeight, true, juce::SoftwareImageType() };
    // The frame before, to repaint only the blocks that changed (step 5b, D-123).
    juce::Image before;
    void repaintChanged();
public:
    // For the tests: how much of the screen the last frame asked to repaint, 0 to 1.
    float lastRepaintShare() const noexcept { return repaintShare; }
private:
    float repaintShare = 1.0f;
    static constexpr int kMostAreas = 3;       // separate areas a frame, before one round them all
    juce::Image earth, water0;
    bool earthOpaque = false, waterOpaque = false;     // copied row by row when so (D-123)
    std::map<juce::String, juce::Image> sprites, whites;     // whites: each form as a white shape
    std::map<juce::String, std::vector<Eye>> eyes;            // where each form blinks
    // The figure's form, a change of it, and the crust (D-151).
    juce::String form;
    juce::String changeFrom, changeTo;
    int changeAt = -999;
    bool broken = false, holeOpen = false;
    int breakAt = -999;
    std::vector<Bit> bits;
    Breach ceiling, ground;
    static constexpr int kRotSteps = 200;
    int rotStep = 0, rotDrawn = -1;
    std::vector<Mover> angels, ufos, sats, birds, fish, fish2;
    float axis = 0.0f;                 // the Axis as shown: it glides to the parameter
    bool water = false;                // the place under the ground, as shown
    int t = 0, splashAt = -99;
    bool wasUnder = false;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (World)
};

} // namespace px::ui
