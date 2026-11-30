// The space engine: two rooms, A for the left ear and B for the right, each with
// its own size, decay, damping and pre-delay (D-50, D-51). Wet only, so nothing
// sent is nothing heard, to the bit. Both are fed by the middle of what arrives.
//
// Not here yet: shimmer, and Morph's own LFO.
#pragma once
#include "above/distance.h"
#include "engine/fdn.h"
#include "engine/finite.h"
#include "engine/ms.h"
#include "engine/pan.h"
#include "engine/realtime.h"
#include "engine/smooth.h"
#include <algorithm>
#include <cmath>
#include <cstddef>
#include <vector>

namespace px {

struct Room
{
    float size = 0.4f;          // space.size.<side>, 0-1
    float decay = 1.8f;         // space.decay.<side>, seconds
    float damp = 6000.0f;       // space.damp.<side>, Hz
    float preMs = 18.0f;        // space.predelay.<side>
};

struct SpaceParams
{
    Room a, b;
    float link  = 1.0f;         // space.link, 1 = B is as A
    float morph = 0.0f;         // space.morph, -1 both ears hear A, +1 both hear B
    float pan   = 0.0f;         // space.pan, the return alone
    float width = 1.0f;         // space.width, 0-2
    float level = 1.0f;         // space.mix
};

// Four all-passes ahead of a network. They thicken its first echoes and change no
// level. Crossfaded with the plain feed: an all-pass with its gain turned down is
// a plain delay, and held the room back by 31 ms (D-50).
class Diffuser
{
public:
    void prepare (double sampleRate, Fdn::Side side)
    {
        static constexpr double ms[2][kStages] { { 3.07, 5.23, 8.53, 14.11 }, { 3.43, 5.71, 9.13, 13.31 } };
        for (int i = 0; i < kStages; ++i)
        {
            int n = std::max (2, int (ms[int (side)][i] * 0.001 * sampleRate));
            while (! prime (n)) ++n;
            line_[i].assign (std::size_t (n), 0.0f);
        }
        const double turn = 0.5 * 3.14159265358979 * kAmount, a = std::cos (turn), b = std::sin (turn);
        // This much of the plain feed comes straight through the all-passes, so the
        // two are a little alike and add up to a little more than their powers.
        const double alike = double (kGain) * kGain * kGain * kGain;
        const double scale = 1.0 / std::sqrt (1.0 + 2.0 * a * b * alike);
        plain_ = float (a * scale);
        spread_ = float (b * scale);
        reset();
    }

    void reset() noexcept
    {
        for (auto& l : line_) std::fill (l.begin(), l.end(), 0.0f);
        for (auto& n : at_) n = 0;
    }

    float process (float in) noexcept
    {
        float x = in;
        for (int i = 0; i < kStages; ++i)
        {
            float& slot = line_[i][std::size_t (at_[i])];
            const float d = slot;
            float w = x + kGain * d;
            if (std::fabs (w) < 1.0e-20f) w = 0.0f;
            x = d - kGain * w;
            slot = w;
            if (++at_[i] >= int (line_[i].size())) at_[i] = 0;
        }
        return plain_ * in + spread_ * x;
    }

private:
    static constexpr int kStages = 4;
    static constexpr float kGain = 0.7f;
    static constexpr double kAmount = 0.7;

    static bool prime (int n) noexcept
    {
        for (int d = 2; d * d <= n; ++d)
            if (n % d == 0) return false;
        return n > 1;
    }

    std::vector<float> line_[kStages];
    int at_[kStages] {};
    float plain_ = 1.0f, spread_ = 0.0f;
};

// One room's pre-delay. Moving it crossfades over 20 ms (D-30).
class RoomDelay
{
public:
    static constexpr float kMaxMs = 250.0f;

    void prepare (double sampleRate)
    {
        sr_ = sampleRate;
        line_.assign (std::size_t (std::ceil (kMaxMs * 0.001 * sampleRate)) + 2, 0.0f);
        fadeLen_ = std::max (1, int (0.020 * sampleRate));
        reset();
    }

    void reset() noexcept
    {
        std::fill (line_.begin(), line_.end(), 0.0f);
        write_ = 0;
        snap();
    }

    void snap() noexcept { from_ = to_ = samples(); fade_ = 0; }
    void setMs (float ms) noexcept { ms_ = ms; }

    float process (float in) noexcept
    {
        line_[std::size_t (write_)] = in;
        if (fade_ == 0 && to_ != samples()) { to_ = samples(); fade_ = fadeLen_; }
        float out = tap (to_);
        if (fade_ > 0)
        {
            out += (tap (from_) - out) * (float (fade_) / float (fadeLen_));
            if (--fade_ == 0) from_ = to_;
        }
        if (++write_ >= int (line_.size())) write_ = 0;
        return out;
    }

private:
    int samples() const noexcept { return int (double (ms_) * 0.001 * sr_ + 0.5); }

    float tap (int back) const noexcept
    {
        int read = write_ - back;
        if (read < 0) read += int (line_.size());
        return line_[std::size_t (read)];
    }

    double sr_ = 48000.0;
    float ms_ = 18.0f;
    std::vector<float> line_;
    int write_ = 0, from_ = 0, to_ = 0, fade_ = 0, fadeLen_ = 1;
};

class Space
{
public:
    void prepare (double sampleRate)
    {
        for (int k : { 0, 1 })
        {
            const auto side = k == 0 ? Fdn::Side::A : Fdn::Side::B;
            pre_[k].prepare (sampleRate);
            diffuser_[k].prepare (sampleRate, side);
            net_[k].prepare (sampleRate, side);
        }
        for (auto* s : { &ownA_, &otherA_, &ownB_, &otherB_, &pan_, &width_, &level_ })
            s->prepare (sampleRate, 20.0f);
        aim();
        reset();
    }

    void reset() noexcept
    {
        for (auto& p : pre_) p.reset();
        for (auto& d : diffuser_) d.reset();
        for (auto& n : net_) n.reset();
        ringing_ = 0.0f;
        snap();
    }

    // Jump to what was last asked for, with no ramp.
    void snap() noexcept
    {
        for (auto& p : pre_) p.snap();
        for (auto& n : net_) n.snap();
        for (auto* s : { &ownA_, &otherA_, &ownB_, &otherB_, &pan_, &width_, &level_ })
            s->snap (s->target());
    }

    // Begin again in a room that has died away, without clearing it.
    void restart() noexcept
    {
        for (auto& n : net_) n.restart();
        snap();
    }

    // How loud the rooms themselves are just now, whatever is heard of them.
    float ringing() const noexcept { return ringing_; }

    // A bad number leaves that setting as it was (D-29).
    void setParams (const SpaceParams& p) noexcept
    {
        take (p.a, p_.a);
        take (p.b, p_.b);
        take (p.link,  p_.link,  0.0f, 1.0f);
        take (p.morph, p_.morph, -1.0f, 1.0f);
        take (p.pan,   p_.pan,   -1.0f, 1.0f);
        take (p.width, p_.width, 0.0f, 2.0f);
        take (p.level, p_.level, 0.0f, 1.0f);
        aim();
    }

    StereoFrame process (const StereoFrame& in) noexcept PX_NONBLOCKING
    {
        // Halved before they are added, so that two huge numbers stay a number.
        const float mid = 0.5f * finiteOrZero (in.left) + 0.5f * finiteOrZero (in.right);
        const float x = std::clamp (mid, -1.0e6f, 1.0e6f);
        const float a = net_[0].process (diffuser_[0].process (pre_[0].process (x)));
        const float b = net_[1].process (diffuser_[1].process (pre_[1].process (x)));
        ringing_ = std::max (std::fabs (a), std::fabs (b));

        const float width = width_.next(), pan = pan_.next(), level = level_.next();
        StereoFrame wet { ownA_.next() * a + otherA_.next() * b,
                          ownB_.next() * b + otherB_.next() * a };

        // Only when there is something to do: there and back rounds, and would put
        // a trace of each ear's room in the other.
        if (width != 1.0f || pan != 0.0f)
        {
            MS out = encode (wet.left, wet.right);
            out.side *= width;                  // the fold does not move
            decode (panned (out, pan), wet.left, wet.right);
        }
        wet.left *= level;
        wet.right *= level;
        return wet;
    }

private:
    static void take (const float& from, float& to, float low, float high) noexcept
    {
        if (isFinite (from)) to = std::clamp (from, low, high);
    }

    static void take (const Room& from, Room& to) noexcept
    {
        take (from.size,  to.size,  0.0f, 1.0f);
        take (from.decay, to.decay, 0.2f, 12.0f);
        take (from.damp,  to.damp,  1000.0f, 20000.0f);
        take (from.preMs, to.preMs, 0.0f, RoomDelay::kMaxMs);
    }

    // B's settings, as far towards A's as the link has them. Decay and damping go
    // by ratio, as they are heard. At 1 exactly A's, however the rest rounds.
    Room linked() const noexcept
    {
        const float k = p_.link;
        if (k >= 1.0f) return p_.a;
        if (k <= 0.0f) return p_.b;
        return { p_.b.size + (p_.a.size - p_.b.size) * k,
                 p_.b.decay * std::pow (p_.a.decay / p_.b.decay, k),
                 p_.b.damp * std::pow (p_.a.damp / p_.b.damp, k),
                 p_.b.preMs + (p_.a.preMs - p_.b.preMs) * k };
    }

    void aim() noexcept
    {
        const Room rooms[2] { p_.a, linked() };
        for (int k : { 0, 1 })
        {
            net_[k].setSize (rooms[k].size);
            net_[k].setDecay (rooms[k].decay);
            net_[k].setDamp (rooms[k].damp);
            pre_[k].setMs (rooms[k].preMs);
        }

        // Equal power, and each ear its own room at 0.
        const float right = std::max (0.0f, p_.morph), left = std::max (0.0f, -p_.morph);
        turn (right, ownA_, otherA_);
        turn (left, ownB_, otherB_);
        pan_.setTarget (p_.pan);
        width_.setTarget (p_.width);
        level_.setTarget (p_.level);
    }

    static void turn (float amount, Smooth& own, Smooth& other) noexcept
    {
        constexpr float kHalfPi = 1.57079633f;
        own.setTarget (amount <= 0.0f ? 1.0f : (amount >= 1.0f ? 0.0f : std::cos (amount * kHalfPi)));
        other.setTarget (amount <= 0.0f ? 0.0f : (amount >= 1.0f ? 1.0f : std::sin (amount * kHalfPi)));
    }

    SpaceParams p_;
    float ringing_ = 0.0f;
    RoomDelay pre_[2];
    Diffuser diffuser_[2];
    Fdn net_[2];
    Smooth ownA_, otherA_, ownB_, otherB_, pan_, width_, level_;
};

} // namespace px
