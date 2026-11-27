// The null test. Input in, nothing done, the same samples out.
//
// This is the most useful test in the project (Build playbook, Stage B step 6):
// it fails the moment the chain does something at its defaults, which is the
// whole class of bug where a plugin quietly "enhances" before anyone asks.
// Threshold -100 dBFS, and session rule 5 forbids loosening it.
#include "chain.h"

#include <cmath>
#include <cstdio>
#include <vector>

namespace {

constexpr double kThresholdDb = -100.0;

double toDb (double linear)
{
    return linear > 0.0 ? 20.0 * std::log10 (linear) : -1000.0;
}

int failures = 0;

void check (bool ok, const char* what)
{
    std::printf ("%s  %s\n", ok ? "pass" : "FAIL", what);
    if (! ok) ++failures;
}

} // namespace

int main()
{
    constexpr std::size_t n = 48000;

    std::vector<float> dryL (n), dryR (n), wetL (n), wetR (n);

    // Something with content across the spectrum: a sweep plus a little noise,
    // rather than a single tone that could hide a band-limited mistake.
    unsigned rng = 22222u;
    for (std::size_t i = 0; i < n; ++i)
    {
        const double t = double (i) / 48000.0;
        const double sweep = std::sin (6.283185307179586 * (20.0 * std::pow (1000.0, t)) * t);
        rng = rng * 1664525u + 1013904223u;
        const double noise = (double (rng >> 8) / 8388608.0 - 1.0) * 0.05;
        dryL[i] = float (0.4 * sweep + noise);
        dryR[i] = float (0.4 * sweep - noise);
    }

    wetL = dryL;
    wetR = dryR;

    px::Chain chain;
    chain.prepare (48000.0, 512);
    chain.setParams (px::Params {});

    // Deliberately uneven blocks: nothing may assume a fixed block size.
    const std::size_t blocks[] = { 64, 512, 7, 128, 1, 333 };
    std::size_t pos = 0, b = 0;
    while (pos < n)
    {
        const std::size_t len = std::min (blocks[b++ % 6], n - pos);
        chain.process (wetL.data() + pos, wetR.data() + pos, len);
        pos += len;
    }

    double peak = 0.0;
    bool bitExact = true;
    for (std::size_t i = 0; i < n; ++i)
    {
        if (wetL[i] != dryL[i] || wetR[i] != dryR[i]) bitExact = false;
        peak = std::max (peak, std::max (std::abs (double (wetL[i]) - dryL[i]),
                                         std::abs (double (wetR[i]) - dryR[i])));
    }

    std::printf ("residual peak: %.1f dBFS (threshold %.1f)\n", toDb (peak), kThresholdDb);

    check (toDb (peak) < kThresholdDb, "defaults null below -100 dBFS");
    check (bitExact, "defaults are bit-for-bit identical");
    check (px::Params{}.isNeutral(), "the default Params report themselves neutral");

    std::printf (failures == 0 ? "\nall good\n" : "\n%d failed\n", failures);
    return failures == 0 ? 0 : 1;
}
