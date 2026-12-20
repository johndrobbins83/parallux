#include "BelowPage.h"
#include "UserSettings.h"
#include "Console.h"

#include <cmath>

namespace px::ui {

namespace {
using juce::Colour; using juce::Graphics; using juce::Rectangle; using juce::String;
namespace P = px::param;
constexpr double kLow = 20.0, kSpan = 1000.0;            // 20 Hz to 20 kHz
constexpr float kTop = 24.0f, kRange = 84.0f;            // +24 dB to -60 dB

juce::RangedAudioParameter& param (ParalluxProcessor& p, const char* id)
{
    auto* q = p.state().getParameter (id);
    jassert (q != nullptr);
    return *q;
}
float valueOf (const juce::RangedAudioParameter& q) { return q.convertFrom0to1 (q.getValue()); }
}

//==============================================================================
BelowCurve::BelowCurve (ParalluxProcessor& p) : proc (p)
{
    setTitle (P::belowCurve.name);
    setDescription (P::belowCurve.description);
    setHelpText (P::belowCurve.description);
    dots.push_back (std::make_unique<Dot> (*this, p, P::dotWeight, P::belowWeightAt.id, P::belowWeight.id, 1));
    dots.push_back (std::make_unique<Dot> (*this, p, P::dotRing, P::belowRingAt.id, P::belowRing.id, 2));
    dots.push_back (std::make_unique<Dot> (*this, p, P::dotCutoff, P::belowCutoff.id, P::belowReso.id, 0));
    dots.push_back (std::make_unique<Dot> (*this, p, P::handleTone, P::belowTone.id, nullptr, 3));
    for (auto& d : dots) addAndMakeVisible (*d);
    setOpaque (true);                          // its own corners: the page behind is not drawn again (D-123)
    startTimerHz (30);
}

BelowCurve::~BelowCurve() = default;

BelowCurve::Dot& BelowCurve::dot (int i)
{
    // Kept in the order they are drawn, the cutoff's on top; asked for by kind.
    for (auto& d : dots) if (d->kind == i) return *d;
    return *dots.front();
}

px::SubterraneanParams BelowCurve::now() const { return proc.settings().below.settings(); }

px::SubterraneanParams BelowCurve::deep() const
{
    auto b = proc.settings().below;
    px::Depths::add (b, 1.0f);
    return b.settings();
}

px::SubterraneanParams BelowCurve::own() const
{
    px::Below b;
    b.place = proc.settings().below.place;
    return b.settings();
}

float BelowCurve::db (double f, const px::SubterraneanParams& s)
{
    const double fc = std::max (1.0, double (s.cutoff)), n = 2.0 * std::clamp (s.slope, 1, 4);
    const double oct = std::log2 (f / fc), reso = std::clamp (double (s.reso), 0.0, 2.5), ring = std::clamp (double (s.ring), 0.0, 2.0);
    double c = -10.0 * std::log10 (1.0 + std::pow (f / fc, 2.0 * n)) + reso * 9.0 * std::exp (-oct * oct / (2.0 * 0.16 * 0.16));
    c += s.weight / (1.0 + std::pow (f / std::max (1.0, double (s.weightHz)), 2.0));
    const double ro = std::log2 (f / std::max (1.0, double (s.ringHz)));
    c += ring * 12.0 * std::exp (-ro * ro / (2.0 * 0.07 * 0.07));
    c += -10.0 * std::log10 (1.0 + std::pow (f / std::max (1.0, double (s.lastHz)), 4.0));
    return float (std::max (-60.0, c));
}

float BelowCurve::xOf (double hz) const { return float (getWidth()) * float (std::log (hz / kLow) / std::log (kSpan)); }
double BelowCurve::hzAt (float x) const { return kLow * std::pow (kSpan, double (x) / std::max (1.0, double (getWidth()))); }
float BelowCurve::yOf (double d) const { return float (getHeight()) * (kTop - float (d)) / kRange; }
double BelowCurve::dbAt (float y) const { return double (kTop) - double (y) / std::max (1.0, double (getHeight())) * double (kRange); }

void BelowCurve::resized() { place(); }

void BelowCurve::place()
{
    const auto s = now();
    const float w = float (getWidth()), h = float (getHeight());
    auto at = [&] (Dot& d, double hz, double v)
    {
        const float x = juce::jlimit (8.0f, w - 8.0f, xOf (hz)), y = juce::jlimit (8.0f, h - 8.0f, yOf (v));
        d.setBounds (juce::roundToInt (x) - 12, juce::roundToInt (y) - 12, 24, 24);
    };
    at (dot (0), s.cutoff, db (s.cutoff, s));
    at (dot (1), s.weightHz, s.weight);
    at (dot (2), s.ringHz, db (s.ringHz, s));
    const float tx = juce::jlimit (8.0f, w - 8.0f, xOf (s.lastHz));
    dot (3).setBounds (juce::roundToInt (tx) - 10, getHeight() - 28, 20, 28);
}

void BelowCurve::timerCallback()
{
    if (! isShowing()) return;
    const bool still = reducedMotion();
    if (! still) ++ticks;
    const auto n = now(), d = deep();
    const bool w = proc.settings().below.place == px::Place::Underwater;
    // The curves glide to where they are going, so a change of place is seen.
    auto glide = [this, still] (px::SubterraneanParams& shown, const px::SubterraneanParams& to)
    {
        if (first || still) { shown = to; return; }
        const float k = 0.16f;
        auto mix = [k] (float& a, float b) { a = std::abs (b - a) < 1.0e-4f * std::max (1.0f, std::abs (b)) ? b : a + (b - a) * k; };
        auto mixLog = [k] (float& a, float b) { a = std::abs (b - a) < 1.0e-3f * b ? b : a * std::pow (b / a, k); };
        mixLog (shown.cutoff, to.cutoff); mixLog (shown.weightHz, to.weightHz); mixLog (shown.ringHz, to.ringHz); mixLog (shown.lastHz, to.lastHz);
        mix (shown.reso, to.reso); mix (shown.weight, to.weight); mix (shown.ring, to.ring); mix (shown.leak, to.leak);
        shown.slope = to.slope;
    };
    auto same = [] (const px::SubterraneanParams& a, const px::SubterraneanParams& b)
    {
        return a.cutoff == b.cutoff && a.weightHz == b.weightHz && a.ringHz == b.ringHz && a.lastHz == b.lastHz && a.reso == b.reso
            && a.weight == b.weight && a.ring == b.ring && a.leak == b.leak && a.slope == b.slope;
    };
    const auto wasNow = shownNow, wasDeep = shownDeep;
    const bool wasFirst = first, wasWater = water;
    glide (shownNow, n);
    glide (shownDeep, d);
    first = false;
    water = w;
    // Scoop's own marks, when one has moved by enough to be seen.
    bool marked = false;
    for (std::size_t k = 0; k < scoops.size(); ++k)
    {
        const auto d = proc.scooped (int (k));
        if (d.hz == scoops[k].hz && std::abs (d.db - scoops[k].db) < 0.25f) continue;
        scoops[k] = d;
        marked = true;
    }
    // Drawn again only while something on it moves: the curves gliding, a change of place, or the
    // bubbles of the deep sea. Earth, settled, is still (D-123 part 6).
    if (wasFirst || marked || (w && ! still) || w != wasWater || ! same (wasNow, shownNow) || ! same (wasDeep, shownDeep))
    {
        place();
        repaint();
    }
}

void BelowCurve::paint (Graphics& g)
{
    if (first) { shownNow = now(); shownDeep = deep(); water = proc.settings().below.place == px::Place::Underwater; first = false; }
    const auto r = getLocalBounds().toFloat();
    const float w = r.getWidth(), h = r.getHeight();
    g.fillAll (juce::Colours::black);                  // the page, at its corners
    g.saveState();
    juce::Path clip; clip.addRoundedRectangle (r, 6.0f); g.reduceClipRegion (clip);
    g.setGradientFill (juce::ColourGradient (water ? Colour (0xff0b2c48) : Colour (0xff2a1a10), 0, 0, water ? Colour (0xff030e1a) : Colour (0xff0c0705), 0, h, false));
    g.fillRect (r);
    // The place itself: grains of earth, or bubbles rising.
    juce::Random rnd (water ? 9 : 5);
    for (int i = 0; i < 70; ++i)
    {
        const float x = rnd.nextFloat() * w, speed = 0.2f + rnd.nextFloat() * 0.5f, phase = rnd.nextFloat() * h;
        if (! water)
        {
            g.setColour (rnd.nextFloat() < 0.5f ? Colour (0x5a785032) : Colour (0x803c2819));
            g.fillRect (std::round (x / 3) * 3, std::round (rnd.nextFloat() * h / 3) * 3, 3.0f, 3.0f);
        }
        else if (i < 26)
        {
            const float y = h - std::fmod (float (ticks) * speed + phase, h);
            g.setColour (Colour (0x5aa0dcff));
            g.fillRect (std::round (x + 2.0f * std::sin ((float (ticks) + phase) / 20.0f)), std::round (y), 2.0f, 2.0f);
        }
    }
    for (double f : { 50.0, 100.0, 200.0, 500.0, 1000.0, 2000.0, 5000.0, 10000.0 })
    {
        const float x = std::round (xOf (f));
        g.setColour (juce::Colours::white.withAlpha (0.07f));
        g.fillRect (x, 0.0f, 1.0f, h);
        text (g, f < 1000.0 ? String (int (f)) : String (int (f / 1000.0)) + "k", x + 3, h - 9, 9, juce::Colours::white.withAlpha (0.35f), juce::Justification::centredLeft, 700);
    }
    const float dashes[] { 4.0f, 4.0f };
    g.setColour (juce::Colours::white.withAlpha (0.35f));
    g.drawDashedLine ({ 0.0f, yOf (0.0), w, yOf (0.0) }, dashes, 2, 1.0f);
    text (g, "0 dB  LAND", w - 6, yOf (0.0) - 8, 9, juce::Colours::white.withAlpha (0.5f), juce::Justification::centredRight, 700, 0.5f);

    const Colour col = water ? Colour (0xff60d0f0) : Colour (0xffe0a050), deepCol = water ? Colour (0xff60f0dc) : Colour (0xffff5a3c);
    auto line = [&] (const px::SubterraneanParams& s)
    {
        juce::Path p;
        for (float x = 0.0f; x <= w; x += 2.0f)
        {
            const float y = yOf (db (hzAt (x), s));
            if (x == 0.0f) p.startNewSubPath (x, y); else p.lineTo (x, y);
        }
        return p;
    };
    {
        const float deepDash[] { 5.0f, 4.0f };
        juce::Path dashed;
        juce::PathStrokeType (1.5f).createDashedStroke (dashed, line (shownDeep), deepDash, 2);
        g.setColour (deepCol.withAlpha (0.8f));
        g.fillPath (dashed);
    }
    auto body = line (shownNow), fill = body;
    fill.lineTo (w, h); fill.lineTo (0.0f, h); fill.closeSubPath();
    g.setColour (col.withAlpha (0.22f));
    g.fillPath (fill);
    g.setColour (col);
    g.strokePath (body, juce::PathStrokeType (2.5f));
    // What Scoop turns down as it plays: a bite out of the curve at each note.
    for (std::size_t k = 0; k < scoops.size(); ++k)
    {
        const auto d = scoops[k] = proc.scooped (int (k));
        if (d.hz <= 0.0) continue;
        const float x = xOf (d.hz), y = yOf (db (d.hz, shownNow)), deepTo = yOf (double (db (d.hz, shownNow)) - 2.0 * double (d.db));
        if (y > h - 4.0f) continue;
        juce::Path bite;
        bite.addTriangle (x - 6.0f, y, x + 6.0f, y, x, std::min (h, deepTo + 2.0f));
        g.setColour (juce::Colours::white.withAlpha (0.9f));
        g.fillPath (bite);
    }
    // The leak: the whisper at 2 to 4 kHz, a small dotted hump of its own.
    if (shownNow.leak > 0.01f)
    {
        auto lk = [&] (double f) { const double lo = std::log2 (f / 2830.0); return 20.0 * std::log10 (double (shownNow.leak) * 0.035) - 6.0 * lo * lo / 0.25; };
        juce::Path hump;
        hump.startNewSubPath (xOf (1000.0), h);
        for (double f = 1000.0; f <= 8000.0; f *= 1.05) hump.lineTo (xOf (f), yOf (std::max (-60.0, lk (f))));
        hump.lineTo (xOf (8000.0), h);
        hump.closeSubPath();
        g.setColour (col.withAlpha (0.18f));
        g.fillPath (hump);
        const float dots2[] { 2.0f, 3.0f };
        juce::Path dotted;
        juce::PathStrokeType (1.5f).createDashedStroke (dotted, hump, dots2, 2);
        g.setColour (col.withAlpha (0.8f));
        g.fillPath (dotted);
        text (g, "LEAK", xOf (2830.0), yOf (lk (2830.0)) - 9, 9, col, juce::Justification::centred, 700, 1);
    }
    text (g, water ? "DEEP SEA" : "UNDERWORLD", 12, yOf (db (30.0, shownDeep)) - 10, 9, deepCol, juce::Justification::centredLeft, 700, 1.5f);
    text (g, water ? "UNDERWATER" : "UNDERGROUND", 12, yOf (db (30.0, shownNow)) + 12, 9, col, juce::Justification::centredLeft, 700, 1.5f);
    // The dots' names.
    const auto o = own(), s = now();
    const bool noWeight = s.weight == 0.0f && valueOf (*dot (1).yParam) == 0.0f, noRing = o.ring == 0.0f && valueOf (*dot (2).yParam) == 0.0f;
    auto name = [&] (Dot& d, const char* n, bool below, bool dim)
    {
        const auto c = d.getBounds().toFloat().getCentre();
        text (g, n, c.x, below ? c.y + 16 : c.y - 15, 9, juce::Colours::white.withAlpha (dim ? 0.4f : 1.0f), juce::Justification::centred, 700, 1);
    };
    name (dot (1), "WEIGHT", false, noWeight);
    name (dot (2), "RING", true, noRing);
    name (dot (0), "CUTOFF", false, false);
    text (g, "TONE", float (dot (3).getBounds().getCentreX()), float (dot (3).getY()) - 6, 8, px::ui::colour::pale, juce::Justification::centred, 700, 1);
    g.restoreState();
}

//==============================================================================
BelowCurve::Dot::Dot (BelowCurve& o, ParalluxProcessor& p, const P::Info& spoken, const char* xId, const char* yId, int k)
    : xParam (param (p, xId)), yParam (yId != nullptr ? &param (p, yId) : nullptr), kind (k), owner (o),
      xAttach (xParam, [this] (float) { owner.place(); owner.repaint(); })
{
    if (yParam != nullptr)
        yAttach = std::make_unique<juce::ParameterAttachment> (*yParam, [this] (float) { owner.place(); owner.repaint(); });
    setTitle (spoken.name);
    setDescription (spoken.description);
    setHelpText (spoken.description);
    setComponentID (xId);
    if (yId != nullptr) getProperties().set ("also", String (yId));     // the setting it moves up and down
    setWantsKeyboardFocus (true);
    setRepaintsOnMouseActivity (true);
    setMouseCursor (kind == 3 ? juce::MouseCursor::LeftRightResizeCursor : juce::MouseCursor::DraggingHandCursor);
}

BelowCurve::Dot::~Dot()
{
    if (dragging) { xAttach.endGesture(); if (yAttach) yAttach->endGesture(); }
}

void BelowCurve::Dot::paint (Graphics& g)
{
    const auto c = getLocalBounds().toFloat().getCentre();
    const bool hot = isMouseOverOrDragging() || hasKeyboardFocus (false);
    if (kind == 3)
    {
        const float ty = float (getHeight()) - 4.0f;
        juce::Path t; t.addTriangle (c.x, ty - 12.0f, c.x - 7.0f, ty, c.x + 7.0f, ty);
        g.setColour (hot ? juce::Colours::white : px::ui::colour::pale);
        g.fillPath (t);
        return;
    }
    const auto s = owner.now(), o = owner.own();
    const bool dim = (kind == 1 && s.weight == 0.0f && valueOf (*yParam) == 0.0f) || (kind == 2 && o.ring == 0.0f && valueOf (*yParam) == 0.0f);
    const float r = hot ? 9.0f : 7.0f;
    g.setColour ((kind == 0 ? colour::accent : px::ui::colour::pale).withAlpha (dim ? 0.4f : 1.0f));
    g.fillEllipse (c.x - r, c.y - r, 2 * r, 2 * r);
    g.setColour (juce::Colours::black.withAlpha (dim ? 0.4f : 1.0f));
    g.drawEllipse (c.x - r, c.y - r, 2 * r, 2 * r, 2.5f);
}

void BelowCurve::Dot::moveTo (juce::Point<float> at)
{
    const auto o = owner.own();
    const double hz = owner.hzAt (at.x), d = owner.dbAt (at.y);
    auto setX = [this] (float v) { const auto& r = xParam.getNormalisableRange(); v = juce::jlimit (r.start, r.end, v); dragging ? xAttach.setValueAsPartOfGesture (v) : xAttach.setValueAsCompleteGesture (v); };
    auto setY = [this] (float v) { if (yParam == nullptr) return; const auto& r = yParam->getNormalisableRange(); v = juce::jlimit (r.start, r.end, v); dragging ? yAttach->setValueAsPartOfGesture (v) : yAttach->setValueAsCompleteGesture (v); };
    switch (kind)
    {
        case 0:
            setX (float (std::log2 (hz / o.cutoff)));
            setY (float ((d + 3.0) / 9.0 * 100.0 - o.reso * 100.0));
            break;
        case 1:
            setX (float (std::log2 (hz / o.weightHz)));
            setY (float (d - o.weight));
            break;
        case 2:
        {
            setX (float (std::log2 (hz / o.ringHz)));
            auto s = owner.now();
            s.ring = 0.0f;
            setY (float ((d - double (db (s.ringHz, s))) / 12.0 * 100.0 - o.ring * 100.0));
            break;
        }
        default:
            setX (float (std::log2 (hz / o.lastHz)));
    }
}

void BelowCurve::Dot::mouseDown (const juce::MouseEvent&)
{
    dragging = true;
    xAttach.beginGesture();
    if (yAttach) yAttach->beginGesture();
}

void BelowCurve::Dot::mouseDrag (const juce::MouseEvent& e)
{
    // Where the pointer is on the curve: the dot goes there.
    auto at = e.getEventRelativeTo (&owner).position;
    if (kind == 3) at.y = 0.0f;
    moveTo (at);
}

void BelowCurve::Dot::mouseUp (const juce::MouseEvent&)
{
    if (! std::exchange (dragging, false)) return;
    xAttach.endGesture();
    if (yAttach) yAttach->endGesture();
}

void BelowCurve::Dot::mouseDoubleClick (const juce::MouseEvent&)
{
    if (std::exchange (dragging, false)) { xAttach.endGesture(); if (yAttach) yAttach->endGesture(); }
    xAttach.setValueAsCompleteGesture (xParam.convertFrom0to1 (xParam.getDefaultValue()));
    if (yAttach) yAttach->setValueAsCompleteGesture (yParam->convertFrom0to1 (yParam->getDefaultValue()));
}

void BelowCurve::Dot::nudge (juce::RangedAudioParameter& q, int steps)
{
    const auto& r = q.getNormalisableRange();
    const float to = juce::jlimit (r.start, r.end, valueOf (q) + float (steps) * (r.end - r.start) / 40.0f);
    if (&q == &xParam) xAttach.setValueAsCompleteGesture (to); else if (yAttach) yAttach->setValueAsCompleteGesture (to);
}

bool BelowCurve::Dot::keyPressed (const juce::KeyPress& k)
{
    if (k == juce::KeyPress::leftKey || k == juce::KeyPress::rightKey) { nudge (xParam, k == juce::KeyPress::rightKey ? 1 : -1); return true; }
    if (yParam != nullptr && (k == juce::KeyPress::upKey || k == juce::KeyPress::downKey)) { nudge (*yParam, k == juce::KeyPress::upKey ? 1 : -1); return true; }
    return false;
}

std::unique_ptr<juce::AccessibilityHandler> BelowCurve::Dot::createAccessibilityHandler()
{
    struct Value final : juce::AccessibilityValueInterface
    {
        explicit Value (Dot& d) : dot (d) {}
        bool isReadOnly() const override { return false; }
        double getCurrentValue() const override { return double (valueOf (dot.xParam)); }
        void setValue (double v) override { dot.xAttach.setValueAsCompleteGesture (float (v)); }
        String getCurrentValueAsString() const override
        {
            return dot.xParam.getCurrentValueAsText() + (dot.yParam != nullptr ? ", " + dot.yParam->getCurrentValueAsText() : String());
        }
        void setValueAsString (const String& s) override { setValue (dot.xParam.convertFrom0to1 (dot.xParam.getValueForText (s))); }
        AccessibleValueRange getRange() const override
        {
            const auto& r = dot.xParam.getNormalisableRange();
            return { { double (r.start), double (r.end) }, double (r.interval) };
        }
        Dot& dot;
    };
    return std::make_unique<juce::AccessibilityHandler> (*this, juce::AccessibilityRole::slider, juce::AccessibilityActions {},
                                                         juce::AccessibilityHandler::Interfaces { std::make_unique<Value> (*this) });
}

} // namespace px::ui
