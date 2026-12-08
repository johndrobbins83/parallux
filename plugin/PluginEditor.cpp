#include "PluginEditor.h"
#include "ParamInfo.h"
#include "UserSettings.h"

namespace {
constexpr int W = px::ui::Console::width, H = px::ui::Console::height;
}

ParalluxEditor::ParalluxEditor (ParalluxProcessor& p) : AudioProcessorEditor (&p)
{
    // What was kept, read before the window has a size: making it resizable sizes it once already.
    const float kept = px::ui::windowScale();
    front = std::make_unique<px::ui::Console> (p);
    addAndMakeVisible (*front);
    // Any size from 75% to 200%, always the panel's own shape (D-130).
    setResizable (true, true);
    setResizeLimits (juce::roundToInt (W * px::ui::kSmallestScale), juce::roundToInt (H * px::ui::kSmallestScale),
                     juce::roundToInt (W * px::ui::kLargestScale), juce::roundToInt (H * px::ui::kLargestScale));
    if (auto* c = getConstrainer()) c->setFixedAspectRatio (double (W) / double (H));
    if (resizableCorner != nullptr)
    {
        resizableCorner->setTitle (px::param::windowSize.name);
        resizableCorner->setDescription (px::param::windowSize.description);
        resizableCorner->setHelpText (px::param::windowSize.description);
    }
    setScale (kept);
}

bool ParalluxEditor::keyPressed (const juce::KeyPress& k)
{
    if (front == nullptr) return false;
    if (k.getKeyCode() == juce::KeyPress::tabKey) { front->keyboardUsed(); return false; }   // and Tab moves on as usual
    if (k.getKeyCode() == juce::KeyPress::escapeKey) return front->escape();
    return false;
}

// What the person last had is kept for the next window they open.
ParalluxEditor::~ParalluxEditor() { px::ui::setWindowScale (shownScale); }

void ParalluxEditor::setScale (float s)
{
    s = juce::jlimit (px::ui::kSmallestScale, px::ui::kLargestScale, s);
    setSize (juce::roundToInt (float (W) * s), juce::roundToInt (float (H) * s));
}

void ParalluxEditor::resized()
{
    // The panel at its own size, shown at the window's: one scale for the whole of it.
    shownScale = juce::jlimit (px::ui::kSmallestScale, px::ui::kLargestScale, float (getWidth()) / float (W));
    px::ui::setWindowScale (shownScale, false);
    if (front != nullptr)
    {
        front->setBounds (0, 0, W, H);
        front->setTransform (juce::AffineTransform::scale (float (getWidth()) / float (W), float (getHeight()) / float (H)));
    }
    if (resizableCorner != nullptr) resizableCorner->toFront (false);
}
