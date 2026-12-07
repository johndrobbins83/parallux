#pragma once

// The Texture page's pictures (step 4e, wireframe 5): the noise across the frequencies, the last
// six seconds of the sound and the bed, and what the bed adds now.

#include "PluginProcessor.h"
#include "ParamInfo.h"

#include <array>

namespace px::ui {

class TextureView final : public juce::Component, private juce::Timer
{
public:
    enum Kind { spectrum, history, adds };
    TextureView (ParalluxProcessor&, Kind);
    void paint (juce::Graphics&) override;

    // Whether the bed is set on, and its level 0 (off) to 1 (0 dB), as the wireframe scales it.
    bool on() const;
    float level() const;
    // How loud the bed is now against its level setting, 0 to 1 (its gate and duck).
    float open() const { return proc.textureOpen(); }
    // What the meter reads: the bed now in dB, or nothing while it is off or shut.
    juce::String addsText() const;
    // For the tests: push one reading into the history as the timer would.
    void take();
    struct Reading { float sound = 0.0f, bed = 0.0f; };
    const std::array<Reading, 180>& kept() const { return past; }
    int newest() const { return (at + int (past.size()) - 1) % int (past.size()); }

    // The source's shape in dB at a frequency, the band's slopes on it (what is drawn).
    static float shapeDb (int type, int band, float hz, float lowMid, float midHigh);

private:
    void timerCallback() override;
    float value (const char* id) const;
    ParalluxProcessor& proc;
    const Kind kind;
    std::array<Reading, 180> past {};          // 30 a second, six seconds
    int at = 0, ticks = 0;
    juce::String shownKey;                     // what was drawn last, to draw again only on a change
    bool shownSpeckle = false, shownAny = true;
};

} // namespace px::ui
