#pragma once

// Pieces the drawer's pages are built from (step 4): a row of segments for a choice, as the
// wireframes draw WIDTH MODE or GUARD, and the Field page's pan lanes (wireframe 2).

#include "PluginProcessor.h"
#include "ParamInfo.h"

namespace px::ui {

// A choice as a row of segments, one per option, the chosen one lit. Each segment is a button a
// screen reader announces as "Guard: Soft"; the row is the parameter, by its name and its ID.
class Segments final : public juce::Component
{
public:
    Segments (ParalluxProcessor&, const px::param::Info&, juce::StringArray shown);
    void paint (juce::Graphics&) override;
    void resized() override;
    std::unique_ptr<juce::AccessibilityHandler> createAccessibilityHandler() override;

    int chosen() const noexcept { return index; }
    juce::Button& segment (int i) { return *buttons[size_t (i)]; }
    int size() const noexcept { return int (buttons.size()); }

private:
    struct Segment;
    std::vector<std::unique_ptr<juce::Button>> buttons;
    juce::ParameterAttachment attachment;
    int index = 0;
};

// One lane per band, left to right: a ring where the band is panned, a dot where the auto-pan has
// it now, a bar for how far it swings. Each lane is that band's pan, dragged.
class PanLanes final : public juce::Component, private juce::Timer
{
public:
    explicit PanLanes (ParalluxProcessor&);
    ~PanLanes() override;
    void paint (juce::Graphics&) override;
    void resized() override;

    std::function<void (int)> onFocus;            // a lane was touched: 0 low, 1 mid, 2 high
    juce::Slider& lane (int band);
    // Where a band's dot is now, -1 left to +1 right: its pan and its auto-pan's swing.
    float at (int band) const;

private:
    struct Lane;
    void timerCallback() override;
    ParalluxProcessor& proc;
    std::vector<std::unique_ptr<Lane>> lanes;
    float shown[3] {};
    int solo = 0;
};

} // namespace px::ui
