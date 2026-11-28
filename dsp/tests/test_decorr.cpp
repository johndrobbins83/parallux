// The decorrelator and expander, measured the way the playbook gates them:
// correlation on a mono input, and what the mono fold costs.
#include "chain.h"
#include <cmath>
#include <cstdio>
#include <vector>

static int fails = 0;
static void check (bool ok, const char* what) {
    std::printf ("%s  %s\n", ok ? "pass" : "FAIL", what); if (!ok) ++fails;
}
static double db (double x) { return x > 0 ? 20.0 * std::log10 (x) : -1000.0; }

struct Result { double corr, foldDb, rippleProxy; };

static Result run (px::Params p, bool monoSource = true)
{
    constexpr std::size_t n = 48000 * 2;
    std::vector<float> L (n), R (n);
    unsigned rng = 5;
    for (std::size_t i = 0; i < n; ++i)
    {
        const double t = double (i) / 48000.0;
        rng = rng * 1664525u + 1013904223u;
        const double noise = (double (rng >> 8) / 8388608.0 - 1.0) * 0.25;
        const double sweep = std::sin (6.283185307 * (40.0 * std::pow (300.0, t / 2.0)) * t);
        L[i] = float (0.3 * sweep + noise);
        R[i] = monoSource ? L[i] : float (0.3 * sweep - noise);
    }
    std::vector<float> dryM (n);
    for (std::size_t i = 0; i < n; ++i) dryM[i] = 0.5f * (L[i] + R[i]);

    px::Chain c; c.prepare (48000.0, 512); c.setParams (p); c.snapSmoothers();
    std::size_t pos = 0; const std::size_t blocks[] { 64, 512, 7, 128, 1, 333 }; int b = 0;
    while (pos < n) { const std::size_t len = std::min (blocks[b++ % 6], n - pos);
                      c.process (L.data() + pos, R.data() + pos, len); pos += len; }

    // skip the first 0.25 s: smoothers and filters settling
    const std::size_t s0 = 12000;
    double sl = 0, sr = 0, slr = 0, fold = 0, dry = 0;
    for (std::size_t i = s0; i < n; ++i)
    {
        const double l = L[i], r = R[i];
        sl += l * l; sr += r * r; slr += l * r;
        const double m = 0.5 * (l + r);
        fold += m * m; dry += double (dryM[i]) * dryM[i];
    }
    const double d = std::sqrt (sl * sr);
    return { d > 0 ? slr / d : 1.0,
             db (std::sqrt (fold / (n - s0))) - db (std::sqrt (dry / (n - s0))), 0.0 };
}

int main()
{
    px::Params base;   // defaults: bass mono and guard off, so this measures the DSP

    auto r0 = run (base);
    std::printf ("defaults      corr %+.4f  fold %+.3f dB\n", r0.corr, r0.foldDb);
    check (r0.corr > 0.999, "a mono source stays mono at the defaults");

    // Ceiling well out of the way, so this measures the decorrelator and not
    // the limiter. The limiter gets its own case at the end.
    px::Params ultra = base; ultra.ceiling = 8.0f;
    ultra.widthMode = px::WidthMode::Ultra; ultra.decorr = 1.0f; ultra.width = 1.0f;
    auto r1 = run (ultra);
    std::printf ("ultra 100%%    corr %+.4f  fold %+.3f dB\n", r1.corr, r1.foldDb);
    check (std::fabs (r1.corr) < 0.15, "ultra at 100% lands near zero correlation, as the heaven reference does");
    check (std::fabs (r1.foldDb) < 0.02, "and the mono fold is untouched: the fold is the mid, by construction");

    px::Params ultraHot = ultra; ultraHot.width = 1.8f;
    auto r1b = run (ultraHot);
    std::printf ("ultra 180%%    corr %+.4f  fold %+.3f dB\n", r1b.corr, r1b.foldDb);
    check (r1b.corr < -0.2, "past 100% the side dominates and correlation goes negative");
    check (std::fabs (r1b.foldDb) < 0.02, "the fold still does not move");

    px::Params wide = base; wide.ceiling = 8.0f; wide.width = 2.0f;
    auto r2 = run (wide, false);
    std::printf ("width 200%%    corr %+.4f  fold %+.3f dB\n", r2.corr, r2.foldDb);
    check (std::fabs (r2.foldDb) < 0.05, "width alone never costs the fold");

    px::Params haas = ultra; haas.haasMs = 18.0f;
    auto r3 = run (haas);
    std::printf ("ultra + haas  corr %+.4f  fold %+.3f dB\n", r3.corr, r3.foldDb);
    check (std::fabs (r3.foldDb) < 0.05, "haas on the side only still spares the fold");

    px::Params narrow = base; narrow.ceiling = 8.0f; narrow.width = 0.0f;
    auto r4 = run (narrow, false);
    std::printf ("width 0%%      corr %+.4f  fold %+.3f dB\n", r4.corr, r4.foldDb);
    check (r4.corr > 0.999, "width 0 folds to mono");

    // And the honest counter-case: when the limiter is actually working, the
    // fold does move a little, because limiting is not phase-linear. It has to
    // stay small, and it has to be the limiter's doing and nothing else.
    px::Params clipped = ultra; clipped.width = 1.8f; clipped.ceiling = 0.9661f;
    auto r5 = run (clipped);
    std::printf ("limiter in    corr %+.4f  fold %+.3f dB\n", r5.corr, r5.foldDb);
    check (std::fabs (r5.foldDb) < 0.5, "with the limiter working the fold moves, but stays under 0.5 dB");

    std::printf (fails ? "\n%d failed\n" : "\nall good\n", fails);
    return fails ? 1 : 0;
}
