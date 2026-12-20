#include "UserSettings.h"

#include <juce_data_structures/juce_data_structures.h>

#if JUCE_WINDOWS
 #include <windows.h>
#endif

namespace px::ui {

namespace {

// Windows' own: Settings, Accessibility, Contrast themes.
bool systemWantsContrast()
{
   #if JUCE_WINDOWS
    HIGHCONTRASTW hc {};
    hc.cbSize = sizeof (hc);
    if (SystemParametersInfoW (SPI_GETHIGHCONTRAST, sizeof (hc), &hc, 0)) return (hc.dwFlags & HCF_HIGHCONTRASTON) != 0;
   #endif
    return false;
}

// Windows' own: Settings, Accessibility, Text size (100% unless it was made bigger).
bool systemWantsBiggerText()
{
   #if JUCE_WINDOWS
    return textScaleIsBigger (kTextScaleKey);
   #else
    return false;
   #endif
}

juce::PropertiesFile& settings()
{
    static juce::PropertiesFile file ([]
    {
        juce::PropertiesFile::Options o;
        o.applicationName = "settings";
        o.folderName = "Parallux";
        o.filenameSuffix = ".xml";
        o.osxLibrarySubFolder = "Application Support";
        o.storageFormat = juce::PropertiesFile::storeAsXML;
        return o;
    }());
    return file;
}

struct State
{
    bool loaded = false, on = false, inMemory = false;
    float scale = 1.0f;
    bool welcomeSeen = false, contrast = false, readable = false;
    bool updates = true;
    juce::int64 lastCheck = 0;
    juce::String newest;
};

State& state()
{
    static State s;
    if (! s.loaded)
    {
        s.loaded = true;
        // Off until chosen: not from Windows' Animation effects, which are off on many machines that
        // never asked for a still screen (John, 2026-12-11, D-151).
        s.on = settings().getBoolValue ("reducedMotion", false);
        s.contrast = settings().containsKey ("highContrast") ? settings().getBoolValue ("highContrast") : systemWantsContrast();
        s.readable = settings().containsKey ("readableText") ? settings().getBoolValue ("readableText") : systemWantsBiggerText();
        s.welcomeSeen = settings().getBoolValue ("welcomeSeen", false);
        s.updates = settings().getBoolValue ("checkForUpdates", true);
        s.lastCheck = settings().getValue ("lastUpdateCheck").getLargeIntValue();
        s.newest = settings().getValue ("newestVersion");
        s.scale = juce::jlimit (kSmallestScale, kLargestScale, float (settings().getDoubleValue ("windowScale", 1.0)));
    }
    return s;
}

} // namespace

bool textScaleIsBigger (const juce::String& key)
{
   #if JUCE_WINDOWS
    return juce::WindowsRegistry::getValue (key, "100").getIntValue() > 100;
   #else
    juce::ignoreUnused (key);
    return false;
   #endif
}

bool reducedMotion() { return state().on; }

void setReducedMotion (bool on, bool save)
{
    state().on = on;
    if (save && ! state().inMemory)
    {
        settings().setValue ("reducedMotion", on);
        settings().saveIfNeeded();
    }
}

bool highContrast() { return state().contrast; }

void setHighContrast (bool on, bool save)
{
    state().contrast = on;
    if (save && ! state().inMemory)
    {
        settings().setValue ("highContrast", on);
        settings().saveIfNeeded();
    }
}

bool readableText() { return state().readable; }

void setReadableText (bool on, bool save)
{
    state().readable = on;
    if (save && ! state().inMemory)
    {
        settings().setValue ("readableText", on);
        settings().saveIfNeeded();
    }
}

bool welcomeSeen() { return state().welcomeSeen; }

void setWelcomeSeen (bool seen, bool save)
{
    state().welcomeSeen = seen;
    if (save && ! state().inMemory)
    {
        settings().setValue ("welcomeSeen", seen);
        settings().saveIfNeeded();
    }
}

bool checkForUpdates() { return state().updates; }

void setCheckForUpdates (bool on, bool save)
{
    state().updates = on;
    if (save && ! state().inMemory)
    {
        settings().setValue ("checkForUpdates", on);
        settings().saveIfNeeded();
    }
}

juce::int64 lastUpdateCheck() { return state().lastCheck; }

void setLastUpdateCheck (juce::int64 time, bool save)
{
    state().lastCheck = time;
    if (save && ! state().inMemory)
    {
        settings().setValue ("lastUpdateCheck", juce::String (time));
        settings().saveIfNeeded();
    }
}

juce::String newestVersion() { return state().newest; }

void setNewestVersion (const juce::String& version, bool save)
{
    state().newest = version;
    if (save && ! state().inMemory)
    {
        settings().setValue ("newestVersion", version);
        settings().saveIfNeeded();
    }
}

bool settingsInMemory() { return state().inMemory; }

float windowScale() { return state().scale; }

void keepSettingsInMemory() { state().inMemory = true; }

void setWindowScale (float scale, bool save)
{
    state().scale = juce::jlimit (kSmallestScale, kLargestScale, scale);
    if (save && ! state().inMemory)
    {
        settings().setValue ("windowScale", double (state().scale));
        settings().saveIfNeeded();
    }
}

} // namespace px::ui
