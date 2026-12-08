#include "MetersPage.h"
#include "BandEditor.h"
#include "Console.h"
#include "ParamInfo.h"

namespace px::ui {

namespace {
using juce::Colour; using juce::Graphics; using juce::String;
constexpr float kRoot2 = 0.70710678f;
}

//==============================================================================
Goniometer::Goniometer (ParalluxProcessor& p) : proc (p)
{
    setTitle (px::param::goniometer.name);
    setDescription (px::param::goniometer.description);
    setHelpText (px::param::goniometer.description);
    proc.startMetering();
    startTimerHz (30);
}

Goniometer::~Goniometer() { proc.stopMetering(); }

juce::Point<float> Goniometer::place (float l, float r) noexcept
{
    // Mid up, side across: left to the left, right to the right.
    const float mid = (l + r) * kRoot2, side = (l - r) * kRoot2;
    return { -side, -mid };
}

void Goniometer::take()
{
    count = proc.scope (left, right);
    empty = true;
    for (int i = 0; i < count && empty; ++i) empty = left[size_t (i)] == 0.0f && right[size_t (i)] == 0.0f;
    // Turned up for a quiet mix, so the shape is seen: the loudest point near the edge, at most
    // eight times; down at once when it gets louder, up slowly when it gets quieter.
    float most = 0.0f;
    for (int i = 0; i < count; ++i)
        most = std::max ({ most, std::abs (left[size_t (i)] + right[size_t (i)]) * kRoot2, std::abs (left[size_t (i)] - right[size_t (i)]) * kRoot2 });
    const float want = juce::jlimit (1.0f, 8.0f, 0.9f / std::max (most, 1.0e-6f));
    zoom = want < zoom ? want : std::min (want, zoom * 1.03f);
}

void Goniometer::timerCallback()
{
    if (! isShowing()) return;
    take();
    if (onFrame) onFrame();
    // Drawn again while there is sound, and once as it stops.
    if (! empty || ! shownEmpty) repaint();
    shownEmpty = empty;
}

void Goniometer::paint (Graphics& g)
{
    const auto r = getLocalBounds().toFloat();
    g.setColour (Colour (0xff0b0b0e));
    g.fillRoundedRectangle (r, 6.0f);
    const float rad = std::min (r.getWidth(), r.getHeight() - 24.0f) / 2.0f - 10.0f;
    const auto c = juce::Point<float> (r.getCentreX(), r.getY() + 12.0f + rad + 10.0f);
    // The circle, the mono line straight up, and left and right at 45 degrees.
    g.setColour (juce::Colours::white.withAlpha (0.10f));
    g.drawEllipse (c.x - rad, c.y - rad, 2 * rad, 2 * rad, 1.0f);
    g.drawLine (c.x - rad, c.y, c.x + rad, c.y, 1.0f);
    g.setColour (juce::Colours::white.withAlpha (0.18f));
    g.drawLine (c.x, c.y - rad, c.x, c.y + rad, 1.0f);
    g.drawLine (c.x - rad * kRoot2, c.y - rad * kRoot2, c.x + rad * kRoot2, c.y + rad * kRoot2, 1.0f);
    g.drawLine (c.x + rad * kRoot2, c.y - rad * kRoot2, c.x - rad * kRoot2, c.y + rad * kRoot2, 1.0f);
    const Colour ink = colour::label;
    text (g, "M", c.x, c.y - rad - 8, 10, ink, juce::Justification::centred, 700);
    text (g, "L", c.x - rad * kRoot2 - 8, c.y - rad * kRoot2 - 6, 10, ink, juce::Justification::centred, 700);
    text (g, "R", c.x + rad * kRoot2 + 8, c.y - rad * kRoot2 - 6, 10, ink, juce::Justification::centred, 700);
    text (g, "GONIOMETER", r.getX() + 10, r.getY() + 12, 9, px::ui::colour::label, juce::Justification::centredLeft, 700, 1.5f);
    if (zoom > 1.05f)
        text (g, "x" + String (zoom, 1), r.getRight() - 10, r.getY() + 12, 9, px::ui::colour::faint, juce::Justification::centredRight, 700, 1);
    if (count == 0 || empty)
    {
        text (g, "WAITING FOR SOUND", c.x, r.getBottom() - 12, 9, px::ui::colour::faint, juce::Justification::centred, 700, 1.5f);
        return;
    }
    // The points as one list, drawn in one go (D-123): older ones dimmer.
    for (int half = 0; half < 2; ++half)
    {
        juce::RectangleList<float> dots;
        for (int i = half * count / 2; i < (half + 1) * count / 2; ++i)
        {
            auto p = place (left[size_t (i)], right[size_t (i)]) * (rad * zoom);
            if (p.getDistanceFromOrigin() > rad) p = p * (rad / p.getDistanceFromOrigin());
            dots.addWithoutMerging ({ c.x + p.x - 1.0f, c.y + p.y - 1.0f, 2.0f, 2.0f });
        }
        g.setColour (colour::accent.withAlpha (half == 0 ? 0.35f : 0.8f));
        g.fillRectList (dots);
    }
}

String Goniometer::describe() const
{
    if (count == 0 || empty) return "No sound";
    double mid = 0.0, side = 0.0, lean = 0.0;
    for (int i = 0; i < count; ++i)
    {
        const double l = left[size_t (i)], r = right[size_t (i)];
        mid += (l + r) * (l + r);
        side += (l - r) * (l - r);
        lean += l * l - r * r;
    }
    const double all = mid + side, power = 0.5 * all;
    const int wide = all > 0.0 ? juce::roundToInt (100.0 * side / all) : 0;
    const String where = power <= 0.0 || std::abs (lean) < 0.1 * power ? "centred" : lean > 0.0 ? "leaning left" : "leaning right";
    return String (wide) + "% side, " + where;
}

std::unique_ptr<juce::AccessibilityHandler> Goniometer::createAccessibilityHandler()
{
    struct Value final : juce::AccessibilityTextValueInterface
    {
        explicit Value (Goniometer& o) : owner (o) {}
        bool isReadOnly() const override { return true; }
        String getCurrentValueAsString() const override { return owner.describe(); }
        void setValueAsString (const String&) override {}
        Goniometer& owner;
    };
    return std::make_unique<juce::AccessibilityHandler> (*this, juce::AccessibilityRole::image, juce::AccessibilityActions {},
                                                         juce::AccessibilityHandler::Interfaces { std::make_unique<Value> (*this) });
}

//==============================================================================
WidthBars::WidthBars (ParalluxProcessor& p) : proc (p)
{
    setTitle (px::param::widthBars.name);
    setDescription (px::param::widthBars.description);
    setHelpText (px::param::widthBars.description);
    proc.startMetering();
}

WidthBars::~WidthBars() { proc.stopMetering(); }

int WidthBars::percent (int band) const
{
    return juce::jlimit (0, 100, juce::roundToInt (100.0f * proc.metered().width[size_t (juce::jlimit (0, 2, band))]));
}

bool WidthBars::quiet (int band) const
{
    const auto m = proc.metered();
    const float loudest = std::max ({ m.bandDb[0], m.bandDb[1], m.bandDb[2] });
    const float here = m.bandDb[size_t (juce::jlimit (0, 2, band))];
    return here < -80.0f || here < loudest - 30.0f;
}

String WidthBars::describe() const
{
    const auto m = proc.metered();
    auto one = [this] (int b, const char* name) { return String (name) + " " + (quiet (b) ? String ("quiet") : String (percent (b)) + "%"); };
    return one (0, "Low") + ", " + one (1, "mid") + ", " + one (2, "high") + " side. Correlation " + String (m.correlation, 2) + ", mono " + String (m.monoDb, 1) + " dB";
}

void WidthBars::tick()
{
    if (! isShowing()) return;
    // Drawn again when a figure it shows changes.
    const auto m = proc.metered();
    String now = String (m.correlation, 2) + "/" + String (m.monoDb, 1);
    for (int b = 0; b < 3; ++b) now << "/" << (quiet (b) ? -1 : percent (b));
    if (now != shown) { shown = now; repaint(); }
}

void WidthBars::paint (Graphics& g)
{
    const auto r = getLocalBounds().toFloat();
    g.setColour (Colour (0xff0b0b0e));
    g.fillRoundedRectangle (r, 6.0f);
    text (g, "WIDTH, MEASURED", r.getX() + 10, r.getY() + 12, 9, px::ui::colour::label, juce::Justification::centredLeft, 700, 1.5f);
    const char* names[] { "LOW", "MID", "HIGH" };
    const float top = r.getY() + 34.0f, bottom = r.getBottom() - 80.0f, bw = 40.0f, gap = (r.getWidth() - 3 * bw) / 4.0f;
    for (int b = 0; b < 3; ++b)
    {
        const float x = r.getX() + gap + float (b) * (bw + gap);
        const float share = float (percent (b)) / 100.0f;
        g.setColour (Colour (0xff16161a));
        g.fillRoundedRectangle (x, top, bw, bottom - top, 4.0f);
        // Half side is as wide as a plain stereo recording gets: a line there to read against.
        g.setColour (juce::Colours::white.withAlpha (0.18f));
        g.fillRect (x - 4, top + (bottom - top) * 0.5f, bw + 8, 1.0f);
        const bool hush = quiet (b);
        g.setColour (BandEditor::bandColour (b).withAlpha (hush ? 0.0f : 1.0f));
        const float h = (bottom - top - 6.0f) * share;
        if (h > 0.5f && ! hush) g.fillRoundedRectangle (x + 3, bottom - 3 - h, bw - 6, h, 3.0f);
        text (g, names[b], x + bw / 2, bottom + 12, 10, px::ui::colour::pale, juce::Justification::centred, 700, 1);
        text (g, hush ? String ("QUIET") : String (percent (b)) + "%", x + bw / 2, bottom + 28, hush ? 9.0f : 12.0f,
              hush ? px::ui::colour::faint : juce::Colours::white, juce::Justification::centred, 700, hush ? 1.0f : 0.0f);
    }
    const auto m = proc.metered();
    const Colour corr = m.correlation < 0.0f ? colour::cancel : m.correlation < 0.3f ? colour::gold : px::ui::colour::pale;
    text (g, "CORRELATION", r.getX() + 12, r.getBottom() - 34, 9, px::ui::colour::label, juce::Justification::centredLeft, 700, 1.5f);
    text (g, String (m.correlation >= 0.0f ? "+" : "") + String (m.correlation, 2), r.getRight() - 12, r.getBottom() - 34, 11, corr, juce::Justification::centredRight, 700);
    text (g, "MONO LOSS", r.getX() + 12, r.getBottom() - 14, 9, px::ui::colour::label, juce::Justification::centredLeft, 700, 1.5f);
    text (g, String (m.monoDb, 1) + " dB", r.getRight() - 12, r.getBottom() - 14, 11, m.monoDb < -3.0f ? colour::gold : px::ui::colour::pale,
          juce::Justification::centredRight, 700);
}

std::unique_ptr<juce::AccessibilityHandler> WidthBars::createAccessibilityHandler()
{
    struct Value final : juce::AccessibilityTextValueInterface
    {
        explicit Value (WidthBars& o) : owner (o) {}
        bool isReadOnly() const override { return true; }
        String getCurrentValueAsString() const override { return owner.describe(); }
        void setValueAsString (const String&) override {}
        WidthBars& owner;
    };
    return std::make_unique<juce::AccessibilityHandler> (*this, juce::AccessibilityRole::image, juce::AccessibilityActions {},
                                                         juce::AccessibilityHandler::Interfaces { std::make_unique<Value> (*this) });
}

} // namespace px::ui
