// What the render tool measures. Per-band figures come from an averaged
// spectrum, so one pass gives every band; nothing here touches the audio.
#pragma once
#include "wav.h"

#include <algorithm>
#include <cmath>
#include <complex>
#include <vector>

namespace measure {

constexpr double kPi = 3.14159265358979323846;
constexpr int kBands = 5;
// The bands reference/MEASUREMENTS.md uses.
constexpr double kEdges[kBands + 1] { 20, 120, 500, 2000, 8000, 20000 };
constexpr const char* kNames[kBands] { "20-120", "120-500", "500-2k", "2k-8k", "8k-20k" };

inline double powDb (double p) { return p > 0.0 ? 10.0 * std::log10 (p) : -1000.0; }
inline double ampDb (double a) { return a > 0.0 ? 20.0 * std::log10 (a) : -1000.0; }

using Spectrum = std::vector<std::complex<double>>;

// In-place radix-2 FFT. The size must be a power of two.
inline void fft (Spectrum& x)
{
    const std::size_t n = x.size();
    for (std::size_t i = 1, j = 0; i < n; ++i)
    {
        std::size_t bit = n >> 1;
        for (; j & bit; bit >>= 1) j ^= bit;
        j ^= bit;
        if (i < j) std::swap (x[i], x[j]);
    }
    std::vector<std::complex<double>> w;
    for (std::size_t len = 2; len <= n; len <<= 1)
    {
        w.resize (len / 2);
        for (std::size_t k = 0; k < len / 2; ++k)
            w[k] = std::polar (1.0, -2.0 * kPi * double (k) / double (len));
        for (std::size_t i = 0; i < n; i += len)
            for (std::size_t k = 0; k < len / 2; ++k)
            {
                // Written out: operator* on std::complex checks for NaN and is slow.
                const auto a = x[i + k], c = x[i + k + len / 2];
                const std::complex<double> b { c.real() * w[k].real() - c.imag() * w[k].imag(),
                                               c.real() * w[k].imag() + c.imag() * w[k].real() };
                x[i + k] = a + b; x[i + k + len / 2] = a - b;
            }
    }
}

struct Level
{
    double l = 0, r = 0, lr = 0;                      // energies and cross energy

    double fold() const { return 0.25 * (l + r + 2.0 * lr); }
    double corr() const { const double d = std::sqrt (l * r); return d > 0.0 ? lr / d : 1.0; }
    double balanceDb() const { return powDb (l) - powDb (r); }   // + leans left
    void add (const Level& o) { l += o.l; r += o.r; lr += o.lr; }
};

struct Stats
{
    Level all;
    Level band[kBands];
    double peak = 0.0;
};

// from: first frame counted, so a test can skip the settling time.
inline Stats analyse (const wav::Audio& a, std::size_t from = 0)
{
    Stats s;
    for (std::size_t i = from; i < a.frames(); ++i)
    {
        const double l = a.left[i], r = a.right[i];
        s.all.add ({ l * l, r * r, l * r });
        s.peak = std::max (s.peak, std::max (std::fabs (l), std::fabs (r)));
    }

    // Half-overlapped Hann windows, starting half a window early so that short
    // files and the first moments count too. Left and right go through as the
    // real and imaginary part of one FFT and are separated afterwards.
    constexpr std::size_t N = 8192;
    std::vector<double> window (N);
    for (std::size_t i = 0; i < N; ++i)
        window[i] = 0.5 - 0.5 * std::cos (2.0 * kPi * double (i) / double (N));

    std::vector<int> bandOf (N / 2, -1);
    for (std::size_t k = 1; k < N / 2; ++k)
    {
        const double hz = double (k) * a.sampleRate / double (N);
        for (int b = 0; b < kBands; ++b)
            if (hz >= kEdges[b] && hz < kEdges[b + 1]) bandOf[k] = b;
    }

    Spectrum x (N);
    const long long first = (long long) from, end = (long long) a.frames();
    for (long long p = first - (long long) N / 2; p < end; p += (long long) N / 2)
    {
        for (std::size_t i = 0; i < N; ++i)
        {
            const long long q = p + (long long) i;
            const bool in = q >= first && q < end;
            x[i] = in ? std::complex<double> (window[i] * a.left[std::size_t (q)],
                                              window[i] * a.right[std::size_t (q)])
                      : std::complex<double> (0.0, 0.0);
        }
        fft (x);
        for (std::size_t k = 1; k < N / 2; ++k)
        {
            if (bandOf[k] < 0) continue;
            const auto u = x[k], v = std::conj (x[N - k]);
            const auto L = 0.5 * (u + v), d = 0.5 * (u - v);
            const std::complex<double> R { d.imag(), -d.real() };
            s.band[bandOf[k]].add ({ std::norm (L), std::norm (R),
                                     L.real() * R.real() + L.imag() * R.imag() });
        }
    }
    return s;
}

// Magnitude of an impulse response in dB, as max minus min over 200 Hz-8 kHz.
// Run on a mono fold this is the comb ripple.
inline double rippleDb (const std::vector<float>& ir, double sampleRate)
{
    std::size_t n = 1;
    while (n < ir.size()) n <<= 1;
    Spectrum x (n);
    for (std::size_t i = 0; i < ir.size(); ++i) x[i] = ir[i];
    fft (x);
    double lo = 1e9, hi = -1e9;
    for (std::size_t k = 1; k < n / 2; ++k)
    {
        const double hz = double (k) * sampleRate / double (n);
        if (hz < 200.0 || hz > 8000.0) continue;
        const double d = ampDb (std::abs (x[k]));
        lo = std::min (lo, d); hi = std::max (hi, d);
    }
    return hi - lo;
}

} // namespace measure
