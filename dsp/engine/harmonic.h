// A pitch shifter that stays in tune (D-63, D-64): a phase vocoder. Every quarter of
// its window it finds the partials by their peaks, reads the exact pitch of each from
// how far its phase has turned since the last look, and puts it back at exactly the
// interval. What surrounds a peak moves with it, phases and all.
//
// It works at 44.1 or 48 kHz whatever the host's rate, so it sounds and costs the same;
// nothing over 16 kHz is asked of it. Wet only: its 85 ms are part of the sound, and
// not latency that the host sees.
#pragma once
#include "engine/finite.h"
#include "engine/realtime.h"
#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <cstddef>
#include <vector>

namespace px {

class Harmonic
{
public:
    static constexpr int kLowest = -12, kHighest = 19;
    static constexpr int kSize = 4096, kHop = kSize / 4, kHalf = kSize / 2;

    // Two that run together are looked at at different times: offset is the part of
    // a hop, 0 to 1.
    void prepare (double sampleRate, double offset = 0.0)
    {
        step_ = sampleRate > 150000.0 ? 4 : sampleRate > 70000.0 ? 2 : 1;
        sr_ = sampleRate / step_;
        offset_ = int (std::clamp (offset, 0.0, 0.999) * kHop);
        for (auto* v : { &window_, &in_, &out_, &re_, &im_, &toRe_, &toIm_, &wasRe_, &wasIm_, &power_ }) v->assign (kSize, 0.0f);
        for (auto* v : { &turned_, &turnedNow_ }) v->assign (kHalf + 1, 0.0);
        cos_.resize (kHalf);
        sin_.resize (kHalf);
        reverse_.assign (kHalf, 0);
        zr_.assign (kHalf, 0.0f);
        zi_.assign (kHalf, 0.0f);
        nearest_.assign (kHalf + 1, 0);
        for (int i = 0; i < kSize; ++i) window_[std::size_t (i)] = float (0.5 - 0.5 * std::cos (kTwoPi * i / kSize));
        for (int i = 0; i < kHalf; ++i) { cos_[std::size_t (i)] = float (std::cos (kTwoPi * i / kSize)); sin_[std::size_t (i)] = float (std::sin (kTwoPi * i / kSize)); }
        for (int i = 1, j = 0; i < kHalf; ++i)
        {
            int b = kHalf >> 1;
            for (; j & b; b >>= 1) j ^= b;
            j ^= b;
            reverse_[std::size_t (i)] = j;
        }
        makeFilter (sampleRate);
        restart();
    }

    void restart() noexcept
    {
        for (auto* v : { &in_, &out_, &wasRe_, &wasIm_, &down_, &up_ }) std::fill (v->begin(), v->end(), 0.0f);
        for (auto* v : { &turned_, &turnedNow_ }) std::fill (v->begin(), v->end(), 0.0);
        at_ = 0;
        count_ = offset_;
        place_ = phase_ = 0;
    }

    void setInterval (int semitones) noexcept { ratio_ = std::pow (2.0, std::clamp (semitones, kLowest, kHighest) / 12.0); }

    // Hz, after the shift.
    void setTone (const float& hz) noexcept
    {
        if (isFinite (hz)) tone_ = double (std::clamp (hz, 1000.0f, 16000.0f));
    }

    float process (const float& input) noexcept PX_NONBLOCKING
    {
        const float x = std::clamp (finiteOrZero (input), -1.0e6f, 1.0e6f);
        if (step_ == 1) return look (x);

        // Down, at every step_th sample, and up again: the same filter both ways.
        const int taps = int (filter_.size());
        down_[std::size_t (place_)] = x;
        if (phase_ == 0)
        {
            float sum = 0.0f;
            for (int i = 0, j = place_; i < taps; ++i, j = j == 0 ? taps - 1 : j - 1) sum += filter_[std::size_t (i)] * down_[std::size_t (j)];
            up_[std::size_t (place_)] = look (sum) * float (step_);
        }
        // Only every step_th place is written, and only those are read.
        float y = 0.0f;
        for (int i = phase_; i < taps; i += step_) y += filter_[std::size_t (i)] * up_[std::size_t (place_ >= i ? place_ - i : place_ - i + taps)];
        place_ = place_ + 1 >= taps ? 0 : place_ + 1;
        phase_ = phase_ + 1 >= step_ ? 0 : phase_ + 1;
        return std::fabs (y) < 1.0e-20f ? 0.0f : y;
    }

private:
    static constexpr double kTwoPi = 6.283185307179586;
    static constexpr float kSilence = 1.0e-8f;      // a sine of 1e-7 is 1024 times that, squared

    // Passes to 16 kHz. Its stop begins where it would fold to under that.
    void makeFilter (double sampleRate)
    {
        filter_.clear();
        down_.clear();
        up_.clear();
        if (step_ == 1) return;
        const int half = step_ * 22;
        const double middle = 0.5 * sr_ / sampleRate, beta = 8.0;
        auto bessel = [] (double x) { double s = 1.0, t = 1.0; for (int k = 1; k < 40; ++k) { t *= (x / (2.0 * k)) * (x / (2.0 * k)); s += t; } return s; };
        double sum = 0.0;
        std::vector<double> h;
        for (int i = -half; i <= half; ++i)
        {
            const double a = double (i) / (half + 1), s = i == 0 ? 2.0 * middle : std::sin (kTwoPi * middle * i) / (0.5 * kTwoPi * i);
            h.push_back (s * bessel (beta * std::sqrt (1.0 - a * a)) / bessel (beta));
            sum += h.back();
        }
        for (double v : h) filter_.push_back (float (v / sum));
        down_.assign (filter_.size(), 0.0f);
        up_.assign (filter_.size(), 0.0f);
    }

    float look (float x) noexcept
    {
        const float y = out_[std::size_t (at_)];
        out_[std::size_t (at_)] = 0.0f;
        in_[std::size_t (at_)] = x;
        at_ = (at_ + 1) & (kSize - 1);
        if (++count_ >= kHop) { count_ = 0; frame(); }
        return std::fabs (y) < 1.0e-20f ? 0.0f : y;
    }

    // A complex FFT of half the window. The window's samples are real, so two go into each
    // complex one, and it does the work of the whole window's for half the cost (D-147).
    void half (std::vector<float>& re, std::vector<float>& im) const noexcept
    {
        for (int i = 1; i < kHalf; ++i)
        {
            const int j = reverse_[std::size_t (i)];
            if (i < j) { std::swap (re[std::size_t (i)], re[std::size_t (j)]); std::swap (im[std::size_t (i)], im[std::size_t (j)]); }
        }
        float *r = re.data(), *m = im.data();
        // The twiddles of a half-size FFT are every other one of the whole window's: kSize / len.
        for (int len = 2, skip = kSize >> 1; len <= kHalf; len *= 2, skip >>= 1)
            for (int i = 0, h = len >> 1; i < kHalf; i += len)
                for (int k = 0, w = 0; k < h; ++k, w += skip)
                {
                    const int p = i + k, q = p + h;
                    const float c = cos_[std::size_t (w)], s = sin_[std::size_t (w)];
                    const float a = r[q] * c + m[q] * s, b = m[q] * c - r[q] * s;
                    r[q] = r[p] - a; m[q] = m[p] - b;
                    r[p] += a;       m[p] += b;
                }
    }

    bool peak (int k, float floor) const noexcept
    {
        const float* p = power_.data();
        return p[k] > floor && p[k] > p[k - 1] && p[k] >= p[k + 1] && p[k] > p[k - 2] && p[k] >= p[k + 2];
    }

    void frame() noexcept
    {
        // The even samples as the real parts, the odd as the imaginary.
        for (int n = 0; n < kHalf; ++n)
        {
            zr_[std::size_t (n)] = in_[std::size_t ((at_ + 2 * n) & (kSize - 1))] * window_[std::size_t (2 * n)];
            zi_[std::size_t (n)] = in_[std::size_t ((at_ + 2 * n + 1) & (kSize - 1))] * window_[std::size_t (2 * n + 1)];
        }
        half (zr_, zi_);
        // And apart again: the evens' spectrum and the odds', the odds' turned by where they sit.
        for (int k = 0; k <= kHalf; ++k)
        {
            const std::size_t a = std::size_t (k == kHalf ? 0 : k), b = std::size_t (k == 0 || k == kHalf ? 0 : kHalf - k);
            const float zr = zr_[a], zi = zi_[a], cr = zr_[b], ci = -zi_[b];
            const float er = 0.5f * (zr + cr), ei = 0.5f * (zi + ci);
            const float orr = 0.5f * (zi - ci), oi = -0.5f * (zr - cr);
            const float c = k < kHalf ? cos_[std::size_t (k)] : -1.0f, s = k < kHalf ? sin_[std::size_t (k)] : 0.0f;
            re_[std::size_t (k)] = er + orr * c + oi * s;
            im_[std::size_t (k)] = ei + oi * c - orr * s;
        }

        float most = 0.0f;
        for (int k = 0; k <= kHalf; ++k)
        {
            const float p = re_[std::size_t (k)] * re_[std::size_t (k)] + im_[std::size_t (k)] * im_[std::size_t (k)];
            power_[std::size_t (k)] = p;
            most = std::max (most, p);
        }
        std::fill (toRe_.begin(), toRe_.end(), 0.0f);
        std::fill (toIm_.begin(), toIm_.end(), 0.0f);
        std::fill (nearest_.begin(), nearest_.end(), kSize);
        // Under about -140 dBFS it is silence. What is left of a tail would set the
        // phases that the next sound goes on from, and it would not begin the same.
        const bool silent = most < kSilence;
        if (silent) std::fill (turnedNow_.begin(), turnedNow_.end(), 0.0);
        // 90 dB under the loudest is leakage, and which of it is a peak hangs by a hair.
        const float floor = most * 1.0e-9f + 1.0e-30f;
        constexpr double perHop = kTwoPi * kHop / kSize;

        int k = silent ? kHalf : 2;
        while (k < kHalf - 2 && ! peak (k, floor)) ++k;
        for (int from = 1; k < kHalf - 2; )
        {
            int next = k + 1;
            while (next < kHalf - 2 && ! peak (next, floor)) ++next;
            // The next one's region begins at the lowest place between the two.
            int to = kHalf;
            if (next < kHalf - 2)
            {
                to = k;
                for (int i = k; i <= next; ++i) if (power_[std::size_t (i)] < power_[std::size_t (to)]) to = i;
            }
            move (k, from, to, perHop);
            from = to;
            k = next;
        }

        if (silent)
        {
            std::fill (re_.begin(), re_.end(), 0.0f);
            std::fill (im_.begin(), im_.end(), 0.0f);
        }
        std::swap (wasRe_, re_);
        std::swap (wasIm_, im_);
        std::copy (turnedNow_.begin(), turnedNow_.end(), turned_.begin());
        // Back the same way: the half spectrum into the evens' and the odds', those into one
        // complex spectrum of half the size, and the even and odd samples come out of it.
        for (int j = 0; j < kHalf; ++j)
        {
            const std::size_t m = std::size_t (kHalf - j);
            const float xr = toRe_[std::size_t (j)], xi = toIm_[std::size_t (j)], cr = toRe_[m], ci = -toIm_[m];
            const float er = xr + cr, ei = xi + ci, dr = xr - cr, di = xi - ci;
            const float c = cos_[std::size_t (j)], s = sin_[std::size_t (j)];
            const float orr = dr * c - di * s, oi = dr * s + di * c;
            zr_[std::size_t (j)] = er - oi;
            zi_[std::size_t (j)] = ei + orr;
        }
        // Backwards is forwards with the parts swapped. Two Hann windows, four to a
        // window, add up to 1.5.
        half (zi_, zr_);
        constexpr float scale = float (1.0 / (1.5 * kSize));
        for (int n = 0; n < kHalf; ++n)
        {
            out_[std::size_t ((at_ + 2 * n) & (kSize - 1))] += zr_[std::size_t (n)] * window_[std::size_t (2 * n)] * scale;
            out_[std::size_t ((at_ + 2 * n + 1) & (kSize - 1))] += zi_[std::size_t (n)] * window_[std::size_t (2 * n + 1)] * scale;
        }
    }

    // One partial, and what is round it.
    void move (int k, int from, int to, double perHop) noexcept
    {
        const double now = std::atan2 (double (im_[std::size_t (k)]), double (re_[std::size_t (k)]));
        // Only just come: there is nothing to have turned from, so its pitch is read from
        // its shape, and it begins where it is.
        const double before = double (wasRe_[std::size_t (k)]) * wasRe_[std::size_t (k)] + double (wasIm_[std::size_t (k)]) * wasIm_[std::size_t (k)];
        const bool fresh = before < 1.0e-6 * double (power_[std::size_t (k)]);
        double f = k;
        if (fresh)
        {
            const double a = std::log (double (power_[std::size_t (k - 1)]) + 1.0e-30), b = std::log (double (power_[std::size_t (k)]) + 1.0e-30),
                         c = std::log (double (power_[std::size_t (k + 1)]) + 1.0e-30), bend = a - 2.0 * b + c;
            if (bend < 0.0) f += std::clamp (0.5 * (a - c) / bend, -0.45, 0.45);   // half is a tie, which rounding settles
        }
        else
        {
            double turn = now - std::atan2 (double (wasIm_[std::size_t (k)]), double (wasRe_[std::size_t (k)])) - perHop * k;
            turn -= kTwoPi * std::floor (turn / kTwoPi + 0.5);
            f += turn / perHop;
        }
        const double g = f * ratio_;
        const int shift = int (std::floor (g + 0.5)) - int (std::floor (f + 0.5)), out = k + shift;
        const double hz = g * sr_ / kSize;
        if (out <= 1 || out >= kHalf - 1 || hz <= 40.0) return;

        // The tone, 24 dB an octave.
        const double over = hz / tone_, gain = 1.0 / std::sqrt (1.0 + over * over * over * over * over * over * over * over);
        // Goes on turning from where that place had got to.
        double phase = fresh ? now : turned_[std::size_t (out)] + perHop * g;
        phase -= kTwoPi * std::floor (phase / kTwoPi);
        const float c = float (std::cos (phase - now) * gain), s = float (std::sin (phase - now) * gain);
        const int first = std::max (from, 1 - shift), last = std::min (to, kHalf - shift);
        for (int i = first; i < last; ++i)
        {
            const float a = re_[std::size_t (i)], b = im_[std::size_t (i)];
            toRe_[std::size_t (i + shift)] += a * c - b * s;
            toIm_[std::size_t (i + shift)] += a * s + b * c;
            // Shifted down, two can land on one place. It belongs to the nearer, or the
            // other's phase would be lost and its pitch with it.
            const int away = std::abs (i + shift - out);
            if (away <= nearest_[std::size_t (i + shift)])
            {
                nearest_[std::size_t (i + shift)] = away;
                turnedNow_[std::size_t (i + shift)] = phase;
            }
        }
    }

    double sr_ = 48000.0, ratio_ = 2.0, tone_ = 6000.0;
    int step_ = 1, offset_ = 0, at_ = 0, count_ = 0, place_ = 0, phase_ = 0;
    std::vector<float> zr_, zi_;     // the half-size FFT's
    std::vector<float> window_, in_, out_, re_, im_, toRe_, toIm_, wasRe_, wasIm_, power_, cos_, sin_;
    std::vector<double> turned_, turnedNow_;
    std::vector<int> reverse_, nearest_;
    std::vector<float> filter_, down_, up_;
};

} // namespace px
