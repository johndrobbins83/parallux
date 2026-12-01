// Press and Water (D-71) by themselves: Press only holds back, and Water is wide without
// leaning, keeps the sub in the middle, loses nothing in mono, and dies away.
#include "below/press.h"
#include "below/water.h"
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
static double dB (double p) { return 10 * std::log10 (std::max (p, 1e-30)); }
static void fill (float& f, std::uint32_t b) { std::memcpy (&f, &b, sizeof f); }
static std::uint32_t bits (float f) { std::uint32_t u; std::memcpy (&u, &f, sizeof u); return u; }

struct Noise { std::uint32_t s = 1; float next() { s = s * 1664525u + 1013904223u; return float (s >> 8) / 8388608.0f - 1.0f; } };
using P = px::WaterParams;
using W = px::Water;
PX_ONE_COPY static void run (W& w, float& l, float& r, float gate = 1.0f) { w.process (l, r, gate); }
static W made (double rate, const P& p) { W w; w.prepare (rate); w.setParams (p); w.snap(); return w; }
static P place() { return { 0.40f, 0.50f, 0.22f, 0.15f, 2.2f, 0.12f, 3.5f }; }
static P changed (P p, const std::function<void (P&)>& f) { f (p); return p; }
struct Pair { std::vector<float> l, r; };
static Pair tone (double rate, double seconds, double hz, double level = 0.3)
{
    Pair x; for (int i = 0; i < int (rate * seconds); ++i) { x.l.push_back (float (level * std::sin (kTwoPi * hz * i / rate))); x.r.push_back (x.l.back()); } return x;
}
static Pair noise (double rate, double seconds, float level = 0.3f, double on = 1e9, bool mono = false)
{
    Noise n; Pair x; for (int i = 0; i < int (rate * seconds); ++i) { const float a = level * n.next(), b = mono ? a : level * n.next(); x.l.push_back (i < on * rate ? a : 0.0f); x.r.push_back (i < on * rate ? b : 0.0f); } return x;
}
static Pair play (W& w, Pair x) { for (std::size_t i = 0; i < x.l.size(); ++i) run (w, x.l[i], x.r[i]); return x; }
static Pair play (double rate, const P& p, const Pair& x) { W w = made (rate, p); return play (w, x); }
static double worst (const Pair& a, const Pair& b) { double w = 0; for (std::size_t i = 0; i < a.l.size(); ++i) w = std::max ({ w, std::fabs (double (a.l[i]) - b.l[i]), std::fabs (double (a.r[i]) - b.r[i]) }); return w; }
static double top (const Pair& a, double from = 0) { double w = 0; for (std::size_t i = std::size_t (from * double (a.l.size())); i < a.l.size(); ++i) w = std::max ({ w, std::fabs (double (a.l[i])), std::fabs (double (a.r[i])) }); return w; }
static double step (const std::vector<float>& x, std::size_t from) { double m = 0; for (std::size_t i = std::max (from, std::size_t (2)); i < x.size(); ++i) m = std::max (m, std::fabs (double (x[i]) - 2.0 * x[i - 1] + x[i - 2])); return m; }
// How loud and how late a note is, at its own pitch, over one stretch.
static std::pair<double, double> at (const std::vector<float>& x, double rate, double hz, std::size_t a, std::size_t b)
{
    double re = 0, im = 0;
    for (std::size_t i = a; i < b; ++i) { const double h = 0.5 - 0.5 * std::cos (kTwoPi * double (i - a) / double (b - a)); re += h * x[i] * std::cos (kTwoPi * hz * double (i) / rate); im -= h * x[i] * std::sin (kTwoPi * hz * double (i) / rate); }
    return { std::sqrt (re * re + im * im) * 4 / double (b - a), std::atan2 (im, re) };
}

int main()
{
    // Press.
    {
        px::Press p; p.prepare (48000);
        Noise n; bool one = true;
        for (int i = 0; i < 48000; ++i) one = one && p.gain (n.next(), n.next(), 0.0f) == 1.0f;
        check (one, "at 0 the press is out of the way, to the bit");
        bool back = true; double least = 1;
        for (int i = 0; i < 48000; ++i) { const float g = p.gain (n.next(), n.next(), 1.0f); back = back && g <= 1.0f && g > 0.0f; least = std::min (least, double (g)); }
        check (back && least < 0.45, "it only holds back (down to " + num (least) + ")");
        // 6 to 1 from a threshold 10.5 dB under the peak: a steady tone's peak comes down by that.
        px::Press q; q.prepare (48000); double g = 1;
        for (int i = 0; i < 48000; ++i) { const float x = float (0.5 * std::sin (kTwoPi * 100 * i / 48000)); g = q.gain (x, x, 1.0f); }
        check (std::fabs (20 * std::log10 (g) + 0.83 * 10.458) < 0.5, "a steady tone is held down " + num (20 * std::log10 (g)) + " dB");
        // As much for a quiet sound, and alike for either side.
        px::Press a, b, c; a.prepare (48000); b.prepare (48000); c.prepare (48000); double off = 0; bool alike = true;
        for (int i = 0; i < 96000; ++i) { const float x = n.next(), y = 0.2f * n.next(); const float u = a.gain (x, y, 0.6f), v = b.gain (0.01f * x, 0.01f * y, 0.6f), w = c.gain (y, x, 0.6f); off = std::max (off, std::fabs (double (u) - v)); alike = alike && u == w; }
        check (off < 1e-4 && alike, "a quiet sound is pressed as a loud one, and the sides alike (" + num (off) + ")");
        // Fast down, slow up.
        px::Press f; f.prepare (48000);
        for (int i = 0; i < 48000; ++i) f.gain (0.05f, 0.05f, 0.6f);
        float h = 1; for (int i = 0; i < 144; ++i) h = f.gain (1, 1, 0.6f);
        check (h < 0.6f, "in 3 ms a hit is held down to " + num (h));
        for (int i = 0; i < 480; ++i) h = f.gain (0, 0, 0.6f);
        const float soon = h; for (int i = 0; i < 48000; ++i) h = f.gain (0, 0, 0.6f);
        check (soon < 0.75f && h > 0.999f, "and let up slowly (" + num (soon) + " after 10 ms)");
        // Turned to 0 it comes back to exactly 1.
        for (int i = 0; i < 48000; ++i) f.gain (n.next(), n.next(), 1.0f);
        for (int i = 0; i < 96000; ++i) h = f.gain (n.next(), n.next(), 0.0f);
        check (h == 1.0f, "turned off, it arrives at 1");
        px::Press r; r.prepare (48000); f.reset(); bool same = true; Noise n1, n2;
        for (int i = 0; i < 48000; ++i) { const float x = n1.next(), y = n2.next(); same = same && f.gain (x, x, 0.6f) == r.gain (y, y, 0.6f); }
        check (same, "after a reset it is as new");
        // The same at every rate.
        double held[3]; int k = 0;
        for (double rate : { 44100.0, 96000.0, 192000.0 }) { px::Press z; z.prepare (rate); double s = 0; for (int i = 0; i < int (2 * rate); ++i) { const double t = std::fmod (i / rate, 0.5); const float x = float (std::exp (-6 * t) * std::sin (kTwoPi * 60 * i / rate)); const float v = z.gain (x, x, 0.6f); if (i > int (rate)) s += v; } held[k++] = s / rate; }
        check (std::fabs (held[0] - held[1]) < 0.01 && std::fabs (held[0] - held[2]) < 0.01, "and alike at every rate: " + num (held[0]) + ", " + num (held[1]) + ", " + num (held[2]));
    }

    // Nothing at 0, to the bit, whatever the speeds; and back again after it was used.
    for (double rate : { 44100.0, 96000.0 })
    {
        P off; off.chorusHz = 6; off.driftHz = 0.5f; off.vastSeconds = 8;
        W w = made (rate, off);
        const Pair x = noise (rate, 1);
        Pair y = play (w, x); bool same = true;
        for (std::size_t i = 0; i < x.l.size(); ++i) same = same && bits (x.l[i]) == bits (y.l[i]) && bits (x.r[i]) == bits (y.r[i]);
        check (same, "at 0 it is the input, to the bit, at " + num (rate));
        w.setParams (place()); play (w, x); w.setParams (P {}); play (w, noise (rate, 2));
        y = play (w, x); same = true;
        for (std::size_t i = 0; i < x.l.size(); ++i) same = same && bits (x.l[i]) == bits (y.l[i]) && bits (x.r[i]) == bits (y.r[i]);
        check (same && ! w.ringing(), "turned off again it is the input, and not ringing");
        w.setParams (place());
        Pair none = play (w, noise (rate, 1, 0.0f));
        check (top (none) < 1e-7, "and nothing old is in it when it is turned on (" + num (top (none)) + ")");
    }

    // Wide and drift are in the side alone.
    {
        const Pair x = noise (48000, 3);
        const P p = changed (place(), [] (P& q) { q.chorus = 0; q.vast = 0; });
        const Pair y = play (48000, p, x);
        double d = 0; for (std::size_t i = 0; i < x.l.size(); ++i) d = std::max (d, std::fabs ((double (y.l[i]) + y.r[i]) - (double (x.l[i]) + x.r[i])));
        check (d < 1e-6 && worst (x, y) > 0.05, "in mono, what is wide and drifts is not there (" + num (d) + ")");
        // No delay to the sound: the first sample in is in the first out.
        Pair one = tone (48000, 0.1, 0); one.l[0] = one.r[0] = 0.5f;
        check (play (48000, place(), one).l[0] > 0.3f, "and the sound is not delayed");
    }

    // It leans nowhere: over two minutes of noise, level and timing even out, and neither goes far.
    {
        const P p = changed (place(), [] (P& q) { q.vast = 0; });
        double level = 0, timing = 0, most = 0; int n = 0;
        W w = made (48000, p);
        // Notes one after another, as a track has them, a second each.
        double phase = 0; Noise r;
        for (int k = 0; k < 120; ++k)
        {
            const double hz = 90 * std::pow (2.0, 1.4 * (0.5 + 0.5 * double (r.next())));
            Pair x; for (int i = 0; i < 48000; ++i) { phase += hz / 48000; x.l.push_back (float (0.3 * std::sin (kTwoPi * phase))); x.r.push_back (x.l.back()); }
            const Pair y = play (w, x);
            const auto a = at (y.l, 48000, hz, 24000, 48000), b = at (y.r, 48000, hz, 24000, 48000);
            const double t = std::remainder (a.second - b.second, kTwoPi) * 360 / kTwoPi;
            level += 20 * std::log10 (a.first / b.first); timing += t; most = std::max (most, std::fabs (t)); ++n;
        }
        check (std::fabs (level / n) < 1.5 && std::fabs (timing / n) < 8, "120 notes lean nowhere: " + num (level / n) + " dB, " + num (timing / n) + " degrees, at most " + num (most));
        check (most > 10, "and each is somewhere");
    }

    // The sub stays in the middle, and the rest does not.
    {
        const P p = changed (place(), [] (P& q) { q.wide = 1; q.drift = 1; q.vast = 0; q.chorus = 0; });
        auto side = [&] (double hz) { const Pair y = play (48000, p, tone (48000, 6, hz)); double s = 0, m = 0; for (std::size_t i = 48000; i < y.l.size(); ++i) { s += std::pow (double (y.l[i]) - y.r[i], 2); m += std::pow (double (y.l[i]) + y.r[i], 2); } return dB (s / m); };
        const double low = side (25), high = side (200);
        check (low < -12 && high > -8, "everything up, the side of 25 Hz is at " + num (low) + " dB, of 200 Hz at " + num (high));
    }

    // Chorus: a few cents, each side its own way, and as loud as it was.
    for (float hz : { 0.5f, 2.2f, 6.0f })
    {
        const P p = changed (P {}, [hz] (P& q) { q.chorus = 1; q.chorusHz = hz; });
        const Pair x = noise (48000, 8), y = play (48000, p, x);
        double a = 0, b = 0; for (std::size_t i = 48000; i < x.l.size(); ++i) { a += x.l[i] * x.l[i] + x.r[i] * x.r[i]; b += y.l[i] * y.l[i] + y.r[i] * y.r[i]; }
        check (std::fabs (dB (b / a)) < 0.6, "chorus at " + num (hz) + " a second is not a volume: " + num (dB (b / a)) + " dB");
        check (worst (x, y) > 0.05, "and is heard");
    }

    // Vast: late by 35 ms, as long as it says, and gone when it is turned off.
    for (float seconds : { 1.0f, 3.5f, 8.0f })
    {
        const P p = changed (P {}, [seconds] (P& q) { q.vast = 1; q.vastSeconds = seconds; });
        const Pair y = play (48000, p, noise (48000, 1.0 + 1.2 * seconds, 0.3f, 1.0));
        auto e = [&] (double t) { double s = 0; for (int i = int (t * 48000); i < int ((t + 0.1 * seconds) * 48000); ++i) s += y.l[std::size_t (i)] * y.l[std::size_t (i)]; return dB (s); };
        // Darker than it is long: at least as quick as it says, and not twice as quick.
        const double fell = e (1.0 + 0.15 * seconds) - e (1.0 + 0.75 * seconds);
        check (fell > 30 && fell < 80, "a vast of " + num (seconds) + " s falls " + num (fell) + " dB in six tenths of it");
    }
    {
        Pair one = tone (48000, 1, 0); one.l[0] = one.r[0] = 0.5f;
        const Pair y = play (48000, changed (P {}, [] (P& q) { q.vast = 1; }), one);
        double early = 0; for (int i = 1; i < 1680; ++i) early = std::max (early, std::fabs (double (y.l[std::size_t (i)])));
        check (early == 0 && top (y, 0.05) > 1e-4, "the vast is 35 ms late");
        double lr = 0, ll = 0, rr = 0; const Pair z = play (48000, changed (P {}, [] (P& q) { q.vast = 1; }), noise (48000, 4, 0.3f, 1.0, true));
        for (std::size_t i = 60000; i < z.l.size(); ++i) { ll += z.l[i] * z.l[i]; rr += z.r[i] * z.r[i]; lr += z.l[i] * z.r[i]; }
        check (std::fabs (lr / std::sqrt (ll * rr)) < 0.3 && std::fabs (dB (ll / rr)) < 2, "its two sides have little in common (" + num (lr / std::sqrt (ll * rr)) + ") and are as loud (" + num (dB (ll / rr)) + " dB)");
        W w = made (48000, place()); play (w, noise (48000, 1)); w.setParams (P {});
        int rest = -1; for (int i = 0; i < 48000 * 10 && rest < 0; ++i) { float l = 0, r = 0; run (w, l, r); if (! w.ringing()) rest = i; }
        check (rest > 0 && rest < 2.5 * 48000, "turned off, it rests after " + num (rest / 48000.0) + " s");
    }

    // Moving, nothing clicks.
    {
        struct M { const char* name; std::function<void (P&)> a, b; };
        const std::vector<M> moves { { "wide", [] (P& p) { p.wide = 0; }, [] (P& p) { p.wide = 1; } }, { "chorus", [] (P& p) { p.chorus = 0; }, [] (P& p) { p.chorus = 1; } }, { "vast", [] (P& p) { p.vast = 0; }, [] (P& p) { p.vast = 1; } },
                                     { "drift", [] (P& p) { p.drift = 0; }, [] (P& p) { p.drift = 1; } }, { "chorus speed", [] (P& p) { p.chorusHz = 0.1f; }, [] (P& p) { p.chorusHz = 6; } }, { "drift speed", [] (P& p) { p.driftHz = 0.02f; }, [] (P& p) { p.driftHz = 0.5f; } },
                                     { "vast length", [] (P& p) { p.vastSeconds = 0.5f; }, [] (P& p) { p.vastSeconds = 8; } }, { "all", [] (P& p) { p = P {}; }, [] (P&) {} } };
        for (const auto& m : moves)
        {
            const P ab[2] { changed (place(), m.a), changed (place(), m.b) };
            const Pair x = tone (48000, 6, 90);
            double still = 0; for (const P& p : ab) still = std::max (still, step (play (48000, p, x).l, 60000));
            W w = made (48000, ab[0]); Pair y = x;
            for (std::size_t i = 0; i < y.l.size(); ++i) { if (i % 24000 == 0) w.setParams (ab[(i / 24000) % 2]); run (w, y.l[i], y.r[i]); }
            check (step (y.l, 60000) < 6 * still + 1e-4, std::string (m.name) + " does not click (" + num (step (y.l, 60000)) + ", still " + num (still) + ")");
        }
    }

    // The worst there can be, and then silence.
    for (double rate : { 44100.0, 48000.0, 96000.0, 192000.0 })
    {
        const P p { 1, 1, 1, 1, 6, 0.5f, 8 };
        const Pair y = play (rate, p, noise (rate, 5, 1.0f, 2.0));
        check (top (y) < 12, "everything up at " + num (rate) + " peaks at " + num (top (y)));
        W w = made (rate, changed (p, [] (P& q) { q.vastSeconds = 0.5f; })); const Pair z = play (w, noise (rate, 6, 1.0f, 1.0));
        check (top (z, 0.9) < 1e-6, "and dies away (" + num (top (z, 0.9)) + ")");
    }

    // Settings: held to their range, bad ones leave it as it was; a reset is as new.
    {
        float inf, nan; fill (inf, 0x7f800000u); fill (nan, 0x7fc00000u);
        const Pair x = noise (48000, 1);
        W a = made (48000, place()), b = made (48000, place());
        for (float bad : { inf, nan }) b.setParams ({ bad, bad, bad, bad, bad, bad, bad });
        check (worst (play (a, x), play (b, x)) == 0, "a bad setting leaves it as it was");
        const P least { -5, -5, -5, -5, -5, -5, -5 }, lo { 0, 0, 0, 0, 0.1f, 0.02f, 0.5f }, most { 50, 50, 50, 50, 50, 50, 50 }, hi { 1, 1, 1, 1, 6, 0.5f, 8 };
        check (worst (play (48000, least, x), play (48000, lo, x)) == 0 && worst (play (48000, most, x), play (48000, hi, x)) == 0, "held to its range");
        P slow = place(), slower = place(); slow.chorusHz = 0.1f; slow.driftHz = 0.02f; slow.vastSeconds = 0.5f; slower.chorusHz = slower.driftHz = slower.vastSeconds = -1;
        check (worst (play (48000, slow, x), play (48000, slower, x)) == 0, "and its speeds to their least");
        a.reset(); b = made (48000, place());
        check (worst (play (a, x), play (b, x)) == 0, "after a reset it is as new");
        for (const auto& m : { std::function<void (P&, float)> ([] (P& p, float k) { p.chorusHz = 0.1f * k; }), std::function<void (P&, float)> ([] (P& p, float k) { p.driftHz = 0.02f * k; }), std::function<void (P&, float)> ([] (P& p, float k) { p.vastSeconds = 0.5f * k; }) })
        {
            P one = place(), next = place(); m (one, 1.0f); m (next, 1.4f);
            check (worst (play (48000, one, x), play (48000, next, x)) > 1e-3, "and their least is told from a little more");
        }
        // Gated, it is fed nothing.
        W g = made (48000, changed (place(), [] (P& q) { q.chorus = 0; })); Pair y = x; for (std::size_t i = 0; i < y.l.size(); ++i) run (g, y.l[i], y.r[i], 0.0f);
        check (worst (x, y) == 0, "with the gate shut nothing is fed");
    }

    std::printf ("%s\n", fails ? "WATER: FAILED" : "WATER: all passed");
    return fails ? 1 : 0;
}
