// The shifter: against a plain one worked out here, and against what it promises -
// the pitch, the tone, nothing folding back, no jumps when anything is moved.
#include "engine/shifter.h"
#include "above/distance.h"     // PX_ONE_COPY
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
static void fill (float& f, std::uint32_t bits) { std::memcpy (&f, &bits, sizeof f); }
static std::string num (double v) { return std::to_string (v); }
static double dB (double power) { return 10.0 * std::log10 (std::max (power, 1e-30)); }

PX_ONE_COPY static float run (px::Shifter& s, const float& x) { return s.process (x); }

using V = std::vector<double>;

static px::Shifter made (double rate, int semi, float tone, float blur)
{
    px::Shifter s;
    s.setInterval (semi);
    s.setTone (tone);
    s.setBlur (blur);
    s.prepare (rate);
    return s;
}

static V play (px::Shifter& s, const V& in) { V o; for (double x : in) o.push_back (run (s, float (x))); return o; }

static V sine (double rate, double seconds, double hz, double level = 0.5)
{
    V x;
    for (int i = 0; i < int (rate * seconds); ++i) x.push_back (level * std::sin (kTwoPi * hz * i / rate));
    return x;
}

static V noise (int n, double level = 0.5)
{
    V x;
    std::uint32_t s = 9;
    for (int i = 0; i < n; ++i) { s = s * 1664525u + 1013904223u; x.push_back (level * (double (s >> 8) / 8388608.0 - 1.0)); }
    return x;
}

static double power (const V& x, std::size_t from = 0) { double e = 0; for (std::size_t i = from; i < x.size(); ++i) e += x[i] * x[i]; return e / double (x.size() - from); }
static double worst (const V& a, const V& b, std::size_t from = 0)
{
    double w = a.size() == b.size() ? 0.0 : 1e9;
    for (std::size_t i = from; i < std::min (a.size(), b.size()); ++i) w = std::max (w, std::fabs (a[i] - b[i]));
    return w;
}
static double step (const V& x, std::size_t from) { double w = 0; for (std::size_t i = from + 1; i < x.size(); ++i) w = std::max (w, std::fabs (x[i] - x[i - 1])); return w; }
static double bend (const V& x, std::size_t from) { double w = 0; for (std::size_t i = from + 2; i < x.size(); ++i) w = std::max (w, std::fabs (x[i] - 2 * x[i - 1] + x[i - 2])); return w; }

// The power within 80 Hz of a frequency, over a whole second.
static double near (const V& x, double rate, double hz, std::size_t from)
{
    const int n = int (rate);
    double s = 0;
    for (int d = -80; d <= 80; ++d)
    {
        double re = 0, im = 0;
        const double w = kTwoPi * (hz + d) / rate, cw = std::cos (w), sw = std::sin (w);
        double c = 1, q = 0;
        for (int i = 0; i < n; ++i) { const double v = x[from + std::size_t (i)]; re += v * c; im += v * q; const double t = c * cw - q * sw; q = q * cw + c * sw; c = t; }
        s += 2 * (re * re + im * im) / n / n;
    }
    return s;
}

// Plainly: whole buffers, doubles, a textbook Butterworth, every grain by its formula.
static V plain (double rate, int semi, double tone, double blur, const V& in)
{
    const double r = std::pow (2.0, semi / 12.0), w = kTwoPi * std::min (tone / r, 0.45 * rate) / rate;
    const int fade = int (0.020 * rate), half = int (0.5 * blur * 0.001 * rate + 0.5);
    V x = in;
    for (int i = 0; i < fade && i < int (x.size()); ++i) x[std::size_t (i)] *= double (i) / fade;
    for (double q : { 0.54119610014619, 1.30656296487638 })
    {
        const double a = std::sin (w) / (2 * q), c = std::cos (w), n = 1 + a;
        double x1 = 0, x2 = 0, y1 = 0, y2 = 0;
        for (double& v : x) { const double y = ((1 - c) * (0.5 * v + x1 + 0.5 * x2) + 2 * c * y1 - (1 - a) * y2) / n; x2 = x1; x1 = v; y2 = y1; y1 = y; v = y; }
    }
    for (int k = 0; k < 2; ++k) { double h = 0; for (double& v : x) { h += (v - h) * kTwoPi * 40.0 / rate; v -= h; } }

    auto at = [&x] (int i) { return i < 0 ? 0.0 : x[std::size_t (i)]; };
    V out (x.size(), 0.0);
    for (int i = 0; i < int (x.size()); ++i)
        for (int k : { 0, 1 })
        {
            // Grains start every half; the one before is half way through. The very
            // first two start together.
            const int n = i / half - k, age = n < 0 ? i : i - n * half;
            const double t = double (i % half) / half, win = k == 0 ? 0.5 - 0.5 * std::cos (kTwoPi / 2 * t) : 0.5 + 0.5 * std::cos (kTwoPi / 2 * t);
            const double d = 2.0 + std::max (0.0, (r - 1) * 2 * half) + (1 - r) * age;
            const int whole = int (d);
            if (whole + 2 > i) continue;
            const double f = d - whole, a = at (i - whole + 1), b = at (i - whole), c = at (i - whole - 1), e = at (i - whole - 2);
            out[std::size_t (i)] += win * (b + 0.5 * f * (c - a + f * (2 * a - 5 * b + 4 * c - e + f * (3 * (b - c) + e - a))));
        }
    return out;
}

int main()
{
    const int steps[6] { -12, -5, 5, 7, 12, 19 };

    for (double rate : { 44100.0, 48000.0, 96000.0, 192000.0 })
    {
        const std::string at = " at " + num (rate);
        for (int semi : steps)
            for (float blur : { 40.0f, 90.0f, 200.0f })
            {
                const float tone = blur == 40.0f ? 1000.0f : blur == 90.0f ? 6000.0f : 16000.0f;
                px::Shifter s = made (rate, semi, tone, blur);
                const V in = noise (int (rate * 0.7)), got = play (s, in), want = plain (rate, semi, tone, blur, in);
                V d;
                for (std::size_t i = 0; i < in.size(); ++i) d.push_back (got[i] - want[i]);
                // Where a grain is is kept in float, so at 192 kHz it is less exact.
                const double off = dB (power (d) / power (want));
                check (off < -50.0, "as the plain one, " + std::to_string (semi) + ", " + num (blur) + at + ": " + num (off) + " dB");
            }

        // The pitch.
        for (int semi : steps)
        {
            if (rate > 100000.0) continue;
            px::Shifter s = made (rate, semi, 16000.0f, 90.0f);
            const V y = play (s, sine (rate, 2.0, 997.0));
            const double all = power (V (y.begin() + int (rate), y.begin() + 2 * int (rate))), here = near (y, rate, 997.0 * std::pow (2.0, semi / 12.0), std::size_t (rate));
            check (here > 0.98 * all && all > 0.04, "the pitch, " + std::to_string (semi) + at + ": " + num (here / all));
        }

        // Nothing folds back: what would land over the tone is gone.
        for (int semi : steps)
        {
            const double r = std::pow (2.0, semi / 12.0), hz = std::min (40000.0 / r, 0.46 * rate);
            if (hz * r < 16000.0 * 1.9) continue;
            px::Shifter s = made (rate, semi, 16000.0f, 90.0f);
            const V y = play (s, sine (rate, 0.6, hz));
            check (dB (power (y, y.size() / 2) / 0.125) < -20.0, "nothing folds back, " + std::to_string (semi) + at + ": " + num (dB (power (y, y.size() / 2) / 0.125)));
        }

        // No jump and no bend when anything is moved: the sound by itself makes this much.
        for (int which = 0; which < 4; ++which)
        {
            const int top = which == 3 ? 12 : 19;
            const double own = 0.5 * kTwoPi * 100.0 / rate * std::pow (2.0, top / 12.0);
            px::Shifter s = made (rate, 12, 6000.0f, 90.0f);
            V y;
            const V x = sine (rate, 3.0, 100.0);
            for (std::size_t i = 0; i < x.size(); ++i)
            {
                if (i % std::size_t (rate * 0.071) == 0)
                {
                    const bool up = (i / std::size_t (rate * 0.071)) % 2 == 0;
                    if (which == 0 || which == 3) s.setBlur (up ? 200.0f : 40.0f);
                    if (which == 1) s.setInterval (up ? 19 : -12);
                    if (which == 2) s.setTone (up ? 16000.0f : 3000.0f);
                }
                y.push_back (run (s, float (x[i])));
            }
            const std::size_t from = std::size_t (rate * 0.6);
            check (step (y, from) < 1.1 * own, "no jump, " + std::to_string (which) + at + ": " + num (step (y, from) / own));
            const double curve = own * kTwoPi * 100.0 / rate * std::pow (2.0, top / 12.0);
            check (bend (y, from) < 2.0 * curve + 4.0e-6 * rate / 48000.0, "no bend, " + std::to_string (which) + at + ": " + num (bend (y, from) / curve));
        }
    }

    // A grain keeps its interval, its length and its travel: after a change the first
    // half is as it would have been.
    {
        px::Shifter a = made (48000.0, 12, 6000.0f, 90.0f), b = a;
        const V x = noise (48000);
        V u, v;
        for (std::size_t i = 0; i < x.size(); ++i)
        {
            if (i == 24000) { b.setBlur (200.0f); }
            u.push_back (run (a, float (x[i])));
            v.push_back (run (b, float (x[i])));
        }
        // 2160 a half; 24000 is in the 12th, and the 13th is already settled.
        check (worst (V (u.begin(), u.begin() + 12 * 2160), V (v.begin(), v.begin() + 12 * 2160)) == 0.0 && worst (u, v) > 0.01, "a grain in flight keeps its length");
    }

    // Moved while it runs, the tone and the interval arrive.
    for (int which : { 0, 1 })
    {
        px::Shifter a = made (48000.0, which ? -5 : 12, which ? 6000.0f : 2000.0f, 90.0f), b = made (48000.0, 12, 6000.0f, 90.0f);
        if (which) b.setInterval (-5); else b.setTone (2000.0f);
        const V x = noise (96000), u = play (a, x), v = play (b, x);
        check (worst (u, v, 72000) < 1.0e-4 && power (u, 72000) > 1.0e-4, "moved while it runs, it arrives, " + std::to_string (which) + ": " + num (worst (u, v, 72000) * 1e6) + "e-6");
    }

    // The same every time, with nothing left from before.
    {
        px::Shifter a = made (48000.0, 7, 3000.0f, 120.0f), b = a;
        const V x = noise (30000), first = play (a, x);
        a.restart();
        check (worst (play (a, x), first) == 0.0, "restart begins again");
        a.restart();
        check (power (play (a, V (60000, 0.0))) == 0.0, "with nothing left from before");
        b.setBlur (50.0f); b.setInterval (-5); b.setTone (9000.0f);
        b.restart();
        px::Shifter c = made (48000.0, -5, 9000.0f, 50.0f);
        check (worst (play (b, x), play (c, x)) == 0.0, "and takes its settings at once");
        c.prepare (48000.0);
        px::Shifter d = made (48000.0, -5, 9000.0f, 50.0f);
        check (worst (play (c, x), play (d, x)) == 0.0, "as prepare does");
        px::Shifter e, f = made (48000.0, 12, 6000.0f, 90.0f);
        e.prepare (192000.0);
        e.prepare (48000.0);
        check (worst (play (e, x), play (f, x)) == 0.0, "the defaults, at whatever rate came before");
    }

    // Begun in the middle of a sound, it does not click.
    {
        px::Shifter s = made (48000.0, 12, 6000.0f, 90.0f);
        V x = sine (48000.0, 1.0, 100.0);
        for (double& v : x) v = 0.5 * std::cos (std::asin (v / 0.5));
        const V y = play (s, sine (48000.0, 1.0, 100.0));
        px::Shifter t = made (48000.0, 12, 6000.0f, 90.0f);
        V c;
        for (int i = 0; i < 48000; ++i) c.push_back (0.5 * std::cos (kTwoPi * 100.0 * i / 48000.0));
        check (step (play (t, c), 0) < 1.3 * step (y, 24000), "begun in the middle of a sound");
    }

    // Held to the range; bad numbers.
    {
        struct R { int s; float t, b; int s2; float t2, b2; };
        const V x = noise (30000);
        for (const R r : { R { 99, 1.0e6f, 9000.0f, 19, 16000.0f, 200.0f }, R { -99, -5.0f, -5.0f, -12, 1000.0f, 40.0f } })
        {
            px::Shifter a = made (48000.0, r.s, r.t, r.b), b = made (48000.0, r.s2, r.t2, r.b2);
            check (worst (play (a, x), play (b, x)) == 0.0, "held to the range");
        }
        for (std::uint32_t bits : { 0x7fc00000u, 0xffc00000u, 0x7f800000u, 0xff800000u })
        {
            float bad = 0.0f;
            fill (bad, bits);
            px::Shifter a = made (48000.0, 7, 3000.0f, 120.0f), b = a;
            a.setTone (bad);
            a.setBlur (bad);
            V u, v;
            bool finite = true;
            for (std::size_t i = 0; i < x.size(); ++i)
            {
                float s = float (x[i]), t = s;
                if (i % 70 == 5) { fill (s, bits); t = 0.0f; }
                const float y = run (a, s);
                finite = finite && px::isFinite (y);
                u.push_back (y);
                v.push_back (run (b, t));
            }
            check (finite && worst (u, v) == 0.0, "a bad number is silence, and a bad setting nothing");
        }
        px::Shifter h = made (48000.0, 19, 16000.0f, 200.0f);
        float huge = 0.0f;
        fill (huge, 0x7f61b1e6u);
        bool finite = true;
        for (int i = 0; i < 9600; ++i) { const float y = run (h, (i / 7) % 2 ? huge : -huge); finite = finite && px::isFinite (y); }
        float y = 1.0f;
        for (int i = 0; i < 96000; ++i) { y = run (h, 0.0f); finite = finite && px::isFinite (y); }
        check (finite && std::fabs (y) < 1.0f, "a huge sample is held, and goes");
        bool tiny = false;
        for (int i = 0; i < 96000; ++i) { y = run (h, 0.0f); tiny = tiny || (y != 0.0f && std::fabs (y) < 1.0e-30f); }
        check (! tiny && y == 0.0f, "no denormals");
    }

    if (fails > 0) std::printf ("\n%d failed\n", fails);
    else std::printf ("\nall good\n");
    return fails ? 1 : 0;
}
