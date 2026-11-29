// Solo: one band and nothing else, dry and wet alike, no click on the way in or
// out, and no trace left when it is off.
#include "chain.h"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <string>
#include <vector>

static int fails = 0;
static void check (bool ok, const std::string& what)
{
    std::printf ("%s  %s\n", ok ? "pass" : "FAIL", what.c_str());
    if (! ok) ++fails;
}

using px::Solo;
using px::WidthMode;
constexpr double kTwoPi = 6.283185307179586;
constexpr std::size_t N = 48000, B = 64;
struct Audio { std::vector<float> l, r; };

static Audio tone (double hz, double mid, double side, double rate = 48000.0)
{
    Audio a { std::vector<float> (N), std::vector<float> (N) };
    for (std::size_t i = 0; i < N; ++i)
    {
        const double w = kTwoPi * hz * double (i) / rate;
        a.l[i] = float (mid * std::sin (w) + side * std::cos (w));
        a.r[i] = float (mid * std::sin (w) - side * std::cos (w));
    }
    return a;
}

static Audio noise()
{
    Audio a { std::vector<float> (N), std::vector<float> (N) };
    unsigned rng = 3;
    auto next = [&rng] { rng = rng * 1664525u + 1013904223u; return float ((double (rng >> 8) / 8388608.0 - 1.0) * 0.2); };
    for (std::size_t i = 0; i < N; ++i) { a.l[i] = next(); a.r[i] = next(); }
    return a;
}

static px::Params base (WidthMode m = WidthMode::Classic)
{
    px::Params p;
    p.ceiling = 8.0f; p.widthMode = m; p.perBand = true;
    return p;
}

// Bands apart, every control off its default.
static px::Params busy()
{
    auto p = base (WidthMode::Ultra);
    p.width = 1.3f; p.widthLow = 0.4f; p.widthHigh = 1.7f;
    p.decorr = 0.6f; p.decorrLow = 0.2f; p.decorrHigh = 0.9f;
    p.pan = 0.2f; p.panLow = -0.3f; p.panHigh = 0.5f;
    return p;
}

// before() is called ahead of each block, with its first sample.
template <typename F>
static Audio play (px::Chain& c, Audio a, F before)
{
    for (std::size_t i = 0; i < N; i += B)
    {
        before (i);
        c.process (a.l.data() + i, a.r.data() + i, std::min (B, N - i));
    }
    return a;
}

static Audio render (const px::Params& p, const Audio& in, double rate = 48000.0)
{
    px::Chain c;
    c.prepare (rate, int (B));
    c.setParams (p);
    c.snapSmoothers();
    return play (c, in, [] (std::size_t) {});
}

static double level (const std::vector<float>& v, std::size_t from = N / 2)
{
    double e = 0;
    for (std::size_t i = from; i < v.size(); ++i) e += double (v[i]) * v[i];
    return std::sqrt (e / double (v.size() - from));
}

static double largest (const Audio& a, const Audio& b, std::size_t from = 0)
{
    double d = 0;
    for (std::size_t i = from; i < N; ++i)
        d = std::max ({ d, std::fabs (double (a.l[i]) - b.l[i]), std::fabs (double (a.r[i]) - b.r[i]) });
    return d;
}

int main()
{
    const Solo solos[3] { Solo::Low, Solo::Mid, Solo::High };
    const double hz[3] { 40.0, 720.0, 14000.0 };

    // One band heard, at its level, and the other two gone. Both with the bands
    // alike (which is not normally split) and apart.
    for (double rate : { 44100.0, 48000.0, 96000.0, 192000.0 })
        for (int s = 0; s < 3; ++s)
            for (int t = 0; t < 3; ++t)
            {
                auto p = base();
                p.solo = solos[s];
                const auto in = tone (hz[t], 0.2, 0.1, rate);
                const auto out = render (p, in, rate);
                const double db = 20.0 * std::log10 (level (out.l) / level (in.l) + 1e-12);
                const std::string what = "solo " + std::to_string (s) + " on " + std::to_string (int (hz[t])) + " Hz at "
                                       + std::to_string (int (rate)) + ", " + std::to_string (db) + " dB";
                check (s == t ? std::fabs (db) < 0.2 : db < -30.0, what);
            }

    // The three solos are what the whole was made of. The guard is off and the
    // ceiling out of reach, so they add up. 180's gain
    // is measured on the whole signal, soloed or not, so it adds up too.
    const auto in = noise();
    for (auto mode : { WidthMode::Classic, WidthMode::Wide180, WidthMode::Ultra })
        for (float mix : { 1.0f, 0.4f, 0.0f })
        {
            auto p = busy();
            p.widthMode = mode; p.mix = mix; p.trimIn = 0.8f; p.trimOut = 1.2f;
            const auto whole = render (p, in);
            Audio sum { std::vector<float> (N), std::vector<float> (N) };
            for (auto s : solos)
            {
                p.solo = s;
                const auto one = render (p, in);
                for (std::size_t i = 0; i < N; ++i) { sum.l[i] += one.l[i]; sum.r[i] += one.r[i]; }
            }
            const double d = largest (whole, sum);
            check (d < 2e-6, "the solos add up to the whole, mode " + std::to_string (int (mode)) + " mix " + std::to_string (mix)
                   + ", off by " + std::to_string (d));
        }

    // Dry/Wet at 0 under solo is that band untouched, not the whole dry signal.
    {
        auto p = busy();
        p.mix = 0.0f; p.solo = Solo::Low;
        check (level (render (p, tone (14000.0, 0.2, 0.1)).l) < 0.001, "no dry leaks past the solo");
    }

    // On mono material the fold of a solo is the fold of its band: nothing new.
    {
        auto p = base (WidthMode::Ultra);
        p.decorr = p.decorrLow = p.decorrHigh = 1.0f; p.width = p.widthLow = p.widthHigh = 1.5f;
        for (int s = 0; s < 3; ++s)
        {
            const auto mono = tone (hz[s], 0.2, 0.0);
            p.solo = solos[s];
            const auto out = render (p, mono);
            std::vector<float> fold (N);
            for (std::size_t i = 0; i < N; ++i) fold[i] = 0.5f * (out.l[i] + out.r[i]);
            check (std::fabs (20.0 * std::log10 (level (fold) / level (mono.l))) < 0.2, "Ultra's mono fold keeps its level under solo " + std::to_string (s));
        }
    }

    // Off is off: exactly the chain without it, and the null to the bit.
    {
        px::Params p;
        p.perBand = true;
        check (p.isNeutral() && largest (render (p, in), in) == 0.0, "off, the defaults null to the bit");
        p.solo = Solo::Mid;
        check (! p.isNeutral() && p.splits() && ! p.bandsDiffer(), "a solo is not neutral, and splits bands set alike");
        p.perBand = false;
        check (p.splits() && largest (render (p, in), in) > 0.01, "also with the bands not separate");
    }

    // A project saved with solo on starts soloed, however it starts: the first
    // 70 ms of an export must not be the whole signal. Reset is a start as well.
    for (bool again : { false, true })
        for (bool apart : { false, true })
        {
            auto p = base();
            if (apart) p.widthHigh = 1.5f;
            p.solo = Solo::Low;
            px::Chain c;
            c.prepare (48000.0, int (B));
            c.setParams (p);
            c.snapSmoothers();
            if (again) { (void) play (c, in, [] (std::size_t) {}); c.reset(); }
            const auto out = play (c, tone (14000.0, 0.2, 0.1), [] (std::size_t) {});
            double peak = 0;
            for (std::size_t i = 0; i < 4800; ++i) peak = std::max ({ peak, std::fabs (double (out.l[i])), std::fabs (double (out.r[i])) });
            check (peak < 0.005, std::string ("soloed from the first sample, ") + (apart ? "apart" : "alike") + (again ? ", after a reset, " : ", ") + std::to_string (peak));
        }

    // On, round the bands, and off again. No step larger than the tone's own
    // slope allows, and the null back to the bit at the end.
    for (bool apart : { false, true })
        for (double f : { 40.0, 720.0, 5000.0 })
        {
            const auto t = tone (f, 0.2, 0.0);
            px::Chain c;
            c.prepare (48000.0, int (B));
            auto p = apart ? busy() : base();
            if (apart) { p.widthMode = WidthMode::Classic; p.pan = p.panLow = p.panHigh = 0.0f; }
            c.setParams (p);
            c.snapSmoothers();
            const auto out = play (c, t, [&] (std::size_t i)
            {
                const Solo plan[6] { Solo::Off, Solo::Low, Solo::High, Solo::Mid, Solo::Off, Solo::Off };
                p.solo = plan[std::min<std::size_t> (5, i * 6 / N)];
                c.setParams (p);
            });
            // Second difference: a steady tone's is bounded by w squared.
            const double w = kTwoPi * f / 48000.0;
            double worst = 0;
            for (std::size_t i = 2000; i < N; ++i)      // past the tone's own start
                worst = std::max (worst, std::fabs (double (out.l[i]) - 2.0 * out.l[i - 1] + out.l[i - 2]));
            check (worst < 0.2 * w * w * 1.02 + 0.0003, "no click at " + std::to_string (int (f)) + " Hz, " + (apart ? "apart" : "alike")
                   + ", " + std::to_string (worst));
            if (! apart)
            {
                double tail = 0;
                for (std::size_t i = N - 2000; i < N; ++i) tail = std::max (tail, std::fabs (double (out.l[i]) - t.l[i]));
                check (tail == 0.0, "and the null is back to the bit after it");
            }
        }

    // Automated every block, it stays bounded and finite.
    {
        px::Chain c;
        c.prepare (48000.0, int (B));
        auto p = busy();
        p.ceiling = 0.9661f;
        int k = 0;
        const auto out = play (c, in, [&] (std::size_t) { p.solo = Solo (++k % 4); c.setParams (p); });
        double peak = 0;
        bool finite = true;
        for (auto* v : { &out.l, &out.r }) for (float x : *v) { finite = finite && px::isFinite (x); peak = std::max (peak, std::fabs (double (x))); }
        check (finite && peak <= 0.96611, "switched every block it stays finite and under the ceiling");
    }

    if (fails > 0) std::printf ("\n%d failed\n", fails);
    else std::printf ("\nall good\n");
    return fails ? 1 : 0;
}
