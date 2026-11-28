// The three width modes have to be three different things. The first
// Phase 1 expander failed 8 of these, and no other test noticed.
#include "chain.h"
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <vector>

static int fails = 0;
static void check (bool ok, const char* what) {
    std::printf ("%s  %s\n", ok ? "pass" : "FAIL", what); if (!ok) ++fails;
}

constexpr std::size_t N = 48000 * 2, SETTLE = 48000;
struct Audio { std::vector<float> l, r; };
struct Stats { double lDb, rDb, corr, foldDb; };

// NaN and infinity from bits: fast-math may fold the literals away (D-25).
static float fromBits (std::uint32_t u) { float f; std::memcpy (&f, &u, 4); return f; }

static double db (double x) { return x > 0 ? 10.0 * std::log10 (x) : -1000.0; }

// Independent mid and side noise; sideAmt 0 is a mono source.
static Audio source (double sideAmt)
{
    Audio a { std::vector<float> (N), std::vector<float> (N) };
    unsigned rng = 9;
    auto noise = [&rng] { rng = rng * 1664525u + 1013904223u;
                          return (double (rng >> 8) / 8388608.0 - 1.0) * 0.2; };
    for (std::size_t i = 0; i < N; ++i)
    {
        const double m = noise(), s = noise() * sideAmt;
        a.l[i] = float (m + s); a.r[i] = float (m - s);
    }
    return a;
}

static Audio run (Audio a, const px::Params& p)
{
    px::Chain c; c.prepare (48000.0, 512); c.setParams (p); c.snapSmoothers();
    const std::size_t blocks[] { 64, 512, 7, 128, 1, 333 }; std::size_t pos = 0, b = 0;
    while (pos < N) { const std::size_t len = std::min (blocks[b++ % 6], N - pos);
                      c.process (a.l.data() + pos, a.r.data() + pos, len); pos += len; }
    return a;
}

static Stats stats (const Audio& a, const Audio& dry)
{
    double L = 0, R = 0, X = 0, F = 0, dL = 0, dR = 0, dF = 0;
    for (std::size_t i = SETTLE; i < N; ++i)
    {
        const double l = a.l[i], r = a.r[i], u = dry.l[i], v = dry.r[i];
        L += l * l; R += r * r; X += l * r; F += (l + r) * (l + r);
        dL += u * u; dR += v * v; dF += (u + v) * (u + v);
    }
    return { db (L / dL), db (R / dR), X / std::sqrt (L * R), db (F / dF) };
}

static double maxDiff (const Audio& a, const Audio& b)
{
    double d = 0;
    for (std::size_t i = 0; i < N; ++i)
        d = std::max (d, std::max (std::fabs (double (a.l[i]) - b.l[i]),
                                   std::fabs (double (a.r[i]) - b.r[i])));
    return d;
}

int main()
{
    const Audio mono = source (0.0), narrow = source (0.5);
    px::Params p; p.ceiling = 8.0f; p.decorr = 1.0f;

    px::Params classic = p, ultra = p, w180 = p;
    ultra.widthMode = px::WidthMode::Ultra;
    w180.widthMode  = px::WidthMode::Wide180;

    const Audio mC = run (mono, classic), mU = run (mono, ultra), mW = run (mono, w180);
    check (maxDiff (mC, mU) > 0.05, "ultra and classic differ with decorrelation up");
    check (maxDiff (mC, mono) < 1e-6, "classic ignores decorrelation");
    check (std::fabs (stats (mU, mono).corr) < 0.15, "ultra takes a mono source to zero correlation");
    check (maxDiff (mW, mono) < 1e-6, "180 leaves a mono source centred and ignores decorrelation");

    px::Params at100; at100.ceiling = 8.0f; at100.widthMode = px::WidthMode::Wide180;
    px::Params at101 = at100; at101.width = 1.01f;
    const Audio n100 = run (narrow, at100), n101 = run (narrow, at101);
    const Stats s = stats (n100, narrow), c = stats (narrow, narrow);
    std::printf ("180 at 100%%: corr %+.4f (dry %+.4f)  fold %+.4f dB  L %+.2f  R %+.2f dB\n",
                 s.corr, c.corr, s.foldDb, s.lDb, s.rDb);
    check (! at100.isNeutral(), "180 is not neutral at width 100%");
    check (maxDiff (n100, narrow) > 0.05, "180 does something at width 100%");
    check (maxDiff (n100, n101) < 0.03, "and 100% to 101% is a small step, not a jump");
    check (std::fabs (s.corr) < 0.1, "180 drives a narrow source to zero correlation");
    check (std::fabs (s.foldDb) < 0.02, "180 does not move the mono fold");
    check (std::fabs (s.lDb - s.rDb) < 0.3, "180 does not pull the image to one side");

    // Leaving a mode while playing, with a steady source: the largest
    // sample-to-sample step may not exceed what either steady state has.
    double worst = 0.0;
    for (int from = 0; from < 3; ++from) for (int to = 0; to < 3; ++to)
    {
        if (from == to) continue;
        px::Params a; a.ceiling = 8.0f; a.widthMode = px::WidthMode (from);
        a.decorr = from == 2 ? 1.0f : 0.0f;
        px::Params b = a; b.widthMode = px::WidthMode (to); b.decorr = to == 2 ? 1.0f : 0.0f;
        px::Chain ch; ch.prepare (48000.0, 64); ch.setParams (a); ch.snapSmoothers();
        float pl = 0, pr = 0;
        for (std::size_t i = 0; i < N; ++i)
        {
            if (i == SETTLE + 109) ch.setParams (b);
            const double w = 6.283185307179586 * 110.0 * double (i) / 48000.0;
            const float m = float (0.3 * std::sin (w)), sd = float (0.1 * std::cos (w));
            float l = m + sd, r = m - sd;
            ch.process (&l, &r, 1);
            if (i > SETTLE) worst = std::max (worst, double (std::max (std::fabs (l - pl), std::fabs (r - pr))));
            pl = l; pr = r;
        }
    }
    std::printf ("largest step across a mode change: %.4f\n", worst);
    check (worst < 0.02, "changing mode while audio plays does not click");

    // One bad sample must not poison a mode: everything here with memory has
    // to come back by itself.
    for (float bad : { fromBits (0x7fc00000u), fromBits (0x7f800000u), 1.0e30f })
        for (int m = 0; m < 3; ++m)
        {
            px::Params q; q.widthMode = px::WidthMode (m); q.decorr = 1.0f; q.width = 1.2f;
            Audio hit = narrow; hit.l[100] = bad;
            const Audio out = run (hit, q), clean = run (narrow, q);
            double d = 0;
            for (std::size_t i = N - 4800; i < N; ++i)
            {
                const double e = std::fabs (double (out.l[i]) - clean.l[i]);
                if (! px::isFinite (out.l[i]) || e > d) d = px::isFinite (out.l[i]) ? e : 1.0;
            }
            std::printf ("bad sample %g, mode %d: residual %.4f\n", double (bad), m, d);
            check (d < 0.01, "the mode recovers from a bad sample");
        }

    std::printf (fails ? "\n%d failed\n" : "\nall good\n", fails);
    return fails ? 1 : 0;
}
