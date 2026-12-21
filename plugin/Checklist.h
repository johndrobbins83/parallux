#pragma once
// The testers' checklist (D-187): a tab of the feedback form. The checkpoints that matter in every
// beta, then those new in this one, each marked Works, Problem or Skipped. The marks are kept on
// this computer, across projects and builds, and go with every email; nothing is sent without the
// tester. A checkpoint is known by its id: reword its title freely, never reuse an id for another.

#include <juce_gui_basics/juce_gui_basics.h>
#include <functional>
#include <map>
#include <memory>
#include <vector>

namespace px::checklist {

struct Item { const char* id; const char* title; const char* how; bool everyBeta; };

// Every beta first, then this beta's own: replace those each beta, with new ids.
inline const Item kItems[] {
    { "load",       "Load it",             "Add Parallux to a track in your DAW and open its window.", true },
    { "land",       "Land is untouched",   "At Land with every knob at its default, switching Parallux on and off doesn't change the sound.", true },
    { "sweep",      "Sweep the Axis",      "Drag it from Heaven to Deep Sea and back while audio plays, slowly, then fast. Any clicks, jumps or dropouts?", true },
    { "earthwater", "Earth and Water",     "Try the Subterranean switch at the bottom of the Axis on a pad, a vocal and drums.", true },
    { "mono",       "Mono",                "Hold the correlation meter to hear the mono fold. Does anything vanish or go thin?", true },
    { "phones",     "Headphones",          "Listen to a few places on the Axis on headphones. Anything uncomfortable, too wide or lopsided?", true },
    { "presets",    "Presets",             "Go through the presets in your DAW's preset menu. Any that sound broken, far too loud or too quiet?", true },
    { "reopen",     "Save and reopen",     "Save a project with Parallux set up, close your DAW and open it again. Is it the same?", true },
    { "ab",         "A and B",             "Store two settings in A and B and switch between them while it plays.", true },
    { "automation", "Automation",          "Automate the Axis, or any knob, and play it back.", true },
    { "rand",       "Rand",                "Press Rand ten times. Anything unusable or harsh?", true },
    { "setup",      "Change the setup",    "Change the sample rate or the buffer size with the project open.", true },
    { "many",       "Many at once",        "Put Parallux on 8 or more tracks. Does the CPU or the audio struggle?", true },
    { "drawer",     "The Advanced drawer", "Open each page and turn a few knobs. Does each do what its name says?", true },
    // New in beta 2.
    { "b2.scoop",   "Scoop",               "Below page: on a pad or bells in Deep Sea, turn Scoop from 0 to full. The booming note should calm without the sound going thin.", false },
    { "b2.soften",  "Soften",              "Grains page: with Grains up on a long pad, take Soften from 0 to 40% and higher. Does the ticking go?", false },
    { "b2.octave",  "Octave and 7ths",     "Grains page: try Octave +1, -1 and Both, and the DOM7, MAJ7 and MIN7 scales.", false },
    { "b2.lcr",     "Delay and reverb",    "L C R page: each knob should be heard as soon as you turn it.", false },
    { "b2.update",  "Update notice",       "If a notice ever says a newer Parallux is out, does its button take you to the download page?", false },
};
inline constexpr int kCount = int (sizeof (kItems) / sizeof (kItems[0]));

enum class Mark { none = 0, works, problem, skipped };

} // namespace px::checklist

class Checklist final : public juce::Component
{
public:
    using Mark = px::checklist::Mark;

    Checklist();
    ~Checklist() override;

    // A checkpoint marked Problem: the form takes the tester to write about it.
    std::function<void (int)> onProblem;
    // Any mark changed.
    std::function<void()> onChange;

    Mark mark (int item) const;
    void setMark (int item, Mark);      // kept at once; the same mark again clears it
    int tried() const;
    // For the email: how far they are, and each mark by name.
    juce::String summary() const;

    // %APPDATA%\Parallux\Checklist.txt (on a Mac, in Application Support); the tests keep their own.
    static juce::File file();
    static void useFile (const juce::File&);

    void paint (juce::Graphics&) override;
    void resized() override;
    std::unique_ptr<juce::AccessibilityHandler> createAccessibilityHandler() override;

    // For the tests.
    juce::Button& button (int item, Mark);
    juce::Viewport& view() noexcept { return viewport; }

private:
    struct Row;
    void load();
    void save() const;
    std::map<juce::String, Mark> marks;
    juce::Viewport viewport;
    juce::Component content;
    std::vector<std::unique_ptr<juce::Component>> rows;     // headers and rows, top to bottom
    std::vector<Row*> itemRows;
};
