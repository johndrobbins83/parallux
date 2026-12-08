#include "TexturePage.h"
#include "UserSettings.h"
#include "Console.h"

#include <cmath>

namespace px::ui {

namespace {
namespace P = px::param;
using juce::Colour; using juce::String;
}

TextureView::TextureView (ParalluxProcessor& p, Kind k) : proc (p), kind (k)
{
    const P::Info& info = k == spectrum ? P::texSpectrum : k == history ? P::texHistory : P::texAdds;
    setTitle (info.name);
    setDescription (info.description);
    setHelpText (info.description);
    setOpaque (true);                          // its own corners: the page behind is not drawn again (D-123)
    startTimerHz (30);
}

float TextureView::value (const char* id) const
{
    auto* r = proc.state().getParameter (id);
    return r != nullptr ? r->convertFrom0to1 (r->getValue()) : 0.0f;
}

bool TextureView::on() const { return value (P::texLevel.id) > -60.5f; }
float TextureView::level() const { return on() ? (value (P::texLevel.id) + 61.0f) / 61.0f : 0.0f; }

juce::String TextureView::addsText() const
{
    if (! on()) return "OFF";
    const float o = open();
    if (o < 1.0e-3f) return "SHUT";
    return String (juce::roundToInt (value (P::texLevel.id) + 20.0f * std::log10 (o))) + " dB";
}

void TextureView::take()
{
    // The sound as it comes in, -60 dBFS (where the gate counts silence) to 0, and the bed.
    const float s = proc.textureSound();
    const float sound = s > 0.001f ? juce::jlimit (0.0f, 1.0f, 1.0f + 20.0f * std::log10 (s) / 60.0f) : 0.0f;
    past[size_t (at)] = { sound, on() ? open() : 0.0f };
    at = (at + 1) % int (past.size());
}

void TextureView::timerCallback()
{
    take();
    if (! isShowing()) return;
    // Drawn again only when what it shows changes (D-123 part 6). The noise's speckle changes ten
    // times a second while there is any; the strip moves while anything in its six seconds is not
    // nothing; the meter when its bar or its reading does.
    const float add = juce::jlimit (0.0f, 1.0f, level() * open());
    if (kind == spectrum)
    {
        const juce::String key = juce::String (int (on())) + "/" + juce::String (int (open() < 1.0e-3f)) + "/" + juce::String (value (P::texType.id))
                               + "/" + juce::String (value (P::texBand.id)) + "/" + juce::String (value (P::lowMid.id)) + "/" + juce::String (value (P::midHigh.id))
                               + "/" + juce::String (level()) + "/" + juce::String (reducedMotion() ? juce::roundToInt (add * 200.0f) : 0);
        const bool speckle = add > 0.0f && ! reducedMotion();
        if (key != shownKey || (speckle && ++ticks % 3 == 0) || speckle != shownSpeckle) { shownKey = key; shownSpeckle = speckle; repaint(); }
    }
    else if (kind == adds)
    {
        const juce::String key = addsText() + "/" + juce::String (juce::roundToInt (add * 1000.0f));
        if (key != shownKey) { shownKey = key; repaint(); }
    }
    else
    {
        bool any = false;
        for (const auto& v : past) if (v.sound > 0.0f || v.bed > 0.0f) { any = true; break; }
        const juce::String key = juce::String (level());
        if (any || shownAny || key != shownKey) { shownKey = key; repaint(); }
        shownAny = any;
    }
}

float TextureView::shapeDb (int type, int band, float f, float xo1, float xo2)
{
    float d = 0.0f;
    if (type == 1) d = -3.0f * std::log2 (f / 1000.0f);
    if (type == 2) d = f < 5000.0f ? -30.0f : 0.0f;
    if (type == 3) d = -3.0f * std::log2 (f / 1000.0f) - (f > 8000.0f ? 6.0f : 0.0f);
    if (band == 1 && f > xo1) d -= 24.0f * std::log2 (f / xo1);
    if (band == 2) d -= f < xo1 ? 24.0f * std::log2 (xo1 / f) : f > xo2 ? 24.0f * std::log2 (f / xo2) : 0.0f;
    if (band == 3 && f < xo2) d -= 24.0f * std::log2 (xo2 / f);
    if (band == 0) d += -2.0f * std::log2 (f / 500.0f);
    return d;
}

void TextureView::paint (juce::Graphics& g)
{
    const auto r = getLocalBounds().toFloat();
    const float lvl = level();
    g.fillAll (juce::Colours::black);
    if (kind == adds)
    {
        const float mh = r.getHeight() - 34.0f, add = juce::jlimit (0.0f, 1.0f, lvl * open());
        const float cx = r.getCentreX();
        text (g, "ADDS", cx, 6, 9, px::ui::colour::pale, juce::Justification::centred, 700, 1.5f);
        g.setColour (Colour (0xff16161a));
        g.fillRoundedRectangle (cx - 12, 16, 24, mh, 4.0f);
        g.setColour (colour::accent);
        g.fillRoundedRectangle (cx - 9, 19 + (mh - 6) * (1 - add), 18, (mh - 6) * add, 3.0f);
        text (g, addsText(), cx, 16 + mh + 10, 9, px::ui::colour::label, juce::Justification::centred, 600, 0.3f);
        return;
    }
    g.setColour (Colour (0xff0b0b0e));
    g.fillRoundedRectangle (r, 6.0f);
    g.saveState();
    juce::Path clip; clip.addRoundedRectangle (r, 6.0f); g.reduceClipRegion (clip);
    if (kind == spectrum)
    {
        const int type = juce::roundToInt (value (P::texType.id)), band = juce::roundToInt (value (P::texBand.id));
        const float xo1 = value (P::lowMid.id), xo2 = value (P::midHigh.id), w = r.getWidth(), h = r.getHeight();
        auto xOf = [&] (float f) { return w * std::log (f / 20.0f) / std::log (1000.0f); };
        for (float f : { 100.0f, 1000.0f, 10000.0f })
        {
            g.setColour (juce::Colours::white.withAlpha (0.08f));
            g.fillRect (std::round (xOf (f)), 0.0f, 1.0f, h);
            text (g, f < 1000.0f ? String (int (f)) : String (int (f / 1000.0f)) + "k", xOf (f) + 3, h - 9, 9, juce::Colours::white.withAlpha (0.35f), juce::Justification::centredLeft, 600, 0);
        }
        const Colour tint[] { Colour (0xfff0f0ff), Colour (0xffffaac8), Colour (0xff96dcff), Colour (0xffffd278) };
        juce::Random rnd (reducedMotion() ? 7 : int64_t (juce::Time::getMillisecondCounter() / 100));
        const float now = open();
        for (float x = 0; x < w; x += 3)
        {
            const float f = 20.0f * std::pow (1000.0f, x / w);
            const float top = juce::jlimit (0.0f, 1.0f, lvl * now * (1.0f + shapeDb (type, band, f, xo1, xo2) / 40.0f)) * (h - 22);
            for (float y = 0; y < top; y += 3)
                if (rnd.nextFloat() < 0.55f)
                {
                    g.setColour (tint[juce::jlimit (0, 3, type)].withAlpha (0.25f + 0.5f * rnd.nextFloat()));
                    g.fillRect (x, h - 18 - y, 2.0f, 2.0f);
                }
        }
        if (! on()) text (g, "OFF: TURN THE LEVEL UP", w / 2, h / 2, 12, px::ui::colour::faint, juce::Justification::centred, 700, 2);
        else if (now < 1.0e-3f) text (g, "WAITING FOR SOUND", w / 2, h / 2, 12, px::ui::colour::faint, juce::Justification::centred, 700, 2);
        const char* types[] { "WHITE", "PINK", "AIR", "TAPE" };
        const char* bands[] { "FOLLOWS THE SOUND", "LOW BAND", "MID BAND", "HIGH BAND", "FULL" };
        text (g, String (types[juce::jlimit (0, 3, type)]) + String (juce::CharPointer_UTF8 ("  \xc2\xb7  ")) + bands[juce::jlimit (0, 4, band)],
              10, 12, 9, px::ui::colour::label, juce::Justification::centredLeft, 700, 1.5f);
    }
    else
    {
        // The last six seconds, oldest at the left: the sound (grey) and the bed (orange).
        const float w = r.getWidth(), h = r.getHeight(), n = float (past.size());
        for (size_t i = 0; i < past.size(); ++i)
        {
            const auto& v = past[(size_t (at) + i) % past.size()];
            const float x = w * float (i) / n, bw = w / n + 0.5f;
            if (v.sound > 0.0f)
            {
                g.setColour (px::ui::colour::pale.withAlpha (0.2f + 0.25f * v.sound));
                g.fillRect (x, 8.0f + 22.0f * (1.0f - v.sound), bw, 22.0f * v.sound);
            }
            if (v.bed > 0.0f)
            {
                const float hh = v.bed * (h - 40) * (0.4f + 0.6f * lvl);
                g.setColour (colour::accent.withAlpha (0.75f));
                g.fillRect (x, h - 6 - hh, bw, hh);
            }
        }
        g.setColour (juce::Colours::white);
        g.fillRect (w - 2, 0.0f, 2.0f, h);
        text (g, "SOUND", 8, 19, 9, px::ui::colour::pale, juce::Justification::centredLeft, 700, 1);
        text (g, "BED", 8, h - 12, 9, colour::accent, juce::Justification::centredLeft, 700, 1);
    }
    g.restoreState();
}

} // namespace px::ui
