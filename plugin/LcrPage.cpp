#include "LcrPage.h"
#include "UserSettings.h"
#include "Console.h"

#include <cmath>

namespace px::ui {

namespace {
namespace P = px::param;
namespace C = px::ui::colour;
using juce::Colour; using juce::String;
constexpr float kSpan = 3.0f;                   // seconds the echoes are drawn over
}

LcrView::LcrView (ParalluxProcessor& p, Kind k) : proc (p), kind (k)
{
    const P::Info& info = k == echoes ? P::lcrEchoes : P::lcrShimmer;
    setTitle (info.name);
    setDescription (info.description);
    setHelpText (info.description);
    setOpaque (true);                          // its own corners: the page behind is not drawn again (D-123)
    startTimerHz (30);
}

float LcrView::value (const char* id) const
{
    auto* r = proc.state().getParameter (id);
    return r != nullptr ? r->convertFrom0to1 (r->getValue()) : 0.0f;
}

void LcrView::timerCallback()
{
    if (! isShowing()) return;
    // With something sent, the line runs and the passes twinkle. With nothing sent the view holds
    // still, dimmed, and is drawn again only when what it is drawn from changes (D-123 part 6).
    if (sent() && ! reducedMotion()) { shownKey.clear(); repaint(); return; }
    juce::String key;
    key << silence() << "|";
    if (kind == echoes) for (const auto& e : echoList()) key << e.at << "," << e.side << "," << e.level << "," << e.dark << ";";
    else { key << proc.settings().shimmer.interval << ":"; for (const auto& p : passes()) key << p.semitones << "," << p.level << ";"; }
    if (key != shownKey) { shownKey = key; repaint(); }
}

bool LcrView::sent() const
{
    return silence().isEmpty();
}

juce::String LcrView::silence() const
{
    // As it is heard: with what the Axis and the front panel bring.
    const auto p = proc.settings().onAxis();
    const auto& a = kind == echoes ? p.echo : p.halo;
    const String name = kind == echoes ? "DELAY" : "SHIMMER";
    if (kind == echoes ? p.echoOfGrains() : p.haloOfGrains()) return {};     // the grains' own send (D-190)
    if (! px::Params::any (a)) return "SILENT: TURN UP " + name;
    if (kind == echoes ? ! p.echoHeard() : ! p.haloHeard()) return "SILENT: TURN UP SEND";
    const auto s = proc.signal();
    if (a.centre <= 0.0f && s.monoInput && s.level > 0.0f) return "MONO SOUND: TURN UP " + name + " CENTRE";
    return {};
}

std::vector<LcrView::Echo> LcrView::echoList() const
{
    const auto d = proc.settings().delay;
    const float sec = juce::jmax (0.01f, d.seconds);
    // The first echo starts on the side that sends more; each one after crosses as far as Ping-Pong.
    const float start = value (P::echoL.id) >= value (P::echoR.id) ? -1.0f : 1.0f;
    const float dark = juce::jlimit (0.0f, 1.0f, std::log (d.tone / 1000.0f) / std::log (20.0f));
    std::vector<Echo> out;
    int n = 0;
    for (float at = sec; at < kSpan; at += sec, ++n)
    {
        const float level = std::pow (d.feedback, float (n));
        if (level < 0.02f) break;
        const float side = juce::jlimit (-1.0f, 1.0f, (n % 2 ? -start : start) * d.pingpong + d.pan) * (d.width / 2.0f + 0.5f) * 0.9f;
        out.push_back ({ at, side, level, juce::jlimit (0.15f, 1.0f, 1.0f - float (n) * (1.0f - dark) * 0.25f) });
    }
    return out;
}

std::vector<LcrView::Pass> LcrView::passes() const
{
    const auto s = proc.settings().shimmer;
    std::vector<Pass> out;
    for (int n = 0; n < 7; ++n)
    {
        const float lv = s.amount * std::pow (s.feedback + 0.1f, float (n));
        if (lv < 0.03f) break;
        out.push_back ({ s.interval * (n + 1), lv });
    }
    return out;
}

void LcrView::paint (juce::Graphics& g)
{
    const auto r = getLocalBounds().toFloat();
    const float w = r.getWidth(), h = r.getHeight();
    g.fillAll (juce::Colours::black);
    g.setColour (Colour (0xff0b0b0e));
    g.fillRoundedRectangle (r, 6.0f);
    const bool any = sent();
    // Still when nothing is sent; with reduced motion, every echo lit and no line running (D-129).
    const bool still = reducedMotion();
    const double now = any && ! still ? juce::Time::getMillisecondCounterHiRes() / 1000.0 : 0.0;
    if (kind == echoes)
    {
        text (g, "ECHOES", 10, 12, 9, px::ui::colour::label, juce::Justification::centredLeft, 700, 1.5f);
        text (g, "L", w - 10, h / 2 + 6 - 30, 10, px::ui::colour::muted, juce::Justification::centredRight, 700, 0);
        text (g, "R", w - 10, h / 2 + 6 + 30, 10, px::ui::colour::muted, juce::Justification::centredRight, 700, 0);
        // A line runs across every three seconds; each echo lights as it passes.
        const float ph = float (std::fmod (now, double (kSpan)));
        for (const auto& e : echoList())
        {
            const float x = 20 + e.at / kSpan * (w - 40), y = h / 2 + 6 - e.side * 30, rad = 3 + 6 * e.level;
            const Colour c ((juce::uint8) juce::roundToInt (255 * e.dark), (juce::uint8) juce::roundToInt (160 * e.dark + 40), (juce::uint8) juce::roundToInt (80 * e.dark + 20));
            g.setColour (c.withAlpha ((any ? 1.0f : 0.3f) * (ph >= e.at || still ? 1.0f : 0.3f)));
            g.fillEllipse (x - rad, y - rad, 2 * rad, 2 * rad);
        }
        if (! still)
        {
            g.setColour (juce::Colours::white.withAlpha (0.4f));
            g.fillRect (20 + ph / kSpan * (w - 40), 20.0f, 1.0f, h - 26);
        }
        if (! any) text (g, silence(), w / 2, h / 2 + 6, 10, C::gold, juce::Justification::centred, 700, 1.0f);
        return;
    }
    const int step = proc.settings().shimmer.interval;
    text (g, "SHIMMER  " + String (step > 0 ? "+" : "") + String (step) + " ST", 10, 12, 9, px::ui::colour::label, juce::Justification::centredLeft, 700, 1.5f);
    int n = 0;
    for (const auto& p : passes())
    {
        const float y = h - 18 - juce::jlimit (0.0f, 1.0f, (float (p.semitones) + 24.0f) / 96.0f) * (h - 34), x = 12.0f + float (n) * 33.0f;
        const float a = (any ? 1.0f : 0.3f) * (0.4f + 0.6f * p.level);
        g.setColour (Colour (0xffbfe8ff).withAlpha (a));
        g.fillRoundedRectangle (x, y - 3, 30, 6, 3.0f);
        for (int k = 0; k < 4; ++k)
        {
            const float tw = float (std::fmod (now * 7.5 + n * 3 + k * 7, 10.0));
            if (tw < 3 && ! still) g.fillRect (x + float (k) * 8, y - 8 - tw * 2, 2.0f, 2.0f);
        }
        ++n;
    }
    if (! any) text (g, silence(), w / 2, h - 18, 10, C::gold, juce::Justification::centred, 700, 1.0f);
}

} // namespace px::ui
