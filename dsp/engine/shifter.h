// A pitch shifter: two taps that slide along a buffer, each faded in as the other
// fades out, so that the two always add up to one (D-54, D-55). What is above the
// tone after the shift is taken out before it, so nothing can fold back.
#pragma once
#include "engine/finite.h"
#include "engine/realtime.h"
#include "engine/smooth.h"
#include <algorithm>
#include <cmath>
#include <cstddef>
#include <vector>

namespace px {

class Shifter
{
public:
    static constexpr int kLowest = -12, kHighest = 19;

    void prepare (double sampleRate)
    {
        sr_ = sampleRate;
        // The longest grain at the highest interval, and a little over.
        std::size_t size = 16;
        while (size < std::size_t (2.0 * 0.200 * sampleRate) + 64) size *= 2;
        line_.assign (size, 0.0f);
        mask_ = int (size) - 1;
        fadeIn_ = std::max (1, int (0.020 * sampleRate));
        drain_ = float (6.283185307179586 * 40.0 / sampleRate);
        g_.prepare (sampleRate, 20.0f);
        restart();
    }

    // As new. Nothing is cleared, which takes long: what was there before is simply
    // never read.
    void restart() noexcept
    {
        write_ = fresh_ = 0;
        for (auto& s : low_) s[0] = s[1] = 0.0f;
        high_[0] = high_[1] = 0.0f;
        aim();
        g_.snap (g_.target());
        half_ = next_ = wanted();
        in_ = head();
        out_ = in_;
        begin();
    }

    // Semitones. A grain keeps the interval it started with.
    void setInterval (int semitones) noexcept
    {
        const int v = std::clamp (semitones, kLowest, kHighest);
        if (v != semitones_) { semitones_ = v; aim(); }
    }

    // Hz, after the shift.
    void setTone (const float& hz) noexcept
    {
        if (! isFinite (hz)) return;
        const float v = std::clamp (hz, 1000.0f, 16000.0f);
        if (v != tone_) { tone_ = v; aim(); }
    }

    // How long a grain is. Those already sounding keep their length.
    void setBlur (const float& ms) noexcept
    {
        if (isFinite (ms)) blur_ = std::clamp (ms, 40.0f, 200.0f);
    }

    float process (const float& input) noexcept PX_NONBLOCKING
    {
        float x = std::clamp (finiteOrZero (input), -1.0e6f, 1.0e6f);
        if (fresh_ < fadeIn_) x *= float (fresh_) / float (fadeIn_);

        const float g = g_.next();
        x = lowPass (low_[0], x, g, 1.84775907f);
        x = lowPass (low_[1], x, g, 0.76536686f);
        // 40 Hz, twice: what is shifted down has to stop somewhere.
        for (float& h : high_)
        {
            h += (x - h) * drain_;
            if (std::fabs (h) < 1.0e-20f) h = 0.0f;
            x -= h;
        }
        if (std::fabs (x) < 1.0e-20f) x = 0.0f;
        line_[std::size_t (write_)] = x;
        if (fresh_ <= mask_) ++fresh_;

        const float w = float (0.5 - 0.5 * cos_);
        const float y = w * slide (in_) + (1.0f - w) * slide (out_);

        write_ = (write_ + 1) & mask_;
        const double c = cos_ * turnCos_ - sin_ * turnSin_;
        sin_ = sin_ * turnCos_ + cos_ * turnSin_;
        cos_ = c;
        if (++at_ >= half_)
        {
            // Here the one fading out cannot be heard, and starts again.
            half_ = next_;
            next_ = wanted();
            out_ = in_;
            in_ = head();
            begin();
        }
        return y;
    }

private:
    // In double: added up in float it drifts, by samples at the higher rates.
    struct Head { double delay = 2.0, step = 0.0; };

    static float lowPass (float (&s)[2], float x, float g, float k) noexcept
    {
        const float a = 1.0f / (1.0f + g * (g + k));
        const float v = a * (s[0] + g * (x - s[1]));
        const float y = s[1] + g * v;
        s[0] = 2.0f * v - s[0];
        s[1] = 2.0f * y - s[1];
        for (int i = 0; i < 2; ++i) if (std::fabs (s[i]) < 1.0e-20f) s[i] = 0.0f;
        return y;
    }

    double ratio() const noexcept { return std::pow (2.0, semitones_ / 12.0); }
    int wanted() const noexcept { return std::max (1, int (0.5 * double (blur_) * 0.001 * sr_ + 0.5)); }

    // It lasts this half and the next, and both are known by now. So it starts just
    // far enough back, and reaches the end of its travel as it goes silent.
    Head head() const noexcept
    {
        const double r = ratio();
        return { 2.0 + std::max (0.0, (r - 1.0) * (half_ + next_)), 1.0 - r };
    }

    void begin() noexcept
    {
        at_ = 0;
        cos_ = 1.0;
        sin_ = 0.0;
        turnCos_ = std::cos (3.14159265358979 / half_);
        turnSin_ = std::sin (3.14159265358979 / half_);
    }

    void aim() noexcept
    {
        const double hz = std::min (double (tone_) / ratio(), 0.45 * sr_);
        g_.setTarget (float (std::tan (3.14159265358979 * hz / sr_)));
    }

    float slide (Head& h) noexcept
    {
        const double d = std::max (2.0, h.delay);
        h.delay += h.step;
        const int whole = int (d);
        if (whole + 2 >= fresh_) return 0.0f;           // before the beginning
        const float f = float (d - whole);
        const int at = write_ - whole;
        const float a = tap (at + 1), b = tap (at), c = tap (at - 1), e = tap (at - 2);
        return b + 0.5f * f * (c - a + f * (2.0f * a - 5.0f * b + 4.0f * c - e + f * (3.0f * (b - c) + e - a)));
    }

    float tap (int i) const noexcept { return line_[std::size_t (i & mask_)]; }

    double sr_ = 48000.0;
    int semitones_ = 12;
    float tone_ = 6000.0f, blur_ = 90.0f;
    std::vector<float> line_;
    int mask_ = 0, write_ = 0, fresh_ = 0, fadeIn_ = 1;
    Smooth g_;
    float low_[2][2] {}, high_[2] {}, drain_ = 0.0f;
    int half_ = 1, next_ = 1, at_ = 0;
    Head in_, out_;
    double cos_ = 1.0, sin_ = 0.0, turnCos_ = 1.0, turnSin_ = 0.0;
};

} // namespace px
