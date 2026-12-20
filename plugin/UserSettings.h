#pragma once

#include <juce_core/juce_core.h>

// The person's own settings, not the project's, kept in their Parallux settings file (AppData,
// Parallux, settings.xml): how the window looks to them, whatever they open.
//
// Reduced motion (Stage F step 5c, D-129) is off until chosen (D-151: not from Windows). When it is on,
// nothing moves for show: the world is a still frame of where the Axis is, the drawer's pictures
// stop their decoration, and nothing blinks or breathes. What reads the sound (the meters, the
// six-second strip, the pan dots) keeps reading it.

namespace px::ui {

bool reducedMotion();
// Saved for next time unless told not to (the tests set it without touching the file).
void setReducedMotion (bool on, bool save = true);

// The window's size (step 5d, D-130): 0.75 to 2 times the panel's own 1240 x 820, 1 at first.
inline constexpr float kSmallestScale = 0.75f, kLargestScale = 2.0f;
float windowScale();
void setWindowScale (float scale, bool save = true);

// High Contrast (Stage F-5b, D-143): starts from Windows' own High Contrast.
bool highContrast();
void setHighContrast (bool on, bool save = true);

// Readable Text (Stage F-5c, D-146): small text a size larger, without the wide letter spacing, and
// none lighter than semibold. Starts on if Windows' "Text size" is above 100%.
bool readableText();
// Where Windows keeps its text size, a percentage, and whether the one kept at a key is over 100 (never,
// off Windows). Apart so the tests can read one of their own (D-180).
inline constexpr const char* kTextScaleKey = "HKEY_CURRENT_USER\\Software\\Microsoft\\Accessibility\\TextScaleFactor";
bool textScaleIsBigger (const juce::String& key);
void setReadableText (bool on, bool save = true);

// The welcome (Stage F-4, D-141): shown once, the first time the window opens for this person.
bool welcomeSeen();
void setWelcomeSeen (bool seen, bool save = true);

// The update notice (D-181): whether Parallux may look, about once a day, for a newer version (on until
// switched off); when it last did, in ms; and the newest version it has read of.
bool checkForUpdates();
void setCheckForUpdates (bool on, bool save = true);
juce::int64 lastUpdateCheck();
void setLastUpdateCheck (juce::int64 time, bool save = true);
juce::String newestVersion();
void setNewestVersion (const juce::String& version, bool save = true);

// The tests and the measuring tool keep everything in memory and never write the person's file.
void keepSettingsInMemory();
bool settingsInMemory();

} // namespace px::ui
