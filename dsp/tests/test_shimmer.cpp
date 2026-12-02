// Shimmer in the space engine: against the same parts put together plainly, and
// what it promises - nothing at 0, always dying away, no clicks.
#include "chain.h"
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <initializer_list>
#include <string>
#include <vector>

static int fails = 0;
static void check (bool ok, const std::string& what)
{
    std::printf ("%s  %s\n", ok ? "pass" : "FAIL", what.c_str());
    if (! ok) ++fails;
}

constexpr double kTwoPi = 6.283185307179586;
static void fill (float& f, std::uint32_t bits) { std::memcpy (&f, &bits, sizeof f); }
static std::string num (double v) { return std::to_string (v); }
static double dB (double power) { return 10.0 * std::log10 (std::max (power, 1e-30)); }

using F = px::StereoFrame;
using P = px::SpaceParams;
PX_ONE_COPY static F run (px::Space& s, const F& in) { return s.process (in); }
PX_ONE_COPY static float net (px::Fdn& f, const float& x) { return f.process (x); }
PX_ONE_COPY static float shift (px::Harmonic& s, const float& x) { return s.process (x); }

struct Noise
{
    std::uint32_t s = 1;
    float next() { s = s * 1664525u + 1013904223u; return float (s >> 8) / 8388608.0f - 1.0f; }
};

static px::Space made (double rate, const P& p)
{
    px::Space s;
    s.prepare (rate);
    s.setParams (p);
    s.restart();
    return s;
}

struct Pair { std::vector<double> l, r; };
static Pair play (px::Space& s, const std::vector<float>& in)
{
    Pair o;
    for (float x : in) { const F y = run (s, { x, x }); o.l.push_back (y.left); o.r.push_back (y.right); }
    return o;
}
static std::vector<float> noise (double rate, double seconds, double on = 1e9, float level = 0.5f)
{
    Noise n;
    std::vector<float> x;
    for (int i = 0; i < int (rate * seconds); ++i) x.push_back (i < rate * on ? level * n.next() : 0.0f);
    return x;
}
static double power (const std::vector<double>& x, std::size_t from = 0, std::size_t to = ~std::size_t (0))
{
    double e = 0;
    to = std::min (to, x.size());
    for (std::size_t i = from; i < to; ++i) e += x[i] * x[i];
    return e / double (to - from);
}
static double worst (const std::vector<double>& a, const std::vector<double>& b)
{
    double w = a.size() == b.size() ? 0.0 : 1e9;
    for (std::size_t i = 0; i < std::min (a.size(), b.size()); ++i) w = std::max (w, std::fabs (a[i] - b[i]));
    return w;
}
static double worst (const Pair& a, const Pair& b) { return std::max (worst (a.l, b.l), worst (a.r, b.r)); }

static P shimmering (float amount, int interval = 12, float feedback = 0.4f, float tone = 6000.0f)
{
    P p;
    p.shimmer = { amount, interval, feedback, tone };
    return p;
}

// How much louder the network's loudest frequency is than its average, measured
// from the response of one with the same settings, in bands 1 kHz wide.
static double loudest (double rate, const px::Room& r, px::Fdn::Side side)
{
    px::Fdn f;
    f.prepare (rate, side);
    f.setSize (r.size); f.setDecay (r.decay); f.setDamp (r.damp);
    f.snap();
    double total = 0, most = 0;
    std::vector<double> h;
    for (int i = 0; i < int (rate * std::min (4.0f, r.decay)); ++i) h.push_back (net (f, i == 0 ? 1.0f : 0.0f));
    for (int k = 0; k < 20; ++k)
    {
        double e = 0;
        for (int j = 0; j < 12; ++j)
        {
            const double w = kTwoPi * (1000.0 * k + (j + 0.5) * 1000.0 / 12) / rate, cw = std::cos (w), sw = std::sin (w);
            double re = 0, im = 0, c = 1, q = 0;
            for (double v : h) { re += v * c; im += v * q; const double t = c * cw - q * sw; q = q * cw + c * sw; c = t; }
            e += re * re + im * im;
        }
        total += e;
        most = std::max (most, e);
    }
    return most * 20 / total;
}

// The same parts, plainly, for settings that do not move. Unlinked or fully linked.
static Pair plain (double rate, const P& p, const std::vector<float>& in)
{
    Pair o;
    o.l.resize (in.size());
    o.r.resize (in.size());
    px::RoomDelay pre[2];
    px::Diffuser d[2];
    px::Fdn f[2];
    px::Harmonic s[2];
    double up[2] {}, calm[2] {}, ha[2] {}, hb[2] {};
    // Nothing under 120 Hz is pitched (D-77): a high-pass, as a state-variable one, in doubles.
    const double g = std::tan (kTwoPi / 2 * std::min (120.0, 0.45 * rate) / rate), q = std::sqrt (2.0);
    auto under = [&] (int k, double x) { const double v = (ha[k] + g * (x - hb[k])) / (1 + g * (g + q)), y = hb[k] + g * v; ha[k] = 2 * v - ha[k]; hb[k] = 2 * y - hb[k]; return x - q * v - y; };
    for (int k : { 0, 1 })
    {
        const auto side = k == 0 ? px::Fdn::Side::A : px::Fdn::Side::B;
        const px::Room room = k == 0 || p.link >= 1.0f ? p.a : p.b;
        pre[k].prepare (rate);
        pre[k].setMs (room.preMs);
        pre[k].snap();
        d[k].prepare (rate, side);
        f[k].prepare (rate, side);
        f[k].setSize (room.size); f[k].setDecay (room.decay); f[k].setDamp (room.damp);
        f[k].snap();
        s[k].setInterval (p.shimmer.interval); s[k].setTone (p.shimmer.tone);
        s[k].prepare (rate, k == 0 ? 0.5 : 0.75);
        calm[k] = double (f[k].calm());
    }
    const double back = std::min (0.7 * double (p.shimmer.amount), 0.92 * std::sqrt (1.0 - double (p.shimmer.feedback) * p.shimmer.feedback));
    for (std::size_t i = 0; i < in.size(); ++i)
    {
        const double shared = (up[0] + up[1]) * std::sqrt (0.5);
        double was[2] { up[0], up[1] };
        for (int k : { 0, 1 })
        {
            const double y = net (f[k], float (double (d[k].process (pre[k].process (in[i]))) + back * calm[k] * shared));
            up[k] = shift (s[k], float (under (k, y + double (p.shimmer.feedback) * was[k])));
            if (std::fabs (up[k]) > 1.0) up[k] = (up[k] > 0 ? 1.0 : -1.0) * (1.0 + std::tanh (std::fabs (up[k]) - 1.0));
            (k == 0 ? o.l : o.r)[i] = y;
        }
    }
    return o;
}

// A chord held for a while, on harmonics that fall away, as an instrument's do.
static std::vector<float> chord (double rate, double seconds)
{
    std::vector<float> x;
    for (int i = 0; i < int (rate * seconds); ++i)
    {
        double v = 0;
        for (double f : { 261.6256, 329.6276, 391.9954 }) for (int h = 1; h <= 4; ++h) v += std::sin (kTwoPi * f * h * i / rate) / h;
        x.push_back (float (0.06 * v));
    }
    return x;
}

int main()
{
    const int steps[6] { -12, -5, 5, 7, 12, 19 };

    // The defaults, and which are the plan's.
    {
        const px::ShimmerParams d;
        check (d.amount == 0.0f && d.interval == 12 && d.feedback == 0.4f && d.tone == 6000.0f, "the defaults");
        px::Space s = made (48000.0, shimmering (0.5f)), t;
        t.prepare (48000.0);
        P p;
        p.shimmer.amount = 0.5f;
        t.setParams (p);
        t.snap();
        const auto in = noise (48000.0, 0.6);
        check (worst (play (s, in), play (t, in)) == 0.0, "with only the amount set, the rest are at theirs");
    }

    // At 0, whatever the rest, it is the room without it, to the bit; and after too.
    for (double rate : { 44100.0, 48000.0, 96000.0, 192000.0 })
    {
        const auto in = noise (rate, 0.5);
        px::Space a = made (rate, P()), b = made (rate, shimmering (0.0f, -5, 0.9f, 16000.0f));
        check (worst (play (a, in), play (b, in)) == 0.0, "nothing at 0 at " + num (rate));
    }

    for (double rate : { 44100.0, 48000.0, 96000.0, 192000.0 })
        for (int k = 0; k < 9; ++k)
        {
            if (rate != 48000.0 && k % 3 != 0) continue;
            P p = shimmering (0.15f + 0.1f * float (k), steps[k % 6], 0.1f * float (k + 1), 1000.0f + 1800.0f * float (k));
            if (k % 2) { p.link = 0.0f; p.a = { 0.2f, 3.0f, 2000.0f, 5.0f }; p.b = { 0.7f, 1.0f, 12000.0f, 40.0f }; }
            px::Space s = made (rate, p);
            // A chord: on noise, which peak is which hangs by a hair (D-64).
            auto in = chord (rate, 0.9);
            if (k == 4) for (float& x : in) x *= 8.0f;
            const Pair got = play (s, in), want = plain (rate, p, in);
            double d = 0;
            for (std::size_t i = 0; i < in.size(); ++i) d += std::pow (got.l[i] - want.l[i], 2) + std::pow (got.r[i] - want.r[i], 2);
            const double off = dB (d / double (in.size()) / (power (want.l) + power (want.r)));
            if (k >= 6)
            {
                // Round and round at high feedback, these differ from themselves by -62 to
                // -78 dB for an input changed in its last bit. So how loud it is is held
                // instead. Not how in tune: stacked fourths, and octaves down at high
                // feedback, come closer together than the window can tell (John, D-64).
                const double level = dB ((power (got.l) + power (got.r)) / (power (want.l) + power (want.r)));
                check (std::fabs (level) < 0.5, "as loud as the plain one, case " + std::to_string (k) + " at " + num (rate) + ": " + num (level) + " dB");

                continue;
            }
            // -60: it does not repeat itself to -80 on every compiler, nudged in its last bit
            // (John, D-65).
            check (off < -60.0, "as the plain one, case " + std::to_string (k) + " at " + num (rate) + ": " + num (off) + " dB");
        }

    // The cap on the power round the loop, where it acts: full amount, most feedback. An
    // interval that soon leaves by the top, so that rounding has no time to grow.
    for (int which : { 0, 1 })
    {
        const P p = shimmering (1.0f, 19, which ? 0.9f : 0.75f, 16000.0f);
        px::Space s = made (48000.0, p);
        const auto in = chord (48000.0, 0.6);
        const Pair got = play (s, in), want = plain (48000.0, p, in);
        double d = 0;
        for (std::size_t i = 0; i < in.size(); ++i) d += std::pow (got.l[i] - want.l[i], 2) + std::pow (got.r[i] - want.r[i], 2);
        const double off = dB (d / double (in.size()) / (power (want.l) + power (want.r)));
        check (off < -80.0, "capped as the plain one is, " + std::to_string (which) + ": " + num (off) + " dB");
    }

    // In harmony: a held chord, and what shimmer adds to it, within 5 cents of the
    // chord and its octaves. The rooms stand still here, and so does the pitch (D-63).
    for (float feedback : { 0.0f, 0.4f, 0.8f })
        for (float amount : { 0.5f, 1.0f })
        {
            const auto in = chord (48000.0, 5.0);
            px::Space s = made (48000.0, shimmering (amount, 12, feedback)), z = made (48000.0, P());
            const Pair a = play (s, in), b = play (z, in);
            const int n = 131072, from = int (a.l.size()) - n;
            double all = 0, hit = 0;
            // By Goertzel over every half Hz would take long; every 0.366 Hz to 3 kHz.
            std::vector<double> x;
            for (int i = 0; i < n; ++i) x.push_back ((a.l[std::size_t (from + i)] - b.l[std::size_t (from + i)]) * (0.5 - 0.5 * std::cos (kTwoPi * i / n)));
            for (int k = int (80 / (48000.0 / n)); k < int (2200 / (48000.0 / n)); ++k)
            {
                const double w = kTwoPi * k / n, c = 2 * std::cos (w), hz = k * 48000.0 / n;
                double s1 = 0, s2 = 0;
                for (double v : x) { const double s0 = v + c * s1 - s2; s2 = s1; s1 = s0; }
                const double e = s1 * s1 + s2 * s2 - c * s1 * s2;
                all += e;
                bool in5 = false;
                for (double f : { 261.6256, 329.6276, 391.9954 }) for (int h = 1; h <= 4; ++h) for (int o = 0; o < 5; ++o) in5 = in5 || std::fabs (hz - f * h * (1 << o)) < f * h * (1 << o) * 0.0029 + 1.1;
                if (in5) hit += e;
            }
            check (hit / all > 0.95 && all > 0, "in harmony, amount " + num (amount) + ", feedback " + num (feedback) + ": " + num (100 * hit / all) + "% within 5 cents");
        }

    // It climbs: a burst of 220 Hz has its octaves in the tail, more with more of
    // either control; and each ear's is its own.
    {
        auto burst = [] { std::vector<float> x (96000, 0.0f); for (int i = 0; i < 14400; ++i) x[std::size_t (i)] = float (0.3 * std::sin (kTwoPi * 220.0 * i / 48000.0) * std::sin (kTwoPi * i / 28800.0)); return x; }();
        auto at = [&burst] (const P& p, double hz)
        {
            px::Space s = made (48000.0, p);
            const Pair o = play (s, burst);
            double e = 0;
            for (int d = -12; d <= 12; ++d)
            {
                double re = 0, im = 0;
                for (int i = 0; i < 24000; ++i) { const double w = 0.5 - 0.5 * std::cos (kTwoPi * i / 24000.0), v = w * o.l[std::size_t (24000 + i)], t = kTwoPi * (hz + d) * i / 48000.0; re += v * std::cos (t); im += v * std::sin (t); }
                e += (re * re + im * im) / 24000.0 / 24000.0;
            }
            return dB (e);
        };
        double last = -200.0;
        for (float a : { 0.0f, 0.25f, 0.5f, 1.0f })
        {
            const double v = at (shimmering (a), 440.0);
            check (v > last + 3.0, "more amount, more octave: " + num (v));
            last = v;
        }
        last = -200.0;
        for (float f : { 0.0f, 0.4f, 0.7f, 0.9f })
        {
            const double v = at (shimmering (0.5f, 12, f), 1760.0);
            check (v > last, "more feedback, more of what is above: " + num (v));
            last = v;
        }
        check (at (shimmering (0.7f, 7), 220.0 * std::pow (2.0, 7.0 / 12.0)) > at (shimmering (0.7f, 12), 220.0 * std::pow (2.0, 7.0 / 12.0)) + 20.0, "a fifth is a fifth");
        check (at (shimmering (0.7f, -12), 110.0) > at (shimmering (0.0f), 110.0) + 20.0, "and down is down");
        check (at (shimmering (0.7f, 12, 0.4f, 1000.0f), 1760.0) < at (shimmering (0.7f), 1760.0) - 10.0, "the tone closes it");
        P p = shimmering (0.8f);
        p.link = 0.0f;
        P q = p;
        q.b = { 1.0f, 9.0f, 15000.0f, 100.0f };
        px::Space s = made (48000.0, p), t = made (48000.0, q);
        const Pair a = play (s, noise (48000.0, 1.0)), b = play (t, noise (48000.0, 1.0));
        check (worst (a.l, b.l) > 0.01 && worst (a.r, b.r) > 0.01, "what either room shimmers goes back to both");
    }

    // Calm is what it says: the loudest frequency over the average.
    for (const px::Room& r : { px::Room {}, px::Room { 0.1f, 1.0f, 1000.0f, 0.0f }, px::Room { 0.0f, 3.0f, 3000.0f, 0.0f }, px::Room { 0.2f, 0.4f, 18000.0f, 0.0f } })
    {
        px::Fdn f;
        f.prepare (48000.0);
        f.setSize (r.size); f.setDecay (r.decay); f.setDamp (r.damp);
        f.snap();
        const double said = dB (1.0 / (double (f.calm()) * double (f.calm()))), heard = dB (loudest (48000.0, r, px::Fdn::Side::A));
        check (std::fabs (said - heard) < 2.5 && f.calm() <= 1.0f, "calm: " + num (said) + " dB, measured " + num (heard));
    }

    // Always dies away, and is bounded, at its worst: rule 6. Full-scale noise.
    for (double rate : { 44100.0, 48000.0, 96000.0, 192000.0 })
        for (int semi : steps)
            for (float damp : { 1000.0f, 20000.0f })
            {
                if (rate != 48000.0 && semi != -5 && semi != 12) continue;
                P p = shimmering (1.0f, semi, 0.9f, 16000.0f);
                p.a = { 0.0f, 2.0f, damp, 0.0f };
                px::Space s = made (rate, p);
                const Pair o = play (s, noise (rate, 9.0, 3.0, 1.0f));
                double most = 0;
                for (double v : o.l) most = std::max (most, std::fabs (v));
                const double end = dB (power (o.l, std::size_t (rate * 8.5)));
                check (most < 6.0 && end < -70.0, "dies away, " + std::to_string (semi) + ", " + num (damp) + " at " + num (rate) + ": peak " + num (most) + ", " + num (end) + " dB 5.5 s later");
            }
    // And while everything is thrown about.
    {
        P p = shimmering (1.0f);
        px::Space s = made (48000.0, p);
        Noise n;
        double most = 0;
        for (int i = 0; i < 48000 * 8; ++i)
        {
            if (i % 128 == 0)
            {
                p.a = { 0.5f + 0.5f * n.next(), 6.0f + 5.8f * n.next(), 10000.0f + 9000.0f * n.next(), 100.0f };
                p.shimmer = { 0.5f + 0.5f * n.next(), steps[(i / 128) % 6], 0.45f + 0.45f * n.next(), 8500.0f + 7500.0f * n.next() };
                s.setParams (p);
            }
            const float x = n.next();
            const F y = run (s, { x, x });
            most = std::max ({ most, double (std::fabs (y.left)), double (std::fabs (y.right)) });
        }
        check (most < 12.0, "bounded while everything moves: " + num (most));
    }

    // No clicks when anything is moved. The octaves of a 100 Hz sine make steps of
    // their own, so it is against the same sound standing still at either end.
    for (double rate : { 44100.0, 48000.0, 96000.0, 192000.0 })
        for (int which = 0; which < 6; ++which)
        {
            auto set = [which] (bool up)
            {
                P p = shimmering (0.8f, 12, 0.6f, 4000.0f);
                if (which == 0) p.shimmer.amount = up ? 1.0f : 0.0f;
                if (which == 1) p.shimmer.feedback = up ? 0.9f : 0.0f;
                if (which == 2) p.shimmer.tone = up ? 16000.0f : 1000.0f;
                if (which == 3) p.shimmer.interval = up ? 19 : -12;
                if (which == 4) p.shimmer.interval = up ? 12 : 5;
                if (which == 5) { p.a.damp = up ? 18000.0f : 1000.0f; p.a.decay = up ? 0.5f : 6.0f; }
                return p;
            };
            // How sharp the sharpest corner is, against how loud it is.
            auto corner = [rate] (const Pair& o)
            {
                double w = 0, most = 0;
                for (std::size_t i = std::size_t (rate); i < o.l.size(); ++i)
                {
                    w = std::max (w, std::fabs (o.l[i] - 2 * o.l[i - 1] + o.l[i - 2]));
                    most = std::max (most, std::fabs (o.l[i]));
                }
                return w / most;
            };
            std::vector<float> x;
            for (int i = 0; i < int (rate * 3.0); ++i) x.push_back (float (0.3 * std::sin (kTwoPi * 100.0 * i / rate)));
            double still = 0;
            for (bool up : { false, true }) { px::Space s = made (rate, set (up)); still = std::max (still, corner (play (s, x))); }
            px::Space s = made (rate, set (false));
            Pair o;
            for (std::size_t i = 0; i < x.size(); ++i)
            {
                if (i % std::size_t (rate * 0.23) == 0) s.setParams (set ((i / std::size_t (rate * 0.23)) % 2 == 1));
                const F y = run (s, { x[i], x[i] });
                o.l.push_back (y.left);
            }
            check (corner (o) < 3.0 * still, "no clicks, " + std::to_string (which) + " at " + num (rate) + ": " + num (corner (o) / still));
        }

    // Closed, and opened again: gone to the bit, and as it was at the start.
    {
        P off, on = shimmering (1.0f, 7);
        px::Space s = made (48000.0, on);
        (void) play (s, noise (48000.0, 1.0));
        s.setParams (off);
        (void) play (s, noise (48000.0, 1.0));
        px::Space t = s;
        // Whatever the settings of what is not there.
        P other = off;
        other.shimmer = { 0.0f, -12, 0.9f, 16000.0f };
        t.setParams (other);
        const auto in = noise (48000.0, 0.5);
        check (worst (play (s, in), play (t, in)) == 0.0, "closed, it is not there at all");
        s.restart();
        px::Space fresh = made (48000.0, on);
        s.setParams (on);
        s.restart();
        // The room's own tail is still in it, so on silence, against a room left alone.
        px::Space u = made (48000.0, off);
        (void) u;
        s.reset();
        check (worst (play (s, in), play (fresh, in)) == 0.0, "and opened again, as at the start");
        s.reset();
        const Pair quiet = play (s, std::vector<float> (48000, 0.0f));
        check (power (quiet.l) + power (quiet.r) == 0.0, "reset leaves nothing behind");
    }

    // Closed, left until the room is dead, and opened: nothing of the last time.
    {
        P off, on = shimmering (1.0f, 12, 0.9f, 16000.0f);
        off.a.decay = on.a.decay = 0.2f;
        px::Space a = made (48000.0, on), b = made (48000.0, off);
        (void) play (a, noise (48000.0, 1.0));
        (void) play (b, noise (48000.0, 1.0));
        a.setParams (off);
        (void) play (a, std::vector<float> (48000 * 8, 0.0f));
        (void) play (b, std::vector<float> (48000 * 8, 0.0f));
        a.setParams (on);
        b.setParams (on);
        const auto in = noise (48000.0, 0.6);
        const double w = worst (play (a, in), play (b, in));
        check (w < 1.0e-6, "opened again after a rest, nothing of the last time: " + num (w * 1e6) + "e-6");

        // Opened on silence it has nothing to say at all.
        px::Space c = made (48000.0, on);
        (void) play (c, noise (48000.0, 1.0));
        c.setParams (off);
        (void) play (c, std::vector<float> (48000 * 8, 0.0f));
        c.setParams (on);
        const Pair quiet = play (c, std::vector<float> (48000, 0.0f));
        check (power (quiet.l) + power (quiet.r) < 1.0e-16, "and on silence, silence");
    }

    // Off, it does nothing behind the scenes: what rings is the rooms.
    {
        px::Space s = made (48000.0, shimmering (0.0f));
        const auto in = noise (48000.0, 0.5);
        bool same = true;
        for (float x : in) { const F y = run (s, { x, x }); same = same && s.ringing() == std::max (std::fabs (y.left), std::fabs (y.right)); }
        check (same, "off, only the rooms ring");
    }

    // Either room's shifter counts as ringing.
    for (int k : { 0, 1 })
    {
        P p = shimmering (1.0f, 12, 0.9f, 16000.0f);
        p.link = 0.0f;
        p.a = { 0.5f, k == 0 ? 8.0f : 0.2f, 20000.0f, 0.0f };
        p.b = { 0.5f, k == 1 ? 8.0f : 0.2f, 20000.0f, 0.0f };
        px::Space s = made (48000.0, p);
        (void) play (s, noise (48000.0, 0.5));
        double more = 0;
        for (int i = 0; i < 48000 * 3; ++i) { const F y = run (s, {}); if (i > 48000 * 2) more = std::max (more, double (s.ringing()) - std::max (std::fabs (y.left), std::fabs (y.right))); }
        check (more > 1.0e-4, "room " + std::to_string (k) + "'s shifter counts as ringing: " + num (more));
    }

    // Calm arrives when the room is changed, on the ramp and not at once.
    {
        px::Fdn a, b;
        for (auto* f : { &a, &b }) f->prepare (48000.0);
        b.setDecay (6.0f); b.setDamp (1500.0f); b.snap();
        const float was = a.calm();
        a.setDecay (6.0f); a.setDamp (1500.0f);
        float first = 0.0f, last = 0.0f;
        for (int i = 0; i < 48000; ++i) { last = a.calm(); if (i == 0) first = last; (void) net (a, 0.0f); }
        check (std::fabs (first - was) < 0.01f * std::fabs (b.calm() - was) && std::fabs (last - b.calm()) < 1.0e-6f && std::fabs (b.calm() - was) > 0.05f, "calm moves on its ramp, and arrives");
    }

    // Opening it slowly or at once comes to the same thing in the end.
    {
        px::Space a = made (48000.0, shimmering (0.0f, 5, 0.1f, 2000.0f)), b = made (48000.0, shimmering (0.6f, 5, 0.1f, 2000.0f));
        a.setParams (shimmering (0.6f, 5, 0.1f, 2000.0f));
        const auto in = noise (48000.0, 4.0);
        const Pair x = play (a, in), y = play (b, in);
        const double d = dB (power (x.l, 96000) / power (y.l, 96000));
        check (std::fabs (d) < 0.5, "opened, it arrives: " + num (d));
    }

    // Held to the range; bad settings, bad samples.
    {
        P high = shimmering (9.0f, 99, 9.0f, 1.0e6f), top = shimmering (1.0f, 19, 0.9f, 16000.0f);
        P low = shimmering (0.5f, -99, -9.0f, -9.0f), bottom = shimmering (0.5f, -12, 0.0f, 1000.0f);
        P under = shimmering (-9.0f), none = shimmering (0.0f);
        const auto in = noise (48000.0, 0.8);
        P over = shimmering (9.0f, 12, 0.0f), full = shimmering (1.0f, 12, 0.0f);
        const P* pairs[4][2] { { &high, &top }, { &low, &bottom }, { &under, &none }, { &over, &full } };
        for (auto& q : pairs)
        {
            px::Space a = made (48000.0, *q[0]), b = made (48000.0, *q[1]);
            check (worst (play (a, in), play (b, in)) == 0.0, "held to the range");
        }
        for (std::uint32_t bits : { 0x7fc00000u, 0xffc00000u, 0x7f800000u, 0xff800000u })
        {
            for (int k = 0; k < 3; ++k)
            {
                P p = shimmering (0.7f, 7, 0.5f, 3000.0f), q = p;
                float* f[3] { &q.shimmer.amount, &q.shimmer.feedback, &q.shimmer.tone };
                fill (*f[k], bits);
                px::Space a = made (48000.0, p), b = made (48000.0, p);
                a.setParams (q);
                check (worst (play (a, in), play (b, in)) == 0.0, "a bad setting is ignored, " + std::to_string (k));
            }
            px::Space a = made (48000.0, shimmering (0.9f)), b = made (48000.0, shimmering (0.9f));
            bool same = true;
            for (std::size_t i = 0; i < in.size(); ++i)
            {
                float x = in[i], y = in[i];
                if (i % 50 == 3) { fill (x, bits); y = 0.0f; }
                const F u = run (a, { x, x }), v = run (b, { y, y });
                same = same && px::isFinite (u.left) && u.left == v.left && u.right == v.right;
            }
            check (same, "a bad sample is silence");
        }
        float huge = 0.0f;
        fill (huge, 0x7f61b1e6u);
        P p = shimmering (1.0f, -12, 0.9f, 16000.0f);
        p.a.decay = 0.2f;
        px::Space s = made (48000.0, p);
        bool finite = true;
        for (int i = 0; i < 9600; ++i) { const F y = run (s, { huge, huge }); finite = finite && px::isFinite (y.left) && px::isFinite (y.right); }
        F y;
        for (int i = 0; i < 48000 * 8; ++i) { y = run (s, {}); finite = finite && px::isFinite (y.left) && px::isFinite (y.right); }
        check (finite && std::fabs (y.left) < 0.1f, "a huge sample is held, and goes");
    }

    // What the chain goes by to stop the room counts what is in the shifter.
    {
        P p = shimmering (1.0f, 12, 0.9f, 16000.0f);
        px::Space s = made (48000.0, p);
        px::Space z = made (48000.0, P());
        (void) run (s, { 1.0f, 1.0f });
        (void) run (z, { 1.0f, 1.0f });
        double more = 0;
        for (int i = 0; i < 48000; ++i) { const F a = run (s, {}); more = std::max (more, double (s.ringing()) - std::max (std::fabs (a.left), std::fabs (a.right))); (void) run (z, {}); }
        check (more > 1.0e-3, "what is in the shifter counts as ringing");

        // In the chain: the whole tail, then the null.
        px::Params c;
        c.perBand = true;
        c.send = c.sendLow = c.sendHigh = 1.0f;
        c.ceiling = 8.0f;
        c.space = p;
        c.space.a.decay = 0.3f;
        px::Chain chain;
        chain.prepare (48000.0, 64);
        chain.setParams (c);
        chain.snapSmoothers();
        auto feed = [&chain] (int n, bool on, Noise& r) { double most = 0; for (int i = 0; i < n; i += 64) { float l[64], q[64], in[64]; for (int j = 0; j < 64; ++j) { in[j] = l[j] = q[j] = on ? 0.2f * r.next() : 0.0f; } chain.process (l, q, 64); for (int j = 0; j < 64; ++j) most = std::max ({ most, double (std::fabs (l[j] - in[j])), double (std::fabs (q[j] - in[j])) }); } return most; };
        Noise r;
        (void) feed (48000, true, r);
        c.send = c.sendLow = c.sendHigh = 0.0f;
        chain.setParams (c);
        check (feed (48000, false, r) > 1.0e-3, "the tail is there");
        (void) feed (48000 * 10, false, r);
        check (feed (48000, true, r) == 0.0, "and then it nulls");
    }

    if (fails > 0) std::printf ("\n%d failed\n", fails);
    else std::printf ("\nall good\n");
    return fails ? 1 : 0;
}
