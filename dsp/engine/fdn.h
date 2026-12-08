// An 8-line feedback delay network: one side of the space engine, mono in and
// mono out. Wet only, and what comes out of an impulse has unit energy between
// 0 and 20 kHz, whatever the size, the decay or the sample rate. So white noise
// comes out as loud as it went in, which is what Distance's send counts on (D-48).
//
// The matrix is orthogonal and every line loses something each pass, so it is
// bounded by itself (session rule 6): no gain in the loop is ever over 1, the
// interpolator's included.
#pragma once
#include "engine/finite.h"
#include "engine/realtime.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <vector>

namespace px {

class Fdn
{
public:
    static constexpr int kLines = 8;
    enum class Side { A = 0, B = 1 };       // different lengths, so that the two tails have nothing in common

    void prepare (double sampleRate, Side side = Side::A)
    {
        sr_ = sampleRate;
        side_ = side;
        depth_ = float (kDepth * sampleRate);
        std::size_t size = 16;
        while (size < std::size_t (kLongest * 1.02 * sampleRate) + std::size_t (8.0f * depth_) + 64) size *= 2;
        line_.assign (size * kLines, 0.0f);
        mask_ = int (size) - 1;
        // 250 ms (D-85): at 40, a size that keeps changing, as when the Axis is dragged, crossfades
        // back to back and the tail flutters 25 times a second.
        fadeLen_ = std::max (1, int (0.250 * sampleRate));
        keep_ = float (std::exp (-1.0 / (0.020 * sampleRate)));
        for (int i = 0; i < kLines; ++i)
        {
            const double w = kTwoPi * kRates[std::size_t (i)] * (side == Side::A ? 1.0 : 1.07) / sampleRate;
            turnCos_[i] = float (std::cos (w));
            turnSin_[i] = float (std::sin (w));
        }
        for (int k = 0; k < kPoints; ++k)
        {
            const double w = kTwoPi * 20000.0 * (k + 0.5) / kPoints / sampleRate;
            cos_[k] = w < 0.5 * kTwoPi ? std::cos (w) : -1.0;
            loss_[k] = interpolatorPower (std::min (w, 0.5 * kTwoPi));
        }
        setLengths();
        reset();
    }

    void reset() noexcept
    {
        std::fill (line_.begin(), line_.end(), 0.0f);
        for (auto& v : low_) v = 0.0f;
        write_ = 0;
        restart();
    }

    // As reset, for a network that has already died away: nothing in it is cleared,
    // which takes long, and it sounds as it would from the beginning.
    void restart() noexcept
    {
        for (int i = 0; i < kLines; ++i)
        {
            // Spread round the circle, so the lines never all move together.
            lfoSin_[i] = float (std::sin (kTwoPi * i / kLines));
            lfoCos_[i] = float (std::cos (kTwoPi * i / kLines));
        }
        snap();
    }

    // Jump to what was last asked for, with no ramp.
    void snap() noexcept
    {
        from_ = to_ = want_;
        fade_ = 0;
        update();
        gainLeft_ = {};
        poleLeft_ = {};
        ramping_ = false;
        normLeft_ = 0.0f;
        calmLeft_ = 0.0f;
    }

    // 0 to 1: the mean line is 15 ms at 0 and 100 ms at 1.
    void setSize (const float& s) noexcept
    {
        if (! isFinite (s)) return;
        const float v = std::clamp (s, 0.0f, 1.0f);
        if (v != size01_) { size01_ = v; setLengths(); }
    }

    // Seconds to fall 60 dB.
    void setDecay (const float& seconds) noexcept
    {
        if (! isFinite (seconds)) return;
        const float v = std::clamp (seconds, 0.2f, 12.0f);
        if (v != decay_) { decay_ = v; update(); }
    }

    // Where the decay has become half as long.
    void setDamp (const float& hz) noexcept
    {
        if (! isFinite (hz)) return;
        const float v = std::clamp (hz, 1000.0f, 20000.0f);
        if (v != damp_) { damp_ = v; update(); }
    }

    // What a loop round the whole network has to be turned down by, so that its
    // loudest frequency comes back no louder than it went in. 1 or less. Moves over
    // the same ramp as the rest; once a sample, as process is.
    float calm() noexcept { return calm_ + fade (calmLeft_); }

    // How many times as far the taps move. Kept through prepare; not for moving while
    // it plays, which would bend the pitch.
    void setDrift (const float& times) noexcept
    {
        if (isFinite (times)) drift_ = std::clamp (times, 0.0f, 4.0f);
    }

    // The lines, in samples, as last asked for.
    const std::array<int, kLines>& lengths() const noexcept { return want_; }

    float process (const float& input) noexcept PX_NONBLOCKING
    {
        const float in = std::clamp (finiteOrZero (input), -1.0e6f, 1.0e6f);

        // A changed size crossfades: sliding the lines would bend the pitch. A
        // change that arrives during a fade waits for it to finish, and until
        // then nothing moves: what each line loses goes with its length.
        if (fade_ == 0 && to_ != want_) { to_ = want_; fade_ = fadeLen_; update(); }

        // In passes, each over the eight lines alike, so that the compiler can do several at once;
        // each line's own sums are as they were (D-147).
        const float drift = depth_ * drift_;
        float move[kLines];
        for (int i = 0; i < kLines; ++i)
        {
            const float c = lfoCos_[i], s = lfoSin_[i];
            const float nc = c * turnCos_[i] - s * turnSin_[i], ns = s * turnCos_[i] + c * turnSin_[i];
            const float hold = 1.5f - 0.5f * (nc * nc + ns * ns);      // keeps the circle a circle
            lfoCos_[i] = nc * hold;
            lfoSin_[i] = ns * hold;
            move[i] = drift * (1.0f + lfoSin_[i]);
        }

        float v[kLines];
        for (int i = 0; i < kLines; ++i) v[i] = read (i, float (to_[std::size_t (i)]) + move[i]);
        if (fade_ > 0)
        {
            const float k = float (fade_) / float (fadeLen_);
            for (int i = 0; i < kLines; ++i) v[i] += (read (i, float (from_[std::size_t (i)]) + move[i]) - v[i]) * k;
        }
        float out = 0.0f;
        for (int i = 0; i < kLines; ++i) out += v[i] * kOut[i];

        // The ramps, only while one has somewhere left to go.
        if (ramping_)
        {
            bool any = false;
            for (int i = 0; i < kLines; ++i)
            {
                const float gain = gain_[std::size_t (i)] + fade (gainLeft_[std::size_t (i)]);
                const float pole = pole_[std::size_t (i)] + fade (poleLeft_[std::size_t (i)]);
                any = any || gainLeft_[std::size_t (i)] != 0.0f || poleLeft_[std::size_t (i)] != 0.0f;
                low_[i] = v[i] + (low_[i] - v[i]) * pole;
                if (std::fabs (low_[i]) < 1.0e-20f) low_[i] = 0.0f;
                v[i] = low_[i] * gain;
            }
            ramping_ = any;
        }
        else
            for (int i = 0; i < kLines; ++i)
            {
                const float l = v[i] + (low_[i] - v[i]) * pole_[std::size_t (i)];
                low_[i] = std::fabs (l) < 1.0e-20f ? 0.0f : l;
                v[i] = low_[i] * gain_[std::size_t (i)];
            }
        if (fade_ > 0 && --fade_ == 0) from_ = to_;

        hadamard (v);
        for (int i = 0; i < kLines; ++i)
            line_[slot (i, write_)] = v[i] + in * kIn[i];
        write_ = (write_ + 1) & mask_;

        return out * (norm_ + fade (normLeft_));
    }

private:
    static constexpr double kTwoPi = 6.283185307179586;
    static constexpr int kPoints = 128;
    static constexpr double kShortMean = 0.015, kLongMean = 0.100;
    static constexpr double kDepth = 0.00015;                   // the taps move this far either way
    static constexpr double kLongest = kLongMean * 1.75;
    // Signs that are no row of the matrix, so no pass lands in one line alone.
    static constexpr float kR = 0.35355339f;                    // 1 / sqrt 8
    static constexpr float kIn[kLines]  { kR, kR, -kR, kR, -kR, kR, kR, kR };
    static constexpr float kOut[kLines] { kR, -kR, kR, kR, kR, kR, -kR, -kR };
    static constexpr std::array<double, kLines> kRates { 0.31, 0.43, 0.59, 0.37, 0.71, 0.53, 0.83, 0.67 };

    // What a ramp keeps is the distance left to go, so that it arrives (D-34).
    float fade (float& left) const noexcept
    {
        left *= keep_;
        if (std::fabs (left) < 1.0e-9f) left = 0.0f;
        return left;
    }

    static void aim (float& target, float& left, double v) noexcept
    {
        left += target - float (v);
        target = float (v);
    }

    std::size_t slot (int line, int at) const noexcept
    {
        // Each line's own samples side by side: the four a read takes are in one cache line,
        // where laid across the lines they were in three, and the rooms were waiting on memory (D-147).
        return std::size_t (line) * std::size_t (mask_ + 1) + std::size_t (at & mask_);
    }

    // Catmull-Rom. Of the cheap ones it loses the least treble.
    float read (int line, float delay) const noexcept
    {
        const int whole = int (delay);
        const float f = delay - float (whole);
        const int at = write_ - whole;
        const float a = line_[slot (line, at + 1)], b = line_[slot (line, at)],
                    c = line_[slot (line, at - 1)], d = line_[slot (line, at - 2)];
        return b + 0.5f * f * (c - a + f * (2.0f * a - 5.0f * b + 4.0f * c - d + f * (3.0f * (b - c) + d - a)));
    }

    // The power it passes, over every fraction alike.
    static double interpolatorPower (double w) noexcept
    {
        double sum = 0.0;
        for (int j = 0; j < 8; ++j)
        {
            const double f = (j + 0.5) / 8.0;
            const double c[4] { 0.5 * f * (-1 + f * (2 - f)), 1 + f * f * (-2.5 + 1.5 * f), 0.5 * f * (1 + f * (4 - 3 * f)), 0.5 * f * f * (f - 1) };
            double re = 0, im = 0;
            for (int n = 0; n < 4; ++n) { re += c[n] * std::cos (n * w); im += c[n] * std::sin (n * w); }
            sum += re * re + im * im;
        }
        return sum / 8.0;
    }

    static void hadamard (float (&v)[kLines]) noexcept
    {
        for (int step = 1; step < kLines; step *= 2)
            for (int i = 0; i < kLines; i += 2 * step)
                for (int j = i; j < i + step; ++j)
                {
                    const float a = v[j], b = v[j + step];
                    v[j] = a + b;
                    v[j + step] = a - b;
                }
        for (auto& x : v) x *= kR;
    }

    static bool prime (int n) noexcept
    {
        for (int d = 2; d * d <= n; ++d)
            if (n % d == 0) return false;
        return n > 1;
    }

    // Prime numbers of samples, each its own, so that no two lines share an echo.
    void setLengths() noexcept
    {
        static constexpr double ratios[2][kLines] {
            { 0.513, 0.632, 0.749, 0.887, 1.041, 1.213, 1.397, 1.568 },
            { 0.551, 0.671, 0.808, 0.941, 1.103, 1.267, 1.438, 1.621 } };
        const double mean = kShortMean * std::pow (kLongMean / kShortMean, double (size01_));
        int last = 0;
        for (int i = 0; i < kLines; ++i)
        {
            int n = std::max (last + 1, int (mean * ratios[int (side_)][i] * sr_));
            while (! prime (n)) ++n;
            want_[std::size_t (i)] = last = n;
        }
    }

    void update() noexcept
    {
        if (line_.empty()) return;        // prepare() will
        std::array<double, kLines> square {}, pole {};
        const double cosDamp = std::cos (kTwoPi * std::min (double (damp_) / sr_, 0.5));
        for (std::size_t i = 0; i < std::size_t (kLines); ++i)
        {
            const double seconds = (double (to_[i]) + depth_) / sr_;
            const double g = std::pow (10.0, -3.0 * seconds / double (decay_));
            square[i] = g * g;

            // The one-pole that loses the same again at the damping frequency.
            const double b = (1.0 - square[i] * cosDamp) / (1.0 - square[i]);
            pole[i] = b - std::sqrt (std::max (0.0, b * b - 1.0));
            aim (gain_[i], gainLeft_[i], g);
            aim (pole_[i], poleLeft_[i], pole[i]);
            ramping_ = ramping_ || gainLeft_[i] != 0.0f || poleLeft_[i] != 0.0f;
        }

        // What an impulse puts out in all: an eighth of what circulates, every
        // pass, with the lines mixed evenly by the matrix each time.
        double energy = 0.0, loudest = 0.0;
        for (int k = 0; k < kPoints; ++k)
        {
            double pass = 0.0;
            for (std::size_t i = 0; i < std::size_t (kLines); ++i)
                pass += square[i] * (1.0 - pole[i]) * (1.0 - pole[i]) / (1.0 - 2.0 * pole[i] * cos_[k] + pole[i] * pole[i]);
            const double here = 0.125 * loss_[k] / (1.0 - loss_[k] * pass / kLines);
            energy += here;
            loudest = std::max (loudest, here);
        }
        aim (calm_, calmLeft_, std::sqrt (energy / kPoints / loudest));
        aim (norm_, normLeft_, 1.0 / std::sqrt (energy / kPoints));
    }

    double sr_ = 48000.0;
    Side side_ = Side::A;
    float size01_ = 0.4f, decay_ = 1.8f, damp_ = 6000.0f;       // the plan's defaults

    std::vector<float> line_;
    int mask_ = 0, write_ = 0;
    std::array<int, kLines> want_ {}, from_ {}, to_ {};
    int fade_ = 0, fadeLen_ = 1;
    bool ramping_ = false;          // whether any line's gain or pole is still on its way
    std::array<float, kLines> gain_ {}, gainLeft_ {}, pole_ {}, poleLeft_ {};
    float norm_ = 1.0f, normLeft_ = 0.0f, calm_ = 1.0f, calmLeft_ = 0.0f, keep_ = 0.0f, depth_ = 0.0f, drift_ = 1.0f;
    float low_[kLines] {}, lfoSin_[kLines] {}, lfoCos_[kLines] {}, turnSin_[kLines] {}, turnCos_[kLines] {};
    double cos_[kPoints] {}, loss_[kPoints] {};
};

} // namespace px
