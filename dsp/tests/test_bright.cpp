// Brightness (D-110): untouched at 0, the top up or down by 8 dB at the ends and the bass left alone,
// both sides alike (so the mono fold moves only as the sound itself does), no step when it moves, and
// through the chain it nulls at 0 and is heard when turned.
#include "chain.h"
#include "output/bright.h"
#include <cmath>
#include <algorithm>
#include <cstdio>
#include <vector>

static int fails = 0;
static void check (bool ok, const char* what) { std::printf ("%s  %s\n", ok ? "pass" : "FAIL", what); if (! ok) ++fails; }

// The level of a sine at hz through Bright at amount, in dB against the sine.
static double gainAt (float amount, double hz)
{
    px::Bright b; b.prepare (48000.0); b.setAmount (amount); b.snap();
    double in = 0, out = 0;
    for (int i = 0; i < 96000; ++i)
    {
        const float x = float (std::sin (2.0 * 3.14159265358979 * hz * i / 48000.0));
        float l = x, r = x;
        b.process (l, r);
        if (i >= 48000) { in += double (x) * x; out += double (l) * l; }
    }
    return 10.0 * std::log10 (out / in);
}

int main()
{
    {
        px::Bright b; b.prepare (48000.0); b.setAmount (0.0f); b.snap();
        bool same = true;
        for (int i = 0; i < 4800; ++i) { const float x = float (std::sin (i * 0.37)), y = float (std::cos (i * 0.11)); float l = x, r = y; b.process (l, r); same = same && l == x && r == y; }
        check (same && ! b.active(), "at 0 it passes everything untouched, bit for bit, and is not run");
    }
    const double hiUp = gainAt (1.0f, 16000), loUp = gainAt (1.0f, 60), hiDown = gainAt (-1.0f, 16000), loDown = gainAt (-1.0f, 60);
    std::printf ("  +100%%: 16 kHz %+.2f dB, 60 Hz %+.2f dB;  -100%%: 16 kHz %+.2f dB, 60 Hz %+.2f dB\n", hiUp, loUp, hiDown, loDown);
    check (hiUp > 7.0 && hiUp < 8.1 && hiDown < -7.0 && hiDown > -8.1, "at the ends the top is 8 dB up or down");
    check (std::fabs (loUp) < 0.3 && std::fabs (loDown) < 0.3, "and the bass is left as it was");
    check (gainAt (0.5f, 16000) > 3.0 && gainAt (0.5f, 16000) < 4.2, "half way, half the dB");

    {
        // Both sides alike: the same sound in each comes out the same in each.
        px::Bright b; b.prepare (48000.0); b.setAmount (0.8f); b.snap();
        bool alike = true;
        for (int i = 0; i < 9600; ++i) { const float x = float (std::sin (i * 0.9) * 0.5); float l = x, r = x; b.process (l, r); alike = alike && l == r; }
        check (alike, "left and right are treated alike, so nothing is added to the sides");
    }
    {
        // Turned all the way in one go, it glides: no sample jumps more than the sine itself does.
        px::Bright b; b.prepare (48000.0); b.setAmount (0.0f); b.snap();
        float was = 0, most = 0;
        for (int i = 0; i < 48000; ++i)
        {
            if (i == 24000) b.setAmount (1.0f);
            float l = float (0.5 * std::sin (2.0 * 3.14159265358979 * 100.0 * i / 48000.0)), r = l;
            b.process (l, r);
            if (i > 0) most = std::max (most, std::fabs (l - was));
            was = l;
        }
        check (most < 0.01f, "moved all the way at once, it glides with no click");
    }
    {
        // Through the chain: nulls at 0, heard at +100%.
        std::vector<float> l (48000), r (48000), l0, r0;
        for (int i = 0; i < 48000; ++i) { l[i] = float (0.3 * std::sin (i * 0.05) + 0.1 * std::sin (i * 1.7)); r[i] = float (0.3 * std::sin (i * 0.05) - 0.1 * std::sin (i * 1.9)); }
        l0 = l; r0 = r;
        px::Chain c; c.prepare (48000.0, 256); px::Params p; c.setParams (p); c.snapSmoothers();
        for (int i = 0; i < 48000; i += 256) c.process (l.data() + i, r.data() + i, std::size_t (std::min (256, 48000 - i)));
        bool nulls = true; for (int i = 0; i < 48000; ++i) nulls = nulls && l[i] == l0[i] && r[i] == r0[i];
        check (nulls, "through the chain at 0 the plugin nulls");
        l = l0; r = r0;
        px::Chain d; d.prepare (48000.0, 256); p.brightness = 1.0f; d.setParams (p); d.snapSmoothers();
        for (int i = 0; i < 48000; i += 256) d.process (l.data() + i, r.data() + i, std::size_t (std::min (256, 48000 - i)));
        double diff = 0; for (int i = 24000; i < 48000; ++i) diff = std::max (diff, double (std::fabs (l[i] - l0[i])));
        check (diff > 0.05, "and at +100% it is heard");
    }
    {
        // Turned back to 0 by hand, the settings sent again with every block as a host does: the sound itself within
        // a second, whatever it was at and however short the blocks (D-193: on Linux it never quite was).
        int off = 0;
        for (int block : { 16, 32, 64, 256 })
            for (float amount : { -1.0f, -0.6f, 0.3f, 0.7f, 1.0f })
            {
                px::Chain c; c.prepare (48000.0, 256); px::Params p; p.brightness = amount; c.setParams (p); c.snapSmoothers();
                p.brightness = 0.0f;
                bool same = true;
                for (int i = 0; i < 72000; i += block)
                {
                    float l[256], r[256], l0[256], r0[256];
                    for (int k = 0; k < block; ++k) { l[k] = l0[k] = float (0.3 * std::sin ((i + k) * 0.05) + 0.1 * std::sin ((i + k) * 1.7)); r[k] = r0[k] = float (0.3 * std::sin ((i + k) * 0.05) - 0.1 * std::sin ((i + k) * 1.9)); }
                    c.setParams (p); c.process (l, r, std::size_t (block));
                    if (i >= 48000) for (int k = 0; k < block; ++k) same = same && l[k] == l0[k] && r[k] == r0[k];
                }
                if (! same) { ++off; std::printf ("      from %+.1f, blocks of %d\n", double (amount), block); }
            }
        check (off == 0, "turned back to 0, the plugin nulls again");
    }
    std::printf (fails ? "BRIGHT: FAILED\n" : "BRIGHT: all good\n");
    return fails ? 1 : 0;
}
