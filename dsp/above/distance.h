// Distance: where a band is, from 1 metre away (0) to the horizon (1), in equal
// steps of ratio (D-57, D-58). Three things follow the metres: the direct sound
// fades 6 dB a doubling, the air takes its treble, and the room takes over, since
// it fades only a quarter as much. The direct sound is never delayed, so there is
// no latency, and at 0 it passes untouched to the bit.
//
// The room is not here. A send of 0 dB into a room of unit energy is as loud as
// the input, so the space engine has to keep to that.
#pragma once
#include "engine/finite.h"
#include "engine/realtime.h"
#include "engine/smooth.h"
#include <algorithm>
#include <cmath>

// One copy of the code, called for left and for right. Inlined twice, fast-math
// may round the two apart, and a mono sound would not stay quite mono (D-48).
#if defined (_MSC_VER)
  #define PX_ONE_COPY __declspec (noinline)
#elif defined (__clang__)
  #define PX_ONE_COPY __attribute__ ((noinline))
#else
  #define PX_ONE_COPY __attribute__ ((noinline, noclone))
#endif

namespace px {

struct StereoFrame { float left = 0.0f, right = 0.0f; };

// One band's. By reference where a bad number could arrive (D-29).
class Distance
{
public:
    static constexpr float kHorizon = 71.0f;      // the default, in metres
    static constexpr float kNear = 5.0f, kFar = 1000.0f;

    // How far away that is, in metres, and what the direct sound has lost by there.
    static float metres (float distance, float horizon) noexcept { return std::pow (horizon, distance); }
    static float fadeDb (float metres) noexcept { return 6.0f * std::log2 (metres); }

    void prepare (double sampleRate)
    {
        sr_ = sampleRate;
        for (auto* s : { &gain_, &send_, &air_, &blend_ })
            s->prepare (sampleRate, 20.0f);
        update();
        reset();
    }

    void reset() noexcept
    {
        for (auto& c : state_) for (auto& s : c) s = 0.0f;
        snap();
    }

    // Jump to what was last asked for, with no ramp.
    void snap() noexcept
    {
        gain_.snap (toGain_); send_.snap (toSend_); air_.snap (toAir_); blend_.snap (toBlend_);
    }

    // dist.<band>, 0 to 1.
    void setDistance (const float& d) noexcept
    {
        if (! isFinite (d)) return;
        const float v = std::clamp (d, 0.0f, 1.0f);
        if (v != distance_) { distance_ = v; update(); }
    }

    // dist.horizon, in metres: where 1 is.
    void setHorizon (const float& metres) noexcept
    {
        if (! isFinite (metres)) return;
        const float v = std::clamp (metres, kNear, kFar);
        if (v != horizon_) { horizon_ = v; update(); }
    }

    // dist.air, 0 to 3: how much the air takes. 1 is about what air does, 0 nothing.
    void setAir (const float& amount) noexcept
    {
        if (! isFinite (amount)) return;
        const float v = std::clamp (amount, 0.0f, 3.0f);
        if (v != airAmount_) { airAmount_ = v; update(); }
    }

    // space.send.<band>, 0 to 1: sent to the room on top of what the distance sends.
    void setSend (const float& s) noexcept
    {
        if (! isFinite (s)) return;
        const float v = std::clamp (s, 0.0f, 1.0f);
        if (v != extra_) { extra_ = v; update(); }
    }

    // l and r become the direct sound. What goes to the room is added to toRoom.
    void process (float& l, float& r, StereoFrame& toRoom) noexcept PX_NONBLOCKING
    {
        const Now now { gain_.next(), send_.next(), air_.next(), blend_.next() };
        channel (l, toRoom.left,  state_[0], now);
        channel (r, toRoom.right, state_[1], now);
    }

    bool settled() const noexcept
    {
        return gain_.settled() && send_.settled() && air_.settled() && blend_.settled();
    }

private:
    struct Now { float gain, send, air, blend; };

    PX_ONE_COPY static void channel (float& io, float& toRoom, float (&state)[2], const Now& now) noexcept PX_NONBLOCKING
    {
        const float in = finiteOrZero (io);

        // Two equal one-poles, 12 dB an octave without a corner: -6 dB at the cutoff.
        float x = std::clamp (in, -1.0e6f, 1.0e6f);      // so that the state cannot overflow
        for (float& s : state)
        {
            const float v = (x - s) * now.air;
            x = v + s;
            s = x + v;
            if (std::fabs (s) < 1.0e-20f) s = 0.0f;
        }

        const float y = in + (x - in) * now.blend;
        io = y * now.gain;
        toRoom += y * now.send;
    }

    void update() noexcept
    {
        const float m = metres (distance_, horizon_), fade = fadeDb (m);
        toGain_ = std::pow (10.0f, -fade / 20.0f);

        // The room comes in over the first 15% of the way, 10 dB under the sound
        // close by, and from there on fades a quarter as much as the sound does.
        const float in = std::min (1.0f, distance_ / 0.15f);
        toSend_ = in * in * (3.0f - 2.0f * in) * std::pow (10.0f, (-10.0f - 0.25f * fade) / 20.0f) + extra_;

        // Air takes 0.1 dB a metre at 10 kHz and four times that an octave up. This
        // is where it has taken 6, which is what the filter does at its cutoff.
        // Never further open than 24 kHz, whatever the sample rate.
        const double hz = std::min (24000.0, 10000.0 * std::sqrt (60.0 / std::max (1.0e-3, double (m) * double (airAmount_))));
        const double t = std::tan (3.14159265358979 * std::min (hz / sr_, 0.49));
        toAir_ = float (t / (1.0 + t));

        // It comes in as the air reaches down from 24 to 14 kHz, so it has no step.
        // Near to, the air is always over 24.
        toBlend_ = float (std::clamp ((24000.0 - hz) / 10000.0, 0.0, 1.0));

        gain_.setTarget (toGain_); send_.setTarget (toSend_); air_.setTarget (toAir_); blend_.setTarget (toBlend_);
    }

    double sr_ = 48000.0;
    float distance_ = 0.0f, horizon_ = kHorizon, airAmount_ = 1.0f, extra_ = 0.0f;
    float toGain_ = 1.0f, toSend_ = 0.0f, toAir_ = 0.0f, toBlend_ = 0.0f;   // where the ramps are going
    Smooth gain_, send_, air_, blend_;
    float state_[2][2] {};
};

} // namespace px
