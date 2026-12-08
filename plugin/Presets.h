#pragma once

// The factory presets (D-78), as FL and other hosts show them in their preset menu. Each
// starts from every control at its default and sets only what it lists, in each control's
// own units (as its text box shows them; menus by their place in the list, from 0).
// Their order is as permanent as the IDs once a build with them has been shared: add new
// ones at the end.

#include <initializer_list>
#include <utility>

namespace px::presets {

struct Preset
{
    const char* name;
    std::initializer_list<std::pair<const char*, double>> values;
};

// Menus: delay.time 5 = 1/8, 7 = 1/8 dotted, 8 = 1/4; pan.lfoRate 3 = 1/2 bar, 4 = 1 bar,
// 5 = 2 bars; pan.lfoShape 0 sine, 1 triangle, 2 random; width.mode 0 Classic, 1 180,
// 2 Ultra; below.mode 0 Underground, 1 Underwater; shimmer.interval 4 = +12, 5 = +19.
inline const Preset kAll[] {
    { "Init (Land)", {} },

    // Three groups, John 2026-12-08 (D-138). The presets are built from the front panel: the Axis,
    // Width, Depth, Shimmer/Texture (macro.shine), Grains (grain.mix), Brightness, Dry/Wet and the
    // Subterranean switch. A few reach into the Advanced pages where the front panel has no way to
    // do the job (Ultra for a mono source, bass mono, a small room, a setting John made by hand).

    // Studio: at Land, for practical work on space.
    { "Studio: Subtle Width",         { { "macro.width", 120 } } },
    { "Studio: Wide Mix",             { { "macro.width", 150 }, { "out.bassMono", 120 } } },
    { "Studio: Mono to Stereo",       { { "width.mode", 2 }, { "decorr.low", 30 }, { "decorr.mid", 100 }, { "decorr.high", 100 },
                                        { "width.mid", 140 }, { "width.high", 160 } } },
    { "Studio: Parallel Width",       { { "macro.width", 180 }, { "out.mix", 50 }, { "out.bassMono", 120 } } },
    { "Studio: Narrow",               { { "macro.width", 60 } } },
    { "Studio: Mono the Bass",        { { "out.bassMono", 150 } } },
    { "Studio: Brighter",             { { "tone.bright", 40 } } },
    { "Studio: Behind the Vocal",     { { "macro.depth", 20 }, { "tone.bright", -40 }, { "macro.width", 120 } } },
    { "Studio: Small Room",           { { "space.send.low", 25 }, { "space.send.mid", 25 }, { "space.send.high", 25 },
                                        { "space.size.a", 20 }, { "space.decay.a", 0.6f } } },
    { "Studio: Push Back",            { { "macro.depth", 30 } } },
    { "Studio: Far Away",             { { "macro.depth", 70 } } },

    // Above: from Sky up, each further out than the one before; pads and soundscapes, then the
    // experiments. grain.scale 1 Octaves, 2 Fifths; grain.shape 0 Smooth, 1 Clear. Halo, Backwards
    // Choir and Wide Scatter are John's cloud settings (D-92), now with the Axis under them.
    { "Above: Sky",                   { { "macro.axis", 33.3f } } },
    { "Above: Wide Pad",              { { "macro.axis", 40 }, { "macro.width", 140 } } },
    { "Above: Shimmer Pad",           { { "macro.axis", 55 }, { "macro.shine", 50 } } },
    { "Above: Grain Pad",             { { "macro.axis", 60 }, { "grain.mix", 50 } } },
    { "Above: Space",                 { { "macro.axis", 66.7f } } },
    { "Above: Halo",                  { { "macro.axis", 50 }, { "grain.mix", 83.2 }, { "grain.size", 188 }, { "grain.density", 25 },
                                        { "grain.spread", 71.6 }, { "grain.position", 30 }, { "grain.panSpread", 60 }, { "grain.reverse", 24.4 },
                                        { "grain.timing", 50 } } },
    { "Above: Orbit",                 { { "macro.axis", 66.7f }, { "pan.lfoDepth.mid", 100 }, { "pan.lfoDepth.high", 60 }, { "pan.high", -40 },
                                        { "pan.lfoRate", 4 } } },
    { "Above: Random Walk",           { { "macro.axis", 50 }, { "pan.lfoShape", 2 }, { "pan.lfoRate", 3 }, { "pan.lfoDepth.low", 20 },
                                        { "pan.lfoDepth.mid", 90 }, { "pan.lfoDepth.high", 100 } } },
    { "Above: Heaven",                { { "macro.axis", 100 } } },
    { "Above: Ascension",             { { "macro.axis", 85 }, { "shimmer.interval", 5 }, { "shimmer.amount", 70 } } },
    { "Above: Backwards Choir",       { { "macro.axis", 75 }, { "grain.mix", 83.2 }, { "grain.size", 358 }, { "grain.density", 35 },
                                        { "grain.spread", 93.2 }, { "grain.position", 59.2 }, { "grain.panSpread", 60 }, { "grain.reverse", 86.8 },
                                        { "grain.timing", 50 }, { "grain.shape", 1 } } },
    { "Above: Ping-Pong Galaxy",      { { "macro.axis", 66.7f }, { "space.send.low", 50 }, { "space.send.mid", 50 }, { "space.send.high", 50 },
                                        { "reverb.left", 30 }, { "reverb.centre", 30 }, { "reverb.right", 30 }, { "delay.left", 80 },
                                        { "delay.centre", 80 }, { "delay.right", 80 }, { "delay.time", 7 }, { "delay.feedback", 60 },
                                        { "delay.width", 160 }, { "shimmer.centre", 40 } } },
    { "Above: Soundscape",            { { "macro.axis", 100 }, { "macro.depth", 50 }, { "macro.shine", 60 }, { "grain.mix", 60 } } },
    { "Above: Wide Scatter",          { { "macro.axis", 90 }, { "grain.mix", 63.6 }, { "grain.size", 393 }, { "grain.density", 25 },
                                        { "grain.spread", 93.2 }, { "grain.position", 0 }, { "grain.panSpread", 100 }, { "grain.reverse", 35.6 },
                                        { "grain.timing", 100 }, { "grain.shape", 1 } } },
    { "Above: Maxed Out",             { { "macro.axis", 100 }, { "space.send.low", 30 }, { "space.send.mid", 30 },
                                        { "space.send.high", 30 }, { "space.size.a", 90 }, { "space.size.b", 90 }, { "space.decay.a", 4 },
                                        { "space.decay.b", 4 }, { "shimmer.amount", 90 }, { "shimmer.feedback", 80 }, { "shimmer.tone", 12000 },
                                        { "delay.centre", 30 }, { "out.trim", -3 } } },

    // Below: the mirror of Above, from just under the floor down to the Underworld and the Deep
    // Sea, then the experiments. below.mode 0 Underground, 1 Underwater. No Output Trim (D-137).
    { "Below: Under the Floor",       { { "macro.axis", -35 }, { "below.cutoff", 1.2f }, { "below.leak", 20 } } },
    { "Below: Shallow End",           { { "macro.axis", -35 }, { "below.mode", 1 }, { "below.cutoff", 1.3f } } },
    { "Below: Buried",                { { "macro.axis", -70 } } },
    { "Below: Submerged",             { { "macro.axis", -70 }, { "below.mode", 1 } } },
    { "Below: Basement Rave",         { { "macro.axis", -85 }, { "below.cutoff", 0.8f }, { "below.weight", 3 }, { "below.drive", 20 },
                                        { "below.room", 25 }, { "below.press", -20 } } },
    { "Below: Bubbling",              { { "macro.axis", -90 }, { "below.mode", 1 }, { "below.chorus", 40 }, { "below.chorusRate", 0.8f },
                                        { "below.warble", 40 }, { "below.drift", 30 } } },
    { "Below: Six Feet Deep",         { { "macro.axis", -100 }, { "below.cutoff", -0.5f }, { "below.leak", 25 }, { "below.diffuse", 30 },
                                        { "below.room", -15 } } },
    { "Below: Deep Sea",              { { "macro.axis", -100 }, { "below.mode", 1 }, { "below.cutoff", -0.5f }, { "below.vast", 30 },
                                        { "below.vastTime", 1 }, { "below.chorusRate", -1.5f }, { "below.breathe", 20 } } },
    { "Below: Broken Radio",          { { "macro.axis", -60 }, { "below.drive", 60 }, { "macro.width", 0 }, { "tone.bright", 30 } } },
    { "Below: Underworld",            { { "macro.axis", -100 }, { "macro.shine", 40 }, { "grain.mix", 60 } } },
    { "Below: Sunken Cathedral",      { { "macro.axis", -100 }, { "below.mode", 1 }, { "macro.shine", 60 }, { "grain.mix", 50 },
                                        { "macro.depth", 40 } } },
};

inline constexpr int kCount = int (sizeof (kAll) / sizeof (kAll[0]));

} // namespace px::presets
