#include "Drawer.h"
#include "MetersPage.h"
#include "BandEditor.h"
#include "DrawerParts.h"
#include "BelowPage.h"
#include "RoomPage.h"
#include "TexturePage.h"
#include "EnvelopePage.h"
#include "EnvPanel.h"
#include "EqPanel.h"
#include "LcrPage.h"
#include "GrainsPage.h"

namespace px::ui {

namespace {
using juce::Colour; using juce::Graphics; using juce::Rectangle; using juce::String;
namespace P = px::param;
namespace C = colour;

// Inside the drawer, from its own top left (it covers the bezel, 672 x 584).
constexpr int kPad = 30, kTabsY = 36, kTabH = 28, kHelpY = 526;
const juce::Rectangle<int> kCurve { 30, 74, 612, 146 }, kLanes { 30, 226, 612, 40 }, kBelowCurve { 222, 80, 418, 196 };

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
        text (g, name, r.getCentreX(), r.getCentreY() + 1, 12, on ? juce::Colours::black : px::ui::colour::bright, juce::Justification::centred, 700, 1);
    };
}

const char* const kTabNames[] { "FIELD", "ROOM", "L C R", "TEXTURE", "GRAINS", "ENVELOPES", "BELOW", "EQ", "METERS" };
const P::Info* const kTabInfo[] { &P::tabField, &P::tabRoom, &P::tabLcr, &P::tabTexture, &P::tabGrains, &P::tabEnvelopes, &P::tabBelow, &P::tabEq, &P::tabMeters };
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
        g.setColour (px::ui::colour::bright);
        const auto c = r.getCentre();
        g.drawLine (c.x - 5, c.y - 5, c.x + 5, c.y + 5, 2.0f);
        g.drawLine (c.x - 5, c.y + 5, c.x + 5, c.y - 5, 2.0f);
    });
    close->onClick = [this] { if (onClose) onClose(); };
    addAndMakeVisible (*close);

    buildField();
    buildRoom();
    buildLcr();
    buildGrains();
    buildTexture();
    buildEnvelopes();
    buildBelow();
    buildEq();
    buildMeters();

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
    // Every name stands 5 px higher than the row gives it, so a dial's ticks never touch it (John,
    // 2026-12-07: "every single knob ... needs space above them"). Whole rows move together.
    if (label.isNotEmpty()) labelAt.y -= 5.0f;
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
        text (g, on ? String ("SOLO ") + kBandNames[focus] : String ("SOLO"), r.getCentreX(), r.getCentreY() + 1, 10, on ? Colour (0xff111111) : px::ui::colour::pale, juce::Justification::centred, 700, 1.5f);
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

// Wireframe 4, Room: the room from above; room A, Link and room B (B's controls only once Link
// comes down, a note in their place until then, as the plan asks); then what comes back. The
// bands' Distance and Send are on the Field page with the rest of each band.
void Drawer::buildRoom()
{
    roomView = std::make_unique<RoomView> (proc);
    put (Room, *roomView, {}, { 32, 80, 608, 168 }, {});
    auto dial = [this] (int cx, int y, const P::Info& info, const char* label, int only = 0)
    {
        const Rectangle<int> r (cx - 30, y, 60, 58);
        addDial (Room, info, label, r, { float (cx), float (y) + 4 }, true, -1, only);
    };
    const int row1 = 292, row2 = 414;
    dial (70, row1, P::sizeA, "SIZE"); dial (138, row1, P::decayA, "DECAY"); dial (206, row1, P::dampA, "DAMPING"); dial (274, row1, P::preA, "PREDELAY");
    dial (336, row1, P::link, "LINK");
    dial (398, row1, P::sizeB, "SIZE", 3); dial (466, row1, P::decayB, "DECAY", 3); dial (534, row1, P::dampB, "DAMPING", 3); dial (602, row1, P::preB, "PREDELAY", 3);
    dial (76, row2, P::send, "SEND");
    dynamic_cast<Dial*> (placed[Room].back().control)->setTogether (P::sendAll, P::sendLow, P::sendHigh);
    dial (156, row2, P::morph, "MORPH");
    placed[Room].back().idle = [this] { return value (P::link.id) > 99.99f; };
    dial (236, row2, P::spacePan, "PAN"); dial (316, row2, P::spaceWidth, "WIDTH"); dial (396, row2, P::spaceMix, "LEVEL");
    dial (516, row2, P::horizon, "HORIZON"); dial (596, row2, P::air, "AIR");
    placed[Room].back().idle = [this] { const auto p = proc.settings().onAxis(); return p.dist <= 0.0f && p.distLow <= 0.0f && p.distHigh <= 0.0f; };
}

// Wireframe 5, Texture: the noise across the frequencies, the last six seconds of the sound and
// the bed, then the source, the band and the level; what places it in the picture and what lets
// it fill the gaps; and a meter of what it adds now.
void Drawer::buildTexture()
{
    for (auto k : { TextureView::spectrum, TextureView::history, TextureView::adds })
        texViews.push_back (std::make_unique<TextureView> (proc, k));
    put (Texture, *texViews[0], {}, { 32, 80, 608, 120 }, {});
    put (Texture, *texViews[1], {}, { 32, 208, 608, 64 }, {});
    put (Texture, *texViews[2], {}, { 556, 376, 64, 140 }, {});
    auto row = [] (int y, int x, int w) { return std::make_pair (Rectangle<int> (x, y, w, 58), juce::Point<float> (float (x) + float (w) / 2, float (y) + 4)); };
    auto seg = [] (std::pair<Rectangle<int>, juce::Point<float>> r) { return Rectangle<int> (r.first.getX(), r.first.getY() + 18, r.first.getWidth(), 24); };
    { auto r = row (296, 32, 210);  addSegments (Texture, P::texType, "SOURCE", { "WHITE", "PINK", "AIR", "TAPE" }, seg (r), r.second); }
    { auto r = row (296, 262, 260); addSegments (Texture, P::texBand, "BAND", { "FOLLOW", "LOW", "MID", "HIGH", "FULL" }, seg (r), r.second); }
    { auto r = row (296, 548, 70);  addDial (Texture, P::texLevel, "LEVEL", r.first, r.second, true); }
    auto off = [this] { return value (P::texLevel.id) <= -60.5f; };
    const std::pair<int, const P::Info*> gaps[] { { 76, &P::texWidth }, { 156, &P::texPan }, { 266, &P::texDuck }, { 346, &P::texStop }, { 426, &P::texFade } };
    const char* const names[] { "WIDTH", "POSITION", "DUCK", "STOP AFTER", "FADE OUT" };
    for (int i = 0; i < 5; ++i)
    {
        auto r = row (400, gaps[i].first - 36, 72);
        addDial (Texture, *gaps[i].second, names[i], r.first, r.second, true);
        placed[Texture].back().idle = off;
    }
}

// Wireframe 8, Grains: the cloud and where its grains come from; then the grains themselves,
// their pitch, and where they come from.
void Drawer::buildGrains()
{
    grainViews.push_back (std::make_unique<GrainCloud> (proc, GrainCloud::cloud));
    grainViews.push_back (std::make_unique<GrainCloud> (proc, GrainCloud::reach, grainViews[0].get()));
    // Made 30 px shorter for Octave and the sevenths' row (D-186).
    put (Grains, *grainViews[0], {}, { 32, 80, 608, 146 }, {});
    put (Grains, *grainViews[1], {}, { 32, 232, 608, 26 }, {});
    auto off = [this] { return value (P::grainMix.id) <= 0.0f; };
    auto dial = [this, off] (int cx, int cy, const P::Info& info, const char* label, bool dims = true)
    {
        const Rectangle<int> r (cx - 30, cy - 28, 60, 58);
        addDial (Grains, info, label, r, { float (cx), float (r.getY()) + 4 }, true);
        if (dims) placed[Grains].back().idle = off;
    };
    constexpr int r1 = 326, r2 = 426;
    dial (76, r1, P::grainMix, "MIX", false); dial (146, r1, P::grainSize, "SIZE"); dial (216, r1, P::grainDensity, "DENSITY"); dial (286, r1, P::grainTiming, "TIMING");
    dial (356, r1, P::grainSoften, "SOFTEN");
    addSegments (Grains, P::grainShape, "SHAPE", { "SMOOTH", "CLEAR" }, { 394, r1 - 12, 120, 24 }, { 454.0f, float (r1) - 24 });
    addSegments (Grains, P::grainFreeze, "FREEZE", { "OFF", "FREEZE" }, { 524, r1 - 12, 112, 24 }, { 580.0f, float (r1) - 24 });
    dial (76, r2, P::grainPitch, "PITCH"); dial (146, r2, P::grainSpread, "SCATTER");
    addSegments (Grains, P::grainOctave, "OCTAVE", { "OFF", "+1", "-1", "BOTH" }, { 190, r2 - 12, 160, 24 }, { 270.0f, float (r2) - 24 });
    addSegments (Grains, P::grainScale, "SCALE", { "OFF", "8VA", "5TH", "MAJ", "MIN", "DOM7", "MAJ7", "MIN7" }, { 32, r2 + 56, 320, 24 }, { 192.0f, float (r2) + 45 });
    dial (396, r2, P::grainPosition, "REACH"); dial (464, r2, P::grainPan, "PAN"); dial (532, r2, P::grainReverse, "BACKWARDS"); dial (604, r2, P::grainRoom, "ROOM");
}

// The EQ page (D-197): the curve, a dot for each of the six bands, and the chosen one's controls.
void Drawer::buildEq()
{
    eqPanel = std::make_unique<EqPanel> (proc);
    put (Eq, *eqPanel, {}, { 30, 76, 612, 440 }, {});
}

// The Meters page (Stage F-2, D-131): the goniometer and each band's measured width, with the
// correlation and the mono loss under them.
void Drawer::buildMeters()
{
    gonio = std::make_unique<Goniometer> (proc);
    widthBars = std::make_unique<WidthBars> (proc);
    // The figures read ten times a second, in the goniometer's frames.
    gonio->onFrame = [this, n = 0]() mutable { if (++n % 3 == 0) widthBars->tick(); };
    put (Meters, *gonio, {}, { 32, 80, 380, 430 }, {});
    put (Meters, *widthBars, {}, { 424, 80, 216, 430 }, {});
}

// Wireframe 7, L C R: what each side sends to the reverb, the delay and the shimmer, beside
// pictures of the echoes and the shimmer's climb; then the delay, the shimmer, the duck and the
// shaper. The delay's Time is a note while synced and milliseconds while not, in one place.
void Drawer::buildLcr()
{
    lcrViews.push_back (std::make_unique<LcrView> (proc, LcrView::echoes));
    lcrViews.push_back (std::make_unique<LcrView> (proc, LcrView::shimmer));
    put (Lcr, *lcrViews[0], {}, { 392, 84, 248, 96 }, {});
    put (Lcr, *lcrViews[1], {}, { 392, 188, 248, 104 }, {});
    const P::Info* sends[3][3] { { &P::reverbL, &P::reverbC, &P::reverbR }, { &P::echoL, &P::echoC, &P::echoR }, { &P::haloL, &P::haloC, &P::haloR } };
    const int cols[] { 130, 184, 238 }, rows[] { 140, 203, 266 };
    for (int rI = 0; rI < 3; ++rI)
        for (int cI = 0; cI < 3; ++cI)
            addDial (Lcr, *sends[rI][cI], {}, { cols[cI] - 27, rows[rI] - 28, 54, 58 }, {}, true);
    // How much there is of the reverb, beside its left, centre and right (D-182).
    addDial (Lcr, P::send, {}, { 269, rows[0] - 28, 54, 58 }, {}, true).setTogether (P::sendAll, P::sendLow, P::sendHigh);
    // The grains by themselves, to each (D-190). To the reverb it is the Grains page's ROOM.
    const P::Info* cloud[] { &P::grainRoom, &P::grainDelay, &P::grainShimmer };
    for (int rI = 0; rI < 3; ++rI)
    {
        addDial (Lcr, *cloud[rI], {}, { 329, rows[rI] - 28, 54, 58 }, {}, true);
        placed[Lcr].back().idle = [this] { return proc.settings().onAxis().grain.mix <= 0.0f; };
    }
    auto dial = [this] (int cx, int y, const P::Info& info, const char* label, int only = 0)
    {
        const Rectangle<int> r (cx - 30, y, 60, 58);
        return &addDial (Lcr, info, label, r, { float (cx), float (y) + 4 }, true, -1, only);
    };
    constexpr int y1 = 332, y2 = 440;
    addSegments (Lcr, P::delaySync, "SYNC", { "OFF", "ON" }, { 42, y1 + 18, 70, 24 }, { 77.0f, float (y1) + 4 });
    dial (152, y1, P::delayTime, "TIME", 4);
    dial (152, y1, P::delayMs, "TIME", 5);
    dial (224, y1, P::delayFeedback, "FEEDBACK"); dial (296, y1, P::delayPing, "PING-PONG"); dial (368, y1, P::delayTone, "TONE");
    dial (440, y1, P::delayWidth, "WIDTH"); dial (512, y1, P::delayPan, "PAN");
    dial (604, y1, P::macroShimTex, "SCALE");
    addSegments (Lcr, P::shimInterval, "INTERVAL", {}, { 42, y2 + 18, 150, 24 }, { 117.0f, float (y2) + 4 });
    dial (226, y2, P::shimAmount, "AMOUNT"); dial (288, y2, P::shimFeedback, "FEEDBACK"); dial (350, y2, P::shimTone, "TONE");
    dial (418, y2, P::duckAmount, "DEPTH"); dial (480, y2, P::duckRelease, "RELEASE");
    dial (548, y2, P::transAttack, "ATTACK"); dial (610, y2, P::transSustain, "SUSTAIN");
}

// Envelopes: what starts them, how readily, a light for each hit; then the four envelopes for any knob on one
// graph (D-194). In their place, from the button at the right, the four fields' own (wireframe 6): a card for
// each field's shape, its points dragged, with its Amount beside it.
void Drawer::buildEnvelopes()
{
    auto row = [] (int y, int x, int w) { return std::make_pair (Rectangle<int> (x, y, w, 58), juce::Point<float> (float (x) + float (w) / 2, float (y) + 4)); };
    { auto r = row (82, 32, 210); addSegments (Envelopes, P::envTrigger, "TRIGGER", { "OFF", "TRANSIENT", "MIDI" }, { 32, 100, 210, 24 }, r.second); }
    { auto r = row (82, 262, 72); addDial (Envelopes, P::envSens, "SENSITIVITY", r.first, r.second, true);
      placed[Envelopes].back().idle = [this] { return juce::roundToInt (value (P::envTrigger.id)) != 1; }; }
    put (Envelopes, hitLight, "HIT", { 344, 98, 40, 40 }, { 364.0f, 86.0f });
    auto pick = std::make_unique<PanelButton> (P::envFields, [this] (Graphics& g, Rectangle<float> r, bool over, bool, bool)
    {
        g.setColour (fieldShapes ? C::paper : over ? Colour (0xff2e2e34) : Colour (0xff18181c));
        g.fillRoundedRectangle (r, 5.0f);
        g.setColour (juce::Colours::white.withAlpha (0.18f));
        g.drawRoundedRectangle (r.reduced (0.5f), 5.0f, 1.0f);
        g.setColour (fieldsLit ? C::accent : Colour (0xff3a3a42));
        g.fillEllipse (r.getX() + 8, r.getCentreY() - 3, 6, 6);
        text (g, "FIELD SHAPES", r.getCentreX() + 7, r.getCentreY() + 1, 10, fieldShapes ? juce::Colours::black : C::bright, juce::Justification::centred, 700, 0.5f);
    });
    pick->onClick = [this]
    {
        fieldShapes = ! fieldShapes;
        fieldsButton->setToggleState (fieldShapes, juce::dontSendNotification);
        refresh();
        repaint();
    };
    fieldsButton = pick.get();
    put (Envelopes, *pick, {}, { 520, 100, 120, 24 }, {});
    owned.push_back (std::move (pick));
    envPanel = std::make_unique<EnvPanel> (proc);
    put (Envelopes, *envPanel, {}, { 30, 146, 612, 362 }, {}, -1, 6);
    const P::Info* const ids[4][5] { { &P::envWidthAmt, &P::envWidthA, &P::envWidthD, &P::envWidthS, &P::envWidthR },
                                     { &P::envPanAmt,   &P::envPanA,   &P::envPanD,   &P::envPanS,   &P::envPanR },
                                     { &P::envDistAmt,  &P::envDistA,  &P::envDistD,  &P::envDistS,  &P::envDistR },
                                     { &P::envTexAmt,   &P::envTexA,   &P::envTexD,   &P::envTexS,   &P::envTexR } };
    const char* const names[] { "WIDTH", "POSITION", "DISTANCE", "TEXTURE" };
    for (int i = 0; i < 4; ++i)
    {
        const auto card = envCardAt (i);
        envCards.push_back (std::make_unique<EnvCard> (proc, i, names[i], ids[i]));
        put (Envelopes, *envCards.back(), {}, card.withWidth (card.getWidth() - 80), {}, -1, 7);
        const Rectangle<int> amt (card.getRight() - 76, card.getY() + 54, 72, 58);
        addDial (Envelopes, *ids[i][0], "AMOUNT", amt, { float (amt.getCentreX()), float (amt.getY()) + 4 }, true, -1, 7);
    }
}

Rectangle<int> Drawer::envCardAt (int i)
{
    return { 32 + (i % 2) * 308, 150 + (i / 2) * 184, 300, 176 };
}

// Wireframe 3: the place, picked from two cards; Amount; the curve drawn inside the place; the
// slope; then the place's character in four groups, each dial showing what the place does in all
// with a white dot at its own. What this place barely uses is dimmed, never hidden.
String Drawer::belowReadout() const
{
    const auto s = proc.settings().onAxis().below.settings();
    const float cut = juce::jlimit (120.0f, 20000.0f, s.cutoff), res = juce::jlimit (0.0f, 1.0f, s.reso), wt = juce::jlimit (0.0f, 12.0f, s.weight);
    return "CUTOFF " + hz (cut) + "   RES " + String (juce::roundToInt (res * 100.0f)) + "%   WEIGHT " + (wt > 0.0f ? "+" : "") + String (wt, 1) + " dB";
}

float Drawer::placeOwn (const String& id) const
{
    px::Below b;
    b.place = value (P::belowMode.id) > 0.5f ? px::Place::Underwater : px::Place::Underground;
    const auto s = b.settings();
    if (id == P::belowPress.id) return s.press;
    if (id == P::belowSoft.id) return s.soft;
    if (id == P::belowSmear.id) return s.smear;
    if (id == P::belowNarrow.id) return s.narrow;
    if (id == P::belowRoom.id) return s.room;
    if (id == P::belowDrive.id) return s.drive;
    if (id == P::belowLeak.id) return s.leak;
    if (id == P::belowWarble.id) return s.warble;
    if (id == P::belowBreathe.id) return s.breathe;
    if (id == P::belowDrift.id) return s.water.drift;
    if (id == P::belowWide.id) return s.water.wide;
    if (id == P::belowChorus.id) return s.water.chorus;
    if (id == P::belowVast.id) return s.water.vast;
    return 0.0f;
}

bool Drawer::belowDoes (const String& id) const
{
    for (const auto& c : placed[Below])
        if (auto* d = dynamic_cast<const Dial*> (c.control); d != nullptr && d->own && d->getComponentID() == id) return d->ringAt() > 0.0f;
    return placeOwn (id) > 0.0f || value (id.toRawUTF8()) > 0.0f;
}

void Drawer::buildBelow()
{
    // The two places, as cards with a slice of each: where it starts and its bottom.
    auto picture = [] (const char* file)
    {
        int size = 0;
        const void* data = resource (file, size);       // before size is read
        return std::make_shared<juce::Image> (data != nullptr ? juce::ImageCache::getFromMemory (data, size) : juce::Image());
    };
    const auto earth = picture ("column_studio_x1.png"), water = picture ("column_water_x1.png");
    for (int k = 0; k < 2; ++k)
    {
        const auto im = k == 0 ? earth : water;
        auto card = std::make_unique<PanelButton> (k == 0 ? P::placeEarth : P::placeWater, [this, k, im] (Graphics& g, Rectangle<float> r, bool over, bool, bool)
        {
            const bool on = (value (P::belowMode.id) > 0.5f) == (k == 1);
            g.setColour (on ? Colour (0xff16161a) : Colour (0xff0b0b0e));
            g.fillRoundedRectangle (r.reduced (1.0f), 8);
            g.setColour (on ? C::accent : over ? juce::Colours::white.withAlpha (0.6f) : juce::Colours::white.withAlpha (0.18f));
            g.drawRoundedRectangle (r.reduced (1.0f), 8, on ? 2.5f : 1.0f);
            const float hw = (r.getWidth() - 18) / 2;
            g.setImageResamplingQuality (Graphics::lowResamplingQuality);
            g.setOpacity (on ? 1.0f : 0.5f);
            if (im->isValid())
            {
                g.drawImage (*im, juce::roundToInt (r.getX() + 8), juce::roundToInt (r.getY() + 8), juce::roundToInt (hw), 44, 40, 440, 40, 22);
                g.drawImage (*im, juce::roundToInt (r.getX() + 10 + hw), juce::roundToInt (r.getY() + 8), juce::roundToInt (hw), 44, 60, 586, 40, 22);
            }
            g.setOpacity (1.0f);
            text (g, k == 0 ? "EARTH" : "WATER", r.getX() + 10, r.getY() + 64, 13, on ? juce::Colours::white : px::ui::colour::label, juce::Justification::centredLeft, 700, 2);
            text (g, k == 0 ? juce::String (juce::CharPointer_UTF8 ("UNDERGROUND \xc2\xb7 UNDERWORLD")) : juce::String (juce::CharPointer_UTF8 ("UNDERWATER \xc2\xb7 DEEP SEA")),
                  r.getX() + 10, r.getY() + 78, 8.5f, on ? C::accent : px::ui::colour::muted, juce::Justification::centredLeft, 700, 0.8f);
        });
        card->onClick = [this, k]
        {
            if (auto* q = proc.state().getParameter (P::belowMode.id))
            {
                q->beginChangeGesture();
                q->setValueNotifyingHost (float (k));
                q->endChangeGesture();
            }
            refresh();
            repaint();
        };
        put (Below, *card, {}, { 32, 80 + 96 * k, 176, 88 }, {});
        owned.push_back (std::move (card));
    }
    addDial (Below, P::belowAmount, "AMOUNT", { 30, 267, 72, 88 }, { 66, 281 }, false);   // a big ring: no lift needed

    belowCurve = std::make_unique<BelowCurve> (proc);
    put (Below, *belowCurve, {}, kBelowCurve, {});
    addSegments (Below, P::belowSlope, juce::String (juce::CharPointer_UTF8 ("SLOPE  dB / OCT")), { "OWN", "12", "24", "36", "48" }, { 222, 300, 190, 24 }, { 317, 290 });

    // Four groups across eleven columns, two rows.
    const float cw = 612.0f / 11.0f;
    auto at = [cw] (int col, int row) { const int x = juce::roundToInt (30 + cw * float (col)); return Rectangle<int> (x, row == 0 ? 376 : 444, juce::roundToInt (cw) - 1, 58); };
    auto more = [this, at] (int col, int row, const P::Info& info, const char* label)
    {
        const auto r = at (col, row);
        auto& d = addDial (Below, info, label, r, { float (r.getCentreX()), float (r.getY()) + 4 }, true);
        const String id (info.id);
        d.setOwn ([this, id] { return placeOwn (id); });
        // Dimmed while there is none of it: by the place, the bottom of the Axis or the dial.
        placed[Below].back().idle = [&d] { return d.ringAt() <= 0.0f; };
    };
    auto speed = [this, at] (int col, int row, const P::Info& info, const char* label, std::vector<const P::Info*> of)
    {
        const auto r = at (col, row);
        addDial (Below, info, label, r, { float (r.getCentreX()), float (r.getY()) + 4 }, true);
        // Its speed is dimmed while what it is the speed of is.
        placed[Below].back().idle = [this, of]
        {
            for (auto* i : of) if (belowDoes (i->id)) return false;
            return true;
        };
    };
    more (0, 0, P::belowPress, "PRESS"); more (1, 0, P::belowSoft, "SOFTEN"); more (2, 0, P::belowSmear, "SMEAR");
    more (0, 1, P::belowNarrow, "NARROW"); more (1, 1, P::belowRoom, "ROOM");
    // Its own amount, not added to the place's: no white dot.
    { const auto r = at (2, 1); addDial (Below, P::belowScoop, "SCOOP", r, { float (r.getCentreX()), float (r.getY()) + 4 }, true); }
    more (3, 0, P::belowDrive, "DRIVE");
    { const auto r = at (4, 0); addDial (Below, P::belowEdge, "EDGE", r, { float (r.getCentreX()), float (r.getY()) + 4 }, true);
      placed[Below].back().idle = [this] { return ! belowDoes (P::belowDrive.id); }; }
    more (3, 1, P::belowLeak, "LEAK");
    more (5, 0, P::belowWarble, "WARBLE"); more (6, 0, P::belowBreathe, "BREATHE"); more (7, 0, P::belowDrift, "DRIFT");
    speed (5, 1, P::belowWarbleRate, "SPEED", { &P::belowWarble });
    speed (6, 1, P::belowBreatheRate, "SPEED", { &P::belowBreathe });
    speed (7, 1, P::belowDriftRate, "SPEED", { &P::belowDrift, &P::belowWide });
    more (8, 0, P::belowWide, "WIDE"); more (9, 0, P::belowChorus, "CHORUS"); more (10, 0, P::belowVast, "VAST");
    speed (9, 1, P::belowChorusRate, "SPEED", { &P::belowChorus });
    speed (10, 1, P::belowVastTime, "LENGTH", { &P::belowVast });
}

void Drawer::resized()
{
    // The tabs as wide as their names, with what room there is left between them and the X at the
    // right shared out, up to 22 px a tab.
    float names = 0.0f;
    for (int i = 0; i < pages; ++i) names += std::ceil (juce::GlyphArrangement::getStringWidth (plex (12, 700, 1), kTabNames[i]));
    const int room = getWidth() - 62 - 8 - kPad - 5 * (pages - 1);
    const int pad = juce::jlimit (8, 22, int ((float (room) - names) / float (pages)));
    int x = kPad;
    for (int i = 0; i < pages; ++i)
    {
        const int w = int (std::ceil (juce::GlyphArrangement::getStringWidth (plex (12, 700, 1), kTabNames[i]))) + pad;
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
    if (shown == Grains)
        return { kTabInfo[shown]->name, juce::String (juce::CharPointer_UTF8 ("Each bar is a grain: up and down is pitch, on the scale\xe2\x80\x99s lines; left and right is pan; "
                                        "purple ones play backwards. The strip marks where in the last second each was taken from.")) };
    if (shown == Lcr)
        return { kTabInfo[shown]->name, "Turn up Delay or Shimmer to hear them, on the left, the centre and the right; Send is how much reverb there is. "
                                        "Grains sends the grains alone to each. The pictures light up with what is heard." };
    if (shown == Envelopes)
        return { kTabInfo[shown]->name, fieldShapes ? "Drag the points on a shape: the first is the attack, the middle the decay and sustain, the last the release. "
                                                      "The white dot runs the shape after each hit."
                                                    : "Pick what an envelope moves, then draw it: drag a dot to move it, a ring to bend its line; double-click to add or remove a dot. "
                                                      "Each hit plays all four." };
    if (shown == Texture)
        return { kTabInfo[shown]->name, "Top: the noise across the frequencies. Under it, the last six seconds: grey is the sound, orange the bed, "
                                        "which ducks under the sound and stops when the gaps get long." };
    if (shown == Room)
        return { kTabInfo[shown]->name, "The picture is the room from above, around your head. Size draws it bigger, Decay adds echoes outside it, "
                                        "Damping turns it from bright to warm. Send is how much of the room there is." };
    if (shown == Below)
        return { kTabInfo[shown]->name, "Pick the place on the left. Drag the dots on the curve; the dashed line is the bottom of the Axis; white bites are notes Scoop calms. "
                                        "Each dial shows what the place does, with a white dot at its own; dimmed ones this place barely uses." };
    if (shown == Eq)
        return { kTabInfo[shown]->name, "The last thing the sound goes through but the ceiling. Drag a dot sideways for frequency, up or down for gain; scroll over it for width "
                                        "or slope; double-click to put it back. Filled: the sound coming out." };
    if (shown == Meters)
        return { kTabInfo[shown]->name, "Left, the stereo picture as dots: up is mono, out to the sides is wide, flat across cancels. Right, each band's width "
                                        "as Parallux leaves it. Under them, the correlation and what folding to mono loses." };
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
    const bool linked = value (P::link.id) > 99.99f, delaySynced = value (P::delaySync.id) > 0.5f, lfoSynced = value (P::lfoSync.id) > 0.5f;
    for (int pg = 0; pg < pages; ++pg)
        for (auto& c : placed[pg])
        {
            const bool wanted = pg == shown && (c.band < 0 || c.band == focus) && (c.only == 0 || c.only == 3 || (c.only >= 6 ? (c.only == 7) == fieldShapes : c.only <= 2 ? (c.only == 1) == lfoSynced : (c.only == 4) == delaySynced))
                                && (c.only != 3 || ! linked);
            if (c.control->isVisible() != wanted) { c.control->setVisible (wanted); repaint (c.bounds.expanded (2, 14)); }
            const String id = c.control->getComponentID();
            bool idle = false;
            if (c.idle) idle = c.idle();
            else if (id.startsWith ("decorr.") || id == P::haas.id) idle = ! ultra;     // Ultra's own
            else if (id.endsWith (".b") && id.startsWith ("space.")) idle = linked;
            else if (id == P::delayMs.id) idle = delaySynced;
            else if (id == P::delayTime.id) idle = ! delaySynced;
            const float a = idle ? C::dimmed : 1.0f;
            // Alpha is kept as a byte, so 0.35 reads back as 89/255: compared as stored, or every dimmed
            // control was set and its place repainted ten times a second for nothing (D-123).
            if (juce::roundToInt (c.control->getAlpha() * 255.0f) != juce::roundToInt (a * 255.0f)) { c.control->setAlpha (a); repaint (c.bounds.expanded (2, 14)); }
        }
    bool atWork = false;
    for (const auto* i : { &P::envWidthAmt, &P::envPanAmt, &P::envDistAmt, &P::envTexAmt }) atWork = atWork || value (i->id) != 0.0f;
    if (atWork != fieldsLit) { fieldsLit = atWork; if (fieldsButton != nullptr) fieldsButton->repaint(); }
    const int soloNow = juce::roundToInt (value (P::solo.id));
    if (soloNow != soloShown && soloButton != nullptr) { soloShown = soloNow; soloButton->repaint(); }
}

void Drawer::tick() { if (shown == Envelopes && envPanel != nullptr) envPanel->tick(); if (shown == Eq && eqPanel != nullptr) eqPanel->tick(); }

void Drawer::timerCallback()
{
    if (! isShowing()) return;
    refresh();
    // The Below page's line of figures follows the Axis too (D-171).
    if (shown == Below && belowReadout() != belowRead) repaint (kPad, 300, getWidth() - 2 * kPad, 24);
    // Every control the Axis moves shows where the Axis has it, until it is taken over (D-165).
    const auto free = proc.heardFree();
    for (auto& c : owned)
        if (auto* d = dynamic_cast<Dial*> (c.get()); d != nullptr && d->follows()) d->setHeard (free);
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

    if (shown == Envelopes && fieldShapes)        // the cards, under their Amount's name
        for (int k = 0; k < 4; ++k)
        {
            g.setColour (Colour (0xff0b0b0e));
            g.fillRoundedRectangle (envCardAt (k).toFloat(), 6.0f);
        }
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
              px::ui::colour::label, juce::Justification::centredRight, 700, 0.5f);
        g.setColour (juce::Colours::white.withAlpha (0.12f));
        g.fillRect (kPad, 385, getWidth() - 2 * kPad, 1);
    }

    if (shown == Grains)
    {
        auto head = [&] (const char* t, float x, float y) { text (g, t, x, y, 10, Colour (0xffffd27a), juce::Justification::centredLeft, 700, 2); };
        g.setColour (juce::Colours::white.withAlpha (0.12f));
        g.fillRect (kPad + 2, 268, getWidth() - 2 * kPad - 4, 1);
        g.setColour (juce::Colours::white.withAlpha (0.1f));
        g.fillRect (360, 376, 1, 134);
        head ("THE GRAINS", 42, 280); head ("PITCH", 42, 380); head ("WHERE FROM", 372, 380);
    }
    if (shown == Lcr)
    {
        auto head = [&] (const char* t, float x, float y) { text (g, t, x, y, 10, Colour (0xffffd27a), juce::Justification::centredLeft, 700, 2); };
        head ("WHAT EACH SIDE SENDS", 42, 88);
        const char* cols[] { "LEFT", "CENTRE", "RIGHT" };
        for (int i = 0; i < 3; ++i) text (g, cols[i], 130.0f + 54.0f * float (i), 104, 9, px::ui::colour::label, juce::Justification::centred, 700, 1.5f);
        text (g, "SEND", 296, 104, 9, Colour (0xffffd27a), juce::Justification::centred, 700, 1.5f);
        text (g, "GRAINS", 356, 104, 9, Colour (0xffffd27a), juce::Justification::centred, 700, 1.5f);
        g.setColour (juce::Colours::white.withAlpha (0.12f));
        g.fillRect (325, 98, 1, 196);
        const char* rows[] { "REVERB", "DELAY", "SHIMMER" };
        for (int i = 0; i < 3; ++i) text (g, rows[i], 42, 140.0f + 63.0f * float (i), 10, px::ui::colour::pale, juce::Justification::centredLeft, 700, 1.5f);
        g.setColour (juce::Colours::white.withAlpha (0.12f));
        g.fillRect (kPad + 2, 306, getWidth() - 2 * kPad - 4, 1);
        g.fillRect (kPad + 2, 414, getWidth() - 2 * kPad - 4, 1);
        head ("DELAY", 42, 318);
        text (g, "FRONT DIAL", 604, 318, 10, Colour (0xffffd27a), juce::Justification::centred, 700, 2);
        head ("SHIMMER", 42, 426); head ("DUCK", 392, 426); head ("SHAPER", 522, 426);
    }
    if (shown == Envelopes)
    {
        g.setFont (plex (9.5f, 600));
        g.setColour (px::ui::colour::muted);
        g.drawFittedText (fieldShapes ? "Turn an AMOUNT up to let its shape move that part of the field." : "Each hit plays all four.",
                          { 396, 96, 116, 40 }, juce::Justification::topLeft, 3, 1.0f);
    }
    if (shown == Texture)
    {
        g.setColour (juce::Colours::white.withAlpha (0.12f));
        g.fillRect (kPad + 2, 284, getWidth() - 2 * kPad - 4, 1);
        text (g, "IN THE PICTURE", 116, 380, 9, px::ui::colour::muted, juce::Justification::centred, 700, 1.5f);
        text (g, "IN THE GAPS", 346, 380, 9, px::ui::colour::muted, juce::Justification::centred, 700, 1.5f);
    }
    if (shown == Room)
    {
        const bool linked = value (P::link.id) > 99.99f;
        g.setColour (juce::Colours::white.withAlpha (0.12f));
        g.fillRect (kPad + 2, 258, getWidth() - 2 * kPad - 4, 1);
        g.fillRect (kPad + 2, 378, getWidth() - 2 * kPad - 4, 1);
        text (g, linked ? String ("THE ROOM") : String (juce::CharPointer_UTF8 ("ROOM A  \xc2\xb7  LEFT EAR")), 46, 272, 10, Colour (0xffffd27a), juce::Justification::centredLeft, 700, 2);
        text (g, "WHAT COMES BACK", 46, 392, 10, Colour (0xffffd27a), juce::Justification::centredLeft, 700, 2);
        if (linked)
        {
            // Room B's place, until Link comes down.
            const Rectangle<float> note (376, 284, 248, 74);
            juce::Path box; box.addRoundedRectangle (note, 8.0f);
            juce::Path dashed; const float dl[] { 4.0f, 4.0f };
            juce::PathStrokeType (1.0f).createDashedStroke (dashed, box, dl, 2);
            g.setColour (juce::Colours::white.withAlpha (0.15f));
            g.fillPath (dashed);
            text (g, "ONE ROOM FOR BOTH EARS", note.getCentreX(), note.getY() + 28, 11, px::ui::colour::pale, juce::Justification::centred, 700, 1.5f);
            text (g, "Turn LINK down for a second room", note.getCentreX(), note.getY() + 48, 10, px::ui::colour::muted, juce::Justification::centred, 600, 0.3f);
        }
        else text (g, juce::String (juce::CharPointer_UTF8 ("ROOM B  \xc2\xb7  RIGHT EAR")), float (getWidth() - kPad - 4), 272, 10, Colour (0xffffd27a), juce::Justification::centredRight, 700, 2);
    }
    if (shown == Below)
    {
        g.setFont (plex (9.5f, 600));
        g.setColour (px::ui::colour::muted);
        g.drawFittedText ("Or the Axis below 0. The rest of this page is what the place sounds like when you get there.", Rectangle<int> (106, 284, 104, 64), juce::Justification::topLeft, 5, 1.0f);
        // What is heard at the bottom of where the Axis is (D-171): the place, what the Axis's depth
        // adds (Deep Sea, Hell) and the controls, owned or not, as the dials show; each held to the
        // range the stage holds it to.
        belowRead = belowReadout();
        text (g, belowRead,
              float (getWidth() - kPad), 312, 9, px::ui::colour::label, juce::Justification::centredRight, 700, 0.5f);
        g.setColour (juce::Colours::white.withAlpha (0.12f));
        g.fillRect (kPad, 352, getWidth() - 2 * kPad, 1);
        const float cw = 612.0f / 11.0f;
        const std::tuple<const char*, int> groups[] { { "SHAPE", 0 }, { "GRIT", 3 }, { "MOTION", 5 }, { "WATER", 8 } };
        for (auto [name, col] : groups)
        {
            const float x = 30 + cw * float (col);
            text (g, name, x + 4, 362, 9, Colour (0xffffd27a), juce::Justification::centredLeft, 700, 2);
            if (col > 0) { g.setColour (juce::Colours::white.withAlpha (0.1f)); g.fillRect (std::round (x) - 1, 356.0f, 1.0f, 150.0f); }
        }
    }

    // The foot of the page: what the mouse is over, or what the page is for.
    const auto [title, line] = help();
    g.setColour (juce::Colours::white.withAlpha (0.1f));
    g.fillRect (kPad, kHelpY - 7, getWidth() - 2 * kPad, 1);
    text (g, title.toUpperCase(), float (kPad), float (kHelpY) + 4, 11, C::accent, juce::Justification::centredLeft, 700, 1);
    g.setFont (plex (12, 500));
    g.setColour (px::ui::colour::pale);
    g.drawFittedText (line, Rectangle<int> (kPad, kHelpY + 11, getWidth() - 2 * kPad, 30), juce::Justification::topLeft, 2, 0.9f);
}

} // namespace px::ui
