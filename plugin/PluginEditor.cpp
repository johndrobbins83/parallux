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
    setUp (fieldPage, P::pageField, Page::Field);
    setUp (roomPage, P::pageRoom, Page::Room);
    setUp (mixPage, P::pageMix, Page::Mix);
    setUp (texturePage, P::pageTexture, Page::Texture);
    setUp (granularPage, P::pageGranular, Page::Granular);
    setUp (envelopesPage, P::pageEnvelopes, Page::Envelopes);
    setUp (belowPage, P::pageBelow, Page::Below);
    landButton.setButtonText (P::land.name);
    landButton.setTitle (P::land.name);
    landButton.setDescription (P::land.description);
    landButton.setHelpText (P::land.description);
    landButton.setTooltip (P::land.description);
    landButton.setColour (juce::TextButton::buttonColourId, kDeep);
    landButton.setColour (juce::TextButton::textColourOffId, kCream);
    landButton.onClick = [this]
    {
        if (auto* a = proc.state().getParameter (px::param::axis.id))
        {
            a->beginChangeGesture();
            a->setValueNotifyingHost (a->convertTo0to1 (0.0f));
            a->endChangeGesture();
        }
    };
    addAndMakeVisible (landButton);
    randButton.setButtonText (P::rand.name);
    randButton.setTitle (P::rand.name);
    randButton.setDescription (P::rand.description);
    randButton.setHelpText (P::rand.description);
    randButton.setTooltip (P::rand.description);
    randButton.setColour (juce::TextButton::buttonColourId, kDeep);
    randButton.setColour (juce::TextButton::textColourOffId, kCream);
    randButton.onClick = [this] { proc.randomise (random); };
    addAndMakeVisible (randButton);
    setUp (keepLevel, P::keepLevel);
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
    setUp (parallel, P::parallel);
    // The front panel's macros (Stage F-1), here until the front panel itself is built.
    setUp (macroWidth, P::macroWidth, rotary);
    setUp (macroDepth, P::macroDepth, rotary);
    setUp (macroShimTex, P::macroShimTex, rotary);
    setUp (shine, P::shine, rotary);
    setUp (bright, P::bright, rotary);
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
    setUp (reverbL, P::reverbL, rotary);
    setUp (reverbC, P::reverbC, rotary);
    setUp (reverbR, P::reverbR, rotary);
    setUp (echoL, P::echoL, rotary);
    setUp (echoC, P::echoC, rotary);
    setUp (echoR, P::echoR, rotary);
    setUp (haloL, P::haloL, rotary);
    setUp (haloC, P::haloC, rotary);
    setUp (haloR, P::haloR, rotary);
    setUp (delaySync, P::delaySync);
    setUp (delayTime, P::delayTime);
    setUp (delayMs, P::delayMs, rotary);
    setUp (delayFeedback, P::delayFeedback, rotary);
    setUp (delayPing, P::delayPing, rotary);
    setUp (delayTone, P::delayTone, rotary);
    setUp (delayWidth, P::delayWidth, rotary);
    setUp (delayPan, P::delayPan, rotary);
    setUp (shimAmount, P::shimAmount, rotary);
    setUp (shimInterval, P::shimInterval);
    setUp (shimFeedback, P::shimFeedback, rotary);
    setUp (shimTone, P::shimTone, rotary);
    setUp (duckAmount, P::duckAmount, rotary);
    setUp (duckRelease, P::duckRelease, rotary);
    setUp (transAttack, P::transAttack, rotary);
    setUp (transSustain, P::transSustain, rotary);
    setUp (texType, P::texType);
    setUp (texLevel, P::texLevel, rotary);
    setUp (texBand, P::texBand);
    setUp (texWidth, P::texWidth, rotary);
    setUp (texPan, P::texPan, rotary);
    setUp (texDuck, P::texDuck, rotary);
    setUp (texStop, P::texStop, rotary);
    setUp (texFade, P::texFade, rotary);
    setUp (grainMix, P::grainMix, rotary);
    setUp (grainSize, P::grainSize, rotary);
    setUp (grainDensity, P::grainDensity, rotary);
    setUp (grainPitch, P::grainPitch, rotary);
    setUp (grainSpread, P::grainSpread, rotary);
    setUp (grainScale, P::grainScale);
    setUp (grainPosition, P::grainPosition, rotary);
    setUp (grainPan, P::grainPan, rotary);
    setUp (grainReverse, P::grainReverse, rotary);
    setUp (grainTiming, P::grainTiming, rotary);
    setUp (grainRoom, P::grainRoom, rotary);
    setUp (envTrigger, P::envTrigger);
    setUp (envSens, P::envSens, rotary);
    addAndMakeVisible (hitLight);
    const P::Info* envInfo[4][5] { { &P::envWidthAmt, &P::envWidthA, &P::envWidthD, &P::envWidthS, &P::envWidthR },
                                   { &P::envPanAmt,   &P::envPanA,   &P::envPanD,   &P::envPanS,   &P::envPanR },
                                   { &P::envDistAmt,  &P::envDistA,  &P::envDistD,  &P::envDistS,  &P::envDistR },
                                   { &P::envTexAmt,   &P::envTexA,   &P::envTexD,   &P::envTexS,   &P::envTexR } };
    for (int f = 0; f < 4; ++f)
        for (int k = 0; k < 5; ++k)
            setUp (envKnobs[f][k], *envInfo[f][k], rotary);
    setUp (grainShape, P::grainShape);
    setUp (grainFreeze, P::grainFreeze);
    setUp (belowAmount, P::belowAmount, rotary);
    setUp (belowMode, P::belowMode);
    setUp (belowCutoff, P::belowCutoff, rotary);
    setUp (belowSlope, P::belowSlope);
    setUp (belowReso, P::belowReso, rotary);
    setUp (belowWeight, P::belowWeight, rotary);
    setUp (belowWeightAt, P::belowWeightAt, rotary);
    setUp (belowNarrow, P::belowNarrow, rotary);
    setUp (belowRing, P::belowRing, rotary);
    setUp (belowRingAt, P::belowRingAt, rotary);
    setUp (belowWarble, P::belowWarble, rotary);
    setUp (belowWarbleRate, P::belowWarbleRate, rotary);
    setUp (belowSmear, P::belowSmear, rotary);
    setUp (belowRoom, P::belowRoom, rotary);
    setUp (belowDrive, P::belowDrive, rotary);
    setUp (belowEdge, P::belowEdge, rotary);
    setUp (belowTone, P::belowTone, rotary);
    setUp (belowPress, P::belowPress, rotary);
    setUp (belowWide, P::belowWide, rotary);
    setUp (belowChorus, P::belowChorus, rotary);
    setUp (belowChorusRate, P::belowChorusRate, rotary);
    setUp (belowVast, P::belowVast, rotary);
    setUp (belowVastTime, P::belowVastTime, rotary);
    setUp (belowDrift, P::belowDrift, rotary);
    setUp (belowDriftRate, P::belowDriftRate, rotary);
    setUp (belowSoft, P::belowSoft, rotary);
    setUp (belowLeak, P::belowLeak, rotary);
    setUp (belowBreathe, P::belowBreathe, rotary);
    setUp (belowBreatheRate, P::belowBreatheRate, rotary);

    title.setText ("PARALLUX", juce::dontSendNotification);
    title.setJustificationType (juce::Justification::centredLeft);
    title.setFont (juce::FontOptions (26.0f, juce::Font::bold));
    title.setColour (juce::Label::textColourId, kOrange);
    addAndMakeVisible (title);

    subtitle.setText ("As Above So Below  -  Phase 6 listening build: Hell, and the poles",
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

    // The Axis stays on both pages. The rest belong to one.
    for (auto* k : { &distLow, &dist, &distHigh, &air, &horizon, &sendLow, &send, &sendHigh, &spaceMix, &sizeA, &decayA,
                     &dampA, &preA, &sizeB, &decayB, &dampB, &preB, &link, &morph, &spacePan, &spaceWidth })
    {
        roomControls.push_back (&k->slider);
        roomControls.push_back (&k->label);
    }
    for (auto* k : { &reverbL, &reverbC, &reverbR, &echoL, &echoC, &echoR, &haloL, &haloC, &haloR, &delayMs, &delayFeedback, &delayPing, &delayTone, &delayWidth, &delayPan, &shimAmount, &shimFeedback, &shimTone,
                     &duckAmount, &duckRelease, &transAttack, &transSustain })
    {
        mixControls.push_back (&k->slider);
        mixControls.push_back (&k->label);
    }
    for (auto* m : { &delayTime, &delaySync, &shimInterval })
    {
        mixControls.push_back (&m->box);
        mixControls.push_back (&m->label);
    }
    for (auto* k : { &belowAmount, &belowCutoff, &belowReso, &belowWeight, &belowWeightAt, &belowNarrow, &belowRing, &belowRingAt, &belowWarble, &belowWarbleRate, &belowSmear, &belowRoom, &belowDrive, &belowEdge, &belowTone,
                     &belowPress, &belowWide, &belowChorus, &belowChorusRate, &belowVast, &belowVastTime, &belowDrift, &belowDriftRate,
                     &belowSoft, &belowLeak, &belowBreathe, &belowBreatheRate })
    {
        belowControls.push_back (&k->slider);
        belowControls.push_back (&k->label);
    }
    for (auto* m : { &belowMode, &belowSlope })
    {
        belowControls.push_back (&m->box);
        belowControls.push_back (&m->label);
    }
    for (auto* k : { &texLevel, &texWidth, &texPan, &texDuck, &texStop, &texFade })
    {
        textureControls.push_back (&k->slider);
        textureControls.push_back (&k->label);
    }
    for (auto* m : { &texType, &texBand })
    {
        textureControls.push_back (&m->box);
        textureControls.push_back (&m->label);
    }
    for (auto* k : { &grainMix, &grainSize, &grainDensity, &grainPitch, &grainSpread, &grainPosition, &grainPan, &grainReverse, &grainTiming, &grainRoom })
    {
        granularControls.push_back (&k->slider);
        granularControls.push_back (&k->label);
    }
    for (auto* m : { &grainScale, &grainFreeze, &grainShape })
    {
        granularControls.push_back (&m->box);
        granularControls.push_back (&m->label);
    }
    for (auto& f : envKnobs)
        for (auto& k : f)
        {
            envelopeControls.push_back (&k.slider);
            envelopeControls.push_back (&k.label);
        }
    envelopeControls.push_back (&envSens.slider);
    envelopeControls.push_back (&envSens.label);
    envelopeControls.push_back (&envTrigger.box);
    envelopeControls.push_back (&envTrigger.label);
    envelopeControls.push_back (&hitLight);
    for (auto* c : getChildren())
    {
        const bool control = dynamic_cast<juce::Slider*> (c) != nullptr || dynamic_cast<juce::ComboBox*> (c) != nullptr;
        auto* l = dynamic_cast<juce::Label*> (c);
        auto* of = l != nullptr ? l->getAttachedComponent() : nullptr;
        // The Axis and Keep Level under it are on every page.
        if ((control || of != nullptr) && c != &axis.slider && c != &axis.label
            && c != &keepLevel.box && c != &keepLevel.label
            && std::find (roomControls.begin(), roomControls.end(), c) == roomControls.end()
            && std::find (mixControls.begin(), mixControls.end(), c) == mixControls.end()
            && std::find (textureControls.begin(), textureControls.end(), c) == textureControls.end()
            && std::find (granularControls.begin(), granularControls.end(), c) == granularControls.end()
            && std::find (envelopeControls.begin(), envelopeControls.end(), c) == envelopeControls.end()
            && std::find (belowControls.begin(), belowControls.end(), c) == belowControls.end())
            fieldControls.push_back (c);
    }

    linkWatch = std::make_unique<juce::ParameterAttachment> (*p.state().getParameter (P::link.id),
                    [this] (float v) { showLink (v >= 100.0f); });
    linkWatch->sendInitialUpdate();
    syncWatch = std::make_unique<juce::ParameterAttachment> (*p.state().getParameter (P::delaySync.id),
                    [this] (float v) { showSync (v > 0.5f); });
    syncWatch->sendInitialUpdate();

    setSize (940, 828);
    showPage (Page::Field);

    frontButton.setButtonText (P::frontPanel.name);
    frontButton.setTitle (P::frontPanel.name);
    frontButton.setDescription (P::frontPanel.description);
    frontButton.setHelpText (P::frontPanel.description);
    frontButton.setTooltip (P::frontPanel.description);
    frontButton.setColour (juce::TextButton::buttonColourId, kRust);
    frontButton.setColour (juce::TextButton::textColourOffId, kCream);
    frontButton.onClick = [this] { showFront (true); };
    addAndMakeVisible (frontButton);
    front = std::make_unique<px::ui::Console> (p);
    front->onAdvanced = [this] { showFront (false); };
    addChildComponent (*front);
    showFront (true);
}

void ParalluxEditor::showFront (bool on)
{
    if (on == frontShown()) return;
    if (on)
    {
        // Everything else out of sight, and out of the keyboard's and a screen reader's way.
        behind.clear();
        for (auto* c : getChildren())
            if (c != front.get() && c->isVisible()) { behind.push_back (c); c->setVisible (false); }
        front->setVisible (true);
        front->toFront (true);
        setSize (px::ui::Console::width, px::ui::Console::height);
    }
    else
    {
        front->setVisible (false);
        for (auto& c : behind) if (c != nullptr) c->setVisible (true);
        behind.clear();
        setSize (940, 828);
    }
    resized();
}

// A page that is not shown is not there for the keyboard or a screen reader.
void ParalluxEditor::showPage (Page page)
{
    for (auto* c : fieldControls) c->setVisible (page == Page::Field);
    for (auto* c : roomControls) c->setVisible (page == Page::Room);
    for (auto* c : mixControls) c->setVisible (page == Page::Mix);
    for (auto* c : textureControls) c->setVisible (page == Page::Texture);
    for (auto* c : granularControls) c->setVisible (page == Page::Granular);
    for (auto* c : envelopeControls) c->setVisible (page == Page::Envelopes);
    for (auto* c : belowControls) c->setVisible (page == Page::Below);
    fieldPage.setToggleState (page == Page::Field, juce::dontSendNotification);
    roomPage.setToggleState (page == Page::Room, juce::dontSendNotification);
    mixPage.setToggleState (page == Page::Mix, juce::dontSendNotification);
    texturePage.setToggleState (page == Page::Texture, juce::dontSendNotification);
    granularPage.setToggleState (page == Page::Granular, juce::dontSendNotification);
    envelopesPage.setToggleState (page == Page::Envelopes, juce::dontSendNotification);
    belowPage.setToggleState (page == Page::Below, juce::dontSendNotification);
}

// Synced, the delay goes by its note; free, by its milliseconds.
void ParalluxEditor::showSync (bool synced)
{
    delayMs.slider.setAlpha (synced ? 0.35f : 1.0f);
    delayMs.label.setAlpha (synced ? 0.5f : 1.0f);
    delayTime.box.setAlpha (synced ? 1.0f : 0.35f);
    delayTime.label.setAlpha (synced ? 1.0f : 0.5f);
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

void ParalluxEditor::setUp (juce::TextButton& b, const px::param::Info& info, Page page)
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
    b.onClick = [this, page] { showPage (page); };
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
    if (front != nullptr)
    {
        // Out of the way when hidden, so nothing behind it is covered.
        front->setBounds (frontShown() ? getLocalBounds() : juce::Rectangle<int>());
        if (frontShown()) return;
    }
    auto r = getLocalBounds();
    auto head = r.removeFromTop (64).reduced (16, 6);
    meters.setBounds (head.removeFromRight (560));
    title.setBounds (head.removeFromTop (32));
    frontButton.setBounds (head.removeFromRight (110).withTrimmedRight (8));
    subtitle.setBounds (head);

    r.reduce (16, 10);
    auto pictures = r.removeFromTop (190);
    field.setBounds (pictures.removeFromRight (290));
    pictures.removeFromRight (8);
    bands.setBounds (pictures);
    r.removeFromTop (6);
    auto axisCol = r.removeFromLeft (110);
    axisCol.removeFromTop (26);                       // room for the label above
    keepLevel.box.setBounds (axisCol.removeFromBottom (24).reduced (8, 0));
    axisCol.removeFromBottom (28);                    // its label, above it
    landButton.setBounds (axisCol.removeFromBottom (28).reduced (8, 0));
    axisCol.removeFromBottom (6);
    randButton.setBounds (axisCol.removeFromBottom (28).reduced (8, 0));
    axisCol.removeFromBottom (6);
    axis.slider.setBounds (axisCol);
    r.removeFromLeft (12);
    auto tabs = r.removeFromTop (28).withTrimmedLeft (8);
    fieldPage.setBounds (tabs.removeFromLeft (72).reduced (0, 2));
    tabs.removeFromLeft (6);
    roomPage.setBounds (tabs.removeFromLeft (148).reduced (0, 2));
    tabs.removeFromLeft (6);
    mixPage.setBounds (tabs.removeFromLeft (140).reduced (0, 2));
    tabs.removeFromLeft (6);
    texturePage.setBounds (tabs.removeFromLeft (80).reduced (0, 2));
    tabs.removeFromLeft (6);
    granularPage.setBounds (tabs.removeFromLeft (88).reduced (0, 2));
    tabs.removeFromLeft (6);
    envelopesPage.setBounds (tabs.removeFromLeft (96).reduced (0, 2));
    tabs.removeFromLeft (6);
    belowPage.setBounds (tabs.reduced (0, 2));

    // Five rows on each page. Field: the mode and crossovers, the bands, where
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
    // What each sends, by left, centre and right; the delay; the shimmer.
    q = r;
    place (q.removeFromTop (rowH), { &reverbL.slider, &reverbC.slider, &reverbR.slider, &duckAmount.slider, &duckRelease.slider });
    place (q.removeFromTop (rowH), { &echoL.slider, &echoC.slider, &echoR.slider, &transAttack.slider, &transSustain.slider });
    place (q.removeFromTop (rowH), { &haloL.slider, &haloC.slider, &haloR.slider });
    place (q.removeFromTop (rowH), { &delaySync.box, &delayTime.box, &delayMs.slider, &delayFeedback.slider,
                                     &delayPing.slider, &delayTone.slider, &delayWidth.slider, &delayPan.slider });
    place (q,                      { &shimAmount.slider, &shimInterval.box, &shimFeedback.slider, &shimTone.slider });
    // The texture field: what it is, how loud and where; then when it gives way and stops.
    q = r;
    place (q.removeFromTop (rowH), { &texType.box, &texLevel.slider, &texBand.box, &texWidth.slider, &texPan.slider });
    place (q.removeFromTop (rowH), { &texDuck.slider, &texStop.slider, &texFade.slider });
    // The granular cloud: how loud, how big, how many, and their pitch; then where from, where to, and how.
    q = r;
    place (q.removeFromTop (rowH), { &grainMix.slider, &grainSize.slider, &grainDensity.slider, &grainPitch.slider, &grainSpread.slider, &grainScale.box });
    place (q.removeFromTop (rowH), { &grainPosition.slider, &grainPan.slider, &grainReverse.slider, &grainTiming.slider, &grainShape.box, &grainFreeze.box });
    // Then where it goes: into the room (D-94), in the first column.
    place (q.removeFromTop (rowH).removeFromLeft (q.getWidth() / 6), { &grainRoom.slider });
    // The field envelopes: what starts them and the light; then a row for each field, its amount
    // and its four times.
    q = r;
    {
        auto top = q.removeFromTop (rowH);
        const int w = top.getWidth() / 5;
        place (top.removeFromLeft (w), { &envTrigger.box });
        place (top.removeFromLeft (w), { &envSens.slider });
        hitLight.setBounds (top.removeFromLeft (w).reduced (8, 0));
    }
    for (auto& f : envKnobs)
        place (q.removeFromTop (rowH), { &f[0].slider, &f[1].slider, &f[2].slider, &f[3].slider, &f[4].slider });
    // Below: the place and how far, the low-pass and the press; the body; what moves; the water; the drive.
    q = r;
    place (q.removeFromTop (rowH), { &belowMode.box, &belowAmount.slider, &belowPress.slider, &belowDrive.slider, &belowEdge.slider, &belowTone.slider });
    place (q.removeFromTop (rowH), { &belowCutoff.slider, &belowSlope.box, &belowReso.slider, &belowNarrow.slider,
                                     &belowBreathe.slider, &belowBreatheRate.slider });
    place (q.removeFromTop (rowH), { &belowWeight.slider, &belowWeightAt.slider, &belowRing.slider, &belowRingAt.slider,
                                     &belowSoft.slider, &belowLeak.slider });
    place (q.removeFromTop (rowH), { &belowWarble.slider, &belowWarbleRate.slider, &belowSmear.slider, &belowRoom.slider, &belowWide.slider });
    place (q,                      { &belowDrift.slider, &belowDriftRate.slider, &belowChorus.slider, &belowChorusRate.slider,
                                     &belowVast.slider, &belowVastTime.slider });
    place (r.removeFromTop (rowH), { &widthMode.box, &solo.box, &haas.slider, &lowMid.slider, &midHigh.slider });
    place (r.removeFromTop (rowH), { &widthLow.slider, &width.slider, &widthHigh.slider,
                                     &decorrLow.slider, &decorr.slider, &decorrHigh.slider });
    place (r.removeFromTop (rowH), { &panLow.slider, &pan.slider, &panHigh.slider,
                                     &depthLow.slider, &depth.slider, &depthHigh.slider });
    place (r.removeFromTop (rowH), { &lfoSync.box, &lfoRate.box, &lfoHz.slider, &lfoShape.box,
                                     &macroWidth.slider, &macroDepth.slider, &macroShimTex.slider, &shine.slider, &bright.slider });
    place (r,                      { &bassMono.slider, &corrGuard.box, &ceiling.slider,
                                     &inTrim.slider, &outTrim.slider, &mix.slider, &parallel.box });
}
