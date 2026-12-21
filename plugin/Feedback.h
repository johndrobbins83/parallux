#pragma once
// The beta's feedback form (Stage G, D-158): over the screen, from "Send Feedback..." in the presets
// menu. The tester says what kind it is, what they listen on and what happened; Write Email opens
// their email program, or Gmail where email links go to a browser (D-173), with all of it, and the build, host and settings that matter, addressed to
// Buff Terrier Audio, for them to read and send. Nothing is sent by the plugin.

#include "Checklist.h"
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

    // What the email says, and the links that open it: the email program's, and the same as a Gmail
    // draft in the browser. Some programs take no more than about 2,000 characters, so a long story
    // is cut short in a link; the setup never is, and the copy and the kept file are whole.
    juce::String message() const;
    juce::String subject() const;
    juce::String link() const;
    juce::String gmailLink() const;
    // The program Windows gives email links to, or empty if it will not say; and whether that is a
    // web browser. Given an email link, a browser shows an empty tab unless webmail was set up in
    // it, and Windows calls that a success (D-173).
    static juce::String emailProgram();
    static bool isBrowser (const juce::String& program);
    // Opened again: what was typed is still there, what was said about the last email is not.
    void reopened();
    // About the setup: build, host, system, rate, block, preset, crash reports waiting.
    juce::String setupLines() const;

    // For the tests.
    juce::ComboBox& kindBox() noexcept { return kind; }
    juce::ComboBox& setupBox() noexcept { return setup; }
    juce::TextEditor& words() noexcept { return what; }
    juce::Button& emailButton() noexcept { return email; }
    juce::Button& gmailButton() noexcept { return gmail; }
    juce::Button& copyButton() noexcept { return copy; }
    juce::Button& reportsButton() noexcept { return reports; }
    juce::Button& closeButton() noexcept { return close; }
    juce::Button& formTab() noexcept { return formButton; }
    juce::Button& checklistTab() noexcept { return listButton; }
    ::Checklist& checklist() noexcept { return list; }
    bool listing() const noexcept { return showingList; }
    // The form or the testers' checklist (D-187).
    void showList (bool);
    // Where a copy of each email written is kept: %APPDATA%\Parallux\Feedback.
    static juce::File keptFolder();

private:
    juce::String messageWith (const juce::String& words) const;
    juce::String linkFrom (const juce::String& upToSubject) const;
    void send (bool toGmail);
    void say (const juce::String&);
    ParalluxProcessor& proc;
    juce::ComboBox kind, setup;
    juce::TextEditor what;
    juce::TextButton email, gmail, copy, reports, close, formButton, listButton;
    ::Checklist list;
    bool showingList = false;
    void tabs();
    juce::String said;      // the two lines over the buttons once something is done
};
