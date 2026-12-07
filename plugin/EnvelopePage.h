#pragma once

// The Envelopes page's cards (step 4f, wireframe 6): each field's shape, its points dragged, and a
// white dot that runs the shape after each hit as the envelope really does.

#include "PluginProcessor.h"
#include "ParamInfo.h"

namespace px::ui {

class EnvCard final : public juce::Component, private juce::Timer
{
public:
    // field: 0 width, 1 position, 2 distance, 3 texture; ids: amount, attack, decay, sustain, release.
    EnvCard (ParalluxProcessor&, int field, juce::String label, const px::param::Info* const ids[5]);
    ~EnvCard() override;
    void paint (juce::Graphics&) override;
    void resized() override;
    std::unique_ptr<juce::AccessibilityHandler> createAccessibilityHandler() override;

    // The shape's corners in the card: the attack's top, the decay's end, the hold's end, the
    // release's end; and its top and foot.
    struct Corners { float gx, xa, xd, xs, xr, top, base; };
    Corners corners() const;
    // Where the white dot is now, or nothing while the envelope rests (or the card is off).
    std::optional<juce::Point<float>> runner() const;
    bool off() const;
    juce::String readout() const;

    class Point;
    Point& point (int i);                       // 0 attack, 1 decay and sustain, 2 release

private:
    void timerCallback() override;
    void place();
    float value (int i) const;
    ParalluxProcessor& proc;
    const int field;
    const juce::String label;
    juce::RangedAudioParameter* params[5] {};
    juce::RangedAudioParameter* trigger = nullptr;
    std::vector<std::unique_ptr<Point>> points;
    int lastStage = 0;
    float releasedFrom = 1.0f;
    double sustainSince = 0.0;
};

class EnvCard::Point final : public juce::Component
{
public:
    Point (EnvCard&, juce::RangedAudioParameter& x, juce::RangedAudioParameter* y, int kind);
    ~Point() override;
    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;
    void mouseDoubleClick (const juce::MouseEvent&) override;
    bool keyPressed (const juce::KeyPress&) override;
    std::unique_ptr<juce::AccessibilityHandler> createAccessibilityHandler() override;

    // Where the pointer is, in the card's own coordinates: what the setting(s) become.
    void moveTo (juce::Point<float>);
    juce::RangedAudioParameter& xParam;
    juce::RangedAudioParameter* yParam;
    const int kind;

private:
    void nudge (juce::RangedAudioParameter&, int steps);
    EnvCard& owner;
    juce::ParameterAttachment xAttach;
    std::unique_ptr<juce::ParameterAttachment> yAttach;
    bool dragging = false;
};

} // namespace px::ui
