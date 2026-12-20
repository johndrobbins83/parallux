// Soothe: the second half of the cloud's Soften (D-183, D-184). A strike caught in a grain, or a grain
// played backwards that stops dead where the strike was, is a burst of a few ms at the top, far over
// what the top has lately been. The cloud waits 6 ms here, so that the burst is seen coming, and each
// of three bands over 700 Hz is held down to what it was. It only turns down. As it is turned up the
// top is softened too: 18 kHz at 0, 3.5 at 1 (John's 40%: 9.4).
//
// Only the cloud waits, never the sound. At 0 the cloud passes as it is, to the bit.
#pragma once
#include "engine/realtime.h"
#include "engine/smooth.h"
#include <algorithm>
#include <cmath>
#include <vector>

namespace px {

class Soothe
{
public:
    void prepare (double sampleRate)
    {
        sr_ = sampleRate;
        for (auto& l : line_) l.assign (std::size_t (std::max (1, int (std::lround (0.006 * sampleRate)))), 0.0);
        for (std::size_t b = 0; b < 3; ++b) k_[b] = 1.0 - std::exp (-kTwoPi * kSplits[b] / sampleRate);
        fall_ = 1.0 - 1.0 / (0.008 * sampleRate);
        rise_ = 1.0 / (0.12 * sampleRate);
        sink_ = 1.0 / (0.08 * sampleRate);
        down_ = std::min (1.0, 1.0 / (0.0015 * sampleRate));
        up_ = 1.0 / (0.03 * sampleRate);
        in_.prepare (sampleRate, 20.0f);
        amount_.prepare (sampleRate, 20.0f);
        top_.prepare (sampleRate, 40.0f);
        set (set_);
        snap();
        reset();
    }

    void reset() noexcept
    {
        for (auto& l : line_) std::fill (l.begin(), l.end(), 0.0);
        at_ = 0;
        for (auto& s : side_) s = {};
        for (auto& b : band_) b = {};
        clear_ = true;
    }

    void set (float amount) noexcept
    {
        set_ = std::clamp (amount, 0.0f, 1.0f);
        in_.setTarget (set_ > 0.0f ? 1.0f : 0.0f);
        amount_.setTarget (set_);
        top_.setTarget (std::log (18000.0f * std::pow (3500.0f / 18000.0f, set_)));
    }

    void snap() noexcept { for (auto* s : { &in_, &amount_, &top_ }) s->snap (s->target()); }

    // The cloud has stopped: what waits is not played later.
    void rest() noexcept { if (! clear_) reset(); }

    void process (float& l, float& r) noexcept PX_NONBLOCKING
    {
        const float in = in_.next(), amount = amount_.next(), top = top_.next();
        const double now[2] { double (l), double (r) };
        const double late[2] { line_[0][at_], line_[1][at_] };
        line_[0][at_] = now[0];
        line_[1][at_] = now[1];
        if (++at_ >= line_[0].size()) at_ = 0;
        clear_ = false;
        if (in <= 0.0f) return;

        double peak[3] {};
        for (std::size_t c : { 0u, 1u })
        {
            double x = now[c];
            for (std::size_t b = 3; b-- > 0;)
            {
                double& z = side_[c].ear[b];
                z = tiny (z + (x - z) * k_[b]);
                peak[b] = std::max (peak[b], std::fabs (x - z));
                x = z;
            }
        }
        if (amount != wasAmount_)
        {
            wasAmount_ = amount;
            power_ = -std::min (1.0, 1.5 * double (amount));
            least_ = std::pow (10.0, -1.5 * double (amount));
        }
        for (std::size_t b = 0; b < 3; ++b)
        {
            // Quick: the last 8 ms. Slow: the last 120, which hardly moves for a burst.
            Band& a = band_[b];
            a.quick = tiny (std::max (peak[b], a.quick * fall_));
            a.slow = tiny (a.slow + (std::min (a.quick, 2.5 * a.slow + 1.0e-5) - a.slow) * (a.quick > a.slow ? rise_ : sink_));
            const double over = a.quick / (1.6 * a.slow + 1.0e-6);
            const double want = over > 1.0 ? std::max (std::pow (over, power_), least_) : 1.0;
            a.gain += (want - a.gain) * (want < a.gain ? down_ : up_);
        }
        if (top != wasTop_)
        {
            wasTop_ = top;
            soft_ = 1.0 - std::exp (-kTwoPi * std::exp (double (top)) / sr_);
        }
        float* out[2] { &l, &r };
        for (std::size_t c : { 0u, 1u })
        {
            Side& s = side_[c];
            double x = late[c], y = 0.0;
            for (std::size_t b = 3; b-- > 0;)
            {
                double& z = s.split[b];
                z = tiny (z + (x - z) * k_[b]);
                y += (x - z) * band_[b].gain;
                x = z;
            }
            y += x;
            for (double& z : s.top) y = z = tiny (z + (y - z) * soft_);
            *out[c] = float (now[c] + (y - now[c]) * double (in));
        }
    }

private:
    static constexpr double kTwoPi = 6.283185307179586;
    static constexpr double kSplits[3] { 700.0, 2000.0, 6000.0 };
    static double tiny (double v) noexcept { return std::fabs (v) < 1.0e-30 ? 0.0 : v; }
    struct Side { double ear[3] {}, split[3] {}, top[2] {}; };
    struct Band { double quick = 0.0, slow = 0.0, gain = 1.0; };

    double sr_ = 48000.0;
    float set_ = 0.0f, wasAmount_ = -1.0f, wasTop_ = -1.0f;
    double k_[3] {}, fall_ = 1.0, rise_ = 0.0, sink_ = 0.0, down_ = 1.0, up_ = 0.0, power_ = 0.0, least_ = 1.0, soft_ = 1.0;
    std::vector<double> line_[2] { std::vector<double> (1, 0.0), std::vector<double> (1, 0.0) };
    std::size_t at_ = 0;
    bool clear_ = true;
    Side side_[2];
    Band band_[3];
    Smooth in_, amount_, top_;
};

} // namespace px
