#pragma once

// The Grains page's pictures (step 4h, wireframe 8): the cloud, each grain a bar at its pitch and
// its place, and the strip of the last second they are taken from.

#include "PluginProcessor.h"
#include "UserSettings.h"
#include "ParamInfo.h"

namespace px::ui {

class GrainCloud final : public juce::Component, private juce::Timer
{
public:
    enum Kind { cloud, reach };
    GrainCloud (ParalluxProcessor&, Kind, GrainCloud* source = nullptr);
    void paint (juce::Graphics&) override;

    // One drawn grain: born when (s), lasting how long (s), at which pitch (semitones from 0), where
    // (-1 left to 1 right), from how far back (0 to 1 of the reach), and whether it plays backwards.
    struct Grain { double born; float life, semis, pan, back; bool backwards; };
    const std::vector<Grain>& grains() const { return live; }
    // The steps a grain may land on, around the set pitch, as the engine holds them (D-88).
    std::vector<int> steps() const;
    bool on() const;
    px::GrainOctave octave() const;
    // For the tests: move the drawing on to this time, in seconds, as the timer does.
    void advance (double now);

private:
    void timerCallback() override;
    float value (const char* id) const;
    ParalluxProcessor& proc;
    const Kind kind;
    GrainCloud* source;
    std::vector<Grain> live;
    juce::String shownKey;                     // what the cloud was last drawn from
    juce::String stillKey;                     // what the still cloud was built from (reduced motion)
    bool shownAny = true;
    double next = 0.0;
    juce::Random rnd { 0x5eed };
};

} // namespace px::ui
