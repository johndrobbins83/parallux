// Softer attacks, the leak and the breath (D-74): by themselves, and what they promise of
// the places: nothing at 0, only down, a leak that is mono, quiet and bounded.
#include "below/place.h"
#include "below/soft.h"
#include <algorithm>
#include <cmath>
#include <cstdio>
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
struct Noise { std::uint32_t s = 1; float next() { s = s * 1664525u + 1013904223u; return float (s >> 8) / 8388608.0f - 1.0f; } };
using P = px::SubterraneanParams;
PX_ONE_COPY static px::StereoFrame run (px::Subterranean& s, const px::StereoFrame& in) { return s.process (in); }
static P bare() { P p; p.amount = 1; p.cutoff = 300; p.slope = 4; p.reso = 0; p.weight = 0; p.narrow = 0; p.ring = 0; p.warble = 0; p.smear = 0; p.room = 0; p.drive = 0; p.lastHz = 1500; return p; }

int main()
{
    {
        px::Soften s; s.prepare (48000); Noise n;
        bool one = true; for (int i = 0; i < 48000; ++i) one = one && s.gain (n.next(), n.next(), 0.0f) == 1.0f;
        check (one, "at 0 nothing is softened, to the bit");
        bool down = true; double least = 1;
        for (int k = 0; k < 10; ++k) for (int i = 0; i < 24000; ++i) { const float x = i < 12000 ? 0.0f : n.next(); const double g = s.gain (x, 0.5f * x, 1.0f); down = down && g <= 1 && g > 0; least = std::min (least, g); }
        check (down && std::fabs (20 * std::log10 (least) + 10) < 0.2, "a hit out of nothing is held back 10 dB, and no more (" + num (20 * std::log10 (least)) + ")");
        double half = 1; px::Soften h; h.prepare (48000);
        for (int k = 0; k < 10; ++k) for (int i = 0; i < 24000; ++i) half = std::min (half, double (h.gain (i < 12000 ? 0.0f : 1.0f, 0.0f, 0.5f)));
        check (std::fabs (20 * std::log10 (half) + 5) < 0.2, "at a half, 5 (" + num (20 * std::log10 (half)) + ")");
        // What goes on is let go: a steady tone is not held.
        px::Soften t; t.prepare (48000); float g = 0; for (int i = 0; i < 96000; ++i) { const float x = float (std::sin (kTwoPi * 100 * i / 48000)); g = t.gain (x, x, 1.0f); }
        check (g == 1.0f, "a sound that goes on is not held (" + num (g) + ")");
        // Quick to hold, slower to let go.
        px::Soften f; f.prepare (48000); for (int i = 0; i < 48000; ++i) f.gain (0, 0, 1.0f);
        for (int i = 0; i < 96; ++i) g = f.gain (1, 1, 1.0f);
        check (g < 0.35f, "in 2 ms a hit is held (" + num (g) + ")");
        // Alike for either side, for a quiet sound, and at every rate.
        px::Soften a, b, c; a.prepare (48000); b.prepare (48000); c.prepare (48000); bool same = true; double off = 0;
        for (int i = 0; i < 48000; ++i) { const float e = float (std::exp (-double (i % 12000) / 2000)), x = e * n.next(), y = 0.2f * e * n.next(); const float u = a.gain (x, y, 0.5f); same = same && u == b.gain (y, x, 0.5f); off = std::max (off, std::fabs (double (u) - c.gain (0.01f * x, 0.01f * y, 0.5f))); }
        check (same && off < 1e-3, "alike for either side, and a quiet sound as a loud one (" + num (off) + ")");
        double mean[3]; int k = 0;
        for (double rate : { 44100.0, 96000.0, 192000.0 }) { px::Soften z; z.prepare (rate); double sum = 0; for (int i = 0; i < int (2 * rate); ++i) { const double q = std::fmod (i / rate, 0.5); const float x = float (std::exp (-6 * q) * std::sin (kTwoPi * 80 * i / rate)); sum += z.gain (x, x, 0.5f); } mean[k++] = sum / (2 * rate); }
        check (std::fabs (mean[0] - mean[1]) < 0.01 && std::fabs (mean[0] - mean[2]) < 0.01, "and alike at every rate (" + num (mean[0]) + ", " + num (mean[1]) + ", " + num (mean[2]) + ")");
        a.reset(); px::Soften d; d.prepare (48000); same = true; for (int i = 0; i < 24000; ++i) { const float x = n.next(); same = same && a.gain (x, x, 1) == d.gain (x, x, 1); }
        check (same, "after a reset it is as new");
    }
    {
        // The leak is 2 to 4 kHz, so far under the body, and never over what there was.
        auto level = [] (double hz, float part, double body, double src = 0.5)
        {
            px::Leak l; l.prepare (48000); double e = 0;
            for (int i = 0; i < 48000 * 8; ++i) { l.listen (src * std::sin (kTwoPi * hz * i / 48000)); const double y = l.process (body * std::sin (kTwoPi * 80 * i / 48000), part); if (i > 48000 * 6) e += y * y; }
            return dB (e / 96000 / 0.5);
        };
        check (std::fabs (level (2800, 0.01f, 0.5) - 20 * std::log10 (0.005)) < 0.5, "the leak is 40 dB under the body at 0.01 (" + num (level (2800, 0.01f, 0.5)) + ")");
        check (std::fabs (level (2800, 0.01f, 0.05) - level (2800, 0.01f, 0.5) + 20) < 0.5, "and follows it");
        check (std::fabs (level (2800, 0.01f, 0.5, 0.1) - level (2800, 0.01f, 0.5)) < 0.5, "whatever there is of it in the source");
        // Little of it in the source, and a loud body: no more than there was.
        check (level (2800, 1.0f, 0.5, 0.001) < 20 * std::log10 (0.001) + 0.1, "but never more than there was (" + num (level (2800, 1.0f, 0.5, 0.001)) + ")");
        // Its band, as it is when nothing is turned down.
        const double mid = level (2800, 1e9f, 1, 0.01), low = level (500, 1e9f, 1, 0.01), high = level (12000, 1e9f, 1, 0.01);
        check (mid > 20 * std::log10 (0.01) - 7 && low < mid - 35 && high < mid - 12, "its band: " + num (mid) + " at 2.8 kHz, " + num (low) + " at 500 Hz, " + num (high) + " at 12 kHz");
        check (level (2800, 0.0f, 0.5) < -200, "and none at 0");
        for (double rate : { 44100.0, 96000.0, 192000.0 }) { px::Leak l; l.prepare (rate); double e = 0; for (int i = 0; i < int (8 * rate); ++i) { l.listen (0.5 * std::sin (kTwoPi * 2800 * i / rate)); const double y = l.process (0.5 * std::sin (kTwoPi * 80 * i / rate), 0.01f); if (i > 6 * rate) e += y * y; } check (std::fabs (dB (e / (2 * rate) / 0.5) - 20 * std::log10 (0.005)) < 0.5, "and so at " + num (rate)); }
        // Huge, then silent: bounded, and quiet.
        px::Leak l; l.prepare (48000); double most = 0; Noise n; for (int i = 0; i < 48000 * 4; ++i) { l.listen (i < 48000 ? 1e6 * n.next() : 0.0); const double y = l.process (i < 48000 ? 1e6 : 0.0, 1.0f); if (i > 96000) most = std::max (most, std::fabs (y)); }
        check (most < 1e-12, "after a huge sound it is silent (" + num (most) + ")");
        px::Leak a, b; a.prepare (48000); b.prepare (48000); for (int i = 0; i < 9999; ++i) { a.listen (n.next()); a.process (n.next(), 1.0f); }
        a.reset(); bool same = true; for (int i = 0; i < 9999; ++i) { const double x = n.next(); a.listen (x); b.listen (x); same = same && a.process (0.5 * x, 0.1f) == b.process (0.5 * x, 0.1f); }
        check (same, "after a reset it is as new");
    }
    for (double rate : { 44100.0, 96000.0 })
    {
        // Underground with its leak is mono to the bit, from any sound.
        px::Subterranean s; P p = P::underground(); p.amount = 1; p.leak = 1; s.prepare (rate); s.setParams (p); s.snap();
        Noise n; bool same = true; double e = 0; for (int i = 0; i < int (2 * rate); ++i) { const px::StereoFrame y = run (s, { 0.4f * n.next(), 0.4f * n.next() }); same = same && y.left == y.right; e += y.left * y.left; }
        check (same && e > 0, "underground with all of its leak is mono to the bit, at " + num (rate));
        // It is not louder for it.
        double v[2]; int k = 0;
        for (float leak : { 0.0f, 1.0f }) { px::Subterranean q; p.leak = leak; q.prepare (rate); q.setParams (p); q.snap(); Noise m; double sum = 0; for (int i = 0; i < int (4 * rate); ++i) { const float x = 0.4f * m.next(); const auto y = run (q, { x, x }); if (i > int (2 * rate)) sum += y.left * y.left; } v[k++] = dB (sum); }
        check (std::fabs (v[0] - v[1]) < 0.3, "all of it is not louder: " + num (v[1] - v[0]) + " dB");
    }
    {
        // The breath: at 0 the low-pass stands still; at 1 it moves, slowly, and evenly over time.
        auto levels = [] (float breathe, float hz)
        {
            px::Subterranean s; P p = bare(); p.breathe = breathe; p.breatheHz = hz; s.prepare (48000); s.setParams (p); s.snap();
            std::vector<double> o; double e = 0;
            for (int i = 0; i < 48000 * 40; ++i) { const float x = 0.3f * float (std::sin (kTwoPi * 400 * i / 48000)); const auto y = run (s, { x, x }); e += y.left * y.left; if (i % 4800 == 4799) { o.push_back (dB (e / 4800)); e = 0; } }
            return std::vector<double> (o.begin() + 10, o.end());
        };
        auto range = [] (const std::vector<double>& x) { return *std::max_element (x.begin(), x.end()) - *std::min_element (x.begin(), x.end()); };
        auto quick = [] (const std::vector<double>& x) { double m = 0; for (std::size_t i = 1; i < x.size(); ++i) m = std::max (m, std::fabs (x[i] - x[i - 1])); return m; };
        const auto still = levels (0, 0.15f), slow = levels (1, 0.15f), fast = levels (1, 0.6f);
        check (range (still) < 0.01, "at 0 it stands still (" + num (range (still)) + " dB)");
        check (range (slow) > 15 && range (slow) < 60, "at 1 it breathes (" + num (range (slow)) + " dB at 400 Hz over a 300 Hz low-pass)");
        check (quick (fast) > 1.5 * quick (slow), "quicker when it is told to (" + num (quick (slow)) + ", " + num (quick (fast)) + ")");
        // Underwater's own 40%, and all of it.
        const double own = quick (levels (0.4f, 0.15f));
        check (own < 4 && quick (slow) < 6, "and never in a jump (" + num (own) + " at 40%, " + num (quick (slow)) + " at 100)");
    }
    {
        // The slowest breath is told from one a little quicker.
        double off = 0; px::Subterranean s[2];
        for (int k : { 0, 1 }) { P p = bare(); p.breathe = 1; p.breatheHz = k ? 0.04f : 0.02f; s[k].prepare (48000); s[k].setParams (p); s[k].snap(); }
        for (int i = 0; i < 48000 * 4; ++i) { const float x = 0.3f * float (std::sin (kTwoPi * 400 * i / 48000)); off = std::max (off, std::fabs (double (run (s[0], { x, x }).left) - run (s[1], { x, x }).left)); }
        check (off > 1e-3, "the slowest breath is its own (" + num (off) + ")");
    }
    {
        // Moved, nothing clicks.
        struct M { const char* name; float P::* what; float lo, hi; };
        for (const M& m : { M { "soft", &P::soft, 0, 1 }, M { "leak", &P::leak, 0, 1 }, M { "breathe", &P::breathe, 0, 1 }, M { "breathe speed", &P::breatheHz, 0.02f, 1 } })
        {
            P p[2] { P::underwater(), P::underwater() }; for (int k : { 0, 1 }) { p[k].amount = 1; p[k].breathe = 0.5f; p[k].*m.what = k ? m.hi : m.lo; }
            px::Subterranean s; s.prepare (48000); s.setParams (p[0]); s.snap(); double step = 0, a = 0, b = 0;
            for (int i = 0; i < 48000 * 6; ++i) { if (i % 24000 == 0) s.setParams (p[(i / 24000) % 2]); const float x = 0.4f * float (std::sin (kTwoPi * 90 * i / 48000)); const double y = run (s, { x, x }).left; if (i > 60000) step = std::max (step, std::fabs (y - 2 * a + b)); b = a; a = y; }
            check (step < 0.0008, std::string (m.name) + " does not click (" + num (step) + ")");
        }
        // And their settings are held to their range, and go back to nothing at Land.
        for (int place : { 0, 1 })
        {
            P over = place ? P::underwater() : P::underground(), full = over; over.amount = full.amount = 0.5f;
            over.soft = over.leak = over.breathe = over.breatheHz = 9; full.soft = full.leak = full.breathe = full.breatheHz = 1;
            px::Subterranean a, b; a.prepare (48000); b.prepare (48000); a.setParams (over); b.setParams (full); a.snap(); b.snap();
            Noise n; bool same = true; for (int i = 0; i < 48000; ++i) { const px::StereoFrame x { 0.3f * n.next(), 0.3f * n.next() }; const auto u = run (a, x), v = run (b, x); same = same && u.left == v.left && u.right == v.right; }
            check (same, "too much is as much as there is");
            over.soft = over.leak = over.breathe = over.breatheHz = -9; full.soft = full.leak = full.breathe = 0; full.breatheHz = 0.02f;
            a.setParams (over); b.setParams (full); a.reset(); b.reset(); same = true;
            for (int i = 0; i < 48000; ++i) { const px::StereoFrame x { 0.3f * n.next(), 0.3f * n.next() }; const auto u = run (a, x), v = run (b, x); same = same && u.left == v.left && u.right == v.right; }
            check (same, "and too little as little");
        }
    }
    std::printf ("%s\n", fails ? "SOFT: FAILED" : "SOFT: all passed");
    return fails ? 1 : 0;
}
