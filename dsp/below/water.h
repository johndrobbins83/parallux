// Water (D-70, D-71): what makes Underwater wide, wet and vast. Chorus: two quick voices a
// side, going opposite ways. Wide and Drift: late copies of the middle, put into the side
// alone, whose direction goes round every 40 to 50 Hz and turns slowly, so that one note
// wanders while its neighbours wander the other way, and in mono none of it is there.
// Vast: the Space's two big networks, dark and late.
//
// What is wide, drifts or goes to the networks has nothing under about 80 Hz: the sub stays
// in the middle. With all four at 0 it is the sound, to the bit. The sound itself is never
// delayed. Nothing here feeds back but the networks, which are bounded by themselves.
#pragma once
#include "above/distance.h"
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

struct WaterParams
{
    float wide = 0.0f, chorus = 0.0f, vast = 0.0f, drift = 0.0f;    // 0-1
    float chorusHz = 2.2f, driftHz = 0.12f;
    float vastSeconds = 3.5f;
};

class Water
{
public:
    void prepare (double sampleRate)
    {
        sr_ = sampleRate;
        std::size_t size = 64;
        while (size < std::size_t (0.040 * sampleRate) + 8) size *= 2;
        mask_ = int (size) - 1;
        for (int c : { 0, 1 })
        {
            in_[c].assign (size, 0.0f);
            turned_[c].assign (size, 0.0f);
            net_[c].prepare (sampleRate, c == 0 ? Fdn::Side::A : Fdn::Side::B);
            net_[c].setSize (0.75f);
            net_[c].setDamp (1100.0f);
        }
        low_ = float (1.0 - std::exp (-kTwoPi * 80.0 / sampleRate));
        rest_ = int (1.0 * sampleRate);
        for (auto* s : all()) s->prepare (sampleRate, 20.0f);
        aim();
        reset();
    }

    // As new. Not for the audio thread: it clears the lines.
    void reset() noexcept
    {
        for (auto& v : in_) std::fill (v.begin(), v.end(), 0.0f);
        for (auto& v : turned_) std::fill (v.begin(), v.end(), 0.0f);
        for (auto& n : net_) n.reset();
        for (auto& chain : quad_) for (auto& q : chain) q = {};
        late_ = 0.0;
        sub_ = {};
        at_ = 0;
        chorusAt_ = { 0.0, 0.0 };
        turns_ = { 0.0, 0.37, 0.25 };
        snap();
        silent_ = kLong;
        idle_ = rest_;
    }

    // Jump to what was last asked for, with no ramp.
    void snap() noexcept
    {
        for (auto* s : all()) s->snap (s->target());
        for (auto& n : net_) n.snap();
    }

    // A bad number leaves that setting as it was (D-29).
    void setParams (const WaterParams& p) noexcept
    {
        take (p.wide, p_.wide, 0.0f, 1.0f);
        take (p.chorus, p_.chorus, 0.0f, 1.0f);
        take (p.vast, p_.vast, 0.0f, 1.0f);
        take (p.drift, p_.drift, 0.0f, 1.0f);
        take (p.chorusHz, p_.chorusHz, 0.1f, 6.0f);
        take (p.driftHz, p_.driftHz, 0.02f, 0.5f);
        take (p.vastSeconds, p_.vastSeconds, 0.5f, 8.0f);
        aim();
    }

    // Whether the networks are still dying away. They run on until it is down to nothing.
    bool ringing() const noexcept { return silent_ < resting(); }

    // gate: what is let into the lines, faded by the caller so that nothing starts with a step.
    void process (float& l, float& r, float gate) noexcept PX_NONBLOCKING
    {
        const bool wanted = any();
        if (! wanted && idle_ >= rest_ && ! ringing()) return;
        idle_ = wanted ? 0 : std::min (idle_ + 1, rest_);
        gate *= awake_.next();
        const float wide = wide_.next(), chorus = chorus_.next(), vast = vast_.next(), drift = drift_.next(), sent = sent_.next();
        const float rate = chorusHz_.next(), slow = driftHz_.next();
        const float l0 = l, r0 = r;
        in_[0][std::size_t (at_)] = tiny (gate * l0);
        in_[1][std::size_t (at_)] = tiny (gate * r0);

        // Quicker ones move less far, so that they stay a few cents.
        const double far = 0.8 * std::min (1.4, 1.0 / std::sqrt (double (rate)));
        turn (chorusAt_[0], rate);
        turn (chorusAt_[1], 1.37 * rate);
        if (chorus > 0.0f)
        {
            const double a = far * std::sin (kTwoPi * chorusAt_[0]), b = far * std::sin (kTwoPi * chorusAt_[1]);
            const float ch = 0.42f * chorus, even = 1.0f / std::sqrt (1.0f + 2.0f * ch * ch);
            l = (l0 + ch * (tap (0, 7.0 + a) + tap (0, 11.5 - b))) * even;
            r = (r0 + ch * (tap (1, 7.0 - a) + tap (1, 11.5 + b))) * even;
        }

        const double mid = 0.5 * double (gate) * (double (l) + double (r));
        const double re = late_, im = quad (1, mid);
        late_ = quad (0, mid);
        turned_[0][std::size_t (at_)] = tiny (float (re));
        turned_[1][std::size_t (at_)] = tiny (float (im));
        turn (turns_[0], slow);
        turn (turns_[1], 1.618 * slow);
        turn (turns_[2], 0.73 * slow);
        float moved = 0.0f;
        if (wide > 0.0f)
        {
            const double a = kTwoPi * turns_[0], b = kTwoPi * turns_[1];
            moved += 0.6f * wide * (float (std::cos (a)) * old (0, 21.0) + float (std::sin (a)) * old (1, 21.0)
                                  + float (std::cos (b)) * old (0, 27.0) - float (std::sin (b)) * old (1, 27.0));
        }
        if (drift > 0.0f)
        {
            const double a = kTwoPi * turns_[2];
            moved += 0.8f * drift * (float (std::cos (a)) * float (re) + float (std::sin (a)) * old (1, 11.0));
        }
        moved = over (0, over (1, moved));

        // The networks run while something is sent and until it has died away.
        const bool runs = sent > 0.0f || ringing();
        silent_ = sent > 0.0f ? 0 : std::min (silent_ + 1, kLong);
        float big[2] { 0.0f, 0.0f };
        for (int c : { 0, 1 })
        {
            const float feed = over (2 + c, sent * in_[c][std::size_t ((at_ - int (0.035 * sr_)) & mask_)]);
            if (runs) big[c] = net_[c].process (feed);
        }

        at_ = (at_ + 1) & mask_;
        if (wide > 0.0f || drift > 0.0f) { l += moved; r -= moved; }
        if (vast > 0.0f) { l += 1.1f * vast * big[0]; r += 1.1f * vast * big[1]; }
    }

private:
    static constexpr double kTwoPi = 6.283185307179586;
    static constexpr int kLong = 1 << 30;

    static float tiny (float v) noexcept { return std::fabs (v) < 1.0e-20f ? 0.0f : v; }
    static void take (const float& from, float& to, float low, float high) noexcept { if (isFinite (from)) to = std::clamp (from, low, high); }
    void turn (double& at, double hz) const noexcept { at += hz / sr_; if (at >= 1.0) at -= 1.0; }
    int resting() const noexcept { return int ((3.0 * lasts() + 1.0) * sr_); }

    // Turned off, what is left in the networks is not heard, and is let go at once.
    double lasts() const noexcept { return p_.vast > 0.0f ? double (p_.vastSeconds) : 0.2; }

    float tap (int c, double ms) const noexcept
    {
        const double back = ms * 0.001 * sr_;
        const int n = int (back);
        const float f = float (back - n);
        return in_[c][std::size_t ((at_ - n) & mask_)] * (1.0f - f) + in_[c][std::size_t ((at_ - n - 1) & mask_)] * f;
    }
    float old (int k, double ms) const noexcept { return turned_[k][std::size_t ((at_ - int (ms * 0.001 * sr_)) & mask_)]; }

    float over (int k, float x) noexcept
    {
        sub_[std::size_t (k)] = tiny (sub_[std::size_t (k)] + (x - sub_[std::size_t (k)]) * low_);
        return x - sub_[std::size_t (k)];
    }

    // Two chains of all-passes whose outputs, the first a sample late, are a quarter turn apart.
    struct Pass { double x1 = 0, x2 = 0, y1 = 0, y2 = 0; };
    double quad (int k, double x) noexcept
    {
        static constexpr double a[2][4] { { 0.6923878, 0.9360654322959, 0.9882295226860, 0.9987488452737 },
                                          { 0.4021921162426, 0.8561710882420, 0.9722909545651, 0.9952884791278 } };
        for (int j = 0; j < 4; ++j)
        {
            Pass& q = quad_[k][j];
            double y = a[k][j] * a[k][j] * (x + q.y2) - q.x2;
            if (std::fabs (y) < 1.0e-20) y = 0.0;
            q.x2 = q.x1; q.x1 = x; q.y2 = q.y1; q.y1 = y;
            x = y;
        }
        return x;
    }

    // Whether any of it is heard, or will be.
    bool any() const noexcept
    {
        for (const auto* s : { &wide_, &chorus_, &vast_, &drift_ })
            if (s->target() > 0.0f || s->current() > 0.0f) return true;
        return false;
    }

    std::array<Smooth*, 8> all() noexcept { return { &awake_, &wide_, &chorus_, &vast_, &drift_, &sent_, &chorusHz_, &driftHz_ }; }

    void aim() noexcept
    {
        wide_.setTarget (p_.wide);
        chorus_.setTarget (p_.chorus);
        vast_.setTarget (p_.vast);
        drift_.setTarget (p_.drift);
        awake_.setTarget (p_.wide > 0.0f || p_.chorus > 0.0f || p_.vast > 0.0f || p_.drift > 0.0f ? 1.0f : 0.0f);
        sent_.setTarget (p_.vast > 0.0f ? 1.0f : 0.0f);
        chorusHz_.setTarget (p_.chorusHz);
        driftHz_.setTarget (p_.driftHz);
        for (auto& n : net_) n.setDecay (float (lasts()));
    }

    WaterParams p_;
    double sr_ = 48000.0, late_ = 0.0;
    std::vector<float> in_[2], turned_[2];
    Pass quad_[2][4];
    Fdn net_[2];
    std::array<double, 2> chorusAt_ {};
    std::array<double, 3> turns_ {};
    std::array<float, 4> sub_ {};
    int mask_ = 0, at_ = 0, silent_ = kLong, idle_ = 0, rest_ = 0;
    float low_ = 0.0f;
    Smooth awake_, wide_, chorus_, vast_, drift_, sent_, chorusHz_, driftHz_;
};

} // namespace px
