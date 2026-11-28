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
        (void) maxBlock;
    }

    void reset()
    {
        chain_.reset();
        std::fill (delay_.begin(), delay_.end(), 0.0f);
        writePos_ = 0;
    }

    void setHaasMs (float ms) noexcept
    {
        haasSamples_ = int (ms * 0.001f * float (sr_));
        if (haasSamples_ < 0) haasSamples_ = 0;
        if (haasSamples_ > haasMax_ - 2) haasSamples_ = haasMax_ - 2;
    }

    // Returns the decorrelated signal derived from the mid.
    float process (float mid) noexcept
    {
        float out = chain_.process (mid);

        if (haasSamples_ > 0)
        {
            delay_[size_t (writePos_)] = out;
            int read = writePos_ - haasSamples_;
            if (read < 0) read += haasMax_;
            out = delay_[size_t (read)];
            if (++writePos_ >= haasMax_) writePos_ = 0;
        }
        return out;
    }

private:
    double sr_ = 48000.0;
    AllPassChain<kStages> chain_;
    std::vector<float> delay_;
    int haasMax_ = 1, haasSamples_ = 0, writePos_ = 0;
};

} // namespace px
