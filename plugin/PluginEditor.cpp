#include "PluginEditor.h"

ParalluxEditor::ParalluxEditor (ParalluxProcessor& p)
    : AudioProcessorEditor (&p), proc (p),
      axisAttachment (proc.state(), "macro.axis", axis)
{
    axis.setSliderStyle (juce::Slider::LinearVertical);
    axis.setTextBoxStyle (juce::Slider::TextBoxBelow, false, 90, 22);
    addAndMakeVisible (axis);

    title.setText ("PARALLUX", juce::dontSendNotification);
    title.setJustificationType (juce::Justification::centred);
    title.setFont (juce::FontOptions (28.0f, juce::Font::bold));
    addAndMakeVisible (title);

    subtitle.setText ("As Above So Below", juce::dontSendNotification);
    subtitle.setJustificationType (juce::Justification::centred);
    addAndMakeVisible (subtitle);

    note.setText ("Stage B: pass-through. Axis 0 is a null.", juce::dontSendNotification);
    note.setJustificationType (juce::Justification::centred);
    note.setFont (juce::FontOptions (12.0f));
    addAndMakeVisible (note);

    setSize (420, 320);
}

void ParalluxEditor::paint (juce::Graphics& g)
{
    g.fillAll (juce::Colour (0xff14161c));
}

void ParalluxEditor::resized()
{
    auto r = getLocalBounds().reduced (12);
    title.setBounds (r.removeFromTop (38));
    subtitle.setBounds (r.removeFromTop (22));
    note.setBounds (r.removeFromBottom (24));
    axis.setBounds (r.reduced (120, 10));
}
