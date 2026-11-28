// Mid/side encode and decode.
//
// The whole width design rests on one property of this pair: the mono fold of
// the decoded signal is the mid, exactly, whatever is done to the side. So any
// widening that only touches S costs nothing in mono. That is why the side is
// the only thing the expander is allowed to scale.
#pragma once

namespace px {

struct MS
{
    float mid, side;
};

inline MS encode (float l, float r) noexcept
{
    return { 0.5f * (l + r), 0.5f * (l - r) };
}

inline void decode (MS ms, float& l, float& r) noexcept
{
    l = ms.mid + ms.side;
    r = ms.mid - ms.side;
}

} // namespace px
