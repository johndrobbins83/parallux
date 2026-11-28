// The decorrelator: makes a usable side signal out of material that has none.
//
// It all-pass filters the mid and offers that as side content. Because the
// expander only ever scales the side, and the mono fold of a mid/side decode is
// the mid exactly, this widening costs nothing in mono - the fold is unchanged
// no matter how far the width goes. That is a property of the architecture, not
// a setting, and it is why the Haas control is the only part of this module
// that can hurt the fold.
#pragma once
#include "engine/allpass.h"
#include <algorithm>
#include <array>
#include <vector>

namespace px {

class Decorrelator
{
public:
    static constexpr int kStages = 8;

    void prepare (double sampleRate, int maxBlock)
    {
        sr_ = sampleRate;
        // Spread across the spectrum, and deliberately not harmonically related:
        // a regular spacing puts a regular pattern into the phase difference,
        // which is audible as a resonance rather than as width.
        const std::array<float, kStages> f {
            110.f, 247.f, 523.f, 1109.f, 2371.f, 4733.f, 7919.f, 12671.f };
        chain_.prepare (sampleRate, f);

        haasMax_ = int (0.030 * sampleRate) + 4;
        delay_.assign (size_t (haasMax_), 0.0f);
        writePos_ = 0;
        fadeLen_ = std::max (1, int (0.020 * sampleRate));
        snapHaas();
        (void) maxBlock;
    }

    void reset()
    {
        chain_.reset();
        std::fill (delay_.begin(), delay_.end(), 0.0f);
        writePos_ = 0;
        snapHaas();
    }

    // Jump to the delay last asked for, with no fade.
    void snapHaas() noexcept { from_ = to_ = haasSamples_; fade_ = 0; }

    void setHaasMs (float ms) noexcept
    {
        haasSamples_ = int (ms * 0.001f * float (sr_));
        if (haasSamples_ < 0) haasSamples_ = 0;
        if (haasSamples_ > haasMax_ - 2) haasSamples_ = haasMax_ - 2;
    }

    // Returns the decorrelated signal derived from the mid.
    float process (float mid) noexcept
    {
        // Written even at 0 ms, so the line always holds what just played.
        delay_[size_t (writePos_)] = chain_.process (mid);

        // A moved Haas crossfades to the new delay over 20 ms. Sliding the
        // delay instead would bend the pitch. A move that arrives during a
        // fade waits for it to finish.
        if (fade_ == 0 && to_ != haasSamples_) { to_ = haasSamples_; fade_ = fadeLen_; }

        float out = tap (to_);
        if (fade_ > 0)
        {
            out += (tap (from_) - out) * (float (fade_) / float (fadeLen_));
            if (--fade_ == 0) from_ = to_;
        }

        if (++writePos_ >= haasMax_) writePos_ = 0;
        return out;
    }

private:
    float tap (int samples) const noexcept
    {
        int read = writePos_ - samples;
        if (read < 0) read += haasMax_;
        return delay_[size_t (read)];
    }

    double sr_ = 48000.0;
    AllPassChain<kStages> chain_;
    std::vector<float> delay_;
    int haasMax_ = 1, haasSamples_ = 0, writePos_ = 0;
    int from_ = 0, to_ = 0, fade_ = 0, fadeLen_ = 1;
};

} // namespace px
