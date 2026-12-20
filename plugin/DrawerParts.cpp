#include "DrawerParts.h"
#include "BandEditor.h"
#include "Console.h"

namespace px::ui {

namespace {
using juce::Colour; using juce::Graphics; using juce::Rectangle; using juce::String;
}

//==============================================================================
struct Segments::Segment final : juce::Button
{
    Segment (Segments& o, String n) : juce::Button (n), owner (o), name (std::move (n)) { setRepaintsOnMouseActivity (true); }
    void paintButton (Graphics& g, bool over, bool down) override
    {
        const auto r = getLocalBounds().toFloat().reduced (2.0f);
        const bool on = getToggleState();
        if (on || over || down)
        {
            g.setColour (on ? colour::accent : Colour (0xff2e2e34));
            g.fillRoundedRectangle (r, r.getHeight() / 2);
        }
        px::ui::text (g, name, r.getCentreX(), r.getCentreY() + 1, 10, on ? juce::Colours::black : px::ui::colour::pale, juce::Justification::centred, 700, 0.3f);
    }
    Segments& owner;
    String name;
};

Segments::Segments (ParalluxProcessor& p, const px::param::Info& info, juce::StringArray shown)
    : attachment (*p.state().getParameter (info.id), [this] (float v)
      {
          index = juce::roundToInt (v);
          for (size_t i = 0; i < buttons.size(); ++i) buttons[i]->setToggleState (int (i) == index, juce::dontSendNotification);
          repaint();
      })
{
    auto* q = p.state().getParameter (info.id);
    setTitle (info.name);
    setDescription (info.description);
    setHelpText (info.description);
    setComponentID (info.id);
    const int n = q->getNumSteps();
    for (int i = 0; i < n; ++i)
    {
        auto b = std::make_unique<Segment> (*this, i < shown.size() ? shown[i] : q->getText (float (i) / float (juce::jmax (1, n - 1)), 32).toUpperCase());
        b->setTitle (String (info.name) + ": " + q->getText (float (i) / float (juce::jmax (1, n - 1)), 64));
        b->setDescription (info.description);
        b->setHelpText (info.description);
        b->onClick = [this, i, &p, id = String (info.id)]
        {
            p.wake (id);            // what it shapes, heard (D-182)
            attachment.setValueAsCompleteGesture (float (i));
        };
        addAndMakeVisible (*b);
        buttons.push_back (std::move (b));
    }
    attachment.sendInitialUpdate();
}

void Segments::resized()
{
    const float w = float (getWidth()) / float (juce::jmax<size_t> (1, buttons.size()));
    for (size_t i = 0; i < buttons.size(); ++i)
        buttons[i]->setBounds (juce::roundToInt (w * float (i)), 0, juce::roundToInt (w * float (i + 1)) - juce::roundToInt (w * float (i)), getHeight());
}

void Segments::paint (Graphics& g)
{
    const auto r = getLocalBounds().toFloat().reduced (0.5f);
    g.setColour (Colour (0xff18181c));
    g.fillRoundedRectangle (r, r.getHeight() / 2);
    g.setColour (juce::Colours::white.withAlpha (0.18f));
    g.drawRoundedRectangle (r, r.getHeight() / 2, 1.0f);
}

std::unique_ptr<juce::AccessibilityHandler> Segments::createAccessibilityHandler()
{
    return std::make_unique<juce::AccessibilityHandler> (*this, juce::AccessibilityRole::group);
}

//==============================================================================
// The lane's track runs inside its bounds less this at each end, so the ring never leaves it.
struct LaneLook final : juce::LookAndFeel_V4
{
    juce::Slider::SliderLayout getSliderLayout (juce::Slider& s) override
    {
        juce::Slider::SliderLayout l;
        l.sliderBounds = s.getLocalBounds().reduced (6, 0);
        return l;
    }
};
LaneLook& laneLook() { static LaneLook l; return l; }

struct PanLanes::Lane final : juce::Slider
{
    Lane (PanLanes& o, ParalluxProcessor& p, const px::param::Info& info, int b)
        : juce::Slider (juce::Slider::LinearHorizontal, juce::Slider::NoTextBox), owner (o), band (b), attachment (p.state(), info.id, *this)
    {
        setLookAndFeel (&laneLook());
        setTitle (info.name);
        setDescription (info.description);
        setHelpText (info.description);
        setComponentID (info.id);
        setSliderSnapsToMousePosition (true);
        setWantsKeyboardFocus (true);
        if (auto* q = p.state().getParameter (info.id))
            setDoubleClickReturnValue (true, q->convertFrom0to1 (q->getDefaultValue()));
    }
    ~Lane() override { setLookAndFeel (nullptr); }
    bool keyPressed (const juce::KeyPress& k) override { return stepByKeys (*this, k); }

    void mouseDown (const juce::MouseEvent& e) override
    {
        if (owner.onFocus) owner.onFocus (band);
        juce::Slider::mouseDown (e);
    }

    void paint (Graphics& g) override
    {
        const auto c = BandEditor::bandColour (band);
        const bool lit = owner.solo == 0 || owner.solo == band + 1, hot = isMouseOverOrDragging() || hasKeyboardFocus (false);
        const float y = float (getHeight()) / 2;
        auto x = [this] (float pan) { return float (getPositionOfValue (juce::jlimit (-100.0, 100.0, double (pan)))); };
        const float alpha = lit ? 1.0f : 0.3f;
        g.setColour (juce::Colours::white.withAlpha (0.08f * alpha));
        g.fillRect (x (-100.0f), y - 0.5f, x (100.0f) - x (-100.0f), 1.0f);
        // How far it swings: its pan, give or take its auto-pan.
        const auto set = owner.proc.settings();
        const float pan[3] { set.panLow, set.pan, set.panHigh }, depth[3] { set.depthLow, set.depth, set.depthHigh };
        if (depth[band] > 0.0f)
        {
            const float a = x (100.0f * (pan[band] - depth[band])), b = x (100.0f * (pan[band] + depth[band]));
            g.setColour (c.withAlpha (0.35f * alpha));
            g.fillRoundedRectangle (a, y - 3.0f, b - a, 6.0f, 3.0f);
        }
        g.setColour (c.withAlpha (alpha));
        const float ring = x (float (getValue()));
        g.drawEllipse (ring - 4.5f, y - 4.5f, 9.0f, 9.0f, 1.5f);
        const float dot = x (100.0f * owner.at (band)), r = hot ? 5.0f : 4.0f;
        g.fillEllipse (dot - r, y - r, 2 * r, 2 * r);
    }

    PanLanes& owner;
    const int band;
    juce::AudioProcessorValueTreeState::SliderAttachment attachment;
};

PanLanes::PanLanes (ParalluxProcessor& p) : proc (p)
{
    setTitle (px::param::panLanes.name);
    setDescription (px::param::panLanes.description);
    setHelpText (px::param::panLanes.description);
    const px::param::Info* infos[] { &px::param::panLow, &px::param::pan, &px::param::panHigh };
    for (int b = 0; b < 3; ++b)
    {
        lanes.push_back (std::make_unique<Lane> (*this, p, *infos[b], b));
        addAndMakeVisible (*lanes.back());
    }
    startTimerHz (30);
}

PanLanes::~PanLanes() = default;

juce::Slider& PanLanes::lane (int band) { return *lanes[size_t (band)]; }

float PanLanes::at (int band) const
{
    const auto s = proc.settings();
    const float pan[3] { s.panLow, s.pan, s.panHigh }, depth[3] { s.depthLow, s.depth, s.depthHigh };
    return juce::jlimit (-1.0f, 1.0f, pan[band] + depth[band] * proc.sweep());
}

void PanLanes::timerCallback()
{
    if (! isShowing()) return;
    const int alone = int (proc.settings().solo);
    for (int b = 0; b < 3; ++b)
        if (const float now = at (b); now != shown[b] || alone != solo) { shown[b] = now; lanes[size_t (b)]->repaint(); }
    solo = alone;
}

void PanLanes::resized()
{
    for (int b = 0; b < 3; ++b) lanes[size_t (b)]->setBounds (18, 2 + 12 * b, getWidth() - 36, 12);
}

void PanLanes::paint (Graphics& g)
{
    const auto r = getLocalBounds().toFloat();
    g.setColour (Colour (0xff0b0b0e));
    g.fillRoundedRectangle (r, 6.0f);
    text (g, "L", 10, r.getCentreY(), 11, px::ui::colour::label, juce::Justification::centred, 700);
    text (g, "R", r.getRight() - 10, r.getCentreY(), 11, px::ui::colour::label, juce::Justification::centred, 700);
    g.setColour (juce::Colours::white.withAlpha (0.25f));
    g.fillRect (r.getCentreX() - 0.5f, 4.0f, 1.0f, r.getHeight() - 8.0f);
}

} // namespace px::ui
