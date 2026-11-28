#pragma once

// One line per parameter: permanent ID, display name, and the one-line
// description that feeds the hover help, the screen-reader label and later the
// manual (playbook, "Parameter list"). IDs never change once a build has been
// shared (session rule 4); display names and descriptions may.

namespace px::param {

struct Info { const char* id; const char* name; const char* description; };

inline constexpr Info axis      { "macro.axis",    "Axis",
    "Moves the sound from below (-100) to above (+100). At 0 the plugin changes nothing." };
inline constexpr Info inTrim    { "in.trim",       "Input Trim",
    "Level into the plugin, in dB." };
inline constexpr Info outTrim   { "out.trim",      "Output Trim",
    "Level out of the plugin, in dB." };
inline constexpr Info mix       { "out.mix",       "Dry/Wet",
    "Blend between the untouched input and the processed sound." };

// Phase 1. Until the band splitter lands in Phase 2 the chain is one band, and
// the mid band's IDs drive all of it; width.low/high and decorr.low/high are
// added then (D-27).
inline constexpr Info widthMode { "width.mode",    "Width Mode",
    "Classic scales the width already there; 180 lifts it to full left-right separation; Ultra adds new width to mono sources." };
inline constexpr Info width     { "width.mid",     "Width",
    "Stereo width. 100% leaves it as it is, 0% is mono, 200% is twice as wide. The mono fold never changes." };
inline constexpr Info decorr    { "decorr.mid",    "Decorrelation",
    "Ultra mode only. Makes width out of a mono source with a phase-shifted copy that only reaches the sides, so mono is untouched." };
inline constexpr Info haas      { "decorr.haas",   "Haas Offset",
    "Ultra mode only. Delays the added side signal by up to 25 ms, for a wider, roomier image." };
inline constexpr Info bassMono  { "out.bassMono",  "Bass Mono",
    "Sums everything below this frequency to the centre. Off below 20 Hz." };
inline constexpr Info corrGuard { "out.corrGuard", "Correlation Guard",
    "Pulls the width back when the mono fold starts to cancel. Soft allows more, Hard less." };
inline constexpr Info ceiling   { "out.limit",     "Output Ceiling",
    "The output can never go above this level, in dB." };

} // namespace px::param
