// The panner inside the chain: each band goes where it is sent, the auto-pan
// follows the song, the fold is what the law says, and nothing clicks.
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
using px::LfoShape;
using px::WidthMode;
struct Audio { std::vector<float> l, r; };

static px::Params base (WidthMode m = WidthMode::Classic)
{
    px::Params p;
    p.ceiling = 8.0f; p.perBand = true; p.widthMode = m;
    return p;
}

static float& panOf (px::Params& p, int band)   { return band == 0 ? p.panLow : band == 1 ? p.pan : p.panHigh; }
static float& depthOf (px::Params& p, int band) { return band == 0 ? p.depthLow : band == 1 ? p.depth : p.depthHigh; }

static Audio tone (double hz, double mid, double side, std::size_t n = N)
{
    Audio a { std::vector<float> (n), std::vector<float> (n) };
    for (std::size_t i = 0; i < n; ++i)
    {
        const double w = kTwoPi * hz * double (i) / 48000.0;
        a.l[i] = float (mid * std::sin (w) + side * std::cos (w));
        a.r[i] = float (mid * std::sin (w) - side * std::cos (w));
    }
    return a;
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

// Plays from `song` quarters at `bpm`, telling the chain the position per block.
static Audio run (Audio a, const px::Params& p, double song = 0.0, double bpm = 120.0, std::size_t block = 64, bool playing = true)
{
    px::Chain c;
    c.prepare (48000.0, 512); c.setTransport (song, bpm, playing); c.setParams (p); c.snapSmoothers();
    for (std::size_t i = 0; i < a.l.size(); i += block)
    {
        c.setTransport (song + double (i) * bpm / (60.0 * 48000.0), bpm, playing);
        c.setParams (p);
        c.process (a.l.data() + i, a.r.data() + i, std::min (block, a.l.size() - i));
    }
    return a;
}

static double level (const std::vector<float>& v, std::size_t from = N / 2)
{
    double e = 0;
    for (std::size_t i = from; i < v.size(); ++i) e += double (v[i]) * v[i];
    return std::sqrt (e / double (v.size() - from));
}

static double diff (const std::vector<float>& a, const std::vector<float>& b, std::size_t from = 0)
{
    double d = 0;
    for (std::size_t i = from; i < a.size(); ++i) d = std::max (d, std::fabs (double (a[i]) - b[i]));
    return d;
}

int main()
{
    // The matrix on its own.
    {
        double fold = 0, mono = 0;
        bool ends = true;
        for (int i = -200; i <= 200; ++i)
        {
            const float p = float (i) / 200.0f;
            const auto g = px::panGains (p);
            for (float s : { -0.9f, 0.0f, 0.4f, 2.0f })
            {
                const px::MS o = px::panned ({ 0.5f, s }, p);
                fold = std::max (fold, std::fabs (double (o.mid) - 0.5 * px::foldOf (p)));
                if (s == 0.0f)
                {
                    float l, r;
                    px::decode (o, l, r);
                    mono = std::max (mono, std::max (std::fabs (double (l) - 0.5 * g.left), std::fabs (double (r) - 0.5 * g.right)));
                }
                float l, r;
                px::decode (o, l, r);
                if (i == -200 && r != 0.0f) ends = false;
                if (i ==  200 && l != 0.0f) ends = false;
            }
        }
        check (fold < 1e-6, "the fold is the law's, whatever the side holds");
        check (mono < 1e-6, "mono material pans by the law exactly");
        check (ends, "at the ends the far channel is exactly silent, side and all");
        const px::MS c = px::panned ({ 0.3f, 0.7f }, 0.0f);
        check (c.mid == 0.3f && c.side == 0.7f, "the centre is exact");

        // Nothing is lost: a source on the far side only is still there, hard panned.
        for (float end : { -1.0f, 1.0f })
        {
            const float farL = end < 0 ? 0.0f : 1.0f, farR = end < 0 ? 1.0f : 0.0f;
            float l, r;
            px::decode (px::panned (px::encode (farL, farR), end), l, r);
            check (std::fabs (std::max (std::fabs (l), std::fabs (r)) - 0.70710678f) < 1e-6f, "the far channel folds in, at -3 dB");
        }

        // A source already on the near side stays wholly there, all the way out.
        double leak = 0;
        for (int i = -200; i <= 0; ++i)
        {
            float l, r;
            px::decode (px::panned (px::encode (1.0f, 0.0f), float (i) / 200.0f), l, r);
            leak = std::max (leak, double (std::fabs (r)));
        }
        check (leak < 1e-6, "a left-only source panned left does not leak right");
    }

    // Each band's position moves its own tone and nobody else's.
    const double hz[3] { 40.0, 720.0, 14000.0 };
    for (int band = 0; band < 3; ++band)
        for (float p : { -1.0f, -0.4f, 0.4f, 1.0f })
        {
            px::Params q = base();
            panOf (q, band) = p;
            for (int t = 0; t < 3; ++t)
            {
                const Audio in = tone (hz[t], 0.2, 0.0), out = run (in, q);
                const auto g = px::panGains (t == band ? p : 0.0f);
                const double l = level (out.l) / level (in.l), r = level (out.r) / level (in.r);
                check (std::fabs (l - g.left) < 0.01 && std::fabs (r - g.right) < 0.01,
                       "band " + std::to_string (band) + " at " + std::to_string (p) + ", tone " + std::to_string (int (hz[t])));
            }
        }

    // Bands alike do not split: one position for all is a plain pan, no all-pass.
    {
        px::Params p = base();
        p.pan = p.panLow = p.panHigh = -0.6f;
        px::Params q = base();
        q.perBand = false; q.pan = -0.6f;
        const Audio a = run (noise(), p), b = run (noise(), q);
        check (! p.bandsDiffer() && a.l == b.l && a.r == b.r, "the same position in every band does not split");
        const Audio in = tone (160.0, 0.2, 0.0), o = run (in, p);
        double d = 0;
        for (std::size_t i = 0; i < N; ++i) d = std::max (d, std::fabs (double (o.l[i]) - in.l[i] * px::panGains (-0.6f).left));
        check (d < 1e-5, "and it is the law, sample for sample");
    }

    // Any one control off its default is enough to leave the null, and to split.
    for (int band = 0; band < 3; ++band)
        for (int which = 0; which < 2; ++which)
        {
            px::Params p = base();
            (which == 0 ? panOf (p, band) : depthOf (p, band)) = 0.25f;
            check (! p.isNeutral() && p.bandsDiffer(), "pan or depth on band " + std::to_string (band) + " is not neutral");
        }
    {
        px::Params p = base();
        p.depth = p.depthLow = p.depthHigh = 0.5f;
        check (! p.isNeutral() && ! p.bandsDiffer(), "depth alike in every band is not neutral, and does not split");
        p = base();
        p.lfoShape = LfoShape::Random; p.lfoQuarters = 1.0; p.lfoHz = 9.0; p.lfoSync = false;
        const Audio src = noise(), out = run (src, p);
        check (p.isNeutral() && out.l == src.l && out.r == src.r, "the auto-pan's other settings do nothing at depth 0");
    }

    // The auto-pan is where the song says, at the depth it was given.
    for (LfoShape s : { LfoShape::Sine, LfoShape::Triangle, LfoShape::Random })
        for (float depth : { 0.3f, 1.0f })
        {
            px::Params p = base();
            p.depth = p.depthLow = p.depthHigh = depth;
            p.pan = p.panLow = p.panHigh = 0.1f;
            p.lfoShape = s; p.lfoQuarters = 2.0;
            Audio dc { std::vector<float> (N, 0.25f), std::vector<float> (N, 0.25f) };
            const Audio out = run (dc, p, 5.3);
            px::Lfo ref;
            ref.prepare (48000.0); ref.setShape (s); ref.setSynced (2.0, 120.0); ref.reset(); ref.snap();
            ref.syncTo (5.3, true);
            double d = 0;
            for (std::size_t i = 0; i < N; ++i)
            {
                const auto g = px::panGains (std::clamp (0.1f + depth * ref.next(), -1.0f, 1.0f));
                d = std::max (d, std::max (std::fabs (double (out.l[i]) - 0.25 * g.left), std::fabs (double (out.r[i]) - 0.25 * g.right)));
            }
            check (d < 1e-4, "auto-pan shape " + std::to_string (int (s)) + " depth " + std::to_string (depth) + " is where the song says");
        }

    // Depth per band: only that band moves.
    for (int band = 0; band < 3; ++band)
    {
        px::Params p = base();
        depthOf (p, band) = 1.0f;
        p.lfoQuarters = 1.0;
        for (int t = 0; t < 3; ++t)
        {
            const Audio out = run (tone (hz[t], 0.2, 0.0), p);
            double side = 0;
            for (std::size_t i = N / 2; i < N; ++i) side = std::max (side, std::fabs (0.5 * (double (out.l[i]) - out.r[i])));
            check (band == t ? side > 0.1 : side < 0.005, "depth on band " + std::to_string (band) + ", tone " + std::to_string (int (hz[t])));
        }
    }

    // Free rate, tempo and transport reach it.
    {
        px::Params p = base();
        p.depth = p.depthLow = p.depthHigh = 1.0f;
        Audio dc { std::vector<float> (N, 0.25f), std::vector<float> (N, 0.25f) };
        auto crossings = [] (const Audio& a)
        {
            int n = 0;
            for (std::size_t i = 1; i < N; ++i) n += (a.l[i] > a.r[i]) != (a.l[i - 1] > a.r[i - 1]);
            return n;
        };
        p.lfoQuarters = 0.5;
        const int at120 = crossings (run (dc, p, 0.1, 120.0)), at60 = crossings (run (dc, p, 0.1, 60.0));
        check (std::abs (at120 - 8) <= 1 && std::abs (at60 - 4) <= 1, "the tempo sets the synced speed");
        p.lfoSync = false; p.lfoHz = 10.0;
        check (std::abs (crossings (run (dc, p)) - 20) <= 1, "the free rate sets the speed when sync is off");
        p.lfoSync = true;
        check (std::abs (crossings (run (dc, p, 0.0, 120.0, 64, false)) - 8) <= 1, "stopped, it keeps moving");
        const Audio a = run (dc, p, 3.0, 133.0, 64), b = run (dc, p, 3.0, 133.0, 480);
        check (diff (a.l, b.l) < 1e-4, "the block size does not change the movement");
        const Audio c = run (noise(), p, 3.0, 133.0), e = run (noise(), p, 3.0, 133.0);
        check (c.l == e.l && c.r == e.r, "two exports are identical");
    }

    // It is held to the ends rather than wrapping or overshooting.
    {
        px::Params p = base();
        p.pan = p.panLow = p.panHigh = 1.0f;
        p.depth = p.depthLow = p.depthHigh = 1.0f;
        Audio dc { std::vector<float> (N, 0.25f), std::vector<float> (N, 0.25f) };
        const Audio out = run (dc, p);
        float most = 0, least = 1;
        for (std::size_t i = 0; i < N; ++i) { most = std::max (most, out.r[i]); least = std::min (least, std::min (out.l[i], out.r[i])); }
        check (most <= 0.25f * 1.41422f && least >= 0.0f, "past the end it stays at the end");
    }

    // Ultra, hard panned: the added side folds away with the rest.
    {
        px::Params p = base (WidthMode::Ultra);
        p.decorr = p.decorrLow = p.decorrHigh = 1.0f;
        p.pan = p.panLow = p.panHigh = -1.0f;
        const Audio out = run (noise(), p);
        check (level (out.r) == 0.0 && level (out.l) > 0.05, "Ultra hard left leaves nothing on the right");
    }

    // Trim and mix: the trim applies once, and at mix 0 the panner is not heard.
    {
        px::Params p = base();
        p.panLow = -1.0f; p.trimIn = 0.5f;
        const Audio in = tone (40.0, 0.2, 0.0), out = run (in, p);
        check (std::fabs (level (out.l) / level (in.l) - 0.5 * 1.41421) < 0.01, "the trim reaches a panned band once");
        px::Params m = base();
        m.pan = m.panLow = m.panHigh = -1.0f; m.mix = 0.0f;
        const Audio src = noise(), dry = run (src, m);
        check (diff (dry.l, src.l) < 1e-6 && diff (dry.r, src.r) < 1e-6, "at mix 0 the panner is not heard");
    }

    // Nothing clicks: positions, depth, shape, rate, sync and seeks, all thrown
    // about while a tone plays.
    for (double f : { 60.0, 160.0, 700.0, 3200.0 })
        for (bool apart : { false, true })
        {
            px::Chain c;
            px::Params p = base();
            c.prepare (48000.0, 64); c.setParams (p); c.snapSmoothers();
            const Audio in = tone (f, 0.2, 0.05, 5 * N);
            double song = 0, step = 0, tallest = 0, bpm = 120;
            float pl = 0, pr = 0;
            for (std::size_t i = 0; i < in.l.size(); ++i)
            {
                switch (i)
                {
                    case 10000:  p.pan = p.panHigh = -1.0f; p.panLow = apart ? 1.0f : -1.0f; break;
                    case 30000:  p.pan = p.panHigh = 1.0f; p.panLow = apart ? -0.3f : 1.0f; break;
                    case 50000:  p.depth = p.depthLow = 1.0f; p.depthHigh = apart ? 0.0f : 1.0f; break;
                    case 70000:  p.pan = p.panLow = p.panHigh = 0.0f; break;
                    case 90000:  song = 11.3; break;
                    case 110000: p.lfoShape = LfoShape::Random; break;
                    case 130000: p.lfoShape = LfoShape::Triangle; break;
                    case 150000: p.lfoQuarters = 0.5; break;
                    case 170000: p.lfoSync = false; p.lfoHz = 3.0; break;
                    case 190000: p.lfoSync = true; bpm = 171; break;
                    case 210000: p.depth = p.depthLow = p.depthHigh = 0.0f; break;
                    default: break;
                }
                if (i % 64 == 0) { c.setTransport (song, bpm, true); c.setParams (p); }
                float l = in.l[i], r = in.r[i];
                c.process (&l, &r, 1);
                song += bpm / (60.0 * 48000.0);
                if (i > 2000)
                {
                    step = std::max (step, double (std::max (std::fabs (l - pl), std::fabs (r - pr))));
                    tallest = std::max (tallest, double (std::max (std::fabs (l), std::fabs (r))));
                }
                pl = l; pr = r;
            }
            // The tone's own slope at that height, plus a full swing of pan over 20 ms.
            const double allowed = tallest * (kTwoPi * f / 48000.0) * 1.2 + 3.0 * tallest / 960.0;
            if (step > allowed) std::printf ("%g Hz: step %.5f, allowed %.5f\n", f, step, allowed);
            check (step <= allowed, "nothing clicks, " + std::to_string (int (f)) + " Hz" + (apart ? ", bands apart" : ""));
        }

    // Back at the defaults it nulls again, exactly.
    for (int which = 0; which < 4; ++which)
    {
        px::Params p = base();
        if (which == 0) p.pan = p.panLow = p.panHigh = -1.0f;
        if (which == 1) p.panHigh = 0.7f;
        if (which == 2) p.depth = p.depthLow = p.depthHigh = 1.0f;
        if (which == 3) p.depthLow = 0.6f;
        const Audio src = noise();
        Audio a = src;
        px::Chain c;
        c.prepare (48000.0, 64); c.setParams (p); c.snapSmoothers();
        for (std::size_t i = 0; i < N; i += 64)
        {
            if (i == 6400) c.setParams (base());
            c.process (&a.l[i], &a.r[i], std::min<std::size_t> (64, N - i));
        }
        bool exact = true;
        for (std::size_t i = 36000; i < N; ++i) exact = exact && a.l[i] == src.l[i] && a.r[i] == src.r[i];
        check (exact, "nulls again after panning, case " + std::to_string (which));
    }

    // reset() is a fresh start, auto-pan included. Through a volatile pointer, so
    // both plays run the same compiled code (fast-math may round copies apart).
    {
        px::Params p = base();
        p.depth = 1.0f; p.panLow = -0.5f; p.lfoSync = false; p.lfoShape = LfoShape::Random; p.lfoHz = 5.0;
        px::Chain c;
        c.prepare (48000.0, 64); c.setParams (p); c.snapSmoothers();
        auto playFn = +[] (px::Chain& ch, Audio a)
        {
            for (std::size_t i = 0; i < N; i += 64) ch.process (&a.l[i], &a.r[i], std::min<std::size_t> (64, N - i));
            return a;
        };
        Audio (* volatile playOnce) (px::Chain&, Audio) = playFn;
        const Audio first = playOnce (c, noise());
        c.reset();
        const Audio again = playOnce (c, noise());
        check (first.l == again.l && first.r == again.r, "reset starts again from nothing");
    }

    std::printf (fails ? "\n%d failed\n" : "\nall good\n", fails);
    return fails ? 1 : 0;
}
