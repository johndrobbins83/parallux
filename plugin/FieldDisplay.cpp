#include "FieldDisplay.h"
#include "BandEditor.h"
#include "engine/pan.h"

#include <cmath>

namespace {
const juce::Colour kDeep  { 0xff22150f };
const juce::Colour kRust  { 0xff683618 };
const juce::Colour kCream { 0xfffce2ba };
const char* const kNames[3] { "Low", "Mid", "High" };
}

// The same sums as the chain and panned(): position is held to the ends, and the
// side narrows by the smaller gain on the way there.
FieldDisplay::Blobs FieldDisplay::blobs (const px::Params& p, float sweep)
{
    const float pan[3] { p.panLow, p.pan, p.panHigh }, depth[3] { p.depthLow, p.depth, p.depthHigh };
    const float width[3] { p.widthLow, p.width, p.widthHigh }, decorr[3] { p.decorrLow, p.decorr, p.decorrHigh };
    Blobs b {};
    for (std::size_t i = 0; i < 3; ++i)
    {
        const float at = juce::jlimit (-1.0f, 1.0f, pan[i] + depth[i] * sweep);
        const auto g = px::panGains (at);
        const float narrow = juce::jmin (g.left, g.right);
        b[i] = { at, width[i] * narrow,
                 p.widthMode == px::WidthMode::Ultra ? decorr[i] * width[i] * narrow : 0.0f };
    }
    return b;
}

FieldDisplay::FieldDisplay (ParalluxProcessor& p) : proc (p)
{
    setTitle (px::param::field.name);
    setDescription (px::param::field.description);
    setHelpText (px::param::field.description);
    refresh();
    // 30 frames a second, and nothing is drawn unless something moved.
    startTimerHz (30);
}

void FieldDisplay::refresh()
{
    // Where the Axis has put them.
    const auto p = proc.settings().onAxis();
    const auto next = blobs (p, proc.sweep());
    const bool lift = p.widthMode == px::WidthMode::Wide180;
    const int alone = int (p.solo);
    // Classic and 180 scale side that is there. A mono input has none. Not left
    // standing once the host stops sending anything.
    const auto there = proc.signal();
    still = there.blocks == lastBlock ? juce::jmin (still + 1, 1000) : 0;
    lastBlock = there.blocks;
    const bool warn = there.monoInput && still < 15 && p.widthMode != px::WidthMode::Ultra;
    if (next == now && lift == lifted && alone == solo && warn == hint) return;
    hint = warn;
    solo = alone;
    now = next;
    lifted = lift;
    repaint();
}

juce::String FieldDisplay::summary() const
{
    juce::String s;
    if (hint) s << "Mono input: use Ultra. ";
    if (solo != 0) s << "Solo: " << kNames[solo - 1] << ". ";
    for (int i = 0; i < 3; ++i)
    {
        const auto& b = now[std::size_t (i)];
        const int at = juce::roundToInt (b.position * 100.0f);
        s << kNames[i] << ": " << (at == 0 ? juce::String ("centre") : juce::String (std::abs (at)) + (at < 0 ? " left" : " right"))
          << ", width " << juce::roundToInt (b.spread * 100.0f) << "%";
        if (b.added > 0.0f) s << ", plus " << juce::roundToInt (b.added * 100.0f) << "% made by Ultra";
        s << (i < 2 ? "; " : ".");
    }
    return s;
}

juce::Rectangle<float> FieldDisplay::shape (int band, bool withAdded) const
{
    const auto& b = now[std::size_t (band)];
    const auto area = getLocalBounds().toFloat().reduced (22.0f, 24.0f);
    const float e = b.spread + (withAdded ? b.added : 0.0f);
    // Bounded, however wide: 100% reaches half way to the side.
    const float half = juce::jmax (5.0f, 0.5f * area.getWidth() * e / (1.0f + e));
    const float lane = area.getHeight() / 3.0f;
    const juce::Point<float> centre { area.getCentreX() + 0.5f * area.getWidth() * b.position,
                                      area.getBottom() - lane * (float (band) + 0.5f) };
    const float high = juce::jmin (lane - 6.0f, 34.0f);
    return juce::Rectangle<float> (2.0f * half, high).withCentre (centre);
}

void FieldDisplay::paint (juce::Graphics& g)
{
    const auto r = getLocalBounds().toFloat();
    g.setColour (kDeep);
    g.fillRoundedRectangle (r, 6.0f);
    const auto area = r.reduced (22.0f, 24.0f);
    g.setColour (kRust);
    g.drawVerticalLine (juce::roundToInt (area.getCentreX()), area.getY(), area.getBottom());
    g.drawVerticalLine (juce::roundToInt (area.getX()), area.getY(), area.getBottom());
    g.drawVerticalLine (juce::roundToInt (area.getRight()), area.getY(), area.getBottom());

    g.setColour (kCream.withAlpha (0.8f));
    g.setFont (juce::FontOptions (11.0f));
    g.drawText ("Left", r.withHeight (22.0f).reduced (8.0f, 0.0f), juce::Justification::centredLeft);
    g.drawText ("Right", r.withHeight (22.0f).reduced (8.0f, 0.0f), juce::Justification::centredRight);
    if (hint)
    {
        g.setFont (juce::FontOptions (13.0f, juce::Font::bold));
        g.setColour (juce::Colour (0xfff8aa48));
    }
    g.drawText (hint ? "Mono input: use Ultra" : lifted ? "180: side lifted to full width" : "Settings and auto-pan",
                r.withTrimmedTop (r.getHeight() - 22.0f), juce::Justification::centred);

    for (int band = 0; band < 3; ++band)
    {
        const auto body = shape (band, false), all = shape (band, true);
        const float strength = solo == 0 || solo == band + 1 ? 1.0f : 0.2f;
        g.setColour (BandEditor::bandColour (band).withAlpha (0.55f * strength));
        g.fillEllipse (body);
        g.setColour (BandEditor::bandColour (band).withAlpha (strength));
        g.drawEllipse (all, 1.5f);
        g.setColour (kCream);
        g.setFont (juce::FontOptions (12.0f, juce::Font::bold));
        g.drawText (juce::String (kNames[band]).substring (0, 1),
                    juce::Rectangle<float> (14.0f, 14.0f).withCentre (body.getCentre()), juce::Justification::centred);
    }
}

std::unique_ptr<juce::AccessibilityHandler> FieldDisplay::createAccessibilityHandler()
{
    struct Value final : juce::AccessibilityTextValueInterface
    {
        explicit Value (FieldDisplay& d) : display (d) {}
        bool isReadOnly() const override { return true; }
        juce::String getCurrentValueAsString() const override { return display.summary(); }
        void setValueAsString (const juce::String&) override {}
        FieldDisplay& display;
    };
    return std::make_unique<juce::AccessibilityHandler> (
        *this, juce::AccessibilityRole::image, juce::AccessibilityActions {},
        juce::AccessibilityHandler::Interfaces { std::make_unique<Value> (*this) });
}
