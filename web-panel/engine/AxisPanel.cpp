// The website's Axis panel: Parallux as it opens, with only the Axis (and Earth or Water) to move, behind a plain C
// interface. The sound is the plugin's own chain from dsp/, on the plugin's own starting settings. Built for WebAssembly by
// web-panel/build.sh on GitHub, and natively for the test (web-panel/tests/AxisPanelTest.cpp).
#include "chain.h"

#include <algorithm>
#include <cmath>
#include <memory>

#if defined(__wasm__)
  #define PX_EXPORT extern "C" __attribute__ ((visibility ("default"), used))
// The C++ library throws when memory runs out. This build has no exceptions: the engine stops, and the page says so.
extern "C" void* __cxa_allocate_exception (unsigned long) { __builtin_trap(); }
extern "C" [[noreturn]] void __cxa_throw (void*, void*, void (*) (void*)) { __builtin_trap(); }
#else
  #define PX_EXPORT extern "C"
#endif

namespace
{
constexpr int kMaxBlock = 512;

// A new Parallux: what PluginProcessor's readParams() makes of its layout()'s defaults, where that differs from px::Params'
// own. If a default changes there, change it here.
px::Params opened (double bpm)
{
    px::Params p;
    p.perBand = true;
    p.effectsFree = true;
    p.ceiling = std::pow (10.0f, 0.05f * -0.3f);        // out.limit
    p.below.scoop = 0.97f;                              // below.scoop
    p.grain.soften = 0.4f;                              // grain.soften
    p.delay.seconds = float (0.5 * 60.0 / bpm);         // delay.time, 1/8
    return p;
}

struct Panel
{
    px::Chain chain;
    double rate = 48000.0, bpm = 120.0, quarters = 0.0;
    float target = 0.0f, axis = 0.0f;
    bool water = false;
    std::uint32_t dust = 1;
    float left[kMaxBlock] {}, right[kMaxBlock] {};

    px::Params params() const
    {
        px::Params p = opened (bpm);
        p.axis = axis;
        p.below.place = water ? px::Place::Underwater : px::Place::Underground;
        return p;
    }

    void start()
    {
        axis = target;
        chain.setTransport (0.0, bpm, false);
        chain.setParams (params());
        chain.snapSmoothers();
    }

    void process (int n)
    {
        // The Axis glides to where the page has it, over about a fifth of a second, as the picture does.
        axis += (target - axis) * float (1.0 - std::exp (-double (n) / (0.08 * rate)));
        if (std::fabs (target - axis) < 0.0005f) axis = target;
        chain.setTransport (quarters, bpm, true);
        chain.setParams (params());
        // WebAssembly can't flush denormals, and a tail fading into them costs many times more. A signal far below hearing
        // (-300 dB) keeps every tail above them.
        for (int i = 0; i < n; ++i)
        {
            dust = dust * 1664525u + 1013904223u;
            const float d = (dust & 0x80000000u) != 0 ? 1.0e-15f : -1.0e-15f;
            left[i] += d;
            right[i] += d;
        }
        chain.process (left, right, std::size_t (n));
    }
};

std::unique_ptr<Panel> panel;
} // namespace

// Starts again at this sample rate, at Land.
PX_EXPORT void pp_init (double sampleRate)
{
    panel = std::make_unique<Panel>();
    panel->rate = sampleRate;
    panel->chain.prepare (sampleRate, kMaxBlock);
    panel->start();
}
PX_EXPORT int pp_max_block() { return kMaxBlock; }
PX_EXPORT float* pp_left() { return panel->left; }
PX_EXPORT float* pp_right() { return panel->right; }

// Where the Axis goes, -1 to +1. Glides there.
PX_EXPORT void pp_axis (float a) { panel->target = std::clamp (a, -1.0f, 1.0f); }
PX_EXPORT float pp_axis_now() { return panel->axis; }
// What is under Land: 0 the earth, 1 the water.
PX_EXPORT void pp_water (int on) { panel->water = on != 0; }
// Every echo and tail gone, and the Axis at once where it was going.
PX_EXPORT void pp_clear() { panel->chain.reset(); panel->start(); }
// The song for the next block: its tempo and where it is, in quarter notes.
PX_EXPORT void pp_song (double bpm, double quarters) { panel->bpm = bpm; panel->quarters = quarters; }
// n samples of pp_left / pp_right, in place (up to pp_max_block).
PX_EXPORT void pp_process (int n) { panel->process (std::clamp (n, 0, kMaxBlock)); }
