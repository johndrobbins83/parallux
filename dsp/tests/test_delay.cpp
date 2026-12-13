// The ping-pong delay: against a plain one worked out here, and against what it
// promises - on the sample, nothing from nothing, no clicks, always dying away.
#include "above/delay.h"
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
using P = px::DelayParams;
using D = px::PingPong;
PX_ONE_COPY static F run (D& d, const F& in) { return d.process (in); }

struct Noise
{
    std::uint32_t s = 1;
    float next() { s = s * 1664525u + 1013904223u; return float (s >> 8) / 8388608.0f - 1.0f; }
};

// One copy, as run is: inlined twice, the compiler may round the same settings two ways.
PX_ONE_COPY static void give (D& d, const P& p) { d.setParams (p); }
static D made (double rate, const P& p)
{
    D d;
    d.prepare (rate);
    give (d, p);
    d.snap();
    return d;
}

struct Pair { std::vector<double> l, r; };
static Pair play (D& d, const std::vector<F>& in)
{
    Pair o;
    for (const F& f : in) { const F y = run (d, f); o.l.push_back (y.left); o.r.push_back (y.right); }
    return o;
}
static std::vector<F> noise (double rate, double seconds, double on = 1e9, float level = 0.5f)
{
    Noise n;
    std::vector<F> x (std::size_t (rate * seconds));
    for (std::size_t i = 0; i < x.size(); ++i) if (double (i) < rate * on) { x[i].left = level * n.next(); x[i].right = level * n.next(); }
    return x;
}
static std::vector<F> impulse (double rate, double seconds, F first = { 1.0f, 1.0f })
{
    std::vector<F> x (std::size_t (rate * seconds));
    x[0] = first;
    return x;
}
static double power (const std::vector<double>& x, std::size_t from = 0, std::size_t to = ~std::size_t (0))
{
    double e = 0;
    for (std::size_t i = from; i < std::min (to, x.size()); ++i) e += x[i] * x[i];
    return e;
}
static double worst (const std::vector<double>& a, const std::vector<double>& b, std::size_t from = 0)
{
    double w = a.size() == b.size() ? 0.0 : 1e9;
    for (std::size_t i = from; i < std::min (a.size(), b.size()); ++i) w = std::max (w, std::fabs (a[i] - b[i]));
    return w;
}
static double worst (const Pair& a, const Pair& b, std::size_t from = 0) { return std::max (worst (a.l, b.l, from), worst (a.r, b.r, from)); }

// Plainly: whole buffers, doubles, no ramps.
static Pair plain (double rate, const P& p, const std::vector<F>& in)
{
    const int n = int (double (p.seconds) * rate + 0.5);
    const double a = (1 - p.pingpong) * kTwoPi / 8, inL = std::sqrt (2.0) * std::cos (a), inR = std::sqrt (2.0) * std::sin (a);
    const double self = p.feedback * (1 - p.pingpong), cross = p.feedback * p.pingpong;
    const double tone = 1 - std::exp (-kTwoPi * std::min (double (p.tone), 0.45 * rate) / rate), cut = 1 - std::exp (-kTwoPi * 100 / rate);
    const double angle = (double (p.pan) + 1) * kTwoPi / 8, gl = std::sqrt (2.0) * std::cos (angle), gr = std::sqrt (2.0) * std::sin (angle);
    auto hold = [] (double v) { return std::fabs (v) <= 1 ? v : (v > 0 ? 1 : -1) * (1 + std::tanh (std::fabs (v) - 1)); };
    std::vector<double> line[2] { std::vector<double> (in.size()), std::vector<double> (in.size()) };
    double s1[2] {}, s2[2] {}, h[2] {};
    Pair o;
    for (std::size_t i = 0; i < in.size(); ++i)
    {
        double y[2];
        for (int k : { 0, 1 })
        {
            const double v = i >= std::size_t (n) ? line[k][i - std::size_t (n)] : 0.0;
            s1[k] += (v - s1[k]) * tone;
            s2[k] += (s1[k] - s2[k]) * tone;
            h[k] += (s2[k] - h[k]) * cut;
            y[k] = s2[k] - h[k];
        }
        const double x = 0.5 * (double (in[i].left) + in[i].right);
        line[0][i] = inL * x + hold (self * y[0] + cross * y[1]);
        line[1][i] = inR * x + hold (self * y[1] + cross * y[0]);
        const double m = 0.5 * (y[0] + y[1]), s = 0.5 * (y[0] - y[1]) * p.width;
        const double mid = 0.5 * (gl + gr) * m, side = std::min (gl, gr) * s + 0.5 * (gl - gr) * m;
        o.l.push_back ((mid + side) * p.level);
        o.r.push_back ((mid - side) * p.level);
    }
    return o;
}

static P with (float seconds, float feedback, float pingpong, float tone = 8000.0f, float width = 1.0f, float pan = 0.0f, float level = 1.0f)
{
    P p;
    p.seconds = seconds; p.feedback = feedback; p.pingpong = pingpong; p.tone = tone; p.width = width; p.pan = pan; p.level = level;
    return p;
}

int main()
{
    // The defaults, and one nobody has set anything on.
    {
        const P p;
        check (p.seconds == 0.25f && p.feedback == 0.25f && p.pingpong == 1.0f && p.tone == 8000.0f && p.width == 1.0f && p.pan == 0.0f && p.level == 1.0f, "the defaults");
        D a, b = made (48000.0, p);
        a.prepare (48000.0);
        const auto in = noise (48000.0, 1.0);
        check (worst (play (a, in), play (b, in)) == 0.0, "with nothing set it is at its defaults");
    }

    for (double rate : { 44100.0, 48000.0, 96000.0, 192000.0 })
    {
        const std::string at = " at " + num (rate);

        // The same as the plain one, over every control.
        Noise n;
        for (int k = 0; k < 16; ++k)
        {
            auto u = [&n] { return 0.5f + 0.5f * n.next(); };
            P p = with (0.002f + 0.3f * u(), 0.95f * u(), k % 4 == 0 ? 1.0f : k % 4 == 1 ? 0.0f : u(), 1000.0f + 19000.0f * u(), k % 3 ? 2.0f * u() : 1.0f, k % 2 ? 2.0f * u() - 1.0f : 0.0f, u());
            const auto in = noise (rate, 1.2, 1e9, k == 5 ? 5.0f : 0.5f);
            D d = made (rate, p);
            const Pair got = play (d, in), want = plain (rate, p, in);
            double e = 0;
            for (std::size_t i = 0; i < in.size(); ++i) e += std::pow (got.l[i] - want.l[i], 2) + std::pow (got.r[i] - want.r[i], 2);
            const double off = dB (e / (power (want.l) + power (want.r)));
            check (off < -80.0 && power (want.l) + power (want.r) > 0.01, "as the plain one, case " + std::to_string (k) + at + ": " + num (off) + " dB");
        }

        // Loud, so that what is fed back is held; the tone all the way open; and one
        // side a millionth of the other, which a trip by way of mid and side would lose.
        for (int k = 0; k < 4; ++k)
        {
            const P p = k == 0 ? with (0.003f, 0.95f, 0.4f, 20000.0f) : k == 1 ? with (0.003f, 0.95f, 1.0f, 20000.0f) : k == 2 ? with (0.05f, 0.9f, 0.5f, 20000.0f) : with (0.05f, 1.0e-6f, 1.0f);
            const auto in = noise (rate, 0.6, 1e9, k < 2 ? 4.0f : 0.5f);
            D d = made (rate, p);
            const Pair got = play (d, in), want = plain (rate, p, in);
            double eL = 0, eR = 0;
            for (std::size_t i = 0; i < in.size(); ++i) { eL += std::pow (got.l[i] - want.l[i], 2); eR += std::pow (got.r[i] - want.r[i], 2); }
            const double off = std::max (dB (eL / power (want.l)), dB (eR / power (want.r)));
            check (off < -80.0, "and at the edges, " + std::to_string (k) + at + ": " + num (off) + " dB");
        }

        // On the sample, the two sides in turn.
        for (float s : { 0.001f, 0.02f, 0.375f, 0.5f })
        {
            D d = made (rate, with (s, 0.9f, 1.0f, 20000.0f));
            const Pair o = play (d, impulse (rate, 4.5 * s + 0.01));
            const int want = int (double (s) * rate + 0.5);
            int first[2] { -1, -1 };
            for (int i = 0; i < int (o.l.size()); ++i) { if (first[0] < 0 && o.l[std::size_t (i)] != 0.0) first[0] = i; if (first[1] < 0 && o.r[std::size_t (i)] != 0.0) first[1] = i; }
            check (first[0] == want && first[1] == 2 * want, "first left on the sample, then right, " + num (s) + at + ": " + std::to_string (first[0]) + ", " + std::to_string (first[1]) + ", wanted " + std::to_string (want));
        }

        // The longest, and longer: halved until it fits, so still in time.
        for (float s : { 8.0f, 12.0f, 40.0f })
        {
            if (rate > 50000.0 && s != 8.0f) continue;
            D d = made (rate, with (s, 0.5f, 1.0f));
            const float fits = s > 30.0f ? 5.0f : s > 8.0f ? 6.0f : 8.0f;
            const int want = int (double (fits) * rate + 0.5);
            int first = -1;
            for (int i = 0; i < want + 100 && first < 0; ++i) if (run (d, i == 0 ? F { 1.0f, 1.0f } : F {}).left != 0.0f) first = i;
            check (first == want, "halved until it fits, " + num (s) + at + ": " + std::to_string (first) + ", wanted " + std::to_string (want));
        }

        // Moving each setting: what the sound makes by itself, at either end.
        for (int which = 0; which < 8; ++which)
        {
            auto set = [which] (bool up)
            {
                P p = with (0.25f, 0.5f, 0.5f);
                if (which == 0) p.seconds = up ? 0.375f : 0.25f;
                if (which == 1) p.seconds = up ? 1.0f : 0.0625f;
                if (which == 2) p.feedback = up ? 0.9f : 0.0f;
                if (which == 3) p.pingpong = up ? 1.0f : 0.0f;
                if (which == 4) p.tone = up ? 20000.0f : 1000.0f;
                if (which == 5) p.width = up ? 2.0f : 0.0f;
                if (which == 6) p.pan = up ? 1.0f : -1.0f;
                if (which == 7) p.level = up ? 1.0f : 0.0f;
                return p;
            };
            auto step = [rate] (const Pair& o) { double w = 0; for (std::size_t i = std::size_t (rate); i < o.l.size(); ++i) w = std::max ({ w, std::fabs (o.l[i] - o.l[i - 1]), std::fabs (o.r[i] - o.r[i - 1]) }); return w; };
            std::vector<F> x;
            for (int i = 0; i < int (rate * 4.0); ++i) { const float v = float (0.3 * std::sin (kTwoPi * 100.0 * i / rate)); x.push_back ({ v, v }); }
            double still = 0;
            for (bool up : { false, true }) { D d = made (rate, set (up)); still = std::max (still, step (play (d, x))); }
            D d = made (rate, set (false));
            Pair o;
            for (std::size_t i = 0; i < x.size(); ++i)
            {
                if (i % std::size_t (rate * 0.37) == 0) give (d, set ((i / std::size_t (rate * 0.37)) % 2 == 1));
                const F y = run (d, x[i]);
                o.l.push_back (y.left);
                o.r.push_back (y.right);
            }
            check (step (o) < 1.5 * still, "no clicks, " + std::to_string (which) + at + ": " + num (step (o) / still));
        }

        // The crossfade by itself: with a constant in the line and the filters open, what
        // is heard is the fade, 30 ms long, and one that arrives meanwhile waits.
        {
            D d = made (rate, with (0.1f, 0.0f, 0.0f, 20000.0f)), e = d, f = d;
            give (e, with (0.05f, 0.0f, 0.0f, 20000.0f));
            e.snap();
            const int len = int (0.030 * rate), n2 = int (rate * 0.07);
            const std::vector<F> in = noise (rate, 1.0);
            for (int i = 0; i < int (rate * 0.5); ++i) { (void) run (d, in[std::size_t (i)]); (void) run (e, in[std::size_t (i)]); (void) run (f, in[std::size_t (i)]); }
            give (d, with (0.05f, 0.0f, 0.0f, 20000.0f));
            double away = 0, half = 0;
            int settled = -1;
            for (int i = 0; i < n2; ++i)
            {
                if (i == len / 3) give (d, with (0.1f, 0.0f, 0.0f, 20000.0f));
                if (i == len / 2) give (d, with (0.05f, 0.0f, 0.0f, 20000.0f));
                const F x = in[std::size_t (rate * 0.5) + std::size_t (i)];
                const double a = run (d, x).left, b = run (e, x).left, c = run (f, x).left, k = double (len - i) / len;
                if (i < len) away = std::max (away, std::fabs (a - (b + (c - b) * k)));
                if (i == len / 2) half = std::fabs (a - b);
                if (std::fabs (a - b) > 1e-4) settled = i;
            }
            (void) half;
            // The filters sit after the fade, so they smear it a little.
            check (away < 0.03 && settled < len + int (0.02 * rate), "a 30 ms crossfade, uninterrupted" + at + ": " + num (away) + ", settled after " + num (settled / rate * 1000) + " ms");
        }
    }

    // Ramps take 20 ms.
    for (double rate : { 48000.0, 96000.0 })
        for (int which = 0; which < 6; ++which)
        {
            P p = with (0.01f, 0.0f, 0.5f), q = p;
            if (which == 0) q.level = 0.0f;
            if (which == 1) q.width = 2.0f;
            if (which == 2) q.pan = 0.1f;
            if (which == 3) q.feedback = 0.02f;
            if (which == 4) q.pingpong = 0.52f;
            if (which == 5) q.tone = 8200.0f;
            D still = made (rate, p), moved = still, there = made (rate, q);
            Noise n;
            double top = 0, bottom = 0;
            const double wait = which >= 3 && which <= 4 ? 0.010 : 0.0;      // these are heard one delay later
            for (int i = 0; i < int (rate * 0.6); ++i)
            {
                const F x { n.next(), n.next() };
                if (i == int (rate * 0.5)) give (moved, q);
                const F a = run (still, x), b = run (moved, x), c = run (there, x);
                const double t = i / rate - 0.5 - wait;
                if (t > 0.0190 && t < 0.0210)
                {
                    top += (b.left - a.left) * (c.left - a.left) + (b.right - a.right) * (c.right - a.right);
                    bottom += (c.left - a.left) * (c.left - a.left) + (c.right - a.right) * (c.right - a.right);
                }
            }
            check (std::fabs (top / bottom - 0.632) < 0.04, "20 ms ramp " + std::to_string (which) + " at " + num (rate) + ": " + num (top / bottom));
        }

    // Fed by the middle: either channel alike, opposite channels nothing.
    {
        D a = made (48000.0, P()), b = a, c = a, d = a;
        const Pair both = play (a, impulse (48000.0, 1.0)), left = play (b, impulse (48000.0, 1.0, { 2.0f, 0.0f })), right = play (c, impulse (48000.0, 1.0, { 0.0f, 2.0f }));
        check (worst (both, left) == 0.0 && worst (both, right) == 0.0, "either channel feeds it alike");
        const Pair none = play (d, impulse (48000.0, 1.0, { 1.0f, -1.0f }));
        check (power (none.l) + power (none.r) == 0.0, "the side does not");
    }

    // Nothing sent, nothing heard, whatever is moved.
    {
        D d = made (48000.0, P());
        bool silent = true;
        for (int i = 0; i < 96000; ++i)
        {
            if (i == 1000) give (d, with (0.7f, 0.9f, 0.3f, 2000.0f, 2.0f, -0.5f, 0.5f));
            const F y = run (d, {});
            silent = silent && y.left == 0.0f && y.right == 0.0f;
        }
        check (silent && ! d.ringing(), "nothing sent is nothing heard");
    }

    // Ping-pong: at 1 nothing of one side in the other, to the bit; at 0 both alike.
    {
        D d = made (48000.0, with (0.1f, 0.8f, 1.0f));
        const Pair o = play (d, impulse (48000.0, 0.6));
        double wrong = 0;
        for (int k = 1; k <= 5; ++k)
            for (int i = k * 4800; i < k * 4800 + 2000; ++i) wrong = std::max (wrong, std::fabs (k % 2 ? o.r[std::size_t (i)] : o.l[std::size_t (i)]));
        // The low cut's own tail runs on under the next echo, 60 dB down and falling.
        check (wrong < 3.0e-3 && power (o.l, 4800, 6800) > 0.01 && power (o.r, 9600, 11600) > 0.001, "one side and then the other: " + num (wrong));
        D e = made (48000.0, with (0.1f, 0.8f, 0.0f));
        const Pair q = play (e, noise (48000.0, 1.0));
        check (worst (q.l, q.r) == 0.0 && power (q.l) > 1.0, "at 0 both sides alike, to the bit");
        // Equal power, whatever the ping-pong, in the first echo.
        for (float pp : { 0.0f, 0.3f, 0.5f, 0.8f, 1.0f })
        {
            D f = made (48000.0, with (0.3f, 0.0f, pp));
            const Pair r = play (f, impulse (48000.0, 0.6));
            D g = made (48000.0, with (0.3f, 0.0f, 0.0f));
            const Pair z = play (g, impulse (48000.0, 0.6));
            check (std::fabs (dB ((power (r.l) + power (r.r)) / (power (z.l) + power (z.r)))) < 0.01, "the first echo is as loud at " + num (pp));
        }
        D h = made (48000.0, with (0.1f, 0.5f, 1.0f, 8000.0f, 1.0f, 0.0f, 0.0f));
        const Pair s = play (h, impulse (48000.0, 0.6));
        check (power (s.l) + power (s.r) == 0.0, "level 0 is silence");
        for (float pan : { -1.0f, 1.0f })
        {
            D j = made (48000.0, with (0.1f, 0.5f, 0.0f, 8000.0f, 1.0f, pan));
            const Pair v = play (j, impulse (48000.0, 0.6));
            check (power (pan < 0 ? v.r : v.l) < 1e-12 && power (pan < 0 ? v.l : v.r) > 0.1, "pan " + num (pan) + " is one side");
        }
        // Width leaves the fold alone.
        D k1 = made (48000.0, with (0.1f, 0.7f, 1.0f)), k2 = made (48000.0, with (0.1f, 0.7f, 1.0f, 8000.0f, 2.0f));
        const Pair w1 = play (k1, noise (48000.0, 0.8)), w2 = play (k2, noise (48000.0, 0.8));
        double fold = 0;
        for (std::size_t i = 0; i < w1.l.size(); ++i) fold = std::max (fold, std::fabs (w1.l[i] + w1.r[i] - w2.l[i] - w2.r[i]));
        check (fold < 1e-5 && worst (w1, w2) > 0.1, "width leaves the fold alone: " + num (fold * 1e6) + "e-6");
    }

    // Each echo is duller and thinner than the last.
    {
        D d = made (48000.0, with (0.2f, 0.9f, 0.0f, 4000.0f));
        const Pair o = play (d, impulse (48000.0, 1.1));
        auto at = [&o] (int echo, double hz) { double re = 0, im = 0; for (int i = 0; i < 9000; ++i) { const double v = o.l[std::size_t (echo * 9600 + i)], w = kTwoPi * hz * i / 48000.0; re += v * std::cos (w); im += v * std::sin (w); } return dB (re * re + im * im); };
        for (double hz : { 60.0, 12000.0 })
            check (at (1, hz) - at (1, 800.0) > at (2, hz) - at (2, 800.0) + 1.0 && at (2, hz) - at (2, 800.0) > at (3, hz) - at (3, 800.0) + 1.0, "each echo has less at " + num (hz));
        check (std::fabs (at (2, 800.0) - at (1, 800.0) - dB (0.81)) < 1.0, "and falls by the feedback");
    }

    // Always dies away, and is bounded, at its worst (rule 6).
    for (double rate : { 44100.0, 48000.0, 96000.0, 192000.0 })
        for (float pp : { 0.0f, 0.5f, 1.0f })
            for (float s : { 0.001f, 0.1f })
            {
                D d = made (rate, with (s, 9.0f, pp, 20000.0f, 2.0f));
                const Pair o = play (d, noise (rate, 12.0, 4.0, 1.0f));
                double most = 0;
                for (std::size_t i = 0; i < o.l.size(); ++i) most = std::max ({ most, std::fabs (o.l[i]), std::fabs (o.r[i]) });
                const double end = dB (power (o.l, std::size_t (rate * 11.5)) / (rate * 0.5));
                check (most < 8.0 && end < -35.0, "dies away, " + num (pp) + ", " + num (s) + " at " + num (rate) + ": peak " + num (most) + ", " + num (end) + " dB");
            }
    {
        D d = made (48000.0, P());
        Noise n;
        double most = 0;
        for (int i = 0; i < 48000 * 8; ++i)
        {
            if (i % 128 == 0) give (d, with (0.3f + 0.29f * n.next(), 0.9f + 0.05f * n.next(), 0.5f + 0.5f * n.next(), 10000.0f + 9000.0f * n.next(), 1.0f + n.next(), n.next()));
            const float x = n.next();
            const F y = run (d, { x, x });
            most = std::max ({ most, double (std::fabs (y.left)), double (std::fabs (y.right)) });
        }
        check (most < 8.0, "bounded while everything moves: " + num (most));
    }

    // Ringing: through the whole gap between echoes, and not for ever.
    {
        D d = made (48000.0, with (2.0f, 0.5f, 1.0f));
        check (! d.ringing(), "new, it is not ringing");
        (void) run (d, { 1.0f, 1.0f });
        bool all = d.ringing();
        for (int i = 1; i < 48000 * 10; ++i) { (void) run (d, {}); all = all && d.ringing(); }
        check (all, "ringing through every gap");
        long gone = -1;
        for (long i = 0; i < 48000L * 120; ++i) { const F y = run (d, {}); if (! d.ringing() && gone < 0) gone = i; if (gone >= 0 && (std::fabs (y.left) > 1e-7f || std::fabs (y.right) > 1e-7f)) { gone = -2; break; } }
        check (gone > 0, "and then it stops, with nothing left to hear: " + std::to_string (gone));
        // A longer time asked for while there is something in the line.
        D e = made (48000.0, with (0.1f, 0.0f, 1.0f));
        (void) run (e, { 1.0f, 1.0f });
        give (e, with (1.0f, 0.0f, 1.0f));
        bool held = true;
        double heard = 0;
        for (int i = 1; i < 47990; ++i) { (void) run (e, {}); held = held && e.ringing(); }
        for (int i = 0; i < 2000; ++i) heard = std::max (heard, double (std::fabs (run (e, {}).left)));
        check (held && heard > 0.1, "ringing follows a longer time: " + num (heard));
        // While it fades from a longer one, what is there still counts.
        D f = made (48000.0, with (1.0f, 0.0f, 1.0f));
        (void) run (f, { 1.0f, 1.0f });
        for (int i = 1; i < 47500; ++i) (void) run (f, {});
        give (f, with (0.1f, 0.0f, 1.0f));
        (void) run (f, {});
        check (f.ringing(), "and of the one it is fading from");
    }

    {
        // During the fade to a longer time it is the longer that counts, and something
        // below zero counts as much as something above.
        D d = made (48000.0, with (0.1f, 0.0f, 1.0f));
        (void) run (d, { -1.0f, -1.0f });
        check (d.ringing(), "something below zero rings");
        for (int i = 1; i < 4790; ++i) (void) run (d, {});
        give (d, with (1.0f, 0.0f, 1.0f));
        bool all = true;
        for (int i = 0; i < 1000; ++i) { (void) run (d, {}); all = all && d.ringing(); }
        check (all, "and while it fades to a longer time");
    }

    // A snap in the middle of a fade ends it: the next change does not wait.
    {
        const auto in = noise (48000.0, 1.0);
        D a = made (48000.0, with (0.1f, 0.0f, 0.0f)), b = a;
        for (int i = 0; i < 24000; ++i) { (void) run (a, in[std::size_t (i)]); (void) run (b, in[std::size_t (i)]); }
        give (a, with (0.05f, 0.0f, 0.0f));
        (void) run (a, in[24000]);
        give (a, with (0.1f, 0.0f, 0.0f));
        (void) run (b, in[24000]);
        a.snap();
        give (a, with (0.02f, 0.0f, 0.0f));
        give (b, with (0.02f, 0.0f, 0.0f));
        double w = 0;
        for (int i = 24001; i < 40000; ++i) { const double x = run (a, in[std::size_t (i)]).left, y = run (b, in[std::size_t (i)]).left; if (i > 24300) w = std::max (w, std::fabs (x - y)); }
        check (w < 1e-3, "a snap ends the fade: " + num (w));
    }

    // The same when there is something all along the line, however far back.
    {
        D d = made (48000.0, with (0.4f, 0.9f, 0.7f));
        (void) play (d, noise (48000.0, 12.0));
        d.restart();
        const Pair quiet = play (d, std::vector<F> (96000));
        check (power (quiet.l) + power (quiet.r) == 0.0 && ! d.ringing(), "as new when the whole line had been full");
    }

    // As new, with nothing left, from restart and from prepare.
    for (int k : { 0, 1 })
    {
        const P p = with (0.05f, 0.9f, 0.7f, 3000.0f, 1.4f, 0.3f, 0.8f);
        D d = made (48000.0, p);
        const auto in = noise (48000.0, 0.8);
        const Pair first = play (d, in);
        if (k == 0) d.restart(); else d.prepare (48000.0);
        check (! d.ringing() && worst (play (d, in), first) == 0.0, "as new, " + std::to_string (k));
        if (k == 0) d.restart(); else d.prepare (48000.0);
        const Pair quiet = play (d, std::vector<F> (96000));
        check (power (quiet.l) + power (quiet.r) == 0.0, "with nothing left, " + std::to_string (k));
        // Nor of what was further back than it has come since.
        if (k == 0) d.restart(); else d.prepare (48000.0);
        give (d, with (0.4f, 0.9f, 0.7f));
        const Pair far = play (d, std::vector<F> (96000));
        check (power (far.l) + power (far.r) == 0.0, "however far back it then looks, " + std::to_string (k));
    }
    {
        const P p = with (0.05f, 0.9f, 0.7f, 3000.0f, 1.4f, 0.3f, 0.8f);
        D a, b = made (48000.0, p), c = made (48000.0, P());
        give (a, p);
        a.prepare (192000.0);
        a.prepare (48000.0);
        give (c, p);
        c.restart();
        const auto in = noise (48000.0, 0.8);
        const Pair x = play (a, in), y = play (b, in), z = play (c, in);
        check (worst (x, y) == 0.0 && worst (z, y) == 0.0, "settings outlive prepare, and take at once on a restart");
    }
    // Every setting arrives without a snap.
    for (int which = 0; which < 7; ++which)
    {
        P p = with (0.05f, 0.6f, 0.4f, 4000.0f, 1.3f, 0.2f, 0.7f), q = p;
        float* f[7] { &q.seconds, &q.feedback, &q.pingpong, &q.tone, &q.width, &q.pan, &q.level };
        const float to[7] { 0.08f, 0.2f, 0.9f, 12000.0f, 0.5f, -0.4f, 0.2f };
        *f[which] = to[which];
        D a = made (48000.0, p), b = made (48000.0, q);
        give (a, q);
        for (int i = 0; i < 48000; ++i) { (void) run (a, {}); (void) run (b, {}); }
        const auto in = noise (48000.0, 0.6);
        check (worst (play (a, in), play (b, in)) < 1e-5, "setting " + std::to_string (which) + " arrives");
    }

    // Held to the range; bad settings, bad samples.
    {
        const auto in = noise (48000.0, 0.8);
        const P low = with (-1.0f, -9.0f, -9.0f, -9.0f, -9.0f, -9.0f, 0.5f), bottom = with (0.001f, 0.0f, 0.0f, 1000.0f, 0.0f, -1.0f, 0.5f);
        const P high = with (0.1f, 9.0f, 9.0f, 1.0e6f, 9.0f, 0.5f, 9.0f), top = with (0.1f, 0.95f, 1.0f, 20000.0f, 2.0f, 0.5f, 1.0f);
        const P over = with (0.1f, 0.5f, 0.5f, 8000.0f, 1.0f, 9.0f, -9.0f), ends = with (0.1f, 0.5f, 0.5f, 8000.0f, 1.0f, 1.0f, 0.0f);
        const P* pairs[3][2] { { &low, &bottom }, { &high, &top }, { &over, &ends } };
        for (auto& q : pairs)
        {
            D a = made (48000.0, *q[0]), b = made (48000.0, *q[1]);
            check (worst (play (a, in), play (b, in)) == 0.0, "held to the range");
            D c = made (48000.0, P()), e = made (48000.0, P());
            give (c, *q[0]);
            give (e, *q[1]);
            check (worst (play (c, in), play (e, in)) == 0.0, "and on the way there");
        }
        {
            D a = made (48000.0, with (0.1f, 0.5f, 0.5f, 8000.0f, 1.0f, 9.0f)), b = made (48000.0, with (0.1f, 0.5f, 0.5f, 8000.0f, 1.0f, 1.0f));
            check (worst (play (a, in), play (b, in)) == 0.0, "no further than one side");
        }
        {
            D a = made (48000.0, with (0.05f, 0.7f, -9.0f)), b = made (48000.0, with (0.05f, 0.7f, 0.0f));
            check (worst (play (a, in), play (b, in)) == 0.0, "no less than no ping-pong");
        }
        {
            // Moved there in the middle of a sound that has only one side so far.
            D a = made (48000.0, with (0.05f, 0.7f, 1.0f)), b = a;
            (void) play (a, in);
            (void) play (b, in);
            give (a, with (0.05f, 0.7f, -9.0f));
            give (b, with (0.05f, 0.7f, 0.0f));
            check (worst (play (a, in), play (b, in)) == 0.0, "nor on the way there");
        }
        {
            // A time no one could mean, and one that is none.
            D a = made (48000.0, with (1.0e30f, 0.5f, 0.5f)), b = made (48000.0, with (0.0f, 0.5f, 0.5f)), c = made (48000.0, with (0.001f, 0.5f, 0.5f));
            (void) play (a, in);
            check (worst (play (b, in), play (c, in)) == 0.0, "a time of nothing is the shortest");
        }
        for (std::uint32_t bits : { 0x7fc00000u, 0xffc00000u, 0x7f800000u, 0xff800000u })
        {
            for (int k = 0; k < 7; ++k)
            {
                P p = with (0.05f, 0.6f, 0.4f, 4000.0f, 1.3f, 0.2f, 0.7f), q = p;
                float* f[7] { &q.seconds, &q.feedback, &q.pingpong, &q.tone, &q.width, &q.pan, &q.level };
                fill (*f[k], bits);
                D a = made (48000.0, p), b = made (48000.0, p);
                give (a, q);
                check (worst (play (a, in), play (b, in)) == 0.0, "a bad setting is ignored, " + std::to_string (k));
            }
            D a = made (48000.0, with (0.05f, 0.9f, 0.5f)), b = a;
            bool same = true;
            for (std::size_t i = 0; i < in.size(); ++i)
            {
                F x = in[i], y = in[i];
                if (i % 50 == 3) { fill (x.left, bits); y.left = 0.0f; }
                if (i % 50 == 9) { fill (x.right, bits); y.right = 0.0f; }
                const F u = run (a, x), v = run (b, y);
                same = same && px::isFinite (u.left) && px::isFinite (u.right) && u.left == v.left && u.right == v.right;
            }
            check (same, "a bad sample is silence");
        }
        float huge = 0.0f;
        fill (huge, 0x7f61b1e6u);
        D d = made (48000.0, with (0.01f, 0.5f, 0.5f));
        bool finite = true;
        for (int i = 0; i < 4800; ++i) { const F y = run (d, { huge, huge }); finite = finite && px::isFinite (y.left) && px::isFinite (y.right); }
        F y;
        for (int i = 0; i < 48000 * 4; ++i) { y = run (d, {}); finite = finite && px::isFinite (y.left) && px::isFinite (y.right); }
        check (finite && std::fabs (y.left) < 1e-6f, "a huge sample is held, and goes");
        // Held, and not lost: without its limit the sum overflows, and what came out was
        // silence at one setting and 1e38 at another. And it still works after.
        for (float pp : { 0.0f, 0.5f, 1.0f })
        {
            D e = made (48000.0, with (0.01f, 0.5f, pp)), fresh = e;
            float most = 0.0f;
            for (int i = 0; i < 4800; ++i) most = std::max (most, std::fabs (run (e, { huge, huge }).left));
            check (most > 1.0e5f && most < 1.0e7f, "held while it lasts, " + num (pp) + ": " + num (most));
            for (int i = 0; i < 48000 * 4; ++i) (void) run (e, {});
            const Pair u = play (e, in), v = play (fresh, in);
            check (worst (u, v) < 1e-4 && power (u.l) > 1.0, "and it still works after, " + num (pp) + ": " + num (worst (u, v)));
        }
        bool tiny = false;
        for (int i = 0; i < 48000 * 8; ++i) { y = run (d, {}); tiny = tiny || (y.left != 0.0f && std::fabs (y.left) < 1.0e-30f); }
        check (! tiny && y.left == 0.0f && y.right == 0.0f, "no denormals");
    }

    if (fails > 0) std::printf ("\n%d failed\n", fails);
    else std::printf ("\nall good\n");
    return fails ? 1 : 0;
}
