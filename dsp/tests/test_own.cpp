// A control taken over (D-165, John: "Takes over"): owned, it is heard exactly as set wherever the
// Axis is, and the rest follow the Axis as they always have. Nothing owned changes nothing.
#include "chain.h"
#include <cmath>
#include <cstdio>
#include <cstring>
#include <initializer_list>
#include <string>
#include <vector>

using px::Params;
using Own = Params::Own;

static int fails = 0;
static void check (bool ok, const std::string& what)
{
    std::printf ("%s  %s\n", ok ? "pass" : "FAIL", what.c_str()); if (! ok) ++fails;
}

// Something away from each control's default, inside its travel.
static Params setAway()
{
    Params p;
    p.width = p.widthLow = p.widthHigh = 0.6f; p.dist = p.distLow = p.distHigh = 0.2f;
    p.send = p.sendLow = p.sendHigh = 0.1f;
    p.space.a.size = p.space.b.size = 0.3f; p.space.a.decay = p.space.b.decay = 0.9f; p.space.a.damp = p.space.b.damp = 5000.0f;
    p.echo = { 0.1f, 0.2f, 0.3f }; p.halo = { 0.05f, 0.0f, 0.15f }; p.delay.feedback = 0.2f;
    p.shaper = { 0.1f, -0.1f, 0.2f, 120.0f };
    p.grain.mix = 0.0f; p.grain.sizeMs = 80; p.grain.density = 5; p.grain.pitch = 7; p.grain.spread = 0.1f;
    p.grain.position = 0.4f; p.grain.panSpread = 0.2f; p.grain.reverse = 0.1f; p.grain.timing = 0.3f; p.grain.room = 0.2f;
    p.below.amount = 0.3f; p.below.cutoff = 0.25f; p.below.reso = -0.1f; p.below.leak = 0.0f; p.below.warble = 0.0f;
    return p;
}

int main()
{
    // Nothing owned: onAxis is the place, bit for bit, everywhere on the Axis.
    for (float a : { -1.0f, -0.85f, -0.5f, -0.05f, 0.0f, 0.05f, 0.33f, 0.66f, 1.0f })
    {
        Params p = setAway(); p.axis = a;
        const Params x = p.onAxis(), y = p.onAxisFree();
        bool same = true;
        for (int k = 0; k < Params::kOwnCount; ++k)
        {
            const float fx = Params::field (x, Own (k)), fy = Params::field (y, Own (k));
            same = same && std::memcmp (&fx, &fy, sizeof (float)) == 0;
        }
        check (same, "nothing owned at " + std::to_string (a) + ": every control as the Axis has it");
    }

    // Each control owned by itself is as set, and every other control is as the Axis has it.
    int wrongOwned = 0, wrongOthers = 0, cases = 0;
    for (float a : { -1.0f, -0.6f, 0.4f, 1.0f })
        for (int k = 0; k < Params::kOwnCount; ++k)
        {
            Params p = setAway(); p.axis = a;
            const Params free = p.onAxis();
            p.setOwned (Own (k), true);
            const Params got = p.onAxis();
            ++cases;
            const bool fadedAbove = Own (k) == Own::belowAmount && a > 0.0f;
            if (! fadedAbove && Params::field (got, Own (k)) != Params::field (p, Own (k))) ++wrongOwned;
            for (int j = 0; j < Params::kOwnCount; ++j)
                if (j != k && Params::field (got, Own (j)) != Params::field (free, Own (j))) { ++wrongOthers; break; }
        }
    check (wrongOwned == 0, "an owned control is heard as set (" + std::to_string (wrongOwned) + " of " + std::to_string (cases) + " not)");
    check (wrongOthers == 0, "owning one control leaves every other as the Axis has it (" + std::to_string (wrongOthers) + " not)");

    // Above, what is below is gone (D-85), owned or not.
    {
        Params p = setAway(); p.axis = 0.5f; p.setOwned (Own::belowAmount, true);
        check (p.onAxis().below.amount == 0.0f, "an owned Amount is still gone above the centre");
    }

    // Heaven without its grains and its room, which no control could do before (D-164, the drums).
    {
        Params p; p.axis = 1.0f;
        check (p.onAxis().grain.mix > 0.5f && p.onAxis().send > 0.3f, "Heaven brings grains and the room");
        p.grain.mix = 0.0f; p.send = p.sendLow = p.sendHigh = 0.0f;
        for (Own c : { Own::grainMix, Own::send, Own::sendLow, Own::sendHigh }) p.setOwned (c, true);
        const Params q = p.onAxis();
        check (q.grain.mix == 0.0f && q.send == 0.0f && q.sendLow == 0.0f && q.sendHigh == 0.0f, "owned at 0, Heaven has neither");
        Params h; h.axis = 1.0f;
        const Params heaven = h.onAxis();
        check (q.width == heaven.width && q.space.a.decay == heaven.space.a.decay && q.halo.centre == heaven.halo.centre && q.placeGain == heaven.placeGain,
               "and keeps the rest of Heaven");
    }

    // The null: at the centre, every control owned at its default, the output is the input bit for bit.
    {
        Params p;
        for (int k = 0; k < Params::kOwnCount; ++k) p.setOwned (Own (k), true);
        px::Chain chain;
        chain.prepare (48000, 256);
        chain.setParams (p);
        chain.snapSmoothers();
        std::vector<float> l (48000), r (48000), l0, r0;
        unsigned s = 11;
        for (std::size_t i = 0; i < l.size(); ++i) { s = s * 1664525u + 1013904223u; l[i] = float (int (s >> 9) % 20000 - 10000) / 12000.0f; r[i] = 0.7f * l[i] + 0.1f * std::sin (0.01f * float (i)); }
        l0 = l; r0 = r;
        for (std::size_t i = 0; i < l.size(); i += 256) chain.process (l.data() + i, r.data() + i, std::min<std::size_t> (256, l.size() - i));
        check (std::memcmp (l.data(), l0.data(), l.size() * sizeof (float)) == 0 && std::memcmp (r.data(), r0.data(), r.size() * sizeof (float)) == 0,
               "at the centre with every control owned at its default, the output is the input bit for bit");
    }

    // Owned at the ends of their travel, anywhere on the Axis, the chain stays finite and bounded.
    {
        float most = 0.0f; bool finite = true;
        for (float a : { -1.0f, 1.0f })
            for (bool high : { false, true })
            {
                Params p; p.axis = a;
                for (int k = 0; k < Params::kOwnCount; ++k) { p.setOwned (Own (k), true); Params::field (p, Own (k)) = high ? 1e9f : -1e9f; }
                px::Chain chain;
                chain.prepare (48000, 256);
                chain.setParams (p);
                std::vector<float> l (96000), r (96000);
                for (std::size_t i = 0; i < l.size(); ++i) { l[i] = 0.5f * std::sin (0.05f * float (i)); r[i] = i % 4800 < 10 ? 0.9f : 0.0f; }
                for (std::size_t i = 0; i < l.size(); i += 256) chain.process (l.data() + i, r.data() + i, std::min<std::size_t> (256, l.size() - i));
                for (std::size_t i = 0; i < l.size(); ++i) { finite = finite && std::isfinite (l[i]) && std::isfinite (r[i]); most = std::fmax (most, std::fmax (std::fabs (l[i]), std::fabs (r[i]))); }
            }
        check (finite && most <= 1.0f, "owned at the ends of every travel, the output is finite and under the ceiling (" + std::to_string (most) + ")");
    }

    std::printf (fails ? "\n%d failed\n" : "\nall good\n", fails);
    return fails ? 1 : 0;
}
