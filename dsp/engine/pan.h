// Constant-power sin/cos pan law, as a pair of gains.
//
// Normalised to exactly 1 at the centre, so a centred panner is a null. A
// hard-panned channel is therefore +3 dB and the other exactly 0: the power of
// the pair never changes, but its mono fold drops, by 3 dB at the ends (D-33).
#pragma once
#include "engine/realtime.h"
#include <cmath>

namespace px {

struct PanGains { float left, right; };

// position: -1 (left) to +1 (right). Smooth it before it gets here.
inline PanGains panGains (float position) noexcept PX_NONBLOCKING
{
    constexpr float kRoot2 = 1.41421356f, kQuarterPi = 0.78539816f;

    // Exact, rather than however sin and cos happen to round.
    if (position == 0.0f)  return { 1.0f, 1.0f };
    if (position <= -1.0f) return { kRoot2, 0.0f };
    if (position >= 1.0f)  return { 0.0f, kRoot2 };

    const float a = (position + 1.0f) * kQuarterPi;
    return { kRoot2 * std::cos (a), kRoot2 * std::sin (a) };
}

} // namespace px
