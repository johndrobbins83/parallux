// First-order all-pass sections and a cascade of them.
//
// An all-pass leaves the magnitude of every frequency alone and moves only its
// phase. Cascading several with different break frequencies gives a signal that
// is decorrelated from its input but measures identically, which is what makes
// it the right tool for width: a delay would widen too, and comb in mono.
#pragma once
#include <array>
#include <cmath>

namespace px {

class AllPass1
{
public:
    void setCoeff (float a) noexcept { a_ = a; }

    void setFrequency (float hz, double sampleRate) noexcept
    {
        // a = (tan(pi f / fs) - 1) / (tan(pi f / fs) + 1)
        const double t = std::tan (3.14159265358979 * hz / sampleRate);
        a_ = float ((t - 1.0) / (t + 1.0));
    }

    void reset() noexcept { x1_ = y1_ = 0.0f; }

    float process (float x) noexcept
    {
        const float y = a_ * x + x1_ - a_ * y1_;
        x1_ = x; y1_ = y;
        return y;
    }

private:
    float a_ = 0.0f, x1_ = 0.0f, y1_ = 0.0f;
};

template <int N>
class AllPassChain
{
public:
    void prepare (double sampleRate, const std::array<float, N>& freqs)
    {
        for (int i = 0; i < N; ++i) { ap_[i].setFrequency (freqs[i], sampleRate); ap_[i].reset(); }
    }

    void reset() noexcept { for (auto& a : ap_) a.reset(); }

    float process (float x) noexcept
    {
        for (auto& a : ap_) x = a.process (x);
        return x;
    }

private:
    std::array<AllPass1, N> ap_;
};

} // namespace px
