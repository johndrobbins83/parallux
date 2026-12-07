// The texture field (D-83): a bed of noise beside the sound, never in place of it. Four sources
// (white, pink, air, tape), banded at the plugin's own crossovers or following the sound's
// balance of low, middle and high, with its own width and position, pushed down while the sound
// plays, and stopped when there is no sound to sit under.
//
// What it returns is the bed alone, to be added to the wet. Off, it is exactly 0 and nothing in
// it runs. It holds itself under full scale (rule 6): as it is up to 0.5, then softly to 1.
//
// Level is the bed's RMS: 0 dB is -12 dBFS, whichever source and band. Each source is band-
// limited to 20 kHz and its levels are worked out from its filters' own responses, not by
// listening to noise, so they are exact and the same at every rate.
//
// The noise is seeded: a render is the same every time (the rest of D-1's noise generator).
#pragma once
#include "engine/crossover.h"
#include "engine/finite.h"
#include "engine/ms.h"
#include "engine/pan.h"
#include "engine/realtime.h"
#include "engine/smooth.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>

namespace px {

enum class TextureType { white = 0, pink, air, tape };
enum class TextureBand { follow = 0, low, mid, high, full };

struct TextureParams
{
    TextureType type = TextureType::pink;   // tex.type
    TextureBand band = TextureBand::follow; // tex.band
    float levelDb = -61.0f;                 // tex.level: -60 to 0, and off at or under -60.5
    float width = 1.6f;                     // tex.width, 0-2
    float pan = 0.0f;                       // tex.pan, -1 to +1 (John, D-83)
    float duck = 0.0f;                      // tex.duck, 0-1: 36 dB at most
    float stopMs = 1500.0f;                 // tex.stop, 0-3000: silence before the bed stops
    float fadeMs = 300.0f;                  // tex.fade, 0-4000: 0 a hard stop
    float lowMid = 160.0f, midHigh = 3200.0f;   // the plugin's crossovers
};

// xorshift32, as on the page: -1 to just under 1, variance a third.
class Noise
{
public:
    explicit Noise (std::uint32_t seed = 1) noexcept : s_ (seed ? seed : 1u) {}
    void seed (std::uint32_t s) noexcept { s_ = s ? s : 1u; }
    float next() noexcept
    {
        std::uint32_t x = s_;
        x ^= x << 13; x ^= x >> 17; x ^= x << 5;
        s_ = x;
        return float (double (x) / 2147483648.0 - 1.0);
    }
private:
    std::uint32_t s_;
};

class Texture
{
public:
    static constexpr int kTypes = 4, kBands = 3;

    void prepare (double sampleRate)
    {
        sr_ = sampleRate;
        design();
        for (auto& pair : split_) for (auto& s : pair) { s.prepare (sampleRate); s.setFrequencies (p_.lowMid, p_.midHigh); s.snap(); }
        key_.prepare (sampleRate); key_.setFrequencies (p_.lowMid, p_.midHigh); key_.snap();
        grid();
        shares();
        for (auto* s : { &level_, &mid_, &side_ }) s->prepare (sampleRate, 20.0f);
        pan_.prepare (sampleRate, 20.0f);
        hold_ = int (std::lround (0.025 * sampleRate));
        fall_ = std::exp (-1.0 / (0.01 * sampleRate));
        att_ = 1.0 - std::exp (-1.0 / (0.005 * sampleRate));
        // The bed comes back to within 3 dB of full in 250 ms (John, D-83).
        rel_ = 1.0 - std::exp (-std::log (12.0) / (0.25 * sampleRate));
        keyKeep_ = 1.0 / (1.5 * sampleRate);
        open_ = 1.0 / (0.02 * sampleRate);
        driftStep_ = int (std::lround (0.4 * sampleRate));
        fadeLen_ = std::max (1, int (std::lround (0.02 * sampleRate)));
        aim();
        reset();
    }

    void reset() noexcept
    {
        noise_[0][0].seed (0x9e3779b9u); noise_[1][0].seed (0x85ebca6bu); noise_[0][1].seed (0x27d4eb2fu); noise_[1][1].seed (0x165667b1u);
        walk_.seed (0xc2b2ae35u);
        for (auto& ch : state_) for (auto& sl : ch) for (auto& t : sl) t.reset();
        for (auto& pair : split_) for (auto& s : pair) s.reset();
        key_.reset();
        env_ = 0.0; envHold_ = 0; duckDb_ = 0.0; quiet_ = 1 << 30; gate_ = 0.0;
        pow_ = { 0.0, 0.0, 0.0 }; w_ = { 1.0, 1.0, 1.0 }; count_ = 0;
        driftFrom_ = driftTo_ = 0.0; driftLeft_ = 0;
        from_ = to_ = want_; fade_ = 0; slot_ = 0;
        snap();
    }

    void snap() noexcept
    {
        for (auto* s : { &level_, &mid_, &side_, &pan_ }) s->snap (s->target());
        for (auto& pair : split_) for (auto& s : pair) s.snap();
        key_.snap();
        from_ = to_ = want_; fade_ = 0;
    }

    // A bad number leaves that setting as it was (D-29).
    void setParams (const TextureParams& p) noexcept
    {
        const int type = int (p.type), band = int (p.band);
        if (type >= 0 && type < kTypes) p_.type = p.type;
        if (band >= 0 && band <= int (TextureBand::full)) p_.band = p.band;
        take (p.levelDb, p_.levelDb, -61.0f, 0.0f);
        take (p.width, p_.width, 0.0f, 2.0f);
        take (p.pan, p_.pan, -1.0f, 1.0f);
        take (p.duck, p_.duck, 0.0f, 1.0f);
        take (p.stopMs, p_.stopMs, 0.0f, 3000.0f);
        take (p.fadeMs, p_.fadeMs, 0.0f, 4000.0f);
        float lm = p_.lowMid, mh = p_.midHigh;
        take (p.lowMid, lm, 40.0f, 800.0f);
        take (p.midHigh, mh, 800.0f, 12000.0f);
        if (lm != p_.lowMid || mh != p_.midHigh)
        {
            p_.lowMid = lm; p_.midHigh = mh;
            for (auto& pair : split_) for (auto& s : pair) s.setFrequencies (lm, mh);
            key_.setFrequencies (lm, mh);
            shares();
        }
        aim();
    }

    // Whether it adds anything, now or while it moves.
    bool active() const noexcept { return level_.target() != 0.0f || level_.current() != 0.0f; }

    struct Out { float left = 0.0f, right = 0.0f; };

    // From the dry as it comes in: the bed, to add to the wet.
    Out process (const float& left, const float& right) noexcept PX_NONBLOCKING
    {
        // Off: nothing runs, and it starts again closed, opening in 20 ms with the sound.
        if (! active()) { gate_ = 0.0; env_ = 0.0; quiet_ = 1 << 30; return {}; }
        const float level = level_.next(), gMid = mid_.next(), gSide = side_.next(), pan = pan_.next();
        const float l = finiteOrZero (left), r = finiteOrZero (right);

        // One level for the duck and the gate: at once to the peak, held 25 ms, then down. A held
        // note down to 40 Hz is a steady level, and its zero crossings are not silence.
        const double x = std::min (1.0e6, double (std::max (std::fabs (l), std::fabs (r))));
        if (x >= env_) { env_ = x; envHold_ = hold_; }
        else if (envHold_ > 0) --envHold_;
        else { env_ *= fall_; if (env_ < 1.0e-20) env_ = 0.0; }

        // The gate: under -60 dBFS for Stop after, the bed ends over Fade out, on an S-curve; back
        // in 20 ms with the sound. Gaps shorter than Stop after are filled.
        quiet_ = env_ > 0.001 ? 0 : std::min (quiet_ + 1, 1 << 30);
        if (double (quiet_) <= double (p_.stopMs) * 0.001 * sr_) gate_ = std::min (1.0, gate_ + open_);
        else gate_ = std::max (0.0, gate_ - 1.0 / std::max (0.005 * sr_, double (p_.fadeMs) * 0.001 * sr_));

        // The duck: every dB the sound is over -50 dBFS, the bed down by the amount, 36 dB at most.
        const double want = double (p_.duck) * std::clamp (20.0 * std::log10 (env_ + 1.0e-9) + 50.0, 0.0, 36.0);
        duckDb_ += (want - duckDb_) * (want > duckDb_ ? att_ : rel_);
        if (duckDb_ < 1.0e-9) duckDb_ = 0.0;

        // The key for Follow: the sound's own balance over the last 1.5 s.
        const auto kb = key_.process (0.5f * (l + r));
        pow_[0] += (double (kb.low) * kb.low - pow_[0]) * keyKeep_;
        pow_[1] += (double (kb.mid) * kb.mid - pow_[1]) * keyKeep_;
        pow_[2] += (double (kb.high) * kb.high - pow_[2]) * keyKeep_;
        if (++count_ >= 64) { count_ = 0; follow(); }

        if (fade_ == 0 && (from_.type != want_.type || from_.band != want_.band)) { to_ = want_; fade_ = fadeLen_; }

        if (gate_ <= 0.0)
        {
            // Nothing heard: the noise is not made, and the next sound starts it where it was.
            settle();
            return {};
        }

        // Tape drifts a little: a new level every 0.4 s, eased into, 1.5 dB either way.
        double drift = 1.0;
        if (from_.type == TextureType::tape || to_.type == TextureType::tape)
        {
            if (--driftLeft_ <= 0) { driftFrom_ = driftTo_; driftTo_ = walk_.next(); driftLeft_ = driftStep_; }
            const double f = 0.5 - 0.5 * std::cos (3.141592653589793 * (1.0 - double (driftLeft_) / driftStep_));
            const double d = std::pow (10.0, 1.5 * (driftFrom_ + (driftTo_ - driftFrom_) * f) / 20.0);
            const double t = from_.type == to_.type ? 1.0 : (to_.type == TextureType::tape ? 1.0 - double (fade_) / fadeLen_ : double (fade_) / fadeLen_);
            drift = 1.0 + (d - 1.0) * t;
        }

        float v[2];
        for (int c = 0; c < 2; ++c) v[c] = stream (c);
        settle();

        const double g = double (level) * (0.5 - 0.5 * std::cos (3.141592653589793 * gate_)) * drift * std::pow (10.0, -duckDb_ / 20.0);
        // Position as the page had it, where John set it: a balance at constant power, so a wide bed
        // panned hard keeps all of itself in the near ear.
        const PanGains pg = panGains (pan);
        Out o;
        decode ({ gMid * v[0], gSide * v[1] }, o.left, o.right);
        o.left *= pg.left; o.right *= pg.right;
        o.left = bound (float (o.left * g));
        o.right = bound (float (o.right * g));
        return o;
    }

    // For the tests: a source's share of its power in each band, at the crossovers now set.
    const std::array<double, kBands>& share (TextureType t) const noexcept { return share_[std::size_t (t)]; }
    std::array<double, kBands> weights() const noexcept { return w_; }
    double duckDb() const noexcept { return duckDb_; }
    double gate() const noexcept { return gate_; }
    // For the page's picture: how loud the sound coming in is (linear peak, held), and how much of
    // the bed its gate and duck let through now, 0 to 1, before the level. Read-only.
    double heard() const noexcept { return env_; }
    double open() const noexcept
    {
        if (! active()) return 0.0;
        return (0.5 - 0.5 * std::cos (3.141592653589793 * gate_)) * std::pow (10.0, -duckDb_ / 20.0);
    }
    bool changing() const noexcept { return fade_ > 0; }
    // A source's power at a frequency, in dB against its level at 1 kHz.
    double responseDb (TextureType t, double hz) const noexcept
    {
        const Chain& k = chain_[std::size_t (t)];
        return 10.0 * std::log10 (powerAt (k, 6.283185307179586 * hz / sr_) / powerAt (k, 6.283185307179586 * 1000.0 / sr_));
    }

private:
    struct Choice { TextureType type = TextureType::pink; TextureBand band = TextureBand::follow; };

    struct Biquad
    {
        double b0 = 1, b1 = 0, b2 = 0, a1 = 0, a2 = 0;
        // |H|^2 at w radians a sample.
        double power (double w) const noexcept
        {
            const double c1 = std::cos (w), s1 = std::sin (w), c2 = std::cos (2 * w), s2 = std::sin (2 * w);
            const double nr = b0 + b1 * c1 + b2 * c2, ni = -(b1 * s1 + b2 * s2);
            const double dr = 1 + a1 * c1 + a2 * c2, di = -(a1 * s1 + a2 * s2);
            return (nr * nr + ni * ni) / (dr * dr + di * di);
        }
    };
    struct BiquadState
    {
        double z1 = 0, z2 = 0;
        float run (const Biquad& k, float x) noexcept
        {
            const double y = k.b0 * x + z1;
            z1 = k.b1 * x - k.a1 * y + z2;
            z2 = k.b2 * x - k.a2 * y;
            if (std::fabs (z1) < 1.0e-25) z1 = 0.0;
            if (std::fabs (z2) < 1.0e-25) z2 = 0.0;
            return float (y);
        }
    };

    // Pink: thirteen first-order steps an octave apart from 5 Hz, each falling 3 dB, so -3 dB an
    // octave from 20 Hz to 12.8 kHz, with poles and zeros at fixed frequencies so
    // the slope is the same at every rate.
    static constexpr int kPink = 13;
    // Up to: thirteen pink steps, and four biquads.
    struct Chain { int pink = 0; int quads = 0; std::array<Biquad, 4> q {}; std::array<double, kPink> pole {}, zero {}; };
    struct ChainState
    {
        std::array<BiquadState, 4> q {};
        std::array<double, kPink> x {}, y {};
        void reset() noexcept { q = {}; x = {}; y = {}; }
    };

    static Biquad rbj (int kind, double f, double q, double rate, double db = 0.0) noexcept
    {
        const double w = 6.283185307179586 * std::min (f, 0.45 * rate) / rate, c = std::cos (w), s = std::sin (w), a = s / (2 * q);
        Biquad k;
        double a0;
        if (kind == 2)
        {
            const double A = std::pow (10.0, db / 40.0);
            k.b0 = 1 + a * A; k.b1 = -2 * c; k.b2 = 1 - a * A; a0 = 1 + a / A; k.a1 = -2 * c; k.a2 = 1 - a / A;
        }
        else
        {
            k.b0 = kind == 0 ? (1 - c) / 2 : (1 + c) / 2; k.b1 = kind == 0 ? 1 - c : -(1 + c); k.b2 = k.b0;
            a0 = 1 + a; k.a1 = -2 * c; k.a2 = 1 - a;
        }
        k.b0 /= a0; k.b1 /= a0; k.b2 /= a0; k.a1 /= a0; k.a2 /= a0;
        return k;
    }

    void design() noexcept
    {
        enum { lp = 0, hp = 1, peak = 2 };
        const double rate = sr_, top = std::min (20000.0, 0.45 * rate);
        // Every source ends with 20 kHz, 24 dB an octave (Butterworth), so its level counts only what
        // can be heard, at any rate.
        auto roof = [&] (Chain& c) { c.q[c.quads++] = rbj (lp, top, 0.5411961, rate); c.q[c.quads++] = rbj (lp, top, 1.3065630, rate); };
        for (auto& c : chain_) c = Chain {};
        roof (chain_[0]);
        Chain& pink = chain_[1];
        pink.pink = kPink;
        for (int i = 0; i < kPink; ++i)
        {
            const double f = 5.0 * std::exp2 (double (i));
            pink.pole[std::size_t (i)] = std::exp (-6.283185307179586 * f / rate);
            pink.zero[std::size_t (i)] = std::exp (-6.283185307179586 * f * 1.41421356 / rate);
        }
        roof (pink);
        Chain& air = chain_[2];
        air.q[air.quads++] = rbj (hp, 5000, 0.70710678, rate);
        air.q[air.quads++] = rbj (hp, 5000, 0.70710678, rate);
        roof (air);
        Chain& tape = chain_[3];
        tape.q[tape.quads++] = rbj (hp, 400, 0.6, rate);
        tape.q[tape.quads++] = rbj (peak, 5000, 0.7, rate, 4.0);
        tape.q[tape.quads++] = rbj (lp, 12000, 0.6, rate);
        tape.q[tape.quads++] = rbj (lp, top, 0.70710678, rate);
    }

    float colour (int c, int slot, TextureType t, float x) noexcept
    {
        const Chain& k = chain_[std::size_t (t)];
        ChainState& s = state_[std::size_t (c)][std::size_t (slot)][std::size_t (t)];
        double v = x;
        for (int i = 0; i < k.pink; ++i)
        {
            // (1 - z e^-jw) / (1 - p e^-jw), matched to the analogue step.
            const double y = v - k.zero[std::size_t (i)] * s.x[std::size_t (i)] + k.pole[std::size_t (i)] * s.y[std::size_t (i)];
            s.x[std::size_t (i)] = v; s.y[std::size_t (i)] = std::fabs (y) < 1.0e-25 ? 0.0 : y;
            v = y;
        }
        float f = float (v);
        for (int i = 0; i < k.quads; ++i) f = s.q[std::size_t (i)].run (k.q[std::size_t (i)], f);
        return f;
    }

    // One noise, coloured, normalised and banded. While the source or band changes, the last
    // choice and the new one are both made, each from its own noise through its own filters, so
    // the two share nothing and an equal-power crossing over 20 ms keeps the level exactly.
    float stream (int c) noexcept
    {
        const float a = colour (c, slot_, from_.type, noise_[c][slot_].next()) * norm_[std::size_t (from_.type)];
        const float old = shape (split_[c][slot_], from_, a);
        if (fade_ == 0) return old;
        const int n = 1 - slot_;
        const float b = colour (c, n, to_.type, noise_[c][n].next()) * norm_[std::size_t (to_.type)];
        const float now = shape (split_[c][n], to_, b);
        const float x = 1.5707963f * float (fade_) / float (fadeLen_);
        return old * std::sin (x) + now * std::cos (x);
    }

    float shape (BandSplitter& split, const Choice& k, float raw) const noexcept
    {
        if (k.band == TextureBand::full) return raw;
        const BandSplitter::Bands s = split.process (raw);
        const auto& sh = share_[std::size_t (k.type)];
        // A band the source hardly reaches is lifted 24 dB at most: Air in the low band stays near
        // silent rather than a rumble lifted out of nothing.
        auto n = [&sh] (std::size_t b) { return float (std::min (16.0, 1.0 / std::sqrt (std::max (1.0e-12, sh[b])))); };
        switch (k.band)
        {
            case TextureBand::low:    return s.low * n (0);
            case TextureBand::mid:    return s.mid * n (1);
            case TextureBand::high:   return s.high * n (2);
            case TextureBand::follow: return float (w_[0] * s.low + w_[1] * s.mid + w_[2] * s.high);
            case TextureBand::full:   break;
        }
        return raw;
    }

    static double powerAt (const Chain& k, double w) noexcept
    {
        double p = 1.0;
        for (int j = 0; j < k.pink; ++j)
        {
            const double z = k.zero[std::size_t (j)], q = k.pole[std::size_t (j)];
            p *= (1 - 2 * z * std::cos (w) + z * z) / (1 - 2 * q * std::cos (w) + q * q);
        }
        for (int j = 0; j < k.quads; ++j) p *= k.q[std::size_t (j)].power (w);
        return p;
    }

    void settle() noexcept { if (fade_ > 0 && --fade_ == 0) { from_ = to_; slot_ = 1 - slot_; } }

    // Follow: the bed has the sound's balance of low, middle and high (John, D-83), at the same
    // level; 18 dB at most in any band. Nothing heard, the source's own balance.
    void follow() noexcept
    {
        const auto& s = share_[std::size_t (to_.type)];
        const double sum = pow_[0] + pow_[1] + pow_[2];
        for (std::size_t b = 0; b < 3; ++b)
        {
            const double t = sum < 1.0e-10 ? s[b] : pow_[b] / sum;
            w_[b] += (std::min (8.0, std::sqrt (t / std::max (1.0e-9, s[b]))) - w_[b]) * 0.05;
        }
    }

    // As it is up to 0.5, then softly to 1 at most.
    static float bound (float y) noexcept
    {
        const float a = std::fabs (y);
        if (a <= 0.5f) return y;
        const float out = 0.5f * (1.0f + std::tanh ((a - 0.5f) / 0.5f));
        return y < 0.0f ? -out : out;
    }

    // The frequencies the levels are worked out at: 0, then 1 Hz to the top, a thousand steps
    // evenly by the octave.
    static constexpr int kGrid = 1024;
    void grid() noexcept
    {
        const double nyq = 0.5 * sr_;
        for (int i = 0; i < kGrid; ++i)
        {
            const double f = i == 0 ? 0.0 : std::exp (std::log (nyq) * double (i - 1) / double (kGrid - 2));
            w0_[std::size_t (i)] = 6.283185307179586 * std::min (f, nyq) / sr_;
        }
        // Trapezoids, so a mean over the grid is the mean over all frequencies.
        for (int i = 0; i < kGrid; ++i)
        {
            const double lo = i > 0 ? w0_[std::size_t (i - 1)] : 0.0, hi = i < kGrid - 1 ? w0_[std::size_t (i + 1)] : w0_[std::size_t (i)];
            dw_[std::size_t (i)] = 0.5 * (hi - lo) / 3.141592653589793;
            tan_[std::size_t (i)] = std::tan (0.5 * std::min (w0_[std::size_t (i)], 3.14159));
        }
        for (int t = 0; t < kTypes; ++t)
        {
            const Chain& k = chain_[std::size_t (t)];
            double total = 0.0;
            for (int i = 0; i < kGrid; ++i)
            {
                const double p = powerAt (k, w0_[std::size_t (i)]);
                colourPow_[std::size_t (t)][std::size_t (i)] = p;
                total += p * dw_[std::size_t (i)];
            }
            // Uniform noise has a variance of a third; 0 dB is a bed at -12 dBFS.
            norm_[std::size_t (t)] = float (std::pow (10.0, -12.0 / 20.0) / std::sqrt (total / 3.0));
        }
    }

    // Each source's share in each band, from the crossovers' own responses (Butterworth, squared).
    void shares() noexcept
    {
        const double g1 = std::tan (3.141592653589793 * p_.lowMid / sr_), g2 = std::tan (3.141592653589793 * p_.midHigh / sr_);
        for (int t = 0; t < kTypes; ++t)
        {
            std::array<double, 3> e { 0, 0, 0 };
            double total = 0.0;
            for (int i = 0; i < kGrid; ++i)
            {
                const double r1 = std::pow (tan_[std::size_t (i)] / g1, 4), r2 = std::pow (tan_[std::size_t (i)] / g2, 4);
                const double lo1 = 1 / (1 + r1), hi1 = r1 / (1 + r1), lo2 = 1 / (1 + r2), hi2 = r2 / (1 + r2);
                const double p = colourPow_[std::size_t (t)][std::size_t (i)] * dw_[std::size_t (i)];
                e[0] += p * lo1 * lo1; e[1] += p * hi1 * hi1 * lo2 * lo2; e[2] += p * hi1 * hi1 * hi2 * hi2;
                total += p;
            }
            for (std::size_t b = 0; b < 3; ++b) share_[std::size_t (t)][b] = e[b] / total;
        }
    }

    void aim() noexcept
    {
        level_.setTarget (p_.levelDb <= -60.5f ? 0.0f : float (std::pow (10.0, double (p_.levelDb) / 20.0)));
        // Width: 0 one noise in the middle, 1 two that share nothing, 2 the sides at root 2 over
        // the middle (gentle, John, D-83); the same level in each ear at any width.
        const double x = p_.width, k = x <= 1.0 ? x : 1.0 + (x - 1.0) * (1.41421356 - 1.0), n = 1.0 / std::sqrt (1.0 + k * k);
        mid_.setTarget (float (n));
        side_.setTarget (float (k * n));
        pan_.setTarget (p_.pan);
        want_ = { p_.type, p_.band };
    }

    static void take (const float& from, float& to, float low, float high) noexcept { if (isFinite (from)) to = std::clamp (from, low, high); }


    TextureParams p_;
    double sr_ = 48000.0;
    std::array<Chain, kTypes> chain_ {};
    std::array<std::array<std::array<ChainState, kTypes>, 2>, 2> state_ {};
    std::array<float, kTypes> norm_ {};
    std::array<std::array<double, kBands>, kTypes> share_ {};
    std::array<std::array<double, kGrid>, kTypes> colourPow_ {};
    std::array<double, kGrid> w0_ {}, dw_ {}, tan_ {};
    BandSplitter split_[2][2], key_;
    Noise noise_[2][2], walk_;
    Smooth level_, mid_, side_, pan_;
    Choice want_, from_, to_;
    int slot_ = 0, fade_ = 0, fadeLen_ = 1, hold_ = 1, envHold_ = 0, quiet_ = 1 << 30, count_ = 0, driftLeft_ = 0, driftStep_ = 1;
    double env_ = 0, fall_ = 0, att_ = 1, rel_ = 1, duckDb_ = 0, gate_ = 0, keyKeep_ = 0, open_ = 1;
    double driftFrom_ = 0, driftTo_ = 0;
    std::array<double, 3> pow_ {}, w_ { 1, 1, 1 };
};

} // namespace px
