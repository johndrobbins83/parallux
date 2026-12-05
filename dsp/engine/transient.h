// Finds the hits. A fast peak follower is compared with its own slow average:
// a hit is the fast one getting ahead by so many dB. A ratio, so a quiet track
// and a loud one are read alike, down to a floor that keeps hiss from counting.
//
// After a hit it holds for 40 ms, and until the follower has come back down to
// half the threshold, so one hit is one hit.
#pragma once
#include "engine/finite.h"
#include "engine/realtime.h"
#include <algorithm>
#include <cmath>

namespace px {

class TransientDetector
{
public:
    void prepare (double sampleRate)
    {
        release_ = float (std::exp (-1.0 / (0.025 * sampleRate)));
        average_ = float (std::exp (-1.0 / (0.025 * sampleRate)));
        holdLength_ = std::max (1, int (0.040 * sampleRate));
        reset();
    }

    void reset() noexcept
    {
        fast_ = slow_ = strength_ = 0.0f;
        hold_ = 0;
        armed_ = true;
    }

    // By reference throughout: a bad number taken by value may never be checked
    // at all under fast-math (D-29).

    // env.sens, 0 to 1. The threshold runs from 17 dB down to 5.
    void setSensitivity (const float& s) noexcept
    {
        const float db = 17.0f - 12.0f * std::clamp (finiteOrZero (s), 0.0f, 1.0f);
        threshold_ = std::pow (10.0f, db / 20.0f);
        rearm_     = std::pow (10.0f, 0.5f * db / 20.0f);
    }

    // True on the sample a hit is found.
    bool process (const float& left, const float& right) noexcept PX_NONBLOCKING
    {
        // Either channel: the mid would miss a hit that is only in the side.
        const float x = std::max (std::min (std::fabs (finiteOrZero (left)),  1000.0f),
                                  std::min (std::fabs (finiteOrZero (right)), 1000.0f));
        fast_ = std::max (x, fast_ * release_);
        slow_ = fast_ + (slow_ - fast_) * average_;
        if (fast_ < 1.0e-20f) fast_ = 0.0f;
        if (slow_ < 1.0e-20f) slow_ = 0.0f;

        // Compared without dividing: fast against so many times slow.
        const float f = fast_ + kFloor, s = slow_ + kFloor;
        if (hold_ > 0) --hold_;
        else if (! armed_ && f < s * rearm_) armed_ = true;

        if (! armed_ || f < s * threshold_)
            return false;

        armed_ = false;
        hold_ = holdLength_;
        strength_ = std::min (1.0f, f / s * 0.1f);
        return true;
    }

    // The peak follower, for what holds a hit open (D-95).
    float level() const noexcept { return fast_; }

    // How far the last hit stood out: 1 at 20 dB or more.
    float strength() const noexcept { return strength_; }

private:
    static constexpr float kFloor = 1.0e-3f;      // -60 dBFS

    float release_ = 0.0f, average_ = 0.0f;
    float fast_ = 0.0f, slow_ = 0.0f, strength_ = 0.0f;
    float threshold_ = 3.548134f, rearm_ = 1.883649f;      // 11 dB, the default 50%
    int hold_ = 0, holdLength_ = 1;
    bool armed_ = true;
};

} // namespace px
