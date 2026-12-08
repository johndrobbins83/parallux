#pragma once

// The Meters page (Stage F-2, D-131): enough to check what Parallux did without a second plugin.
// The goniometer draws the output's last few milliseconds as left against right; the bars are
// each band's measured width, the side's share of its power over 300 ms (the measurement core of
// D-2, D-127); under them the correlation and what the mono fold loses. Everything here reads the
// sound, so none of it stops for Reduce Motion.

#include "PluginProcessor.h"

#include <array>

namespace px::ui {

class Goniometer final : public juce::Component, private juce::Timer
{
public:
    explicit Goniometer (ParalluxProcessor&);
    ~Goniometer() override;
    void paint (juce::Graphics&) override;
    std::unique_ptr<juce::AccessibilityHandler> createAccessibilityHandler() override;

    // Where a left and right pair lands, with the centre at 0 and the circle's edge at 1 for
    // full scale with the gain at 1: mono goes straight up, left alone up and to the left.
    static juce::Point<float> place (float left, float right) noexcept;
    // How much the picture is turned up, so a quiet mix still fills it (1 to 8).
    float gain() const noexcept { return zoom; }
    // For the tests: read the processor as the timer does.
    void take();
    int points() const noexcept { return count; }
    // In words, for a screen reader: how wide and which way it leans.
    juce::String describe() const;
    // Called on each of its frames, so whatever else on the page moves repaints in the same one:
    // every separate frame Windows is handed costs more than what is drawn in it (D-131).
    std::function<void()> onFrame;

private:
    void timerCallback() override;
    ParalluxProcessor& proc;
    std::array<float, ParalluxProcessor::kScope> left {}, right {};
    int count = 0;
    float zoom = 1.0f;
    bool empty = true, shownEmpty = true;
};

class WidthBars final : public juce::Component
{
public:
    explicit WidthBars (ParalluxProcessor&);
    ~WidthBars() override;
    void paint (juce::Graphics&) override;
    std::unique_ptr<juce::AccessibilityHandler> createAccessibilityHandler() override;

    // What each bar shows, 0 to 100: the band's side share of its power.
    int percent (int band) const;
    // A band 30 dB or more under the loudest, or under -80 dB: what is in it only leaks from the
    // band beside it, and its width is shown as quiet rather than as a number (D-131).
    bool quiet (int band) const;
    juce::String describe() const;
    // Repaints if a figure it shows has changed. It has no timer of its own: the goniometer's
    // frames call it, a third of them, so the page is handed to Windows once a frame (D-131).
    void tick();

private:
    ParalluxProcessor& proc;
    juce::String shown;
};

} // namespace px::ui
