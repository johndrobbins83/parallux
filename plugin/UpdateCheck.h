#pragma once
// The update notice (D-181): about once a day, while a window is open, Parallux reads one small text
// file from Buff Terrier Audio's website, whose first line is the newest version ("0.9.0 beta 3"). If
// that is newer than this build, the front panel shows a button that opens the testers' page. Nothing
// is downloaded or installed, and nothing about the person, their computer or their music is put in
// the request. Check for Updates, in the presets menu, turns it off; off, it never goes online.
//
// The file can only name a version: the page the button opens is fixed here, so nobody who changed
// the file could send testers anywhere else.

#include <juce_core/juce_core.h>
#include <atomic>

namespace px::ui {

// A version as testers see it, as numbers: "0.9.0 beta 3" is 0, 9, 0, 3. A release, with no label,
// is newer than its betas. Anything else (a web page, an error message) is not valid.
struct Version
{
    int part[4] {};
    bool valid = false;
    static Version read (const juce::String& line);
    bool newerThan (const Version&) const;
};

// One for all the windows this process has open (a juce::SharedResourcePointer), made with the first
// and gone with the last: its thread never outlives the plugin's code.
class UpdateCheck final : private juce::Thread
{
public:
    static constexpr const char* file = "https://www.buffterrieraudio.com/parallux-version.txt";
    static constexpr const char* page = "https://www.buffterrieraudio.com/testers/";

    UpdateCheck();
    ~UpdateCheck() override;

    // Message thread. Looks if it is switched on, the welcome has been read, and a day has gone by.
    void lookIfDue();
    // Message thread: takes in what the thread found, if it has finished. True when it just did.
    bool collect();
    // Stops a look under way, without waiting for the website.
    void stop();

    // Whether a look is due, given the last one's time; a clock put back counts as due.
    static bool due (juce::int64 last, juce::int64 now);
    // The newer version there is, as the website writes it, or empty: none, or switched off.
    static juce::String available();

    // For the tests: look at this address now, whatever the settings say.
    void look (const juce::String& address);

private:
    void run() override;
    juce::String address, found;        // found: read on the message thread once finished is set
    std::atomic<bool> finished { false };
    juce::CriticalSection streamLock;
    juce::WebInputStream* stream = nullptr;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (UpdateCheck)
};

} // namespace px::ui
