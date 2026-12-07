#pragma once

#include "PluginProcessor.h"
#include "Console.h"

// The window: the front panel (Stage F-1b), and its drawer behind ADVANCED (step 4), where every
// control the panel does not show has its page. The listening editor that stood behind it until
// the drawer's pages were drawn is gone (step 4i, D-121). Every control carries its title, its
// one-line description and an accessibility handler (session rule 17).
class ParalluxEditor final : public juce::AudioProcessorEditor
{
public:
    explicit ParalluxEditor (ParalluxProcessor&);
    ~ParalluxEditor() override = default;

    void resized() override;

    bool frontShown() const noexcept { return front != nullptr && front->isVisible(); }
    px::ui::Console* frontPanel() noexcept { return front.get(); }

private:
    std::unique_ptr<px::ui::Console> front;
    juce::TooltipWindow tooltips { this, 400 };

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (ParalluxEditor)
};
