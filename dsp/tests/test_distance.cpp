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
// round them apart. Nor cloned, which GCC may do for each channel.
PX_ONE_COPY static void run (px::Distance& d, float& l, float& r, px::StereoFrame& f) { d.process (l, r, f); }

PX_ONE_COPY static Level through (px::Distance& d, double rate, double hz, int ch)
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

static Level level (double rate, double hz, float distance, float air, int ch = 0, float horizon = 100.0f)
{
    px::Distance d;
    d.prepare (rate);
    d.setDistance (distance);
    d.setAir (air);
    d.setHorizon (horizon);
    d.snap();
    return through (d, rate, hz, ch);
}

// The law, worked out apart from the code under test (D-57).
struct Law { double m, fade, send, hz, blend; };
static Law law (double distance, double horizon, double air)
{
    Law l;
    l.m = std::exp (distance * std::log (horizon));
    l.fade = 6.0 * std::log (l.m) / std::log (2.0);
    const double in = std::min (1.0, distance / 0.15);
    l.send = -10.0 - l.fade / 4 + dB (in * in * (3 - 2 * in));
    l.hz = air <= 0 ? 1e9 : std::sqrt (6.0e9 / (l.m * air));
    l.blend = std::min (1.0, distance * 10) * (l.hz >= 24000 ? 0.0 : l.hz <= 14000 ? 1.0 : (24000 - l.hz) / 10000);
    return l;
}
// What the filter does at one frequency, the plain sound mixed in with it.
static double airAt (double rate, double hz, const Law& l)
{
    const double w = std::tan (kTwoPi / 2 * hz / rate) / std::tan (kTwoPi / 2 * std::min (l.hz, 0.49 * rate) / rate), q = (1 + w * w) * (1 + w * w);
    return dB (std::hypot (1 - l.blend + l.blend * (1 - w * w) / q, l.blend * 2 * w / q));
}

static void atRate (double rate)
{
    const std::string at = " at " + num (rate);

    // Nothing at 0, to the bit, whatever the air; and 0 is the default.
    for (float air : { -1.0f, 3.0f, 0.0f })
    {
        px::Distance d;
        d.prepare (rate);
        if (air >= 0) { d.setAir (air); d.setHorizon (1000.0f); d.snap(); }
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

    // The defaults, set by nobody: 71 metres, and air as air is.
    {
        px::Distance d;
        d.prepare (rate);
        d.setDistance (1.0f);
        d.snap();
        const Law l = law (1.0, 71.0, 1.0);
        check (std::fabs (through (d, rate, 6000.0, 0).direct + l.fade - airAt (rate, 6000.0, l)) < 0.02, "the defaults" + at);
    }

    // Level and send, against what they say.
    for (float d : { 0.1f, 0.25f, 0.5f, 0.75f, 1.0f })
        for (int ch : { 0, 1 })
        {
            for (float horizon : { 5.0f, 71.0f, 1000.0f })
            {
                const Level v = level (rate, 1000.0, d, 0.0f, ch, horizon);
                const Law l = law (d, horizon, 0.0);
                check (std::fabs (v.direct + l.fade) < 0.01, "direct at " + num (d) + " of " + num (horizon) + at + ": " + num (v.direct));
                check (std::fabs (v.send - l.send) < 0.01, "send at " + num (d) + " of " + num (horizon) + at + ": " + num (v.send));
            }
        }

    // The air's shape, on both.
    for (float d : { 0.1f, 0.5f, 1.0f })
        for (float air : { 0.2f, 1.0f, 3.0f })
            for (float horizon : { 20.0f, 1000.0f })
            for (double hz : { 100.0, 1000.0, 3000.0, 6000.0, 12000.0, 18000.0 })
            {
                const Law l = law (d, horizon, air);
                const double want = airAt (rate, hz, l);
                const Level v = level (rate, hz, d, air, 1, horizon), u = level (rate, hz, d, air, 0, horizon);
                // Each against the reference, and alike to the bit.
                const double apart = std::max (std::fabs (u.direct - v.direct), std::fabs (u.send - v.send));
                bool ok = u.direct == v.direct && u.send == v.send;
                for (const Level& e : { u, v })
                    ok = ok && std::fabs (e.direct + l.fade - want) < 0.05 && std::fabs (e.send - l.send - want) < 0.05;
                check (ok,
                       "air " + num (air) + ", distance " + num (d) + ", " + num (hz) + " Hz" + at + ": "
                       + num (v.direct + l.fade) + ", wanted " + num (want) + ", apart " + num (apart * 1.0e6) + "e-6");
            }

    // Neither end of the filter has a step, and the travel between has none.
    const Law whole = law (1.0, 100.0, 0.0);
    check (level (rate, 12000.0, 1.0f, 0.0f).direct + whole.fade > -0.01, "open with no air" + at);
    check (level (rate, 12000.0, 1.0f, 0.1042f).direct + whole.fade > -0.05, "all but open as it begins" + at);
    check (level (rate, 12000.0, 0.0005f, 3.0f).direct > -0.1, "and at the near end" + at);
    check (level (rate, 12000.0, 0.0005f, 3.0f).send < -80.0, "where the room has hardly begun" + at);
    // Half way through each fade: a low tone, where the filter turns the phase little.
    for (const auto& [d, air] : { std::pair<float, float> { 0.05f, 3.0f }, { 1.0f, 60.0f / 361.0f } })
    {
        const Law l = law (d, 100.0, air);
        check (std::fabs (level (rate, 3000.0, d, air).direct + l.fade - airAt (rate, 3000.0, l)) < 0.01 && (d < 0.5f || std::fabs (l.blend - 0.5) < 0.01), "part way in at distance " + num (d) + at);
    }
    // The whole falls all the way. Of a step of 1%, the even fade is the law's, held to
    // 0.01 dB; what the air adds on top of it is under 0.5 dB at 5 and 71 m (John,
    // D-58: the 0.5 was for both together, under the law before this one). At 1 km it
    // is 0.57, and the air there is held to the law above.
    for (float horizon : { 5.0f, 71.0f, 1000.0f })
    {
        double last = 1.0, lastAir = 0.0, worst = 0.0, even = 0.0;
        bool falling = true;
        for (int i = 0; i <= 100; ++i)
        {
            const double v = level (rate, 8000.0, float (i) * 0.01f, 1.0f, 0, horizon).direct, fade = law (i * 0.01, horizon, 1.0).fade, added = v + fade;
            if (i > 0)
            {
                falling = falling && v < last;
                worst = std::max (worst, lastAir - added);
                even = std::max (even, std::fabs (level (rate, 1000.0, float (i) * 0.01f, 0.0f, 0, horizon).direct + fade));
            }
            last = v;
            lastAir = added;
        }
        check (falling && (horizon > 71.0f || worst < 0.5) && even < 0.01, "the whole travel falls smoothly to " + num (horizon) + ", the air adding at most " + num (worst) + " dB a step" + at);
    }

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
                d.setAir (k % 4 < 2 ? 3.0f : 0.0f);
                d.setHorizon (k % 8 < 4 ? 1000.0f : 5.0f);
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
        d.setAir (0.0f);
        d.snap();
        d.setDistance (1.0f);
        check (! d.settled(), "moving is not settled" + at);
        px::StereoFrame f;
        float l = 0, r = 0;
        for (int i = 0; i < int (rate * 0.020); ++i) { l = r = 1.0f; f = {}; d.process (l, r, f); }
        const Law end = law (1.0, 71.0, 0.0);
        const double s = f.left / std::pow (10.0, end.send / 20), g = (1.0 - l) / (1.0 - std::pow (10.0, -end.fade / 20));
        check (std::fabs (s - 0.632) < 0.01 && std::fabs (g - 0.632) < 0.01, "20 ms ramps" + at + ": " + num (s) + ", " + num (g));
    }
    // The same for the filter: opened again, a tone comes back over the ramp.
    {
        px::Distance d;
        d.prepare (rate);
        d.setDistance (1.0f);
        d.setHorizon (1000.0f);
        d.setAir (3.0f);
        d.snap();
        const double loud = 0.2511886 * std::pow (10.0, law (1.0, 1000.0, 0.0).fade / 20);     // 0.25 comes out
        double before = 0, after = 0;
        for (int i = 0; i < int (rate * 0.2); ++i)
        {
            if (i == int (rate * 0.1)) d.setAir (0.0f);
            float l = float (loud * std::sin (kTwoPi * 7919.0 * i / rate)), r = 0;
            px::StereoFrame f;
            d.process (l, r, f);
            const double t = i / rate - 0.1;
            if (t >= 0.0 && t < 0.002) before = std::max (before, double (std::fabs (l)));
            if (t >= 0.095) after = std::max (after, double (std::fabs (l)));
        }
        check (before < 0.08 && after > 0.23, "the filter opens over the ramp" + at + ": " + num (before) + ", " + num (after));
    }

}

int main()
{
    for (double rate : { 44100.0, 48000.0, 96000.0, 192000.0 })
        atRate (rate);

    // A mono sound stays mono to the bit, moving or still.
    for (double rate : { 44100.0, 48000.0, 96000.0, 192000.0 })
    {
        px::Distance d;
        d.prepare (rate);
        Noise n;
        bool alike = true;
        for (int i = 0; i < int (rate); ++i)
        {
            if (i % 64 == 0) { d.setDistance (0.5f + 0.5f * n.next()); d.setAir (1.5f + 1.5f * n.next()); d.setHorizon (500.0f + 450.0f * n.next()); }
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
        d.prepare (48000.0);
        d.setDistance (1.0f);
        d.setAir (3.0f);
        for (int i = 0; i < 9000; ++i)
        {
            float l = 1, r = -1;
            px::StereoFrame f;
            d.process (l, r, f);
        }
        d.setDistance (0.5f);
        d.reset();
        check (d.settled(), "reset settles it");
        bool silent = true;
        for (int i = 0; i < 9000; ++i)
        {
            float l = 0, r = 0;
            px::StereoFrame f;
            d.process (l, r, f);
            silent = silent && l == 0.0f && r == 0.0f && f.left == 0.0f && f.right == 0.0f;
        }
        check (silent, "reset leaves nothing behind");
    }

    // What was set before prepare is kept, at whatever rate.
    {
        px::Distance d;
        d.setDistance (1.0f);
        d.setHorizon (500.0f);
        d.setAir (2.0f);
        const Law l = law (1.0, 500.0, 2.0);
        for (double rate : { 192000.0, 48000.0 }) d.prepare (rate);
        check (d.settled(), "prepare settles it");
        check (std::fabs (through (d, 48000.0, 2000.0, 0).direct + l.fade - airAt (48000.0, 2000.0, l)) < 0.02, "the settings outlive prepare");
    }

    // And when nothing else has prepared it first.
    {
        px::Distance d;
        d.setDistance (1.0f);
        d.setHorizon (500.0f);
        d.setAir (2.0f);
        d.prepare (96000.0);
        const Law l = law (1.0, 500.0, 2.0), m = law (0.5, 71.0, 1.0);
        check (std::fabs (through (d, 96000.0, 2000.0, 0).direct + l.fade - airAt (96000.0, 2000.0, l)) < 0.02, "settings made before the first prepare");
        px::Distance e;
        e.prepare (192000.0);
        e.setDistance (0.5f);
        e.prepare (44100.0);
        const double want = -m.fade + airAt (44100.0, 6000.0, m);
        check (std::fabs (through (e, 44100.0, 6000.0, 0).direct - want) < 0.05, "or carried to another rate");
    }

    // Settled means all four ramps. Each case leaves one of them moving alone,
    // after the rest have come within 1e-5.
    struct Move { const char* what; float d0, air0, send0, d1, air1, send1; int ms; };
    for (const Move m : { Move { "gain", 0.1f, 0.0f, 0.0f, 1.0f, 0.0f, 0.0f, 206 }, Move { "send", 1.0f, 1.0f, 0.0f, 1.0f, 1.0f, 1.0f, 150 },
                          Move { "air", 1.0f, 3.0f, 0.0f, 1.0f, 1.0f, 0.0f, 150 }, Move { "blend", 1.0f, 0.15f, 0.0f, 1.0f, 0.1087f, 0.0f, 202 } })
    {
        px::Distance d;
        d.prepare (48000.0);
        d.setDistance (m.d0);
        d.setHorizon (100.0f);
        d.setAir (m.air0);
        d.setSend (m.send0);
        d.snap();
        d.setDistance (m.d1);
        d.setAir (m.air1);
        d.setSend (m.send1);
        float l = 0, r = 0;
        px::StereoFrame f;
        for (int i = 0; i < m.ms * 48; ++i) { l = r = 0.0f; d.process (l, r, f); }
        check (! d.settled(), std::string ("not settled while the ") + m.what + " moves");
        for (int i = 0; i < 48000; ++i) { l = r = 0.0f; d.process (l, r, f); }
        check (d.settled(), "and settled after");
    }

    // Out of range is held to the range.
    check (std::fabs (level (48000.0, 1000.0, 9.0f, 0.0f).direct + law (1.0, 100.0, 0.0).fade) < 0.01, "no further than the horizon");
    check (std::fabs (level (48000.0, 1000.0, -9.0f, 0.0f).direct) < 0.001, "no nearer than 0");
    {
        const Law most = law (1.0, 100.0, 3.0), far = law (1.0, 1000.0, 0.0), near = law (1.0, 5.0, 0.0);
        check (std::fabs (level (48000.0, 3000.0, 1.0f, 99.0f).direct + most.fade - airAt (48000.0, 3000.0, most)) < 0.02, "air no more than 300%");
        check (std::fabs (level (48000.0, 1000.0, 1.0f, -9.0f).direct + most.fade) < 0.01, "nor less than none");
        check (std::fabs (level (48000.0, 1000.0, 1.0f, 0.0f, 0, 1.0e6f).direct + far.fade) < 0.01, "a horizon no further than 1 km");
        check (std::fabs (level (48000.0, 1000.0, 1.0f, 0.0f, 0, 0.01f).direct + near.fade) < 0.01, "nor nearer than 5 m");
    }

    // Bad numbers do nothing lasting, and bad settings nothing at all.
    for (std::uint32_t bits : { 0x7fc00000u, 0xffc00000u, 0x7f800000u, 0xff800000u, 0x7f61b1e6u })   // the last is 3e38
    {
        for (int ch : { 0, 1 })
        {
            px::Distance d;
            d.prepare (48000.0);
            d.setDistance (1.0f);
            d.snap();
            bool finite = true, quiet = true;
            for (int i = 0; i < 48000; ++i)
            {
                float x[2] { 0.0f, 0.0f };
                if (i < 8) fill (x[ch], bits);
                px::StereoFrame f;
                d.process (x[0], x[1], f);
                finite = finite && px::isFinite (x[0]) && px::isFinite (x[1]) && px::isFinite (f.left) && px::isFinite (f.right);
                if (i > 24000) quiet = quiet && x[0] == 0.0f && x[1] == 0.0f;
            }
            check (finite, "a bad number does not come out");
            check (quiet, "or stay");
        }
        if (bits == 0x7f61b1e6u) continue;
        float bad = 0.0f;
        fill (bad, bits);
        px::Distance d;
        d.prepare (48000.0);
        d.setDistance (0.5f);
        d.setHorizon (500.0f);
        d.setAir (2.0f);
        d.setDistance (bad);
        d.setHorizon (bad);
        d.setAir (bad);
        d.snap();
        const Law l = law (0.5, 500.0, 2.0);
        const double v = through (d, 48000.0, 6000.0, 0).direct;
        const double want = -l.fade + airAt (48000.0, 6000.0, l);
        check (std::fabs (v - want) < 0.05, "a bad setting is ignored: " + num (v) + ", wanted " + num (want));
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
        d.setHorizon (1000.0f);
        d.setAir (3.0f);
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
