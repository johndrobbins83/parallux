#include "EnvelopePage.h"
#include "UserSettings.h"
#include "Console.h"

#include <cmath>

namespace px::ui {

namespace {
namespace P = px::param;
using juce::Colour; using juce::Graphics; using juce::String;
float valueOf (const juce::RangedAudioParameter& q) { return q.convertFrom0to1 (q.getValue()); }
String ms (float v) { return v < 1000.0f ? String (juce::roundToInt (v)) + " ms" : String (v / 1000.0f, 2) + " s"; }
// The shares of the width each part takes, and their longest, as the wireframe draws them.
constexpr float kAShare = 0.25f, kDShare = 0.25f, kHold = 0.18f, kRShare = 0.32f;
constexpr float kAMax = 2000.0f, kDMax = 4000.0f, kRMax = 8000.0f;
float along (float v, float share, float most, float w) { return share * w * std::log (1.0f + v) / std::log (most + 1.0f); }
float msAt (float dx, float share, float most, float w) { return juce::jlimit (1.0f, most, std::exp (dx / (share * w) * std::log (most + 1.0f)) - 1.0f); }
}

EnvCard::EnvCard (ParalluxProcessor& p, int f, String l, const P::Info* const ids[5]) : proc (p), field (f), label (std::move (l))
{
    for (int i = 0; i < 5; ++i) params[i] = proc.state().getParameter (ids[i]->id);
    trigger = proc.state().getParameter (P::envTrigger.id);
    setTitle (label.substring (0, 1) + label.substring (1).toLowerCase() + " Envelope");
    setDescription (P::envShape.description);
    setHelpText (P::envShape.description);
    points.push_back (std::make_unique<Point> (*this, *params[1], nullptr, 0));
    points.push_back (std::make_unique<Point> (*this, *params[2], params[3], 1));
    points.push_back (std::make_unique<Point> (*this, *params[4], nullptr, 2));
    for (auto& pt : points) addAndMakeVisible (*pt);
    setOpaque (true);                          // its own corners: the page behind is not drawn again (D-123)
    startTimerHz (30);
}

EnvCard::~EnvCard() = default;

EnvCard::Point& EnvCard::point (int i) { return *points[size_t (i)]; }
float EnvCard::value (int i) const { return valueOf (*params[i]); }
bool EnvCard::off() const { return value (0) == 0.0f || juce::roundToInt (valueOf (*trigger)) == 0; }

EnvCard::Corners EnvCard::corners() const
{
    Corners c;
    const float gw = float (getWidth()) - 12.0f;
    c.gx = 10.0f;
    c.xa = c.gx + along (value (1), kAShare, kAMax, gw);
    c.xd = c.xa + along (value (2), kDShare, kDMax, gw);
    c.xs = c.xd + kHold * gw;
    c.xr = c.xs + along (value (4), kRShare, kRMax, gw);
    c.top = 30.0f;
    c.base = float (getHeight()) - 24.0f;
    return c;
}

juce::String EnvCard::readout() const
{
    return "A " + ms (value (1)) + "   D " + ms (value (2)) + "   S " + String (juce::roundToInt (value (3))) + "%   R " + ms (value (4));
}

std::optional<juce::Point<float>> EnvCard::runner() const
{
    const int st = proc.envelopeStage (field);
    const float v = juce::jlimit (0.0f, 1.0f, proc.envelopeLevel (field));
    if (off() || st == 0 || v < 0.001f) return std::nullopt;
    const auto c = corners();
    const float s = value (3) / 100.0f;
    float x = c.xa;
    if (st == 1) x = c.gx + (c.xa - c.gx) * v;
    else if (st == 2)
    {
        // The decay goes 99% of the way in its time: how far along it is, from how far it has come.
        const float u = 1.0f - s > 1.0e-4f ? juce::jlimit (0.0f, 1.0f, -std::log (juce::jmax (1.0e-4f, (v - s) / (1.0f - s))) / 4.6f) : 1.0f;
        x = c.xa + (c.xd - c.xa) * u;
    }
    else if (st == 3)
        x = c.xd + (c.xs - c.xd) * float (reducedMotion() ? 1.0 : juce::jlimit (0.0, 1.0, (juce::Time::getMillisecondCounterHiRes() - sustainSince) / 500.0));
    else if (st == 4)
    {
        const float u = juce::jlimit (0.0f, 1.0f, -std::log (juce::jmax (1.0e-4f, v / juce::jmax (1.0e-4f, releasedFrom))) / 4.6f);
        x = c.xs + (c.xr - c.xs) * u;
    }
    return juce::Point<float> (x, c.base - (c.base - c.top) * v);
}

void EnvCard::timerCallback()
{
    const int st = proc.envelopeStage (field);
    if (st == 3 && lastStage != 3) sustainSince = juce::Time::getMillisecondCounterHiRes();
    if (st == 4 && lastStage != 4) releasedFrom = juce::jmax (1.0e-3f, lastStage == 3 ? value (3) / 100.0f : proc.envelopeLevel (field));
    // Off, there is no dot, so a hit changes nothing here.
    const bool moving = (st != 0 || lastStage != 0) && ! off();
    lastStage = st;
    if (moving && isShowing()) repaint();
}

void EnvCard::place()
{
    const auto c = corners();
    const float ys = c.base - (c.base - c.top) * value (3) / 100.0f;
    const juce::Point<float> at[3] { { c.xa, c.top }, { c.xd, ys }, { c.xr, c.base } };
    for (int i = 0; i < 3; ++i)
        points[size_t (i)]->setBounds (juce::Rectangle<int> (18, 18).withCentre (at[i].roundToInt()));
}

void EnvCard::resized() { place(); }

void EnvCard::paint (Graphics& g)
{
    // The card's own ground (the drawer draws the part beside it, under the Amount), its left
    // corners rounded as the card's.
    g.fillAll (juce::Colours::black);
    g.setColour (Colour (0xff0b0b0e));
    g.fillRoundedRectangle (getLocalBounds().toFloat().withWidth (float (getWidth()) + 20.0f), 6.0f);
    const bool dim = off();
    text (g, label, 10, 13, 10, dim ? px::ui::colour::muted : colour::gold, juce::Justification::centredLeft, 700, 2);
    const auto c = corners();
    const float s = value (3) / 100.0f, ys = c.base - (c.base - c.top) * s;
    const float alpha = dim ? 0.4f : 1.0f;
    g.setColour (juce::Colours::white.withAlpha (0.08f));
    g.fillRect (c.gx, c.base, float (getWidth()) - 12.0f, 1.0f);
    // The shape: straight up in the attack; the decay and the release each go 99% of the way in
    // their time, so they are drawn as the curves they are.
    juce::Path shape;
    shape.startNewSubPath (c.gx, c.base);
    shape.lineTo (c.xa, c.top);
    for (int i = 1; i <= 24; ++i)
    {
        const float u = float (i) / 24.0f, v = s + (1.0f - s) * std::exp (-4.6f * u);
        shape.lineTo (c.xa + (c.xd - c.xa) * u, c.base - (c.base - c.top) * v);
    }
    shape.lineTo (c.xs, ys);
    for (int i = 1; i <= 24; ++i)
    {
        const float u = float (i) / 24.0f, v = i == 24 ? 0.0f : s * std::exp (-4.6f * u);
        shape.lineTo (c.xs + (c.xr - c.xs) * u, c.base - (c.base - c.top) * v);
    }
    juce::Path fill (shape);
    fill.closeSubPath();
    g.setColour (colour::accent.withAlpha (0.16f * alpha));
    g.fillPath (fill);
    g.setColour (colour::accent.withAlpha (alpha));
    g.strokePath (shape, juce::PathStrokeType (2.0f));
    if (const auto r = runner())
    {
        g.setColour (juce::Colours::white);
        g.fillEllipse (r->x - 4.0f, r->y - 4.0f, 8.0f, 8.0f);
    }
    text (g, readout(), c.gx, float (getHeight()) - 9.0f, 9, px::ui::colour::label.withAlpha (alpha), juce::Justification::centredLeft, 600, 0.3f);
}

std::unique_ptr<juce::AccessibilityHandler> EnvCard::createAccessibilityHandler()
{
    return std::make_unique<juce::AccessibilityHandler> (*this, juce::AccessibilityRole::group);
}

//==============================================================================
EnvCard::Point::Point (EnvCard& o, juce::RangedAudioParameter& x, juce::RangedAudioParameter* y, int k)
    : xParam (x), yParam (y), kind (k), owner (o),
      xAttach (xParam, [this] (float) { owner.place(); owner.repaint(); })
{
    if (yParam != nullptr)
        yAttach = std::make_unique<juce::ParameterAttachment> (*yParam, [this] (float) { owner.place(); owner.repaint(); });
    setTitle (xParam.getName (64));
    const String said[] { "The attack: drag it sideways for how long the shape takes to reach the top.",
                          "The decay and the sustain: sideways for how long the fall takes, up and down for the level it holds.",
                          "The release: drag it sideways for how long the shape takes to die away once the hit or the note ends." };
    setDescription (said[kind]);
    setHelpText (said[kind]);
    setComponentID (xParam.getParameterID());
    if (yParam != nullptr) getProperties().set ("also", yParam->getParameterID());
    setWantsKeyboardFocus (true);
    setRepaintsOnMouseActivity (true);
    setMouseCursor (kind == 1 ? juce::MouseCursor::DraggingHandCursor : juce::MouseCursor::LeftRightResizeCursor);
}

EnvCard::Point::~Point()
{
    if (dragging) { xAttach.endGesture(); if (yAttach) yAttach->endGesture(); }
}

void EnvCard::Point::paint (Graphics& g)
{
    const auto c = getLocalBounds().toFloat().getCentre();
    const bool hot = isMouseOverOrDragging() || hasKeyboardFocus (false);
    const float r = hot ? 6.0f : 4.5f, alpha = owner.off() ? 0.5f : 1.0f;
    g.setColour ((hot ? juce::Colours::white : Colour (0xffe8e6e0)).withAlpha (alpha));
    g.fillEllipse (c.x - r, c.y - r, 2 * r, 2 * r);
    g.setColour (juce::Colours::black);
    g.drawEllipse (c.x - r, c.y - r, 2 * r, 2 * r, 2.0f);
}

void EnvCard::Point::moveTo (juce::Point<float> at)
{
    const auto c = owner.corners();
    const float gw = float (owner.getWidth()) - 12.0f;
    auto set = [this] (juce::ParameterAttachment& a, juce::RangedAudioParameter& q, float v)
    {
        const auto& r = q.getNormalisableRange();
        v = juce::jlimit (r.start, r.end, v);
        dragging ? a.setValueAsPartOfGesture (v) : a.setValueAsCompleteGesture (v);
    };
    if (kind == 0) set (xAttach, xParam, msAt (at.x - c.gx, kAShare, kAMax, gw));
    if (kind == 1)
    {
        set (xAttach, xParam, msAt (at.x - c.xa, kDShare, kDMax, gw));
        set (*yAttach, *yParam, (c.base - at.y) / (c.base - c.top) * 100.0f);
    }
    if (kind == 2) set (xAttach, xParam, msAt (at.x - c.xs, kRShare, kRMax, gw));
}

void EnvCard::Point::mouseDown (const juce::MouseEvent&)
{
    dragging = true;
    xAttach.beginGesture();
    if (yAttach) yAttach->beginGesture();
}

void EnvCard::Point::mouseDrag (const juce::MouseEvent& e) { moveTo (e.getEventRelativeTo (&owner).position); }

void EnvCard::Point::mouseUp (const juce::MouseEvent&)
{
    if (! std::exchange (dragging, false)) return;
    xAttach.endGesture();
    if (yAttach) yAttach->endGesture();
}

void EnvCard::Point::mouseDoubleClick (const juce::MouseEvent&)
{
    if (std::exchange (dragging, false)) { xAttach.endGesture(); if (yAttach) yAttach->endGesture(); }
    xAttach.setValueAsCompleteGesture (xParam.convertFrom0to1 (xParam.getDefaultValue()));
    if (yAttach) yAttach->setValueAsCompleteGesture (yParam->convertFrom0to1 (yParam->getDefaultValue()));
}

void EnvCard::Point::nudge (juce::RangedAudioParameter& q, int steps)
{
    // A fortieth of the way across the control as it is turned (the times are skewed, as on a dial).
    const float to = q.convertFrom0to1 (juce::jlimit (0.0f, 1.0f, q.getValue() + float (steps) / 40.0f));
    if (&q == &xParam) xAttach.setValueAsCompleteGesture (to); else if (yAttach) yAttach->setValueAsCompleteGesture (to);
}

bool EnvCard::Point::keyPressed (const juce::KeyPress& k)
{
    if (k == juce::KeyPress::leftKey || k == juce::KeyPress::rightKey) { nudge (xParam, k == juce::KeyPress::rightKey ? 1 : -1); return true; }
    if (yParam != nullptr && (k == juce::KeyPress::upKey || k == juce::KeyPress::downKey)) { nudge (*yParam, k == juce::KeyPress::upKey ? 1 : -1); return true; }
    return false;
}

std::unique_ptr<juce::AccessibilityHandler> EnvCard::Point::createAccessibilityHandler()
{
    struct Value final : juce::AccessibilityValueInterface
    {
        explicit Value (Point& p) : pt (p) {}
        bool isReadOnly() const override { return false; }
        double getCurrentValue() const override { return double (valueOf (pt.xParam)); }
        void setValue (double v) override { pt.xAttach.setValueAsCompleteGesture (float (v)); }
        String getCurrentValueAsString() const override
        {
            return pt.xParam.getCurrentValueAsText() + (pt.yParam != nullptr ? ", " + pt.yParam->getCurrentValueAsText() : String());
        }
        void setValueAsString (const String& s) override { setValue (pt.xParam.convertFrom0to1 (pt.xParam.getValueForText (s))); }
        AccessibleValueRange getRange() const override
        {
            const auto& r = pt.xParam.getNormalisableRange();
            return { { double (r.start), double (r.end) }, double (r.interval) };
        }
        Point& pt;
    };
    return std::make_unique<juce::AccessibilityHandler> (*this, juce::AccessibilityRole::slider, juce::AccessibilityActions {},
                                                         juce::AccessibilityHandler::Interfaces { std::make_unique<Value> (*this) });
}

} // namespace px::ui
