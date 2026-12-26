// What the left, the centre and the right of a sound send to the reverb, the delay and
// the shimmer, and those three together (D-61 to D-65). Wet only: nothing sent is
// nothing heard. Each runs only while something is sent to it and until it has died
// away, so what is not used costs nothing.
#pragma once
#include "above/delay.h"
#include "above/distance.h"
#include "above/space.h"
#include "engine/finite.h"
#include "engine/realtime.h"
#include "engine/smooth.h"
#include <algorithm>
#include <cmath>

namespace px {

// The three of a sound. What its two sides share is the centre; the rest stays in its
// own channel. A mono sound is all centre, to the bit, and a sound on one side only is
// all that side's.
class Sides
{
public:
    struct Three { float left = 0.0f, centre = 0.0f, right = 0.0f; };

    void prepare (double sampleRate)
    {
        listen_ = 1.0 / (0.050 * sampleRate);
        follow_ = 1.0 / (0.020 * sampleRate);
        reset();
    }

    void reset() noexcept { ll_ = rr_ = dd_ = apart_ = 0.0; }

    Three process (const StereoFrame& in) noexcept PX_NONBLOCKING
    {
        const float l = std::clamp (finiteOrZero (in.left),  -1.0e6f, 1.0e6f);
        const float r = std::clamp (finiteOrZero (in.right), -1.0e6f, 1.0e6f);
        track (ll_, double (l) * l);
        track (rr_, double (r) * r);
        track (dd_, (double (l) - r) * (double (l) - r));
        // In double: so slow an average, in float, loses digits as the rate goes up.
        const double sum = ll_ + rr_;
        // How far apart they are, from what differs: LL + RR - 2 LR is the power of L - R,
        // and so is exactly 0 for a mono sound. Kept as how alike, near 1, it would lose
        // its last digits just where a stereo sound begins (as in D-34).
        const double now = sum > 1.0e-12 ? std::clamp (dd_ / sum, 0.0, 1.0) : 0.0;
        apart_ += (now - apart_) * follow_;
        const float apart = float (apart_), alike = float (1.0 - apart_);
        return { apart * l, alike * (0.5f * l + 0.5f * r), apart * r };
    }

private:
    void track (double& e, double x) const noexcept
    {
        e += (x - e) * listen_;
        if (std::fabs (e) < 1.0e-60) e = 0.0;
    }

    double listen_ = 0.0, follow_ = 0.0, ll_ = 0.0, rr_ = 0.0, dd_ = 0.0, apart_ = 0.0;
};

// 0 to 1 each.
struct Amounts { float left = 0.0f, centre = 0.0f, right = 0.0f; };

struct WetParams
{
    SpaceParams space;                              // both rooms'; its own shimmer is not used
    ShimmerParams shimmer { 0.5f, 12, 0.4f, 6000.0f };
    DelayParams delay;
    Amounts reverb { 1.0f, 1.0f, 1.0f }, echo, halo;
    // What goes to the delay and the shimmer from the sound itself, whatever is sent (D-182). The three
    // above are of what is sent, by the bands' Send and Distance.
    Amounts echoStraight, haloStraight;
    // The cloud of grains to the delay and to the shimmer, by itself (D-190).
    float echoGrains = 0.0f, haloGrains = 0.0f;
    float haloWidth = 1.0f;     // the shimmer's return, as wide as the room's times this, up to 2 (D-107)
};

class Wet
{
public:
    // How much more the reverb's rooms drift than D-49 has it. The shimmer's do not, so
    // that it stays in tune.
    static constexpr float kDrift = 4.0f;

    void prepare (double sampleRate)
    {
        // Longer than anything in a room can take to come out: the longest pre-delay,
        // the diffuser and the longest line.
        quietLen_ = std::max (1, int (0.6 * sampleRate));
        sides_.prepare (sampleRate);
        straightSides_.prepare (sampleRate);
        cloudSides_.prepare (sampleRate);
        reverb_.setDrift (kDrift);
        reverb_.prepare (sampleRate);
        halo_.prepare (sampleRate);
        delay_.prepare (sampleRate);
        for (auto& part : gain_) for (auto& g : part) g.prepare (sampleRate, 20.0f);
        for (auto& part : straight_) for (auto& g : part) g.prepare (sampleRate, 20.0f);
        for (auto& g : grains_) g.prepare (sampleRate, 20.0f);
        reset();
    }

    void reset() noexcept
    {
        sides_.reset();
        straightSides_.reset();
        cloudSides_.reset();
        hearing_ = clouded_ = false;
        reverb_.reset();
        halo_.reset();
        delay_.restart();
        for (int k = 0; k < kParts; ++k) { on_[k] = false; quiet_[k] = 0; }
        snap();
    }

    // Jump to what was last asked for, with no ramp.
    void snap() noexcept
    {
        reverb_.snap();
        halo_.snap();
        delay_.snap();
        for (auto& part : gain_) for (auto& g : part) g.snap (g.target());
        for (auto& part : straight_) for (auto& g : part) g.snap (g.target());
        for (auto& g : grains_) g.snap (g.target());
    }

    // A bad number leaves that setting as it was (D-29).
    void setParams (const WetParams& p) noexcept
    {
        SpaceParams s = p.space;
        s.shimmer = p.shimmer;
        const float roomWidth = s.width;
        if (isFinite (p.haloWidth)) s.width = std::clamp (s.width * p.haloWidth, 0.0f, 2.0f);
        halo_.setParams (s);
        s.width = roomWidth;
        s.shimmer.amount = 0.0f;
        reverb_.setParams (s);
        delay_.setParams (p.delay);
        const Amounts* all[kParts] { &p.reverb, &p.echo, &p.halo };
        for (int k = 0; k < kParts; ++k)
        {
            take (all[k]->left,   gain_[k][0]);
            take (all[k]->centre, gain_[k][1]);
            take (all[k]->right,  gain_[k][2]);
        }
        const Amounts* straight[2] { &p.echoStraight, &p.haloStraight };
        for (int k = 0; k < 2; ++k)
        {
            take (straight[k]->left,   straight_[k][0]);
            take (straight[k]->centre, straight_[k][1]);
            take (straight[k]->right,  straight_[k][2]);
        }
        take (p.echoGrains, grains_[0]);
        take (p.haloGrains, grains_[1]);
    }

    // Whether any of them is still on its way to nothing.
    bool running() const noexcept { return on_[kReverb] || on_[kEcho] || on_[kHalo]; }

    // Whether the sound itself is wanted by the delay or the shimmer, now or while it fades.
    bool straight() const noexcept { return up (straight_[0]) || up (straight_[1]); }

    // Whether the cloud is, the same.
    bool grains() const noexcept { return up (grains_[0]) || up (grains_[1]); }

    // sending: whether anything is sent at all, quiet or not. sound: the sound itself, which only
    // what is straight() hears. cloud: the grains, while there are any (clouded), for grains().
    StereoFrame process (const StereoFrame& sent, bool sending, const StereoFrame& sound = {},
                         const StereoFrame& cloud = {}, bool clouded = false) noexcept PX_NONBLOCKING
    {
        clouded = clouded && grains();
        if (clouded && ! clouded_) cloudSides_.reset();
        clouded_ = clouded;
        cloud_ = clouded ? cloudSides_.process (cloud) : Sides::Three {};
        const bool direct = straight();
        if (direct && ! hearing_) straightSides_.reset();
        hearing_ = direct;
        direct_ = direct ? straightSides_.process (sound) : Sides::Three {};
        // Nothing has been heard of it for long enough, so it begins as new.
        if (sending && ! running()) sides_.reset();
        const auto three = sides_.process (sent);

        StereoFrame out;
        float a = 0.0f, b = 0.0f, c = 0.0f;
        if (begin (kReverb, sending, three, a, b, c))
        {
            add (out, reverb_.feed (c + a, c + b));
            end (kReverb, sending, reverb_.ringing() >= kQuiet);
        }
        if (begin (kHalo, sending, three, a, b, c))
        {
            add (out, halo_.feed (c + a, c + b));
            end (kHalo, sending, halo_.ringing() >= kQuiet);
        }
        if (begin (kEcho, sending, three, a, b, c))
        {
            add (out, delay_.process (c, a, b));
            // It knows by itself: up to 8 seconds go by between two echoes.
            if (! wanted (kEcho, sending) && ! delay_.ringing()) on_[kEcho] = false;
        }
        return out;
    }

private:
    static constexpr int kReverb = 0, kEcho = 1, kHalo = 2, kParts = 3;
    static constexpr float kQuiet = 1.0e-8f;

    static void take (const float& v, Smooth& to) noexcept
    {
        if (isFinite (v)) to.setTarget (std::clamp (v, 0.0f, 1.0f));
    }

    static void add (StereoFrame& to, const StereoFrame& x) noexcept
    {
        to.left += x.left;
        to.right += x.right;
    }

    static bool up (const Smooth& g) noexcept { return g.target() != 0.0f || g.current() != 0.0f; }
    static bool up (const Smooth (&part)[3]) noexcept
    {
        for (const auto& g : part) if (up (g)) return true;
        return false;
    }

    bool wanted (int k, bool sending) const noexcept
    {
        return (sending && up (gain_[k])) || (k != kReverb && (up (straight_[k - 1]) || (clouded_ && up (grains_[k - 1]))));
    }

    // What feeds this one, if it is running or should be.
    bool begin (int k, bool sending, const Sides::Three& three, float& a, float& b, float& c) noexcept
    {
        a = gain_[k][0].next() * three.left;
        c = gain_[k][1].next() * three.centre;
        b = gain_[k][2].next() * three.right;
        if (k != kReverb && up (straight_[k - 1]))
        {
            a += straight_[k - 1][0].next() * direct_.left;
            c += straight_[k - 1][1].next() * direct_.centre;
            b += straight_[k - 1][2].next() * direct_.right;
        }
        if (k != kReverb && up (grains_[k - 1]))
        {
            const float g = grains_[k - 1].next();
            a += g * cloud_.left;
            c += g * cloud_.centre;
            b += g * cloud_.right;
        }
        if (! on_[k])
        {
            if (! wanted (k, sending)) return false;
            if (k == kReverb) reverb_.restart();
            if (k == kHalo) halo_.restart();
            if (k == kEcho) delay_.restart();
            on_[k] = true;
            quiet_[k] = 0;
        }
        return true;
    }

    void end (int k, bool sending, bool ringing) noexcept
    {
        quiet_[k] = wanted (k, sending) || ringing ? 0 : quiet_[k] + 1;
        if (quiet_[k] >= quietLen_) on_[k] = false;
    }

    Sides sides_, straightSides_, cloudSides_;
    Sides::Three direct_, cloud_;
    bool clouded_ = false;          // whether cloudSides_ heard the sample before
    bool hearing_ = false;          // whether straightSides_ heard the sample before
    Space reverb_, halo_;
    PingPong delay_;
    Smooth gain_[kParts][3];
    Smooth straight_[2][3];         // the delay's and the shimmer's
    Smooth grains_[2];              // and the cloud's to each
    bool on_[kParts] {};
    int quiet_[kParts] {}, quietLen_ = 1;
};

} // namespace px
