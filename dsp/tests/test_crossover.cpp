// The band splitter: the three bands sum flat, each is the shape it claims to
// be, and the crossovers can be moved while audio plays.
#include "engine/crossover.h"
#include "engine/finite.h"
#include <cmath>
#include <complex>
#include <cstdio>
#include <initializer_list>
#include <string>
#include <vector>

static int fails = 0;
static void check (bool ok, const std::string& what)
{
    std::printf ("%s  %s\n", ok ? "pass" : "FAIL", what.c_str());
    if (! ok) ++fails;
}

constexpr double kTwoPi = 6.283185307179586;
static double db (double a) { return a > 0 ? 20.0 * std::log10 (a) : -1000.0; }

struct Response { std::vector<float> low, mid, high, sum; double sr; };

static Response impulse (double sr, float f1, float f2)
{
    px::BandSplitter s;
    s.setFrequencies (f1, f2);
    s.prepare (sr);
    Response r; r.sr = sr;
    for (int i = 0; i < 32768; ++i)
    {
        const auto b = s.process (i == 0 ? 1.0f : 0.0f);
        r.low.push_back (b.low); r.mid.push_back (b.mid); r.high.push_back (b.high);
        r.sum.push_back (b.low + b.mid + b.high);
    }
    return r;
}

static double at (const std::vector<float>& ir, double sr, double hz)
{
    const std::complex<double> step = std::polar (1.0, -kTwoPi * hz / sr);
    std::complex<double> w = 1.0, acc = 0.0;
    for (float v : ir) { acc += w * double (v); w *= step; }
    return db (std::abs (acc));
}

// Largest |level| of the summed bands, third-octave steps from 20 Hz to 20 kHz.
static double flatness (const Response& r)
{
    double worst = 0.0;
    for (double hz = 20.0; hz <= 20000.0; hz *= 1.2599)
        worst = std::max (worst, std::fabs (at (r.sum, r.sr, hz)));
    return worst;
}

int main()
{
    for (double sr : { 44100.0, 48000.0, 96000.0, 192000.0 })
    {
        const std::string rate = std::to_string (int (sr));

        // Flat at the defaults and at every corner of both ranges, including the
        // two crossovers on top of each other.
        double worst = 0.0;
        for (float f1 : { 40.0f, 160.0f, 800.0f })
            for (float f2 : { 800.0f, 3200.0f, 12000.0f })
                worst = std::max (worst, flatness (impulse (sr, f1, f2)));
        std::printf ("%s: worst deviation of the sum %.5f dB\n", rate.c_str(), worst);
        check (worst < 0.1, "the bands sum flat within 0.1 dB at " + rate);

        // Shape. LR4 is 6.02 dB down on both sides of a crossover.
        const Response r = impulse (sr, 160.0f, 3200.0f);
        const double l1 = at (r.low, sr, 160), m1 = at (r.mid, sr, 160),
                     m2 = at (r.mid, sr, 3200), h2 = at (r.high, sr, 3200);
        std::printf ("%s: at 160 Hz low %.2f mid %.2f, at 3.2 kHz mid %.2f high %.2f dB\n",
                     rate.c_str(), l1, m1, m2, h2);
        for (double v : { l1, m1, m2, h2 })
            check (std::fabs (v + 6.02) < 0.1, "a crossover is 6 dB down at its own frequency, at " + rate);

        // 24 dB per octave, read where the bilinear transform has not bent it.
        const double lowSlope  = at (r.low, sr, 640) - at (r.low, sr, 1280);
        const double highSlope = at (r.high, sr, 800) - at (r.high, sr, 400);
        std::printf ("%s: slopes %.1f and %.1f dB per octave\n", rate.c_str(), lowSlope, highSlope);
        check (std::fabs (lowSlope - 24.0) < 1.0 && std::fabs (highSlope - 24.0) < 1.0,
               "the slopes are 24 dB per octave at " + rate);

        check (std::fabs (r.high[0]) > 0.1f, "no latency: the first sample in is in the first sample out, at " + rate);
    }

    // The frequencies land where they were set, whatever the sample rate, and
    // out-of-range requests clamp rather than swap or blow up.
    {
        const Response wild = impulse (48000.0, 5000.0f, 10.0f), clamped = impulse (48000.0, 800.0f, 800.0f);
        check (wild.low == clamped.low && wild.high == clamped.high, "out-of-range frequencies clamp to the ranges");
    }

    // Moving a crossover while a tone plays must not click in any band.
    {
        double worst = 0.0;
        for (double hz : { 60.0, 110.0, 400.0 })
            for (int dir = 0; dir < 2; ++dir)
            {
                px::BandSplitter s;
                const float a1 = dir ? 800.0f : 40.0f, b1 = dir ? 40.0f : 800.0f;
                const float a2 = dir ? 12000.0f : 800.0f, b2 = dir ? 800.0f : 12000.0f;
                s.setFrequencies (a1, a2);
                s.prepare (48000.0);
                px::BandSplitter::Bands p {};
                const double step = 0.3 * kTwoPi * hz / 48000.0;      // of the tone itself
                for (int i = 0; i < 48000; ++i)
                {
                    if (i == 24011) s.setFrequencies (b1, b2);
                    const auto b = s.process (float (0.3 * std::sin (kTwoPi * hz * i / 48000.0)));
                    if (i > 12000)
                        for (float d : { b.low - p.low, b.mid - p.mid, b.high - p.high,
                                         (b.low + b.mid + b.high) - (p.low + p.mid + p.high) })
                            worst = std::max (worst, std::fabs (double (d)) / step);
                    p = b;
                }
            }
        std::printf ("largest step while moving: %.2f times the tone's own\n", worst);
        check (worst < 4.0, "moving the crossovers does not click");
    }

    // A glide ends exactly on the settings, not near them.
    {
        px::BandSplitter moved, fixed;
        moved.setFrequencies (40.0f, 12000.0f); moved.prepare (48000.0);
        moved.setFrequencies (250.0f, 5000.0f);
        for (int i = 0; i < 48000; ++i) moved.process (0.0f);
        moved.reset();
        fixed.setFrequencies (250.0f, 5000.0f); fixed.prepare (48000.0);
        bool same = true;
        for (int i = 0; i < 4096; ++i)
        {
            const float x = i == 0 ? 1.0f : 0.0f;
            const auto a = moved.process (x), b = fixed.process (x);
            if (a.low != b.low || a.mid != b.mid || a.high != b.high) same = false;
        }
        check (same, "a moved crossover lands exactly on its new frequency");
    }

    // Ten seconds of full-scale noise with the frequencies thrown about.
    {
        px::BandSplitter s; s.prepare (44100.0);
        unsigned rng = 11;
        auto next = [&rng] { rng = rng * 1664525u + 1013904223u; return float (double (rng >> 8) / 16777216.0); };
        float peak = 0.0f; bool finite = true;
        for (int i = 0; i < 441000; ++i)
        {
            if (i % 37 == 0) s.setFrequencies (40.0f + 760.0f * next(), 800.0f + 11200.0f * next());
            const auto b = s.process (next() * 2.0f - 1.0f);
            for (const float& v : { b.low, b.mid, b.high })
            { if (! px::isFinite (v)) finite = false; peak = std::max (peak, std::fabs (v)); }
        }
        std::printf ("random automation: peak %.2f\n", peak);
        check (finite && peak < 4.0f, "random automation stays bounded");

        for (int i = 0; i < 441000; ++i) s.process (0.0f);
        const auto b = s.process (0.0f);
        check (std::fabs (b.low) + std::fabs (b.mid) + std::fabs (b.high) < 1.0e-6f, "and it decays to silence");
    }

    std::printf (fails ? "\n%d failed\n" : "\nall good\n", fails);
    return fails ? 1 : 0;
}
