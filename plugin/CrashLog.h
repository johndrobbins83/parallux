#pragma once
// The beta's crash log (Stage G, D-157). When Parallux's own code faults, a report is written on
// this computer: a text file saying what happened, where in Parallux, in which host, and the last
// things the plugin did, with a small minidump beside it. Nothing is ever sent anywhere; the tester
// attaches the files to their feedback if they choose.
//
// It watches with a vectored exception handler, which sees a fault before the host's own handling:
// FL Studio catches a plugin's crash and carries on, so a last-chance handler would never run. Only
// faults whose stack passes through Parallux are written; the host's own faults are left alone.

#include <juce_core/juce_core.h>

namespace px::crashlog
{
// Each processor attaches when made and detaches when gone; the handler is installed while any is
// alive, so it is never left pointing into a plugin the host has unloaded.
void attach();
void detach();

// A line for "the last things it did" (kept: the last 32). Not from the audio thread.
void note (const juce::String& line);

// Where reports go: %APPDATA%\Parallux\Crash Reports.
juce::File folder();

// The version as testers see it, "0.9.0 beta 1", and the build's date.
juce::String label();

// For the tests: write somewhere else, and how many reports this process has written.
void useFolderForTests (const juce::File&);
int written();
}
