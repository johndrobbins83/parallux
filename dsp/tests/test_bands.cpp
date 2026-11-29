// The splitter inside the chain: Phase 1 untouched while the bands agree, each
// band obeying its own settings when they do not, and no click between the two.
#include "chain.h"
#include <algorithm>
#include <cmath>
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
constexpr std::size_t N = 48000;
using px::WidthMode;
struct Audio { std::vector<float> l, r; };

static px::Params base (WidthMode m)
{
    px::Params p;
    p.ceiling = 8.0f; p.widthMode = m; p.perBand = true;
    return p;
}

static Audio noise()
{
    Audio a { std::vector<float> (N), std::vector<float> (N) };
    unsigned rng = 3;
    auto next = [&rng] { rng = rng * 1664525u + 1013904223u; return (double (rng >> 8) / 8388608.0 - 1.0) * 0.2; };
    for (std::size_t i = 0; i < N; ++i)
    {
        const double m = next(), s = 0.5 * next();
        a.l[i] = float (m + s); a.r[i] = float (m - s);
    }
    return a;
}

// A tone with the given mid and side levels.
static Audio tone (double hz, double mid, double side)
{
    Audio a { std::vector<float> (N), std::vector<float> (N) };
    for (std::size_t i = 0; i < N; ++i)
    {
        const double w = kTwoPi * hz * double (i) / 48000.0;
        a.l[i] = float (mid * std::sin (w) + side * std::cos (w));
        a.r[i] = float (mid * std::sin (w) - side * std::cos (w));
    }
    return a;
}

// The same uneven blocks every time, so that two plays can be compared bit for
// bit: fast-math may round differently when the blocks differ.
static Audio play (px::Chain& c, Audio a)
{
    const std::size_t blocks[] { 64, 512, 7, 128, 1, 333 };
    std::size_t pos = 0, b = 0;
    while (pos < N)
    {
        const std::size_t len = std::min (blocks[b++ % 6], N - pos);
        c.process (a.l.data() + pos, a.r.data() + pos, len);
        pos += len;
    }
    return a;
}

static Audio run (const Audio& a, const px::Params& p)
{
    px::Chain c; c.prepare (48000.0, 512); c.setParams (p); c.snapSmoothers();
    return play (c, a);
}

// Level of the mid or the side over the settled second half, in dB.
static double level (const Audio& a, bool side)
{
    double e = 0;
    for (std::size_t i = N / 2; i < N; ++i)
    {
        const double v = 0.5 * (a.l[i] + (side ? -a.r[i] : a.r[i]));
        e += v * v;
    }
    return e > 0 ? 10.0 * std::log10 (e / double (N / 2)) : -1000.0;
}

int main()
{
    const Audio src = noise();

    // Bands that agree are Phase 1, bit for bit, whatever the crossovers say.
    for (int m = 0; m < 3; ++m)
        for (float width : { 0.0f, 1.0f, 1.8f })
        {
            px::Params on = base (WidthMode (m)), off = on;
            on.width = on.widthLow = on.widthHigh = width;
            on.decorr = on.decorrLow = on.decorrHigh = 1.0f;
            on.lowMidHz = 300.0f; on.midHighHz = 5000.0f;
            off.perBand = false; off.width = width; off.decorr = 1.0f;
            const Audio a = run (src, on), b = run (src, off);
            check (a.l == b.l && a.r == b.r, "agreeing bands are bit-identical to one band, mode " + std::to_string (m));
        }
    {
        px::Params p = base (WidthMode::Classic);
        p.decorrLow = 1.0f;
        check (! p.bandsDiffer(), "a decorrelation difference outside Ultra does not split");
        const px::Params d = base (WidthMode::Classic);
        const Audio out = run (src, d);
        check (d.isNeutral() && out.l == src.l && out.r == src.r, "the defaults null with per-band settings on");
    }

    // Each band's width moves its own tone's side and nobody else's, and no mid.
    const double hz[3] { 40.0, 720.0, 14000.0 };
    for (int band = 0; band < 3; ++band)
        for (float w : { 0.0f, 0.5f, 2.0f })
        {
            px::Params p = base (WidthMode::Classic);
            (band == 0 ? p.widthLow : band == 1 ? p.width : p.widthHigh) = w;
            for (int t = 0; t < 3; ++t)
            {
                const Audio in = tone (hz[t], 0.2, 0.1), out = run (in, p);
                const double side = level (out, true) - level (in, true), mid = level (out, false) - level (in, false);
                const std::string at = "band " + std::to_string (band) + " width " + std::to_string (w)
                                     + ", tone " + std::to_string (int (hz[t])) + " Hz";
                if (t == band)
                    check (w == 0.0f ? side < -40.0 : std::fabs (side - 20.0 * std::log10 (w)) < 0.1, at + ": moves its side");
                else
                    check (std::fabs (side) < 0.1, at + ": leaves other bands alone");
                check (std::fabs (mid) < 0.01, at + ": leaves the mid alone");
            }
        }

    // Each band's decorrelation adds side to its own tone only.
    for (int band = 0; band < 3; ++band)
    {
        px::Params p = base (WidthMode::Ultra);
        (band == 0 ? p.decorrLow : band == 1 ? p.decorr : p.decorrHigh) = 1.0f;
        for (int t = 0; t < 3; ++t)
        {
            const Audio out = run (tone (hz[t], 0.2, 0.0), p);
            const double rel = level (out, true) - level (out, false);
            const std::string at = "band " + std::to_string (band) + " decorr, tone " + std::to_string (int (hz[t])) + " Hz";
            check (t == band ? std::fabs (rel) < 0.2 : rel < -40.0, at);
        }
    }

    // 180 lifts by the same gain whether or not a band has been moved.
    {
        px::Params one = base (WidthMode::Wide180), moved = one;
        moved.widthHigh = 1.0001f;
        const Audio a = run (tone (720.0, 0.2, 0.1), one), b = run (tone (720.0, 0.2, 0.1), moved);
        check (moved.bandsDiffer() && std::fabs (level (a, true) - level (b, true)) < 0.05,
               "180 keeps its character when a band is moved");
    }

    // The input trim reaches the split path, and only once.
    {
        px::Params p = base (WidthMode::Classic);
        p.widthLow = 0.5f; p.trimIn = 0.5f;
        const Audio in = tone (720.0, 0.2, 0.1), out = run (in, p);
        check (std::fabs (level (out, false) - level (in, false) + 6.02) < 0.05
               && std::fabs (level (out, true) - level (in, true) + 6.02) < 0.05, "the input trim applies once");
    }

    // At mix 0 the output is the input in level, at every frequency; at mix 50
    // too, because the dry is all-passed with the wet.
    for (float mix : { 0.0f, 0.5f })
        for (double f : { 80.0, 160.0, 320.0, 1600.0, 3200.0, 6400.0 })
        {
            px::Params p = base (WidthMode::Classic);
            p.widthLow = 1.0001f; p.mix = mix;
            const Audio in = tone (f, 0.2, 0.0), out = run (in, p);
            check (std::fabs (level (out, false) - level (in, false)) < 0.02,
                   "mix " + std::to_string (mix) + " does not comb at " + std::to_string (int (f)) + " Hz");
        }

    // In and out of the split path while a tone plays, including at the
    // crossovers, where the two paths are in opposite phase.
    for (int m = 0; m < 3; ++m)
        for (double f : { 60.0, 160.0, 700.0, 3200.0 })
            for (int gap : { 24000, 300, 3000 })
            {
                px::Params same = base (WidthMode (m));
                same.mix = 0.7f;
                if (m == 2) same.decorr = same.decorrLow = same.decorrHigh = 0.5f;
                px::Params diff = same;
                diff.widthLow = 0.2f; diff.widthHigh = 1.7f; diff.decorrHigh = 1.0f;

                px::Chain c; c.prepare (48000.0, 64); c.setParams (same); c.snapSmoothers();
                const Audio in = tone (f, 0.2, 0.1);
                double step = 0, tallest = 0;
                float pl = 0, pr = 0;
                bool on = false;
                for (std::size_t i = 0; i < N; ++i)
                {
                    if (i > 6000 && (i - 6000) % std::size_t (gap) == 0) { on = ! on; c.setParams (on ? diff : same); }
                    float l = in.l[i], r = in.r[i];
                    c.process (&l, &r, 1);
                    if (i > 2000)
                    {
                        step = std::max (step, double (std::max (std::fabs (l - pl), std::fabs (r - pr))));
                        tallest = std::max (tallest, double (std::max (std::fabs (l), std::fabs (r))));
                    }
                    pl = l; pr = r;
                }
                // The steepest a tone of that height can be, plus the fade's own slope.
                const double allowed = tallest * (kTwoPi * f / 48000.0) * 1.2 + 2.0 * tallest / 960.0;
                if (step > allowed) std::printf ("mode %d, %g Hz, every %d: step %.5f, allowed %.5f\n", m, f, gap, step, allowed);
                check (step <= allowed, "no click, mode " + std::to_string (m) + ", " + std::to_string (int (f)) + " Hz, every " + std::to_string (gap));
            }

    // Decorrelation stays out of Classic and 180 when their bands are split too.
    for (WidthMode m : { WidthMode::Classic, WidthMode::Wide180 })
    {
        px::Params p = base (m);
        p.widthLow = 0.5f; p.decorrLow = p.decorr = p.decorrHigh = 1.0f;
        const Audio out = run (tone (720.0, 0.2, 0.0), p);
        check (level (out, true) - level (out, false) < -80.0, "no decorrelation in split bands outside Ultra");
    }

    // On the way in, the split path is settled before it is heard: every sample
    // lies between the unsplit output and the settled split one.
    for (double f : { 50.0, 100.0, 160.0 })
    {
        px::Params p = base (WidthMode::Classic), q = p;
        q.widthLow = 1.000005f;             // enough to split, too little to hear
        const Audio in = tone (f, 0.3, 0.1), wet = run (in, q);
        px::Chain c; c.prepare (48000.0, 64); c.setParams (p); c.snapSmoothers();
        double outside = 0;
        for (std::size_t i = 0; i < 30000; ++i)
        {
            if (i == 20000) c.setParams (q);
            float l = in.l[i], r = in.r[i];
            c.process (&l, &r, 1);
            if (i < 20000) continue;
            const float lo = std::min (in.l[i], wet.l[i]), hi = std::max (in.l[i], wet.l[i]);
            outside = std::max (outside, double (std::max (lo - l, l - hi)));
        }
        std::printf ("%g Hz: furthest outside the two paths %.5f\n", f, outside);
        check (outside < 0.003, "the filters are settled before they are heard");
    }

    // And on the way out: nothing else is ramping here, so only the fade itself
    // can keep the bypass from cutting in.
    {
        px::Params p = base (WidthMode::Classic), q = p;
        q.widthLow = 1.000005f;
        px::Chain c; c.prepare (48000.0, 64); c.setParams (q); c.snapSmoothers();
        const Audio in = tone (160.0, 0.3, 0.1);
        double step = 0;
        float pl = 0;
        for (std::size_t i = 0; i < N; ++i)
        {
            if (i == 24100) c.setParams (p);
            float l = in.l[i], r = in.r[i];
            c.process (&l, &r, 1);
            if (i > 12000) step = std::max (step, std::fabs (double (l) - pl));
            pl = l;
        }
        check (step < 0.02, "the bypass waits for the fade out");
    }

    // Back at the defaults it is a bit-exact null again, and stays one.
    {
        px::Params p = base (WidthMode::Ultra);
        p.widthLow = 0.0f; p.decorrHigh = 1.0f;
        px::Chain c; c.prepare (48000.0, 64); c.setParams (p); c.snapSmoothers();
        Audio a = src;
        for (std::size_t i = 0; i < N; i += 64)
        {
            if (i >= 12800) c.setParams (base (WidthMode::Classic));
            c.process (&a.l[i], &a.r[i], std::min<std::size_t> (64, N - i));
        }
        bool exact = true;
        for (std::size_t i = 36000; i < N; ++i) exact = exact && a.l[i] == src.l[i] && a.r[i] == src.r[i];
        check (exact, "after the bands agree again at the defaults, it nulls again");
    }

    // Nothing left in the filters comes out later.
    {
        px::Params p = base (WidthMode::Classic), q = p;
        p.widthLow = 0.0f;
        q.width = q.widthLow = q.widthHigh = 1.5f;
        px::Chain c; c.prepare (48000.0, 64); c.setParams (p); c.snapSmoothers();
        double worst = 0;
        for (std::size_t i = 0; i < N; ++i)
        {
            if (i == 12000) c.setParams (q);
            if (i == 30000) c.setParams (p);
            float l = i < 12100 ? 0.5f : 0.0f, r = -l;
            c.process (&l, &r, 1);
            if (i >= 30000) worst = std::max (worst, double (std::max (std::fabs (l), std::fabs (r))));
        }
        check (worst < 1e-5, "no old audio comes out of the filters");
    }

    // prepare() and reset() after use are a fresh start.
    {
        px::Params p = base (WidthMode::Classic);
        p.widthLow = 0.0f;
        px::Chain used; used.prepare (48000.0, 64); used.setParams (p); used.snapSmoothers();
        // Through a volatile pointer, so both plays run the same compiled code.
        // Inlined copies of it may round differently under fast-math.
        Audio (* volatile playOnce) (px::Chain&, Audio) = play;
        const Audio clean = playOnce (used, src);
        used.reset();
        const Audio a = playOnce (used, src);
        double worst = 0;
        std::size_t count = 0, first = N;
        for (std::size_t i = 0; i < N; ++i)
            if (a.l[i] != clean.l[i] || a.r[i] != clean.r[i])
            {
                if (count++ == 0) first = i;
                worst = std::max (worst, std::fabs (double (a.l[i]) - clean.l[i]));
            }
        check (count == 0, "reset starts again from nothing (" + std::to_string (count) + " differ, first "
                           + std::to_string (first) + ", largest " + std::to_string (worst * 1e6) + "e-6)");
    }

    std::printf (fails ? "\n%d failed\n" : "\nall good\n", fails);
    return fails ? 1 : 0;
}
