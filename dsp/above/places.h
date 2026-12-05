// The places along the Axis (D-76): Underground or Underwater below, Land at 0, Sky, Space
// and Heaven above. Each place is an amount added to the controls as they are set, so that
// at 0 everything is exactly as set (rule 7), and at Space a Send turned up is Space with
// more room. Between two places it moves in a straight line; the chain smooths the rest.
#pragma once
#include "above/granular.h"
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
    // Heaven's trim -9 (was -10.5): "poles are still a tad quiet compared to the land" (D-99).
    static constexpr Place3 kHeaven { 1.0f, 1.0f, 0.30f, 0.7f, 0.4f, 3.33f, 2.0f,   0.15f, 0.0f, 0.5f, -9.0f,  0.4f, -0.2f, 0.55f, 40.0f };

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

// The granular cloud along the Axis (D-92): John's own settings, 2026-12-05, from his screenshots.
// None at Land or Sky; from Sky it comes in, to all of his Space shot at Space; on to his Heaven
// shot at Heaven, at full mix: "Heaven needs the grains to be a little stronger" (D-93). Below,
// none until -80; from there to the bottom, Hell, a dark cloud comes in: "grains should disappear
// until you get to hell at the bottom then we are going for a dark ominous vibe" (D-93). What the
// Axis gives is added to the cloud as it is set, as with the other places.
struct CloudPlaces
{
    // The room each sends the cloud to (D-94), proposed for John's ears: a little at Space, more at
    // Heaven, and half at Hell.
    static GrainParams space() noexcept  { GrainParams g = make (0.832f, 188.0f, 25.0f, 0.716f, 0.30f, 0.60f, 0.244f, 0.5f, GrainShape::smooth); g.room = 0.3f; return g; }
    static GrainParams heaven() noexcept { GrainParams g = make (1.0f, 358.0f, 35.0f, 0.932f, 0.592f, 0.60f, 0.868f, 0.5f, GrainShape::clear); g.room = 0.6f; return g; }
    // Hell: an octave down, scattered by octaves (-24 to 0), long, soft, half backwards, all
    // across. Proposed, for John's ears.
    static GrainParams below() noexcept
    {
        GrainParams g = make (0.70f, 400.0f, 20.0f, 0.5f, 0.4f, 1.0f, 0.5f, 0.8f, GrainShape::smooth);
        g.pitch = -12.0f; g.scale = GrainScale::octaves; g.room = 0.5f;
        return g;
    }
    static constexpr float kBelowFrom = 0.8f;       // none above -80

    // How much of the cloud the Axis brings at a, 0 to 1, and the settings it moves towards.
    struct At { float weight = 0.0f; GrainParams g; };
    static At at (float a) noexcept
    {
        At o;
        if (! isFinite (a) || a == 0.0f) return o;
        if (a < 0.0f)
        {
            o.weight = std::clamp ((-a - kBelowFrom) / (1.0f - kBelowFrom), 0.0f, 1.0f);
            o.g = below();
            return o;
        }
        const float x = std::min (a, 1.0f) * 3.0f;
        if (x <= 1.0f) return o;                                    // Land to Sky: none
        if (x <= 2.0f) { o.weight = x - 1.0f; o.g = space(); return o; }
        // Space to Heaven: one shot into the other; the shape changes half way.
        const float f = x - 2.0f;
        const GrainParams p = space(), q = heaven();
        auto mix = [f] (float u, float v) { return u + (v - u) * f; };
        o.weight = 1.0f;
        o.g = make (mix (p.mix, q.mix), mix (p.sizeMs, q.sizeMs), mix (p.density, q.density), mix (p.spread, q.spread),
                    mix (p.position, q.position), mix (p.panSpread, q.panSpread), mix (p.reverse, q.reverse),
                    mix (p.timing, q.timing), f < 0.5f ? p.shape : q.shape);
        o.g.room = mix (p.room, q.room);
        return o;
    }

private:
    static GrainParams make (float mix, float size, float density, float spread, float position, float pan, float reverse,
                             float timing, GrainShape shape) noexcept
    {
        GrainParams g;
        g.mix = mix; g.sizeMs = size; g.density = density; g.spread = spread; g.position = position;
        g.panSpread = pan; g.reverse = reverse; g.timing = timing; g.shape = shape;
        g.pitch = 0.0f; g.scale = GrainScale::fifths;
        return g;
    }
};

} // namespace px
