#include "UserSettings.h"

#include <juce_data_structures/juce_data_structures.h>

#if JUCE_WINDOWS
 #include <windows.h>
#endif

namespace px::ui {

namespace {

// Windows' own answer: Settings, Accessibility, Visual effects, "Animation effects".
bool systemWantsStill()
{
   #if JUCE_WINDOWS
    BOOL animate = TRUE;
    if (SystemParametersInfoW (SPI_GETCLIENTAREAANIMATION, 0, &animate, 0)) return animate == FALSE;
   #endif
    return false;
}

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
    return juce::WindowsRegistry::getValue ("HKEY_CURRENT_USER\Software\Microsoft\Accessibility\TextScaleFactor", "100").getIntValue() > 100;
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
};

State& state()
{
    static State s;
    if (! s.loaded)
    {
        s.loaded = true;
        s.on = settings().containsKey ("reducedMotion") ? settings().getBoolValue ("reducedMotion") : systemWantsStill();
        s.contrast = settings().containsKey ("highContrast") ? settings().getBoolValue ("highContrast") : systemWantsContrast();
        s.readable = settings().containsKey ("readableText") ? settings().getBoolValue ("readableText") : systemWantsBiggerText();
        s.welcomeSeen = settings().getBoolValue ("welcomeSeen", false);
        s.scale = juce::jlimit (kSmallestScale, kLargestScale, float (settings().getDoubleValue ("windowScale", 1.0)));
    }
    return s;
}

} // namespace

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
