// The transient detector: every hit once, on time, and nothing else.
#include "engine/transient.h"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <initializer_list>
#include <cstdint>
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
// Made from its bits and only ever passed on by reference: under fast-math a bad
// number that is computed, chosen between or returned need not be one (D-29).
static void fill (float& f, std::uint32_t bits) { std::memcpy (&f, &bits, sizeof f); }

using Hits = std::vector<double>;                 // seconds

template <typename F>
static Hits find (double rate, double seconds, float sens, F f)
{
    px::TransientDetector d;
    d.prepare (rate);
    d.setSensitivity (sens);
    Hits h;
    for (int i = 0; i < int (seconds * rate); ++i)
    {
        float l = 0, r = 0;
        f (double (i) / rate, l, r);
        if (d.process (l, r)) h.push_back (double (i) / rate);
    }
    return h;
}

// A struck tone at each of these times: 1 ms up, then dying away.
static double struck (double t, double at, double hz, double decay)
{
    const double u = t - at;
    return u < 0 ? 0.0 : std::min (1.0, u / 0.001) * std::exp (-u / decay) * std::sin (kTwoPi * hz * u + 1.0);
}

static std::string num (double v) { return std::to_string (v); }

int main()
{
    // Every hit, once, and within 5 ms. Kicks, snares and ticks at their usual
    // speeds, from loud to quiet, at every rate.
    struct Kind { const char* name; double hz, decay, every; };
    for (double rate : { 44100.0, 48000.0, 96000.0, 192000.0 })
        for (const Kind k : { Kind { "kick", 55, 0.080, 0.5 }, { "snare", 220, 0.050, 0.25 }, { "tick", 6000, 0.015, 0.125 }, Kind { "fast tick", 6000, 0.010, 60.0 / 174.0 / 4.0 } })
            for (double level : { 0.9, 0.1, 0.03 })
            {
                const auto h = find (rate, 3.0, 0.5f, [&] (double t, float& l, float& r)
                {
                    const double n = std::floor ((t - 0.1) / k.every);
                    double v = 0;
                    for (int j = 0; j < 2; ++j) if (n - j >= 0) v += struck (t, 0.1 + (n - j) * k.every, k.hz, k.decay);
                    l = r = float (level * v);
                });
                const int want = int (std::ceil (2.9 / k.every - 1e-9));
                double late = 0;
                for (std::size_t i = 0; i < h.size(); ++i) late = std::max (late, std::fabs (h[i] - (0.1 + double (i) * k.every)));
                check (int (h.size()) == want && late < 0.005, std::string (k.name) + " at " + num (level) + ", rate " + num (rate) + ": "
                       + std::to_string (h.size()) + " of " + std::to_string (want) + ", late " + num (late));
            }

    // Sustained sound: its start, and then nothing however sensitive.
    for (double hz : { 30.0, 41.0, 100.0, 440.0, 5000.0 })
        for (float sens : { 0.0f, 0.5f, 1.0f })
        {
            const auto h = find (48000.0, 4.0, sens, [&] (double t, float& l, float& r) { l = r = float (0.5 * std::sin (kTwoPi * hz * t)); });
            check (h.size() == 1 && h[0] < 0.02, "a held " + num (hz) + " Hz is one hit, sens " + num (sens) + ": " + std::to_string (h.size()));
        }
    {
        unsigned rng = 5;
        for (float sens : { 0.0f, 0.5f, 1.0f })
        {
            const auto h = find (48000.0, 4.0, sens, [&] (double, float& l, float& r)
            { rng = rng * 1664525u + 1013904223u; l = r = float ((double (rng >> 8) / 8388608.0 - 1.0) * 0.4); });
            check (h.size() == 1, "held noise is one hit: " + std::to_string (h.size()));
        }
        // A swell, a beating pair and a tremolo are not hits.
        check (find (48000.0, 4.0, 0.5f, [] (double t, float& l, float& r) { l = r = float (0.002 * std::pow (400.0, std::min (1.0, t / 2.0)) * std::sin (kTwoPi * 220 * t)); }).empty(), "a two second swell is none");
        check (find (48000.0, 4.0, 0.5f, [] (double t, float& l, float& r) { l = r = float (0.3 * std::min (1.0, t) * (std::sin (kTwoPi * 220 * t) + std::sin (kTwoPi * 223 * t))); }).size() <= 1, "a chorus beating at 3 Hz is none");
        check (find (48000.0, 4.0, 0.5f, [] (double t, float& l, float& r) { l = r = float (0.4 * (1.0 + 0.7 * std::sin (kTwoPi * 6 * t)) * std::sin (kTwoPi * 330 * t)); }).size() == 1, "nor a tremolo");
    }

    // Soft attacks: a bowed or brushed start is still a start.
    for (double rise : { 0.008, 0.015 })
        for (double hz : { 110.0, 440.0, 2500.0 })
        {
            const auto h = find (48000.0, 2.0, 0.5f, [&] (double t, float& l, float& r)
            {
                const double u = std::fmod (t, 0.5) - 0.1;
                l = r = u < 0 ? 0.0f : float (0.3 * std::min (1.0, u / rise) * std::exp (-u / 0.1) * std::sin (kTwoPi * hz * u));
            });
            check (h.size() == 4, "a soft attack of " + num (1000 * rise) + " ms at " + num (hz) + " Hz: " + std::to_string (h.size()) + " of 4");
        }

    // Hits over a pad, and a soft one after a loud one.
    {
        auto pad = [] (double t) { return 0.05 * std::sin (kTwoPi * 220 * t); };
        const auto over = find (48000.0, 3.0, 0.5f, [&] (double t, float& l, float& r) { l = r = float (pad (t) + 0.8 * struck (t, 1.0, 900, 0.05) + 0.8 * struck (t, 2.0, 900, 0.05)); });
        check (over.size() == 3 && std::fabs (over[1] - 1.0) < 0.005 && std::fabs (over[2] - 2.0) < 0.005, "hits over a pad are found, " + std::to_string (over.size()));
        auto soft = [] (double t, float& l, float& r) { l = r = float (0.8 * struck (t, 0.1, 300, 0.04) + 0.1 * struck (t, 0.4, 300, 0.04)); };
        check (find (48000.0, 1.0, 0.5f, soft).size() == 2, "a hit 18 dB under the one before it");
    }

    // Sensitivity: a step of a known size is found when the threshold is under
    // it. Over a held tone, whose own ripple is nothing.
    for (double db : { 6.5, 10.0, 13.0, 16.0, 19.0 })
        for (float sens : { 0.0f, 0.25f, 0.5f, 0.75f, 1.0f })
        {
            const double up = std::pow (10.0, db / 20.0), threshold = 17.0 - 12.0 * double (sens);
            const auto h = find (48000.0, 2.0, sens, [&] (double t, float& l, float& r)
            { l = r = float (0.08 * (t < 1.0 ? 1.0 : up) * std::sin (kTwoPi * 3000 * t)); });
            check (h.size() == (db > threshold + 0.6 ? 2u : 1u) || std::fabs (db - threshold) <= 0.6, "a step of " + num (db) + " dB against " + num (threshold) + ": " + std::to_string (h.size()));
        }
    {
        px::TransientDetector a, b;
        a.prepare (48000.0); b.prepare (48000.0);
        b.setSensitivity (0.5f);
        bool same = true;
        unsigned rng = 8;
        for (int i = 0; i < 96000; ++i)
        {
            rng = rng * 1664525u + 1013904223u;
            const float x = float ((double (rng >> 8) / 8388608.0 - 1.0) * ((i / 6000) % 2 ? 0.5 : 0.06));
            same = same && a.process (x, x) == b.process (x, x);
        }
        check (same, "unset, the sensitivity is 50%");
        // The step the default can tell from its neighbours.
        for (auto [db, want] : { std::pair { 10.0, 1u }, { 12.0, 2u } })
        {
            px::TransientDetector d;
            d.prepare (48000.0);
            unsigned n = 0;
            for (int i = 0; i < 96000; ++i)
            {
                const float x = float (0.08 * (i < 48000 ? 1.0 : std::pow (10.0, db / 20.0)) * std::sin (kTwoPi * 3000 * i / 48000.0));
                n += d.process (x, x) ? 1u : 0u;
            }
            check (n == want, "by default " + num (db) + " dB: " + std::to_string (n));
        }
    }

    // One hit is one hit: nothing inside the hold, and a new one after it.
    for (double rate : { 44100.0, 96000.0 })
    {
        auto pair = [&] (double gap) { return find (rate, 1.0, 1.0f, [&] (double t, float& l, float& r)
        { l = r = float (0.5 * (struck (t, 0.1, 4000, 0.003) + 2.0 * struck (t, 0.1 + gap, 4000, 0.003))); }).size(); };
        check (pair (0.030) == 1, "a second hit 30 ms later is the same one");
        check (pair (0.150) == 2, "150 ms later it is another");
    }
    {
        // And not again while it is still standing out.
        const auto h = find (48000.0, 1.0, 1.0f, [] (double t, float& l, float& r) { l = r = t < 0.1 ? 0.0f : 0.5f; });
        check (h.size() == 1, "a level that jumps and stays is one");
    }

    // Armed again only once it has come half way back, in dB. A level growing as
    // exp (k t) stands a steady 1 + 0.025 k over its average.
    {
        struct Step { double k, seconds; };
        auto grow = [] (float sens, std::initializer_list<Step> steps)
        {
            px::TransientDetector d;
            d.prepare (48000.0);
            if (sens >= 0.0f) d.setSensitivity (sens);
            int n = 0;
            double level = 0.02;
            for (const Step s : steps)
                for (int i = 0; i < int (s.seconds * 48000.0); ++i)
                {
                    level *= std::exp (s.k / 48000.0);
                    n += d.process (float (level), float (level)) ? 1 : 0;
                }
            return n;
        };
        // At 100%: hit over 5 dB, armed again under 2.5.
        check (grow (1.0f, { { 0, 0.3 }, { 45, 0.08 }, { 18, 0.08 }, { 45, 0.08 } }) == 2, "down to 3 dB is not enough to be armed again");
        check (grow (1.0f, { { 0, 0.3 }, { 45, 0.08 }, { 5, 0.12 }, { 45, 0.08 } }) == 3, "down to 1 dB is");
        // By default: hit over 11, armed again under 5.5.
        check (grow (-1.0f, { { 0, 0.3 }, { 160, 0.03 }, { 48, 0.06 }, { 160, 0.02 } }) == 2, "by default, down to 7 dB is not");
        check (grow (-1.0f, { { 0, 0.3 }, { 160, 0.03 }, { 20, 0.15 }, { 160, 0.02 } }) == 3, "by default, down to 3.5 dB is");
    }
    // A loud hit hides its own echo, for a while.
    for (double rate : { 44100.0, 96000.0 })
    {
        auto echo = [&] (double gap) { return find (rate, 0.6, 0.5f, [&] (double t, float& l, float& r)
        { l = r = t >= 0.1 && t < 0.15 ? 0.5f : t >= 0.15 + gap && t < 0.2 + gap ? 0.15f : 0.0f; }).size(); };
        check (echo (0.080) == 1, "an echo 10 dB down, 80 ms after, is not a hit");
        check (echo (0.200) == 2, "200 ms after it is one");
    }
    // Sensitivity outside its range is the end of its range.
    {
        auto held = [] (float sens, double db) { return find (48000.0, 2.0, sens, [&] (double t, float& l, float& r)
        { l = r = float (0.02 * (t < 1.0 ? 1.0 : std::pow (10.0, db / 20.0))); }).size(); };
        check (held (5.0f, 4.0) == 1 && held (1.0f, 4.0) == 1, "over 100% is 100%");
        check (held (-3.0f, 19.0) == 2 && held (0.0f, 19.0) == 2, "under 0% is 0%");
    }
    // A reset in the middle of a hold.
    {
        px::TransientDetector d;
        d.prepare (48000.0);
        bool first = false, second = false;
        for (int i = 0; i < 20; ++i) first = d.process (0.5f, 0.5f) || first;
        d.reset();
        for (int i = 0; i < 20; ++i) second = d.process (0.5f, 0.5f) || second;
        check (first && second, "a reset ends the hold");
    }

    // Both channels, either polarity, side alone.
    for (int c = 0; c < 4; ++c)
        for (double sign : { 1.0, -1.0 })
        {
            const auto h = find (48000.0, 0.5, 0.5f, [&] (double t, float& l, float& r)
            {
                const float v = t < 0.1 ? 0.0f : float (sign * 0.5 * std::exp (-(t - 0.1) / 0.02));
                if (c != 1) l = v;
                if (c == 1 || c == 2) r = v;
                if (c == 3) r = -v;
            });
            check (h.size() == 1 && h[0] < 0.1001, "found at once, wherever it is, " + std::to_string (c));
        }

    // Nothing from silence or hiss; alike at any level above it.
    check (find (48000.0, 1.0, 1.0f, [] (double, float&, float&) {}).empty(), "silence has none");
    check (find (48000.0, 1.0, 1.0f, [] (double t, float& l, float& r) { l = r = float (3e-4 * struck (t, 0.1, 900, 0.05)); }).empty(), "-70 dBFS is hiss, not a hit");
    check (find (48000.0, 1.0, 1.0f, [] (double t, float& l, float& r) { l = r = float (3e-3 * struck (t, 0.1, 900, 0.05)); }).size() == 1, "-50 is a hit");

    // Strength, and starting again.
    {
        px::TransientDetector d;
        d.prepare (48000.0);
        d.setSensitivity (1.0f);
        check (d.strength() == 0.0f, "no strength before the first");
        auto go = [&] (double db)
        {
            float got = 0;
            d.reset();
            for (int i = 0; i < 96000; ++i)
            {
                const float x = float (0.02 * (i < 48000 ? 1.0 : std::pow (10.0, db / 20.0)));
                if (d.process (x, x) && i >= 48000) got = d.strength();
            }
            return got;
        };
        const float weak = go (8.0), strong = go (14.0), most = go (30.0);
        check (weak > 0.15f && weak < strong && strong < 0.6f && most > 0.9f && most <= 1.0f, "a bigger hit is stronger: " + num (weak) + ", " + num (strong) + ", " + num (most));
        check (std::fabs (strong - 0.1 * (0.02 * std::pow (10.0, 0.7) + 0.001) / 0.021) < 0.02, "by how far it stands out, " + num (strong));
        d.reset();
        check (d.strength() == 0.0f, "a reset forgets the strength");
        // The same again after a reset, hold, level and all.
        auto run = [&] { Hits h; for (int i = 0; i < 4800; ++i) { const float x = i < 10 ? 0.0f : 0.5f; if (d.process (x, x)) h.push_back (i); } return h; };
        const auto first = run();
        d.reset();
        const auto second = run();
        check (first.size() == 1 && first == second, "a reset starts afresh");
    }

    // Bad numbers do nothing lasting.
    for (std::uint32_t bits : { 0x7fc00000u, 0xffc00000u, 0x7f800000u, 0xff800000u, 0x7f61b1e6u })   // the last is 3e38
        for (int ch : { 0, 1 })
        {
            px::TransientDetector d;
            d.prepare (48000.0);
            float in[2] { 0.0f, 0.0f };
            fill (in[ch], bits);
            (void) d.process (in[0], in[1]);
            for (int i = 0; i < 96000; ++i) (void) d.process (0.0f, 0.0f);
            int n = 0;
            for (int i = 0; i < 4800; ++i) n += d.process (0.5f, 0.5f) ? 1 : 0;
            check (n == 1 && px::isFinite (d.strength()), "after a bad number it still works");
        }
    {
        px::TransientDetector d;
        d.prepare (48000.0);
        float bad = 0.0f;
        fill (bad, 0x7fc00000u);
        d.setSensitivity (bad);
        int n = 0;
        for (int i = 0; i < 4800; ++i) n += d.process (0.5f, 0.5f) ? 1 : 0;
        d.setSensitivity (5.0f);
        check (n == 1, "a bad sensitivity does not stop it");
    }

    if (fails > 0) std::printf ("\n%d failed\n", fails);
    else std::printf ("\nall good\n");
    return fails ? 1 : 0;
}
