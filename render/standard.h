// The standard set: what every module is gated on, at every sample rate and
// every setting in cases(). Session rule 5: never loosen a threshold here.
#pragma once
#include "chain.h"
#include "measure.h"

#include <cstdint>
#include <cstdio>
#include <cstring>
#include <string>
#include <vector>

namespace standard {

using measure::ampDb;
using measure::powDb;

inline void runChain (wav::Audio& audio, const px::Params& params)
{
    px::Chain chain;
    chain.prepare (audio.sampleRate, 512);
    chain.setParams (params);
    chain.snapSmoothers();

    // Uneven blocks on purpose: nothing may assume a fixed block size.
    const std::size_t sizes[] = { 64, 512, 7, 128, 1, 333 };
    std::size_t pos = 0, b = 0;
    while (pos < audio.frames())
    {
        const std::size_t len = std::min (sizes[b++ % 6], audio.frames() - pos);
        chain.process (audio.left.data() + pos, audio.right.data() + pos, len);
        pos += len;
    }
}

inline wav::Audio rendered (wav::Audio a, const px::Params& p) { runChain (a, p); return a; }

inline wav::Audio folded (wav::Audio a)
{
    for (std::size_t i = 0; i < a.frames(); ++i)
        a.left[i] = a.right[i] = 0.5f * (a.left[i] + a.right[i]);
    return a;
}

inline double peakDiff (const wav::Audio& a, const wav::Audio& b, std::size_t from = 0)
{
    double peak = 0.0;
    for (std::size_t i = from; i < a.frames(); ++i)
        peak = std::max (peak, std::max (std::fabs (double (a.left[i])  - b.left[i]),
                                         std::fabs (double (a.right[i]) - b.right[i])));
    return peak;
}

struct Case { const char* name; px::Params p; };

inline px::Params make (px::WidthMode m, float width, float decorr, float haas, float bass = 0.0f,
                        px::GuardMode g = px::GuardMode::Off)
{
    px::Params p;
    p.widthMode = m; p.width = width; p.decorr = decorr; p.haasMs = haas;
    p.bassMonoHz = bass; p.guard = g;
    return p;
}

// The settings everything is measured at. Add rows when a module lands.
inline std::vector<Case> cases()
{
    using W = px::WidthMode; using G = px::GuardMode;
    return {
        { "default",            px::Params {} },
        { "Classic d100",       make (W::Classic, 1.0f, 1.0f, 0.0f) },
        { "Classic w200",       make (W::Classic, 2.0f, 0.0f, 0.0f) },
        { "Classic w0",         make (W::Classic, 0.0f, 0.0f, 0.0f) },
        { "180",                make (W::Wide180, 1.0f, 0.0f, 0.0f) },
        { "180 w101",           make (W::Wide180, 1.01f, 0.0f, 0.0f) },
        { "180 w200",           make (W::Wide180, 2.0f, 0.0f, 0.0f) },
        { "Ultra d50",          make (W::Ultra, 1.0f, 0.5f, 0.0f) },
        { "Ultra d100",         make (W::Ultra, 1.0f, 1.0f, 0.0f) },
        { "Ultra d100 w180",    make (W::Ultra, 1.8f, 1.0f, 0.0f) },
        { "Ultra d100 h18",     make (W::Ultra, 1.0f, 1.0f, 18.0f) },
        { "Ultra d100 bass120", make (W::Ultra, 1.0f, 1.0f, 0.0f, 120.0f) },
        { "Ultra w180 guard",   make (W::Ultra, 1.8f, 1.0f, 0.0f, 0.0f, G::Hard) },
    };
}

inline wav::Audio noise (double sampleRate, double seconds, double sideAmount)
{
    wav::Audio a;
    a.sampleRate = sampleRate;
    const std::size_t n = std::size_t (sampleRate * seconds);
    a.left.resize (n); a.right.resize (n);
    unsigned rng = 1u;
    auto next = [&rng] { rng = rng * 1664525u + 1013904223u;
                         return (double (rng >> 8) / 8388608.0 - 1.0) * 0.2; };
    for (std::size_t i = 0; i < n; ++i)
    {
        const double m = next(), s = next() * sideAmount;
        a.left[i] = float (m + s); a.right[i] = float (m - s);
    }
    return a;
}

inline bool allFinite (const wav::Audio& a)
{
    for (std::size_t i = 0; i < a.frames(); ++i)
        if (! px::isFinite (a.left[i]) || ! px::isFinite (a.right[i])) return false;
    return true;
}

// Returns the number of failures. Only failures are printed.
inline int run()
{
    int failures = 0, checks = 0;
    auto check = [&] (bool ok, const char* test, const std::string& where, double got, const char* want)
    {
        ++checks;
        if (ok) return;
        ++failures;
        std::printf ("FAIL  %-12s %-40s got %.4f, want %s\n", test, where.c_str(), got, want);
    };

    for (double sr : { 44100.0, 48000.0, 96000.0, 192000.0 })
    {
        const wav::Audio mono = noise (sr, 1.25, 0.0), stereo = noise (sr, 1.25, 0.5);
        const std::size_t settle = std::size_t (sr * 0.5);
        const auto dryMono = measure::analyse (mono, settle), dryStereo = measure::analyse (stereo, settle);

        const double residual = peakDiff (rendered (stereo, px::Params {}), stereo);
        check (residual == 0.0, "null", std::to_string (int (sr)), ampDb (residual), "bit-exact");

        for (const Case& c : cases())
        {
            const std::string at = std::to_string (int (sr)) + " " + c.name;
            const bool ultra = c.p.widthMode == px::WidthMode::Ultra;

            // The limiter is opened for the linear measurements, so they judge
            // the modules and not the ceiling.
            px::Params open = c.p;
            open.ceiling = 8.0f;
            const auto m = measure::analyse (rendered (mono, open), settle);
            const auto s = measure::analyse (rendered (stereo, open), settle);

            for (int b = 0; b < measure::kBands; ++b)
            {
                // Mono-sum. The fold is the mid, so it does not move (D-22).
                const std::string band = at + " " + measure::kNames[b];
                const double fm = powDb (m.band[b].fold() / dryMono.band[b].fold());
                const double fs = powDb (s.band[b].fold() / dryStereo.band[b].fold());
                check (std::fabs (fm) < 0.02, "mono-sum", band + " mono",   fm, "0 dB within 0.02");
                check (std::fabs (fs) < 0.02, "mono-sum", band + " stereo", fs, "0 dB within 0.02");

                // Correlation and balance, on a mono input.
                const double corr = m.band[b].corr(), bal = m.band[b].balanceDb();
                if (! ultra)
                {
                    check (corr > 0.9999, "correlation", band, corr, "+1: mono stays mono outside Ultra");
                    check (std::fabs (bal) < 0.01, "balance", band, bal, "0 dB: mono stays centred outside Ultra");
                }
                else if (c.p.decorr == 1.0f && c.p.width == 1.0f && c.p.bassMonoHz == 0.0f)
                    check (std::fabs (corr) < 0.15, "correlation", band, corr, "0 within 0.15");
            }

            // The modes have to do what they are for, not only avoid harm.
            if (c.p.widthMode == px::WidthMode::Wide180 && c.p.width == 1.0f)
                check (std::fabs (s.all.corr()) < 0.1, "separation", at, s.all.corr(), "0 within 0.1 on a narrow source");

            // Sweep and latency, from one quiet impulse on a mono input.
            wav::Audio imp;
            imp.sampleRate = sr;
            imp.left.assign (32768, 0.0f); imp.right = imp.left;
            constexpr std::size_t start = 1000;
            imp.left[start] = imp.right[start] = 0.25f;
            const wav::Audio fold = folded (rendered (imp, open));
            std::size_t peakAt = 0;
            for (std::size_t i = 0; i < fold.frames(); ++i)
                if (std::fabs (fold.left[i]) > std::fabs (fold.left[peakAt])) peakAt = i;
            const double ripple = measure::rippleDb (fold.left, sr);
            check (ripple < 0.1, "sweep", at, ripple, "under 0.1 dB of ripple in the mono sum");
            const int lag = int (peakAt) - int (start);
            check (lag == px::Chain::latencySamples(), "latency", at, lag, "the latency the chain reports");

            // Safety, with the real ceiling.
            wav::Audio zero;
            zero.sampleRate = sr;
            zero.left.assign (4096, 0.0f); zero.right = zero.left;
            const double quiet = peakDiff (rendered (zero, c.p), zero);
            check (quiet == 0.0, "silence", at, quiet, "0");

            // At the defaults the null rules, so a loud input passes untouched.
            if (! c.p.isNeutral())
            {
                wav::Audio square = zero;
                for (std::size_t i = 0; i < square.frames(); ++i)
                { square.left[i] = (i / 50) % 2 ? 1.0f : -1.0f; square.right[i] = -square.left[i]; }
                const double peak = peakDiff (rendered (square, c.p), zero);
                check (peak <= c.p.ceiling + 1e-6, "ceiling", at, peak, "at or under the ceiling");
            }

            wav::Audio tiny = zero;
            for (std::size_t i = 0; i < tiny.frames(); ++i) tiny.left[i] = tiny.right[i] = 1.0e-40f;
            const wav::Audio tinyOut = rendered (tiny, c.p);
            const double tp = peakDiff (tinyOut, zero);
            check (allFinite (tinyOut) && tp < 1.0e-30, "denormals", at, tp, "still negligible");

            // One bad sample in a signal: nothing bad comes out, and the output
            // is back to the clean render afterwards.
            const wav::Audio want = rendered (stereo, c.p);
            for (std::uint32_t bits : { 0x7fc00000u, 0x7f800000u, 0xff800000u })
            {
                wav::Audio hit = stereo;
                std::memcpy (&hit.left[100], &bits, sizeof bits);
                const wav::Audio got = rendered (hit, c.p);
                const bool clean = allFinite (got);
                check (clean, "bad number", at, 1.0, "only finite samples out");
                if (! clean) continue;
                const double d = peakDiff (got, want, got.frames() - std::size_t (sr * 0.1));
                check (d < 0.01, "bad number", at, d, "recovery");
            }
        }
    }
    std::printf ("standard set: %s (%d checks, %d failed)\n", failures ? "FAIL" : "pass", checks, failures);
    return failures;
}

} // namespace standard
