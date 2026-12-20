// The granular cloud (D-88): silent at Mix 0, never louder than the sound, its pitches on the
// scale, Freeze holding, Timing from even to random, never reading past the newest sound,
// bounded on its own, and the same every time.
#include "above/granular.h"
#include "chain.h"
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <functional>
#include <limits>
#include <string>
#include <vector>

static int fails = 0;
static void check (bool ok, const std::string& what)
{
    std::printf ("%s  %s\n", ok ? "pass" : "FAIL", what.c_str());
    if (! ok) ++fails;
}
constexpr double kTwoPi = 6.283185307179586, kSr = 48000.0;
static std::string num (double v) { char b[32]; std::snprintf (b, sizeof b, "%.4g", v); return b; }
static double dB (double p) { return 10 * std::log10 (std::max (p, 1e-30)); }

using G = px::GrainParams;
struct Run { std::vector<float> l, r; };
using In = std::function<std::pair<float, float> (std::size_t)>;

static Run run (const G& p, const In& in, double seconds, const std::function<void (px::Granular&, std::size_t)>& at = {})
{
    px::Granular g; g.prepare (kSr); g.setParams (p); g.snap();
    const std::size_t n = std::size_t (seconds * kSr);
    Run o { std::vector<float> (n), std::vector<float> (n) };
    for (std::size_t i = 0; i < n; ++i)
    {
        if (at) at (g, i);
        const auto [a, b] = in (i);
        const auto y = g.process (a, b);
        o.l[i] = y.left; o.r[i] = y.right;
    }
    return o;
}
static std::uint32_t s = 1;
static float rnd() { s = s * 1664525u + 1013904223u; return float (double (s) / 2147483648.0 - 1.0); }
static In noise (float level = 0.1f, double till = 1e9) { return [=] (std::size_t i) { if (double (i) >= till * kSr) return std::pair<float, float> { 0.0f, 0.0f }; const float v = level * rnd(); return std::pair<float, float> { v, v }; }; }
static In tone (double hz, float level = 0.3f) { return [=] (std::size_t i) { const float v = float (level * std::sin (kTwoPi * hz * double (i) / kSr)); return std::pair<float, float> { v, v }; }; }
static double power (const Run& o, double from, double to = 1e9)
{
    double e = 0; std::size_t k = 0;
    for (std::size_t i = std::size_t (from * kSr); i < o.l.size() && double (i) < to * kSr; ++i, ++k) e += 0.5 * (double (o.l[i]) * o.l[i] + double (o.r[i]) * o.r[i]);
    return k ? e / double (k) : 0.0;
}
// The power at a frequency (Goertzel), from 1 s on.
static double at (const std::vector<float>& x, double hz)
{
    double s1 = 0, s2 = 0; const double c = 2 * std::cos (kTwoPi * hz / kSr);
    for (std::size_t i = std::size_t (kSr); i < x.size(); ++i) { const double v = x[i] + c * s1 - s2; s2 = s1; s1 = v; }
    return s1 * s1 + s2 * s2 - c * s1 * s2;
}

int main()
{
    const double inP = 0.01 / 3;   // noise at 0.1: its power
    {
        // Mix 0: exactly nothing, and not running.
        G p; s = 1;
        const Run o = run (p, noise(), 2);
        bool zero = true; for (std::size_t i = 0; i < o.l.size(); ++i) zero = zero && o.l[i] == 0.0f && o.r[i] == 0.0f;
        px::Granular g; g.prepare (kSr); g.setParams (p); g.snap();
        for (int i = 0; i < 48000; ++i) (void) g.process (0.1f, 0.1f);
        check (zero && ! g.active() && g.started() == 0, "Mix 0: not a sample, and nothing running (no grain started)");
    }
    {
        // Never louder than the sound; dense, as loud as it (John, D-88).
        double most = -1e9, dense = 0;
        for (const auto shape : { px::GrainShape::smooth, px::GrainShape::clear })
            for (const auto [d, ms] : { std::pair { 1.0f, 20.0f }, { 8.0f, 120.0f }, { 20.0f, 60.0f }, { 40.0f, 500.0f } })
                for (const float timing : { 0.0f, 0.5f, 1.0f })
                {
                    G p; p.mix = 1; p.density = d; p.sizeMs = ms; p.shape = shape; p.timing = timing; p.spread = 0; p.panSpread = 0; s = 1;
                    const double v = dB (power (run (p, noise(), 6), 1) / inP);
                    most = std::max (most, v);
                    if (d == 40.0f) dense = std::max (dense, std::fabs (v));
                }
        check (most < 0.5, "at Mix 100%, never louder than the sound: at most " + num (most) + " dB");
        check (dense < 0.5, "dense (40 a second of 500 ms), as loud as the sound within " + num (dense) + " dB");
        G p; p.mix = 1; s = 1; const double smooth = dB (power (run (p, noise(), 6), 1) / inP);
        p.shape = px::GrainShape::clear; s = 1; const double clear = dB (power (run (p, noise(), 6), 1) / inP);
        check (smooth < -4 && smooth > -7 && clear > smooth + 1.5 && clear < -1.5, "at the defaults a thin cloud, quieter: Smooth " + num (smooth) + " dB, Clear " + num (clear));
        G h = p; h.mix = 0.5f; s = 1; const double half = dB (power (run (h, noise(), 6), 1) / inP);
        check (std::fabs (half - clear + 6.02) < 0.1, "Mix 50% is 6 dB under 100%");
    }
    {
        // Pitch: a grain moved by +12 is an octave up, -12 an octave down.
        G p; p.mix = 1; p.spread = 0; p.panSpread = 0; p.density = 20;
        p.pitch = 12; const Run up = run (p, tone (440), 3);
        p.pitch = -12; const Run down = run (p, tone (440), 3);
        const double u = dB (at (up.l, 880) / at (up.l, 440)), d = dB (at (down.l, 220) / at (down.l, 440));
        check (u > 40 && d > 40, "+12 an octave up (" + num (u) + " dB over the note), -12 an octave down (" + num (d) + " dB)");
    }
    {
        // The scale: the scatter held to its steps, two octaves either way.
        using S = px::GrainScale;
        auto in = [] (float v, std::initializer_list<int> set) { for (int k : set) if (float (k) == v) return true; return false; };
        bool oct = true, fif = true, maj = true, min = true, off = true, inside = true;
        for (float x = -30; x <= 30; x += 0.25f)
        {
            const float o = px::Granular::snapToScale (x, S::octaves), f = px::Granular::snapToScale (x, S::fifths);
            const float a = px::Granular::snapToScale (x, S::major), b = px::Granular::snapToScale (x, S::minor);
            oct = oct && in (o, { -24, -12, 0, 12, 24 });
            fif = fif && in (f, { -24, -17, -12, -5, 0, 7, 12, 19, 24 });
            const auto deg = [] (float v) { return float (((int (v) % 12) + 12) % 12); };
            maj = maj && in (deg (a), { 0, 2, 4, 5, 7, 9, 11 });
            min = min && in (deg (b), { 0, 2, 3, 5, 7, 8, 10 });
            off = off && px::Granular::snapToScale (x, S::off) == x;
            for (const float v : { o, f, a, b }) inside = inside && v >= -24 && v <= 24;
        }
        check (oct && fif && maj && min && off && inside, "each scale's own steps in every octave, never past two octaves; off as it is");
        check (px::Granular::snapToScale (3.4f, S::fifths) == 0.0f && px::Granular::snapToScale (4.0f, S::fifths) == 7.0f && px::Granular::snapToScale (-6.6f, S::fifths) == -5.0f && px::Granular::snapToScale (-1.4f, S::major) == -1.0f && px::Granular::snapToScale (1.4f, S::octaves) == 0.0f,
               "to the nearest step");
        // Heard: an octave scatter on 440 lands on octaves, not between them.
        G p; p.mix = 1; p.spread = 0.5f; p.scale = S::octaves; p.panSpread = 0; p.density = 30;
        const Run o = run (p, tone (440), 4);
        const double octs = at (o.l, 220) + at (o.l, 440) + at (o.l, 880), between = at (o.l, 330) + at (o.l, 660) + at (o.l, 587);
        check (dB (octs / between) > 30, "an octave scatter lands on octaves: " + num (dB (octs / between)) + " dB over the steps between");
    }
    {
        // The sevenths (D-186): their four notes in every octave, and no other.
        using S = px::GrainScale;
        bool ok = true;
        const auto deg = [] (float v) { return ((int (v) % 12) + 12) % 12; };
        for (float x = -30; x <= 30; x += 0.25f)
        {
            const int d7 = deg (px::Granular::snapToScale (x, S::dom7)), m7 = deg (px::Granular::snapToScale (x, S::maj7)), n7 = deg (px::Granular::snapToScale (x, S::min7));
            ok = ok && (d7 == 0 || d7 == 4 || d7 == 7 || d7 == 10) && (m7 == 0 || m7 == 4 || m7 == 7 || m7 == 11) && (n7 == 0 || n7 == 3 || n7 == 7 || n7 == 10);
            for (S s : { S::dom7, S::maj7, S::min7 }) { const float v = px::Granular::snapToScale (x, s); ok = ok && v >= -24 && v <= 24; }
        }
        check (ok && px::Granular::snapToScale (10.4f, S::dom7) == 10.0f && px::Granular::snapToScale (10.6f, S::maj7) == 11.0f && px::Granular::snapToScale (2.6f, S::min7) == 3.0f,
               "the dominant, major and minor sevenths: each chord's four notes, to the nearest");
    }
    {
        // Octave (D-186): two grains in three jump, whatever the scatter; Both, up and down alike.
        using O = px::GrainOctave;
        int up = 0, down = 0, stay = 0;
        for (int i = 0; i < 3000; ++i) { const float j = px::Granular::octaveJump (O::both, (i + 0.5) / 3000.0); (j > 0 ? up : j < 0 ? down : stay)++; }
        check (up == 1000 && down == 1000 && stay == 1000 && px::Granular::octaveJump (O::up, 0.1) == 12 && px::Granular::octaveJump (O::down, 0.1) == -12
               && px::Granular::octaveJump (O::off, 0.1) == 0 && px::Granular::octaveJump (O::up, 0.9) == 0, "the octave jump: a third up, a third down, a third on the note");
        // Heard, on 440 with no scatter: up adds 880 and never 220; down the other way; Both, both.
        auto heard = [&] (O o) { G p; p.mix = 1; p.spread = 0; p.octave = o; p.panSpread = 0; p.density = 30; return run (p, tone (440), 4); };
        const Run u = heard (O::up), d = heard (O::down), b = heard (O::both), f = heard (O::off);
        check (dB (at (u.l, 880) / at (u.l, 220)) > 30 && dB (at (d.l, 220) / at (d.l, 880)) > 30 && at (u.l, 440) > 0 && at (d.l, 440) > 0,
               "up is heard an octave up, down an octave down, with the note between ("
               + num (dB (at (u.l, 880) / at (u.l, 220))) + ", " + num (dB (at (d.l, 220) / at (d.l, 880))) + " dB)");
        check (dB (at (b.l, 880) / at (b.l, 330)) > 30 && dB (at (b.l, 220) / at (b.l, 330)) > 30, "Both: an octave up and down");
        check (dB (at (f.l, 440) / (at (f.l, 880) + at (f.l, 220))) > 30, "off: the note alone");
    }
    {
        // Backwards: the chance, over many grains.
        G p; p.mix = 1; p.reverse = 0.3f; p.density = 40;
        px::Granular g; g.prepare (kSr); g.setParams (p); g.snap(); s = 1;
        for (int i = 0; i < int (30 * kSr); ++i) { const float v = 0.1f * rnd(); (void) g.process (v, v); }
        const double share = double (g.startedBackwards()) / g.started();
        check (std::fabs (share - 0.3) < 0.03, "Backwards 30%: " + num (100 * share) + "% of " + std::to_string (g.started()) + " grains");
        // A rising tone played backwards falls: more of its start late in each grain. Measured simply:
        // backwards and forwards are not the same, and both are heard.
        G f = p; f.reverse = 0; G b = p; b.reverse = 1;
        const Run fo = run (f, tone (440), 2), bo = run (b, tone (440), 2);
        check (power (fo, 1) > 1e-4 && power (bo, 1) > 1e-4, "all forwards and all backwards are both heard");
        // Heard backwards: one grain of 500 ms on a ramp rising from 1.9 s. Forwards its second half is the
        // louder, backwards its first.
        for (const float rev : { 0.0f, 1.0f })
        {
            G one; one.mix = 1; one.density = 1; one.sizeMs = 500; one.timing = 0; one.position = 0; one.panSpread = 0; one.spread = 0; one.reverse = rev;
            const Run o = run (G {}, [] (std::size_t i) { const float v = float (0.5 * std::max (0.0, double (i) / kSr - 1.9)); return std::pair<float, float> { v, v }; }, 2.6,
                               [&] (px::Granular& g, std::size_t i) { if (i == std::size_t (2 * kSr)) { g.setParams (one); g.snap(); } });
            const double first = power (o, 2.0, 2.25), second = power (o, 2.25, 2.5);
            check (rev == 0 ? second > 1.2 * first : first > 1.2 * second, std::string (rev == 0 ? "forwards" : "backwards") + ", a rising ramp: first half " + num (dB (first)) + " dB, second " + num (dB (second)));
        }
    }
    {
        // Timing: even at 0, at random at 1, a quarter to 1.75 of the gap.
        G p; p.mix = 1; p.density = 8;
        for (const float t : { 0.0f, 1.0f })
        {
            p.timing = t;
            px::Granular g; g.prepare (kSr); g.setParams (p); g.snap();
            for (int i = 0; i < int (20 * kSr); ++i) (void) g.process (0.1f, 0.1f);
            const double every = kSr / 8;
            if (t == 0) check (g.shortestGap() == every && g.longestGap() == every && std::abs (g.started() - 160) <= 1, "Timing 0: every gap " + num (every) + " samples, " + std::to_string (g.started()) + " grains in 20 s");
            else check (g.shortestGap() < 0.3 * every && g.longestGap() > 1.7 * every && std::abs (g.started() - 160) <= 16, "Timing 100%: gaps from " + num (g.shortestGap() / every) + " to " + num (g.longestGap() / every) + " of the even one, " + std::to_string (g.started()) + " grains in 20 s");
        }
    }
    {
        // Freeze: the sound gone, the cloud holds. Not frozen, it is gone once the grains have read
        // past where the sound ended.
        G p; p.mix = 1; p.density = 20; s = 1;
        const Run held = run (p, noise (0.1f, 2.0), 6, [&] (px::Granular& g, std::size_t i) { if (i == std::size_t (1.5 * kSr)) { G q = p; q.freeze = true; g.setParams (q); } });
        const double before = power (held, 0.8, 1.5), after = power (held, 3, 6);
        check (std::fabs (dB (after / before)) < 2, "frozen, the sound gone: the cloud holds, " + num (dB (after / before)) + " dB against before");
        s = 1;
        const Run gone = run (p, noise (0.1f, 2.0), 6);
        double tail = 0; for (std::size_t i = std::size_t (4.6 * kSr); i < gone.l.size(); ++i) tail = std::max ({ tail, double (std::fabs (gone.l[i])), double (std::fabs (gone.r[i])) });
        check (tail == 0.0, "not frozen: from 2.6 s after the sound, not a sample");
    }
    {
        // Never past the newest sound: noise only in the first half second, then nothing. A grain
        // that read ahead would wrap round to it 4 s later; frozen at 4 s, the legitimate reach is
        // at most 3 s back, all of it silence.
        for (const bool frozen : { false, true })
        {
            G p; p.mix = 1; p.pitch = 24; p.spread = 1; p.scale = px::GrainScale::off; p.sizeMs = 500; p.density = 40; p.position = 1; s = 1;
            if (frozen) p.freeze = false;
            const Run o = run (p, noise (0.1f, 0.5), 6.0, [&] (px::Granular& g, std::size_t i) { if (frozen && i == std::size_t (4.0 * kSr)) { G q = p; q.freeze = true; g.setParams (q); } });
            double late = 0; for (std::size_t i = std::size_t (4.0 * kSr); i < o.l.size(); ++i) late = std::max ({ late, double (std::fabs (o.l[i])), double (std::fabs (o.r[i])) });
            check (late == 0.0, std::string ("two octaves up, 500 ms, reaching a second back") + (frozen ? ", frozen" : "") + ": nothing read from before the newest sound");
        }
    }
    {
        // Mono: grains from one buffer share much; at full pan scatter it folds little.
        G p; p.mix = 1; p.density = 40; p.panSpread = 1; s = 1;
        const Run o = run (p, noise(), 8);
        double ll = 0, rr = 0, lr = 0, f = 0;
        for (std::size_t i = std::size_t (kSr); i < o.l.size(); ++i) { const double a = o.l[i], b = o.r[i]; ll += a * a; rr += b * b; lr += a * b; f += 0.25 * (a + b) * (a + b); }
        const double corr = lr / std::sqrt (ll * rr), fold = dB (f / (0.5 * (ll + rr)));
        check (std::fabs (dB (ll / rr)) < 0.5, "pan scatter 100%: as much left as right, " + num (dB (ll / rr)) + " dB between them");
        check (corr > 0.5 && fold > -1.5, "pan scatter 100%: correlation " + num (corr) + ", folds " + num (fold) + " dB");
        p.panSpread = 0; s = 1;
        const Run c = run (p, noise(), 3);
        bool same = true; for (std::size_t i = 0; i < c.l.size(); ++i) same = same && c.l[i] == c.r[i];
        check (same, "pan scatter 0: the two sides the same");
    }
    {
        // Bounded on its own, and bad numbers: from the sound and from the settings.
        G p; p.mix = 1; p.pitch = 24; p.spread = 1; p.scale = px::GrainScale::off; p.sizeMs = 500; p.density = 40; p.reverse = 0.5f; p.panSpread = 1; p.position = 1;
        s = 1;
        const Run loud = run (p, [] (std::size_t) { return std::pair<float, float> { 4.0f * rnd(), 4.0f * rnd() }; }, 4);
        const float inf = std::numeric_limits<float>::infinity(), nan = std::numeric_limits<float>::quiet_NaN();
        const Run bad = run (p, [&] (std::size_t i) { return std::pair<float, float> { i % 7 == 0 ? nan : i % 11 == 0 ? inf : 0.1f * rnd(), i % 13 == 0 ? -inf : 0.1f }; }, 3);
        double top = 0; bool finite = true;
        for (const Run* o : { &loud, &bad }) for (std::size_t i = 0; i < o->l.size(); ++i) { finite = finite && std::isfinite (o->l[i]) && std::isfinite (o->r[i]); top = std::max ({ top, double (std::fabs (o->l[i])), double (std::fabs (o->r[i])) }); }
        check (finite && top <= 1.0, std::string ("loud, and bad numbers in: ") + (finite ? "finite" : "NOT finite") + ", and at most " + num (top));
        G q; q.mix = 0.5f; G worse = q;
        worse.mix = nan; worse.sizeMs = inf; worse.density = -inf; worse.pitch = nan; worse.spread = nan; worse.position = nan; worse.panSpread = inf; worse.reverse = nan; worse.timing = nan;
        worse.scale = px::GrainScale (9); worse.shape = px::GrainShape (-3);
        s = 1; const Run a = run (q, noise(), 2);
        s = 1; const Run b = run (q, noise(), 2, [&] (px::Granular& g, std::size_t i) { if (i == 0) g.setParams (worse); });
        check (a.l == b.l && a.r == b.r, "bad settings leave each as it was");
        G big; big.mix = 7; big.sizeMs = 9000; big.density = 900; big.pitch = 90; big.spread = 5; big.position = 3; big.panSpread = 4; big.reverse = 2; big.timing = 6;
        G edge; edge.mix = 1; edge.sizeMs = 500; edge.density = 40; edge.pitch = 24; edge.spread = 1; edge.position = 1; edge.panSpread = 1; edge.reverse = 1; edge.timing = 1;
        s = 1; const Run c = run (big, noise(), 2);
        s = 1; const Run d = run (edge, noise(), 2);
        check (c.l == d.l && c.r == d.r, "settings past the ends are held at them");
    }
    {
        // The same every time, and again after reset.
        G p; p.mix = 0.8f; p.reverse = 0.4f; p.spread = 0.6f; p.timing = 1;
        s = 1; const Run a = run (p, noise(), 3);
        s = 1; const Run b = run (p, noise(), 3);
        px::Granular g; g.prepare (kSr); g.setParams (p); g.snap();
        s = 1; for (int i = 0; i < 48000; ++i) { const float v = 0.1f * rnd(); (void) g.process (v, v); }
        g.reset();
        s = 1; Run c { std::vector<float> (a.l.size()), std::vector<float> (a.l.size()) };
        for (std::size_t i = 0; i < a.l.size(); ++i) { const float v = 0.1f * rnd(); const auto y = g.process (v, v); c.l[i] = y.left; c.r[i] = y.right; }
        check (a.l == b.l && a.r == b.r && a.l == c.l && a.r == c.r, "the same every time, and after reset");
    }
    {
        // Turned up and down: no step. From 0, the cloud rises over 20 ms; back to 0, it falls and,
        // once its ramp is within 1e-9 (about 0.41 s), is exactly 0.
        G p; p.mix = 1; p.density = 40; s = 1;
        const Run o = run (G {}, tone (100), 3, [&] (px::Granular& g, std::size_t i) { if (i == std::size_t (kSr)) g.setParams (p); if (i == std::size_t (2 * kSr)) g.setParams (G {}); });
        double jump = 0; for (std::size_t i = std::size_t (kSr); i < std::size_t (2.2 * kSr); ++i) jump = std::max (jump, double (std::fabs (o.l[i] - o.l[i - 1])));
        bool zero = true; for (std::size_t i = std::size_t (2.5 * kSr); i < o.l.size(); ++i) zero = zero && o.l[i] == 0.0f && o.r[i] == 0.0f;
        check (jump < 0.05 && zero, "turned up and down: the largest step " + num (jump) + ", and after, exactly 0");
    }
    {
        // In the chain (D-90): a wet bus beside the rest, from the sound as it comes in.
        auto chain = [&] (px::Params p, double seconds, const In& in, const std::function<void (px::Chain&, std::size_t)>& at = {}) {
            px::Chain c; c.prepare (kSr, 480); c.setParams (p); c.snapSmoothers();
            const std::size_t n = std::size_t (seconds * kSr);
            Run o { std::vector<float> (n), std::vector<float> (n) };
            for (std::size_t i = 0; i < n; ++i) { const auto v = in (i); o.l[i] = v.first; o.r[i] = v.second; }
            for (std::size_t i = 0; i + 480 <= n; i += 480) { if (at) at (c, i); c.process (o.l.data() + i, o.r.data() + i, 480); }
            return o; };
        auto same = [] (const Run& a, const Run& b) { return a.l == b.l && a.r == b.r; };
        s = 1; std::vector<std::pair<float, float>> src (std::size_t (4 * kSr)); for (auto& v : src) { const float x = 0.1f * rnd(); v = { x, x }; }
        const In fixed = [&] (std::size_t i) { return i < src.size() ? src[i] : std::pair<float, float> { 0.0f, 0.0f }; };
        Run dry { std::vector<float> (src.size()), std::vector<float> (src.size()) };
        for (std::size_t i = 0; i < src.size(); ++i) { dry.l[i] = src[i].first; dry.r[i] = src[i].second; }
        px::Params off; off.grain.sizeMs = 300; off.grain.reverse = 1;
        check (same (chain (off, 4, fixed), dry), "in the chain, Mix 0, set otherwise: the sound to the bit");
        px::Params on; on.grain.mix = 1; on.grain.density = 40; on.grain.sizeMs = 500;
        const Run with = chain (on, 4, fixed);
        Run cloud = with; for (std::size_t i = 0; i < cloud.l.size(); ++i) { cloud.l[i] -= dry.l[i]; cloud.r[i] -= dry.r[i]; }
        const double heard = dB (power (cloud, 1, 4) / inP);
        check (std::fabs (heard) < 1.0, "on, at Land: the cloud beside the sound, " + num (heard) + " dB against it");
        px::Params wetless = on; wetless.mix = 0;
        check (same (chain (wetless, 4, fixed), dry), "Dry/Wet at 0: the cloud gone with the rest of the wet, the sound to the bit");
        // Under with the rest: at the bottom of the Axis the cloud is muffled with the sound.
        auto treble = [&] (const Run& o) { double e = 0, h[4] = { 0, 0, 0, 0 }; const double k = std::exp (-kTwoPi * 4000 / kSr);
            for (std::size_t i = std::size_t (kSr); i < o.l.size(); ++i) { double y = o.l[i]; for (double& z : h) { z = k * z + (1 - k) * y; y -= z; } e += y * y; }
            return dB (e / double (o.l.size() - std::size_t (kSr))); };
        px::Params under = on; under.axis = -1; px::Params plainUnder = under; plainUnder.grain.mix = 0;
        const double up = treble (with), down = treble (chain (under, 4, fixed)), bare = treble (chain (plainUnder, 4, fixed));
        check (up > down + 30 && down < bare + 3, "the cloud goes under with the sound: over 4 kHz " + num (up) + " dBFS at Land, " + num (down) + " at the bottom (" + num (bare) + " without it)");
        // Turned up from Land, where nothing ran: it plays the sound just heard, kept while idle.
        // Not kept, the buffer would be empty and the cloud silent.
        px::Params idle; Run late = chain (idle, 3, [&] (std::size_t i) { return i < std::size_t (2 * kSr) ? src[i] : std::pair<float, float> { 0.0f, 0.0f }; },
                                           [&] (px::Chain& c, std::size_t i) { if (i == std::size_t (2 * kSr)) c.setParams (on); });
        check (dB (power (late, 2.05, 2.5) / inP) > -30, "turned up after Land, the sound just before is in the cloud: " + num (dB (power (late, 2.05, 2.5) / inP)) + " dB");
        check (same (chain (on, 3, fixed), chain (on, 3, fixed)), "and in the chain the same every time");
    }
    std::printf ("%s\n", fails ? "GRANULAR: SOME CHECKS FAILED" : "GRANULAR: all passed");
    return fails ? 1 : 0;
}
