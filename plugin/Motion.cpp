#include "Motion.h"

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
    bool loaded = false, on = false;
};

State& state()
{
    static State s;
    if (! s.loaded)
    {
        s.loaded = true;
        s.on = settings().containsKey ("reducedMotion") ? settings().getBoolValue ("reducedMotion") : systemWantsStill();
    }
    return s;
}

} // namespace

bool reducedMotion() { return state().on; }

void setReducedMotion (bool on, bool save)
{
    state().on = on;
    if (save)
    {
        settings().setValue ("reducedMotion", on);
        settings().saveIfNeeded();
    }
}

} // namespace px::ui
