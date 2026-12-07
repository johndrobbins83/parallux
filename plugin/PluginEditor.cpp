#include "PluginEditor.h"

ParalluxEditor::ParalluxEditor (ParalluxProcessor& p) : AudioProcessorEditor (&p)
{
    front = std::make_unique<px::ui::Console> (p);
    addAndMakeVisible (*front);
    setSize (px::ui::Console::width, px::ui::Console::height);
}

void ParalluxEditor::resized()
{
    if (front != nullptr) front->setBounds (getLocalBounds());
}
