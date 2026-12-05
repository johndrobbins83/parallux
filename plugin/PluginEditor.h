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
    enum class Page { Field, Room, Mix, Texture, Granular, Below };
    void showPage (Page);
    void showLink (bool linked);
    void showSync (bool synced);
    void setUp (juce::TextButton&, const px::param::Info&, Page);

    ParalluxProcessor& proc;
    BandEditor bands;
    FieldDisplay field;
    MeterDisplay meters;

    Knob axis, width, decorr, widthLow, widthHigh, decorrLow, decorrHigh, lowMid, midHigh, haas,
         panLow, pan, panHigh, depthLow, depth, depthHigh, lfoHz, bassMono, ceiling, inTrim, outTrim, mix;
    Knob distLow, dist, distHigh, air, horizon, sendLow, send, sendHigh, spaceMix,
         sizeA, decayA, dampA, preA, sizeB, decayB, dampB, preB, link, morph, spacePan, spaceWidth;
    // One page of controls at a time; the pictures, the meters and the Axis stay.
    juce::TextButton fieldPage, roomPage, mixPage, texturePage, granularPage, belowPage;
    juce::TextButton landButton;    // the Axis back to 0 (D-79)
    std::vector<juce::Component*> fieldControls, roomControls, mixControls, textureControls, granularControls, belowControls;
    Knob reverbL, reverbC, reverbR, echoL, echoC, echoR, haloL, haloC, haloR,
         delayMs, delayFeedback, delayPing, delayTone, delayWidth, delayPan, shimAmount, shimFeedback, shimTone;
    Knob belowAmount, belowCutoff, belowReso, belowWeight, belowWeightAt, belowNarrow, belowRing, belowRingAt, belowWarble, belowWarbleRate, belowSmear, belowRoom, belowDrive, belowEdge, belowTone, belowPress, belowWide, belowChorus, belowChorusRate, belowVast, belowVastTime, belowDrift, belowDriftRate,
         belowSoft, belowLeak, belowBreathe, belowBreatheRate;
    Menu belowMode, belowSlope;
    Knob duckAmount, duckRelease, transAttack, transSustain;
    Knob texLevel, texWidth, texPan, texDuck, texStop, texFade;
    Menu texType, texBand;
    Knob grainMix, grainSize, grainDensity, grainPitch, grainSpread, grainPosition, grainPan, grainReverse, grainTiming, grainRoom;
    Menu grainScale, grainFreeze, grainShape;
    Menu keepLevel;                 // under the Land button (D-87)
    Menu delayTime, delaySync, shimInterval;
    Menu widthMode, solo, corrGuard, lfoRate, lfoShape, lfoSync;
    juce::Label title, subtitle;
    std::unique_ptr<juce::ParameterAttachment> modeWatch, linkWatch, syncWatch;
    juce::TooltipWindow tooltips { this, 400 };

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (ParalluxEditor)
};
