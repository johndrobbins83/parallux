// Press (D-71): what makes Underground feel compacted. What comes within 10 dB of the
// sound's own recent peak is held down 6 to 1, at once, and let up slowly. It only ever
// holds back: nothing is turned up (session rule 8). At 0 it is the sound, to the bit.
#pragma once
#include "engine/realtime.h"
#include <algorithm>
#include <cmath>

namespace px {

class Press
{
public:
    void prepare (double sampleRate) noexcept
    {
        recall_ = 1.0 - 1.0 / (8.0 * sampleRate);
        fall_ = 1.0 - 1.0 / (0.050 * sampleRate);
        down_ = 1.0 - std::exp (-1.0 / (0.0007 * sampleRate));
        up_ = 1.0 - std::exp (-1.0 / (0.050 * sampleRate));
        reset();
    }

    void reset() noexcept { recent_ = now_ = 0.0; gain_ = 1.0; }

    // What both sides are to be held down by, from the louder: 1 or less.
    float gain (float l, float r, float amount) noexcept PX_NONBLOCKING
    {
        const double a = std::max (std::fabs (double (l)), std::fabs (double (r)));
        recent_ = std::max (a, recent_ * recall_);
        now_ = std::max (a, now_ * fall_);
        const double over = now_ / std::max (1.0e-9, 0.3 * recent_);
        const double want = amount > 0.0f && over > 1.0 ? std::pow (over, -0.83 * double (amount)) : 1.0;
        gain_ += (want - gain_) * (want < gain_ ? down_ : up_);
        // Arrives, so that at 0 it is exactly out of the way.
        if (std::fabs (want - gain_) < 1.0e-9) gain_ = want;
        return float (gain_);
    }

private:
    double recall_ = 1.0, fall_ = 1.0, down_ = 1.0, up_ = 1.0, recent_ = 0.0, now_ = 0.0, gain_ = 1.0;
};

} // namespace px
