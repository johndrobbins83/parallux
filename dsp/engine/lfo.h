// An LFO, free-running or locked to the host's song position. Output -1 to +1.
//
// Locked, its value depends only on where the song is, so the same bar always
// sounds the same and two exports match. That includes the random shape, which
// is a function of the cycle number rather than of a running generator.
//
// Anything that would make the output jump (a loop, a seek, a new shape or
// rate) becomes a 20 ms glide, so nothing downstream has to smooth it again.
#pragma once
#include "engine/realtime.h"
#include <algorithm>
#include <cmath>
#include <cstdint>

namespace px {

enum class LfoShape { Sine = 0, Triangle = 1, Random = 2 };

class Lfo
{
public:
    void prepare (double sampleRate)
    {
        sr_ = sampleRate;
        decay_ = std::exp (-1.0 / (0.020 * sampleRate));
        reset();
    }

    // Back to the start. The next syncTo lands without a glide.
    void reset() noexcept { position_ = 0.0; offset_ = 0.0; fresh_ = true; }

    // Drop any glide in progress.
    void snap() noexcept { offset_ = 0.0; }

    void setSeed (std::uint32_t seed) noexcept { seed_ = seed; }

    void setShape (LfoShape s) noexcept
    {
        if (s == shape_) return;
        const double before = output();
        shape_ = s;
        glideFrom (before);
    }

    void setFree (double hz) noexcept
    {
        synced_ = false;
        perSample_ = std::clamp (hz, 0.01, 20.0) / sr_;
    }

    // quarters: the length of one cycle in quarter notes, as hosts count song
    // position. One bar of 4/4 is 4.
    void setSynced (double quarters, double bpm) noexcept
    {
        synced_ = true;
        quarters_ = std::max (quarters, 1.0 / 64.0);
        perSample_ = std::clamp (bpm, 1.0, 1000.0) / (60.0 * quarters_ * sr_);
    }

    // Call at the start of each block, after setSynced, with the host's song
    // position. While the transport is stopped it keeps running from where it is.
    void syncTo (double songQuarters, bool playing) noexcept PX_NONBLOCKING
    {
        if (! synced_ || ! playing) return;
        const double before = output();
        position_ = songQuarters / quarters_;
        if (fresh_) { offset_ = 0.0; fresh_ = false; }
        else glideFrom (before);
    }

    float next() noexcept PX_NONBLOCKING
    {
        const double v = output();
        position_ += perSample_;
        offset_ *= decay_;
        fresh_ = false;
        return float (v);
    }

private:
    double output() const noexcept { return std::clamp (value() + offset_, -1.0, 1.0); }

    void glideFrom (double before) noexcept { offset_ = before - value(); }

    double value() const noexcept
    {
        const double cycle = std::floor (position_), t = position_ - cycle;
        switch (shape_)
        {
            case LfoShape::Sine:     return std::sin (6.283185307179586 * t);
            case LfoShape::Triangle: return t < 0.25 ? 4.0 * t : (t < 0.75 ? 2.0 - 4.0 * t : 4.0 * t - 4.0);
            case LfoShape::Random:
            {
                // A new random target each cycle, eased into, so it never steps.
                const double a = random (std::int64_t (cycle)), b = random (std::int64_t (cycle) + 1);
                const double ease = t * t * (3.0 - 2.0 * t);
                return a + (b - a) * ease;
            }
        }
        return 0.0;
    }

    // splitmix64: a well-mixed value from the cycle number alone.
    double random (std::int64_t n) const noexcept
    {
        std::uint64_t z = std::uint64_t (n) * 0x9E3779B97F4A7C15ull
                        + (std::uint64_t (seed_) << 17) + 0x9E3779B97F4A7C15ull;
        z = (z ^ (z >> 30)) * 0xBF58476D1CE4E5B9ull;
        z = (z ^ (z >> 27)) * 0x94D049BB133111EBull;
        z ^= z >> 31;
        return double (z >> 11) / 4503599627370496.0 - 1.0;
    }

    double sr_ = 48000.0, perSample_ = 0.5 / 48000.0, quarters_ = 4.0;
    double position_ = 0.0, offset_ = 0.0, decay_ = 0.0;
    std::uint32_t seed_ = 0;
    LfoShape shape_ = LfoShape::Sine;
    bool synced_ = false, fresh_ = true;
};

} // namespace px
