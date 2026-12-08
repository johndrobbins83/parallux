// The places along the Axis (D-76): Land at 0 to the bit, below into the Below Place, and
// Sky, Space and Heaven above, added to what is set; and the whole of it swept end to end
// with no step (rule 9).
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
constexpr double kTwoPi = 6.283185307179586;
static std::string num (double v) { char b[32]; std::snprintf (b, sizeof b, "%.4g", v); return b; }
static double dB (double p) { return 10 * std::log10 (std::max (p, 1e-30)); }
static std::uint32_t bits (float f) { std::uint32_t u; std::memcpy (&u, &f, sizeof u); return u; }

using P = px::Params;
struct Audio { std::vector<float> l, r; };
static Audio noise (int n, float level = 0.1f, bool mono = false)
{
    Audio a { std::vector<float> (std::size_t (n)), std::vector<float> (std::size_t (n)) };
    std::uint32_t s = 1;
    for (int i = 0; i < n; ++i)
    {
        s = s * 1664525u + 1013904223u; a.l[std::size_t (i)] = level * (float (s >> 8) / 8388608.0f - 1.0f);
        s = s * 1664525u + 1013904223u; a.r[std::size_t (i)] = mono ? a.l[std::size_t (i)] : level * (float (s >> 8) / 8388608.0f - 1.0f);
    }
    return a;
}
PX_ONE_COPY static void run (px::Chain& c, float* l, float* r, std::size_t n) { c.process (l, r, n); }
static Audio play (const P& p, Audio a)
{
    px::Chain c; c.prepare (48000.0, 480); c.setParams (p); c.snapSmoothers();
    for (std::size_t i = 0; i < a.l.size(); i += 480) run (c, a.l.data() + i, a.r.data() + i, std::min<std::size_t> (480, a.l.size() - i));
    return a;
}
static double worst (const Audio& a, const Audio& b)
{
    double w = 0; for (std::size_t i = 0; i < a.l.size(); ++i) w = std::max ({ w, std::fabs (double (a.l[i]) - b.l[i]), std::fabs (double (a.r[i]) - b.r[i]) }); return w;
}
static P at (float axis) { P p; p.perBand = true; p.axis = axis; return p; }

int main()
{
    {
        // Land: the settings, to the bit, whatever they are.
        P p; p.width = 1.3f; p.send = 0.2f; p.dist = 0.1f; p.below.amount = 0.2f;
        const P q = p.onAxis();
        check (std::memcmp (&q, &p, sizeof p) == 0, "at 0 the settings are the settings");
        const Audio x = noise (48000);
        const Audio y = play (at (0), x);
        bool same = true; for (std::size_t i = 0; i < x.l.size(); ++i) same = same && bits (x.l[i]) == bits (y.l[i]) && bits (x.r[i]) == bits (y.r[i]);
        check (same, "at 0, at the defaults, the input to the bit");
    }
    {
        // The places, and what is set added to them.
        const P sky = at (1.0f / 3).onAxis(), space = at (2.0f / 3).onAxis(), heaven = at (1).onAxis();
        check (std::fabs (sky.width - 1.4f) < 1e-5 && std::fabs (sky.lift - 0.2f) < 1e-5 && std::fabs (sky.dist - 0.15f) < 1e-5 && std::fabs (sky.send - 0.2f) < 1e-5
               && std::fabs (sky.space.a.damp - 9000) < 1 && sky.echo.centre == 0 && sky.halo.centre == 0 && sky.axis == 0, "Sky is as proposed");
        check (std::fabs (space.width - 1.7f) < 1e-5 && std::fabs (space.lift - 0.5f) < 1e-5 && std::fabs (space.dist - 0.4f) < 1e-5 && std::fabs (space.send - 0.5f) < 1e-5
               && std::fabs (space.space.a.size - 0.7f) < 1e-5 && std::fabs (space.space.b.decay - 5.004f) < 0.01f && std::fabs (space.space.a.damp - 3498) < 2
               && std::fabs (space.echo.left - 0.3f) < 1e-5 && std::fabs (space.delay.feedback - 0.45f) < 1e-5 && space.halo.right == 0, "Space is as proposed");
        check (std::fabs (heaven.width - 2.0f) < 1e-5 && heaven.lift == 1 && std::fabs (heaven.dist - 0.3f) < 1e-5 && std::fabs (heaven.send - 0.7f) < 1e-5
               && std::fabs (heaven.space.a.size - 0.8f) < 1e-5 && std::fabs (heaven.space.a.decay - 5.994f) < 0.01f && std::fabs (heaven.space.b.damp - 12000) < 2
               && std::fabs (heaven.echo.right - 0.15f) < 1e-5 && std::fabs (heaven.halo.centre - 0.5f) < 1e-5 && std::fabs (heaven.halo.left - 0.5f) < 1e-5, "Heaven is as proposed");
        check (sky.placeGain == 1 && std::fabs (space.placeGain - 0.5957f) < 1e-4 && std::fabs (heaven.placeGain - 0.3548f) < 1e-4 && heaven.trimOut == 1, "and each is turned down by its trim, before the ceiling (D-79)");
        check (heaven.widthLow == heaven.width && heaven.distHigh == heaven.dist && heaven.sendLow == heaven.send, "every band goes there");
        P set = at (2.0f / 3); set.send = 0.3f; set.space.a.decay = 3; set.width = 0.5f; set.below.amount = 0.4f;
        const P q = set.onAxis();
        // D-136: the default lands on the place, the ends stay the ends, in proportion between: Send
        // 0.3 of the way from Space's 0.5 to 1; Width 0.5 half way from 0 to Space's 1.7; the decay
        // the same in ratio, from Space's 5.004 s towards 12 s.
        const double decay3 = std::exp (std::log (1.8 * 2.78) + (std::log (3.0) - std::log (1.8)) * (std::log (12.0) - std::log (1.8 * 2.78)) / (std::log (12.0) - std::log (1.8)));
        check (std::fabs (q.send - 0.65f) < 1e-5 && std::fabs (q.space.a.decay - decay3) < 0.01 && std::fabs (q.width - 0.85f) < 1e-5,
               "what is set is placed around Space: Send 0.65, Width 0.85, Decay " + num (q.space.a.decay) + " s");
        // Above, what is below is gone (D-85): faded over the first 5 steps, so that the centre does not step.
        {
            P b = at (0.0f); b.below.amount = 0.4f;
            auto amt = [&] (float x) { P c = b; c.axis = x; return c.onAxis().below.amount; };
            check (q.below.amount == 0 && amt (0.05f) == 0 && amt (0.3f) == 0 && std::fabs (amt (0.025f) - 0.2f) < 1e-5 && amt (0) == 0.4f
                   && std::fabs (amt (1.0e-4f) - 0.4f) < 1e-3 && std::fabs (amt (-1.0e-4f) - 0.4f) < 1e-3,
                   "an Amount set below fades out over the first 5 steps up, and is off above them");
        }
        P full = at (1); full.send = 0.9f; full.width = 1.9f; full.space.a.decay = 11; full.echo.centre = 0.95f;
        const P h = full.onAxis();
        check (std::fabs (h.send - 0.97f) < 1e-5 && h.width == 2 && h.space.a.decay < 12 && h.space.a.decay > 11 && std::fabs (h.echo.centre - 0.9575f) < 1e-5,
               "and near the top of a range, still short of it until the control is (D-136)");
        // Between them in a straight line, the rooms' times in ratio.
        const P half = at (0.5f).onAxis();
        check (std::fabs (half.width - 1.55f) < 1e-5 && std::fabs (half.space.a.decay - 1.8f * std::sqrt (2.78f)) < 0.01f, "half way from Sky to Space is half of each");
        // Below: the Amount, from what is set.
        P down = at (-0.6f); down.below.amount = 0.2f; down.below.place = px::Place::Underwater;
        const P d = down.onAxis();
        check (std::fabs (d.below.amount - 0.68f) < 1e-6 && d.below.place == px::Place::Underwater && d.width == 1 && d.send == 0 && d.axis == 0,
               "below, the Axis is the Amount, with what is set taking it the rest of the way (D-136), in the place that is chosen");
        check (at (-1).onAxis().below.amount == 1 && at (-2).onAxis().below.amount == 1 && at (5).onAxis().width == 2, "and held at the ends");
        float nan; const std::uint32_t q32 = 0x7fc00000u; std::memcpy (&nan, &q32, sizeof nan);
        P bad = at (nan); bad.width = 1.3f;
        check (bad.onAxis().width == 1.3f, "a bad Axis is Land");
    }
    {
        // The whole of it, end to end, by hundredths: no step (rule 9). On noise, both places below.
        for (int place : { 0, 1 })
        {
            const Audio x = noise (96000);
            double was = 0, most = 0; int where = 0;
            for (int i = -100; i <= 100; ++i)
            {
                // Without the cloud: its grains are random, and over this one second its level wanders
                // by as much as a dB from one hundredth to the next. It has its own sweep below (D-94).
                P p = at (float (i) / 100); p.below.place = px::Place (place); p.axisCloud = false;
                const Audio y = play (p, x);
                double e = 0; for (std::size_t k = 48000; k < y.l.size(); ++k) e += double (y.l[k]) * y.l[k] + double (y.r[k]) * y.r[k];
                const double now = dB (e);
                if (i > -100 && std::fabs (now - was) > most) { most = std::fabs (now - was); where = i; }
                was = now;
            }
            check (most < 1.0, std::string ("end to end, ") + (place ? "Underwater" : "Underground") + " below: a hundredth is at most " + num (most) + " dB, at " + num (where));
        }
    }
    {
        // Moved along it while it plays, it does not click.
        const Audio x = noise (48000 * 12, 0.1f);
        px::Chain c; c.prepare (48000.0, 480); P p = at (0); c.setParams (p); c.snapSmoothers();
        Audio y = x; double step = 0, a = 0, b = 0, still = 0;
        for (std::size_t i = 0; i < y.l.size(); i += 480)
        {
            p.axis = float (std::sin (kTwoPi * double (i) / 48000.0 / 6.0));
            c.setParams (p);
            run (c, y.l.data() + i, y.r.data() + i, 480);
        }
        // Against the plain noise's own: what a step adds is over and above it.
        for (std::size_t i = 2; i < y.l.size(); ++i) { step = std::max (step, std::fabs (double (y.l[i]) - 2 * a + b)); b = a; a = y.l[i]; }
        a = b = 0; for (std::size_t i = 2; i < x.l.size(); ++i) { still = std::max (still, std::fabs (double (x.l[i]) - 2 * a + b)); b = a; a = x.l[i]; }
        check (step < 2.0 * still, "swept up and down while it plays, nothing jumps (" + num (step) + ", the noise's own " + num (still) + ")");
    }
    {
        // Heaven, from mono: wide with no Width Mode set, and how it stands against John's render.
        const Audio x = noise (48000 * 6, 0.1f, true);
        const Audio y = play (at (1), x);
        double ll = 0, rr = 0, lr = 0, fold = 0, in = 0;
        for (std::size_t i = 96000; i < y.l.size(); ++i) { ll += y.l[i] * y.l[i]; rr += y.r[i] * y.r[i]; lr += y.l[i] * y.r[i]; fold += std::pow (double (y.l[i]) + y.r[i], 2) / 2; in += 2.0 * x.l[i] * x.l[i]; }
        const double corr = lr / std::sqrt (ll * rr);
        check (corr < 0.5, "Heaven makes a mono sound wide: correlation " + num (corr) + " (John's render -0.01), mono fold " + num (dB (fold / (ll + rr))) + " dB (-2.2), level " + num (dB ((ll + rr) / in)) + " dB");
        const Audio s = play (at (1.0f / 3), x);
        double sl = 0, sr = 0, sx = 0; for (std::size_t i = 96000; i < s.l.size(); ++i) { sl += s.l[i] * s.l[i]; sr += s.r[i] * s.r[i]; sx += s.l[i] * s.r[i]; }
        check (sx / std::sqrt (sl * sr) < 0.99, "Sky is a little wide: correlation " + num (sx / std::sqrt (sl * sr)));
    }
    {
        // Heaven on a deep note: nothing but its harmonics, the shimmer's octaves among them (D-77).
        // John heard a little distortion on a kick; it was the shimmer pitching the sub.
        const double f0 = 47;
        Audio x { std::vector<float> (48000 * 10), {} };
        for (std::size_t i = 0; i < x.l.size(); ++i) x.l[i] = float (0.6 * std::sin (kTwoPi * f0 * double (i) / 48000));
        x.r = x.l;
        // Without the cloud the Axis brings (D-92): its grains in fifths are not harmonics, by
        // John's choice. What is measured here is the shimmer and the ceiling.
        P h = at (1); h.axisCloud = false;
        const Audio y = play (h, x);
        double harm = 0, other = 0;
        for (int f = 1; f <= 2000; ++f)
        {
            double s1 = 0, s2 = 0; const double c = 2 * std::cos (kTwoPi * f / 48000);
            for (std::size_t i = 0; i < 192000; ++i) { const double w = 0.5 - 0.5 * std::cos (kTwoPi * double (i) / 192000), s = y.l[288000 + i] * w + c * s1 - s2; s2 = s1; s1 = s; }
            const double p = s1 * s1 + s2 * s2 - c * s1 * s2, k = f / f0;
            (std::fabs (k - std::round (k)) * f0 < 2.5 ? harm : other) += p;
        }
        check (dB (other / (harm + other)) < -55, "Heaven on a 47 Hz note: what is not its harmonics is " + num (dB (other / (harm + other))) + " dB");
    }
    {
        // A loud note at Heaven is turned down before the ceiling, not cut by it (D-79): only its
        // harmonics come out, as at Land below the ceiling.
        const double f0 = 60;
        Audio x { std::vector<float> (48000 * 6), {} };
        for (std::size_t i = 0; i < x.l.size(); ++i) x.l[i] = float (1.4 * std::sin (kTwoPi * f0 * double (i) / 48000));
        x.r = x.l;
        // The room, the delay and the shimmer turned off where they return, so only a cut could add
        // harmonics (a send can no longer take Heaven's own away, D-136).
        P p = at (1); p.axisCloud = false; p.reverb = { 0, 0, 0 }; p.delay.level = 0; p.shimmer.amount = 0;
        const Audio y = play (p, x);
        double harm = 0, other = 0;
        // The note against its harmonics, each at its own frequency: a cut makes them (John, D-79).
        for (int k = 1; k <= 40; ++k)
        {
            double s1 = 0, s2 = 0; const double c = 2 * std::cos (kTwoPi * f0 * k / 48000);
            for (std::size_t i = 0; i < 96000; ++i) { const double w = 0.5 - 0.5 * std::cos (kTwoPi * double (i) / 96000), s = y.l[144000 + i] * w + c * s1 - s2; s2 = s1; s1 = s; }
            (k == 1 ? harm : other) += s1 * s1 + s2 * s2 - c * s1 * s2;
        }
        check (dB (other / harm) < -50, "a note 3 dB over full at Heaven is not cut: its harmonics are " + num (dB (other / harm)) + " dB under it");
        // Sky is not turned down: there the ease does it.
        P s = at (1.0f / 3); s.send = s.sendLow = s.sendHigh = -1;
        const Audio u = play (s, x);
        double sh = 0, so = 0;
        for (int k = 1; k <= 40; ++k)
        {
            double s1 = 0, s2 = 0; const double c = 2 * std::cos (kTwoPi * f0 * k / 48000);
            for (std::size_t i = 0; i < 96000; ++i) { const double w = 0.5 - 0.5 * std::cos (kTwoPi * double (i) / 96000), v = u.l[144000 + i] * w + c * s1 - s2; s2 = s1; s1 = v; }
            (k == 1 ? sh : so) += s1 * s1 + s2 * s2 - c * s1 * s2;
        }
        check (dB (so / sh) < -50, "nor at Sky, where nothing turns it down first: " + num (dB (so / sh)) + " dB");
        // And one loud enough to reach the ceiling there.
        Audio hot = x; for (auto* v : { &hot.l, &hot.r }) for (float& q : *v) q *= 1.8f;
        const Audio h = play (s, hot);
        double hh = 0, ho = 0, top = 0;
        for (std::size_t i = 144000; i < h.l.size(); ++i) top = std::max (top, double (std::fabs (h.l[i])));
        for (int k = 1; k <= 40; ++k)
        {
            double s1 = 0, s2 = 0; const double c = 2 * std::cos (kTwoPi * f0 * k / 48000);
            for (std::size_t i = 0; i < 96000; ++i) { const double w = 0.5 - 0.5 * std::cos (kTwoPi * double (i) / 96000), v = h.l[144000 + i] * w + c * s1 - s2; s2 = s1; s1 = v; }
            (k == 1 ? hh : ho) += s1 * s1 + s2 * s2 - c * s1 * s2;
        }
        check (dB (ho / hh) < -50 && top > 0.7, "nor a note 8 dB over full at Sky: " + num (dB (ho / hh)) + " dB, peak " + num (top));
        // Moved up while it plays, it is turned down as it is when it starts there.
        px::Chain c; c.prepare (48000.0, 480); P m = at (0); c.setParams (m); c.snapSmoothers();
        // Measured once the rooms have glided there: 1 s, then 2.4 s of growing (D-85).
        Audio z = noise (48000 * 6);
        for (std::size_t i = 0; i < z.l.size(); i += 480) { if (i == 48000) { m.axis = 1; c.setParams (m); } run (c, z.l.data() + i, z.r.data() + i, 480); }
        const Audio w = play (at (1), noise (48000 * 6));
        double a = 0, b = 0; for (std::size_t i = 240000; i < z.l.size(); ++i) { a += double (z.l[i]) * z.l[i]; b += double (w.l[i]) * w.l[i]; }
        check (std::fabs (dB (a / b)) < 1.0, "moved up to Heaven, it is as loud as one begun there (" + num (dB (a / b)) + " dB)");
        // The rooms grow to Heaven's size gliding, not in a step: a step re-tunes the room at once and
        // the tail stutters (John, 2026-12-04, at +60 to +65; D-85). 0 to 1 in 6 s, so 0.4 to 0.8 in 2.4.
        {
            px::Chain g; g.prepare (48000.0, 480); P gp = at (0); g.setParams (gp); g.snapSmoothers();
            std::vector<float> l (480, 0.01f), r (480, 0.01f);
            float was = g.roomSize (0), most = 0; int reached = -1;
            gp.axis = 1; g.setParams (gp);
            for (int k = 0; k < 400; ++k)
            {
                g.process (l.data(), r.data(), 480);
                const float now = g.roomSize (0);
                most = std::max (most, std::fabs (now - was)); was = now;
                if (reached < 0 && now == g.roomSize (1) && std::fabs (now - 0.8f) < 1e-6f) reached = k + 1;
            }
            check (std::fabs (was - 0.8f) < 1e-6f && most <= 480.0f / (6 * 48000) + 1e-6f && reached >= 238 && reached <= 242,
                   "the rooms glide to Heaven's size, " + num (most * 1000) + " thousandths a block at most, there in " + num (reached / 100.0) + " s");
            gp.axis = 0; g.setParams (gp); g.snapSmoothers();
            check (g.roomSize (0) == 0.4f, "and a snap puts them there at once");
        }
    }
    for (bool bands : { false, true })
    {
        // The width it makes from mono is there, in any mode, and with the bands apart too.
        const Audio x = noise (48000, 0.1f, true);
        P p = at (1.0f / 3).onAxis(); if (bands) { p.widthHigh = 0.5f; p.solo = px::Solo::High; }
        P q = p; q.lift = 0;
        check (worst (play (p, x), play (q, x)) > 1e-3, std::string ("Sky makes width from mono, with no Width Mode") + (bands ? ", in the high band by itself" : ""));
    }
    {
        // Hell and Deep Sea (D-99): none above -70, all of it at the bottom, the place's own.
        using D = px::Depths;
        P h = at (-1), m = at (-0.85f), n = at (-0.69f), w = at (-1); w.below.place = px::Place::Underwater;
        check (D::weight (0.69f) == 0 && D::weight (1) == 1 && std::fabs (D::weight (0.85f) - 0.5f) < 1e-5f
               && n.onAxis().below.reso == 0 && h.onAxis().below.reso == 1 && std::fabs (m.onAxis().below.reso - 0.5f) < 1e-5f
               && h.onAxis().below.room == D::hell().room && w.onAxis().below.room == D::deepSea().room && w.onAxis().below.press == D::deepSea().press
               && at (0).onAxis().below.reso == 0 && at (1).onAxis().below.reso == 0,
               "Hell under Underground and Deep Sea under Underwater: from -70, all of it at the bottom, nothing elsewhere");
        // Keep Level (D-87): below, the way down given back by a fixed amount, short of Land.
        using K = px::KeepLevel;
        const auto UG = px::Place::Underground, UW = px::Place::Underwater;
        bool rises = true;
        for (int i = 0; i < 10; ++i) rises = rises && K::kUnderground[i + 1] >= K::kUnderground[i] && K::kUnderwater[i + 1] >= K::kUnderwater[i];
        check (K::db (0, UG) == 0 && K::gain (0, UW) == 1 && K::db (-0.5f, UG) == 0 && K::db (std::nanf (""), UW) == 0 && rises
               && K::db (1, UG) == 6.45f && K::db (2, UW) == 5.9f && std::fabs (K::db (0.55f, UG) - 0.5f * (2.85f + 3.25f)) < 1e-5f,
               "Keep Level: nothing at 0, more each step down, 6.45 and 5.9 dB at the bottom, a straight line between");
        P off = at (-1); off.keepLevel = false;
        check (std::fabs (at (-1).onAxis().keepGain - std::pow (10.0f, (6.45f + px::Depths::kKeepHellDb) / 20)) < 1e-4f && off.onAxis().keepGain == 1
               && at (0.5f).onAxis().keepGain == 1 && at (1).onAxis().keepGain == 1 && at (0).onAxis().keepGain == 1,
               "only below the Axis, and Off is off");
        // Heard: each tenth down, what the table says more than without it, and under Land still.
        const Audio x = noise (72000);
        auto level = [] (const Audio& a) { double e = 0; for (std::size_t i = 24000; i < a.l.size(); ++i) e += double (a.l[i]) * a.l[i] + double (a.r[i]) * a.r[i]; return dB (e / double (2 * (a.l.size() - 24000))); };
        const double land = level (play (at (0), x));
        double most = -1e9, wrong = 0;
        for (auto place : { UG, UW })
            for (int k = 1; k <= 10; ++k)
            {
                P on = at (-k / 10.0f); on.below.place = place;
                P no = on; no.keepLevel = false;
                const double a = level (play (on, x)), b = level (play (no, x));
                most = std::max (most, a - land);
                const double hell = 20 * std::log10 (px::Depths::keep (px::Depths::weight (k / 10.0f), place));
                wrong = std::max (wrong, std::fabs (a - b - double (K::db (k / 10.0f, place)) - hell));
            }
        check (wrong < 0.02 && most < 0, "each tenth down, given back as the table says (within " + num (wrong) + " dB) and never over Land (at most " + num (most) + " dB)");
        // A jump from Land to the bottom: nothing louder than Land on the way, as it rises with below.
        px::Chain c; c.prepare (48000.0, 480); c.setParams (at (0)); c.snapSmoothers();
        Audio y = noise (96000);
        double before = 0, after = 0;
        for (std::size_t i = 0; i < y.l.size(); i += 480)
        {
            if (i == 48000) c.setParams (at (-1));
            run (c, y.l.data() + i, y.r.data() + i, 480);
            double e = 0; for (std::size_t j = i; j < i + 240; ++j) e += double (y.l[j]) * y.l[j] + double (y.r[j]) * y.r[j];
            double& w = i < 48000 ? before : after; w = std::max (w, e);
        }
        check (dB (after) < dB (before) + 0.5, "Land to the bottom at once: no 5 ms louder than Land (" + num (dB (after) - dB (before)) + " dB)");
    }
    {
        // The cloud along the Axis (D-92): John's own shots, none at Land or Sky.
        using px::CloudPlaces;
        auto same = [] (const px::GrainParams& a, const px::GrainParams& b)
        {
            auto near = [] (float u, float v) { return std::fabs (u - v) < 1e-4f; };
            return near (a.mix, b.mix) && near (a.sizeMs, b.sizeMs) && near (a.density, b.density) && near (a.pitch, b.pitch)
                && near (a.spread, b.spread) && near (a.position, b.position) && near (a.panSpread, b.panSpread)
                && near (a.reverse, b.reverse) && near (a.timing, b.timing) && a.scale == b.scale && a.shape == b.shape;
        };
        check (at (0).onAxis().grain.mix == 0 && at (1.0f / 3).onAxis().grain.mix == 0 && at (0.2f).onAxis().grain.mix == 0,
               "no cloud at Land, nor up to Sky");
        bool none = true;
        for (int i = 1; i <= 800; ++i) none = none && at (-float (i) / 1000).onAxis().grain.mix == 0;
        check (none, "nor anywhere below Land down to -80 (John, D-93)");
        check (at (1).onAxis().grain.mix == 1.0f, "Heaven's cloud at full mix (D-93)");
        const px::GrainParams hell = at (-1).onAxis().grain;
        check (hell.pitch == -12.0f && hell.scale == px::GrainScale::octaves, "Hell's cloud an octave down, scattered by octaves");
        check (same (at (2.0f / 3).onAxis().grain, CloudPlaces::space()) && same (at (1).onAxis().grain, CloudPlaces::heaven())
               && same (at (-1).onAxis().grain, CloudPlaces::below()),
               "with the Granular page at its defaults: his Space shot at Space, his Heaven shot at Heaven, Hell's at the bottom");
        const float half = at (0.5f).onAxis().grain.mix, under = at (-0.9f).onAxis().grain.mix;
        check (std::fabs (half - 0.5f * CloudPlaces::space().mix) < 1e-3f && std::fabs (under - 0.5f * CloudPlaces::below().mix) < 1e-3f,
               "half way from Sky to Space, half his Space mix (" + num (half) + "); half Hell's at -90 (" + num (under) + ")");
        // Every step of the way, end to end, its settings move without a jump while it is heard (bar
        // the shape, which turns half way from Space to Heaven). Where it comes in, the place's cloud
        // is there whole at once, under a mix of 0, so that only its mix fades it in (D-99).
        double worstJump = 0; bool silentOnly = true;
        px::GrainParams last = at (-1).onAxis().grain;
        for (int i = -999; i <= 1000; ++i)
        {
            const px::GrainParams g = at (float (i) / 1000).onAxis().grain;
            if (g.mix == 0.0f || last.mix == 0.0f)
            {
                // Only the mix may be off the place's at the edge: nothing else is heard there.
                const bool off = std::fabs (g.mix - last.mix) > 0.005f;
                silentOnly = silentOnly && ! off;
                last = g;
                continue;
            }
            worstJump = std::max ({ worstJump, double (std::fabs (g.mix - last.mix)), double (std::fabs (g.sizeMs - last.sizeMs)) / 480,
                                    double (std::fabs (g.density - last.density)) / 39, double (std::fabs (g.reverse - last.reverse)) });
            last = g;
        }
        check (worstJump < 0.005 && silentOnly, "swept end to end, the cloud's settings never jump while it is heard (at most " + num (worstJump) + " of their range a thousandth)");
        P own = at (1); own.grain.mix = 0.2f; own.grain.sizeMs = 60;
        const px::GrainParams g = own.onAxis().grain;
        check (std::fabs (g.mix - 1.0f) < 1e-4f && std::fabs (g.sizeMs - (20 + (60 - 20) * (CloudPlaces::heaven().sizeMs - 20) / (120 - 20))) < 1e-3f,
               "the cloud as set, placed around the place's (D-136): Heaven's mix is already full; Size 60 ms is " + num (g.sizeMs) + " ms");
        // Below (D-111): the cloud as set is gone by -5, none on the way down to the depths, and there the
        // set mix takes the depths' own cloud the rest of the way to all of it; 0 leaves it as tuned.
        {
            P set = at (0); set.grain.mix = 0.64f;
            bool gone = true; for (int i = 50; i <= 800; ++i) { P q = set; q.axis = -float (i) / 1000; gone = gone && q.onAxis().grain.mix == 0; }
            P q = set; q.axis = -0.025f; const float half = q.onAxis().grain.mix;
            check (gone && std::fabs (half - 0.32f) < 1e-4f, "below Land the cloud as set fades out by -5 and stays out to -80 (half at -2.5: " + num (half) + ")");
            P tuned = at (-1), more = at (-1), all = at (-1); more.grain.mix = 0.5f; all.grain.mix = 1.0f;
            const float m0 = tuned.onAxis().grain.mix, m5 = more.onAxis().grain.mix, m1 = all.onAxis().grain.mix, b = CloudPlaces::below().mix;
            check (std::fabs (m0 - b) < 1e-5f && std::fabs (m5 - (b + 0.5f * (1 - b))) < 1e-5f && m1 == 1.0f,
                   "at the bottom 0 is the cloud as tuned, and the dial adds the rest on top (" + num (m0) + ", " + num (m5) + ", " + num (m1) + ")");
        }
        P off = at (1); off.axisCloud = false;
        check (off.onAxis().grain.mix == 0, "and the switch keeps it out");
        // Heard: at Heaven and at the bottom the cloud adds to the sound, and stays bounded.
        const Audio x = noise (48000 * 6, 0.1f);
        auto power = [] (const Audio& y) { double e = 0; for (std::size_t i = 96000; i < y.l.size(); ++i) e += y.l[i] * y.l[i] + y.r[i] * y.r[i]; return e; };
        const Audio with = play (at (1), x), without = play (off, x);
        double cl = 0, cr = 0, cx = 0;
        for (std::size_t i = 96000; i < with.l.size(); ++i) { cl += with.l[i] * with.l[i]; cr += with.r[i] * with.r[i]; cx += with.l[i] * with.r[i]; }
        const double up = dB (power (with) / power (without));
        check (std::isfinite (up) && up > 0.05 && up < 6, "at Heaven the cloud is heard, " + num (up) + " dB over the rest; correlation " + num (cx / std::sqrt (cl * cr)));
        P down = at (-1), downOff = at (-1); downOff.axisCloud = false;
        const double under2 = dB (power (play (down, x)) / power (play (downOff, x)));
        check (std::isfinite (under2) && under2 > 0.05 && under2 < 6, "at the bottom it is heard, " + num (under2) + " dB over the rest");
        // The Axis through the cloud and its room, by hundredths, measured over six seconds so the
        // grains' own wander averages out: no step (rule 9, D-94).
        const Audio long8 = noise (48000 * 8, 0.1f);
        auto sweep = [&] (int from, int to)
        {
            double was = 0, most = 0; int where = 0;
            for (int i = from; i <= to; ++i)
            {
                const Audio y = play (at (float (i) / 100), long8);
                double e = 0; for (std::size_t k = 96000; k < y.l.size(); ++k) e += double (y.l[k]) * y.l[k] + double (y.r[k]) * y.r[k];
                if (i > from && std::fabs (dB (e) - was) > most) { most = std::fabs (dB (e) - was); where = i; }
                was = dB (e);
            }
            check (most < 1.0, "through the cloud from " + std::to_string (from) + " to " + std::to_string (to) + ": a hundredth is at most " + num (most) + " dB, at " + num (where));
        };
        sweep (-100, -78);
        sweep (32, 100);
        P roomy = at (0); roomy.grain.mix = 0.5f; roomy.grain.room = 1.0f; P dryCloud = roomy; dryCloud.grain.room = 0.0f;
        // What the room adds against the cloud itself: at full, about as loud as what is sent, as
        // the room is for the rest of the sound at a full send.
        auto apart = [] (const Audio& a, const Audio& b)
        { double e = 0; for (std::size_t i = 96000; i < a.l.size(); ++i) e += std::pow (double (a.l[i]) - b.l[i], 2) + std::pow (double (a.r[i]) - b.r[i], 2); return e; };
        const Audio plain = play (at (0), x), withCloud = play (dryCloud, x), withRoom = play (roomy, x);
        const double wash = dB (apart (withRoom, withCloud) / apart (withCloud, plain));
        check (std::isfinite (wash) && std::fabs (wash) < 3, "Grain Room sends the cloud to the room: at full, its room is " + num (wash) + " dB against the cloud");
        const px::GrainParams hr = at (1).onAxis().grain, br = at (-1).onAxis().grain, lr = at (0).onAxis().grain, mr = at (-0.5f).onAxis().grain;
        check (std::fabs (hr.room - 0.6f) < 1e-4f && std::fabs (br.room - 0.5f) < 1e-4f && lr.room == 0 && mr.room == 0,
               "the Axis sends it: " + num (hr.room) + " at Heaven, " + num (br.room) + " at Hell, none at Land or -50");
    }
    {
        // D-133: the Axis brings bass mono in at 120 Hz as it leaves Land, all of it by 10%, either way,
        // while the control is off; set, the control's own, whole.
        const P q = at (0.05f).onAxis(), r = at (-0.05f).onAxis(), h = at (0.5f).onAxis(), d = at (-1).onAxis();
        check (q.bassMonoHz == 120.0f && std::fabs (q.bassMonoAmount - 0.5f) < 1e-6f && std::fabs (r.bassMonoAmount - 0.5f) < 1e-6f
               && h.bassMonoAmount == 1.0f && d.bassMonoAmount == 1.0f && d.bassMonoHz == 120.0f,
               "bass mono with the Axis: half of it at +-5, all of it from +-10 on, at 120 Hz");
        P own = at (0.5f); own.bassMonoHz = 60.0f;
        const P o = own.onAxis();
        check (o.bassMonoHz == 60.0f && o.bassMonoAmount == 1.0f, "a Bass Mono that is set is left as set");
        // The amount in the guard: a 40 Hz tone all in the side, its side at each amount.
        auto sideLeft = [] (float amount)
        {
            px::Guard g; g.prepare (48000.0); g.setGuardMode (px::GuardMode::Off); g.setCeiling (10.0f);
            g.setBassMono (120.0f, amount); g.snapBassMono();
            double in = 0, out = 0;
            for (int i = 0; i < 96000; ++i)
            {
                const float x = 0.3f * float (std::sin (kTwoPi * 40.0 * i / 48000.0));
                float l = x, r = -x; g.process (l, r);
                if (i >= 48000) { in += double (x) * x; out += 0.25 * double (l - r) * (l - r); }
            }
            return dB (out / in);
        };
        const double none = sideLeft (0.0f), half = sideLeft (0.5f), all = sideLeft (1.0f);
        check (std::fabs (none) < 1e-4 && half < -0.5 && half > all + 0.5 && all < -7.0,
               "the guard takes the amount asked of the low side: none " + num (none) + ", half " + num (half) + ", all " + num (all) + " dB at 40 Hz");
        // Back at Land it glides out, and then the input passes to the bit again.
        px::Chain c; c.prepare (48000.0, 480); P p; p.axis = 0.05f; p.axisCloud = false; c.setParams (p); c.snapSmoothers();
        Audio x = noise (48000);
        for (std::size_t i = 0; i < 48000; i += 480) run (c, x.l.data() + i, x.r.data() + i, 480);
        p.axis = 0.0f; c.setParams (p);
        bool back = false;
        for (int k = 0; k < 600 && ! back; ++k)
        {
            Audio y = noise (480); const Audio was = y;
            run (c, y.l.data(), y.r.data(), 480);
            back = true; for (std::size_t i = 0; i < y.l.size(); ++i) back = back && bits (y.l[i]) == bits (was.l[i]) && bits (y.r[i]) == bits (was.r[i]);
        }
        check (back, "and back at Land, once it has glided out, the input to the bit");
    }
    {
        // D-133: Keep Level fills the valley on the way to Hell, and leaves -70 and -100 as they were.
        using D = px::Depths;
        const auto db = [] (float g) { return 20.0 * std::log10 (double (g)); };
        check (D::keep (0.0f, px::Place::Underground) == 1.0f && std::fabs (db (D::keep (1.0f, px::Place::Underground)) - 4.5) < 1e-4
               && std::fabs (db (D::keep (0.6f, px::Place::Underground)) - (0.6 * 4.5 + 5.48)) < 1e-3,
               "Hell's keep: none at -70, 4.5 dB at -100 as before, and the valley filled between (" + num (db (D::keep (0.6f, px::Place::Underground))) + " dB at -88)");
        check (D::keep (0.5f, px::Place::Underwater) == 1.0f && D::keep (1.0f, px::Place::Underwater) == 1.0f, "Deep Sea, which has no valley, none");
    }
    {
        // D-136: the place moves where a control's default lands; its ends stay its ends.
        bool ok = true;
        for (float by : { -0.7f, -0.2f, 0.0f, 0.3f, 0.9f })
            for (float def : { 0.0f, 0.25f, 1.0f })
            {
                const float p = std::clamp (def + by, 0.0f, 2.0f);
                ok = ok && px::placeAt (def, by, def, 0.0f, 2.0f) == p && px::placeAt (2.0f, by, def, 0.0f, 2.0f) == 2.0f
                        && (def == 0.0f || px::placeAt (0.0f, by, def, 0.0f, 2.0f) == 0.0f);
                float was = -1.0f;
                for (int i = 0; i <= 40; ++i) { const float v = px::placeAt (0.05f * float (i), by, def, 0.0f, 2.0f); ok = ok && v >= was; was = v; }
            }
        check (ok && px::placeAt (0.7f, 0.0f, 0.4f, 0.0f, 1.0f) == 0.7f, "placeAt: the default on the place, the ends on the ends, in order, and nothing moved with no place");
        // At Heaven every control the Axis moves reaches both its ends, and at its default it is the place.
        const P def = at (1).onAxis();
        P lo = at (1); lo.width = lo.widthLow = lo.widthHigh = 0.0f; lo.space.a.decay = 0.2f; lo.space.a.size = 0.0f; lo.shaper.attack = -1.0f;
        P hi = at (1); hi.dist = 1.0f; hi.send = 1.0f; hi.space.a.decay = 12.0f; hi.space.a.size = 1.0f; hi.halo.centre = 1.0f; hi.shaper.duck = 1.0f;
        const P l = lo.onAxis(), h = hi.onAxis();
        check (l.width == 0.0f && std::fabs (l.space.a.decay - 0.2f) < 1e-4f && l.space.a.size == 0.0f && l.shaper.attack == -1.0f,
               "at Heaven, Width 0% is mono, and Decay, Size and Attack reach their bottoms (a control whose default is its bottom keeps the place's share)");
        check (h.dist == 1.0f && h.send == 1.0f && std::fabs (h.space.a.decay - 12.0f) < 1e-3f && h.space.a.size == 1.0f && h.halo.centre == 1.0f && h.shaper.duck == 1.0f,
               "and Distance, Send, Decay, Size, Shimmer and Duck their tops");
        check (def.width == 2.0f && std::fabs (def.dist - 0.3f) < 1e-6f && std::fabs (def.send - 0.7f) < 1e-6f && std::fabs (def.space.a.decay - 1.8f * 3.33f) < 1e-3f,
               "at the defaults, Heaven as tuned");
        P mid = at (1); mid.width = 0.5f; mid.send = 0.5f;
        const P m = mid.onAxis();
        check (std::fabs (m.width - 1.0f) < 1e-6f && std::fabs (m.send - 0.85f) < 1e-6f, "in between, in proportion: Width 50% at Heaven is 100%, Send 50% is 85%");
        // Below, the Amount all the way: at -50 an Amount of 50% is 75%, and 100% is 100%.
        P b = at (-0.5f); b.below.amount = 0.5f;
        const float half = b.onAxis().below.amount;
        b.below.amount = 1.0f;
        check (std::fabs (half - 0.75f) < 1e-6f && b.onAxis().below.amount == 1.0f && at (-0.5f).onAxis().below.amount == 0.5f,
               "below, the Amount reaches all of its travel: 50% set is 75% at -50, the default the Axis's 50%");
    }
    std::printf ("%s\n", fails ? "AXIS: FAILED" : "AXIS: all passed");
    return fails ? 1 : 0;
}
