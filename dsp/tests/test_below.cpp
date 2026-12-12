// Underground and Underwater: against a plain one worked out here, and against what it
// promises - nothing at 0, mono, a drive that is not a volume, no clicks, dying away.
#include "below/subterranean.h"
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <functional>
#include <initializer_list>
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
static void fill (float& f, std::uint32_t bits) { std::memcpy (&f, &bits, sizeof f); }
static std::uint32_t bits (float f) { std::uint32_t u; std::memcpy (&u, &f, sizeof u); return u; }
static std::string num (double v) { char b[32]; std::snprintf (b, sizeof b, "%.4g", v); return b; }
static double dB (double power) { return 10.0 * std::log10 (std::max (power, 1e-30)); }

using F = px::StereoFrame;
using P = px::SubterraneanParams;
using S = px::Subterranean;
PX_ONE_COPY static F run (S& s, const F& in) { return s.process (in); }

struct Noise
{
    std::uint32_t s = 1;
    float next() { s = s * 1664525u + 1013904223u; return float (s >> 8) / 8388608.0f - 1.0f; }
};
struct Pair { std::vector<double> l, r; };
using In = std::vector<F>;

static S made (double rate, const P& p)
{
    S s;
    s.prepare (rate);
    s.setParams (p);
    s.snap();
    return s;
}
static Pair play (S& s, const In& in)
{
    Pair o;
    for (const F& f : in) { const F y = run (s, f); o.l.push_back (y.left); o.r.push_back (y.right); }
    return o;
}
static Pair play (double rate, const P& p, const In& in) { S s = made (rate, p); return play (s, in); }
static In noise (double rate, double seconds, float level = 0.4f, double on = 1e9)
{
    Noise n;
    In x (std::size_t (rate * seconds));
    for (std::size_t i = 0; i < x.size(); ++i) if (double (i) < rate * on) { x[i].left = level * n.next(); x[i].right = level * n.next(); }
    return x;
}
static In sine (double rate, double seconds, double hz, double level)
{
    In x (std::size_t (rate * seconds));
    for (std::size_t i = 0; i < x.size(); ++i) x[i].left = x[i].right = float (level * std::sin (kTwoPi * hz * double (i) / rate));
    return x;
}
// Hits, as a track has them.
static In hits (double rate, double seconds, float level = 0.4f)
{
    In x = noise (rate, seconds, level);
    for (std::size_t i = 0; i < x.size(); ++i) { const double t = std::fmod (double (i) / rate * 2.0, 1.0); const float e = float (0.3 + 0.7 * std::exp (-5.0 * t)); x[i].left *= e; x[i].right *= e; }
    return x;
}
static double power (const std::vector<double>& x, double from = 0.0)
{
    double e = 0; std::size_t n = 0;
    for (std::size_t i = std::size_t (from * double (x.size())); i < x.size(); ++i, ++n) e += x[i] * x[i];
    return e / double (std::max (n, std::size_t (1)));
}
static double top (const std::vector<double>& x, double from = 0.0)
{
    double m = 0;
    for (std::size_t i = std::size_t (from * double (x.size())); i < x.size(); ++i) m = std::max (m, std::fabs (x[i]));
    return m;
}
static double step (const std::vector<double>& x, std::size_t from)
{
    double m = 0;
    for (std::size_t i = std::max (from, std::size_t (2)); i < x.size(); ++i) m = std::max (m, std::fabs (x[i] - 2 * x[i - 1] + x[i - 2]));
    return m;
}
static double worst (const Pair& a, const Pair& b)
{
    double w = a.l.size() == b.l.size() ? 0 : 1e9;
    for (std::size_t i = 0; i < std::min (a.l.size(), b.l.size()); ++i) w = std::max ({ w, std::fabs (a.l[i] - b.l[i]), std::fabs (a.r[i] - b.r[i]) });
    return w;
}
// How loud it is at one frequency, over the last of it.
static double at (const std::vector<double>& x, double rate, double hz, double from = 0.5)
{
    double re = 0, im = 0, w = 0; const std::size_t a = std::size_t (from * double (x.size()));
    for (std::size_t i = a; i < x.size(); ++i)
    {
        const double h = 0.5 - 0.5 * std::cos (kTwoPi * double (i - a) / double (x.size() - a));
        re += h * x[i] * std::cos (kTwoPi * hz * double (i) / rate); im += h * x[i] * std::sin (kTwoPi * hz * double (i) / rate); w += h;
    }
    return 2.0 * std::sqrt (re * re + im * im) / w;
}
// Open, and everything off: the amount is all the way, and it does next to nothing.
static P bare()
{
    P p;
    p.amount = 1; p.cutoff = 20000; p.slope = 1; p.reso = 0; p.weight = 0; p.narrow = 0; p.ring = 0; p.warble = 0; p.smear = 0; p.room = 0; p.drive = 0; p.lastHz = 16000;
    return p;
}
static P changed (P p, const std::function<void (P&)>& f) { f (p); return p; }

// Plainly: a stage at a time over whole buffers, in doubles, with no ramps. Without the
// drive and the room, but with the press and the water, which are checked by themselves.
struct Svf { double a = 0, b = 0; double go (double x, double g, double k) { const double v = (a + g * (x - b)) / (1 + g * (g + k)), y = b + g * v; a = 2 * v - a; b = 2 * y - b; return y; } };
static Pair plain (double rate, const P& p, const In& in)
{
    const double d = p.amount, g = std::tan (kTwoPi / 2 * std::min (20000 * std::pow (p.cutoff / 20000.0, d), 0.45 * rate) / rate);
    const double gl = std::tan (kTwoPi / 2 * std::min (20000 * std::pow (p.lastHz / 20000.0, std::min (1.0, 2 * d)), 0.45 * rate) / rate);
    const double wide = 1 - p.narrow * d, w = std::pow (10.0, p.weight * d / 20) - 1, gw = std::tan (kTwoPi / 2 * p.weightHz / rate), ring = p.ring * d, mix = std::min (1.0, 5 * d), reso = std::min (double (p.reso), 0.15 + 0.4 * std::max (0.0, double (p.reso) - 0.15));
    std::vector<double> v[2] { std::vector<double> (in.size()), std::vector<double> (in.size()) };
    auto breathing = [&] (std::size_t i)
    {
        const double t = kTwoPi * p.breatheHz * double (i + 1) / rate;
        return p.breathe * d > 0 ? std::min (12.0, g * std::exp2 (std::min (0.3, 0.75 * p.breathe * d * (0.5 * std::sin (t) + 0.3 * std::sin (1.618 * t) + 0.2 * std::sin (2.414 * t))))) : g;
    };
    for (int c : { 0, 1 }) { const double sign = c ? -1 : 1; for (std::size_t i = 0; i < in.size(); ++i) v[c][i] = 0.5 * (double (in[i].left) + in[i].right) + sign * 0.5 * (double (in[i].left) - in[i].right) * wide; }
    {
        double quick = 0, slow = 0, gain = 1; const double amt = p.soft * d;
        for (std::size_t i = 0; i < in.size(); ++i)
        {
            const double a = std::max (std::fabs (v[0][i]), std::fabs (v[1][i]));
            quick = std::max (a, quick * (1 - 1 / (0.03 * rate))); slow += (quick - slow) / ((quick > slow ? 0.05 : 0.03) * rate);
            const double part = std::min (1.0, (1.15 * slow + 1e-9) / (quick + 1e-9)), want = std::max (std::pow (part, amt), std::pow (10, -0.5 * amt));
            gain += (want - gain) * (1 - std::exp (-1 / ((want < gain ? 0.0005 : 0.06) * rate)));
            v[0][i] *= gain; v[1][i] *= gain;
        }
    }
    for (int c : { 0, 1 })
    {
        auto& x = v[c];
        for (int k = 0; k < p.slope; ++k)
        {
            double damp = 2 * std::sin (kTwoPi / 2 * (2 * (p.slope - k) - 1) / (4.0 * p.slope));
            if (k == p.slope - 1) damp *= 1 - 0.85 * reso * d;
            Svf f; for (std::size_t i = 0; i < x.size(); ++i) x[i] += mix * (f.go (x[i], breathing (i), damp) - x[i]);
        }
        // What stands up is turned down by.
        const double calm = std::min ({ 1.0, std::sqrt ((1 - 0.85 * reso * d) / 0.8725), 1.5849 / (1 + w) });
        for (auto& y : x) y *= calm;
        double h = 0; for (auto& y : x) { h += (y - h) * (1 - std::exp (-kTwoPi * 20 / rate)); y -= mix * h; }
        { Svf f; for (auto& y : x) y += w * f.go (y, gw, 1.6); }
        {
            std::vector<double> line (x.size()); double z = 0; const double T = rate / p.ringHz; const int n = int (T);
            auto get = [&] (int i) { return i >= 0 ? line[std::size_t (i)] : 0.0; };
            for (int i = 0; i < int (x.size()); ++i) { const double b = get (i - n) * (1 - (T - n)) + get (i - n - 1) * (T - n); z += (b - z) * (1 - std::pow (0.75, 48000 / rate)); line[std::size_t (i)] = x[std::size_t (i)] + (ring <= 0.4 ? 0.85 * ring : 0.34 + 0.25 * (ring - 0.4)) * z; x[std::size_t (i)] = line[std::size_t (i)] * (1 - 0.4 * ring); }
        }
        if (p.warble > 0)
        {
            const auto y = x; const double depth = 0.0011 * rate * p.warble * d * mix / p.warbleHz;
            for (int i = 0; i < int (x.size()); ++i) { const double back = depth * (1 + std::sin (kTwoPi * p.warbleHz * (i + 1) / rate + (c ? 0.7 : 0.0))); const int n = int (back); auto get = [&] (int j) { return j >= 0 ? y[std::size_t (j)] : 0.0; }; x[std::size_t (i)] = get (i - n) * (1 - (back - n)) + get (i - n - 1) * (back - n); }
        }
        {
            auto y = x; const double ms[2][4] { { 3.1, 5.9, 12.1, 17.1 }, { 2.9, 6.1, 11.3, 17.9 } };
            for (double m : ms[c]) { const int n = int (m * 0.001 * rate); std::vector<double> o (y.size()); for (int i = 0; i < int (y.size()); ++i) o[std::size_t (i)] = -0.6 * y[std::size_t (i)] + (i >= n ? y[std::size_t (i - n)] + 0.6 * o[std::size_t (i - n)] : 0.0); y = o; }
            const double t = p.smear * d * kTwoPi / 4; for (std::size_t i = 0; i < x.size(); ++i) x[i] = (std::cos (t) * x[i] + std::sin (t) * y[i]) / (1 + std::min (1.0, 3.0 * p.smear * d) * (std::cos (t) + std::sin (t) - 1));
        }
    }
    Svf f[2]; Pair o;
    const int n = int (in.size());
    {
        double recent = 0, now = 0, gain = 1;
        for (std::size_t i = 0; i < in.size(); ++i)
        {
            const double m = 0.5 * (v[0][i] + v[1][i]), s = 0.5 * (v[0][i] - v[1][i]) * wide, a = std::max (std::fabs (m + s), std::fabs (m - s));
            recent = std::max (a, recent * (1 - 1 / (8 * rate))); now = std::max (a, now * (1 - 1 / (0.05 * rate)));
            const double over = now / std::max (1e-9, 0.3 * recent), want = over > 1 ? std::pow (over, -0.83 * p.press * d) : 1.0;
            gain += (want - gain) * (1 - std::exp (-1 / ((want < gain ? 0.0007 : 0.05) * rate)));
            v[0][i] = gain * (m + s); v[1][i] = gain * (m - s);
        }
    }
    {
        const auto& q = p.water;
        const double ch = 0.42 * q.chorus * d, even = 1 / std::sqrt (1 + 2 * ch * ch), far = 0.8 * std::min (1.4, 1 / std::sqrt (double (q.chorusHz)));
        std::vector<double> wet[2] { v[0], v[1] }, quad[2] { std::vector<double> (in.size()), std::vector<double> (in.size()) };
        auto read = [&] (const std::vector<double>& x, int i, double ms) { const double b = ms * 0.001 * rate; const int k = int (b); auto get = [&] (int j) { return j >= 0 ? x[std::size_t (j)] : 0.0; }; return get (i - k) * (1 - (b - k)) + get (i - k - 1) * (b - k); };
        for (int i = 0; i < n; ++i)
        {
            const double a = far * std::sin (kTwoPi * q.chorusHz * (i + 1) / rate), b = far * std::sin (kTwoPi * 1.37 * q.chorusHz * (i + 1) / rate);
            for (int c : { 0, 1 }) { const double t = c ? -1 : 1; wet[c][std::size_t (i)] = even * (v[c][std::size_t (i)] + ch * (read (v[c], i, 7 + t * a) + read (v[c], i, 11.5 - t * b))); }
        }
        const double A[2][4] { { 0.6923878, 0.9360654322959, 0.9882295226860, 0.9987488452737 }, { 0.4021921162426, 0.8561710882420, 0.9722909545651, 0.9952884791278 } };
        for (int c : { 0, 1 })
        {
            std::vector<double> x (in.size());
            for (int i = 0; i < n; ++i) x[std::size_t (i)] = 0.5 * (wet[0][std::size_t (i)] + wet[1][std::size_t (i)]);
            for (double a : A[c]) { std::vector<double> y (in.size()); for (int i = 0; i < n; ++i) y[std::size_t (i)] = a * a * (x[std::size_t (i)] + (i > 1 ? y[std::size_t (i - 2)] : 0.0)) - (i > 1 ? x[std::size_t (i - 2)] : 0.0); x = y; }
            for (int i = 0; i < n; ++i) quad[c][std::size_t (i)] = c == 0 ? (i > 0 ? x[std::size_t (i - 1)] : 0.0) : x[std::size_t (i)];
        }
        const double cut = 1 - std::exp (-kTwoPi * 80 / rate);
        auto old = [&] (int c, int i, double ms) { const int k = i - int (ms * 0.001 * rate); return k >= 0 ? quad[c][std::size_t (k)] : 0.0; };
        double h0 = 0, h1 = 0, hv[2] { 0, 0 }, body = 0, of = 0, nowOf = 0, bodyOf = 0;
        Svf crack[4];
        px::Fdn net[2];
        for (int c : { 0, 1 }) { net[c].prepare (rate, c ? px::Fdn::Side::B : px::Fdn::Side::A); net[c].setSize (0.75f); net[c].setDecay (q.vastSeconds); net[c].setDamp (1100.0f); net[c].snap(); }
        for (int i = 0; i < n; ++i)
        {
            const double t = kTwoPi * q.driftHz * (i + 1) / rate, a = t, b = 1.618 * t + kTwoPi * 0.37, e = 0.73 * t + kTwoPi * 0.25;
            double moved = 0.6 * q.wide * d * (std::cos (a) * old (0, i, 21) + std::sin (a) * old (1, i, 21) + std::cos (b) * old (0, i, 27) - std::sin (b) * old (1, i, 27))
                         + 0.8 * q.drift * d * (std::cos (e) * quad[0][std::size_t (i)] + std::sin (e) * old (1, i, 11));
            h0 += (moved - h0) * cut; moved -= h0; h1 += (moved - h1) * cut; moved -= h1;
            for (int c : { 0, 1 })
            {
                const int k = i - int (0.035 * rate);
                const double x = k >= 0 ? v[c][std::size_t (k)] : 0.0;
                hv[c] += (x - hv[c]) * cut;
                const double big = q.vast > 0 ? double (net[c].process (float (x - hv[c]))) : 0.0;
                const double y = wet[c][std::size_t (i)] + (c ? -moved : moved) + 1.1 * q.vast * d * big;
                (c ? o.r : o.l).push_back (y + mix * (f[c].go (y, gl, std::sqrt (2.0)) - y));
                body += 0.5 * y;
            }
            // The leak: the same band, so far under what there is of the body.
            double x = 0.5 * (double (in[std::size_t (i)].left) + in[std::size_t (i)].right);
            for (int k : { 0, 1 }) { const double gc = std::tan (kTwoPi / 2 * 2000 / rate), band = (crack[k].a + gc * (x - crack[k].b)) / (1 + gc * (gc + std::sqrt (2.0))), low = crack[k].go (x, gc, std::sqrt (2.0)); x = x - std::sqrt (2.0) * band - low; }
            for (int k : { 2, 3 }) x = crack[k].go (x, std::tan (kTwoPi / 2 * 4000 / rate), std::sqrt (2.0));
            of += (x * x - of) / (0.8 * rate); bodyOf += (body * body - bodyOf) / (0.8 * rate);
            nowOf += (x * x - nowOf) / (0.01 * rate);
            const double level = std::pow (10, (p.leak <= 0.5 ? 30 * p.leak - 48 : 12 * p.leak - 39) / 20) * std::min (1.0, 10.0 * p.leak) * d * std::min (1.0, 1.5849 / (1 + w)), whisper = level > 0 ? x * std::min (1.0, level * std::sqrt ((bodyOf + 1e-14) / (std::max (of, 0.25 * nowOf) + 1e-12))) : 0.0;
            o.l.back() += whisper; o.r.back() += whisper;
            body = 0;
        }
    }
    return o;
}

struct Mode { const char* name; P p; };

int main()
{
    const Mode modes[] { { "underground", P::underground() }, { "underwater", P::underwater() } };
    auto down = [] (P p, float a = 1.0f) { p.amount = a; return p; };

    // What John chose.
    {
        const P g = P::underground(), w = P::underwater();
        check (g.amount == 0 && g.cutoff == 180 && g.slope == 4 && g.reso == 0.05f && g.weight == 4 && g.weightHz == 40 && g.narrow == 1 && g.ring == 0.15f && g.ringHz == 120
               && g.warble == 0 && g.smear == 0.10f && g.room == 0.25f && g.drive == 0.05f && g.edge == 1 && g.lastHz == 1500 && g.press == 0.60f && g.soft == 0.50f && g.leak == 0.50f && g.breathe == 0
               && g.water.wide == 0 && g.water.chorus == 0 && g.water.vast == 0 && g.water.drift == 0, "underground is as settled");
        check (w.amount == 0 && w.cutoff == 245 && w.slope == 4 && w.reso == 0.15f && w.weight == 0 && w.narrow == 0.92f && w.ring == 0.35f && w.ringHz == 300
               && w.warble == 0 && w.warbleHz == 0.4f       // no warble of its own since D-164 && w.smear == 0.70f && w.room == 0.40f && w.drive == 0 && w.edge == 1 && w.lastHz == 6000 && w.press == 0 && w.soft == 0.40f && w.leak == 0 && w.breathe == 0.40f && w.breatheHz == 0.15f
               && w.water.wide == 0.40f && w.water.chorus == 0.50f && w.water.vast == 0.22f && w.water.drift == 0.15f && w.water.chorusHz == 2.2f && w.water.driftHz == 0.12f && w.water.vastSeconds == 3.5f, "underwater is as settled");
    }

    // Nothing at 0, whatever else is set, and a bad number is passed on as it is.
    for (const auto& m : modes)
    {
        S s = made (48000, m.p);
        Noise n; bool same = true;
        for (int i = 0; i < 48000; ++i) { F x { n.next(), n.next() }; if (i == 500) fill (x.left, 0x80000000u); if (i == 501) fill (x.left, 1u); const F y = run (s, x); same = same && bits (y.left) == bits (x.left) && bits (y.right) == bits (x.right); }
        check (same && ! s.active(), std::string (m.name) + ": at 0 it is the input, to the bit");
    }

    // Back at 0 it is the input again, at once when the ramp is over, and then it rests.
    for (const auto& m : modes) for (double rate : { 44100.0, 96000.0 })
    {
        S s = made (rate, down (m.p));
        const In x = noise (rate, 1);
        play (s, x);
        s.setParams (m.p);
        int first = -1, last = -1, rest = -1;
        for (int i = 0; i < int (5 * rate); ++i) { const F& f = x[std::size_t (i) % x.size()]; const F y = run (s, f); if (bits (y.left) != bits (f.left) || bits (y.right) != bits (f.right)) { if (first < 0) first = i; last = i; } if (rest < 0 && ! s.active()) rest = i; }
        check (first == 0 && last > 0 && last < 0.5 * rate && rest > 2.9 * rate && rest < 3.6 * rate, std::string (m.name) + ": back at 0, the input after " + num (last / rate) + " s, resting after " + num (rest / rate));
        // And when it is wanted again, nothing old is in it.
        s.setParams (down (m.p));
        double left = 0; for (int i = 0; i < int (rate); ++i) { const F y = run (s, F {}); left = std::max (left, double (std::fabs (y.left) + std::fabs (y.right))); }
        check (left < 1e-6, std::string (m.name) + ": nothing old is in it when it starts again (" + num (left) + ")");
    }

    // Against the plain one.
    {
        std::vector<std::pair<std::string, P>> cases;
        for (const auto& m : modes) for (float a : { 1.0f, 0.5f, 0.03f }) cases.push_back ({ std::string (m.name) + " at " + num (a), changed (m.p, [a] (P& p) { p.amount = a; p.room = 0; p.drive = 0; }) });
        for (int slope : { 1, 2, 3, 4 }) cases.push_back ({ "slope " + num (slope), changed (bare(), [slope] (P& p) { p.slope = slope; p.cutoff = 1000; p.reso = 0.6f; }) });
        cases.push_back ({ "weight", changed (bare(), [] (P& p) { p.weight = 12; p.weightHz = 160; }) });
        cases.push_back ({ "narrow", changed (bare(), [] (P& p) { p.narrow = 0.5f; }) });
        cases.push_back ({ "ring", changed (bare(), [] (P& p) { p.ring = 0.8f; p.ringHz = 41; p.cutoff = 500; }) });
        cases.push_back ({ "warble", changed (bare(), [] (P& p) { p.warble = 1; p.warbleHz = 0.5f; p.cutoff = 2000; }) });
        cases.push_back ({ "smear", changed (bare(), [] (P& p) { p.smear = 0.6f; }) });
        cases.push_back ({ "leak", changed (bare(), [] (P& p) { p.leak = 1; p.cutoff = 500; }) });
        cases.push_back ({ "leak at 30", changed (bare(), [] (P& p) { p.leak = 0.3f; p.cutoff = 500; }) });
        cases.push_back ({ "leak under a weight", changed (bare(), [] (P& p) { p.leak = 0.8f; p.cutoff = 500; p.weight = 12; p.weightHz = 160; }) });
        cases.push_back ({ "breathe", changed (bare(), [] (P& p) { p.breathe = 1; p.breatheHz = 1; p.cutoff = 500; p.slope = 4; }) });
        cases.push_back ({ "last", changed (bare(), [] (P& p) { p.lastHz = 500; p.amount = 0.25f; }) });
        double all = -300;
        for (double rate : { 44100.0, 48000.0, 96000.0, 192000.0 }) for (const auto& c : cases)
        {
            const In x = noise (rate, 0.6, 0.05f);
            const Pair a = play (rate, c.second, x), b = plain (rate, c.second, x);
            const double off = 20 * std::log10 (worst (a, b) / top (b.l) + 1e-30);
            all = std::max (all, off);
            if (off > -60) check (false, c.first + " at " + num (rate) + " is off the plain one by " + num (off) + " dB");
        }
        check (all <= -60, "everything but the drive and the room is as the plain one, off by " + num (all) + " dB at most");
    }

    // The room: the same sound, and then a network of 0.2 s beside it.
    for (double rate : { 44100.0, 96000.0 })
    {
        const P p = changed (bare(), [] (P& q) { q.room = 0.5f; });
        const In x = noise (rate, 0.8, 0.1f);
        px::Fdn f[2];
        for (int c : { 0, 1 }) { f[c].prepare (rate, c ? px::Fdn::Side::B : px::Fdn::Side::A); f[c].setSize (0.0f); f[c].setDecay (0.2f); f[c].setDamp (2500.0f); f[c].snap(); }
        const Pair a = play (rate, p, x), dry = play (rate, changed (p, [] (P& q) { q.room = 0; }), x);
        // The last low-pass comes after the room, and so is run on what it adds.
        const double g = std::tan (kTwoPi / 2 * 16000 / rate), cut = 1 - std::exp (-kTwoPi * 20 / rate), g0 = std::tan (kTwoPi / 2 * std::min (20000.0, 0.45 * rate) / rate);
        double off = 0, all = 0;
        for (int c : { 0, 1 })
        {
            Svf low, last; double h = 0;
            for (std::size_t i = 0; i < x.size(); ++i)
            {
                double v = low.go (c ? x[i].right : x[i].left, g0, std::sqrt (2.0)); h += (v - h) * cut; v -= h;
                const double want = ((c ? dry.r[i] : dry.l[i]) + last.go (f[c].process (float (0.35 * v)), g, std::sqrt (2.0))) / 1.175, got = c ? a.r[i] : a.l[i];
                off = std::max (off, std::fabs (want - got)); all = std::max (all, std::fabs (want));
            }
        }
        check (20 * std::log10 (off / all) < -60, "the room is a network of 0.2 s at 70%, at " + num (rate) + ": off by " + num (20 * std::log10 (off / all)));
    }

    // The low-pass is as steep as it says.
    for (int slope : { 1, 2, 3, 4 })
    {
        double v[2]; int k = 0;
        for (double hz : { 1000.0, 2000.0 }) v[k++] = 20 * std::log10 (at (play (48000, changed (bare(), [slope] (P& p) { p.slope = slope; p.cutoff = 250; }), sine (48000, 1, hz, 0.5)).l, 48000, hz));
        check (std::fabs (v[0] - v[1] - 12 * slope) < 1.0, "slope " + num (slope) + ": " + num (v[0] - v[1]) + " dB an octave");
    }
    {
        const P p = changed (bare(), [] (P& q) { q.weight = 9; q.weightHz = 160; });
        // Against 1 kHz, since over 4 dB all of it is turned down (D-75).
        auto lift = [&] (double hz) { return 20 * std::log10 (at (play (48000, p, sine (48000, 2, hz, 0.1)).l, 48000, hz) / at (play (48000, bare(), sine (48000, 2, hz, 0.1)).l, 48000, hz)); };
        const double a = lift (50) - lift (1000);
        check (a > 7 && a < 10, "weight 9 dB lifts 50 Hz by " + num (a) + " over 1 kHz");
        const double sub = 20 * std::log10 (at (play (48000, bare(), sine (48000, 4, 2, 0.5)).l, 48000, 2) / 0.5);
        check (sub < -18, "2 Hz is let through at " + num (sub) + " dB");
    }

    // Mono: underground is mono, to the bit, whatever comes in. Underwater nearly. And a
    // sound folded before is as one folded after, with nothing driven.
    for (const auto& m : modes) for (double rate : { 44100.0, 96000.0 })
    {
        const In x = noise (rate, 3);
        const Pair y = play (rate, down (m.p), x);
        double ll = 0, rr = 0, lr = 0, fold = 0; bool same = true;
        for (std::size_t i = x.size() / 3; i < x.size(); ++i) { ll += y.l[i] * y.l[i]; rr += y.r[i] * y.r[i]; lr += y.l[i] * y.r[i]; fold += (y.l[i] + y.r[i]) * (y.l[i] + y.r[i]) / 2; same = same && bits (float (y.l[i])) == bits (float (y.r[i])); }
        const double corr = lr / std::sqrt (ll * rr), loss = dB (fold / (ll + rr));
        if (m.p.narrow == 1) check (same, std::string (m.name) + ": both sides are one, to the bit, at " + num (rate));
        // Wider, as John asked (D-70): the record was 0.997.
        else check (corr > 0.72 && loss > -0.65 && ! same, std::string (m.name) + ": correlation " + num (corr) + ", fold " + num (loss) + " dB");
    }
    {
        const P p = changed (bare(), [] (P& q) { q.drive = 1; });
        In x (48000); Noise n; for (auto& f : x) { f.left = 0.3f * n.next(); f.right = -f.left; }
        const Pair a = play (48000, p, x), b = play (48000, bare(), x);
        check (worst (a, b) < 1e-6, "the drive is mono: what the sides do not share is not driven (" + num (worst (a, b)) + ")");
        const In y = noise (48000, 1, 0.3f);
        const Pair c = play (48000, changed (p, [] (P& q) { q.drive = 0.6f; }), y), d = play (48000, changed (bare(), [] (P&) {}), y);
        // What the sides do not share is turned up with the rest, and changed no other way.
        double ab = 0, aa = 0, bb = 0; for (std::size_t i = 24000; i < y.size(); ++i) { const double u = c.l[i] - c.r[i], v = d.l[i] - d.r[i]; ab += u * v; aa += u * u; bb += v * v; }
        check (ab / std::sqrt (aa * bb) > 0.9995 && aa > bb * 1.002, "nor bent: alike " + num (ab / std::sqrt (aa * bb)) + ", up " + num (dB (aa / bb)));
    }

    // The drive.
    {
        // What it takes: its value, and its integral against one worked out in small steps.
        bool shape = true, slope = true; double ahead = 0;
        for (double k : { 0.0, 0.3, 1.0 }) for (double t : { 0.1, 1.0 })
        {
            double before = 0;
            for (double x = -3 * t; x <= 3 * t; x += 0.01 * t)
            {
                const double v = px::Clip::taken (x, t, k), out = x + v;
                shape = shape && std::fabs (v + px::Clip::taken (-x, t, k)) < 1e-12 && std::fabs (out) <= t * (1 + 1e-9) && (std::fabs (x) > t * (1 - k) ? out * x >= 0 : v == 0.0);
                if (std::fabs (x) >= t * (1 + k)) shape = shape && std::fabs (std::fabs (out) - t) < 1e-9 * t;
                if (x > -3 * t) slope = slope && out - before >= -1e-12 && out - before <= 0.011 * t;
                before = out;
            }
            Noise n; double last = 0; px::Clip c; c.reset();
            for (int i = 0; i < 3000; ++i)
            {
                // Near by as well as far apart.
                const double x = i % 3 ? last + 1e-5 * t * n.next() : 3.0 * t * n.next();
                double sum = 0; for (int j = 0; j < 2000; ++j) sum += px::Clip::taken (last + (x - last) * (j + 0.5) / 2000, t, k);
                ahead = std::max (ahead, std::fabs (c.process (x, t, k) - sum / 2000) / t);
                last = x;
            }
        }
        check (shape, "the clip takes what is over, the same on both sides, and nothing under the threshold");
        check (slope, "and never turns back or jumps");
        check (ahead < 1e-4, "its average from one sample to the next is right (" + num (ahead) + ")");
    }
    {
        // 0 is none, whatever the edge: then nothing is taken, and nothing turned up.
        const In x = hits (48000, 3);
        const Pair a = play (48000, changed (bare(), [] (P& p) { p.edge = 0; }), x), b = play (48000, bare(), x), c = plain (48000, bare(), x);
        check (worst (a, b) == 0 && worst (b, c) < 1e-5, "at drive 0 nothing is driven, whatever the edge (" + num (worst (b, c)) + ")");
    }
    for (double rate : { 44100.0, 96000.0 })
    {
        // More of it is not louder, the peaks come down, and 40 dB less in is 40 dB less out.
        double last = 0, most = 0, loud = 0; bool falls = true; std::string row;
        const In x = hits (rate, 8);
        for (float d : { 0.0f, 0.2f, 0.4f, 0.6f, 0.8f, 1.0f })
        {
            const Pair y = play (rate, changed (down (modes[0].p), [d] (P& p) { p.drive = d; p.lastHz = 16000; }), x);
            const double e = power (y.l, 0.3), crest = 20 * std::log10 (top (y.l, 0.3)) - dB (e);
            if (d == 0) loud = dB (e); else falls = falls && crest < last;
            most = std::max (most, std::fabs (dB (e) - loud)); last = crest; row += " " + num (crest);
        }
        check (most < 0.3, "drive is not volume, at " + num (rate) + ": within " + num (most) + " dB");
        check (falls && last < 6, "its peaks come down:" + row);
        In q = x; for (auto& f : q) { f.left *= 0.01f; f.right *= 0.01f; }
        const Pair a = play (rate, down (modes[0].p), x), b = play (rate, down (modes[0].p), q);
        double off = 0; for (std::size_t i = 0; i < a.l.size(); ++i) off = std::max (off, std::fabs (a.l[i] - 100 * b.l[i]));
        check (off < 0.005 * top (a.l), "a quiet track is driven as a loud one is (" + num (off / top (a.l)) + ")");
    }
    {
        // How far it clips: 1 - 0.9 of the square, from the peak there has been.
        for (float d : { 0.32f, 0.7f, 1.0f })
        {
            const P p = changed (bare(), [d] (P& q) { q.drive = d; });
            const Pair y = play (48000, p, sine (48000, 4, 100, 0.5));
            // The shape of a sine clipped there: its top against its loudness.
            const double t = 1 - 0.9 * d * d, w = std::asin (t), rms = std::sqrt ((2 / (kTwoPi / 2)) * (w / 2 - std::sin (2 * w) / 4 + t * t * (kTwoPi / 4 - w)));
            const double want = t / rms, got = top (y.l, 0.7) / std::sqrt (power (y.l, 0.7));
            check (std::fabs (got / want - 1) < (d < 1.0f ? 0.02 : 0.08), "drive " + num (d) + " clips at " + num (t) + " of the peak (" + num (got) + " against " + num (want) + ")");
        }
        // The peak is forgotten over 20 seconds: a tone 20 dB under a hit is not driven at
        // first, and is later.
        S s = made (48000, changed (bare(), [] (P& q) { q.drive = 0.5f; }));
        play (s, sine (48000, 1, 100, 0.5));
        const Pair a = play (s, sine (48000, 2, 100, 0.1)); play (s, sine (48000, 40, 100, 0.1)); const Pair b = play (s, sine (48000, 2, 100, 0.1));
        const double h1 = at (a.l, 48000, 300) / at (a.l, 48000, 100), h2 = at (b.l, 48000, 300) / at (b.l, 48000, 100);
        check (h1 < 1e-4 && h2 > 0.005, "the threshold comes down after a loud part (third harmonic " + num (h1) + ", then " + num (h2) + ")");
        S u = made (48000, changed (bare(), [] (P& q) { q.drive = 0.5f; }));
        play (u, sine (48000, 1, 100, 0.5)); play (u, sine (48000, 4, 100, 0.1));
        check (at (play (u, sine (48000, 1, 100, 0.1)).l, 48000, 300) < 1e-5, "and not before its 20 seconds");
        // A soft edge adds less up there than a hard one.
        double top9[3]; int k = 0;
        for (float e : { 1.0f, 0.5f, 0.0f }) { const auto y = play (48000, changed (bare(), [e] (P& q) { q.drive = 0.8f; q.edge = e; }), sine (48000, 2, 150, 0.5)).l; double v = 0; for (int h = 21; h < 41; h += 2) v += std::pow (at (y, 48000, 150 * h), 2); top9[k++] = dB (v / std::pow (at (y, 48000, 150), 2)); }
        check (top9[1] < top9[0] - 6 && top9[2] <= top9[1], "a softer edge has less on top: " + num (top9[0]) + ", " + num (top9[1]) + ", " + num (top9[2]));
        // What folds back: 5 kHz, driven hard, against the plain clip.
        const auto y = play (48000, changed (bare(), [] (P& q) { q.drive = 1; }), sine (48000, 1, 5010, 0.5)).l;
        const auto o = play (48000, bare(), sine (48000, 1, 5010, 0.5)).l;
        std::vector<double> naive; for (double v : o) naive.push_back (std::clamp (v, -0.1 * top (o, 0.5), 0.1 * top (o, 0.5)));
        auto folds = [] (const std::vector<double>& z) { double v = 0; for (int h = 7; h < 20; h += 2) { double f = std::fmod (5010.0 * h, 48000.0); if (f > 24000) f = 48000 - f; if (f < 14000) v += std::pow (at (z, 48000, f), 2); } return dB (v / std::pow (at (z, 48000, 5010), 2)); };
        check (folds (y) < folds (naive) - 6, "what folds back is " + num (folds (y)) + " dB, a plain clip's " + num (folds (naive)));
    }
    {
        // No delay: the first sample in is in the first sample out, and the top comes when the
        // plain one's does.
        for (const auto& m : modes)
        {
            In x (2000); x[0] = { 0.5f, 0.5f };
            const Pair y = play (48000, changed (down (m.p), [] (P& p) { p.warble = 0; p.cutoff = 20000; p.smear = 0; p.ring = 0; p.room = 0; p.weight = 0; p.lastHz = 16000; }), x);
            check (std::fabs (y.l[0]) > 0.01, std::string (m.name) + " has no delay: the first sample is " + num (y.l[0]));
        }
        const auto a = play (48000, changed (bare(), [] (P& q) { q.drive = 0.7f; }), sine (48000, 1, 1000, 0.5)).l, b = play (48000, bare(), sine (48000, 1, 1000, 0.5)).l;
        double best = -1; int lag = 99; for (int l = -8; l <= 8; ++l) { double s = 0; for (int i = 24000; i < 47000; ++i) s += a[std::size_t (i + l)] * b[std::size_t (i)]; if (s > best) { best = s; lag = l; } }
        check (lag == 0, "nor does the drive: " + num (lag) + " samples");
    }

    // The warble is 12 cents at the most, whatever the speed, and the two sides go nearly together.
    for (float speed : { 0.1f, 0.5f, 4.0f }) for (float much : { 0.25f, 1.0f })
    {
        const double sr = 48000;
        const auto y = play (sr, changed (bare(), [=] (P& p) { p.warble = much; p.warbleHz = speed; }), sine (sr, 1.0 + 2.2 / speed, 300, 0.5));
        double most = 0, last = -1; std::vector<double> z;
        for (std::size_t i = 24000; i < y.l.size(); ++i) if (y.l[i - 1] < 0 && y.l[i] >= 0) z.push_back (double (i) - y.l[i] / (y.l[i] - y.l[i - 1]));
        for (std::size_t i = 4; i < z.size(); ++i) { const double c = 1200 * std::log2 (4 * sr / (z[i] - z[i - 4]) / 300); most = std::max (most, std::fabs (c)); }
        (void) last;
        check (most > 10.5 * much && most < 13 * much, "warble " + num (much) + " at " + num (speed) + " a second: " + num (most) + " cents");
    }

    // The Axis is one control (rule 9): swept end to end, it never jumps.
    for (const auto& m : modes)
    {
        const In x = hits (48000, 3);
        double last = 1e9, jump = 0; int where = 0;
        for (int i = 0; i <= 100; ++i) { const double v = dB (power (play (48000, down (m.p, float (i) / 100), x).l, 0.3)); if (i > 0 && std::fabs (v - last) > jump) { jump = std::fabs (v - last); where = i; } last = v; }
        check (jump < 1.0, std::string (m.name) + ": a hundredth of the Axis is at most " + num (jump) + " dB, at " + num (where));
    }

    // Moving, nothing clicks. Against the same sound with the setting still.
    {
        struct Move { const char* name; std::function<void (P&)> a, b; };
        const std::vector<Move> moves {
            { "cutoff", [] (P& p) { p.cutoff = 120; }, [] (P& p) { p.cutoff = 500; } }, { "slope", [] (P& p) { p.slope = 2; }, [] (P& p) { p.slope = 4; } },
            { "reso", [] (P& p) { p.reso = 0; }, [] (P& p) { p.reso = 1; } }, { "weight", [] (P& p) { p.weight = 0; }, [] (P& p) { p.weight = 12; } },
            { "weight at", [] (P& p) { p.weight = 9; p.weightHz = 30; }, [] (P& p) { p.weight = 9; p.weightHz = 160; } }, { "narrow", [] (P& p) { p.narrow = 0; }, [] (P& p) { p.narrow = 1; } },
            { "ring", [] (P& p) { p.ring = 0; }, [] (P& p) { p.ring = 1; } }, { "ring at", [] (P& p) { p.ring = 0.6f; p.ringHz = 120; }, [] (P& p) { p.ring = 0.6f; p.ringHz = 300; } },
            { "warble", [] (P& p) { p.warble = 0; }, [] (P& p) { p.warble = 0.4f; } }, { "smear", [] (P& p) { p.smear = 0; }, [] (P& p) { p.smear = 1; } },
            { "room", [] (P& p) { p.room = 0; }, [] (P& p) { p.room = 1; } }, { "drive", [] (P& p) { p.drive = 0; }, [] (P& p) { p.drive = 0.5f; } },
            { "edge", [] (P& p) { p.drive = 0.5f; p.edge = 0; }, [] (P& p) { p.drive = 0.5f; p.edge = 1; } }, { "last", [] (P& p) { p.lastHz = 500; }, [] (P& p) { p.lastHz = 16000; } } };
        const int n = 24000;
        for (const auto& m : moves)
        {
            const P base = changed (down (modes[1].p), [] (P& p) { p.drive = 0; });
            const P ab[2] { changed (base, m.a), changed (base, m.b) };
            const In x = sine (48000, 4, 90, 0.4);
            double still = 0;
            for (const P& p : ab) still = std::max (still, step (play (48000, p, x).l, 60000));
            S s = made (48000, ab[0]); Pair o; for (int i = 0; i < int (x.size()); ++i) { if (i % n == 0) s.setParams (ab[(i / n) % 2]); const F y = run (s, x[std::size_t (i)]); o.l.push_back (y.left); }
            const double moved = step (o.l, 60000);
            check (moved < 6 * still + 1e-4, std::string (m.name) + " does not click (" + num (moved) + ", still " + num (still) + ")");
        }
    }
    // Nor does going down and coming back, resting between or not.
    for (const auto& m : modes) for (int wait : { 2400, 30000, 220000 })
    {
        S s = made (48000, m.p);
        const In x = sine (48000, 10.4, 90, 0.4);
        std::vector<double> o; for (int i = 0; i < int (x.size()); ++i) { if (i % wait == 0) s.setParams (down (m.p, (i / wait) % 2 ? 1.0f : 0.0f)); o.push_back (run (s, x[std::size_t (i)]).left); }
        check (step (o, 10) < 0.0035, std::string (m.name) + ": down and back every " + num (wait) + " samples does not click (" + num (step (o, 10)) + ")");
    }

    // The room stops when nothing is sent, and starts again as if new.
    {
        S s = made (48000, changed (bare(), [] (P& p) { p.room = 1; }));
        play (s, noise (48000, 1));
        s.setParams (bare()); play (s, noise (48000, 4));
        s.setParams (changed (bare(), [] (P& p) { p.room = 1; }));
        double v = 0; for (int i = 0; i < 48000; ++i) { const F y = run (s, F {}); if (i > 12000) v = std::max (v, double (std::fabs (y.left))); }
        check (v < 1e-5, "the room has nothing old in it when it starts again (" + num (v) + ")");
    }

    // The worst there can be, and then silence: bounded by itself, and it dies away.
    for (double rate : { 44100.0, 48000.0, 96000.0, 192000.0 }) for (int slope : { 1, 4 }) for (float hz : { 40.0f, 1200.0f })
    {
        P p; p.amount = 1; p.cutoff = slope == 1 ? 20000.0f : 120.0f; p.slope = slope; p.reso = 1; p.weight = 12; p.weightHz = 160; p.narrow = 0; p.ring = 1; p.ringHz = hz; p.warble = 1; p.warbleHz = 8; p.smear = 1; p.room = 1; p.drive = 1; p.lastHz = 16000;
        const Pair y = play (rate, p, noise (rate, 7, 1.0f, 2.0));
        bool finite = true; for (double v : y.l) finite = finite && std::fabs (v) < 1e9;
        const double end = top (y.l, 0.95);
        check (finite && top (y.l) < 12 && end < 1e-6, "everything up at " + num (rate) + ", slope " + num (slope) + ", ring " + num (hz) + ": peak " + num (top (y.l)) + ", at the end " + num (end));
    }
    for (float hz : { 40.0f, 120.0f, 300.0f })
    {
        // The worst sound for the ring: its own pitch, for long.
        const Pair y = play (48000, changed (bare(), [hz] (P& p) { p.ring = 1; p.ringHz = hz; p.weight = 12; p.reso = 1; p.cutoff = std::max (120.0f, hz); }), sine (48000, 6, hz, 1.0));
        check (top (y.l) < 20, "ring and resonance on their own pitch, " + num (hz) + " Hz: " + num (top (y.l)));
    }
    {
        // A huge sound, and bad numbers, in the sound and in the settings.
        float inf, nan; fill (inf, 0x7f800000u); fill (nan, 0x7fc00000u);
        S s = made (48000, down (modes[1].p)); bool finite = true;
        for (int i = 0; i < 48000; ++i) { F x { 0.3f, 0.3f }; if (i % 100 == 0) x.left = i % 200 ? nan : inf; if (i % 100 == 7) { x.left = 3.0e38f; x.right = 3.0e38f; } const F y = run (s, x); finite = finite && px::isFinite (y.left) && px::isFinite (y.right); }
        check (finite, "bad and huge sounds come to no bad number");
        const In quiet (48000 * 20); const Pair t = play (s, quiet);
        check (top (t.l, 0.95) < 1e-3, "and it recovers (" + num (top (t.l, 0.95)) + ")");
        S a = made (48000, down (modes[0].p)), b = made (48000, down (modes[0].p));
        for (float bad : { inf, nan }) { P p; p.amount = p.cutoff = p.reso = p.weight = p.weightHz = p.narrow = p.ring = p.ringHz = p.warble = p.warbleHz = p.smear = p.room = p.drive = p.edge = p.lastHz = p.press = p.soft = p.leak = p.breathe = p.breatheHz = p.water.wide = p.water.chorus = p.water.vast = p.water.drift = p.water.chorusHz = p.water.driftHz = p.water.vastSeconds = bad; p.slope = 4; b.setParams (p); }
        const In x = hits (48000, 1);
        check (worst (play (a, x), play (b, x)) == 0, "a bad setting leaves it as it was");
        P low, high; low.amount = 1; high.amount = 1;
        low.cutoff = low.reso = low.weight = low.weightHz = low.narrow = low.ring = low.ringHz = low.warble = low.warbleHz = low.smear = low.room = low.drive = low.edge = low.lastHz = -1e9f; low.slope = -5;
        high.cutoff = high.reso = high.weight = high.weightHz = high.narrow = high.ring = high.ringHz = high.warble = high.warbleHz = high.smear = high.room = high.drive = high.edge = high.lastHz = 1e9f; high.slope = 50; high.amount = 50;
        P lo, hi; lo.amount = hi.amount = 1;
        lo.cutoff = 120; lo.slope = 1; lo.reso = 0; lo.weight = 0; lo.weightHz = 30; lo.narrow = 0; lo.ring = 0; lo.ringHz = 40; lo.warble = 0; lo.warbleHz = 0.05f; lo.smear = 0; lo.room = 0; lo.drive = 0; lo.edge = 0; lo.lastHz = 500;
        hi.cutoff = 20000; hi.slope = 4; hi.reso = 1; hi.weight = 12; hi.weightHz = 160; hi.narrow = 1; hi.ring = 1; hi.ringHz = 1200; hi.warble = 1; hi.warbleHz = 8; hi.smear = 1; hi.room = 1; hi.drive = 1; hi.edge = 1; hi.lastHz = 16000;
        check (worst (play (48000, low, x), play (48000, lo, x)) == 0 && worst (play (48000, high, x), play (48000, hi, x)) == 0, "a setting out of range is held to its range");
    }
    {
        // reset is as new, to the bit.
        S a = made (48000, down (modes[1].p)); play (a, hits (48000, 1)); a.reset();
        S b = made (48000, down (modes[1].p));
        const In x = hits (48000, 1);
        check (worst (play (a, x), play (b, x)) == 0, "after a reset it is as new");
    }

    // A setting that is moved arrives where one that was there from the start is. And so
    // does one moved from 0, at rest.
    {
        const std::vector<std::pair<std::string, std::function<void (P&)>>> sets {
            { "cutoff", [] (P& p) { p.cutoff = 900; } }, { "slope", [] (P& p) { p.slope = 2; } }, { "reso", [] (P& p) { p.reso = 1; } }, { "weight", [] (P& p) { p.weight = 3; } }, { "weight at", [] (P& p) { p.weightHz = 120; } },
            { "narrow", [] (P& p) { p.narrow = 0.3f; } }, { "ring", [] (P& p) { p.ring = 0.9f; } }, { "ring at", [] (P& p) { p.ringHz = 77; } }, { "smear", [] (P& p) { p.smear = 1; } }, { "room", [] (P& p) { p.room = 1; } },
            { "drive", [] (P& p) { p.drive = 0.9f; } }, { "edge", [] (P& p) { p.edge = 0; p.drive = 0.9f; } }, { "last", [] (P& p) { p.lastHz = 500; } }, { "amount", [] (P& p) { p.amount = 0.3f; } } };
        // Long: the room drifts, and the drive remembers the peak for 20 s (D-68).
        const In x = sine (48000, 40, 100, 0.4);
        for (const auto& c : sets) for (bool rest : { false, true })
        {
            const P base = changed (down (modes[0].p), [] (P& p) { p.ring = 0.4f; p.cutoff = 200; }), to = changed (base, c.second);
            S a = made (48000, rest ? changed (base, [] (P& p) { p.amount = 0; }) : base), b = made (48000, to);
            play (a, sine (48000, 1, 100, 0.4));
            a.setParams (to);
            const Pair u = play (a, x), v = play (b, x);
            const double p = dB (power (u.l, 0.75)) - dB (power (v.l, 0.75));
            check (std::fabs (p) < 0.1, c.first + (rest ? ", from rest," : ",") + " arrives (" + num (p) + " dB)");
        }
    }
    {
        // Bad numbers are silence, and huge ones are held, on either side.
        float inf, nan; fill (inf, 0x7f800000u); fill (nan, 0x7fc00000u);
        for (float bad : { inf, nan }) for (int side : { 0, 1 })
        {
            S a = made (48000, down (modes[1].p)), b = made (48000, down (modes[1].p));
            Noise n; double w = 0;
            for (int i = 0; i < 24000; ++i) { F x { 0.3f * n.next(), 0.3f * n.next() }, y = x; if (i % 50 == 9) { (side ? x.right : x.left) = bad; (side ? y.right : y.left) = 0.0f; } const F p = run (a, x), q = run (b, y); w = std::max ({ w, double (std::fabs (p.left - q.left)), double (std::fabs (p.right - q.right)) }); }
            check (w == 0, "a bad number is silence (" + num (w) + ")");
        }
        for (int side : { 0, 1 })
        {
            S a = made (48000, down (modes[1].p)), b = made (48000, down (modes[1].p));
            double w = 0;
            for (int i = 0; i < 4000; ++i) { F x, y; if (i == 9) { (side ? x.right : x.left) = 3.0e7f; (side ? y.right : y.left) = 1.0e6f; } const F p = run (a, x), q = run (b, y); w = std::max ({ w, double (std::fabs (p.left - q.left)), double (std::fabs (p.right - q.right)) }); }
            check (w == 0, "a huge one is held to a million (" + num (w) + ")");
        }
    }
    {
        // As new after a reset, underground too, whatever was in it.
        S a = made (48000, down (modes[0].p)), b = made (48000, down (modes[0].p));
        play (a, hits (48000, 1.013, 1.0f)); a.reset();
        const In x = hits (48000, 1);
        check (worst (play (a, x), play (b, x)) == 0, "underground: after a reset it is as new");
        P lo = down (modes[0].p), hi = lo; lo.warble = hi.warble = 1; lo.weightHz = -1; hi.weightHz = 30; lo.warbleHz = -1; hi.warbleHz = 0.05f;
        check (worst (play (48000, lo, x), play (48000, hi, x)) == 0, "weight's place and the warble's speed are held to their least");
        // Half way down, half the room: as all the way down, with half asked for. Through low
        // filters, so that what else half way changes is not in it.
        auto rooms = [&] (float amount, float room) { return dB (power (play (48000, changed (bare(), [=] (P& p) { p.amount = amount; p.room = room; }), noise (48000, 2)).l, 0.5)); };
        const double h = rooms (0.5f, 1.0f) - rooms (1.0f, 0.5f);
        check (std::fabs (h) < 0.05, "half way down there is half of the room (" + num (h) + " dB)");
    }
    {
        // What is fed back in the ring never passes 2.
        const double p = top (play (48000, changed (bare(), [] (P& q) { q.ring = 1; q.ringHz = 40; }), sine (48000, 2, 40, 100)).l);
        check (p < 64, "a sound of 100 on the ring's own pitch comes to " + num (p));
        // A changed slope with the filter open, where the clearing would be a step.
        const P a = changed (bare(), [] (P& q) { q.slope = 2; }), b = changed (bare(), [] (P& q) { q.slope = 4; });
        S s = made (48000, a); std::vector<double> o; const In x = sine (48000, 2, 60, 0.4);
        for (int i = 0; i < int (x.size()); ++i) { if (i % 12000 == 200) s.setParams ((i / 12000) % 2 ? a : b); o.push_back (run (s, x[std::size_t (i)]).left); }
        check (step (o, 100) < 0.0015, "a changed slope with the filter open does not click (" + num (step (o, 100)) + ")");
    }
    for (int which : { 0, 1 })
    {
        // Started at the top of a wave, with a ring and then with a room.
        const P p = changed (bare(), [which] (P& q) { q.cutoff = 300; q.slope = 2; if (which == 0) { q.ring = 1; q.ringHz = 40; } else q.room = 1; });
        S s = made (48000, changed (p, [] (P& q) { q.amount = 0; }));
        const In x = sine (48000, 1, 30, 0.4); std::vector<double> o;
        const int start = 400 + 1600 * 9;
        for (int i = 0; i < int (x.size()); ++i) { if (i == start) s.setParams (p); o.push_back (run (s, x[std::size_t (i)]).left); }
        const double m = step (o, std::size_t (start + 300));
        check (m < 0.0006, std::string ("started at the top of a wave, the ") + (which ? "room" : "ring") + " has no step in it (" + num (m) + ")");
    }
    {
        // The room's tail is let out when it is turned off.
        S t = made (48000, changed (bare(), [] (P& q) { q.room = 1; }));
        play (t, noise (48000, 1)); t.setParams (bare());
        const Pair z = play (t, In (9600));
        check (dB (power (z.l, 0.75)) > -90, "turned off, the room's tail is let out (" + num (dB (power (z.l, 0.75))) + " dB)");
    }

    {
        // What the water is set to reaches it, and is held to its range before the amount is in it.
        const In x = noise (48000, 2);
        const Pair own = play (48000, down (modes[1].p), x);
        for (const auto& m : { std::function<void (P&)> ([] (P& p) { p.water.chorusHz = 5; }), std::function<void (P&)> ([] (P& p) { p.water.driftHz = 0.4f; }), std::function<void (P&)> ([] (P& p) { p.water.vastSeconds = 1; }) })
            check (worst (play (48000, changed (down (modes[1].p), m), x), own) > 1e-4, "the water's speeds and length reach it");
        P over = down (modes[1].p, 0.5f), full = over;
        over.water.wide = over.water.chorus = over.water.vast = over.water.drift = over.press = 5;
        full.water.wide = full.water.chorus = full.water.vast = full.water.drift = full.press = 1;
        check (worst (play (48000, over, x), play (48000, full, x)) == 0, "half way down, too much is as much as there is");
    }
    {
        // The slowest warble is its own.
        P a = changed (bare(), [] (P& q) { q.warble = 1; q.warbleHz = 0.05f; }), b = a;
        b.warbleHz = 0.1f;
        check (worst (play (48000, a, sine (48000, 2, 200, 0.4)), play (48000, b, sine (48000, 2, 200, 0.4))) > 0.01, "a warble of 0.05 a second is not one of 0.1");
        // What the steep filters held is not let out when the slope is steep again.
        P steep = changed (bare(), [] (P& q) { q.cutoff = 300; q.slope = 4; }), flat = steep;
        flat.slope = 1;
        S s = made (48000, steep);
        play (s, sine (48000, 1.0017, 100, 0.8)); s.setParams (flat); play (s, In (48000 * 4)); s.setParams (steep);
        const double old = top (play (s, In (24000)).l);
        check (old < 1e-9, "a changed slope lets out nothing old (" + num (old) + ")");
        // The room's tail, turned off: all that one with no room does not have.
        const P with = changed (bare(), [] (P& q) { q.room = 1; });
        S t = made (48000, with), u = made (48000, bare());
        play (t, noise (48000, 1)); play (u, noise (48000, 1)); t.setParams (bare());
        const Pair a1 = play (t, In (4800)), b1 = play (u, In (4800));
        std::vector<double> d; for (std::size_t i = 2400; i < 4800; ++i) d.push_back (a1.l[i] - b1.l[i]);
        check (dB (power (d)) > -70, "the room's tail is let out when it is turned off (" + num (dB (power (d))) + " dB)");
    }
    std::printf ("%s\n", fails ? "BELOW: FAILED" : "BELOW: all passed");
    return fails ? 1 : 0;
}
