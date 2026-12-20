#include "RoomPage.h"
#include "Console.h"

#include <cmath>

namespace px::ui {

namespace {
namespace P = px::param;
using juce::Colour; using juce::String;
const char* const kWatched[] { P::sizeA.id, P::sizeB.id, P::decayA.id, P::decayB.id, P::dampA.id, P::dampB.id, P::preA.id, P::preB.id,
                               P::link.id, P::morph.id, P::spacePan.id, P::spaceWidth.id };
float logN (float v, float lo, float hi) { return std::log (v / lo) / std::log (hi / lo); }
}

RoomView::RoomView (ParalluxProcessor& p) : proc (p)
{
    setTitle (P::roomView.name);
    setDescription (P::roomView.description);
    setHelpText (P::roomView.description);
    setOpaque (true);                          // its own corners: the page behind is not drawn again (D-123)
    startTimerHz (15);
}

float RoomView::value (const char* id) const
{
    auto* r = proc.state().getParameter (id);
    return r != nullptr ? r->convertFrom0to1 (r->getValue()) : 0.0f;
}

void RoomView::timerCallback()
{
    if (! isShowing()) return;
    std::vector<float> now;
    for (auto* id : kWatched) now.push_back (value (id));
    auto why = silence();
    if (now != seen || why != whySeen) { seen = now; whySeen = std::move (why); repaint(); }
}

// Link at its top is one room exactly: the division can round to a hair under it (D-172).
float RoomView::apart() const { const float l = value (P::link.id); return l > 99.99f ? 0.0f : 1.0f - l / 100.0f; }

juce::String RoomView::silence() const
{
    const auto p = proc.settings().onAxis();
    if (! px::Params::any (p.reverb)) return "SILENT: TURN UP REVERB ON THE L C R PAGE";
    if (! p.sends()) return "SILENT: TURN UP SEND";
    if (p.space.level <= 0.0f) return "SILENT: TURN UP LEVEL";
    return {};
}

juce::String RoomView::hearing() const
{
    const float m = value (P::morph.id);
    if (apart() < 0.01f) return "BOTH EARS HEAR ONE ROOM";
    if (m <= -99.0f) return "BOTH EARS HEAR ROOM A";
    if (m >= 99.0f) return "BOTH EARS HEAR ROOM B";
    if (std::abs (m) < 1.0f) return "LEFT EAR HEARS A, RIGHT EAR HEARS B";
    return String ("EACH EAR ITS OWN ROOM, LEANING TO ") + (m < 0 ? "A " : "B ") + String (juce::roundToInt (std::abs (m))) + "%";
}

void RoomView::paint (juce::Graphics& g)
{
    const auto r = getLocalBounds().toFloat();
    g.fillAll (juce::Colours::black);
    g.setColour (Colour (0xff0b0b0e));
    g.fillRoundedRectangle (r, 6.0f);
    g.saveState();
    juce::Path clip; clip.addRoundedRectangle (r, 6.0f); g.reduceClipRegion (clip);

    const float k = apart();
    // What room B really is: A, as far as Link takes it towards its own settings.
    auto B = [&] (const char* a, const char* b) { return value (a) + (value (b) - value (a)) * k; };
    const float hx = r.getCentreX() + value (P::spacePan.id) * 0.6f, hy = r.getCentreY() + 6.0f, wScale = std::sqrt (value (P::spaceWidth.id) / 100.0f);
    auto room = [&] (float cx, float size, float decay, float damp, float pre, const String& label, float alpha)
    {
        const float w = (70.0f + size * 2.2f) * wScale, h = 44.0f + size * 0.9f, warm = juce::jlimit (0.0f, 1.0f, logN (damp, 1000.0f, 20000.0f));
        const Colour col ((juce::uint8) juce::roundToInt (255 - 70 * warm), (juce::uint8) juce::roundToInt (150 + 60 * warm), (juce::uint8) juce::roundToInt (70 + 185 * warm));
        const int rings = juce::roundToInt (1.0f + juce::jlimit (0.0f, 1.0f, logN (decay, 0.2f, 12.0f)) * 6.0f);
        for (int i = rings; i >= 1; --i)
        {
            g.setColour (col.withAlpha (alpha * 0.5f * (1.0f - float (i) / float (rings + 1))));
            g.drawRoundedRectangle (cx - w / 2 - float (i) * 7, hy - h / 2 - float (i) * 5, w + float (i) * 14, h + float (i) * 10, 8.0f + float (i) * 2, 1.0f);
        }
        g.setColour (col.withAlpha (alpha * 0.16f));
        g.fillRoundedRectangle (cx - w / 2, hy - h / 2, w, h, 8.0f);
        g.setColour (col.withAlpha (alpha));
        g.drawRoundedRectangle (cx - w / 2, hy - h / 2, w, h, 8.0f, 2.0f);
        text (g, label, cx - w / 2 + 8, hy - h / 2 + 10, 10, col.withAlpha (alpha), juce::Justification::centredLeft, 700, 1.5f);
        // The pre-delay: a dotted ring round the head, wider the longer it waits.
        juce::Path ring; ring.addEllipse (hx - 18 - pre * 0.12f, hy - 18 - pre * 0.12f, 2 * (18 + pre * 0.12f), 2 * (18 + pre * 0.12f));
        juce::Path dotted; const float d[] { 2.0f, 4.0f };
        juce::PathStrokeType (1.0f).createDashedStroke (dotted, ring, d, 2);
        g.fillPath (dotted);
    };
    const float split = k * 120.0f * wScale;
    if (k > 0.01f)
        room (hx + split, B (P::sizeA.id, P::sizeB.id), B (P::decayA.id, P::decayB.id), B (P::dampA.id, P::dampB.id), B (P::preA.id, P::preB.id), "B", std::min (1.0f, 0.2f + k * 2.0f));
    room (hx - split, value (P::sizeA.id), value (P::decayA.id), value (P::dampA.id), value (P::preA.id), k > 0.01f ? "A" : "ONE ROOM", 1.0f);
    // The listener, from above: head, ears, nose.
    g.setColour (Colour (0xffe8e6e0));
    g.fillEllipse (hx - 12, hy - 12, 24, 24);
    g.fillRect (hx - 15, hy - 4, 4.0f, 8.0f);
    g.fillRect (hx + 11, hy - 4, 4.0f, 8.0f);
    juce::Path nose; nose.addTriangle (hx - 4, hy - 11, hx, hy - 17, hx + 4, hy - 11);
    g.fillPath (nose);
    const auto why = silence();
    text (g, why.isEmpty() ? hearing() : why, r.getCentreX(), r.getBottom() - 12, 10, why.isEmpty() ? px::ui::colour::label : px::ui::colour::gold, juce::Justification::centred, 700, 1);
    g.restoreState();
}

} // namespace px::ui
