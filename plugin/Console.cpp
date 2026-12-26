#include "Console.h"
#include "UserSettings.h"
#include "PluginEditor.h"
#include "Drawer.h"
#include "Presets.h"
#include "CrashLog.h"
#include "Feedback.h"
#include "BinaryData.h"

#include <cmath>

namespace px::ui {

namespace {
using juce::Colour; using juce::Graphics; using juce::Rectangle; using juce::String;
namespace P = px::param;
namespace C = colour;
constexpr float pi = juce::MathConstants<float>::pi;

// The wireframe's rectangles (main.html, R), in the window's own pixels.
// D-126 (John, 2026-12-07: more room in the shell, the display a tad bigger): 1240 x 800, the bezel
// an eighth bigger than the drawer's own 672 x 584, which is drawn at that scale.
constexpr float kDrawerScale = 1.125f;
const Rectangle<int> kBezel { 242, 20, 756, 657 }, kPreset { 260, 44, 720, 34 }, kScreen { 260, 88, 720, 468 }, kBox { 260, 566, 720, 98 };
// Folded (wireframe 1, setTips): the box is one line and the screen 64 px taller.
const Rectangle<int> kBoxFolded { 260, 638, 720, 26 }, kBoxArea = kBox.getUnion (kBoxFolded).expanded (4);
const Rectangle<int> kTipsOpen { 906, 574, 62, 20 }, kTipsFolded { 906, 641, 62, 20 }, kGuardLight { 33, 37, 186, 36 };   // level with the Shimmer title
// The D-pad's readout only shows while the D-pad is pointed at or pressed (John, 2026-12-07).
const Rectangle<int> kCorr { 39, 77, 180, 52 }, kAxis { 49, 176, 160, 380 }, kDpad { 72, 628, 124, 124 }, kDlcd { 54, 590, 160, 22 };
// The right column, loosened (John, 2026-12-06: "very close and tight ... the notches of the meter
// are touching the base of the knob titles"): smaller tick rings with a clear gap under each title,
// and the switch, the lamp, LAND, RAND and the grille spaced out under them.
const Rectangle<int> kShimtex { 1035, 46, 168, 108 }, kGrains { 1035, 172, 168, 108 }, kAir { 1035, 298, 168, 108 };   // clear of the shell's curve
// Spaced evenly down to the grille (John, 2026-12-07): about 36 px between each.
const Rectangle<int> kBelow { 1047, 458, 144, 28 }, kKeep { 1047, 532, 144, 22 }, kLand { 1045, 598, 56, 56 }, kRand { 1127, 586, 56, 56 };
const Rectangle<int> kGrille { 1047, 700, 150, 88 };
// Under the bezel: Advanced, bigger, with A and B under it (small Land and Rand buttons); the
// wordmark in the middle of the window; Dry/Wet and Out clear of the box.
const Rectangle<int> kAdv { 266, 694, 196, 46 }, kSlotA { 317, 752, 34, 34 }, kSlotB { 377, 752, 34, 34 };
// In, Dry/Wet and Out, a row of three at the same spacing (John, 2026-12-12: "add an input gain knob to the left of dry wet").
const Rectangle<int> kWordmark { 510, 712, 220, 74 }, kUpdate { 525, 782, 190, 24 }, kIn { 742, 705, 84, 96 }, kMix { 836, 705, 84, 96 }, kOut { 930, 705, 84, 96 };
constexpr float kArm = 20.0f, kLen = 58.0f;     // a hair bigger (John, 2026-12-07)

juce::Typeface::Ptr typeface (const char* file)
{
    for (int i = 0; i < BinaryData::namedResourceListSize; ++i)
        if (String (BinaryData::originalFilenames[i]) == file)
        {
            int size = 0;
            if (auto* data = BinaryData::getNamedResource (BinaryData::namedResourceList[i], size))
                return juce::Typeface::createSystemTypefaceFor (data, size_t (size));
        }
    return {};
}

void pill (Graphics& g, Rectangle<float> r, bool over, bool down)
{
    if (! down) { g.setColour (juce::Colours::black.withAlpha (0.35f)); g.fillRoundedRectangle (r.translated (0, 3), r.getHeight() / 2); }
    r = r.translated (0, down ? 2.0f : 0.0f);
    g.setGradientFill (juce::ColourGradient (over ? Colour (0xff5a5a62) : C::pill0, 0, r.getY(), C::pill1, 0, r.getBottom(), false));
    g.fillRoundedRectangle (r, r.getHeight() / 2);
    const auto sheen = Rectangle<float> (r.getX() + 6, r.getY() + 3, r.getWidth() - 12, r.getHeight() / 2 - 4);
    g.setColour (juce::Colours::white.withAlpha (0.07f));
    g.fillRoundedRectangle (sheen, sheen.getHeight() / 2);
}

void triangle (Graphics& g, float ax, float ay, float bx, float by, float cx, float cy)
{
    juce::Path p; p.addTriangle (ax, ay, bx, by, cx, cy); g.fillPath (p);
}

String percent (double v) { return String (juce::roundToInt (v)) + "%"; }
} // namespace

// Text centred on y, as the wireframe's printed() draws it.
void text (Graphics& g, const String& s, float x, float y, float size, Colour c, juce::Justification j, int weight, float spacing)
{
    const float w = 900.0f, h = size * 2.0f;
    const Rectangle<float> r = j == juce::Justification::centredLeft  ? Rectangle<float> (x, y - h / 2, w, h)
                             : j == juce::Justification::centredRight ? Rectangle<float> (x - w, y - h / 2, w, h)
                                                                      : Rectangle<float> (x - w / 2, y - h / 2, w, h);
    // Not laid out at all where nothing of it is being drawn: laying out text is the costly part of
    // a frame, and a part that moves often repaints a corner of a panel full of it (D-123 part 5).
    // Tested against no more than it can cover: no glyph of Plex is wider than its em, so a line is
    // at most an em and its spacing a letter (the 900 px box would take in its neighbours) (D-156).
    const float most = juce::jmin (w, float (s.length()) * (std::max (size, 10.5f) * 1.05f + std::abs (spacing)) + size + 12.0f);
    const Rectangle<float> covers = j == juce::Justification::centredLeft  ? r.withWidth (most)
                                  : j == juce::Justification::centredRight ? r.withLeft (r.getRight() - most)
                                                                           : r.withSizeKeepingCentre (most, h);
    if (! g.clipRegionIntersects (covers.getSmallestIntegerContainer())) return;
    g.setFont (plex (size, weight, spacing));
    g.setColour (c);
    g.drawText (s, r, j, false);
}

void colour::useHighContrast (bool on)
{
    // Each pair: as drawn, and in High Contrast, which is at least 7:1 against the black screen and
    // the drawer (tested).
    ink     = Colour (on ? 0xffffffff : 0xffdddbd3);
    inkSoft = Colour (on ? 0xffe4e2dc : 0xff8c8a84);
    mist    = Colour (on ? 0xffe6e8ff : 0xff9ea2c4);
    label   = Colour (on ? 0xffeceef8 : 0xff9a9cb0);
    faint   = Colour (on ? 0xffb4b7c8 : 0xff55586a);
    pale    = Colour (on ? 0xffffffff : 0xffc8cad8);
    muted   = Colour (on ? 0xffc4c6d4 : 0xff6a6c80);
    boxSoft = Colour (on ? 0xfff0f2ff : 0xffb8bcd8);
    tag     = Colour (on ? 0xffd4d8ff : 0xff7e84b0);
    bright  = Colour (on ? 0xffffffff : 0xffe6e8f4);
    dimmed  = on ? 0.6f : 0.35f;
}

// Moulded into the plastic: a dark line under the ink.
void moulded (Graphics& g, const String& s, float x, float y, float size, juce::Justification j)
{
    text (g, s, x, y + 1.0f, size, C::emboss, j, 700);
    text (g, s, x, y, size, C::ink, j, 700);
}

const void* resource (const char* file, int& size)
{
    for (int i = 0; i < BinaryData::namedResourceListSize; ++i)
        if (String (BinaryData::originalFilenames[i]) == file)
            return BinaryData::getNamedResource (BinaryData::namedResourceList[i], size);
    size = 0;
    return nullptr;
}

juce::Font plex (float size, int weight, float spacing)
{
    static const auto medium = typeface ("IBMPlexSans-Medium.ttf"), semi = typeface ("IBMPlexSans-SemiBold.ttf"), bold = typeface ("IBMPlexSans-Bold.ttf");
    // Readable Text (D-146): nothing under 10.5 px, a fifth of the letter spacing, nothing lighter
    // than semibold. Off, exactly as asked.
    if (readableText())
    {
        size = std::max (size, 10.5f);
        spacing *= 0.2f;
        weight = std::max (weight, 600);
    }
    const auto& t = weight >= 700 ? bold : weight >= 600 ? semi : medium;
    // Point height is the em in pixels, as the wireframe sizes are; tracking is a share of the
    // whole line height, which is about 1.3 em in Plex.
    auto o = juce::FontOptions().withPointHeight (size).withKerningFactor (spacing / (size * 1.3f));
    return juce::Font (t != nullptr ? o.withTypeface (t) : o);
}

//==============================================================================
bool stepByKeys (juce::Slider& s, const juce::KeyPress& k) { return stepByKeys (s, k, s.getMinimum(), s.getMaximum()); }

bool stepByKeys (juce::Slider& s, const juce::KeyPress& k, double low, double high)
{
    using K = juce::KeyPress;
    const int code = k.getKeyCode();
    const auto mods = k.getModifiers();
    if (mods.isCtrlDown() || mods.isAltDown() || mods.isCommandDown()) return false;
    const double now = juce::jlimit (low, high, s.getValue());
    double to = now;
    if (code == K::deleteKey || code == K::backspaceKey)
    {
        if (! s.isDoubleClickReturnEnabled()) return false;
        to = s.getDoubleClickReturnValue();
    }
    else if (code == K::homeKey) to = low;
    else if (code == K::endKey) to = high;
    else
    {
        const int dir = code == K::upKey || code == K::rightKey ? 1 : code == K::downKey || code == K::leftKey ? -1
                      : code == K::pageUpKey ? 10 : code == K::pageDownKey ? -10 : 0;
        if (dir == 0) return false;
        // Along the slider's own travel, so a frequency or a time moves as evenly as the mouse moves it.
        to = s.proportionOfLengthToValue (juce::jlimit (0.0, 1.0, s.valueToProportionOfLength (now) + dir * (mods.isShiftDown() ? 0.001 : 0.01)));
        if (const double step = s.getInterval(); step > 0)
        {
            to = low + step * std::round ((to - low) / step);
            if (to == now) to = now + (dir > 0 ? step : -step);     // a stepped control always moves a step
        }
    }
    s.setValue (juce::jlimit (low, high, to), juce::sendNotificationSync);
    return true;
}

Dial::Dial (ParalluxProcessor& p, const P::Info& info, String l, bool b)
    : juce::Slider (juce::Slider::RotaryHorizontalVerticalDrag, juce::Slider::NoTextBox), proc (p), info (info),
      entry (px::owned::find (info.id)), label (std::move (l)), big (b),
      attachment (p.state(), info.id, *this)
{
    setTitle (info.name);
    setComponentID (info.id);
    describe();
    setMouseDragSensitivity (big ? 220 : 180);
    setWantsKeyboardFocus (true);
    if (auto* q = p.state().getParameter (info.id))
        setDoubleClickReturnValue (true, q->convertFrom0to1 (q->getDefaultValue()));
}

void Dial::setTogether (const P::Info& w, const P::Info& low, const P::Info& high)
{
    words = &w;
    mates.clear();
    for (const auto* i : { &low, &high })
        if (auto* q = proc.state().getParameter (i->id)) mates.push_back ({ q, px::owned::find (i->id), q->convertFrom0to1 (q->getValue()), 0.0 });
    setTitle (w.name);
    setComponentID (juce::String (info.id) + ".all");
    describe();
}

// By hand, before anything hears of the new value (the attachment is told after this): what the
// control shapes is made to be heard (D-182), and the other bands go along.
void Dial::valueChanged()
{
    if (! byHand) return;
    if (mates.empty()) { proc.wake (info.id); return; }
    for (auto& m : mates)
    {
        const float to = m.q->convertTo0to1 (float (juce::jlimit (0.0, 100.0, getValue() + m.off)));
        if (to == m.q->getValue()) continue;
        if (! held) m.q->beginChangeGesture();
        m.q->setValueNotifyingHost (to);
        if (! held) m.q->endChangeGesture();
    }
}

void Dial::startedDragging() { held = true;  for (auto& m : mates) m.q->beginChangeGesture(); }
void Dial::stoppedDragging() { held = false; for (auto& m : mates) m.q->endChangeGesture(); }

void Dial::mouseDrag (const juce::MouseEvent& e)
{
    const juce::ScopedValueSetter<bool> hand (byHand, true);
    juce::Slider::mouseDrag (e);
}

void Dial::giveBack()
{
    if (entry != nullptr) { proc.setOwned (entry->own, false); ownedShown = false; }
    for (auto& m : mates)
    {
        if (m.entry != nullptr) proc.setOwned (m.entry->own, false);
        if (m.q->getValue() == m.q->getDefaultValue()) continue;
        m.q->beginChangeGesture();
        m.q->setValueNotifyingHost (m.q->getDefaultValue());
        m.q->endChangeGesture();
    }
    describe();
    repaint();
}

void Dial::setCompact (bool c) { compact = c; repaint(); }

void Dial::setOwn (std::function<float()> f)
{
    own = std::move (f);
    // Read out, and typed by a screen reader, as it shows: the total.
    textFromValueFunction = [this] (double v) { return percent (juce::jlimit (0.0, 100.0, 100.0 * double (own()) + v)); };
    valueFromTextFunction = [this] (const String& t) { const auto r = live(); return juce::jlimit (r.getStart(), r.getEnd(), t.getDoubleValue() - 100.0 * double (own())); };
    describe();
    repaint();
}

// What is added to the place, from where the total is 0% to where it is 100%. The stage holds each
// to 0-1, so past either end nothing is heard to change (D-175). To the control's own tenth.
juce::Range<double> Dial::live() const
{
    if (! own) return { getMinimum(), getMaximum() };
    const double at = std::round (1000.0 * double (own())) / 10.0;
    return { juce::jlimit (getMinimum(), getMaximum(), -at), juce::jlimit (getMinimum(), getMaximum(), 100.0 - at) };
}

// The mouse and the wheel go through these, so a whole turn is the live part and no more.
double Dial::proportionOfLengthToValue (double p)
{
    if (! own) return juce::Slider::proportionOfLengthToValue (p);
    const auto r = live();
    return r.getStart() + juce::jlimit (0.0, 1.0, p) * r.getLength();
}

double Dial::valueToProportionOfLength (double v)
{
    if (! own) return juce::Slider::valueToProportionOfLength (v);
    const auto r = live();
    return r.isEmpty() ? 0.0 : juce::jlimit (0.0, 1.0, (v - r.getStart()) / r.getLength());
}

float Dial::ringAt() const
{
    const double value = shownValue();     // where the Axis has it, while it follows (D-165)
    if (own) return float (juce::jlimit (0.0, 1.0, double (own()) + value / 100.0));
    const auto range = getNormalisableRange();
    return float (range.convertTo0to1 (juce::jlimit (range.start, range.end, value)));
}

juce::String Dial::readout() const
{
    if (own) return percent (100.0 * double (ringAt()));
    const double value = shownValue();
    auto shown = const_cast<Dial*> (this)->getTextFromValue (value);
    return shown.endsWith (" %") ? percent (value) : shown;
}

// Taken over or following, in what a screen reader and the hover help say (rule 17).
void Dial::describe()
{
    juce::String d ((words != nullptr ? *words : info).description);
    if (own) d << " The dial shows the total, up to all there is, with a white dot at the place's own.";
    if (entry != nullptr)
    {
        const juce::String by = ! px::owned::byShine (entry->own) ? "the Axis" : px::owned::byAxis (entry->own) ? "the Axis and Shimmer/Texture" : "Shimmer/Texture";
        const bool two = px::owned::byShine (entry->own) && px::owned::byAxis (entry->own);
        if (ownedShown) d << " Taken over: it stays where it is set, wherever " << by << (two ? " are" : " is") << ". Double-click or Delete gives it back to " << by << ".";
        else            d << " Follows " << by << ", and shows where " << (two ? juce::String ("they have") : by + " has") << " it. Turning it takes it over from there.";
    }
    setDescription (d);
    setHelpText (d);
}

bool Dial::isOwned() const noexcept { return entry != nullptr && proc.owns (entry->own); }

double Dial::shownValue() const noexcept
{
    return entry != nullptr && heardSet && ! isOwned() ? double (heard) : getValue();
}

void Dial::setHeard (const px::Params& free)
{
    if (entry == nullptr) return;
    const float v = px::Params::field (free, entry->own) * entry->scale;
    const bool o = isOwned();
    const bool moved = ! heardSet || v != heard;
    heard = v;
    heardSet = true;
    for (auto& m : mates)
        if (m.entry != nullptr) m.heard = px::Params::field (free, m.entry->own) * m.entry->scale;
    if (o != ownedShown) { ownedShown = o; describe(); repaint(); }
    else if (moved && ! o) repaint();
}

// From where it showed: the parameter is set to what the Axis had it at, then owned.
void Dial::takeOver()
{
    if (entry != nullptr && ! isOwned())
    {
        const double from = live().clipValue (shownValue());     // the Axis can bring more than is heard
        proc.setOwned (entry->own, true);
        setValue (from, juce::sendNotificationSync);    // through the attachment, as one gesture
        ownedShown = true;
        describe();
        repaint();
    }
    for (auto& m : mates)
    {
        if (heardSet && m.entry != nullptr && ! proc.owns (m.entry->own))
        {
            proc.setOwned (m.entry->own, true);
            m.q->beginChangeGesture();
            m.q->setValueNotifyingHost (m.q->convertTo0to1 (juce::jlimit (0.0f, 100.0f, m.heard)));
            m.q->endChangeGesture();
        }
        m.off = double (m.q->convertFrom0to1 (m.q->getValue())) - getValue();
    }
}

void Dial::mouseDown (const juce::MouseEvent& e)
{
    if (e.mods.isLeftButtonDown() && e.getNumberOfClicks() < 2) takeOver();
    juce::Slider::mouseDown (e);
}

void Dial::mouseDoubleClick (const juce::MouseEvent& e)
{
    juce::Slider::mouseDoubleClick (e);      // to the default, where the place lands as tuned
    if (entry != nullptr) giveBack();
}

void Dial::mouseWheelMove (const juce::MouseEvent& e, const juce::MouseWheelDetails& w)
{
    takeOver();
    const juce::ScopedValueSetter<bool> hand (byHand, true);
    juce::Slider::mouseWheelMove (e, w);
}

bool Dial::keyPressed (const juce::KeyPress& k)
{
    using K = juce::KeyPress;
    const int code = k.getKeyCode();
    const bool back = code == K::deleteKey || code == K::backspaceKey;
    const bool step = code == K::upKey || code == K::downKey || code == K::leftKey || code == K::rightKey
                   || code == K::pageUpKey || code == K::pageDownKey || code == K::homeKey || code == K::endKey;
    if (step && ! (k.getModifiers().isCtrlDown() || k.getModifiers().isAltDown() || k.getModifiers().isCommandDown())) takeOver();
    const auto r = live();
    const juce::ScopedValueSetter<bool> hand (byHand, ! back);
    const bool used = stepByKeys (*this, k, r.getStart(), r.getEnd());
    if (used && back && entry != nullptr) giveBack();
    return used;
}

void Dial::paint (Graphics& g)
{
    const float w = float (getWidth()), h = float (getHeight()), cx = w / 2;
    // The ring's top stays a clear 8 px or more under the title.
    const float r = compact ? 11.0f : big ? 25.0f : 16.0f, cy = compact ? 28.0f : big ? 60.0f : 47.0f;
    const bool hot = isMouseOverOrDragging();
    // The name wholly inside the dial, so nothing above can cover or clip it (John, 2026-12-07).
    moulded (g, label, cx, big ? 9.0f : 8.0f, big ? 14.0f : 11.0f);

    const auto range = getNormalisableRange();
    const float placeOwn = own ? juce::jlimit (0.0f, 1.0f, own()) : 0.0f;
    const float f = ringAt();
    const bool bipolar = ! own && range.start < 0.0 && range.end > 0.0;
    const float a0 = 0.75f * pi, span = 1.5f * pi, turn = a0 + span * f;
    for (int i = 0; i <= 20; ++i)
    {
        const float q = float (i) / 20.0f, an = a0 + span * q;
        const bool major = i % 5 == 0;
        const float lo = bipolar ? std::min (0.5f, f) : 0.0f, hi = bipolar ? std::max (0.5f, f) : f;
        const bool lit = q >= lo - 1e-6f && q <= hi + 1e-6f;
        g.setColour (lit ? C::accent : C::inkSoft.withAlpha (0.55f));
        const float r0 = r + (compact ? 3.0f : 5.0f), r1 = r + (compact ? (major ? 7.0f : 6.0f) : (major ? 11.0f : 9.0f));
        g.drawLine (cx + std::cos (an) * r0, cy + std::sin (an) * r0, cx + std::cos (an) * r1, cy + std::sin (an) * r1, compact ? (major ? 2.0f : 1.5f) : (major ? 3.0f : 2.0f));
    }
    g.setColour (juce::Colours::black.withAlpha (0.4f));
    g.fillEllipse (cx - r, cy - r + 4, 2 * r, 2 * r);
    g.setColour (C::dial1);
    g.fillEllipse (cx - r, cy - r, 2 * r, 2 * r);
    // The knurled edge, catching the light from the top left.
    for (int i = 0; i < 36; ++i)
    {
        const float an = turn + float (i) / 36.0f * 2.0f * pi, light = 0.5f + 0.5f * std::cos (an + 0.75f * pi);
        g.setColour (juce::Colours::white.withAlpha (0.08f + 0.32f * light));
        g.drawLine (cx + std::cos (an) * (r - 7), cy + std::sin (an) * (r - 7), cx + std::cos (an) * (r - 1), cy + std::sin (an) * (r - 1), 2.0f);
    }
    juce::ColourGradient cap (hot ? Colour (0xff9a9aa6) : Colour (0xff82828e), cx - r * 0.3f, cy - r * 0.35f, C::dial1, cx - r * 0.3f + r * 0.9f, cy - r * 0.35f, true);
    cap.addColour (0.6, C::dial0);
    g.setGradientFill (cap);
    g.fillEllipse (cx - r * 0.74f, cy - r * 0.74f, r * 1.48f, r * 1.48f);
    g.setColour (juce::Colours::black.withAlpha (0.5f));
    g.drawEllipse (cx - r * 0.74f, cy - r * 0.74f, r * 1.48f, r * 1.48f, 1.5f);
    const juce::Line<float> line (cx + std::cos (turn) * r * 0.2f, cy + std::sin (turn) * r * 0.2f, cx + std::cos (turn) * r * 0.66f, cy + std::sin (turn) * r * 0.66f);
    g.setColour (juce::Colours::black);
    g.drawLine (line, 6.0f);
    g.setColour (C::accent);
    g.drawLine (line, 3.5f);

    if (own)
    {
        // The place's own, on the ring.
        const float an = a0 + span * placeOwn, rd = r + (compact ? 9.5f : 14.0f);
        g.setColour (juce::Colours::white);
        g.fillEllipse (cx + std::cos (an) * rd - 2.2f, cy + std::sin (an) * rd - 2.2f, 4.4f, 4.4f);
    }
    if (ownedShown)
    {
        // Taken over: a small mark at the top right, as the hover help says.
        const float mx = cx + r + (compact ? 9.0f : 14.0f), my = cy - r - (compact ? 4.0f : 6.0f);
        g.setColour (C::accent);
        g.fillEllipse (mx - 2.5f, my - 2.5f, 5.0f, 5.0f);
    }
    text (g, readout(), cx, big ? cy + 40.0f : h - 5.0f, big ? 13.0f : compact ? 10.0f : 11.0f, hot ? C::ink : C::inkSoft, juce::Justification::centred, 700, 0.5f);
}

//==============================================================================
struct AxisSlider::Look final : juce::LookAndFeel_V4
{
    juce::Slider::SliderLayout getSliderLayout (juce::Slider& s) override
    {
        juce::Slider::SliderLayout l;
        l.sliderBounds = s.getLocalBounds().reduced (0, AxisSlider::inset);
        return l;
    }
};

AxisSlider::AxisSlider (ParalluxProcessor& p)
    : juce::Slider (juce::Slider::LinearVertical, juce::Slider::NoTextBox), look (std::make_unique<Look>()),
      attachment (*p.state().getParameter (P::axis.id), [this] (float v)
      {
          pending = double (v);
          if (! isShowing()) sync();
      })
{
    auto* q = p.state().getParameter (P::axis.id);
    const auto& r = q->getNormalisableRange();
    setNormalisableRange ({ double (r.start), double (r.end), double (r.interval) });
    // What the hand or the keys do goes to the parameter at once, as one gesture a drag.
    onDragStart = [this] { attachment.beginGesture(); };
    onDragEnd = [this] { attachment.endGesture(); };
    onValueChange = [this, &p]
    {
        if (setting) return;
        const double was = pending;
        pending = getValue();
        if (isMouseButtonDown()) attachment.setValueAsPartOfGesture (float (getValue()));
        else attachment.setValueAsCompleteGesture (float (getValue()));
        // To Land or through it, from either side; leaving Land is neither (D-176).
        constexpr double land = 0.05;      // half the Axis's own step
        const double now = getValue();
        if (std::abs (was) > land && (std::abs (now) <= land || (was < 0.0) != (now < 0.0))) p.passedLand();
    };
    attachment.sendInitialUpdate();
    sync();
    setLookAndFeel (look.get());
    setTitle (P::axis.name);
    setDescription (P::axis.description);
    setHelpText (P::axis.description);
    setComponentID (P::axis.id);
    setSliderSnapsToMousePosition (false);
    setDoubleClickReturnValue (true, 0.0);
    setWantsKeyboardFocus (true);
}

AxisSlider::~AxisSlider() { setLookAndFeel (nullptr); }

void AxisSlider::sync()
{
    if (pending == getValue() || isMouseButtonDown()) return;
    const juce::ScopedValueSetter<bool> s (setting, true);
    setValue (pending, juce::sendNotificationSync);
}

void AxisSlider::paintSlot (Graphics& g, Rectangle<float> b)
{
    const float tx = b.getX() + 18.0f, top = b.getY() + float (inset), bot = b.getBottom() - float (inset);
    const Rectangle<float> slot (tx - 2, top - 8, 20, bot - top + 16);
    g.setColour (Colour (0xff141416));
    g.fillRoundedRectangle (slot, 10);
    g.setColour (juce::Colours::white.withAlpha (0.18f));
    g.drawRoundedRectangle (slot.translated (-0.5f, 0.5f), 10, 1);
}

void AxisSlider::paint (Graphics& g)
{
    // The orange run from Land to where it is, and the ribbed cap; the slot is the panel's (D-156).
    const float tx = 18.0f, top = float (inset), bot = float (getHeight() - inset);
    auto at = [&] (double v) { return top + (bot - top) * float (1.0 - (v + 100.0) / 200.0); };
    const float cw = 52, ch = 34;
    const float k = juce::jmax (1.0f, g.getInternalContext().getPhysicalPixelScaleFactor());
    if (capScale != k)
    {
        for (int hot = 0; hot < 2; ++hot)
        {
            caps[hot] = juce::Image (juce::Image::ARGB, juce::roundToInt (cw * k), juce::roundToInt ((ch + 4) * k), true);
            Graphics c (caps[hot]);
            c.addTransform (juce::AffineTransform::scale (k));
            const float y = ch / 2;
            c.setColour (juce::Colours::black.withAlpha (0.4f));
            c.fillRoundedRectangle (0, 4, cw, ch, 7);
            juce::ColourGradient cg (hot ? Colour (0xff8a8a96) : Colour (0xff74747e), 0, 0, C::dial1, 0, ch, false);
            cg.addColour (0.5, C::dial0);
            c.setGradientFill (cg);
            c.fillRoundedRectangle (0, 0, cw, ch, 7);
            for (int i = -2; i <= 2; ++i)
            {
                c.setColour (juce::Colours::black.withAlpha (0.45f)); c.fillRect (8.0f, y + float (i) * 5 - 1, cw - 16, 2.0f);
                c.setColour (juce::Colours::white.withAlpha (0.18f)); c.fillRect (8.0f, y + float (i) * 5 + 1, cw - 16, 1.0f);
            }
            c.setColour (C::accent);
            c.fillRect (2.0f, y - 1, 5.0f, 2.0f);
            c.fillRect (cw - 7, y - 1, 5.0f, 2.0f);
        }
        capScale = k;
    }
    // Whole pixels, so the copy is a copy (a fraction would blend it).
    const float y = std::round (at (getValue())), y0 = at (0.0);
    g.setColour (C::accent);
    g.fillRect (tx + 6, std::min (y, y0), 4.0f, std::abs (y - y0));
    const auto& cap = caps[isMouseOverOrDragging() ? 1 : 0];
    if (k == 1.0f) g.drawImageAt (cap, 0, juce::roundToInt (y - ch / 2));
    else g.drawImageTransformed (cap, juce::AffineTransform::scale (1.0f / k).translated (0.0f, y - ch / 2));
}

//==============================================================================
PanelButton::PanelButton (const P::Info& info, Face f) : juce::Button (info.name), face (std::move (f))
{
    setTitle (info.name);
    setDescription (info.description);
    setHelpText (info.description);
}

void PanelButton::paintButton (Graphics& g, bool over, bool down)
{
    if (face) face (g, getLocalBounds().toFloat(), over, down, getToggleState());
}

//==============================================================================
CorrelationLcd::CorrelationLcd (ParalluxProcessor& p) : proc (p)
{
    setTitle (P::correlation.name);
    setDescription (P::correlation.description);
    setHelpText (P::correlation.description);
    setWantsKeyboardFocus (true);
    proc.startMetering();
}

bool CorrelationLcd::keyPressed (const juce::KeyPress& k)
{
    if (k.getKeyCode() != juce::KeyPress::spaceKey && k.getKeyCode() != juce::KeyPress::returnKey) return false;
    hold (! held);
    return true;
}

// Never left holding: a closed window must not leave the track in mono.
CorrelationLcd::~CorrelationLcd() { proc.holdMono (false); proc.stopMetering(); }

void CorrelationLcd::hold (bool on)
{
    if (on == held) return;
    held = on;
    proc.holdMono (on);
    repaint();
}

void CorrelationLcd::mouseDown (const juce::MouseEvent&) { hold (true); }
void CorrelationLcd::mouseUp (const juce::MouseEvent&) { hold (false); }

void CorrelationLcd::refresh()
{
    // Between blocks there is nothing new; stopped, it rests at +1, where silence is.
    const auto s = proc.signal();
    if (s.blocks != lastBlocks) { lastBlocks = s.blocks; still = 0; isPlaying = true; }
    else if (++still > 15) isPlaying = false;
    const float next = isPlaying ? juce::jlimit (-1.0f, 1.0f, proc.metered().correlation) : 1.0f;
    ++ticks;
    // A pixel is 0.012 of it: less than that is not drawn again. In step with the lamp and the grille, fifteen a second.
    corr = next;
    if (ticks % 2 != 0) return;
    auto word = [] (float c) { return c < 0.0f ? 0 : c < 0.3f ? 1 : 2; };
    const bool same = word (corr) == word (drawn);
    if (! same || std::abs (corr - drawn) > 0.01f || (corr < 0.0f && blinkOff() != blinked))
    {
        drawn = corr;
        blinked = blinkOff();
        // The glass alone, while the word under it stays the same.
        if (same) repaint (0, 12, getWidth(), 26); else repaint();
    }
}

void CorrelationLcd::paint (Graphics& g)
{
    // Held, the glass turns amber and the needle stands at +1: what is heard is mono.
    const float cw = float (getWidth());
    const bool hot = isMouseOver() || held;
    if (g.clipRegionIntersects ({ 0, 0, getWidth(), 12 }))
    {
        text (g, "CORRELATION", 0, 4, 10, hot ? C::ink : C::inkSoft, juce::Justification::centredLeft, 700, 1);
        text (g, held ? "MONO" : "HOLD: MONO", cw, 4, 9, held ? C::accent : C::inkSoft, juce::Justification::centredRight, 700, 1);
    }
    g.setColour (held ? Colour (0xff2a1a0c) : C::glass);
    g.fillRoundedRectangle (0, 12, cw, 26, 5);
    if (hot) { g.setColour (held ? C::accent : juce::Colours::white.withAlpha (0.4f)); g.drawRoundedRectangle (1, 13, cw - 2, 24, 5, 2); }
    g.setColour (held ? Colour (0xffc89a50) : C::lcd);
    g.fillRoundedRectangle (3, 15, cw - 6, 20, 3);
    auto zx = [&] (float c) { return 6 + (c + 1) / 2 * (cw - 12); };
    if (! held)
    {
        g.setColour (Colour (0x99c8302a)); g.fillRect (4.0f, 30.0f, zx (0) - 4, 4.0f);
        g.setColour (Colour (0x73c88214)); g.fillRect (zx (0), 30.0f, zx (0.3f) - zx (0), 4.0f);
    }
    for (int i = 0; i <= 10; ++i) { g.setColour (Colour (0x591e2814)); g.fillRect (6 + float (i) * (cw - 12) / 10, 17.0f, 1.0f, i == 5 ? 16.0f : 4.0f); }
    // Below 0 the needle blinks: a warning, not an alarm.
    const float c = held ? 1.0f : corr;
    const bool bad = c < 0.0f;
    if (! bad || reducedMotion() || ! blinkOff()) { g.setColour (C::lcdInk); g.fillRect (zx (c) - 3, 16.0f, 6.0f, 18.0f); }
    if (! g.clipRegionIntersects ({ 0, 39, getWidth(), getHeight() })) return;
    text (g, "-1", 2, 46, 9, C::inkSoft, juce::Justification::centredLeft, 700);
    text (g, "+1", cw - 2, 46, 9, C::inkSoft, juce::Justification::centredRight, 700);
    if (bad) { g.setColour (C::cancelTag); g.fillRoundedRectangle (cw / 2 - 32, 39, 64, 14, 7); }
    text (g, held ? "MONO" : bad ? "CANCELS" : c < 0.3f ? "THIN IN MONO" : "SAFE", cw / 2, 46, 9,
          held ? C::accent : bad ? juce::Colours::white : c < 0.3f ? C::warn : C::inkSoft, juce::Justification::centred, 700, 1);
}

std::unique_ptr<juce::AccessibilityHandler> CorrelationLcd::createAccessibilityHandler()
{
    struct Value final : juce::AccessibilityTextValueInterface
    {
        explicit Value (CorrelationLcd& l) : lcd (l) {}
        bool isReadOnly() const override { return true; }
        String getCurrentValueAsString() const override
        {
            const float c = lcd.shown();
            return (lcd.held ? "Mono on. " : String()) + String (c, 2) + (c < 0.0f ? ", cancels in mono" : c < 0.3f ? ", thin in mono" : ", safe");
        }
        void setValueAsString (const String&) override {}
        CorrelationLcd& lcd;
    };
    // There is no holding with a screen reader, so its press turns the mono check on and off.
    return std::make_unique<juce::AccessibilityHandler> (*this, juce::AccessibilityRole::button,
                                                         juce::AccessibilityActions().addAction (juce::AccessibilityActionType::press, [this] { hold (! held); }),
                                                         juce::AccessibilityHandler::Interfaces { std::make_unique<Value> (*this) });
}

//==============================================================================
GuardLight::GuardLight (ParalluxProcessor& p) : proc (p)
{
    setTitle (P::guardLight.name);
    setDescription (P::guardLight.description);
    setHelpText (P::guardLight.description);
}

juce::String GuardLight::setting() const
{
    return mode == 2 ? "HARD" : mode == 1 ? "SOFT" : "OFF";
}

void GuardLight::refresh()
{
    // What the guard leaves of the side, from the last block; 0.995 is where it counts as holding.
    const float side = proc.signal().guardSide;
    const int now = side < 0.995f ? juce::jlimit (1, 100, juce::roundToInt ((1.0f - side) * 100.0f)) : 0;
    const int m = juce::roundToInt (proc.state().getRawParameterValue (P::corrGuard.id)->load());
    ++ticks;
    // Holding, its lamp breathes every other frame (the grille has the ones between), and its figure changes ten times a second: words are the dear part (D-123).
    if ((now > 0) != (pulled > 0) || m != mode || (now != written && ticks % 3 == 0)) { written = now; repaint(); }
    else if (now > 0 && ticks % 2 == 0 && ! reducedMotion()) repaint (0, 0, 30, getHeight());
    pulled = now; mode = m;
}

void GuardLight::paint (Graphics& g)
{
    // The lamp, and a glow that breathes while it holds.
    const float cx = 16, cy = 18;
    const bool on = pulled > 0;
    if (on)
    {
        const float pulse = reducedMotion() ? 1.0f : 0.75f + 0.25f * std::sin (float (ticks) / 3.0f);
        g.setColour (C::warn.withAlpha (0.3f * pulse));
        g.fillEllipse (cx - 14, cy - 14, 28, 28);
    }
    g.setColour (on ? C::warn : mode > 0 ? Colour (0xff4a3a14) : Colour (0xff2a2620));
    g.fillEllipse (cx - 6, cy - 6, 12, 12);
    g.setColour (juce::Colours::white.withAlpha (0.5f));
    g.fillEllipse (cx - 4, cy - 4, 4, 4);
    if (! g.clipRegionIntersects ({ 30, 0, getWidth(), getHeight() })) return;
    text (g, "GUARD", cx + 14, cy, 11, isMouseOver() ? C::ink : C::inkSoft, juce::Justification::centredLeft, 700);
    text (g, on ? "HOLDING " + String (pulled) + "%" : setting(), float (getWidth()), cy, 9, on ? C::warn : C::inkSoft, juce::Justification::centredRight, 700, 1);
}

std::unique_ptr<juce::AccessibilityHandler> GuardLight::createAccessibilityHandler()
{
    struct Value final : juce::AccessibilityTextValueInterface
    {
        explicit Value (GuardLight& l) : light (l) {}
        bool isReadOnly() const override { return true; }
        String getCurrentValueAsString() const override
        {
            if (light.holding() > 0) return "Holding the width back " + String (light.holding()) + "%";
            return light.setting() == "OFF" ? "Off" : light.setting().toLowerCase().replaceSection (0, 1, light.setting().substring (0, 1)) + ", not holding";
        }
        void setValueAsString (const String&) override {}
        GuardLight& light;
    };
    return std::make_unique<juce::AccessibilityHandler> (*this, juce::AccessibilityRole::image, juce::AccessibilityActions {},
                                                         juce::AccessibilityHandler::Interfaces { std::make_unique<Value> (*this) });
}

//==============================================================================
Grille::Grille (ParalluxProcessor& p) : proc (p)
{
    setTitle (P::grille.name);
    setDescription (P::grille.description);
    setHelpText (P::grille.description);
    setInterceptsMouseClicks (true, false);
}

void Grille::refresh()
{
    // -48 dB is the first slot, 0 dB all six; it falls back slower than it rises.
    const float db = juce::Decibels::gainToDecibels (proc.signal().level, -100.0f);
    const float to = juce::jlimit (0.0f, 1.0f, (db + 48.0f) / 48.0f);
    const float next = to > level ? to : level + (to - level) * 0.25f;
    // Followed every frame, drawn every other: each area drawn in a frame costs more than its size (D-123).
    if (std::abs (next - level) > 0.01f) { level = next; stale = true; }
    if (++ticks % 2 == 1 && stale) { stale = false; repaint(); }
}

void Grille::paint (Graphics& g)
{
    const float h = float (getHeight());
    for (int i = 0; i < 6; ++i)
    {
        const float sx = 16.0f + float (i) * 22.0f;
        const bool lit = float (i) / 6.0f < level - 1e-3f;
        juce::Graphics::ScopedSaveState s (g);
        g.addTransform (juce::AffineTransform::rotation (-0.42f).translated (sx, h / 2));
        const Rectangle<float> slot (-5, -h / 2 + 8, 10, h - 16);
        g.setColour (C::slot); g.fillRoundedRectangle (slot, 5);
        if (lit) { g.setColour (i >= 5 ? Colour (0xe6ff5a3c) : Colour (0xffffaa46).withAlpha (0.45f + 0.4f * level)); g.fillRoundedRectangle (-3, -h / 2 + 10, 6, h - 20, 3); }
        g.setColour (juce::Colours::white.withAlpha (0.15f)); g.drawRoundedRectangle (slot, 5, 1);
    }
}

std::unique_ptr<juce::AccessibilityHandler> Grille::createAccessibilityHandler()
{
    struct Value final : juce::AccessibilityTextValueInterface
    {
        explicit Value (Grille& gr) : grille (gr) {}
        bool isReadOnly() const override { return true; }
        String getCurrentValueAsString() const override { return String (juce::roundToInt (grille.shown() * 6.0f)) + " of 6 lit"; }
        void setValueAsString (const String&) override {}
        Grille& grille;
    };
    return std::make_unique<juce::AccessibilityHandler> (*this, juce::AccessibilityRole::image, juce::AccessibilityActions {},
                                                         juce::AccessibilityHandler::Interfaces { std::make_unique<Value> (*this) });
}

//==============================================================================
namespace {
PanelButton::Face arrow (char dir)
{
    return [dir] (Graphics& g, Rectangle<float> r, bool over, bool down, bool)
    {
        if (down) { g.setColour (juce::Colours::black.withAlpha (0.35f)); g.fillRect (r); }
        g.setColour (juce::Colours::white.withAlpha (over ? 0.8f : 0.5f));
        const float cx = r.getCentreX(), cy = r.getCentreY();
        // The point sits 8 px in from the arm's end, as on the wireframe.
        if (dir == 'u') triangle (g, cx, r.getY() + 8, cx - 7, r.getY() + 18, cx + 7, r.getY() + 18);
        if (dir == 'd') triangle (g, cx, r.getBottom() - 8, cx - 7, r.getBottom() - 18, cx + 7, r.getBottom() - 18);
        if (dir == 'l') triangle (g, r.getX() + 8, cy, r.getX() + 18, cy - 7, r.getX() + 18, cy + 7);
        if (dir == 'r') triangle (g, r.getRight() - 8, cy, r.getRight() - 18, cy - 7, r.getRight() - 18, cy + 7);
    };
}

PanelButton::Face round()
{
    return [] (Graphics& g, Rectangle<float> r, bool over, bool down, bool)
    {
        const float cx = r.getCentreX(), cy = r.getCentreY(), rad = r.getWidth() / 2 - 4, dy = down ? 2.0f : 0.0f;
        g.setColour (juce::Colours::black.withAlpha (0.18f)); g.fillEllipse (cx - rad - 5, cy - rad - 5, 2 * rad + 10, 2 * rad + 10);
        if (! down) { g.setColour (juce::Colours::black.withAlpha (0.35f)); g.fillEllipse (cx - rad, cy - rad + 4, 2 * rad, 2 * rad); }
        juce::ColourGradient bg (over ? juce::Colours::white : juce::Colours::white.withAlpha (0.85f), cx - rad * 0.35f, cy - rad * 0.4f + dy,
                                 C::button1, cx - rad * 0.35f + rad * 1.2f, cy - rad * 0.4f + dy, true);
        bg.addColour (0.18, C::button0);
        g.setGradientFill (bg);
        g.fillEllipse (cx - rad, cy - rad + dy, 2 * rad, 2 * rad);
    };
}
} // namespace

//==============================================================================
SlotBall::SlotBall (ParalluxProcessor& p, const P::Info& info, int k) : juce::Button (info.name), proc (p), slot (k)
{
    setTitle (info.name);
    setDescription (info.description);
    setHelpText (info.description);
    setTooltip (info.description);
    setWantsKeyboardFocus (true);
}

void SlotBall::save()
{
    stopTimer();
    proc.storeSlot (slot);
    savedAt = juce::Time::getMillisecondCounterHiRes();
    repaint();
    if (onChange) onChange();
}

void SlotBall::recall()
{
    if (proc.recallSlot (slot) && onChange) onChange();
    repaint();
}

void SlotBall::mouseUp (const juce::MouseEvent& e)
{
    clicks = e.getNumberOfClicks();
    juce::Button::mouseUp (e);
    clicks = 0;
}

void SlotBall::clicked()
{
    if (clicks >= 2) { save(); return; }
    // A first click waits to see whether a second comes; from the keyboard or a screen reader,
    // there is no second.
    if (clicks == 1) startTimer (juce::MouseEvent::getDoubleClickTimeout() + 20);
    else recall();
}

void SlotBall::timerCallback()
{
    stopTimer();
    recall();
}

bool SlotBall::keyPressed (const juce::KeyPress& key)
{
    if (key.getKeyCode() == juce::KeyPress::returnKey && key.getModifiers().isShiftDown()) { save(); return true; }
    return juce::Button::keyPressed (key);
}

std::unique_ptr<juce::AccessibilityHandler> SlotBall::createAccessibilityHandler()
{
    return std::make_unique<juce::AccessibilityHandler> (*this, juce::AccessibilityRole::button,
                                                         juce::AccessibilityActions().addAction (juce::AccessibilityActionType::press, [this] { recall(); })
                                                                                    .addAction (juce::AccessibilityActionType::showMenu, [this] { save(); }));
}

void SlotBall::paintButton (Graphics& g, bool over, bool down)
{
    // A small Land/Rand button: lit round its edge when it is the one last saved or brought back,
    // grey while it holds nothing, a white ring for a moment when it has just been saved into.
    const auto r = getLocalBounds().toFloat();
    const bool filled = proc.slotFilled (slot), on = filled && proc.slot() == slot;
    const float cx = r.getCentreX(), cy = r.getCentreY(), rad = r.getWidth() / 2 - 4;
    if (on) { g.setColour (C::accent.withAlpha (0.35f)); g.fillEllipse (cx - rad - 4, cy - rad - 4, 2 * rad + 8, 2 * rad + 8); }
    round() (g, r, over, down, false);
    if (! filled)
    {
        g.setColour (Colour (0xff2a2a30).withAlpha (0.72f));
        g.fillEllipse (cx - rad, cy - rad + (down ? 2.0f : 0.0f), 2 * rad, 2 * rad);
    }
    if (juce::Time::getMillisecondCounterHiRes() - savedAt < 600.0)
    {
        g.setColour (juce::Colours::white);
        g.drawEllipse (cx - rad - 2, cy - rad - 2, 2 * rad + 4, 2 * rad + 4, 2.0f);
    }
}

Console::Console (ParalluxProcessor& p)
    : proc (p),
      shimtex (p, P::shine, juce::String (juce::CharPointer_UTF8 ("SHIMMER \xc2\xb7 TEXTURE")), true), grains (p, P::grainMix, "GRAINS", true), air (p, P::bright, "BRIGHTNESS", true),
      in (p, P::inTrim, "IN", false), mix (p, P::mix, "DRY/WET", false), out (p, P::outTrim, "OUT", false), axis (p),
      wider (P::wider, arrow ('r')), narrower (P::narrower, arrow ('l')), farther (P::farther, arrow ('u')), nearer (P::nearer, arrow ('d')),
      land (P::land, round()), rand (P::rand, round()),
      advanced (P::advanced, [] (Graphics& g, Rectangle<float> r, bool over, bool down, bool open)
      {
          pill (g, r, over, down);
          const float y = r.getY() + (down ? 2.0f : 0.0f), h = r.getHeight();
          // Three little sliders, the sign for "more controls", then the word, centred together.
          if (open) { g.setColour (C::accent); g.drawRoundedRectangle (r.reduced (1.5f).translated (0, down ? 2.0f : 0.0f), (h - 3) / 2, 2.0f); }
          const float x0 = r.getCentreX() - 64;
          for (int i = 0; i < 3; ++i)
          {
              const float lx = x0 + float (i) * 10;
              g.setColour (juce::Colours::white.withAlpha (0.35f)); g.fillRect (lx, y + 12, 2.0f, h - 24);
              g.setColour (open ? C::accent : Colour (0xffe8e6e0)); g.fillRect (lx - 4, y + 13 + float (std::array<int, 3> { 10, 3, 15 }[size_t (i)]), 10.0f, 5.0f);
          }
          text (g, "ADVANCED", x0 + 36, y + h / 2 + 1, 16, open ? C::accent : Colour (0xffe8e6e0), juce::Justification::centredLeft, 700, 1.5f);
      }),
      below (P::belowMode, [] (Graphics& g, Rectangle<float> r, bool over, bool, bool water)
      {
          g.setColour (Colour (0xff141416));
          g.fillRoundedRectangle (r.reduced (0, 6), (r.getHeight() - 12) / 2);
          const float half = r.getWidth() / 2, kx = water ? r.getX() + half - 3 : r.getX() + 3;
          g.setColour (juce::Colours::black.withAlpha (0.35f));
          g.fillRoundedRectangle (kx, r.getY() + 4, half, r.getHeight() - 4, 8);
          g.setGradientFill (juce::ColourGradient (over ? Colour (0xff9a9aa6) : Colour (0xff82828e), 0, r.getY(), C::dial1, 0, r.getBottom(), false));
          g.fillRoundedRectangle (kx, r.getY() + 2, half, r.getHeight() - 4, 8);
          for (int i = -2; i <= 2; ++i) { g.setColour (juce::Colours::black.withAlpha (0.35f)); g.fillRect (kx + half / 2 + float (i) * 5 - 1, r.getY() + 9, 2.0f, r.getHeight() - 18); }
      }),
      keep (P::keepLevel, [] (Graphics& g, Rectangle<float> r, bool over, bool, bool on)
      {
          const float lx = r.getX() + 10, ly = r.getCentreY() + 6;
          if (on) { g.setColour (Colour (0x40ffb040)); g.fillEllipse (lx - 10, ly - 10, 20, 20); }
          g.setColour (on ? Colour (0xffffb040) : Colour (0xff3a2e22));
          g.fillEllipse (lx - 5, ly - 5, 10, 10);
          text (g, "KEEP LEVEL", lx + 16, ly, 11, over ? C::ink : C::inkSoft, juce::Justification::centredLeft, 700);
          text (g, on ? "ON" : "OFF", r.getRight() - 4, ly, 11, on ? C::ink : C::inkSoft, juce::Justification::centredRight, 700);
      }),
      prev (P::presetPrev, [] (Graphics& g, Rectangle<float> r, bool over, bool, bool)
      {
          g.setColour (over ? Colour (0xff2e2e34) : Colour (0xff18181c)); g.fillRoundedRectangle (r, 5);
          g.setColour (C::paper); triangle (g, r.getCentreX() - 5, r.getCentreY(), r.getCentreX() + 4, r.getCentreY() - 6, r.getCentreX() + 4, r.getCentreY() + 6);
      }),
      next (P::presetNext, [] (Graphics& g, Rectangle<float> r, bool over, bool, bool)
      {
          g.setColour (over ? Colour (0xff2e2e34) : Colour (0xff18181c)); g.fillRoundedRectangle (r, 5);
          g.setColour (C::paper); triangle (g, r.getCentreX() + 5, r.getCentreY(), r.getCentreX() - 4, r.getCentreY() - 6, r.getCentreX() - 4, r.getCentreY() + 6);
      }),
      presets (P::presetMenu, [this] (Graphics& g, Rectangle<float> r, bool over, bool, bool)
      {
          const int n = proc.getCurrentProgram();
          const float cy = r.getCentreY();
          const auto name = proc.shownPresetName();
          const bool mine = name != proc.getProgramName (n);
          text (g, "PRESET", r.getX() + 8, cy, 10, px::ui::colour::tag, juce::Justification::centredLeft, 700, 2);
          text (g, name, r.getCentreX(), cy, 15, juce::Colours::white, juce::Justification::centred, 700, 0.6f);
          g.setColour (over ? C::gold : C::mist);
          triangle (g, r.getRight() - 16, cy - 3, r.getRight() - 4, cy - 3, r.getRight() - 10, cy + 4);
          text (g, mine ? String ("YOURS") : String (n + 1) + " / " + String (proc.getNumPrograms()), r.getRight() - 26, cy, 10, px::ui::colour::tag, juce::Justification::centredRight, 700, 0.5f);
      }),
      tipsButton (P::tips, [this] (Graphics& g, Rectangle<float> r, bool over, bool, bool)
      {
          const bool open = proc.tipsShown();
          g.setColour (over ? Colour (0xff2e2e34) : Colour (0xff18181c));
          g.fillRoundedRectangle (r, r.getHeight() / 2);
          g.setColour (C::paper.withAlpha (0.5f));
          g.drawRoundedRectangle (r.reduced (0.5f), r.getHeight() / 2, 1);
          text (g, open ? "HIDE" : "SHOW", r.getCentreX() - 6, r.getCentreY() + 1, 10, px::ui::colour::bright, juce::Justification::centred, 700, 1.5f);
          g.setColour (px::ui::colour::bright);
          const float ax = r.getRight() - 13, ay = r.getCentreY();
          if (open) triangle (g, ax - 4, ay - 2, ax + 4, ay - 2, ax, ay + 3);
          else triangle (g, ax - 4, ay + 2, ax + 4, ay + 2, ax, ay - 3);
      }),
      update (P::getUpdate, [] (Graphics& g, Rectangle<float> r, bool over, bool, bool)
      {
          g.setColour (over ? C::gold : C::accent);
          g.fillRoundedRectangle (r, r.getHeight() / 2);
          text (g, UpdateCheck::available().toUpperCase() + " IS OUT", r.getCentreX(), r.getCentreY() + 1, 12, juce::Colours::black, juce::Justification::centred, 700, 0.5f);
      }),
      slotA (p, P::slotA, 0), slotB (p, P::slotB, 1),
      world (p), corr (p), guardLight (p), grille (p)
{
    setOpaque (true);
    setTitle ("Parallux");
    setFocusContainerType (juce::Component::FocusContainerType::keyboardFocusContainer);

    // In the order the keyboard and a screen reader go through them: down the left, the screen's
    // bar, the right column, the bottom row.
    for (juce::Component* c : std::initializer_list<juce::Component*> { &guardLight, &corr, &axis, &farther, &narrower, &wider, &nearer, &prev, &presets, &next, &world, &tipsButton,
                                                                        &shimtex, &grains, &air, &below, &keep, &land, &rand, &advanced, &slotA, &slotB, &in, &mix, &out, &grille })
        addAndMakeVisible (c);
    addChildComponent (update);

    for (auto* b : { &wider, &narrower, &farther, &nearer })
        b->setRepeatSpeed (350, 70);
    // Each press also puts Width and Depth in the box for a moment (wireframe 1).
    auto pad = [this] (char dir, std::function<void()> act)
    {
        return [this, dir, act] { act(); dpadDir = dir; dpadAt = juce::Time::getMillisecondCounterHiRes(); repaint (kBoxArea); };
    };
    wider.onClick    = pad ('r', [this] { step (P::macroWidth, 10.0f); });
    narrower.onClick = pad ('l', [this] { step (P::macroWidth, -10.0f); });
    // Up and down push every band's Distance, as John asked (D-106), 10% a press.
    farther.onClick  = pad ('u', [this] { stepDistance (10.0f); });
    nearer.onClick   = pad ('d', [this] { stepDistance (-10.0f); });
    tipsButton.onClick = [this] { fold (proc.tipsShown()); };
    land.onClick     = [this]
    {
        proc.land();
        proc.updateHostDisplay (juce::AudioProcessor::ChangeDetails().withProgramChanged (true));
        repaint();
    };
    rand.onClick     = [this] { proc.randomise (random); repaint(); };
    advanced.onClick = [this] { openDrawer (! drawerOpen()); };
    for (auto* s : { &slotA, &slotB }) s->onChange = [this] { repaint(); };
    prev.onClick     = [this] { choosePreset ((proc.getCurrentProgram() + proc.getNumPrograms() - 1) % proc.getNumPrograms()); };
    next.onClick     = [this] { choosePreset ((proc.getCurrentProgram() + 1) % proc.getNumPrograms()); };
    presets.onClick  = [this] { showPresets(); };
    update.onClick   = [] { juce::URL (UpdateCheck::page).launchInDefaultBrowser(); };
    below.setComponentID (P::belowMode.id);
    keep.setComponentID (P::keepLevel.id);
    for (auto* b : { &below, &keep }) b->setClickingTogglesState (true);
    belowAttachment = std::make_unique<juce::ButtonParameterAttachment> (*p.state().getParameter (P::belowMode.id), below);
    keepAttachment  = std::make_unique<juce::ButtonParameterAttachment> (*p.state().getParameter (P::keepLevel.id), keep);
    belowAttachment->sendInitialUpdate();
    keepAttachment->sendInitialUpdate();

    // The drawer, over the screen while it is open (step 4).
    drawer = std::make_unique<Drawer> (p);
    drawer->onClose = [this] { openDrawer (false); };
    addChildComponent (*drawer);

    int size = 0;
    if (auto* svg = resource ("parallux-wordmark.svg", size))
        wordmark = juce::Drawable::createFromImageData (svg, size_t (size));

    addMouseListener (this, true);
    setSize (width, height);
    fold (! proc.tipsShown());
    juce::Desktop::getInstance().addFocusChangeListener (this);
    colour::useHighContrast (highContrast());
    if (! welcomeSeen()) showWelcome (true);
    showUpdate();
    updates->lookIfDue();
    startTimerHz (30);
}

void Console::showUpdate()
{
    const auto version = UpdateCheck::available();
    const auto title = version.isNotEmpty() ? "Parallux " + version + " is out" : juce::String (P::getUpdate.name);
    if (update.getTitle() != title) { update.setTitle (title); update.repaint(); }
    if (update.isVisible() == version.isNotEmpty()) return;
    update.setVisible (version.isNotEmpty());
    if (version.isNotEmpty() && isShowing())
        juce::AccessibilityHandler::postAnnouncement (update.getTitle(), juce::AccessibilityHandler::AnnouncementPriority::medium);
}

Console::~Console()
{
    juce::Desktop::getInstance().removeFocusChangeListener (this);
    removeMouseListener (this);
}

void Console::keyboardUsed()
{
    keyboardShown = true;
    showFocus (juce::Component::getCurrentlyFocusedComponent());
}

bool Console::escape()
{
    if (welcome != nullptr) { setWelcomeSeen (true); showWelcome (false); return true; }
    if (feedbackOpen()) { showFeedback (false); return true; }
    if (drawerOpen()) { openDrawer (false); advanced.grabKeyboardFocus(); return true; }
    return false;
}

void Console::showFocus (juce::Component* c)
{
    // Drawn over everything, the drawer and the welcome too (paintOverChildren).
    bool seen = c != nullptr && c != this && isParentOf (c);
    for (auto* k = c; seen && k != this; k = k->getParentComponent()) seen = k->isVisible();
    const auto r = seen ? getLocalArea (c, c->getLocalBounds()).expanded (4) : juce::Rectangle<int>();
    if (r == ringArea) return;
    repaint (ringArea.expanded (2));
    ringArea = r;
    repaint (r.expanded (2));
}

juce::Rectangle<int> Console::focusRing() const { return ringArea; }

void Console::paintOverChildren (Graphics& g)
{
    if (ringArea.isEmpty()) return;
    g.setColour (C::accent);
    g.drawRoundedRectangle (ringArea.toFloat().reduced (1.5f), 6.0f, 3.0f);
}

void Console::globalFocusChanged (juce::Component* c)
{
    showFocus (keyboardShown ? c : nullptr);
    // From the keyboard, the box says what has it, as it does for what the mouse is over.
    if (! keyboardShown || c == nullptr || ! isParentOf (c)) return;
    auto* k = c;
    while (k->getParentComponent() != this) k = k->getParentComponent();
    if (k->getDescription().isNotEmpty() && k != pointedAt) { pointedAt = k; repaint (kBoxArea); }
}

void Console::mouseDown (const juce::MouseEvent&)
{
    keyboardShown = false;
    showFocus (nullptr);
}

Welcome::Welcome()
{
    setTitle (P::welcome.name);
    setDescription (words().joinIntoString (" "));
    close.setButtonText ("GOT IT");
    close.setTitle (P::welcomeClose.name);
    close.setDescription (P::welcomeClose.description);
    close.setColour (juce::TextButton::buttonColourId, C::accent);
    close.setColour (juce::TextButton::textColourOffId, juce::Colours::black);
    close.onClick = [this] { if (onClose) onClose(); };
    addAndMakeVisible (close);
    setWantsKeyboardFocus (false);
}

juce::StringArray Welcome::words()
{
    return { "Welcome to Parallux",
             "The Axis is the control that matters: it takes the sound from Land, where it is untouched, up into the air or down under the ground.",
             "Up, through Sky, Space and Heaven, it grows wider, farther and brighter; down, it goes Underground or Underwater, as the switch says, muffled and narrow.",
             "The D-pad (width and distance), Shimmer/Texture, Grains and Brightness shape it on the way, and ADVANCED opens every control underneath.",
             "Width sounds different on every system: check on headphones and on speakers, and hold the correlation meter to hear it in mono." };
}

std::unique_ptr<juce::AccessibilityHandler> Welcome::createAccessibilityHandler()
{
    return std::make_unique<juce::AccessibilityHandler> (*this, juce::AccessibilityRole::dialogWindow);
}

void Welcome::resized()
{
    close.setBounds (getWidth() / 2 - 70, getHeight() - 74, 140, 40);
}

void Welcome::paint (Graphics& g)
{
    g.fillAll (Colour (0xff0b0b0e));
    const auto card = getLocalBounds().toFloat().reduced (28, 22);
    g.setColour (juce::Colours::black);
    g.fillRoundedRectangle (card, 10);
    g.setColour (C::paper);
    g.drawRoundedRectangle (card, 10, 3);
    g.setColour (C::paper.withAlpha (0.3f));
    g.drawRoundedRectangle (card.reduced (5), 7, 1);
    const auto w = words();
    text (g, w[0], card.getCentreX(), card.getY() + 44, 24, C::gold, juce::Justification::centred, 700, 0.5f);
    float y = card.getY() + 80;
    for (int i = 1; i < w.size(); ++i)
    {
        juce::AttributedString line;
        line.append (w[i], plex (15, i == w.size() - 1 ? 500 : 600, 0.2f), i == w.size() - 1 ? px::ui::colour::boxSoft : juce::Colours::white);
        line.setJustification (juce::Justification::centredLeft);
        line.setLineSpacing (3.0f);
        juce::TextLayout layout;
        layout.createLayout (line, card.getWidth() - 80);
        layout.draw (g, { card.getX() + 40, y + (i == w.size() - 1 ? 10.0f : 0.0f), card.getWidth() - 80, layout.getHeight() });
        y += layout.getHeight() + 18 + (i == w.size() - 1 ? 10.0f : 0.0f);
    }
}

void Console::showWelcome (bool on)
{
    if (on == (welcome != nullptr)) return;
    if (on)
    {
        openDrawer (false);
        showFeedback (false);
        welcome = std::make_unique<Welcome>();
        welcome->onClose = [this]
        {
            setWelcomeSeen (true);
            showWelcome (false);     // JUCE's button checks it is still there after its click
        };
        welcome->setBounds (kScreen);
        addAndMakeVisible (*welcome);
        welcome->toFront (false);
        }
    else welcome.reset();
    world.setVisible (! on && ! feedbackOpen() && ! drawerOpen());
    pointedAt = nullptr;
    repaint();
}

bool Console::feedbackOpen() const noexcept { return feedback != nullptr && feedback->isVisible(); }

void Console::showFeedback (bool on)
{
    if (on == feedbackOpen()) return;
    if (on)
    {
        openDrawer (false);
        showWelcome (false);
        if (feedback == nullptr)
        {
            feedback = std::make_unique<::Feedback> (proc);
            feedback->onClose = [this]
            {
                // Closed after its button's click has finished with it.
                juce::Component::SafePointer<Console> self (this);
                juce::MessageManager::callAsync ([self] { if (self != nullptr) self->showFeedback (false); });
            };
            feedback->setBounds (kScreen);
            addChildComponent (*feedback);
        }
        feedback->reopened();
        feedback->setVisible (true);
        feedback->toFront (true);
    }
    else feedback->setVisible (false);
    world.setVisible (! on && welcome == nullptr && ! drawerOpen());
    pointedAt = nullptr;
    repaint();
}

void Console::resized()
{
    shimtex.setBounds (kShimtex); grains.setBounds (kGrains); air.setBounds (kAir);
    in.setBounds (kIn); mix.setBounds (kMix); out.setBounds (kOut);
    axis.setBounds (kAxis.getX() + 96, kAxis.getY(), 52, kAxis.getHeight());
    const int cx = kDpad.getCentreX(), cy = kDpad.getCentreY(), arm = int (kArm), len = int (kLen);
    farther.setBounds (cx - arm, cy - len, 2 * arm, len - arm);
    nearer.setBounds (cx - arm, cy + arm, 2 * arm, len - arm);
    narrower.setBounds (cx - len, cy - arm, len - arm, 2 * arm);
    wider.setBounds (cx + arm, cy - arm, len - arm, 2 * arm);
    land.setBounds (kLand); rand.setBounds (kRand);
    advanced.setBounds (kAdv);
    slotA.setBounds (kSlotA); slotB.setBounds (kSlotB);
    below.setBounds (kBelow); keep.setBounds (kKeep);
    prev.setBounds (kPreset.getX() + 4, kPreset.getY() + 4, 28, kPreset.getHeight() - 8);
    next.setBounds (kPreset.getRight() - 32, kPreset.getY() + 4, 28, kPreset.getHeight() - 8);
    presets.setBounds (kPreset.getX() + 36, kPreset.getY(), kPreset.getWidth() - 72, kPreset.getHeight());
    corr.setBounds (kCorr);
    guardLight.setBounds (kGuardLight);
    grille.setBounds (kGrille);
    update.setBounds (kUpdate);
    world.setBounds (kScreen.withHeight (juce::roundToInt (float (world.rows()) * World::scale)));
    tipsButton.setBounds (proc.tipsShown() ? kTipsOpen : kTipsFolded);
    // The drawer keeps its own 672 x 584 and is drawn an eighth bigger, over the bezel.
    if (drawer != nullptr)
    {
        drawer->setBounds (0, 0, 672, 584);
        drawer->setTransform (juce::AffineTransform::scale (kDrawerScale).translated (float (kBezel.getX()), float (kBezel.getY())));
    }
}

// Open, the drawer covers the bezel, and what it covers is not there for the keyboard or a screen
// reader; closed, the world is back.
void Console::openDrawer (bool on)
{
    if (drawer == nullptr || on == drawerOpen()) return;
    if (on) { showWelcome (false); showFeedback (false); }
    for (juce::Component* c : std::initializer_list<juce::Component*> { &prev, &presets, &next, &world, &tipsButton })
        c->setVisible (! on);
    drawer->setVisible (on);
    if (on) drawer->toFront (false);
    advanced.setToggleState (on, juce::dontSendNotification);
    pointedAt = nullptr;
    repaint();
}

bool Console::drawerOpen() const noexcept { return drawer != nullptr && drawer->isVisible(); }

juce::Rectangle<int> Console::box() const { return proc.tipsShown() ? kBox : kBoxFolded; }

// Where the box writes the Axis position ("AXIS +100" at most), right-aligned: all of the box that
// changes while the Axis sweeps inside one zone.
juce::Rectangle<int> Console::whereArea() const
{
    const auto b = box();
    return proc.tipsShown() ? Rectangle<int> (b.getRight() - 96 - 150, b.getY() + 8, 154, 36)
                            : Rectangle<int> (b.getRight() - 86 - 150, b.getY() + 3, 154, b.getHeight() - 6);
}

void Console::fold (bool folded)
{
    proc.showTips (! folded);
    world.setRows (folded ? 120 : World::artHeight);
    resized();
    repaint();
}

void Console::stepDistance (float by)
{
    for (const auto* i : { &P::distLow, &P::dist, &P::distHigh }) step (*i, by);
}

float Console::distance() const { return value (P::dist); }

bool Console::dpadRecent() const { return juce::Time::getMillisecondCounterHiRes() - dpadAt < 1500.0; }

bool Console::readoutShown() const
{
    for (auto* b : { &wider, &narrower, &farther, &nearer })
        if (b->isOver() || b->isDown()) return true;
    return dpadRecent();
}

juce::String Console::where() const
{
    const int a = juce::roundToInt (value (P::axis));
    return "AXIS " + String (a > 0 ? "+" : "") + String (a);
}

float Console::value (const P::Info& i) const
{
    auto* r = proc.state().getParameter (i.id);
    return r != nullptr ? r->convertFrom0to1 (r->getValue()) : 0.0f;
}

void Console::step (const P::Info& i, float by)
{
    if (auto* r = proc.state().getParameter (i.id))
    {
        const auto range = r->getNormalisableRange();
        const float to = juce::jlimit (range.start, range.end, value (i) + by);
        r->beginChangeGesture();
        r->setValueNotifyingHost (r->convertTo0to1 (to));
        r->endChangeGesture();
    }
}

void Console::choosePreset (int index)
{
    proc.setCurrentProgram (index);
    proc.updateHostDisplay (juce::AudioProcessor::ChangeDetails().withProgramChanged (true));
    repaint();
}

void Console::showPresets()
{
    // Yours first: save, then the ones saved. Then the factory ones, grouped by what comes before
    // the colon in the name: "Underground: Buried" is in Underground.
    juce::PopupMenu menu;
    static constexpr int kSave = 100000, kFolder = 100001, kMotion = 100002, kWelcome = 100003, kContrast = 100004, kReadable = 100005, kCrashes = 100006, kVersion = 100007, kFeedback = 100008, kUpdates = 100009, kSize = 100100, kMine = 200000;
    static constexpr int sizes[] { 75, 100, 125, 150, 175, 200 };
    const auto mine = proc.userPresets();
    menu.addItem (kSave, juce::CharPointer_UTF8 ("Save current settings asâ¦"));
    juce::PopupMenu yours;
    for (int i = 0; i < mine.size(); ++i)
        yours.addItem (kMine + i, mine[i].getFileNameWithoutExtension(), true, mine[i].getFileNameWithoutExtension() == proc.shownPresetName());
    if (mine.isEmpty()) menu.addItem (kMine - 1, "My presets (none saved yet)", false);
    else menu.addSubMenu ("My presets", yours);
    menu.addItem (kFolder, "Show my presets folder");
    menu.addSeparator();
    {
        juce::PopupMenu size;
        auto* ed = findParentComponentOfClass<ParalluxEditor>();
        const int nowPct = ed != nullptr ? juce::roundToInt (ed->scale() * 100.0f) : 100;
        for (int pct : sizes) size.addItem (kSize + pct, String (pct) + "%", true, pct == nowPct);
        menu.addSubMenu (P::windowSize.name, size);
    }
    menu.addItem (juce::PopupMenu::Item (P::reduceMotion.name).setID (kMotion).setTicked (reducedMotion()));
    menu.addItem (juce::PopupMenu::Item (P::highContrast.name).setID (kContrast).setTicked (highContrast()));
    menu.addItem (juce::PopupMenu::Item (P::readableText.name).setID (kReadable).setTicked (readableText()));
    menu.addItem (juce::PopupMenu::Item (P::checkUpdates.name).setID (kUpdates).setTicked (checkForUpdates()));
    menu.addItem (kWelcome, P::showWelcome.name);
    menu.addItem (kFeedback, juce::CharPointer_UTF8 ("Send Feedback…"));
    menu.addItem (kCrashes, P::crashReports.name);
    menu.addItem (kVersion, "Parallux " + px::crashlog::label(), false);     // which build, for feedback (D-157)
    menu.addSeparator();
    std::vector<std::pair<String, juce::PopupMenu>> groups;
    const int now = proc.getCurrentProgram();
    for (int i = 0; i < proc.getNumPrograms(); ++i)
    {
        const auto name = proc.getProgramName (i);
        if (! name.contains (":")) { menu.addItem (i + 1, name, true, i == now); continue; }
        const auto group = name.upToFirstOccurrenceOf (":", false, false), rest = name.fromFirstOccurrenceOf (":", false, false).trim();
        auto it = std::find_if (groups.begin(), groups.end(), [&] (auto& gr) { return gr.first == group; });
        if (it == groups.end()) { groups.push_back ({ group, {} }); it = groups.end() - 1; }
        it->second.addItem (i + 1, rest, true, i == now);
    }
    for (auto& [name, sub] : groups) menu.addSubMenu (name, sub);
    juce::Component::SafePointer<Console> self (this);
    menu.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (&presets), [self, mine] (int chosen)
    {
        if (self == nullptr || chosen <= 0) return;
        if (chosen == kSave) { self->askPresetName(); return; }
        if (chosen > kSize && chosen <= kSize + 200)
        {
            if (auto* ed = self->findParentComponentOfClass<ParalluxEditor>()) ed->setScale (float (chosen - kSize) / 100.0f);
            return;
        }
        if (chosen == kWelcome) { self->showWelcome (true); return; }
        if (chosen == kFeedback) { self->showFeedback (true); return; }
        if (chosen == kCrashes)
        {
            auto folder = px::crashlog::folder();
            folder.createDirectory();
            folder.startAsProcess();
            return;
        }
        if (chosen == kReadable)
        {
            setReadableText (! readableText());
            if (auto* top = self->getTopLevelComponent()) top->repaint();
            return;
        }
        if (chosen == kContrast)
        {
            setHighContrast (! highContrast());
            colour::useHighContrast (highContrast());
            if (auto* top = self->getTopLevelComponent()) top->repaint();
            return;
        }
        if (chosen == kUpdates)
        {
            setCheckForUpdates (! checkForUpdates());
            if (checkForUpdates()) self->updates->lookIfDue();
            else self->updates->stop();
            self->showUpdate();
            return;
        }
        if (chosen == kMotion)
        {
            setReducedMotion (! reducedMotion());
            if (auto* top = self->getTopLevelComponent()) top->repaint();
            return;
        }
        if (chosen == kFolder)
        {
            auto folder = ParalluxProcessor::presetFolder();
            folder.createDirectory();
            folder.startAsProcess();
            return;
        }
        if (chosen >= kMine)
        {
            if (chosen - kMine < mine.size() && self->proc.loadPreset (mine[chosen - kMine]))
            {
                self->proc.updateHostDisplay (juce::AudioProcessor::ChangeDetails().withParameterInfoChanged (true));
                self->repaint();
            }
            return;
        }
        self->choosePreset (chosen - 1);
    });
}

void Console::askPresetName()
{
    // A small window with the name in it: Save or Cancel. A name already used asks first.
    auto* w = new juce::AlertWindow ("Save Preset", "Save the settings as they are now as your own preset.", juce::MessageBoxIconType::NoIcon, this);
    const auto now = proc.shownPresetName();
    w->addTextEditor ("name", now == "Init (Land)" ? String ("My preset") : now, "Name");
    if (auto* field = w->getTextEditor ("name"))
    {
        field->setTitle (P::presetName.name);
        field->setDescription (P::presetName.description);
        field->setHelpText (P::presetName.description);
        field->selectAll();
    }
    w->addButton ("Save", 1, juce::KeyPress (juce::KeyPress::returnKey));
    w->addButton ("Cancel", 0, juce::KeyPress (juce::KeyPress::escapeKey));
    juce::Component::SafePointer<Console> self (this);
    w->enterModalState (true, juce::ModalCallbackFunction::create ([self, w] (int result)
    {
        if (self == nullptr || result != 1) return;
        const auto name = w->getTextEditorContents ("name").trim();
        if (name.isEmpty()) return;
        auto save = [self, name]
        {
            if (self == nullptr) return;
            if (self->proc.savePreset (name) == juce::File())
                juce::AlertWindow::showMessageBoxAsync (juce::MessageBoxIconType::WarningIcon, "Not saved",
                                                        "The preset could not be written to " + ParalluxProcessor::presetFolder().getFullPathName() + ".", "OK", self.getComponent());
            self->repaint();
        };
        const auto file = ParalluxProcessor::presetFolder().getChildFile (juce::File::createLegalFileName (name) + ".pxpreset");
        if (! file.existsAsFile()) { save(); return; }
        juce::AlertWindow::showOkCancelBox (juce::MessageBoxIconType::QuestionIcon, "Replace it?",
                                            "You already have a preset called " + name + ". Replace it with what you have now?",
                                            "Replace", "Cancel", self.getComponent(),
                                            juce::ModalCallbackFunction::create ([save] (int ok) { if (ok != 0) save(); }));
    }), true);
}

juce::String Console::zone() const
{
    // Reckoned as the world reckons it, so the box and the picture never disagree.
    return World::zoneName (value (P::axis), value (P::belowMode) > 0.5f, world.rows());
}

std::pair<juce::String, juce::String> Console::dialogue() const
{
    // In this order: the mono check while it is held, the D-pad just pressed, what is pointed at,
    // and otherwise where it is, with the guard or a warning if there is one.
    if (proc.monoHolding())
    {
        const float c = corr.shown();
        return { "Mono", String (c >= 0.3f ? "It holds up in mono. " : c >= 0.0f ? "A little thinner in mono. " : "The sides cancel: some of it disappears in mono. ")
                             + "Let go to hear stereo again." };
    }
    if (dpadRecent())
        return { "Width " + String (juce::roundToInt (value (P::macroWidth))) + "%, Distance " + String (juce::roundToInt (distance())) + "%",
                 "Hold to keep going." };
    // Over the preset bar or its arrows, the preset in use and what it sounds like (D-140).
    if ((pointedAt == &presets || pointedAt == &prev || pointedAt == &next) && proc.shownPresetDescription().isNotEmpty())
        return { proc.shownPresetName(), proc.shownPresetDescription() };
    if (pointedAt != nullptr)
        return { pointedAt->getTitle(), pointedAt->getDescription() };
    if (guardLight.holding() > 0)
        return { zone(), "The guard is holding the width back " + String (guardLight.holding()) + "% so the mono fold does not cancel." };
    if (monoHint())
        return { zone(), "Mono input: Classic and 180 only widen what is already stereo. For width from a mono sound, set Width Mode to Ultra (ADVANCED, Field)." };
    if (corr.playing() && corr.shown() < 0.0f)
        return { zone(), "Wide enough to cancel in mono: " + String (proc.metered().monoDb, 1) + " dB. Hold the meter to hear it, or turn the guard on." };
    return { zone(), "Point at anything to see what it does. Drag dials and the Axis up or down; double-click resets." };
}

void Console::mouseMove (const juce::MouseEvent& e)
{
    auto* c = e.eventComponent;
    while (c != nullptr && c->getParentComponent() != this) c = c->getParentComponent();
    if (c == this || (c != nullptr && c->getDescription().isEmpty())) c = nullptr;
    if (c != pointedAt) { pointedAt = c; repaint (kBoxArea); }
}

void Console::mouseExit (const juce::MouseEvent& e)
{
    if (! getLocalBounds().contains (e.getEventRelativeTo (this).getPosition()) && pointedAt != nullptr)
    {
        pointedAt = nullptr;
        repaint (kBoxArea);
    }
}

bool Console::monoHint() const
{
    // Not left standing once the host stops sending: the meter's own rule, 15 frames without a block.
    return proc.signal().monoInput && corr.playing() && juce::roundToInt (value (P::widthMode)) != int (px::WidthMode::Ultra);
}

void Console::timerCallback()
{
    if (isShowing()) tick();
}

void Console::tick()
{
    ++ticks;
    axis.sync();
    // Each window shows what any of them found; once a minute, whether a day has gone by.
    if (updates->collect() || ticks % 30 == 0) showUpdate();
    if (ticks % 1800 == 0) updates->lookIfDue();
    // Covered by the drawer, the box is not drawn again: that would draw the page over it again.
    const bool boxSeen = ! drawerOpen();
    corr.refresh();
    if (drawerOpen()) drawer->tick();
    guardLight.refresh();
    grille.refresh();
    const Seen now { value (P::axis), value (P::macroWidth), distance(), value (P::belowMode), value (P::keepLevel),
                     value (P::corrGuard), (proc.slot() + 1) + 3 * int (proc.slotFilled (0)) + 6 * int (proc.slotFilled (1)), proc.getCurrentProgram(), guardLight.holding(), proc.monoHolding(), dpadRecent(),
                     corr.playing() && corr.shown() < 0.0f, monoHint(), readoutShown(), litMarks() };
    // While the Axis moves the box's words change only from zone to zone; the position at its right
    // changes every frame, and is all that is drawn again then (D-123 part 5).
    if (now.axis != seen.axis || now.mode != seen.mode)
    {
        if (boxSeen)
        {
            auto words = dialogue();
            if (words != seenWords) { seenWords = std::move (words); repaint (kBoxArea); }
            else repaint (whereArea());
        }
        // The marks only when a name lights or goes out (the slider draws itself): on Direct2D each
        // separate area a frame costs more than its size, and text is the dear part (D-123 part 5).
        if (now.lit != seen.lit || now.mode != seen.mode) repaint (kAxis.withX (0).withWidth (140));
    }
    if (now.width != seen.width || now.depth != seen.depth) repaint (kDlcd.expanded (2));
    // The box: when what it says changes, while the mono reading moves, and for its blinking arrow.
    if (now.holding != seen.holding || now.mono != seen.mono || now.dpad != seen.dpad || now.cancels != seen.cancels || now.monoIn != seen.monoIn
        || (now.mono && ticks % 5 == 0) || ticks % 30 == 0)
        if (boxSeen) repaint (kBoxArea);
    // A slot just saved into flashes for 0.6 s.
    const double t = juce::Time::getMillisecondCounterHiRes();
    for (auto* s : { &slotA, &slotB })
        if (now.slots != seen.slots || t - s->savedAt < 700.0) s->repaint();
    if (now.readout != seen.readout) repaint (kDlcd.expanded (2));
    if (now.program != seen.program) presets.repaint();
    seen = now;
}

//==============================================================================
void Console::paint (Graphics& g)
{
    const float k = juce::jmax (1.0f, g.getInternalContext().getPhysicalPixelScaleFactor());
    if (! backdrop.isValid() || backdropScale != k || backdropRows != world.getHeight() || backdropContrast != highContrast() || backdropReadable != readableText())
    {
        backdrop = juce::Image (juce::Image::ARGB, juce::roundToInt (float (getWidth()) * k), juce::roundToInt (float (getHeight()) * k), true);
        Graphics b (backdrop);
        b.addTransform (juce::AffineTransform::scale (k));
        paintShell (b);
        paintBezel (b);
        paintAxisScale (b);
        backdropScale = k;
        backdropRows = world.getHeight();
        backdropContrast = highContrast();
        backdropReadable = readableText();
    }
    // Placed, not transformed, where it can be: on Direct2D a transformed image costs more each frame.
    if (k == 1.0f) g.drawImageAt (backdrop, 0, 0);
    else g.drawImageTransformed (backdrop, juce::AffineTransform::scale (1.0f / k));
    // The preset field's outline lights under the mouse, so it is not in the image.
    const auto pr = kPreset.toFloat();
    g.setColour (presets.isMouseOver() ? juce::Colours::white : C::mist);
    if (g.clipRegionIntersects (kPreset.expanded (2))) g.drawRoundedRectangle (pr, 7, 2);
    // Each part only where it is being drawn again: text is laid out even where the clip hides
    // it, and the Axis alone repaints its own strip thirty times a second while it moves (D-123).
    if (g.clipRegionIntersects (kBoxArea)) paintBox (g);
    if (g.clipRegionIntersects (Rectangle<int> (0, kAxis.getY(), kAxis.getRight() - 72, kAxis.getHeight()))) paintAxisMarks (g);
    if (g.clipRegionIntersects (kDpad.getUnion (kDlcd).expanded (70, 20))) paintDpad (g);
    if (g.clipRegionIntersects (kBelow.getUnion (kLand).getUnion (kRand).expanded (12, 28))) paintLabels (g);
    if (g.clipRegionIntersects (kSlotA.getUnion (kSlotB).expanded (8, 20))) paintSlotLabels (g);
}

void Console::paintShell (Graphics& g)
{
    g.fillAll (Colour (0xff0c0c0e));
    const float W = float (width), H = float (height);
    const Rectangle<float> body (4, 4, W - 8, H - 8);
    juce::ColourGradient gr (C::body0, 0, 0, C::body2, 0, H, false);
    gr.addColour (0.55, C::body1);
    g.setGradientFill (gr);
    g.fillRoundedRectangle (body, 34);
    g.setColour (C::edge);
    g.drawRoundedRectangle (body, 34, 3);
    g.setColour (juce::Colours::white.withAlpha (0.08f));
    g.fillRoundedRectangle (10, 8, W - 20, 30, 26);
    g.setColour (juce::Colours::black.withAlpha (0.18f));
    g.drawRoundedRectangle (14, 14, W - 28, H - 28, 28, 1);

    // The well Advanced and A, B sit in.
    const auto well = kAdv.getUnion (kSlotA).getUnion (kSlotB).toFloat().expanded (12, 8).withBottom (float (kSlotB.getBottom()) + 22);
    g.setColour (juce::Colours::black.withAlpha (0.22f));
    g.fillRoundedRectangle (well, 22);
    g.setColour (juce::Colours::white.withAlpha (0.08f));
    g.drawRoundedRectangle (well.translated (0, 1).reduced (0.5f), 22, 1);

    // The wordmark, in the middle of the window (John, 2026-12-07).
    if (wordmark != nullptr)
        wordmark->drawWithin (g, Rectangle<float> (W / 2 - float (kWordmark.getWidth()) / 2, float (kWordmark.getY()), float (kWordmark.getWidth()), float (kWordmark.getHeight())),
                              juce::RectanglePlacement::centred, 1.0f);
}

void Console::paintBezel (Graphics& g)
{
    const auto b = kBezel.toFloat();
    g.setColour (juce::Colours::black.withAlpha (0.35f));
    g.fillRoundedRectangle (b.translated (0, 3), 18);
    g.setGradientFill (juce::ColourGradient (C::bezel0, 0, b.getY(), C::bezel1, 0, b.getBottom(), false));
    g.fillRoundedRectangle (b, 18);
    g.setColour (juce::Colours::black);
    g.fillRect (kScreen.withHeight (world.getHeight()).expanded (4));
    g.setColour (C::accent);
    g.fillRect (b.getX() + 18, b.getY() + 9, 200.0f, 2.0f);
    g.fillRect (b.getRight() - 218, b.getY() + 9, 200.0f, 2.0f);
    g.setColour (juce::Colours::white.withAlpha (0.3f));
    g.fillRect (b.getX() + 18, b.getY() + 13, 200.0f, 1.0f);
    g.fillRect (b.getRight() - 218, b.getY() + 13, 200.0f, 1.0f);
    text (g, "AS  ABOVE  SO  BELOW", b.getCentreX(), b.getY() + 11, 10, juce::Colours::white.withAlpha (0.6f), juce::Justification::centred, 700, 3);
    const auto pr = kPreset.toFloat();
    g.setColour (juce::Colours::black);
    g.fillRoundedRectangle (pr, 7);
}

void Console::paintBox (Graphics& g)
{
    const auto b = box().toFloat();
    const bool mono = proc.monoHolding();
    const auto [heading, line] = dialogue();
    g.setColour (juce::Colours::black);
    if (! proc.tipsShown())
    {
        // Folded: where it is and the setup, or the mono reading while it is held.
        g.fillRoundedRectangle (b, 6);
        g.setColour (C::paper);
        g.drawRoundedRectangle (b, 6, 2);
        text (g, mono ? "MONO  " + String (proc.metered().monoDb, 1) + " dB" : zone().toUpperCase(), b.getX() + 14, b.getCentreY() + 1, 12,
              mono ? C::gold : juce::Colours::white, juce::Justification::centredLeft, 700, 1.5f);
        whereText (g, b.getRight() - 86, b.getCentreY() + 1, 12);
        return;
    }
    g.fillRoundedRectangle (b, 10);
    g.setColour (C::paper);
    g.drawRoundedRectangle (b, 10, 3);
    g.setColour (C::paper.withAlpha (0.3f));
    g.drawRoundedRectangle (b.reduced (5), 7, 1);
    const float x = b.getX(), y = b.getY(), w = b.getWidth(), h = b.getHeight();
    const Colour soft = C::boxSoft;
    if (mono)
    {
        text (g, "MONO", x + 22, y + 30, 18, juce::Colours::white, juce::Justification::centredLeft, 700);
        text (g, String (proc.metered().monoDb, 1) + " dB  against stereo", x + 100, y + 30, 18, C::gold, juce::Justification::centredLeft, 700, 0.5f);
        text (g, line, x + 22, y + 62, 14, soft, juce::Justification::centredLeft, 500, 0.3f);
    }
    else if (dpadRecent())
    {
        text (g, "WIDTH  " + String (juce::roundToInt (value (P::macroWidth))) + "%", x + 22, y + 30, 18, juce::Colours::white, juce::Justification::centredLeft, 700);
        text (g, "DISTANCE  " + String (juce::roundToInt (distance())) + "%", x + 250, y + 30, 18, juce::Colours::white, juce::Justification::centredLeft, 700);
        text (g, dpadDir == 'l' ? "Narrower" : dpadDir == 'r' ? "Wider" : dpadDir == 'u' ? "Farther away" : "Nearer", x + w - 96, y + 30, 16, C::gold,
              juce::Justification::centredRight, 700);
        text (g, line, x + 22, y + 62, 14, soft, juce::Justification::centredLeft, 500, 0.3f);
    }
    else if (pointedAt != nullptr)
    {
        text (g, heading.toUpperCase(), x + 22, y + 24, 15, C::gold, juce::Justification::centredLeft, 700);
        g.setFont (plex (14, 500, 0.3f));
        g.setColour (px::ui::colour::bright);
        g.drawFittedText (line, Rectangle<int> (int (x) + 22, int (y) + 38, int (w) - 44, 40), juce::Justification::topLeft, 2, 1.0f);
    }
    else
    {
        text (g, heading.toUpperCase(), x + 22, y + 26, 18, juce::Colours::white, juce::Justification::centredLeft, 700, 1.5f);
        whereText (g, x + w - 96, y + 26, 15);
        const bool guarding = guardLight.holding() > 0, cancels = ! guarding && corr.playing() && corr.shown() < 0.0f;
        text (g, line, x + 22, y + 60, 13, guarding ? C::warn : cancels ? C::cancel : C::mist, juce::Justification::centredLeft, guarding || cancels ? 700 : 500, 0.3f);
    }
    // A little arrow, blinking, as in the games: there is more to read if you point at things.
    if (reducedMotion() || (ticks / 30) % 2)
    {
        g.setColour (C::paper);
        triangle (g, x + w - 26, y + h - 22, x + w - 16, y + h - 22, x + w - 21, y + h - 15);
    }
}

void Console::whereText (Graphics& g, float x, float y, float size)
{
    if (! g.clipRegionIntersects (whereArea())) return;
    const float w = 900.0f, h = size * 2.0f;
    if (readableText() != whereReadable) { whereGlyphs.clear(); whereReadable = readableText(); }
    const std::pair<int, int> key { juce::roundToInt (value (P::axis)), juce::roundToInt (size * 10.0f) };
    auto it = whereGlyphs.find (key);
    if (it == whereGlyphs.end())
    {
        // As Graphics::drawText lays a line out, so it looks the same.
        juce::GlyphArrangement a;
        a.addCurtailedLineOfText (plex (size, 700, 0.0f), where(), 0.0f, 0.0f, w, false);
        a.justifyGlyphs (0, a.getNumGlyphs(), 0.0f, 0.0f, w, h, juce::Justification::centredRight);
        it = whereGlyphs.emplace (key, std::move (a)).first;
    }
    g.setColour (C::gold);
    it->second.draw (g, juce::AffineTransform::translation (x - w, y - h / 2));
}

// The marks' values, top to bottom, and which of them are lit: the one the Axis is near, and Land.
static constexpr float kMarks[] { 100.0f, 67.0f, 33.0f, 0.0f, -35.0f, -85.0f };

int Console::litMarks() const
{
    const float now = value (P::axis);
    int lit = 0;
    for (int i = 0; i < 6; ++i)
        if (std::abs (now - kMarks[i]) < 9 || kMarks[i] == 0) lit |= 1 << i;
    return lit;
}

// What beside the Axis never changes: its name, the slider's slot, the marks and the ticks. Drawn
// into the backdrop once, not under the slider at each frame it moves (D-156).
void Console::paintAxisScale (Graphics& g)
{
    const auto a = kAxis.toFloat();
    moulded (g, "AXIS", a.getCentreX(), a.getY() - 14, 15);
    AxisSlider::paintSlot (g, axis.getBounds().toFloat());
    const float tx = a.getRight() - 46, top = a.getY() + 14, bot = a.getBottom() - 14;
    auto at = [&] (float v) { return top + (bot - top) * (1 - (v + 100) / 200); };
    for (int i = 0; i < 6; ++i)
    {
        const float v = kMarks[i], y = at (v);
        g.setColour (v == 0 ? C::ink : C::inkSoft);
        g.fillRect (tx - 22, y - (v == 0 ? 1.5f : 1.0f), 14.0f, v == 0 ? 3.0f : 2.0f);
    }
    for (int v = -100; v <= 100; v += 10) { g.setColour (C::inkSoft); g.fillRect (tx - 14, at (float (v)) - 0.5f, 6.0f, 1.0f); }
}

// The names beside the Axis, the one it is near lit: each only where it is drawn again, as laying
// out text is the costly part (D-123 part 5).
void Console::paintAxisMarks (Graphics& g)
{
    const auto a = kAxis.toFloat();
    const float tx = a.getRight() - 46, top = a.getY() + 14, bot = a.getBottom() - 14;
    auto at = [&] (float v) { return top + (bot - top) * (1 - (v + 100) / 200); };
    const bool water = value (P::belowMode) > 0.5f;
    const int lit = litMarks();
    const char* names[] { "HEAVEN", "SPACE", "SKY", "LAND", water ? "UNDERWATER" : "UNDERGROUND", water ? "DEEP SEA" : "UNDERWORLD" };
    for (int i = 0; i < 6; ++i)
    {
        const float v = kMarks[i], y = at (v);
        if (g.clipRegionIntersects (Rectangle<float> (0.0f, y - 10.0f, tx - 26.0f, 20.0f).getSmallestIntegerContainer()))
            text (g, names[i], tx - 28, y, v == 0 ? 13.0f : 10.0f, (lit >> i) & 1 ? C::ink : C::inkSoft, juce::Justification::centredRight, 700, 1);
    }
}
void Console::paintDpad (Graphics& g)
{
    const float cx = float (kDpad.getCentreX()), cy = float (kDpad.getCentreY()), arm = kArm, len = kLen;
    g.setColour (juce::Colours::black.withAlpha (0.16f));
    g.fillEllipse (cx - len - 6, cy - len - 6, 2 * len + 12, 2 * len + 12);
    juce::Path cross;
    cross.startNewSubPath (cx - arm, cy - len);
    for (auto [x, y] : std::initializer_list<std::pair<float, float>> { { cx + arm, cy - len }, { cx + arm, cy - arm }, { cx + len, cy - arm }, { cx + len, cy + arm },
                                                                         { cx + arm, cy + arm }, { cx + arm, cy + len }, { cx - arm, cy + len }, { cx - arm, cy + arm },
                                                                         { cx - len, cy + arm }, { cx - len, cy - arm }, { cx - arm, cy - arm } })
        cross.lineTo (x, y);
    cross.closeSubPath();
    g.setColour (juce::Colours::black.withAlpha (0.4f));
    g.fillPath (cross, juce::AffineTransform::translation (0, 4));
    g.setGradientFill (juce::ColourGradient (C::pill0, 0, cy - len, Colour (0xff18181c), 0, cy + len, false));
    g.fillPath (cross);
    g.setColour (juce::Colours::black.withAlpha (0.25f));
    g.fillEllipse (cx - 9, cy - 9, 18, 18);

    // What the D-pad has set, only while it is pointed at or pressed (John, 2026-12-07).
    if (readoutShown())
    {
        const auto l = kDlcd.toFloat();
        g.setColour (C::glass);
        g.fillRoundedRectangle (l, 4);
        g.setColour (C::lcd);
        g.fillRoundedRectangle (l.reduced (2), 3);
        text (g, "W " + percent (value (P::macroWidth)), l.getX() + 10, l.getCentreY() + 1, 12, C::lcdInk, juce::Justification::centredLeft, 700, 0.5f);
        text (g, "D " + percent (distance()), l.getRight() - 10, l.getCentreY() + 1, 12, C::lcdInk, juce::Justification::centredRight, 700, 0.5f);
    }
    text (g, "FAR", cx, cy - len - 10, 10, C::inkSoft, juce::Justification::centred, 700, 1.5f);
    text (g, "NEAR", cx, cy + len + 10, 10, C::inkSoft, juce::Justification::centred, 700, 1.5f);
    text (g, "NAR", cx - len - 6, cy, 10, C::inkSoft, juce::Justification::centredRight, 700, 1);
    text (g, "WIDE", cx + len + 6, cy, 10, C::inkSoft, juce::Justification::centredLeft, 700, 1);
}

void Console::paintLabels (Graphics& g)
{
    const auto bl = kBelow.toFloat();
    const bool water = value (P::belowMode) > 0.5f;
    moulded (g, "SUBTERRANEAN", bl.getCentreX(), bl.getY() - 10, 11);
    text (g, "EARTH", bl.getX() + bl.getWidth() / 4, bl.getBottom() + 9, 10, water ? C::inkSoft : C::ink, juce::Justification::centred, 700);
    text (g, "WATER", bl.getX() + bl.getWidth() * 0.75f, bl.getBottom() + 9, 10, water ? C::ink : C::inkSoft, juce::Justification::centred, 700);
    moulded (g, "LAND", float (kLand.getCentreX()), float (kLand.getY() + kLand.getWidth() + 10), 13);
    moulded (g, "RAND", float (kRand.getCentreX()), float (kRand.getY() + kRand.getWidth() + 10), 13);
}

void Console::paintSlotLabels (Graphics& g)
{
    moulded (g, "A", float (kSlotA.getCentreX()), float (kSlotA.getBottom() + 9), 12);
    moulded (g, "B", float (kSlotB.getCentreX()), float (kSlotB.getBottom() + 9), 12);
}

} // namespace px::ui
