// Distance: pushes a band away. One control moves three things together: the
// direct sound drops, its treble closes, and more of it is sent to the room. The
// direct sound is never delayed, so there is no latency, and at 0 it passes
// untouched to the bit (D-48). The room has its own pre-delay (D-51).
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
    static constexpr float kDropDb = 12.0f;       // direct, at 100%
    static constexpr float kSend   = 0.5011872f;  // -6 dB, at 100%
    static constexpr float kAir    = 6000.0f;     // the default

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

    // dist.air: where the treble has closed to at 100%. 20 kHz is open.
    void setAir (const float& hz) noexcept
    {
        if (! isFinite (hz)) return;
        const float v = std::clamp (hz, 1000.0f, 20000.0f);
        if (v != airHz_) { airHz_ = v; update(); }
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
        toGain_ = std::pow (10.0f, -kDropDb * distance_ / 20.0f);
        toSend_ = kSend * distance_ + extra_;

        // Closing in equal steps of pitch from 24 kHz, whatever the sample rate,
        // so that a project exported at another one sounds alike.
        const double hz = 24000.0 * std::pow (double (airHz_) / 24000.0, double (distance_));
        const double t = std::tan (3.14159265358979 * std::min (hz / sr_, 0.49));
        toAir_ = float (t / (1.0 + t));

        // The filter itself comes in over the first 10% of distance, and goes out
        // over the last 2 kHz of air, so neither end has a step.
        toBlend_ = std::min (1.0f, distance_ * 10.0f) * std::min (1.0f, (20000.0f - airHz_) / 2000.0f);

        gain_.setTarget (toGain_); send_.setTarget (toSend_); air_.setTarget (toAir_); blend_.setTarget (toBlend_);
    }

    double sr_ = 48000.0;
    float distance_ = 0.0f, airHz_ = kAir, extra_ = 0.0f;
    float toGain_ = 1.0f, toSend_ = 0.0f, toAir_ = 0.0f, toBlend_ = 0.0f;   // where the ramps are going
    Smooth gain_, send_, air_, blend_;
    float state_[2][2] {};
};

} // namespace px
