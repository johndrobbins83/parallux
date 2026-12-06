// Brightness (D-110): the front panel's tone control, where AIR was. A first-order shelf at 2.5 kHz,
// the same on both sides: up to 8 dB more of the top at +100%, 8 dB less at -100%. Both sides alike,
// so the mono fold and the correlation are as they were; at 0 it is not run at all, so the plugin
// nulls. Turned up, the top is louder, and the guard and the ceiling after it see that.
#pragma once
#include "engine/finite.h"
#include "engine/realtime.h"
#include "engine/smooth.h"
#include <algorithm>
#include <cmath>

namespace px {

class Bright
{
public:
    static constexpr float kHz = 2500.0f, kMostDb = 8.0f;

    void prepare (double sampleRate)
    {
        // A one-pole low-pass by the bilinear transform: unlike engine/onepole.h's, it is nothing at
        // all at the top, so the shelf reaches its whole 8 dB there, cut as well as boost.
        const double g = std::tan (3.14159265358979 * double (kHz) / sampleRate);
        k_ = float (g / (1.0 + g));
        reset();
        gain_.prepare (sampleRate, 30.0f);
        gain_.snap (1.0f);
    }

    void reset() noexcept { s_[0] = s_[1] = 0.0f; }

    // -1 to +1; a bad number leaves it as it was (D-29).
    void setAmount (float amount) noexcept
    {
        if (! isFinite (amount)) return;
        gain_.setTarget (std::pow (10.0f, 0.05f * kMostDb * std::clamp (amount, -1.0f, 1.0f)));
    }
    void snap() noexcept { gain_.snap (gain_.target()); }

    // Whether it does anything: at 1, settled, it is passed by.
    bool active() const noexcept { return gain_.target() != 1.0f || ! gain_.settled(); }
    bool settled() const noexcept { return gain_.settled(); }

    void process (float& l, float& r) noexcept PX_NONBLOCKING
    {
        if (! active()) { reset(); return; }
        const float g = gain_.next();
        const float lowL = low (0, l), lowR = low (1, r);
        l = lowL + (l - lowL) * g;
        r = lowR + (r - lowR) * g;
    }

private:
    float low (int c, float x) noexcept
    {
        const float v = (x - s_[c]) * k_, y = v + s_[c];
        s_[c] = y + v;
        return y;
    }

    float k_ = 0.0f, s_[2] {};
    Smooth gain_;
};

} // namespace px
