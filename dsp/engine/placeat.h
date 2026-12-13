#pragma once
// Where a control lands once the Axis's place has moved it (Stage F-3, D-136): the place moves
// where the control's default lands, and both ends stay its ends. The travel under the default is
// spread over the bottom up to the place, the travel over it over the place up to the top. So at
// its default a control is exactly the place as tuned, and every bit of its travel still does
// something unless the place is already at an end. Added and held to the range instead, a place
// near an end left the rest of the control dead (D-135).
#include "engine/finite.h"
#include <algorithm>
#include <cmath>

namespace px {

// set: where the control is; by: what the place adds at the default def; lo, hi: the range.
inline float placeAt (float set, float by, float def, float lo, float hi) noexcept
{
    if (! isFinite (set) || ! isFinite (by)) return std::clamp (isFinite (set) ? set : def, lo, hi);
    def = std::clamp (def, lo, hi);
    const float p = std::clamp (def + by, lo, hi);
    if (set == def) return p;
    set = std::clamp (set, lo, hi);
    // The ends are the ends to the bit: the sums below can round to a hair inside them.
    if (set <= lo && def > lo) return lo;
    if (set >= hi && hi > def) return hi;
    if (set < def) return def > lo ? lo + (set - lo) * ((p - lo) / (def - lo)) : p;
    return hi > def ? p + (set - def) * ((hi - p) / (hi - def)) : p;
}

// The same for a control that a place multiplies (a time, a frequency): in ratio, so a step of
// the control is as long a step wherever it is. All of them above zero.
inline float placeAtRatio (float set, float times, float def, float lo, float hi) noexcept
{
    if (! (set > 0.0f) || ! (times > 0.0f) || ! isFinite (set) || ! isFinite (times)) return std::clamp (set > 0.0f && isFinite (set) ? set : def, lo, hi);
    if (set == def) return std::clamp (def * times, lo, hi);
    return std::exp (placeAt (std::log (set), std::log (times), std::log (def), std::log (lo), std::log (hi)));
}

} // namespace px
