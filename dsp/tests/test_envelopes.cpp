// The field envelopes (D-91, D-95): the envelope's own shape, what starts and holds it, and what
// it does to width, position, distance and the texture bed in the chain. At Amount 0, nothing.
#include "chain.h"
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <string>
#include <vector>

static int fails = 0;
static void check (bool ok, const std::string& what)
{
    std::printf ("%s  %s\n", ok ? "pass" : "FAIL", what.c_str());
    if (! ok) ++fails;
}
static std::string num (double v) { char b[32]; std::snprintf (b, sizeof b, "%.4g", v); return b; }
static double dB (double p) { return 10 * std::log10 (std::max (p, 1e-30)); }

constexpr double kSr = 48000.0;
using px::EnvParams;
using px::EnvShape;
using px::EnvTrigger;
using px::FieldEnvelopes;

struct Audio { std::vector<float> l, r; };
static Audio noise (int n, float level = 0.1f)
{
    Audio a { std::vector<float> (std::size_t (n)), std::vector<float> (std::size_t (n)) };
    std::uint32_t s = 1;
    for (int i = 0; i < n; ++i)
    {
        s = s * 1664525u + 1013904223u; a.l[std::size_t (i)] = level * (float (s >> 8) / 8388608.0f - 1.0f);
        s = s * 1664525u + 1013904223u; a.r[std::size_t (i)] = level * (float (s >> 8) / 8388608.0f - 1.0f);
    }
    return a;
}
// A kick every half second, nothing between.
static float kick (int i)
{
    const double t = double (i % 24000) / kSr;
    return float (0.6 * std::sin (2 * 3.141592653589793 * 55 * t * (1 + 2 * std::exp (-t * 40))) * std::exp (-t * 18));
}

// The envelope of one field by hand (MIDI), held for so long, read every sample.
static std::vector<float> shape (const EnvShape& s, double heldFor, double seconds)
{
    FieldEnvelopes f; f.prepare (kSr);
    EnvParams p; p.trigger = EnvTrigger::midi; p.width = s; p.width.amount = 1.0f;
    f.setParams (p); f.snap();
    std::vector<float> v (std::size_t (seconds * kSr));
    f.noteOn();
    for (std::size_t i = 0; i < v.size(); ++i)
    {
        if (i == std::size_t (heldFor * kSr)) f.noteOff();
        v[i] = f.process (0.0f, 0.0f).width;
    }
    return v;
}

int main()
{
    {
        // The envelope's own shape.
        EnvShape s; s.attackMs = 100; s.decayMs = 200; s.sustain = 0.5f; s.releaseMs = 400;
        const auto v = shape (s, 1.0, 2.0);
        const auto top = std::size_t (std::find_if (v.begin(), v.end(), [] (float x) { return x >= 1.0f; }) - v.begin());
        check (std::fabs (double (top) / kSr - 0.1) < 0.0005, "a 100 ms attack is at the top at " + num (double (top) / kSr * 1000) + " ms");
        const float at300 = v[std::size_t (0.3 * kSr)];
        check (std::fabs (at300 - 0.505f) < 0.01f, "a 200 ms decay is 99% of the way to its 50% sustain 200 ms later (" + num (at300) + ")");
        check (v[std::size_t (0.9 * kSr)] == 0.5f, "held at the sustain while the note is");
        const float at1400 = v[std::size_t (1.4 * kSr)];
        check (at1400 < 0.006f && at1400 > 0.004f, "a 400 ms release is 99% of the way down in 400 ms (" + num (at1400) + ")");
        check (v.back() == 0.0f, "and then nothing");
        double step = 0;
        for (std::size_t i = 1; i < v.size(); ++i) step = std::max (step, double (std::fabs (v[i] - v[i - 1])));
        // No faster than the attack climbs, or the decay falls from the top: no step.
        const double slope = std::max (1.0 / (0.1 * kSr), 0.5 * (1.0 - std::exp (-4.6 / (0.2 * kSr))));
        check (step <= slope + 1e-7, "never a step past its own slopes (" + num (step) + ", " + num (slope) + ")");
    }
    {
        // A new hit carries on from where it is (John, D-95): fast notes, a slow attack, no step.
        FieldEnvelopes f; f.prepare (kSr);
        EnvParams p; p.trigger = EnvTrigger::midi; p.width.amount = 1; p.width.attackMs = 300; p.width.releaseMs = 500;
        f.setParams (p); f.snap();
        double step = 0, last = 0, low = 1;
        for (int i = 0; i < int (kSr); ++i)
        {
            if (i % 4800 == 0) f.noteOn();
            if (i % 4800 == 2400) f.noteOff();
            const double v = f.process (0, 0).width;
            step = std::max (step, std::fabs (v - last));
            if (i > 4800) low = std::min (low, v);
            last = v;
        }
        // No faster than the attack climbs or the release falls from the top: never a drop to nothing.
        const double slope = std::max (1.0 / (0.3 * kSr), 1.0 - std::exp (-4.6 / (0.5 * kSr)));
        check (step <= slope + 1e-7, "a new note carries on from where it is: no step (" + num (step) + ", its slopes " + num (slope) + ")");
        check (low > 0.05, "and fast notes make one movement: it never falls back to nothing (" + num (low) + " at least)");
    }
    {
        // What starts it: each kick, as the detector finds it (D-46).
        FieldEnvelopes f; f.prepare (kSr);
        EnvParams p; p.width.amount = 1; f.setParams (p); f.snap();
        for (int i = 0; i < int (4 * kSr); ++i) { const float x = kick (i); f.process (x, x); }
        check (f.hits() == 8, "a hit for each of 8 kicks in 4 s (" + std::to_string (f.hits()) + ")");
        // Off: none. MIDI: notes and not the sound.
        FieldEnvelopes g; g.prepare (kSr); p.trigger = EnvTrigger::off; g.setParams (p); g.snap();
        g.noteOn();
        double most = 0;
        for (int i = 0; i < int (2 * kSr); ++i) { const float x = kick (i); most = std::max (most, double (g.process (x, x).width)); }
        check (g.hits() == 0 && most == 0, "trigger off: nothing starts it, not a note nor a kick");
        FieldEnvelopes m; m.prepare (kSr); p.trigger = EnvTrigger::midi; m.setParams (p); m.snap();
        for (int i = 0; i < int (2 * kSr); ++i) { const float x = kick (i); m.process (x, x); }
        const int fromKicks = m.hits();
        m.noteOn(); m.process (0, 0);
        check (fromKicks == 0 && m.hits() == 1, "trigger MIDI: the notes start it, the kicks do not");
        // A note on one trigger does not linger into another.
        FieldEnvelopes n; n.prepare (kSr); p.trigger = EnvTrigger::transient; n.setParams (p); n.noteOn(); n.process (0, 0);
        check (n.hits() == 0, "a note while the trigger is the sound does nothing");
    }
    {
        // Held while the sound lasts (John, D-95): a note that starts with a hit and lasts a second
        // holds its sustain to the end of it, and then lets go.
        FieldEnvelopes f; f.prepare (kSr);
        EnvParams p; p.width.amount = 1; p.width.attackMs = 5; p.width.decayMs = 100; p.width.sustain = 0.6f; p.width.releaseMs = 300;
        f.setParams (p); f.snap();
        std::vector<float> v (std::size_t (2 * kSr));
        for (std::size_t i = 0; i < v.size(); ++i)
        {
            const double t = double (i) / kSr;
            const float x = t < 1 ? float (0.5 * std::sin (2 * 3.141592653589793 * 220 * t) * std::min (1.0, t / 0.002)) : 0.0f;
            v[i] = f.process (x, x).width;
        }
        check (f.hits() == 1, "one hit for the note");
        check (std::fabs (v[std::size_t (0.9 * kSr)] - 0.6f) < 1e-6f, "its sustain held while the note lasts (" + num (v[std::size_t (0.9 * kSr)]) + ")");
        const float after = v[std::size_t (1.3 * kSr)];
        check (after < 0.6f * 0.02f, "let go when it ends: 300 ms on, " + num (after));
    }
    {
        // Bad numbers leave things as they were; extremes stay in range.
        FieldEnvelopes f; f.prepare (kSr);
        EnvParams p; p.width.amount = 1; p.width.attackMs = 1; f.setParams (p);
        float nan; const std::uint32_t q = 0x7fc00000u; std::memcpy (&nan, &q, sizeof nan);
        EnvParams bad = p; bad.width.amount = nan; bad.width.attackMs = nan; bad.sens = nan; bad.trigger = EnvTrigger (9);
        f.setParams (bad); f.snap();
        bool fine = true;
        for (int i = 0; i < int (kSr); ++i)
        {
            const float x = kick (i) * 50.0f;
            const auto o = f.process (i == 100 ? nan : x, x);
            fine = fine && std::isfinite (o.width) && std::fabs (o.width) <= 1.0f;
        }
        check (fine && f.hits() == 2, "a bad number changes nothing, and loud or broken input stays in range (" + std::to_string (f.hits()) + " hits)");
    }

    // ---- in the chain ------------------------------------------------------------------------
    using P = px::Params;
    auto play = [] (const P& p, Audio a, std::vector<int> notes = {})
    {
        px::Chain c; c.prepare (kSr, 480); c.setParams (p); c.snapSmoothers();
        for (std::size_t i = 0; i < a.l.size(); i += 480)
        {
            for (int n : notes) if (std::size_t (n) == i) c.noteOn();
            c.process (a.l.data() + i, a.r.data() + i, std::min<std::size_t> (480, a.l.size() - i));
        }
        return a;
    };
    auto power = [] (const std::vector<float>& x, double from, double to)
    { double e = 0; for (std::size_t i = std::size_t (from * kSr); i < std::size_t (to * kSr); ++i) e += double (x[i]) * x[i]; return e; };
    const Audio x = noise (int (2 * kSr));
    {
        // At Amount 0, everything else set, nothing: the plugin nulls (rule 7).
        P p; p.env.trigger = EnvTrigger::midi; p.env.sens = 1; p.env.width.attackMs = 1;
        const Audio y = play (p, x, { 0, 24000 });
        bool same = true; for (std::size_t i = 0; i < x.l.size(); ++i) same = same && y.l[i] == x.l[i] && y.r[i] == x.r[i];
        check (same && p.isLand(), "every Amount at 0: bit for bit what went in, notes and all");
        P q; q.env.width.amount = 0.5f;
        check (! q.isLand(), "an Amount set is not Land");
    }
    // One note at 0.5 s; each field at Amount 100% (or -100%), attack 1 ms, held, release 2 s.
    auto one = [] (EnvShape& s, float amount) { s.amount = amount; s.attackMs = 1; s.decayMs = 1; s.sustain = 1; s.releaseMs = 2000; };
    {
        P p; p.env.trigger = EnvTrigger::midi; one (p.env.width, 1.0f);
        const Audio y = play (p, x, { 24000 });
        std::vector<float> side (y.l.size());
        for (std::size_t i = 0; i < side.size(); ++i) side[i] = 0.5f * (y.l[i] - y.r[i]);
        const double up = dB (power (side, 0.6, 0.8) / power (side, 0.2, 0.4));
        check (up > 3 && up < 10, "width: the sides " + num (up) + " dB up after the note");
    }
    {
        P p; p.env.trigger = EnvTrigger::midi; one (p.env.position, 1.0f);
        const Audio y = play (p, x, { 24000 });
        const double before = dB (power (y.l, 0.2, 0.4) / power (y.r, 0.2, 0.4)), after = dB (power (y.l, 0.6, 0.8) / power (y.r, 0.6, 0.8));
        check (std::fabs (before) < 0.5 && after < -20, "position: centred, then all the way right (L against R " + num (after) + " dB)");
        P q = p; q.env.position.amount = -1;
        const Audio z = play (q, x, { 24000 });
        check (dB (power (z.l, 0.6, 0.8) / power (z.r, 0.6, 0.8)) > 20, "and left below 0");
    }
    {
        P p; p.env.trigger = EnvTrigger::midi; one (p.env.distance, 1.0f);
        const Audio y = play (p, x, { 24000 });
        const double down = dB ((power (y.l, 0.7, 0.9) + power (y.r, 0.7, 0.9)) / (power (y.l, 0.2, 0.4) + power (y.r, 0.2, 0.4)));
        check (down < -10, "distance: pushed back, " + num (down) + " dB after the note");
    }
    {
        // The texture bed set off, its envelope bringing it in from nothing: what it adds to the sound.
        P p; p.env.trigger = EnvTrigger::midi; one (p.env.texture, 1.0f); p.texture.levelDb = -61.0f;
        const Audio y = play (p, x, { 24000 });
        std::vector<float> bed (y.l.size());
        for (std::size_t i = 0; i < bed.size(); ++i) bed[i] = y.l[i] - x.l[i];
        // Before it, only the rounding of the chain's full path (the Land shortcut is off with an Amount set).
        const double before = dB (power (bed, 0.1, 0.45) / (0.35 * kSr)), after = dB (power (bed, 0.7, 0.9) / (0.2 * kSr));
        check (before < -120 && after > -45 && after < -15, "texture: a bed set off adds nothing (" + num (before) + " dBFS), then comes in with the note (" + num (after) + " dBFS)");
    }
    {
        // Moved by envelopes on a loud sound, nothing goes bad; all four at once.
        P p; p.env.trigger = EnvTrigger::transient; p.env.sens = 1;
        for (EnvShape* s : { &p.env.width, &p.env.position, &p.env.distance, &p.env.texture }) one (*s, -1.0f);
        p.env.width.amount = 1; p.texture.levelDb = -20;
        Audio loud { std::vector<float> (std::size_t (2 * kSr)), {} };
        for (std::size_t i = 0; i < loud.l.size(); ++i) loud.l[i] = kick (int (i)) * 1.5f;
        loud.r = loud.l;
        const Audio y = play (p, loud);
        bool fine = true; double top = 0;
        for (std::size_t i = 0; i < y.l.size(); ++i) { fine = fine && std::isfinite (y.l[i]) && std::isfinite (y.r[i]); top = std::max ({ top, double (std::fabs (y.l[i])), double (std::fabs (y.r[i])) }); }
        check (fine && top < 4.0, "all four at once on a loud kick: nothing bad, peak " + num (top));
        const Audio z = play (p, loud);
        check (z.l == y.l && z.r == y.r, "and the same each time");
    }
    {
        // Moved, the sound has no clicks: width, position and distance on a held tone, notes every
        // 120 ms with 10 ms attacks. (A 1 ms attack is a snap by choice, and sounds as one.)
        Audio tone { std::vector<float> (std::size_t (2 * kSr)), std::vector<float> (std::size_t (2 * kSr)) };
        for (std::size_t i = 0; i < tone.l.size(); ++i) { tone.l[i] = float (0.3 * std::sin (2 * 3.141592653589793 * 220 * double (i) / kSr)); tone.r[i] = float (0.3 * std::sin (2 * 3.141592653589793 * 330 * double (i) / kSr)); }
        P p; p.env.trigger = EnvTrigger::midi;
        for (EnvShape* s : { &p.env.width, &p.env.position, &p.env.distance }) { s->amount = 1; s->attackMs = 10; s->decayMs = 100; s->sustain = 0.5f; s->releaseMs = 100; }
        std::vector<int> notes; for (int n = 0; n < 16; ++n) notes.push_back (n * 5760);
        const Audio y = play (p, tone, notes);
        double jump = 0, own = 0;
        for (std::size_t i = 2; i < y.l.size(); ++i)
        {
            jump = std::max (jump, std::fabs (double (y.l[i]) - 2.0 * y.l[i - 1] + y.l[i - 2]));
            own = std::max (own, std::fabs (double (tone.r[i]) - 2.0 * tone.r[i - 1] + tone.r[i - 2]));
        }
        check (jump < 2.0 * own, "moved hard and often, no click (" + num (jump) + ", the tone's own " + num (own) + ")");
    }

    std::printf ("%s\n", fails ? "ENVELOPES: FAILED" : "ENVELOPES: all passed");
    return fails ? 1 : 0;
}
