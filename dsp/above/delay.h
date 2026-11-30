// The ping-pong delay (D-59, D-60). Its own bus, beside the room and not through it.
// Two lines of one length; what comes out of one goes back into it, into the other,
// or into both. Wet only, so nothing sent is nothing heard, to the bit. Fed by the
// middle of what arrives.
//
// Bounded by itself (session rule 6): the feedback is at most 0.95 however it is
// shared out, the tone and the low cut only take away, and what is fed back never
// passes 2.
#pragma once
#include "above/distance.h"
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

struct DelayParams
{
    float seconds  = 0.25f;     // delay.time, worked out from the tempo by the caller
    float feedback = 0.25f;     // delay.feedback, 0-0.95
    float pingpong = 1.0f;      // delay.pingpong, 0-1
    float tone     = 8000.0f;   // delay.tone, Hz
    float width    = 1.0f;      // delay.width, 0-2
    float pan      = 0.0f;      // delay.pan, -1 to 1
    float level    = 1.0f;      // delay.mix
};

class PingPong
{
public:
    // The longest there is. A longer one, as two bars at a slow tempo are, is halved
    // until it fits, and so stays in time.
    static constexpr float kLongest = 8.0f;

    void prepare (double sampleRate)
    {
        sr_ = sampleRate;
        std::size_t size = 16;
        while (size < std::size_t (kLongest * sampleRate) + 4) size *= 2;
        for (auto& l : line_) l.assign (size, 0.0f);
        mask_ = int (size) - 1;
        fadeLen_ = std::max (1, int (0.030 * sampleRate));
        cut_ = float (1.0 - std::exp (-kTwoPi * 100.0 / sampleRate));
        for (auto* s : { &inL_, &inR_, &self_, &cross_, &tone_, &width_, &pan_, &level_ })
            s->prepare (sampleRate, 20.0f);
        aim();
        restart();
    }

    // As new. The lines are not cleared, which takes long: what was in them before is
    // simply never read.
    void restart() noexcept
    {
        at_ = 0;
        fresh_ = 0;
        for (auto& s : low_) s[0] = s[1] = 0.0f;
        high_[0] = high_[1] = 0.0f;
        quiet_ = mask_ + 1;
        snap();
    }

    // Jump to what was last asked for, with no ramp.
    void snap() noexcept
    {
        from_ = to_ = want_;
        fade_ = 0;
        for (auto* s : { &inL_, &inR_, &self_, &cross_, &tone_, &width_, &pan_, &level_ })
            s->snap (s->target());
    }

    // A bad number leaves that setting as it was (D-29).
    void setParams (const DelayParams& p) noexcept
    {
        if (isFinite (p.seconds))
        {
            float s = std::clamp (p.seconds, 0.001f, 1.0e6f);
            while (s > kLongest) s *= 0.5f;
            p_.seconds = s;
        }
        take (p.feedback, p_.feedback, 0.0f, 0.95f);
        take (p.pingpong, p_.pingpong, 0.0f, 1.0f);
        take (p.tone,     p_.tone,     1000.0f, 20000.0f);
        take (p.width,    p_.width,    0.0f, 2.0f);
        take (p.pan,      p_.pan,      -1.0f, 1.0f);
        take (p.level,    p_.level,    0.0f, 1.0f);
        aim();
    }

    // Whether anything is still on its way. Up to 8 seconds can go by between two
    // echoes, so this goes by what has gone into the lines, not by what comes out.
    bool ringing() const noexcept { return quiet_ <= std::max (from_, to_); }

    StereoFrame process (const StereoFrame& in) noexcept PX_NONBLOCKING
    {
        // Held before they are added: fast-math may add first and halve after, and two
        // huge numbers would come to no number at all, and then to nothing.
        const float mid = 0.5f * std::clamp (finiteOrZero (in.left), -1.0e6f, 1.0e6f) + 0.5f * std::clamp (finiteOrZero (in.right), -1.0e6f, 1.0e6f);
        return process (mid, 0.0f, 0.0f);
    }

    // centre starts as the ping-pong has it, left on the left and right on the right.
    StereoFrame process (const float& centre, const float& toLeft, const float& toRight) noexcept PX_NONBLOCKING
    {
        const float x = std::clamp (finiteOrZero (centre), -1.0e6f, 1.0e6f);
        const float xl = std::clamp (finiteOrZero (toLeft), -1.0e6f, 1.0e6f), xr = std::clamp (finiteOrZero (toRight), -1.0e6f, 1.0e6f);

        // A changed time crossfades. One that arrives during a fade waits for it.
        if (fade_ == 0 && to_ != want_) { to_ = want_; fade_ = fadeLen_; }
        const float k = float (fade_) / float (fadeLen_), tone = tone_.next();
        float y[2];
        for (int i : { 0, 1 })
        {
            float v = tap (i, to_);
            if (fade_ > 0) v += (tap (i, from_) - v) * k;
            for (float& s : low_[i])
            {
                s += (v - s) * tone;
                if (std::fabs (s) < 1.0e-20f) s = 0.0f;
                v = s;
            }
            high_[i] += (v - high_[i]) * cut_;
            if (std::fabs (high_[i]) < 1.0e-20f) high_[i] = 0.0f;
            v -= high_[i];
            y[i] = std::fabs (v) < 1.0e-20f ? 0.0f : v;
        }
        if (fade_ > 0 && --fade_ == 0) from_ = to_;

        const float self = self_.next(), cross = cross_.next();
        const float a = inL_.next() * x + xl + held (self * y[0] + cross * y[1]);
        const float b = inR_.next() * x + xr + held (self * y[1] + cross * y[0]);
        line_[0][std::size_t (at_)] = a;
        line_[1][std::size_t (at_)] = b;
        at_ = (at_ + 1) & mask_;
        if (fresh_ <= mask_) ++fresh_;
        quiet_ = std::max (std::fabs (a), std::fabs (b)) >= kQuiet ? 0 : std::min (quiet_ + 1, mask_ + 1);

        const float width = width_.next(), pan = pan_.next(), level = level_.next();
        StereoFrame out { y[0], y[1] };
        // Only when there is something to do: there and back rounds, and would put a
        // trace of each side's echoes in the other.
        if (width != 1.0f || pan != 0.0f)
        {
            MS ms = encode (out.left, out.right);
            ms.side *= width;
            decode (panned (ms, pan), out.left, out.right);
        }
        out.left *= level;
        out.right *= level;
        return out;
    }

private:
    static constexpr double kTwoPi = 6.283185307179586;
    static constexpr float kQuiet = 1.0e-8f;

    static void take (const float& from, float& to, float low, float high) noexcept
    {
        if (isFinite (from)) to = std::clamp (from, low, high);
    }

    // As it is up to 1, and never over 2.
    static float held (const float& v) noexcept
    {
        const float a = std::fabs (v);
        return a <= 1.0f ? v : std::copysign (1.0f + std::tanh (a - 1.0f), v);
    }

    float tap (int side, int back) const noexcept
    {
        return back > fresh_ ? 0.0f : line_[side][std::size_t ((at_ - back) & mask_)];
    }

    void aim() noexcept
    {
        want_ = std::clamp (int (double (p_.seconds) * sr_ + 0.5), 1, std::max (1, mask_));
        // The first echo is on the left: all of it at 1, at equal power on the way.
        const float p = p_.pingpong, turn = float (kTwoPi / 8.0) * (1.0f - p);
        inL_.setTarget (p >= 1.0f ? kRoot2 : p <= 0.0f ? 1.0f : kRoot2 * std::cos (turn));
        inR_.setTarget (p >= 1.0f ? 0.0f : p <= 0.0f ? 1.0f : kRoot2 * std::sin (turn));
        self_.setTarget (p_.feedback * (1.0f - p));
        cross_.setTarget (p_.feedback * p);
        tone_.setTarget (float (1.0 - std::exp (-kTwoPi * std::min (double (p_.tone), 0.45 * sr_) / sr_)));
        width_.setTarget (p_.width);
        pan_.setTarget (p_.pan);
        level_.setTarget (p_.level);
    }

    static constexpr float kRoot2 = 1.41421356f;
    DelayParams p_;
    double sr_ = 48000.0;
    std::vector<float> line_[2];
    int mask_ = 0, at_ = 0, fresh_ = 0, quiet_ = 1;
    int want_ = 1, from_ = 1, to_ = 1, fade_ = 0, fadeLen_ = 1;
    float low_[2][2] {}, high_[2] {}, cut_ = 0.0f;
    Smooth inL_, inR_, self_, cross_, tone_, width_, pan_, level_;
};

} // namespace px
