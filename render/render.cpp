// The render tool: WAV in, WAV out, through the same chain the plugin uses, plus
// the standard set every module is gated on. Run it with no arguments for usage.
//
// It links px_dsp and nothing else. If a render sounds wrong, the DSP is wrong;
// the plugin wrapper cannot be blamed, because it is not here.
#include "chain.h"
#include "measure.h"
#include "standard.h"
#include "wav.h"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <initializer_list>
#include <string>
#include <vector>

using measure::ampDb;
using measure::powDb;
using namespace standard;

namespace {

int nullTest()
{
    const wav::Audio dry = noise (48000.0, 1.0, 0.5);
    const double db = ampDb (peakDiff (rendered (dry, px::Params {}), dry));
    std::printf ("null test: residual %.1f dBFS  ->  %s\n", db, db < -100.0 ? "pass" : "FAIL");
    return db < -100.0 ? 0 : 1;
}

// ------------------------------------------------------------------- reporting

void printHeader()
{
    std::printf ("  %-20s %-8s %8s |", "setting", "", "all");
    for (auto* n : measure::kNames) std::printf (" %8s", n);
    std::printf ("\n");
}

void printStats (const char* label, const measure::Stats& s, const measure::Stats* dry)
{
    auto row = [&] (const char* what, auto f)
    {
        std::printf ("  %-20s %-8s %+8.3f |", label, what, f (s.all, dry ? &dry->all : nullptr));
        for (int b = 0; b < measure::kBands; ++b)
            std::printf (" %+8.3f", f (s.band[b], dry ? &dry->band[b] : nullptr));
        std::printf ("\n");
        label = "";
    };
    using L = measure::Level;
    if (dry) row ("fold dB", [] (const L& x, const L* d) { return powDb (x.fold() / d->fold()); });
    row ("corr",   [] (const L& x, const L*) { return x.corr(); });
    row ("bal dB", [] (const L& x, const L*) { return x.balanceDb(); });
    if (dry) row ("level dB", [] (const L& x, const L* d) { return powDb ((x.l + x.r) / (d->l + d->r)); });
    std::printf ("  %-20s %-8s %+8.2f dBFS\n", "", "peak", ampDb (s.peak));
}

// Every setting, on every file, as it is and folded to mono first.
int reportFiles (int count, char** files)
{
    int bad = 0;
    std::printf ("fold = mono sum against the dry mono. bal = left minus right.\n"
                 "level = both channels against the dry. The limiter is at its default.\n");
    for (int i = 0; i < count; ++i)
    {
        wav::Audio a;
        if (auto err = wav::load (files[i], a); ! err.empty())
        {
            std::printf ("\nerror: %s\n", err.c_str());
            ++bad;
            continue;
        }
        for (bool mono : { false, true })
        {
            const wav::Audio src = mono ? folded (a) : a;
            const auto dry = measure::analyse (src);
            const double null = ampDb (peakDiff (rendered (src, px::Params {}), src));
            std::printf ("\n%s [%s] %.1f s, %.0f Hz, null %.1f dBFS%s\n", files[i],
                         mono ? "folded to mono" : "as is", double (a.frames()) / a.sampleRate,
                         a.sampleRate, null, null < -100.0 ? "" : "  FAIL");
            if (! (null < -100.0)) ++bad;
            printHeader();
            printStats ("dry", dry, nullptr);
            for (const Case& c : cases())
                if (! c.p.isNeutral())
                    printStats (c.name, measure::analyse (rendered (src, c.p)), &dry);
            for (const Case& c : roomCases())
                printStats (c.name, measure::analyse (rendered (src, c.p)), &dry);
        }
    }
    return bad ? 1 : 0;
}

// Cost per module at 48 kHz in 64-sample blocks, as a share of one core.
int bench()
{
    constexpr std::size_t block = 64, blocks = 20000;
    const wav::Audio src = noise (48000.0, 1.0, 0.5);
    volatile float sink = 0.0f;

    auto time = [&] (const std::string& name, auto&& fn)
    {
        double best = 1e99;
        for (int rep = 0; rep < 5; ++rep)
        {
            const auto t0 = std::chrono::steady_clock::now();
            for (std::size_t b = 0; b < blocks; ++b) fn ((b % 700) * block);
            best = std::min (best, std::chrono::duration<double> (std::chrono::steady_clock::now() - t0).count());
        }
        const double perFrame = best / double (block * blocks);
        std::printf ("  %-28s %7.2f ns/frame  %6.3f %% of one core\n",
                     name.c_str(), perFrame * 1e9, perFrame * 48000.0 * 100.0);
    };

    std::printf ("48 kHz, 64-sample blocks, best of 5\n");

    px::Decorrelator d;
    d.prepare (48000.0, 64);
    d.setHaasMs (18.0f); d.snapHaas();
    time ("decorrelator + haas", [&] (std::size_t p)
    {
        float sum = 0.0f;
        for (std::size_t i = 0; i < block; ++i) sum += d.process (src.left[p + i]);
        sink = sum;
    });

    px::Expander e;
    e.prepare (48000.0);
    time ("expander, 180", [&] (std::size_t p)
    {
        float sum = 0.0f;
        for (std::size_t i = 0; i < block; ++i)
            sum += e.side (src.left[p + i], src.right[p + i], 0.0f, 1.5f, 1.0f, 0.0f);
        sink = sum;
    });

    px::Guard g;
    g.prepare (48000.0);
    g.setBassMono (120.0f); g.setGuardMode (px::GuardMode::Hard);
    time ("guard, everything on", [&] (std::size_t p)
    {
        float sum = 0.0f;
        for (std::size_t i = 0; i < block; ++i)
        {
            float l = src.left[p + i], r = src.right[p + i];
            g.process (l, r);
            sum += l + r;
        }
        sink = sum;
    });

    auto all = cases();
    for (const Case& c : roomCases()) all.push_back (c);
    for (const Case& c : all)
    {
        px::Chain chain;
        chain.prepare (48000.0, 64);
        chain.setParams (c.p);
        chain.snapSmoothers();
        float l[block], r[block];
        time (std::string ("chain: ") + c.name, [&] (std::size_t p)
        {
            std::copy_n (src.left.data() + p, block, l);
            std::copy_n (src.right.data() + p, block, r);
            chain.process (l, r, block);
            sink = l[0] + r[block - 1];
        });
    }
    return 0;
}

// --------------------------------------------------------------------- command

void usage()
{
    std::printf (
        "usage:\n"
        "  render in.wav out.wav [options]   render, and print the measurements\n"
        "  render --report a.wav b.wav ...   every setting on every file, per band\n"
        "  render --measure in.wav           measure a file, no processing\n"
        "  render --sweep in.wav [options]   the whole Axis, -100 to 100 in tens, the rest held (F-3)\n"
        "  render --standard                 the standard set (ctest runs this)\n"
        "  render --null                     defaults must change nothing\n"
        "  render --bench                    CPU per module, 48 kHz, 64 samples\n"
        "options, in the plugin's own units:\n"
        "  --axis -100..100    --mix 0..100 %%      --in-trim, --out-trim -24..24 dB\n"
        "  --mode classic|180|ultra                --width 0..200 %%\n"
        "  --decorr 0..100 %%   --haas 0..25 ms     --bass-mono 0..300 Hz (under 20 = off)\n"
        "  --guard off|soft|hard                   --limit -3..0 dB\n"
        "  --place underground|underwater          --keep-level on|off   (below Land)\n"
        "  --dist, --send 0..100 %%  every band     --air 0..300 %%  --horizon 5..1000 m\n"
        "  --size 0..100 %%     --decay 0.2..12 s   --damp 1000..20000 Hz  --predelay 0..250 ms\n"
        "  --mono-in           fold the input to mono first\n"
        "  --fold file.wav     also write the mono fold of the output\n"
        "  --match             set the written files to the input's level, for an A/B\n");
}

struct Job
{
    px::Params p;
    bool monoIn = false, match = false;
    std::string foldPath;
};

bool number (const char* s, double lo, double hi, double& out)
{
    char* end = nullptr;
    out = std::strtod (s, &end);
    return end != s && *end == '\0' && out >= lo && out <= hi;
}

int pick (const char* s, std::initializer_list<const char*> names)
{
    int i = 0;
    for (auto* n : names) { if (std::strcmp (s, n) == 0) return i; ++i; }
    return -1;
}

bool parse (int argc, char** argv, Job& j)
{
    for (int i = 3; i < argc; ++i)
    {
        const std::string o = argv[i];
        if (o == "--mono-in") { j.monoIn = true; continue; }
        if (o == "--match")   { j.match = true; continue; }
        if (i + 1 >= argc) { std::printf ("unknown option, or no value for it: %s\n", o.c_str()); return false; }

        const char* v = argv[++i];
        double x = 0.0;
        int k = 0;
        bool ok = true;
        auto gain = [&x] { return float (std::pow (10.0, x / 20.0)); };

        if      (o == "--axis")      { ok = number (v, -100, 100, x); j.p.axis = float (x / 100); }
        else if (o == "--mix")       { ok = number (v, 0, 100, x);    j.p.mix = float (x / 100); }
        else if (o == "--in-trim")   { ok = number (v, -24, 24, x);   j.p.trimIn = gain(); }
        else if (o == "--out-trim")  { ok = number (v, -24, 24, x);   j.p.trimOut = gain(); }
        else if (o == "--width")     { ok = number (v, 0, 200, x);    j.p.width = float (x / 100); }
        else if (o == "--decorr")    { ok = number (v, 0, 100, x);    j.p.decorr = float (x / 100); }
        else if (o == "--haas")      { ok = number (v, 0, 25, x);     j.p.haasMs = float (x); }
        else if (o == "--bass-mono") { ok = number (v, 0, 300, x);    j.p.bassMonoHz = x < 20 ? 0.0f : float (x); }
        else if (o == "--limit")     { ok = number (v, -3, 0, x);     j.p.ceiling = gain(); }
        else if (o == "--dist")      { ok = number (v, 0, 100, x);    j.p.dist = float (x / 100); }
        else if (o == "--send")      { ok = number (v, 0, 100, x);    j.p.send = float (x / 100); }
        else if (o == "--air")       { ok = number (v, 0, 300, x);    j.p.air = float (x / 100); }
        else if (o == "--horizon")   { ok = number (v, 5, 1000, x);   j.p.horizon = float (x); }
        else if (o == "--size")      { ok = number (v, 0, 100, x);    j.p.space.a.size = float (x / 100); }
        else if (o == "--decay")     { ok = number (v, 0.2, 12, x);   j.p.space.a.decay = float (x); }
        else if (o == "--damp")      { ok = number (v, 1000, 20000, x); j.p.space.a.damp = float (x); }
        else if (o == "--predelay")  { ok = number (v, 0, 250, x);    j.p.space.a.preMs = float (x); }
        else if (o == "--mode")
        {
            k = pick (v, { "classic", "180", "ultra" });
            ok = k >= 0;
            if (ok) j.p.widthMode = px::WidthMode (k);
        }
        else if (o == "--guard")
        {
            k = pick (v, { "off", "soft", "hard" });
            ok = k >= 0;
            if (ok) j.p.guard = px::GuardMode (k);
        }
        else if (o == "--place")
        {
            k = pick (v, { "underground", "underwater" });
            ok = k >= 0;
            if (ok) j.p.below.place = px::Place (k);
        }
        else if (o == "--keep-level")
        {
            k = pick (v, { "off", "on" });
            ok = k >= 0;
            if (ok) j.p.keepLevel = k == 1;
        }
        else if (o == "--fold") { j.foldPath = v; }
        else { std::printf ("unknown option %s\n", o.c_str()); return false; }

        if (! ok) { std::printf ("bad value for %s: %s\n", o.c_str(), v); return false; }
    }
    return true;
}

// Scales to the target's level and returns the gain in dB.
double matchLevel (wav::Audio& a, const measure::Level& target)
{
    const auto now = measure::analyse (a).all;
    const double have = now.l + now.r, want = target.l + target.r;
    if (! (have > 0.0 && want > 0.0)) return 0.0;
    const double g = std::sqrt (want / have);
    for (auto* ch : { &a.left, &a.right })
        for (float& s : *ch) s = float (s * g);
    return ampDb (g);
}

int renderFile (int argc, char** argv)
{
    Job j;
    if (! parse (argc, argv, j)) return 2;

    const std::string in = argv[1], out = argv[2];
    if (in == out || in == j.foldPath || out == j.foldPath)
    {
        std::printf ("the input, the output and the fold must be different files\n");
        return 2;
    }

    auto fail = [] (const std::string& e) { std::printf ("error: %s\n", e.c_str()); return 1; };

    wav::Audio a;
    if (auto err = wav::load (in.c_str(), a); ! err.empty()) return fail (err);

    if (j.monoIn) a = folded (a);
    const auto dry = measure::analyse (a);
    runChain (a, j.p);

    printHeader();
    printStats ("input", dry, nullptr);
    printStats ("output", measure::analyse (a), &dry);

    wav::Audio fold = folded (a);
    if (j.match)
    {
        const double f = dry.all.fold();
        std::printf ("  matched to the input: stereo %+.2f dB\n", matchLevel (a, dry.all));
        std::printf ("  matched to the input: fold   %+.2f dB\n", matchLevel (fold, { f, f, f }));
    }

    if (auto err = wav::save (out.c_str(), a); ! err.empty()) return fail (err);
    std::printf ("wrote %s\n", out.c_str());
    if (! j.foldPath.empty())
    {
        if (auto err = wav::save (j.foldPath.c_str(), fold); ! err.empty()) return fail (err);
        std::printf ("wrote %s\n", j.foldPath.c_str());
    }
    return 0;
}

// The whole Axis on one file, every other setting as given (session rule 9: a change to either
// direction's curve is checked end to end). Per step: the level against the dry, what the mono
// fold loses beyond that, the correlation, and the lowest band's (20-120 Hz) correlation, where
// the low end going wide shows first. Then the largest jump in level between neighbours, each
// side, which is what a sweep hears as a bump.
int sweepFile (int argc, char** argv)
{
    Job j;
    if (! parse (argc, argv, j)) return 2;
    wav::Audio a;
    if (auto err = wav::load (argv[2], a); ! err.empty()) { std::printf ("error: %s\n", err.c_str()); return 1; }
    if (j.monoIn) a = folded (a);
    const auto dry = measure::analyse (a);
    using L = measure::Level;
    auto levelDb = [] (const L& x, const L& d) { return powDb ((x.l + x.r) / (d.l + d.r)); };
    std::printf ("%s, the Axis end to end\n  axis   level dB   mono loss dB   corr   corr 20-120\n", argv[2]);
    double last = 0.0, worst[2] {}, worstAt[2] {};
    for (int axis = -100; axis <= 100; axis += 10)
    {
        wav::Audio w = a;
        px::Params p = j.p;
        p.axis = float (axis) / 100.0f;
        runChain (w, p);
        const auto s = measure::analyse (w);
        const double level = levelDb (s.all, dry.all);
        const double loss = powDb (s.all.fold() / dry.all.fold()) - level;
        std::printf ("  %+4d   %+8.2f   %+12.2f   %+.3f   %+.3f\n", axis, level, loss, s.all.corr(), s.band[0].corr());
        if (axis > -100)
        {
            const int side = axis <= 0 ? 0 : 1;
            if (std::abs (level - last) > std::abs (worst[side])) { worst[side] = level - last; worstAt[side] = axis; }
        }
        last = level;
    }
    std::printf ("  largest level step below: %+.2f dB, into %+.0f; above: %+.2f dB, into %+.0f\n", worst[0], worstAt[0], worst[1], worstAt[1]);
    return 0;
}

} // namespace

int main (int argc, char** argv)
{
    const std::string first = argc > 1 ? argv[1] : "";

    if (first == "--null")     return nullTest();
    if (first == "--standard") return standard::run() ? 1 : 0;
    if (first == "--bench")    return bench();
    if (first == "--report" && argc > 2) return reportFiles (argc - 2, argv + 2);
    if (first == "--sweep" && argc > 2) return sweepFile (argc, argv);

    if (first == "--measure" && argc == 3)
    {
        wav::Audio a;
        if (auto err = wav::load (argv[2], a); ! err.empty())
        {
            std::printf ("error: %s\n", err.c_str());
            return 1;
        }
        std::printf ("%s: %zu frames, %.0f Hz, %d channel(s)\n",
                     argv[2], a.frames(), a.sampleRate, a.sourceChannels);
        printHeader();
        printStats ("input", measure::analyse (a), nullptr);
        return 0;
    }

    if (argc < 3 || first.rfind ("--", 0) == 0) { usage(); return 2; }
    return renderFile (argc, argv);
}
