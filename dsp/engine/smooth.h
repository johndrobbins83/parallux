// One-pole parameter smoother. Every audio-rate parameter goes through one of
// these, because a jumped coefficient is a click and a click is a bug report.
#pragma once
#include <cmath>

namespace px {

class Smooth
{
public:
    void prepare (double sampleRate, float milliseconds = 20.0f)
    {
        const double t = (milliseconds * 0.001) * sampleRate;
        coeff_ = t > 0.0 ? float (std::exp (-1.0 / t)) : 0.0f;
    }

    void setTarget (float v) noexcept { target_ = v; }
    void snap (float v) noexcept      { target_ = current_ = v; }

    float next() noexcept
    {
        current_ = target_ + (current_ - target_) * coeff_;
        return current_;
    }

    bool settled() const noexcept { return std::fabs (target_ - current_) < 1.0e-5f; }

    float current() const noexcept { return current_; }

private:
    float coeff_ = 0.0f, current_ = 0.0f, target_ = 0.0f;
};

} // namespace px
