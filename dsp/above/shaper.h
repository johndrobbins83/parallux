// The transient shaper on the direct sound, and the wet duck (D-80, D-81). One reading of the
// dry, as it comes in, gives both: how far a quick envelope is ahead of a slow one (a hit), and
// how far a slow fall is above a quick one (a tail). No delay.
//
// The quick envelopes hold their peak for 25 ms before they fall, and the slow ones follow them,
// so a held note, down to 40 Hz, is a steady level: the shaper does not move it at all. Under
// 1 dB apart counts as nothing. At 0 both gains are exactly 1.
#pragma once
#include "engine/finite.h"
#include "engine/realtime.h"
#include "engine/smooth.h"
#include <algorithm>
#include <cmath>

namespace px {

struct ShaperParams
{
    float attack = 0.0f;        // trans.attack, -1 to +1: 12 dB at most either way
    float sustain = 0.0f;       // trans.sustain, -1 to +1
    float duck = 0.0f;          // duck.amount, 0-1: the wet 20 dB down at most
    float releaseMs = 180.0f;   // duck.release
};

class Shaper
{
public:
    void prepare (double sampleRate)
    {
        sr_ = sampleRate;
        releaseWas_ = -1.0f;        // the release's coefficient is the rate's too
        auto k = [sampleRate] (double ms) { return 1.0 - std::exp (-1.0 / (ms * 0.001 * sampleRate)); };
        quickUp_ = k (0.5); quickDown_ = k (60.0); slowUp_ = k (25.0); slowDown_ = k (60.0);
        tailQuick_ = k (40.0); tailSlow_ = k (400.0);
        hold_ = int (std::lround (0.025 * sampleRate));
        for (auto* s : { &attack_, &sustain_, &duck_, &release_ }) s->prepare (sampleRate, 20.0f);
        aim();
        reset();
    }

    void reset() noexcept
    {
        quick_ = slow_ = held_ = longer_ = hit_ = top_ = 0.0;
        quickHold_ = heldHold_ = topHold_ = 0;
        snap();
    }

    void snap() noexcept { for (auto* s : { &attack_, &sustain_, &duck_, &release_ }) s->snap (s->target()); }

    // A bad number leaves that setting as it was (D-29).
    void setParams (const ShaperParams& p) noexcept
    {
        take (p.attack, p_.attack, -1.0f, 1.0f);
        take (p.sustain, p_.sustain, -1.0f, 1.0f);
        take (p.duck, p_.duck, 0.0f, 1.0f);
        take (p.releaseMs, p_.releaseMs, 20.0f, 800.0f);
        aim();
    }

    // Whether any of it does anything, now or while it moves.
    bool active() const noexcept
    {
        for (const auto* s : { &attack_, &sustain_, &duck_ })
            if (s->target() != 0.0f || s->current() != 0.0f) return true;
        return false;
    }

    // Whether the direct sound is changed, now or while it moves: the duck alone changes nothing
    // where nothing is sent.
    bool shaping() const noexcept
    {
        for (const auto* s : { &attack_, &sustain_ })
            if (s->target() != 0.0f || s->current() != 0.0f) return true;
        return false;
    }

    // What the output may not pass: the shaper lifts no hit past three quarters of it.
    void setCeiling (const float& linear) noexcept { if (isFinite (linear)) ceiling_ = std::clamp (linear, 0.1f, 1.0f); }

    struct Gains { float direct = 1.0f, wet = 1.0f; };

    // From the dry as it comes in: what the direct sound and the wet are turned by.
    Gains process (const float& left, const float& right) noexcept PX_NONBLOCKING
    {
        const float attack = attack_.next(), sustain = sustain_.next(), duck = duck_.next(), release = release_.next();
        const double x = std::min (1.0e6, double (std::max (std::fabs (finiteOrZero (left)), std::fabs (finiteOrZero (right)))));
        follow (quick_, quickHold_, x, quickUp_, quickDown_);
        // The cap's own: at once to the peak, held 25 ms, then down.
        follow (top_, topHold_, x, 1.0, quickDown_);
        slow_ += (quick_ - slow_) * (quick_ > slow_ ? slowUp_ : slowDown_);
        follow (held_, heldHold_, x, quickUp_, tailQuick_);
        longer_ += (held_ - longer_) * (held_ > longer_ ? quickUp_ : tailSlow_);
        const double lead = std::max (0.0, decibels (quick_, slow_) - 1.0), tail = std::max (0.0, decibels (longer_, held_) - 1.0);
        Gains g;
        if (attack != 0.0f || sustain != 0.0f)
        {
            const double db = std::clamp (double (attack) * std::min (12.0, lead) + double (sustain) * std::min (12.0, tail), -12.0, 12.0);
            // Never lifted past three quarters of the ceiling, by its own held peak: so the ease that
            // follows has nothing to hold down suddenly (D-81). What was louder to begin with is not
            // lifted at all.
            const double most = std::max (1.0, 0.75 * double (ceiling_) / std::max (top_, 1.0e-9));
            g.direct = float (std::min (std::pow (10.0, db / 20.0), most));
        }
        // A hit is the quick one 3 dB ahead, all of it at 9; held, and let go over the release.
        const double now = std::clamp ((lead - 3.0) / 6.0, 0.0, 1.0);
        // Worked out again only when the release moves (D-147).
        if (release != releaseWas_) { releaseWas_ = release; letGo_ = std::exp (-1.0 / (double (release) * 0.001 * sr_)); }
        hit_ = now > hit_ ? now : hit_ * letGo_;
        if (hit_ < 1.0e-9) hit_ = 0.0;
        if (duck != 0.0f) g.wet = float (1.0 - 0.9 * double (duck) * hit_);
        return g;
    }

private:
    float releaseWas_ = -1.0f;
    double letGo_ = 0.0;

    static double decibels (double a, double b) noexcept { return 20.0 * std::log10 ((a + 1.0e-9) / (b + 1.0e-9)); }
    static void take (const float& from, float& to, float low, float high) noexcept { if (isFinite (from)) to = std::clamp (from, low, high); }

    // Up quickly; held at its peak for 25 ms, then down.
    void follow (double& e, int& left, double x, double up, double down) const noexcept
    {
        if (x >= e) { e += (x - e) * up; left = hold_; return; }
        if (left > 0) { --left; return; }
        e += (x - e) * down;
        if (e < 1.0e-20) e = 0.0;
    }

    void aim() noexcept
    {
        attack_.setTarget (p_.attack);
        sustain_.setTarget (p_.sustain);
        duck_.setTarget (p_.duck);
        release_.setTarget (p_.releaseMs);
    }

    ShaperParams p_;
    double sr_ = 48000.0, quickUp_ = 1, quickDown_ = 1, slowUp_ = 1, slowDown_ = 1, tailQuick_ = 1, tailSlow_ = 1;
    double quick_ = 0, slow_ = 0, held_ = 0, longer_ = 0, hit_ = 0, top_ = 0;
    int hold_ = 1, quickHold_ = 0, heldHold_ = 0, topHold_ = 0;
    float ceiling_ = 0.9661f;
    Smooth attack_, sustain_, duck_, release_;
};

} // namespace px
