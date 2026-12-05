// Keep Level (D-87): the sound turned back up below the Axis, by a fixed amount for each step
// down, so that the bottom is a little softer than Land and no longer far quieter. A third
// exception to rule 8, by John's yes. Fixed, so it cannot pump or follow the music; never so
// much that a track comes out louder than Land.
//
// The tables, in dB at each tenth of Amount: on six of John's tracks at 0.89 of full (IVY LAB,
// SANTIGOLD, Piano Mysterious, SAX 1, HJERA BG MUSIC ONE, his dry vocal), what the middle track
// lost less 3 dB for the whole way down, and never more than the gentlest of them lost less
// 0.25 dB. Full Amount is then about 3 dB under Land on a typical track, 2 to 8 on all six.
#pragma once
#include "below/place.h"
#include "engine/finite.h"
#include <algorithm>
#include <cmath>

namespace px {

struct KeepLevel
{
    static constexpr float kUnderground[11] { 0.0f, 0.45f, 1.0f, 1.55f, 2.2f, 2.85f, 3.25f, 3.85f, 4.8f, 5.8f, 6.45f };
    static constexpr float kUnderwater[11]  { 0.0f, 0.05f, 0.75f, 1.55f, 2.65f, 3.75f, 4.25f, 4.85f, 5.2f, 5.55f, 5.9f };

    // How much is given back, in dB, at an Amount of 0 to 1: 0 exactly at 0.
    static float db (float amount, Place place) noexcept
    {
        if (! isFinite (amount) || ! (amount > 0.0f)) return 0.0f;
        const float* t = place == Place::Underwater ? kUnderwater : kUnderground;
        const float x = std::min (amount, 1.0f) * 10.0f;
        const int i = std::min (9, int (x));
        return t[i] + (t[i + 1] - t[i]) * (x - float (i));
    }

    static float gain (float amount, Place place) noexcept
    {
        const float d = db (amount, place);
        return d == 0.0f ? 1.0f : std::pow (10.0f, 0.05f * d);
    }
};

} // namespace px
