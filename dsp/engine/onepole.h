// One-pole low and high pass, used for the bass-mono split and for damping.
// Minimum phase and cheap; the pair sums back to the input, which is what the
// bass-mono stage needs so that nothing is lost at the crossover.
#pragma once
#include <cmath>

namespace px {

class OnePole
{
public:
    void prepare (double sampleRate) { sr_ = sampleRate; setCutoff (cutoff_); reset(); }

    void setCutoff (float hz) noexcept
    {
        cutoff_ = hz;
        const double x = std::exp (-2.0 * 3.14159265358979 * double (hz) / sr_);
        b_ = float (x);
    }

    void reset() noexcept { z_ = 0.0f; }

    float low (float x) noexcept  { z_ = x * (1.0f - b_) + z_ * b_; return z_; }
    float high (float x) noexcept { return x - low (x); }

private:
    double sr_ = 48000.0;
    float cutoff_ = 120.0f, b_ = 0.0f, z_ = 0.0f;
};

} // namespace px
