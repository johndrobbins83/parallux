#pragma once

#include "PluginProcessor.h"
#include "ParamInfo.h"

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

    // A lamp in the middle of its place, the accent while lit (the drawer prints its name).
    void paint (juce::Graphics& g) override
    {
        const auto dot = juce::Rectangle<float> (18.0f, 18.0f).withCentre (getLocalBounds().toFloat().getCentre());
        if (lit())
        {
            g.setColour (juce::Colour (0x40f0862c));
            g.fillEllipse (dot.expanded (8.0f));
        }
        g.setColour (lit() ? juce::Colour (0xfff0862c) : juce::Colour (0xff3a2418));
        g.fillEllipse (dot);
        g.setColour (juce::Colour (0xff683618));
        g.drawEllipse (dot, 1.0f);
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
