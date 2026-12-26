// The four envelopes that move any knob (D-191, D-192): their shape; nothing assigned is the chain as it was, and an
// envelope at rest is the sound to the bit; every knob reaches the sound, stays bounded and does not click; what starts
// and holds them; the same wherever the host cuts its blocks; the auto-pan's clock.
#include "chain.h"
#include <algorithm>
#include <array>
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
constexpr int kRate = 48000;
constexpr double kTau = 6.283185307179586;
using K = px::Params::Knob;
struct Sound { std::vector<float> l, r; };
static bool same (const Sound& a, const Sound& b) { return a.l == b.l && a.r == b.r; }

static Sound run (const px::Params& p, Sound s, int block = 256, const std::function<void (px::Chain&, int)>& each = {})
{
    auto c = std::make_unique<px::Chain>();
    c->prepare (kRate, 512);
    c->setTransport (0, 120, false);
    c->setParams (p);
    c->snapSmoothers();
    for (int i = 0; i < int (s.l.size()); i += block)
    {
        const int n = std::min (block, int (s.l.size()) - i);
        c->setTransport (double (i) * 2.0 / kRate, 120, true);
        if (each) each (*c, i);
        c->process (s.l.data() + i, s.r.data() + i, std::size_t (n));
    }
    return s;
}
// A low steady chord, wider than it is loud, with nothing of its own over 3 kHz; and the same with a knock twice a second.
static Sound tone (double seconds, bool knocks = false, double bed = 1.0)
{
    Sound s;
    for (int i = 0; i < int (seconds * kRate); ++i)
    {
        const double t = double (i) / kRate, a = bed * std::min (1.0, t / 0.2), k = std::fmod (t, 0.5);
        const double hit = knocks && t > 0.4 ? 0.6 * std::sin (kTau * 60 * k) * std::exp (-k * 30) : 0.0;
        s.l.push_back (float (a * (0.12 * std::sin (kTau * 110 * t) + 0.08 * std::sin (kTau * 165 * t)) + hit));
        s.r.push_back (float (a * (0.12 * std::sin (kTau * 110 * t) + 0.08 * std::sin (kTau * 220 * t + 1)) + hit));
    }
    return s;
}
static double apart (const Sound& a, const Sound& b)
{
    double e = 0, t = 0;
    for (std::size_t i = 0; i < a.l.size(); ++i)
    {
        e += std::pow (double (a.l[i]) - b.l[i], 2) + std::pow (double (a.r[i]) - b.r[i], 2);
        t += double (b.l[i]) * b.l[i] + double (b.r[i]) * b.r[i];
    }
    return 10 * std::log10 (e / std::max (t, 1e-30) + 1e-30);
}
// The loudest 5 ms over 3 kHz.
static double click (const Sound& s, std::size_t from)
{
    double most = 1e-14;
    const double k = std::exp (-kTau * 3000 / kRate);
    for (const auto* c : { &s.l, &s.r })
    {
        double z[4] {}, e = 0;
        for (std::size_t i = 0; i < c->size(); ++i)
        {
            double y = (*c)[i];
            for (double& h : z) { h = k * h + (1 - k) * y; y -= h; }
            e += (y * y - e) / 240;
            if (i > from) most = std::max (most, e);
        }
    }
    return 10 * std::log10 (most);
}
static px::Shape once (float up, float stay, float down)
{
    px::Shape s;
    s.points = 4; s.hold = 1; s.held = false;
    s.ms[1] = up; s.ms[2] = stay; s.ms[3] = down;
    s.level[1] = s.level[2] = 1; s.bend[1] = s.bend[2] = s.bend[3] = 0;
    return s;
}
static px::Params with (px::Params p, K k, float amount, const px::Shape& s, int n = 0) { p.assigned[n] = { k, amount, s }; return p; }
static void notes (px::Chain& c, int i) { if (i % 12032 == 0) { c.noteOn(); c.noteOff(); } }

int main()
{
    // The shape by itself.
    {
        px::ShapeRunner r; r.prepare (kRate);
        px::Shape s; s.points = 4; s.hold = 2; s.held = true;
        const float ms[] { 0, 10, 20, 30 }, lv[] { 0, 1, 0.5f, 0 };
        for (int i = 0; i < 4; ++i) { s.ms[i] = ms[i]; s.level[i] = lv[i]; s.bend[i] = i == 3 ? 0.5f : 0; }
        r.set (s); r.start();
        float top = 0; int when = 0;
        for (int i = 1; i <= 6240; ++i) { const float v = r.next(); if (v > top) { top = v; when = i; } }
        check (top == 1.0f && std::abs (when - 480) <= 1, "a 10 ms line gets to its dot in 10 ms");
        check (r.value() == 0.5f && r.line() == 2, "it waits at the hold dot while held");
        r.letGo();
        for (int i = 0; i < 720; ++i) r.next();
        check (std::fabs (r.value() - 0.5f * (1 - px::ShapeRunner::along (0.5f, 0.5f))) < 0.002f, "let go, a bent line falls as it is drawn");
        for (int i = 0; i < 721; ++i) r.next();
        check (r.value() == 0.0f && r.line() == 0, "and is at rest in its time");
        s.held = false; r.set (s); r.start();
        for (int i = 0; i < 240; ++i) r.next();
        const float was = r.value(); r.start();
        check (std::fabs (r.next() - was) < 0.01f, "a new hit carries on from where it is");
        for (int i = 0; i < 48 * 61; ++i) r.next();
        check (r.line() == 0, "played once, it waits nowhere");
        bool fine = true;
        for (float b = -1; b <= 1; b += 0.125f) { float last = 0; for (int i = 0; i <= 100; ++i) { const float v = px::ShapeRunner::along (float (i) / 100, b); fine = fine && v >= last - 1e-6f && v <= 1.00001f; last = v; } fine = fine && std::fabs (last - 1) < 1e-5f; }
        check (fine, "every bend goes from 0 to 1 and never back");
        px::Shape bad = s; bad.points = 99; bad.hold = -4; bad.ms[1] = std::numeric_limits<float>::quiet_NaN(); bad.level[2] = std::numeric_limits<float>::infinity(); bad.bend[1] = -9;
        r.set (bad); r.start(); fine = true;
        for (int i = 0; i < kRate; ++i) { const float v = r.next(); fine = fine && px::isFinite (v) && v >= 0 && v <= 1; }
        check (fine, "bad numbers leave it as it was, and it stays between 0 and 1");
    }

    // The table: each name finds its knob, and moving goes there and back.
    {
        bool names = true, there = true;
        for (int k = 0; k < px::Params::kKnobCount; ++k)
        {
            const auto& t = px::Params::travel (K (k));
            names = names && px::Params::knobOf (t.id) == K (k);
            const float up = px::Params::moved (t, t.lo, 0.5f), full = px::Params::moved (t, t.lo, 1.0f), back = px::Params::moved (t, full, -1.0f);
            there = there && std::fabs (up - t.centre) < 1e-3f * (t.hi - t.lo) && std::fabs (full - t.hi) < 1e-4f * (t.hi - t.lo) && std::fabs (back - t.lo) < 1e-4f * (t.hi - t.lo);
        }
        check (names && px::Params::knobOf ("nothing") == K::none && px::Params::knobOf ("widt") == K::none, "every knob is found by its name, and no other is");
        check (there, "half its travel is the middle of its dial, and the whole is its end");
        px::Params p; p.width = 0.6f; p.front.has = true; p.front.width = 0.5f; p.front.widths[1] = 1.2f; p.widthLow = p.widthHigh = 0.5f;
        const float full[4] { 1, 0, 0, 0 };
        const auto w = with (p, K::width, 0.25f, {}).withEnvelopes (full), m = with (p, K::widthMid, 0.25f, {}).withEnvelopes (full);
        check (std::fabs (w.width - 1.2f) < 1e-5f && std::fabs (w.widthLow - 1.0f) < 1e-5f && std::fabs (m.width - 0.85f) < 1e-5f && m.widthLow == 0.5f, "the front panel's Width and a band under it are moved as their own dials would");
        px::Params s; s.sendLow = 0.1f; s.send = 0.3f; s.sendHigh = 0.5f;
        const auto q = with (s, K::send, 0.2f, {}).withEnvelopes (full);
        check (std::fabs (q.sendLow - 0.3f) < 1e-6f && std::fabs (q.sendHigh - 0.7f) < 1e-6f, "one over three bands keeps them as far apart");
        auto two = with (with (px::Params(), K::pan, 0.2f, {}), K::pan, 0.1f, {}, 1);
        const float both[4] { 1, 1, 0, 0 };
        check (std::fabs (two.withEnvelopes (both).pan - 0.6f) < 1e-6f, "two on one knob add up");
    }

    // Nothing assigned, or nothing moving yet: as it was, to the bit.
    const Sound in = tone (2.0), hits = tone (2.0, true);
    {
        px::Params p;
        check (same (run (with (p, K::none, 1, once (5, 30, 60)), hits), hits) && same (run (with (p, K::axis, 0, once (5, 30, 60)), hits), hits), "on no knob, or by no amount, it is the sound itself");
        p.env.trigger = px::EnvTrigger::off;
        check (same (run (with (p, K::axis, 1, once (5, 30, 60)), hits), hits), "on the Axis with nothing to start it, the same, to the bit");
        px::Params a; a.axis = 0.5f; a.effectsFree = true; a.env.trigger = px::EnvTrigger::off;
        // The LFO and the rooms are worked out in smaller steps with one assigned, and nothing else differs.
        check (apart (run (with (a, K::belowDrive, 1, once (5, 30, 60)), hits), run (a, hits)) < -90, "and in the air it changes nothing until it starts");
        // After it has played it is the sound itself again.
        px::Params b; b.env.trigger = px::EnvTrigger::midi;
        // The very sound that went in: made again, a compiler may round it otherwise.
        const Sound x = tone (3.0);
        const Sound back = run (with (b, K::bright, 1, once (5, 30, 60)), x, 256, [] (px::Chain& c, int i) { if (i == 256 * 100) { c.noteOn(); c.noteOff(); } });
        std::size_t first = 0, last = 0;
        float most = 0;
        for (std::size_t i = 0; i < x.l.size(); ++i)
            if (back.l[i] != x.l[i] || back.r[i] != x.r[i])
            {
                if (first == 0) first = i;
                last = i;
                if (i > std::size_t (2 * kRate)) most = std::max (most, std::max (std::fabs (back.l[i] - x.l[i]), std::fabs (back.r[i] - x.r[i])));
            }
        check (first >= 256 * 100 && last > first && last <= std::size_t (2 * kRate), "once played, Land is the sound itself again, to the bit (other from "
               + std::to_string (double (first) / kRate) + " to " + std::to_string (double (last) / kRate) + " s, after 2 s by " + std::to_string (most * 1e6f) + " millionths)");
    }

    // What starts and holds them.
    {
        px::Params p; p.env.sens = 0.5f;
        px::Shape held; held.points = 4; held.hold = 2; held.held = true; held.ms[1] = 5; held.ms[2] = 20; held.ms[3] = 50; held.level[1] = 1; held.level[2] = 0.6f; held.level[3] = 0;
        int starts = 0, found = 0; bool was = false;
        run (with (p, K::pan, 0.5f, once (5, 30, 60)), tone (2.0, true, 0.25), 32, [&] (px::Chain& c, int) { found = c.envelopes().hits(); const bool on = c.shape (0).line() == 1; starts += on && ! was; was = on; });
        check (starts == 3 && found == 3, "each knock starts it, once (" + std::to_string (starts) + " in 2 s)");
        p.env.trigger = px::EnvTrigger::midi;
        float mid = -1, end = -1;
        run (with (p, K::pan, 0.5f, held), in, 256, [&] (px::Chain& c, int i) { if (i == 256 * 20) c.noteOn(); if (i == 256 * 200) { mid = c.shape (0).value(); c.noteOff(); } if (i == 256 * 260) end = c.shape (0).value(); });
        check (std::fabs (mid - 0.6f) < 1e-5f && end == 0.0f, "a note held holds it at its dot, and let go it falls");
    }

    // The same wherever the host cuts its blocks, and the auto-pan is not put back by it.
    {
        px::Params p; p.effectsFree = true;
        p = with (with (p, K::pan, 0.8f, once (40, 30, 200)), K::below, 0.7f, once (100, 100, 200), 1);
        const Sound a = run (p, hits, 512);
        double worst = -300;
        for (int block : { 32, 64, 77, 441 }) worst = std::max (worst, apart (run (p, hits, block), a));
        check (worst < -80, "blocks of 32 to 512 give the same sound (" + std::to_string (worst) + " dB apart at most)");
        px::Params q; q.depth = q.depthLow = q.depthHigh = 1; q.lfoQuarters = 1; q.env.trigger = px::EnvTrigger::off;
        check (apart (run (with (q, K::belowDrive, 1, once (5, 5, 5)), in, 512), run (q, in, 512)) < -90, "with one assigned the auto-pan keeps its time");
        // As a MIDI note does to a block.
        auto c = std::make_unique<px::Chain>(), d = std::make_unique<px::Chain>();
        Sound cut = in, whole = in;
        for (auto* e : { c.get(), d.get() }) { e->prepare (kRate, 512); e->setTransport (0, 120, true); e->setParams (q); e->snapSmoothers(); }
        for (std::size_t i = 0; i + 512 <= in.l.size(); i += 512)
        {
            for (auto* e : { c.get(), d.get() }) e->setTransport (double (i) * 2 / kRate, 120, true);
            c->process (cut.l.data() + i, cut.r.data() + i, 300); c->process (cut.l.data() + i + 300, cut.r.data() + i + 300, 212);
            d->process (whole.l.data() + i, whole.r.data() + i, 512);
        }
        check (apart (cut, whole) < -90, "nor by a block cut in two (" + std::to_string (apart (cut, whole)) + " dB)");
    }

    // Every knob, its whole travel in 5 ms and back in 60, four times a second: heard, bounded, and no click over what
    // the louder of its two ends has standing still.
    auto place = [] (px::Params& p, K k)
    {
        const std::string id = px::Params::travel (k).id;
        auto starts = [&id] (const char* s) { return id.rfind (s, 0) == 0; };
        if (k == K::decay || k == K::damp || k == K::roomWidth || k == K::roomPan || k == K::duck) p.sendLow = p.send = p.sendHigh = 0.5f;
        if (starts ("delay.")) p.echo = { 0.5f, 0.5f, 0.5f };
        if (starts ("shimmer.")) p.halo = { 0.5f, 0.5f, 0.5f };
        if (starts ("texture.")) p.texture.levelDb = -24;
        if (starts ("grain.")) p.grain.mix = 0.6f;
        if (starts ("below.")) p.below.amount = 0.7f;
        if (k == K::mix) p.sendLow = p.send = p.sendHigh = 0.5f;
        if (k == K::grainRoom || k == K::grainDelay || k == K::grainShimmer) p.grain.density = 20;
    };
    int silent = 0, clicks = 0, wild = 0;
    for (int n = 0; n < px::Params::kKnobCount; ++n)
        for (float way : { 1.0f, -1.0f })
        {
            const K k = K (n);
            px::Params p; p.effectsFree = true; p.env.trigger = px::EnvTrigger::midi;
            place (p, k);
            const float full[4] { 1, 0, 0, 0 };
            px::Params end = with (p, k, way, once (5, 30, 60)).withEnvelopes (full);
            for (auto& a : end.assigned) a = {};
            const Sound rest = run (p, in), far = run (end, in);
            if (same (rest, far)) continue;             // already at that end
            const Sound out = run (with (p, k, way, once (5, 30, 60)), in, 256, notes);
            const double c = click (out, kRate / 2), still = std::max (click (rest, kRate / 2), click (far, kRate / 2));
            float most = 0; bool fine = true;
            for (const auto* s : { &out.l, &out.r }) for (float v : *s) { fine = fine && px::isFinite (v); most = std::max (most, std::fabs (v)); }
            const std::string name = std::string (px::Params::travel (k).id) + (way > 0 ? " up" : " down");
            if (! fine || most > 1.0f) { ++wild; std::printf ("      %s: %g\n", name.c_str(), double (most)); }
            if (c > -60 && c > still + 6) { ++clicks; std::printf ("      %s clicks: %.1f dBFS over 3 kHz, %.1f standing still\n", name.c_str(), c, still); }
            if (same (out, rest)) { ++silent; std::printf ("      %s is not heard\n", name.c_str()); }
        }
    check (silent == 0, "every knob is moved");
    check (wild == 0, "and stays finite and under full scale");
    check (clicks == 0, "and none clicks");

    // Everything at once, on loud knocks, with bad numbers among the settings.
    {
        px::Params p; p.effectsFree = true;
        p = with (with (with (with (p, K::axis, 1, once (3, 30, 90)), K::delayFeedback, 1, once (50, 100, 300), 1), K::grains, 1, once (20, 100, 100), 2), K::shimmer, 1, once (5, 200, 100), 3);
        p.echo = { 1, 1, 1 };
        Sound loud = tone (3.0, true); for (auto* s : { &loud.l, &loud.r }) for (float& v : *s) v *= 1.5f;
        const Sound out = run (p, loud, 256, [&] (px::Chain& c, int i) { auto q = p; if (i % 5120 == 0) { q.assigned[0].amount = std::numeric_limits<float>::quiet_NaN(); q.assigned[1].knob = K (900); } c.setParams (q); });
        float most = 0; bool fine = true;
        for (const auto* s : { &out.l, &out.r }) for (float v : *s) { fine = fine && px::isFinite (v); most = std::max (most, std::fabs (v)); }
        check (fine && most <= 1.0f, "four at once on loud knocks, some settings bad: finite, and under full scale (" + std::to_string (most) + ")");
    }
    std::printf (fails ? "\n%d failed\n" : "\nall good\n", fails);
    return fails ? 1 : 0;
}
