// The Haas delay can be moved while audio plays: no click on the way, the exact
// new delay once it gets there, and no old audio left over from a bypass.
#include "chain.h"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <vector>

static int fails = 0;
static void check (bool ok, const char* what) {
    std::printf ("%s  %s\n", ok ? "pass" : "FAIL", what); if (!ok) ++fails;
}

constexpr std::size_t N = 48000, MOVE = 24109;
struct Out { std::vector<float> l, r; };

static float tone (std::size_t i) { return float (0.3 * std::sin (6.283185307179586 * 110.0 * double (i) / 48000.0)); }

static px::Params ultra (float ms)
{
    px::Params p; p.ceiling = 8.0f; p.widthMode = px::WidthMode::Ultra; p.decorr = 1.0f; p.haasMs = ms;
    return p;
}

// Haas is `from` until MOVE, then glides to `to` over `ramp` samples (0 = jump).
static Out run (float from, float to, std::size_t ramp)
{
    Out o { std::vector<float> (N), std::vector<float> (N) };
    px::Chain c; c.prepare (48000.0, 64); c.setParams (ultra (from)); c.snapSmoothers();
    for (std::size_t i = 0; i < N; ++i)
    {
        if (i >= MOVE && (ramp == 0 ? i == MOVE : (i - MOVE) % 64 == 0))
        {
            const float t = ramp == 0 ? 1.0f : std::min (1.0f, float (i - MOVE) / float (ramp));
            c.setParams (ultra (from + (to - from) * t));
        }
        o.l[i] = o.r[i] = tone (i);
        c.process (&o.l[i], &o.r[i], 1);
    }
    return o;
}

static double largestStep (const Out& o, std::size_t from)
{
    double w = 0;
    for (std::size_t i = from; i < N; ++i)
        w = std::max (w, double (std::max (std::fabs (o.l[i] - o.l[i - 1]), std::fabs (o.r[i] - o.r[i - 1]))));
    return w;
}

int main()
{
    struct Move { float from, to; std::size_t ramp; };
    for (const Move m : { Move { 0, 18, 0 }, { 18, 0, 0 }, { 5, 25, 0 }, { 25, 0.5f, 0 },
                          { 0, 25, 12000 }, { 25, 0, 12000 }, { 3, 12, 480 } })
    {
        const Out moved = run (m.from, m.to, m.ramp);
        const double step = largestStep (moved, MOVE - 2000);
        std::printf ("%4.1f -> %4.1f ms over %5d: largest step %.4f\n", m.from, m.to, int (m.ramp), step);
        check (step < 0.02, "moving Haas does not click");

        const Out fixed = run (m.to, m.to, 0);
        double d = 0;
        for (std::size_t i = N - 4800; i < N; ++i) d = std::max (d, double (std::fabs (moved.l[i] - fixed.l[i])));
        check (d < 1e-5, "and it lands exactly on the new delay");
    }

    // Loud audio, then Haas off and back to bypass, then silence, then on again.
    // Nothing that played before the bypass may come out.
    {
        px::Chain c; c.prepare (48000.0, 64); c.setParams (ultra (18)); c.snapSmoothers();
        double worst = 0;
        for (std::size_t i = 0; i < N; ++i)
        {
            if (i == 12000) c.setParams (px::Params {});
            if (i == 36000) c.setParams (ultra (18));
            float l = i < 24000 ? tone (i) : 0.0f, r = l;
            c.process (&l, &r, 1);
            if (i >= 36000) worst = std::max (worst, double (std::max (std::fabs (l), std::fabs (r))));
        }
        std::printf ("left over after bypass and silence: %.6f\n", worst);
        check (worst < 1e-4, "no old audio comes out after a bypass");
    }

    std::printf (fails ? "\n%d failed\n" : "\nall good\n", fails);
    return fails ? 1 : 0;
}
