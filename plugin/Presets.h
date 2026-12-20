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
    const char* description;    // one line, what is heard: the dialogue box shows it (D-140)
    std::initializer_list<std::pair<const char*, double>> values;
    // Controls it takes over (D-165): heard exactly as listed, wherever the Axis is. Only where a
    // place would otherwise bring something the preset must not have, as Heaven's grains on drums.
    std::initializer_list<const char*> owned;   // empty where a preset lists none
};

// Scoop and Soften (D-184, D-185), at John's settings: both in every Below preset, Soften in those above
// Land that play grains, the Axis's own included. One that names neither has neither.
//
// Menus: delay.time 5 = 1/8, 7 = 1/8 dotted, 8 = 1/4; pan.lfoRate 3 = 1/2 bar, 4 = 1 bar,
// 5 = 2 bars; pan.lfoShape 0 sine, 1 triangle, 2 random; width.mode 0 Classic, 1 180,
// 2 Ultra; below.mode 0 Underground, 1 Underwater; shimmer.interval 4 = +12, 5 = +19.
inline const Preset kAll[] {
    { "Init (Land)",
      "Everything at its default: the sound passes through untouched.",
      {} },

    // Three groups, John 2026-12-08 (D-138). The presets are built from the front panel: the Axis,
    // Width, Depth, Shimmer/Texture (macro.shine), Grains (grain.mix), Brightness, Dry/Wet and the
    // Subterranean switch. A few reach into the Advanced pages where the front panel has no way to
    // do the job (Ultra for a mono source, bass mono, a small room, a setting John made by hand).

    // Studio: at Land, for practical work on space.
    { "Studio: Subtle Width",
      "A touch wider, for anything that sits a little narrow. Safe in mono.",
      { { "macro.width", 120 } } },
    { "Studio: Wide Mix",
      "Half again as wide, with the bass kept in the centre below 120 Hz.",
      { { "macro.width", 150 }, { "out.bassMono", 120 } } },
    { "Studio: Mono to Stereo",
      "Makes real width out of a mono source: a vocal, a guitar or a synth recorded in mono.",
      { { "width.mode", 2 }, { "decorr.low", 30 }, { "decorr.mid", 100 }, { "decorr.high", 100 },
        { "width.mid", 140 }, { "width.high", 160 } } },
    { "Studio: Parallel Width",
      "Very wide, blended half and half with the dry sound, so the centre stays solid.",
      { { "macro.width", 180 }, { "out.mix", 50 }, { "out.bassMono", 120 } } },
    { "Studio: Narrow",
      "Pulls a too-wide sound in towards the centre.",
      { { "macro.width", 60 } } },
    { "Studio: Mono the Bass",
      "Puts everything below 150 Hz in the centre, for a tight low end and a safe mono fold.",
      { { "out.bassMono", 150 } } },
    { "Studio: Brighter",
      "Lifts the top above 2.5 kHz by about 3 dB, for presence and air.",
      { { "tone.bright", 40 } } },
    { "Studio: Tucked Back",
      "A little farther away, darker and slightly wider, so it sits behind the lead.",
      { { "macro.depth", 20 }, { "tone.bright", -40 }, { "macro.width", 120 } } },
    { "Studio: Small Room",
      "A short, small room around the sound, for a natural sense of space.",
      { { "space.send.low", 25 }, { "space.send.mid", 25 }, { "space.send.high", 25 },
        { "space.size.a", 20 }, { "space.decay.a", 0.6f } } },
    { "Studio: Push Back",
      "Moves the sound back in the mix, quieter and softer, as distance does.",
      { { "macro.depth", 30 } } },
    { "Studio: Far Away",
      "The sound heard from a long way off: mostly room, much quieter.",
      { { "macro.depth", 70 } } },

    // Above: from Sky up, each further out than the one before; pads and soundscapes, then the
    // experiments. grain.scale 1 Octaves, 2 Fifths; grain.shape 0 Smooth, 1 Clear. Halo, Backwards
    // Choir and Wide Scatter are John's cloud settings (D-92), now with the Axis under them.
    { "Above: Sky",
      "The first step up the Axis: wider and more open.",
      { { "macro.axis", 33.3f } } },
    { "Above: Wide Pad",
      "Sky with extra width, for pads and held chords.",
      { { "macro.axis", 40 }, { "macro.width", 140 },
        { "grain.soften", 40 } } },
    { "Above: Shimmer Pad",
      "Between Sky and Space, with a climbing shimmer: turns notes into a glowing pad.",
      { { "macro.axis", 55 }, { "macro.shine", 50 },
        { "grain.soften", 40 } } },
    { "Above: Grain Pad",
      "Over halfway up, with a cloud of grains smearing the sound into a pad.",
      { { "macro.axis", 60 }, { "grain.mix", 50 },
        { "grain.soften", 40 } } },
    { "Above: Space",
      "Two thirds up the Axis: wide, distant and spacious.",
      { { "macro.axis", 66.7f },
        { "grain.soften", 40 } } },
    { "Above: Grain Halo",
      "A soft ring of long grains around the sound, halfway up.",
      { { "macro.axis", 50 }, { "grain.mix", 83.2 }, { "grain.size", 188 }, { "grain.density", 25 },
        { "grain.spread", 71.6 }, { "grain.position", 30 }, { "grain.panSpread", 60 }, { "grain.reverse", 24.4 },
        { "grain.timing", 50 },
        { "grain.soften", 40 } } },
    { "Above: Circling Pan",
      "Space, with the mids and highs swinging around once a bar.",
      { { "macro.axis", 66.7f }, { "pan.lfoDepth.mid", 100 }, { "pan.lfoDepth.high", 60 }, { "pan.high", -40 },
        { "pan.lfoRate", 4 },
        { "grain.soften", 40 } } },
    { "Above: Wandering Pan",
      "Halfway up, with the bands drifting about at random, the same way every play.",
      { { "macro.axis", 50 }, { "pan.lfoShape", 2 }, { "pan.lfoRate", 3 }, { "pan.lfoDepth.low", 20 },
        { "pan.lfoDepth.mid", 90 }, { "pan.lfoDepth.high", 100 },
        { "grain.soften", 40 } } },
    { "Above: Heaven",
      "The top of the Axis: as wide, far and luminous as it goes.",
      { { "macro.axis", 100 },
        { "grain.soften", 40 } } },
    { "Above: Rising Shimmer",
      "Near the top, with a shimmer climbing an octave and a fifth.",
      { { "macro.axis", 85 }, { "shimmer.interval", 5 }, { "shimmer.amount", 70 },
        { "grain.soften", 40 } } },
    { "Above: Backwards Choir",
      "Long grains, most of them reversed, turning the sound into a swelling choir.",
      { { "macro.axis", 75 }, { "grain.mix", 83.2 }, { "grain.size", 358 }, { "grain.density", 35 },
        { "grain.spread", 93.2 }, { "grain.position", 59.2 }, { "grain.panSpread", 60 }, { "grain.reverse", 86.8 },
        { "grain.timing", 50 }, { "grain.shape", 1 },
        { "grain.soften", 40 } } },
    { "Above: Ping-Pong Echoes",
      "Space, with dotted-eighth echoes bouncing wide between left and right.",
      { { "macro.axis", 66.7f }, { "space.send.low", 50 }, { "space.send.mid", 50 }, { "space.send.high", 50 },
        { "reverb.left", 30 }, { "reverb.centre", 30 }, { "reverb.right", 30 }, { "delay.left", 80 },
        { "delay.centre", 80 }, { "delay.right", 80 }, { "delay.time", 7 }, { "delay.feedback", 60 },
        { "delay.width", 160 }, { "shimmer.centre", 40 },
        { "grain.soften", 40 } } },
    { "Above: Distant Soundscape",
      "Heaven pushed back, with shimmer and grains: a whole soundscape from one sound.",
      { { "macro.axis", 100 }, { "macro.depth", 50 }, { "macro.shine", 60 }, { "grain.mix", 60 },
        { "grain.soften", 40 } } },
    { "Above: Scattered Grains",
      "Near the top, with long grains thrown across the whole stereo field.",
      { { "macro.axis", 90 }, { "grain.mix", 63.6 }, { "grain.size", 393 }, { "grain.density", 25 },
        { "grain.spread", 93.2 }, { "grain.position", 0 }, { "grain.panSpread", 100 }, { "grain.reverse", 35.6 },
        { "grain.timing", 100 }, { "grain.shape", 1 },
        { "grain.soften", 40 } } },
    { "Above: Huge Shimmer Hall",
      "Heaven in a huge hall with heavy shimmer: the most of everything.",
      { { "macro.axis", 100 }, { "space.send.low", 30 }, { "space.send.mid", 30 },
        { "space.send.high", 30 }, { "space.size.a", 90 }, { "space.size.b", 90 }, { "space.decay.a", 4 },
        { "space.decay.b", 4 }, { "shimmer.amount", 90 }, { "shimmer.feedback", 80 }, { "shimmer.tone", 12000 },
        { "delay.centre", 30 }, { "out.trim", -3 },
        { "grain.soften", 40 } } },

    // Below: the mirror of Above, from just under the floor down to the Underworld and the Deep
    // Sea, then the experiments. below.mode 0 Underground, 1 Underwater. No Output Trim (D-137).
    { "Below: Under the Floor",
      "Just under the floor: muffled, as if from the room below.",
      { { "macro.axis", -35 }, { "below.cutoff", 1.2f }, { "below.leak", 20 },
        { "below.scoop", 97 }, { "grain.soften", 40 } } },
    { "Below: Shallow End",
      "Just under the water: muffled and gently moving.",
      { { "macro.axis", -35 }, { "below.mode", 1 }, { "below.cutoff", 1.3f },
        { "below.scoop", 97 }, { "grain.soften", 40 } } },
    { "Below: Buried",
      "Deeper underground: dark, narrow and heavy.",
      { { "macro.axis", -70 },
        { "below.scoop", 97 }, { "grain.soften", 40 } } },
    { "Below: Submerged",
      "Deeper under the water: dark and swimming.",
      { { "macro.axis", -70 }, { "below.mode", 1 },
        { "below.scoop", 97 }, { "grain.soften", 40 } } },
    { "Below: Basement Rave",
      "A party through the floor: heavy bass, a little crunch, a small room.",
      { { "macro.axis", -85 }, { "below.cutoff", 0.8f }, { "below.weight", 3 }, { "below.drive", 20 },
        { "below.room", 25 }, { "below.press", -20 },
        { "below.scoop", 97 }, { "grain.soften", 40 } } },
    { "Below: Bubbling",
      "Deep under the water, with a lively chorus and wobble, like bubbles rising.",
      { { "macro.axis", -90 }, { "below.mode", 1 }, { "below.chorus", 40 }, { "below.chorusRate", 0.8f },
        { "below.warble", 40 }, { "below.drift", 30 },
        { "below.scoop", 97 }, { "grain.soften", 40 } } },
    { "Below: Deep and Dark",
      "At the bottom of the earth, darker still, with a little of the sound leaking through.",
      { { "macro.axis", -100 }, { "below.cutoff", -0.5f }, { "below.leak", 25 }, { "below.diffuse", 30 },
        { "below.room", -15 },
        { "below.scoop", 97 }, { "grain.soften", 40 } } },
    { "Below: Deep Sea",
      "The bottom of the sea: dark, vast and slowly breathing.",
      { { "macro.axis", -100 }, { "below.mode", 1 }, { "below.cutoff", -0.5f }, { "below.vast", 30 },
        { "below.vastTime", 1 }, { "below.chorusRate", -1.5f }, { "below.breathe", 20 },
        { "below.scoop", 97 }, { "grain.soften", 40 } } },
    { "Below: Broken Radio",
      "Mono and driven, like a cheap radio heard from underground.",
      { { "macro.axis", -60 }, { "below.drive", 60 }, { "macro.width", 0 }, { "tone.bright", 30 },
        { "below.scoop", 97 }, { "grain.soften", 40 } } },
    { "Below: Underworld Shimmer",
      "The Underworld, with a dark shimmer climbing in minor thirds and a cloud of grains.",
      { { "macro.axis", -100 }, { "macro.shine", 40 }, { "grain.mix", 60 },
        { "below.scoop", 97 }, { "grain.soften", 40 } } },
    { "Below: Sunken Cathedral",
      "The deep sea with shimmer and grains: a vast, sunken space.",
      { { "macro.axis", -100 }, { "below.mode", 1 }, { "macro.shine", 60 }, { "grain.mix", 50 },
        { "macro.depth", 40 },
        { "below.scoop", 97 }, { "grain.soften", 40 } } },

    // Drums (D-166), John's picks of the Heaven A/B on his drum loop, 2026-12-12: "I like drum loop 4
    // alot, as well as 3". Heaven's width, height and room, without the grains and the shimmer that
    // smear the hits; the grains taken over at 0, since Heaven would bring them whatever is set.
    { "Above: Heaven for Drums",
      "Heaven for drums: as wide and high as it goes, without the grains and shimmer that smear hits.",
      { { "macro.axis", 100 }, { "grain.mix", 0 }, { "shimmer.amount", 0 } },
      { "grain.mix" } },
    { "Above: Heaven for Drums, Tight",
      "Heaven for a drum loop with a shorter room that ducks out of the way of every hit.",
      { { "macro.axis", 100 }, { "grain.mix", 0 }, { "shimmer.amount", 0 }, { "duck.amount", 100 },
        { "space.decay.a", 0.72 }, { "space.decay.b", 0.72 } },
      { "grain.mix" } },

    // Vocals (D-167), John's picks of two rounds of A/B on his vocal loop, 2026-12-12: "vocal heaven 2,
    // but i want the shimmer to sound like a choir behind the vocal", then Heaven 5; "Vocal space 2";
    // "vocal underwater 2, but it needs to sound wetter, fast chorus", then Underwater 4; "DEep Sea
    // Brighter, watch the resonance causing distortion", then Deep Sea 3.
    { "Above: Heaven for Vocals",
      "Heaven for a vocal: no grains, and a warm choir of shimmer that swells between the lines.",
      { { "macro.axis", 100 }, { "grain.mix", 0 }, { "shimmer.amount", 80 }, { "shimmer.feedback", 60 },
        { "shimmer.tone", 3500 }, { "duck.amount", 100 } },
      { "grain.mix" } },
    { "Above: Space for Vocals",
      "Space for a vocal: the room ducks while you sing and opens up between the words.",
      { { "macro.axis", 66.7 }, { "duck.amount", 100 },
        { "grain.soften", 40 } } },
    // Chorus speed +1.4 octaves, the control's top: John's take had +1.5, a tenth of a semitone faster.
    { "Below: Underwater for Vocals",
      "A vocal under water but still clear: brighter, wetter, with a fast chorus.",
      { { "macro.axis", -45 }, { "below.mode", 1 }, { "below.cutoff", 0.5 }, { "below.chorus", 50 },
        { "below.chorusRate", 1.4 }, { "below.room", 30 }, { "below.vast", 30 },
        { "below.scoop", 97 }, { "grain.soften", 40 } } },
    // Resonance taken over at -15%: none at all, as John's take (Deep Sea's own resonance, added
    // by the depths, would otherwise ring at the opened cutoff). Weight taken over at 6 dB, half
    // of Deep Sea's 12, which drove the vocal hot (John's pick of 12, 6, 0, D-169).
    { "Below: Deep Sea for Vocals",
      "The deep sea for a vocal: opened up, with no resonance to ring or distort.",
      { { "macro.axis", -100 }, { "below.mode", 1 }, { "below.vast", 30 }, { "below.vastTime", 1 },
        { "below.chorusRate", -1.5 }, { "below.breathe", 20 }, { "below.reso", -15 }, { "below.weight", 6 },
        { "below.scoop", 97 }, { "grain.soften", 40 } },
      { "below.reso", "below.weight" } },
};

inline constexpr int kCount = int (sizeof (kAll) / sizeof (kAll[0]));

} // namespace px::presets
