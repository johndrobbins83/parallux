// Scoop and the cloud's Soften (D-184): the note Deep Sea makes far louder than the rest is calmed and
// the others are left; nothing at Land, nothing louder, no clicks; the thin cloud no longer ticks.
#include "chain.h"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <functional>
#include <limits>
#include <memory>
#include <string>
#include <vector>

static int fails = 0;
static void check (bool ok, const std::string& what)
{
    std::printf ("%s  %s\n", ok ? "pass" : "FAIL", what.c_str());
    if (! ok) ++fails;
}
static std::string num (double v) { char b[32]; std::snprintf (b, sizeof b, "%.2f", v); return b; }

struct Sound { std::vector<float> l, r; };
static double hzOf (int midi) { return 440.0 * std::pow (2.0, (midi - 69) / 12.0); }

static Sound run (const px::Params& p, Sound s, double rate = 48000, const std::function<void (px::Chain&, int)>& each = {})
{
    auto c = std::make_unique<px::Chain>();
    c->prepare (rate, 256);
    c->setParams (p);
    c->snapSmoothers();
    for (int i = 0; i + 256 <= int (s.l.size()); i += 256)
    {
        if (each) each (*c, i);
        c->process (s.l.data() + i, s.r.data() + i, 256);
    }
    return s;
}
static double db (double v) { return 10.0 * std::log10 (v + 1e-20); }
static double level (const Sound& s, std::size_t from = 0)
{
    double e = 0;
    for (std::size_t i = from; i < s.l.size(); ++i) e += double (s.l[i]) * s.l[i] + double (s.r[i]) * s.r[i];
    return db (e / 2 / double (s.l.size() - from));
}
static double mono (const Sound& s) { double e = 0; for (std::size_t i = 0; i < s.l.size(); ++i) { const double m = 0.5 * (double (s.l[i]) + s.r[i]); e += m * m; } return db (e / double (s.l.size())); }
static double correlation (const Sound& s) { double a = 0, b = 0, c = 0; for (std::size_t i = 0; i < s.l.size(); ++i) { a += double (s.l[i]) * s.l[i]; b += double (s.r[i]) * s.r[i]; c += double (s.l[i]) * s.r[i]; } return c / std::sqrt (a * b + 1e-30); }
// The most it bends from one sample to the next: a click is a corner.
static double corner (const Sound& s) { double m = 0; for (std::size_t i = 2; i < s.l.size(); ++i) m = std::max (m, std::fabs (double (s.l[i]) - 2.0 * s.l[i - 1] + s.l[i - 2])); return m; }

// Bells, each struck at once and dying away, on one note after another.
static Sound bells (double seconds, double rate = 48000)
{
    const std::size_t n = std::size_t (seconds * rate);
    Sound s { std::vector<float> (n), std::vector<float> (n) };
    const int notes[] { 61, 66, 68, 73, 64, 71, 61, 76, 57, 69, 63, 73 };
    const double parts[4][3] { { 1, 1, 1.1 }, { 2, 0.55, 1.6 }, { 2.76, 0.4, 2.2 }, { 5.4, 0.28, 4 } };
    for (int k = 0; k * 0.75 < seconds; ++k)
        for (const auto& p : parts)
            for (std::size_t i = 0, at = std::size_t (k * 0.75 * rate); at + i < n && i < std::size_t (3 * rate); ++i)
            {
                const double t = double (i) / rate, v = 0.12 * p[1] * std::sin (6.283185307 * hzOf (notes[k % 12]) * p[0] * t) * std::exp (-t * p[2]) * std::min (1.0, t / 0.001);
                s.l[at + i] += float (v * (1 - 0.3 * std::sin (k * 2.1)));
                s.r[at + i] += float (v * (1 + 0.3 * std::sin (k * 2.1)));
            }
    return s;
}
// A scale held note by note, so that Scoop knows the neighbours; the last one is what is measured.
static Sound scale (int last, double rate = 48000)
{
    Sound s;
    for (int m : { 49, 52, 54, 56, 57, 59, 63, 64, 61, 66, last, last, last })
        for (int i = 0; i < int (rate); ++i)
        {
            const double t = i / rate, g = std::min ({ 1.0, t / 0.02, (1.0 - t) / 0.02 });
            s.l.push_back (float (0.1 * g * std::sin (6.283185307 * hzOf (m) * t)));
            s.r.push_back (float (0.1 * g * std::sin (6.283185307 * hzOf (m) * t + 0.5)));
        }
    return s;
}
static px::Params at (float axis, px::Place place, float scoop)
{
    px::Params p;
    p.axis = axis;
    p.below.place = place;
    p.below.scoop = scoop;
    p.axisCloud = false;
    return p;
}

int main()
{
    using px::Place;
    const auto water = Place::Underwater, earth = Place::Underground;
    for (double rate : { 44100.0, 48000.0, 96000.0, 192000.0 })
    {
        auto cut = [&] (int midi) { const auto s = scale (midi, rate); const std::size_t from = std::size_t (rate * 11); return level (run (at (-1, water, 0), s, rate), from) - level (run (at (-1, water, 1), s, rate), from); };
        const double c = cut (61), d = cut (63);
        check (c > 4.0 && c < 7.0 && c - d > 3.0, "Deep Sea at " + num (rate) + ": C#4 turned down " + num (c) + " dB, D#4 " + num (d));
    }
    const Sound b = bells (8);
    {
        const double was = level (run (at (-0.6f, earth, 0), b)), is = level (run (at (-0.6f, earth, 1), b));
        check (std::fabs (was - is) < 0.5, "Underground, with nothing standing out, is left alone (" + num (was - is) + " dB)");
    }
    // Noise unlike on the two sides is what rule 5's record for the below stage is measured with: on
    // it, no worse at all. Bells are a few notes, and calming one that is nearer the middle than the
    // rest moves the figure a little.
    Sound noise;
    {
        std::uint32_t k = 7;
        double l = 0, r = 0;
        auto next = [&k] { k = k * 1664525u + 1013904223u; return double (k >> 8) / 8388608.0 - 1.0; };
        for (int i = 0; i < 48000 * 20; ++i) { l += (next() - l) * 0.1; r += (next() - r) * 0.1; noise.l.push_back (float (0.4 * l)); noise.r.push_back (float (0.4 * r)); }
    }
    const Sound longer = bells (20);
    for (const Sound* in : { (const Sound*) &noise, &longer }) for (Place pl : { earth, water }) for (float a : { -0.2f, -0.4f, -0.6f, -0.8f, -1.0f })
    {
        const bool hiss = in == &noise;
        const Sound was = run (at (a, pl, 0), *in), is = run (at (a, pl, 1), *in);
        const double lossWas = level (was) - mono (was), lossIs = level (is) - mono (is);
        check (level (is) <= level (was) + 0.02 && corner (is) <= corner (was) * 1.05,
               (hiss ? "Noise, " : "Bells, ") + std::string (pl == water ? "Water " : "Earth ") + num (a) + ": never louder, no corners (" + num (level (is) - level (was)) + " dB)");
        check (lossIs < lossWas + (hiss ? 0.01 : 0.15) && correlation (is) > correlation (was) - (hiss ? 0.002 : 0.03),
               "  and in mono as before: loses " + num (lossIs) + " dB, was " + num (lossWas) + "; correlation " + num (correlation (is)) + ", was " + num (correlation (was)));
    }
    {
        // Moved while it plays: the Axis all the way and back, the place, the knob itself.
        auto moves = [&] (float scoop, bool knob) { return run (at (0, water, scoop), b, 48000, [=] (px::Chain& c, int i)
        {
            const double t = i / 48000.0;
            auto p = at (float (-std::fabs (std::sin (t * 1.3))), t > 4 ? Place::Underground : Place::Underwater, knob && (i / 12288) % 2 ? 0.0f : scoop);
            c.setParams (p);
        }); };
        const double plain = corner (moves (0, false));
        check (corner (moves (1, false)) < plain * 1.1 && corner (moves (1, true)) < plain * 1.1, "the Axis, the place and the knob moved as it plays: no clicks");
    }
    {
        // Back at Land the sound itself, and with nothing below at all.
        const Sound still = run (at (0, water, 1), b);
        check (still.l == b.l && still.r == b.r, "at Land, all the way up, it is the sound to the bit");
        const Sound back = run (at (-1, water, 1), b, 48000, [&] (px::Chain& c, int i) { if (i >= 48000 * 3) c.setParams (at (0, water, 1)); });
        bool same = true;
        for (std::size_t i = 48000 * 6; i < b.l.size(); ++i) same = same && back.l[i] == b.l[i] && back.r[i] == b.r[i];
        check (same, "and so once it is back there");
    }
    {
        Sound loud = b;
        std::uint32_t k = 3;
        for (std::size_t i = 0; i < loud.l.size(); ++i) { k = k * 1664525u + 1013904223u; loud.l[i] = (k >> 31) ? 4.0f : -4.0f; loud.r[i] = i % 4000 < 2000 ? 4.0f : -4.0f; }
        loud.l[70000] = std::numeric_limits<float>::quiet_NaN(); loud.r[70001] = std::numeric_limits<float>::infinity();
        px::Subterranean u; u.prepare (48000);
        px::Scoop s; s.prepare (48000); s.set (1);
        u.setParams (at (-1, water, 1).onAxis().below.settings()); u.snap();
        double was = 0, is = 0; bool fine = true;
        for (std::size_t i = 0; i < loud.l.size(); ++i) { const px::StereoFrame in { loud.l[i], loud.r[i] }; const auto o = u.process (in); const auto y = s.process (in, o); fine = fine && px::isFinite (y.left) && px::isFinite (y.right); was = std::max (was, double (std::fabs (o.left))); is = std::max (is, double (std::fabs (y.left))); }
        check (fine && is < was * 1.3, "by itself, 12 dB over full scale with a bad number: bounded (" + num (is) + ", the stage " + num (was) + ")");
    }

    // ---- Soften
    auto cloud = [] (float soften, px::GrainParams g, const Sound& s)
    {
        g.soften = soften;
        auto c = std::make_unique<px::Granular>();
        c->prepare (48000); c->setParams (g); c->snap();
        Sound o = s;
        for (std::size_t i = 0; i < s.l.size(); ++i) { const auto y = c->process (s.l[i], s.r[i]); o.l[i] = y.left; o.r[i] = y.right; }
        return o;
    };
    // Ticks: 2 ms over 3 kHz that stand 10 dB over the 60 ms either side.
    auto ticks = [] (const Sound& s)
    {
        std::vector<double> e;
        double a = 0, z = 0, sum = 0;
        const double k = 1 - std::exp (-6.283185307 * 3000 / 48000);
        for (std::size_t i = 0; i < s.l.size(); ++i) { const double x = 0.5 * (double (s.l[i]) + s.r[i]); a += (x - a) * k; const double y = x - a; z += (y - z) * k; sum += (y - z) * (y - z); if (i % 96 == 95) { e.push_back (sum / 96); sum = 0; } }
        int n = 0;
        for (std::size_t i = 30; i + 31 < e.size(); ++i)
        {
            std::vector<double> m (e.begin() + long (i) - 30, e.begin() + long (i) - 3); m.insert (m.end(), e.begin() + long (i) + 4, e.begin() + long (i) + 31);
            std::nth_element (m.begin(), m.begin() + 27, m.end());
            if (e[i] > 1e-8 && db ((e[i] + 1e-12) / (m[27] + 1e-9)) > 10 && e[i] >= e[i - 1] && e[i] > e[i + 1]) ++n;
        }
        return n;
    };
    px::GrainParams plain;
    plain.mix = 0.8f;
    const Sound long_ = bells (16);
    const Sound asIs = cloud (0, plain, long_), some = cloud (0.4f, plain, long_), all = cloud (1, plain, long_);
    check (ticks (asIs) > 20 && ticks (some) < ticks (asIs) / 2 && ticks (all) <= 1,
           "the default cloud ticks " + std::to_string (ticks (asIs)) + " times on bells; softened 40% " + std::to_string (ticks (some)) + ", 100% " + std::to_string (ticks (all)));
    for (auto g : { plain, px::CloudPlaces::space(), px::CloudPlaces::heaven(), px::CloudPlaces::below() })
    {
        const double was = level (cloud (0, g, long_)), is = level (cloud (0.4f, g, long_)), full = level (cloud (1, g, long_));
        check (is < was + 0.3 && full < was + 0.3 && is > was - 3, "a cloud softened is no louder (" + num (is - was) + ", " + num (full - was) + " dB)");
    }
    {
        px::Params p;
        p.grain.soften = 1.0f;
        const Sound o = run (p, b);
        check (o.l == b.l && o.r == b.r, "with no cloud, Soften is nothing at all");
        p.grain.mix = 0.8f;
        const Sound gone = run (p, b, 48000, [&] (px::Chain& c, int i) { if (i >= 48000 * 3) { px::Params q; q.grain.soften = 1.0f; c.setParams (q); } });
        bool same = true;
        for (std::size_t i = 48000 * 5; i < b.l.size(); ++i) same = same && gone.l[i] == b.l[i];
        check (same, "and once the cloud is off again");
        // Moved while it plays.
        auto turned = [&] (bool knob) { return run (p, b, 48000, [=] (px::Chain& c, int i) { auto q = p; q.grain.soften = knob && (i / 6144) % 2 ? 1.0f : 0.0f; c.setParams (q); }); };
        check (corner (turned (true)) < corner (turned (false)) * 1.1, "turned as it plays: no clicks");
    }
    std::printf (fails ? "\n%d failed\n" : "\nall good\n", fails);
    return fails ? 1 : 0;
}
