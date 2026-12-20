#pragma once

// The Below page's own pictures (step 4c, wireframe 3): the curve drawn inside the place, with its
// dots, and the two place cards.

#include "PluginProcessor.h"
#include "ParamInfo.h"
#include "below/place.h"

namespace px::ui {

// What the place does to the sound, drawn from its settings, not measured: the low-pass with its
// resonance, the weight, the ring, the last tone and the leak, where it is (solid) and at the bottom
// of the Axis (dashed: Hell, or the deep sea). When the place changes the curves glide to the new
// one. Its dots move two settings each; a screen reader hears each dot as its sideways setting,
// and the arrow keys move both.
class BelowCurve final : public juce::Component, private juce::Timer
{
public:
    explicit BelowCurve (ParalluxProcessor&);
    ~BelowCurve() override;
    void paint (juce::Graphics&) override;
    void resized() override;

    // The curve in dB at a frequency, for these settings (what is drawn; a test holds it).
    static float db (double hz, const px::SubterraneanParams&);
    float xOf (double hz) const;
    double hzAt (float x) const;
    float yOf (double db) const;
    double dbAt (float y) const;

    class Dot;
    Dot& dot (int i);                          // 0 cutoff, 1 weight, 2 ring, 3 tone
    // The place's settings now, and at the bottom of the Axis.
    px::SubterraneanParams now() const;
    px::SubterraneanParams deep() const;
    px::SubterraneanParams own() const;        // the place's own, nothing added

private:
    void timerCallback() override;
    void place();
    ParalluxProcessor& proc;
    std::vector<std::unique_ptr<Dot>> dots;
    px::SubterraneanParams shownNow, shownDeep;
    bool water = false, first = true;
    int ticks = 0;
    std::array<ParalluxProcessor::Scooped, px::Scoop::kDips> scoops {};     // as last drawn
};

class BelowCurve::Dot final : public juce::Component
{
public:
    // A dot sets x sideways and y up and down (y may be null: the tone handle).
    Dot (BelowCurve&, ParalluxProcessor&, const px::param::Info& spoken, const char* xId, const char* yId, int kind);
    ~Dot() override;
    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;
    void mouseDoubleClick (const juce::MouseEvent&) override;
    bool keyPressed (const juce::KeyPress&) override;
    std::unique_ptr<juce::AccessibilityHandler> createAccessibilityHandler() override;

    // Where the pointer is, in the curve's own coordinates: what both settings become.
    void moveTo (juce::Point<float>);
    juce::RangedAudioParameter& xParam;
    juce::RangedAudioParameter* yParam;
    const int kind;

private:
    void nudge (juce::RangedAudioParameter&, int steps);
    BelowCurve& owner;
    juce::ParameterAttachment xAttach;
    std::unique_ptr<juce::ParameterAttachment> yAttach;
    bool dragging = false;
};

} // namespace px::ui
