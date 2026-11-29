#include "BandEditor.h"

#include <cmath>
#include <utility>

namespace {
constexpr double kLowest = 20.0, kHighest = 20000.0, kMostWidth = 200.0;
const juce::Colour kDeep  { 0xff22150f };
const juce::Colour kRust  { 0xff683618 };
const juce::Colour kAmber { 0xfff8aa48 };
const juce::Colour kCream { 0xfffce2ba };

juce::RangedAudioParameter& parameter (ParalluxProcessor& p, const px::param::Info& i)
{
    auto* q = p.state().getParameter (i.id);
    jassert (q != nullptr);
    return *q;
}
}

BandCurve::BandCurve (double lowMidHz, double midHighHz, double sampleRate)
    : rate (sampleRate),
      g1 (std::tan (juce::MathConstants<double>::pi * lowMidHz / sampleRate)),
      g2 (std::tan (juce::MathConstants<double>::pi * midHighHz / sampleRate))
{
}

std::array<double, 3> BandCurve::at (double hz) const
{
    if (hz >= 0.4999 * rate)
        return { 0.0, 0.0, 1.0 };
    const double g = std::tan (juce::MathConstants<double>::pi * hz / rate);
    const double low = 1.0 / (1.0 + std::pow (g / g1, 4.0)), under = 1.0 / (1.0 + std::pow (g / g2, 4.0));
    return { low, (1.0 - low) * under, (1.0 - low) * (1.0 - under) };
}

// Provisional: Stage C picks the colours. Each node also carries its letter, so
// nothing depends on telling them apart.
juce::Colour BandEditor::bandColour (int band)
{
    const juce::Colour c[] { juce::Colour (0xffd0582a), juce::Colour (0xfff8aa48), juce::Colour (0xff9fc3c9) };
    return c[juce::jlimit (0, 2, band)];
}

BandEditor::Grip::Grip (BandEditor& o, const px::param::Info& p, const px::param::Info& spoken, int b, bool s)
    : param (parameter (o.proc, p)), owner (o), band (b), sideways (s),
      attachment (param, [this] (float v) { current = v; owner.place(); })
{
    setTitle (spoken.name);
    setDescription (spoken.description);
    setHelpText (spoken.description);
    setWantsKeyboardFocus (true);
    setMouseCursor (sideways ? juce::MouseCursor::LeftRightResizeCursor : juce::MouseCursor::UpDownResizeCursor);
    current = param.convertFrom0to1 (param.getValue());
    o.addAndMakeVisible (*this);
}

BandEditor::Grip::~Grip() { endDrag(); }

void BandEditor::Grip::set (float v)
{
    const auto& r = param.getNormalisableRange();
    attachment.setValueAsCompleteGesture (juce::jlimit (r.start, r.end, v));
}

void BandEditor::Grip::nudge (int steps)
{
    // A semitone, or 5% of width.
    set (sideways ? current * std::pow (2.0f, float (steps) / 12.0f) : current + 5.0f * float (steps));
}

void BandEditor::Grip::paint (juce::Graphics& g)
{
    const auto r = getLocalBounds().toFloat().reduced (4.0f);
    if (sideways)
    {
        g.setColour (kCream);
        g.fillRoundedRectangle (r, 3.0f);
    }
    else
    {
        const bool on = owner.focused == band;
        g.setColour (kDeep);
        g.fillEllipse (r);
        g.setColour (bandColour (band));
        if (on) g.fillEllipse (r);
        else    g.drawEllipse (r.reduced (1.0f), 2.0f);
        g.setColour (on ? kDeep : kCream);
        g.setFont (juce::FontOptions (12.0f, juce::Font::bold));
        g.drawText (band == 0 ? "L" : band == 1 ? "M" : "H", r, juce::Justification::centred);
    }
    if (hasKeyboardFocus (false))
    {
        g.setColour (kCream);
        g.drawRect (getLocalBounds(), 1);
    }
}

void BandEditor::Grip::mouseDown (const juce::MouseEvent& e)
{
    grabbed = e.getEventRelativeTo (&owner).position;
    from = current;
    if (! sideways) owner.focusBand (band);
}

void BandEditor::Grip::mouseDrag (const juce::MouseEvent& e)
{
    // Measured from where it was grabbed, so it does not jump to the pointer.
    const auto moved = e.getEventRelativeTo (&owner).position - grabbed;
    if (! dragging)
    {
        // A click alone must not write automation.
        if (moved.getDistanceFromOrigin() < 2.0f) return;
        dragging = true;
        attachment.beginGesture();
    }
    const auto area = owner.plot();
    const float v = sideways
        ? float (from * std::pow (kHighest / kLowest, double (moved.x / area.getWidth())))
        : from - float (kMostWidth) * moved.y / area.getHeight();
    const auto& r = param.getNormalisableRange();
    attachment.setValueAsPartOfGesture (juce::jlimit (r.start, r.end, v));
}

void BandEditor::Grip::mouseUp (const juce::MouseEvent&) { endDrag(); }

void BandEditor::Grip::endDrag()
{
    if (std::exchange (dragging, false))
        attachment.endGesture();
}

void BandEditor::Grip::mouseDoubleClick (const juce::MouseEvent&)
{
    endDrag();
    set (param.convertFrom0to1 (param.getDefaultValue()));
}

bool BandEditor::Grip::keyPressed (const juce::KeyPress& k)
{
    const bool up = k == juce::KeyPress::upKey || k == juce::KeyPress::rightKey;
    if (! up && k != juce::KeyPress::downKey && k != juce::KeyPress::leftKey)
        return false;
    nudge (up ? 1 : -1);
    return true;
}

void BandEditor::Grip::focusGained (FocusChangeType)
{
    if (! sideways) owner.focusBand (band);
    repaint();
}

std::unique_ptr<juce::AccessibilityHandler> BandEditor::Grip::createAccessibilityHandler()
{
    struct Value final : juce::AccessibilityValueInterface
    {
        explicit Value (Grip& g) : grip (g) {}
        bool isReadOnly() const override { return false; }
        double getCurrentValue() const override { return double (grip.value()); }
        void setValue (double v) override { grip.set (float (v)); }
        juce::String getCurrentValueAsString() const override { return grip.param.getCurrentValueAsText(); }
        void setValueAsString (const juce::String& s) override { grip.set (grip.param.convertFrom0to1 (grip.param.getValueForText (s))); }
        AccessibleValueRange getRange() const override
        {
            const auto& r = grip.param.getNormalisableRange();
            return { { double (r.start), double (r.end) }, double (r.interval) };
        }
        Grip& grip;
    };
    return std::make_unique<juce::AccessibilityHandler> (
        *this, juce::AccessibilityRole::slider, juce::AccessibilityActions {},
        juce::AccessibilityHandler::Interfaces { std::make_unique<Value> (*this) });
}

BandEditor::BandEditor (ParalluxProcessor& p)
    : proc (p),
      low     (*this, px::param::widthLow,  px::param::nodeLow,     0, false),
      mid     (*this, px::param::width,     px::param::nodeMid,     1, false),
      high    (*this, px::param::widthHigh, px::param::nodeHigh,    2, false),
      lowMid  (*this, px::param::lowMid,    px::param::gripLowMid,  0, true),
      midHigh (*this, px::param::midHigh,   px::param::gripMidHigh, 1, true)
{
    setTitle ("Band Editor");
    setDescription ("The three bands and their crossovers, drawn as a curve.");
    timerCallback();
    startTimerHz (30);
}

void BandEditor::timerCallback()
{
    // Whether the chain splits depends on more than what is drawn here.
    const bool now = proc.splits();
    const int alone = int (proc.settings().solo);
    const double rate = proc.getSampleRate() > 0.0 ? proc.getSampleRate() : 48000.0;
    if (now != split || rate != shownRate || alone != solo)
    {
        solo = alone;
        split = now;
        shownRate = rate;
        repaint();
    }
}

void BandEditor::focusBand (int band)
{
    if (focused == band) return;
    focused = band;
    repaint();
    if (onFocus) onFocus (band);
}

// Room above and below for the handles, so a node can never cover one.
juce::Rectangle<float> BandEditor::plot() const { return getLocalBounds().toFloat().reduced (16.0f, 36.0f); }

float BandEditor::xOf (double hz) const
{
    return plot().getX() + plot().getWidth() * float (std::log (hz / kLowest) / std::log (kHighest / kLowest));
}

double BandEditor::hzAt (float x) const
{
    return kLowest * std::pow (kHighest / kLowest, double ((x - plot().getX()) / plot().getWidth()));
}

float BandEditor::yOf (double percent) const { return plot().getBottom() - plot().getHeight() * float (percent / kMostWidth); }

void BandEditor::resized() { place(); }

void BandEditor::place()
{
    const double a = lowMid.value(), b = midHigh.value();
    auto at = [] (Grip& g, float x, float y, int size)
    {
        g.setBounds (juce::Rectangle<int> (size, size).withCentre ({ juce::roundToInt (x), juce::roundToInt (y) }));
    };
    at (low,  xOf (std::sqrt (kLowest * a)),  yOf (low.value()),  30);
    at (mid,  xOf (std::sqrt (a * b)),        yOf (mid.value()),  30);
    at (high, xOf (std::sqrt (b * kHighest)), yOf (high.value()), 30);
    // One at each end of its line: both crossovers can stand at 800 Hz.
    at (lowMid,  xOf (a), 10.0f, 20);
    at (midHigh, xOf (b), float (getHeight()) - 10.0f, 20);
    repaint();
}

void BandEditor::mouseDown (const juce::MouseEvent& e)
{
    const double hz = hzAt (e.position.x);
    focusBand (hz < lowMid.value() ? 0 : hz < midHigh.value() ? 1 : 2);
}

void BandEditor::paint (juce::Graphics& g)
{
    // Asked here, not when a value changes: JUCE tells this panel before the
    // processor itself has the new value.
    split = proc.splits();
    solo = int (proc.settings().solo);
    const auto area = plot();
    g.setColour (kDeep);
    g.fillRoundedRectangle (getLocalBounds().toFloat(), 6.0f);

    g.setFont (juce::FontOptions (11.0f));
    for (double hz : { 50.0, 100.0, 200.0, 500.0, 1000.0, 2000.0, 5000.0, 10000.0 })
    {
        g.setColour (kRust.withAlpha (0.5f));
        g.drawVerticalLine (juce::roundToInt (xOf (hz)), area.getY(), area.getBottom());
        g.setColour (kCream.withAlpha (0.7f));
        g.drawText (hz < 1000.0 ? juce::String (int (hz)) : juce::String (int (hz / 1000.0)) + "k",
                    juce::Rectangle<float> (40.0f, 14.0f).withCentre ({ xOf (hz), area.getBottom() + 9.0f }),
                    juce::Justification::centred);
    }
    for (double w : { 0.0, 100.0, 200.0 })
    {
        g.setColour (kRust);
        g.drawHorizontalLine (juce::roundToInt (yOf (w)), area.getX(), area.getRight());
        g.setColour (kCream.withAlpha (0.7f));
        g.drawText (juce::String (int (w)) + "%", juce::Rectangle<float> (area.getX() + 2.0f, yOf (w) - 14.0f, 50.0f, 13.0f),
                    juce::Justification::centredLeft);
    }

    const double width[3] { low.value(), mid.value(), high.value() };
    const BandCurve curve (lowMid.value(), midHigh.value(), shownRate);
    for (int band = 0; band < 3; ++band)
    {
        // Bands set alike are not split, so there is one flat line to draw.
        if (! split && band != 1) continue;
        juce::Path line;
        for (float x = area.getX(); x <= area.getRight(); x += 2.0f)
        {
            const float y = yOf (width[band] * (split ? curve.at (hzAt (x))[std::size_t (band)] : 1.0));
            if (x == area.getX()) line.startNewSubPath (x, y); else line.lineTo (x, y);
        }
        g.setColour ((split ? bandColour (band) : kAmber).withAlpha (solo == 0 || solo == band + 1 ? 1.0f : 0.2f));
        g.strokePath (line, juce::PathStrokeType (split && focused == band ? 3.0f : 1.6f));
    }

    g.setColour (kCream.withAlpha (split ? 0.9f : 0.35f));
    g.drawVerticalLine (juce::roundToInt (xOf (lowMid.value())), 18.0f, area.getBottom());
    g.drawVerticalLine (juce::roundToInt (xOf (midHigh.value())), area.getY(), float (getHeight()) - 18.0f);

    // Always said: a forgotten solo is a broken mix.
    if (! split || solo != 0)
    {
        g.setColour (kCream);
        g.setFont (juce::FontOptions (12.0f));
        g.drawText (solo == 0 ? "Bands set alike: nothing is split"
                              : solo == 1 ? "Solo: Low" : solo == 2 ? "Solo: Mid" : "Solo: High", getLocalBounds().removeFromTop (22).withTrimmedRight (12),
                    juce::Justification::centredRight);
    }
}
