// The output EQ (D-196, D-197): flat it is the sound to the bit, what is drawn is what is heard, nothing clicks or runs
// away, and in the chain it comes last but for the ceiling. The first half is the test page's own (web-proto/eq).
#include "chain.h"
#include <cstring>
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <memory>
#include <functional>
#include <limits>
#include <string>
#include <vector>

static int fails = 0;
static void check (bool ok, const std::string& what) { std::printf ("%s  %s\n", ok ? "pass" : "FAIL", what.c_str()); if (! ok) ++fails; }
static std::string str (double v) { char b[32]; std::snprintf (b, sizeof b, "%.3g", v); return b; }
using px::Eq; using px::EqSettings;
using Sound = std::vector<float>;           // left, right, left ...
static constexpr double kTau = 6.283185307179586;

static EqSettings flat() { return {}; }
static EqSettings with (int b, float hz, float db, float octaves = 1, int slope = 1) { EqSettings s; s.band[b] = { true, hz, db, octaves, slope }; return s; }
// The gain a steady tone gets, dB.
static double gain (Eq& q, double rate, double hz)
{
    const int skip = int (0.4 * rate), n = int (std::round (std::ceil (0.2 * hz) / hz * rate));
    double ii = 0, qq = 0, w = 0;
    for (int i = 0; i < skip + n; ++i)
    {
        const double p = kTau * hz * i / rate;
        float l = float (0.25 * std::sin (p)), r = l;
        q.process (l, r);
        if (i >= skip) { const double h = 0.5 - 0.5 * std::cos (kTau * (i - skip) / n); ii += h * l * std::sin (p); qq += h * l * std::cos (p); w += h * 0.5; }
    }
    return 10 * std::log10 ((ii * ii + qq * qq) / (w * w * 0.0625) + 1e-20);
}
static Sound tone (double seconds, double rate = 48000)
{
    Sound s;
    for (int i = 0; i < int (seconds * rate); ++i)
    {
        const double t = i / rate, a = std::min (1.0, t / 0.2);
        s.push_back (float (a * (0.06 * std::sin (kTau * 110 * t) + 0.04 * std::sin (kTau * 165 * t))));
        s.push_back (float (a * (0.06 * std::sin (kTau * 110 * t) + 0.04 * std::sin (kTau * 220 * t + 1))));
    }
    return s;
}
// The loudest 5 ms over 3 kHz, where this low sound has nothing of its own: a click (as the envelope page's).
static double click (const Sound& s, std::size_t from)
{
    double most = 1e-14;
    const double k = std::exp (-kTau * 3000 / 48000);
    for (int c = 0; c < 2; ++c)
    {
        double z[4] {}, level = 0;
        for (std::size_t i = std::size_t (c); i < s.size(); i += 2)
        {
            double y = s[i];
            for (double& h : z) { h = k * h + (1 - k) * y; y -= h; }
            level += (y * y - level) / 240;
            if (i > 2 * from) most = std::max (most, level);
        }
    }
    return 10 * std::log10 (most);
}
static Sound run (Eq& q, Sound s, const std::function<void (int)>& each = {})
{
    for (std::size_t i = 0; i < s.size(); i += 2) { if (each) each (int (i / 2)); q.process (s[i], s[i + 1]); }
    return s;
}

int main()
{
    const Sound in = tone (3.0);
    {
        Eq q; q.prepare (48000);
        check (! q.active() && run (q, in) == in, "flat, it is the sound to the bit");
        q.set (with (EqSettings::BellA, 200, 12)); Sound a = run (q, in);
        q.set (flat()); run (q, in);
        check (a != in && ! q.active() && run (q, in) == in, "and again once a band has been used and put back");
        EqSettings s = with (EqSettings::LowCut, 200, 0, 1, 2); s.band[EqSettings::HighCut] = { true, 900, 0, 1, 0 };
        q.set (s); a = run (q, in); s.on = false; q.set (s); run (q, in);
        check (a != in && ! q.active() && run (q, in) == in, "and with the whole EQ switched off");
    }
    // What is drawn is what is heard, at every rate.
    {
        double worst = 0; std::string where;
        for (double rate : { 44100.0, 48000.0, 96000.0, 192000.0 })
            for (int b = 0; b < Eq::kBands; ++b)
                for (float at : { 40.0f, 700.0f, 9000.0f })
                    for (int v = 0; v < 3; ++v)
                    {
                        const EqSettings s = with (b, at, v == 0 ? 15.0f : v == 1 ? -15.0f : 5.0f, v == 0 ? 0.3f : v == 1 ? 1.0f : 3.0f, v);
                        for (double hz : { 35.0, 90.0, 400.0, 760.0, 3000.0, 9000.0, 16000.0 })
                        {
                            Eq q; q.prepare (rate); q.set (s); q.reset();
                            const double want = Eq::responseDb (s, float (hz), rate);
                            if (want < -70) continue;       // the measuring's own floor
                            const double off = std::fabs (gain (q, rate, hz) - want);
                            if (off > worst) { worst = off; where = "band " + str (b) + " at " + str (at) + ", heard at " + str (hz) + ", rate " + str (rate); }
                        }
                    }
        check (worst < 0.05, "the drawn curve is what is heard: at most " + str (worst) + " dB apart (" + where + ")");
    }
    {
        const auto at = [] (const EqSettings& s, float hz) { return double (Eq::responseDb (s, hz, 96000)); };
        const EqSettings bell = with (EqSettings::BellA, 1000, 12, 2);
        check (std::fabs (at (bell, 1000) - 12) < 0.01 && std::fabs (at (bell, 500) - 6) < 0.1 && std::fabs (at (bell, 2000) - 6) < 0.1, "a bell 2 octaves wide is at half its gain an octave each side");
        const EqSettings low = with (EqSettings::LowShelf, 200, -9), high = with (EqSettings::HighShelf, 4000, 9);
        check (std::fabs (at (low, 20) + 9) < 0.1 && std::fabs (at (low, 200) + 4.5) < 0.05 && std::fabs (at (low, 4000)) < 0.05, "a low shelf: all of it at the bottom, half at its corner, none above");
        check (std::fabs (at (high, 40000) - 9) < 0.1 && std::fabs (at (high, 4000) - 4.5) < 0.05 && std::fabs (at (high, 200)) < 0.05, "and a high shelf the other way up");
        bool fine = true;
        for (int v = 0; v < 3; ++v)
        {
            const double want = v == 0 ? 12 : v == 1 ? 24 : 48;
            const EqSettings lc = with (EqSettings::LowCut, 1000, 0, 1, v), hc = with (EqSettings::HighCut, 250, 0, 1, v);        // low, where the sample rate does not bend it
            fine = fine && std::fabs (at (lc, 250) - at (lc, 125) - want) < 0.5 && std::fabs (at (hc, 1000) - at (hc, 2000) - want) < 0.5
                        && std::fabs (at (lc, 1000) + 3.01) < 0.02 && std::fabs (at (hc, 250) + 3.01) < 0.02;
        }
        check (fine, "the cuts fall 12, 24 and 48 dB an octave, 3 dB down at their corner");
    }
    // Everything thrown about four times a second, on a low steady chord.
    {
        std::printf ("\nclicks over 3 kHz, dBFS: moved / the louder end standing still\n");
        struct Throw { const char* name; EqSettings a, b; };
        EqSettings off = with (EqSettings::LowCut, 150, 0, 1, 1); off.band[0].on = false;
        EqSettings offH = with (EqSettings::HighCut, 500, 0, 1, 1); offH.band[5].on = false;
        EqSettings many = with (EqSettings::LowShelf, 200, 15); many.band[2] = { true, 120, -15, 0.5f, 1 }; many.band[3] = { true, 300, 15, 2, 1 }; many.band[4] = { true, 1000, -15, 1, 1 };
        EqSettings none = many; none.on = false;
        const Throw all[] {
            { "low cut on and off", off, with (EqSettings::LowCut, 150, 0, 1, 1) },
            { "low cut 20 to 2,000 Hz", with (EqSettings::LowCut, 20, 0), with (EqSettings::LowCut, 2000, 0) },
            { "low cut 12 to 48 dB", with (EqSettings::LowCut, 150, 0, 1, 0), with (EqSettings::LowCut, 150, 0, 1, 2) },
            { "low shelf -15 to +15 dB", with (EqSettings::LowShelf, 200, -15), with (EqSettings::LowShelf, 200, 15) },
            { "low shelf 20 to 2,000 Hz", with (EqSettings::LowShelf, 20, 15), with (EqSettings::LowShelf, 2000, 15) },
            { "bell -15 to +15 dB", with (EqSettings::BellA, 165, -15), with (EqSettings::BellA, 165, 15) },
            { "bell 20 Hz to 20 kHz", with (EqSettings::BellB, 20, 15), with (EqSettings::BellB, 20000, 15) },
            { "bell 0.1 to 4 octaves", with (EqSettings::BellB, 140, 15, 0.1f), with (EqSettings::BellB, 140, 15, 4) },
            { "high shelf -15 to +15 dB", with (EqSettings::HighShelf, 500, -15), with (EqSettings::HighShelf, 500, 15) },
            { "high shelf 500 Hz to 20 kHz", with (EqSettings::HighShelf, 500, 15), with (EqSettings::HighShelf, 20000, 15) },
            { "high cut on and off", offH, with (EqSettings::HighCut, 500, 0, 1, 1) },
            { "high cut 500 Hz to 20 kHz", with (EqSettings::HighCut, 500, 0), with (EqSettings::HighCut, 20000, 0) },
            { "high cut 12 to 48 dB", with (EqSettings::HighCut, 500, 0, 1, 0), with (EqSettings::HighCut, 500, 0, 1, 2) },
            { "the whole EQ on and off", none, many },
        };
        for (const auto& t : all)
        {
            double still = -200;
            for (const auto* s : { &t.a, &t.b }) { Eq q; q.prepare (48000); q.set (*s); q.reset(); still = std::max (still, click (run (q, in), 48000)); }
            Eq q; q.prepare (48000); q.set (t.a); q.reset();
            const double c = click (run (q, in, [&] (int i) { if (i % 6016 == 0) q.set (i / 6016 % 2 ? t.b : t.a); }), 48000);
            std::printf ("      %-28s %7.1f / %7.1f\n", t.name, c, still);
            check (c < -60 || c < still + 6, std::string (t.name) + " does not click");
        }
    }
    {
        // Any settings, any speed, a loud noise: bounded by what fifteen dB in four bands can add up to; and it forgets.
        std::uint32_t seed = 7; const auto rnd = [&] { seed = seed * 1664525u + 1013904223u; return float (seed >> 8) / 16777216.0f; };
        Eq q; q.prepare (44100);
        float most = 0; bool fine = true;
        for (int i = 0; i < 44100 * 30; ++i)
        {
            if (i % 97 == 0) { EqSettings s; for (auto& b : s.band) b = { rnd() < 0.8f, 20 * std::pow (1000.0f, rnd()), 30 * rnd() - 15, 0.1f + 3.9f * rnd(), int (3 * rnd()) }; s.on = rnd() < 0.9f; q.set (s); }
            float l = 2 * rnd() - 1, r = 2 * rnd() - 1; q.process (l, r);
            fine = fine && px::isFinite (l) && px::isFinite (r); most = std::max ({ most, std::fabs (l), std::fabs (r) });
        }
        check (fine && most < 1000, "thrown to anywhere 450 times a second for 30 s, finite and bounded (at most " + str (20 * std::log10 (most)) + " dB over full scale)");
        q.set (with (EqSettings::BellA, 100, 12)); q.reset();
        // Read as the program runs, as real sound is: written as constants, Clang's fast-math takes them for impossible and the check with them.
        static volatile std::uint32_t nanBits = 0x7fc00000u, infBits = 0x7f800000u;
        const auto put = [] (float& f, volatile std::uint32_t& from) { const std::uint32_t bits = from; std::memcpy (&f, &bits, sizeof f); };
        float l = 0.0f, r = 0.1f; put (l, nanBits); q.process (l, r);
        fine = l == 0 && r == 0;
        for (int i = 0; i < 1000; ++i) { l = r = 0.1f; q.process (l, r); fine = fine && px::isFinite (l); }
        EqSettings bad = with (EqSettings::BellA, 100, 12); put (bad.band[EqSettings::BellA].hz, nanBits); put (bad.band[EqSettings::BellA].db, infBits); q.set (bad);
        for (int i = 0; i < 1000; ++i) { l = r = 0.1f; q.process (l, r); fine = fine && px::isFinite (l) && std::fabs (l) < 10; }
        check (fine, "a bad number in the sound or the settings does not stay");
    }
    {
        double d = 0;
        // The EQ alone, however the host cuts its blocks, settings changing at the same moments.
        const auto cutUp = [&] (int N)
        {
            Eq q; q.prepare (48000); Sound s = in;
            for (std::size_t at = 0; at < s.size(); at += 2 * std::size_t (N))
            {
                if (at / 2 % 4800 == 0) q.set (at / 2 / 4800 % 2 ? with (EqSettings::BellA, 300, 9) : with (EqSettings::LowCut, 90, 0));
                for (std::size_t i = at; i < std::min (s.size(), at + 2 * std::size_t (N)); i += 2) q.process (s[i], s[i + 1]);
            }
            return s;
        };
        check (cutUp (32) == cutUp (480) && cutUp (480) == cutUp (75), "the host's block size changes nothing");
        // Mono: the EQ of the fold is the fold of the EQ.
        Eq a, b; EqSettings s = with (EqSettings::LowShelf, 150, 9); s.band[3] = { true, 2000, -9, 1, 1 }; s.band[0] = { true, 60, 0, 1, 2 };
        for (Eq* q : { &a, &b }) { q->prepare (48000); q->set (s); q->reset(); }
        Sound both = run (a, in), fold = in; for (std::size_t i = 0; i < fold.size(); i += 2) fold[i] = fold[i + 1] = 0.5f * (in[i] + in[i + 1]);
        fold = run (b, fold); d = 0;
        for (std::size_t i = 0; i < fold.size(); i += 2) d = std::max (d, std::fabs (0.5 * (double (both[i]) + both[i + 1]) - fold[i]));
        check (d < 1e-5, "folded to mono, it is the same EQ on the mono sound");
    }
    // In the chain.
    const auto play = [&] (px::Chain& c, Sound x, const std::function<void (int, px::Params&)>& each = {}, px::Params p = {}, int N = 128)
    {
        std::vector<float> l (x.size() / 2), r (l.size());
        for (std::size_t i = 0; i < l.size(); ++i) { l[i] = x[2 * i]; r[i] = x[2 * i + 1]; }
        for (std::size_t at = 0; at < l.size(); at += std::size_t (N))
        {
            if (each) each (int (at), p);
            c.setParams (p);
            c.process (l.data() + at, r.data() + at, std::min (std::size_t (N), l.size() - at));
        }
        for (std::size_t i = 0; i < l.size(); ++i) { x[2 * i] = l[i]; x[2 * i + 1] = r[i]; }
        return x;
    };
    const auto made = [] (const px::Params& p) { auto c = std::make_unique<px::Chain>(); c->prepare (48000, 512); c->setParams (p); c->snapSmoothers(); return c; };
    const auto most = [] (const Sound& s, std::size_t from = 0) { float m = 0; for (std::size_t i = 2 * from; i < s.size(); ++i) m = std::max (m, std::fabs (s[i])); return m; };
    const float ceiling = std::pow (10.0f, 0.05f * -0.3f);
    {
        px::Params p; p.ceiling = ceiling;
        check (p.isLand() && play (*made (p), in, {}, p) == in, "in the chain, at Land and flat, the plugin nulls");
        p.eq = with (EqSettings::BellA, 200, 9);
        check (! p.isLand(), "a band turned is not Land");
        Eq q; q.prepare (48000); q.set (p.eq); q.reset();
        const Sound want = run (q, in), got = play (*made (p), in, {}, p);
        double d = 0; for (std::size_t i = 0; i < in.size(); ++i) d = std::max (d, std::fabs (double (want[i]) - got[i]));
        check (d < 1e-6, "at Land with a band turned, it is the sound EQed and nothing else (" + str (d) + ")");
        // At Dry/Wet 0% and a trim, still.
        p.mix = 0; p.trimOut = 2; const Sound dry = play (*made (p), in, {}, p);
        d = 0; for (std::size_t i = 0; i < in.size(); ++i) d = std::max (d, std::fabs (double (want[i]) - dry[i]));
        check (d < 1e-6, "and with Dry/Wet at 0% it shapes the dry sound the same");
        for (int block : { 16, 128, 480 })
        {
            px::Params o; o.ceiling = ceiling;
            const Sound s = play (*made (o), in, [&] (int i, px::Params& x) { x.eq = i > 24000 && i < 72000 ? with (EqSettings::LowShelf, 150, -12) : flat(); }, o, block);
            check (std::equal (s.begin() + 2 * 96000, s.end(), in.begin() + 2 * 96000) && ! std::equal (s.begin(), s.end(), in.begin()), "turned by hand and put back, the plugin nulls again (blocks of " + std::to_string (block) + ")");
        }
    }
    {
        Sound loud = in; for (float& v : loud) v *= 9;
        px::Params p; p.ceiling = ceiling; p.eq = with (EqSettings::LowShelf, 200, 15);
        auto c = made (p); const Sound s = play (*c, loud, {}, p);
        check (most (s) <= 0.9662f && c->eqHeld() < 0.5f, "15 dB up on a loud sound stays under the ceiling (" + str (20 * std::log10 (most (s))) + " dB), and says it is held");
        // Bent as little as can be: what is over 3 kHz is not a clipped sound's.
        check (click (s, 48000) < -45, "eased there, not cut off: " + str (click (s, 48000)) + " dB over 3 kHz");
        const Sound far = play (*c, in, {}, p);
        check (c->eqHeld() > 0.98f && most (far, 96000) > 0.2f, "and lets go for a quiet one");
    }
    {
        // Turned by hand while it plays, in the chain: no click.
        px::Params p; p.ceiling = ceiling;
        const Sound s = play (*made (p), in, [] (int i, px::Params& x) { x.eq = i / 6016 % 2 ? with (EqSettings::BellA, 165, 15) : flat(); }, p);
        check (click (s, 48000) < -60, "a bell thrown from 0 to 15 dB at Land does not click (" + str (click (s, 48000)) + " dB)");
    }
    {
        check (Eq::ringSeconds (flat()) == 0 && Eq::ringSeconds (with (EqSettings::BellA, 400, 6)) < 0.1, "flat it rings for no time, an ordinary bell for hardly any");
        // As long as it says, and not much longer than it need: a hit, then silence.
        bool right = true;
        for (const EqSettings& s : { with (EqSettings::BellA, 20, 15, 0.1f), with (EqSettings::BellB, 200, -15, 0.2f), with (EqSettings::LowCut, 40, 0, 1, 2), with (EqSettings::LowShelf, 60, 15) })
        {
            Eq q; q.prepare (48000); q.set (s); q.reset();
            const double t = Eq::ringSeconds (s); double early = 0, late = 0;
            const int n = int (1.3 * t * 48000);
            for (int i = 0; i < n; ++i) { float l = i == 0 ? 1.0f : 0.0f, r = l; q.process (l, r); if (i > int (t * 48000)) late = std::max (late, std::fabs (double (l))); else if (i > 0 && i < 4800) early = std::max (early, std::fabs (double (l))); }
            if (late > 2e-6 * early) { right = false; std::printf ("      %g s: %g after it, %g at first\n", t, late, early); }
        }
        check (right, "it has rung out by the time it says");
    }
    {
        // What the window draws from.
        auto tap = std::make_unique<px::EqTap>(); px::Params p; p.ceiling = ceiling; p.eq = with (EqSettings::BellA, 110, 6);
        auto c = made (p); c->setEqTap (tap.get());
        std::vector<float> x (px::EqTap::kSize);
        const Sound none = play (*c, in, {}, p);
        const bool asleep = tap->count() == 0 && ! tap->read (0, x.data());
        const Sound part (in.begin(), in.begin() + 2 * 20000);
        tap->ask (48000); c = made (p); c->setEqTap (tap.get()); const Sound s = play (*c, part, {}, p);
        bool same = tap->read (px::EqTap::InL, x.data()); for (int i = 0; i < px::EqTap::kSize; ++i) same = same && std::fabs (x[std::size_t (i)] - in[std::size_t (2 * (20000 - px::EqTap::kSize + i))]) < 1e-6f;
        same = same && tap->read (px::EqTap::OutR, x.data()); for (int i = 0; i < px::EqTap::kSize; ++i) same = same && x[std::size_t (i)] == s[std::size_t (2 * (20000 - px::EqTap::kSize + i) + 1)];
        (void) play (*c, in, {}, p); const unsigned at = tap->count(); (void) play (*c, in, {}, p);
        check (asleep && same && tap->count() == at && ! tap->read (0, x.data()), "kept for the window, before and after, only while it asks");
    }
    std::printf (fails ? "EQ: %d FAILED\n" : "EQ: all good\n", fails);
    return fails ? 1 : 0;
}
