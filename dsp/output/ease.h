// Ease (D-73): holds a loud sound under the ceiling by turning it down, where the guard would
// cut its top off. It is not instead of the guard, which comes after it and stays (session
// rule 6). No delay, so a new peak is met as it comes, and is held for a while after, so
// that the next one of the same height is not bent at all. Only ever down, and both sides
// alike. Under four fifths of the ceiling it is the sound, to the bit.
#pragma once
#include "engine/realtime.h"
#include <algorithm>
#include <cmath>

namespace px {

class Ease
{
public:
    void prepare (double sampleRate) noexcept
    {
        hold_ = int (0.040 * sampleRate);
        up_ = 1.0 - std::exp (-1.0 / (0.250 * sampleRate));
        blend_ = float (1.0 / (0.040 * sampleRate));
        reset();
    }

    void reset() noexcept { gain_ = 1.0; on_ = 0.0f; left_ = 0; }

    // As if it had been wanted, or not, for long.
    void snap (bool wanted) noexcept { on_ = wanted ? 1.0f : 0.0f; gain_ = 1.0; left_ = 0; }

    bool full() const noexcept { return on_ == 1.0f; }

    // Nothing to do, now or later, until it is wanted.
    bool settled() const noexcept { return on_ == 0.0f; }

    void process (float& l, float& r, float ceiling, bool wanted) noexcept PX_NONBLOCKING
    {
        const float top = std::max (std::fabs (l), std::fabs (r)), knee = 0.8f * ceiling, room = ceiling - knee;
        // Where there is nothing to hold it can begin at once.
        if (wanted && gain_ == 1.0 && top <= knee) on_ = 1.0f;
        on_ = wanted ? std::min (1.0f, on_ + blend_) : std::max (0.0f, on_ - blend_);
        if (on_ == 0.0f) { gain_ = 1.0; left_ = 0; return; }
        // Up to the knee as it is; over it, less and less of it, and never the ceiling.
        const float want = top > knee && room > 0.0f ? (knee + room * std::tanh ((top - knee) / room)) / top : 1.0f;
        if (double (want) <= gain_) { gain_ = double (want); left_ = want < 1.0f ? hold_ : 0; }
        else if (left_ > 0) --left_;
        else
        {
            // In doubles: in floats it would stop short of 1.
            gain_ += (double (want) - gain_) * up_;
            if (want == 1.0f && gain_ > 0.9999999) gain_ = 1.0;
        }
        if (gain_ == 1.0) return;
        const float g = float (1.0 + (gain_ - 1.0) * double (on_));
        l *= g;
        r *= g;
    }

private:
    int hold_ = 1, left_ = 0;
    double up_ = 1.0, gain_ = 1.0;
    float blend_ = 1.0f, on_ = 0.0f;
};

} // namespace px
