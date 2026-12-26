// The envelope test page's engine: the plugin's whole chain from dsp/, any of whose knobs an envelope can move.
// Built for WebAssembly by build.sh on GitHub, and natively by test.cpp. A plain C interface, as web-panel's is.
#include "chain.h"
#include "engine/shape.h"

#include <algorithm>
#include <cmath>
#include <cstring>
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
constexpr int kMaxBlock = 512, kEnvelopes = 4;
constexpr int kStep = 32;           // the knobs are moved this often; each then glides over its own 20 ms
using P = px::Params;

// Every knob on offer, with the plugin's own range, middle and default (PluginProcessor's layout()). Set in this order, so
// those over several bands come after the bands. needs: what else has to be up for it to be heard, and how far.
struct Knob
{
    const char *id, *group, *name, *unit;
    float lo, hi, centre, def;      // centre: the value at the middle of the knob
    const char* needs;
    void (*set) (P&, float);
};
constexpr Knob kKnobs[] {
    { "axis", "Front panel", "Axis", "", -100, 100, 0, 0, "", [] (P& p, float v) { p.axis = v / 100; } },
    { "width.low", "Field", "Width, low band", "%", 0, 200, 100, 100, "", [] (P& p, float v) { p.widthLow = v / 100; } },
    { "width.mid", "Field", "Width, middle band", "%", 0, 200, 100, 100, "", [] (P& p, float v) { p.width = v / 100; } },
    { "width.high", "Field", "Width, high band", "%", 0, 200, 100, 100, "", [] (P& p, float v) { p.widthHigh = v / 100; } },
    { "width", "Front panel", "Width", "%", 0, 200, 100, 100, "", [] (P& p, float v) { for (float* b : { &p.widthLow, &p.width, &p.widthHigh }) *b = std::clamp (*b * v / 100, 0.0f, 2.0f); } },
    { "dist.low", "Field", "Distance, low band", "%", 0, 100, 50, 0, "", [] (P& p, float v) { p.distLow = v / 100; } },
    { "dist.mid", "Field", "Distance, middle band", "%", 0, 100, 50, 0, "", [] (P& p, float v) { p.dist = v / 100; } },
    { "dist.high", "Field", "Distance, high band", "%", 0, 100, 50, 0, "", [] (P& p, float v) { p.distHigh = v / 100; } },
    { "depth", "Front panel", "Depth", "%", 0, 100, 50, 0, "", [] (P& p, float v) { for (float* b : { &p.distLow, &p.dist, &p.distHigh }) *b += v / 100 * (1 - *b); } },
    { "bright", "Front panel", "Brightness", "%", -100, 100, 0, 0, "", [] (P& p, float v) { p.brightness = v / 100; } },
    { "mix", "Front panel", "Dry/Wet", "%", 0, 100, 50, 100, "", [] (P& p, float v) { p.mix = v / 100; } },
    { "pan", "Field", "Pan, whole sound", "pan", -100, 100, 0, 0, "", [] (P& p, float v) { p.panLow = p.pan = p.panHigh = v / 100; } },
    { "autopan", "Field", "Auto-pan depth", "%", 0, 100, 50, 0, "", [] (P& p, float v) { p.depthLow = p.depth = p.depthHigh = v / 100; } },
    { "send", "Room", "Reverb send", "%", 0, 100, 50, 0, "", [] (P& p, float v) { p.sendLow = p.send = p.sendHigh = v / 100; } },
    { "decay", "Room", "Reverb decay", "s", 0.2f, 12, 1.8f, 1.8f, "send:40", [] (P& p, float v) { p.space.a.decay = p.space.b.decay = v; } },
    { "damp", "Room", "Reverb damping", "Hz", 1000, 20000, 6000, 6000, "send:40", [] (P& p, float v) { p.space.a.damp = p.space.b.damp = v; } },
    { "room.width", "Room", "Reverb width", "%", 0, 200, 100, 100, "send:40", [] (P& p, float v) { p.space.width = v / 100; } },
    { "room.pan", "Room", "Reverb pan", "pan", -100, 100, 0, 0, "send:40", [] (P& p, float v) { p.space.pan = v / 100; } },
    { "delay", "L C R", "Delay", "%", 0, 100, 50, 0, "", [] (P& p, float v) { p.echo = { v / 100, v / 100, v / 100 }; } },
    { "delay.feedback", "L C R", "Delay feedback", "%", 0, 95, 47.5f, 25, "delay:50", [] (P& p, float v) { p.delay.feedback = v / 100; } },
    { "delay.tone", "L C R", "Delay tone", "Hz", 1000, 20000, 6000, 8000, "delay:50", [] (P& p, float v) { p.delay.tone = v; } },
    { "delay.width", "L C R", "Delay width", "%", 0, 200, 100, 100, "delay:50", [] (P& p, float v) { p.delay.width = v / 100; } },
    { "shimmer", "L C R", "Shimmer", "%", 0, 100, 50, 0, "", [] (P& p, float v) { p.halo = { v / 100, v / 100, v / 100 }; } },
    { "shimmer.feedback", "L C R", "Shimmer feedback", "%", 0, 90, 45, 40, "shimmer:50", [] (P& p, float v) { p.shimmer.feedback = v / 100; } },
    { "shimmer.tone", "L C R", "Shimmer tone", "Hz", 1000, 16000, 5000, 6000, "shimmer:50", [] (P& p, float v) { p.shimmer.tone = v; } },
    { "duck", "L C R", "Duck depth", "%", 0, 100, 50, 0, "send:50", [] (P& p, float v) { p.shaper.duck = v / 100; } },
    { "attack", "L C R", "Shaper attack", "", -100, 100, 0, 0, "", [] (P& p, float v) { p.shaper.attack = v / 100; } },
    { "sustain", "L C R", "Shaper sustain", "", -100, 100, 0, 0, "", [] (P& p, float v) { p.shaper.sustain = v / 100; } },
    { "texture", "Texture", "Texture level", "bed", -61, 0, -30.5f, -61, "", [] (P& p, float v) { p.texture.levelDb = v; } },
    { "texture.width", "Texture", "Texture width", "%", 0, 200, 100, 160, "texture:-24", [] (P& p, float v) { p.texture.width = v / 100; } },
    { "texture.pan", "Texture", "Texture pan", "pan", -100, 100, 0, 0, "texture:-24", [] (P& p, float v) { p.texture.pan = v / 100; } },
    { "grains", "Front panel", "Grains", "%", 0, 100, 50, 0, "", [] (P& p, float v) { p.grain.mix = v / 100; } },
    { "grain.size", "Grains", "Grain size", "ms", 20, 500, 120, 120, "grains:60", [] (P& p, float v) { p.grain.sizeMs = v; } },
    { "grain.density", "Grains", "Grain density", "/s", 1, 40, 20.5f, 8, "grains:60", [] (P& p, float v) { p.grain.density = v; } },
    { "grain.pitch", "Grains", "Grain pitch", "st", -24, 24, 0, 0, "grains:60", [] (P& p, float v) { p.grain.pitch = std::round (v); } },
    { "grain.spread", "Grains", "Grain pitch scatter", "%", 0, 100, 50, 20, "grains:60", [] (P& p, float v) { p.grain.spread = v / 100; } },
    { "grain.position", "Grains", "Grain reach back", "%", 0, 100, 50, 30, "grains:60", [] (P& p, float v) { p.grain.position = v / 100; } },
    { "grain.pan", "Grains", "Grain pan scatter", "%", 0, 100, 50, 60, "grains:60", [] (P& p, float v) { p.grain.panSpread = v / 100; } },
    { "grain.room", "Grains", "Grains to the reverb", "%", 0, 100, 50, 0, "grains:60", [] (P& p, float v) { p.grain.room = v / 100; } },
    { "grain.delay", "Grains", "Grains to the delay", "%", 0, 100, 50, 0, "grains:60", [] (P& p, float v) { p.grain.echo = v / 100; } },
    { "grain.shimmer", "Grains", "Grains to the shimmer", "%", 0, 100, 50, 0, "grains:60", [] (P& p, float v) { p.grain.halo = v / 100; } },
    { "below", "Below", "Below amount", "%", 0, 100, 50, 0, "", [] (P& p, float v) { p.below.amount = v / 100; } },
    { "below.cutoff", "Below", "Below cutoff", "oct", -1, 6, 0, 0, "below:70", [] (P& p, float v) { p.below.cutoff = v; } },
    { "below.reso", "Below", "Below resonance", "+%", -100, 100, 0, 0, "below:70", [] (P& p, float v) { p.below.reso = v / 100; } },
    { "below.weight", "Below", "Below weight", "dB", -12, 12, 0, 0, "below:70", [] (P& p, float v) { p.below.weight = v; } },
    { "below.narrow", "Below", "Below narrow", "+%", -100, 100, 0, 0, "below:70", [] (P& p, float v) { p.below.narrow = v / 100; } },
    { "below.warble", "Below", "Below warble", "+%", -100, 100, 0, 0, "below:70", [] (P& p, float v) { p.below.warble = v / 100; } },
    { "below.smear", "Below", "Below smear", "+%", -100, 100, 0, 0, "below:70", [] (P& p, float v) { p.below.smear = v / 100; } },
    { "below.room", "Below", "Below room", "+%", -100, 100, 0, 0, "below:70", [] (P& p, float v) { p.below.room = v / 100; } },
    { "below.drive", "Below", "Below drive", "+%", -100, 100, 0, 0, "below:70", [] (P& p, float v) { p.below.drive = v / 100; } },
};
constexpr int kKnobCount = int (sizeof (kKnobs) / sizeof (kKnobs[0]));

// The knob's own travel, 0 to 1, as the plugin's dials turn (JUCE's skew).
float skewOf (const Knob& k) { return std::log (0.5f) / std::log ((k.centre - k.lo) / (k.hi - k.lo)); }
float toTravel (const Knob& k, float v) { return std::pow (std::clamp ((v - k.lo) / (k.hi - k.lo), 0.0f, 1.0f), skewOf (k)); }
float fromTravel (const Knob& k, float t) { return k.lo + (k.hi - k.lo) * std::pow (std::clamp (t, 0.0f, 1.0f), 1.0f / skewOf (k)); }

struct Engine
{
    px::Chain chain;
    px::TransientDetector detector;
    struct Env { px::Shape shape; px::ShapeRunner run; int knob = -1; float amount = 0.0f; } env[kEnvelopes];
    float base[kKnobCount], now[kKnobCount], travel[kKnobCount];
    double rate = 48000.0, bpm = 120.0, quarters = 0.0;
    bool water = false, listen = true, gate = false, hand = false;
    float peak = 0.0f;
    int wait = 0, hits = 0;
    std::uint32_t dust = 1;
    float left[kMaxBlock] {}, right[kMaxBlock] {};

    void init (double sampleRate)
    {
        rate = sampleRate;
        chain.prepare (rate, kMaxBlock);
        detector.prepare (rate);
        detector.setSensitivity (0.5f);
        for (auto& e : env) e.run.prepare (rate);
        for (int k = 0; k < kKnobCount; ++k) put (k, kKnobs[k].def);
        clear();
    }
    void put (int k, float v) { base[k] = now[k] = v; travel[k] = toTravel (kKnobs[k], v); }

    void clear()
    {
        chain.reset(); detector.reset(); gate = hand = false; hits = 0;
        for (auto& e : env) e.run.reset();
        chain.setTransport (quarters, bpm, false);
        chain.setParams (params());
        chain.snapSmoothers();
    }

    px::Params params()
    {
        // A new Parallux, as web-panel/engine/AxisPanel.cpp opens it.
        px::Params p;
        p.perBand = true;
        p.effectsFree = true;
        p.ceiling = std::pow (10.0f, 0.05f * -0.3f);
        p.below.scoop = 0.97f;
        p.grain.soften = 0.4f;
        p.delay.seconds = float (0.5 * 60.0 / bpm);
        p.below.place = water ? px::Place::Underwater : px::Place::Underground;
        // Two envelopes on one knob add up. Amount 100% is the whole of the knob's travel.
        float moved[kKnobCount] {};
        for (const auto& e : env) if (e.knob >= 0) moved[e.knob] += e.amount * e.run.value();
        for (int k = 0; k < kKnobCount; ++k)
        {
            now[k] = moved[k] == 0.0f ? base[k] : fromTravel (kKnobs[k], travel[k] + moved[k]);
            if (now[k] != kKnobs[k].def) kKnobs[k].set (p, now[k]);
        }
        return p;
    }

    void begin() { gate = true; ++hits; for (auto& e : env) e.run.start(); }
    void letGo() { gate = false; for (auto& e : env) e.run.letGo(); }

    void process (int n)
    {
        chain.setTransport (quarters, bpm, true);
        for (int at = 0; at < n; at += kStep)
        {
            const int m = std::min (kStep, n - at);
            for (int i = at; i < at + m; ++i)
            {
                // What starts them and holds them open: as the plugin's field envelopes (D-95).
                if (detector.process (left[i], right[i]) && listen && ! hand) { peak = detector.level(); wait = std::max (1, int (0.005 * rate)); begin(); }
                if (gate && ! hand)
                {
                    peak = std::max (peak, detector.level());
                    if (wait > 0) --wait; else if (detector.level() < 0.25f * peak) letGo();
                }
                for (auto& e : env) (void) e.run.next();
                // See AxisPanel.cpp: keeps tails above denormals.
                dust = dust * 1664525u + 1013904223u;
                const float d = (dust & 0x80000000u) != 0 ? 1.0e-15f : -1.0e-15f;
                left[i] += d; right[i] += d;
            }
            chain.setParams (params());
            chain.process (left + at, right + at, std::size_t (m));
        }
    }
};
std::unique_ptr<Engine> e;
bool knob (int k) { return k >= 0 && k < kKnobCount; }
bool envelope (int k) { return k >= 0 && k < kEnvelopes; }
} // namespace

PX_EXPORT void ev_init (double sampleRate) { e = std::make_unique<Engine>(); e->init (sampleRate); }
PX_EXPORT int ev_max_block() { return kMaxBlock; }
PX_EXPORT float* ev_left() { return e->left; }
PX_EXPORT float* ev_right() { return e->right; }
PX_EXPORT void ev_clear() { e->clear(); }
PX_EXPORT void ev_process (int n) { e->process (std::clamp (n, 0, kMaxBlock)); }
PX_EXPORT void ev_song (double bpm, double quarters) { e->bpm = bpm; e->quarters = quarters; }

// The list of knobs, for the page to make its menu from. text: 0 id, 1 group, 2 name, 3 unit, 4 needs. number: 0 lowest,
// 1 highest, 2 default.
PX_EXPORT int ev_knobs() { return kKnobCount; }
PX_EXPORT const char* ev_knob_text (int k, int what) { const Knob& q = kKnobs[knob (k) ? k : 0]; const char* t[] { q.id, q.group, q.name, q.unit, q.needs }; return t[std::clamp (what, 0, 4)]; }
PX_EXPORT float ev_knob_number (int k, int what) { const Knob& q = kKnobs[knob (k) ? k : 0]; return what == 0 ? q.lo : what == 1 ? q.hi : q.def; }
PX_EXPORT float ev_to_travel (int k, float v) { return knob (k) ? toTravel (kKnobs[k], v) : 0.0f; }
PX_EXPORT float ev_from_travel (int k, float t) { return knob (k) ? fromTravel (kKnobs[k], t) : 0.0f; }
PX_EXPORT float ev_along (float x, float bend) { return px::ShapeRunner::along (x, bend); }

PX_EXPORT void ev_base (int k, float v) { if (knob (k)) e->put (k, std::clamp (v, kKnobs[k].lo, kKnobs[k].hi)); }
PX_EXPORT float ev_now (int k) { return knob (k) ? e->now[k] : 0.0f; }
PX_EXPORT void ev_water (int on) { e->water = on != 0; }
// An envelope: what it moves (-1 nothing), how far (-1 to 1), its points; then ev_done to take them all at once.
PX_EXPORT void ev_env (int n, int k, float amount, int points, int hold, int held)
{
    if (! envelope (n)) return;
    auto& v = e->env[n];
    v.knob = knob (k) ? k : -1; v.amount = std::clamp (amount, -1.0f, 1.0f);
    v.shape.points = std::clamp (points, 3, px::Shape::kMost); v.shape.hold = hold; v.shape.held = held != 0;
}
PX_EXPORT void ev_point (int n, int i, float ms, float level, float bend)
{
    if (! envelope (n) || i < 1 || i >= px::Shape::kMost) return;
    e->env[n].shape.ms[i] = ms; e->env[n].shape.level[i] = level; e->env[n].shape.bend[i] = bend;
}
PX_EXPORT void ev_done (int n) { if (envelope (n)) e->env[n].run.set (e->env[n].shape); }
PX_EXPORT float ev_value (int n) { return envelope (n) ? e->env[n].run.value() : 0.0f; }
PX_EXPORT int ev_line (int n) { return envelope (n) ? e->env[n].run.line() : 0; }
PX_EXPORT float ev_at (int n) { return envelope (n) ? e->env[n].run.at() : 0.0f; }
// What starts them: the sound's own hits, or only by hand; and a hit by hand, held until it is let go.
PX_EXPORT void ev_listen (int on, float sens) { e->listen = on != 0; e->detector.setSensitivity (sens); }
PX_EXPORT void ev_hand (int down) { if (down) { e->hand = true; e->begin(); } else if (e->hand) { e->hand = false; e->letGo(); } }
PX_EXPORT int ev_hits() { return e->hits; }
