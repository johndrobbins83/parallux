// Left, centre and right, and the reverb, the delay and the shimmer they feed (D-65):
// against the parts put together plainly, and what it promises - nothing from nothing,
// each amount its own, the whole tail and then nothing, no clicks.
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
using W = px::WetParams;
PX_ONE_COPY static F run (px::Wet& w, const F& in, bool sending) { return w.process (in, sending); }
PX_ONE_COPY static px::Sides::Three split (px::Sides& s, const F& in) { return s.process (in); }

struct Noise
{
    std::uint32_t s = 1;
    float next() { s = s * 1664525u + 1013904223u; return float (s >> 8) / 8388608.0f - 1.0f; }
};
struct Pair { std::vector<double> l, r; };

static std::vector<F> noise (double rate, double seconds, double on = 1e9, float level = 0.3f)
{
    Noise n;
    std::vector<F> x (std::size_t (rate * seconds));
    for (std::size_t i = 0; i < x.size(); ++i) if (double (i) < rate * on) { x[i].left = level * n.next(); x[i].right = level * n.next(); }
    return x;
}
// Notes, unlike on the two sides: on noise no two shimmers agree (D-64).
static std::vector<F> notes (double rate, double seconds)
{
    std::vector<F> x;
    for (int i = 0; i < int (rate * seconds); ++i)
    {
        double l = 0, r = 0;
        for (double f : { 261.6256, 391.9954 }) for (int h = 1; h <= 3; ++h) l += std::sin (kTwoPi * f * h * i / rate) / h;
        for (double f : { 329.6276, 493.8833 }) for (int h = 1; h <= 3; ++h) r += std::sin (kTwoPi * f * h * i / rate) / h;
        x.push_back ({ float (0.08 * l + 0.03 * r), float (0.02 * l + 0.09 * r) });
    }
    return x;
}
static px::Wet made (double rate, const W& p)
{
    px::Wet w;
    w.prepare (rate);
    w.setParams (p);
    w.reset();
    return w;
}
static Pair play (px::Wet& w, const std::vector<F>& in, bool sending = true)
{
    Pair o;
    for (const F& f : in) { const F y = run (w, f, sending); o.l.push_back (y.left); o.r.push_back (y.right); }
    return o;
}
static double power (const Pair& p, std::size_t from = 0)
{
    double e = 0;
    for (std::size_t i = from; i < p.l.size(); ++i) e += p.l[i] * p.l[i] + p.r[i] * p.r[i];
    return e;
}
static double worst (const Pair& a, const Pair& b, std::size_t from = 0)
{
    double w = a.l.size() == b.l.size() ? 0.0 : 1e9;
    for (std::size_t i = from; i < std::min (a.l.size(), b.l.size()); ++i) w = std::max ({ w, std::fabs (a.l[i] - b.l[i]), std::fabs (a.r[i] - b.r[i]) });
    return w;
}
static double apart (const Pair& got, const Pair& want)
{
    double d = 0;
    for (std::size_t i = 0; i < got.l.size(); ++i) d += std::pow (got.l[i] - want.l[i], 2) + std::pow (got.r[i] - want.r[i], 2);
    return dB (d / power (want));
}
static W only (int k, float v = 1.0f)
{
    W p;
    p.reverb = p.echo = p.halo = {};
    float* all[9] { &p.reverb.left, &p.reverb.centre, &p.reverb.right, &p.echo.left, &p.echo.centre, &p.echo.right, &p.halo.left, &p.halo.centre, &p.halo.right };
    if (k >= 0) *all[k] = v;
    return p;
}

// The split, plainly.
struct Plain
{
    double rate, ll = 0, rr = 0, lr = 0, alike = 1;
    void next (const F& x, double& l, double& c, double& r)
    {
        const double a = x.left, b = x.right;
        ll += (a * a - ll) / (0.050 * rate);
        rr += (b * b - rr) / (0.050 * rate);
        lr += (a * b - lr) / (0.050 * rate);
        const double now = ll + rr > 1e-12 ? std::max (0.0, std::min (1.0, 2 * lr / (ll + rr))) : 1.0;
        alike += (now - alike) / (0.020 * rate);
        l = (1 - alike) * a;
        c = alike * 0.5 * (a + b);
        r = (1 - alike) * b;
    }
};

// All of it, plainly: everything always running, nothing that starts, stops or ramps.
static Pair plain (double rate, const W& p, const std::vector<F>& in)
{
    px::Space reverb, halo;
    reverb.setDrift (4.0f);
    px::SpaceParams s = p.space;
    s.shimmer = p.shimmer;
    halo.prepare (rate);
    halo.setParams (s);
    halo.restart();
    s.shimmer.amount = 0.0f;
    reverb.prepare (rate);
    reverb.setParams (s);
    reverb.restart();
    px::PingPong delay;
    delay.prepare (rate);
    delay.setParams (p.delay);
    delay.snap();
    Plain split { rate };
    Pair o;
    for (const F& x : in)
    {
        double l, c, r;
        split.next (x, l, c, r);
        const F a = reverb.feed (float (p.reverb.centre * c + p.reverb.left * l), float (p.reverb.centre * c + p.reverb.right * r));
        const F b = halo.feed (float (p.halo.centre * c + p.halo.left * l), float (p.halo.centre * c + p.halo.right * r));
        const F d = delay.process (float (p.echo.centre * c), float (p.echo.left * l), float (p.echo.right * r));
        o.l.push_back (double (a.left) + b.left + d.left);
        o.r.push_back (double (a.right) + b.right + d.right);
    }
    return o;
}

static void sides()
{
    for (double rate : { 44100.0, 48000.0, 96000.0, 192000.0 })
    {
        const std::string at = " at " + num (rate);
        px::Sides s;
        s.prepare (rate);
        Plain p { rate };
        Noise n;
        double off = 0;
        for (int i = 0; i < int (rate * 2); ++i)
        {
            // Apart, alike, on one side, opposite, quiet, and silent.
            const int k = int (i / (rate * 0.2));
            const float a = 0.3f * n.next(), b = 0.3f * n.next();
            const F x = k % 7 == 0 ? F { a, b } : k % 7 == 1 ? F { a, a } : k % 7 == 2 ? F { a, 0.0f } : k % 7 == 3 ? F { 0.2f * a, a }
                      : k % 7 == 4 ? F { a, -a } : k % 7 == 5 ? F { 1.0e-4f * a, 1.0e-4f * b } : F {};
            const auto t = split (s, x);
            double l, c, r;
            p.next (x, l, c, r);
            off = std::max ({ off, std::fabs (t.left - l), std::fabs (t.centre - c), std::fabs (t.right - r) });
        }
        check (off < 2.0e-6, "the split, as the plain one" + at + ": " + num (off * 1e6) + "e-6");

        // A mono sound is all centre, to the bit, from the first sample.
        s.reset();
        bool exact = true;
        for (int i = 0; i < int (rate); ++i)
        {
            const float v = n.next() * (i % 5000 < 2500 ? 1.0f : 1.0e-3f);
            const auto t = split (s, { v, v });
            exact = exact && t.left == 0.0f && t.right == 0.0f && t.centre == v;
        }
        check (exact, "a mono sound is all centre, to the bit" + at);

        // On one side, only that side's; opposite, none of it the centre's; however loud.
        for (float level : { 1.0e-3f, 1.0f, 8.0f })
            for (int k = 0; k < 3; ++k)
            {
                s.reset();
                double l = 0, c = 0, r = 0, in = 0;
                for (int i = 0; i < int (rate); ++i)
                {
                    const float v = level * n.next();
                    const auto t = split (s, k == 0 ? F { v, 0.0f } : k == 1 ? F { 0.0f, v } : F { v, -v });
                    if (i < rate / 2) continue;
                    l += t.left * t.left; c += t.centre * t.centre; r += t.right * t.right; in += v * v;
                }
                check (c < 1e-6 * in && (k == 1 ? l < 1e-9 * in : std::fabs (dB (l / in)) < 0.1) && (k == 0 ? r < 1e-9 * in : std::fabs (dB (r / in)) < 0.1),
                       "one side is one side, " + std::to_string (k) + ", " + num (level) + at);
            }
        // Back to centred within a tenth of a second or two.
        for (int i = 0; i < int (rate * 0.5); ++i) { const float v = n.next(); (void) split (s, { v, 0.0f }); }
        double rest = 0;
        for (int i = 0; i < int (rate * 0.5); ++i) { const float v = 0.3f * n.next(); const auto t = split (s, { v, v }); if (i > rate * 0.45) rest = std::max (rest, double (std::fabs (t.left))); }
        check (rest < 0.01, "and it follows" + at + ": " + num (rest));
    }
    {
        px::Sides a, b;
        a.prepare (48000.0);
        b.prepare (48000.0);
        Noise n;
        bool ok = true;
        for (std::uint32_t bits : { 0x7fc00000u, 0xffc00000u, 0x7f800000u, 0xff800000u })
            for (int i = 0; i < 4000; ++i)
            {
                F x { n.next(), n.next() }, y = x;
                if (i % 40 == 3) { fill (x.left, bits); y.left = 0.0f; }
                if (i % 40 == 9) { fill (x.right, bits); y.right = 0.0f; }
                const auto t = split (a, x), u = split (b, y);
                ok = ok && px::isFinite (t.left) && px::isFinite (t.centre) && px::isFinite (t.right) && t.left == u.left && t.centre == u.centre && t.right == u.right;
            }
        check (ok, "a bad sample is silence");
        float huge = 0.0f;
        fill (huge, 0x7f61b1e6u);
        px::Sides c, d;
        c.prepare (48000.0);
        d.prepare (48000.0);
        float most = 0.0f;
        for (int i = 0; i < 4800; ++i) { const auto t = split (c, { huge, i % 2 ? huge : -huge }); ok = ok && px::isFinite (t.left) && px::isFinite (t.centre) && px::isFinite (t.right); most = std::max (most, std::fabs (t.left)); }
        for (int i = 0; i < 48000 * 4; ++i) (void) split (c, {});
        double w = 0;
        for (int i = 0; i < 48000; ++i) { const F x { n.next(), n.next() }; const auto t = split (c, x), u = split (d, x); if (i > 24000) w = std::max (w, double (std::fabs (t.left - u.left))); }
        check (ok && most > 1.0e5f && most < 1.0e7f && w < 1e-3, "a huge one is held, and goes: " + num (most) + ", " + num (w));
        // Reset leaves nothing.
        c.reset();
        d.reset();
        bool same = true;
        for (int i = 0; i < 4800; ++i) { const F x { n.next(), n.next() }; const auto t = split (c, x), u = split (d, x); same = same && t.left == u.left && t.centre == u.centre; }
        check (same, "reset begins again");
    }
}

int main()
{
    sides();

    {
        const W p;
        check (p.reverb.left == 1.0f && p.reverb.centre == 1.0f && p.reverb.right == 1.0f && p.echo.left == 0.0f && p.echo.centre == 0.0f && p.echo.right == 0.0f
               && p.halo.left == 0.0f && p.halo.centre == 0.0f && p.halo.right == 0.0f && p.shimmer.amount == 0.5f && p.shimmer.interval == 12
               && p.shimmer.feedback == 0.4f && p.shimmer.tone == 6000.0f, "the defaults");
        const px::Params c;
        check (c.reverb.left == 1.0f && c.reverb.centre == 1.0f && c.reverb.right == 1.0f && c.echo.left == 0.0f && c.echo.centre == 0.0f && c.echo.right == 0.0f
               && c.halo.left == 0.0f && c.halo.centre == 0.0f && c.halo.right == 0.0f && c.shimmer.amount == 0.5f && c.shimmer.interval == 12
               && c.shimmer.feedback == 0.4f && c.shimmer.tone == 6000.0f && c.delay.seconds == 0.25f, "and the chain's");
        px::Wet a, b = made (48000.0, p);
        a.prepare (48000.0);
        a.setParams (p);
        a.reset();
        const auto in = noise (48000.0, 0.5);
        check (worst (play (a, in), play (b, in)) == 0.0, "the same from prepare");
    }

    for (double rate : { 44100.0, 48000.0, 96000.0, 192000.0 })
    {
        const std::string at = " at " + num (rate);
        const auto in = notes (rate, 0.8);

        // Each of the nine by itself, and all together.
        for (int k = 0; k < 14; ++k)
        {
            // Shimmer from the left alone, at 192 kHz and nowhere else (John, D-65): nudged in
            // its last bit the same code differs from itself there by -71 dB.
            if (k == 6 && rate > 150000.0) continue;
            W p = only (k < 9 ? k : -1, 0.8f);
            if (k >= 9)
            {
                Noise n;
                n.s = 31u * unsigned (k);
                auto u = [&n] { return 0.5f + 0.5f * n.next(); };
                for (int i = 0; i < 5; ++i) (void) u();
                p.reverb = { u(), u(), u() };
                p.echo = { u(), u(), u() };
                p.halo = { u(), u(), u() };
                p.space.a = { u(), 0.4f + 3.0f * u(), 2000.0f + 14000.0f * u(), 60.0f * u() };
                p.space.b = { u(), 0.4f + 3.0f * u(), 2000.0f + 14000.0f * u(), 60.0f * u() };
                p.space.link = k % 2 ? u() : 1.0f;
                p.space.morph = k % 3 ? 2.0f * u() - 1.0f : 0.0f;
                p.space.pan = k % 2 ? 0.0f : 2.0f * u() - 1.0f;
                p.space.width = k % 3 ? 2.0f * u() : 1.0f;
                p.space.level = u();
                p.shimmer = { u(), k % 2 ? 12 : 7, 0.5f * u(), 2000.0f + 10000.0f * u() };
                p.delay.seconds = 0.01f + 0.2f * u();
                p.delay.feedback = 0.8f * u();
                p.delay.pingpong = u();
                p.delay.width = 2.0f * u();
                p.space.shimmer.amount = 1.0f;          // not used
            }
            // Shimmer from one side: a chord that stays on it (John, D-65). Where the two
            // sides beat so does the split, and nudged in its last bit the same code differs
            // from itself by -43 to -81 dB.
            auto x = in;
            if (k == 6) for (F& f : x) f.right = 0.0f;
            if (k == 8) for (F& f : x) f.left = 0.0f;
            px::Wet w = made (rate, p);
            const Pair got = play (w, x), want = plain (rate, p, x);
            // With shimmer, -60: it does not repeat itself to -80 on every compiler, nudged
            // in its last bit (John, D-65). Without, -80.
            check (apart (got, want) < (k < 6 ? -80.0 : -60.0) && power (want) > 0.01, "as the plain one, " + std::to_string (k) + at + ": " + num (apart (got, want)) + " dB");
        }

        // Nothing sent, nothing heard; and nothing set, nothing heard or running.
        {
            W p;
            p.reverb = p.echo = p.halo = { 1.0f, 1.0f, 1.0f };
            px::Wet w = made (rate, p);
            check (! w.running(), "new, nothing runs" + at);
            const Pair o = play (w, std::vector<F> (std::size_t (rate * 0.5)));
            check (power (o) == 0.0 && w.running(), "nothing sent is nothing heard" + at);
            px::Wet z = made (rate, only (-1));
            check (power (play (z, in)) == 0.0 && ! z.running(), "with all nine at 0 nothing runs" + at);
        }

        // Moving each: a steady sound, unlike on the two sides, and what it makes by itself.
        for (int which = 0; which < 12; ++which)
        {
            auto set = [which] (bool up)
            {
                W p;
                p.reverb = p.echo = p.halo = { 0.6f, 0.6f, 0.6f };
                p.shimmer.feedback = 0.3f;
                float* all[9] { &p.reverb.left, &p.reverb.centre, &p.reverb.right, &p.echo.left, &p.echo.centre, &p.echo.right, &p.halo.left, &p.halo.centre, &p.halo.right };
                if (which < 9) *all[which] = up ? 1.0f : 0.0f;
                if (which == 9) p.reverb = p.echo = p.halo = up ? px::Amounts { 1.0f, 1.0f, 1.0f } : px::Amounts {};
                if (which == 10) p.shimmer.amount = up ? 1.0f : 0.0f;
                if (which == 11) p.delay.seconds = up ? 0.375f : 0.25f;
                return p;
            };
            std::vector<F> x;
            for (int i = 0; i < int (rate * 2.5); ++i) x.push_back ({ float (0.3 * std::sin (kTwoPi * 100.0 * i / rate)), float (0.3 * std::sin (kTwoPi * 150.0 * i / rate)) });
            auto step = [rate] (const Pair& o) { double w = 0; for (std::size_t i = std::size_t (rate * 0.8); i < o.l.size(); ++i) w = std::max ({ w, std::fabs (o.l[i] - o.l[i - 1]), std::fabs (o.r[i] - o.r[i - 1]) }); return w; };
            double still = 0;
            for (bool up : { false, true }) { px::Wet w = made (rate, set (up)); still = std::max (still, step (play (w, x))); }
            px::Wet w = made (rate, set (false));
            Pair o;
            for (std::size_t i = 0; i < x.size(); ++i)
            {
                if (i % std::size_t (rate * 0.27) == 0) w.setParams (set ((i / std::size_t (rate * 0.27)) % 2 == 1));
                const F y = run (w, x[i], true);
                o.l.push_back (y.left);
                o.r.push_back (y.right);
            }
            check (step (o) < 1.5 * still, "no clicks, " + std::to_string (which) + at + ": " + num (step (o) / still));
        }

        // 20 ms ramps, on the delay, which has no memory of its own in the way.
        {
            W p = only (4), q = only (4, 0.0f);
            p.delay.seconds = q.delay.seconds = 0.005f;
            p.delay.feedback = q.delay.feedback = 0.0f;
            px::Wet still = made (rate, p), moved = still;
            double ratio = 0, most = 0;
            Noise n;
            for (int i = 0; i < int (rate * 0.3); ++i)
            {
                if (i == int (rate * 0.2)) moved.setParams (q);
                const float v = n.next();
                const F a = run (still, { v, v }, true), b = run (moved, { v, v }, true);
                const double t = i / rate - 0.205;
                if (t > 0.019 && t < 0.021) { ratio += double (b.left) * a.left; most += double (a.left) * a.left; }
            }
            check (std::fabs (ratio / most - 0.368) < 0.03, "20 ms ramps" + at + ": " + num (ratio / most));
        }
    }

    // The whole tail of each, then nothing, then begun again as new.
    for (int k : { 0, 1, 2 })
    {
        W p = only (k == 0 ? 1 : k == 1 ? 4 : 7);
        p.space.a.decay = 0.4f;
        p.delay.seconds = 0.9f;
        p.delay.feedback = 0.3f;
        px::Wet w = made (48000.0, p);
        auto in = notes (48000.0, 0.4);
        for (auto& f : in) f.right = f.left;
        const std::vector<F> none (48000 * 5);
        Pair a = play (w, in);
        const Pair b = play (w, none, false);
        std::vector<F> whole = in;
        whole.insert (whole.end(), none.begin(), none.end());
        const Pair want = plain (48000.0, p, whole);
        a.l.insert (a.l.end(), b.l.begin(), b.l.end());
        a.r.insert (a.r.end(), b.r.begin(), b.r.end());
        check (worst (a, want) < 2.0e-6 && power (b) > 1e-4, "the whole tail, " + std::to_string (k) + ": " + num (worst (a, want) * 1e6) + "e-6");
        int more = 0;
        while (w.running() && more < 48000 * 60) { (void) run (w, {}, false); ++more; }
        check (! w.running() && power (play (w, none, false)) == 0.0, "then nothing, " + std::to_string (k) + " after " + num (more / 48000.0) + " s");
        Pair again = play (w, in), first;
        first.l.assign (want.l.begin(), want.l.begin() + std::ptrdiff_t (in.size()));
        first.r.assign (want.r.begin(), want.r.begin() + std::ptrdiff_t (in.size()));
        check (worst (again, first) < 2.0e-6, "and begins as new, " + std::to_string (k) + ": " + num (worst (again, first) * 1e6) + "e-6");
    }
    // A slow delay is waited for: the first echo comes 6 s after the send has closed.
    {
        W p = only (4);
        p.delay.seconds = 6.0f;
        p.delay.feedback = 0.0f;
        px::Wet w = made (48000.0, p);
        for (int i = 0; i < 480; ++i) (void) run (w, { 0.5f, 0.5f }, true);
        double heard = 0;
        bool all = true;
        for (int i = 0; i < 48000 * 6; ++i) { all = all && w.running(); heard = std::max (heard, double (std::fabs (run (w, {}, false).left))); }
        check (all && heard > 0.1, "a slow echo is waited for: " + num (heard));
    }
    // Each stops by itself while another goes on, and only what is wanted begins.
    {
        W p = only (1);
        p.space.a.decay = 0.3f;
        px::Wet w = made (48000.0, p);
        (void) play (w, notes (48000.0, 0.3));
        W q = only (4);
        q.space.a.decay = 0.3f;
        w.setParams (q);
        (void) play (w, notes (48000.0, 4.0));
        W none = q;
        none.echo = {};
        px::Wet d = made (48000.0, none);
        (void) play (d, notes (48000.0, 0.3));
        d.setParams (q);
        (void) play (d, notes (48000.0, 4.0));
        const auto in = noise (48000.0, 0.5);
        check (worst (play (w, in), play (d, in)) < 2.0e-6, "one goes while another stays");
        // Closed and opened again before it has died away, it is not begun again.
        px::Wet e = made (48000.0, only (1));
        (void) play (e, notes (48000.0, 0.5));
        e.setParams (only (-1));
        (void) play (e, std::vector<F> (4800));
        e.setParams (only (1));
        double heard = 0;
        for (int i = 0; i < 2000; ++i) heard = std::max (heard, double (std::fabs (run (e, {}, true).left)));
        check (heard > 1e-3, "opened again in its tail, the tail goes on: " + num (heard));
    }

    // The drift, from the taps themselves: how far the first arrival of the first line
    // wanders, heard by sending clicks through it and nothing else. A long decay and a
    // long line, so that one click's echo is over before the next.
    for (double rate : { 48000.0, 192000.0 })
    {
        double went[4] {};
        const float times[4] { 0.0f, 1.0f, 4.0f, 99.0f };
        for (int k = 0; k < 4; ++k)
        {
            px::Fdn f;
            f.setDrift (times[k]);
            if (k == 1) { float bad = 0.0f; for (std::uint32_t bits : { 0x7fc00000u, 0x7f800000u }) { fill (bad, bits); f.setDrift (bad); } }
            f.prepare (rate);
            f.setSize (0.2f); f.setDecay (0.2f); f.setDamp (20000.0f);
            f.snap();
            const int first = f.lengths()[0], every = int (rate * 0.5), reach = int (rate * 0.0016);
            double low = 1e9, high = -1e9;
            for (int i = 0; i < int (rate * 12); ++i)
            {
                static double sum = 0, when = 0;
                if (i % every == 0) sum = when = 0;
                const double y = double (f.process (i % every == 0 ? 1.0f : 0.0f));
                const int age = i % every - first;
                if (age > -4 && age < reach) { sum += std::fabs (y); when += std::fabs (y) * age; }
                if (age == reach && sum > 1e-4) { low = std::min (low, when / sum); high = std::max (high, when / sum); }
            }
            went[k] = (high - low) / rate * 1000;
        }
        // 0.15 ms either way at 1; clicks every half second do not meet both ends.
        check (went[0] < 0.01 && went[1] > 0.2 && went[1] < 0.32 && std::fabs (went[2] / went[1] - 4.0) < 0.4 && std::fabs (went[3] - went[2]) < 0.01,
               "the drift moves the taps as far as it says at " + num (rate) + ": " + num (went[0]) + ", " + num (went[1]) + ", " + num (went[2]) + ", " + num (went[3]) + " ms");
        // And of both rooms.
        px::Space a, b;
        b.setDrift (4.0f);
        for (auto* s : { &a, &b }) { s->prepare (rate); s->restart(); }
        double l = 0, r = 0;
        Noise n;
        for (int i = 0; i < int (rate * 0.6); ++i) { const float x = n.next(); const F u = a.feed (x, x), v = b.feed (x, x); l = std::max (l, double (std::fabs (u.left - v.left))); r = std::max (r, double (std::fabs (u.right - v.right))); }
        check (l > 0.01 && r > 0.01, "in both rooms at " + num (rate));
    }
    // A bad number straight to either room is silence.
    for (int k : { 0, 1 })
        for (std::uint32_t bits : { 0x7fc00000u, 0x7f800000u, 0xff800000u })
        {
            px::Space a, b;
            for (auto* s : { &a, &b }) { s->prepare (48000.0); s->restart(); }
            Noise n;
            bool same = true;
            for (int i = 0; i < 24000; ++i)
            {
                float x[2] { n.next(), n.next() }, y[2] { x[0], x[1] };
                if (i % 50 == 3) { fill (x[k], bits); y[k] = 0.0f; }
                const F u = a.feed (x[0], x[1]), v = b.feed (y[0], y[1]);
                same = same && px::isFinite (u.left) && px::isFinite (u.right) && u.left == v.left && u.right == v.right;
            }
            check (same, "a bad number to room " + std::to_string (k) + " is silence");
        }
    // Set while nothing is sent, an amount is there when something is, with no ramp.
    for (int k = 0; k < 9; ++k)
    {
        px::Wet a = made (48000.0, only (k, 0.1f)), b = made (48000.0, only (k, 0.9f));
        a.setParams (only (k, 0.9f));
        for (int i = 0; i < 48000; ++i) (void) run (a, {}, false);
        auto in = notes (48000.0, 0.4);
        for (F& f : in) { if (k % 3 == 0) f.right = 0.0f; else if (k % 3 == 2) f.left = 0.0f; else f.right = f.left; }
        const Pair x = play (a, in), y = play (b, in);
        check (apart (x, y) < -80.0 && ! (power (y) < 1e-4), "set while idle it is there, " + std::to_string (k) + ": " + num (apart (x, y)) + " dB");
    }
    // A snap jumps the shimmer's settings and the delay's as well.
    for (int k : { 4, 7 })
    {
        W p = only (k), q = only (k);
        q.space.level = k == 7 ? 0.0f : 1.0f;
        q.delay.level = k == 4 ? 0.0f : 1.0f;
        px::Wet w = made (48000.0, p);
        auto in = notes (48000.0, 0.8);
        for (F& f : in) f.right = f.left;
        (void) play (w, in);
        w.setParams (q);
        w.snap();
        check (power (play (w, in)) == 0.0, "a snap jumps all of it, " + std::to_string (k));
    }

    // Reset, prepare, snap, and settings made before.
    {
        W p;
        p.reverb = p.echo = p.halo = { 0.4f, 0.7f, 0.9f };
        const auto in = noise (48000.0, 0.6);
        px::Wet a = made (48000.0, p);
        const Pair first = play (a, in);
        a.reset();
        check (! a.running() && worst (play (a, in), first) == 0.0, "reset begins again");
        a.reset();
        check (power (play (a, std::vector<F> (48000))) == 0.0, "with nothing left");
        px::Wet b;
        b.setParams (p);
        b.prepare (192000.0);
        b.prepare (48000.0);
        check (worst (play (b, in), first) == 0.0, "settings outlive prepare, at whatever rate");
        px::Wet c = made (48000.0, W {});
        (void) play (c, in);
        c.setParams (only (-1));
        c.snap();
        (void) run (c, {}, true);
        px::Wet e = made (48000.0, only (4));
        e.setParams (only (-1));
        e.snap();
        check (power (play (e, in)) == 0.0, "a snap is at once");
    }
    // Held to the range, bad settings, bad samples.
    {
        const auto in = noise (48000.0, 0.4);
        for (int k = 0; k < 9; ++k)
        {
            px::Wet a = made (48000.0, only (k, 9.0f)), b = made (48000.0, only (k, 1.0f)), c = made (48000.0, only (k, -9.0f));
            check (worst (play (a, in), play (b, in)) == 0.0 && power (play (c, in)) == 0.0 && ! c.running(), "held to the range, " + std::to_string (k));
            for (std::uint32_t bits : { 0x7fc00000u, 0x7f800000u, 0xff800000u })
            {
                float bad = 0.0f;
                fill (bad, bits);
                W p = only (k, 0.5f), q = only (k, 0.5f);
                float* all[9] { &q.reverb.left, &q.reverb.centre, &q.reverb.right, &q.echo.left, &q.echo.centre, &q.echo.right, &q.halo.left, &q.halo.centre, &q.halo.right };
                *all[k] = bad;
                px::Wet d = made (48000.0, p), e = made (48000.0, p);
                d.setParams (q);
                check (worst (play (d, in), play (e, in)) == 0.0, "a bad one is ignored, " + std::to_string (k));
            }
        }
        W p;
        p.reverb = p.echo = p.halo = { 1.0f, 1.0f, 1.0f };
        for (std::uint32_t bits : { 0x7fc00000u, 0x7f800000u, 0xff800000u })
        {
            px::Wet a = made (48000.0, p), b = made (48000.0, p);
            bool same = true;
            for (std::size_t i = 0; i < in.size(); ++i)
            {
                F x = in[i], y = in[i];
                if (i % 50 == 3) { fill (x.left, bits); y.left = 0.0f; }
                const F u = run (a, x, true), v = run (b, y, true);
                same = same && px::isFinite (u.left) && px::isFinite (u.right) && u.left == v.left && u.right == v.right;
            }
            check (same, "a bad sample is silence");
        }
    }

    // Always dies away, at its worst (rule 6).
    for (double rate : { 44100.0, 48000.0, 96000.0, 192000.0 })
        for (int semi : { -5, 12 })
        {
            W p;
            p.reverb = p.echo = p.halo = { 1.0f, 1.0f, 1.0f };
            p.space.a = { 0.0f, 2.0f, 20000.0f, 0.0f };
            p.shimmer = { 1.0f, semi, 0.9f, 16000.0f };
            p.delay.seconds = 0.05f;
            p.delay.feedback = 0.95f;
            p.delay.pingpong = 0.5f;
            p.delay.tone = 20000.0f;
            px::Wet w = made (rate, p);
            const Pair o = play (w, noise (rate, 9.0, 3.0, 1.0f));
            double most = 0;
            for (double v : o.l) most = std::max (most, std::fabs (v));
            const double end = dB (power (o, std::size_t (rate * 8.5)) / rate);
            check (most < 14.0 && end < -40.0, "dies away, " + std::to_string (semi) + " at " + num (rate) + ": peak " + num (most) + ", " + num (end) + " dB 5.5 s later");
        }

    // In the chain: each of these settings, by itself, against this alone.
    for (int k = 0; k < 24; ++k)
    {
        px::Params p;
        p.perBand = true;
        p.ceiling = 1.0e6f;
        p.send = p.sendLow = p.sendHigh = 1.0f;
        p.reverb = { 0.5f, 0.5f, 0.5f };
        p.echo = { 0.4f, 0.4f, 0.4f };
        p.halo = { 0.3f, 0.3f, 0.3f };
        p.space.link = 0.5f;
        float* all[9] { &p.reverb.left, &p.reverb.centre, &p.reverb.right, &p.echo.left, &p.echo.centre, &p.echo.right, &p.halo.left, &p.halo.centre, &p.halo.right };
        if (k < 9) *all[k] = 0.9f;
        switch (k)
        {
            case 9: p.shimmer.amount = 1.0f; break;      case 10: p.shimmer.interval = 7; break;
            case 11: p.shimmer.feedback = 0.0f; break;   case 12: p.shimmer.tone = 1500.0f; break;
            case 13: p.delay.seconds = 0.1f; break;      case 14: p.delay.feedback = 0.7f; break;
            case 15: p.delay.pingpong = 0.2f; break;     case 16: p.delay.tone = 1500.0f; break;
            case 17: p.delay.width = 0.3f; break;        case 18: p.delay.pan = 0.6f; break;
            case 19: p.delay.level = 0.4f; break;        case 20: p.space.a.size = 0.9f; break;
            case 21: p.space.level = 0.4f; break;        case 22: p.horizon = 500.0f; break;
            default: break;
        }
        const auto in = notes (48000.0, 0.8);
        px::Chain chain;
        chain.prepare (48000.0, 64);
        chain.setParams (p);
        chain.snapSmoothers();
        W q { p.placed(), p.shimmer, p.delay, p.reverb, p.echo, p.halo };
        px::Wet w = made (48000.0, q);
        Pair got, want;
        for (std::size_t i = 0; i < in.size(); i += 64)
        {
            float l[64], r[64];
            const std::size_t n = std::min<std::size_t> (64, in.size() - i);
            for (std::size_t j = 0; j < n; ++j) { l[j] = in[i + j].left; r[j] = in[i + j].right; }
            chain.process (l, r, n);
            for (std::size_t j = 0; j < n; ++j) { got.l.push_back (double (l[j]) - in[i + j].left); got.r.push_back (double (r[j]) - in[i + j].right); }
        }
        want = play (w, in);
        check (apart (got, want) < -80.0, "in the chain, " + std::to_string (k) + ": " + num (apart (got, want)) + " dB");
    }
    // And the chain waits for a slow echo, and then nulls.
    {
        px::Params p;
        p.perBand = true;
        p.send = p.sendLow = p.sendHigh = 1.0f;
        p.reverb = {};
        p.echo = { 0.0f, 1.0f, 0.0f };
        p.delay.seconds = 3.0f;
        p.delay.feedback = 0.0f;
        px::Chain c;
        c.prepare (48000.0, 64);
        c.setParams (p);
        c.snapSmoothers();
        Noise n;
        auto feed = [&c, &n] (int frames, bool on) { double most = 0; for (int i = 0; i < frames; i += 64) { float l[64], r[64], x[64]; for (int j = 0; j < 64; ++j) x[j] = l[j] = r[j] = on ? 0.2f * n.next() : 0.0f; c.process (l, r, 64); for (int j = 0; j < 64; ++j) most = std::max ({ most, double (std::fabs (l[j] - x[j])), double (std::fabs (r[j] - x[j])) }); } return most; };
        (void) feed (4800, true);
        p.send = p.sendLow = p.sendHigh = 0.0f;
        c.setParams (p);
        check (feed (48000 * 2, false) < 1e-6 && feed (48000 * 2, false) > 0.01, "the chain waits for a slow echo");
        (void) feed (48000 * 10, false);
        check (feed (48000, true) == 0.0, "and then it nulls");
    }

    if (fails > 0) std::printf ("\n%d failed\n", fails);
    else std::printf ("\nall good\n");
    return fails ? 1 : 0;
}
