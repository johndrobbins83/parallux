// The LFO: right speed, locked to the song when asked, and it never jumps.
#include "engine/lfo.h"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <initializer_list>
#include <string>
#include <vector>

static int fails = 0;
static void check (bool ok, const std::string& what)
{
    std::printf ("%s  %s\n", ok ? "pass" : "FAIL", what.c_str());
    if (! ok) ++fails;
}

using px::LfoShape;
constexpr double kTwoPi = 6.283185307179586;
using Wave = std::vector<float>;

// Plays n samples of song from `start` quarters, telling the LFO the position
// once per block as a host does.
static Wave play (LfoShape s, double sr, double start, double quarters, double bpm, int n, int block)
{
    px::Lfo l;
    l.prepare (sr); l.setShape (s); l.reset();
    Wave v;
    for (int i = 0; i < n; ++i)
    {
        if (i % block == 0) { l.setSynced (quarters, bpm); l.syncTo (start + i * bpm / (60.0 * sr), true); }
        v.push_back (l.next());
    }
    return v;
}

static double diff (const Wave& a, const Wave& b)
{
    double d = a.size() == b.size() ? 0.0 : 9.0;
    for (std::size_t i = 0; i < std::min (a.size(), b.size()); ++i)
        d = std::max (d, std::fabs (double (a[i]) - b[i]));
    return d;
}

static Wave from (const Wave& w, int i) { return { w.begin() + i, w.end() }; }
static bool near (float a, double b) { return std::fabs (a - b) < 1e-5; }

int main()
{
    // Free rate: count the cycles of the sine over ten seconds.
    for (double sr : { 44100.0, 48000.0, 96000.0, 192000.0 })
        for (double hz : { 0.5, 3.0, 20.0 })
        {
            px::Lfo l; l.prepare (sr); l.setFree (hz);
            int ups = 0;
            float prev = -1.0f;
            for (int i = 0; i < int (sr * 10) - 100; ++i)
            {
                const float v = l.next();
                if (prev < 0.0f && v >= 0.0f) ++ups;
                prev = v;
            }
            check (std::abs (ups - int (hz * 10)) <= 1,
                   "free rate " + std::to_string (hz) + " Hz at " + std::to_string (int (sr)));
        }

    // Shapes, at points where the answer is known.
    {
        const Wave s = play (LfoShape::Sine, 48000, 0, 4, 120, 96000, 64);
        const Wave t = play (LfoShape::Triangle, 48000, 0, 4, 120, 96000, 64);
        check (near (s[0], 0) && near (s[12000], 0.70710678) && near (s[24000], 1) && near (s[72000], -1),
               "one bar at 120 bpm is one sine cycle in 2 s");
        check (near (t[0], 0) && near (t[12000], 0.5) && near (t[24000], 1) && near (t[48000], 0)
               && near (t[72000], -1) && near (t[84000], -0.5),
               "the triangle is a triangle, in step with the sine");
    }

    for (LfoShape s : { LfoShape::Sine, LfoShape::Triangle, LfoShape::Random })
    {
        const std::string name = "shape " + std::to_string (int (s)) + ": ";

        check (diff (play (s, 48000, 0, 4, 133, 200000, 64), play (s, 48000, 0, 4, 133, 200000, 333)) < 1e-5,
               name + "the block size does not change the result");
        check (play (s, 48000, 7, 4, 133, 50000, 64) == play (s, 48000, 7, 4, 133, 50000, 64),
               name + "two exports are identical");
        check (diff (from (play (s, 48000, 0, 3, 120, 192000, 64), 48000), play (s, 48000, 2, 3, 120, 144000, 64)) < 1e-4,
               name + "starting mid-song gives what that bar always gives");
        check (diff (from (play (s, 48000, -4, 4, 120, 192000, 64), 96000), play (s, 48000, 0, 4, 120, 96000, 64)) < 1e-4,
               name + "a negative song position runs straight into zero");

        // Pre-roll is ordinary bars: it repeats like any other (random does not
        // repeat), never steps, and stays in range.
        {
            const Wave pre = play (s, 48000, -8, 4, 120, 288000, 64);
            double jump = 0, top = 0;
            for (std::size_t i = 1; i < pre.size(); ++i)
            {
                jump = std::max (jump, std::fabs (double (pre[i]) - pre[i - 1]));
                top = std::max (top, std::fabs (double (pre[i])));
            }
            check (jump < 0.001 && top <= 1.0, name + "pre-roll moves smoothly");
            if (s != LfoShape::Random)
                check (diff ({ pre.begin(), pre.begin() + 96000 }, from (pre, 192000)) < 1e-4,
                       name + "a bar of pre-roll is the same as any bar");
        }

        // reset() forgets where it was, including a glide in progress.
        {
            px::Lfo used;
            used.prepare (48000.0); used.setShape (s); used.setSynced (4, 120);
            used.syncTo (0.7, true);
            for (int i = 0; i < 5000; ++i) used.next();
            used.syncTo (33.1, true);
            used.next();
            used.reset();
            px::Lfo clean;
            clean.prepare (48000.0); clean.setShape (s); clean.setSynced (4, 120); clean.reset();
            Wave u, v;
            for (int i = 0; i < 2000; ++i) { u.push_back (used.next()); v.push_back (clean.next()); }
            check (u == v, name + "reset goes back to the start");

            used.reset();
            used.syncTo (1.0, true);
            px::Lfo brandNew;                   // clean has run, so it would glide too
            brandNew.prepare (48000.0); brandNew.setShape (s); brandNew.setSynced (4, 120); brandNew.reset();
            brandNew.syncTo (1.0, true);
            check (used.next() == brandNew.next(), name + "and the next sync lands without a glide");
        }

        const Wave a = play (s, 48000, 0, 4, 120, 96000, 64), b = play (s, 96000, 0, 4, 120, 192000, 64);
        double d = 0;
        for (std::size_t i = 0; i < a.size(); ++i) d = std::max (d, std::fabs (double (a[i]) - b[2 * i]));
        check (d < 1e-4, name + "the sample rate does not change the movement");

        // Everything that could make it jump, one after another, while playing.
        px::Lfo l;
        l.prepare (48000.0); l.setShape (s);
        double song = 0, quarters = 4, bpm = 120, step = 0, peak = 0;
        float prev = 0;
        bool playing = true, sync = true;
        for (int i = 0; i < 480000; ++i)
        {
            switch (i)
            {
                case 60000:  song = 0.0; break;                 // loop
                case 85000:  song = 37.3; break;                // seek
                case 110000: quarters = 0.5; break;             // rate
                case 140000: bpm = 177; break;                  // tempo
                case 170000: playing = false; break;
                case 200000: playing = true; song = 11.1; break;
                case 230000: sync = false; break;               // to free
                case 260000: sync = true; break;                // and back
                case 290000: l.setShape (LfoShape::Triangle); break;
                case 320000: l.setShape (LfoShape::Random); break;
                case 350000: l.setShape (LfoShape::Sine); break;
                case 380000: quarters = 32; break;
                default: break;
            }
            if (i % 64 == 0)
            {
                if (sync) l.setSynced (quarters, bpm); else l.setFree (0.7);
                l.syncTo (song, playing);
            }
            const float v = l.next();
            if (playing) song += bpm / (60.0 * 48000.0);
            if (i > 0) step = std::max (step, std::fabs (double (v) - prev));
            peak = std::max (peak, std::fabs (double (v)));
            prev = v;
        }
        std::printf ("%slargest step %.5f, peak %.5f\n", name.c_str(), step, peak);
        check (step < 0.004, name + "nothing makes it jump");
        check (peak <= 1.0, name + "it stays within -1 to +1");
    }

    // After a jump, the glide has to finish on the song, not beside it.
    {
        px::Lfo l; l.prepare (48000.0);
        double song = 0;
        Wave got, want;
        for (int i = 0; i < 96000; ++i)
        {
            if (i == 30000) song = 21.7;
            if (i % 64 == 0) { l.setSynced (4, 120); l.syncTo (song, true); }
            const float v = l.next();
            if (i >= 60000) { got.push_back (v); want.push_back (float (std::sin (kTwoPi * song / 4.0))); }
            song += 120 / (60.0 * 48000.0);
        }
        // 30000 jumps mid-block, so the LFO hears of it up to 64 samples late.
        check (diff (got, want) < 1e-3, "after a seek it ends up exactly on the song");
    }

    // The first block lands on the song at once, with no glide from zero.
    {
        const Wave v = play (LfoShape::Sine, 48000, 1, 4, 120, 64, 64);
        check (near (v[0], 1.0), "playback starting mid-song starts on the right value");
    }

    // Stopped, it carries on at the same speed instead of freezing.
    {
        px::Lfo l; l.prepare (48000.0);
        float lo = 1, hi = -1;
        for (int i = 0; i < 96000; ++i)
        {
            if (i % 64 == 0) { l.setSynced (4, 120); l.syncTo (0.0, false); }
            const float v = l.next();
            lo = std::min (lo, v); hi = std::max (hi, v);
        }
        check (lo < -0.99f && hi > 0.99f, "with the transport stopped it keeps moving");
    }

    // Random: spread over the range, centred, and different for each seed.
    {
        px::Lfo a, b;
        a.prepare (1000.0); b.prepare (1000.0);
        for (auto* l : { &a, &b }) { l->setShape (LfoShape::Random); l->setFree (20.0); l->reset(); }
        b.setSeed (1);
        double sum = 0, sq = 0, lo = 1, hi = -1, cross = 0;
        constexpr int n = 4000;
        for (int k = 0; k < n; ++k)
        {
            double v = 0, w = 0;
            for (int i = 0; i < 50; ++i)
            {
                const float x = a.next(), y = b.next();
                if (i == 0) { v = x; w = y; }
            }
            sum += v; sq += v * v; cross += v * w;
            lo = std::min (lo, v); hi = std::max (hi, v);
        }
        std::printf ("random: mean %.3f, power %.3f, range %.2f to %.2f, seeds %.3f\n", sum / n, sq / n, lo, hi, cross / n);
        check (std::fabs (sum / n) < 0.05 && std::fabs (sq / n - 1.0 / 3.0) < 0.03 && lo < -0.97 && hi > 0.97,
               "random covers the range evenly");
        check (std::fabs (cross / n) < 0.03, "two seeds are unrelated");
    }

    std::printf (fails ? "\n%d failed\n" : "\nall good\n", fails);
    return fails ? 1 : 0;
}
