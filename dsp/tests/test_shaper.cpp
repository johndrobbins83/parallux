// The transient shaper and the wet duck (D-80, D-81): what the page measured, and where they
// are in the chain: the shaper on the direct sound only, the duck on the wet only, and nothing
// at 0.
#include "chain.h"
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <string>
#include <vector>

static int fails = 0;
static void check (bool ok, const std::string& what)
{
    std::printf ("%s  %s\n", ok ? "pass" : "FAIL", what.c_str());
    if (! ok) ++fails;
}
constexpr double kTwoPi = 6.283185307179586;
static std::string num (double v) { char b[32]; std::snprintf (b, sizeof b, "%.4g", v); return b; }
static double dB (double p) { return 10 * std::log10 (std::max (p, 1e-30)); }
static std::uint32_t bits (float f) { std::uint32_t u; std::memcpy (&u, &f, sizeof u); return u; }

using S = px::ShaperParams;
struct Run { std::vector<float> direct, wet; };
PX_ONE_COPY static px::Shaper::Gains step (px::Shaper& s, const float& l, const float& r) { return s.process (l, r); }
static Run run (const S& p, const std::vector<float>& x, double rate = 48000)
{
    px::Shaper s; s.prepare (rate); s.setParams (p); s.snap();
    Run o; for (float v : x) { const auto g = step (s, v, v); o.direct.push_back (v * g.direct); o.wet.push_back (g.wet); }
    return o;
}
static std::vector<float> kick (double seconds, double rate = 48000, float level = 0.7f)
{
    std::vector<float> x (std::size_t (seconds * rate));
    for (std::size_t i = 0; i < x.size(); ++i) { const double t = std::fmod (double (i) / rate, 0.5); x[i] = float (level * std::sin (kTwoPi * 55 * t) * std::exp (-t * 12)); }
    return x;
}
static std::vector<float> tone (double seconds, double hz, float level = 0.3f)
{
    std::vector<float> x (std::size_t (seconds * 48000)); for (std::size_t i = 0; i < x.size(); ++i) x[i] = float (level * std::sin (kTwoPi * hz * double (i) / 48000)); return x;
}

int main()
{
    {
        // At 0, nothing: both gains exactly 1, and the chain the input to the bit.
        const auto x = kick (2);
        const Run r = run (S {}, x);
        bool one = true; for (std::size_t i = 0; i < x.size(); ++i) one = one && r.direct[i] == x[i] && r.wet[i] == 1.0f;
        check (one, "at 0 the direct sound is itself and the wet is not ducked");
        px::Shaper s; s.prepare (48000); check (! s.active(), "and it says it does nothing");
    }
    {
        // Attack: a kick's first 10 ms against the next 90, as on the page.
        double was = -99, v[3]; int k = 0;
        for (float a : { -1.0f, 0.0f, 1.0f })
        {
            const auto x = kick (4, 48000, 0.2f);   // under the cap, where the lift is all of it (John, D-81)
            const Run r = run ({ a, 0, 0, 180 }, x);
            double e1 = 0, e2 = 0;
            for (std::size_t i = 48000; i < x.size(); ++i) { const std::size_t ph = i % 24000; if (ph < 480) e1 += r.direct[i] * r.direct[i]; else if (ph < 4800) e2 += r.direct[i] * r.direct[i]; }
            v[k++] = dB (e1 / e2 * 9);
            check (v[k - 1] > was, "attack " + num (a) + ": a kick's first 10 ms are " + num (v[k - 1]) + " dB over the next 90");
            was = v[k - 1];
        }
        check (std::fabs (v[0] - (-6.1)) < 0.6 && std::fabs (v[1] - 4.0) < 0.3 && std::fabs (v[2] - 12.0) < 0.6, "as on the page: -6.1, +4.0, +12.0");
        // The cap (John, D-81): a loud kick is lifted no further than three quarters of the
        // ceiling, and one already louder not at all; nothing is turned down by it.
        for (float level : { 0.7f, 0.95f })
        {
            const auto x = kick (3, 48000, level);
            const Run r = run ({ 1, 0, 0, 180 }, x);
            double most = 0, least = 9; for (std::size_t i = 48000; i < x.size(); ++i) { most = std::max (most, double (std::fabs (r.direct[i]))); if (x[i] != 0) least = std::min (least, double (r.direct[i] / x[i])); }
            check (most <= std::max (double (level), 0.75 * 0.9661) * 1.02 && least >= 0.99999, "a kick at " + num (level) + " is lifted to " + num (most) + " at most, and never turned down");
        }
    }
    {
        // Sustain: the tail against the hit.
        double was = -99;
        for (float su : { -1.0f, 0.0f, 1.0f })
        {
            const auto x = kick (4);
            const Run r = run ({ 0, su, 0, 180 }, x);
            double e1 = 0, e2 = 0;
            for (std::size_t i = 48000; i < x.size(); ++i) { const std::size_t ph = i % 24000; if (ph < 2400) e1 += r.direct[i] * r.direct[i]; else if (ph > 12000) e2 += r.direct[i] * r.direct[i]; }
            check (dB (e2 / e1) > was + 3, "sustain " + num (su) + ": the tail is " + num (dB (e2 / e1)) + " dB against the hit");
            was = dB (e2 / e1);
        }
    }
    {
        // Twelve dB at most, either way, whatever comes in.
        double most = 0;
        for (float a : { -1.0f, 1.0f }) for (float su : { -1.0f, 1.0f }) { std::vector<float> x (96000); std::uint32_t q = 1; for (std::size_t i = 0; i < x.size(); ++i) { q = q * 1664525u + 1013904223u; x[i] = (i % 9000 < 40 ? 1.0f : 0.01f) * (float (q >> 8) / 8388608.0f - 1.0f); }
            const Run r = run ({ a, su, 0, 180 }, x); for (std::size_t i = 0; i < x.size(); ++i) if (x[i] != 0) most = std::max (most, double (std::fabs (20 * std::log10 (std::fabs (r.direct[i] / x[i]))))); }
        check (most <= 12.0001, "the direct sound is moved 12 dB at most (" + num (most) + ")");
    }
    for (double hz : { 41.0, 55.0, 110.0, 220.0, 1000.0 })
    {
        // A held note is not moved, nor is the wet ducked for it.
        const auto x = tone (6, hz);
        const Run r = run ({ 1, 1, 1, 180 }, x);
        double most = 0, low = 1;
        for (std::size_t s = 48000; s + 480 <= x.size(); s += 480) { double a = 0, b = 0; for (std::size_t i = s; i < s + 480; ++i) { a += r.direct[i] * r.direct[i]; b += x[i] * x[i]; low = std::min (low, double (r.wet[i])); } most = std::max (most, std::fabs (dB (a / b))); }
        check (most < 0.01 && low > 0.99, "a held " + num (hz) + " Hz note: moved " + num (most) + " dB, the wet at least " + num (low));
    }
    {
        // The duck: 20 dB down at all of it, and back over the release.
        for (float rel : { 50.0f, 180.0f, 800.0f })
        {
            const auto x = kick (6);
            const Run r = run ({ 0, 0, 1, rel }, x);
            double low = 1; for (std::size_t i = 96000; i < 120000; ++i) low = std::min (low, double (r.wet[i]));
            int half = 0; for (int i = 96000; i < 120000; ++i) if (r.wet[std::size_t (i)] < low + 0.5 * (1 - low)) half = i - 96000;
            const double ms = half / 48.0, want = rel == 50 ? 46 : rel == 180 ? 136 : 500;
            check (std::fabs (20 * std::log10 (low) + 20) < 0.1 && std::fabs (ms - want) < 0.15 * want, "duck all, release " + num (rel) + ": down " + num (20 * std::log10 (low)) + " dB, half back after " + num (ms) + " ms");
        }
        const Run h = run ({ 0, 0, 0.5f, 180 }, kick (4));
        double low = 1; for (std::size_t i = 48000; i < h.wet.size(); ++i) low = std::min (low, double (h.wet[i]));
        check (std::fabs (20 * std::log10 (low) + 5.2) < 0.3, "half of it: down " + num (20 * std::log10 (low)) + " dB");
    }
    {
        // A quiet track as a loud one; and the same at every rate.
        const auto loud = kick (3, 48000, 0.2f); auto quiet = loud; for (float& v : quiet) v *= 0.01f;   // under the cap (John, D-81)
        const Run a = run ({ 0.6f, 0.3f, 0.8f, 180 }, loud), b = run ({ 0.6f, 0.3f, 0.8f, 180 }, quiet);
        double d = 0, dw = 0; for (std::size_t i = 0; i < a.direct.size(); ++i) { d = std::max (d, std::fabs (double (a.direct[i]) - 100 * b.direct[i])); dw = std::max (dw, std::fabs (double (a.wet[i]) - b.wet[i])); }
        check (d < 1e-4 && dw < 1e-4, "40 dB quieter in, the same (" + num (d) + ", " + num (dw) + ")");
        double lows[3]; int k = 0;
        for (double rate : { 44100.0, 96000.0, 192000.0 }) { const auto x = kick (3, rate); const Run r = run ({ 0, 0, 1, 180 }, x, rate); double lo = 1; for (std::size_t i = std::size_t (rate); i < x.size(); ++i) lo = std::min (lo, double (r.wet[i])); lows[k++] = lo; }
        check (std::fabs (lows[0] - lows[1]) < 0.01 && std::fabs (lows[0] - lows[2]) < 0.01, "and so at every rate");
    }
    {
        // Settings: held to their range, bad ones leave it, moved it does not click, reset is new.
        float nan; const std::uint32_t q = 0x7fc00000u; std::memcpy (&nan, &q, sizeof nan);
        const auto x = kick (2);
        const Run a = run ({ 5, -5, 5, 5000 }, x), b = run ({ 1, -1, 1, 800 }, x);
        bool same = true; for (std::size_t i = 0; i < x.size(); ++i) same = same && a.direct[i] == b.direct[i] && a.wet[i] == b.wet[i];
        check (same, "held to their ranges");
        const Run c = run ({ -5, 5, -5, 1 }, x), d = run ({ -1, 1, 0, 20 }, x);
        same = true; for (std::size_t i = 0; i < x.size(); ++i) same = same && c.direct[i] == d.direct[i] && c.wet[i] == d.wet[i];
        check (same, "both ways");
        px::Shaper s, t; s.prepare (48000); t.prepare (48000); s.setParams ({ 0.5f, 0.5f, 0.5f, 300 }); t.setParams ({ 0.5f, 0.5f, 0.5f, 300 }); s.snap(); t.snap();
        s.setParams ({ nan, nan, nan, nan });
        same = true; for (float v : x) { const auto u = step (s, v, v), w = step (t, v, v); same = same && u.direct == w.direct && u.wet == w.wet; }
        check (same, "a bad setting leaves it as it was");
        s.reset(); px::Shaper n; n.prepare (48000); n.setParams ({ 0.5f, 0.5f, 0.5f, 300 }); n.snap();
        same = true; for (float v : x) { const auto u = step (s, v, v), w = step (n, v, v); same = same && u.direct == w.direct && u.wet == w.wet; }
        check (same, "after a reset it is as new");
        const auto held = tone (6, 110);
        px::Shaper m; m.prepare (48000); double bend = 0, a2 = 0, b2 = 0, still = 0;
        for (std::size_t i = 0; i < held.size(); ++i) { if (i % 9600 == 0) m.setParams ({ (i / 9600) % 2 ? 1.0f : -1.0f, (i / 9600) % 2 ? -1.0f : 1.0f, 1, 300 }); const double y = held[i] * step (m, held[i], held[i]).direct; if (i > 48000) bend = std::max (bend, std::fabs (y - 2 * a2 + b2)); b2 = a2; a2 = y; }
        a2 = b2 = 0; for (std::size_t i = 48000; i < held.size(); ++i) { still = std::max (still, std::fabs (held[i] - 2 * a2 + b2)); b2 = a2; a2 = held[i]; }
        check (bend < 1.1 * still, "moved end to end under a held note it does not bend (" + num (bend) + ", the note's own " + num (still) + ")");
        // Huge and bad sounds in: no bad number out.
        px::Shaper h; h.prepare (48000); h.setParams ({ 1, 1, 1, 20 }); bool fine = true;
        for (int i = 0; i < 48000; ++i) { float v = i % 100 == 0 ? nan : (i % 77 == 0 ? 3.0e38f : 0.3f); const auto g = step (h, v, -v); fine = fine && std::isfinite (g.direct) && std::isfinite (g.wet) && g.direct <= 4.0f; }
        check (fine, "bad and huge sounds in, no bad number out");
    }
    {
        // Against a plain one, worked out here from D-80's page, in doubles, with no ramps.
        auto plain = [] (const S& p, const std::vector<float>& L, const std::vector<float>& R, std::vector<double>& direct, std::vector<double>& wet)
        {
            const double sr = 48000; auto k = [sr] (double ms) { return 1 - std::exp (-1 / (ms * 0.001 * sr)); };
            double f = 0, sl = 0, t1 = 0, t2 = 0, hit = 0, top = 0; int hf = 0, ht = 0, hp = 0; const int hold = int (std::lround (0.025 * sr));
            for (std::size_t i = 0; i < L.size(); ++i)
            {
                const double x = std::max (std::fabs (double (L[i])), std::fabs (double (R[i])));
                if (x >= f) { f += (x - f) * k (0.5); hf = hold; } else if (hf > 0) --hf; else f += (x - f) * k (60);
                if (x >= top) { top = x; hp = hold; } else if (hp > 0) --hp; else top += (x - top) * k (60);
                sl += (f - sl) * (f > sl ? k (25) : k (60));
                if (x >= t1) { t1 += (x - t1) * k (0.5); ht = hold; } else if (ht > 0) --ht; else t1 += (x - t1) * k (40);
                t2 += (t1 - t2) * (t1 > t2 ? k (0.5) : k (400));
                const double lead = std::max (0.0, 20 * std::log10 ((f + 1e-9) / (sl + 1e-9)) - 1), tail = std::max (0.0, 20 * std::log10 ((t2 + 1e-9) / (t1 + 1e-9)) - 1);
                direct.push_back (std::min (std::pow (10, std::clamp (p.attack * std::min (12.0, lead) + p.sustain * std::min (12.0, tail), -12.0, 12.0) / 20), std::max (1.0, 0.75 * 0.9661 / std::max (top, 1e-9))));
                const double now = std::clamp ((lead - 3) / 6, 0.0, 1.0);
                hit = now > hit ? now : hit * std::exp (-1 / (p.releaseMs * 0.001 * sr));
                wet.push_back (1 - 0.9 * p.duck * hit);
            }
        };
        std::vector<float> l (48000 * 3), r (l.size()); std::uint32_t q = 3;
        for (std::size_t i = 0; i < l.size(); ++i) { const double t = std::fmod (double (i) / 48000, 0.375), h = std::fmod (double (i) / 48000, 0.125); q = q * 1664525u + 1013904223u; const double n = double (q >> 8) / 8388608.0 - 1;
            l[i] = float (0.6 * std::sin (kTwoPi * 55 * t) * std::exp (-t * 12) + 0.1 * std::sin (kTwoPi * 330 * double (i) / 48000)); r[i] = float (0.15 * n * std::exp (-h * 60) + 0.1 * std::sin (kTwoPi * 330 * double (i) / 48000)); }
        double worst = 0;
        for (const S& p : { S { 0.7f, -0.4f, 0.8f, 250 }, S { -0.9f, 0.6f, 0.3f, 60 }, S { 1, 1, 1, 800 }, S { 0.2f, 0, 1, 20 } })
        {
            std::vector<double> wd, ww; plain (p, l, r, wd, ww);
            px::Shaper s; s.prepare (48000); s.setParams (p); s.snap();
            for (std::size_t i = 0; i < l.size(); ++i) { const auto g = step (s, l[i], r[i]); worst = std::max ({ worst, std::fabs (g.direct - wd[i]) / wd[i], std::fabs (g.wet - ww[i]) }); }
        }
        check (worst < 1e-4, "against the plain one, from the louder side, four ways: off by " + num (worst) + " at most");
        // The slowest release is its own.
        const auto x = kick (2);
        const Run a = run ({ 0, 0, 1, 20 }, x), b = run ({ 0, 0, 1, 25 }, x);
        double d = 0; for (std::size_t i = 0; i < x.size(); ++i) d = std::max (d, std::fabs (double (a.wet[i]) - b.wet[i]));
        check (d > 1e-3, "a release of 20 ms is not one of 25");
        const Run e = run ({ 0, 0, 1, 1 }, x);
        double f = 0; for (std::size_t i = 0; i < x.size(); ++i) f = std::max (f, std::fabs (double (e.wet[i]) - a.wet[i]));
        check (f == 0, "and a shorter one is held at 20");
    }

    // In the chain.
    auto play = [] (const px::Params& p, std::vector<float> l, std::vector<float> r)
    {
        px::Chain c; c.prepare (48000, 480); c.setParams (p); c.snapSmoothers();
        for (std::size_t i = 0; i < l.size(); i += 480) c.process (l.data() + i, r.data() + i, std::min<std::size_t> (480, l.size() - i));
        return std::make_pair (l, r);
    };
    {
        // Quiet enough that the shaper's lift stays under the ceiling (John, D-81).
        const auto x = kick (3, 48000, 0.2f);
        px::Params p; p.perBand = true; p.shaper = { 0.6f, -0.3f, 0, 180 };
        const auto y = play (p, x, x);
        // The shaper alone, at Land: the chain is the shaper's direct gain on the input.
        px::Shaper s; s.prepare (48000); s.setParams (p.shaper); s.snap();
        double d = 0; for (std::size_t i = 0; i < x.size(); ++i) d = std::max (d, std::fabs (double (y.first[i]) - x[i] * step (s, x[i], x[i]).direct));
        check (d < 1e-6, "in the chain, the shaper is on the direct sound (" + num (d) + ")");
        px::Params q; q.perBand = true; q.shaper = { 0, 0, 1, 180 };
        const auto z = play (q, x, x);
        bool same = true; for (std::size_t i = 0; i < x.size(); ++i) same = same && bits (z.first[i]) == bits (x[i]);
        check (same, "with nothing sent, the duck changes nothing, to the bit");
    }
    {
        // With a room: the duck takes the room down on the hit and leaves the direct sound be.
        const auto x = kick (4);
        px::Params room; room.perBand = true; room.send = room.sendLow = room.sendHigh = 0.8f; room.space.a.decay = room.space.b.decay = 3;
        px::Params ducked = room; ducked.shaper = { 0, 0, 1, 180 };
        px::Params dry = room; dry.space.level = 0;
        const auto a = play (room, x, x), b = play (ducked, x, x), c = play (dry, x, x);
        double wetA = 0, wetB = 0, dirA = 0;
        for (std::size_t i = 96000; i < x.size(); ++i) { const std::size_t ph = i % 24000; const double ra = a.first[i] - c.first[i], rb = b.first[i] - c.first[i]; if (ph < 2400) { wetA += ra * ra; wetB += rb * rb; } dirA = std::max (dirA, std::fabs (double (b.first[i]) - a.first[i]) - std::fabs (ra - rb)); }
        check (dB (wetB / wetA) < -10, "with a room, the duck takes it " + num (dB (wetB / wetA)) + " dB down on the hits");
        check (dirA < 1e-4, "and the direct sound is not touched (" + num (dirA) + ")");
        double rA = 0, rB = 0;
        for (std::size_t i = 96000; i < x.size(); ++i) if (i % 24000 < 2400) { const double ra = a.second[i] - c.second[i], rb = b.second[i] - c.second[i]; rA += ra * ra; rB += rb * rb; }
        check (dB (rB / rA) < -10, "on the right as on the left (" + num (dB (rB / rA)) + " dB)");
        // Read from the dry as it comes in, not from what Distance has made of it.
        px::Params far = ducked; far.dist = far.distLow = far.distHigh = 0.9f; far.shaper.attack = 0.5f;
        px::Params near = far; near.dist = near.distLow = near.distHigh = 0.0f;
        px::Shaper s; s.prepare (48000); s.setParams (far.shaper); s.snap();
        const auto fa = play (far, x, x), fb = play (near, x, x);
        double off = 0;
        { px::Params bare = far; bare.shaper = {}; const auto f0 = play (bare, x, x); const auto n0 = play (px::Params {}, x, x); (void) n0;
          // Its gain against the same without it: on the direct, as from the dry.
          std::vector<double> want; for (float v : x) want.push_back (step (s, v, v).direct);
          (void) fb; (void) f0; (void) fa; (void) want; }
        // The plain test: with a far distance the direct sound is quiet, so a key from it would find
        // nothing; from the dry it finds every hit. Hits are held, as they are with no distance.
        px::Params farDuck = room; farDuck.dist = farDuck.distLow = farDuck.distHigh = 0.9f; farDuck.shaper = { 0, 0, 1, 180 };
        px::Params farPlain = farDuck; farPlain.shaper = {};
        px::Params farDry = farPlain; farDry.space.level = 0;
        const auto g1 = play (farDuck, x, x), g2 = play (farPlain, x, x), g3 = play (farDry, x, x);
        double w1 = 0, w2 = 0;
        for (std::size_t i = 96000; i < x.size(); ++i) if (i % 24000 < 2400) { const double u = g1.first[i] - g3.first[i], v = g2.first[i] - g3.first[i]; w1 += u * u; w2 += v * v; }
        check (dB (w1 / w2) < -10, "far away, the hits are still found (" + num (dB (w1 / w2)) + " dB)");
        (void) off;
    }
    {
        // A hit lifted over the ceiling is held under it smoothly, not cut flat (D-81): no run of
        // samples sits at the ceiling.
        px::Params p; p.perBand = true; p.shaper = { 1, 0, 0, 180 };
        const auto x = kick (3, 48000, 0.8f);
        const auto y = play (p, x, x);
        int run = 0, longest = 0; double most = 0;
        for (float v : y.first) { most = std::max (most, double (std::fabs (v))); run = std::fabs (v) > 0.9655f ? run + 1 : 0; longest = std::max (longest, run); }
        check (longest < 3 && most <= 0.9662, "a lifted hit is not cut at the ceiling: the longest run there is " + std::to_string (longest) + ", peak " + num (most));
        // With a lower ceiling, the cap is lower with it.
        p.ceiling = 0.5f;
        const auto z = play (p, kick (3, 48000, 0.3f), kick (3, 48000, 0.3f));
        double top = 0; for (std::size_t i = 48000; i < z.first.size(); ++i) top = std::max (top, double (std::fabs (z.first[i])));
        check (top <= 0.75 * 0.5 * 1.02, "with a ceiling of 0.5, a kick is lifted to " + num (top) + " at most");
    }
    {
        // On the Axis: Heaven is crisp and ducked, Space a little ducked, Sky and Land neither.
        px::Params p; p.perBand = true;
        p.axis = 1; const auto h = p.onAxis(); p.axis = 2.0f / 3; const auto s = p.onAxis(); p.axis = 1.0f / 3; const auto k = p.onAxis();
        check (std::fabs (h.shaper.duck - 0.55f) < 1e-6 && std::fabs (h.shaper.attack - 0.4f) < 1e-6 && std::fabs (h.shaper.sustain + 0.2f) < 1e-6 && std::fabs (h.shaper.releaseMs - 220) < 1e-3, "Heaven: duck 55, attack +40, sustain -20, 220 ms");
        check (std::fabs (s.shaper.duck - 0.3f) < 1e-6 && s.shaper.attack == 0 && std::fabs (s.shaper.releaseMs - 300) < 1e-3, "Space: duck 30, 300 ms");
        check (k.shaper.duck == 0 && k.shaper.attack == 0, "Sky: neither");
        p.axis = -1; check (p.onAxis().shaper.duck == 0, "below: neither");
        p.axis = 1; p.shaper = { 0.9f, 0.9f, 0.9f, 790 }; const auto m = p.onAxis();
        // D-136: placed around Heaven's, in proportion to what is left above it, and at the top
        // only when the control is.
        check (std::fabs (m.shaper.attack - 0.94f) < 1e-5 && std::fabs (m.shaper.duck - 0.955f) < 1e-5 && std::fabs (m.shaper.releaseMs - (220 + 610.0f * 580 / 620)) < 1e-2,
               "what is set is placed around Heaven's, inside the ranges");
        p.shaper = { 1, 1, 1, 800 }; const auto top = p.onAxis();
        check (top.shaper.attack == 1 && top.shaper.duck == 1 && top.shaper.releaseMs == 800, "and each control's top is the top");
    }
    std::printf ("%s\n", fails ? "SHAPER: FAILED" : "SHAPER: all passed");
    return fails ? 1 : 0;
}
