#include "Drawer.h"

namespace px::ui {

namespace {
using juce::Colour; using juce::Graphics; using juce::Rectangle; using juce::String;
namespace P = px::param;
namespace C = colour;

// Inside the drawer, from its own top left (it covers the bezel, 672 x 584).
constexpr int kPad = 30, kTabsY = 36, kTabH = 28, kTop = 74, kCellW = 87, kRowH = 88, kHelpY = 526;

// The switches' look: the house font on the black panel.
struct Look final : juce::LookAndFeel_V4
{
    Look()
    {
        setColour (juce::ComboBox::backgroundColourId, Colour (0xff18181c));
        setColour (juce::ComboBox::textColourId, C::paper);
        setColour (juce::ComboBox::outlineColourId, juce::Colours::white.withAlpha (0.18f));
        setColour (juce::ComboBox::arrowColourId, C::accent);
        setColour (juce::ComboBox::focusedOutlineColourId, C::accent);
        setColour (juce::PopupMenu::backgroundColourId, Colour (0xff18181c));
        setColour (juce::PopupMenu::textColourId, C::paper);
        setColour (juce::PopupMenu::highlightedBackgroundColourId, C::accent);
        setColour (juce::PopupMenu::highlightedTextColourId, juce::Colours::black);
    }
    juce::Font getComboBoxFont (juce::ComboBox&) override { return plex (12.0f, 600); }
    void drawComboBox (Graphics& g, int w, int h, bool, int, int, int, int, juce::ComboBox& box) override
    {
        const auto r = Rectangle<float> (0, 0, float (w), float (h)).reduced (0.5f);
        g.setColour (box.findColour (juce::ComboBox::backgroundColourId));
        g.fillRoundedRectangle (r, 5);
        g.setColour (box.hasKeyboardFocus (true) ? C::accent : box.findColour (juce::ComboBox::outlineColourId));
        g.drawRoundedRectangle (r, 5, 1);
        g.setColour (C::accent);
        juce::Path a; a.addTriangle (float (w) - 12, float (h) / 2 - 2, float (w) - 5, float (h) / 2 - 2, float (w) - 8.5f, float (h) / 2 + 2.5f);
        g.fillPath (a);
    }
    juce::Font getPopupMenuFont() override { return plex (14.0f, 500); }
    void positionComboBoxText (juce::ComboBox& box, juce::Label& label) override
    {
        label.setBounds (3, 1, box.getWidth() - 15, box.getHeight() - 2);
        label.setFont (getComboBoxFont (box));
        label.setMinimumHorizontalScale (0.6f);
        label.setJustificationType (juce::Justification::centred);
    }
};
Look& look() { static Look l; return l; }

// The tabs as the wireframe draws them: a pill, white when it is the page shown.
PanelButton::Face tabFace (String name)
{
    return [name] (Graphics& g, Rectangle<float> r, bool over, bool, bool on)
    {
        g.setColour (on ? C::paper : over ? Colour (0xff2e2e34) : Colour (0xff18181c));
        g.fillRoundedRectangle (r, r.getHeight() / 2);
        text (g, name, r.getCentreX(), r.getCentreY() + 1, 12, on ? juce::Colours::black : Colour (0xffe6e8f4), juce::Justification::centred, 700, 1);
    };
}

const char* const kTabNames[] { "FIELD", "ROOM", "L C R", "TEXTURE", "GRAINS", "ENVELOPES", "BELOW" };
const P::Info* const kTabInfo[] { &P::tabField, &P::tabRoom, &P::tabLcr, &P::tabTexture, &P::tabGrains, &P::tabEnvelopes, &P::tabBelow };
} // namespace

Drawer::Drawer (ParalluxProcessor& p) : proc (p), hitLight (p)
{
    setOpaque (true);
    setTitle (P::drawerHelp.name);
    setDescription (P::drawerHelp.description);
    setHelpText (P::drawerHelp.description);
    setFocusContainerType (juce::Component::FocusContainerType::focusContainer);

    // The pages, row by row, as the wireframes group them. What is on the front panel itself (the
    // Axis, the D-pad's Width and Depth, Shimmer/Texture, Brightness, Dry/Wet, Out, Keep Level) is
    // not repeated, but for the Grains dial and the Subterranean switch, which the wireframes put
    // on their pages too.
    using R = std::vector<Cell>;
    layout = {
        { R { { "MODE", &P::widthMode }, { "LOW / MID", &P::lowMid }, { "MID / HIGH", &P::midHigh }, { "SOLO", &P::solo }, { "HAAS", &P::haas }, { "BASS MONO", &P::bassMono }, { "GUARD", &P::corrGuard } },
          R { { "WIDTH LOW", &P::widthLow }, { "WIDTH MID", &P::width }, { "WIDTH HIGH", &P::widthHigh }, { "DECORR LOW", &P::decorrLow }, { "DECORR MID", &P::decorr }, { "DECORR HIGH", &P::decorrHigh } },
          R { { "PAN LOW", &P::panLow }, { "PAN MID", &P::pan }, { "PAN HIGH", &P::panHigh }, { "AUTO LOW", &P::depthLow }, { "AUTO MID", &P::depth }, { "AUTO HIGH", &P::depthHigh } },
          R { { "SYNC", &P::lfoSync }, { "RATE", &P::lfoRate }, { "SPEED", &P::lfoHz }, { "SHAPE", &P::lfoShape }, { "CEILING", &P::ceiling }, { "INPUT", &P::inTrim }, { "FIELD SELECT", &P::parallel } } },
        { R { { "DIST LOW", &P::distLow }, { "DIST MID", &P::dist }, { "DIST HIGH", &P::distHigh }, { "HORIZON", &P::horizon }, { "AIR", &P::air } },
          R { { "SEND LOW", &P::sendLow }, { "SEND MID", &P::send }, { "SEND HIGH", &P::sendHigh }, { "LEVEL", &P::spaceMix }, { "LINK", &P::link }, { "MORPH", &P::morph } },
          R { { "SIZE A", &P::sizeA }, { "DECAY A", &P::decayA }, { "DAMP A", &P::dampA }, { "PRE A", &P::preA }, { "PAN", &P::spacePan }, { "WIDTH", &P::spaceWidth } },
          R { { "SIZE B", &P::sizeB }, { "DECAY B", &P::decayB }, { "DAMP B", &P::dampB }, { "PRE B", &P::preB } } },
        { R { { "REVERB L", &P::reverbL }, { "REVERB C", &P::reverbC }, { "REVERB R", &P::reverbR }, { "DUCK", &P::duckAmount }, { "RELEASE", &P::duckRelease } },
          R { { "DELAY L", &P::echoL }, { "DELAY C", &P::echoC }, { "DELAY R", &P::echoR }, { "ATTACK", &P::transAttack }, { "SUSTAIN", &P::transSustain } },
          R { { "SHIMMER L", &P::haloL }, { "SHIMMER C", &P::haloC }, { "SHIMMER R", &P::haloR }, { "SHIM/TEX SCALE", &P::macroShimTex } },
          R { { "SYNC", &P::delaySync }, { "TIME", &P::delayTime }, { "SPEED", &P::delayMs }, { "FEEDBACK", &P::delayFeedback }, { "PING-PONG", &P::delayPing }, { "TONE", &P::delayTone }, { "WIDTH", &P::delayWidth } },
          R { { "PAN", &P::delayPan }, { "SHIMMER", &P::shimAmount }, { "INTERVAL", &P::shimInterval }, { "SHIM FEEDBACK", &P::shimFeedback }, { "SHIM TONE", &P::shimTone } } },
        { R { { "SOURCE", &P::texType }, { "LEVEL", &P::texLevel }, { "BAND", &P::texBand }, { "WIDTH", &P::texWidth } },
          R { { "POSITION", &P::texPan }, { "DUCK", &P::texDuck }, { "STOP AFTER", &P::texStop }, { "FADE", &P::texFade } } },
        { R { { "MIX", &P::grainMix }, { "SIZE", &P::grainSize }, { "DENSITY", &P::grainDensity }, { "TIMING", &P::grainTiming }, { "SHAPE", &P::grainShape } },
          R { { "PITCH", &P::grainPitch }, { "SCATTER", &P::grainSpread }, { "SCALE", &P::grainScale } },
          R { { "REACH BACK", &P::grainPosition }, { "PAN", &P::grainPan }, { "BACKWARDS", &P::grainReverse }, { "ROOM", &P::grainRoom }, { "FREEZE", &P::grainFreeze } } },
        { R { { "TRIGGER", &P::envTrigger }, { "SENSITIVITY", &P::envSens }, { "HIT", nullptr } },
          R { { "WIDTH", &P::envWidthAmt }, { "ATTACK", &P::envWidthA }, { "DECAY", &P::envWidthD }, { "SUSTAIN", &P::envWidthS }, { "RELEASE", &P::envWidthR } },
          R { { "POSITION", &P::envPanAmt }, { "ATTACK", &P::envPanA }, { "DECAY", &P::envPanD }, { "SUSTAIN", &P::envPanS }, { "RELEASE", &P::envPanR } },
          R { { "DISTANCE", &P::envDistAmt }, { "ATTACK", &P::envDistA }, { "DECAY", &P::envDistD }, { "SUSTAIN", &P::envDistS }, { "RELEASE", &P::envDistR } },
          R { { "TEXTURE", &P::envTexAmt }, { "ATTACK", &P::envTexA }, { "DECAY", &P::envTexD }, { "SUSTAIN", &P::envTexS }, { "RELEASE", &P::envTexR } } },
        { R { { "AMOUNT", &P::belowAmount }, { "PLACE", &P::belowMode }, { "CUTOFF", &P::belowCutoff }, { "SLOPE", &P::belowSlope }, { "RESONANCE", &P::belowReso }, { "SOFTEN", &P::belowSoft }, { "LEAK", &P::belowLeak } },
          R { { "WEIGHT", &P::belowWeight }, { "WEIGHT AT", &P::belowWeightAt }, { "RING", &P::belowRing }, { "RING AT", &P::belowRingAt }, { "NARROW", &P::belowNarrow }, { "SMEAR", &P::belowSmear }, { "ROOM", &P::belowRoom } },
          R { { "DRIVE", &P::belowDrive }, { "EDGE", &P::belowEdge }, { "TONE", &P::belowTone }, { "PRESS", &P::belowPress }, { "WIDE", &P::belowWide } },
          R { { "WARBLE", &P::belowWarble }, { "WARBLE SPEED", &P::belowWarbleRate }, { "DRIFT", &P::belowDrift }, { "DRIFT SPEED", &P::belowDriftRate }, { "BREATHE", &P::belowBreathe }, { "BREATHE SPEED", &P::belowBreatheRate } },
          R { { "CHORUS", &P::belowChorus }, { "CHORUS SPEED", &P::belowChorusRate }, { "VASTNESS", &P::belowVast }, { "VAST LENGTH", &P::belowVastTime } } },
    };

    for (int i = 0; i < pages; ++i)
    {
        auto b = std::make_unique<PanelButton> (*kTabInfo[i], tabFace (kTabNames[i]));
        b->onClick = [this, i] { show (i); };
        addAndMakeVisible (*b);
        tabButtons.push_back (std::move (b));
    }
    close = std::make_unique<PanelButton> (P::drawerClose, [] (Graphics& g, Rectangle<float> r, bool over, bool, bool)
    {
        g.setColour (over ? Colour (0xff2e2e34) : Colour (0xff18181c));
        g.fillRoundedRectangle (r, r.getHeight() / 2);
        g.setColour (Colour (0xffe6e8f4));
        const auto c = r.getCentre();
        g.drawLine (c.x - 5, c.y - 5, c.x + 5, c.y + 5, 2.0f);
        g.drawLine (c.x - 5, c.y + 5, c.x + 5, c.y - 5, 2.0f);
    });
    close->onClick = [this] { if (onClose) onClose(); };
    addAndMakeVisible (*close);

    for (int pg = 0; pg < pages; ++pg)
    {
        int y = kTop;
        for (const auto& row : layout[size_t (pg)])
        {
            int x = kPad + (672 - 2 * kPad - int (row.size()) * kCellW) / 2;
            for (const auto& cell : row)
            {
                const Rectangle<int> r (x, y, kCellW, kRowH);
                x += kCellW;
                if (cell.info == nullptr)
                {
                    addChildComponent (hitLight);
                    placed[pg].push_back ({ &hitLight, cell.label, r, false });
                    continue;
                }
                auto* q = proc.state().getParameter (cell.info->id);
                jassert (q != nullptr);
                if (q == nullptr) continue;
                if (dynamic_cast<juce::AudioParameterChoice*> (q) != nullptr || dynamic_cast<juce::AudioParameterBool*> (q) != nullptr)
                {
                    auto box = std::make_unique<juce::ComboBox>();
                    const int n = q->getNumSteps();
                    for (int k = 0; k < n; ++k)
                        box->addItem (q->getText (n > 1 ? float (k) / float (n - 1) : 0.0f, 64), k + 1);
                    box->setLookAndFeel (&look());
                    box->setTitle (cell.info->name);
                    box->setDescription (cell.info->description);
                    box->setHelpText (cell.info->description);
                    box->setComponentID (cell.info->id);
                    attachments.push_back (std::make_unique<juce::ComboBoxParameterAttachment> (*q, *box));
                    attachments.back()->sendInitialUpdate();
                    addChildComponent (*box);
                    placed[pg].push_back ({ box.get(), cell.label, r, true });
                    owned.push_back (std::move (box));
                }
                else
                {
                    auto dial = std::make_unique<Dial> (proc, *cell.info, String(), false);     // the drawer prints the name
                    addChildComponent (*dial);
                    placed[pg].push_back ({ dial.get(), cell.label, r, false });
                    owned.push_back (std::move (dial));
                }
            }
            y += kRowH;
        }
    }

    addMouseListener (this, true);
    setSize (672, 584);
    show (Field);
    refresh();
    startTimerHz (10);
}

Drawer::~Drawer()
{
    removeMouseListener (this);
    for (auto& c : owned)
        if (auto* b = dynamic_cast<juce::ComboBox*> (c.get())) b->setLookAndFeel (nullptr);
}

void Drawer::resized()
{
    // The tabs as wide as their names; the X at the right.
    int x = kPad;
    for (int i = 0; i < pages; ++i)
    {
        const int w = int (std::ceil (juce::GlyphArrangement::getStringWidth (plex (12, 700, 1), kTabNames[i]))) + 22;
        tabButtons[size_t (i)]->setBounds (x, kTabsY, w, kTabH);
        x += w + 5;
    }
    close->setBounds (getWidth() - 62, kTabsY, 32, kTabH);
    for (const auto& page : placed)
        for (const auto& c : page)
        {
            if (c.control == &hitLight) c.control->setBounds (c.cell.getX(), c.cell.getY() + 22, kCellW, 56);
            else if (c.choice) c.control->setBounds (c.cell.getX() + 6, c.cell.getY() + 34, kCellW - 12, 24);
            else c.control->setBounds (c.cell);
        }
}

void Drawer::show (int page)
{
    shown = juce::jlimit (0, pages - 1, page);
    for (int pg = 0; pg < pages; ++pg)
    {
        tabButtons[size_t (pg)]->setToggleState (pg == shown, juce::dontSendNotification);
        for (auto& c : placed[pg]) c.control->setVisible (pg == shown);
    }
    pointedAt = nullptr;
    resized();
    repaint();
}

std::vector<juce::Component*> Drawer::controls (int page) const
{
    std::vector<juce::Component*> out;
    if (page >= 0 && page < pages)
        for (auto& c : placed[page]) out.push_back (c.control);
    return out;
}

std::vector<juce::Button*> Drawer::tabs() const
{
    std::vector<juce::Button*> out;
    for (auto& b : tabButtons) out.push_back (b.get());
    return out;
}

std::pair<juce::String, juce::String> Drawer::help() const
{
    if (pointedAt != nullptr) return { pointedAt->getTitle(), pointedAt->getDescription() };
    return { kTabInfo[shown]->name, kTabInfo[shown]->description };
}

float Drawer::value (const char* id) const
{
    auto* r = proc.state().getParameter (id);
    return r != nullptr ? r->convertFrom0to1 (r->getValue()) : 0.0f;
}

// What does nothing as things are set is dimmed, never hidden (wireframes 2 to 4): decorrelation
// and Haas outside Ultra, room B while it is linked, the delay's and the auto-pan's free speed
// while synced and their note while free.
void Drawer::refresh()
{
    const bool ultra = juce::roundToInt (value (P::widthMode.id)) == int (px::WidthMode::Ultra);
    const bool linked = value (P::link.id) >= 100.0f, delaySynced = value (P::delaySync.id) > 0.5f, lfoSynced = value (P::lfoSync.id) > 0.5f;
    for (auto& page : placed)
        for (auto& c : page)
        {
            const String id = c.control->getComponentID();
            bool idle = false;
            if (id.startsWith ("decorr.")) idle = ! ultra;
            else if (id.endsWith (".b") && id.startsWith ("space.")) idle = linked;
            else if (id == P::delayMs.id) idle = delaySynced;
            else if (id == P::delayTime.id) idle = ! delaySynced;
            else if (id == P::lfoHz.id) idle = lfoSynced;
            else if (id == P::lfoRate.id) idle = ! lfoSynced;
            const float a = idle ? 0.35f : 1.0f;
            if (c.control->getAlpha() != a) { c.control->setAlpha (a); repaint (c.cell); }
        }
}

void Drawer::timerCallback()
{
    if (isShowing()) refresh();
}

void Drawer::mouseMove (const juce::MouseEvent& e)
{
    auto* c = e.eventComponent;
    while (c != nullptr && c->getParentComponent() != this) c = c->getParentComponent();
    if (c == this || (c != nullptr && c->getDescription().isEmpty())) c = nullptr;
    if (c != pointedAt) { pointedAt = c; repaint (0, kHelpY - 12, getWidth(), getHeight() - kHelpY + 12); }
}

void Drawer::mouseExit (const juce::MouseEvent& e)
{
    if (! getLocalBounds().contains (e.getEventRelativeTo (this).getPosition()) && pointedAt != nullptr)
    {
        pointedAt = nullptr;
        repaint();
    }
}

void Drawer::paint (Graphics& g)
{
    const auto r = getLocalBounds().toFloat();
    g.setColour (C::bezel0);
    g.fillRoundedRectangle (r, 18);
    const auto inner = Rectangle<float> (14, 22, r.getWidth() - 28, r.getHeight() - 36);
    g.setColour (juce::Colours::black);
    g.fillRoundedRectangle (inner, 10);
    g.setColour (C::paper);
    g.drawRoundedRectangle (inner, 10, 3);

    // Every control's name, over it; dimmed with it.
    for (auto& c : placed[shown])
        text (g, c.label, float (c.cell.getCentreX()), float (c.cell.getY()) + 9, 11, c.control->getAlpha() < 1 ? C::inkSoft.withAlpha (0.6f) : C::ink, juce::Justification::centred, 700);

    // The foot of the page: what the mouse is over, or what the page is for.
    const auto [title, line] = help();
    g.setColour (juce::Colours::white.withAlpha (0.1f));
    g.fillRect (kPad, kHelpY - 7, getWidth() - 2 * kPad, 1);
    text (g, title.toUpperCase(), float (kPad), float (kHelpY) + 4, 11, C::accent, juce::Justification::centredLeft, 700, 1);
    g.setFont (plex (12, 500));
    g.setColour (Colour (0xffc8cad8));
    g.drawFittedText (line, Rectangle<int> (kPad, kHelpY + 11, getWidth() - 2 * kPad, 30), juce::Justification::topLeft, 2, 0.9f);
}

} // namespace px::ui
