// The measurement core, against signals whose answers are known.
#include "output/meter.h"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <initializer_list>
#include <limits>
#include <string>
#include <vector>

static int fails = 0;
static void check (bool ok, const std::string& what)
{
    std::printf ("%s  %s\n", ok ? "pass" : "FAIL", what.c_str());
    if (! ok) ++fails;
}

constexpr double kTwoPi = 6.283185307179586;
struct Audio { std::vector<float> l, r; };

template <typename F>
static Audio make (std::size_t n, F f)
{
    Audio a { std::vector<float> (n), std::vector<float> (n) };
    for (std::size_t i = 0; i < n; ++i) f (i, a.l[i], a.r[i]);
    return a;
}

static px::Meter::Reading measure (const Audio& a, double rate = 48000.0, float lowMid = 160.0f, float midHigh = 3200.0f, std::size_t block = 64)
{
    px::Meter m;
    m.setFrequencies (lowMid, midHigh);
    m.prepare (rate);
    for (std::size_t i = 0; i < a.l.size(); i += block)
        m.process (a.l.data() + i, a.r.data() + i, std::min (block, a.l.size() - i));
    return m.read();
}

static bool near (double a, double b, double by) { return std::fabs (a - b) <= by; }
static std::string num (double v) { return std::to_string (v); }

int main()
{
    // Correlation and fold: l = a m + b s, r = a m - b s with m and s a quarter
    // turn apart, so corr = (a2 - b2) / (a2 + b2) and fold = a2 / (a2 + b2).
    for (double rate : { 44100.0, 48000.0, 96000.0, 192000.0 })
        for (auto [a, b] : { std::pair { 1.0, 0.0 }, { 1.0, 0.5 }, { 1.0, 1.0 }, { 0.5, 1.0 }, { 0.0, 1.0 } })
        {
            const auto x = make (std::size_t (rate * 3), [&] (std::size_t i, float& l, float& r)
            {
                const double w = kTwoPi * 700.0 * double (i) / rate;
                l = float (0.3 * (a * std::sin (w) + b * std::cos (w)));
                r = float (0.3 * (a * std::sin (w) - b * std::cos (w)));
            });
            const auto got = measure (x, rate);
            const double corr = (a * a - b * b) / (a * a + b * b), fold = a * a / (a * a + b * b);
            check (near (got.correlation, corr, 0.002), "correlation " + num (got.correlation) + " for " + num (corr));
            check (a > 0.0 ? near (got.monoDb, 10.0 * std::log10 (fold), 0.02) : got.monoDb < -60.0, "mono fold " + num (got.monoDb) + " dB");
            check (near (got.width[1], 1.0 - fold, 0.002), "width " + num (got.width[1]) + " for " + num (1.0 - fold));
        }

    // A hard pan: nothing to compare, and it loses 3 dB in mono.
    for (int side : { 0, 1 })
    {
        const auto x = make (144000, [&] (std::size_t i, float& l, float& r)
        { (side == 0 ? l : r) = float (0.3 * std::sin (kTwoPi * 700.0 * double (i) / 48000.0)); });
        const auto got = measure (x);
        check (near (got.correlation, 0.0, 0.001) && near (got.monoDb, -3.0103, 0.01) && near (got.width[1], 0.5, 0.002), "a hard pan reads 0, -3 dB, half");
    }

    // Each band its own, at the crossovers it is given.
    const double hz[3] { 40.0, 720.0, 14000.0 };
    for (int band = 0; band < 3; ++band)
        for (double s : { 0.0, 0.5, 1.0 })
        {
            const auto x = make (144000, [&] (std::size_t i, float& l, float& r)
            {
                double m = 0, d = 0;
                for (int t = 0; t < 3; ++t)
                {
                    const double w = kTwoPi * hz[t] * double (i) / 48000.0;
                    m += std::sin (w);
                    if (t == band) d += s * std::cos (w);
                }
                l = float (0.2 * (m + d)); r = float (0.2 * (m - d));
            });
            const auto got = measure (x);
            for (int t = 0; t < 3; ++t)
            {
                const double want = t == band ? s * s / (1.0 + s * s) : 0.0;
                check (near (got.width[std::size_t (t)], want, 0.01), "band " + std::to_string (t) + " width " + num (got.width[std::size_t (t)]) + " for " + num (want));
            }
        }
    {
        // 500 Hz is mid by default and low once the crossover is above it.
        const auto x = make (144000, [] (std::size_t i, float& l, float& r) { l = float (0.2 * std::sin (kTwoPi * 300.0 * double (i) / 48000.0)); r = -l; });
        const auto y = make (144000, [] (std::size_t i, float& l, float& r) { l = r = float (0.2 * std::sin (kTwoPi * 8000.0 * double (i) / 48000.0)); });
        Audio z = x;
        for (std::size_t i = 0; i < z.l.size(); ++i) { z.l[i] += y.l[i]; z.r[i] += y.r[i]; }
        const auto a = measure (z, 48000.0, 160.0f, 3200.0f), b = measure (z, 48000.0, 800.0f, 3200.0f);
        check (a.width[1] > 0.9f && b.width[0] > 0.99f && b.width[1] < a.width[1] + 0.01f && a.width[2] < 0.01f, "the crossovers are the ones it was given");
        const auto c = measure (z, 48000.0, 160.0f, 12000.0f);
        check (c.width[1] < 0.6f, "both of them, " + num (c.width[1]));
    }

    // True peak. A sine's is its amplitude, wherever the samples fall. Read four
    // times a cycle of the sample clock it can be low by cos (pi f / 4 fs).
    for (double rate : { 44100.0, 48000.0, 96000.0 })
        for (double part : { 0.01, 0.1, 0.2, 0.25, 0.3, 0.4, 0.45 })
            for (double turn : { 0.0, 0.125, 0.25, 0.4 })
            {
                const double amp = 0.7;
                const auto x = make (24000, [&] (std::size_t i, float& l, float& r)
                {
                    // Faded in: a sine that starts abruptly really does overshoot.
                    const double fade = std::min (1.0, double (i) / 4000.0);
                    l = float (fade * amp * std::sin (kTwoPi * (part * double (i) + turn)));
                    r = 0.0f;
                });
                for (int ch : { 0, 1 })
                {
                    Audio y = x;
                    if (ch == 1) std::swap (y.l, y.r);
                    const auto got = measure (y, rate);
                    const double db = 20.0 * std::log10 (got.truePeak / amp), least = 20.0 * std::log10 (std::cos (kTwoPi / 8.0 * part));
                    check (db > least - 0.15 && db < 0.15 && got.truePeak >= got.peak, "true peak at " + num (part) + " of the rate, off by " + num (db) + " dB");
                }
            }
    {
        // The textbook case: a quarter of the rate, half way between samples.
        const auto x = make (24000, [] (std::size_t i, float& l, float& r) { l = r = float (std::min (1.0, double (i) / 4000.0) * std::sin (kTwoPi * (0.25 * double (i) + 0.125))); });
        const auto got = measure (x);
        check (near (20.0 * std::log10 (got.peak), -3.0103, 0.01) && near (20.0 * std::log10 (got.truePeak), 0.0, 0.15),
               "samples at -3 dB, true peak at 0: " + num (20.0 * std::log10 (got.truePeak)));
    }
    {
        // A steady level is not read high.
        const auto x = make (24000, [] (std::size_t i, float& l, float& r) { l = r = float (0.5 * std::min (1.0, double (i) / 4000.0)); });
        check (near (measure (x).truePeak, 0.5, 1e-4), "a steady level reads as itself");
    }
    {
        // Every sample counts, the last included, on either channel and sign.
        for (int ch : { 0, 1 })
            for (float v : { 0.9f, -0.9f })
            {
                const auto x = make (1000, [&] (std::size_t i, float& l, float& r) { if (i == 999) (ch == 0 ? l : r) = v; });
                const auto got = measure (x);
                check (got.peak == 0.9f && got.truePeak >= 0.9f, "the last sample counts");
            }
    }

    // Nothing left in mono has a floor, rather than minus infinity.
    {
        const auto x = make (48000, [] (std::size_t i, float& l, float& r) { l = float (0.3 * std::sin (kTwoPi * 700.0 * double (i) / 48000.0)); r = -l; });
        check (measure (x).monoDb == -100.0f, "nothing left in mono reads -100 dB");
    }
    // Mid and side are split at the same place.
    {
        const auto x = make (144000, [] (std::size_t i, float& l, float& r)
        { const double w = kTwoPi * 300.0 * double (i) / 48000.0; l = float (0.2 * (std::sin (w) + std::cos (w))); r = float (0.2 * (std::sin (w) - std::cos (w))); });
        const auto low = measure (x, 48000.0, 800.0f, 3200.0f), mid = measure (x, 48000.0, 40.0f, 3200.0f);
        check (near (low.width[0], 0.5, 0.01) && near (mid.width[1], 0.5, 0.01), "mid and side are split alike, " + num (low.width[0]));
    }
    // A peak between samples that is only ever negative.
    for (double sign : { 1.0, -1.0 })
    {
        const auto x = make (24000, [&] (std::size_t i, float& l, float& r)
        { l = r = float (sign * 0.35 * std::min (1.0, double (i) / 4000.0) * (1.0 + std::sin (kTwoPi * (0.25 * double (i) + 0.125)))); });
        const auto got = measure (x);
        check (got.peak < 0.6f && near (got.truePeak, 0.7, 0.01), "a peak between samples, of either sign, " + num (got.truePeak));
    }
    // The points between samples, where they ought to be: tones that visit the
    // same few phases for ever, so no sample ever lands on the peak.
    for (double part : { 0.25, 0.375, 0.4375, 0.45 })
        for (double turn : { 1.0 / 32.0, 1.0 / 16.0, 1.0 / 8.0 })
        {
            const auto x = make (24000, [&] (std::size_t i, float& l, float& r)
            { l = r = float (0.7 * std::min (1.0, double (i) / 4000.0) * std::sin (kTwoPi * (part * double (i) + turn))); });
            double want = 0;
            for (int k = 0; k < 320; ++k) want = std::max (want, 0.7 * std::fabs (std::sin (kTwoPi * (part * k / 4.0 + turn))));
            const double db = 20.0 * std::log10 (measure (x).truePeak / want);
            check (std::fabs (db) < 0.05, "between samples at " + num (part) + " of the rate, " + num (db) + " dB");
        }

    // Peaks are held until cleared, and only the peaks are.
    {
        px::Meter m;
        m.prepare (48000.0);
        auto x = make (48000, [] (std::size_t i, float& l, float& r) { const double w = kTwoPi * 700.0 * double (i) / 48000.0; l = float (0.4 * std::sin (w)); r = float (0.4 * std::cos (w)); });
        x.l[100] = 0.95f;
        m.process (x.l.data(), x.r.data(), 48000);
        check (m.read().peak == 0.95f && m.read().peak == 0.95f, "held");
        const auto before = m.read();
        m.clearPeaks();
        check (m.read().peak == 0.0f && m.read().truePeak == 0.0f && m.read().correlation == before.correlation && m.read().width == before.width, "cleared, and nothing else is");
        m.process (x.l.data() + 2400, x.r.data() + 2400, 2400);   // on a whole cycle, so nothing jumps
        check (near (m.read().peak, 0.4, 0.001) && m.read().truePeak < 0.42f, "then only what came after");
        m.reset();
        const auto zero = m.read();
        check (zero.correlation == 1.0f && zero.monoDb == 0.0f && zero.width == std::array<float, 3> {} && zero.peak == 0.0f && zero.truePeak == 0.0f, "a reset forgets everything");
        std::vector<float> silence (48000, 0.0f);
        m.process (silence.data(), silence.data(), 48000);
        check (m.read().truePeak == 0.0f && m.read().width == std::array<float, 3> {}, "in the filters as well");
    }

    // 300 ms: after that long a change is 63% of the way there.
    for (double rate : { 44100.0, 96000.0 })
    {
        px::Meter m;
        m.prepare (rate);
        const std::size_t n = std::size_t (0.3 * rate);
        std::vector<float> l (n, 0.5f), r (n, 0.5f), q (n, -0.5f);
        for (int k = 0; k < 20; ++k) m.process (l.data(), r.data(), n);
        m.process (l.data(), q.data(), n);
        check (near (m.read().correlation, 2.0 * std::exp (-1.0) - 1.0, 0.01), "it takes 300 ms at " + num (rate) + ", " + num (m.read().correlation));
    }

    // Silence, and a faint signal that is not.
    {
        const auto nothing = make (48000, [] (std::size_t, float& l, float& r) { l = r = 0.0f; });
        const auto got = measure (nothing);
        check (got.correlation == 1.0f && got.monoDb == 0.0f && got.width == std::array<float, 3> {} && got.truePeak == 0.0f, "silence reads as harmless");
        const auto faint = make (96000, [] (std::size_t i, float& l, float& r) { l = float (1e-4 * std::sin (kTwoPi * 700.0 * double (i) / 48000.0)); r = -l; });
        check (measure (faint).correlation < -0.99f && measure (faint).width[1] > 0.99f, "at -80 dBFS it still reads");
    }

    // A band that falls silent lets go of its width within a second (D-127), while the band
    // still playing keeps its own; a quiet band that is playing keeps reading.
    {
        px::Meter m;
        m.prepare (48000.0);
        m.setFrequencies (200.0f, 3000.0f);
        const std::size_t n = 480;
        std::vector<float> l (n), r (n);
        double t = 0.0;
        auto play = [&] (double seconds, double hz, double gain, bool side)
        {
            for (int k = 0; k < int (seconds * 100.0); ++k)
            {
                for (std::size_t i = 0; i < n; ++i, t += 1.0 / 48000.0)
                {
                    const float v = float (gain * std::sin (kTwoPi * hz * t));
                    l[i] = v; r[i] = side ? -v : v;
                }
                m.process (l.data(), r.data(), n);
            }
        };
        play (2.0, 1000.0, 0.5, true);
        check (m.read().width[1] > 0.99f, "the mid band played wide reads wide, " + num (m.read().width[1]));
        play (1.0, 60.0, 0.5, false);
        check (m.read().width[1] < 0.01f, "a second after it stops, it reads nothing, " + num (m.read().width[1]));
        check (m.read().width[0] < 0.01f, "and the low band, playing mono, reads mono");
        play (2.0, 1000.0, 1.0e-3, true);
        check (m.read().width[1] > 0.99f, "a quiet band at -60 dBFS, playing, reads in full, " + num (m.read().width[1]));
    }

    // Bad numbers, and loud ones. It recovers.
    {
        const float bad[] { std::numeric_limits<float>::quiet_NaN(), std::numeric_limits<float>::infinity(), -std::numeric_limits<float>::infinity(), 3.0e38f, -3.0e38f };
        for (float v : bad)
        {
            px::Meter m;
            m.prepare (48000.0);
            const auto x = make (288000, [] (std::size_t i, float& l, float& r) { l = float (0.3 * std::sin (kTwoPi * 700.0 * double (i) / 48000.0)); r = l; });
            float one[2] { v, v }, other[2] { 0.1f, v };
            m.process (one, other, 2);
            auto got = m.read();
            check (px::isFinite (got.correlation) && px::isFinite (got.monoDb) && px::isFinite (got.width[0]) && px::isFinite (got.width[1])
                   && px::isFinite (got.width[2]) && px::isFinite (got.peak) && px::isFinite (got.truePeak), "a bad sample leaves the readings finite");
            m.process (x.l.data(), x.r.data(), x.l.size());
            m.clearPeaks();
            m.process (x.l.data(), x.r.data(), x.l.size());
            got = m.read();
            check (near (got.correlation, 1.0, 0.01) && got.width[1] < 0.01f && got.truePeak < 0.31f, "and is forgotten");
        }
    }

    // The size of the host's blocks makes no difference, and it only listens.
    {
        unsigned rng = 9;
        auto next = [&rng] { rng = rng * 1664525u + 1013904223u; return float ((double (rng >> 8) / 8388608.0 - 1.0) * 0.3); };
        auto x = make (48000, [&] (std::size_t, float& l, float& r) { l = next(); r = 0.5f * l + next(); });
        const auto copy = x;
        const auto a = measure (x, 48000.0, 160.0f, 3200.0f, 64), b = measure (x, 48000.0, 160.0f, 3200.0f, 7), c = measure (x, 48000.0, 160.0f, 3200.0f, 48000);
        check (near (a.correlation, b.correlation, 1e-5) && near (a.correlation, c.correlation, 1e-5) && near (a.width[2], b.width[2], 1e-5) && near (a.truePeak, b.truePeak, 1e-5) && a.peak == c.peak, "any block size reads alike");
        check (x.l == copy.l && x.r == copy.r, "the sound is not touched");
        // Against the sums done directly, over the last 1.5 s or so.
        double ll = 0, rr = 0, lr = 0;
        for (std::size_t i = 0; i < x.l.size(); ++i)
        {
            const double g = std::exp (-double (x.l.size() - 1 - i) / (0.3 * 48000.0));
            ll += g * double (x.l[i]) * x.l[i]; rr += g * double (x.r[i]) * x.r[i]; lr += g * double (x.l[i]) * x.r[i];
        }
        check (near (a.correlation, lr / std::sqrt (ll * rr), 1e-4), "noise: correlation by the definition");
        check (near (a.monoDb, 10.0 * std::log10 (0.25 * (ll + rr + 2 * lr) / (0.5 * (ll + rr))), 1e-3), "noise: the fold by the definition");
    }

    // Presence: signal or none, mono or not.
    for (double rate : { 44100.0, 96000.0 })
    {
        auto feed = [&] (px::Presence& p, double seconds, double mid, double side)
        {
            const auto x = make (std::size_t (seconds * rate), [&] (std::size_t i, float& l, float& r)
            { const double w = kTwoPi * 700.0 * double (i) / rate; l = float (mid * std::sin (w) + side * std::cos (w)); r = float (mid * std::sin (w) - side * std::cos (w)); });
            for (std::size_t i = 0; i < x.l.size(); i += 64) p.process (x.l.data() + i, x.r.data() + i, std::min<std::size_t> (64, x.l.size() - i));
        };
        px::Presence p;
        p.prepare (rate);
        check (p.silent() && ! p.mono() && p.level() == 0.0f, "nothing is silent, and not mono");
        feed (p, 0.5, 0.3, 0.0);
        check (! p.silent() && p.mono() && near (p.level(), 0.3, 0.003), "mono is mono");
        feed (p, 0.5, 0.3, 0.0015);
        check (! p.mono(), "side 46 dB down is not");
        feed (p, 3.0, 0.3, 0.0006);
        check (p.mono(), "54 dB down is");
        feed (p, 0.4, 0.0, 0.0);
        check (! p.silent() && p.mono(), "and still is as it dies away");
        feed (p, 0.5, 0.3, 0.0006);
        feed (p, 0.05, 0.3, 0.2);
        check (! p.mono(), "stereo shows at once");
        feed (p, 1.0, 0.3, 0.0);
        check (! p.mono(), "a second in the centre is not mono yet");
        feed (p, 1.5, 0.3, 0.0);
        check (p.mono(), "two and a half are");
        feed (p, 0.1, 0.0, 0.0);
        check (near (p.level(), 0.3 * std::exp (-1.0), 0.005), "the level falls by 100 ms, " + num (p.level()));
        feed (p, 0.5, 0.0, 0.0);
        check (! p.silent(), "0.6 s after, still falling");
        feed (p, 0.3, 0.0, 0.0);
        check (p.silent() && ! p.mono(), "0.9 s after, silent, and silence is not mono");
        feed (p, 0.5, 0.0, 0.3);
        check (! p.silent() && ! p.mono(), "nothing but side is not mono");
        p.reset();
        check (p.silent() && p.level() == 0.0f, "a reset forgets");
        feed (p, 0.5, 2.0e-4, 0.0);
        check (p.silent(), "-74 dBFS is silence");
        feed (p, 0.5, 5.0e-4, 0.0);
        check (! p.silent() && p.mono(), "-66 is not");
        // One channel alone is a hard pan, and either counts.
        for (int ch : { 0, 1 })
        {
            px::Presence q;
            q.prepare (rate);
            const auto x = make (1000, [&] (std::size_t i, float& l, float& r) { (ch == 0 ? l : r) = i == 999 ? -0.25f : 0.0f; });
            q.process (x.l.data(), x.r.data(), 1000);
            check (q.level() == 0.25f && ! q.mono(), "one channel counts, whichever");
        }
        const float bad[] { std::numeric_limits<float>::quiet_NaN(), std::numeric_limits<float>::infinity(), 3.0e38f };
        for (float v : bad)
        {
            px::Presence q;
            q.prepare (rate);
            q.process (&v, &v, 1);
            check (px::isFinite (q.level()), "a bad sample leaves it finite");
            feed (q, 8.0, 0.3, 0.0);
            check (near (q.level(), 0.3, 0.003) && q.mono(), "and is forgotten");
        }
    }

    if (fails > 0) std::printf ("\n%d failed\n", fails);
    else std::printf ("\nall good\n");
    return fails ? 1 : 0;
}
