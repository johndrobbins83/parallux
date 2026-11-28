// The guard stage: bass mono, the correlation guard, the ceiling and the
// bad-number guard. Session rule 6 says no module may lean on this to stay
// bounded, so these tests check it works, not that it rescues anything.
#include "chain.h"
#include <cmath>
#include <cstdio>
#include <vector>
#include <limits>

static int fails = 0;
constexpr double sr = 48000.0;

static void check (bool ok, const char* what) {
    std::printf ("%s  %s\n", ok ? "pass" : "FAIL", what); if (!ok) ++fails;
}

int main()
{

    // 1. bass mono: the claim is that side energy below the cutoff is pulled
    // out, so measure that rather than left/right balance. A one-pole split
    // leaks some of a 50 Hz tone into the high path, which is why the balance
    // alone never reads as perfectly centred and is the wrong thing to assert.
    {
        auto sideRms = [] (bool on)
        {
            px::Params p; p.bassMonoHz = on ? 120.0f : 0.0f; p.guard = px::GuardMode::Off;
            px::Chain c; c.prepare (sr, 512); c.setParams (p); c.snapSmoothers();
            std::vector<float> L (24000), R (24000, 0.0f);
            for (std::size_t i = 0; i < L.size(); ++i)
                L[i] = float (0.5 * std::sin (6.283185307 * 50.0 * double (i) / sr));
            c.process (L.data(), R.data(), L.size());
            double s2 = 0;
            for (std::size_t i = 8000; i < L.size(); ++i)
            { const double sd = 0.5 * (L[i] - R[i]); s2 += sd * sd; }
            return std::sqrt (s2 / double (L.size() - 8000));
        };
        const double off = sideRms (false), on = sideRms (true);
        const double drop = 20.0 * std::log10 ((on + 1e-12) / (off + 1e-12));
        std::printf ("bass mono at 50 Hz: side energy %+.1f dB\n", drop);
        check (drop < -6.0, "bass mono pulls the side out below the cutoff");
    }

    // 2. above the cutoff it is left alone
    {
        px::Params p; p.bassMonoHz = 120.0f; p.guard = px::GuardMode::Off;
        px::Chain c; c.prepare (sr, 512); c.setParams (p); c.snapSmoothers();
        std::vector<float> L (24000), R (24000, 0.0f);
        for (std::size_t i = 0; i < L.size(); ++i)
            L[i] = float (0.5 * std::sin (6.283185307 * 2000.0 * double (i) / sr));
        c.process (L.data(), R.data(), L.size());
        double el = 0, er = 0;
        for (std::size_t i = 8000; i < L.size(); ++i) { el += L[i]*L[i]; er += R[i]*R[i]; }
        std::printf ("2 kHz hard left: left/right energy ratio %.1f\n", er > 0 ? el/er : 1e9);
        check (er < el * 0.02, "a 2 kHz tone hard left stays left");
    }

    // 3. the ceiling holds against a full-scale square wave
    {
        px::Params p; p.ceiling = 0.9661f; p.width = 2.0f;
        px::Chain c; c.prepare (sr, 512); c.setParams (p); c.snapSmoothers();
        std::vector<float> L (9600), R (9600);
        for (std::size_t i = 0; i < L.size(); ++i)
        { L[i] = (i / 50) % 2 ? 1.0f : -1.0f; R[i] = -L[i]; }
        c.process (L.data(), R.data(), L.size());
        float peak = 0.0f;
        for (std::size_t i = 0; i < L.size(); ++i)
            peak = std::fmax (peak, std::fmax (std::fabs (L[i]), std::fabs (R[i])));
        std::printf ("square wave in: peak out %.4f (ceiling 0.9661)\n", peak);
        check (peak <= 0.9662f, "nothing gets past the ceiling");
    }

    // 4. bad numbers never reach the host
    {
        px::Params p; px::Chain c; c.prepare (sr, 512); c.setParams (p); c.snapSmoothers();
        std::vector<float> L (512, 0.1f), R (512, 0.1f);
        L[10] = std::nanf (""); R[20] = std::numeric_limits<float>::infinity();
        L[30] = -std::numeric_limits<float>::infinity();
        c.process (L.data(), R.data(), L.size());
        bool clean = true;
        for (std::size_t i = 0; i < L.size(); ++i)
            if (!std::isfinite (L[i]) || !std::isfinite (R[i])) clean = false;
        check (clean, "NaN and infinity are replaced with silence");
    }

    // 5. the correlation guard acts on a signal that cancels, and only then
    {
        std::vector<float> L (48000), R (48000);
        unsigned rng = 3;
        for (std::size_t i = 0; i < L.size(); ++i)
        {
            rng = rng * 1664525u + 1013904223u;
            const float n = float (double (rng >> 8) / 8388608.0 - 1.0) * 0.4f;
            L[i] = n; R[i] = -n;                      // perfectly out of phase
        }
        px::Params p; p.guard = px::GuardMode::Soft; p.bassMonoHz = 0.0f;
        px::Chain c; c.prepare (sr, 512); c.setParams (p); c.snapSmoothers();
        c.process (L.data(), R.data(), L.size());
        std::printf ("out-of-phase input: side gain settled at %.3f, guard %s\n",
                     c.guard().sideGain(), c.guard().guardActive() ? "active" : "idle");
        check (c.guard().guardActive(), "the guard engages on a cancelling signal");

        std::vector<float> L2 (48000), R2 (48000);
        for (std::size_t i = 0; i < L2.size(); ++i)
        { L2[i] = 0.3f * std::sin (float (6.283185307 * 440.0 * double (i) / sr)); R2[i] = L2[i]; }
        px::Chain c2; c2.prepare (sr, 512); c2.setParams (p); c2.snapSmoothers();
        c2.process (L2.data(), R2.data(), L2.size());
        std::printf ("mono input: side gain %.3f, guard %s\n",
                     c2.guard().sideGain(), c2.guard().guardActive() ? "active" : "idle");
        check (!c2.guard().guardActive(), "and stays out of the way on a mono signal");
    }

    std::printf (fails ? "\n%d failed\n" : "\nall good\n", fails);
    return fails ? 1 : 0;
}
