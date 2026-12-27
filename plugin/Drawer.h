#pragma once

// The advanced drawer (Stage F-1, step 4): ADVANCED opens it over the screen, as wireframe 1 has
// it, with the seven pages of the signed-off wireframes 2 to 4 as tabs: Field, Room, L C R,
// Texture, Grains, Envelopes and Below. Step 4a puts every control on its page in the panel's own
// dials and switches; each page then gets the picture it is drawn around, a sub-step at a time:
// 4b the Field page (wireframe 2: the band curve, the pan lanes, the chosen band's controls).

#include "Console.h"
#include "HitLight.h"

class BandEditor;
namespace px::ui { class PanLanes; class BelowCurve; class RoomView; class TextureView; class EnvCard; class EnvPanel; class EqPanel; class LcrView; class GrainCloud; class Goniometer; class WidthBars; }

namespace px::ui {

class Drawer final : public juce::Component, private juce::Timer
{
public:
    enum Page { Field, Room, Lcr, Texture, Grains, Envelopes, Below, Eq, Meters, pages };

    explicit Drawer (ParalluxProcessor&);
    ~Drawer() override;

    void paint (juce::Graphics&) override;
    void resized() override;
    void mouseMove (const juce::MouseEvent&) override;
    void mouseExit (const juce::MouseEvent&) override;

    void show (int page);
    int page() const noexcept { return shown; }
    std::function<void()> onClose;                    // its X was pressed

    // What is on a page, in the order the keyboard goes through it; the tabs and the X.
    std::vector<juce::Component*> controls (int page) const;
    std::vector<juce::Button*> tabs() const;
    juce::Button& closeButton() noexcept { return *close; }
    // The line at the foot of the page: what the mouse is over, or what the page is for.
    std::pair<juce::String, juce::String> help() const;
    // Dims what does nothing as things are set (its timer calls it; so can a test).
    void refresh();
    void tick();                                    // thirty times a second, from the window

    juce::String belowReadout() const;      // the line under the Below curve: what is heard there (D-171)

private:
    struct Placed
    {
        juce::Component* control;
        juce::String label;
        juce::Rectangle<int> bounds;
        juce::Point<float> labelAt;
        int band = -1;                                // shown only while this band is chosen
        int only = 0;                                 // 1: only while the auto-pan is synced, 2: free; 3: room B, once Link comes down; 4: only while the delay is synced, 5: free; 6: the four envelopes for any knob, 7: the four fields' own
        std::function<bool()> idle;                   // dimmed while this says so
    };

    void timerCallback() override;
    float value (const char* id) const;
    void buildField();
    void buildBelow();
    void buildRoom();
    void buildTexture();
    void buildEnvelopes();
    void buildLcr();
    void buildGrains();
    void buildEq();
    void buildMeters();
    static juce::Rectangle<int> envCardAt (int);
    float placeOwn (const juce::String& id) const;
    bool belowDoes (const juce::String& id) const;     // any of it, by the place, the Axis or the dial
    juce::String belowRead;                 // as last painted
    Placed& put (int page, juce::Component&, juce::String label, juce::Rectangle<int>, juce::Point<float> labelAt, int band = -1, int only = 0);
    Dial& addDial (int page, const px::param::Info&, juce::String label, juce::Rectangle<int>, juce::Point<float> labelAt, bool small, int band = -1, int only = 0);
    void addChoice (int page, const px::param::Info&, juce::String label, juce::Rectangle<int>, juce::Point<float> labelAt);
    void addSegments (int page, const px::param::Info&, juce::String label, juce::StringArray, juce::Rectangle<int>, juce::Point<float> labelAt);

    ParalluxProcessor& proc;
    std::vector<std::unique_ptr<juce::Component>> owned;
    std::vector<std::unique_ptr<juce::ComboBoxParameterAttachment>> attachments;
    std::vector<std::unique_ptr<juce::Button>> tabButtons;
    std::unique_ptr<juce::Button> close;
    std::vector<Placed> placed[pages];
    std::unique_ptr<BandEditor> bands;
    std::unique_ptr<PanLanes> lanes;
    std::unique_ptr<BelowCurve> belowCurve;
    std::unique_ptr<RoomView> roomView;
    std::vector<std::unique_ptr<TextureView>> texViews;
    std::vector<std::unique_ptr<EnvCard>> envCards;
    std::unique_ptr<EnvPanel> envPanel;
    std::unique_ptr<EqPanel> eqPanel;
    juce::Button* fieldsButton = nullptr;
    bool fieldShapes = false, fieldsLit = false;    // the older four in place of the graph; one of them at work
    std::vector<std::unique_ptr<LcrView>> lcrViews;
    std::vector<std::unique_ptr<GrainCloud>> grainViews;
    std::unique_ptr<Goniometer> gonio;
    std::unique_ptr<WidthBars> widthBars;
    juce::Component* soloButton = nullptr;
    HitLight hitLight;
    juce::Component* pointedAt = nullptr;
    int shown = Field, focus = 1, soloShown = -1;
    float splitShown[2] {};

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (Drawer)
};

} // namespace px::ui
