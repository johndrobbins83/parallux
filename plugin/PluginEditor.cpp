#include "PluginEditor.h"

#include <algorithm>

namespace {
// House ramp, D-23 (design/logo/pal.py).
const juce::Colour kVoid   { 0xff120c0a };
const juce::Colour kDeep   { 0xff22150f };
const juce::Colour kRust   { 0xff683618 };
const juce::Colour kOrange { 0xffe87c26 };
const juce::Colour kAmber  { 0xfff8aa48 };
const juce::Colour kCream  { 0xfffce2ba };
}

ParalluxEditor::ParalluxEditor (ParalluxProcessor& p)
    : AudioProcessorEditor (&p), proc (p), bands (p), field (p), meters (p)
{
    namespace P = px::param;
    const auto rotary = juce::Slider::RotaryHorizontalVerticalDrag;

    setUp (axis, P::axis, juce::Slider::LinearVertical);
    addAndMakeVisible (bands);
    addAndMakeVisible (field);
    addAndMakeVisible (meters);
    setUp (fieldPage, P::pageField, false);
    setUp (roomPage, P::pageRoom, true);
    // In the order the keyboard and a screen reader move through them.
    setUp (widthMode, P::widthMode);
    setUp (solo, P::solo);
    setUp (haas, P::haas, rotary);
    setUp (lowMid, P::lowMid, rotary);
    setUp (midHigh, P::midHigh, rotary);
    setUp (widthLow, P::widthLow, rotary);
    setUp (width, P::width, rotary);
    setUp (widthHigh, P::widthHigh, rotary);
    setUp (decorrLow, P::decorrLow, rotary);
    setUp (decorr, P::decorr, rotary);
    setUp (decorrHigh, P::decorrHigh, rotary);
    setUp (panLow, P::panLow, rotary);
    setUp (pan, P::pan, rotary);
    setUp (panHigh, P::panHigh, rotary);
    setUp (depthLow, P::depthLow, rotary);
    setUp (depth, P::depth, rotary);
    setUp (depthHigh, P::depthHigh, rotary);
    setUp (lfoSync, P::lfoSync);
    setUp (lfoRate, P::lfoRate);
    setUp (lfoHz, P::lfoHz, rotary);
    setUp (lfoShape, P::lfoShape);
    setUp (bassMono, P::bassMono, rotary);
    setUp (corrGuard, P::corrGuard);
    setUp (ceiling, P::ceiling, rotary);
    setUp (inTrim, P::inTrim, rotary);
    setUp (outTrim, P::outTrim, rotary);
    setUp (mix, P::mix, rotary);
    setUp (distLow, P::distLow, rotary);
    setUp (dist, P::dist, rotary);
    setUp (distHigh, P::distHigh, rotary);
    setUp (air, P::air, rotary);
    setUp (horizon, P::horizon, rotary);
    setUp (sendLow, P::sendLow, rotary);
    setUp (send, P::send, rotary);
    setUp (sendHigh, P::sendHigh, rotary);
    setUp (spaceMix, P::spaceMix, rotary);
    setUp (sizeA, P::sizeA, rotary);
    setUp (decayA, P::decayA, rotary);
    setUp (dampA, P::dampA, rotary);
    setUp (preA, P::preA, rotary);
    setUp (sizeB, P::sizeB, rotary);
    setUp (decayB, P::decayB, rotary);
    setUp (dampB, P::dampB, rotary);
    setUp (preB, P::preB, rotary);
    setUp (link, P::link, rotary);
    setUp (morph, P::morph, rotary);
    setUp (spacePan, P::spacePan, rotary);
    setUp (spaceWidth, P::spaceWidth, rotary);

    title.setText ("PARALLUX", juce::dontSendNotification);
    title.setJustificationType (juce::Justification::centredLeft);
    title.setFont (juce::FontOptions (26.0f, juce::Font::bold));
    title.setColour (juce::Label::textColourId, kOrange);
    addAndMakeVisible (title);

    subtitle.setText ("As Above So Below  -  Phase 3 listening build: distance to the horizon",
                      juce::dontSendNotification);
    subtitle.setJustificationType (juce::Justification::centredLeft);
    subtitle.setFont (juce::FontOptions (12.0f));
    subtitle.setColour (juce::Label::textColourId, kAmber);
    addAndMakeVisible (subtitle);

    bands.onFocus = [this] (int band) { showFocus (band); };
    showFocus (bands.focusedBand());

    // Faint, not disabled: they can still be set ahead of switching to Ultra.
    modeWatch = std::make_unique<juce::ParameterAttachment> (*p.state().getParameter (P::widthMode.id),
                    [this] (float v) { showMode (juce::roundToInt (v) == int (px::WidthMode::Ultra)); });
    modeWatch->sendInitialUpdate();
    axis.slider.setAlpha (0.35f);
    axis.label.setAlpha (0.5f);
    axis.label.setText ("Axis (later)", juce::dontSendNotification);

    // The Axis stays on both pages. The rest belong to one.
    for (auto* k : { &distLow, &dist, &distHigh, &air, &horizon, &sendLow, &send, &sendHigh, &spaceMix, &sizeA, &decayA,
                     &dampA, &preA, &sizeB, &decayB, &dampB, &preB, &link, &morph, &spacePan, &spaceWidth })
    {
        roomControls.push_back (&k->slider);
        roomControls.push_back (&k->label);
    }
    for (auto* c : getChildren())
    {
        const bool control = dynamic_cast<juce::Slider*> (c) != nullptr || dynamic_cast<juce::ComboBox*> (c) != nullptr;
        auto* l = dynamic_cast<juce::Label*> (c);
        auto* of = l != nullptr ? l->getAttachedComponent() : nullptr;
        if ((control || of != nullptr) && c != &axis.slider && c != &axis.label
            && std::find (roomControls.begin(), roomControls.end(), c) == roomControls.end())
            fieldControls.push_back (c);
    }

    linkWatch = std::make_unique<juce::ParameterAttachment> (*p.state().getParameter (P::link.id),
                    [this] (float v) { showLink (v >= 100.0f); });
    linkWatch->sendInitialUpdate();

    setSize (940, 828);
    showPage (false);
}

// A page that is not shown is not there for the keyboard or a screen reader.
void ParalluxEditor::showPage (bool room)
{
    for (auto* c : fieldControls) c->setVisible (! room);
    for (auto* c : roomControls) c->setVisible (room);
    fieldPage.setToggleState (! room, juce::dontSendNotification);
    roomPage.setToggleState (room, juce::dontSendNotification);
}

// Fully linked, room B is room A and its own controls do nothing.
void ParalluxEditor::showLink (bool linked)
{
    for (auto* k : { &sizeB, &decayB, &dampB, &preB })
    {
        k->slider.setAlpha (linked ? 0.35f : 1.0f);
        k->label.setAlpha (linked ? 0.5f : 1.0f);
    }
}

void ParalluxEditor::setUp (juce::TextButton& b, const px::param::Info& info, bool room)
{
    b.setButtonText (info.name);
    b.setTitle (info.name);
    b.setDescription (info.description);
    b.setHelpText (info.description);
    b.setTooltip (info.description);
    b.setColour (juce::TextButton::buttonColourId, kDeep);
    b.setColour (juce::TextButton::buttonOnColourId, kRust);
    b.setColour (juce::TextButton::textColourOffId, kCream);
    b.setColour (juce::TextButton::textColourOnId, kAmber);
    b.setClickingTogglesState (false);
    b.onClick = [this, room] { showPage (room); };
    addAndMakeVisible (b);
}

// Decorrelation and Haas act in Ultra alone.
void ParalluxEditor::showMode (bool ultra)
{
    for (auto* k : { &decorrLow, &decorr, &decorrHigh, &haas })
    {
        k->slider.setAlpha (ultra ? 1.0f : 0.35f);
        k->label.setAlpha (ultra ? 1.0f : 0.5f);
    }
}

// The focused band's own controls stand out from the other two bands'.
void ParalluxEditor::showFocus (int band)
{
    Knob* const own[3][6] { { &widthLow, &decorrLow, &panLow, &depthLow, &distLow, &sendLow },
                            { &width, &decorr, &pan, &depth, &dist, &send },
                            { &widthHigh, &decorrHigh, &panHigh, &depthHigh, &distHigh, &sendHigh } };
    for (int b = 0; b < 3; ++b)
        for (auto* k : own[b])
            k->label.setColour (juce::Label::textColourId, b == band ? BandEditor::bandColour (b) : kCream);
}

void ParalluxEditor::setUp (Knob& k, const px::param::Info& info, juce::Slider::SliderStyle style)
{
    k.slider.setSliderStyle (style);
    k.slider.setTextBoxStyle (juce::Slider::TextBoxBelow, false, 84, 20);
    k.slider.setTitle (info.name);
    k.slider.setDescription (info.description);
    k.slider.setHelpText (info.description);
    k.slider.setTooltip (info.description);
    k.slider.setColour (juce::Slider::rotarySliderFillColourId, kOrange);
    k.slider.setColour (juce::Slider::rotarySliderOutlineColourId, kRust);
    k.slider.setColour (juce::Slider::thumbColourId, kAmber);
    k.slider.setColour (juce::Slider::trackColourId, kOrange);
    k.slider.setColour (juce::Slider::backgroundColourId, kRust);
    k.slider.setColour (juce::Slider::textBoxTextColourId, kCream);
    k.slider.setColour (juce::Slider::textBoxOutlineColourId, juce::Colours::transparentBlack);
    k.attachment = std::make_unique<APVTS::SliderAttachment> (proc.state(), info.id, k.slider);
    addAndMakeVisible (k.slider);

    k.label.setText (info.name, juce::dontSendNotification);
    k.label.setJustificationType (juce::Justification::centred);
    k.label.setColour (juce::Label::textColourId, kCream);
    k.label.attachToComponent (&k.slider, false);
    addAndMakeVisible (k.label);
}

void ParalluxEditor::setUp (Menu& m, const px::param::Info& info)
{
    if (auto* c = dynamic_cast<juce::AudioParameterChoice*> (proc.state().getParameter (info.id)))
        m.box.addItemList (c->choices, 1);
    m.box.setTitle (info.name);
    m.box.setDescription (info.description);
    m.box.setHelpText (info.description);
    m.box.setTooltip (info.description);
    m.box.setColour (juce::ComboBox::backgroundColourId, kDeep);
    m.box.setColour (juce::ComboBox::outlineColourId, kRust);
    m.box.setColour (juce::ComboBox::textColourId, kCream);
    m.box.setColour (juce::ComboBox::arrowColourId, kOrange);
    m.attachment = std::make_unique<APVTS::ComboBoxAttachment> (proc.state(), info.id, m.box);
    addAndMakeVisible (m.box);

    m.label.setText (info.name, juce::dontSendNotification);
    m.label.setJustificationType (juce::Justification::centred);
    m.label.setColour (juce::Label::textColourId, kCream);
    m.label.attachToComponent (&m.box, false);
    addAndMakeVisible (m.label);
}

void ParalluxEditor::paint (juce::Graphics& g)
{
    g.fillAll (kVoid);
    g.setColour (kDeep);
    g.fillRect (getLocalBounds().removeFromTop (64));
}

void ParalluxEditor::resized()
{
    auto r = getLocalBounds();
    auto head = r.removeFromTop (64).reduced (16, 6);
    meters.setBounds (head.removeFromRight (560));
    title.setBounds (head.removeFromTop (32));
    subtitle.setBounds (head);

    r.reduce (16, 10);
    auto pictures = r.removeFromTop (190);
    field.setBounds (pictures.removeFromRight (290));
    pictures.removeFromRight (8);
    bands.setBounds (pictures);
    r.removeFromTop (6);
    auto axisCol = r.removeFromLeft (110);
    axisCol.removeFromTop (26);                       // room for the label above
    axis.slider.setBounds (axisCol);
    r.removeFromLeft (12);
    auto tabs = r.removeFromTop (28).removeFromLeft (330).withTrimmedLeft (8);
    fieldPage.setBounds (tabs.removeFromLeft (120).reduced (0, 2));
    tabs.removeFromLeft (8);
    roomPage.setBounds (tabs.reduced (0, 2));

    // Five rows on either page. Field: the mode and crossovers, the bands, where
    // the bands sit, the auto-pan, then guard and levels. Room: distance, what is
    // sent, room A, room B, then how the two are heard.
    const int rowH = r.getHeight() / 5;
    auto place = [] (juce::Rectangle<int> row, std::initializer_list<juce::Component*> cs)
    {
        const int w = row.getWidth() / int (cs.size());
        for (auto* c : cs)
        {
            auto cell = row.removeFromLeft (w).reduced (8, 0);
            cell.removeFromTop (26);                  // label above
            if (dynamic_cast<juce::ComboBox*> (c) != nullptr)
                cell = cell.withSizeKeepingCentre (cell.getWidth(), 26);
            c->setBounds (cell);
        }
    };
    auto q = r;
    place (q.removeFromTop (rowH), { &distLow.slider, &dist.slider, &distHigh.slider, &horizon.slider, &air.slider });
    place (q.removeFromTop (rowH), { &sendLow.slider, &send.slider, &sendHigh.slider, &spaceMix.slider });
    place (q.removeFromTop (rowH), { &sizeA.slider, &decayA.slider, &dampA.slider, &preA.slider });
    place (q.removeFromTop (rowH), { &sizeB.slider, &decayB.slider, &dampB.slider, &preB.slider });
    place (q,                      { &link.slider, &morph.slider, &spacePan.slider, &spaceWidth.slider });
    place (r.removeFromTop (rowH), { &widthMode.box, &solo.box, &haas.slider, &lowMid.slider, &midHigh.slider });
    place (r.removeFromTop (rowH), { &widthLow.slider, &width.slider, &widthHigh.slider,
                                     &decorrLow.slider, &decorr.slider, &decorrHigh.slider });
    place (r.removeFromTop (rowH), { &panLow.slider, &pan.slider, &panHigh.slider,
                                     &depthLow.slider, &depth.slider, &depthHigh.slider });
    place (r.removeFromTop (rowH), { &lfoSync.box, &lfoRate.box, &lfoHz.slider, &lfoShape.box });
    place (r,                      { &bassMono.slider, &corrGuard.box, &ceiling.slider,
                                     &inTrim.slider, &outTrim.slider, &mix.slider });
}
