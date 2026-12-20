#pragma once

// The Room page's picture (step 4d, wireframe 4): the room from above, around the head.

#include "PluginProcessor.h"
#include "ParamInfo.h"

namespace px::ui {

// Size draws the room bigger, Decay adds echo rings outside it, Damping turns it from bright to
// warm, the dotted ring round the head is the pre-delay. At Link 100% it is one room; as Link comes
// down room B splits off to the right, as far as it really differs. Pan and Width move and stretch
// it; the line at the foot says which ear hears which room, as Morph has it.
class RoomView final : public juce::Component, private juce::Timer
{
public:
    explicit RoomView (ParalluxProcessor&);
    void paint (juce::Graphics&) override;
    // What the line at the foot says.
    juce::String hearing() const;
    juce::String silence() const;       // why the room is not heard, and what to turn; or empty (D-182)
    // How far room B is split off, 0 (one room) to 1.
    float apart() const;

private:
    void timerCallback() override;
    float value (const char* id) const;
    ParalluxProcessor& proc;
    std::vector<float> seen;
    juce::String whySeen;
};

} // namespace px::ui
