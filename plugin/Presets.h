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

    // Underground and Underwater are quieter than what goes in. Their presets turn the Output Trim
    // up for it, by John's yes (D-78): it is the output's, not the below stage's (rule 8).
    // Underground.
    { "Underground: Buried",          { { "macro.axis", -100 }, { "out.trim", 6 } } },
    { "Underground: Under the Floor", { { "macro.axis", -60 }, { "below.cutoff", 1.2f }, { "below.leak", 20 }, { "out.trim", 4 } } },
    { "Underground: Basement Rave",   { { "macro.axis", -85 }, { "below.cutoff", 0.8f }, { "below.weight", 3 }, { "below.drive", 20 },
                                        { "below.room", 25 }, { "below.press", -20 }, { "out.trim", 6 } } },
    { "Underground: Six Feet Deep",   { { "macro.axis", -100 }, { "below.cutoff", -0.5f }, { "below.leak", 25 }, { "below.diffuse", 30 },
                                        { "below.room", -15 }, { "out.trim", 8 } } },

    // Underwater.
    { "Underwater: Submerged",        { { "macro.axis", -100 }, { "below.mode", 1 }, { "out.trim", 5 } } },
    { "Underwater: Shallow End",      { { "macro.axis", -55 }, { "below.mode", 1 }, { "below.cutoff", 1.3f }, { "out.trim", 3 } } },
    { "Underwater: Deep Sea",         { { "macro.axis", -100 }, { "below.mode", 1 }, { "below.cutoff", -0.5f }, { "below.vast", 30 },
                                        { "below.vastTime", 1 }, { "below.chorusRate", -1.5f }, { "below.breathe", 20 }, { "out.trim", 2 } } },
    { "Underwater: Bubbling",         { { "macro.axis", -90 }, { "below.mode", 1 }, { "below.chorus", 40 }, { "below.chorusRate", 0.8f },
                                        { "below.warble", 40 }, { "below.drift", 30 }, { "out.trim", 6 } } },

    // Above the Axis.
    { "Sky",                          { { "macro.axis", 33.3f } } },
    { "Space",                        { { "macro.axis", 66.7f } } },
    { "Heaven",                       { { "macro.axis", 100 } } },
    { "Heaven: Maxed Out",            { { "macro.axis", 100 }, { "space.send.low", 30 }, { "space.send.mid", 30 }, { "space.send.high", 30 },
                                        { "space.size.a", 90 }, { "space.size.b", 90 }, { "space.decay.a", 4 }, { "space.decay.b", 4 },
                                        { "shimmer.amount", 90 }, { "shimmer.feedback", 80 }, { "shimmer.tone", 12000 },
                                        { "delay.centre", 30 }, { "out.trim", -3 } } },
    { "Heaven: Ascension",            { { "macro.axis", 85 }, { "shimmer.interval", 5 }, { "shimmer.amount", 70 } } },

    // What it can do, one thing at a time.
    { "Show: Wide Mix",               { { "width.mid", 150 }, { "width.high", 170 }, { "out.bassMono", 120 } } },
    { "Show: Mono to Stereo",         { { "width.mode", 2 }, { "decorr.low", 30 }, { "decorr.mid", 100 }, { "decorr.high", 100 },
                                        { "width.mid", 140 }, { "width.high", 160 } } },
    { "Show: 180 Spread",             { { "width.mode", 1 } } },
    { "Show: Far Away",               { { "dist.low", 80 }, { "dist.mid", 80 }, { "dist.high", 80 }, { "dist.horizon", 300 } } },
    { "Show: Two Rooms",              { { "space.send.low", 60 }, { "space.send.mid", 60 }, { "space.send.high", 60 }, { "space.link", 0 },
                                        { "space.size.a", 15 }, { "space.decay.a", 0.7f }, { "space.size.b", 95 }, { "space.decay.b", 7 } } },
    { "Show: Left Centre Right",      { { "space.send.low", 60 }, { "space.send.mid", 60 }, { "space.send.high", 60 }, { "reverb.centre", 0 },
                                        { "delay.left", 70 }, { "delay.right", 70 }, { "shimmer.centre", 70 } } },

    // Panning, for fun.
    { "Pan: Orbit",                   { { "pan.lfoDepth.mid", 100 }, { "pan.lfoDepth.high", 60 }, { "pan.high", -40 }, { "pan.lfoRate", 4 } } },
    { "Pan: Split Spectrum",          { { "pan.low", -60 }, { "pan.high", 60 }, { "width.high", 150 } } },
    { "Pan: Random Walk",             { { "pan.lfoShape", 2 }, { "pan.lfoRate", 3 }, { "pan.lfoDepth.low", 20 }, { "pan.lfoDepth.mid", 90 },
                                        { "pan.lfoDepth.high", 100 } } },
    { "Pan: Ping-Pong Galaxy",        { { "space.send.low", 50 }, { "space.send.mid", 50 }, { "space.send.high", 50 }, { "reverb.left", 30 },
                                        { "reverb.centre", 30 }, { "reverb.right", 30 }, { "delay.left", 80 }, { "delay.centre", 80 },
                                        { "delay.right", 80 }, { "delay.time", 7 }, { "delay.feedback", 60 }, { "delay.width", 160 },
                                        { "shimmer.centre", 40 } } },
    { "Pan: Haas Swing",              { { "width.mode", 2 }, { "decorr.haas", 18 }, { "decorr.mid", 60 }, { "pan.lfoDepth.mid", 60 },
                                        { "pan.lfoShape", 1 }, { "pan.lfoRate", 5 } } },
    { "Pan: Fast Spin",               { { "pan.lfoSync", 0 }, { "pan.lfoHz", 6 }, { "pan.lfoShape", 1 }, { "pan.lfoDepth.low", 100 },
                                        { "pan.lfoDepth.mid", 100 }, { "pan.lfoDepth.high", 100 } } },

    // The granular cloud: John's own settings, 2026-12-05 (D-92), each on the plain sound at Land.
    // Three of them are also where the Axis takes the cloud (Space, Heaven, below -67); moving the
    // Axis there with the Granular page at its defaults is the other way to hear them. grain.scale
    // 1 Octaves, 2 Fifths; grain.shape 0 Smooth, 1 Clear.
    { "Cloud: Dry Crackle",           { { "grain.mix", 71.6 }, { "grain.size", 27 }, { "grain.density", 25 }, { "grain.spread", 0 },
                                        { "grain.scale", 1 }, { "grain.position", 85.2 }, { "grain.panSpread", 60.8 },
                                        { "grain.reverse", 0 }, { "grain.timing", 100 }, { "grain.shape", 1 } } },
    { "Cloud: Halo",                  { { "grain.mix", 83.2 }, { "grain.size", 188 }, { "grain.density", 25 }, { "grain.spread", 71.6 },
                                        { "grain.position", 30 }, { "grain.panSpread", 60 }, { "grain.reverse", 24.4 }, { "grain.timing", 50 } } },
    { "Cloud: Backwards Choir",       { { "grain.mix", 83.2 }, { "grain.size", 358 }, { "grain.density", 35 }, { "grain.spread", 93.2 },
                                        { "grain.position", 59.2 }, { "grain.panSpread", 60 }, { "grain.reverse", 86.8 }, { "grain.timing", 50 },
                                        { "grain.shape", 1 } } },
    { "Cloud: Wide Scatter",          { { "grain.mix", 63.6 }, { "grain.size", 393 }, { "grain.density", 25 }, { "grain.spread", 93.2 },
                                        { "grain.position", 0 }, { "grain.panSpread", 100 }, { "grain.reverse", 35.6 }, { "grain.timing", 100 },
                                        { "grain.shape", 1 } } },
};

inline constexpr int kCount = int (sizeof (kAll) / sizeof (kAll[0]));

} // namespace px::presets
