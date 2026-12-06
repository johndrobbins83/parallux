#pragma once

// The advanced drawer (Stage F-1, step 4): ADVANCED opens it over the screen, as wireframe 1 has
// it, with the seven pages of the signed-off wireframes 2 to 4 as tabs: Field, Room, L C R,
// Texture, Grains, Envelopes and Below. Step 4a puts every control on its page in the panel's own
// dials and switches, so nothing needs the listening editor any more; the pictures each page is
// drawn around (the band curve and pan lanes, the place and its curve, the room from above, and
// so on) come page by page in the sub-steps after it.

#include "Console.h"
#include "HitLight.h"

namespace px::ui {

class Drawer final : public juce::Component, private juce::Timer
{
public:
    enum Page { Field, Room, Lcr, Texture, Grains, Envelopes, Below, pages };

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

private:
    struct Cell
    {
        juce::String label;
        const px::param::Info* info;                  // null: the envelopes' hit light
    };
    struct Placed
    {
        juce::Component* control;
        juce::String label;
        juce::Rectangle<int> cell;
        bool choice;
    };

    void timerCallback() override;
    float value (const char* id) const;

    ParalluxProcessor& proc;
    std::vector<std::unique_ptr<juce::Component>> owned;
    std::vector<std::unique_ptr<juce::ComboBoxParameterAttachment>> attachments;
    std::vector<std::unique_ptr<juce::Button>> tabButtons;
    std::unique_ptr<juce::Button> close;
    std::vector<Placed> placed[pages];
    std::vector<std::vector<std::vector<Cell>>> layout;     // page, row, cell
    HitLight hitLight;
    juce::Component* pointedAt = nullptr;
    int shown = Field;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (Drawer)
};

} // namespace px::ui
