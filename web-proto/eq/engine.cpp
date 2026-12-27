// The EQ test page's engine: the plugin's whole chain from dsp/, then the EQ, then the ceiling, in the order they would
// have in the plugin. Built for WebAssembly by build.sh on GitHub, and natively by test.cpp.
#include "chain.h"
#include "output/ease.h"
#include "output/eq.h"

#include <algorithm>
#include <cmath>
#include <memory>

#if defined(__wasm__)
  #define PX_EXPORT extern "C" __attribute__ ((visibility ("default"), used))
extern "C" void* __cxa_allocate_exception (unsigned long) { __builtin_trap(); }
extern "C" [[noreturn]] void __cxa_throw (void*, void*, void (*) (void*)) { __builtin_trap(); }
#else
  #define PX_EXPORT extern "C"
#endif

namespace
{
constexpr int kMaxBlock = 512;

struct Engine
{
    px::Chain chain;
    px::Eq eq;
    px::Ease ease;
    px::Guard guard;
    px::EqSettings set;
    double rate = 48000.0, bpm = 120.0, quarters = 0.0;
    float axis = 0.0f, held = 1.0f, ceiling = std::pow (10.0f, 0.05f * -0.3f);
    bool water = false;
    std::uint32_t dust = 1;
    float left[kMaxBlock] {}, right[kMaxBlock] {}, before[kMaxBlock * 2] {};

    void init (double sampleRate)
    {
        rate = sampleRate;
        chain.prepare (rate, kMaxBlock);
        eq.prepare (rate); ease.prepare (rate); guard.prepare (rate);
        guard.setCeiling (ceiling);
        clear();
    }
    void clear()
    {
        chain.reset(); ease.reset(); guard.reset();
        chain.setTransport (quarters, bpm, false);
        chain.setParams (params());
        chain.snapSmoothers();
        eq.set (set); eq.reset();
        held = 1.0f;
    }
    px::Params params()
    {
        // A new Parallux, as web-panel/engine/AxisPanel.cpp opens it.
        px::Params p;
        p.perBand = true;
        p.effectsFree = true;
        p.ceiling = ceiling;
        p.below.scoop = 0.97f;
        p.grain.soften = 0.4f;
        p.delay.seconds = float (0.5 * 60.0 / bpm);
        p.below.place = water ? px::Place::Underwater : px::Place::Underground;
        p.axis = axis;
        return p;
    }
    void process (int n)
    {
        for (int i = 0; i < n; ++i)
        {
            // See AxisPanel.cpp: keeps tails above denormals.
            dust = dust * 1664525u + 1013904223u;
            const float d = (dust & 0x80000000u) != 0 ? 1.0e-15f : -1.0e-15f;
            left[i] += d; right[i] += d;
        }
        chain.setTransport (quarters, bpm, true);
        chain.setParams (params());
        chain.process (left, right, std::size_t (n));
        eq.set (set);
        held = 1.0f;
        for (int i = 0; i < n; ++i)
        {
            float &l = left[i], &r = right[i];
            before[i] = l; before[i + kMaxBlock] = r;
            eq.process (l, r);
            const bool on = eq.active();
            const float was = std::max (std::fabs (l), std::fabs (r));
            if (on || ! ease.settled()) ease.process (l, r, ceiling, on);
            guard.limit (l, r);
            const float is = std::max (std::fabs (l), std::fabs (r));
            if (was > 0.1f) held = std::min (held, is / was);
        }
    }
};
std::unique_ptr<Engine> e;
bool band (int b) { return b >= 0 && b < px::Eq::kBands; }
} // namespace

PX_EXPORT void eq_init (double sampleRate) { e = std::make_unique<Engine>(); e->init (sampleRate); }
PX_EXPORT int eq_max_block() { return kMaxBlock; }
PX_EXPORT float* eq_left() { return e->left; }
PX_EXPORT float* eq_right() { return e->right; }
// The sound as it reaches the EQ: left, then right, each eq_max_block() long.
PX_EXPORT float* eq_before() { return e->before; }
PX_EXPORT void eq_clear() { e->clear(); }
PX_EXPORT void eq_process (int n) { e->process (std::clamp (n, 0, kMaxBlock)); }
PX_EXPORT void eq_song (double bpm, double quarters) { e->bpm = bpm; e->quarters = quarters; }
PX_EXPORT void eq_place (float axis, int water) { e->axis = std::clamp (axis, -1.0f, 1.0f); e->water = water != 0; }
PX_EXPORT void eq_on (int on) { e->set.on = on != 0; }
PX_EXPORT void eq_band (int b, int on, float hz, float db, float octaves, int slope) { if (band (b)) e->set.band[b] = { on != 0, hz, db, octaves, slope }; }
// How far the ceiling turned the last block down, 1 not at all.
PX_EXPORT float eq_held() { return e->held; }
// The curve, in dB: one band (0 to 5) or all of them (-1).
PX_EXPORT float eq_curve (int b, float hz) { return band (b) ? px::Eq::responseDb (e->set, b, hz, e->rate) : px::Eq::responseDb (e->set, hz, e->rate); }
