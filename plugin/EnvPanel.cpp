#include "EnvPanel.h"
#include "Knobs.h"
#include "Owned.h"

#include <cmath>

namespace px::ui {

namespace {
namespace P = px::param;
using juce::Colour; using juce::Graphics; using juce::Rectangle; using juce::String;
using K = px::Params::Knob;
constexpr int kFour = ParalluxProcessor::kEnvelopes;
const Colour kColours[kFour] { Colour (0xfff08a2c), Colour (0xff6cc7ff), Colour (0xffb79bff), Colour (0xff7fdc8f) };
const P::Info* const kAmounts[kFour] { &P::env1Amt, &P::env2Amt, &P::env3Amt, &P::env4Amt };
constexpr float kLeft = 14.0f, kBand = 56.0f, kUsual = 60.0f;

void setTo (juce::RangedAudioParameter& q, float normalised)
{
    normalised = juce::jlimit (0.0f, 1.0f, normalised);
    if (normalised == q.getValue()) return;
    q.beginChangeGesture(); q.setValueNotifyingHost (normalised); q.endChangeGesture();
}
String percent (float v) { return String (juce::roundToInt (v * 100.0f)); }
String millis (float v) { return v < 1000.0f ? String (juce::roundToInt (v)) + " ms" : String (v / 1000.0f, 2) + " s"; }

// Whether a knob has no way to go up (or down) from where it sits. The Below page's add to what the place has, which may
// be all there is already: Earth is as narrow as it gets.
bool atEnd (const ParalluxProcessor& proc, const px::knobs::Entry& e, float at, float amount)
{
    if (std::fabs (juce::jlimit (0.0f, 1.0f, at + amount) - at) < 0.02f) return true;
    const auto s = proc.settings().onAxis().below.settings();
    const float has = e.knob == K::belowNarrow ? s.narrow : e.knob == K::belowWarble ? s.warble : e.knob == K::belowSmear ? s.smear
                    : e.knob == K::belowRoom ? s.room : e.knob == K::belowDrive ? s.drive : e.knob == K::belowReso ? s.reso : 0.5f;
    return amount > 0.0f ? has >= 0.99f : has <= 0.01f;
}

px::Shape shapeOf (std::initializer_list<std::array<float, 3>> dots, int hold, bool held)
{
    px::Shape s;
    s.points = int (dots.size()) + 1; s.hold = hold; s.held = held;
    int i = 1;
    for (const auto& d : dots) { s.ms[i] = d[0]; s.level[i] = d[1]; s.bend[i] = d[2]; ++i; }
    return s;
}

PanelButton::Face pill (String name, std::function<Colour()> lit, std::function<bool()> on = {})
{
    return [name, lit, on] (Graphics& g, Rectangle<float> r, bool over, bool down, bool)
    {
        const bool is = on && on();
        g.setColour (is ? lit() : down ? Colour (0xff3a3a42) : over ? Colour (0xff2e2e34) : Colour (0xff18181c));
        g.fillRoundedRectangle (r, 5.0f);
        g.setColour (juce::Colours::white.withAlpha (0.18f));
        g.drawRoundedRectangle (r.reduced (0.5f), 5.0f, 1.0f);
        text (g, name, r.getCentreX(), r.getCentreY() + 1, 10, is ? Colour (0xff111111) : colour::bright, juce::Justification::centred, 700, 0.8f);
    };
}

// The menu's look: the drawer's own switches', but its name at the left.
struct MenuLook final : juce::LookAndFeel_V4
{
    MenuLook()
    {
        setColour (juce::ComboBox::textColourId, colour::paper);
        setColour (juce::PopupMenu::backgroundColourId, Colour (0xff18181c));
        setColour (juce::PopupMenu::textColourId, colour::paper);
        setColour (juce::PopupMenu::highlightedBackgroundColourId, colour::accent);
        setColour (juce::PopupMenu::highlightedTextColourId, juce::Colours::black);
    }
    juce::Font getComboBoxFont (juce::ComboBox&) override { return plex (13.0f, 600); }
    juce::Font getPopupMenuFont() override { return plex (14.0f, 500); }
    void drawComboBox (Graphics& g, int w, int h, bool, int, int, int, int, juce::ComboBox& box) override
    {
        const auto r = Rectangle<float> (0, 0, float (w), float (h)).reduced (0.5f);
        g.setColour (Colour (0xff18181c));
        g.fillRoundedRectangle (r, 5);
        g.setColour (box.hasKeyboardFocus (true) ? colour::accent : juce::Colours::white.withAlpha (0.18f));
        g.drawRoundedRectangle (r, 5, 1);
        g.setColour (colour::accent);
        juce::Path a; a.addTriangle (float (w) - 18, float (h) / 2 - 2, float (w) - 9, float (h) / 2 - 2, float (w) - 13.5f, float (h) / 2 + 3.5f);
        g.fillPath (a);
    }
    void positionComboBoxText (juce::ComboBox& box, juce::Label& label) override
    {
        label.setBounds (6, 1, box.getWidth() - 28, box.getHeight() - 2);
        label.setFont (getComboBoxFont (box));
    }
};
MenuLook& menuLook() { static MenuLook l; return l; }
}

//==============================================================================
EnvGraph::EnvGraph (ParalluxProcessor& p) : proc (p)
{
    setTitle (P::envGraph.name);
    setDescription (P::envGraph.description);
    setHelpText (P::envGraph.description);
    setOpaque (true);
    for (int i = 1; i < px::Shape::kMost; ++i)
    {
        rings.push_back (std::make_unique<Handle> (*this, true, i));
        dots.push_back (std::make_unique<Handle> (*this, false, i));
    }
    for (auto& h : rings) addChildComponent (*h);
    for (auto& h : dots) addChildComponent (*h);
    env = proc.envelope (0);
}

EnvGraph::~EnvGraph() = default;

EnvGraph::Handle& EnvGraph::handle (bool ring, int i) { return *(ring ? rings : dots)[std::size_t (juce::jlimit (1, px::Shape::kMost - 1, i) - 1)]; }

void EnvGraph::show (int n)
{
    which = juce::jlimit (0, kFour - 1, n);
    dot = 1;
    env = proc.envelope (which);
    place();
    redraw();
}

namespace {
bool alike (const ParalluxProcessor::Envelope& a, const ParalluxProcessor::Envelope& b)
{
    if (a.knob != b.knob || a.shape.points != b.shape.points || a.shape.hold != b.shape.hold || a.shape.held != b.shape.held) return false;
    for (int i = 1; i < a.shape.points; ++i)
        if (a.shape.ms[i] != b.shape.ms[i] || a.shape.level[i] != b.shape.level[i] || a.shape.bend[i] != b.shape.bend[i]) return false;
    return true;
}
}

void EnvGraph::refresh()
{
    const auto is = proc.envelope (which);
    if (alike (is, env)) return;
    env = is;
    dot = juce::jlimit (1, env.shape.points - 1, dot);
    place();
    redraw();
    if (onChange) onChange();
}

void EnvGraph::set (const Envelope& e, bool done)
{
    proc.setEnvelope (which, e, done);
    env = proc.envelope (which);
    dot = juce::jlimit (1, env.shape.points - 1, dot);
    place();
    redraw();
    if (onChange) onChange();
}

void EnvGraph::choose (int i)
{
    dot = juce::jlimit (1, env.shape.points - 1, i);
    redraw();
    if (onChange) onChange();
}

EnvGraph::Layout EnvGraph::layout() const
{
    const auto& s = env.shape;
    float total = 0.0f;
    for (int i = 1; i < s.points; ++i) total += s.ms[i];
    Layout o {};
    o.scale = held > 0.0f ? held : (float (getWidth()) - 2.0f * kLeft - (s.held ? kBand : 0.0f) - 40.0f) / juce::jmax (1.0f, total);
    float x = kLeft;
    o.at[0] = { x, foot(), x };
    for (int i = 1; i < s.points; ++i)
    {
        x += s.ms[i] * o.scale;
        auto& a = o.at[std::size_t (i)];
        a.x = x; a.y = foot() - s.level[i] * (foot() - top());
        if (s.held && i == s.hold) x += kBand;
        a.out = x;
    }
    return o;
}

void EnvGraph::place()
{
    const auto o = layout();
    for (int i = 1; i < px::Shape::kMost; ++i)
    {
        auto& d = *dots[std::size_t (i - 1)];
        auto& r = *rings[std::size_t (i - 1)];
        const bool there = i < env.shape.points;
        const auto &a = o.at[std::size_t (i - 1)], &b = o.at[std::size_t (i)];
        // A line too flat or too short to bend has no ring; one being dragged keeps its own.
        const bool bends = there && ((std::fabs (a.y - b.y) > 5.0f && b.x - a.out > 12.0f) || r.isMouseButtonDown());
        if (there) d.setBounds (Rectangle<int> (22, 22).withCentre (juce::Point<float> (b.x, b.y).roundToInt()));
        if (bends) r.setBounds (Rectangle<int> (18, 18).withCentre (juce::Point<float> ((a.out + b.x) / 2.0f, a.y + (b.y - a.y) * px::ShapeRunner::along (0.5f, env.shape.bend[i])).roundToInt()));
        d.setVisible (there);
        r.setVisible (bends);
    }
}

void EnvGraph::resized() { place(); redraw(); }

std::optional<juce::Point<float>> EnvGraph::runner() const
{
    const auto r = proc.envelopeRun (which);
    if (env.knob == K::none || r.line < 1 || r.line >= env.shape.points) return std::nullopt;
    const auto o = layout();
    const auto &a = o.at[std::size_t (r.line - 1)], &b = o.at[std::size_t (r.line)];
    return juce::Point<float> (a.out + (b.x - a.out) * juce::jlimit (0.0f, 1.0f, r.along), foot() - juce::jlimit (0.0f, 1.0f, r.height) * (foot() - top()));
}

String EnvGraph::now() const
{
    const auto* e = px::knobs::find (env.knob);
    if (e == nullptr || proc.envelopeRun (which).line == 0) return {};
    const auto* q = proc.state().getParameter (e->controls[0]->id);
    const auto* a = proc.state().getParameter (kAmounts[which]->id);
    return q->getText (juce::jlimit (0.0f, 1.0f, q->getValue() + a->convertFrom0to1 (a->getValue()) / 100.0f * proc.envelopeRun (which).height), 64);
}

// Only the white dot moves by itself: its place now and before are drawn again, and nothing else.
void EnvGraph::tick()
{
    if (! isShowing()) return;
    const auto at = runner();
    if (at != drawnAt)
    {
        Rectangle<float> area;                       // both places as one: each area costs more than its size (D-123)
        for (const auto& o : { drawnAt, at }) if (o) { const auto r = Rectangle<float> (14.0f, 14.0f).withCentre (*o); area = area.isEmpty() ? r : area.getUnion (r); }
        repaint (area.getSmallestIntegerContainer());
        drawnAt = at;
    }
    if (++ticks % 3 == 0)                            // ten times a second is as fast as it can be read
        if (const auto n = now(); n != drawnNow) { drawnNow = n; repaint (getWidth() - 130, 2, 128, 18); }
}

void EnvGraph::paint (Graphics& g)
{
    const float scale = juce::jlimit (0.5f, 4.0f, g.getInternalContext().getPhysicalPixelScaleFactor());
    if (stale || scale != keptAt || kept.isNull())
    {
        kept = juce::Image (juce::Image::RGB, juce::jmax (1, juce::roundToInt (float (getWidth()) * scale)), juce::jmax (1, juce::roundToInt (float (getHeight()) * scale)), true);
        Graphics on (kept);
        on.addTransform (juce::AffineTransform::scale (scale));
        draw (on);
        keptAt = scale;
        stale = false;
    }
    if (scale == 1.0f) g.drawImageAt (kept, 0, 0);      // placed, not transformed, where it can be (D-123)
    else g.drawImage (kept, getLocalBounds().toFloat());
    if (g.clipRegionIntersects ({ getWidth() - 130, 2, 128, 18 }))
        text (g, drawnNow, float (getWidth()) - 6.0f, 11, 10, colour::bright, juce::Justification::centredRight, 700);
    if (const auto r = runner())
    {
        g.setColour (juce::Colours::white);
        g.fillEllipse (Rectangle<float> (9.0f, 9.0f).withCentre (*r));
    }
}

void EnvGraph::draw (Graphics& g) const
{
    g.fillAll (Colour (0xff0b0b0e));
    const auto o = layout();
    const auto& s = env.shape;
    const auto c = kColours[which];
    const float w = float (getWidth());
    for (int k = 0; k <= 4; ++k)
    {
        g.setColour (juce::Colours::white.withAlpha (k == 0 ? 0.22f : 0.07f));
        g.fillRect (0.0f, std::round (foot() - float (k) / 4.0f * (foot() - top())), w, 1.0f);
    }
    if (s.held)
    {
        const auto& h = o.at[std::size_t (s.hold)];
        g.setColour (c.withAlpha (0.13f));
        g.fillRect (h.x, top(), kBand, foot() - top());
        text (g, "HOLDS", h.x + kBand / 2.0f, top() - 9.0f, 9, colour::label, juce::Justification::centred, 700, 1);
    }
    juce::Path line;
    line.startNewSubPath (kLeft, foot());
    for (int i = 1; i < s.points; ++i)
    {
        const auto &a = o.at[std::size_t (i - 1)], &b = o.at[std::size_t (i)];
        for (int k = 1; k <= 32; ++k)
        {
            const float t = float (k) / 32.0f;
            line.lineTo (a.out + (b.x - a.out) * t, a.y + (b.y - a.y) * px::ShapeRunner::along (t, s.bend[i]));
        }
        if (b.out != b.x) line.lineTo (b.out, b.y);
    }
    juce::Path fill (line);
    fill.closeSubPath();
    const float alpha = env.knob == K::none ? 0.5f : 1.0f;
    g.setColour (c.withAlpha (0.18f * alpha));
    g.fillPath (fill);
    g.setColour (c.withAlpha (alpha));
    g.strokePath (line, juce::PathStrokeType (2.0f, juce::PathStrokeType::curved));

    // Along the foot: a mark each tidy length of time; held, each line's own, since the time it holds is not known.
    if (s.held)
        for (int i = 1; i < s.points; ++i)
        {
            const float from = o.at[std::size_t (i - 1)].out, to = o.at[std::size_t (i)].x;
            if (to - from > 34.0f) text (g, millis (s.ms[i]), (from + to) / 2.0f, float (getHeight()) - 9.0f, 9, colour::label, juce::Justification::centred, 600);
        }
    else
    {
        float total = 0.0f, tidy = 5000.0f;
        for (int i = 1; i < s.points; ++i) total += s.ms[i];
        for (float t : { 10.0f, 25.0f, 50.0f, 100.0f, 250.0f, 500.0f, 1000.0f, 2500.0f }) if (total / t <= 8.0f) { tidy = t; break; }
        for (float t = 0.0f; kLeft + t * o.scale < w - 24.0f; t += tidy)
            text (g, t < 1000.0f ? String (juce::roundToInt (t)) : String (t / 1000.0f, 1) + " s", kLeft + t * o.scale, float (getHeight()) - 9.0f, 9, colour::label, juce::Justification::centred, 600);
    }
}

void EnvGraph::addAt (float x)
{
    if (env.shape.points >= px::Shape::kMost) return;
    const auto o = layout();
    auto e = env;
    auto& s = e.shape;
    for (int i = 1; i < s.points; ++i)
        if (x < o.at[std::size_t (i)].x || i == s.points - 1)
        {
            const float from = o.at[std::size_t (i - 1)].out, wide = juce::jmax (1.0f, o.at[std::size_t (i)].x - from);
            const float t = juce::jlimit (0.05f, 0.95f, (x - from) / wide), ms = s.ms[i], bend = s.bend[i];
            const float v = s.level[i - 1] + (s.level[i] - s.level[i - 1]) * px::ShapeRunner::along (t, bend);
            for (int k = s.points; k > i; --k) { s.ms[k] = s.ms[k - 1]; s.level[k] = s.level[k - 1]; s.bend[k] = s.bend[k - 1]; }
            // The same line, in two halves.
            s.ms[i] = juce::jmax (1.0f, ms * t); s.level[i] = v; s.bend[i] = bend * t;
            s.ms[i + 1] = juce::jmax (1.0f, ms * (1.0f - t)); s.bend[i + 1] = bend * (1.0f - t);
            ++s.points;
            if (s.hold >= i) ++s.hold;
            dot = i;
            set (e);
            return;
        }
}

void EnvGraph::remove (int i)
{
    auto e = env;
    auto& s = e.shape;
    if (i < 1 || i >= s.points - 1 || s.points <= 3) return;
    s.ms[i + 1] = juce::jmin (8000.0f, s.ms[i + 1] + s.ms[i]);
    for (int k = i; k < s.points - 1; ++k) { s.ms[k] = s.ms[k + 1]; s.level[k] = s.level[k + 1]; s.bend[k] = s.bend[k + 1]; }
    --s.points;
    if (s.hold >= i) --s.hold;
    s.hold = juce::jlimit (1, s.points - 2, s.hold);
    set (e);
}

void EnvGraph::mouseDoubleClick (const juce::MouseEvent& e) { addAt (e.position.x); }

std::unique_ptr<juce::AccessibilityHandler> EnvGraph::createAccessibilityHandler()
{
    return std::make_unique<juce::AccessibilityHandler> (*this, juce::AccessibilityRole::group);
}

//==============================================================================
EnvGraph::Handle::Handle (EnvGraph& gr, bool r, int i) : ring (r), index (i), graph (gr)
{
    setTitle ((ring ? "Bend " : "Dot ") + String (index));
    setDescription ((ring ? P::envRing : P::envDot).description);
    setHelpText (getDescription());
    setWantsKeyboardFocus (true);
    setRepaintsOnMouseActivity (true);
    setMouseCursor (ring ? juce::MouseCursor::UpDownResizeCursor : juce::MouseCursor::DraggingHandCursor);
}

void EnvGraph::Handle::paint (Graphics& g)
{
    const auto c = getLocalBounds().toFloat().getCentre();
    const bool hot = isMouseOverOrDragging() || hasKeyboardFocus (false);
    const auto col = kColours[graph.which];
    if (ring)
    {
        const auto r = Rectangle<float> (9.0f, 9.0f).withCentre (c);
        g.setColour (hot ? juce::Colours::white : Colour (0xff0b0b0e));
        g.fillEllipse (r);
        g.setColour (col);
        g.drawEllipse (r, 1.6f);
        return;
    }
    const auto r = Rectangle<float> (13.0f, 13.0f).withCentre (c);
    g.setColour (col);
    g.fillEllipse (r);
    g.setColour (hot || graph.dot == index ? juce::Colours::white : juce::Colours::black);
    g.drawEllipse (r, 2.0f);
}

void EnvGraph::Handle::press (juce::Point<float> at)
{
    was = graph.env.shape; from = at; scale = graph.layout().scale; dragging = true; moved = false;
    if (! ring) graph.choose (index);
}

void EnvGraph::Handle::moveTo (juce::Point<float> at)
{
    if (! dragging || index >= graph.env.shape.points) return;
    moved = true;
    auto e = graph.env;
    auto& s = e.shape;
    if (ring)
    {
        const auto o = graph.layout();
        const float a = o.at[std::size_t (index - 1)].y, b = o.at[std::size_t (index)].y;
        if (std::fabs (b - a) < 1.0f) return;
        const float m = juce::jlimit (0.007f, 0.993f, (at.y - a) / (b - a));
        s.bend[index] = juce::jlimit (-1.0f, 1.0f, -0.2f * std::log (1.0f / m - 1.0f));     // the bend that is there half way along
    }
    else
    {
        graph.held = scale;                          // the picture keeps its scale until the dot is let go
        s.ms[index] = juce::jlimit (1.0f, 8000.0f, was.ms[index] + (at.x - from.x) / scale);
        if (index < s.points - 1) s.level[index] = juce::jlimit (0.0f, 1.0f, was.level[index] - (at.y - from.y) / (graph.foot() - graph.top()));
    }
    graph.set (e, false);
}

void EnvGraph::Handle::letGo()
{
    if (! std::exchange (dragging, false)) return;
    graph.held = 0.0f;
    if (moved) graph.set (graph.env);
}

void EnvGraph::Handle::mouseDown (const juce::MouseEvent& e) { press (e.getEventRelativeTo (&graph).position); }
void EnvGraph::Handle::mouseDrag (const juce::MouseEvent& e) { if (moved || e.getDistanceFromDragStart() > 1) moveTo (e.getEventRelativeTo (&graph).position); }
void EnvGraph::Handle::mouseUp (const juce::MouseEvent&) { letGo(); }

void EnvGraph::Handle::mouseDoubleClick (const juce::MouseEvent&)
{
    dragging = false; graph.held = 0.0f;
    if (! ring) { graph.remove (index); return; }
    auto e = graph.env; e.shape.bend[index] = 0.0f; graph.set (e);       // a straight line
}

void EnvGraph::Handle::focusGained (FocusChangeType)
{
    if (! ring && graph.dot != index) graph.choose (index);
    repaint();
}

bool EnvGraph::Handle::keyPressed (const juce::KeyPress& k)
{
    const int code = k.getKeyCode();
    const float big = k.getModifiers().isShiftDown() ? 5.0f : 1.0f;
    const float up = code == juce::KeyPress::upKey ? 1.0f : code == juce::KeyPress::downKey ? -1.0f : 0.0f;
    const float side = code == juce::KeyPress::rightKey ? 1.0f : code == juce::KeyPress::leftKey ? -1.0f : 0.0f;
    if (! ring && (code == juce::KeyPress::deleteKey || code == juce::KeyPress::backspaceKey)) { graph.remove (index); return true; }
    if (up == 0.0f && side == 0.0f) return false;
    auto e = graph.env;
    auto& s = e.shape;
    if (ring) s.bend[index] = juce::jlimit (-1.0f, 1.0f, s.bend[index] + (up + side) * 0.05f * big);
    else
    {
        if (up != 0.0f && index < s.points - 1) s.level[index] = juce::jlimit (0.0f, 1.0f, s.level[index] + up * 0.02f * big);
        if (side != 0.0f) s.ms[index] = juce::jlimit (1.0f, 8000.0f, s.ms[index] + side * juce::jmax (1.0f, s.ms[index] * 0.05f) * big);
    }
    graph.set (e);
    return true;
}

std::unique_ptr<juce::AccessibilityHandler> EnvGraph::Handle::createAccessibilityHandler()
{
    // A dot's value is its level, a ring's its bend, in percent; what is said has the time too.
    struct Value final : juce::AccessibilityValueInterface
    {
        explicit Value (Handle& o) : h (o) {}
        bool isReadOnly() const override { return ! h.ring && h.index >= h.graph.env.shape.points - 1; }
        double getCurrentValue() const override { const auto& s = h.graph.env.shape; return 100.0 * double (h.ring ? s.bend[h.index] : s.level[h.index]); }
        void setValue (double v) override
        {
            if (isReadOnly()) return;
            auto e = h.graph.env;
            (h.ring ? e.shape.bend[h.index] : e.shape.level[h.index]) = float (v / 100.0);
            h.graph.set (e);
        }
        String getCurrentValueAsString() const override
        {
            const auto& s = h.graph.env.shape;
            return h.ring ? percent (s.bend[h.index]) + " %" : millis (s.ms[h.index]) + ", level " + percent (s.level[h.index]) + " %";
        }
        void setValueAsString (const String& t) override { setValue (t.getDoubleValue()); }
        AccessibleValueRange getRange() const override { return { { h.ring ? -100.0 : 0.0, 100.0 }, 1.0 }; }
        Handle& h;
    };
    return std::make_unique<juce::AccessibilityHandler> (*this, juce::AccessibilityRole::slider, juce::AccessibilityActions {},
                                                         juce::AccessibilityHandler::Interfaces { std::make_unique<Value> (*this) });
}

//==============================================================================
// Where the knob it is on sits: that knob's own controls, turned here. Several (three bands, two rooms) go together and
// stay as far apart.
class EnvPanel::Sits final : public juce::Slider
{
public:
    explicit Sits (ParalluxProcessor& p) : juce::Slider (LinearHorizontal, NoTextBox), proc (p)
    {
        setTitle (P::envSits.name);
        setDescription (P::envSits.description);
        setHelpText (P::envSits.description);
        setRange (0.0, 1.0);
        setWantsKeyboardFocus (true);
        setMouseDragSensitivity (200);
        setScrollWheelEnabled (true);
        textFromValueFunction = [this] (double v) { return main() != nullptr ? main()->getText (float (v), 64) : String(); };
        valueFromTextFunction = [this] (const String& t) { return main() != nullptr ? double (main()->getValueForText (t)) : 0.0; };
    }
    void setKnob (K k)
    {
        if (knob == k) return;
        knob = k;
        controls.clear();
        if (const auto* e = px::knobs::find (k))
            for (const auto* i : e->controls) controls.push_back (proc.state().getParameter (i->id));
        setDoubleClickReturnValue (! controls.empty(), controls.empty() ? 0.0 : double (controls[0]->getDefaultValue()));
        setEnabled (! controls.empty());
        follow();
        repaint();
    }
    juce::RangedAudioParameter* main() const { return controls.empty() ? nullptr : controls[0]; }
    void follow() { if (main() != nullptr && ! held && std::fabs (getValue() - double (main()->getValue())) > 1.0e-6) setValue (double (main()->getValue()), juce::dontSendNotification); }
    void valueChanged() override
    {
        if (controls.empty()) return;
        const float by = float (getValue()) - controls[0]->getValue();
        if (by == 0.0f) return;
        for (auto* q : controls)
        {
            // By hand, so it is the user's and stays where it is put, whatever the Axis does (D-165).
            if (const auto* o = px::owned::find (q->getParameterID().toRawUTF8())) proc.setOwned (o->own, true);
            if (held) q->setValueNotifyingHost (juce::jlimit (0.0f, 1.0f, q->getValue() + by)); else setTo (*q, q->getValue() + by);
        }
        repaint();
    }
    void startedDragging() override { held = true; for (auto* q : controls) q->beginChangeGesture(); }
    void stoppedDragging() override { if (std::exchange (held, false)) for (auto* q : controls) q->endChangeGesture(); follow(); }
    bool keyPressed (const juce::KeyPress& k) override
    {
        const int c = k.getKeyCode();
        const double by = c == juce::KeyPress::rightKey || c == juce::KeyPress::upKey ? 0.01 : c == juce::KeyPress::leftKey || c == juce::KeyPress::downKey ? -0.01 : 0.0;
        if (by == 0.0) return juce::Slider::keyPressed (k);
        setValue (getValue() + by * (k.getModifiers().isShiftDown() ? 5.0 : 1.0), juce::sendNotificationSync);
        return true;
    }
    void focusGained (FocusChangeType t) override { juce::Slider::focusGained (t); repaint(); }
    void focusLost (FocusChangeType t) override { juce::Slider::focusLost (t); repaint(); }
    void paint (Graphics& g) override
    {
        const float w = float (getWidth()), y = 9.0f, x0 = 7.0f, x1 = w - 7.0f;
        g.setColour (Colour (0xff2e2e34));
        g.fillRoundedRectangle (x0, y - 2.0f, x1 - x0, 4.0f, 2.0f);
        if (main() == nullptr) return;
        const float x = x0 + (x1 - x0) * float (getValue());
        g.setColour (colour::accent);
        g.fillRoundedRectangle (x0, y - 2.0f, x - x0, 4.0f, 2.0f);
        g.fillEllipse (x - 6.0f, y - 6.0f, 12.0f, 12.0f);
        if (hasKeyboardFocus (false)) { g.setColour (juce::Colours::white); g.drawEllipse (x - 6.0f, y - 6.0f, 12.0f, 12.0f, 1.5f); }
        text (g, main()->getCurrentValueAsText(), w / 2.0f, 25.0f, 11, colour::bright, juce::Justification::centred, 700);
    }

private:
    ParalluxProcessor& proc;
    std::vector<juce::RangedAudioParameter*> controls;
    K knob = K::none;
    bool held = false;
};

//==============================================================================
EnvPanel::EnvPanel (ParalluxProcessor& p) : proc (p)
{
    setTitle (P::envPanel.name);
    setDescription (P::envPanel.description);
    setHelpText (P::envPanel.description);
    setOpaque (true);

    const P::Info* const names[kFour] { &P::envTab1, &P::envTab2, &P::envTab3, &P::envTab4 };
    for (int n = 0; n < kFour; ++n)
    {
        auto b = std::make_unique<PanelButton> (*names[n], [this, n] (Graphics& g, Rectangle<float> r, bool over, bool, bool)
        {
            const bool on = picture->shown() == n;
            g.setColour (on ? Colour (0xff24242a) : over ? Colour (0xff1e1e23) : Colour (0xff141418));
            g.fillRoundedRectangle (r, 6.0f);
            g.setColour (on ? kColours[n] : juce::Colours::white.withAlpha (0.14f));
            g.drawRoundedRectangle (r.reduced (0.75f), 6.0f, on ? 1.5f : 1.0f);
            if (g.clipRegionIntersects (r.withTrimmedBottom (9.0f).toNearestInt()))      // not each time the bar moves
            {
                const auto* e = px::knobs::find (proc.envelope (n).knob);
                text (g, "ENVELOPE " + String (n + 1), r.getX() + 9, r.getY() + 12, 10, kColours[n], juce::Justification::centredLeft, 700, 1);
                text (g, e != nullptr ? String (e->name) : String ("Nothing yet"), r.getX() + 9, r.getY() + 25, 10.5f, e != nullptr ? colour::bright : colour::muted, juce::Justification::centredLeft, 600);
            }
            g.setColour (kColours[n]);
            g.fillRect (r.getX() + 9, r.getBottom() - 6, (r.getWidth() - 18) * bars[std::size_t (n)], 2.0f);
        });
        b->onClick = [this, n] { show (n); };
        addAndMakeVisible (*b);
        tabs.push_back (std::move (b));
    }

    knobs.setLookAndFeel (&menuLook());
    knobs.setTitle (P::envKnob.name);
    knobs.setDescription (P::envKnob.description);
    knobs.setHelpText (P::envKnob.description);
    knobs.addItem ("Nothing", 1);
    juce::PopupMenu page;
    String pageName;
    auto finish = [&] { if (page.getNumItems() > 0) knobs.getRootMenu()->addSubMenu (pageName, page); page.clear(); };
    for (const auto& e : px::knobs::all())
    {
        if (pageName != e.page) { finish(); pageName = e.page; }
        page.addItem (int (e.knob) + 2, e.name);
    }
    finish();
    knobs.onChange = [this] { if (const int id = knobs.getSelectedId(); id > 0) assign (K (id - 2)); };
    addAndMakeVisible (knobs);
    sitsAt = std::make_unique<Sits> (proc);
    addAndMakeVisible (*sitsAt);
    for (const auto* i : kAmounts)
    {
        amounts.push_back (std::make_unique<Dial> (proc, *i, String(), false));
        amounts.back()->setCompact (true);
        addChildComponent (*amounts.back());
    }

    picture = std::make_unique<EnvGraph> (proc);
    addAndMakeVisible (*picture);

    auto lit = [this] { return kColours[picture->shown()]; };
    const std::pair<const P::Info*, px::Shape> shapes[] {
        { &P::envPluck, shapeOf ({ { 5, 1, 0 }, { 450, 0, 0.46f } }, 1, false) },
        { &P::envSwell, shapeOf ({ { 400, 1, -0.4f }, { 600, 0, 0.3f } }, 1, false) },
        { &P::envHold, shapeOf ({ { 20, 1, 0 }, { 200, 0.6f, 0.46f }, { 400, 0, 0.46f } }, 2, true) },
        { &P::envBackwards, shapeOf ({ { 500, 1, -0.6f }, { 30, 0, 0 } }, 1, false) },
        { &P::envBounce, shapeOf ({ { 10, 1, 0 }, { 180, 0.1f, 0.3f }, { 40, 0.7f, 0.2f }, { 180, 0.05f, 0.3f }, { 40, 0.4f, 0.2f }, { 250, 0, 0.3f } }, 1, false) } };
    int x = 2;
    for (const auto& [info, shape] : shapes)
    {
        const int w = info == &P::envBackwards ? 84 : 58;
        auto b = std::make_unique<PanelButton> (*info, pill (String (info->name).fromLastOccurrenceOf (" ", false, false).toUpperCase(), lit));
        b->onClick = [this, s = shape] { auto e = picture->envelope(); e.shape = s; picture->choose (1); picture->set (e); };
        give (std::move (b), { x, 296, w, 24 });
        x += w + 5;
    }
    auto held = [this] { return picture->envelope().shape.held; };
    auto button = [&] (const P::Info& i, const char* name, Rectangle<int> r, std::function<bool()> on, std::function<void()> act)
    {
        auto b = std::make_unique<PanelButton> (i, pill (name, lit, std::move (on)));
        b->onClick = std::move (act);
        auto* raw = b.get();
        give (std::move (b), r);
        return raw;
    };
    auto hold_ = [this] (bool h) { return [this, h] { auto e = picture->envelope(); e.shape.held = h; picture->set (e); }; };
    hold = button (P::envHeld, "HOLD WHILE IT LASTS", { 350, 296, 146, 24 }, held, hold_ (true));
    once = button (P::envOnce, "PLAY ONCE", { 501, 296, 109, 24 }, [held] { return ! held(); }, hold_ (false));
    holdHere = button (P::envHoldHere, "HOLD HERE", { 2, 330, 88, 24 }, {}, [this] { auto e = picture->envelope(); e.shape.hold = picture->chosen(); picture->set (e); });
    add = button (P::envAdd, "ADD DOT", { 95, 330, 76, 24 }, {}, [this]
    {
        const auto o = picture->layout();
        const int i = juce::jmin (picture->chosen(), picture->envelope().shape.points - 2);
        picture->addAt ((o.at[std::size_t (i)].out + o.at[std::size_t (i + 1)].x) / 2.0f);
    });
    take = button (P::envRemove, "REMOVE DOT", { 176, 330, 96, 24 }, {}, [this] { picture->remove (picture->chosen()); });

    field (time, P::envMs, { 370, 330, 62, 24 }, [] (px::Shape& s, int i, float v) { s.ms[i] = v; });
    field (level, P::envLevel, { 474, 330, 50, 24 }, [] (px::Shape& s, int i, float v) { s.level[i] = v / 100.0f; });
    field (bend, P::envBend, { 560, 330, 50, 24 }, [] (px::Shape& s, int i, float v) { s.bend[i] = v / 100.0f; });

    picture->onChange = [this] { raised = {}; refresh(); };
    show (0);
}

juce::Slider& EnvPanel::sits() noexcept { return *sitsAt; }

EnvPanel::~EnvPanel() { knobs.setLookAndFeel (nullptr); }

void EnvPanel::give (std::unique_ptr<juce::Button> b, Rectangle<int> r)
{
    addAndMakeVisible (*b);
    b->setBounds (r);
    buttons.push_back (std::move (b));
}

void EnvPanel::field (juce::Label& l, const P::Info& i, Rectangle<int> r, std::function<void (px::Shape&, int, float)> put)
{
    l.setTitle (i.name);
    l.setDescription (i.description);
    l.setHelpText (i.description);
    l.setEditable (true, true, false);
    l.setFont (plex (12.0f, 600));
    l.setJustificationType (juce::Justification::centred);
    l.setColour (juce::Label::backgroundColourId, Colour (0xff18181c));
    l.setColour (juce::Label::outlineColourId, juce::Colours::white.withAlpha (0.18f));
    l.setColour (juce::Label::textColourId, colour::paper);
    l.setColour (juce::Label::outlineWhenEditingColourId, colour::accent);
    l.setBounds (r);
    l.onTextChange = [this, &l, put]
    {
        const auto t = l.getText().trim();
        if (t.isNotEmpty() && t.containsOnly ("-+.0123456789 %msMS"))
        {
            auto e = picture->envelope();
            const float v = t.getFloatValue() * (&l == &time && t.endsWithIgnoreCase ("s") && ! t.endsWithIgnoreCase ("ms") ? 1000.0f : 1.0f);
            put (e.shape, picture->chosen(), v);      // held to its range where it is kept
            picture->set (e);
        }
        refresh();
    };
    addAndMakeVisible (l);
}

void EnvPanel::resized()
{
    for (int n = 0; n < kFour; ++n) tabs[std::size_t (n)]->setBounds (2 + 153 * n, 0, 149, 40);
    knobs.setBounds (2, 64, 196, 26);
    sitsAt->setBounds (210, 66, 120, 34);
    for (auto& a : amounts) a->setBounds (338, 48, 70, 58);
    picture->setBounds (2, 112, 608, 176);
}

void EnvPanel::show (int n)
{
    raised = {};
    picture->show (n);
    for (int k = 0; k < kFour; ++k)
    {
        tabs[std::size_t (k)]->setToggleState (k == picture->shown(), juce::dontSendNotification);
        amounts[std::size_t (k)]->setVisible (k == picture->shown());
    }
    refresh();
    repaint();
}

// Picked by hand (as D-182): what it needs to be heard is brought up, unless another envelope does that; it gets an
// Amount if it has none, and one already at its end that way goes the other.
void EnvPanel::assign (K k)
{
    auto e = picture->envelope();
    if (e.knob == k) return;
    e.knob = k;
    picture->set (e);
    raised = {};
    const auto* mine = px::knobs::find (k);
    if (mine == nullptr) { refresh(); return; }

    if (const auto* need = px::knobs::find (mine->needs))
    {
        const auto s = proc.settings().onAxis();
        const bool heard = need->knob == K::send ? s.usesRoom() : need->knob == K::delay ? s.echoHeard() : need->knob == K::shimmer ? s.haloHeard()
                         : need->knob == K::texture ? s.texture.levelDb > -60.5f : need->knob == K::below ? s.below.amount > 0.0f
                         : s.grain.mix > 0.0f || s.axis < 0.0f;                 // below Land set grains are gone whatever (D-111)
        bool brought = false;
        for (int n = 0; n < kFour; ++n) brought = brought || (proc.envelope (n).knob == need->knob && proc.settings().assigned[n].amount != 0.0f);
        if (! heard && ! brought)
        {
            for (const auto* i : need->controls) if (auto* q = proc.state().getParameter (i->id)) setTo (*q, juce::jmax (q->getValue(), q->convertTo0to1 (mine->to)));
            raised = String (need->name) + " was turned up so that you can hear it.";
        }
    }
    proc.wake (mine->controls[0]->id);

    auto& amount = *proc.state().getParameter (kAmounts[picture->shown()]->id);
    float a = amount.convertFrom0to1 (amount.getValue());
    if (a == 0.0f) a = kUsual;
    const float at = proc.state().getParameter (mine->controls[0]->id)->getValue();
    if (atEnd (proc, *mine, at, a / 100.0f)) a = -a;
    setTo (amount, amount.convertTo0to1 (a));
    refresh();
}

String EnvPanel::hint() const
{
    const auto* e = px::knobs::find (picture->envelope().knob);
    if (e == nullptr) return "Pick what this envelope moves.";
    const auto* trigger = proc.state().getParameter (P::envTrigger.id);
    if (trigger->getValue() == 0.0f) return "TRIGGER is off, so nothing starts it.";
    const auto* q = proc.state().getParameter (e->controls[0]->id);
    const float a = proc.settings().assigned[picture->shown()].amount, at = q->getValue(), to = juce::jlimit (0.0f, 1.0f, at + a);
    if (a == 0.0f) return "Its Amount is 0, so it moves nothing.";
    if (atEnd (proc, *e, at, a)) return String (e->name) + " is at its end that way: turn Amount the other way, or move where it sits.";
    return "At its top: " + q->getText (at, 64) + " to " + q->getText (to, 64) + ". " + raised;
}

void EnvPanel::tick()
{
    if (! isShowing()) return;
    picture->tick();
    if (++ticks % 3 == 0) refresh();                 // with the value at the graph's corner, in one frame
}

// What is set, wherever it was set from: the host, a preset, A or B.
void EnvPanel::refresh()
{
    picture->refresh();
    const auto& e = picture->envelope();
    const auto& s = e.shape;
    const int n = picture->shown(), i = picture->chosen(), last = s.points - 1;
    if (const int id = int (e.knob) + 2; knobs.getSelectedId() != id) knobs.setSelectedId (id, juce::dontSendNotification);
    sitsAt->setKnob (e.knob);
    sitsAt->follow();
    auto dim = [] (juce::Component& c, bool idle) { const float a = idle ? colour::dimmed : 1.0f; if (std::fabs (c.getAlpha() - a) > 0.01f) c.setAlpha (a); };
    dim (*amounts[std::size_t (n)], e.knob == K::none);
    auto able = [&] (juce::Button* b, bool is) { if (b->isEnabled() != is) b->setEnabled (is); dim (*b, ! is); };
    able (holdHere, s.held && i < last && i != s.hold);
    able (add, s.points < px::Shape::kMost);
    able (take, i < last && s.points > 3);
    for (auto [b, on] : { std::pair (hold, s.held), std::pair (once, ! s.held) }) if (b->getToggleState() != on) { b->setToggleState (on, juce::dontSendNotification); b->repaint(); }
    auto say = [] (juce::Label& l, const String& t) { if (! l.isBeingEdited() && l.getText() != t) l.setText (t, juce::dontSendNotification); };
    say (time, String (juce::roundToInt (s.ms[i])));
    say (level, percent (s.level[i]));
    say (bend, percent (s.bend[i]));
    if (level.isEnabled() == (i == last)) level.setEnabled (i != last);
    dim (level, i == last);
    bool moved = false;
    for (int k = 0; k < kFour; ++k)
    {
        const auto on = int (proc.envelope (k).knob);
        const float v = on >= 0 ? std::round (proc.envelopeRun (k).height * 40.0f) / 40.0f : 0.0f;
        auto& b = *tabs[std::size_t (k)];
        if (on != onKnob[std::size_t (k)]) { onKnob[std::size_t (k)] = on; b.repaint(); }
        if (v != bars[std::size_t (k)]) { bars[std::size_t (k)] = v; moved = true; }
    }
    if (moved) repaint (0, tabs[0]->getBottom() - 7, getWidth(), 4);     // one area: each costs more than its size (D-123)
    if (const auto h = hint() + String (i); h != hintShown) { hintShown = h; repaint (0, 44, getWidth(), 66); repaint (0, 326, getWidth(), 34); }
}

void EnvPanel::paint (Graphics& g)
{
    g.fillAll (juce::Colours::black);
    const bool none = picture->envelope().knob == K::none;
    if (g.clipRegionIntersects ({ 0, 42, getWidth(), 68 }))
    {
        text (g, "MOVES", 100, 54, 10, colour::ink, juce::Justification::centred, 700);
        text (g, "SITS AT", 270, 54, 10, none ? colour::inkSoft.withAlpha (0.6f) : colour::ink, juce::Justification::centred, 700);
        text (g, "AMOUNT", 373, 47, 10, none ? colour::inkSoft.withAlpha (0.6f) : colour::ink, juce::Justification::centred, 700);
        g.setFont (plex (11.0f, 600));
        g.setColour (colour::pale);
        g.drawFittedText (hint(), { 420, 50, 190, 56 }, juce::Justification::centredLeft, 4, 0.9f);
    }
    if (! g.clipRegionIntersects ({ 0, 326, getWidth(), 34 })) return;
    text (g, "DOT " + String (picture->chosen()), 290, 342, 10, kColours[picture->shown()], juce::Justification::centredLeft, 700, 1);
    text (g, "MS", 364, 342, 10, colour::label, juce::Justification::centredRight, 700);
    text (g, "LEVEL", 470, 342, 10, colour::label, juce::Justification::centredRight, 700);
    text (g, "BEND", 556, 342, 10, colour::label, juce::Justification::centredRight, 700);
}

std::unique_ptr<juce::AccessibilityHandler> EnvPanel::createAccessibilityHandler()
{
    return std::make_unique<juce::AccessibilityHandler> (*this, juce::AccessibilityRole::group);
}

} // namespace px::ui
