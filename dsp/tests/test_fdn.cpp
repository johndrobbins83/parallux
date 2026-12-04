// The delay network: as loud and as long as it says, never running away, no clicks.
#include "engine/fdn.h"
#include <algorithm>
#include <cmath>
#include <complex>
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
// Bad numbers are made from their bits and only passed on by reference (D-29).
static void fill (float& f, std::uint32_t bits) { std::memcpy (&f, &bits, sizeof f); }
static std::string num (double v) { return std::to_string (v); }

using V = std::vector<double>;
using Complex = std::complex<double>;
using Side = px::Fdn::Side;

// One copy of the code for every call: inlined in two places, fast-math may round
// them apart, and two networks could not be compared to the bit.
#if defined (_MSC_VER)
__declspec (noinline)
#else
__attribute__ ((noinline))
#endif
static float run (px::Fdn& f, const float& x) { return f.process (x); }

struct Noise
{
    std::uint32_t s = 1;
    float next() { s = s * 1664525u + 1013904223u; return float (s >> 8) / 8388608.0f - 1.0f; }
};

static void fft (std::vector<Complex>& a, bool back = false)
{
    const std::size_t n = a.size();
    std::vector<Complex> turn (n / 2);
    for (std::size_t i = 0; i < n / 2; ++i) turn[i] = std::polar (1.0, (back ? kTwoPi : -kTwoPi) * double (i) / double (n));
    for (std::size_t i = 1, j = 0; i < n; ++i)
    {
        std::size_t b = n >> 1;
        for (; j & b; b >>= 1) j ^= b;
        j ^= b;
        if (i < j) std::swap (a[i], a[j]);
    }
    for (std::size_t len = 2; len <= n; len *= 2)
    {
        const std::size_t skip = n / len;
        for (std::size_t i = 0; i < n; i += len)
        {
            for (std::size_t j = 0; j < len / 2; ++j)
            {
                const Complex k = turn[j * skip], y = a[i + j + len / 2], u = a[i + j];
                const Complex v (y.real() * k.real() - y.imag() * k.imag(), y.real() * k.imag() + y.imag() * k.real());
                a[i + j] = u + v;
                a[i + j + len / 2] = u - v;
            }
        }
    }
}

static std::vector<Complex> spectrum (const V& x)
{
    std::size_t n = 1;
    while (n < 2 * x.size()) n *= 2;       // at least half of it empty: see fall()
    std::vector<Complex> a (n);
    for (std::size_t i = 0; i < x.size(); ++i) a[i] = x[i];
    fft (a);
    return a;
}

static V impulse (px::Fdn& f, double rate, double seconds)
{
    V x;
    for (int i = 0; i < int (seconds * rate); ++i) x.push_back (run (f, i == 0 ? 1.0f : 0.0f));
    return x;
}

static px::Fdn made (double rate, Side side, float size, float decay, float damp)
{
    px::Fdn f;
    f.prepare (rate, side);
    f.setSize (size);
    f.setDecay (decay);
    f.setDamp (damp);
    f.snap();
    return f;
}

// Mean power from 0 to 20 kHz, in dB: 0 is unit energy.
static double energy (const std::vector<Complex>& a, double rate)
{
    double s = 0.0;
    std::size_t k = 0;
    for (; double (k) * rate / double (a.size()) < 20000.0; ++k) s += std::norm (a[k]);
    return 10.0 * std::log10 (s / double (k));
}

// Seconds to fall 60 dB, read from -5 to -35, of a band with nothing else let in.
// Soft edges, and only the first half read: a filter with no phase rings both
// ways, and what rings before the start comes round at the end.
static V remaining (const std::vector<Complex>& a, double rate, double low, double high)
{
    std::vector<Complex> b (a.size());
    for (std::size_t k = 1; k < a.size() / 2; ++k)
    {
        const double hz = double (k) * rate / double (a.size());
        if (hz >= low && hz <= high) b[k] = a[k] * std::pow (std::sin (0.5 * kTwoPi * (hz - low) / (high - low)), 2.0);
    }
    fft (b, true);
    b.resize (b.size() / 2);
    V rest (b.size() + 1);
    for (std::size_t i = b.size(); i-- > 0;) rest[i] = rest[i + 1] + std::norm (b[i]);
    return rest;
}

static double seconds60 (const V& rest, double rate)
{
    double t5 = -1.0, t35 = -1.0;
    for (std::size_t i = 0; i + 1 < rest.size(); ++i)
    {
        const double d = 10.0 * std::log10 (rest[i] / rest[0] + 1e-30);
        if (t5 < 0 && d < -5.0) t5 = double (i) / rate;
        if (t35 < 0 && d < -35.0) t35 = double (i) / rate;
    }
    return 2.0 * (t35 - t5);
}

static double fall (const std::vector<Complex>& a, double rate, double low, double high)
{
    return seconds60 (remaining (a, rate, low, high), rate);
}

static double dot (const V& a, const V& b)
{
    double s = 0.0;
    for (std::size_t i = 0; i < std::min (a.size(), b.size()); ++i) s += a[i] * b[i];
    return s;
}

static bool prime (int n)
{
    if (n < 2) return false;
    for (int d = 2; d * d <= n; ++d) if (n % d == 0) return false;
    return true;
}

static bool same (px::Fdn& a, px::Fdn& b, int n, float limit = 0.0f)
{
    bool ok = true;
    Noise q;
    for (int i = 0; i < n; ++i)
    {
        const float x = q.next();
        ok = ok && std::fabs (run (a, x) - run (b, x)) <= limit;
    }
    return ok;
}

static void atRate (double rate)
{
    const std::string at = " at " + num (rate);

    // As loud as it says, as long as it says, and the sides unlike each other.
    for (float size : { 0.0f, 0.4f, 1.0f })
        for (float decay : { 0.2f, 1.8f, 6.0f })
            for (float damp : { 1000.0f, 6000.0f, 20000.0f })
            {
                if (decay > 2.0f && (rate > 50000.0 || size < 0.4f)) continue;
                if (rate > 50000.0 && (size > 0.5f || decay > 1.0f) && damp != 6000.0f) continue;
                const std::string how = ", size " + num (size) + ", decay " + num (decay) + ", damp " + num (damp) + at;
                V tail[2];
                for (Side side : { Side::A, Side::B })
                {
                    px::Fdn f = made (rate, side, size, decay, damp);
                    const V x = tail[int (side)] = impulse (f, rate, decay * 1.1 + 0.4);
                    const auto a = spectrum (x);
                    const double e = energy (a, rate);
                    check (std::fabs (e) < 0.35, "unit energy: " + num (e) + how);
                    if (decay < 1.0f) continue;        // too short against its own lines to time
                    const double ratio = fall (a, rate, 100.0, damp * 0.1) / decay;
                    if (damp > 5000.0f)
                        check (std::fabs (ratio - 1.0) < 0.08, "the decay: x" + num (ratio) + how);
                }
                const double c = dot (tail[0], tail[1]) / std::sqrt (dot (tail[0], tail[0]) * dot (tail[1], tail[1]));
                check (std::fabs (c) < 0.05, "the sides have nothing in common: " + num (c) + how);
            }

    // Half as long at the damping frequency. So narrow a band holds only a few of
    // one room's resonances, so this goes by twelve rooms a little apart.
    for (float size : { 0.0f, 0.4f, 1.0f })
        for (float damp : { 1000.0f, 6000.0f })
        {
            if ((rate > 50000.0 && size != 0.4f) || rate > 100000.0) continue;
            V sum;
            for (int k = 0; k < 12; ++k)
            {
                px::Fdn f = made (rate, k % 2 ? Side::B : Side::A, size + (size > 0.5f ? -0.008f : 0.008f) * float (k / 2), 1.8f, damp);
                const V r = remaining (spectrum (impulse (f, rate, 1.5)), rate, damp * 0.97, damp * 1.03);
                if (sum.empty()) sum = r;
                else for (std::size_t i = 0; i < r.size(); ++i) sum[i] += r[i];
            }
            const double half = seconds60 (sum, rate) / 1.8;
            check (std::fabs (half - 0.5) < 0.05, "half as long at the damping frequency: x" + num (half) + ", size " + num (size) + ", damp " + num (damp) + at);
        }

    // Lengths: prime, rising, their own, and as long on average as they should be.
    for (int s = 0; s <= 20; ++s)
    {
        px::Fdn a = made (rate, Side::A, float (s) / 20.0f, 1.8f, 6000.0f), b = made (rate, Side::B, float (s) / 20.0f, 1.8f, 6000.0f);
        bool ok = true;
        double mean[2] { 0.0, 0.0 };
        for (int i = 0; i < px::Fdn::kLines; ++i)
        {
            for (const auto* f : { &a, &b })
            {
                const auto& n = f->lengths();
                ok = ok && prime (n[std::size_t (i)]) && (i == 0 || n[std::size_t (i)] > n[std::size_t (i) - 1]);
                mean[f == &b] += n[std::size_t (i)] / rate / px::Fdn::kLines;
            }
            ok = ok && std::find (b.lengths().begin(), b.lengths().end(), a.lengths()[std::size_t (i)]) == b.lengths().end();
        }
        const double want = 0.015 * std::pow (100.0 / 15.0, s / 20.0);
        check (ok && std::fabs (mean[0] / want - 1.0) < 0.03 && std::fabs (mean[1] / want - 1.05) < 0.03,
               "lengths at size " + num (s / 20.0) + at + ": " + num (mean[0] / want) + ", " + num (mean[1] / want));
    }

    // Every line speaks once, when it should and equally, and nothing comes before.
    for (Side side : { Side::A, Side::B })
    {
        px::Fdn f = made (rate, side, 0.4f, 12.0f, 20000.0f);
        const auto n = f.lengths();
        const V x = impulse (f, rate, 0.1);
        const int reach = int (0.0003 * rate) + 4;
        double first = 0.0, before = 0.0;
        for (int i = 0; i < n[0] - 4; ++i) before = std::max (before, std::fabs (x[std::size_t (i)]));
        bool ok = before == 0.0;
        for (int i = 0; i < px::Fdn::kLines && n[std::size_t (i)] + reach < 2 * n[0]; ++i)
        {
            double s = 0.0;
            for (int k = n[std::size_t (i)] - 4; k <= n[std::size_t (i)] + reach; ++k) s += x[std::size_t (k)];
            if (i == 0) first = std::fabs (s);
            ok = ok && first > 0.0 && std::fabs (std::fabs (s) / first - 1.0) < 0.02;
        }
        check (ok, "each line speaks in its turn" + at);
    }

    // Moving things: no clicks. A 100 Hz sine by itself moves this much a sample.
    const double own = kTwoPi * 100.0 / rate;
    {
        px::Fdn f = made (rate, Side::A, 0.4f, 1.8f, 6000.0f);
        double peak = 0.0, step = 0.0, was = 0.0;
        for (int i = 0; i < int (rate * 4); ++i)
        {
            const int k = i / int (rate * 0.11);
            if (i > int (rate) && i % 64 == 0)
            {
                f.setSize (k % 3 == 0 ? 0.0f : (k % 3 == 1 ? 1.0f : 0.3f));
                f.setDecay (k % 2 == 0 ? 0.5f : 6.0f);
                f.setDamp (k % 5 < 2 ? 1000.0f : 20000.0f);
            }
            const double y = run (f, float (0.5 * std::sin (kTwoPi * 100.0 * i / rate)));
            if (i > int (rate)) { step = std::max (step, std::fabs (y - was)); peak = std::max (peak, std::fabs (y)); }
            was = y;
        }
        check (step < 2.0 * own * peak, "no clicks" + at + ": " + num (step / (own * peak)));
    }

    // Never running away: the worst of everything, moved all the time.
    {
        px::Fdn f = made (rate, Side::B, 1.0f, 12.0f, 20000.0f);
        Noise n, q;
        double in = 0.0, peak = 0.0;
        for (int i = 0; i < int (rate * 3); ++i)
        {
            if (i % 256 == 0) { f.setSize (0.5f + 0.5f * q.next()); f.setDamp (10000.0f + 9000.0f * q.next()); f.setDecay (i % 512 ? 12.0f : 11.0f); }
            peak = std::max (peak, double (std::fabs (run (f, n.next()))));
        }
        for (int i = 0; i < int (rate * 2); ++i) { const double y = run (f, 0.0f); in += y * y; }
        double after = 0.0;
        for (int i = 0; i < int (rate * 6); ++i) (void) run (f, 0.0f);
        for (int i = 0; i < int (rate * 2); ++i) { const double y = run (f, 0.0f); after += y * y; }
        const double fell = 10.0 * std::log10 (after / in);
        check (peak < 12.0 && fell < -32.0 && fell > -60.0, "bounded, and it dies away: " + num (peak) + ", " + num (fell) + " dB in 8 s" + at);
    }
}

int main()
{
    for (double rate : { 44100.0, 48000.0, 96000.0, 192000.0 })
        atRate (rate);

    // As loud at one rate as another, which a measure of each alone could miss.
    // White noise at unit level comes out at unit level.
    {
        px::Fdn f = made (48000.0, Side::A, 0.4f, 1.8f, 6000.0f);
        Noise n;
        double in = 0.0, out = 0.0;
        for (int i = 0; i < 48000 * 20; ++i)
        {
            const double x = n.next(), y = run (f, float (x));
            if (i > 48000 * 4) { in += x * x; out += y * y; }
        }
        const double d = 10.0 * std::log10 (out / in);
        check (d < 0.3 && d > -0.9, "noise is as loud after as before: " + num (d));      // above 20 kHz it is darker
    }

    // The defaults are the plan's.
    {
        px::Fdn a, b = made (48000.0, Side::A, 0.4f, 1.8f, 6000.0f);
        a.prepare (48000.0);
        check (same (a, b, 20000), "the defaults: side A, 40%, 1.8 s, 6 kHz");
    }

    // The lines move: the same impulse later meets them elsewhere. And after a
    // minute they still move as far, no more and no less.
    {
        px::Fdn a = made (48000.0, Side::A, 0.4f, 1.8f, 6000.0f), b = a, c = a;
        for (int i = 0; i < 24000; ++i) (void) run (b, 0.0f);
        const V x = impulse (a, 48000.0, 1.0), y = impulse (b, 48000.0, 1.0);
        const double alike = dot (x, y) / std::sqrt (dot (x, x) * dot (y, y));
        check (alike < 0.97, "the lines move: " + num (alike));
        for (int i = 0; i < 48000 * 60; ++i) (void) run (c, 0.0f);
        const double e = energy (spectrum (impulse (c, 48000.0, 2.4)), 48000.0);
        check (std::fabs (e) < 0.35, "a minute later it is the same room: " + num (e));
    }
    // How far: the first echo of the shortest line, followed for ten seconds.
    for (Side side : { Side::A, Side::B })
    {
        px::Fdn f = made (48000.0, side, 1.0f, 0.2f, 20000.0f);
        double lowest = 1e9, highest = -1e9;
        for (int k = 0; k < 60; ++k)
        {
            V x = impulse (f, 48000.0, 0.17);
            double s = 0.0, m = 0.0;
            for (int i = f.lengths()[0] - 6; i < f.lengths()[0] + 30; ++i) { s += x[std::size_t (i)]; m += x[std::size_t (i)] * i; }
            for (int i = 0; i < 24000; ++i) (void) run (f, 0.0f);
            lowest = std::min (lowest, m / s); highest = std::max (highest, m / s);
        }
        check (std::fabs ((highest - lowest) / 48.0 - 0.30) < 0.02 && std::fabs (lowest - f.lengths()[0]) < 1.0,
               "the taps move 0.15 ms either way: " + num ((highest - lowest) / 48.0) + ", from " + num (lowest - f.lengths()[0]));
    }

    // Each line by itself: where its first echo is, at chosen times, against a
    // circle worked out here. The first five can be told apart at this size
    // on side A, four on side B, whose fifth meets the second round of its first.
    for (double rate : { 48000.0, 96000.0 })
        for (Side side : { Side::A, Side::B })
        {
            const double speeds[] { 0.31, 0.43, 0.59, 0.37, 0.71 };
            px::Fdn f = made (rate, side, 1.0f, 0.2f, 20000.0f);
            double worst = 0.0;
            long long now = 0;
            for (int k = 0; k < 8; ++k)
            {
                const long long sent = now;
                const V x = impulse (f, rate, 0.17);
                now += (long long) x.size();
                for (int i = 0; i < (side == Side::A ? 5 : 4); ++i)
                {
                    const int n = f.lengths()[std::size_t (i)];
                    double s = 0.0, m = 0.0;
                    for (int j = n - 6; j < n + int (0.0003 * rate) + 10; ++j) { s += x[std::size_t (j)]; m += x[std::size_t (j)] * j; }
                    const double moved = 0.15 * (1.0 + std::sin (kTwoPi * (speeds[i] * (side == Side::A ? 1.0 : 1.07) * double (sent + n) / rate + i / 8.0)));
                    worst = std::max (worst, std::fabs ((m / s - n) / rate * 1000.0 - moved));
                }
                for (int i = 0; i < int (rate * 0.9); ++i, ++now) (void) run (f, 0.0f);
            }
            check (worst < 0.015, "each line moves at its own speed: within " + num (worst) + " ms, at " + num (rate));
        }

    // A tone stays a tone: the moving taps add nothing far from it.
    {
        px::Fdn f = made (48000.0, Side::A, 0.4f, 1.8f, 20000.0f);
        V x;
        for (int i = 0; i < 48000 * 2 + 65536; ++i)
        {
            const double y = run (f, float (0.5 * std::sin (kTwoPi * 3000.0 * i / 48000.0)));
            const int k = i - 48000 * 2;
            if (k >= 0) x.push_back (y * std::pow (std::sin (0.5 * kTwoPi * (k + 0.5) / 65536.0), 4.0));
        }
        const auto a = spectrum (x);
        double near = 0.0, far = 0.0;
        for (std::size_t k = 0; k < a.size() / 2; ++k)
            (std::fabs (double (k) * 48000.0 / double (a.size()) - 3000.0) < 200.0 ? near : far) += std::norm (a[k]);
        const double d = 10.0 * std::log10 (far / near);
        check (d < -50.0, "a tone stays a tone: " + num (d) + " dB of anything else");
    }

    // A damping change arrives without a snap.
    {
        px::Fdn a = made (48000.0, Side::A, 0.4f, 1.8f, 20000.0f), b = made (48000.0, Side::A, 0.4f, 1.8f, 1000.0f);
        a.setDamp (1000.0f);
        for (int i = 0; i < 48000 * 2; ++i) { (void) run (a, 0.0f); (void) run (b, 0.0f); }
        check (same (a, b, 20000), "a damping change arrives, to the bit");
    }

    // Nor does a decay change need one.
    {
        px::Fdn a = made (48000.0, Side::A, 0.4f, 1.8f, 6000.0f), b = made (48000.0, Side::A, 0.4f, 5.0f, 6000.0f);
        a.setDecay (5.0f);
        for (int i = 0; i < 48000 * 2; ++i) { (void) run (a, 0.0f); (void) run (b, 0.0f); }
        check (same (a, b, 20000), "a decay change arrives, to the bit");
    }

    // Sizes changed faster than the fade: still no click.
    {
        px::Fdn f = made (48000.0, Side::A, 0.4f, 1.8f, 6000.0f);
        double peak = 0.0, step = 0.0, was = 0.0;
        for (int i = 0; i < 48000 * 3; ++i)
        {
            if (i > 48000 && i % 240 == 0) f.setSize (float ((i / 240) % 5) * 0.25f);
            const double y = run (f, float (0.5 * std::sin (kTwoPi * 100.0 * i / 48000.0)));
            if (i > 48000) { step = std::max (step, std::fabs (y - was)); peak = std::max (peak, std::fabs (y)); }
            was = y;
        }
        check (step < 2.0 * kTwoPi * 100.0 / 48000.0 * peak, "no clicks when the size will not stay still: " + num (step / (kTwoPi * 100.0 / 48000.0 * peak)));
    }

    // Sample rates lower than anyone uses: lengths still differ, and damping above
    // half the rate is damping at half the rate.
    {
        px::Fdn f = made (1000.0, Side::A, 0.0f, 1.8f, 6000.0f);
        bool rising = true;
        for (std::size_t i = 1; i < f.lengths().size(); ++i) rising = rising && f.lengths()[i] > f.lengths()[i - 1];
        check (rising, "no two lines alike at a very low rate");
        px::Fdn a = made (16000.0, Side::A, 0.4f, 1.8f, 20000.0f), b = made (16000.0, Side::A, 0.4f, 1.8f, 8000.0f);
        check (same (a, b, 20000), "damping above half the rate");
    }

    // It does not ring: late in the tail, no delay repeats it.
    for (Side side : { Side::A, Side::B })
        for (float size : { 0.0f, 0.4f, 1.0f })
        {
            px::Fdn f = made (48000.0, side, size, 6.0f, 20000.0f);
            const V x = impulse (f, 48000.0, 3.0);
            const V late (x.begin() + 48000 * 2, x.end());
            auto a = spectrum (late);
            for (auto& v : a) v = std::norm (v);
            fft (a, true);
            double most = 0.0;
            for (std::size_t lag = 100; lag < 9600; ++lag) most = std::max (most, std::fabs (a[lag].real()) / a[0].real());
            check (most < 0.30, "no delay repeats the tail at size " + num (size) + ": " + num (most));
        }

    // A size change is a crossfade of 250 ms (D-85): partway, both are heard.
    {
        px::Fdn f = made (48000.0, Side::A, 0.0f, 0.2f, 20000.0f);
        (void) run (f, 1.0f);
        f.setSize (1.0f);
        const auto next = f.lengths();
        px::Fdn still = made (48000.0, Side::A, 0.0f, 0.2f, 20000.0f);
        (void) run (still, 1.0f);
        const int first = still.lengths()[0], last = still.lengths()[px::Fdn::kLines - 1];
        double moved = 0.0, whole = 0.0;
        for (int i = 1; i < first + 20; ++i) { moved += run (f, 0.0f); whole += run (still, 0.0f); }
        check (next[0] > last && std::fabs (moved / whole) > 0.55 && std::fabs (moved / whole) < 1.1,
               "the old size is still heard as it goes: " + num (moved / whole));
        bool changed = false;
        for (int i = 0; i < 14400; ++i) (void) run (f, 0.0f);
        px::Fdn g = made (48000.0, Side::A, 1.0f, 0.2f, 20000.0f);
        V x = impulse (f, 48000.0, 0.12), y = impulse (g, 48000.0, 0.12);
        double s = 0.0, t = 0.0;
        for (int i = g.lengths()[0] - 6; i < g.lengths()[0] + 30; ++i) { s += x[std::size_t (i)]; t += y[std::size_t (i)]; }
        changed = std::fabs (s / t - 1.0) < 0.05;
        check (changed, "and then it is the new one: " + num (s / t));
    }
    // One that comes during a fade waits for it.
    {
        px::Fdn a = made (48000.0, Side::A, 0.2f, 1.8f, 6000.0f), b = a;
        Noise n;
        for (int i = 0; i < 9600; ++i) { const float x = n.next(); (void) run (a, x); (void) run (b, x); }
        a.setSize (0.8f);
        b.setSize (0.8f);
        double apart = 0.0;
        for (int i = 0; i < 1900; ++i)
        {
            if (i == 900) { a.setSize (0.5f); a.setSize (0.8f); }       // gone and back before it could matter
            const float x = n.next();
            apart = std::max (apart, double (std::fabs (run (a, x) - run (b, x))));
        }
        check (apart == 0.0, "a change during a fade waits: " + num (apart));
    }

    // And left changed: not a bit differs until the fade that is running ends, and
    // then it goes.
    {
        px::Fdn a = made (48000.0, Side::A, 0.2f, 1.8f, 6000.0f), b = a;
        Noise n;
        for (int i = 0; i < 9600; ++i) { const float x = n.next(); (void) run (a, x); (void) run (b, x); }
        a.setSize (0.8f);
        b.setSize (0.8f);
        double before = 0.0, after = 0.0;
        for (int i = 0; i < 16000; ++i)
        {
            if (i == 900) a.setSize (0.5f);
            if (i == 1000) { a.setDecay (3.0f); b.setDecay (3.0f); }
            const float x = n.next();
            const double d = std::fabs (run (a, x) - run (b, x));
            (i < 12000 ? before : after) = std::max (i < 12000 ? before : after, d);
        }
        check (before == 0.0, "a size asked for during a fade changes nothing yet: " + num (before * 1.0e6) + "e-6");
        check (after > 0.01, "and then it does: " + num (after));
    }

    // Reset leaves nothing behind and starts the same every time.
    {
        px::Fdn f = made (48000.0, Side::A, 0.7f, 6.0f, 20000.0f), fresh = f;
        Noise n;
        for (int i = 0; i < 30000; ++i) (void) run (f, n.next());
        f.reset();
        bool silent = true;
        for (int i = 0; i < 20000; ++i) silent = silent && run (f, 0.0f) == 0.0f;
        check (silent, "reset leaves nothing behind");
        f.reset();
        check (same (f, fresh, 20000), "and starts the same every time");
    }
    // Set and then reset, or set before prepare: no ramps left over.
    {
        px::Fdn want = made (48000.0, Side::B, 0.8f, 5.0f, 2000.0f), a, b;
        a.prepare (48000.0, Side::B);
        a.setSize (0.8f); a.setDecay (5.0f); a.setDamp (2000.0f);
        a.reset();
        b.setSize (0.8f); b.setDecay (5.0f); b.setDamp (2000.0f);
        b.prepare (192000.0, Side::A);
        b.prepare (48000.0, Side::B);
        px::Fdn w = want;
        check (same (a, w, 20000), "settings take at once on a reset");
        check (same (b, want, 20000), "and outlive prepare");
    }
    // Out of range is held to the range, and bad settings are ignored.
    {
        px::Fdn a = made (48000.0, Side::A, 5.0f, 99.0f, 1.0e6f), b = made (48000.0, Side::A, 1.0f, 12.0f, 20000.0f);
        check (same (a, b, 20000), "no further than the top");
        px::Fdn c = made (48000.0, Side::A, -5.0f, 0.0f, -10.0f), d = made (48000.0, Side::A, 0.0f, 0.2f, 1000.0f);
        check (same (c, d, 20000), "nor the bottom");
    }
    for (std::uint32_t bits : { 0x7fc00000u, 0xffc00000u, 0x7f800000u, 0xff800000u })
    {
        float bad = 0.0f;
        fill (bad, bits);
        px::Fdn a = made (48000.0, Side::A, 0.6f, 3.0f, 4000.0f), b = a;
        a.setSize (bad);
        a.setDecay (bad);
        a.setDamp (bad);
        a.snap();
        check (same (a, b, 20000), "a bad setting is ignored");
    }

    // Bad numbers are dropped; huge ones are held, and go.
    for (std::uint32_t bits : { 0x7fc00000u, 0xffc00000u, 0x7f800000u, 0xff800000u })
    {
        float bad = 0.0f;
        fill (bad, bits);
        px::Fdn a = made (48000.0, Side::A, 0.4f, 1.8f, 6000.0f), b = a;
        bool ok = true;
        Noise n;
        for (int i = 0; i < 30000; ++i)
        {
            const float x = n.next();
            const float p = i % 100 == 7 ? run (a, bad) : run (a, x), q = run (b, i % 100 == 7 ? 0.0f : x);
            ok = ok && px::isFinite (p) && p == q;
        }
        check (ok, "a bad number is silence");
    }
    for (std::uint32_t bits : { 0x7f61b1e6u, 0xff61b1e6u })       // 3e38 either way
    {
        float huge = 0.0f;
        fill (huge, bits);
        px::Fdn f = made (48000.0, Side::A, 0.4f, 0.2f, 20000.0f);
        bool finite = true;
        for (int i = 0; i < 9600; ++i) { const float y = run (f, huge); finite = finite && px::isFinite (y); }
        float y = 0.0f;
        for (int i = 0; i < 48000 * 3; ++i) { y = run (f, 0.0f); finite = finite && px::isFinite (y); }
        check (finite && std::fabs (y) < 1.0f, "a huge number is held, and goes");
    }

    // Long silence: nothing left to slow the processor down.
    {
        px::Fdn f = made (48000.0, Side::A, 0.4f, 0.2f, 6000.0f);
        Noise n;
        for (int i = 0; i < 9600; ++i) (void) run (f, n.next());
        bool tiny = false;
        float y = 0.0f;
        for (int i = 0; i < 48000 * 6; ++i) { y = run (f, 0.0f); tiny = tiny || (y != 0.0f && std::fabs (y) < 1.0e-30f); }
        check (! tiny && y == 0.0f, "no denormals");
    }

    if (fails > 0) std::printf ("\n%d failed\n", fails);
    else std::printf ("\nall good\n");
    return fails ? 1 : 0;
}
