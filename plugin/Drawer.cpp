#include "Drawer.h"
#include "BandEditor.h"
#include "DrawerParts.h"

namespace px::ui {

namespace {
using juce::Colour; using juce::Graphics; using juce::Rectangle; using juce::String;
namespace P = px::param;
namespace C = colour;

// Inside the drawer, from its own top left (it covers the bezel, 672 x 584).
constexpr int kPad = 30, kTabsY = 36, kTabH = 28, kTop = 74, kCellW = 87, kRowH = 88, kHelpY = 526;
const juce::Rectangle<int> kCurve { 30, 74, 612, 146 }, kLanes { 30, 226, 612, 40 };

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
const char* const kBandNames[] { "LOW", "MID", "HIGH" };
const Colour kSoloOn { 0xffffd23c };

String hz (double f) { return f < 1000.0 ? String (juce::roundToInt (f)) + " Hz" : String (f / 1000.0, f < 10000.0 ? 1 : 0) + " kHz"; }
} // namespace

Drawer::Drawer (ParalluxProcessor& p) : proc (p), hitLight (p)
{
    setOpaque (true);
    setTitle (P::drawerHelp.name);
    setDescription (P::drawerHelp.description);
    setHelpText (P::drawerHelp.description);
    setFocusContainerType (juce::Component::FocusContainerType::focusContainer);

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

    buildField();

    // The other pages, row by row, as the wireframes group them, until each gets its own picture
    // (D-113). What is on the front panel itself (the Axis, the D-pad's Width and Depth,
    // Shimmer/Texture, Brightness, Dry/Wet, Out, Keep Level) is not repeated, but for the Grains dial
    // and the Subterranean switch, which the wireframes put on their pages too.
    using R = std::vector<Cell>;
    const std::vector<std::vector<R>> grid {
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
    for (int pg = Room; pg < pages; ++pg)
    {
        int y = kTop;
        for (const auto& row : grid[size_t (pg - Room)])
        {
            int x = kPad + (672 - 2 * kPad - int (row.size()) * kCellW) / 2;
            for (const auto& cell : row)
            {
                const Rectangle<int> r (x, y, kCellW, kRowH);
                x += kCellW;
                const juce::Point<float> labelAt (float (r.getCentreX()), float (r.getY()) + 9);
                if (cell.info == nullptr) { put (pg, hitLight, cell.label, { r.getX(), r.getY() + 22, kCellW, 56 }, labelAt); continue; }
                auto* q = proc.state().getParameter (cell.info->id);
                jassert (q != nullptr);
                if (q == nullptr) continue;
                if (dynamic_cast<juce::AudioParameterChoice*> (q) != nullptr || dynamic_cast<juce::AudioParameterBool*> (q) != nullptr)
                    addChoice (pg, *cell.info, cell.label, { r.getX() + 6, r.getY() + 34, kCellW - 12, 24 }, labelAt);
                else
                    addDial (pg, *cell.info, cell.label, r, labelAt, false);
            }
            y += kRowH;
        }
    }

    addMouseListener (this, true);
    setSize (672, 584);
    show (Field);
    startTimerHz (10);
}

Drawer::~Drawer()
{
    removeMouseListener (this);
    for (auto& c : owned)
        if (auto* b = dynamic_cast<juce::ComboBox*> (c.get())) b->setLookAndFeel (nullptr);
}

Drawer::Placed& Drawer::put (int page, juce::Component& c, String label, Rectangle<int> bounds, juce::Point<float> labelAt, int band, int only)
{
    addChildComponent (c);
    c.setBounds (bounds);
    placed[page].push_back ({ &c, std::move (label), bounds, labelAt, band, only });
    return placed[page].back();
}

Dial& Drawer::addDial (int page, const P::Info& info, String label, Rectangle<int> bounds, juce::Point<float> labelAt, bool small, int band, int only)
{
    auto dial = std::make_unique<Dial> (proc, info, String(), false);     // the drawer prints the name
    dial->setCompact (small);
    auto& d = *dial;
    owned.push_back (std::move (dial));
    put (page, d, std::move (label), bounds, labelAt, band, only);
    return d;
}

void Drawer::addChoice (int page, const P::Info& info, String label, Rectangle<int> bounds, juce::Point<float> labelAt)
{
    auto* q = proc.state().getParameter (info.id);
    auto box = std::make_unique<juce::ComboBox>();
    const int n = q->getNumSteps();
    for (int k = 0; k < n; ++k)
        box->addItem (q->getText (n > 1 ? float (k) / float (n - 1) : 0.0f, 64), k + 1);
    box->setLookAndFeel (&look());
    box->setTitle (info.name);
    box->setDescription (info.description);
    box->setHelpText (info.description);
    box->setComponentID (info.id);
    attachments.push_back (std::make_unique<juce::ComboBoxParameterAttachment> (*q, *box));
    attachments.back()->sendInitialUpdate();
    auto& b = *box;
    owned.push_back (std::move (box));
    put (page, b, std::move (label), bounds, labelAt);
}

void Drawer::addSegments (int page, const P::Info& info, String label, juce::StringArray names, Rectangle<int> bounds, juce::Point<float> labelAt)
{
    auto seg = std::make_unique<Segments> (proc, info, std::move (names));
    auto& s = *seg;
    owned.push_back (std::move (seg));
    put (page, s, std::move (label), bounds, labelAt);
}

// Wireframe 2: the curve, the pan lanes, the chosen band's own controls, then what the bands
// share and what goes out.
void Drawer::buildField()
{
    bands = std::make_unique<BandEditor> (proc);
    bands->useDrawerLook();
    bands->onFocus = [this] (int b) { focus = b; refresh(); repaint(); };
    focus = bands->focusedBand();
    put (Field, *bands, {}, kCurve, {});
    lanes = std::make_unique<PanLanes> (proc);
    lanes->onFocus = [this] (int b) { bands->focusBand (b); };
    put (Field, *lanes, {}, kLanes, {});

    const P::Info* picks[] { &P::pickLow, &P::pickMid, &P::pickHigh };
    for (int b = 0; b < 3; ++b)
    {
        auto pick = std::make_unique<PanelButton> (*picks[b], [this, b] (Graphics& g, Rectangle<float> r, bool over, bool, bool)
        {
            const auto c = BandEditor::bandColour (b);
            const bool on = focus == b;
            g.setColour (on ? c : over ? Colour (0xff2e2e34) : Colour (0xff18181c));
            g.fillRoundedRectangle (r, r.getHeight() / 2);
            if (! on) { g.setColour (c); g.drawRoundedRectangle (r.reduced (0.75f), r.getHeight() / 2, 1.5f); }
            text (g, kBandNames[b], r.getCentreX(), r.getCentreY() + 1, 11, on ? Colour (0xff111111) : c, juce::Justification::centred, 700, 2);
        });
        pick->onClick = [this, b] { bands->focusBand (b); };
        put (Field, *pick, {}, { kPad, 276 + 26 * b, 120, 22 }, {});
        owned.push_back (std::move (pick));
    }
    auto solo = std::make_unique<PanelButton> (P::solo, [this] (Graphics& g, Rectangle<float> r, bool over, bool, bool)
    {
        const bool on = juce::roundToInt (value (P::solo.id)) == focus + 1;
        g.setColour (on ? kSoloOn : over ? Colour (0xff2e2e34) : Colour (0xff18181c));
        g.fillRoundedRectangle (r, r.getHeight() / 2);
        g.setColour (on ? kSoloOn : juce::Colours::white.withAlpha (0.3f));
        g.drawRoundedRectangle (r.reduced (0.5f), r.getHeight() / 2, 1.0f);
        text (g, on ? String ("SOLO ") + kBandNames[focus] : String ("SOLO"), r.getCentreX(), r.getCentreY() + 1, 10, on ? Colour (0xff111111) : Colour (0xffc8cad8), juce::Justification::centred, 700, 1.5f);
    });
    solo->setComponentID (P::solo.id);
    solo->onClick = [this]
    {
        if (auto* q = proc.state().getParameter (P::solo.id))
        {
            const float to = juce::roundToInt (value (P::solo.id)) == focus + 1 ? 0.0f : float (focus + 1);
            q->beginChangeGesture();
            q->setValueNotifyingHost (q->convertTo0to1 (to));
            q->endChangeGesture();
        }
        repaint();
    };
    soloButton = solo.get();
    put (Field, *solo, {}, { kPad, 356, 120, 20 }, {});
    owned.push_back (std::move (solo));

    // The chosen band's six, one set per band, only the chosen one's shown.
    const P::Info* own[3][6] { { &P::widthLow, &P::decorrLow, &P::panLow, &P::depthLow, &P::distLow, &P::sendLow },
                               { &P::width, &P::decorr, &P::pan, &P::depth, &P::dist, &P::send },
                               { &P::widthHigh, &P::decorrHigh, &P::panHigh, &P::depthHigh, &P::distHigh, &P::sendHigh } };
    const char* const ownNames[] { "WIDTH", "DECORR", "PAN", "AUTO-PAN", "DISTANCE", "SEND" };
    for (int b = 0; b < 3; ++b)
        for (int k = 0; k < 6; ++k)
        {
            const Rectangle<int> r (166 + 76 * k, 296, 76, 58);
            addDial (Field, *own[b][k], ownNames[k], r, { float (r.getCentreX()), float (r.getY()) + 4 }, true, b);
        }

    // What the bands share; then what goes out.
    auto row = [this] (int y, int x, int w) { return std::make_pair (Rectangle<int> (x, y, w, 58), juce::Point<float> (float (x) + float (w) / 2, float (y) + 4)); };
    auto seg = [] (std::pair<Rectangle<int>, juce::Point<float>> r) { return Rectangle<int> (r.first.getX(), r.first.getY() + 18, r.first.getWidth(), 24); };
    constexpr int y1 = 392, y2 = 458;
    { auto r = row (y1, kPad, 150); addSegments (Field, P::widthMode, "WIDTH MODE", { "CLASSIC", "180", "ULTRA" }, seg (r), r.second); }
    { auto r = row (y1, 188, 70);  addDial (Field, P::haas, "HAAS", r.first, r.second, true); }
    { auto r = row (y1, 266, 70);  addSegments (Field, P::lfoSync, "SYNC", { "OFF", "ON" }, seg (r), r.second); }
    { auto r = row (y1, 344, 70);  addDial (Field, P::lfoRate, "RATE", r.first, r.second, true, -1, 1);
                                   addDial (Field, P::lfoHz, "SPEED", r.first, r.second, true, -1, 2); }
    { auto r = row (y1, 422, 132); addSegments (Field, P::lfoShape, "SHAPE", { "SINE", "TRI", "RND" }, seg (r), r.second); }
    { auto r = row (y1, 572, 70);  addDial (Field, P::bassMono, "BASS MONO", r.first, r.second, true); }
    { auto r = row (y2, kPad, 150); addSegments (Field, P::corrGuard, "GUARD", { "OFF", "SOFT", "HARD" }, seg (r), r.second); }
    { auto r = row (y2, 188, 70);  addDial (Field, P::ceiling, "CEILING", r.first, r.second, true); }
    { auto r = row (y2, 266, 70);  addDial (Field, P::inTrim, "INPUT", r.first, r.second, true); }
    { auto r = row (y2, 350, 120); addChoice (Field, P::parallel, "FIELD SELECT", seg (r), r.second); }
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
}

void Drawer::show (int page)
{
    shown = juce::jlimit (0, pages - 1, page);
    for (int pg = 0; pg < pages; ++pg)
        tabButtons[size_t (pg)]->setToggleState (pg == shown, juce::dontSendNotification);
    pointedAt = nullptr;
    refresh();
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
    if (shown == Field)
        return { kTabInfo[shown]->name, juce::CharPointer_UTF8 ("Drag a dot up or down for that band\xe2\x80\x99s width, a handle for a crossover, a lane for pan. "
                                                                "Click a band for its other controls. Double-click resets.") };
    return { kTabInfo[shown]->name, kTabInfo[shown]->description };
}

float Drawer::value (const char* id) const
{
    auto* r = proc.state().getParameter (id);
    return r != nullptr ? r->convertFrom0to1 (r->getValue()) : 0.0f;
}

// What is on the page shown: the chosen band's own controls, and the auto-pan's note or its speed
// as Sync has it, as wireframe 2 swaps them. What does nothing as things are set is dimmed, never
// hidden (wireframes 2 to 4): decorrelation and Haas outside Ultra, room B while it is linked, the
// delay's speed while synced and its note while free.
void Drawer::refresh()
{
    const bool ultra = juce::roundToInt (value (P::widthMode.id)) == int (px::WidthMode::Ultra);
    const bool linked = value (P::link.id) >= 100.0f, delaySynced = value (P::delaySync.id) > 0.5f, lfoSynced = value (P::lfoSync.id) > 0.5f;
    for (int pg = 0; pg < pages; ++pg)
        for (auto& c : placed[pg])
        {
            const bool wanted = pg == shown && (c.band < 0 || c.band == focus) && (c.only == 0 || (c.only == 1) == lfoSynced);
            if (c.control->isVisible() != wanted) { c.control->setVisible (wanted); repaint (c.bounds.expanded (2, 14)); }
            const String id = c.control->getComponentID();
            bool idle = false;
            if (id.startsWith ("decorr.")) idle = ! ultra;
            else if (id.endsWith (".b") && id.startsWith ("space.")) idle = linked;
            else if (id == P::delayMs.id) idle = delaySynced;
            else if (id == P::delayTime.id) idle = ! delaySynced;
            const float a = idle ? 0.35f : 1.0f;
            if (c.control->getAlpha() != a) { c.control->setAlpha (a); repaint (c.bounds.expanded (2, 14)); }
        }
    const int soloNow = juce::roundToInt (value (P::solo.id));
    if (soloNow != soloShown && soloButton != nullptr) { soloShown = soloNow; soloButton->repaint(); }
}

void Drawer::timerCallback()
{
    if (! isShowing()) return;
    refresh();
    // The band's range follows its crossovers.
    const float split[2] { value (P::lowMid.id), value (P::midHigh.id) };
    if (shown == Field && (split[0] != splitShown[0] || split[1] != splitShown[1]))
    {
        splitShown[0] = split[0]; splitShown[1] = split[1];
        repaint (166, 270, 476, 22);
    }
}

void Drawer::mouseMove (const juce::MouseEvent& e)
{
    // The innermost thing that says what it is: a node or a handle, a lane, a segment's row.
    auto* c = e.eventComponent;
    while (c != nullptr && c != this && c->getDescription().isEmpty()) c = c->getParentComponent();
    if (c == this) c = nullptr;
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
        if (c.control->isVisible() && c.label.isNotEmpty())
            text (g, c.label, c.labelAt.x, c.labelAt.y, c.bounds.getHeight() < 70 ? 10.0f : 11.0f, c.control->getAlpha() < 1 ? C::inkSoft.withAlpha (0.6f) : C::ink, juce::Justification::centred, 700);

    if (shown == Field)
    {
        // Which band, and where it runs from and to.
        const double edges[4] { 20.0, value (P::lowMid.id), value (P::midHigh.id), 20000.0 };
        text (g, String (kBandNames[focus]) + " BAND", 166, 281, 11, BandEditor::bandColour (focus), juce::Justification::centredLeft, 700, 2);
        text (g, hz (edges[focus]) + juce::String (juce::CharPointer_UTF8 (" \xe2\x80\x93 ")) + hz (edges[focus + 1]), float (getWidth() - kPad), 281, 10,
              Colour (0xff9a9cb0), juce::Justification::centredRight, 700, 0.5f);
        g.setColour (juce::Colours::white.withAlpha (0.12f));
        g.fillRect (kPad, 385, getWidth() - 2 * kPad, 1);
    }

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
