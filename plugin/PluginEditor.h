#pragma once

#include "PluginProcessor.h"
#include "Console.h"

// The window: the front panel (Stage F-1b), and its drawer behind ADVANCED (step 4), where every
// control the panel does not show has its page. The listening editor that stood behind it until
// the drawer's pages were drawn is gone (step 4i, D-121). Every control carries its title, its
// one-line description and an accessibility handler (session rule 17).
//
// Its size (step 5d, D-130): 75% to 200% of the panel's own 1240 x 820, by the corner or the
// presets menu, always the same shape. The panel is laid out at its own size and shown scaled as
// one piece, so nothing moves against anything else; it is kept as the person's, not the project's.
class ParalluxEditor final : public juce::AudioProcessorEditor
{
public:
    explicit ParalluxEditor (ParalluxProcessor&);
    ~ParalluxEditor() override;

    void resized() override;
    // Tab shows where the keyboard is; Escape closes the welcome or the drawer (D-142).
    bool keyPressed (const juce::KeyPress&) override;

    bool frontShown() const noexcept { return front != nullptr && front->isVisible(); }
    px::ui::Console* frontPanel() noexcept { return front.get(); }

    // The size as a share of the panel's own (1 at 1240 x 820), and setting it, held to 0.75 to 2.
    float scale() const noexcept { return shownScale; }
    void setScale (float);

private:
    std::unique_ptr<px::ui::Console> front;
    juce::TooltipWindow tooltips { this, 400 };
    float shownScale = 1.0f;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (ParalluxEditor)
};
