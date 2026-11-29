#pragma once

#include "PluginProcessor.h"
#include "ParamInfo.h"

// The measurements of dsp/output/meter.h, in plain form for the listening build.
// While one of these exists the processor measures; otherwise it does not.
// Click, or press Enter or Space, to clear the held peak.
class MeterDisplay final : public juce::Component, private juce::Timer
{
public:
    explicit MeterDisplay (ParalluxProcessor&);
    ~MeterDisplay() override;

    void refresh();                          // what the timer does while showing
    juce::String summary() const;
    bool noSignal() const { return stalled || level < px::Presence::kFloor; }
    bool over() const;                       // the true peak has passed the ceiling
    const px::Meter::Reading& shown() const { return now; }

    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override { clear(); }
    bool keyPressed (const juce::KeyPress&) override;
    void focusGained (FocusChangeType) override { repaint(); }
    void focusLost (FocusChangeType) override   { repaint(); }
    std::unique_ptr<juce::AccessibilityHandler> createAccessibilityHandler() override;

private:
    void timerCallback() override { if (isShowing()) refresh(); }
    void clear();

    ParalluxProcessor& proc;
    px::Meter::Reading now;
    float ceiling = 1.0f, level = 0.0f;
    unsigned lastBlock = 0;
    int still = 0;                           // refreshes since a block arrived
    bool stalled = true;                     // the host has stopped sending any

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (MeterDisplay)
};
