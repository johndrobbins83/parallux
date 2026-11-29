#pragma once

#include "PluginProcessor.h"
#include "ParamInfo.h"

#include <array>

// Where each band sits and how wide it is set, as a picture (playbook, Stage C
// screen 1), in plain form for the listening build. It shows the settings and the
// auto-pan, not the audio: a mono source at 100% width is still mono.
class FieldDisplay final : public juce::Component, private juce::Timer
{
public:
    struct Blob
    {
        float position;   // -1 left to +1 right, the auto-pan included
        float spread;     // what becomes of side already there: 1 leaves it as it is
        float added;      // the side Ultra makes, as a share of the mid
        bool operator== (const Blob& o) const { return position == o.position && spread == o.spread && added == o.added; }
    };
    using Blobs = std::array<Blob, 3>;       // low, mid, high

    static Blobs blobs (const px::Params&, float sweep);

    explicit FieldDisplay (ParalluxProcessor&);
    ~FieldDisplay() override = default;

    void refresh();                          // what the timer does while showing
    juce::String summary() const;
    bool monoHint() const { return hint; }   // a mono input in a mode that cannot widen it

    // Where a blob is drawn. The outline adds what Ultra makes.
    juce::Rectangle<float> shape (int band, bool withAdded) const;

    void paint (juce::Graphics&) override;
    std::unique_ptr<juce::AccessibilityHandler> createAccessibilityHandler() override;

private:
    void timerCallback() override { if (isShowing()) refresh(); }

    ParalluxProcessor& proc;
    Blobs now {};
    bool lifted = false, hint = false;
    unsigned lastBlock = 0;
    int still = 0;                           // refreshes since a block arrived
    int solo = 0;            // 0 off, or the band it is on, counted from 1

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (FieldDisplay)
};
