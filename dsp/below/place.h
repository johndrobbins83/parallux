// The places under Land, and what is added to them (D-69). A place's own settings are
// John's; every control here is a distance from them, so at 0 a place is as chosen,
// and a changed place keeps what was added.
#pragma once
#include "below/subterranean.h"

namespace px {

enum class Place { Underground = 0, Underwater = 1 };

struct Below
{
    float amount = 0.0f;                    // below.amount, 0-1
    Place place  = Place::Underground;      // below.mode
    int   slope  = 0;                       // below.slope: 0 the place's own, or 1-4
    float cutoff = 0.0f, ringAt = 0.0f, warbleRate = 0.0f, weightAt = 0.0f;     // octaves
    float weight = 0.0f;                    // dB
    float reso = 0.0f, narrow = 0.0f, ring = 0.0f, warble = 0.0f, smear = 0.0f, room = 0.0f, drive = 0.0f;
    float edge   = 1.0f;                    // below.edge, 0-1
    float tone = 0.0f;                      // below.tone, octaves
    // How soon the cutoff comes down on the way: John's pick of three sweeps, 2026-12-06 (D-109).
    float early = 0.7f;
    float wetEarly = 0.5f;                  // how soon Underwater's chorus and vastness come in: John's pick (D-109)
    float press = 0.0f, wide = 0.0f, chorus = 0.0f, vast = 0.0f, drift = 0.0f;
    float soft = 0.0f, leak = 0.0f, breathe = 0.0f;
    float breatheRate = 0.0f;               // octaves
    float scoop = 0.0f;                     // below.scoop, 0-1: the peaks of it turned down (John, D-184)
    float chorusRate = 0.0f, vastTime = 0.0f, driftRate = 0.0f;     // octaves

    // The sum is held to its range by the stage itself, which also ignores bad numbers.
    SubterraneanParams settings() const noexcept
    {
        SubterraneanParams s = place == Place::Underwater ? SubterraneanParams::underwater() : SubterraneanParams::underground();
        s.amount = amount;
        if (slope > 0) s.slope = slope;
        s.cutoff   *= std::exp2 (cutoff);
        s.early = early;
        s.wetEarly = wetEarly;
        s.ringHz   *= std::exp2 (ringAt);
        s.warbleHz *= std::exp2 (warbleRate);
        s.weightHz *= std::exp2 (weightAt);
        s.weight += weight;
        s.reso += reso;
        s.narrow += narrow;
        s.ring += ring;
        s.warble += warble;
        s.smear += smear;
        s.room += room;
        s.drive += drive;
        s.edge = edge;
        s.lastHz *= std::exp2 (tone);
        s.press += press;
        s.soft += soft;
        s.leak += leak;
        s.breathe += breathe;
        s.breatheHz *= std::exp2 (breatheRate);
        s.water.wide += wide;
        s.water.chorus += chorus;
        s.water.vast += vast;
        s.water.drift += drift;
        s.water.chorusHz *= std::exp2 (chorusRate);
        s.water.vastSeconds *= std::exp2 (vastTime);
        s.water.driftHz *= std::exp2 (driftRate);
        return s;
    }
};

// The two lower levels (D-99): John's own settings, 2026-12-04, from his two screenshots of the Below
// page "for the 2 lower levels": Hell for Underground (taken at -73) and Deep Sea for Underwater (at
// -76.6). What each adds to the place, at the bottom of the Axis; from -80 they come in, all of it at
// -100, on top of what the Below page sets. In the units of Below: shares 0-1, dB, octaves.
struct Depths
{
    static Below deepSea() noexcept
    {
        Below d;
        // Drive 0.15, not John's 0.544 from his screenshot: the same artifacts as Hell, the same
        // fix (John, 2026-12-06, D-104). Underwater has no drive of its own, so this is all of it.
        d.press = 0.24f; d.drive = 0.15f; d.cutoff = 0.44f; d.reso = 1.0f; d.narrow = 0.856f;
        // No leak: on a vocal its consonants fizzed through as a little distortion (John's A/B,
        // D-164; was 0.488). Hell had none already.
        d.breathe = 0.672f; d.breatheRate = 0.59f; d.weight = 12.0f; d.soft = 0.272f; d.leak = 0.0f;
        d.warble = 0.736f; d.warbleRate = 1.91f; d.smear = 1.0f; d.room = 1.0f; d.wide = 1.0f;
        d.drift = 1.0f; d.driftRate = 1.46f; d.chorus = 1.0f; d.chorusRate = 1.40f; d.vast = 1.0f; d.vastTime = 1.20f;
        return d;
    }
    // As Deep Sea but Press 0, Breathe Speed 0, Soften 0, Leak 0, Room -50.4%, Chorus Speed 0, Vastness +49.6%,
    // and Drive +0.10 (D-104).
    static Below hell() noexcept
    {
        Below d = deepSea();
        d.press = 0.0f; d.breatheRate = 0.0f; d.soft = 0.0f; d.leak = 0.0f; d.room = -0.504f; d.chorusRate = 0.0f; d.vast = 0.496f;
        // Drive 0.15 in all with Underground's 0.05, not 0.594: John, 2026-12-06, on a bare piano,
        // heard the drive's products as distortion artifacts and chose 0.15 of four renders (D-104).
        d.drive = 0.10f;
        return d;
    }
    static constexpr float kFrom = 0.7f;    // none above -70: John took his shots at -73 and -76.6

    // How much of it at a below-Land Axis of a (0 to 1 down).
    static float weight (float a) noexcept
    {
        return std::clamp ((a - kFrom) / (1.0f - kFrom), 0.0f, 1.0f);
    }

    // With Keep Level on, the lower level turned back up by w of this, in dB: Hell on John's seven
    // test tracks went 3.9 dB further under Land than the bottom did before (the middle one), and
    // "poles are still a tad quiet compared to the land" (D-99). Deep Sea lost nothing: 0.
    static constexpr float kKeepHellDb = 4.5f, kKeepDeepSeaDb = 0.0f;
    // And on the way to Hell, what its filters take before its own keep and its cloud give it back
    // (D-133): on six test files, by tenths of w, how far under the straight line from -70's level
    // to -100's the sound fell, on average (3.6 to 7.1 dB at the deepest, by file). 0 at both ends,
    // so -70 and -100 are as they were. Deep Sea has no such valley (within 0.5 dB): none.
    static constexpr float kHellFillDb[11] { 0.0f, 0.18f, 1.58f, 3.39f, 4.63f, 5.37f, 5.48f, 4.79f, 3.21f, 1.26f, 0.0f };
    static float fillDb (float w, Place place) noexcept
    {
        if (place == Place::Underwater || ! (w > 0.0f)) return 0.0f;
        const float x = std::min (w, 1.0f) * 10.0f;
        const int i = std::min (9, int (x));
        return kHellFillDb[i] + (kHellFillDb[i + 1] - kHellFillDb[i]) * (x - float (i));
    }
    static float keep (float w, Place place) noexcept
    {
        const float d = (place == Place::Underwater ? kKeepDeepSeaDb : kKeepHellDb) * std::clamp (w, 0.0f, 1.0f) + fillDb (w, place);
        return d == 0.0f ? 1.0f : std::pow (10.0f, 0.05f * d);
    }

    // The place's own lower level, added to what is set, by w.
    static void add (Below& b, float w) noexcept
    {
        if (! (w > 0.0f)) return;
        const Below d = b.place == Place::Underwater ? deepSea() : hell();
        b.cutoff += w * d.cutoff; b.ringAt += w * d.ringAt; b.warbleRate += w * d.warbleRate; b.weightAt += w * d.weightAt;
        b.weight += w * d.weight;
        b.reso += w * d.reso; b.narrow += w * d.narrow; b.ring += w * d.ring; b.warble += w * d.warble; b.smear += w * d.smear;
        b.room += w * d.room; b.drive += w * d.drive;
        b.tone += w * d.tone;
        b.press += w * d.press; b.wide += w * d.wide; b.chorus += w * d.chorus; b.vast += w * d.vast; b.drift += w * d.drift;
        b.soft += w * d.soft; b.leak += w * d.leak; b.breathe += w * d.breathe;
        b.breatheRate += w * d.breatheRate; b.chorusRate += w * d.chorusRate; b.vastTime += w * d.vastTime; b.driftRate += w * d.driftRate;
    }
};

} // namespace px
