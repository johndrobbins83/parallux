// The measurement core: what the meters will show, and the only place any of it
// is worked out. It listens and never changes the sound.
//
//   correlation   +1 alike, 0 unrelated, -1 opposite
//   monoDb        the level of the mono fold against the stereo, in dB
//   width         per band, the side's share of the power: 0 mono, 0.5 as much
//                 side as mid, 1 nothing but side
//   peak          the highest sample, and the highest point of the waveform
//                 between samples (true peak, four times oversampled), held
//                 until asked for
//
// Running values average over 300 ms. Silence reads as harmless: alike, no loss,
// no width. A band that stops lets go of its last width within about a second
// (D-127): mid and side are also followed over 50 ms, and once a band's last 50 ms
// are 10 to 20 dB under its 300 ms average, what it reads moves over to the width
// of what is in it now; under -90 dB it fades to none.
#pragma once
#include "engine/crossover.h"
#include "engine/finite.h"
#include "engine/ms.h"
#include "engine/realtime.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <initializer_list>

namespace px {

// Four-times oversampling, for the peaks between samples. Windowed sinc.
class TruePeak
{
public:
    static constexpr int kPhases = 4, kTaps = 48;

    TruePeak()
    {
        // Phase 0 is the sample itself and needs no filter.
        for (int p = 1; p < kPhases; ++p)
        {
            double sum = 0.0;
            std::array<double, std::size_t (kTaps)> h {};
            for (int k = 0; k < kTaps; ++k)
            {
                const double x = double (k) - (kTaps / 2 - 1) - double (p) / kPhases;
                const double pos = x / (kTaps / 2);       // -1 to +1 over the window
                h[std::size_t (k)] = sinc (x) * bessel (kBeta * std::sqrt (std::max (0.0, 1.0 - pos * pos)));
                sum += h[std::size_t (k)];
            }
            // Each phase passes a steady level at exactly that level.
            for (int k = 0; k < kTaps; ++k)
                taps_[std::size_t (p - 1)][std::size_t (k)] = float (h[std::size_t (k)] / sum);
        }
        reset();
    }

    void reset() noexcept { line_.fill (0.0f); at_ = 0; }

    // The largest magnitude of the sample and of the three points before it.
    float process (float x) noexcept PX_NONBLOCKING
    {
        // Written twice, so the filter reads one unbroken run.
        line_[std::size_t (at_)] = line_[std::size_t (at_ + kTaps)] = x;
        if (++at_ == kTaps) at_ = 0;

        const float* v = line_.data() + at_;      // oldest first
        float most = std::fabs (x);
        for (const auto& t : taps_)
        {
            float y = 0.0f;
            for (int k = 0; k < kTaps; ++k) y += t[std::size_t (k)] * v[k];
            most = std::max (most, std::fabs (y));
        }
        return most;
    }

private:
    static constexpr double kBeta = 5.0;

    static double sinc (double x)
    {
        const double a = 3.14159265358979323846 * x;
        return std::fabs (a) < 1.0e-12 ? 1.0 : std::sin (a) / a;
    }

    // Modified Bessel function, for the Kaiser window.
    static double bessel (double x)
    {
        double sum = 1.0, term = 1.0;
        for (int k = 1; k < 40; ++k) { term *= (x / (2.0 * k)) * (x / (2.0 * k)); sum += term; }
        return sum;
    }

    std::array<std::array<float, std::size_t (kTaps)>, std::size_t (kPhases - 1)> taps_ {};
    std::array<float, std::size_t (2 * kTaps)> line_ {};
    int at_ = 0;
};

class Meter
{
public:
    struct Reading
    {
        float correlation = 1.0f, monoDb = 0.0f;
        std::array<float, 3> width {};            // low, mid, high
        float peak = 0.0f, truePeak = 0.0f;       // linear
        // Each band's power over the last 50 ms in dB (-200 for nothing): how much is there to have
        // a width, so a band that only leaks from the next one can be shown as quiet (D-131).
        std::array<float, 3> bandDb { -200.0f, -200.0f, -200.0f };
    };

    void prepare (double sampleRate)
    {
        keep_ = std::exp (-1.0 / (0.300 * sampleRate));
        keepFast_ = std::exp (-1.0 / (0.050 * sampleRate));
        splitM_.prepare (sampleRate);
        splitS_.prepare (sampleRate);
        reset();
    }

    void reset() noexcept
    {
        splitM_.reset(); splitS_.reset();
        peakL_.reset();  peakR_.reset();
        ll_ = rr_ = lr_ = 0.0;
        mid_.fill (0.0); side_.fill (0.0); fastMid_.fill (0.0); fastSide_.fill (0.0);
        peak_ = truePeak_ = 0.0f;
    }

    // The bands are the chain's, so a width bar means the band the knob moves.
    void setFrequencies (float lowMid, float midHigh) noexcept
    {
        splitM_.setFrequencies (lowMid, midHigh);
        splitS_.setFrequencies (lowMid, midHigh);
    }

    void process (const float* left, const float* right, std::size_t n) noexcept PX_NONBLOCKING
    {
        for (std::size_t i = 0; i < n; ++i)
        {
            // Held to +60 dBFS, so that no sample can overflow what is kept.
            const float l = std::clamp (finiteOrZero (left[i]),  -1000.0f, 1000.0f);
            const float r = std::clamp (finiteOrZero (right[i]), -1000.0f, 1000.0f);

            follow (ll_, double (l) * l);
            follow (rr_, double (r) * r);
            follow (lr_, double (l) * r);

            const MS ms = encode (l, r);
            const auto m = splitM_.process (ms.mid), s = splitS_.process (ms.side);
            follow (mid_[0],  double (m.low)  * m.low);
            follow (mid_[1],  double (m.mid)  * m.mid);
            follow (mid_[2],  double (m.high) * m.high);
            follow (side_[0], double (s.low)  * s.low);
            follow (side_[1], double (s.mid)  * s.mid);
            follow (side_[2], double (s.high) * s.high);
            follow (fastMid_[0],  double (m.low)  * m.low,  keepFast_);
            follow (fastMid_[1],  double (m.mid)  * m.mid,  keepFast_);
            follow (fastMid_[2],  double (m.high) * m.high, keepFast_);
            follow (fastSide_[0], double (s.low)  * s.low,  keepFast_);
            follow (fastSide_[1], double (s.mid)  * s.mid,  keepFast_);
            follow (fastSide_[2], double (s.high) * s.high, keepFast_);

            peak_     = std::max ({ peak_, std::fabs (l), std::fabs (r) });
            truePeak_ = std::max ({ truePeak_, peakL_.process (l), peakR_.process (r) });
        }
    }

    Reading read() const noexcept
    {
        Reading out;
        // Below -100 dBFS is silence. Either channel alone being silent is not:
        // that is a hard pan, unrelated rather than alike.
        const double both = ll_ + rr_;
        if (both > kSilence)
        {
            const double d = std::sqrt (ll_ * rr_);
            out.correlation = d > kSilence * 1.0e-3 ? float (std::clamp (lr_ / d, -1.0, 1.0)) : 0.0f;
            const double fold = std::max (0.25 * (both + 2.0 * lr_), 1.0e-30);
            out.monoDb = float (std::max (-100.0, 10.0 * std::log10 (fold / (0.5 * both))));
        }
        for (std::size_t b = 0; b < 3; ++b)
        {
            const double all = mid_[b] + side_[b];
            const double recent = fastMid_[b] + fastSide_[b];
            out.bandDb[b] = recent > 1.0e-20 ? float (10.0 * std::log10 (recent)) : -200.0f;
            if (all <= kSilence) { out.width[b] = 0.0f; continue; }
            const double now = fastMid_[b] + fastSide_[b];
            const double slow = side_[b] / all, fast = now > 1.0e-30 ? fastSide_[b] / now : 0.0;
            // Playing: the 300 ms reading. Stopped (the last 50 ms 10-20 dB and more under the
            // average): the width of what is left in it. Under -90 dB, fading to none.
            const double drop = now > 1.0e-30 ? 10.0 * std::log10 (now / all) : -300.0;
            const double keepSlow = std::clamp ((drop + 20.0) / 10.0, 0.0, 1.0);
            const double here = now > 1.0e-30 ? std::clamp ((10.0 * std::log10 (now) + 100.0) / 10.0, 0.0, 1.0) : 0.0;
            out.width[b] = float ((keepSlow * slow + (1.0 - keepSlow) * fast) * here);
        }
        out.peak = peak_;
        out.truePeak = truePeak_;
        return out;
    }

    // The peaks since this was last called.
    void clearPeaks() noexcept { peak_ = truePeak_ = 0.0f; }

private:
    static constexpr double kSilence = 1.0e-10;

    void follow (double& kept, double now) noexcept { follow (kept, now, keep_); }
    static void follow (double& kept, double now, double keep) noexcept
    {
        kept = now + (kept - now) * keep;
        if (kept < 1.0e-30 && kept > -1.0e-30) kept = 0.0;    // no denormals in a long silence
    }

    double keep_ = 0.0, keepFast_ = 0.0, ll_ = 0.0, rr_ = 0.0, lr_ = 0.0;
    std::array<double, 3> mid_ {}, side_ {}, fastMid_ {}, fastSide_ {};
    BandSplitter splitM_, splitS_;
    TruePeak peakL_, peakR_;
    float peak_ = 0.0f, truePeak_ = 0.0f;
};

// Whether there is anything there, and whether it is mono. Peaks that fall away:
// quickly for the level, over 300 ms for mid and side, so that a moment in the
// centre is not called mono.
class Presence
{
public:
    static constexpr float kFloor = 3.1623e-4f;       // -70 dBFS
    static constexpr float kMono  = 3.1623e-3f;       // side 50 dB under the mid

    void prepare (double sampleRate)
    {
        fast_ = float (std::exp (-1.0 / (0.100 * sampleRate)));
        slow_ = float (std::exp (-1.0 / (0.300 * sampleRate)));
        reset();
    }

    void reset() noexcept { level_ = mid_ = side_ = 0.0f; }

    void process (const float* left, const float* right, std::size_t n) noexcept PX_NONBLOCKING
    {
        for (std::size_t i = 0; i < n; ++i)
        {
            const float l = std::clamp (finiteOrZero (left[i]),  -1000.0f, 1000.0f);
            const float r = std::clamp (finiteOrZero (right[i]), -1000.0f, 1000.0f);
            const MS ms = encode (l, r);
            level_ = std::max ({ std::fabs (l), std::fabs (r), level_ * fast_ });
            mid_   = std::max (std::fabs (ms.mid),  mid_  * slow_);
            side_  = std::max (std::fabs (ms.side), side_ * slow_);
        }
        // Not left to fade into denormals.
        for (float* v : { &level_, &mid_, &side_ })
            if (*v < 1.0e-20f) *v = 0.0f;
    }

    float level() const noexcept { return level_; }
    bool  silent() const noexcept { return level_ < kFloor; }
    bool  mono() const noexcept   { return ! silent() && side_ < mid_ * kMono; }

private:
    float fast_ = 0.0f, slow_ = 0.0f, level_ = 0.0f, mid_ = 0.0f, side_ = 0.0f;
};

} // namespace px
