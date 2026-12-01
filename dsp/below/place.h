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
    float press = 0.0f, wide = 0.0f, chorus = 0.0f, vast = 0.0f, drift = 0.0f;
    float soft = 0.0f, leak = 0.0f, breathe = 0.0f;
    float breatheRate = 0.0f;               // octaves
    float chorusRate = 0.0f, vastTime = 0.0f, driftRate = 0.0f;     // octaves

    // The sum is held to its range by the stage itself, which also ignores bad numbers.
    SubterraneanParams settings() const noexcept
    {
        SubterraneanParams s = place == Place::Underwater ? SubterraneanParams::underwater() : SubterraneanParams::underground();
        s.amount = amount;
        if (slope > 0) s.slope = slope;
        s.cutoff   *= std::exp2 (cutoff);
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

} // namespace px
