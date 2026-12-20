// Underground and Underwater (D-67, D-68): the half of the Axis below Land. One chain
// with two sets of numbers: narrow, low-pass, nothing under 20 Hz, weight, ring, warble,
// smear, sealed space, narrow again, press, drive, water, a last low-pass. At amount 0 the output is
// the input, to the bit, and nothing runs once what was in it has died away.
//
// Bounded by itself (session rule 6): the ring feeds back at most 0.85 and never more
// than 2, the room is orthogonal, and the drive only holds back, its makeup at most 4
// on what is held under its threshold.
#pragma once
#include "above/distance.h"
#include "below/press.h"
#include "below/soft.h"
#include "below/water.h"
#include "engine/fdn.h"
#include "engine/finite.h"
#include "engine/realtime.h"
#include "engine/smooth.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <vector>

namespace px {

struct SubterraneanParams
{
    float amount   = 0.0f;      // below.amount, 0-1: how far down
    float cutoff   = 250.0f;    // below.cutoff, Hz
    float early    = 1.0f;      // how soon the cutoff comes down: it is at amount^early of the way, 0.2-1
    float wetEarly = 1.0f;      // and the water's chorus and vastness, the same way
    int   slope    = 3;         // below.slope, in 12 dB an octave, 1-4
    float reso     = 0.10f;     // below.reso, 0-1
    float weight   = 9.0f;      // below.weight, dB
    float weightHz = 40.0f;
    float narrow   = 1.0f;      // below.narrow, 0-1
    float ring     = 0.15f;     // below.comb, 0-1
    float ringHz   = 120.0f;    // below.combTune
    float warble   = 0.0f;      // below.warble, 0-1: 12 cents at 1
    float warbleHz = 0.5f;      // below.warbleRate
    float smear    = 0.10f;     // below.diffuse, 0-1
    float room     = 0.25f;     // below.room, 0-1
    float drive    = 0.38f;     // below.drive, 0-1
    float edge     = 1.0f;      // 1 hard, 0 soft
    float lastHz   = 6000.0f;
    float press    = 0.0f;      // below.press, 0-1
    float soft     = 0.0f;      // below.soft, 0-1
    float leak     = 0.0f;      // below.leak, 0-1: 48 to 18 dB under the body
    float breathe  = 0.0f;      // below.breathe, 0-1: three quarters of an octave at 1
    float breatheHz = 0.15f;    // below.breatheRate
    WaterParams water;          // below.wide, chorus, vast and drift

    // John's choice (D-71, D-74). The amount is left at 0.
    static SubterraneanParams underground() noexcept
    {
        SubterraneanParams p;
        p.cutoff = 180.0f; p.slope = 4; p.reso = 0.05f; p.weight = 4.0f;
        p.drive = 0.05f; p.lastHz = 1500.0f; p.press = 0.60f;
        p.soft = 0.50f; p.leak = 0.50f;
        return p;
    }
    static SubterraneanParams underwater() noexcept
    {
        SubterraneanParams p;
        p.cutoff = 245.0f; p.slope = 4; p.reso = 0.15f; p.weight = 0.0f; p.narrow = 0.92f;
        // No warble of its own: on a vocal it read as a little distortion (John's A/B, D-164).
        // Deep Sea still brings its own (Depths), which John kept.
        p.ring = 0.35f; p.ringHz = 300.0f; p.warble = 0.0f; p.warbleHz = 0.4f;
        p.smear = 0.70f; p.room = 0.40f; p.drive = 0.0f;
        p.soft = 0.40f; p.breathe = 0.40f;
        p.water = { 0.40f, 0.50f, 0.22f, 0.15f, 2.2f, 0.12f, 3.5f };
        return p;
    }
};

// What the clip takes away, and nothing else: a sound under the threshold gets exactly 0
// added. Averaged between one sample and the next, so that its corner folds back less, with
// no delay to the sound itself. In doubles: it is a small difference of large ones.
class Clip
{
public:
    void reset() noexcept { last_ = 0.0; }

    // knee: 0 a corner, 1 a curve from 0 to twice the threshold.
    double process (double x, double threshold, double knee) noexcept
    {
        const double d = x - last_, middle = 0.5 * (x + last_);
        const double y = std::fabs (d) < 1.0e-4 * threshold ? taken (middle, threshold, knee)
                                                            : (area (x, threshold, knee) - area (last_, threshold, knee)) / d;
        last_ = x;
        return y;
    }

    static double taken (double x, double t, double k) noexcept
    {
        const double a = std::fabs (x), over = a - t * (1.0 - k);
        if (over <= 0.0) return 0.0;
        const double v = over < 2.0 * k * t ? over * over / (4.0 * k * t) : a - t;
        return x < 0.0 ? v : -v;
    }

private:
    // Its integral from 0: the same on both sides.
    static double area (double x, double t, double k) noexcept
    {
        const double a = std::fabs (x), over = a - t * (1.0 - k);
        if (over <= 0.0) return 0.0;
        if (over < 2.0 * k * t) return -over * over * over / (12.0 * k * t);
        return -0.5 * (a - t) * (a - t) - k * k * t * t / 6.0;
    }

    double last_ = 0.0;
};

class Subterranean
{
public:
    void prepare (double sampleRate)
    {
        sr_ = sampleRate;
        std::size_t size = 64;
        while (size < std::size_t (0.045 * sampleRate) + 8) size *= 2;      // the slowest warble, and a ring at 40 Hz
        mask_ = int (size) - 1;
        for (int c : { 0, 1 })
        {
            side_[c].ring.assign (size, 0.0f);
            side_[c].wave.assign (size, 0.0f);
            static constexpr double ms[2][kSmears] { { 3.1, 5.9, 12.1, 17.1 }, { 2.9, 6.1, 11.3, 17.9 } };
            for (int k = 0; k < kSmears; ++k)
                side_[c].smear[k].assign (std::size_t (std::max (1.0, ms[c][k] * 0.001 * sampleRate)), 0.0f);
            room_[c].prepare (sampleRate, c == 0 ? Fdn::Side::A : Fdn::Side::B);
            room_[c].setSize (0.0f);
            room_[c].setDecay (0.2f);
            room_[c].setDamp (2500.0f);
            room_[c].snap();
        }
        press_.prepare (sampleRate);
        soften_.prepare (sampleRate);
        leak_.prepare (sampleRate);
        water_.prepare (sampleRate);
        cut_ = float (1.0 - std::exp (-kTwoPi * 20.0 / sampleRate));
        ringDamp_ = float (1.0 - std::pow (0.75, 48000.0 / sampleRate));
        peakKeep_ = 1.0 - 1.0 / (20.0 * sampleRate);
        power_ = 1.0 / (0.4 * sampleRate);
        follow_ = 1.0 / (0.1 * sampleRate);
        duckDown_ = float (1.0 / (0.015 * sampleRate));
        duckUp_ = float (1.0 / (0.030 * sampleRate));
        rest_ = int (3.0 * sampleRate);
        for (auto* s : all()) s->prepare (sampleRate, 20.0f);
        ringLength_.prepare (sampleRate, 80.0f);
        aim();
        reset();
    }

    // As new. Not for the audio thread: it clears the lines.
    void reset() noexcept
    {
        for (auto& s : side_)
        {
            std::fill (s.ring.begin(), s.ring.end(), 0.0f);
            std::fill (s.wave.begin(), s.wave.end(), 0.0f);
            for (auto& v : s.smear) std::fill (v.begin(), v.end(), 0.0f);
            for (auto& i : s.at) i = 0;
            for (auto& f : s.low) f = {};
            s.shelf = s.last = {};
            s.high = s.damp = 0.0f;
        }
        for (auto& r : room_) r.reset();
        clip_.reset();
        press_.reset();
        soften_.reset();
        leak_.reset();
        breath_ = {};
        water_.reset();
        at_ = fresh_ = 0;
        phase_ = peak_ = before_ = after_ = 0.0;
        gain_ = 1.0;
        snap();
        quiet_ = roomQuiet_ = rest_;
    }

    // Jump to what was last asked for, with no ramp.
    void snap() noexcept
    {
        for (auto* s : all()) s->snap (s->target());
        ringLength_.snap (ringLength_.target());
        water_.snap();
        slope_ = p_.slope;
        duck_ = 1.0f;
        fresh_ = mix_.current() > 0.0f ? 2 * mask_ : 0;
    }

    // A bad number leaves that setting as it was (D-29).
    void setParams (const SubterraneanParams& p) noexcept
    {
        take (p.amount, p_.amount, 0.0f, 1.0f);
        take (p.cutoff, p_.cutoff, 120.0f, 20000.0f);
        take (p.early, p_.early, 0.2f, 1.0f);
        take (p.wetEarly, p_.wetEarly, 0.2f, 1.0f);
        p_.slope = std::clamp (p.slope, 1, 4);
        take (p.reso, p_.reso, 0.0f, 1.0f);
        take (p.weight, p_.weight, 0.0f, 12.0f);
        take (p.weightHz, p_.weightHz, 30.0f, 160.0f);
        take (p.narrow, p_.narrow, 0.0f, 1.0f);
        take (p.ring, p_.ring, 0.0f, 1.0f);
        take (p.ringHz, p_.ringHz, 40.0f, 1200.0f);
        take (p.warble, p_.warble, 0.0f, 1.0f);
        take (p.warbleHz, p_.warbleHz, 0.05f, 8.0f);
        take (p.smear, p_.smear, 0.0f, 1.0f);
        take (p.room, p_.room, 0.0f, 1.0f);
        take (p.drive, p_.drive, 0.0f, 1.0f);
        take (p.edge, p_.edge, 0.0f, 1.0f);
        take (p.lastHz, p_.lastHz, 500.0f, 16000.0f);
        take (p.press, p_.press, 0.0f, 1.0f);
        take (p.soft, p_.soft, 0.0f, 1.0f);
        take (p.leak, p_.leak, 0.0f, 1.0f);
        take (p.breathe, p_.breathe, 0.0f, 1.0f);
        take (p.breatheHz, p_.breatheHz, 0.02f, 1.0f);
        take (p.water.wide, p_.water.wide, 0.0f, 1.0f);
        take (p.water.chorus, p_.water.chorus, 0.0f, 1.0f);
        take (p.water.vast, p_.water.vast, 0.0f, 1.0f);
        take (p.water.drift, p_.water.drift, 0.0f, 1.0f);
        p_.water.chorusHz = p.water.chorusHz;
        p_.water.driftHz = p.water.driftHz;
        p_.water.vastSeconds = p.water.vastSeconds;
        aim();
    }

    // Whether it has anything to do. When not, process returns what it is given.
    bool active() const noexcept { return mix_.target() > 0.0f || mix_.current() > 0.0f || quiet_ < rest_ || water_.ringing(); }

    // Whether any of it is heard. When not, process returns what it is given, and is only
    // letting out what is in the lines.
    bool heard() const noexcept { return mix_.target() > 0.0f || mix_.current() > 0.0f; }

    // How much of it there is now, 0 to 1: all of it from a fifth of the way down.
    float presence() const noexcept { return mix_.current(); }

    // Asked for, and not begun.
    bool waiting() const noexcept { return mix_.target() > 0.0f && mix_.current() <= 0.0f; }

    StereoFrame process (const StereoFrame& in) noexcept PX_NONBLOCKING
    {
        if (! active()) return in;
        const float mix = mix_.next();
        // What feeds the lines is faded in and out, so that nothing starts with a step inside
        // them. The sound itself goes through stages that are nothing at 0 and come in with mix:
        // a dry beside a low-passed one would cancel where their phases part.
        const float gate = gate_.next();
        quiet_ = mix > 0.0f || gate > 0.0f ? 0 : quiet_ + 1;

        const float l = mix > 0.0f ? std::clamp (finiteOrZero (in.left), -1.0e6f, 1.0e6f) : 0.0f;
        const float r = mix > 0.0f ? std::clamp (finiteOrZero (in.right), -1.0e6f, 1.0e6f) : 0.0f;
        const float wide = 1.0f - narrow_.next();
        const float mid = 0.5f * l + 0.5f * r, apart = (0.5f * l - 0.5f * r) * wide;
        float v[2] { mid + apart, mid - apart };
        leak_.listen (double (mid));
        {
            const float held = soften_.gain (v[0], v[1], soft01_.next());
            v[0] *= held;
            v[1] *= held;
        }

        // A changed slope: down, changed while nothing of it is heard, and up again.
        if (slope_ != p_.slope)
        {
            duck_ -= duckDown_;
            if (duck_ <= 0.0f)
            {
                duck_ = 0.0f;
                slope_ = p_.slope;
                for (auto& s : side_) for (auto& f : s.low) f = {};
            }
        }
        else if (duck_ < 1.0f) duck_ = std::min (1.0f, duck_ + duckUp_);

        // The low-pass breathes: three slow swings that never line up.
        const float breathe = breathe_.next(), pace = breatheHz_.next();
        static constexpr double kPaces[3] { 1.0, 1.618, 2.414 }, kShares[3] { 0.5, 0.3, 0.2 };
        float g = tangent (cutoff_);
        double swing = 0.0;
        for (std::size_t k = 0; k < 3; ++k)
        {
            breath_[k] += kPaces[k] * double (pace) / sr_;
            if (breath_[k] >= 1.0) breath_[k] -= 1.0;
            if (breathe > 0.0f) swing += kShares[k] * std::sin (kTwoPi * breath_[k]);
        }
        // It closes as far as it is told to, and opens no more than 0.3 of an octave, which is
        // Underwater's own: further, it whistles as it passes (D-75).
        if (breathe > 0.0f) g = std::min (12.0f, g * float (std::exp2 (std::min (0.3, 0.75 * double (breathe) * swing))));
        const float open = reso_.next();
        const float weight = weight_.next(), weightAt = weightAt_.next();
        const float ring = ring_.next(), length = std::clamp (ringLength_.next(), 2.0f, float (mask_ - 2));
        // Over the places' own, the ring feeds back less and less more: 0.85 of it squeals (D-75).
        // And what the resonance or the weight stands up by, all of it is turned down by.
        const float again = ring <= 0.4f ? 0.85f * ring : 0.34f + 0.25f * (ring - 0.4f);
        const float calm = std::min ({ 1.0f, std::sqrt (open / kOpen), kLift / (1.0f + weight) });
        // Where the blurred and the plain one line up they add: turned down by as much (D-73),
        // but gently at first, for the Axis. Worked out again only when the smear moves (D-147).
        const float smear = smear_.next();
        if (smear != smearWas_)
        {
            smearWas_ = smear;
            const float across = 1.0f / (1.0f + std::min (1.0f, 3.0f * smear) * (std::cos (smear * kQuarter) + std::sin (smear * kQuarter) - 1.0f));
            still_ = across * std::cos (smear * kQuarter);
            moved_ = across * std::sin (smear * kQuarter);
        }
        const float still = still_, moved = moved_;
        const float depth = warble_.next(), room = room01_.next();
        phase_ += double (rate_.next()) / sr_;
        if (phase_ >= 1.0) phase_ -= 1.0;

        // The room runs only while something is sent, and until it has died away.
        roomQuiet_ = room > 0.0f ? 0 : std::min (roomQuiet_ + 1, rest_);
        const bool roomRuns = roomQuiet_ < rest_;

        for (int c : { 0, 1 })
        {
            Side& s = side_[c];
            float x = v[c];
            for (int k = 0; k < slope_; ++k)
                x += (s.low[k].process (x, g, k == slope_ - 1 ? kDamp[slope_ - 1][k] * open : kDamp[slope_ - 1][k]) - x) * mix;
            x *= duck_ * calm;

            // Nothing under 20 Hz: the weight would lift it, and no one can hear it.
            s.high = tiny (s.high + (x - s.high) * cut_);
            x -= s.high * mix;
            x += s.shelf.process (x, weightAt, 1.6f) * weight;

            const int whole = int (length);
            const float part = length - float (whole);
            const float back = s.ring[std::size_t ((at_ - whole) & mask_)] * (1.0f - part) + s.ring[std::size_t ((at_ - whole - 1) & mask_)] * part;
            s.damp = tiny (s.damp + (back - s.damp) * ringDamp_);
            const float fed = held (again * s.damp);
            s.ring[std::size_t (at_)] = tiny (gate * x + fed);
            x = (x + fed) * (1.0f - 0.4f * ring);

            s.wave[std::size_t (at_)] = x;
            if (depth > 0.0f)
            {
                const float away = std::min (depth * float (1.0 + std::sin (kTwoPi * phase_ + 0.7 * c)), 0.5f * float (fresh_));
                const int n = std::min (int (away), mask_ - 2);
                const float f = std::clamp (away - float (n), 0.0f, 1.0f);
                x = s.wave[std::size_t ((at_ - n) & mask_)] * (1.0f - f) + s.wave[std::size_t ((at_ - n - 1) & mask_)] * f;
            }

            float blurred = gate * x;
            for (int k = 0; k < kSmears; ++k)
            {
                float& slot = s.smear[k][std::size_t (s.at[k])];
                const float d = slot, w = blurred + 0.6f * d;
                slot = tiny (w);
                blurred = d - 0.6f * w;
                if (++s.at[k] == int (s.smear[k].size())) s.at[k] = 0;
            }
            x = still * x + moved * blurred;
            // And where the room rings with it.
            if (roomRuns) x = (x + room_[c].process (0.7f * room * gate * x)) / (1.0f + 0.35f * room * std::min (1.0f, 5.0f * room));
            v[c] = x;
        }
        at_ = (at_ + 1) & mask_;
        fresh_ = mix > 0.0f ? std::min (fresh_ + 1, 2 * mask_) : 0;

        // What narrow took away does not come back by way of the body.
        float middle = 0.5f * v[0] + 0.5f * v[1], side = (0.5f * v[0] - 0.5f * v[1]) * wide;
        {
            const float held = press_.gain (middle + side, middle - side, press01_.next());
            middle *= held;
            side *= held;
        }

        // The drive has no delay, so it cannot see a peak coming. Its threshold falls slowly, over
        // 20 s: one that has sagged by the next hit is dragged up by it, and a clip that moves
        // bends the sound where it should cut it flat.
        //
        // Mono, on what the two sides share. Its threshold follows how loud the
        // sound has been, so a quiet track is driven as much as a loud one, and what it
        // takes from the loudness is put back.
        const double m = double (middle);
        peak_ = std::max (std::fabs (m), peak_ * peakKeep_);
        const double amount = double (drive_.next()), knee = double (soft_.next()) * std::min (1.0, 4.0 * amount);
        const double threshold = std::max (1.0e-9, peak_ * (1.0 - 0.9 * amount * amount));
        const double driven = m + clip_.process (m, threshold, knee);
        before_ += (m * m - before_) * power_;
        after_ += (driven * driven - after_) * power_;
        gain_ += (std::clamp (std::sqrt ((before_ + 1.0e-20) / (after_ + 1.0e-20)), 1.0, 4.0) - gain_) * follow_;

        const float last = tangent (last_), up = float (gain_), dm = float (driven);
        float l0 = (dm + side) * up, r0 = (dm - side) * up;
        water_.process (l0, r0, gate);
        const float yl = side_[0].last.process (l0, last, kRoot2), yr = side_[1].last.process (r0, last, kRoot2);
        const float whisper = leak_.process (0.5 * (double (l0) + double (r0)), leak01_.next() * std::min (1.0f, kLift / (1.0f + weight)));
        if (mix <= 0.0f) return in;
        return { l0 + (yl - l0) * mix + whisper, r0 + (yr - r0) * mix + whisper };
    }

private:
    static constexpr double kTwoPi = 6.283185307179586;
    static constexpr float kQuarter = 1.57079633f, kRoot2 = 1.41421356f;
    static constexpr int kSmears = 4;
    float smearWas_ = -1.0f, still_ = 1.0f, moved_ = 0.0f;     // the smear's crossfade, as last worked out
    // Underwater's resonance, and a weight of 4 dB, Underground's: up to here nothing is turned down.
    static constexpr float kOpen = 1.0f - 0.85f * 0.15f, kLift = 1.5849f;
    // Butterworth, pair by pair: 1 over Q.
    static constexpr float kDamp[4][4] {
        { 1.41421356f, 0, 0, 0 }, { 1.84775907f, 0.76536686f, 0, 0 },
        { 1.93185165f, 1.41421356f, 0.51763809f, 0 }, { 1.96157056f, 1.66293922f, 1.11114047f, 0.39018064f } };

    static float tiny (float v) noexcept { return std::fabs (v) < 1.0e-20f ? 0.0f : v; }

    // As it is up to 1, and never over 2.
    static float held (const float& v) noexcept
    {
        const float a = std::fabs (v);
        return a <= 1.0f ? v : std::copysign (1.0f + std::tanh (a - 1.0f), v);
    }

    static void take (const float& from, float& to, float low, float high) noexcept
    {
        if (isFinite (from)) to = std::clamp (from, low, high);
    }

    // A state-variable low-pass: moving it does not ring.
    struct Low
    {
        float a = 0.0f, b = 0.0f;
        float process (float x, float g, float k) noexcept
        {
            const float v = (a + g * (x - b)) / (1.0f + g * (g + k)), y = b + g * v;
            a = tiny (2.0f * v - a);
            b = tiny (2.0f * y - b);
            return y;
        }
    };

    struct Side
    {
        Low low[4], shelf, last;
        float high = 0.0f, damp = 0.0f;
        std::vector<float> ring, wave, smear[kSmears];
        int at[kSmears] {};
    };

    std::array<Smooth*, 20> all() noexcept
    {
        return { &mix_, &gate_, &cutoff_.log, &reso_, &weight_, &weightAt_, &narrow_, &ring_, &warble_,
                 &rate_, &smear_, &room01_, &drive_, &soft_, &press01_, &soft01_, &leak01_, &breathe_, &breatheHz_, &last_.log };
    }

    // A low-pass that moves, moves in octaves: in hertz it would cross most of them at once.
    struct Moving { Smooth log; float was = -1.0f, g = 0.0f; };
    float tangent (Moving& m) const noexcept
    {
        const float now = m.log.next();
        if (now != m.was) { m.was = now; m.g = tangent (std::exp (double (now))); }
        return m.g;
    }

    // amount^e on the way down, but leaving Land as it always did and arriving at the lower levels as
    // it always did (D-109): a power under 1 is endlessly steep at nothing, and the first hundredth down
    // was already the biggest step, so it eases from d into the power over the first kSoon; and John set
    // Hell and Deep Sea by ear at -73 and -76.6 on the straight way, so from kTurn it eases back to d,
    // and is d itself from kBack down.
    static float sooner (float d, float e) noexcept
    {
        constexpr float kSoon = 0.25f, kTurn = 0.5f, kBack = 0.7f;
        if (e == 1.0f || ! (d > 0.0f) || d >= kBack) return d;
        const float p = std::pow (d, e);
        auto ease = [] (float x) { return x * x * (3.0f - 2.0f * x); };
        if (d < kSoon) return d + (p - d) * ease (d / kSoon);
        if (d > kTurn) return p + (d - p) * ease ((d - kTurn) / (kBack - kTurn));
        return p;
    }

    float tangent (double hz) const noexcept { return float (std::tan (0.5 * kTwoPi * std::min (hz, 0.45 * sr_) / sr_)); }

    void aim() noexcept
    {
        const float d = p_.amount;
        auto down = [] (float to, float by) { return 20000.0 * std::pow (double (to) / 20000.0, double (by)); };
        mix_.setTarget (std::min (1.0f, 5.0f * d));
        gate_.setTarget (d > 0.0f ? 1.0f : 0.0f);
        cutoff_.log.setTarget (float (std::log (down (p_.cutoff, sooner (d, p_.early)))));
        reso_.setTarget (1.0f - 0.85f * std::min (p_.reso, 0.15f + 0.4f * std::max (0.0f, p_.reso - 0.15f)) * d);
        weight_.setTarget (std::pow (10.0f, 0.05f * p_.weight * d) - 1.0f);
        weightAt_.setTarget (tangent (double (p_.weightHz)));
        narrow_.setTarget (p_.narrow * d);
        ring_.setTarget (p_.ring * d);
        ringLength_.setTarget (float (sr_ / double (p_.ringHz)));
        // With the low-pass: reading between samples dulls the top, and this way it is gone first.
        warble_.setTarget (float (kWarble * sr_) * p_.warble * d * mix_.target() / p_.warbleHz);
        rate_.setTarget (p_.warbleHz);
        smear_.setTarget (p_.smear * d);
        room01_.setTarget (p_.room * d);
        drive_.setTarget (p_.drive * d);
        soft_.setTarget (1.0f - p_.edge);
        press01_.setTarget (p_.press * d);
        soft01_.setTarget (p_.soft * d);
        leak01_.setTarget (std::pow (10.0f, 0.05f * (p_.leak <= 0.5f ? 30.0f * p_.leak - 48.0f : 12.0f * p_.leak - 39.0f)) * std::min (1.0f, 10.0f * p_.leak) * d);
        breathe_.setTarget (p_.breathe * d);
        breatheHz_.setTarget (p_.breatheHz);
        WaterParams w = p_.water;
        w.wide *= d;
        const float dw = sooner (d, p_.wetEarly);
        w.chorus *= dw;
        w.vast *= dw;
        w.drift *= d;
        water_.setParams (w);
        last_.log.setTarget (float (std::log (down (p_.lastHz, std::min (1.0f, 2.0f * d)))));
    }

    // Seconds either way at one cycle a second: 12 cents.
    static constexpr double kWarble = 0.0011;

    SubterraneanParams p_;
    double sr_ = 48000.0;
    Side side_[2];
    Fdn room_[2];
    Clip clip_;
    Press press_;
    Soften soften_;
    Leak leak_;
    std::array<double, 3> breath_ {};
    Water water_;
    int mask_ = 0, at_ = 0, slope_ = 3, rest_ = 1, quiet_ = 1, roomQuiet_ = 1, fresh_ = 0;
    float cut_ = 0.0f, ringDamp_ = 0.25f, duck_ = 1.0f, duckDown_ = 0.0f, duckUp_ = 0.0f;
    double phase_ = 0.0, peak_ = 0.0, peakKeep_ = 1.0, before_ = 0.0, after_ = 0.0, power_ = 0.0, gain_ = 1.0, follow_ = 0.0;
    Smooth mix_, gate_, reso_, weight_, weightAt_, narrow_, ring_, ringLength_, warble_, rate_, smear_, room01_, drive_, soft_, press01_, soft01_, leak01_, breathe_, breatheHz_;
    Moving cutoff_, last_;
};

} // namespace px
