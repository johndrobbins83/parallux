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

    // What is kept is the distance left to go, not the value. Kept as a value,
    // a step towards 1 rounds to nothing while still 3e-5 away, so it never
    // arrives and the plugin never gets back to its null (D-34).
    // The same target again changes nothing, and is not worked out: a fast-math compiler may add left and target
    // first, and what is left then rounds to where it was each time, just short of settled for ever (D-193).
    void setTarget (float v) noexcept
    {
        if (v == target_) return;
        left_ += target_ - v;
        target_ = v;
    }
    void snap (float v) noexcept      { target_ = v; left_ = 0.0f; }

    float next() noexcept
    {
        left_ *= coeff_;
        if (std::fabs (left_) < 1.0e-9f) left_ = 0.0f;
        return target_ + left_;
    }

    bool settled() const noexcept { return std::fabs (left_) < 1.0e-5f; }

    float current() const noexcept { return target_ + left_; }
    float target() const noexcept { return target_; }

private:
    float coeff_ = 0.0f, left_ = 0.0f, target_ = 0.0f;
};

} // namespace px
