#pragma once
// The beta's feedback form (Stage G, D-158): over the screen, from "Send Feedback..." in the presets
// menu. The tester says what kind it is, what they listen on and what happened; Write Email opens
// their email program with all of it, and the build, host and settings that matter, addressed to
// Buff Terrier Audio, for them to read and send. Nothing is sent by the plugin.

#include <juce_gui_basics/juce_gui_basics.h>

class ParalluxProcessor;

class Feedback final : public juce::Component
{
public:
    static constexpr const char* address = "buffterrieraudio@gmail.com";

    explicit Feedback (ParalluxProcessor&);
    std::function<void()> onClose;

    void paint (juce::Graphics&) override;
    void resized() override;
    std::unique_ptr<juce::AccessibilityHandler> createAccessibilityHandler() override;

    // What the email says, and the mailto: link that opens it (a body past what every email program
    // takes is cut short there; the copy and the kept file are whole).
    juce::String message() const;
    juce::String subject() const;
    static juce::String mailto (const juce::String& subject, const juce::String& body);
    // About the setup: build, host, system, rate, block, preset, crash reports waiting.
    juce::String setupLines() const;

    // For the tests.
    juce::ComboBox& kindBox() noexcept { return kind; }
    juce::ComboBox& setupBox() noexcept { return setup; }
    juce::TextEditor& words() noexcept { return what; }
    juce::Button& emailButton() noexcept { return email; }
    juce::Button& copyButton() noexcept { return copy; }
    juce::Button& reportsButton() noexcept { return reports; }
    juce::Button& closeButton() noexcept { return close; }
    // Where a copy of each email written is kept: %APPDATA%\Parallux\Feedback.
    static juce::File keptFolder();

private:
    void send();
    ParalluxProcessor& proc;
    juce::ComboBox kind, setup;
    juce::TextEditor what;
    juce::TextButton email, copy, reports, close;
    juce::String said;      // the line under the buttons once something is done
};
