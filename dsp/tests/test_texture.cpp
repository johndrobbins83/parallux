// The texture field (D-83): what the page measured, with John's choices, at every rate.
// Off adds nothing; the level is what it says; the width, position, duck, gate and Follow do
// what they say; it holds itself under full scale; and it is the same every time.
#include "above/texture.h"
#include "chain.h"
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <functional>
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

using P = px::TextureParams;
using T = px::TextureType;
using B = px::TextureBand;
using In = std::function<float (double)>;
struct Run { std::vector<float> l, r; double rate; };

// A quiet sound under the duck's threshold keeps the gate open and changes nothing else.
static float quietSound (double) { return 0.002f; }

static Run run (P p, double seconds, double rate = 48000, In in = quietSound, px::Texture* keep = nullptr)
{
    px::Texture own, &t = keep ? *keep : own;
    t.prepare (rate); t.setParams (p); t.snap();
    Run o; o.rate = rate;
    const std::size_t n = std::size_t (seconds * rate);
    o.l.resize (n); o.r.resize (n);
    for (std::size_t i = 0; i < n; ++i) { const float x = in (double (i) / rate); const auto y = t.process (x, x); o.l[i] = y.left; o.r[i] = y.right; }
    return o;
}
struct Stats { double l, r, corr, fold, peak; };
static Stats stats (const Run& o, double from, double to)
{
    const std::size_t a = std::size_t (from * o.rate), b = std::min (o.l.size(), std::size_t (to * o.rate));
    double ll = 0, rr = 0, lr = 0, f = 0, pk = 0;
    for (std::size_t i = a; i < b; ++i)
    {
        const double L = o.l[i], R = o.r[i];
        ll += L * L; rr += R * R; lr += L * R; f += (L + R) * (L + R) / 4; pk = std::max ({ pk, std::fabs (L), std::fabs (R) });
    }
    const double n = double (b - a);
    return { dB (ll / n), dB (rr / n), lr / std::sqrt (std::max (ll * rr, 1e-300)), dB (f / ((ll + rr) / 2)), 20 * std::log10 (std::max (pk, 1e-30)) };
}
static P with (std::function<void (P&)> f) { P p; p.levelDb = -20; p.band = B::full; p.width = 1.0f; f (p); return p; }
static const char* name (T t) { const char* n[] = { "white", "pink", "air", "tape" }; return n[int (t)]; }
static const char* name (B b) { const char* n[] = { "follow", "low", "mid", "high", "full" }; return n[int (b)]; }

int main()
{
    {
        // Off: exactly nothing, whatever comes in.
        const Run o = run (P {}, 2, 48000, [] (double t) { return float (0.5 * std::sin (kTwoPi * 220 * t)); });
        bool zero = true; for (std::size_t i = 0; i < o.l.size(); ++i) zero = zero && o.l[i] == 0.0f && o.r[i] == 0.0f;
        check (zero, "off, the bed is exactly 0 in every sample");
        px::Texture t; t.prepare (48000); check (! t.active(), "and it says it does nothing");
        P p; p.levelDb = -60.6f; t.setParams (p); check (! t.active(), "the bottom of Level, under -60.5 dB, is off");
    }
    {
        // Level: 0 dB is -12 dBFS, so -20 dB is -32, for every source and band, at every rate.
        for (double rate : { 44100.0, 48000.0, 96000.0, 192000.0 })
            for (T type : { T::white, T::pink, T::air, T::tape })
            {
                // Tape drifts, by design; its level is the drift's middle, over a long run.
                const double secs = type == T::tape ? 24 : 8;
                double worst = 0; std::string all;
                for (B band : { B::full, B::low, B::mid, B::high })
                {
                    px::Texture t;
                    const Run o = run (with ([&] (P& p) { p.type = type; p.band = band; }), secs, rate, quietSound, &t);
                    const Stats s = stats (o, 1, secs);
                    // A band the source hardly reaches is lifted 24 dB at most, so it stays quieter.
                    const double want = band == B::full ? -32 : -32 + std::min (0.0, dB (t.share (type)[std::size_t (band) - 1]) + 24);
                    worst = std::max ({ worst, std::fabs (s.l - want), std::fabs (s.r - want) });
                    all += std::string (" ") + name (band) + " " + num (s.l) + "/" + num (s.r);
                }
                check (worst < (type == T::tape ? 0.6 : 0.4), std::string (name (type)) + " at " + num (rate) + ", -32 dBFS within " + num (worst) + " dB:" + all);
            }
    }
    {
        // The same pink at every rate, under 20 kHz: its shares of the three bands.
        px::Texture a, b; a.prepare (44100); b.prepare (192000);
        double worst = 0;
        for (T type : { T::white, T::pink, T::air, T::tape })
            for (std::size_t k = 0; k < 3; ++k) if (dB (a.share (type)[k]) > -20) worst = std::max (worst, std::fabs (dB (a.share (type)[k]) - dB (b.share (type)[k])));
        std::string all; for (T type : { T::white, T::pink, T::air, T::tape }) { all += std::string (" ") + name (type); for (std::size_t k = 0; k < 3; ++k) all += " " + num (dB (a.share (type)[k])) + "/" + num (dB (b.share (type)[k])); }
        check (worst < 0.3, "each source's share of the bands is the same at 44.1 and 192 kHz, within " + num (worst) + " dB:" + all);
        // Pink is pink: -3 dB an octave, from 20 Hz to 12.8 kHz, at every rate.
        for (double rate : { 44100.0, 192000.0 })
        {
            px::Texture t; t.prepare (rate);
            double off = 0;
            for (double hz = 20; hz <= 6400; hz *= 2) off = std::max (off, std::fabs (t.responseDb (T::pink, 2 * hz) - t.responseDb (T::pink, hz) + 3));
            check (off < 0.3, "pink at " + num (rate) + " falls 3 dB an octave from 20 Hz to 12.8 kHz, each octave within " + num (off) + " dB");
        }
    }
    {
        // Width, gentle (John): 0 one noise, 100% two that share nothing, 200% at -1/3; each ear the same.
        const double expect[] = { 1.0, 0.0, -0.218, -1.0 / 3 };
        int k = 0;
        for (float w : { 0.0f, 1.0f, 1.6f, 2.0f })
        {
            const Run o = run (with ([&] (P& p) { p.width = w; p.type = T::white; }), 6);
            const Stats s = stats (o, 0.5, 6);
            check (std::fabs (s.corr - expect[k]) < 0.03 && std::fabs (s.l + 32) < 0.3 && std::fabs (s.r + 32) < 0.3,
                   "width " + num (w * 100) + "%: correlation " + num (s.corr) + " (" + num (expect[k]) + "), mono fold " + num (s.fold) + " dB, each ear " + num (s.l) + "/" + num (s.r));
            ++k;
        }
    }
    {
        // Position, by the plugin's own stereo pan: centred is not panned at all; hard left is all left.
        const Run a = run (with ([] (P& p) { p.width = 1.6f; }), 1), b = run (with ([] (P& p) { p.width = 1.6f; p.pan = -1; }), 1);
        bool right = true; for (std::size_t i = 4800; i < b.r.size(); ++i) right = right && b.r[i] == 0.0f;
        const Stats s = stats (b, 0.5, 1);
        check (right && s.l > stats (a, 0.5, 1).l, "hard left: nothing on the right, the left louder (" + num (s.l) + " dBFS)");
        const Run c = run (with ([] (P& p) { p.width = 0; p.pan = 0.5f; }), 1);
        const Stats sc = stats (c, 0.5, 1);
        check (std::fabs (sc.corr - 1) < 1e-6 && sc.r > sc.l, "a narrow bed panned half right stays one sound, louder right: " + num (sc.l) + " / " + num (sc.r));
    }
    {
        // Held under full scale by itself, at the loudest, widest and hardest panned.
        double worst = -99; bool finite = true;
        for (T type : { T::white, T::pink, T::air, T::tape })
            for (float pan : { -1.0f, 1.0f })
            {
                const Run o = run (with ([&] (P& p) { p.type = type; p.levelDb = 0; p.width = 2; p.pan = pan; }), 6);
                for (std::size_t i = 0; i < o.l.size(); ++i) { finite = finite && px::isFinite (o.l[i]) && px::isFinite (o.r[i]); worst = std::max ({ worst, double (std::fabs (o.l[i])), double (std::fabs (o.r[i])) }); }
            }
        check (finite && worst <= 1.0, "at 0 dB, 200% and panned hard, the bed peaks at " + num (20 * std::log10 (worst)) + " dBFS, never past full scale");
    }
    {
        // The duck: a sound at -6 dBFS pushes the bed down 36 dB at 100%, 18 at 50%; back within 3 dB
        // of full 250 ms or so after the sound stops (John's quick release).
        for (float duck : { 0.5f, 1.0f })
        {
            const Run o = run (with ([&] (P& p) { p.duck = duck; }), 3, 48000, [] (double t) { return t < 1.5 ? float (0.5 * std::sin (kTwoPi * 440 * t)) : 0.0f; });
            const double under = stats (o, 0.5, 1.4).l;
            int back = -1;
            for (int ms = 0; ms < 1000 && back < 0; ms += 5) if (stats (o, 1.5 + ms / 1000.0, 1.5 + ms / 1000.0 + 0.01).l > -35) back = ms;
            check (std::fabs (under - (-32 - 36 * duck)) < 0.5 && back >= (duck < 1 ? 120 : 200) && back <= 330,
                   "duck " + num (duck * 100) + "%: under the sound " + num (under) + " dBFS, back within 3 dB after " + num (back) + " ms");
        }
        // A held note, down to 41 Hz and quiet, neither ripples the duck nor closes the gate.
        for (double hz : { 41.0, 100.0 })
            for (float amp : { 0.1f, 0.003f })
            {
                px::Texture t;
                P p = with ([] (P& q) { q.duck = 1; q.stopMs = 0; q.fadeMs = 0; });
                t.prepare (48000); t.setParams (p); t.snap();
                double lo = 99, hi = -99, gate = 1;
                for (int i = 0; i < 96000; ++i)
                {
                    const float x = float (amp * std::sin (kTwoPi * hz * i / 48000));
                    t.process (x, x);
                    if (i > 4800) { lo = std::min (lo, t.duckDb()); hi = std::max (hi, t.duckDb()); gate = std::min (gate, t.gate()); }
                }
                check (hi - lo < 0.1 && gate == 1.0, "a held " + num (hz) + " Hz at " + num (20 * std::log10 (amp)) + " dBFS: the duck moves " + num (hi - lo) + " dB, a hard stop never closes");
            }
    }
    {
        // The gate: never a sound, never a sample of bed. A note to 1 s, then nothing: where it ends.
        const Run none = run (with ([] (P&) {}), 2, 48000, [] (double) { return 0.0f; });
        bool zero = true; for (float v : none.l) zero = zero && v == 0.0f;
        check (zero, "no sound at all: the bed is exactly 0");
        struct E { float stop, fade; double lo, hi; };
        for (const E e : { E { 0, 0, 30, 90 }, E { 500, 0, 530, 590 }, E { 1500, 300, 1830, 1890 }, E { 0, 2000, 2030, 2090 } })
        {
            const Run o = run (with ([&] (P& p) { p.stopMs = e.stop; p.fadeMs = e.fade; }), 5, 48000, [] (double t) { return t < 1 ? float (0.1 * std::sin (kTwoPi * 220 * t)) : 0.0f; });
            std::size_t last = 0; for (std::size_t i = 0; i < o.l.size(); ++i) if (o.l[i] != 0.0f) last = i;
            const double after = (double (last) / 48000 - 1) * 1000;
            check (after >= e.lo && after <= e.hi, "Stop after " + num (e.stop) + " ms, Fade out " + num (e.fade) + " ms: the bed ends " + num (after) + " ms after the sound");
        }
        // A 2 s fade is half way down in level (-6 dB) half way through.
        const Run o = run (with ([] (P& p) { p.stopMs = 0; p.fadeMs = 2000; }), 4, 48000, [] (double t) { return t < 1 ? float (0.1 * std::sin (kTwoPi * 220 * t)) : 0.0f; });
        const double mid = stats (o, 2.04, 2.08).l - stats (o, 0.5, 0.95).l;
        check (std::fabs (mid + 6) < 1.5, "half way through a 2 s fade the bed is " + num (mid) + " dB down");
        // Gaps shorter than Stop after are filled; a hard stop empties them.
        for (float stop : { 0.0f, 1500.0f })
        {
            const Run g = run (with ([&] (P& p) { p.stopMs = stop; p.fadeMs = 0; }), 2, 48000, [] (double t) { return std::fmod (t, 0.5) < 0.3 ? float (0.1 * std::sin (kTwoPi * 220 * t)) : 0.0f; });
            const double gap = stats (g, 0.9, 0.99).l;
            check (stop > 0 ? std::fabs (gap + 32) < 1 : gap < -100, "Stop after " + num (stop) + " ms, in a 200 ms gap the bed is at " + num (gap) + " dBFS");
        }
        // Back with the sound in 20 ms.
        const Run b = run (with ([] (P& p) { p.stopMs = 0; p.fadeMs = 0; }), 2, 48000, [] (double t) { return t > 1 ? float (0.1 * std::sin (kTwoPi * 220 * t)) : 0.0f; });
        check (stats (b, 1.025, 1.9).l > -32.5 && stats (b, 0.5, 0.99).l < -200, "silent, then a sound: the bed comes in with it, full from 25 ms (" + num (stats (b, 0.5, 0.99).l) + " before, " + num (stats (b, 1.025, 1.9).l) + " after)");
    }
    {
        // Follow (John: the sound's balance): bass in, a bed in the low band; bright in, the high;
        // the level the same.
        struct F { const char* what; In in; std::size_t most; };
        for (const F f : { F { "80 Hz", [] (double t) { return float (0.3 * std::sin (kTwoPi * 80 * t)); }, 0 },
                           F { "6 kHz", [] (double t) { return float (0.3 * std::sin (kTwoPi * 6000 * t)); }, 2 },
                           F { "1 kHz", [] (double t) { return float (0.3 * std::sin (kTwoPi * 1000 * t)); }, 1 } })
        {
            px::Texture t;
            const Run o = run (with ([] (P& p) { p.band = B::follow; p.type = T::pink; }), 10, 48000, f.in, &t);
            const auto w = t.weights(); const auto& s = t.share (T::pink);
            double sh[3]; for (std::size_t k = 0; k < 3; ++k) sh[k] = w[k] * w[k] * s[k];
            const std::size_t top = std::size_t (std::max_element (sh, sh + 3) - sh);
            const Stats st = stats (o, 8, 10);
            check (top == f.most && dB (sh[f.most]) > -0.5 && std::fabs (st.l + 32) < 1.0,
                   std::string ("Follow, ") + f.what + " in: shares " + num (dB (sh[0])) + ", " + num (dB (sh[1])) + ", " + num (dB (sh[2])) + " dB, the bed at " + num (st.l) + " dBFS");
        }
    }
    {
        // Tape drifts: over 0.4 s windows its level moves, but no more than 1.5 dB from the middle.
        const Run o = run (with ([] (P& p) { p.type = T::tape; }), 24);
        double lo = 99, hi = -99;
        for (double t = 1; t + 0.2 < 24; t += 0.4) { const double v = stats (o, t, t + 0.2).l; lo = std::min (lo, v); hi = std::max (hi, v); }
        check (hi - lo > 1.0 && hi - lo < 3.6, "tape drifts: its level over 0.2 s spans " + num (hi - lo) + " dB");
        const Run w = run (with ([] (P& p) { p.type = T::white; }), 24);
        double l2 = 99, h2 = -99;
        for (double t = 1; t + 0.2 < 24; t += 0.4) { const double v = stats (w, t, t + 0.2).l; l2 = std::min (l2, v); h2 = std::max (h2, v); }
        check (h2 - l2 < 0.6, "white does not: " + num (h2 - l2) + " dB");
    }
    {
        // A change of source or band crosses over without a gap or a jump in level. Low-band noise
        // varies too much over 5 ms to judge by, so the crossings are judged on the high band and
        // full, where 5 ms of noise reads steadily, and a hundred changes are averaged.
        struct X { T fromType; B fromBand; T toType; B toBand; };
        for (const X x : { X { T::white, B::full, T::tape, B::high }, X { T::pink, B::high, T::air, B::full }, X { T::pink, B::mid, T::white, B::full } })
        {
            px::Texture t; P p = with ([&] (P& q) { q.type = x.fromType; q.band = x.fromBand; });
            t.prepare (48000); t.setParams (p); t.snap();
            std::vector<double> e (48, 0.0);   // 1 ms steps, from 8 ms before each change to 40 after
            bool finite = true;
            for (int k = 0; k < 100; ++k)
            {
                for (int i = 0; i < 4800 - 384; ++i) t.process (0.002f, 0.002f);
                for (int i = 0; i < 48 * 48; ++i)
                {
                    if (i == 384) { p.type = (k % 2) ? x.fromType : x.toType; p.band = (k % 2) ? x.fromBand : x.toBand; t.setParams (p); }
                    const float v = t.process (0.002f, 0.002f).left;
                    finite = finite && px::isFinite (v);
                    e[std::size_t (i / 48)] += double (v) * v / 48 / 100;
                }
            }
            double lo = 99, hi = -99; for (double v : e) { lo = std::min (lo, dB (v)); hi = std::max (hi, dB (v)); }
            check (finite && lo > -32 - 1.5 && hi < -32 + 1.5, std::string (name (x.fromType)) + " " + name (x.fromBand) + " to " + name (x.toType) + " " + name (x.toBand) + " and back: every 1 ms through the change " + num (lo) + " to " + num (hi) + " dBFS");
        }
        // A change takes 20 ms, not a sample.
        {
            px::Texture t; P p = with ([] (P&) {});
            t.prepare (48000); t.setParams (p); t.snap();
            for (int i = 0; i < 4800; ++i) t.process (0.002f, 0.002f);
            p.band = B::high; t.setParams (p);
            int n = 0; for (int i = 0; i < 4800; ++i) { t.process (0.002f, 0.002f); if (t.changing()) ++n; }
            check (n >= 950 && n <= 970, "a change of band crosses over " + num (n / 48.0) + " ms");
        }
    }
    {
        // A hard stop is 5 ms, not a sample: no click.
        px::Texture t; P p = with ([] (P& q) { q.stopMs = 0; q.fadeMs = 0; });
        t.prepare (48000); t.setParams (p); t.snap();
        int n = 0;
        for (int i = 0; i < 96000; ++i) { t.process (i < 48000 ? 0.1f : 0.0f, i < 48000 ? 0.1f : 0.0f); if (i > 48000 && t.gate() > 0 && t.gate() < 1) ++n; }
        check (n >= 235 && n <= 245, "a hard stop takes " + num (n / 48.0) + " ms");
    }
    {
        // Moved crossovers move the bands, and their levels are worked out again.
        for (B band : { B::low, B::high })
        {
            const Run o = run (with ([&] (P& p) { p.band = band; p.type = T::pink; p.lowMid = 400; p.midHigh = 8000; }), 8);
            const Stats s = stats (o, 1, 8);
            check (std::fabs (s.l + 32) < 0.4 && std::fabs (s.r + 32) < 0.4, std::string ("crossovers at 400 Hz and 8 kHz, pink ") + name (band) + " at " + num (s.l) + "/" + num (s.r) + " dBFS");
        }
    }
    {
        // Bad numbers in the sound while it follows it.
        px::Texture t; P p = with ([] (P& q) { q.band = B::follow; q.duck = 0.5f; });
        t.prepare (48000); t.setParams (p); t.snap();
        const float nan = std::nanf (""), inf = INFINITY;
        Run o; o.rate = 48000; bool ok = true;
        for (int i = 0; i < 96000; ++i)
        {
            const float x = i < 48000 && i % 5 == 0 ? (i % 2 ? nan : inf) : float (0.05 * std::sin (kTwoPi * 300 * i / 48000.0));
            const auto y = t.process (x, x); ok = ok && px::isFinite (y.left) && px::isFinite (y.right);
            o.l.push_back (y.left); o.r.push_back (y.right);
        }
        const Stats s = stats (o, 1.5, 2);
        check (ok && s.l > -60 && s.l < -20, "bad numbers in while it follows: every sample finite, and after them the bed still there (" + num (s.l) + " dBFS)");
        // And Follow still hears the sound: a 300 Hz tone puts the bed in the middle band, at its level.
        const auto w = t.weights(); const auto& sh = t.share (T::pink);
        double total = 0, mid = w[1] * w[1] * sh[1]; for (std::size_t k = 0; k < 3; ++k) total += w[k] * w[k] * sh[k];
        check (std::fabs (dB (total)) < 1 && dB (mid / total) > -1, "and Follow still follows: the middle band " + num (dB (mid / total)) + " dB of a bed " + num (dB (total)) + " dB from its level");
    }
    {
        // The same every time, and two of them alike.
        const P p = with ([] (P& q) { q.type = T::tape; q.band = B::follow; q.width = 1.6f; q.duck = 0.4f; });
        const In in = [] (double t) { return float (0.2 * std::sin (kTwoPi * 110 * t) * (std::fmod (t, 1.0) < 0.6)); };
        const Run a = run (p, 4, 48000, in), b = run (p, 4, 48000, in);
        bool same = true; for (std::size_t i = 0; i < a.l.size(); ++i) same = same && a.l[i] == b.l[i] && a.r[i] == b.r[i];
        check (same, "two renders are the same to the bit");
        px::Texture t; t.prepare (48000); t.setParams (p); t.snap();
        for (int i = 0; i < 48000; ++i) t.process (in (i / 48000.0), in (i / 48000.0));
        t.reset();
        bool again = true;
        for (std::size_t i = 0; i < 48000; ++i) { const float x = in (double (i) / 48000); const auto y = t.process (x, x); again = again && y.left == a.l[i]; }
        check (again, "and reset starts it again exactly");
    }
    {
        // Bad numbers: in the sound or in the settings.
        px::Texture t; P p = with ([] (P&) {});
        t.prepare (48000); t.setParams (p); t.snap();
        const float nan = std::nanf (""), inf = INFINITY;
        P bad = p; bad.levelDb = nan; bad.width = inf; bad.pan = nan; bad.duck = nan; bad.stopMs = nan; bad.fadeMs = inf; bad.lowMid = nan; bad.midHigh = inf;
        bad.type = px::TextureType (7); bad.band = px::TextureBand (-1);
        t.setParams (bad);
        bool ok = true;
        for (int i = 0; i < 48000; ++i) { const auto y = t.process (i % 7 == 0 ? nan : (i % 11 == 0 ? inf : 0.002f), 0.002f); ok = ok && px::isFinite (y.left) && px::isFinite (y.right) && std::fabs (y.left) <= 1; }
        check (ok, "bad numbers in and in the settings: every sample finite and bounded, the settings as they were");
        Run after; after.rate = 48000;
        for (int i = 0; i < 96000; ++i) { const auto y = t.process (0.002f, 0.002f); after.l.push_back (y.left); after.r.push_back (y.right); }
        const Stats s = stats (after, 0.5, 2);
        check (std::fabs (s.l + 32) < 0.4, "and the level still -32 dBFS (" + num (s.l) + ")");
    }

    {
        // In the chain (D-84): a wet bus beside the rest, keyed from the sound as it comes in.
        const double sr = 48000;
        auto chain = [&] (px::Params p, double seconds, std::function<float (std::size_t)> in) {
            px::Chain c; c.prepare (sr, 480); c.setParams (p); c.snapSmoothers();
            Run o; o.rate = sr; const std::size_t n = std::size_t (seconds * sr); o.l.resize (n); o.r.resize (n);
            for (std::size_t i = 0; i < n; ++i) o.l[i] = o.r[i] = in (i);
            for (std::size_t at = 0; at + 480 <= n; at += 480) c.process (o.l.data() + at, o.r.data() + at, 480);
            return o; };
        auto tone = [&] (double hz, double till) { return [=] (std::size_t i) { return i < std::size_t (till * sr) ? float (0.002 * std::sin (kTwoPi * hz * double (i) / sr)) : 0.0f; }; };
        auto minus = [] (Run a, const Run& b) { for (std::size_t i = 0; i < a.l.size(); ++i) { a.l[i] -= b.l[i]; a.r[i] -= b.r[i]; } return a; };
        // What went in, kept: worked out again beside the comparison, -ffast-math may round it otherwise.
        std::vector<float> sent (std::size_t (3 * sr)); { const std::function<float (std::size_t)> in = tone (1000, 9); for (std::size_t i = 0; i < sent.size(); ++i) sent[i] = in (i); }
        auto fromSent = [&] (std::size_t i) { return sent[i]; };
        px::Params off; const Run dry = chain (off, 3, fromSent);
        bool same = true; for (std::size_t i = 0; i < dry.l.size(); ++i) same = same && dry.l[i] == sent[i] && dry.r[i] == sent[i];
        check (same, "in the chain, off: the sound to the bit");
        px::Params on; on.texture.levelDb = -20; on.texture.band = B::full; on.texture.width = 1.0f;
        const Run bed = minus (chain (on, 3, tone (1000, 9)), dry);
        const Stats s = stats (bed, 1, 3);
        check (std::fabs (s.l + 32) < 0.5 && std::fabs (s.r + 32) < 0.5 && std::fabs (s.corr) < 0.05, "on, at Land: the bed beside the sound at " + num (s.l) + "/" + num (s.r) + " dBFS, correlation " + num (s.corr));
        px::Params dryMix = on; dryMix.mix = 0;
        const Run m = chain (dryMix, 2, fromSent);
        bool exact = true; for (std::size_t i = 0; i < m.l.size(); ++i) exact = exact && m.l[i] == sent[i] && m.r[i] == m.l[i];
        check (exact, "Dry/Wet at 0: the bed gone with the rest of the wet, the sound to the bit");
        const Run stops = chain (on, 3, tone (1000, 0.5));
        double after = 0; for (std::size_t i = std::size_t (2.4 * sr); i < stops.l.size(); ++i) after = std::max ({ after, double (std::fabs (stops.l[i])), double (std::fabs (stops.r[i])) });
        check (after == 0.0, "the sound stops at 0.5 s: from 2.4 s, after Stop after and Fade out, not a sample of bed");
        // Under with the rest: Air at the bottom of the Axis is muffled with the sound.
        auto treble = [&] (const Run& o) { double e = 0, h[4] = { 0, 0, 0, 0 }; const double k = std::exp (-kTwoPi * 4000 / sr);
            for (std::size_t i = std::size_t (1 * sr); i < o.l.size(); ++i) { double y = o.l[i]; for (double& z : h) { z = k * z + (1 - k) * y; y -= z; } e += y * y; }
            return dB (e / double (o.l.size() - std::size_t (sr))); };
        px::Params air = on; air.texture.type = T::air; px::Params under = air; under.axis = -1;
        const double up = treble (chain (air, 3, tone (100, 9))), down = treble (chain (under, 3, tone (100, 9)));
        const double none = treble (chain (off, 3, tone (100, 9)));
        check (up > none + 30 && down < up - 30, "Air goes under with the sound: over 4 kHz " + num (up) + " dBFS at Land (" + num (none) + " without it), " + num (down) + " at the bottom");
        const Run again = chain (on, 3, tone (1000, 9)), once = chain (on, 3, tone (1000, 9));
        check (again.l == once.l && again.r == once.r, "and in the chain the same every time");
    }

    std::printf ("\n%s\n", fails ? "SOME CHECKS FAILED" : "all checks pass");
    return fails ? 1 : 0;
}
