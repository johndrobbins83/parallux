#include "EqPanel.h"

#include <cmath>

namespace px::ui {

namespace {
namespace P = px::param;
using juce::Colour; using juce::Graphics; using juce::Rectangle; using juce::String;
constexpr int kBands = px::Eq::kBands;
constexpr float kInset = 14.0f, kReach = 18.0f;          // dB from the middle to an edge
constexpr float kFloorDb = -78.0f, kRangeDb = 80.0f;     // of the sound behind it

String gainText (float v) { return (v > 0.0f ? "+" : "") + String (v, 1) + " dB"; }
String hzText (float v) { return v < 1000.0f ? String (juce::roundToInt (v)) + " Hz" : String (v / 1000.0f, v < 10000.0f ? 2 : 1) + " kHz"; }
bool same (const px::EqSettings& a, const px::EqSettings& b)
{
    if (a.on != b.on) return false;
    for (int i = 0; i < kBands; ++i)
        if (a.band[i].on != b.band[i].on || a.band[i].hz != b.band[i].hz || a.band[i].db != b.band[i].db || a.band[i].octaves != b.band[i].octaves || a.band[i].slope != b.band[i].slope) return false;
    return true;
}

// In place, radix 2; the size a power of two.
void fft (std::vector<float>& re, std::vector<float>& im)
{
    const int n = int (re.size());
    for (int i = 1, j = 0; i < n; ++i)
    {
        int bit = n >> 1;
        for (; j & bit; bit >>= 1) j ^= bit;
        j ^= bit;
        if (i < j) { std::swap (re[size_t (i)], re[size_t (j)]); std::swap (im[size_t (i)], im[size_t (j)]); }
    }
    static const std::vector<float> turn = []
    {
        std::vector<float> t; t.resize (size_t (px::EqTap::kSize));             // cosines, then sines
        const int half = px::EqTap::kSize / 2;
        for (int k = 0; k < half; ++k)
        {
            const double a = -2.0 * juce::MathConstants<double>::pi * k / px::EqTap::kSize;
            t[size_t (k)] = float (std::cos (a)); t[size_t (half + k)] = float (std::sin (a));
        }
        return t;
    }();
    const int half = px::EqTap::kSize / 2;
    for (int len = 2; len <= n; len <<= 1)
        for (int k = 0, step = px::EqTap::kSize / len; k < len / 2; ++k)
        {
            const float c = turn[size_t (k * step)], s = turn[size_t (half + k * step)];
            for (int i = k; i < n; i += len)
            {
                const size_t a = size_t (i), b = size_t (i + len / 2);
                const float x = re[b] * c - im[b] * s, y = re[b] * s + im[b] * c;
                re[b] = re[a] - x; im[b] = im[a] - y; re[a] += x; im[a] += y;
            }
        }
}

PanelButton::Face pill (std::function<String()> name, std::function<Colour()> lit, std::function<bool()> on)
{
    return [name, lit, on] (Graphics& g, Rectangle<float> r, bool over, bool down, bool)
    {
        const bool is = on && on();
        g.setColour (is ? lit() : down ? Colour (0xff3a3a42) : over ? Colour (0xff2e2e34) : Colour (0xff18181c));
        g.fillRoundedRectangle (r, 5.0f);
        g.setColour (juce::Colours::white.withAlpha (0.18f));
        g.drawRoundedRectangle (r.reduced (0.5f), 5.0f, 1.0f);
        text (g, name(), r.getCentreX(), r.getCentreY() + 1, 10, is ? Colour (0xff111111) : colour::bright, juce::Justification::centred, 700, 0.8f);
    };
}
} // namespace

const std::array<EqBandInfo, std::size_t (px::Eq::kBands)>& eqBands()
{
    static const std::array<EqBandInfo, std::size_t (px::Eq::kBands)> all { {
        { "LOW CUT",    &P::eqLowCutOn,    &P::eqLowCutHz,    nullptr,           nullptr,       &P::eqLowCutSlope,  &P::eqPick_lowCut,    Colour (0xffff8f7a) },
        { "LOW SHELF",  &P::eqLowShelfOn,  &P::eqLowShelfHz,  &P::eqLowShelfDb,  nullptr,       nullptr,            &P::eqPick_lowShelf,  Colour (0xfff0b32c) },
        { "BELL 1",     &P::eqBell1On,     &P::eqBell1Hz,     &P::eqBell1Db,     &P::eqBell1Oct, nullptr,           &P::eqPick_bell1,     Colour (0xff7fdc8f) },
        { "BELL 2",     &P::eqBell2On,     &P::eqBell2Hz,     &P::eqBell2Db,     &P::eqBell2Oct, nullptr,           &P::eqPick_bell2,     Colour (0xff5fd3d3) },
        { "HIGH SHELF", &P::eqHighShelfOn, &P::eqHighShelfHz, &P::eqHighShelfDb, nullptr,       nullptr,            &P::eqPick_highShelf, Colour (0xff6cb2ff) },
        { "HIGH CUT",   &P::eqHighCutOn,   &P::eqHighCutHz,   nullptr,           nullptr,       &P::eqHighCutSlope, &P::eqPick_highCut,   Colour (0xffc3a3ff) } } };
    return all;
}

//==============================================================================
EqGraph::EqGraph (ParalluxProcessor& p) : proc (p)
{
    setTitle (P::eqGraph.name);
    setDescription (P::eqGraph.description);
    setHelpText (P::eqGraph.description);
    setOpaque (true);
    for (int b = 0; b < kBands; ++b)
    {
        dots.push_back (std::make_unique<Dot> (*this, b));
        addAndMakeVisible (*dots.back());
    }
    const size_t n = size_t (px::EqTap::kSize);
    real.resize (n); imag.resize (n); window.resize (n);
    // Hann, so that a full-scale tone reads 0 dB.
    for (size_t i = 0; i < n; ++i) window[i] = float (2.0 / double (n) * (1.0 - std::cos (2.0 * juce::MathConstants<double>::pi * double (i) / double (n))));
    set = proc.eqSettings();
}

EqGraph::~EqGraph() = default;

float EqGraph::xOf (float hz) const { return kInset + (float (getWidth()) - 2 * kInset) * std::log (hz / 20.0f) / std::log (1000.0f); }
float EqGraph::hzAt (float x) const { return 20.0f * std::pow (1000.0f, (x - kInset) / (float (getWidth()) - 2 * kInset)); }
float EqGraph::yOf (float db) const { const float h = float (getHeight()) - 18.0f; return h / 2 - db * (h / 2) / kReach; }
float EqGraph::dbAt (float y) const { const float h = float (getHeight()) - 18.0f; return (h / 2 - y) * kReach / (h / 2); }

void EqGraph::choose (int b)
{
    band = juce::jlimit (0, kBands - 1, b);
    dots[size_t (band)]->toFront (false);            // of two on one spot, the chosen
    rebuild();
    repaint();
    if (onChange) onChange();
}

void EqGraph::refresh()
{
    const auto now = proc.eqSettings();
    const double r = proc.getSampleRate() > 0.0 ? proc.getSampleRate() : 48000.0;
    if (same (now, set) && r == rate) return;
    set = now; rate = r;
    place();
    rebuild();
    repaint();
    if (onChange) onChange();
}

void EqGraph::put (const P::Info* i, float value)
{
    if (i == nullptr) return;
    auto& q = param (*i);
    const float to = q.convertTo0to1 (value);
    if (to == q.getValue()) return;
    q.beginChangeGesture(); q.setValueNotifyingHost (to); q.endChangeGesture();
}

void EqGraph::wider (int b, int steps)
{
    const auto& k = eqBands()[size_t (b)];
    const auto now = proc.eqSettings().band[b];
    if (k.octaves != nullptr) { proc.wake (k.octaves->id); put (k.octaves, juce::jlimit (px::Eq::kNarrowest, px::Eq::kWidest, now.octaves * std::pow (1.12f, float (steps)))); }
    else if (k.slope != nullptr) { proc.wake (k.slope->id); put (k.slope, float (juce::jlimit (0, 2, now.slope + (steps > 0 ? 1 : -1)))); }
    refresh();
}

void EqGraph::back (int b)
{
    const auto& k = eqBands()[size_t (b)];
    for (const auto* i : { k.on, k.hz, k.db, k.octaves, k.slope })
        if (i != nullptr) put (i, param (*i).convertFrom0to1 (param (*i).getDefaultValue()));
    refresh();
}

void EqGraph::flip (int b)
{
    const auto& k = eqBands()[size_t (b)];
    const bool to = ! proc.eqSettings().band[b].on;
    put (k.on, to ? 1.0f : 0.0f);
    if (to) put (&P::eqOn, 1.0f);
    refresh();
}

String EqGraph::words (int b) const
{
    const auto& k = eqBands()[size_t (b)];
    const auto& s = set.band[b];
    String t = s.on ? String() : String ("off, ");
    t << hzText (s.hz);
    if (k.db != nullptr) t << ", " << gainText (s.db);
    if (k.octaves != nullptr) t << ", " << String (s.octaves, 2) << " octaves wide";
    if (k.slope != nullptr) t << ", " << (s.slope == 0 ? "12" : s.slope == 1 ? "24" : "48") << " dB an octave";
    return t;
}

void EqGraph::place()
{
    for (int b = 0; b < kBands; ++b)
        dots[size_t (b)]->setBounds (Rectangle<int> (24, 24).withCentre (juce::Point<float> (xOf (set.band[b].hz), yOf (eqBands()[size_t (b)].db != nullptr ? set.band[b].db : 0.0f)).roundToInt()));
}

void EqGraph::rebuild()
{
    const float w = float (getWidth()), foot = float (getHeight()) - 18.0f;
    auto line = [&] (auto db)
    {
        juce::Path p;
        for (float x = 0.0f; x <= w; x += 3.0f)
        {
            const float y = juce::jlimit (-10.0f, foot + 10.0f, yOf (db (juce::jlimit (10.0f, 22000.0f, hzAt (x)))));
            if (x == 0.0f) p.startNewSubPath (x, y); else p.lineTo (x, y);
        }
        return p;
    };
    all.clear();
    juce::PathStrokeType (2.2f, juce::PathStrokeType::curved).createStrokedPath (all, line ([&] (float hz) { return px::Eq::responseDb (set, hz, rate); }));
    one = line ([&] (float hz) { return px::Eq::responseDb (set, band, hz, rate); });
    one.lineTo (w, yOf (0.0f)); one.lineTo (0.0f, yOf (0.0f)); one.closeSubPath();
    for (auto& d : dots) d->repaint();
}

void EqGraph::resized() { place(); rebuild(); }

// Both sides' power at once: left as the real part and right as the imaginary, a frequency and its mirror together hold
// the two, however wide the sound is.
void EqGraph::measure (int left, int right, Line& to)
{
    const auto& tap = proc.eqTap();
    if (! tap.read (left, real.data()) || ! tap.read (right, imag.data())) return;
    const size_t n = real.size();
    for (size_t i = 0; i < n; ++i) { real[i] *= window[i]; imag[i] *= window[i]; }
    fft (real, imag);
    auto power = [&] (int k) { const size_t a = size_t (k), b = n - a; return 0.25f * (real[a] * real[a] + imag[a] * imag[a] + real[b] * real[b] + imag[b] * imag[b]); };
    const float per = float (rate) / float (n), ratio = std::pow (1000.0f, 0.5f / float (kPoints - 1));
    const int last = int (n / 2) - 1;
    for (int i = 0; i < kPoints; ++i)
    {
        // The loudest within the step; low down, between two of them. Tilted 4.5 dB an octave, so that music lies level.
        const float hz = 20.0f * std::pow (1000.0f, float (i) / float (kPoints - 1)), a = hz / ratio / per, z = hz * ratio / per;
        float most = 0.0f;
        if (z - a < 1.0f)
        {
            const int k = juce::jlimit (1, last - 1, int (hz / per));
            const float t = juce::jlimit (0.0f, 1.0f, hz / per - float (k));
            most = power (k) * (1.0f - t) + power (k + 1) * t;
        }
        else for (int k = juce::jmax (1, int (std::ceil (a))); k <= juce::jmin (last, int (z)); ++k) most = juce::jmax (most, power (k));
        auto& kept = to.power[size_t (i)];
        kept += (most - kept) * (most > kept ? 0.6f : 0.25f);
        const float db = 10.0f * std::log10 (kept + 1.0e-20f) + 4.5f * std::log2 (hz / 1000.0f);
        to.height[size_t (i)] = juce::jlimit (0.0f, 1.0f, (db - kFloorDb) / kRangeDb);
    }
}

void EqGraph::look()
{
    auto& tap = proc.eqTap();
    tap.ask (rate);
    const unsigned count = tap.count();
    const bool moved = count != lastCount;
    lastCount = count;
    still = moved ? 0 : still + 1;
    if (moved) { measure (px::EqTap::InL, px::EqTap::InR, in); measure (px::EqTap::OutL, px::EqTap::OutR, out); }
    else if (still > 3) for (auto* l : { &in, &out }) for (size_t i = 0; i < l->height.size(); ++i) { l->height[i] *= 0.7f; l->power[i] *= 0.3f; }     // the host has stopped
    bool any = false;
    for (float h : in.height) any = any || h > 0.004f;
    for (float h : out.height) any = any || h > 0.004f;
    if (any || heard) repaint();
    heard = any;
}

float EqGraph::level (bool after, float hz) const
{
    const int i = juce::jlimit (0, kPoints - 1, juce::roundToInt (std::log (hz / 20.0f) / std::log (1000.0f) * float (kPoints - 1)));
    return kFloorDb + kRangeDb * (after ? out : in).height[size_t (i)] - 4.5f * std::log2 (20.0f * std::pow (1000.0f, float (i) / float (kPoints - 1)) / 1000.0f);
}

void EqGraph::paint (Graphics& g)
{
    const float w = float (getWidth()), foot = float (getHeight()) - 18.0f;
    g.fillAll (Colour (0xff0b0b0e));
    for (int db = -15; db <= 15; db += 5)
    {
        g.setColour (juce::Colours::white.withAlpha (db == 0 ? 0.26f : 0.07f));
        g.fillRect (0.0f, std::round (yOf (float (db))), w, 1.0f);
    }
    g.setColour (juce::Colours::white.withAlpha (0.07f));
    for (float hz : { 50.0f, 100.0f, 200.0f, 500.0f, 1000.0f, 2000.0f, 5000.0f, 10000.0f }) g.fillRect (std::round (xOf (hz)), 0.0f, 1.0f, foot);
    if (heard)
    {
        auto line = [&] (const Line& l)
        {
            juce::Path p;
            for (int i = 0; i < kPoints; ++i)
            {
                const juce::Point<float> at (kInset + (w - 2 * kInset) * float (i) / float (kPoints - 1), foot - l.height[size_t (i)] * foot);
                if (i == 0) p.startNewSubPath (at); else p.lineTo (at);
            }
            return p;
        };
        auto fill = line (out);
        fill.lineTo (w - kInset, foot); fill.lineTo (kInset, foot); fill.closeSubPath();
        g.setColour (Colour (0xff5c5c70).withAlpha (0.5f));
        g.fillPath (fill);
        g.setColour (Colour (0xff9a9ab0).withAlpha (0.8f));
        g.strokePath (line (in), juce::PathStrokeType (1.0f));
    }
    for (int db = -15; db <= 15; db += 5) if (db != 0) text (g, (db > 0 ? "+" : "") + String (db), 4, yOf (float (db)) - 6, 9, colour::label, juce::Justification::centredLeft, 600);
    for (int hz : { 50, 100, 200, 500, 1000, 2000, 5000, 10000 }) text (g, hz < 1000 ? String (hz) : String (hz / 1000) + "k", xOf (float (hz)), foot + 9, 9, colour::label, juce::Justification::centred, 600);
    g.reduceClipRegion (0, 0, getWidth(), juce::roundToInt (foot));       // a steep cut leaves the picture
    g.setColour (eqBands()[size_t (band)].colour.withAlpha (0.28f));
    g.fillPath (one);
    g.setColour (set.on ? juce::Colours::white : colour::muted);
    g.fillPath (all);
}

std::unique_ptr<juce::AccessibilityHandler> EqGraph::createAccessibilityHandler()
{
    return std::make_unique<juce::AccessibilityHandler> (*this, juce::AccessibilityRole::group);
}

//==============================================================================
EqGraph::Dot::Dot (EqGraph& gr, int b) : band (b), graph (gr)
{
    setTitle (String (eqBands()[size_t (b)].on->name) + " Dot");
    setDescription (P::eqDot.description);
    setHelpText (P::eqDot.description);
    setWantsKeyboardFocus (true);
    setRepaintsOnMouseActivity (true);
    setMouseCursor (juce::MouseCursor::DraggingHandCursor);
}

void EqGraph::Dot::paint (Graphics& g)
{
    const auto r = Rectangle<float> (16.0f, 16.0f).withCentre (getLocalBounds().toFloat().getCentre());
    const auto col = eqBands()[size_t (band)].colour;
    const bool live = graph.set.on && graph.set.band[band].on, hot = isMouseOverOrDragging() || hasKeyboardFocus (false);
    g.setColour (live ? col : Colour (0xff17171b));
    g.fillEllipse (r);
    g.setColour (hot || graph.band == band ? juce::Colours::white : live ? juce::Colours::black : col);
    g.drawEllipse (r, 2.0f);
    text (g, String (band + 1), r.getCentreX(), r.getCentreY() + 0.5f, 9.5f, live ? Colour (0xff111111) : colour::bright, juce::Justification::centred, 700);
}

void EqGraph::Dot::press (juce::Point<float> at)
{
    from = at; pressed = true; moving = false;
    hz = graph.set.band[band].hz; db = graph.set.band[band].db;
    graph.choose (band);
}

void EqGraph::Dot::moveTo (juce::Point<float> at)
{
    if (! pressed) return;
    const auto& k = eqBands()[size_t (band)];
    if (! moving)
    {
        graph.proc.wake (k.hz->id);
        for (const auto* i : { k.hz, k.db }) if (i != nullptr) graph.param (*i).beginChangeGesture();
        moving = true;
    }
    auto to = [this] (const P::Info& i, float v) { auto& q = graph.param (i); if (const float n = q.convertTo0to1 (q.getNormalisableRange().snapToLegalValue (v)); n != q.getValue()) q.setValueNotifyingHost (n); };
    to (*k.hz, graph.hzAt (graph.xOf (hz) + at.x - from.x));
    if (k.db != nullptr) { const float v = graph.dbAt (graph.yOf (db) + at.y - from.y); to (*k.db, std::fabs (v) < 0.25f ? 0.0f : v); }     // 0 dB is easy to find
    graph.refresh();
}

void EqGraph::Dot::letGo()
{
    pressed = false;
    if (! std::exchange (moving, false)) return;
    const auto& k = eqBands()[size_t (band)];
    for (const auto* i : { k.hz, k.db }) if (i != nullptr) graph.param (*i).endChangeGesture();
}

void EqGraph::Dot::mouseDown (const juce::MouseEvent& e) { press (e.getEventRelativeTo (&graph).position); }
void EqGraph::Dot::mouseDrag (const juce::MouseEvent& e) { if (moving || e.getDistanceFromDragStart() > 2) moveTo (e.getEventRelativeTo (&graph).position); }
void EqGraph::Dot::mouseUp (const juce::MouseEvent&) { letGo(); }
void EqGraph::Dot::mouseDoubleClick (const juce::MouseEvent&) { letGo(); graph.back (band); }

void EqGraph::Dot::mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails& w)
{
    // A bell a step at a time, a cut a notch of the wheel; a smooth wheel adds up to them.
    turned += (w.isReversed ? -1.0f : 1.0f) * w.deltaY;
    const float need = eqBands()[size_t (band)].slope != nullptr ? 0.2f : 0.08f;
    const int steps = juce::jlimit (-3, 3, int (turned / need));
    if (steps == 0) return;
    turned = 0.0f;
    if (graph.band != band) graph.choose (band);
    graph.wider (band, steps);
}

void EqGraph::Dot::focusGained (FocusChangeType)
{
    if (graph.band != band) graph.choose (band);
    repaint();
}

bool EqGraph::Dot::keyPressed (const juce::KeyPress& key)
{
    using K = juce::KeyPress;
    const int code = key.getKeyCode();
    const float big = key.getModifiers().isShiftDown() ? 5.0f : 1.0f;
    const auto& k = eqBands()[size_t (band)];
    const auto now = graph.proc.eqSettings().band[band];
    const float up = code == K::upKey ? big : code == K::downKey ? -big : 0.0f, side = code == K::rightKey ? big : code == K::leftKey ? -big : 0.0f;
    if (code == K::deleteKey || code == K::backspaceKey) { graph.back (band); return true; }
    if (code == K::returnKey || code == K::spaceKey) { graph.flip (band); return true; }
    if (code == K::pageUpKey || code == K::pageDownKey) { graph.wider (band, code == K::pageUpKey ? 1 : -1); return true; }
    if (up == 0.0f && side == 0.0f) return false;
    graph.proc.wake (k.hz->id);
    if (up != 0.0f && k.db != nullptr) graph.put (k.db, juce::jlimit (-px::Eq::kMostDb, px::Eq::kMostDb, now.db + 0.5f * up));
    else
    {
        // A semitone, and never less than the 1 Hz it goes in.
        const auto range = graph.param (*k.hz).getNormalisableRange();
        const float steps = up + side, to = now.hz * std::pow (2.0f, steps / 12.0f);
        graph.put (k.hz, juce::jlimit (range.start, range.end, steps > 0 ? juce::jmax (to, now.hz + 1.0f) : juce::jmin (to, now.hz - 1.0f)));
    }
    graph.refresh();
    return true;
}

std::unique_ptr<juce::AccessibilityHandler> EqGraph::Dot::createAccessibilityHandler()
{
    // A cut's value is its frequency, the others' their gain; what is said has the rest too.
    struct Value final : juce::AccessibilityValueInterface
    {
        explicit Value (Dot& o) : d (o), i (*(eqBands()[size_t (o.band)].db != nullptr ? eqBands()[size_t (o.band)].db : eqBands()[size_t (o.band)].hz)) {}
        bool isReadOnly() const override { return false; }
        double getCurrentValue() const override { auto& q = d.graph.param (i); return double (q.convertFrom0to1 (q.getValue())); }
        void setValue (double v) override { d.graph.proc.wake (i.id); d.graph.put (&i, float (v)); d.graph.refresh(); }
        String getCurrentValueAsString() const override { return d.graph.words (d.band); }
        void setValueAsString (const String& t) override { auto& q = d.graph.param (i); setValue (double (q.convertFrom0to1 (q.getValueForText (t)))); }
        AccessibleValueRange getRange() const override { const auto r = d.graph.param (i).getNormalisableRange(); return { { double (r.start), double (r.end) }, double (r.interval) }; }
        Dot& d;
        const P::Info& i;
    };
    return std::make_unique<juce::AccessibilityHandler> (*this, juce::AccessibilityRole::slider, juce::AccessibilityActions {},
                                                         juce::AccessibilityHandler::Interfaces { std::make_unique<Value> (*this) });
}

//==============================================================================
EqPanel::EqPanel (ParalluxProcessor& p) : proc (p), picture (p)
{
    setTitle (P::eqPanel.name);
    setDescription (P::eqPanel.description);
    setHelpText (P::eqPanel.description);
    setOpaque (true);
    drawn = proc.eqSettings();

    whole = std::make_unique<PanelButton> (P::eqOn, pill ([this] { return String (drawn.on ? "EQ ON" : "EQ OFF"); }, [] { return colour::accent; }, [this] { return drawn.on; }));
    whole->setComponentID (P::eqOn.id);
    whole->onClick = [this] { picture.put (&P::eqOn, proc.eqSettings().on ? 0.0f : 1.0f); picture.refresh(); };
    addAndMakeVisible (*whole);
    flat = std::make_unique<PanelButton> (P::eqFlat, pill ([] { return String ("FLAT"); }, [] { return colour::accent; }, {}));
    flat->onClick = [this] { for (int b = 0; b < kBands; ++b) picture.back (b); };
    addAndMakeVisible (*flat);
    addAndMakeVisible (picture);

    for (int b = 0; b < kBands; ++b)
    {
        const auto& k = eqBands()[size_t (b)];
        auto pick = std::make_unique<PanelButton> (*k.pick, [this, b] (Graphics& g, Rectangle<float> r, bool over, bool, bool)
        {
            const auto& i = eqBands()[size_t (b)];
            const auto& s = drawn.band[b];
            const bool on = picture.chosen() == b, live = s.on && drawn.on;
            g.setColour (on ? Colour (0xff24242a) : over ? Colour (0xff1e1e23) : Colour (0xff141418));
            g.fillRoundedRectangle (r, 6.0f);
            g.setColour (on ? i.colour : juce::Colours::white.withAlpha (0.14f));
            g.drawRoundedRectangle (r.reduced (0.75f), 6.0f, on ? 1.5f : 1.0f);
            text (g, String (b + 1) + "  " + i.name, r.getX() + 8, r.getY() + 12, 9.5f, i.colour, juce::Justification::centredLeft, 700, 0.4f);
            text (g, ! s.on ? String ("Off") : i.db != nullptr ? gainText (s.db) : hzText (s.hz), r.getX() + 8, r.getY() + 26, 10.5f, live ? colour::bright : colour::label, juce::Justification::centredLeft, 600);
        });
        pick->onClick = [this, b] { show (b); };
        addAndMakeVisible (*pick);
        picks.push_back (std::move (pick));

        auto on = std::make_unique<PanelButton> (*k.on, pill ([this, b] { return String (drawn.band[b].on ? "ON" : "OFF"); }, [b] { return eqBands()[size_t (b)].colour; }, [this, b] { return drawn.band[b].on; }));
        on->setComponentID (k.on->id);
        on->onClick = [this, b] { picture.flip (b); };
        addChildComponent (*on);
        own.push_back ({ b, on.get(), "" });
        switches.push_back (std::move (on));

        for (const auto& [info, label] : { std::pair (k.hz, "FREQUENCY"), std::pair (k.db, "GAIN"), std::pair (k.octaves, "WIDTH") })
            if (info != nullptr)
            {
                auto dial = std::make_unique<Dial> (proc, *info, String(), false);
                dial->setCompact (true);
                addChildComponent (*dial);
                own.push_back ({ b, dial.get(), label });
                controls.push_back (std::move (dial));
            }
        if (k.slope != nullptr)
        {
            auto slope = std::make_unique<Segments> (proc, *k.slope, juce::StringArray { "12", "24", "48" });
            addChildComponent (*slope);
            own.push_back ({ b, slope.get(), "SLOPE  dB / OCT" });
            controls.push_back (std::move (slope));
        }
    }
    picture.onChange = [this] { refresh(); };
    setSize (612, 440);
    show (2);
}

EqPanel::~EqPanel() = default;

void EqPanel::resized()
{
    whole->setBounds (2, 0, 84, 24);
    flat->setBounds (92, 0, 60, 24);
    picture.setBounds (2, 32, getWidth() - 4, 256);
    for (int b = 0; b < kBands; ++b) picks[size_t (b)]->setBounds (2 + 102 * b, 296, 98, 38);
    int x = 0, band = -1;
    for (auto& o : own)
    {
        if (o.band != band) { band = o.band; x = 200; }
        if (dynamic_cast<PanelButton*> (o.control) != nullptr) { o.control->setBounds (112, 372, 60, 24); continue; }
        if (dynamic_cast<Segments*> (o.control) != nullptr) { o.control->setBounds (x + 10, 374, 160, 24); continue; }
        o.control->setBounds (x, 356, 84, 58);
        x += 100;
    }
}

void EqPanel::show (int b) { picture.choose (b); refresh(); }

void EqPanel::refresh()
{
    const auto now = proc.eqSettings();
    const int b = picture.chosen();
    for (auto& o : own)
    {
        const bool wanted = o.band == b;
        if (o.control->isVisible() != wanted) { o.control->setVisible (wanted); repaint (0, 338, getWidth(), getHeight() - 338); }
        const float a = now.on && now.band[b].on ? 1.0f : colour::dimmed;       // off, it does nothing: dimmed, not hidden
        if (wanted && dynamic_cast<PanelButton*> (o.control) == nullptr && std::fabs (o.control->getAlpha() - a) > 0.01f) { o.control->setAlpha (a); repaint (0, 338, getWidth(), 24); }
    }
    for (int k = 0; k < kBands; ++k)
    {
        const bool on = k == b;
        auto& pick = *picks[size_t (k)];
        if (pick.getToggleState() != on) pick.setToggleState (on, juce::dontSendNotification);
        if (switches[size_t (k)]->getToggleState() != now.band[k].on) switches[size_t (k)]->setToggleState (now.band[k].on, juce::dontSendNotification);
        pick.repaint();
        switches[size_t (k)]->repaint();
    }
    drawn = now;
    if (whole->getToggleState() != now.on) whole->setToggleState (now.on, juce::dontSendNotification);
    whole->repaint();
}

String EqPanel::hint() const
{
    if (heldFor > 0) return "The ceiling is turning it down: too much gain for this sound.";
    return drawn.on ? String ("After Dry/Wet and the trim, so it shapes the dry sound too.") : String ("Off: the sound passes as it is.");
}

void EqPanel::tick()
{
    if (! isShowing()) return;
    ++ticks;
    if (ticks % 2 == 0) picture.look();
    if (ticks % 3 != 0) return;
    picture.refresh();
    heldFor = proc.eqHeld() < 0.97f && drawn.on ? 12 : juce::jmax (0, heldFor - 1);
    if (const auto h = hint(); h != hintShown) { hintShown = h; repaint (160, 0, getWidth() - 160, 28); }
}

void EqPanel::paint (Graphics& g)
{
    g.fillAll (juce::Colours::black);
    if (g.clipRegionIntersects ({ 160, 0, getWidth() - 160, 28 }))
        text (g, hint(), float (getWidth()) - 4, 13, 11, heldFor > 0 ? colour::accent : colour::pale, juce::Justification::centredRight, 600);
    if (! g.clipRegionIntersects ({ 0, 338, getWidth(), getHeight() - 338 })) return;
    const auto& k = eqBands()[size_t (picture.chosen())];
    text (g, k.name, 10, 385, 11, k.colour, juce::Justification::centredLeft, 700, 1);
    for (const auto& o : own)
        if (o.control->isVisible() && *o.label != 0)
            text (g, o.label, float (o.control->getBounds().getCentreX()), dynamic_cast<Segments*> (o.control) != nullptr ? 362.0f : 355.0f, 10, o.control->getAlpha() < 1.0f ? colour::inkSoft.withAlpha (0.6f) : colour::ink, juce::Justification::centred, 700);
}

std::unique_ptr<juce::AccessibilityHandler> EqPanel::createAccessibilityHandler()
{
    return std::make_unique<juce::AccessibilityHandler> (*this, juce::AccessibilityRole::group);
}

} // namespace px::ui
