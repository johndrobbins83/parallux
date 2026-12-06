#pragma once

#include "PluginProcessor.h"
#include "BandEditor.h"
#include "FieldDisplay.h"
#include "MeterDisplay.h"
#include "ParamInfo.h"
#include "Console.h"

// Blinks on each hit or MIDI note that starts the field envelopes (D-95), so the sensitivity can be
// set by eye; a screen reader is told how many there have been.
class HitLight final : public juce::Component, private juce::Timer
{
public:
    explicit HitLight (ParalluxProcessor& p) : proc (p)
    {
        setTitle (px::param::envLight.name);
        setDescription (px::param::envLight.description);
        setHelpText (px::param::envLight.description);
        seen = proc.envelopeHits();
        startTimerHz (30);
    }
    ~HitLight() override = default;

    bool lit() const noexcept { return left > 0; }
    int hits() const noexcept { return counted; }

    void paint (juce::Graphics& g) override
    {
        const auto r = getLocalBounds().toFloat();
        const auto dot = juce::Rectangle<float> (18.0f, 18.0f).withCentre ({ r.getCentreX(), r.getY() + 40.0f });
        g.setColour (lit() ? juce::Colour (0xfffcd680) : juce::Colour (0xff3a2418));
        g.fillEllipse (dot);
        g.setColour (juce::Colour (0xff683618));
        g.drawEllipse (dot, 1.0f);
        g.setColour (juce::Colour (0xfffce2ba));
        g.setFont (juce::FontOptions (14.0f));
        g.drawText ("Hit", r.withHeight (24.0f), juce::Justification::centred);
    }

    std::unique_ptr<juce::AccessibilityHandler> createAccessibilityHandler() override
    {
        struct Value final : juce::AccessibilityTextValueInterface
        {
            explicit Value (HitLight& l) : light (l) {}
            bool isReadOnly() const override { return true; }
            juce::String getCurrentValueAsString() const override { return juce::String (light.hits()) + " hits since the window opened"; }
            void setValueAsString (const juce::String&) override {}
            HitLight& light;
        };
        return std::make_unique<juce::AccessibilityHandler> (
            *this, juce::AccessibilityRole::image, juce::AccessibilityActions {},
            juce::AccessibilityHandler::Interfaces { std::make_unique<Value> (*this) });
    }

    // What the timer does: a new hit lights it for a tenth of a second.
    void refresh()
    {
        const int now = proc.envelopeHits();
        const bool was = lit();
        if (now != seen) { counted += std::max (1, now - seen); seen = now; left = 3; }
        else if (left > 0) --left;
        if (was != lit()) repaint();
    }

private:
    void timerCallback() override { if (isShowing()) refresh(); }

    ParalluxProcessor& proc;
    int seen = 0, counted = 0, left = 0;
};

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

    // The window opens on the front panel (Stage F-1b); ADVANCED shows these pages instead, until
    // the drawer is built (step 4), and the Front Panel button goes back.
    void showFront (bool);
    bool frontShown() const noexcept { return front != nullptr && front->isVisible(); }
    px::ui::Console* frontPanel() noexcept { return front.get(); }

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
    enum class Page { Field, Room, Mix, Texture, Granular, Envelopes, Below };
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
    juce::TextButton fieldPage, roomPage, mixPage, texturePage, granularPage, envelopesPage, belowPage;
    juce::TextButton landButton;    // the Axis back to 0 (D-79)
    juce::TextButton randButton;    // a random setting (D-98)
    juce::Random random;
    std::vector<juce::Component*> fieldControls, roomControls, mixControls, textureControls, granularControls, envelopeControls, belowControls;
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
    // The field envelopes (D-95): amount, attack, decay, sustain, release for width, position,
    // distance and texture; what starts them, and the light.
    Knob macroWidth, macroDepth, macroShimTex, shine, bright;
    Knob envSens;
    Knob envKnobs[4][5];
    Menu envTrigger;
    HitLight hitLight { proc };
    Menu keepLevel;                 // under the Land button (D-87)
    Menu delayTime, delaySync, shimInterval;
    Menu widthMode, solo, corrGuard, lfoRate, lfoShape, lfoSync, parallel;
    juce::Label title, subtitle;
    std::unique_ptr<juce::ParameterAttachment> modeWatch, linkWatch, syncWatch;
    juce::TooltipWindow tooltips { this, 400 };
    juce::TextButton frontButton;
    std::unique_ptr<px::ui::Console> front;
    std::vector<juce::Component::SafePointer<juce::Component>> behind;   // what the front panel hid

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (ParalluxEditor)
};
