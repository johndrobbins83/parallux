// Ease (D-73) by itself and in the chain: a loud sound is turned down under the ceiling and
// not cut off at it, a sound that is not loud is left alone, and nothing is clipped for long
// after the Amount is back at 0.
#include "chain.h"
#include <algorithm>
#include <cmath>
#include <cstdio>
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
PX_ONE_COPY static void run (px::Ease& e, float& l, float& r, float ceiling, bool wanted) { e.process (l, r, ceiling, wanted); }

// What there is of a tone that is not the tone.
static double rest (const std::vector<double>& x, double hz, std::size_t from)
{
    double a = 0, b = 0, c = 0, d = 0, e = 0, all = 0;
    for (std::size_t i = from; i < x.size(); ++i) { const double s = std::sin (kTwoPi * hz * double (i) / 48000), k = std::cos (kTwoPi * hz * double (i) / 48000); a += s * s; b += k * k; c += s * k; d += x[i] * s; e += x[i] * k; all += x[i] * x[i]; }
    const double det = a * b - c * c, p = (d * b - e * c) / det, q = (e * a - d * c) / det;
    double r = 0;
    for (std::size_t i = from; i < x.size(); ++i) { const double v = x[i] - p * std::sin (kTwoPi * hz * double (i) / 48000) - q * std::cos (kTwoPi * hz * double (i) / 48000); r += v * v; }
    return dB (r / all);
}

int main()
{
    {
        // Under four fifths of the ceiling nothing is done, to the bit; nor when it is not wanted.
        px::Ease e; e.prepare (48000);
        bool same = true;
        for (int i = 0; i < 48000; ++i) { float l = 0.79f * float (std::sin (0.01 * i)), r = -0.5f * l; const float a = l, b = r; run (e, l, r, 1.0f, true); same = same && l == a && r == b; }
        check (same, "a sound under the knee is left alone");
        px::Ease f; f.prepare (48000); same = true;
        for (int i = 0; i < 48000; ++i) { float l = 3.0f * float (std::sin (0.01 * i)), r = l; const float a = l; run (f, l, r, 1.0f, false); same = same && l == a && r == a; }
        check (same && f.settled(), "nor is a loud one when it is not wanted");
    }
    for (double rate : { 44100.0, 48000.0, 192000.0 }) for (double hz : { 40.0, 1000.0 })
    {
        // Never over the ceiling, once it has come in; alike on both sides; only ever down.
        px::Ease e; e.prepare (rate);
        double most = 0, off = 0; bool down = true;
        for (int i = 0; i < int (4 * rate); ++i)
        {
            const float a = 2.0f * float (std::sin (kTwoPi * hz * i / rate)), b = 0.5f * a; float l = b, r = a;
            run (e, l, r, 0.966f, true);
            if (i > int (0.03 * rate)) { most = std::max (most, double (std::fabs (r))); off = std::max (off, std::fabs (double (l) - 0.5 * r)); }
            down = down && std::fabs (r) <= std::fabs (a);
        }
        check (most <= 0.966 && most > 0.8 && off < 1e-6 && down, num (hz) + " Hz at " + num (rate) + ": under the ceiling (" + num (most) + "), the sides alike, only down");
    }
    {
        // Held, a steady tone is not bent.
        px::Ease e; e.prepare (48000); std::vector<double> o;
        for (int i = 0; i < 48000 * 4; ++i) { float l = 1.5f * float (std::sin (kTwoPi * 50 * i / 48000)), r = l; run (e, l, r, 0.966f, true); o.push_back (l); }
        check (rest (o, 50, 96000) < -60, "a steady bass note is not bent: " + num (rest (o, 50, 96000)) + " dB");
        // Let go when it has been quiet: held for 40 ms first, and then slowly.
        float l = 0.1f, r = 0.1f; for (int i = 0; i < 1440; ++i) { l = r = 0.1f; run (e, l, r, 0.966f, true); }
        check (l < 0.07f, "30 ms later it is still held (" + num (l) + ")");
        for (int i = 0; i < 9600; ++i) { l = r = 0.1f; run (e, l, r, 0.966f, true); }
        check (l > 0.07f && l < 0.095f, "then let go slowly (" + num (l) + ")");
        for (int i = 0; i < 48000 * 4; ++i) { l = r = 0.1f; run (e, l, r, 0.966f, true); }
        check (l == 0.1f, "and at last not held at all");
        // Not wanted: gone in 40 ms, with no step.
        double step = 0, was = 0;
        for (int i = 0; i < 48000; ++i) { float a = 1.5f, b = 1.5f; run (e, a, b, 0.966f, i < 24000); if (i > 24000) step = std::max (step, std::fabs (a - was)); was = a; }
        check (e.settled() && was == 1.5 && step < 0.002, "let go when it is not wanted, with no step (" + num (step) + ")");
        px::Ease f; f.prepare (48000); e.reset(); bool same = true;
        for (int i = 0; i < 24000; ++i) { float a = 2 * float (std::sin (0.02 * i)), b = a, c = a, d = a; run (e, a, b, 0.9f, true); run (f, c, d, 0.9f, true); same = same && a == c && b == d; }
        check (same, "after a reset it is as new");
    }

    // In the chain: a sound over the ceiling, gone a little way down.
    for (int place : { 0, 1 }) for (float amount : { 0.02f, 0.1f, 0.2f })
    {
        px::Chain c; c.prepare (48000, 480);
        px::Params p; p.below.amount = amount; p.below.place = px::Place (place);
        p.below.warble = p.below.chorus = p.below.vast = p.below.wide = p.below.drift = p.below.room = p.below.press = p.below.drive = -1;
        c.setParams (p); c.snapSmoothers();
        std::vector<double> o; double most = 0;
        for (int b = 0; b < 400; ++b)
        {
            float l[480], r[480];
            for (int i = 0; i < 480; ++i) l[i] = r[i] = 1.4f * float (std::sin (kTwoPi * 60 * (b * 480 + i) / 48000));
            c.process (l, r, 480);
            for (float v : l) { o.push_back (v); most = std::max (most, double (std::fabs (v))); }
        }
        check (rest (o, 60, 96000) < -50 && most <= 0.9662, std::string (place ? "underwater" : "underground") + " at " + num (amount) + ", a note at +3 dB is not broken up: " + num (rest (o, 60, 96000)) + " dB, peak " + num (most));
    }
    {
        // Back at 0, a loud sound is itself again within half a second, and stays so; and what
        // was in the lines has gone by the time it is wanted again.
        px::Chain c; c.prepare (48000, 480);
        px::Params p; p.below.amount = 0.5f; p.below.place = px::Place::Underwater; c.setParams (p); c.snapSmoothers();
        int last = 0; float most = 0;
        for (int b = 0; b < 1000; ++b)
        {
            if (b == 100) { p.below.amount = 0; c.setParams (p); }
            if (b == 900) { p.below.amount = 0.5f; c.setParams (p); }
            float l[480], r[480], x[480];
            for (int i = 0; i < 480; ++i) x[i] = l[i] = r[i] = b < 900 ? 1.4f * float (std::sin (kTwoPi * 60 * (b * 480 + i) / 48000)) : 0.0f;
            c.process (l, r, 480);
            for (int i = 0; i < 480; ++i) { if (b < 900 && (l[i] != x[i] || r[i] != x[i])) last = b; if (b >= 900) most = std::max (most, std::fabs (l[i])); }
        }
        check (last > 100 && last < 150, "turned to 0, a loud sound is itself again after " + num ((last - 99) * 0.01) + " s");
        check (most < 1e-6f, "and nothing old is in it when it is turned up again (" + num (most) + ")");
    }
    {
        // By the louder side, whichever it is; and to exactly 1 when it lets go.
        px::Ease e; e.prepare (48000); double most = 0;
        for (int i = 0; i < 24000; ++i) { float l = 2.0f * float (std::sin (0.01 * i)), r = 0.1f * l; run (e, l, r, 0.966f, true); most = std::max (most, double (std::fabs (l))); }
        check (most <= 0.9661, "a loud left is held as a loud right is (" + num (most) + ")");
        check (! e.settled(), "and it says that it is at work");
        float l = 1.9f, r = 1.9f; for (int i = 0; i < 2000; ++i) { l = r = 1.9f; run (e, l, r, 0.966f, false); }
        l = r = 0.5f; run (e, l, r, 0.966f, true);
        check (e.settled() == false && l == 0.5f, "wanted again later, nothing of before is in it");
        for (int i = 0; i < 24000; ++i) { l = r = 1.9f; run (e, l, r, 0.966f, true); }
        e.reset(); l = r = 0.5f; run (e, l, r, 0.966f, true);
        check (l == 0.5f, "nor after a reset");
    }
    for (float level : { 0.4f, 1.4f }) for (int place : { 0, 1 })
    {
        // Turned to 0 and up again, under a low note: no step, quiet or loud.
        px::Chain c; c.prepare (48000, 480);
        px::Params p; p.below.amount = 1; p.below.place = px::Place (place); c.setParams (p); c.snapSmoothers();
        std::vector<double> o;
        for (int b = 0; b < 600; ++b)
        {
            if (b % 100 == 99) { p.below.amount = p.below.amount > 0.0f ? 0.0f : 1.0f; c.setParams (p); }
            float l[480], r[480];
            for (int i = 0; i < 480; ++i) l[i] = r[i] = level * float (std::sin (kTwoPi * 60 * (b * 480 + i) / 48000));
            c.process (l, r, 480);
            for (float v : l) o.push_back (v);
        }
        double step = 0; for (std::size_t i = 48000; i < o.size(); ++i) step = std::max (step, std::fabs (o[i] - 2 * o[i - 1] + o[i - 2]));
        check (step < 0.02 * double (level), std::string (place ? "underwater" : "underground") + " turned to 0 and up again at " + num (level) + " does not click (" + num (step) + ")");
    }
    for (int place : { 0, 1 })
    {
        // Turned up at the top of a loud wave: 50 Hz is 960 samples, and the block begins there.
        px::Chain c; c.prepare (48000, 480);
        px::Params p; p.below.place = px::Place (place); c.setParams (p); c.snapSmoothers();
        std::vector<double> o; double most = 0;
        for (int b = 0; b < 200; ++b)
        {
            if (b == 50) { p.below.amount = 0.03f; c.setParams (p); }
            if (b == 120) { p.below.amount = 0; c.setParams (p); }
            float l[480], r[480];
            for (int i = 0; i < 480; ++i) l[i] = r[i] = 1.4f * float (std::cos (kTwoPi * 50 * (b * 480 + i) / 48000));
            c.process (l, r, 480);
            for (int i = 0; i < 480; ++i) { o.push_back (l[i]); if (b >= 60 && b < 120) most = std::max (most, double (std::fabs (l[i]))); }
        }
        double jump = 0, step = 0; for (std::size_t i = 2; i < o.size(); ++i) { jump = std::max (jump, std::fabs (o[i] - o[i - 1])); step = std::max (step, std::fabs (o[i] - 2 * o[i - 1] + o[i - 2])); }
        check (jump < 0.012 && step < 0.008 && most <= 0.9661, std::string (place ? "underwater" : "underground") + ", turned up at the top of a loud wave does not jump (" + num (jump) + ", " + num (step) + ", peak " + num (most) + ")");
        // Started already down, it is eased from the first sample: no peak meets the guard first.
        px::Chain d; d.prepare (48000, 480); p.below.amount = 0.03f; d.setParams (p); d.snapSmoothers();
        float l[480], r[480]; for (int i = 0; i < 480; ++i) l[i] = r[i] = 1.4f * float (std::cos (kTwoPi * 50 * i / 48000));
        d.process (l, r, 480);
        check (std::fabs (l[0]) < 0.9659f && std::fabs (l[0]) > 0.5f, "started down, it is eased at once (" + num (l[0]) + ")");
        // A reset is as a chain that has only just been started.
        d.reset(); px::Chain n; n.prepare (48000, 480); n.setParams (p); n.snapSmoothers();
        bool same = true;
        for (int b = 0; b < 100; ++b)
        {
            float a1[480], a2[480], b1[480], b2[480];
            for (int i = 0; i < 480; ++i) a1[i] = a2[i] = b1[i] = b2[i] = (b < 50 ? 0.7f : 1.4f) * float (std::cos (kTwoPi * 50 * (b * 480 + i) / 48000));
            d.process (a1, a2, 480);
            n.process (b1, b2, 480);
            for (int i = 0; i < 480; ++i) same = same && a1[i] == b1[i] && a2[i] == b2[i];
        }
        check (same, "and after a reset it is as a new one");
    }
    for (float level : { 0.3f, 1.4f })
    {
        // Eased down or not, what is below does begin, within a tenth of a second.
        px::Chain c; c.prepare (48000, 480);
        px::Params p; c.setParams (p); c.snapSmoothers();
        double most = 0;
        for (int b = 0; b < 100; ++b)
        {
            if (b == 50) { p.below.amount = 1; c.setParams (p); }
            float l[480], r[480];
            for (int i = 0; i < 480; ++i) l[i] = r[i] = level * float (std::cos (kTwoPi * 3000 * (b * 480 + i) / 48000));
            c.process (l, r, 480);
            if (b >= 75) for (float v : l) most = std::max (most, double (std::fabs (v)));
        }
        check (most < 0.01, "turned up from Land at " + num (level) + ", it goes under (" + num (most) + ")");
    }
    {
        // No hot spots: whatever the amount, no note comes out much louder than it went in.
        double most = -99, where = 0;
        for (int place : { 0, 1 }) for (float amount : { 0.1f, 0.3f, 0.5f, 0.8f, 1.0f }) for (double hz = 30; hz < 4000; hz *= 1.05)
        {
            px::Below b; b.place = px::Place (place); b.amount = amount;
            b.press = b.drive = b.warble = b.wide = b.chorus = b.vast = b.drift = -1;
            px::Subterranean s; s.prepare (48000); s.setParams (b.settings()); s.snap();
            double e = 0;
            for (int i = 0; i < 14400; ++i) { const float x = 0.1f * float (std::sin (kTwoPi * hz * i / 48000)); const double y = s.process ({ x, x }).left; if (i >= 9600) e += y * y; }
            const double g = dB (e / 4800 / 0.005);
            if (g > most) { most = g; where = hz; }
        }
        check (most < 2.0, "the loudest note comes out " + num (most) + " dB over what went in, at " + num (where) + " Hz");
    }
    {
        // Nor with the knobs pushed, alone or together, whatever pitch the ring and the weight are at (D-75).
        struct Knobs { const char* what; float reso, weight, ring, smear, room, ringAt, weightAt; };
        for (const Knobs& k : { Knobs { "ring", 0, 0, 1, 0, 0, 0, 0 }, { "ring at 575 Hz", 0, 0, 1, 0, 0, 0.94f, 0 }, { "ring, low", 0, 0, 1, 0, 0, -2, 0 }, { "resonance", 1, 0, 0, 0, 0, 0, 0 }, { "weight", 0, 12, 0, 0, 0, 0, 2 },
                                { "resonance and ring", 1, 0, 1, 0, 0, 0, 0 }, { "weight and ring", 0, 12, 1, 0, 0, 0, 2 }, { "resonance and weight", 1, 12, 0, 0, 0, 0, 2 }, { "all of them", 1, 12, 1, 1, 1, 0, 2 }, { "John's", 0.112f, 7.9f, 0.736f, 0.688f, 0.304f, 0.94f, 2 } })
        {
            double most = -99, where = 0;
            for (int place : { 0, 1 }) for (float amount : { 0.5f, 1.0f }) for (double hz = 25; hz < 3000; hz *= 1.04)
            {
                px::Below b; b.place = px::Place (place); b.amount = amount;
                b.reso = k.reso; b.weight = k.weight; b.ring = k.ring; b.smear = k.smear; b.room = k.room; b.ringAt = k.ringAt; b.weightAt = k.weightAt;
                b.press = b.drive = b.warble = b.wide = b.chorus = b.vast = b.drift = b.breathe = b.leak = b.soft = -1;
                px::Subterranean s; s.prepare (48000); s.setParams (b.settings()); s.snap();
                double e = 0;
                for (int i = 0; i < 19200; ++i) { const float x = 0.1f * float (std::sin (kTwoPi * hz * i / 48000)); const double y = s.process ({ x, x }).left; if (i >= 14400) e += y * y; }
                const double g = dB (e / 4800 / 0.005);
                if (g > most) { most = g; where = hz; }
            }
            check (most < 5.0, std::string (k.what) + ": the loudest note comes out " + num (most) + " dB over what went in, at " + num (where) + " Hz");
        }
    }
    {
        // However far it breathes, the low-pass opens no more than Underwater's own does.
        auto loudest = [] (float breathe, float rate)
        {
            px::Below b; b.place = px::Place::Underwater; b.amount = 1; b.breathe = breathe; b.breatheRate = rate;
            b.drive = b.warble = b.wide = b.chorus = b.vast = b.drift = b.leak = b.soft = b.room = b.ring = b.smear = -1;
            px::Subterranean s; s.prepare (48000); s.setParams (b.settings()); s.snap();
            double e = 0, most = 0;
            for (int i = 0; i < 48000 * 60; ++i) { const float x = 0.1f * float (std::sin (kTwoPi * 575 * i / 48000)); const double y = s.process ({ x, x }).left; e += y * y; if (i % 480 == 479) { if (i > 48000) most = std::max (most, e); e = 0; } }
            return dB (most);
        };
        const double own = loudest (0, 0), all = loudest (1, 2.7f);
        check (all < own + 2.0, "breathing all the way, 575 Hz is " + num (all - own) + " dB over Underwater's own");
    }
    {
        // A first sound after a quiet stretch does not come through the leak whole.
        px::Leak l; l.prepare (48000); double most = 0;
        for (int i = 0; i < 48000 * 8; ++i)
        {
            const double t = i / 48000.0;
            l.listen (t > 6 && t < 6.2 ? 0.5 * std::sin (kTwoPi * 2800 * t) : 0.0);
            const double y = l.process (0.2 * std::sin (kTwoPi * 80 * t), 0.02f);
            if (t > 6.02) most = std::max (most, std::fabs (y));
        }
        check (most < 0.03, "a first sound after a quiet stretch leaks no louder than " + num (most) + " of its 0.5");
    }
    std::printf ("%s\n", fails ? "EASE: FAILED" : "EASE: all passed");
    return fails ? 1 : 0;
}
