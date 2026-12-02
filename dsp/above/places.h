// The places along the Axis (D-76): Underground or Underwater below, Land at 0, Sky, Space
// and Heaven above. Each place is an amount added to the controls as they are set, so that
// at 0 everything is exactly as set (rule 7), and at Space a Send turned up is Space with
// more room. Between two places it moves in a straight line; the chain smooths the rest.
#pragma once
#include "engine/finite.h"
#include <algorithm>
#include <cmath>

namespace px {

// What a place adds, or for the rooms multiplies, over Land.
struct Place3
{
    float width, lift, dist, send;          // added: width 1.0 = 100%
    float size, decayTimes, dampTimes;      // the rooms: size added, decay and damping multiplied
    float echo, feedback, halo;             // added: to the delay and the shimmer, each of left, centre, right
    float trimDb;                           // the output turned down by, so that a place is not louder than Land
    float attack, sustain, duck, releaseMs; // added: the shaper and the duck (D-81)
};

struct Places
{
    // John's go to the proposal (D-76), for his ears: Land, Sky, Space, Heaven. The trims from
    // seven of John's tracks at 0.89 of full, the middle one at Land (D-79): Space was 1.6 dB over
    // it before -3 of trim, Heaven 1.6 before -8.5 (and up to 11); Sky 1.3 to 2.6 under, left so. The shaper and the duck (D-81): Space ducked lightly and slower to come
    // back; Heaven crisp in a big room, as on the page (duck 55, attack +40, sustain -20, 220 ms).
    static constexpr Place3 kLand   { 0.0f, 0.0f, 0.0f,  0.0f, 0.0f, 1.0f,  1.0f,   0.0f,  0.0f, 0.0f,  0.0f,   0.0f,  0.0f, 0.0f,  0.0f };
    static constexpr Place3 kSky    { 0.4f, 0.2f, 0.15f, 0.2f, 0.0f, 1.0f,  1.5f,   0.0f,  0.0f, 0.0f,  0.0f,   0.0f,  0.0f, 0.0f,  0.0f };
    static constexpr Place3 kSpace  { 0.7f, 0.5f, 0.40f, 0.5f, 0.3f, 2.78f, 0.583f, 0.3f,  0.2f, 0.0f, -4.5f,   0.0f,  0.0f, 0.30f, 120.0f };
    static constexpr Place3 kHeaven { 1.0f, 1.0f, 0.30f, 0.7f, 0.4f, 3.33f, 2.0f,   0.15f, 0.0f, 0.5f, -10.5f,  0.4f, -0.2f, 0.55f, 40.0f };

    // Where on the Axis, 0 to 1 above: the place, blended.
    static Place3 at (float above) noexcept
    {
        const float x = std::clamp (above, 0.0f, 1.0f) * 3.0f;
        const Place3* p[4] { &kLand, &kSky, &kSpace, &kHeaven };
        const int i = std::min (2, int (x));
        const float f = x - float (i);
        const Place3& a = *p[i];
        const Place3& b = *p[i + 1];
        auto mix = [f] (float u, float v) { return u + (v - u) * f; };
        // The rooms' times in ratio, so that each step of the Axis is as long a step as the next.
        auto ratio = [f] (float u, float v) { return u * std::pow (v / u, f); };
        return { mix (a.width, b.width), mix (a.lift, b.lift), mix (a.dist, b.dist), mix (a.send, b.send),
                 mix (a.size, b.size), ratio (a.decayTimes, b.decayTimes), ratio (a.dampTimes, b.dampTimes),
                 mix (a.echo, b.echo), mix (a.feedback, b.feedback), mix (a.halo, b.halo), mix (a.trimDb, b.trimDb),
                 mix (a.attack, b.attack), mix (a.sustain, b.sustain), mix (a.duck, b.duck), mix (a.releaseMs, b.releaseMs) };
    }
};

} // namespace px
