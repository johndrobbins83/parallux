// Underground and Underwater in the chain (D-69): the places and what is added to them,
// where in the chain they are, and that nothing is there at 0.
#include "chain.h"
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <functional>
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
static std::string num (double v) { char b[32]; std::snprintf (b, sizeof b, "%.4g", v); return b; }
static void fill (float& f, std::uint32_t bits) { std::memcpy (&f, &bits, sizeof f); }
static std::uint32_t bits (float f) { std::uint32_t u; std::memcpy (&u, &f, sizeof u); return u; }

struct Audio { std::vector<float> l, r; };
static Audio noise (int n, float level = 0.1f, int on = 1 << 30)
{
    Audio a { std::vector<float> (std::size_t (n)), std::vector<float> (std::size_t (n)) };
    std::uint32_t s = 1;
    for (int i = 0; i < n; ++i)
        for (auto* v : { &a.l, &a.r }) { s = s * 1664525u + 1013904223u; (*v)[std::size_t (i)] = i < on ? level * (float (s >> 8) / 8388608.0f - 1.0f) : 0.0f; }
    return a;
}
static Audio sine (int n, double hz, double level)
{
    Audio a { std::vector<float> (std::size_t (n)), {} };
    for (int i = 0; i < n; ++i) a.l[std::size_t (i)] = float (level * std::sin (kTwoPi * hz * i / 48000.0));
    a.r = a.l;
    return a;
}

using P = px::Params;
static px::Chain made (const P& p)
{
    px::Chain c;
    c.prepare (48000.0, 256);
    c.setParams (p);
    c.snapSmoothers();
    return c;
}
PX_ONE_COPY static void run (px::Chain& c, float* l, float* r, std::size_t n) { c.process (l, r, n); }
static Audio play (px::Chain& c, Audio a, std::size_t block = 256)
{
    for (std::size_t i = 0; i < a.l.size(); i += block) run (c, a.l.data() + i, a.r.data() + i, std::min (block, a.l.size() - i));
    return a;
}
static Audio play (const P& p, const Audio& a) { auto c = made (p); return play (c, a); }
static double worst (const Audio& a, const Audio& b, std::size_t from = 0)
{
    double w = 0;
    for (std::size_t i = from; i < a.l.size(); ++i) w = std::max ({ w, std::fabs (double (a.l[i]) - b.l[i]), std::fabs (double (a.r[i]) - b.r[i]) });
    return w;
}
static bool same (const Audio& a, const Audio& b, std::size_t from = 0)
{
    for (std::size_t i = from; i < a.l.size(); ++i) if (bits (a.l[i]) != bits (b.l[i]) || bits (a.r[i]) != bits (b.r[i])) return false;
    return true;
}
static double top (const Audio& a, std::size_t from = 0)
{
    double m = 0;
    for (std::size_t i = from; i < a.l.size(); ++i) m = std::max ({ m, std::fabs (double (a.l[i])), std::fabs (double (a.r[i])) });
    return m;
}
static double step (const Audio& a, std::size_t from)
{
    double m = 0;
    for (std::size_t i = from; i < a.l.size(); ++i) m = std::max (m, std::fabs (double (a.l[i]) - 2.0 * a.l[i - 1] + a.l[i - 2]));
    return m;
}
// The stage by itself, on what is given.
static Audio alone (const px::Below& b, Audio a)
{
    px::Subterranean s;
    s.prepare (48000.0);
    s.setParams (b.settings());
    s.snap();
    for (std::size_t i = 0; i < a.l.size(); ++i) { const auto y = s.process ({ a.l[i], a.r[i] }); a.l[i] = y.left; a.r[i] = y.right; }
    return a;
}

int main()
{
    using B = px::Below;
    using S = px::SubterraneanParams;
    const Audio x = noise (48000);

    // The places as chosen, and every control added to each of them.
    for (auto place : { px::Place::Underground, px::Place::Underwater })
    {
        const std::string name = place == px::Place::Underwater ? "underwater: " : "underground: ";
        const S own = place == px::Place::Underwater ? S::underwater() : S::underground();
        B b;
        b.place = place;
        b.amount = 0.7f;
        auto eq = [] (const S& p, const S& q)
        {
            return p.amount == q.amount && p.cutoff == q.cutoff && p.slope == q.slope && p.reso == q.reso && p.weight == q.weight && p.weightHz == q.weightHz
                && p.narrow == q.narrow && p.ring == q.ring && p.ringHz == q.ringHz && p.warble == q.warble && p.warbleHz == q.warbleHz && p.smear == q.smear
                && p.room == q.room && p.drive == q.drive && p.edge == q.edge && p.lastHz == q.lastHz
                && p.soft == q.soft && p.leak == q.leak && p.breathe == q.breathe && p.breatheHz == q.breatheHz && p.press == q.press && p.water.wide == q.water.wide && p.water.chorus == q.water.chorus && p.water.vast == q.water.vast && p.water.drift == q.water.drift
                && p.water.chorusHz == q.water.chorusHz && p.water.driftHz == q.water.driftHz && p.water.vastSeconds == q.water.vastSeconds;
        };
        S want = own;
        want.amount = 0.7f;
        check (eq (b.settings(), want), name + "nothing added, it is the place");

        struct Move { const char* what; std::function<void (B&)> by; std::function<void (S&)> to; };
        const std::vector<Move> moves {
            { "amount", [] (B& q) { q.amount = 0.2f; }, [] (S& s) { s.amount = 0.2f; } },
            { "cutoff", [] (B& q) { q.cutoff = 2; }, [] (S& s) { s.cutoff *= 4; } },
            { "slope", [] (B& q) { q.slope = 1; }, [] (S& s) { s.slope = 1; } },
            { "steepest", [] (B& q) { q.slope = 4; }, [] (S& s) { s.slope = 4; } },
            { "reso", [] (B& q) { q.reso = 0.25f; }, [] (S& s) { s.reso += 0.25f; } },
            { "weight", [] (B& q) { q.weight = 1.5f; }, [] (S& s) { s.weight += 1.5f; } },
            { "weight at", [] (B& q) { q.weightAt = 1; }, [] (S& s) { s.weightHz *= 2; } },
            { "narrow", [] (B& q) { q.narrow = -0.5f; }, [] (S& s) { s.narrow -= 0.5f; } },
            { "ring", [] (B& q) { q.ring = 0.25f; }, [] (S& s) { s.ring += 0.25f; } },
            { "ring at", [] (B& q) { q.ringAt = -1; }, [] (S& s) { s.ringHz *= 0.5f; } },
            { "warble", [] (B& q) { q.warble = 0.25f; }, [] (S& s) { s.warble += 0.25f; } },
            { "warble rate", [] (B& q) { q.warbleRate = 3; }, [] (S& s) { s.warbleHz *= 8; } },
            { "smear", [] (B& q) { q.smear = 0.125f; }, [] (S& s) { s.smear += 0.125f; } },
            { "room", [] (B& q) { q.room = 0.5f; }, [] (S& s) { s.room += 0.5f; } },
            { "drive", [] (B& q) { q.drive = 0.5f; }, [] (S& s) { s.drive += 0.5f; } },
            { "edge", [] (B& q) { q.edge = 0.25f; q.drive = 0.5f; }, [] (S& s) { s.edge = 0.25f; s.drive += 0.5f; } },
            { "tone", [] (B& q) { q.tone = -1; }, [] (S& s) { s.lastHz *= 0.5f; } },
            { "soft", [] (B& q) { q.soft = 0.25f; }, [] (S& s) { s.soft += 0.25f; } },
            { "leak", [] (B& q) { q.leak = 0.25f; }, [] (S& s) { s.leak += 0.25f; } },
            { "breathe", [] (B& q) { q.breathe = 0.25f; }, [] (S& s) { s.breathe += 0.25f; } },
            { "breathe rate", [] (B& q) { q.breatheRate = 2; q.breathe = 0.5f; }, [] (S& s) { s.breatheHz *= 4; s.breathe += 0.5f; } },
            { "press", [] (B& q) { q.press = 0.25f; }, [] (S& s) { s.press += 0.25f; } },
            { "wide", [] (B& q) { q.wide = 0.25f; }, [] (S& s) { s.water.wide += 0.25f; } },
            { "chorus", [] (B& q) { q.chorus = 0.25f; }, [] (S& s) { s.water.chorus += 0.25f; } },
            { "chorus rate", [] (B& q) { q.chorusRate = 1; q.chorus = 0.25f; }, [] (S& s) { s.water.chorusHz *= 2; s.water.chorus += 0.25f; } },
            { "vast", [] (B& q) { q.vast = 0.25f; }, [] (S& s) { s.water.vast += 0.25f; } },
            { "vast time", [] (B& q) { q.vastTime = 1; q.vast = 0.25f; }, [] (S& s) { s.water.vastSeconds *= 2; s.water.vast += 0.25f; } },
            { "drift", [] (B& q) { q.drift = 0.25f; }, [] (S& s) { s.water.drift += 0.25f; } },
            { "drift rate", [] (B& q) { q.driftRate = 1; q.drift = 0.25f; }, [] (S& s) { s.water.driftHz *= 2; s.water.drift += 0.25f; } } };
        B open = b;
        open.cutoff = 4;                        // so that each is heard
        open.warble = 0.1f;
        for (const Move& m : moves)
        {
            B q = b;
            m.by (q);
            S s = want;
            m.to (s);
            check (eq (q.settings(), s), name + m.what + " is added to the place's own");
            P p, o;
            p.below = o.below = open;
            m.by (p.below);
            const Audio got = play (p, x);
            check (worst (got, alone (p.below, x)) < 1e-6, name + m.what + " reaches the sound (" + num (worst (got, alone (p.below, x))) + ")");
            // Both are at 48 dB already, and underwater the weight's place needs a weight.
            const bool idle = std::string (m.what) == "steepest" || (std::string (m.what) == "weight at" && place == px::Place::Underwater);
            check (idle || worst (got, play (o, x)) > 1e-4, name + m.what + " is heard");
            // At Land none of them is.
            p.below.amount = 0;
            check (same (play (p, x), x), name + m.what + " is nothing at Land, to the bit");
        }

        // After the room, before the mix.
        P p, room;
        p.send = room.send = 1;
        p.below = b;
        const double d = worst (play (p, x), alone (b, play (room, x)));
        check (d < 2e-6, name + "the room goes under with the rest (" + num (d) + ")");
        P trim;
        trim.trimOut = 0.5f;
        trim.below = b;
        Audio half = alone (b, x);
        for (auto* v : { &half.l, &half.r }) for (float& f : *v) f *= 0.5f;
        check (worst (play (trim, x), half) < 1e-6, name + "the output trim comes after it");
        P in;
        in.trimIn = 0.5f;
        in.below = b;
        Audio lower = x;
        for (auto* v : { &lower.l, &lower.r }) for (float& f : *v) f *= 0.5f;
        check (worst (play (in, x), alone (b, lower)) < 1e-6, name + "and the input trim before it");
        P dry;
        dry.mix = 0;
        dry.below = b;
        check (worst (play (dry, x), x) < 1e-7, name + "dry, it is not there");

        // Loud and driven, the ceiling still holds.
        P hot;
        hot.below = b;
        hot.below.amount = 1;
        hot.below.reso = hot.below.ring = hot.below.room = hot.below.drive = hot.below.warble = 1;
        hot.below.weight = 12;
        const double peak = top (play (hot, noise (96000, 1.0f)));
        check (peak <= double (hot.ceiling) * 1.0001 && peak > 0.005, name + "the ceiling holds (" + num (peak) + ")");

        B far = b;
        far.weightAt = 2;
        check (far.settings().weightHz == own.weightHz * 4, name + "two octaves are four times");

        // In blocks of any size, and again after a new start.
        P q;
        q.below = b;
        auto one = made (q), other = made (q);
        const Audio first = play (one, x, 256);
        check (same (first, play (other, x, 37)), name + "the size of the block is nothing");
        // As the plugin does: the settings after each.
        one.prepare (48000.0, 256);
        one.setParams (q);
        one.snapSmoothers();
        check (same (first, play (one, x)), name + "a new start is as new");
        one.reset();
        one.setParams (q);
        one.snapSmoothers();
        check (same (first, play (one, x)), name + "and so is a reset");

        // Back to Land: the input, to the bit, and at rest.
        auto back = made (q);
        play (back, x);
        q.below.amount = 0;
        back.setParams (q);
        play (back, noise (48000 * 4));
        check (same (play (back, x), x), name + "back at Land it is the input, to the bit");
        // Come back later, nothing old is in it.
        q.below.amount = 0.7f;
        back.setParams (q);
        const Audio nothing = play (back, noise (48000, 0.0f));
        check (top (nothing) < 1e-12, name + "and nothing old is in it when it starts again (" + num (top (nothing)) + ")");

        // Bad numbers in, and in the settings.
        Audio bad = x;
        fill (bad.l[100], 0x7fc00000u);
        fill (bad.r[200], 0x7f800000u);
        q.below.cutoff = q.below.reso = 0;
        const Audio out = play (q, bad);
        bool fine = true;
        for (std::size_t i = 0; i < out.l.size(); ++i) fine = fine && px::isFinite (out.l[i]) && px::isFinite (out.r[i]);
        check (fine, name + "a bad number does not get through");
        P nan = q;
        fill (nan.below.cutoff, 0x7fc00000u);
        fill (nan.below.amount, 0x7f800000u);
        const Audio held = play (nan, x);
        fine = true;
        for (std::size_t i = 0; i < held.l.size(); ++i) fine = fine && px::isFinite (held.l[i]) && px::isFinite (held.r[i]);
        check (fine, name + "nor one in the settings");
    }
    {
        // Underground is mono, at the end of everything.
        P p;
        p.widthMode = px::WidthMode::Ultra;
        p.decorr = 1; p.width = 2; p.send = 1;
        p.below.amount = 1;
        const Audio y = play (p, x);
        // To the bit in the stage; the mix rounds each side after it.
        const double apart = worst ({ y.l, y.l }, { y.l, y.r });
        check (top (y) > 1e-3 && apart < 1e-7, "underground is mono (" + num (apart) + "), with the widest of everything before it");
    }
    {
        // Moved from place to place, and down and up, under a low note.
        for (int period : { 4800, 24000, 96000 })
        {
            P p;
            p.below.amount = 1;
            auto c = made (p);
            const Audio s = sine (480000, 60, 0.3);
            Audio y { {}, {} };
            for (int i = 0; i < 480000; i += 160)
            {
                if (i > 0 && i % period == 0) p.below.place = p.below.place == px::Place::Underground ? px::Place::Underwater : px::Place::Underground;
                c.setParams (p);
                Audio b { { s.l.begin() + i, s.l.begin() + i + 160 }, { s.r.begin() + i, s.r.begin() + i + 160 } };
                run (c, b.l.data(), b.r.data(), 160);
                y.l.insert (y.l.end(), b.l.begin(), b.l.end());
                y.r.insert (y.r.end(), b.r.begin(), b.r.end());
            }
            check (step (y, 2) < 0.003, "from place to place every " + num (period) + " samples does not click (" + num (step (y, 2)) + ")");
        }
    }
    {
        // The Axis to come: every hundredth of the amount, through the chain, changes a little.
        // Over 10 s, since the warble dulls the top for a moment as it drifts (D-69).
        const Audio longer = noise (480000);
        for (auto place : { px::Place::Underground, px::Place::Underwater })
        {
            double most = 0, was = 0;
            for (int i = 0; i <= 100; ++i)
            {
                P p;
                p.below.place = place;
                p.below.amount = float (i) / 100.0f;
                const Audio y = play (p, longer);
                double e = 0;
                for (std::size_t k = 240000; k < y.l.size(); ++k) e += double (y.l[k]) * y.l[k] + double (y.r[k]) * y.r[k];
                const double now = 10.0 * std::log10 (e);
                if (i > 0) most = std::max (most, std::fabs (now - was));
                was = now;
            }
            check (most < 1.0, std::string ("a hundredth down is at most ") + num (most) + " dB, " + (place == px::Place::Underwater ? "underwater" : "underground"));
        }
    }

    std::printf ("%s\n", fails ? "UNDER: FAILED" : "UNDER: all passed");
    return fails ? 1 : 0;
}
