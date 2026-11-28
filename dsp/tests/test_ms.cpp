// Mid/side: the round trip is exact, and - the property the whole width design
// rests on - the mono fold of a decode is the mid, whatever the side does.
#include "engine/ms.h"
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <initializer_list>

static int fails = 0;
static void check (bool ok, const char* what) {
    std::printf ("%s  %s\n", ok ? "pass" : "FAIL", what); if (!ok) ++fails;
}

int main()
{
    double worstRound = 0.0, worstFold = 0.0;
    unsigned rng = 7;
    for (int i = 0; i < 200000; ++i)
    {
        rng = rng * 1664525u + 1013904223u;
        const float l = float (int (rng >> 9) % 20000 - 10000) / 10000.0f;
        rng = rng * 1664525u + 1013904223u;
        const float r = float (int (rng >> 9) % 20000 - 10000) / 10000.0f;

        auto ms = px::encode (l, r);
        float l2, r2; px::decode (ms, l2, r2);
        worstRound = std::fmax (worstRound, std::fmax (std::fabs (l2 - l), std::fabs (r2 - r)));

        // scale the side by anything at all; the fold must not move
        for (float w : { 0.0f, 0.5f, 2.0f, 8.0f, -3.0f })
        {
            px::MS m2 { ms.mid, ms.side * w };
            float a, b; px::decode (m2, a, b);
            worstFold = std::fmax (worstFold, std::fabs (0.5f * (a + b) - ms.mid));
        }
    }
    std::printf ("round trip error %.3e   fold error %.3e\n", worstRound, worstFold);
    check (worstRound < 1e-6, "encode/decode round trip is exact");
    check (worstFold  < 1e-6, "the mono fold is the mid, whatever the side does");
    std::printf (fails ? "\n%d failed\n" : "\nall good\n", fails);
    return fails ? 1 : 0;
}
