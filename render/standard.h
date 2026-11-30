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

inline px::Params bands (px::WidthMode m, float wl, float wm, float wh, float dl, float dm, float dh,
                         float mix = 1.0f, float lowMid = 160.0f, float midHigh = 3200.0f)
{
    px::Params p;
    p.widthMode = m; p.perBand = true; p.mix = mix;
    p.widthLow = wl; p.width = wm; p.widthHigh = wh;
    p.decorrLow = dl; p.decorr = dm; p.decorrHigh = dh;
    p.lowMidHz = lowMid; p.midHighHz = midHigh;
    return p;
}

inline px::Params pans (px::Params p, float low, float mid, float high)
{
    p.perBand = true;
    if (p.widthMode != px::WidthMode::Ultra) { p.widthLow = p.width; p.widthHigh = p.width; }
    p.panLow = low; p.pan = mid; p.panHigh = high;
    return p;
}

inline bool isPanned (const px::Params& p) { return p.pan != 0.0f || (p.perBand && (p.panLow != 0.0f || p.panHigh != 0.0f)); }

// What the mono fold has to be: the dry's, through the split path's all-pass if
// the bands differ, each band at the level the pan law gives it.
inline void predictFold (std::vector<float>& ch, const px::Params& p, double sampleRate)
{
    if (! p.bandsDiffer())
    {
        for (float& v : ch) v *= px::foldOf (p.pan);
        return;
    }
    px::BandSplitter sp;
    sp.setFrequencies (p.lowMidHz, p.midHighHz);
    sp.prepare (sampleRate);
    const float lo = px::foldOf (p.panLow), mi = px::foldOf (p.pan), hi = px::foldOf (p.panHigh);
    for (float& v : ch) { const auto b = sp.process (v); v = b.low * lo + b.mid * mi + b.high * hi; }
}

// Trims that cancel, so the fold is still judged, with a loud way out.
inline px::Params trimmed (float in, float out, float mix)
{
    px::Params p;
    p.trimIn = 1.0f / in; p.trimOut = out; p.mix = mix; p.width = 1.5f;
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
        { "Bands Classic",      bands (W::Classic, 0.0f, 1.0f, 2.0f, 0.0f, 0.0f, 0.0f) },
        { "Bands 180",          bands (W::Wide180, 0.5f, 1.0f, 1.5f, 0.0f, 0.0f, 0.0f) },
        { "Bands Ultra",        bands (W::Ultra, 0.0f, 1.0f, 1.5f, 0.0f, 0.5f, 1.0f) },
        { "Bands Ultra mix50",  bands (W::Ultra, 1.0f, 1.0f, 1.0f, 0.0f, 0.0f, 1.0f, 0.5f) },
        { "Bands edges",        bands (W::Classic, 0.0f, 2.0f, 0.0f, 0.0f, 0.0f, 0.0f, 1.0f, 800.0f, 800.0f) },
        { "Pan Classic left",   pans (make (W::Classic, 1.0f, 0.0f, 0.0f), -1.0f, -1.0f, -1.0f) },
        { "Pan Classic bands",  pans (make (W::Classic, 1.5f, 0.0f, 0.0f), -0.7f, 0.0f, 0.4f) },
        { "Pan 180 bands",      pans (make (W::Wide180, 1.0f, 0.0f, 0.0f), 0.0f, 1.0f, -1.0f) },
        { "Pan Ultra bands",    pans (bands (W::Ultra, 0.5f, 1.0f, 1.5f, 0.0f, 0.5f, 1.0f), 0.2f, -0.9f, 1.0f) },
        { "Trim +12 mix70",     trimmed (4.0f, 4.0f, 0.7f) },
        { "Ultra w180 guard",   make (W::Ultra, 1.8f, 1.0f, 0.0f, 0.0f, G::Hard) },
    };
}

// The room changes the fold on purpose, so it is reported and timed here but judged
// by test_room, which has the same safety checks.
inline std::vector<Case> roomCases()
{
    auto with = [] (float dist, float send) { px::Params p; p.dist = dist; p.send = send; return p; };
    px::Params apart = with (0.5f, 0.0f);
    apart.perBand = true;
    apart.distHigh = 1.0f;
    return {
        { "Distance 25",        with (0.25f, 0.0f) },
        { "Distance 50",        with (0.5f, 0.0f) },
        { "Distance 100",       with (1.0f, 0.0f) },
        { "Send 50",            with (0.0f, 0.5f) },
        { "Send 100",           with (0.0f, 1.0f) },
        { "Distance bands",     apart },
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
            measure::Stats refMono = dryMono, refStereo = dryStereo;
            if (c.p.bandsDiffer() || isPanned (c.p))
            {
                // The all-pass moves low energy in time, which the edges of the
                // measured window would count as level. So it goes on the dry too.
                auto allpassed = [&] (wav::Audio a)
                {
                    predictFold (a.left, c.p, sr);
                    predictFold (a.right, c.p, sr);
                    return measure::analyse (a, settle);
                };
                refMono = allpassed (mono); refStereo = allpassed (stereo);
            }

            px::Params open = c.p;
            open.ceiling = 8.0f;
            const auto m = measure::analyse (rendered (mono, open), settle);
            const auto s = measure::analyse (rendered (stereo, open), settle);

            for (int b = 0; b < measure::kBands; ++b)
            {
                // Mono-sum. The fold is the mid, so it does not move (D-22).
                const std::string band = at + " " + measure::kNames[b];
                const double fm = powDb (m.band[b].fold() / refMono.band[b].fold());
                const double fs = powDb (s.band[b].fold() / refStereo.band[b].fold());
                check (std::fabs (fm) < 0.02, "mono-sum", band + " mono",   fm, "0 dB within 0.02");
                check (std::fabs (fs) < 0.02, "mono-sum", band + " stereo", fs, "0 dB within 0.02");

                // Correlation and balance, on a mono input.
                const double corr = m.band[b].corr(), bal = m.band[b].balanceDb();
                if (isPanned (c.p))
                {
                    // Judged whole, below, against the pair the law predicts.
                }
                else if (! ultra)
                {
                    check (corr > 0.9999, "correlation", band, corr, "+1: mono stays mono outside Ultra");
                    check (std::fabs (bal) < 0.01, "balance", band, bal, "0 dB: mono stays centred outside Ultra");
                }
                else if (! c.p.perBand && c.p.decorr == 1.0f && c.p.width == 1.0f && c.p.bassMonoHz == 0.0f)
                    check (std::fabs (corr) < 0.15, "correlation", band, corr, "0 within 0.15");
            }

            // Panned mono outside Ultra is fully predictable, sample for sample.
            if (isPanned (c.p) && ! ultra)
            {
                wav::Audio expect = mono;
                px::BandSplitter sp;
                sp.setFrequencies (c.p.lowMidHz, c.p.midHighHz);
                sp.prepare (sr);
                const auto gl = px::panGains (c.p.panLow), gm = px::panGains (c.p.pan), gh = px::panGains (c.p.panHigh);
                for (std::size_t i = 0; i < mono.frames(); ++i)
                {
                    const float v = mono.left[i];
                    const auto b = c.p.bandsDiffer() ? sp.process (v) : px::BandSplitter::Bands { 0.0f, v, 0.0f };
                    expect.left[i]  = b.low * gl.left  + b.mid * gm.left  + b.high * gh.left;
                    expect.right[i] = b.low * gl.right + b.mid * gm.right + b.high * gh.right;
                }
                const double d = peakDiff (rendered (mono, open), expect);
                check (d < 1.0e-5, "pan law", at, ampDb (d), "the law's own pair, under -100 dBFS apart");
            }

            // The modes have to do what they are for, not only avoid harm.
            if (c.p.widthMode == px::WidthMode::Wide180 && c.p.width == 1.0f && ! c.p.perBand)
                check (std::fabs (s.all.corr()) < 0.1, "separation", at, s.all.corr(), "0 within 0.1 on a narrow source");

            // Sweep and latency, from one quiet impulse on a mono input.
            wav::Audio imp;
            imp.sampleRate = sr;
            imp.left.assign (32768, 0.0f); imp.right = imp.left;
            constexpr std::size_t start = 1000;
            imp.left[start] = imp.right[start] = 0.25f;
            const wav::Audio fold = folded (rendered (imp, open));
            // The split path's sum is an all-pass (D-32), whose impulse need not
            // peak at its first sample. So lag is measured against the same
            // all-pass made here, and the whole fold has to equal it.
            wav::Audio ref = imp;
            predictFold (ref.left, c.p, sr);
            std::size_t peakAt = 0, refAt = 0;
            double off = 0.0;
            for (std::size_t i = 0; i < fold.frames(); ++i)
            {
                if (std::fabs (fold.left[i]) > std::fabs (fold.left[peakAt])) peakAt = i;
                if (std::fabs (ref.left[i]) > std::fabs (ref.left[refAt])) refAt = i;
                off = std::max (off, std::fabs (double (fold.left[i]) - ref.left[i]));
            }
            check (off < 1.0e-5, "fold shape", at, ampDb (off), "the input's own mono, under -100 dBFS apart");
            // Bands panned apart have a fold that is not flat, by the law. Only
            // what the law does not explain counts as ripple.
            const double ripple = measure::rippleDb (fold.left, sr)
                                - (isPanned (c.p) ? measure::rippleDb (ref.left, sr) : 0.0);
            check (std::fabs (ripple) < 0.1, "sweep", at, ripple, "under 0.1 dB of ripple in the mono sum");
            const int lag = int (peakAt) - int (refAt);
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

                px::Params hot = c.p;
                hot.trimOut = 15.8f;
                const double loud = peakDiff (rendered (square, hot), zero);
                check (loud <= c.p.ceiling + 1e-6, "ceiling", at + ", trim +24", loud, "at or under the ceiling");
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
