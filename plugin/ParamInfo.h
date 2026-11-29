#pragma once

// One line per parameter: permanent ID, display name, and the one-line
// description that feeds the hover help, the screen-reader label and later the
// manual (playbook, "Parameter list"). IDs never change once a build has been
// shared (session rule 4); display names and descriptions may.

namespace px::param {

struct Info { const char* id; const char* name; const char* description; };

inline constexpr Info axis      { "macro.axis",    "Axis",
    "Not connected yet. It will move the sound from below (-100) to above (+100)." };
inline constexpr Info inTrim    { "in.trim",       "Input Trim",
    "Level into the plugin, in dB." };
inline constexpr Info outTrim   { "out.trim",      "Output Trim",
    "Level out of the plugin, in dB." };
inline constexpr Info mix       { "out.mix",       "Dry/Wet",
    "Blend between the untouched input and the processed sound." };

// Phase 1, and the bands from Phase 2. In Phase 1 the mid band's IDs drove the
// whole signal, so a project saved then loads with low and high copied from mid
// (D-36).
inline constexpr Info widthMode { "width.mode",    "Width Mode",
    "Classic scales the width already there; 180 lifts it to full left-right separation; Ultra adds new width to mono sources." };
inline constexpr Info width     { "width.mid",     "Mid Width",
    "Stereo width of the middle band. 100% leaves it as it is, 0% is mono, 200% is twice as wide. The mono fold keeps its level." };
inline constexpr Info widthLow  { "width.low",     "Low Width",
    "Stereo width of the low band, below the low-mid crossover. 100% leaves it as it is, 0% is mono." };
inline constexpr Info widthHigh { "width.high",    "High Width",
    "Stereo width of the high band, above the mid-high crossover. 100% leaves it as it is, 0% is mono." };
inline constexpr Info decorr    { "decorr.mid",    "Mid Decorr",
    "Ultra mode only. Makes width in the middle band out of a mono source, with a phase-shifted copy that only reaches the sides." };
inline constexpr Info decorrLow { "decorr.low",    "Low Decorr",
    "Ultra mode only. Makes width in the low band out of a mono source." };
inline constexpr Info decorrHigh{ "decorr.high",   "High Decorr",
    "Ultra mode only. Makes width in the high band out of a mono source." };
inline constexpr Info lowMid    { "split.lowMid",  "Low-Mid Split",
    "Where the low band ends and the middle band begins. Heard only when the bands are set differently." };
inline constexpr Info midHigh   { "split.midHigh", "Mid-High Split",
    "Where the middle band ends and the high band begins. Heard only when the bands are set differently." };
inline constexpr Info solo      { "split.solo",    "Solo",
    "Plays one band alone, as it is being processed, so it can be set by ear. Saved with the project, so turn it off when done." };
inline constexpr Info haas      { "decorr.haas",   "Haas Offset",
    "Ultra mode only. Delays the added side signal by up to 25 ms, for a wider, roomier image." };
// The panner.
inline constexpr Info panLow    { "pan.low",       "Low Pan",
    "Moves the low band left or right. Panned fully to one side it is 3 dB quieter in mono." };
inline constexpr Info pan       { "pan.mid",       "Mid Pan",
    "Moves the middle band left or right. Panned fully to one side it is 3 dB quieter in mono." };
inline constexpr Info panHigh   { "pan.high",      "High Pan",
    "Moves the high band left or right. Panned fully to one side it is 3 dB quieter in mono." };
inline constexpr Info depthLow  { "pan.lfoDepth.low",  "Low Auto-Pan",
    "How far the auto-pan swings the low band either side of where it is panned." };
inline constexpr Info depth     { "pan.lfoDepth.mid",  "Mid Auto-Pan",
    "How far the auto-pan swings the middle band either side of where it is panned." };
inline constexpr Info depthHigh { "pan.lfoDepth.high", "High Auto-Pan",
    "How far the auto-pan swings the high band either side of where it is panned." };
inline constexpr Info lfoRate   { "pan.lfoRate",   "Auto-Pan Rate",
    "How long one auto-pan swing takes, in bars, when it is synced to the host." };
inline constexpr Info lfoHz     { "pan.lfoHz",     "Auto-Pan Speed",
    "How fast the auto-pan swings, in swings per second, when sync is off." };
inline constexpr Info lfoShape  { "pan.lfoShape",  "Auto-Pan Shape",
    "The auto-pan's movement: a smooth sine, a straight triangle, or random. Random repeats the same way every time the song plays." };
inline constexpr Info lfoSync   { "pan.lfoSync",   "Auto-Pan Sync",
    "On: the auto-pan follows the host's song position and tempo. Off: it runs at its own speed." };
inline constexpr Info bassMono  { "out.bassMono",  "Bass Mono",
    "Sums everything below this frequency to the centre. Off below 20 Hz." };
inline constexpr Info corrGuard { "out.corrGuard", "Correlation Guard",
    "Pulls the width back when the mono fold starts to cancel. Soft allows more, Hard less." };
inline constexpr Info ceiling   { "out.limit",     "Output Ceiling",
    "No sample goes out above this level, in dB, though the wave between samples can. Does nothing while every other control is at its default." };

// The band editor's nodes and handles: what they say, rather than parameters.
inline constexpr Info nodeLow     { "", "Low Band Node",
    "Drag up or down for the width of the low band. Double-click for 100%." };
inline constexpr Info nodeMid     { "", "Mid Band Node",
    "Drag up or down for the width of the middle band. Double-click for 100%." };
inline constexpr Info nodeHigh    { "", "High Band Node",
    "Drag up or down for the width of the high band. Double-click for 100%." };
inline constexpr Info gripLowMid  { "", "Low-Mid Handle",
    "Drag left or right to move the crossover between the low and middle bands." };
inline constexpr Info gripMidHigh { "", "Mid-High Handle",
    "Drag left or right to move the crossover between the middle and high bands." };

inline constexpr Info field       { "", "Field Display",
    "Where each band sits from left to right and how wide it is set. It shows the settings and the auto-pan, not the audio." };

inline constexpr Info meters      { "", "Meters",
    "What the output measures: correlation, the level lost in mono, the highest peak, and how much of each band is side. Click to clear the peak." };

} // namespace px::param
