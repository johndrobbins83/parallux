// Distance: nothing at 0, the numbers it claims at the rest, and no clicks between.
#include "above/distance.h"
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <initializer_list>
#include <string>
#include <utility>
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
static std::uint32_t bitsOf (const float& f) { std::uint32_t b; std::memcpy (&b, &f, sizeof b); return b; }
static std::string num (double v) { return std::to_string (v); }
static double dB (double v) { return 20.0 * std::log10 (std::max (v, 1e-12)); }

struct Noise
{
    std::uint32_t s = 1;
    float next() { s = s * 1664525u + 1013904223u; return float (s >> 8) / 8388608.0f - 1.0f; }
};

// Level of a sine through one of these, direct and sent, in dB. A whole number of
// cycles of anything that is a multiple of 10 Hz.
struct Level { double direct, send; };
// One copy of the code for both channels: inlined in two places, fast-math may
// round them apart.
#if defined (_MSC_VER)
#define ONE_COPY __declspec (noinline)
#else
#define ONE_COPY __attribute__ ((noinline))
#endif
ONE_COPY static void run (px::Distance& d, float& l, float& r, px::StereoFrame& f) { d.process (l, r, f); }

ONE_COPY static Level through (px::Distance& d, double rate, double hz, int ch)
{
    const int n = int (rate * 0.5), skip = int (rate * 0.1);
    double c[2] {}, s[2] {};
    for (int i = 0; i < n; ++i)
    {
        const double p = kTwoPi * hz * i / rate;
        float x[2] { 0.0f, 0.0f };
        x[ch] = float (0.5 * std::sin (p));
        px::StereoFrame f;
        run (d, x[0], x[1], f);
        if (i < skip) continue;
        const float out[2] { x[ch], ch == 0 ? f.left : f.right };
        for (int k : { 0, 1 }) { c[k] += out[k] * std::cos (p); s[k] += out[k] * std::sin (p); }
    }
    const double scale = 4.0 / (n - skip);
    return { dB (std::hypot (c[0], s[0]) * scale), dB (std::hypot (c[1], s[1]) * scale) };
}

static Level level (double rate, double hz, float distance, float air, int ch = 0)
{
    px::Distance d;
    d.prepare (rate);
    d.setDistance (distance);
    d.setAir (air);
    d.snap();
    return through (d, rate, hz, ch);
}

// Two bilinear one-poles, worked out apart from the code under test.
static double airDb (double rate, double hz, double cutoff)
{
    const double w = std::tan (kTwoPi / 2 * hz / rate) / std::tan (kTwoPi / 2 * cutoff / rate);
    return -20.0 * std::log10 (1.0 + w * w);
}

// Where an impulse comes out of the pre-delay, or -1.
static int arrival (px::PreDelay& p, int n)
{
    int at = -1;
    for (int i = 0; i < n; ++i)
        if (p.process ({ i == 0 ? 1.0f : 0.0f, 0.0f }).left == 1.0f) at = i;
    return at;
}

static void atRate (double rate)
{
    const std::string at = " at " + num (rate);

    // Nothing at 0, to the bit, whatever the air; and 0 is the default.
    for (float air : { -1.0f, 1000.0f, 20000.0f })
    {
        px::Distance d;
        d.prepare (rate);
        if (air > 0) { d.setAir (air); d.snap(); }
        Noise n;
        bool same = true, silent = true;
        for (int i = 0; i < 20000; ++i)
        {
            const float l = n.next(), r = n.next();
            float a = l, b = r;
            px::StereoFrame f;
            d.process (a, b, f);
            same = same && bitsOf (a) == bitsOf (l) && bitsOf (b) == bitsOf (r);
            silent = silent && f.left == 0.0f && f.right == 0.0f;
        }
        check (same && silent && d.settled(), "untouched at 0" + at);
    }

    // The default air, set by nobody.
    {
        px::Distance d;
        d.prepare (rate);
        d.setDistance (1.0f);
        d.snap();
        check (std::fabs (through (d, rate, 6000.0, 0).direct + 12.0 + 6.0206) < 0.02, "the default air is 6 kHz" + at);
    }

    // Level and send, against what they say.
    for (float d : { 0.1f, 0.25f, 0.5f, 0.75f, 1.0f })
        for (int ch : { 0, 1 })
        {
            const Level v = level (rate, 1000.0, d, 20000.0f, ch);
            check (std::fabs (v.direct + 12.0 * d) < 0.01, "direct at " + num (d) + at + ": " + num (v.direct));
            check (std::fabs (v.send - dB (0.5011872 * d)) < 0.01, "send at " + num (d) + at + ": " + num (v.send));
        }

    // The air's shape, on both.
    for (float d : { 0.1f, 0.5f, 1.0f })
        for (float air : { 1000.0f, 6000.0f, 18000.0f })
            for (double hz : { 100.0, 1000.0, 3000.0, 6000.0, 12000.0, 18000.0 })
            {
                const double cutoff = std::min (24000.0 * std::pow (air / 24000.0, double (d)), 0.49 * rate);
                const double want = airDb (rate, hz, cutoff);
                const Level v = level (rate, hz, d, air, 1), u = level (rate, hz, d, air, 0);
                // Each against the reference, and alike to the bit.
                const double apart = std::max (std::fabs (u.direct - v.direct), std::fabs (u.send - v.send));
                bool ok = u.direct == v.direct && u.send == v.send;
                for (const Level& e : { u, v })
                    ok = ok && std::fabs (e.direct + 12.0 * d - want) < 0.05 && std::fabs (e.send - dB (0.5011872 * d) - want) < 0.05;
                check (ok,
                       "air " + num (air) + ", distance " + num (d) + ", " + num (hz) + " Hz" + at + ": "
                       + num (v.direct + 12.0 * d) + ", wanted " + num (want) + ", apart " + num (apart * 1.0e6) + "e-6");
            }

    // Neither end of the filter has a step, and the travel between has none.
    check (level (rate, 12000.0, 1.0f, 20000.0f).direct + 12.0 > -0.01, "open at 20 kHz" + at);
    check (level (rate, 12000.0, 1.0f, 19990.0f).direct + 12.0 > -0.05, "all but open just under" + at);
    check (level (rate, 12000.0, 0.0005f, 1000.0f).direct > -0.1, "and at the near end" + at);
    // Half way through each fade: a low tone, where the filter turns the phase little.
    for (const auto& [d, air] : { std::pair<float, float> { 0.05f, 1000.0f }, { 1.0f, 19000.0f } })
    {
        const double cutoff = std::min (24000.0 * std::pow (air / 24000.0, double (d)), 0.49 * rate);
        const double w = std::tan (kTwoPi / 2 * 3000.0 / rate) / std::tan (kTwoPi / 2 * cutoff / rate), q = (1 + w * w) * (1 + w * w);
        const double re = 0.5 + 0.5 * (1 - w * w) / q, im = 0.5 * 2 * w / q;
        check (std::fabs (level (rate, 3000.0, d, air).direct + 12.0 * d - dB (std::hypot (re, im))) < 0.01, "half in at distance " + num (d) + at);
    }
    double last = 1.0, worst = 0.0;
    bool falling = true;
    for (int i = 0; i <= 100; ++i)
    {
        const double v = level (rate, 8000.0, float (i) * 0.01f, 6000.0f).direct;
        if (i > 0) { falling = falling && v < last; worst = std::max (worst, last - v); }
        last = v;
    }
    check (falling && worst < 0.5, "the whole travel falls smoothly, at most " + num (worst) + " dB a step" + at);

    // Moving it: no clicks, and it gets back to nothing at all. A 100 Hz sine
    // moves this much a sample by itself.
    const double own = 0.5 * kTwoPi * 100.0 / rate;
    {
        px::Distance d;
        d.prepare (rate);
        float lastL = 0, lastS = 0, stepL = 0, stepS = 0;
        for (int i = 0; i < int (rate * 2); ++i)
        {
            const int k = i / int (rate * 0.1);
            if (i % 64 == 0)
            {
                d.setDistance (k < 14 && k % 2 == 1 ? 1.0f : 0.0f);
                d.setAir (k % 4 < 2 ? 1000.0f : 20000.0f);
            }
            float l = float (0.5 * std::sin (kTwoPi * 100.0 * i / rate)), r = l;
            px::StereoFrame f;
            d.process (l, r, f);
            stepL = std::max (stepL, std::fabs (l - lastL));
            stepS = std::max (stepS, std::fabs (f.left - lastS));
            lastL = l; lastS = f.left;
        }
        check (stepL < 2.0 * own && stepS < 2.0 * own, "no clicks when moved" + at + ": " + num (stepL / own) + ", " + num (stepS / own));
        bool same = true;
        Noise n;
        for (int i = 0; i < 1000; ++i)
        {
            const float x = n.next();
            float l = x, r = -x;
            px::StereoFrame f;
            d.process (l, r, f);
            same = same && bitsOf (l) == bitsOf (x) && f.left == 0.0f;
        }
        check (same && d.settled(), "back at 0 it is untouched again" + at);
    }

    // The ramps: 63% of the way after 20 ms.
    {
        px::Distance d;
        d.prepare (rate);
        d.setAir (20000.0f);
        d.snap();
        d.setDistance (1.0f);
        check (! d.settled(), "moving is not settled" + at);
        px::StereoFrame f;
        float l = 0, r = 0;
        for (int i = 0; i < int (rate * 0.020); ++i) { l = r = 1.0f; f = {}; d.process (l, r, f); }
        const double s = f.left / 0.5011872, g = (1.0 - l) / (1.0 - std::pow (10.0, -0.6));
        check (std::fabs (s - 0.632) < 0.01 && std::fabs (g - 0.632) < 0.01, "20 ms ramps" + at + ": " + num (s) + ", " + num (g));
    }
    // The same for the filter: opened again, a tone comes back over the ramp.
    {
        px::Distance d;
        d.prepare (rate);
        d.setDistance (1.0f);
        d.setAir (1000.0f);
        d.snap();
        double before = 0, after = 0;
        for (int i = 0; i < int (rate * 0.2); ++i)
        {
            if (i == int (rate * 0.1)) d.setAir (20000.0f);
            float l = float (std::sin (kTwoPi * 7919.0 * i / rate)), r = 0;
            px::StereoFrame f;
            d.process (l, r, f);
            const double t = i / rate - 0.1;
            if (t >= 0.0 && t < 0.002) before = std::max (before, double (std::fabs (l)));
            if (t >= 0.095) after = std::max (after, double (std::fabs (l)));
        }
        check (before < 0.08 && after > 0.23, "the filter opens over the ramp" + at + ": " + num (before) + ", " + num (after));
    }

    // The pre-delay, in samples, with its two channels kept apart.
    for (float ms : { -1.0f, 0.0f, 0.5f, 18.0f, 77.7f, 120.0f })
    {
        px::PreDelay p;
        p.prepare (rate);
        if (ms >= 0) { p.setMs (ms); p.snap(); }
        const int want = int ((ms < 0 ? 18.0 : double (ms)) * 0.001 * rate + 0.5);
        int l = -1, r = -1, others = 0;
        for (int i = 0; i < int (rate * 0.4); ++i)
        {
            const auto o = p.process ({ i == 0 ? 0.75f : 0.0f, i == 3 ? 0.25f : 0.0f });
            if (o.left == 0.75f) l = i; else if (o.left != 0.0f) ++others;
            if (o.right == 0.25f) r = i; else if (o.right != 0.0f) ++others;
        }
        check (l == want && r == l + 3 && others == 0, "pre-delay " + num (ms) + at + ": " + num (l) + ", wanted " + num (want));
    }
    {
        px::PreDelay p;
        p.prepare (rate);
        float was = 0, step = 0;
        for (int i = 0; i < int (rate * 2); ++i)
        {
            if (i % 64 == 0) p.setMs ((i / int (rate * 0.05)) % 2 ? 120.0f : 3.0f);
            const float x = float (0.5 * std::sin (kTwoPi * 100.0 * i / rate));
            const auto o = p.process ({ x, x });
            if (i > int (rate * 0.2)) step = std::max (step, std::fabs (o.left - was));
            was = o.left;
        }
        check (step < 2.0 * own, "no clicks when the pre-delay moves" + at + ": " + num (step / own));
        p.setMs (40.0f);
        for (int i = 0; i < int (rate * 0.2); ++i) (void) p.process ({});
        const int got = arrival (p, int (rate * 0.2));
        check (got == int (double (40.0f) * 0.001 * rate + 0.5), "and it arrives" + at);
    }
}

int main()
{
    for (double rate : { 44100.0, 48000.0, 96000.0, 192000.0 })
        atRate (rate);

    // A crossfade of 20 ms, rather than a jump or a slide: with a constant in the
    // line before and nothing since, what is heard is the fade itself.
    {
        px::PreDelay p;
        p.prepare (48000.0);
        p.setMs (120.0f);
        p.snap();
        for (int i = 0; i < 6000; ++i) (void) p.process ({ 1.0f, 1.0f });
        for (int i = 0; i < 1000; ++i) (void) p.process ({});
        p.setMs (0.0f);
        bool straight = true;
        for (int i = 0; i < 960; ++i)
        {
            if (i == 300) p.setMs (120.0f);       // waits for the fade that is running
            if (i == 900) p.setMs (0.0f);
            const auto o = p.process ({});
            straight = straight && std::fabs (o.left - float (960 - i) / 960.0f) < 0.002f && o.right == o.left;
        }
        check (straight && p.process ({}).left == 0.0f, "the pre-delay crossfades over 20 ms");
    }

    // A mono sound stays mono to the bit, moving or still.
    for (double rate : { 44100.0, 48000.0, 96000.0, 192000.0 })
    {
        px::Distance d;
        d.prepare (rate);
        Noise n;
        bool alike = true;
        for (int i = 0; i < int (rate); ++i)
        {
            if (i % 64 == 0) { d.setDistance (0.5f + 0.5f * n.next()); d.setAir (10000.0f + 9000.0f * n.next()); }
            float l = n.next(), r = l;
            px::StereoFrame f;
            run (d, l, r, f);
            alike = alike && bitsOf (l) == bitsOf (r) && bitsOf (f.left) == bitsOf (f.right);
        }
        check (alike, "mono stays mono to the bit at " + num (rate));
    }

    // A second band adds to the send rather than replacing it.
    {
        px::Distance d;
        d.prepare (48000.0);
        d.setDistance (1.0f);
        d.snap();
        px::StereoFrame f { 0.25f, -0.25f };
        float l = 0.0f, r = 0.0f;
        d.process (l, r, f);
        check (f.left == 0.25f && f.right == -0.25f, "the send is added to");
    }

    // Reset leaves nothing behind, and starts where it was last set.
    {
        px::Distance d;
        px::PreDelay p;
        d.prepare (48000.0);
        p.prepare (48000.0);
        d.setDistance (1.0f);
        d.setAir (1000.0f);
        for (int i = 0; i < 9000; ++i)
        {
            float l = 1, r = -1;
            px::StereoFrame f;
            d.process (l, r, f);
            (void) p.process ({ 1.0f, 1.0f });
        }
        d.setDistance (0.5f);
        p.setMs (60.0f);
        d.reset();
        p.reset();
        check (d.settled(), "reset settles it");
        bool silent = true;
        for (int i = 0; i < 9000; ++i)
        {
            float l = 0, r = 0;
            px::StereoFrame f;
            d.process (l, r, f);
            const auto o = p.process (f);
            silent = silent && l == 0.0f && r == 0.0f && o.left == 0.0f && o.right == 0.0f;
        }
        check (silent, "reset leaves nothing behind");
        check (arrival (p, 9000) == 2880, "and the delay is the one last asked for");
    }

    // What was set before prepare is kept, at whatever rate.
    {
        px::Distance d;
        px::PreDelay p;
        d.setDistance (1.0f);
        d.setAir (2000.0f);
        p.setMs (50.0f);
        for (double rate : { 192000.0, 48000.0 }) { d.prepare (rate); p.prepare (rate); }
        check (d.settled(), "prepare settles it");
        check (std::fabs (through (d, 48000.0, 2000.0, 0).direct + 18.0206) < 0.02, "the settings outlive prepare");
        check (arrival (p, 9000) == 2400, "the pre-delay's too");
    }

    // And when nothing else has prepared it first.
    {
        px::Distance d;
        d.setDistance (1.0f);
        d.setAir (2000.0f);
        d.prepare (96000.0);
        check (std::fabs (through (d, 96000.0, 2000.0, 0).direct + 18.0206) < 0.02, "settings made before the first prepare");
        px::Distance e;
        e.prepare (192000.0);
        e.setDistance (0.5f);
        e.prepare (44100.0);
        const double want = -6.0 + airDb (44100.0, 6000.0, 12000.0);
        check (std::fabs (through (e, 44100.0, 6000.0, 0).direct - want) < 0.05, "or carried to another rate");
    }

    // Settled means all four ramps. Each case leaves one of them moving alone,
    // after the rest have come within 1e-5.
    struct Move { const char* what; float d0, air0, d1, air1; int ms; };
    for (const Move m : { Move { "gain", 0.1f, 20000.0f, 1.0f, 20000.0f, 217 }, Move { "send", 0.9f, 20000.0f, 1.0f, 20000.0f, 167 },
                          Move { "air", 1.0f, 2000.0f, 1.0f, 17000.0f, 150 }, Move { "blend", 1.0f, 18000.0f, 1.0f, 19900.0f, 200 } })
    {
        px::Distance d;
        d.prepare (48000.0);
        d.setDistance (m.d0);
        d.setAir (m.air0);
        d.snap();
        d.setDistance (m.d1);
        d.setAir (m.air1);
        float l = 0, r = 0;
        px::StereoFrame f;
        for (int i = 0; i < m.ms * 48; ++i) { l = r = 0.0f; d.process (l, r, f); }
        check (! d.settled(), std::string ("not settled while the ") + m.what + " moves");
        for (int i = 0; i < 48000; ++i) { l = r = 0.0f; d.process (l, r, f); }
        check (d.settled(), "and settled after");
    }

    // Out of range is held to the range.
    check (std::fabs (level (48000.0, 1000.0, 9.0f, 20000.0f).direct + 12.0) < 0.01, "no further than 100%");
    check (std::fabs (level (48000.0, 1000.0, -9.0f, 20000.0f).direct) < 0.001, "no nearer than 0");
    check (std::fabs (level (48000.0, 1000.0, 1.0f, 10.0f).direct + 18.0206) < 0.02, "air no lower than 1 kHz");
    check (std::fabs (level (48000.0, 1000.0, 1.0f, 1.0e6f).direct + 12.0) < 0.01, "air no higher than 20 kHz");
    for (float ms : { -50.0f, 5000.0f })
    {
        px::PreDelay p;
        p.prepare (48000.0);
        p.setMs (ms);
        p.snap();
        check (arrival (p, 20000) == (ms < 0 ? 0 : 5760), "the pre-delay is held to its range");
    }

    // Bad numbers do nothing lasting, and bad settings nothing at all.
    for (std::uint32_t bits : { 0x7fc00000u, 0xffc00000u, 0x7f800000u, 0xff800000u, 0x7f61b1e6u })   // the last is 3e38
    {
        for (int ch : { 0, 1 })
        {
            px::Distance d;
            px::PreDelay p;
            d.prepare (48000.0);
            p.prepare (48000.0);
            d.setDistance (1.0f);
            d.snap();
            bool finite = true, quiet = true;
            for (int i = 0; i < 48000; ++i)
            {
                float x[2] { 0.0f, 0.0f };
                if (i < 8) fill (x[ch], bits);
                px::StereoFrame f;
                d.process (x[0], x[1], f);
                const auto o = p.process (f);
                finite = finite && px::isFinite (x[0]) && px::isFinite (x[1]) && px::isFinite (o.left) && px::isFinite (o.right);
                if (i > 24000) quiet = quiet && x[0] == 0.0f && x[1] == 0.0f;
            }
            check (finite, "a bad number does not come out");
            check (quiet, "or stay");

            px::PreDelay q;
            q.prepare (48000.0);
            finite = true;
            for (int i = 0; i < 9000; ++i)
            {
                px::StereoFrame raw;
                if (i == 0) fill (ch == 0 ? raw.left : raw.right, bits);
                const auto o = q.process (raw);
                finite = finite && px::isFinite (o.left) && px::isFinite (o.right);
            }
            check (finite, "the pre-delay lets none through");
        }
        if (bits == 0x7f61b1e6u) continue;
        float bad = 0.0f;
        fill (bad, bits);
        px::Distance d;
        px::PreDelay p;
        d.prepare (48000.0);
        p.prepare (48000.0);
        d.setDistance (0.5f);
        d.setAir (2000.0f);
        p.setMs (30.0f);
        d.setDistance (bad);
        d.setAir (bad);
        p.setMs (bad);
        d.snap();
        p.snap();
        const double v = through (d, 48000.0, 6000.0, 0).direct;
        const double want = -6.0 + airDb (48000.0, 6000.0, std::sqrt (24000.0 * 2000.0));
        check (std::fabs (v - want) < 0.05 && arrival (p, 4800) == 1440, "a bad setting is ignored: " + num (v) + ", wanted " + num (want));
    }

    // Huge but finite, and swinging: the filter's memory must not overflow.
    for (float distance : { 0.05f, 0.5f, 1.0f })
    {
        px::Distance d;
        d.prepare (48000.0);
        d.setDistance (distance);
        d.snap();
        bool finite = true;
        for (int i = 0; i < 4800; ++i)
        {
            float l = i < 100 ? (i % 2 ? 3.0e38f : -3.0e38f) : 0.0f, r = i < 100 ? 3.0e38f : 0.0f;
            px::StereoFrame f;
            d.process (l, r, f);
            finite = finite && px::isFinite (l) && px::isFinite (r) && px::isFinite (f.left) && px::isFinite (f.right);
        }
        check (finite, "a huge swing stays finite");
    }

    // Long silence: the state goes to zero rather than fading for ever.
    {
        px::Distance d;
        d.prepare (48000.0);
        d.setDistance (1.0f);
        d.setAir (1000.0f);
        d.snap();
        float l = 1.0f, r = 1.0f;
        px::StereoFrame f;
        d.process (l, r, f);
        bool tiny = false;
        for (int i = 0; i < 48000; ++i)
        {
            l = r = 0.0f;
            d.process (l, r, f);
            tiny = tiny || (l != 0.0f && std::fabs (l) < 1.0e-30f);
        }
        check (! tiny && l == 0.0f && r == 0.0f, "no denormals");
    }

    if (fails > 0) std::printf ("\n%d failed\n", fails);
    else std::printf ("\nall good\n");
    return fails ? 1 : 0;
}
