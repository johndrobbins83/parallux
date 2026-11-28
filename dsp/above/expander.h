// The expander: width, as a gain on the side signal.
//
// Classic  0-200%   scales the side that is already there.
// 180      full left-to-right separation: the side is driven to match the mid.
// Ultra    adds the decorrelated side on top, so a mono source gets width that
//          was never in it.
#pragma once
#include "engine/ms.h"

namespace px {

enum class WidthMode { Classic = 0, Wide180 = 1, Ultra = 2 };

class Expander
{
public:
    void setMode (WidthMode m) noexcept { mode_ = m; }

    // width: 0-2 (100% = 1). decorrAmount: 0-1. decorrelated: from Decorrelator.
    float side (float midIn, float sideIn, float decorrelated,
                float width, float decorrAmount) const noexcept
    {
        float s = sideIn;

        switch (mode_)
        {
            case WidthMode::Classic:
                break;
            case WidthMode::Wide180:
                // Push the side toward the level of the mid, which is what full
                // separation means: L and R stop sharing anything.
                s = sideIn + (midIn - sideIn) * 0.5f;
                break;
            case WidthMode::Ultra:
                s = sideIn + decorrelated * decorrAmount;
                break;
        }

        if (mode_ != WidthMode::Ultra && decorrAmount > 0.0f)
            s += decorrelated * decorrAmount;

        return s * width;
    }

private:
    WidthMode mode_ = WidthMode::Classic;
};

} // namespace px
