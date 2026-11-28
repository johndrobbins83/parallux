// Three bands from two Linkwitz-Riley 4th-order crossovers. Minimum-phase, so it
// adds no latency.
//
// The bands add back up to the input with its level untouched at every
// frequency, but not its phase: the sum is an all-pass of the input. Two things
// follow for anyone using this (D-32):
//   - the null needs a true bypass; splitting and re-adding is not a null
//   - the sum must never be mixed with the unsplit dry, or the two will comb
//
// The filters are trapezoidal state-variable sections, which stay stable while
// their frequency moves.
#pragma once
#include "engine/realtime.h"
#include <algorithm>
#include <cmath>

namespace px {

// One 2nd-order Butterworth section giving all its outputs at once.
class Svf2
{
public:
    struct Out { float low, band, high; };
    static constexpr float kK = 1.41421356f;      // 1/Q for Butterworth

    void reset() noexcept { s1_ = s2_ = 0.0f; }

    // g = tan (pi * f / fs)
    Out process (float x, float g) noexcept
    {
        const float high = (x - (g + kK) * s1_ - s2_) / (1.0f + g * (g + kK));
        const float band = g * high + s1_;
        const float low  = g * band + s2_;
        s1_ = g * high + band;
        s2_ = g * band + low;
        return { low, band, high };
    }

    // The all-pass an LR4 pair sums to.
    float allpass (float x, float g) noexcept
    {
        const Out o = process (x, g);
        return o.low - kK * o.band + o.high;
    }

private:
    float s1_ = 0.0f, s2_ = 0.0f;
};

// One LR4 split: two Butterworth sections in a row on each side.
class Lr4
{
public:
    void reset() noexcept { a_.reset(); lo_.reset(); hi_.reset(); }

    void process (float x, float g, float& low, float& high) noexcept
    {
        const auto o = a_.process (x, g);         // shared by both sides
        low  = lo_.process (o.low,  g).low;
        high = hi_.process (o.high, g).high;
    }

private:
    Svf2 a_, lo_, hi_;
};

// One channel of the splitter. Run one per channel, with the same settings.
class BandSplitter
{
public:
    struct Bands { float low, mid, high; };

    void prepare (double sampleRate)
    {
        sr_ = sampleRate;
        // A moved crossover glides, its coefficients refreshed every kStep samples.
        glide_ = float (1.0 - std::exp (-double (kStep) / (0.020 * sampleRate)));
        snap();
        reset();
    }

    void reset() noexcept { first_.reset(); second_.reset(); align_.reset(); count_ = 0; }

    // Ranges from the playbook: 40-800 Hz and 0.8-12 kHz. Clamped to them here,
    // so the two crossovers can never swap places.
    void setFrequencies (float lowMid, float midHigh) noexcept
    {
        target1_ = std::log2 (std::clamp (lowMid,  40.0f, 800.0f));
        target2_ = std::log2 (std::clamp (midHigh, 800.0f, 12000.0f));
    }

    // Jump to the frequencies last asked for.
    void snap() noexcept { f1_ = target1_; f2_ = target2_; update(); }

    Bands process (float x) noexcept PX_NONBLOCKING
    {
        if (count_ == 0 && (f1_ != target1_ || f2_ != target2_))
        {
            f1_ = approach (f1_, target1_);
            f2_ = approach (f2_, target2_);
            update();
        }
        if (++count_ >= kStep) count_ = 0;

        Bands b;
        float rest = 0.0f;
        first_.process (x, g1_, b.low, rest);
        second_.process (rest, g2_, b.mid, b.high);

        // The low band skipped the second crossover; give it the same phase, or
        // the three would not sum flat.
        b.low = align_.allpass (b.low, g2_);
        return b;
    }

private:
    static constexpr int kStep = 16;

    float approach (float from, float to) const noexcept
    {
        const float next = from + (to - from) * glide_;
        return std::fabs (to - next) < 1.0e-4f ? to : next;
    }

    float gOf (float log2Hz) const noexcept
    {
        return float (std::tan (3.14159265358979 * std::exp2 (double (log2Hz)) / sr_));
    }

    void update() noexcept { g1_ = gOf (f1_); g2_ = gOf (f2_); }

    double sr_ = 48000.0;
    float target1_ = 7.3219281f, target2_ = 11.6438562f;   // 160 Hz, 3.2 kHz
    float f1_ = target1_, f2_ = target2_, g1_ = 0.0f, g2_ = 0.0f, glide_ = 1.0f;
    int count_ = 0;
    Lr4 first_, second_;
    Svf2 align_;
};

} // namespace px
