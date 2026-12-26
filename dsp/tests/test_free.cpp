// The delay and the shimmer on their own (D-182): heard with nothing sent; what the Axis and
// Shimmer/Texture add as it was, to the bit; a project from before as it was; nothing at Land.
#include "chain.h"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <functional>
#include <memory>
#include <string>
#include <vector>

static int fails = 0;
static void check (bool ok, const std::string& what)
{
    std::printf ("%s  %s\n", ok ? "pass" : "FAIL", what.c_str());
    if (! ok) ++fails;
}

struct Sound { std::vector<float> l, r; };
static constexpr int kRate = 48000;

// Bursts of noise, unlike on the two sides, with gaps the echoes are heard in.
static Sound bursts (double seconds, float level = 0.2f, double on = 1e9)
{
    Sound s;
    std::uint32_t k = 7;
    auto next = [&k] { k = k * 1664525u + 1013904223u; return float (k >> 8) / 8388608.0f - 1.0f; };
    for (int i = 0; i < int (seconds * kRate); ++i)
    {
        const bool hit = i % 24000 < 2400 && i < on * kRate;
        const float m = next(), d = next();
        s.l.push_back (hit ? level * (m + 0.5f * d) : 0.0f);
        s.r.push_back (hit ? level * (m - 0.5f * d) : 0.0f);
    }
    return s;
}

static Sound run (const px::Params& p, Sound s, const std::function<void (px::Chain&, int)>& each = {})
{
    auto c = std::make_unique<px::Chain>();
    c->prepare (kRate, 256);
    c->setParams (p);
    c->snapSmoothers();
    for (int i = 0; i + 256 <= int (s.l.size()); i += 256)
    {
        if (each) each (*c, i);
        c->process (s.l.data() + i, s.r.data() + i, 256);
    }
    return s;
}
static bool same (const Sound& a, const Sound& b) { return a.l == b.l && a.r == b.r; }
static double apart (const Sound& a, const Sound& b)
{
    double e = 0, t = 0;
    for (std::size_t i = 0; i < a.l.size(); ++i)
    {
        e += std::pow (a.l[i] - b.l[i], 2) + std::pow (a.r[i] - b.r[i], 2);
        t += double (b.l[i]) * b.l[i] + double (b.r[i]) * b.r[i];
    }
    return 10 * std::log10 (e / std::max (t, 1e-30) + 1e-30);
}

int main()
{
    const Sound in = bursts (3.0);
    px::Params plain;
    plain.effectsFree = true;
    check (same (run (plain, in), in), "with every amount at 0 it is still the sound itself, to the bit");

    px::Params echo;
    echo.echo = { 0.8f, 0.8f, 0.8f };
    echo.delay.seconds = 0.2f;
    check (same (run (echo, in), in), "as a project from before has it: nothing sent, nothing heard");
    check (! echo.echoHeard() && echo.isLand(), "and the window is told so");
    echo.effectsFree = true;
    const Sound free = run (echo, in);
    check (echo.echoHeard() && apart (free, in) > -12.0, "on its own, the delay is heard with nothing sent (" + std::to_string (apart (free, in)) + " dB)");

    // The same as everything sent to it alone.
    for (bool split : { false, true })
    {
        px::Params a = echo, b = echo;
        if (split) { for (auto* p : { &a, &b }) { p->perBand = true; p->widthLow = 0.5f; p->widthHigh = 1.5f; } }
        b.effectsFree = false;
        b.reverb = { 0, 0, 0 };
        b.send = b.sendLow = b.sendHigh = 1.0f;
        const double d = apart (run (a, in), run (b, in));
        check (d < -100.0, std::string ("it hears what a Send at 100% would give it") + (split ? ", the bands apart" : "") + " (" + std::to_string (d) + " dB)");
    }
    {
        px::Params a = echo;
        a.reverb = { 0, 0, 0 };
        const Sound none = run (a, in);
        a.send = a.sendLow = a.sendHigh = 0.5f;
        check (apart (run (a, in), none) < -100.0, "and a Send does not change it");
    }
    {
        px::Params a;
        a.effectsFree = true;
        a.halo = { 0.0f, 0.5f, 0.0f };
        check (a.haloHeard() && ! a.echoHeard() && apart (run (a, in), in) > -30.0, "the shimmer the same");
    }

    // The Axis, and what it adds, as before to the bit; with the dials at 0 nothing of it has changed.
    bool axis = true;
    for (float at : { -1.0f, -0.5f, 0.2f, 0.4f, 0.67f, 0.9f, 1.0f })
        for (float send : { 0.0f, 0.4f })
        {
            px::Params a;
            a.axis = at; a.send = a.sendLow = a.sendHigh = send;
            // Shimmer/Texture, as the plugin puts it in: what it adds is sent.
            if (send > 0.0f) { a.halo = { 0.3f, 0.3f, 0.3f }; a.haloSent = a.halo; }
            px::Params b = a;
            b.effectsFree = true;
            axis = axis && same (run (a, in), run (b, in));
        }
    check (axis, "the whole Axis and Shimmer/Texture are as they were, to the bit");

    // A dial taken over from the Axis: from where it was shown, nothing jumps.
    for (float at : { 0.67f, 1.0f })
    {
        px::Params a;
        a.axis = at; a.effectsFree = true;
        px::Params b = a;
        b.echo = a.onAxis().echo;
        b.setOwned (px::Params::Own::echoL, true); b.setOwned (px::Params::Own::echoC, true); b.setOwned (px::Params::Own::echoR, true);
        check (px::Params::any (b.echo) && same (run (a, in), run (b, in)), "taken over at " + std::to_string (at) + ", the delay is as it was");
        b.echo = { 1.0f, 1.0f, 1.0f };
        check (! same (run (a, in), run (b, in)), "and turned up, there is more of it");
    }

    // Turned up and off again while it plays: no step, and then exactly nothing.
    {
        px::Params off = echo;
        off.echo = {};
        const Sound x = bursts (20.0, 0.2f, 1.0);
        const Sound y = run (off, x, [&] (px::Chain& c, int i) { c.setParams (i > kRate / 4 && i < kRate ? echo : off); });
        bool still = true;
        for (std::size_t i = y.l.size() - kRate / 2; i + 256 < y.l.size(); ++i) still = still && y.l[i] == 0.0f && y.r[i] == 0.0f;
        check (apart (y, x) > -40.0 && still, "turned off, it dies away, and then there is nothing at all");
    }
    {
        // A low steady note, so a step would stand out.
        Sound x;
        for (int i = 0; i < kRate * 2; ++i) { const float v = 0.3f * float (std::sin (6.283185307 * 60.0 * i / kRate)); x.l.push_back (v); x.r.push_back (v); }
        const Sound y = run (plain, x, [&] (px::Chain& c, int i) { c.setParams ((i / 12000) % 2 ? echo : plain); });
        float most = 0.0f, was = 0.0f;
        for (std::size_t i = 1; i < x.l.size(); ++i) { most = std::max (most, std::fabs (y.l[i] - y.l[i - 1])); was = std::max (was, std::fabs (x.l[i] - x.l[i - 1])); }
        check (most < 3.0f * was, "switched on and off twice a second, it does not click (" + std::to_string (most / was) + " times the note's own steepest)");
    }
    {
        px::Params p = echo;
        p.halo = { 1, 1, 1 }; p.echo = { 1, 1, 1 }; p.delay.feedback = 0.95f; p.shimmer.amount = 1.0f; p.shimmer.feedback = 0.9f;
        p.send = p.sendLow = p.sendHigh = 1.0f;
        const Sound y = run (p, bursts (10.0, 0.9f));
        float most = 0.0f; bool fine = true;
        for (float v : y.l) { most = std::max (most, std::fabs (v)); fine = fine && px::isFinite (v); }
        check (fine && most <= 1.0f, "everything up on a loud sound: finite, and under full scale (" + std::to_string (most) + ")");
    }
    // The grains' own sends (D-190).
    {
        px::Params g; g.effectsFree = true; g.grain.mix = 1.0f; g.grain.density = 20.0f; g.delay.seconds = 0.2f;
        px::Params none = g; none.grain.mix = 0.0f; none.grain.echo = none.grain.halo = 1.0f;
        check (none.isLand() && ! none.echoHeard() && same (run (none, in), in), "with no grains, their sends up: the sound to the bit");
        // The same grains sent through the row, with the sound's own echoes taken off: only the cloud echoes.
        const Sound cloud = run (g, in);
        auto less = [] (Sound a, const Sound& b) { for (std::size_t i = 0; i < a.l.size(); ++i) { a.l[i] -= b.l[i]; a.r[i] -= b.r[i]; } return a; };
        auto rms = [] (const Sound& a) { double e = 0; for (std::size_t i = 0; i < a.l.size(); ++i) e += double (a.l[i]) * a.l[i] + double (a.r[i]) * a.r[i]; return 10 * std::log10 (e / double (a.l.size()) + 1e-30); };
        const Sound grains = less (cloud, in);
        for (bool shimmer : { false, true })
        {
            px::Params s = g; (shimmer ? s.grain.halo : s.grain.echo) = 1.0f;
            const std::string name = shimmer ? "shimmer" : "delay";
            const Sound wet = less (run (s, in), cloud);
            check ((shimmer ? s.haloOfGrains() && ! s.echoHeard() : s.echoOfGrains() && ! s.haloHeard()) && rms (wet) > rms (grains) - 15.0,
                   "the grains alone in the " + name + ": " + std::to_string (rms (wet) - rms (grains)) + " dB beside the cloud");
            // The cloud played as the sound into the row is the same echoes, near enough. Both start on the
            // first sample, by a millionth of the row: a shimmer begun later is never the same one.
            const px::Amounts hair { 1e-6f, 1e-6f, 1e-6f };
            px::Params sTogether = s, gTogether = g; (shimmer ? sTogether.halo : sTogether.echo) = hair; (shimmer ? gTogether.halo : gTogether.echo) = hair;
            const Sound wetTogether = less (run (sTogether, in), run (gTogether, in));
            px::Params row; row.effectsFree = true; row.delay.seconds = 0.2f; (shimmer ? row.halo : row.echo) = { 1.0f, 1.0f, 1.0f };
            const Sound asSound = less (run (row, grains), grains);
            // The shimmer's shifter picks its splices by the sound: its input moved by a millionth comes out
            // 16 dB apart, so it is held to its level.
            if (! shimmer) check (apart (wetTogether, asSound) < -60.0, "the same as the cloud put through it alone (" + std::to_string (apart (wetTogether, asSound)) + " dB apart)");
            else check (std::fabs (rms (wetTogether) - rms (asSound)) < 0.5, "as loud as the cloud put through it alone (" + std::to_string (rms (wetTogether) - rms (asSound)) + " dB)");
            // Grains held on silence while the sound plays: whatever came out would be the sound's own.
            px::Params held = s; held.grain.freeze = true;
            px::Params heldDry = held; heldDry.grain.echo = heldDry.grain.halo = 0.0f;
            check (same (run (held, in), run (heldDry, in)) && held.grain.mix > 0.0f, "and none of the sound gets into the " + name + ", to the bit");
            // Grains turned off: it rings out, and then there is nothing at all.
            const Sound x = bursts (30.0, 0.2f, 1.0);
            px::Params off = s; off.grain.mix = 0.0f;
            const Sound y = run (s, x, [&] (px::Chain& c, int i) { c.setParams (i < kRate ? s : off); });
            bool still = true;
            for (std::size_t i = y.l.size() - kRate / 2; i + 256 < y.l.size(); ++i) still = still && y.l[i] == 0.0f && y.r[i] == 0.0f;
            check (still, "with the grains turned off the " + name + " dies away to nothing");
        }
        // Everything up, on a loud sound.
        px::Params p = g; p.grain.echo = p.grain.halo = p.grain.room = 1.0f; p.grain.density = 40.0f; p.delay.feedback = 0.95f; p.shimmer.amount = 1.0f; p.shimmer.feedback = 0.9f;
        const Sound y = run (p, bursts (10.0, 0.9f));
        float most = 0.0f; bool fine = true;
        for (float v : y.l) { most = std::max (most, std::fabs (v)); fine = fine && px::isFinite (v); }
        check (fine && most <= 1.0f, "all three up on a loud sound: finite, and under full scale (" + std::to_string (most) + ")");
    }
    std::printf (fails ? "\n%d failed\n" : "\nall good\n", fails);
    return fails ? 1 : 0;
}
