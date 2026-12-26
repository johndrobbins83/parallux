// The granular cloud (D-88): short pieces of the sound, cut from the last 4 s of it, each with its
// own pitch (held to a scale), its own place left to right, and a chance of playing backwards,
// scattered beside the sound. Freeze stops the writing, so the grains go on playing what was
// there, a pad that holds while the sound moves on. It stops once the grains begun before it have
// ended (a grain's length at most): one of those, gaining on the newest sound, would read past it
// if the writing stopped under it.
//
// What it returns is the cloud alone, to be added to the wet. At Mix 0 it is exactly 0. It holds
// itself under full scale (rule 6): as it is up to 0.5, then softly to 1.
//
// As the page had it, with John's choices: a grain is never louder than the sound, so a thin cloud
// is quieter; Shape is Smooth (Hann) or Clear (flat over its middle half); Timing goes from even
// to random. Grains come from the middle of the sound (L+R).
//
// The buffer and the grains are made in prepare(); nothing is made while it plays. Seeded, so a
// render is the same every time.
#pragma once
#include "above/soothe.h"
#include "engine/finite.h"
#include "engine/pan.h"
#include "engine/realtime.h"
#include "engine/smooth.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <vector>

namespace px {

// The three sevenths are chords, not scales: the grains land on its four notes (D-186).
enum class GrainScale { off = 0, octaves, fifths, major, minor, dom7, maj7, min7 };
// Grains thrown an octave up, down or either way, whatever the scatter (D-186).
enum class GrainOctave { off = 0, up, down, both };
enum class GrainShape { smooth = 0, clear };

struct GrainParams
{
    float mix = 0.0f;                       // grain.mix, 0-1
    float sizeMs = 120.0f;                  // grain.size, 20-500
    float density = 8.0f;                   // grain.density, 1-40 a second
    float pitch = 0.0f;                     // grain.pitch, -24 to +24 semitones
    float spread = 0.2f;                    // grain.spread, 0-1: two octaves either way at 1
    GrainScale scale = GrainScale::fifths;  // grain.scale
    float position = 0.3f;                  // grain.position, 0-1: reach back, 1 s at 1
    float panSpread = 0.6f;                 // grain.panSpread, 0-1
    float reverse = 0.0f;                   // grain.reverse, 0-1: the chance
    bool freeze = false;                    // grain.freeze
    GrainShape shape = GrainShape::smooth;  // grain.shape (John, D-88)
    float timing = 0.5f;                    // grain.timing, 0 even to 1 random (John, D-88)
    float room = 0.0f;                      // grain.room, 0-1: the cloud sent to the room (John, D-94);
                                            // the chain does the sending
    float soften = 0.0f;                    // grain.soften, 0-1: no ticks (John, D-184)
    GrainOctave octave = GrainOctave::off;  // grain.octave (John, D-186)
    float echo = 0.0f, halo = 0.0f;         // grain.delay, grain.shimmer, 0-1: the cloud sent to the delay and
                                            // to the shimmer, whatever the rest sends (D-190); the chain does it
};

class Granular
{
public:
    static constexpr double kSeconds = 4.0;     // how much of the sound is kept
    static constexpr double kReach = 1.0;       // how far back a grain may come from, at 100%
    static constexpr int kGrains = 64;          // at most at once: 40 a second of 500 ms is 20
    static constexpr int kTable = 2048;         // the windows, read between points

    void prepare (double sampleRate)
    {
        sr_ = sampleRate;
        buf_.assign (std::size_t (std::ceil (kSeconds * sampleRate)) + 4, 0.0f);
        n_ = int (buf_.size());
        for (auto& w : win_) w.assign (std::size_t (kTable + 1), 0.0f);
        for (int i = 0; i <= kTable; ++i)
        {
            const double x = double (i) / kTable;
            win_[0][std::size_t (i)] = float (0.5 - 0.5 * std::cos (kTwoPi * x));
            // Clear: a Tukey window, flat over its middle half.
            const double e = 0.25;
            win_[1][std::size_t (i)] = float (x < e ? 0.5 - 0.5 * std::cos (kPi * x / e) : x > 1.0 - e ? 0.5 - 0.5 * std::cos (kPi * (1.0 - x) / e) : 1.0);
        }
        gain_.prepare (sampleRate, 20.0f);
        soothe_.prepare (sampleRate);
        aim();
        reset();
    }

    void reset() noexcept
    {
        std::fill (buf_.begin(), buf_.end(), 0.0f);
        w_ = 0; wait_ = 0.0;
        rng_ = 0x9e3779b9u;
        for (auto& g : grains_) g = {};
        moving_ = 0;
        soothe_.reset();
        started_ = backwards_ = 0; minGap_ = 1e30; maxGap_ = 0.0;
        snap();
    }

    void snap() noexcept { gain_.snap (gain_.target()); soothe_.snap(); }

    // A bad number leaves that setting as it was (D-29).
    void setParams (const GrainParams& p) noexcept
    {
        take (p.mix, p_.mix, 0.0f, 1.0f);
        take (p.sizeMs, p_.sizeMs, 20.0f, 500.0f);
        take (p.density, p_.density, 1.0f, 40.0f);
        take (p.pitch, p_.pitch, -24.0f, 24.0f);
        take (p.spread, p_.spread, 0.0f, 1.0f);
        take (p.position, p_.position, 0.0f, 1.0f);
        take (p.panSpread, p_.panSpread, 0.0f, 1.0f);
        take (p.reverse, p_.reverse, 0.0f, 1.0f);
        take (p.timing, p_.timing, 0.0f, 1.0f);
        take (p.soften, p_.soften, 0.0f, 1.0f);
        if (int (p.scale) >= 0 && int (p.scale) <= int (GrainScale::min7)) p_.scale = p.scale;
        if (int (p.octave) >= 0 && int (p.octave) <= int (GrainOctave::both)) p_.octave = p.octave;
        if (int (p.shape) >= 0 && int (p.shape) <= int (GrainShape::clear)) p_.shape = p.shape;
        p_.freeze = p.freeze;
        aim();
    }

    // Whether it adds anything, now or while it moves.
    bool active() const noexcept { return gain_.target() != 0.0f || gain_.current() != 0.0f; }

    struct Out { float left = 0.0f, right = 0.0f; };

    // From the dry as it comes in: the cloud, to add to the wet. The sound is kept even while the
    // cloud is silent, so that turned up it has something to play at once.
    Out process (const float& left, const float& right) noexcept PX_NONBLOCKING
    {
        if (! p_.freeze || moving_ > 0)
        {
            buf_[std::size_t (w_)] = 0.5f * (finiteOrZero (left) + finiteOrZero (right));
            if (++w_ >= n_) w_ = 0;
        }
        if (! active())
        {
            // Silent: no grains, and the next starts as soon as it is turned up.
            for (auto& g : grains_) g.on = false;
            moving_ = 0;
            wait_ = 0.0;
            soothe_.rest();
            return {};
        }

        wait_ -= 1.0;
        if (wait_ <= 0.0)
        {
            start();
            // Timing: even at 0; at 1, each gap anywhere from a quarter to 1.75 of the density's.
            const double every = sr_ / double (p_.density);
            const double gap = every * (1.0 + double (p_.timing) * (1.5 * unit() - 0.75));
            minGap_ = std::min (minGap_, gap); maxGap_ = std::max (maxGap_, gap);
            wait_ += gap;
        }

        double l = 0.0, r = 0.0;
        for (auto& g : grains_)
        {
            if (! g.on) continue;
            const double x = double (g.t) / double (g.len) * kTable;
            const int i = std::min (kTable - 1, int (x));
            // Each grain keeps the shape it began with, so a change of Shape never clicks under one.
            const auto& win = win_[g.clear ? 1 : 0];
            const double wv = win[std::size_t (i)] + (win[std::size_t (i + 1)] - win[std::size_t (i)]) * (x - i);
            const double v = read (g.at) * wv;
            l += v * g.l; r += v * g.r;
            g.at += g.step;
            if (g.at < 0.0) g.at += n_; else if (g.at >= n_) g.at -= n_;
            if (++g.t >= g.len) { g.on = false; if (g.moving) --moving_; }
        }
        const double k = double (gain_.next());
        Out o { bound (float (l * k)), bound (float (r * k)) };
        soothe_.process (o.left, o.right);
        return o;
    }

    // The pitch a scattered grain takes, in semitones from the set pitch: the nearest step of the
    // scale in any octave, two octaves either way; off, as it is. The steps below are the scale's
    // own an octave down, not those above mirrored (the page mirrored them; D-88).
    static float snapToScale (float semis, GrainScale scale) noexcept
    {
        if (scale == GrainScale::off) return semis;
        static constexpr int kOct[] { 0 }, kFifths[] { 0, 7 }, kMajor[] { 0, 2, 4, 5, 7, 9, 11 }, kMinor[] { 0, 2, 3, 5, 7, 8, 10 },
                             kDom7[] { 0, 4, 7, 10 }, kMaj7[] { 0, 4, 7, 11 }, kMin7[] { 0, 3, 7, 10 };
        const int* s = kOct; int count = 1;
        if (scale == GrainScale::fifths) { s = kFifths; count = 2; }
        else if (scale == GrainScale::major) { s = kMajor; count = 7; }
        else if (scale == GrainScale::minor) { s = kMinor; count = 7; }
        else if (scale == GrainScale::dom7) { s = kDom7; count = 4; }
        else if (scale == GrainScale::maj7) { s = kMaj7; count = 4; }
        else if (scale == GrainScale::min7) { s = kMin7; count = 4; }
        float best = 0.0f;
        for (int o = -36; o <= 24; o += 12)
            for (int k = 0; k < count; ++k)
            {
                const int v = o + s[k];
                if (v < -24 || v > 24) continue;
                if (std::fabs (float (v) - semis) < std::fabs (best - semis)) best = float (v);
            }
        return best;
    }

    // The octave a grain is thrown by, from u (0 to 1): two grains in three jump, the third stays
    // on its note; Both sends the jumpers up and down alike (D-186).
    static float octaveJump (GrainOctave o, double u) noexcept
    {
        if (o == GrainOctave::off || u >= 2.0 / 3.0) return 0.0f;
        if (o == GrainOctave::up) return 12.0f;
        if (o == GrainOctave::down) return -12.0f;
        return u < 1.0 / 3.0 ? 12.0f : -12.0f;
    }

    // For the tests.
    int started() const noexcept { return started_; }
    int startedBackwards() const noexcept { return backwards_; }
    double shortestGap() const noexcept { return minGap_; }
    double longestGap() const noexcept { return maxGap_; }
    int playing() const noexcept { int k = 0; for (const auto& g : grains_) k += g.on ? 1 : 0; return k; }
    bool writing() const noexcept { return ! p_.freeze || moving_ > 0; }

private:
    static constexpr double kPi = 3.141592653589793, kTwoPi = 6.283185307179586;

    // moving: begun while the sound was written, and placed for it.
    struct Grain { bool on = false; double at = 0.0, step = 0.0; int t = 0, len = 1; double l = 0.0, r = 0.0; bool moving = false, clear = false; };

    // 0 to just under 1 (xorshift32).
    double unit() noexcept
    {
        std::uint32_t x = rng_;
        x ^= x << 13; x ^= x >> 17; x ^= x << 5;
        rng_ = x;
        return double (x) / 4294967296.0;
    }

    void start() noexcept
    {
        Grain* g = nullptr;
        for (auto& x : grains_) if (! x.on) { g = &x; break; }
        if (g == nullptr) return;
        float semis = snapToScale (float ((unit() * 2.0 - 1.0) * double (p_.spread) * 24.0), p_.scale);
        // Off draws nothing, so the cloud is as it was to the bit.
        if (p_.octave != GrainOctave::off) semis += octaveJump (p_.octave, unit());
        // Never past two octaves either way, whatever the pitch and the scatter add to.
        const double rate = std::pow (2.0, double (std::clamp (p_.pitch + semis, -24.0f, 24.0f)) / 12.0);
        const int len = std::max (1, int (std::lround (sizeNow_ * 0.001 * sr_)));
        const bool back = unit() < double (p_.reverse);
        const double reach = unit() * double (p_.position) * kReach * sr_, near = 0.005 * sr_;
        // Far enough back that a grain never reads past the newest sound: forwards it gains on it
        // by rate - 1 a sample while the sound moves on, or by rate once Freeze is asked for, even
        // before the writing has stopped.
        const double ahead = back ? 0.0 : (p_.freeze ? rate : std::max (0.0, rate - 1.0)) * len;
        double at = std::fmod (double (w_) - near - ahead - reach, double (n_));
        if (at < 0.0) at += n_;
        const PanGains pg = panGains (float ((unit() * 2.0 - 1.0) * double (p_.panSpread)));
        *g = { true, at, back ? -rate : rate, 0, len, double (pg.left), double (pg.right), ! p_.freeze, p_.shape == GrainShape::clear };
        if (g->moving) ++moving_;
        ++started_; if (back) ++backwards_;
    }

    // Four points, between samples (Hermite), so a moved pitch does not dull or alias as much.
    double read (double p) const noexcept
    {
        const int i = int (p);
        const double f = p - i;
        double y0, y1, y2, y3;
        if (i >= 1 && i + 2 < n_)
        {
            // Away from the ends, as it nearly always is: no wrap, and no division (D-147).
            const float* b = buf_.data() + i;
            y0 = b[-1]; y1 = b[0]; y2 = b[1]; y3 = b[2];
        }
        else
        {
            auto at = [this] (int k) { k %= n_; if (k < 0) k += n_; return double (buf_[std::size_t (k)]); };
            y0 = at (i - 1); y1 = at (i); y2 = at (i + 1); y3 = at (i + 2);
        }
        const double c1 = 0.5 * (y2 - y0), c2 = y0 - 2.5 * y1 + 2.0 * y2 - 0.5 * y3, c3 = 0.5 * (y3 - y0) + 1.5 * (y1 - y2);
        return ((c3 * f + c2) * f + c1) * f + y1;
    }

    void aim() noexcept
    {
        // Grains overlap by density x size, each keeping some of the power its window lets
        // through (found by running noise, as on the page); never louder than the sound (D-88).
        const double keep = p_.shape == GrainShape::clear ? 0.53 : 0.30;
        const double overlap = double (p_.density) * double (p_.sizeMs) * 0.001, was = overlap * keep;
        // Softened (D-184), a grain is longer, until three of them run into each other where there were
        // gaps: one heard alone is a tick. Never shorter, and no longer than Size can set.
        sizeNow_ = double (p_.sizeMs);
        if (p_.soften > 0.0f && overlap < 3.0)
            sizeNow_ = std::max (sizeNow_, std::min (500.0, sizeNow_ * std::pow (3.0 / overlap, double (p_.soften))));
        const double many = double (p_.density) * sizeNow_ * 0.001 * keep;
        // And as loud as it was: filling the gaps would turn it up.
        double norm = std::min (1.0, 1.0 / std::sqrt (many));
        if (many != was) norm *= std::sqrt (std::min (1.0, was) / std::min (1.0, many));
        soothe_.set (p_.soften);
        gain_.setTarget (p_.mix > 0.0f ? float (double (p_.mix) * norm) : 0.0f);
    }

    static float bound (float y) noexcept
    {
        const float a = std::fabs (y);
        if (a <= 0.5f) return y;
        const float out = 0.5f * (1.0f + std::tanh ((a - 0.5f) / 0.5f));
        return y < 0.0f ? -out : out;
    }

    static void take (const float& from, float& to, float low, float high) noexcept { if (isFinite (from)) to = std::clamp (from, low, high); }

    GrainParams p_;
    double sr_ = 48000.0;
    std::vector<float> buf_ = std::vector<float> (4, 0.0f);
    int n_ = 4, w_ = 0, moving_ = 0;
    double wait_ = 0.0;
    std::uint32_t rng_ = 0x9e3779b9u;
    std::array<Grain, kGrains> grains_ {};
    // On the heap, with the buffer: inline they would make the chain 16 kB larger on any stack.
    std::array<std::vector<float>, 2> win_ { std::vector<float> (kTable + 1, 0.0f), std::vector<float> (kTable + 1, 0.0f) };
    Smooth gain_;
    double sizeNow_ = 120.0;        // Size, as Soften makes it, ms
    Soothe soothe_;
    int started_ = 0, backwards_ = 0;
    double minGap_ = 1e30, maxGap_ = 0.0;
};

} // namespace px
