#include "MeterDisplay.h"
#include "BandEditor.h"

#include <cmath>

namespace {
const juce::Colour kVoid  { 0xff120c0a };
const juce::Colour kAmber { 0xfff8aa48 };
const juce::Colour kCream { 0xfffce2ba };
const juce::Colour kOver  { 0xffff5a4a };

juce::String peakText (float linear)
{
    return linear < 1.0e-5f ? juce::String ("-inf") : juce::String (20.0 * std::log10 (double (linear)), 1);
}

// Never "-0.0".
juce::String lossText (float db) { return juce::String (std::fabs (db) < 0.05f ? 0.0f : db, 1) + " dB"; }

juce::String signedText (float v, int places) { return (v > 0.0f ? "+" : "") + juce::String (v, places); }
}

MeterDisplay::MeterDisplay (ParalluxProcessor& p) : proc (p)
{
    setTitle (px::param::meters.name);
    setDescription (px::param::meters.description);
    setHelpText (px::param::meters.description);
    setWantsKeyboardFocus (true);
    proc.startMetering();
    refresh();
    startTimerHz (30);
}

MeterDisplay::~MeterDisplay() { proc.stopMetering(); }

void MeterDisplay::refresh()
{
    const auto next = proc.metered();
    const float limit = proc.settings().ceiling;
    const auto there = proc.signal();
    still = there.blocks == lastBlock ? juce::jmin (still + 1, 1000) : 0;
    // Half a second: longer than any host's block. At the start, until the first.
    const bool stop = there.blocks != lastBlock ? false : stalled || still >= 15;
    lastBlock = there.blocks;
    if (next.correlation == now.correlation && next.monoDb == now.monoDb && next.width == now.width
        && next.peak == now.peak && next.truePeak == now.truePeak && limit == ceiling
        && there.level == level && stop == stalled)
        return;
    level = there.level;
    stalled = stop;
    now = next;
    ceiling = limit;
    repaint();
}

// A hair above the ceiling is rounding, not an over.
bool MeterDisplay::over() const { return now.truePeak > ceiling * 1.0005f; }

juce::String MeterDisplay::summary() const
{
    juce::String s;
    if (noSignal())
        return s << "No signal. True peak " << peakText (now.truePeak) << " dB" << (over() ? ", over the ceiling." : ".");
    s << "Level " << peakText (level) << " dB. ";
    s << "Correlation " << signedText (now.correlation, 2) << ". Mono loss " << lossText (now.monoDb) << ". Width low "
      << juce::roundToInt (now.width[0] * 100.0f) << "%, mid " << juce::roundToInt (now.width[1] * 100.0f) << "%, high "
      << juce::roundToInt (now.width[2] * 100.0f) << "% side. True peak " << peakText (now.truePeak) << " dB";
    if (over()) s << ", over the ceiling";
    return s + ".";
}

void MeterDisplay::clear()
{
    proc.clearPeaks();
    now.peak = now.truePeak = 0.0f;
    repaint();
}

bool MeterDisplay::keyPressed (const juce::KeyPress& k)
{
    if (k != juce::KeyPress::returnKey && k != juce::KeyPress::spaceKey) return false;
    clear();
    return true;
}

void MeterDisplay::paint (juce::Graphics& g)
{
    auto r = getLocalBounds().toFloat();
    g.setColour (kVoid);
    g.fillRoundedRectangle (r, 5.0f);
    if (hasKeyboardFocus (false))
    {
        g.setColour (kCream);
        g.drawRect (getLocalBounds(), 1);
    }

    // The level, at the left edge: the one thing here that moves with the sound.
    const bool none = noSignal();
    auto tube = r.withWidth (5.0f).translated (2.0f, 0.0f).reduced (0.0f, 5.0f);
    g.setColour (kCream.withAlpha (0.2f));
    g.fillRect (tube);
    if (! none)
    {
        const float part = juce::jlimit (0.0f, 1.0f, (20.0f * std::log10 (level) + 70.0f) / 70.0f);
        g.setColour (level > 1.0f ? kOver : kAmber);
        g.fillRect (tube.removeFromBottom (tube.getHeight() * part));
    }
    r.reduce (10.0f, 5.0f);

    const float w = r.getWidth() / 4.0f;
    auto cell = [&] (const juce::String& name, const juce::String& value, juce::Colour colour)
    {
        auto c = r.removeFromLeft (w);
        g.setFont (juce::FontOptions (11.0f));
        g.setColour (kCream.withAlpha (0.8f));
        g.drawText (name, c.removeFromTop (14.0f), juce::Justification::centredLeft);
        g.setFont (juce::FontOptions (16.0f, juce::Font::bold));
        g.setColour (colour);
        g.drawText (value, c.removeFromTop (18.0f), juce::Justification::centredLeft);
        return c;
    };

    const auto corr = cell ("Correlation", none ? juce::String ("No signal") : signedText (now.correlation, 2), kCream);
    const auto bar = corr.withSizeKeepingCentre (corr.getWidth(), 5.0f).withTrimmedRight (14.0f);
    g.setColour (kCream.withAlpha (0.2f));
    g.fillRect (bar);
    if (! none)
    {
    const float centre = bar.getCentreX(), end = centre + 0.5f * bar.getWidth() * now.correlation;
    g.setColour (now.correlation < 0.0f ? kOver : kAmber);
    g.fillRect (juce::Rectangle<float>::leftTopRightBottom (juce::jmin (centre, end), bar.getY(), juce::jmax (centre, end), bar.getBottom()));
    }

    cell ("Mono loss", none ? juce::String ("-") : lossText (now.monoDb), kCream);
    // Says so in words too, not in colour alone.
    cell ("True peak", peakText (now.truePeak) + (over() ? " over" : " dB"), over() ? kOver : kCream);

    g.setFont (juce::FontOptions (11.0f));
    g.setColour (kCream.withAlpha (0.8f));
    g.drawText ("Side, low mid high", r.removeFromTop (14.0f), juce::Justification::centredLeft);
    for (int b = 0; b < 3; ++b)
    {
        auto lane = r.removeFromTop (9.0f).reduced (0.0f, 2.0f);
        g.setColour (kCream.withAlpha (0.2f));
        g.fillRect (lane);
        g.setColour (BandEditor::bandColour (b));
        if (! none) g.fillRect (lane.withWidth (lane.getWidth() * now.width[std::size_t (b)]));
    }
}

std::unique_ptr<juce::AccessibilityHandler> MeterDisplay::createAccessibilityHandler()
{
    struct Value final : juce::AccessibilityTextValueInterface
    {
        explicit Value (MeterDisplay& d) : display (d) {}
        bool isReadOnly() const override { return true; }
        juce::String getCurrentValueAsString() const override { return display.summary(); }
        void setValueAsString (const juce::String&) override {}
        MeterDisplay& display;
    };
    return std::make_unique<juce::AccessibilityHandler> (
        *this, juce::AccessibilityRole::button,
        juce::AccessibilityActions {}.addAction (juce::AccessibilityActionType::press, [this] { clear(); }),
        juce::AccessibilityHandler::Interfaces { std::make_unique<Value> (*this) });
}
