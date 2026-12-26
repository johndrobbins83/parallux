// One envelope with any shape (John, beta 3): up to eight points, a line between each pair that can be bent,
// and one point it waits at while the sound or the note lasts. A test page's, and written to go into dsp/ as it is.
#pragma once
#include <algorithm>
#include <cmath>

namespace px {

struct Shape
{
    static constexpr int kMost = 8;
    int points = 4;                 // with the first, which is always at the start and at nothing
    int hold = 2;                   // the point it waits at while held
    bool held = true;               // off: played once through, waiting nowhere
    float ms[kMost]    { 0, 20, 200, 400 };     // how long the line to each point takes
    float level[kMost] { 0, 1, 0.6f, 0 };       // 0 to 1; the last is always nothing
    float bend[kMost]  { 0, 0, 0.46f, 0.46f };  // -1 to 1: above 0 most of the way at first, below 0 at the end
};

class ShapeRunner
{
public:
    // How far along a line it is at x of its time, both 0 to 1.
    static float along (float x, float bend) noexcept
    {
        const float k = 10.0f * bend;
        if (std::fabs (k) < 1.0e-3f) return x;
        return (1.0f - std::exp (-k * x)) / (1.0f - std::exp (-k));
    }

    void prepare (double sampleRate) noexcept { rate_ = sampleRate; reset(); }
    void reset() noexcept { seg_ = 0; t_ = 0.0; v_ = from_ = 0.0f; }

    void set (const Shape& s) noexcept
    {
        s_ = s;
        s_.points = std::clamp (s_.points, 3, Shape::kMost);
        s_.hold = std::clamp (s_.hold, 1, s_.points - 2);
        s_.level[0] = s_.level[s_.points - 1] = 0.0f;
        for (int i = 1; i < s_.points; ++i)
        {
            s_.ms[i] = std::clamp (s_.ms[i], 1.0f, 8000.0f);
            s_.level[i] = std::clamp (s_.level[i], 0.0f, 1.0f);
            s_.bend[i] = std::clamp (s_.bend[i], -1.0f, 1.0f);
        }
        if (seg_ >= s_.points) go (s_.points - 1);
    }

    // From where it is: a new hit carries on (John, D-95).
    void start() noexcept { go (1); }
    void letGo() noexcept { if (s_.held && seg_ > 0 && seg_ <= s_.hold) go (s_.hold + 1); }

    float next() noexcept
    {
        if (seg_ == 0) return v_ = 0.0f;
        if (t_ < 1.0) t_ += 1.0 / std::max (1.0, double (s_.ms[seg_]) * 0.001 * rate_);
        if (t_ < 1.0) return v_ = from_ + (s_.level[seg_] - from_) * along (float (t_), s_.bend[seg_]);
        t_ = 1.0;
        v_ = s_.level[seg_];
        if (s_.held && seg_ == s_.hold) return v_;
        if (seg_ == s_.points - 1) seg_ = 0; else go (seg_ + 1);
        return v_;
    }

    float value() const noexcept { return v_; }
    int line() const noexcept { return seg_; }              // which line it is on, 0 at rest
    float at() const noexcept { return float (t_); }        // and how far along it

private:
    void go (int seg) noexcept { seg_ = seg; from_ = v_; t_ = 0.0; }

    Shape s_;
    double rate_ = 48000.0, t_ = 0.0;
    int seg_ = 0;
    float v_ = 0.0f, from_ = 0.0f;
};

} // namespace px
