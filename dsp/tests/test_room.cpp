// Distance and the space engine in the chain: against a plain arrangement of the
// same parts, and what the plugin promises - the null, the whole tail, no clicks,
// nothing bad out (D-53). The parts have their own tests.
#include "chain.h"
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <initializer_list>
#include <string>
#include <vector>

static int fails = 0;
static void check (bool ok, const std::string& what)
{
    std::printf ("%s  %s\n", ok ? "pass" : "FAIL", what.c_str());
    if (! ok) ++fails;
}

constexpr double kTwoPi = 6.283185307179586;
static std::string num (double v) { return std::to_string (v); }
static void fill (float& f, std::uint32_t bits) { std::memcpy (&f, &bits, sizeof f); }

struct Audio { std::vector<float> l, r; };

static Audio silence (double rate, double seconds)
{
    Audio a;
    a.l.assign (std::size_t (rate * seconds), 0.0f);
    a.r = a.l;
    return a;
}

static Audio noise (double rate, double seconds, float level = 0.2f)
{
    Audio a = silence (rate, seconds);
    std::uint32_t s = 5;
    auto next = [&s] { s = s * 1664525u + 1013904223u; return float (s >> 8) / 8388608.0f - 1.0f; };
    for (std::size_t i = 0; i < a.l.size(); ++i) { a.l[i] = level * next(); a.r[i] = level * next(); }
    return a;
}

static Audio tone (double rate, double seconds, double hz, double level)
{
    Audio a = silence (rate, seconds);
    for (std::size_t i = 0; i < a.l.size(); ++i) a.l[i] = a.r[i] = float (level * std::sin (kTwoPi * hz * double (i) / rate));
    return a;
}

static px::Params base()
{
    px::Params p;
    p.ceiling = 8.0f;
    p.perBand = true;
    return p;
}

static void start (px::Chain& c, double rate, const px::Params& p)
{
    c.prepare (rate, 64);
    c.setParams (p);
    c.snapSmoothers();
}

// One copy of the code for every call, so that two can be compared to the bit.
PX_ONE_COPY static void run (px::Chain& c, float* l, float* r, std::size_t n) { c.process (l, r, n); }

// before() is called ahead of each block, with its first sample.
template <typename F>
static Audio play (px::Chain& c, Audio a, F before, std::size_t block = 64)
{
    for (std::size_t i = 0; i < a.l.size(); i += block)
    {
        before (i);
        run (c, a.l.data() + i, a.r.data() + i, std::min (block, a.l.size() - i));
    }
    return a;
}

static Audio play (px::Chain& c, const Audio& a, std::size_t block = 64) { return play (c, a, [] (std::size_t) {}, block); }

static Audio render (double rate, const px::Params& p, const Audio& in, std::size_t block = 64)
{
    px::Chain c;
    start (c, rate, p);
    return play (c, in, block);
}

static double worst (const Audio& a, const Audio& b, std::size_t from = 0)
{
    double w = a.l.size() == b.l.size() ? 0.0 : 1e9;
    for (std::size_t i = from; i < std::min (a.l.size(), b.l.size()); ++i)
        w = std::max ({ w, std::fabs (double (a.l[i]) - b.l[i]), std::fabs (double (a.r[i]) - b.r[i]) });
    return w;
}

static double peak (const Audio& a, std::size_t from = 0, std::size_t to = ~std::size_t (0))
{
    double w = 0.0;
    for (std::size_t i = from; i < std::min (to, a.l.size()); ++i) w = std::max ({ w, std::fabs (double (a.l[i])), std::fabs (double (a.r[i])) });
    return w;
}

// The same parts put together the plain way: always split if it has to be, always
// a room, nothing that starts, stops or fades. For settings that do not move.
static Audio plain (double rate, const px::Params& p, const Audio& in)
{
    px::BandSplitter sl, sr;
    for (auto* s : { &sl, &sr }) { s->prepare (rate); s->setFrequencies (p.lowMidHz, p.midHighHz); s->snap(); }
    px::Distance d[3];
    const float dist[3] { p.perBand ? p.distLow : p.dist, p.dist, p.perBand ? p.distHigh : p.dist };
    const float send[3] { p.perBand ? p.sendLow : p.send, p.send, p.perBand ? p.sendHigh : p.send };
    const float pan[3]  { p.perBand ? p.panLow : p.pan, p.pan, p.perBand ? p.panHigh : p.pan };
    const float width[3] { p.perBand ? p.widthLow : p.width, p.width, p.perBand ? p.widthHigh : p.width };
    for (int b = 0; b < 3; ++b)
    {
        d[b].prepare (rate);
        d[b].setDistance (dist[b]);
        d[b].setAir (p.air);
        d[b].setHorizon (p.horizon);
        d[b].snap();
    }
    px::Space space;
    space.setDrift (4.0f);
    space.prepare (rate);
    // The rooms as the horizon has them, worked out apart.
    px::SpaceParams rooms = p.space;
    const double k = std::exp (0.2 * std::log (double (p.horizon) / 71.0));
    for (px::Room* r : { &rooms.a, &rooms.b }) { r->size = float (r->size + 0.25 * std::log (k) / std::log (2.0)); r->decay = float (r->decay * k); }
    space.setParams (rooms);
    space.snap();
    px::Guard guard;
    guard.prepare (rate);
    guard.setBassMono (p.bassMonoHz);
    guard.snapBassMono();               // as the chain's snapSmoothers does (D-133)
    guard.setGuardMode (p.guard);
    guard.setCeiling (p.ceiling);

    const bool split = p.bandsDiffer() || p.solo != px::Solo::Off;
    Audio out = in;
    double ll = 0, rr = 0, lr = 0, alike = 1;       // how alike the two sides are (D-61)
    for (std::size_t i = 0; i < in.l.size(); ++i)
    {
        float bl[3] { 0.0f, in.l[i], 0.0f }, br[3] { 0.0f, in.r[i], 0.0f };
        if (split)
        {
            const auto x = sl.process (in.l[i]), y = sr.process (in.r[i]);
            bl[0] = x.low; bl[1] = x.mid; bl[2] = x.high;
            br[0] = y.low; br[1] = y.mid; br[2] = y.high;
        }
        float l = 0.0f, r = 0.0f, dryL = 0.0f, dryR = 0.0f;
        px::StereoFrame sent;
        for (int b = 0; b < 3; ++b)
        {
            if (p.solo != px::Solo::Off && int (p.solo) != b + 1) { bl[b] = br[b] = 0.0f; }
            dryL += bl[b];
            dryR += br[b];
            const float m = 0.5f * (bl[b] + br[b]) * p.trimIn, s = 0.5f * (bl[b] - br[b]) * p.trimIn * width[b];
            px::MS ms { m, s };
            ms = px::panned (ms, pan[b]);
            float x = ms.mid + ms.side, y = ms.mid - ms.side;
            px::StereoFrame own;
            d[b].process (x, y, own);
            l += x;
            r += y;
            // The send by itself is what the direct sound is, without its drop.
            const float undo = std::pow (10.0f, 6.0f * std::log2 (std::pow (p.horizon, dist[b])) / 20.0f);
            sent.left  += own.left  + x * undo * send[b];
            sent.right += own.right + y * undo * send[b];
        }
        const double sl2 = sent.left, sr2 = sent.right;
        ll += (sl2 * sl2 - ll) / (0.050 * rate);
        rr += (sr2 * sr2 - rr) / (0.050 * rate);
        lr += (sl2 * sr2 - lr) / (0.050 * rate);
        const double now = ll + rr > 1e-12 ? std::max (0.0, std::min (1.0, 2 * lr / (ll + rr))) : 1.0;
        alike += (now - alike) / (0.020 * rate);
        const double middle = alike * 0.5 * (sl2 + sr2);
        const auto wet = space.feed (float (middle + (1 - alike) * sl2), float (middle + (1 - alike) * sr2));
        l += wet.left;
        r += wet.right;
        guard.process (l, r);
        l = dryL + (l * p.trimOut - dryL) * p.mix;
        r = dryR + (r * p.trimOut - dryR) * p.mix;
        guard.limit (l, r);
        out.l[i] = l;
        out.r[i] = r;
    }
    return out;
}

struct Case { const char* name; px::Params p; };

static std::vector<Case> cases()
{
    std::vector<Case> c;
    auto add = [&c] (const char* name, auto change) { px::Params p = base(); change (p); c.push_back ({ name, p }); };
    using P = px::Params;
    auto all = [] (P& p, float d, float s) { p.dist = p.distLow = p.distHigh = d; p.send = p.sendLow = p.sendHigh = s; };
    add ("distance 50",       [&] (P& p) { all (p, 0.5f, 0.0f); });
    add ("distance 100",      [&] (P& p) { all (p, 1.0f, 0.0f); });
    add ("send 70",           [&] (P& p) { all (p, 0.0f, 0.7f); });
    add ("both, open air",    [&] (P& p) { all (p, 0.4f, 0.6f); p.air = 0.0f; });
    add ("one control",       [&] (P& p) { p.perBand = false; p.dist = 0.6f; p.send = 0.3f; p.distLow = 1.0f; p.sendHigh = 1.0f; });
    add ("one, solo low",     [&] (P& p) { p.perBand = false; p.dist = 0.6f; p.send = 0.3f; p.distLow = 1.0f; p.sendLow = 0.9f; p.solo = px::Solo::Low; });
    add ("one, solo high",    [&] (P& p) { p.perBand = false; p.dist = 0.6f; p.send = 0.3f; p.distHigh = 1.0f; p.sendHigh = 0.9f; p.solo = px::Solo::High; });
    add ("low away",          [&] (P& p) { p.distLow = 0.8f; });
    add ("mid away",          [&] (P& p) { p.dist = 0.8f; });
    add ("high away",         [&] (P& p) { p.distHigh = 0.8f; p.air = 3.0f; });
    add ("horizon near",      [&] (P& p) { all (p, 0.7f, 0.1f); p.horizon = 5.0f; });
    add ("horizon far",       [&] (P& p) { all (p, 0.7f, 0.1f); p.horizon = 1000.0f; p.space.link = 0.0f; p.space.b = { 0.9f, 3.0f, 14000.0f, 90.0f }; });
    add ("horizon, bands",    [&] (P& p) { p.dist = 0.6f; p.horizon = 400.0f; });
    add ("low sent",          [&] (P& p) { p.sendLow = 0.9f; });
    add ("mid sent",          [&] (P& p) { p.send = 0.9f; });
    add ("high sent",         [&] (P& p) { p.sendHigh = 0.9f; });
    add ("everything apart",  [&] (P& p) { p.dist = 0.3f; p.distLow = 0.1f; p.distHigh = 0.9f; p.send = 0.5f; p.sendLow = 0.2f; p.sendHigh = 0.8f; p.air = 2.0f; });
    add ("width and pan",     [&] (P& p) { all (p, 0.5f, 0.2f); p.width = p.widthLow = p.widthHigh = 1.6f; p.pan = p.panLow = p.panHigh = 0.7f; });
    add ("bands apart",       [&] (P& p) { all (p, 0.5f, 0.2f); p.width = 0.2f; p.widthHigh = 1.8f; p.panLow = -0.6f; p.panHigh = 0.9f; p.lowMidHz = 300.0f; p.midHighHz = 2000.0f; });
    add ("trims and mix",     [&] (P& p) { all (p, 0.5f, 0.2f); p.trimIn = 0.5f; p.trimOut = 1.7f; p.mix = 0.6f; });
    add ("mix, bands apart",  [&] (P& p) { p.dist = 0.7f; p.trimIn = 1.4f; p.mix = 0.35f; });
    add ("guarded",           [&] (P& p) { all (p, 0.5f, 0.5f); p.bassMonoHz = 200.0f; p.guard = px::GuardMode::Hard; p.width = p.widthLow = p.widthHigh = 2.0f; });
    add ("ceiling",           [&] (P& p) { all (p, 0.2f, 1.0f); p.ceiling = 0.1f; });
    add ("solo low",          [&] (P& p) { all (p, 0.5f, 0.5f); p.solo = px::Solo::Low; });
    add ("solo high",         [&] (P& p) { p.dist = 0.5f; p.sendHigh = 0.5f; p.solo = px::Solo::High; });
    add ("solo, others sent", [&] (P& p) { p.sendLow = 1.0f; p.send = 1.0f; p.solo = px::Solo::High; });
    add ("room",              [&] (P& p) { all (p, 0.5f, 0.0f); p.space.a = { 0.1f, 0.7f, 2500.0f, 5.0f }; p.space.b = { 0.9f, 3.0f, 14000.0f, 90.0f }; p.space.link = 0.0f; });
    add ("room half linked",  [&] (P& p) { all (p, 0.5f, 0.0f); p.space.a = { 0.1f, 0.7f, 2500.0f, 5.0f }; p.space.b = { 0.9f, 3.0f, 14000.0f, 90.0f }; p.space.link = 0.5f; });
    add ("room, the rest",    [&] (P& p) { p.dist = 0.5f; p.space.morph = 0.4f; p.space.pan = -0.5f; p.space.width = 1.4f; p.space.level = 0.6f; });
    add ("room muted",        [&] (P& p) { all (p, 0.5f, 0.5f); p.space.level = 0.0f; });
    return c;
}

// The defaults, with everything about the room set that does not send to it.
static px::Params idle()
{
    px::Params p = base();
    p.air = 3.0f;
    p.horizon = 1000.0f;
    p.space = { { 1.0f, 9.0f, 2000.0f, 100.0f }, { 0.0f, 0.3f, 19000.0f, 3.0f }, 0.3f, 0.5f, 0.5f, 2.0f, 0.7f };
    return p;
}

static void atRate (double rate)
{
    const std::string at = " at " + num (rate);
    const Audio in = noise (rate, 0.25);

    {
        const Audio loud = noise (rate, 0.4, 3.0f);
        check (worst (render (rate, idle(), loud), loud) == 0.0, "a room nothing is sent to changes nothing" + at);
        auto one = idle();
        one.perBand = false;                    // the bands' own are not in use
        one.distLow = one.distHigh = one.sendLow = one.sendHigh = 1.0f;
        check (worst (render (rate, one, loud), loud) == 0.0, "nor do bands that are not in use" + at);
        const Audio was = render (rate, [] { auto p = base(); p.width = 1.3f; return p; }(), in);
        check (worst (render (rate, [] { auto p = idle(); p.width = 1.3f; return p; }(), in), was) == 0.0, "nor with a band widened" + at);
    }

    for (const Case& c : cases())
    {
        const double d = worst (render (rate, c.p, in), plain (rate, c.p, in));
        check (d < 2.0e-6, std::string ("as the plain one: ") + c.name + at + ": " + num (d * 1e6) + "e-6");
    }

    // Nothing delays the direct sound.
    {
        auto p = base();
        p.dist = p.distLow = p.distHigh = 1.0f;
        p.air = 0.0f;
        Audio a = silence (rate, 0.1);
        a.l[0] = a.r[0] = 1.0f;
        const Audio o = render (rate, p, a);
        bool gap = true;
        for (std::size_t i = 1; i < std::size_t (0.018 * rate); ++i) gap = gap && o.l[i] == 0.0f && o.r[i] == 0.0f;
        check (std::fabs (o.l[0] - std::pow (10.0f, -6.0f * std::log2 (71.0f) / 20.0f)) < 1e-5f && gap && peak (o, 1) > 0.0, "direct first, then the pre-delay, then the room" + at);
    }

    // Let go: the tail is the whole tail, and then it is the null again.
    for (int k : { 0, 1, 2 })
    {
        auto p = base();
        p.space.a.decay = 0.3f;
        if (k == 0) p.dist = p.distLow = p.distHigh = 1.0f;
        if (k == 1) p.sendHigh = 1.0f;
        if (k == 2) { p.sendHigh = p.sendLow = p.send = 1.0f; p.space.a.preMs = 250.0f; p.space.a.size = 1.0f; }
        px::Chain c;
        start (c, rate, p);
        const std::size_t n = std::size_t (rate * 0.1);
        Audio a = noise (rate, 3.0), off = a;
        for (std::size_t i = n; i < a.l.size(); ++i) a.l[i] = a.r[i] = 0.0f;
        auto q = p;
        q.dist = q.distLow = q.distHigh = q.send = q.sendLow = q.sendHigh = 0.0f;
        const Audio o = play (c, a, [&] (std::size_t i) { if (i >= n + 4800) c.setParams (q); });
        const Audio want = plain (rate, p, a);
        const std::size_t later = n + 4800 + std::size_t (rate * 0.1);
        check (worst (o, want) < 2.0e-6 && peak (want, later) > 1e-4, "the tail rings on after the send is closed, " + std::to_string (k) + at + ": " + num (worst (o, want) * 1e6) + "e-6");
        const Audio after = play (c, off);
        check (peak (o, a.l.size() - 4800) == 0.0 && worst (after, off) == 0.0, "and then it nulls, " + std::to_string (k) + at);

        // Begun again, it is as if it had never run.
        const Audio again = play (c, a, [&] (std::size_t i) { if (i == 0) { c.setParams (p); c.snapSmoothers(); } });
        check (worst (again, want) < 2.0e-6, "and starts again clean, " + std::to_string (k) + at + ": " + num (worst (again, want) * 1e6) + "e-6");
    }

    // Moving everything: a low sine moves this much a sample by itself, and what the
    // room adds on top is no louder than the sound.
    {
        const double own = 0.1 * kTwoPi * 100.0 / rate;
        for (int k = 0; k < 7; ++k)
        {
            auto p = base();
            px::Chain c;
            start (c, rate, p);
            const Audio o = play (c, tone (rate, 4.0, 100.0, 0.1), [&] (std::size_t i)
            {
                const bool on = (i / std::size_t (rate * 0.25)) % 2 == 1;
                const float v = on ? 1.0f : 0.0f;
                if (k == 0) p.dist = p.distLow = p.distHigh = v;
                if (k == 1) p.dist = v;
                if (k == 2) p.distLow = v;
                if (k == 3) p.send = p.sendLow = p.sendHigh = 0.5f * v;
                if (k == 4) p.sendLow = 0.5f * v;
                if (k == 5) { p.dist = p.distLow = p.distHigh = 1.0f; p.width = 1.0f + v; p.air = on ? 3.0f : 0.0f; }
                if (k == 6) { p.dist = p.distLow = p.distHigh = 0.5f; p.horizon = on ? 1000.0f : 5.0f; }
                c.setParams (p);
            });
            double step = 0.0;
            for (std::size_t i = 1; i < o.l.size(); ++i) step = std::max ({ step, std::fabs (double (o.l[i]) - o.l[i - 1]), std::fabs (double (o.r[i]) - o.r[i - 1]) });
            check (step < 4.0 * own, "no clicks, " + std::to_string (k) + at + ": " + num (step / own));
        }
    }

    // The block size does not matter.
    for (const Case& c : cases())
    {
        const Audio x = render (rate, c.p, in, 64);
        check (worst (render (rate, c.p, in, 333), x) == 0.0 && worst (render (rate, c.p, in, 1), x) == 0.0, std::string ("whatever the block: ") + c.name + at);
    }
}

int main()
{
    for (double rate : { 44100.0, 48000.0, 96000.0, 192000.0 })
        atRate (rate);

    const double rate = 48000.0;

    // Which settings use the room, and which split.
    {
        px::Params p;
        check (p.isNeutral() && ! p.usesRoom() && p.dist == 0.0f && p.send == 0.0f && p.air == 1.0f && p.horizon == 71.0f, "the defaults");
        for (float px::Params::* f : { &px::Params::dist, &px::Params::send, &px::Params::distLow, &px::Params::distHigh, &px::Params::sendLow, &px::Params::sendHigh })
        {
            auto q = base();
            q.*f = 0.1f;
            check (q.usesRoom() && ! q.isNeutral() && q.bandsDiffer() && q.splits(), "a band's own setting counts");
        }
    }

    // The rooms follow the horizon: as they are set at 71 m, and a bad one is ignored.
    {
        px::Params p = base();
        p.space.a = { 0.4f, 1.8f, 6000.0f, 18.0f };
        const auto here = p.placed();
        check (here.a.size == p.space.a.size && here.a.decay == p.space.a.decay && here.b.decay == p.space.b.decay, "at 71 m the rooms are as they are set");
        float last = 0.0f;
        for (float h : { 5.0f, 20.0f, 71.0f, 300.0f, 1000.0f })
        {
            p.horizon = h;
            check (p.placed().a.decay > last && p.placed().a.damp == 6000.0f && p.placed().a.preMs == 18.0f && p.placed().link == p.space.link, "further is longer");
            last = p.placed().a.decay;
        }
        p.horizon = 1.0e6f;
        check (p.placed().a.decay == last, "up to 1 km");
        fill (p.horizon, 0x7fc00000u);
        check (p.placed().a.decay == p.space.a.decay && p.placed().a.size == p.space.a.size, "a bad horizon moves no room");
    }

    // Started from the settings, with no ramp, and cleared by reset and prepare.
    for (int k : { 0, 1 })
    {
        auto p = base();
        p.dist = p.distLow = p.distHigh = 1.0f;
        p.sendHigh = 1.0f;
        px::Chain c;
        start (c, rate, p);
        const Audio in = noise (rate, 0.5), first = play (c, in);
        if (k == 0) c.reset(); else start (c, rate, p);
        check (worst (play (c, in), first) == 0.0, k == 0 ? "reset clears it" : "and so does prepare");
        if (k == 0) c.reset(); else c.prepare (rate, 64);
        check (peak (play (c, silence (rate, 1.0))) == 0.0, "with nothing left in it");
        c.setParams (base());
        c.reset();
        c.snapSmoothers();
        const Audio quiet = play (c, in);
        check (worst (quiet, in) == 0.0, "and the null is there at once");
    }

    // A tail nobody can hear yet is still kept: the return muted, or the other room.
    for (int k : { 0, 1 })
    {
        auto p = base();
        p.send = p.sendLow = p.sendHigh = 1.0f;
        p.space.link = 0.0f;
        p.space.a.decay = 8.0f;
        p.space.b.decay = 0.2f;
        if (k == 0) p.space.level = 0.0f; else p.space.morph = 1.0f;
        px::Chain c;
        start (c, rate, p);
        Audio a = noise (rate, 4.0);
        for (std::size_t i = 24000; i < a.l.size(); ++i) a.l[i] = a.r[i] = 0.0f;
        const Audio o = play (c, a, [&] (std::size_t i)
        {
            if (i == 48000) p.send = p.sendLow = p.sendHigh = 0.0f;
            if (i == 48000 * 3) { p.space.level = 1.0f; p.space.morph = 0.0f; }
            c.setParams (p);
        });
        check (peak (o, 48000 * 3 - 4800, 48000 * 3) < 1e-4 && peak (o, 48000 * 3 + 9600) > 1e-3, "a tail that is not being heard is kept, " + std::to_string (k));
    }

    // A room setting moved while it is idle is there when it starts, with no ramp.
    {
        auto p = base();
        p.space.level = 0.1f;
        p.space.width = 0.0f;
        p.space.a.preMs = 200.0f;
        px::Chain c;
        start (c, rate, p);
        (void) play (c, noise (rate, 0.2));
        auto q = base();
        q.width = 1.2f;                         // not neutral, so the chain is running
        c.setParams (q);
        (void) play (c, silence (rate, 1.0));
        q.send = q.sendLow = q.sendHigh = 1.0f;
        px::Chain d;
        auto still = q;
        still.send = still.sendLow = still.sendHigh = 0.0f;
        start (d, rate, still);
        (void) play (d, silence (rate, 1.0));
        c.setParams (q);
        d.setParams (q);
        const Audio in = noise (rate, 0.5);
        check (worst (play (c, in), play (d, in)) < 1e-6, "a room set while idle starts as it was set");
    }

    // Split starting: the bands' own distances start where they are set, with
    // nothing in them from the last time.
    {
        auto p = base();
        p.dist = p.distLow = p.distHigh = 1.0f;
        p.air = 3.0f;
        p.space.level = 0.0f;                   // the bands alone: the two rooms have not had the same past
        auto q = p;
        q.width = 1.5f;                         // so it splits
        px::Chain c, d;
        start (c, rate, p);
        start (d, rate, p);
        const Audio loud = noise (rate, 0.3, 2.0f), in = noise (rate, 0.5);
        c.setParams (q);
        (void) play (c, loud);
        c.setParams (p);
        (void) play (c, loud);
        (void) play (c, silence (rate, 14.0));
        c.setParams (q);
        d.setParams (q);
        check (worst (play (c, in), play (d, in)) < 1e-5, "nothing is left in the bands from the last time");
    }

    // The last of a long tail: nothing over -150 dBFS is cut off.
    {
        auto p = base();
        p.send = p.sendLow = p.sendHigh = 1.0f;
        p.space.a.decay = 12.0f;
        Audio a = noise (rate, 20.0, 1.0e-4f);
        for (std::size_t i = 24000; i < a.l.size(); ++i) a.l[i] = a.r[i] = 0.0f;
        auto q = p;
        q.send = q.sendLow = q.sendHigh = 0.0f;
        px::Chain c;
        start (c, rate, p);
        const Audio o = play (c, a, [&] (std::size_t i) { if (i == 48000) c.setParams (q); });
        const double d = worst (o, plain (rate, p, a));
        check (d < 3.0e-8, "the end of a long tail: " + num (d * 1e9) + "e-9");
    }

    // A faint send, closed at once: its ramp is over long before the room answers.
    for (double sr : { 48000.0, 192000.0 })
    {
        auto p = base();
        p.send = p.sendLow = p.sendHigh = 0.001f;
        p.space.a = { 1.0f, 2.0f, 6000.0f, 250.0f };
        auto q = p;
        q.send = q.sendLow = q.sendHigh = 0.0f;
        px::Chain c;
        start (c, sr, p);
        Audio a = silence (sr, 1.0);
        for (std::size_t i = 0; i < 64; ++i) a.l[i] = a.r[i] = 4.0f;
        const Audio o = play (c, a, [&] (std::size_t i) { if (i == 64) c.setParams (q); });
        check (worst (o, plain (sr, p, a)) < 1.0e-7 && peak (o, std::size_t (sr * 0.3)) > 1.0e-5, "a faint send closed at once still answers at " + num (sr));
    }

    // A pause in the sound with the send open does not start the room again.
    {
        auto p = base();
        p.send = p.sendLow = p.sendHigh = 1.0f;
        p.space.a = { 0.1f, 0.2f, 3000.0f, 5.0f };
        Audio a = noise (rate, 4.0);
        for (std::size_t i = 24000; i < 150000; ++i) a.l[i] = a.r[i] = 0.0f;
        check (worst (render (rate, p, a), plain (rate, p, a)) < 2.0e-6, "a pause does not start the room again");
    }

    // Only room B ringing, unheard, is enough to keep it.
    {
        auto p = base();
        p.send = p.sendLow = p.sendHigh = 1.0f;
        p.space.link = 0.0f;
        p.space.a = { 0.0f, 0.2f, 2000.0f, 0.0f };
        p.space.b = { 0.5f, 8.0f, 8000.0f, 0.0f };
        Audio a = noise (rate, 5.0);
        for (std::size_t i = 24000; i < a.l.size(); ++i) a.l[i] = a.r[i] = 0.0f;
        auto q = p;
        q.send = q.sendLow = q.sendHigh = 0.0f;
        px::Chain c;
        start (c, rate, p);
        const Audio o = play (c, a, [&] (std::size_t i) { if (i == 48000) c.setParams (q); });
        check (worst (o, plain (rate, p, a)) < 2.0e-6, "room B alone keeps it running");
    }

    // Jumped to, a setting is there at once even while the room is running.
    {
        auto p = base();
        p.send = p.sendLow = p.sendHigh = 1.0f;
        px::Chain c;
        start (c, rate, p);
        (void) play (c, noise (rate, 0.5));
        p.space.level = 0.0f;
        c.setParams (p);
        c.snapSmoothers();
        check (peak (play (c, silence (rate, 0.2))) == 0.0, "a jump jumps the room as well");
    }

    // What was in the filters is gone after a rest: inert, or running without a
    // distance, whole or split.
    for (int k : { 0, 1, 2 })
    {
        auto p = base();
        p.dist = p.distLow = p.distHigh = 1.0f;
        p.air = 3.0f;
        p.space.level = 0.0f;
        p.space.a.decay = 0.2f;
        auto rest = base();
        rest.space = p.space;
        rest.air = p.air;
        if (k > 0) rest.width = rest.widthLow = rest.widthHigh = 1.2f;
        if (k == 2) rest.width = 1.5f;
        auto far = rest;
        far.dist = far.distLow = far.distHigh = 1.0f;
        px::Chain c, d;
        start (c, rate, far);
        start (d, rate, rest);
        Audio dc = silence (rate, 0.5);
        for (auto& x : dc.l) x = 1.0f;
        for (auto& x : dc.r) x = 1.0f;
        (void) play (c, dc);
        c.setParams (rest);
        // Held at 1 while the distance closes, so the filters are full when it stops.
        (void) play (c, dc);
        (void) play (c, dc);
        (void) play (c, dc);
        (void) play (c, dc);
        (void) play (c, silence (rate, 0.2));
        (void) play (d, silence (rate, 0.2));
        // The splitter's own ring apart, the two are now the same chain.
        for (auto* x : { &c, &d }) { x->setParams (far); x->snapSmoothers(); }
        const Audio in = silence (rate, 0.05);
        check (worst (play (c, in), play (d, in)) < 1.0e-5, "nothing is left in the filters after a rest, " + std::to_string (k));
    }

    // Moved while nothing was split, the bands' own distances are there when it is.
    {
        auto p = base();
        p.space.level = 0.0f;
        auto q = p;
        q.dist = q.distLow = q.distHigh = 1.0f;
        q.air = 0.0f;
        auto split = q;
        split.widthHigh = 1.5f;
        px::Chain c, d;
        start (c, rate, p);
        start (d, rate, q);
        c.setParams (q);
        const Audio in = tone (rate, 1.0, 1000.0, 0.2);
        (void) play (c, in);
        (void) play (d, in);
        c.setParams (split);
        d.setParams (split);
        const double w = worst (play (c, in), play (d, in));
        check (w < 1.0e-4, "moved before the split, there when it comes: " + num (w));
    }

    // A band closing to nothing closes all the way on its ramp, with the chain
    // otherwise done with distance.
    for (int band : { 0, 2 })
    {
        auto p = base();
        p.width = 1.5f;
        p.space.level = 0.0f;
        (band == 0 ? p.distLow : p.distHigh) = 1.0f;
        auto q = p;
        q.distLow = q.distHigh = 0.0f;
        auto kept = q;
        (band == 0 ? kept.sendHigh : kept.sendLow) = 1.0f;   // keeps it running, unheard
        auto keptFar = p;
        (band == 0 ? keptFar.sendHigh : keptFar.sendLow) = 1.0f;
        px::Chain c, d;
        start (c, rate, p);
        start (d, rate, keptFar);
        const Audio in = tone (rate, 0.5, band == 0 ? 60.0 : 9000.0, 0.5);
        (void) play (c, in);
        (void) play (d, in);
        c.setParams (q);
        d.setParams (kept);
        const double w = worst (play (c, in), play (d, in));
        check (w < 1.0e-5, "a band closes on its ramp: " + num (w));
    }

    // A send is held to its range, and a bad one is ignored.
    {
        auto p = base(), q = base();
        p.send = p.sendLow = p.sendHigh = 5.0f;
        q.send = q.sendLow = q.sendHigh = 1.0f;
        const Audio in = noise (rate, 0.3);
        check (worst (render (rate, p, in), render (rate, q, in)) == 0.0, "a send over 100% is 100%");
        p.send = p.sendLow = p.sendHigh = -5.0f;
        q.space.level = 0.0f;                   // running, with nothing of the room heard
        check (worst (render (rate, p, in), render (rate, q, in)) == 0.0, "and under 0 is 0");
        for (std::uint32_t bits : { 0x7fc00000u, 0x7f800000u, 0xff800000u })
        {
            float bad = 0.0f;
            fill (bad, bits);
            px::Distance d;
            d.prepare (rate);
            d.setSend (0.5f);
            d.setSend (bad);
            d.snap();
            float l = 1.0f, r = -1.0f;
            px::StereoFrame f;
            d.process (l, r, f);
            check (f.left == 0.5f && f.right == -0.5f && l == 1.0f, "a bad send is ignored");
        }
    }

    // Safety, at every case: silence, denormals, bad numbers, the ceiling.
    for (const Case& c : cases())
    {
        const std::string at = std::string (": ") + c.name;
        check (peak (render (rate, c.p, silence (rate, 0.3))) == 0.0, "silence" + at);
        Audio tiny = silence (rate, 0.3);
        for (std::size_t i = 0; i < tiny.l.size(); ++i) tiny.l[i] = tiny.r[i] = 1.0e-40f;
        check (peak (render (rate, c.p, tiny)) < 1.0e-30, "denormals" + at);

        const Audio in = noise (rate, 1.0), want = render (rate, c.p, in);
        for (std::uint32_t bits : { 0x7fc00000u, 0x7f800000u, 0xff800000u })
            for (int ch : { 0, 1 })
            {
                Audio hit = in;
                fill (ch == 0 ? hit.l[100] : hit.r[100], bits);
                const Audio got = render (rate, c.p, hit);
                bool finite = true;
                for (std::size_t i = 0; i < got.l.size(); ++i) finite = finite && px::isFinite (got.l[i]) && px::isFinite (got.r[i]);
                check (finite && worst (got, want, 43200) < 0.01, "a bad number" + at);
            }

        auto p = c.p;
        p.ceiling = 0.5f;
        p.trimOut = 15.8f;
        check (peak (render (rate, p, noise (rate, 0.5, 4.0f))) <= 0.5 + 1e-6, "the ceiling" + at);
        // And without the guard's help: as loud as 0 dBFS goes in, for ten
        // seconds, with the longest room there is (session rule 6).
        p = c.p;
        p.space.a.decay = p.space.b.decay = 12.0f;
        p.ceiling = 1.0e9f;
        p.trimOut = 1.0f;
        const double most = peak (render (rate, p, noise (rate, 10.0, 1.0f)));
        check (most < 40.0, "bounded by itself" + at + ", " + num (most));
    }

    if (fails > 0) std::printf ("\n%d failed\n", fails);
    else std::printf ("\nall good\n");
    return fails ? 1 : 0;
}
