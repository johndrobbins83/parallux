// The pan law: a null at the centre, constant power everywhere, silence at the ends.
#include "engine/pan.h"
#include <algorithm>
#include <cmath>
#include <cstdio>

static int fails = 0;
static void check (bool ok, const char* what) {
    std::printf ("%s  %s\n", ok ? "pass" : "FAIL", what); if (!ok) ++fails;
}

int main()
{
    const auto c = px::panGains (0.0f);
    check (c.left == 1.0f && c.right == 1.0f, "the centre is exactly 1, so it nulls");

    const auto l = px::panGains (-1.0f), r = px::panGains (1.0f);
    check (l.right == 0.0f && r.left == 0.0f, "the far side is exactly silent at the ends");
    check (std::fabs (l.left - 1.41421356f) < 1e-6f && std::fabs (r.right - 1.41421356f) < 1e-6f,
           "the near side is +3 dB at the ends");
    const auto over = px::panGains (1.5f), under = px::panGains (-1.5f);
    check (over.left == 0.0f && under.right == 0.0f && over.right == r.right && under.left == l.left,
           "past the ends is the same as the ends");

    double power = 0, mirror = 0, step = 0, law = 0;
    bool ordered = true;
    auto prev = l;
    for (int i = -10000; i <= 10000; ++i)
    {
        const float p = float (i) / 10000.0f;
        const auto g = px::panGains (p), m = px::panGains (-p);
        const double gl = g.left, gr = g.right;
        power  = std::max (power, std::fabs (gl * gl + gr * gr - 2.0));
        mirror = std::max (mirror, std::fabs (gl - m.right));
        step   = std::max (step, std::max (std::fabs (gl - prev.left), std::fabs (gr - prev.right)));
        // sin/cos, so the angle moves evenly with the control.
        law = std::max (law, std::fabs (std::atan2 (gr, gl) - (double (p) + 1.0) * 0.785398163397));
        if (i > -10000 && (g.left > prev.left || g.right < prev.right)) ordered = false;
        prev = g;
    }
    std::printf ("power %.2e  mirror %.2e  step %.2e  law %.2e\n", power, mirror, step, law);
    check (power < 1e-5, "the power is constant across the range");
    check (mirror < 1e-6, "left and right mirror each other");
    check (step < 2e-4, "no jump anywhere, including into the exact centre and ends");
    check (law < 1e-5, "it is the sin/cos law");
    check (ordered, "moving right only ever lowers the left and raises the right");

    std::printf (fails ? "\n%d failed\n" : "\nall good\n", fails);
    return fails ? 1 : 0;
}
