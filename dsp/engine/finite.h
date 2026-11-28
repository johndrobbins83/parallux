// A finite-number test that survives fast-math.
//
// The core builds with /fp:fast (MSVC) and -ffast-math (GCC, Clang). Under
// GCC and Clang that implies -ffinite-math-only, which lets the compiler fold
// std::isfinite(x) to true, so a NaN guard written with it can vanish from the
// build entirely. This looks at the IEEE-754 bit pattern instead: a float is
// NaN or infinite exactly when all eight exponent bits are set. No float
// comparison is involved, so no float mode can optimise it away.
#pragma once
#include <cstdint>
#include <cstring>

namespace px {

inline bool isFinite (float x) noexcept
{
    std::uint32_t bits;
    std::memcpy (&bits, &x, sizeof bits);
    return (bits & 0x7f800000u) != 0x7f800000u;
}

} // namespace px
