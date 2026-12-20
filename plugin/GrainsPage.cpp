#include "GrainsPage.h"
#include "UserSettings.h"
#include "Console.h"
#include "above/granular.h"

#include <cmath>

namespace px::ui {

namespace {
namespace P = px::param;
using juce::Colour; using juce::String;
}

GrainCloud::GrainCloud (ParalluxProcessor& p, Kind k, GrainCloud* s) : proc (p), kind (k), source (s)
{
    const P::Info& info = k == cloud ? P::grainCloud : P::grainReach;
    setTitle (info.name);
    setDescription (info.description);
    setHelpText (info.description);
    setOpaque (true);                          // its own corners: the page behind is not drawn again (D-123)
    startTimerHz (30);
}

float GrainCloud::value (const char* id) const
{
    auto* r = proc.state().getParameter (id);
    return r != nullptr ? r->convertFrom0to1 (r->getValue()) : 0.0f;
}

bool GrainCloud::on() const { return value (P::grainMix.id) > 0.0f; }

px::GrainOctave GrainCloud::octave() const { return px::GrainOctave (juce::jlimit (0, 3, juce::roundToInt (value (P::grainOctave.id)))); }

std::vector<int> GrainCloud::steps() const
{
    const auto scale = px::GrainScale (juce::roundToInt (value (P::grainScale.id)));
    const int pitch = juce::roundToInt (value (P::grainPitch.id));
    std::vector<int> out;
    for (int st = -24; st <= 24; ++st)
        if (scale == px::GrainScale::off ? st % 12 == 0 : px::Granular::snapToScale (float (st), scale) == float (st))
            if (std::abs (pitch + st) <= 24) out.push_back (pitch + st);
    return out;
}

void GrainCloud::advance (double now)
{
    if (kind != cloud) return;
    if (reducedMotion())
    {
        // Reduced motion (D-129): a still cloud, drawn from the settings as the moving one would
        // scatter it, built again only when they change.
        juce::String key;
        for (const auto* id : { P::grainDensity.id, P::grainSpread.id, P::grainScale.id, P::grainOctave.id, P::grainPitch.id, P::grainPan.id,
                                P::grainPosition.id, P::grainReverse.id, P::grainSize.id })
            key << value (id) << "/";
        key << int (on());
        if (key == stillKey) return;
        stillKey = key;
        live.clear();
        next = 0.0;
        if (! on()) return;
        juce::Random r (3);
        const auto scale = px::GrainScale (juce::roundToInt (value (P::grainScale.id)));
        const int n = juce::jlimit (4, 24, juce::roundToInt (value (P::grainDensity.id) / 2.0f));
        for (int i = 0; i < n; ++i)
        {
            Grain g;
            g.born = now;
            g.life = 1.0e9f;
            g.semis = juce::jlimit (-24.0f, 24.0f, value (P::grainPitch.id)
                                    + px::Granular::snapToScale ((r.nextFloat() * 2.0f - 1.0f) * 24.0f * value (P::grainSpread.id) / 100.0f, scale)
                                    + px::Granular::octaveJump (octave(), r.nextDouble()));
            g.pan = (r.nextFloat() * 2.0f - 1.0f) * value (P::grainPan.id) / 100.0f;
            g.back = r.nextFloat() * value (P::grainPosition.id) / 100.0f;
            g.backwards = r.nextFloat() * 100.0f < value (P::grainReverse.id);
            live.push_back (g);
        }
        return;
    }
    if (stillKey.isNotEmpty()) { stillKey.clear(); live.clear(); }
    // New grains at the density, evenly or at random by Timing; their pitch scattered and held to
    // the scale as the engine does it, their place by Pan, their source by Reach.
    if (on() && now >= next)
    {
        const float density = juce::jmax (1.0f, value (P::grainDensity.id)), timing = value (P::grainTiming.id) / 100.0f;
        next = now + (1.0 / density) * (1.0 + (rnd.nextDouble() * 2.0 - 1.0) * timing * 0.9);
        const auto scale = px::GrainScale (juce::roundToInt (value (P::grainScale.id)));
        const float scatter = px::Granular::snapToScale ((rnd.nextFloat() * 2.0f - 1.0f) * 24.0f * value (P::grainSpread.id) / 100.0f, scale)
                            + px::Granular::octaveJump (octave(), rnd.nextDouble());
        Grain g;
        g.born = now;
        g.life = juce::jmax (0.25f, value (P::grainSize.id) * 0.005f);      // slowed down to be seen
        g.semis = juce::jlimit (-24.0f, 24.0f, value (P::grainPitch.id) + scatter);
        g.pan = (rnd.nextFloat() * 2.0f - 1.0f) * value (P::grainPan.id) / 100.0f;
        g.back = rnd.nextFloat() * value (P::grainPosition.id) / 100.0f;
        g.backwards = rnd.nextFloat() * 100.0f < value (P::grainReverse.id);
        if (live.size() < 64) live.push_back (g);
    }
    live.erase (std::remove_if (live.begin(), live.end(), [now] (const Grain& g) { return now - g.born > double (g.life); }), live.end());
}

void GrainCloud::timerCallback()
{
    advance (juce::Time::getMillisecondCounterHiRes() / 1000.0);
    if (! isShowing()) return;
    if (kind != cloud) { repaint(); return; }
    // The cloud is drawn again only while there are grains in it (and once as the last goes), or
    // when what it is drawn from changes: empty and still, it is still (D-123 part 6).
    juce::String key;
    for (const auto* id : { P::grainMix.id, P::grainSize.id, P::grainRoom.id, P::grainShape.id, P::grainFreeze.id, P::grainScale.id })
        key << value (id) << "/";
    key << int (on());
    key << "|" << stillKey;
    const bool any = ! live.empty() && ! reducedMotion();
    if (any || shownAny || key != shownKey) { shownKey = key; repaint(); }
    shownAny = any;
}

void GrainCloud::paint (juce::Graphics& g)
{
    const auto r = getLocalBounds().toFloat();
    const float w = r.getWidth(), h = r.getHeight();
    const bool frozen = value (P::grainFreeze.id) > 0.5f;
    const double now = juce::Time::getMillisecondCounterHiRes() / 1000.0;
    g.fillAll (juce::Colours::black);
    g.setColour (frozen && kind == cloud ? Colour (0xff0a1420) : Colour (0xff0b0b0e));
    g.fillRoundedRectangle (r, kind == cloud ? 6.0f : 4.0f);
    if (kind == reach)
    {
        // The last second of the sound, newest on the right (a drawing; still while frozen), and a
        // mark where each grain now playing was taken from.
        // One list of bars, drawn in one go: on Direct2D each shape drawn costs more than its size (D-123).
        juce::RectangleList<float> bars;
        for (float x = 0; x < w; x += 3)
        {
            const float a = 0.3f + 0.7f * std::abs (std::sin (x * 0.05f + (frozen || reducedMotion() ? 0.0f : float (std::fmod (now * 9.0, 6.283185307)))) * std::sin (x * 0.013f));
            bars.addWithoutMerging ({ x, h / 2 - a * 9, 2.0f, a * 18 });
        }
        g.setColour (Colour (0x40c8cad8));
        g.fillRectList (bars);
        if (source != nullptr)
            for (const auto& gr : source->grains())
            {
                g.setColour (colour::accent);
                g.fillRect (w - 4 - gr.back * (w - 8), 2.0f, 2.0f, h - 4);
            }
        g.setColour (Colour (0xff0b0b0e));
        g.fillRoundedRectangle (4, 5, 156, h - 10, 3.0f);
        text (g, "REACH BACK: THE LAST SECOND", 10, h / 2 + 1, 8, px::ui::colour::muted, juce::Justification::centredLeft, 700, 1);
        return;
    }
    g.saveState();
    juce::Path clip; clip.addRoundedRectangle (r, 6.0f); g.reduceClipRegion (clip);
    auto yOf = [&] (float st) { return h / 2 - juce::jlimit (-30.0f, 30.0f, st) / 30.0f * (h / 2 - 14); };
    for (int st : steps())
    {
        g.setColour (juce::Colours::white.withAlpha (st == 0 ? 0.22f : 0.06f));
        g.fillRect (0.0f, std::round (yOf (float (st))), w, 1.0f);
    }
    text (g, "+2 OCT", 8, yOf (24), 8, px::ui::colour::faint, juce::Justification::centredLeft, 700, 0.5f);
    text (g, "-2 OCT", 8, yOf (-24), 8, px::ui::colour::faint, juce::Justification::centredLeft, 700, 0.5f);
    text (g, "L", w / 2 - 150, h - 10, 9, px::ui::colour::faint, juce::Justification::centred, 700, 0);
    text (g, "R", w / 2 + 150, h - 10, 9, px::ui::colour::faint, juce::Justification::centred, 700, 0);
    const float mix = value (P::grainMix.id) / 100.0f, size = value (P::grainSize.id), room = value (P::grainRoom.id) / 100.0f;
    const bool clear = value (P::grainShape.id) > 0.5f;
    for (const auto& gr : live)
    {
        const float age = reducedMotion() ? 0.5f : float ((now - gr.born) / double (gr.life));
        if (age < 0.0f || age > 1.0f) continue;
        const float env = clear ? juce::jmin (1.0f, juce::jmin (age, 1.0f - age) * 6.0f) : std::sin (juce::MathConstants<float>::pi * age);
        const float x = w / 2 + gr.pan * 260.0f, y = yOf (gr.semis), len = 8.0f + size * 0.12f;
        if (room > 0.0f)
        {
            g.setColour (colour::gold.withAlpha (env * room * 0.35f));
            g.fillEllipse (x - len * 0.9f, y - len * 0.9f, len * 1.8f, len * 1.8f);
        }
        const Colour c = gr.backwards ? Colour (0xffc8a0ff) : frozen ? Colour (0xffbfe8ff) : colour::accent;
        g.setColour (c.withAlpha (env * (0.35f + 0.65f * mix)));
        g.fillRoundedRectangle (x - len / 2, y - 3, len, 6, 3.0f);
        if (gr.backwards)
        {
            juce::Path t; t.addTriangle (x - len / 2 - 5, y, x - len / 2, y - 4, x - len / 2, y + 4);
            g.fillPath (t);
        }
    }
    if (! on()) text (g, "OFF: TURN THE MIX UP", w / 2, h / 2 + 20, 12, px::ui::colour::faint, juce::Justification::centred, 700, 2);
    if (frozen) text (g, "FROZEN", w - 10, 14, 10, Colour (0xffbfe8ff), juce::Justification::centredRight, 700, 2);
    g.restoreState();
}

} // namespace px::ui
