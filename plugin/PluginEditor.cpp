#include "PluginEditor.h"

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
    : AudioProcessorEditor (&p), proc (p)
{
    namespace P = px::param;
    const auto rotary = juce::Slider::RotaryHorizontalVerticalDrag;

    setUp (axis, P::axis, juce::Slider::LinearVertical);
    setUp (width, P::width, rotary);
    setUp (decorr, P::decorr, rotary);
    setUp (haas, P::haas, rotary);
    setUp (widthMode, P::widthMode);
    setUp (bassMono, P::bassMono, rotary);
    setUp (corrGuard, P::corrGuard);
    setUp (ceiling, P::ceiling, rotary);
    setUp (inTrim, P::inTrim, rotary);
    setUp (outTrim, P::outTrim, rotary);
    setUp (mix, P::mix, rotary);

    title.setText ("PARALLUX", juce::dontSendNotification);
    title.setJustificationType (juce::Justification::centredLeft);
    title.setFont (juce::FontOptions (26.0f, juce::Font::bold));
    title.setColour (juce::Label::textColourId, kOrange);
    addAndMakeVisible (title);

    subtitle.setText ("As Above So Below  -  Phase 1 listening build: width, decorrelation, guard",
                      juce::dontSendNotification);
    subtitle.setJustificationType (juce::Justification::centredLeft);
    subtitle.setFont (juce::FontOptions (12.0f));
    subtitle.setColour (juce::Label::textColourId, kAmber);
    addAndMakeVisible (subtitle);

    setSize (720, 420);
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
    title.setBounds (head.removeFromTop (32));
    subtitle.setBounds (head);

    r.reduce (16, 12);
    auto axisCol = r.removeFromLeft (110);
    axisCol.removeFromTop (22);                       // room for the label above
    axis.slider.setBounds (axisCol);
    r.removeFromLeft (12);

    // Three rows: the widener, the guard stage, then levels.
    const int rowH = r.getHeight() / 3;
    auto place = [] (juce::Rectangle<int> row, std::initializer_list<juce::Component*> cs)
    {
        const int w = row.getWidth() / int (cs.size());
        for (auto* c : cs)
        {
            auto cell = row.removeFromLeft (w).reduced (8, 0);
            cell.removeFromTop (20);                  // label above
            if (dynamic_cast<juce::ComboBox*> (c) != nullptr)
                cell = cell.withSizeKeepingCentre (cell.getWidth(), 26);
            c->setBounds (cell);
        }
    };
    place (r.removeFromTop (rowH), { &widthMode.box, &width.slider, &decorr.slider, &haas.slider });
    place (r.removeFromTop (rowH), { &bassMono.slider, &corrGuard.box, &ceiling.slider });
    place (r,                      { &inTrim.slider, &outTrim.slider, &mix.slider });
}
