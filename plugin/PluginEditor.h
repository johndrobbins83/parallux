#pragma once

#include "PluginProcessor.h"

// Stage B placeholder: enough to confirm the plugin loads, shows its name and
// moves a parameter. The real UI is Stage C and F.
class ParalluxEditor final : public juce::AudioProcessorEditor
{
public:
    explicit ParalluxEditor (ParalluxProcessor&);
    ~ParalluxEditor() override = default;

    void paint (juce::Graphics&) override;
    void resized() override;

private:
    ParalluxProcessor& proc;

    juce::Slider axis;
    juce::Label  title, subtitle, note;
    juce::AudioProcessorValueTreeState::SliderAttachment axisAttachment;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (ParalluxEditor)
};
