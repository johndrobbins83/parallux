// The expander: width, as a gain on the side signal.
//
// Classic  0-200%: scales the side that is already there.
// 180      the same, after lifting the side to the level of the mid, which is
//          full left-to-right separation (correlation 0). Only ever a gain on
//          the side: adding mid to the side would pan the source instead.
// Ultra    adds the decorrelated side on top, so a mono source gets width that
//          was never in it. The only mode that does.
//
// The mode arrives as two smoothed amounts rather than a switch, so changing it
// while audio plays is a short crossfade. See D-28 in DECISIONS.md.
#pragma once
#include <algorithm>
#include <cmath>

namespace px {

enum class WidthMode { Classic = 0, Wide180 = 1, Ultra = 2 };

class Expander
{
public:
    void prepare (double sampleRate)
    {
        meas_ = float (std::exp (-1.0 / (0.200 * sampleRate)));
        reset();
    }

    void reset() noexcept { midEnv_ = sideEnv_ = 0.0f; }

    // width: 0-2 (100% = 1). separation: 0-1, how much of the 180 gain applies.
    // decorrAmount: 0-1, Ultra's added side; the caller holds it at 0 otherwise.
    float side (float midIn, float sideIn, float decorrelated,
                float width, float separation, float decorrAmount) noexcept
    {
        // Limited to +12 dBFS, so one wild sample cannot swamp or overflow them.
        const float mc = std::clamp (midIn, -4.0f, 4.0f), sc = std::clamp (sideIn, -4.0f, 4.0f);
        const float m2 = mc * mc, s2 = sc * sc;
        midEnv_  = m2 + (midEnv_  - m2) * meas_;
        sideEnv_ = s2 + (sideEnv_ - s2) * meas_;

        float s = sideIn;
        if (separation > 0.0f)
            s *= 1.0f + (separationGain() - 1.0f) * separation;

        s += decorrelated * decorrAmount;
        return s * width;
    }

    // The same for one band, using the gain the whole signal measured in the
    // last call to side(). One gain for all bands, so 180 does not change
    // character the moment one band is moved.
    float bandSide (float sideIn, float decorrelated,
                    float width, float separation, float decorrAmount) const noexcept
    {
        float s = sideIn;
        if (separation > 0.0f)
            s *= 1.0f + (separationGain() - 1.0f) * separation;

        s += decorrelated * decorrAmount;
        return s * width;
    }

private:
    // Never below 1, so 180 cannot narrow. Capped, so the faint side noise of a
    // nearly mono recording is not dragged up to full level. The floor returns
    // the gain to 1 as the signal falls to silence.
    float separationGain() const noexcept
    {
        constexpr float kMax = 4.0f;      // +12 dB
        constexpr float kFloor = 1.0e-8f; // -80 dBFS
        const float g = std::sqrt ((midEnv_ + kFloor) / (sideEnv_ + kFloor));
        return g < 1.0f ? 1.0f : (g > kMax ? kMax : g);
    }

    float meas_ = 0.0f, midEnv_ = 0.0f, sideEnv_ = 0.0f;
};

} // namespace px
