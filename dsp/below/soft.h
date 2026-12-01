// Softer attacks (D-72, D-74), before the low-pass: what comes up quicker than the sound has
// lately been is held back, 10 dB at most, and let go over 60 ms. It only holds back. At 0
// it is the sound, to the bit.
//
// And the leak: what comes through a crack, 2 to 4 kHz of the middle of the source, so far
// under the body, whatever the track. It adds, by John's yes (D-74), and never more than
// there was of it in the source.
#pragma once
#include "engine/realtime.h"
#include <algorithm>
#include <cmath>

namespace px {

class Soften
{
public:
    void prepare (double sampleRate) noexcept
    {
        fall_ = 1.0 - 1.0 / (0.030 * sampleRate);
        rise_ = 1.0 / (0.050 * sampleRate);
        sink_ = 1.0 / (0.030 * sampleRate);
        down_ = 1.0 - std::exp (-1.0 / (0.0005 * sampleRate));
        up_ = 1.0 - std::exp (-1.0 / (0.060 * sampleRate));
        reset();
    }

    void reset() noexcept { quick_ = slow_ = 0.0; gain_ = 1.0; }

    // What both sides are to be held down by, from the louder: 1 or less.
    float gain (float l, float r, float amount) noexcept PX_NONBLOCKING
    {
        const double a = std::max (std::fabs (double (l)), std::fabs (double (r)));
        quick_ = std::max (a, quick_ * fall_);
        slow_ += (quick_ - slow_) * (quick_ > slow_ ? rise_ : sink_);
        const double part = (1.15 * slow_ + 1.0e-9) / (quick_ + 1.0e-9);
        const double want = amount > 0.0f && part < 1.0
            ? std::max (std::pow (part, double (amount)), std::pow (10.0, -0.5 * double (amount))) : 1.0;
        gain_ += (want - gain_) * (want < gain_ ? down_ : up_);
        if (std::fabs (want - gain_) < 1.0e-9) gain_ = want;
        return float (gain_);
    }

private:
    double fall_ = 1.0, rise_ = 0.0, sink_ = 0.0, down_ = 1.0, up_ = 1.0, quick_ = 0.0, slow_ = 0.0, gain_ = 1.0;
};

class Leak
{
public:
    void prepare (double sampleRate) noexcept
    {
        low_ = std::tan (kPi * std::min (2000.0, 0.45 * sampleRate) / sampleRate);
        high_ = std::tan (kPi * std::min (4000.0, 0.45 * sampleRate) / sampleRate);
        keep_ = 1.0 / (0.8 * sampleRate);
        quick_ = 1.0 / (0.010 * sampleRate);
        reset();
    }

    void reset() noexcept
    {
        for (auto& f : band_) f = {};
        of_ = now_ = body_ = 0.0;
        crack_ = 0.0;
    }

    // The middle of what comes in, before anything is done to it.
    void listen (double mid) noexcept PX_NONBLOCKING
    {
        double x = mid;
        for (int k : { 0, 1 }) { const double y = band_[k].low (x, low_); x = x - kRoot2 * band_[k].band - y; }
        for (int k : { 2, 3 }) x = band_[k].low (x, high_);
        crack_ = x;
        of_ += (x * x - of_) * keep_;
        // And by the last 10 ms: a first sound after a quiet stretch does not get through whole.
        now_ += (x * x - now_) * quick_;
        if (of_ < 1.0e-30) of_ = 0.0;
        if (now_ < 1.0e-30) now_ = 0.0;
    }

    // What leaks through, given what it is under. level: how far under, as a gain.
    float process (double body, float level) noexcept PX_NONBLOCKING
    {
        body_ += (body * body - body_) * keep_;
        if (body_ < 1.0e-30) body_ = 0.0;
        if (level <= 0.0f) return 0.0f;
        return float (crack_ * std::min (1.0, double (level) * std::sqrt ((body_ + 1.0e-14) / (std::max (of_, 0.25 * now_) + 1.0e-12))));
    }

private:
    static constexpr double kPi = 3.141592653589793, kRoot2 = 1.4142135623730951;

    struct Svf
    {
        double a = 0.0, b = 0.0, band = 0.0;
        double low (double x, double g) noexcept
        {
            const double v = (a + g * (x - b)) / (1.0 + g * (g + kRoot2)), y = b + g * v;
            a = tiny (2.0 * v - a);
            b = tiny (2.0 * y - b);
            band = v;
            return y;
        }
        static double tiny (double v) noexcept { return std::fabs (v) < 1.0e-30 ? 0.0 : v; }
    };

    Svf band_[4];
    double low_ = 0.0, high_ = 0.0, keep_ = 0.0, quick_ = 0.0, now_ = 0.0, of_ = 0.0, body_ = 0.0, crack_ = 0.0;
};

} // namespace px
