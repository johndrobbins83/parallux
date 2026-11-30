// The space engine, against a plain one worked out here from the same network, and
// against what it promises: nothing from nothing, a fold the width does not move,
// each ear its own room, no clicks.
#include "above/space.h"
#include <algorithm>
#include <cmath>
#include <complex>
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
// Bad numbers are made from their bits and only passed on by reference (D-29).
static void fill (float& f, std::uint32_t bits) { std::memcpy (&f, &bits, sizeof f); }
static std::string num (double v) { return std::to_string (v); }
static double dB (double power) { return 10.0 * std::log10 (std::max (power, 1e-30)); }

using F = px::StereoFrame;
using P = px::SpaceParams;

struct Noise
{
    std::uint32_t s = 1;
    float next() { s = s * 1664525u + 1013904223u; return float (s >> 8) / 8388608.0f - 1.0f; }
};

// One copy of the code for every call, so that two can be compared to the bit.
PX_ONE_COPY static F run (px::Space& s, const F& in) { return s.process (in); }
PX_ONE_COPY static float net (px::Fdn& f, const float& x) { return f.process (x); }

static px::Space made (double rate, const P& p)
{
    px::Space s;
    s.prepare (rate);
    s.setParams (p);
    s.snap();
    return s;
}

struct Pair { std::vector<double> l, r; };
static Pair play (px::Space& s, const std::vector<F>& in)
{
    Pair o;
    for (const F& f : in) { const F y = run (s, f); o.l.push_back (y.left); o.r.push_back (y.right); }
    return o;
}

static std::vector<F> impulse (double rate, double seconds, F first = { 1.0f, 1.0f })
{
    std::vector<F> x (std::size_t (rate * seconds));
    x[0] = first;
    return x;
}

static std::vector<F> noise (double rate, double seconds)
{
    Noise n;
    std::vector<F> x (std::size_t (rate * seconds));
    for (auto& f : x) { f.left = n.next(); f.right = n.next(); }
    return x;
}

static double power (const std::vector<double>& x) { double e = 0; for (double v : x) e += v * v; return e; }
static double worst (const std::vector<double>& a, const std::vector<double>& b)
{
    double w = a.size() == b.size() ? 0.0 : 1e9;
    for (std::size_t i = 0; i < std::min (a.size(), b.size()); ++i) w = std::max (w, std::fabs (a[i] - b[i]));
    return w;
}
static std::vector<double> sum (const Pair& p)
{
    std::vector<double> s;
    for (std::size_t i = 0; i < p.l.size(); ++i) s.push_back (p.l[i] + p.r[i]);
    return s;
}
static double alike (const Pair& p)
{
    double s = 0;
    for (std::size_t i = 0; i < p.l.size(); ++i) s += p.l[i] * p.r[i];
    return s / std::sqrt (power (p.l) * power (p.r) + 1e-30);
}
static int onset (const std::vector<double>& x)
{
    for (std::size_t i = 0; i < x.size(); ++i) if (x[i] != 0.0) return int (i);
    return -1;
}

// Mean power of the spectrum from 0 to 20 kHz: 1 is unit energy.
static double upTo20k (const std::vector<double>& x, double rate)
{
    std::size_t n = 1;
    while (n < x.size()) n *= 2;
    std::vector<std::complex<double>> a (n), turn (n / 2);
    for (std::size_t i = 0; i < x.size(); ++i) a[i] = x[i];
    for (std::size_t i = 0; i < n / 2; ++i) turn[i] = std::polar (1.0, -kTwoPi * double (i) / double (n));
    for (std::size_t i = 1, j = 0; i < n; ++i)
    {
        std::size_t b = n >> 1;
        for (; j & b; b >>= 1) j ^= b;
        j ^= b;
        if (i < j) std::swap (a[i], a[j]);
    }
    for (std::size_t len = 2; len <= n; len *= 2)
        for (std::size_t i = 0; i < n; i += len)
            for (std::size_t j = 0; j < len / 2; ++j)
            {
                const auto u = a[i + j], v = a[i + j + len / 2] * turn[j * (n / len)];
                a[i + j] = u + v;
                a[i + j + len / 2] = u - v;
            }
    double s = 0.0;
    std::size_t k = 0;
    for (; double (k) * rate / double (n) < 20000.0; ++k) s += std::norm (a[k]);
    return s / double (k);
}

// The whole thing again, in the plainest way: whole buffers, doubles, no ramps.
static Pair plain (double rate, const P& p, const std::vector<F>& in)
{
    static const double ms[2][4] { { 3.07, 5.23, 8.53, 14.11 }, { 3.43, 5.71, 9.13, 13.31 } };
    std::vector<double> room[2];
    for (int k : { 0, 1 })
    {
        const double t = k == 0 ? 1.0 : double (p.link);
        const px::Room& b = k == 0 ? p.a : p.b;
        const double size = b.size + (p.a.size - b.size) * t, pre = b.preMs + (p.a.preMs - b.preMs) * t;
        const double decay = std::exp (std::log (b.decay) * (1 - t) + std::log (p.a.decay) * t);
        const double damp = std::exp (std::log (b.damp) * (1 - t) + std::log (p.a.damp) * t);
        std::vector<double> x (in.size()), y;
        const std::size_t late = std::size_t (pre * 0.001 * rate + 0.5);
        for (std::size_t i = late; i < in.size(); ++i) x[i] = 0.5 * (double (in[i - late].left) + in[i - late].right);
        y = x;
        for (double m : ms[k])
        {
            int n = int (m * 0.001 * rate);
            for (bool ok = false; ! ok; ) { ok = true; for (int d = 2; d < n; ++d) if (n % d == 0) { ok = false; ++n; break; } }
            // y[i] = -g x[i] + x[i-n] + g y[i-n]
            std::vector<double> z (y.size());
            for (std::size_t i = 0; i < y.size(); ++i)
                z[i] = -0.7 * y[i] + (i >= std::size_t (n) ? y[i - std::size_t (n)] + 0.7 * z[i - std::size_t (n)] : 0.0);
            y = z;
        }
        const double a = std::cos (0.35 * kTwoPi / 2), b2 = std::sin (0.35 * kTwoPi / 2), scale = 1.0 / std::sqrt (1.0 + 2.0 * a * b2 * 0.2401);
        px::Fdn f;
        f.prepare (rate, k == 0 ? px::Fdn::Side::A : px::Fdn::Side::B);
        f.setSize (float (size));
        f.setDecay (float (decay));
        f.setDamp (float (damp));
        f.snap();
        for (std::size_t i = 0; i < x.size(); ++i) room[k].push_back (net (f, float (scale * (a * x[i] + b2 * y[i]))));
    }
    const double tl = std::max (0.0, double (p.morph)) * kTwoPi / 4, tr = std::max (0.0, -double (p.morph)) * kTwoPi / 4;
    const double angle = (double (p.pan) + 1) * kTwoPi / 8, gl = std::sqrt (2.0) * std::cos (angle), gr = std::sqrt (2.0) * std::sin (angle);
    Pair o;
    for (std::size_t i = 0; i < in.size(); ++i)
    {
        const double l = std::cos (tl) * room[0][i] + std::sin (tl) * room[1][i], r = std::cos (tr) * room[1][i] + std::sin (tr) * room[0][i];
        const double m = 0.5 * (l + r), s = 0.5 * (l - r) * p.width;
        const double mid = 0.5 * (gl + gr) * m, side = std::min (gl, gr) * s + 0.5 * (gl - gr) * m;
        o.l.push_back ((mid + side) * p.level);
        o.r.push_back ((mid - side) * p.level);
    }
    return o;
}

static P odd()
{
    P p;
    p.a = { 0.3f, 2.5f, 5000.0f, 30.0f };
    p.b = { 0.8f, 4.0f, 2500.0f, 75.0f };
    p.link = 0.0f;
    return p;
}

int main()
{
    // The same as the plain one, over every control. Only rounding between them.
    for (double rate : { 44100.0, 48000.0, 96000.0, 192000.0 })
    {
        std::vector<P> all;
        all.push_back (P());
        for (int k = 0; k < 14; ++k)
        {
            if (rate > 50000.0 && k % 4 != 0) continue;
            P p = odd();
            Noise n;
            n.s = 77u + unsigned (k) * 1009u;
            auto u = [&n] { return 0.5f + 0.5f * n.next(); };
            for (int i = 0; i < 5; ++i) (void) u();
            p.a = { u(), 0.3f + 6.0f * u(), 1000.0f + 18000.0f * u(), 250.0f * u() };
            p.b = { u(), 0.3f + 6.0f * u(), 1000.0f + 18000.0f * u(), 250.0f * u() };
            p.link = k % 3 == 0 ? 0.0f : u();
            p.morph = 2.0f * u() - 1.0f;
            p.pan = k % 2 ? 2.0f * u() - 1.0f : 0.0f;
            p.width = 2.0f * u();
            p.level = u();
            all.push_back (p);
        }
        int k = 0;
        for (const P& p : all)
        {
            px::Space s = made (rate, p);
            const auto in = noise (rate, 0.7);
            const Pair got = play (s, in), want = plain (rate, p, in);
            double d = 0.0;
            for (std::size_t i = 0; i < in.size(); ++i) d += (got.l[i] - want.l[i]) * (got.l[i] - want.l[i]) + (got.r[i] - want.r[i]) * (got.r[i] - want.r[i]);
            const double off = dB (d / (power (want.l) + power (want.r)));
            check (off < -80.0 && power (want.l) + power (want.r) > 0.1, "as the plain one, case " + std::to_string (k++) + " at " + num (rate) + ": " + num (off) + " dB off");
        }
    }

    // The defaults, as D-51 has them, and one that nobody has set anything on.
    {
        const P p;
        for (const px::Room& r : { p.a, p.b })
            check (r.size == 0.4f && r.decay == 1.8f && r.damp == 6000.0f && r.preMs == 18.0f, "a room's defaults");
        check (p.link == 1.0f && p.morph == 0.0f && p.pan == 0.0f && p.width == 1.0f && p.level == 1.0f, "the rest of them");
        px::Space a, b = made (48000.0, p);
        a.prepare (48000.0);
        const auto in = noise (48000.0, 0.4);
        const Pair x = play (a, in), y = play (b, in);
        check (worst (x.l, y.l) == 0.0 && worst (x.r, y.r) == 0.0 && power (x.l) > 0.1, "with nothing set it is at its defaults");
    }

    // The pre-delay by itself. With a constant in the line before and nothing since,
    // what is heard when it moves is the fade: 20 ms, straight, and not interrupted.
    for (double rate : { 48000.0, 96000.0 })
    {
        px::RoomDelay d;
        d.prepare (rate);
        d.setMs (200.0f);
        d.snap();
        const int fade = int (0.020 * rate);
        for (int i = 0; i < int (rate * 0.25); ++i) (void) d.process (1.0f);
        for (int i = 0; i < int (rate * 0.03); ++i) (void) d.process (0.0f);
        d.setMs (0.0f);
        double off = 0.0;
        for (int i = 0; i < fade; ++i)
        {
            if (i == fade / 3) d.setMs (200.0f);
            if (i == fade / 2) d.setMs (0.0f);
            off = std::max (off, std::fabs (double (d.process (0.0f)) - double (fade - i) / fade));
        }
        check (off < 1e-6 && d.process (0.0f) == 0.0f, "the pre-delay fades over 20 ms at " + num (rate) + ": " + num (off * 1e6) + "e-6");
        for (float ms : { 0.0f, 18.0f, 101.3f, 250.0f })
        {
            px::RoomDelay e;
            e.prepare (rate);
            for (int i = 0; i < 5000; ++i) (void) e.process (1.0f);
            e.setMs (ms);
            e.reset();
            int at = -1, others = 0;
            for (int i = 0; i < int (rate * 0.3); ++i) { const float y = e.process (i == 0 ? 1.0f : 0.0f); if (y == 1.0f) at = i; else if (y != 0.0f) ++others; }
            check (at == int (double (ms) * 0.001 * rate + 0.5) && others == 0, "and after a reset it is exactly " + num (ms) + " ms: " + num (at));
        }
    }

    // Nothing sent, nothing heard, whatever is moved meanwhile.
    {
        px::Space s;
        s.prepare (48000.0);
        bool silent = true;
        for (int i = 0; i < 96000; ++i)
        {
            if (i == 1000) s.setParams (odd());
            const F y = run (s, {});
            silent = silent && y.left == 0.0f && y.right == 0.0f;
        }
        check (silent, "nothing sent is nothing heard");
    }

    // Level: a room of unit energy, on each ear.
    for (double rate : { 44100.0, 48000.0, 96000.0 })
    {
        px::Space s = made (rate, P());
        const Pair o = play (s, impulse (rate, 3.0));
        const double eL = dB (upTo20k (o.l, rate)), eR = dB (upTo20k (o.r, rate));
        check (std::fabs (eL) < 0.6 && std::fabs (eR) < 0.6, "unit energy at " + num (rate) + ": " + num (eL) + ", " + num (eR));
        check (std::fabs (alike (o)) < 0.05, "the ears have nothing in common: " + num (alike (o)));
        const double fold = dB (power (sum (o)) / 2 / (power (o.l) + power (o.r)));
        check (std::fabs (fold + 3.0) < 0.3, "and the fold is 3 dB down: " + num (fold));
    }

    // The middle feeds both: one channel alone is half, opposite channels are nothing.
    {
        px::Space a = made (48000.0, P()), b = a, c = a, d = a;
        const Pair both = play (a, impulse (48000.0, 0.5)), left = play (b, impulse (48000.0, 0.5, { 2.0f, 0.0f })), right = play (c, impulse (48000.0, 0.5, { 0.0f, 2.0f }));
        check (worst (both.l, left.l) == 0.0 && worst (both.r, left.r) == 0.0 && worst (both.l, right.l) == 0.0 && worst (both.r, right.r) == 0.0, "either channel feeds both rooms alike");
        const Pair none = play (d, impulse (48000.0, 0.5, { 1.0f, -1.0f }));
        check (power (none.l) + power (none.r) == 0.0, "the side feeds neither");
    }

    // Morph: each end is one room in both ears, to the bit.
    {
        P p = odd();
        px::Space own = made (48000.0, p);
        const Pair o = play (own, impulse (48000.0, 0.6));
        for (float m : { -1.0f, 1.0f })
        {
            p.morph = m;
            px::Space s = made (48000.0, p);
            const Pair e = play (s, impulse (48000.0, 0.6));
            check (worst (e.l, e.r) < 1e-7 && worst (e.l, m < 0 ? o.l : o.r) < 1e-7, "morph " + num (m) + " is one room");
        }
        for (float m : { -0.5f, -0.25f, 0.25f, 0.5f, 0.75f })
        {
            p.morph = m;
            px::Space s = made (48000.0, p);
            const Pair e = play (s, impulse (48000.0, 2.0));
            px::Space z = made (48000.0, odd());
            const Pair f = play (z, impulse (48000.0, 2.0));
            const double same = worst (m < 0 ? e.l : e.r, m < 0 ? f.l : f.r);
            check (same < 1e-6, "morph " + num (m) + " moves one ear only: " + num (same));
            const double level = dB (power (m < 0 ? e.r : e.l) / (power (f.l) * (m < 0 ? std::pow (std::sin (-m * kTwoPi / 4), 2.0) : std::pow (std::cos (m * kTwoPi / 4), 2.0))
                                                                 + power (f.r) * (m < 0 ? std::pow (std::cos (m * kTwoPi / 4), 2.0) : std::pow (std::sin (m * kTwoPi / 4), 2.0))));
            check (std::fabs (level) < 0.2, "at equal power: " + num (level));
        }
    }

    for (float m : { -1.0f, 1.0f })
    {
        P p = odd();
        p.morph = m;
        px::Space s = made (48000.0, p);
        const Pair e = play (s, noise (48000.0, 0.4));
        check (worst (e.l, e.r) == 0.0 && power (e.l) > 0.1, "both ears alike to the bit at morph " + num (m));
    }

    // Awkward numbers, linked: still exactly A's.
    {
        Noise n;
        double most = 0.0;
        for (int k = 0; k < 40; ++k)
        {
            auto u = [&n] { return 0.5f + 0.5f * n.next(); };
            P p, q;
            p.a = q.a = { 0.1f * u(), 0.3f + 9.0f * u(), 1000.0f + 18000.0f * u(), 20.0f * u() };
            p.b = p.a;
            q.b = { u(), 0.3f + 9.0f * u(), 1000.0f + 18000.0f * u(), 200.0f * u() };
            px::Space a = made (48000.0, p), b = made (48000.0, q);
            const auto in = noise (48000.0, 0.1);
            const Pair x = play (a, in), y = play (b, in);
            most = std::max (most, worst (x.r, y.r));
        }
        check (most == 0.0, "linked is exactly linked: " + num (most * 1e6) + "e-6");
    }

    // Link: at 100% nothing of B's settings is left, to the bit; at 0 nothing of A's.
    {
        P p = odd(), q = odd();
        p.link = q.link = 1.0f;
        q.b = { 1.0f, 12.0f, 1000.0f, 250.0f };
        px::Space a = made (48000.0, p), b = made (48000.0, q);
        const Pair x = play (a, noise (48000.0, 0.5)), y = play (b, noise (48000.0, 0.5));
        check (worst (x.l, y.l) == 0.0 && worst (x.r, y.r) == 0.0, "linked, B's settings are not heard");
        p.link = q.link = 0.0f;
        q = p;
        q.a = { 1.0f, 12.0f, 1000.0f, 250.0f };
        px::Space c = made (48000.0, p), d = made (48000.0, q);
        const Pair u = play (c, noise (48000.0, 0.5)), v = play (d, noise (48000.0, 0.5));
        check (worst (u.r, v.r) < 2e-6 && worst (u.l, v.l) > 0.01, "unlinked, A's settings do not reach B");
    }

    // Width and pan. The fold of the width, and the law of the pan.
    {
        P p = odd();
        px::Space one = made (48000.0, p);
        const Pair o = play (one, impulse (48000.0, 0.6));
        for (float w : { 0.0f, 0.5f, 2.0f })
        {
            p.width = w;
            px::Space s = made (48000.0, p);
            const Pair e = play (s, impulse (48000.0, 0.6));
            check (worst (sum (e), sum (o)) < 1e-6, "width " + num (w) + " leaves the fold alone");
            if (w == 0.0f) check (worst (e.l, e.r) == 0.0, "width 0 is mono");
        }
        p.width = 1.0f;
        for (float at : { -1.0f, 1.0f })
        {
            p.pan = at;
            px::Space s = made (48000.0, p);
            const Pair e = play (s, impulse (48000.0, 0.6));
            check (power (at < 0 ? e.r : e.l) < 1e-12 && power (at < 0 ? e.l : e.r) > 0.1, "pan " + num (at) + " is one ear");
        }
        p.pan = 0.0f;
        p.level = 0.0f;
        px::Space s = made (48000.0, p);
        const Pair e = play (s, impulse (48000.0, 0.6));
        check (power (e.l) + power (e.r) == 0.0, "level 0 is silence");
    }

    // The pre-delay: the room arrives with its first line, that much later.
    for (double rate : { 44100.0, 48000.0, 96000.0, 192000.0 })
        for (float ms : { 0.0f, 18.0f, 101.3f, 250.0f })
        {
            P p;
            p.a.preMs = ms;
            p.b.preMs = 0.0f;
            p.link = 0.0f;
            px::Space s = made (rate, p);
            p.a.preMs = 0.0f;
            px::Space z = made (rate, p);
            const Pair x = play (s, impulse (rate, 0.35)), y = play (z, impulse (rate, 0.35));
            px::Fdn f;
            f.prepare (rate);
            const int lag = int (double (ms) * 0.001 * rate + 0.5);
            check (std::abs (onset (x.l) - onset (y.l) - lag) <= int (0.0003 * rate) + 1 && onset (y.l) >= f.lengths()[0] - 3 && onset (y.l) <= f.lengths()[0] + int (0.0003 * rate) + 3
                   && worst (x.r, y.r) < 1e-9, "pre-delay " + num (ms) + " at " + num (rate) + ": " + num (onset (x.l) - onset (y.l)) + ", wanted " + num (lag));
        }

    // Moving everything at once and all the time: no clicks. A 100 Hz sine by itself
    // moves this much a sample.
    for (double rate : { 44100.0, 48000.0, 96000.0, 192000.0 })
        for (int which = 0; which < 8; ++which)
        {
            px::Space s = made (rate, P());
            const double own = kTwoPi * 100.0 / rate;
            double step = 0.0, peak = 0.0, wasL = 0.0, wasR = 0.0;
            for (int i = 0; i < int (rate * 2.0); ++i)
            {
                if (i > int (rate) && i % 64 == 0)
                {
                    const bool up = (i / int (rate * 0.13)) % 2 == 0;
                    P p;
                    if (which == 0 || which == 7) p.morph = up ? 1.0f : -1.0f;
                    if (which == 1 || which == 7) p.pan = up ? 1.0f : -1.0f;
                    if (which == 2 || which == 7) p.width = up ? 2.0f : 0.0f;
                    if (which == 3 || which == 7) p.level = up ? 1.0f : 0.0f;
                    if (which == 4 || which == 7) { p.a.preMs = up ? 250.0f : 1.5f; p.b.preMs = up ? 3.5f : 120.0f; p.link = 0.0f; }
                    if (which == 5) { p.b = { 0.9f, 8.0f, 2000.0f, 203.0f }; p.link = up ? 0.0f : 1.0f; }
                    if (which == 6) p.a = { up ? 0.1f : 0.9f, up ? 0.5f : 8.0f, up ? 1500.0f : 15000.0f, 18.0f };
                    s.setParams (p);
                }
                const float x = float (0.5 * std::sin (kTwoPi * 100.0 * i / rate));
                const F y = run (s, { x, x });
                if (i > int (rate))
                {
                    step = std::max ({ step, std::fabs (y.left - wasL), std::fabs (y.right - wasR) });
                    peak = std::max ({ peak, double (std::fabs (y.left)), double (std::fabs (y.right)) });
                }
                wasL = y.left; wasR = y.right;
            }
            check (step < 2.0 * own * peak, "no clicks, case " + std::to_string (which) + " at " + num (rate) + ": " + num (step / (own * peak)));
        }

    // Ramps take 20 ms: pan, width, level and morph are 63% there by then. The tail of
    // a steady room is the same in two copies, and one of them is moved.
    for (double rate : { 48000.0, 96000.0 })
        for (int which = 0; which < 5; ++which)
        {
            P p = odd();
            px::Space still = made (rate, p), moved = still, there = still;
            P q = p;
            if (which == 0) q.level = 0.0f;
            if (which == 1) q.width = 2.0f;
            if (which == 2) q.morph = 1.0f;
            if (which == 3) q.morph = -1.0f;
            if (which == 4) q.pan = 0.1f;        // small, where the law is all but straight
            there.setParams (q);
            there.snap();
            Noise n;
            double top = 0.0, bottom = 0.0;
            for (int i = 0; i < int (rate * 0.5); ++i)
            {
                const F x { n.next(), n.next() };
                if (i == int (rate * 0.4)) moved.setParams (q);
                const F a = run (still, x), b = run (moved, x), c = run (there, x);
                const double t = i / rate - 0.4;
                if (t > 0.0195 && t < 0.0205)
                {
                    top += (b.left - a.left) * (c.left - a.left) + (b.right - a.right) * (c.right - a.right);
                    bottom += (c.left - a.left) * (c.left - a.left) + (c.right - a.right) * (c.right - a.right);
                }
            }
            check (std::fabs (top / bottom - 0.632) < 0.02, "20 ms ramp " + std::to_string (which) + " at " + num (rate) + ": " + num (top / bottom));
        }

    // Every setting arrives without a snap.
    for (int which = 0; which < 12; ++which)
    {
        P p = odd(), q = odd();
        switch (which)
        {
            case 0: q.a.size = 0.9f; break;        case 1: q.a.decay = 0.4f; break;
            case 2: q.a.damp = 15000.0f; break;    case 3: q.a.preMs = 3.0f; break;
            case 4: q.b.size = 0.1f; break;        case 5: q.b.decay = 0.4f; break;
            case 6: q.b.damp = 15000.0f; break;    case 7: q.b.preMs = 3.0f; break;
            case 8: q.link = 0.5f; break;          case 9: q.morph = 0.3f; break;
            case 10: q.pan = -0.3f; break;         default: q.width = 0.2f; q.level = 0.5f; break;
        }
        px::Space a = made (48000.0, p), b = made (48000.0, q);
        a.setParams (q);
        for (int i = 0; i < 48000; ++i) { (void) run (a, {}); (void) run (b, {}); }
        const auto in = noise (48000.0, 0.4);
        const Pair x = play (a, in), y = play (b, in);
        check (worst (x.l, y.l) < 1e-5 && worst (x.r, y.r) < 1e-5, "setting " + std::to_string (which) + " arrives: " + num (std::max (worst (x.l, y.l), worst (x.r, y.r)) * 1e6) + "e-6");
    }

    // Bounded by itself, at its worst.
    {
        P p;
        p.a = { 1.0f, 12.0f, 20000.0f, 0.0f };
        px::Space s = made (48000.0, p);
        Noise n;
        double peak = 0.0;
        for (int i = 0; i < 48000 * 4; ++i)
        {
            if (i % 128 == 0) { p.a.size = 0.5f + 0.5f * n.next(); p.morph = n.next(); p.pan = n.next(); p.width = 1.0f + n.next(); s.setParams (p); }
            const float x = n.next();
            const F y = run (s, { x, x });
            peak = std::max ({ peak, double (std::fabs (y.left)), double (std::fabs (y.right)) });
        }
        check (peak < 12.0, "bounded: " + num (peak));
    }

    // Reset, and settings made before prepare.
    {
        px::Space a = made (48000.0, odd()), b = made (48000.0, odd());
        Noise n;
        for (int i = 0; i < 48000; ++i) (void) run (a, { n.next(), n.next() });
        a.reset();
        bool silent = true;
        for (int i = 0; i < 48000; ++i) { const F y = run (a, {}); silent = silent && y.left == 0.0f && y.right == 0.0f; }
        check (silent, "reset leaves nothing behind");
        a.reset();
        const auto in = noise (48000.0, 0.5);
        const Pair x = play (a, in), y = play (b, in);
        check (worst (x.l, y.l) == 0.0 && worst (x.r, y.r) == 0.0, "and starts the same every time");

        px::Space c;
        P p = odd();
        p.morph = 0.4f; p.pan = 0.2f; p.width = 0.3f; p.level = 0.6f;
        c.setParams (p);
        c.prepare (192000.0);
        c.prepare (48000.0);
        px::Space d = made (48000.0, p), e = made (48000.0, P());
        e.setParams (p);
        e.reset();
        const Pair u = play (c, in), v = play (d, in), w = play (e, in);
        check (worst (u.l, v.l) < 1e-6 && worst (u.r, v.r) < 1e-6, "settings outlive prepare");
        check (worst (w.l, v.l) < 1e-6 && worst (w.r, v.r) < 1e-6, "and take at once on a reset");
    }

    // Held to the range.
    {
        P high, top, low, bottom;
        high.a = high.b = { 9.0f, 99.0f, 1.0e6f, 9000.0f };
        top.a = top.b = { 1.0f, 12.0f, 20000.0f, 250.0f };
        high.link = 5.0f;  top.link = 1.0f;
        high.morph = 5.0f; top.morph = 1.0f;
        high.pan = 0.3f;   top.pan = 0.3f;
        high.width = 5.0f; top.width = 2.0f;
        high.level = 5.0f; top.level = 1.0f;
        low.a = low.b = { -9.0f, -9.0f, -9.0f, -9.0f };
        bottom.a = bottom.b = { 0.0f, 0.2f, 1000.0f, 0.0f };
        low.link = -5.0f;  bottom.link = 0.0f;
        low.morph = -5.0f; bottom.morph = -1.0f;
        low.pan = -0.3f;   bottom.pan = -0.3f;
        low.width = 0.5f;  bottom.width = 0.5f;
        for (int k : { 0, 1, 2, 3, 4, 5, 6 })
        {
            P p = k % 2 ? low : high, q = k % 2 ? bottom : top;
            if (k >= 2) { p = q = odd(); }
            if (k == 2) { p.width = -3.0f; q.width = 0.0f; }
            if (k == 3) { p.level = -3.0f; q.level = 0.0f; }
            if (k == 4) { p.pan = 3.0f; q.pan = 1.0f; }
            if (k == 5) { p.pan = -3.0f; q.pan = -1.0f; }
            if (k == 6) { p.width = 9.0f; q.width = 2.0f; p.link = -4.0f; q.link = 0.0f; }
            px::Space a = made (48000.0, p), b = made (48000.0, q);
            const auto in = noise (48000.0, 0.6);
            const Pair x = play (a, in), y = play (b, in);
            check (worst (x.l, y.l) == 0.0 && worst (x.r, y.r) == 0.0, "held to the range, " + std::to_string (k));
        }
        // Moved there rather than starting there: a target past the end would get
        // to the end sooner. And partly linked, where the two are mixed first.
        for (int k : { 0, 1, 2, 3, 4 })
        {
            P p = odd(), q = odd();
            if (k == 0) { p.pan = 9.0f; q.pan = 1.0f; }
            if (k == 1) { p.link = q.link = 0.5f; p.b.size = 9.0f; q.b.size = 1.0f; }
            if (k == 2) { p.link = q.link = 0.5f; p.b.decay = 99.0f; q.b.decay = 12.0f; }
            if (k == 3) { p.link = q.link = 0.5f; p.b.damp = 1.0e6f; q.b.damp = 20000.0f; }
            if (k == 4) { p.link = q.link = 0.5f; p.b.decay = 0.001f; q.b.decay = 0.2f; }
            px::Space a = made (48000.0, odd()), b = made (48000.0, odd());
            a.setParams (p);
            b.setParams (q);
            const auto in = noise (48000.0, 0.6);
            const Pair x = play (a, in), y = play (b, in);
            check (worst (x.l, y.l) == 0.0 && worst (x.r, y.r) == 0.0, "held on the way, " + std::to_string (k));
        }
        P p = odd();
        p.b.preMs = 9000.0f;                       // B's own range, with no link to hide it
        P q = odd();
        q.b.preMs = 250.0f;
        px::Space a = made (48000.0, p), b = made (48000.0, q);
        const auto in = noise (48000.0, 0.6);
        const Pair x = play (a, in), y = play (b, in);
        check (worst (x.r, y.r) == 0.0 && power (y.r) > 0.1, "B's too");
    }

    // A bad setting leaves that one as it was; a bad sample is silence; a huge one goes.
    for (std::uint32_t bits : { 0x7fc00000u, 0xffc00000u, 0x7f800000u, 0xff800000u })
    {
        const auto in = noise (48000.0, 0.3);
        for (int which = 0; which < 13; ++which)
        {
            P p = odd();
            p.morph = 0.2f; p.pan = -0.1f; p.width = 0.7f; p.level = 0.8f; p.link = 0.3f;
            px::Space a = made (48000.0, p), b = made (48000.0, p);
            float* all[13] { &p.a.size, &p.a.decay, &p.a.damp, &p.a.preMs, &p.b.size, &p.b.decay, &p.b.damp, &p.b.preMs, &p.link, &p.morph, &p.pan, &p.width, &p.level };
            fill (*all[which], bits);
            a.setParams (p);
            a.snap();
            const Pair x = play (a, in), y = play (b, in);
            check (worst (x.l, y.l) == 0.0 && worst (x.r, y.r) == 0.0 && px::isFinite (float (x.l.back())), "a bad setting is ignored, " + std::to_string (which));
        }
        px::Space a = made (48000.0, odd()), b = made (48000.0, odd());
        bool ok = true;
        for (std::size_t i = 0; i < in.size(); ++i)
        {
            F x = in[i], y = in[i];
            if (i % 50 == 3) { fill (x.left, bits); y.left = 0.0f; }
            if (i % 50 == 9) { fill (x.right, bits); y.right = 0.0f; }
            const F p = run (a, x), q = run (b, y);
            ok = ok && px::isFinite (p.left) && px::isFinite (p.right) && p.left == q.left && p.right == q.right;
        }
        check (ok, "a bad sample is silence");
    }
    {
        P p;
        p.a.decay = 0.2f;
        px::Space s = made (48000.0, p);
        float huge = 0.0f;
        fill (huge, 0x7f61b1e6u);                  // 3e38
        bool finite = true;
        for (int i = 0; i < 9600; ++i) { const float x = i % 2 ? huge : -huge; const F y = run (s, { i < 4800 ? huge : x, i < 4800 ? huge : x }); finite = finite && px::isFinite (y.left) && px::isFinite (y.right); }
        F y;
        for (int i = 0; i < 48000 * 4; ++i) { y = run (s, {}); finite = finite && px::isFinite (y.left) && px::isFinite (y.right); }
        check (finite && std::fabs (y.left) < 1.0f && std::fabs (y.right) < 1.0f, "a huge sample is held, and goes");

        // And the room still works: nothing in it was left broken.
        px::Space fresh = made (48000.0, p);
        const Pair x = play (s, impulse (48000.0, 0.5)), z = play (fresh, impulse (48000.0, 0.5));
        const double d = dB (power (x.l) / power (z.l));
        check (std::fabs (d) < 1.0, "and the room still works: " + num (d) + " dB");
    }

    // Long silence: nothing left to slow the processor down.
    {
        P p;
        p.a.decay = 0.2f;
        px::Space s = made (48000.0, p);
        Noise n;
        for (int i = 0; i < 9600; ++i) (void) run (s, { n.next(), n.next() });
        F y;
        bool tiny = false;
        for (int i = 0; i < 48000 * 6; ++i) { y = run (s, {}); tiny = tiny || (y.left != 0.0f && std::fabs (y.left) < 1.0e-30f); }
        check (! tiny && y.left == 0.0f && y.right == 0.0f, "no denormals");
    }

    if (fails > 0) std::printf ("\n%d failed\n", fails);
    else std::printf ("\nall good\n");
    return fails ? 1 : 0;
}
