#include "UpdateCheck.h"
#include "CrashLog.h"
#include "UserSettings.h"

#include <limits>

namespace px::ui {

namespace {
constexpr juce::int64 kHour = 60 * 60 * 1000, kDay = 24 * kHour;
constexpr int kTimeout = 8000, kMostBytes = 256;
}

Version Version::read (const juce::String& line)
{
    // Exactly "1.2.3" or "1.2.3 beta 4": digits, at most four to a number.
    Version v;
    auto words = juce::StringArray::fromTokens (line.trim(), " ", "");
    if (words.size() != 1 && ! (words.size() == 3 && words[1] == "beta")) return v;
    auto numbers = juce::StringArray::fromTokens (words[0], ".", "");
    if (numbers.size() != 3) return v;
    if (words.size() == 3) numbers.add (words[2]);
    for (int i = 0; i < numbers.size(); ++i)
    {
        const auto& n = numbers[i];
        if (n.isEmpty() || n.length() > 4 || ! n.containsOnly ("0123456789")) return v;
        v.part[i] = n.getIntValue();
    }
    if (numbers.size() == 3) v.part[3] = std::numeric_limits<int>::max();
    v.valid = true;
    return v;
}

bool Version::newerThan (const Version& o) const
{
    if (! valid || ! o.valid) return false;
    for (int i = 0; i < 4; ++i)
        if (part[i] != o.part[i]) return part[i] > o.part[i];
    return false;
}

UpdateCheck::UpdateCheck() : juce::Thread ("Parallux update check") {}
UpdateCheck::~UpdateCheck() { stop(); }

bool UpdateCheck::due (juce::int64 last, juce::int64 now) { return last <= 0 || now < last || now - last >= kDay; }

juce::String UpdateCheck::available()
{
    if (! checkForUpdates()) return {};
    const auto newest = newestVersion();
    return Version::read (newest).newerThan (Version::read (px::crashlog::label())) ? newest : juce::String();
}

void UpdateCheck::lookIfDue()
{
    const auto now = juce::Time::currentTimeMillis();
    if (settingsInMemory() || ! checkForUpdates() || ! welcomeSeen() || isThreadRunning() || ! due (lastUpdateCheck(), now)) return;
    // Written down before looking, so another host opened meanwhile does not look as well.
    setLastUpdateCheck (now);
    look (file);
}

void UpdateCheck::look (const juce::String& where)
{
    stop();
    address = where;
    found.clear();
    finished = false;
    startThread (juce::Thread::Priority::low);
}

void UpdateCheck::stop()
{
    signalThreadShouldExit();
    {
        const juce::ScopedLock l (streamLock);
        if (stream != nullptr) stream->cancel();
    }
    waitForThreadToExit (-1);
}

bool UpdateCheck::collect()
{
    if (! finished.exchange (false)) return false;
    if (Version::read (found).valid) setNewestVersion (found);
    // No answer (offline, say), or not a version: another look in an hour, not a day.
    else setLastUpdateCheck (juce::Time::currentTimeMillis() - kDay + kHour);
    return true;
}

void UpdateCheck::run()
{
    juce::WebInputStream in (juce::URL (address), false);
    // No redirects: the file is where it says or it is not there.
    in.withConnectionTimeout (kTimeout).withNumRedirectsToFollow (0).withExtraHeaders ("User-Agent: Parallux");
    {
        const juce::ScopedLock l (streamLock);
        if (threadShouldExit()) return;
        stream = &in;
    }
    juce::String line;
    if (in.connect (nullptr) && in.getStatusCode() == 200)
    {
        char text[kMostBytes + 1] {};
        int have = 0;
        while (have < kMostBytes && ! threadShouldExit())
        {
            const int n = in.read (text + have, kMostBytes - have);
            if (n <= 0) break;
            have += n;
        }
        // fromUTF8 skips nothing: Notepad may put a byte order mark first.
        line = juce::String::fromUTF8 (text, have).trimCharactersAtStart (juce::String::charToString (juce::juce_wchar (0xfeff)));
        line = line.upToFirstOccurrenceOf ("\n", false, false).trim();
    }
    {
        const juce::ScopedLock l (streamLock);
        stream = nullptr;
    }
    if (threadShouldExit()) return;
    found = line;
    finished = true;
}

} // namespace px::ui
