#pragma once

#include "PluginProcessor.h"
#include "BandEditor.h"
#include "FieldDisplay.h"
#include "MeterDisplay.h"
#include "ParamInfo.h"

// A listening editor: one plain control per parameter, so the
// widener can be judged by ear in FL. Not the real UI, which is designed in
// Stage C and built in Stage F. Every control carries its title, its one-line
// description and a tooltip (session rule 17); JUCE's Slider and ComboBox
// provide the accessibility handlers.
class ParalluxEditor final : public juce::AudioProcessorEditor
{
public:
    explicit ParalluxEditor (ParalluxProcessor&);
    ~ParalluxEditor() override = default;

    void paint (juce::Graphics&) override;
    void resized() override;

private:
    using APVTS = juce::AudioProcessorValueTreeState;

    struct Knob
    {
        juce::Slider slider;
        juce::Label  label;
        std::unique_ptr<APVTS::SliderAttachment> attachment;
    };
    struct Menu
    {
        juce::ComboBox box;
        juce::Label    label;
        std::unique_ptr<APVTS::ComboBoxAttachment> attachment;
    };

    void setUp (Knob&, const px::param::Info&, juce::Slider::SliderStyle);
    void setUp (Menu&, const px::param::Info&);

    void showFocus (int band);
    void showMode (bool ultra);

    ParalluxProcessor& proc;
    BandEditor bands;
    FieldDisplay field;
    MeterDisplay meters;

    Knob axis, width, decorr, widthLow, widthHigh, decorrLow, decorrHigh, lowMid, midHigh, haas,
         panLow, pan, panHigh, depthLow, depth, depthHigh, lfoHz, bassMono, ceiling, inTrim, outTrim, mix;
    Menu widthMode, solo, corrGuard, lfoRate, lfoShape, lfoSync;
    juce::Label title, subtitle;
    std::unique_ptr<juce::ParameterAttachment> modeWatch;
    juce::TooltipWindow tooltips { this, 400 };

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (ParalluxEditor)
};
