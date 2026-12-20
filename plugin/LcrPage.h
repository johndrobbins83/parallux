#pragma once

// The L C R page's pictures (step 4g, wireframe 7): where the echoes land and how they fade and
// darken, and how the shimmer climbs.

#include "PluginProcessor.h"
#include "ParamInfo.h"

namespace px::ui {

class LcrView final : public juce::Component, private juce::Timer
{
public:
    enum Kind { echoes, shimmer };
    LcrView (ParalluxProcessor&, Kind);
    void paint (juce::Graphics&) override;

    struct Echo { float at, side, level, dark; };
    // The echoes in the first three seconds, from the delay's own settings (its time from the tempo).
    std::vector<Echo> echoList() const;
    // The shimmer's passes: each climbs by the interval, and fades by the feedback.
    struct Pass { int semitones; float level; };
    std::vector<Pass> passes() const;
    bool sent() const;                          // whether the delay (or the shimmer) is heard
    // Why it is not, and what to turn; empty while it is (D-182).
    juce::String silence() const;

private:
    void timerCallback() override;
    float value (const char* id) const;
    juce::String shownKey;                     // what a still view was last drawn from
    ParalluxProcessor& proc;
    const Kind kind;
};

} // namespace px::ui
