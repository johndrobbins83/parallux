// The shifter that stays in tune: in cents, since in Hz it was not held to enough
// (D-63), against a plain one with a plain Fourier sum, and what it promises.
#include "engine/harmonic.h"
#include "above/distance.h"     // PX_ONE_COPY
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
static void fill (float& f, std::uint32_t bits) { std::memcpy (&f, &bits, sizeof f); }
static std::string num (double v) { return std::to_string (v); }
static double dB (double power) { return 10.0 * std::log10 (std::max (power, 1e-30)); }
static double midi (int n) { return 440.0 * std::pow (2.0, (n - 69) / 12.0); }

using H = px::Harmonic;
using V = std::vector<double>;
PX_ONE_COPY static float run (H& h, const float& x) { return h.process (x); }

static H made (double rate, int semi, float tone = 16000.0f, double offset = 0.0)
{
    H h;
    h.setInterval (semi);
    h.setTone (tone);
    h.prepare (rate, offset);
    return h;
}
static V play (H& h, const V& in) { V o; o.reserve (in.size()); for (double x : in) o.push_back (run (h, float (x))); return o; }
static V tones (double rate, double seconds, const std::vector<double>& hz, double level = 0.3)
{
    V x (std::size_t (rate * seconds));
    for (std::size_t i = 0; i < x.size(); ++i) for (double f : hz) x[i] += level * std::sin (kTwoPi * f * double (i) / rate);
    return x;
}
static V noise (int n, double level = 0.3)
{
    V x;
    std::uint32_t s = 9;
    for (int i = 0; i < n; ++i) { s = s * 1664525u + 1013904223u; x.push_back (level * (double (s >> 8) / 8388608.0 - 1.0)); }
    return x;
}
static double mean (const V& x, std::size_t from = 0) { double e = 0; for (std::size_t i = from; i < x.size(); ++i) e += x[i] * x[i]; return e / double (x.size() - from); }
static double worst (const V& a, const V& b) { double w = a.size() == b.size() ? 0.0 : 1e9; for (std::size_t i = 0; i < std::min (a.size(), b.size()); ++i) w = std::max (w, std::fabs (a[i] - b[i])); return w; }

// Power of every bin of the last 65536 samples at 48 kHz or under, Hann.
static V spectrum (const V& y, double rate, double& perBin)
{
    const int skip = rate > 150000 ? 4 : rate > 70000 ? 2 : 1, n = 65536;
    std::vector<std::complex<double>> a;
    for (int i = 0; i < n; ++i) a.push_back (y[y.size() - std::size_t ((n - i) * skip)] * (0.5 - 0.5 * std::cos (kTwoPi * i / n)));
    for (int i = 1, j = 0; i < n; ++i) { int b = n >> 1; for (; j & b; b >>= 1) j ^= b; j ^= b; if (i < j) std::swap (a[std::size_t (i)], a[std::size_t (j)]); }
    for (int len = 2; len <= n; len *= 2)
        for (int k = 0; k < len / 2; ++k)
        {
            const auto w = std::polar (1.0, -kTwoPi * k / len);
            for (int i = k; i < n; i += len) { const auto u = a[std::size_t (i)], v = a[std::size_t (i + len / 2)] * w; a[std::size_t (i)] = u + v; a[std::size_t (i + len / 2)] = u - v; }
        }
    V p;
    for (int i = 0; i < n / 2; ++i) p.push_back (std::norm (a[std::size_t (i)]));
    perBin = rate / skip / n;
    return p;
}
// Cents from where its strongest line near there should be.
static double off (const V& p, double perBin, double hz)
{
    std::size_t m = std::size_t (hz * 0.9 / perBin);
    for (std::size_t i = m; i < std::size_t (hz * 1.1 / perBin); ++i) if (p[i] > p[m]) m = i;
    const double l = std::log (p[m - 1] + 1e-30), c = std::log (p[m] + 1e-30), r = std::log (p[m + 1] + 1e-30);
    return 1200.0 * std::log2 ((double (m) + 0.5 * (l - r) / (l - 2 * c + r)) * perBin / hz);
}
static double share (const V& p, double perBin, const std::vector<double>& hz, double cents)
{
    double all = 0, hit = 0;
    for (std::size_t i = std::size_t (30 / perBin); i < p.size(); ++i)
    {
        all += p[i];
        for (double f : hz) if (double (i) > f * std::pow (2.0, -cents / 1200) / perBin - 3 && double (i) < f * std::pow (2.0, cents / 1200) / perBin + 3) { hit += p[i]; break; }
    }
    return hit / all;
}

// Plainly: a Fourier sum as it is written, at every look, in doubles.
static V plain (int semi, double tone, const V& in)
{
    const int N = 4096, hop = N / 4, M = N / 2;
    const double ratio = std::pow (2.0, semi / 12.0), rate = 48000.0;
    std::vector<std::complex<double>> turn;
    for (int i = 0; i < N; ++i) turn.push_back (std::polar (1.0, -kTwoPi * i / N));
    V out (in.size() + std::size_t (2 * N), 0.0), phase (std::size_t (M + 1), 0.0);
    std::vector<std::complex<double>> was (std::size_t (M + 1));
    for (int end = hop; end <= int (in.size()); end += hop)
    {
        std::vector<std::complex<double>> a (std::size_t (M + 1)), b (std::size_t (M + 1));
        V x;
        for (int i = 0; i < N; ++i) x.push_back ((end - N + i >= 0 ? in[std::size_t (end - N + i)] : 0.0) * (0.5 - 0.5 * std::cos (kTwoPi * i / N)));
        double most = 0;
        for (int k = 0; k <= M; ++k)
        {
            for (int i = 0; i < N; ++i) a[std::size_t (k)] += x[std::size_t (i)] * turn[std::size_t ((long long) k * i % N)];
            most = std::max (most, std::norm (a[std::size_t (k)]));
        }
        auto p = [&a] (int k) { return std::norm (a[std::size_t (k)]); };
        std::vector<int> peaks;
        if (most < 1e-8) std::fill (phase.begin(), phase.end(), 0.0);
        for (int k = most < 1e-8 ? M : 2; k < M - 2; ++k) if (p (k) > most * 1e-12 + 1e-30 && p (k) > p (k - 1) && p (k) >= p (k + 1) && p (k) > p (k - 2) && p (k) >= p (k + 2)) peaks.push_back (k);
        V next = phase;
        std::vector<int> away (std::size_t (M + 1), N);
        int from = 1;
        for (std::size_t n = 0; n < peaks.size(); ++n)
        {
            const int k = peaks[n];
            int to = M;
            if (n + 1 < peaks.size()) { to = k; for (int i = k; i <= peaks[n + 1]; ++i) if (p (i) < p (to)) to = i; }
            double d = std::arg (a[std::size_t (k)]) - std::arg (was[std::size_t (k)]) - kTwoPi * k * hop / N;
            d -= kTwoPi * std::floor (d / kTwoPi + 0.5);
            // New: from the shape of the peak, and from where it is.
            const bool fresh = std::norm (was[std::size_t (k)]) < 1e-6 * p (k);
            const double la = std::log (p (k - 1) + 1e-30), lb = std::log (p (k) + 1e-30), lc = std::log (p (k + 1) + 1e-30);
            const double shape = la - 2 * lb + lc < 0 ? std::max (-0.5, std::min (0.5, 0.5 * (la - lc) / (la - 2 * lb + lc))) : 0.0;
            const double f = k + (fresh ? shape : d * N / (kTwoPi * hop)), g = f * ratio, hz = g * rate / N;
            const int shift = int (std::floor (g + 0.5) - std::floor (f + 0.5)), o = k + shift;
            if (o > 1 && o < M - 1 && hz > 40)
            {
                const double q = fresh ? std::arg (a[std::size_t (k)]) : phase[std::size_t (o)] + kTwoPi * g * hop / N;
                const auto z = std::polar (1 / std::sqrt (1 + std::pow (hz / tone, 8)), q - std::arg (a[std::size_t (k)]));
                for (int i = from; i < to; ++i) if (i + shift >= 1 && i + shift < M) { const std::size_t at = std::size_t (i + shift); b[at] += a[std::size_t (i)] * z; if (std::abs (i + shift - o) <= away[at]) { away[at] = std::abs (i + shift - o); next[at] = q; } }
            }
            from = to;
        }
        phase = next;
        was = a;
        if (most < 1e-8) std::fill (was.begin(), was.end(), std::complex<double>());
        for (int i = 0; i < N; ++i)
        {
            double v = 0;
            for (int k = 1; k < M; ++k) { const auto w = turn[std::size_t ((long long) k * i % N)]; v += 2 * (b[std::size_t (k)].real() * w.real() + b[std::size_t (k)].imag() * w.imag()); }
            // What is looked at now is heard from the next sample on.
            out[std::size_t (end + i)] += v / N * (0.5 - 0.5 * std::cos (kTwoPi * i / N)) / 1.5;
        }
    }
    out.resize (in.size());
    return out;
}

int main()
{
    const int steps[6] { -12, -5, 5, 7, 12, 19 };

    // In tune: under a cent, and all of it there, on single notes and on a chord.
    for (double rate : { 44100.0, 48000.0, 96000.0, 192000.0 })
        for (int semi : steps)
        {
            double most = 0, least = 1, low = 1e9, high = -1e9;
            for (int note : { 45, 52, 58, 63, 69, 74, 81 })
            {
                H h = made (rate, semi);
                const V y = play (h, tones (rate, 1.9, { midi (note) }));
                double bin = 0;
                const V p = spectrum (y, rate, bin);
                const double hz = midi (note) * std::pow (2.0, semi / 12.0);
                most = std::max (most, std::fabs (off (p, bin, hz)));
                least = std::min (least, share (p, bin, { hz }, 10.0));
                const double level = dB (mean (y, y.size() / 2) / 0.045);
                low = std::min (low, level);
                high = std::max (high, level);
            }
            check (most < 1.0 && least > 0.99, "in tune, " + std::to_string (semi) + " at " + num (rate) + ": off by " + num (most) + " cents at most, " + num (least * 100) + "% there");
            // A partial between two bins is shifted by whole ones, so it is a little less.
            check (low > -3.5 && high < 0.3, "and as loud, " + std::to_string (semi) + " at " + num (rate) + ": " + num (low) + " to " + num (high) + " dB");

            std::vector<double> in, want;
            for (int note : { 60, 64, 67 }) for (int k = 1; k <= 4; ++k) { in.push_back (midi (note) * k); want.push_back (midi (note) * k * std::pow (2.0, semi / 12.0)); }
            H h = made (rate, semi);
            const V y = play (h, tones (rate, 1.9, in, 0.05));
            double bin = 0;
            const V p = spectrum (y, rate, bin);
            check (share (p, bin, want, 10.0) > 0.98, "a chord too, " + std::to_string (semi) + " at " + num (rate) + ": " + num (share (p, bin, want, 10.0) * 100) + "%");
        }

    // The plain one, on notes: on noise, which peak is which hangs by a hair.
    for (int semi : steps)
    {
        const float tone = semi < 0 ? 3000.0f : 16000.0f;
        H h = made (48000.0, semi, tone);
        const V in = tones (48000.0, 0.5, { 261.63, 329.63, 392.0, 1318.5 }, 0.1), got = play (h, in), want = plain (semi, tone, in);
        V d;
        for (std::size_t i = 0; i < in.size(); ++i) d.push_back (got[i] - want[i]);
        check (dB (mean (d) / mean (want)) < -80.0 && mean (want) > 1e-4, "as the plain one, " + std::to_string (semi) + ": " + num (dB (mean (d) / mean (want))) + " dB");
    }

    for (double rate : { 44100.0, 48000.0, 96000.0, 192000.0 })
    {
        const std::string at = " at " + num (rate);

        // The tone, 24 dB an octave, 3 down where it says.
        for (float tone : { 1000.0f, 4000.0f, 12000.0f })
            for (double times : { 0.5, 1.0, 1.3 })
            {
                // On the middle of a bin, where the level is exact.
                const double base = rate > 150000 ? rate / 4 : rate > 70000 ? rate / 2 : rate, hz = 2 * std::floor (tone * times / 2 * 4096 / base) * base / 4096;
                H h = made (rate, 12, tone);
                const V y = play (h, tones (rate, 1.0, { hz / 2 }));
                const double want = -10 * std::log10 (1 + std::pow (hz / tone, 8)), got = dB (mean (y, y.size() / 2) / 0.045);
                check (std::fabs (got - want) < 0.1, "tone " + num (tone) + ", " + num (hz) + at + ": " + num (got) + ", wanted " + num (want));
            }

        // Nothing folds: what is over 20 kHz, or would land over the top, is not heard.
        for (double hz : { 13000.0, 15500.0 })
        {
            H h = made (rate, 19);
            const V y = play (h, tones (rate, 0.6, { hz }));
            check (dB (mean (y, y.size() / 2) / 0.045) < -60.0, "nothing folds, " + num (hz) + " up a twelfth" + at + ": " + num (dB (mean (y, y.size() / 2) / 0.045)));
        }
        if (rate > 70000)
            for (double hz : { 30000.0, 36000.0, 46000.0, 70000.0 })
            {
                if (hz > 0.48 * rate) continue;
                H h = made (rate, -12);
                const V y = play (h, tones (rate, 0.6, { hz }));
                check (dB (mean (y, y.size() / 2) / 0.045) < -70.0, "nor from " + num (hz) + " down an octave" + at + ": " + num (dB (mean (y, y.size() / 2) / 0.045)));
            }

        // It comes 85 ms after, whatever the rate.
        {
            H h = made (rate, 12);
            V x (std::size_t (rate * 0.5), 0.0);
            for (int i = 0; i < int (rate * 0.01); ++i) x[std::size_t (rate * 0.2) + std::size_t (i)] = std::sin (kTwoPi * 800 * i / rate);
            const V y = play (h, x);
            double e = 0, when = 0;
            for (std::size_t i = 0; i < y.size(); ++i) { e += y[i] * y[i]; when += y[i] * y[i] * double (i); }
            const double ms = (when / e / rate - 0.205) * 1000, base = rate > 150000 ? rate / 4 : rate > 70000 ? rate / 2 : rate;
            check (std::fabs (ms - 4096 / base * 1000) < 12.0, "it comes a window later" + at + ": " + num (ms) + " ms");
        }

        // Moving either setting while a note is held.
        for (int which : { 0, 1 })
        {
            H h = made (rate, 12, 6000.0f);
            const V x = tones (rate, 3.0, { 220.0 });
            double step = 0, was = 0;
            for (std::size_t i = 0; i < x.size(); ++i)
            {
                if (i % std::size_t (rate * 0.11) == 0) { const bool up = (i / std::size_t (rate * 0.11)) % 2 == 0; if (which == 0) h.setInterval (up ? 19 : -12); else h.setTone (up ? 16000.0f : 1000.0f); }
                const double y = run (h, float (x[i]));
                if (i > std::size_t (rate * 0.5)) step = std::max (step, std::fabs (y - was));
                was = y;
            }
            const double own = 0.3 * kTwoPi * 220 * std::pow (2.0, (which == 0 ? 19 : 12) / 12.0) / rate;
            check (step < 1.3 * own, "no clicks, " + std::to_string (which) + at + ": " + num (step / own));
        }

        // A quiet partial beside a loud one keeps its own pitch.
        {
            H h = made (rate, 12);
            V x = tones (rate, 1.9, { 220.0 });
            const V q = tones (rate, 1.9, { 2217.46 }, 0.001);
            for (std::size_t i = 0; i < x.size(); ++i) x[i] += q[i];
            double bin = 0;
            const V p = spectrum (play (h, x), rate, bin);
            double there = 0;
            for (int i = -4; i <= 4; ++i) there += p[std::size_t (int (2 * 2217.46 / bin + 0.5) + i)];
            double loud = 0;
            for (int i = -4; i <= 4; ++i) loud += p[std::size_t (int (440.0 / bin + 0.5) + i)];
            check (std::fabs (off (p, bin, 2 * 2217.46)) < 1.0 && std::fabs (dB (there / loud) + 49.5) < 4.0, "a quiet partial keeps its pitch" + at + ": " + num (off (p, bin, 2 * 2217.46)) + " cents, " + num (dB (there / loud)) + " dB");
        }
        // A very quiet note is a note: -120 dBFS, as loud as it should be.
        {
            H h = made (rate, 12);
            const double hz = 220.0;
            const V y = play (h, tones (rate, 1.0, { hz }, 1.0e-6));
            const double got = dB (mean (y, y.size() / 2) / 0.5e-12);
            check (got > -3.5 && got < 0.3, "a very quiet note is heard" + at + ": " + num (got) + " dB");
        }
        // What is shifted down stops at 40 Hz.
        {
            H h = made (rate, -12);
            const V y = play (h, tones (rate, 1.0, { 60.0 }));
            check (dB (mean (y, y.size() / 2) / 0.045) < -60.0, "it stops at 40 Hz" + at + ": " + num (dB (mean (y, y.size() / 2) / 0.045)));
        }

        // Silence is silence; and restart, prepare and settings before either.
        {
            H a = made (rate, 7, 3000.0f), b = a;
            const V x = noise (int (rate * 0.4) + 1), first = play (a, x);
            check (mean (first) > 1e-5, "it is heard" + at);
            a.restart();
            check (worst (play (a, x), first) == 0.0, "restart begins again" + at);
            a.restart();
            check (mean (play (a, V (std::size_t (rate * 0.4), 0.0))) == 0.0, "with nothing left" + at);
            b.prepare (48000.0);
            (void) play (b, x);
            b.prepare (rate);
            check (worst (play (b, x), first) == 0.0, "as prepare does, whatever the rate before" + at);
            H c;
            c.prepare (rate);
            H d = made (rate, 12, 6000.0f);
            check (worst (play (c, x), play (d, x)) == 0.0, "the defaults are an octave and 6 kHz" + at);
        }
    }

    // The offset: only when it looks.
    {
        H a = made (48000.0, 12), b = made (48000.0, 12, 16000.0f, 0.5), c = made (48000.0, 12, 16000.0f, 9.0);
        const V x = tones (48000.0, 1.5, { 330.0 }), u = play (a, x), v = play (b, x);
        check (worst (u, v) > 1e-4 && std::fabs (dB (mean (u, 30000) / mean (v, 30000))) < 0.1 && mean (play (c, x), 30000) > 0.01, "an offset moves only the looking");
        // Half a hop: the same sound half a hop late begins the same.
        H e = made (48000.0, 12), f = made (48000.0, 12, 16000.0f, 0.5);
        V late (512, 0.0);
        late.insert (late.end(), x.begin(), x.begin() + 40000);
        const V p = play (e, late), q = play (f, V (x.begin(), x.begin() + 40000));
        check (worst (V (p.begin() + 512, p.end()), q) < 1e-5, "by that much");
    }

    // Held to the range; bad numbers; huge ones; quiet.
    {
        const V x = noise (48000);
        struct R { int s; float t; int s2; float t2; };
        for (const R r : { R { 99, 1.0e6f, 19, 16000.0f }, R { -99, -5.0f, -12, 1000.0f } })
        {
            H a = made (48000.0, r.s, r.t), b = made (48000.0, r.s2, r.t2);
            check (worst (play (a, x), play (b, x)) == 0.0, "held to the range");
        }
        for (double rate : { 48000.0, 192000.0 })
            for (std::uint32_t bits : { 0x7fc00000u, 0xffc00000u, 0x7f800000u, 0xff800000u })
            {
                float bad = 0.0f;
                fill (bad, bits);
                H a = made (rate, 7, 3000.0f), b = a;
                a.setTone (bad);
                bool same = true;
                for (std::size_t i = 0; i < x.size(); ++i)
                {
                    float s = float (x[i]), t = s;
                    if (i % 70 == 5) { fill (s, bits); t = 0.0f; }
                    const float u = run (a, s), v = run (b, t);
                    same = same && px::isFinite (u) && u == v;
                }
                check (same, "a bad number is silence, and a bad setting nothing, at " + num (rate));
            }
        for (double rate : { 48000.0, 192000.0 })
        {
            H h = made (rate, 12), fresh = h;
            float huge = 0.0f, most = 0.0f;
            fill (huge, 0x7f61b1e6u);
            bool finite = true;
            for (int i = 0; i < int (rate * 0.4); ++i) { const float y = run (h, (i / int (rate / 1000)) % 2 ? huge : -huge); finite = finite && px::isFinite (y); most = std::max (most, std::fabs (y)); }
            check (finite && most > 1.0e5f && most < 1.0e8f, "a huge sample is held, at " + num (rate) + ": " + num (most));
            float y = 1.0f;
            bool tiny = false;
            for (int i = 0; i < int (rate); ++i) { y = run (h, 0.0f); tiny = tiny || (y != 0.0f && std::fabs (y) < 1.0e-30f); }
            check (y == 0.0f && ! tiny, "and goes, at " + num (rate));
            const V n = tones (rate, 0.8, { 440.0 });
            const V u = play (h, n), v = play (fresh, n);
            check (std::fabs (dB (mean (u, u.size() / 2) / mean (v, v.size() / 2))) < 0.5, "and it still works, at " + num (rate));
        }
    }

    if (fails > 0) std::printf ("\n%d failed\n", fails);
    else std::printf ("\nall good\n");
    return fails ? 1 : 0;
}
