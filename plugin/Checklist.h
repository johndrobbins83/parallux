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
    // New in beta 3.
    { "b3.envelope", "Draw an envelope",   "Envelopes page: over drums, put one on the reverb send, pick Pluck and drag its dots. Each hit should throw reverb, without clicks.", false },
    { "b3.four",     "Four at once",       "Envelopes page: put all four envelopes on different knobs. Anything that clicks, sticks or struggles?", false },
    { "b3.saved",    "Envelopes saved",    "Save a project with an envelope drawn, close your DAW and open it again. Is its shape the same?", false },
    { "b3.grains",   "Grains' own sends",  "L C R page: with Grains up, turn the three knobs under GRAINS. The grains should go to the reverb, the delay and the shimmer.", false },
    { "b3.eq",       "The EQ",             "EQ page: drag its dots while your sound plays. Is what you hear what the curve shows, on speakers and headphones, without clicks?", false },
    { "b3.update",   "Update notice",      "If you had beta 2: did a button say that a newer Parallux was out, and take you to the download page?", false },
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
