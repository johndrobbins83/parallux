// The wrapper: saved projects, parameters reaching the chain, bus layouts, and
// the editor's controls. The DSP has its own tests; this is everything around it.
//
//   test_plugin [picture.png]     also saves a picture of the editor
//   test_plugin --day <hours> [seed]   the plugin left running as in a session (F-6d)
#include "PluginEditor.h"
#include "Drawer.h"
#include "DrawerParts.h"
#include "BelowPage.h"
#include "RoomPage.h"
#include "TexturePage.h"
#include "EnvelopePage.h"
#include "EnvPanel.h"
#include "Knobs.h"
#include "LcrPage.h"
#include "GrainsPage.h"
#include "MetersPage.h"
#include "EqPanel.h"
#include "BandEditor.h"
#include "HitLight.h"
#include "PluginProcessor.h"
#include "Presets.h"
#include "Rand.h"
#include "UserSettings.h"
#include "CrashLog.h"
#include "Feedback.h"
#include "UpdateCheck.h"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdlib>
#include <limits>
#include <cstdio>
#include <functional>
#include <initializer_list>
#include <map>
#include <random>
#include <set>
#include <cstring>
#include <array>
#include <memory>
#include <string>
#include <utility>
#include <vector>

#include <atomic>
#include <thread>

#if JUCE_WINDOWS
// For --day's memory reading: PROCESS_MEMORY_COUNTERS_EX and its call, declared here rather than
// pulling windows.h (and its macros) into every test.
struct PxMemoryCounters { unsigned long cb, PageFaultCount; std::size_t PeakWorkingSetSize, WorkingSetSize, QuotaPeakPagedPoolUsage,
                          QuotaPagedPoolUsage, QuotaPeakNonPagedPoolUsage, QuotaNonPagedPoolUsage, PagefileUsage, PeakPagefileUsage, PrivateUsage; };
extern "C" __declspec(dllimport) void* __stdcall GetCurrentProcess();
extern "C" __declspec(dllimport) int __stdcall K32GetProcessMemoryInfo (void*, PxMemoryCounters*, unsigned long);
#endif
#if JUCE_MAC
// JUCE makes the Mac's application object only for its own apps. A host has one; so must this, or
// the message loop returns at once and nothing queued is ever run (D-172).
namespace juce { void initialiseNSApplication(); }
#endif
#include "../../render/wav.h"       // for --presets (F-4): the render tool's own reader

namespace {

int fails = 0;
void check (bool ok, const std::string& what)
{
    std::printf ("%s  %s\n", ok ? "pass" : "FAIL", what.c_str());
    if (! ok) ++fails;
}

using Values = std::vector<std::pair<const char*, float>>;
using Audio = juce::AudioBuffer<float>;

// Every ID, in host order. The order is as permanent as the IDs: add at the end.
const std::vector<const char*> kIds {
    "macro.axis", "out.mix", "in.trim", "out.trim", "width.mode", "width.mid", "decorr.mid", "decorr.haas",
    "out.bassMono", "out.corrGuard", "out.limit",
    "width.low", "width.high", "decorr.low", "decorr.high", "split.lowMid", "split.midHigh",
    "pan.low", "pan.mid", "pan.high", "pan.lfoDepth.low", "pan.lfoDepth.mid", "pan.lfoDepth.high",
    "pan.lfoRate", "pan.lfoHz", "pan.lfoShape", "pan.lfoSync",
    "split.solo",
    "dist.low", "dist.mid", "dist.high", "dist.air", "space.send.low", "space.send.mid", "space.send.high",
    "space.size.a", "space.size.b", "space.decay.a", "space.decay.b", "space.damp.a", "space.damp.b",
    "space.predelay.a", "space.predelay.b", "space.link", "space.morph", "space.pan", "space.width", "space.mix", "dist.horizon",
    "reverb.left", "reverb.centre", "reverb.right", "delay.left", "delay.centre", "delay.right", "shimmer.left", "shimmer.centre", "shimmer.right",
    "delay.time", "delay.ms", "delay.sync", "delay.feedback", "delay.pingpong", "delay.tone", "delay.width", "delay.pan",
    "shimmer.amount", "shimmer.interval", "shimmer.feedback", "shimmer.tone",
    "below.amount", "below.mode", "below.cutoff", "below.slope", "below.reso", "below.weight", "below.weightFreq", "below.narrow", "below.comb", "below.combTune", "below.warble", "below.warbleRate", "below.diffuse", "below.room", "below.drive", "below.edge", "below.tone",
    "below.press", "below.wide", "below.chorus", "below.chorusRate", "below.vast", "below.vastTime", "below.drift", "below.driftRate",
    "below.soft", "below.leak", "below.breathe", "below.breatheRate",
    "duck.amount", "duck.release", "trans.attack", "trans.sustain",
    "tex.type", "tex.level", "tex.band", "tex.width", "tex.pan", "tex.duck", "tex.stop", "tex.fade", "axis.level",
    "grain.mix", "grain.size", "grain.density", "grain.pitch", "grain.spread", "grain.scale", "grain.position", "grain.panSpread",
    "grain.reverse", "grain.freeze", "grain.shape", "grain.timing", "grain.room",
    "env.trigger", "env.sens",
    "env.width.amount", "env.width.a", "env.width.d", "env.width.s", "env.width.r",
    "env.pan.amount", "env.pan.a", "env.pan.d", "env.pan.s", "env.pan.r",
    "env.dist.amount", "env.dist.a", "env.dist.d", "env.dist.s", "env.dist.r",
    "env.tex.amount", "env.tex.a", "env.tex.d", "env.tex.s", "env.tex.r",
    "out.parallel",
    "macro.width", "macro.depth", "macro.shimtex", "macro.shine", "tone.bright", "below.scoop", "grain.soften", "grain.octave", "grain.delay", "grain.shimmer",
    "env.1.amount", "env.2.amount", "env.3.amount", "env.4.amount",
    "eq.on", "eq.lowCut.on", "eq.lowCut.freq", "eq.lowCut.slope", "eq.lowShelf.on", "eq.lowShelf.freq", "eq.lowShelf.gain", "eq.bell1.on", "eq.bell1.freq", "eq.bell1.gain", "eq.bell1.width", "eq.bell2.on", "eq.bell2.freq", "eq.bell2.gain", "eq.bell2.width", "eq.highShelf.on", "eq.highShelf.freq", "eq.highShelf.gain", "eq.highCut.on", "eq.highCut.freq", "eq.highCut.slope" };

void set (ParalluxProcessor& p, const char* id, float v)
{
    auto* q = p.state().getParameter (id);
    if (q == nullptr) { check (false, std::string ("there is no parameter ") + id); return; }
    q->setValueNotifyingHost (q->convertTo0to1 (v));
}

float get (ParalluxProcessor& p, const char* id)
{
    // Reported rather than crashed on, so a wrong ID says so.
    if (auto* v = p.state().getRawParameterValue (id)) return v->load();
    check (false, std::string ("there is no parameter ") + id);
    return -12345.0f;
}

void set (ParalluxProcessor& p, const Values& v) { for (auto& [id, x] : v) set (p, id, x); }

juce::MemoryBlock save (ParalluxProcessor& p) { juce::MemoryBlock m; p.getStateInformation (m); return m; }
void load (ParalluxProcessor& p, const juce::MemoryBlock& m) { p.setStateInformation (m.getData(), int (m.getSize())); }

juce::MemoryBlock blob (const juce::String& xml)
{
    juce::MemoryBlock m;
    if (auto e = juce::parseXML (xml)) juce::AudioProcessor::copyXmlToBinary (*e, m);
    return m;
}

// As the Phase 1 plugin wrote them: captured from that build, not made up.
juce::MemoryBlock phase1 (const char* mode, const char* width, const char* decorr, const char* haas)
{
    auto param = [] (const char* id, const char* v) { return juce::String ("<PARAM id=\"") + id + "\" value=\"" + v + "\"/>"; };
    return blob ("<PARALLUX stateVersion=\"1\">" + param ("decorr.haas", haas) + param ("decorr.mid", decorr)
                 + param ("in.trim", "0.0") + param ("macro.axis", "0.0") + param ("out.bassMono", "0.0")
                 + param ("out.corrGuard", "0.0") + param ("out.limit", "-0.2999999523162842") + param ("out.mix", "100.0")
                 + param ("out.trim", "0.0") + param ("width.mid", width) + param ("width.mode", mode) + "</PARALLUX>");
}

void prepare (ParalluxProcessor& p, int in, int out, int block, double rate = 48000.0)
{
    auto channels = [] (int n) { return n == 1 ? juce::AudioChannelSet::mono() : juce::AudioChannelSet::stereo(); };
    juce::AudioProcessor::BusesLayout b;
    b.inputBuses.add (channels (in));
    b.outputBuses.add (channels (out));
    // OUT 2 and OUT 3, off, as a host leaves them unless asked (D-97).
    b.outputBuses.add (juce::AudioChannelSet::disabled());
    b.outputBuses.add (juce::AudioChannelSet::disabled());
    check (p.setBusesLayout (b), "layout " + std::to_string (in) + " in, " + std::to_string (out) + " out is accepted");
    p.setRateAndBufferSizeDetails (rate, block);
    p.prepareToPlay (rate, block);
}

Audio noise (int channels, int n)
{
    Audio a (channels, n);
    unsigned rng = 1;
    for (int i = 0; i < n; ++i)
        for (int c = 0; c < channels; ++c)
        {
            rng = rng * 1664525u + 1013904223u;
            a.setSample (c, i, float (double (rng >> 8) / 8388608.0 - 1.0) * 0.2f);
        }
    return a;
}

Audio tone (double hz, int n)
{
    Audio a (2, n);
    for (int i = 0; i < n; ++i)
    {
        const double w = 6.283185307179586 * hz * i / 48000.0;
        a.setSample (0, i, float (0.2 * std::sin (w) + 0.1 * std::cos (w)));
        a.setSample (1, i, float (0.2 * std::sin (w) - 0.1 * std::cos (w)));
    }
    return a;
}

// Plays `in` through an already prepared plugin, in blocks.
Audio play (ParalluxProcessor& p, const Audio& in, int outs, int block)
{
    Audio out (outs, in.getNumSamples());
    juce::MidiBuffer midi;
    for (int pos = 0; pos < in.getNumSamples(); pos += block)
    {
        const int n = std::min (block, in.getNumSamples() - pos);
        Audio b (std::max (outs, in.getNumChannels()), n);
        b.clear();
        for (int c = 0; c < b.getNumChannels(); ++c)
        {
            // What a host leaves in a channel the plugin has no input for.
            if (c < in.getNumChannels()) b.copyFrom (c, 0, in, c, pos, n);
            else for (int i = 0; i < n; ++i) b.setSample (c, i, 0.77f);
        }
        p.processBlock (b, midi);
        for (int c = 0; c < outs; ++c) out.copyFrom (c, pos, b, c, 0, n);
    }
    return out;
}

double largest (const Audio& a, int ca, const Audio& b, int cb, int from = 0)
{
    double d = 0;
    for (int i = from; i < a.getNumSamples(); ++i)
        d = std::max (d, std::fabs (double (a.getSample (ca, i)) - b.getSample (cb, i)));
    return d;
}

double sideLevel (const Audio& a, int from)
{
    double e = 0;
    for (int i = from; i < a.getNumSamples(); ++i)
    {
        const double s = 0.5 * (a.getSample (0, i) - a.getSample (1, i));
        e += s * s;
    }
    return 10.0 * std::log10 (e / (a.getNumSamples() - from) + 1e-30);
}

// The window is the front panel; every other control is on a page of its drawer (step 4i, D-121).
px::ui::Drawer* drawerOf (juce::AudioProcessorEditor* e)
{
    auto* ed = dynamic_cast<ParalluxEditor*> (e);
    if (ed == nullptr || ed->frontPanel() == nullptr) return nullptr;
    ed->frontPanel()->openDrawer (true);
    return &ed->frontPanel()->advancedDrawer();
}

// Anything in a component, however deep, by its parameter ID.
juce::Component* byId (juce::Component* in, const juce::String& id)
{
    if (in == nullptr) return nullptr;
    for (auto* c : in->getChildren())
    {
        if (c->getComponentID() == id) return c;
        if (auto* deeper = byId (c, id)) return deeper;
    }
    return nullptr;
}

// Anything in a component, however deep, by its title: a dial, a segment row, a split's handle.
juce::Component* titled (juce::Component* in, const juce::String& title)
{
    if (in == nullptr) return nullptr;
    for (auto* c : in->getChildren())
    {
        if (c->getTitle() == title) return c;
        if (auto* deeper = titled (c, title)) return deeper;
    }
    return nullptr;
}

void parameters()
{
    ParalluxProcessor p;
    std::vector<std::string> ids;
    for (auto* q : p.getParameters())
        if (auto* r = dynamic_cast<juce::AudioProcessorParameterWithID*> (q))
            ids.push_back (r->paramID.toStdString());
    check (ids == std::vector<std::string> (kIds.begin(), kIds.end()), "the parameter IDs and their order are the permanent ones");

    for (const char* id : kIds)
        if (auto* r = p.state().getParameter (id))
        {
            const auto where = std::find_if (kIds.begin(), kIds.end(), [&] (auto* k) { return std::string (k) == id; }) - kIds.begin();
            check (r->getVersionHint() == (where < 11 ? 1 : where < 17 ? 2 : where < 27 ? 3 : where < 28 ? 4 : where < 48 ? 5 : where < 49 ? 6 : where < 70 ? 7 : where < 95 ? 8 : where < 99 ? 9 : where < 103 ? 10 : where < 111 ? 11 : where < 112 ? 12 : where < 124 ? 13 : where < 125 ? 14 : where < 147 ? 15 : where < 148 ? 16 : where < 151 ? 17 : where < 152 ? 18 : where < 153 ? 19 : where < 155 ? 20 : where < 156 ? 21 : where < 158 ? 22 : where < 162 ? 23 : 24), std::string ("version hint of ") + id);
        }
    check (get (p, "split.lowMid") == 160.0f && get (p, "split.midHigh") == 3200.0f && get (p, "width.low") == 100.0f
           && get (p, "width.high") == 100.0f && get (p, "decorr.low") == 0.0f && get (p, "decorr.high") == 0.0f,
           "the new parameters have the playbook's defaults");
    const Values defaults { { "width.mid", 100.0f }, { "width.low", 100.0f }, { "width.high", 100.0f }, { "out.mix", 100.0f },
                            { "in.trim", 0.0f }, { "out.trim", 0.0f }, { "macro.axis", 0.0f }, { "split.lowMid", 160.0f },
                            { "split.midHigh", 3200.0f }, { "pan.low", 0.0f }, { "pan.mid", 0.0f }, { "pan.high", 0.0f },
                            { "pan.lfoDepth.low", 0.0f }, { "pan.lfoDepth.mid", 0.0f }, { "pan.lfoDepth.high", 0.0f },
                            { "pan.lfoRate", 4.0f }, { "pan.lfoHz", 1.0f }, { "pan.lfoShape", 0.0f }, { "pan.lfoSync", 1.0f }, { "split.solo", 0.0f },
                            { "dist.low", 0.0f }, { "dist.mid", 0.0f }, { "dist.high", 0.0f }, { "dist.air", 100.0f }, { "dist.horizon", 71.0f },
                            { "reverb.left", 100.0f }, { "reverb.centre", 100.0f }, { "reverb.right", 100.0f }, { "delay.left", 0.0f }, { "delay.centre", 0.0f },
                            { "delay.right", 0.0f }, { "shimmer.left", 0.0f }, { "shimmer.centre", 0.0f }, { "shimmer.right", 0.0f }, { "delay.time", 5.0f },
                            { "delay.ms", 250.0f }, { "delay.sync", 1.0f }, { "delay.feedback", 25.0f }, { "delay.pingpong", 100.0f }, { "delay.tone", 8000.0f },
                            { "delay.width", 100.0f }, { "delay.pan", 0.0f }, { "shimmer.amount", 50.0f }, { "shimmer.interval", 4.0f },
                            { "shimmer.feedback", 40.0f }, { "shimmer.tone", 6000.0f },
                            { "below.amount", 0.0f }, { "below.mode", 0.0f }, { "below.cutoff", 0.0f }, { "below.slope", 0.0f }, { "below.reso", 0.0f }, { "below.weight", 0.0f }, { "below.weightFreq", 0.0f }, { "below.narrow", 0.0f }, { "below.comb", 0.0f }, { "below.combTune", 0.0f }, { "below.warble", 0.0f }, { "below.warbleRate", 0.0f }, { "below.diffuse", 0.0f }, { "below.room", 0.0f }, { "below.drive", 0.0f }, { "below.edge", 100.0f }, { "below.tone", 0.0f }, { "below.press", 0.0f }, { "below.wide", 0.0f }, { "below.chorus", 0.0f }, { "below.chorusRate", 0.0f }, { "below.vast", 0.0f }, { "below.vastTime", 0.0f }, { "below.drift", 0.0f }, { "below.driftRate", 0.0f }, { "below.soft", 0.0f }, { "below.leak", 0.0f }, { "below.breathe", 0.0f }, { "below.breatheRate", 0.0f }, { "duck.amount", 0.0f }, { "duck.release", 180.0f }, { "trans.attack", 0.0f }, { "trans.sustain", 0.0f },
                            { "tex.type", 1.0f }, { "tex.level", -61.0f }, { "tex.band", 0.0f }, { "tex.width", 160.0f }, { "tex.pan", 0.0f }, { "tex.duck", 0.0f }, { "tex.stop", 1500.0f }, { "tex.fade", 300.0f }, { "axis.level", 1.0f },
                            { "grain.mix", 0.0f }, { "grain.size", 120.0f }, { "grain.density", 8.0f }, { "grain.pitch", 0.0f }, { "grain.spread", 20.0f }, { "grain.scale", 2.0f },
                            { "grain.position", 30.0f }, { "grain.panSpread", 60.0f }, { "grain.reverse", 0.0f }, { "grain.freeze", 0.0f }, { "grain.shape", 0.0f }, { "grain.timing", 50.0f }, { "grain.room", 0.0f },
                            { "env.trigger", 1.0f }, { "env.sens", 50.0f },
                            { "env.width.amount", 0.0f }, { "env.width.a", 20.0f }, { "env.width.d", 200.0f }, { "env.width.s", 100.0f }, { "env.width.r", 400.0f },
                            { "env.pan.amount", 0.0f }, { "env.pan.a", 20.0f }, { "env.pan.d", 200.0f }, { "env.pan.s", 100.0f }, { "env.pan.r", 400.0f },
                            { "env.dist.amount", 0.0f }, { "env.dist.a", 20.0f }, { "env.dist.d", 200.0f }, { "env.dist.s", 100.0f }, { "env.dist.r", 400.0f },
                            { "env.tex.amount", 0.0f }, { "env.tex.a", 20.0f }, { "env.tex.d", 200.0f }, { "env.tex.s", 100.0f }, { "env.tex.r", 400.0f },
                            { "out.parallel", 0.0f }, { "macro.width", 100.0f }, { "macro.depth", 0.0f }, { "macro.shimtex", 100.0f }, { "macro.shine", 0.0f }, { "tone.bright", 0.0f }, { "below.scoop", 97.0f }, { "grain.soften", 40.0f }, { "grain.octave", 0.0f }, { "grain.delay", 0.0f }, { "grain.shimmer", 0.0f },
                            { "env.1.amount", 0.0f }, { "env.2.amount", 0.0f }, { "env.3.amount", 0.0f }, { "env.4.amount", 0.0f },
                            { "eq.on", 1.0f }, { "eq.lowCut.on", 0.0f }, { "eq.lowCut.freq", 30.0f }, { "eq.lowCut.slope", 1.0f }, { "eq.lowShelf.on", 1.0f }, { "eq.lowShelf.freq", 100.0f }, { "eq.lowShelf.gain", 0.0f }, { "eq.bell1.on", 1.0f }, { "eq.bell1.freq", 400.0f }, { "eq.bell1.gain", 0.0f }, { "eq.bell1.width", 1.0f }, { "eq.bell2.on", 1.0f }, { "eq.bell2.freq", 2500.0f }, { "eq.bell2.gain", 0.0f }, { "eq.bell2.width", 1.0f }, { "eq.highShelf.on", 1.0f }, { "eq.highShelf.freq", 8000.0f }, { "eq.highShelf.gain", 0.0f }, { "eq.highCut.on", 0.0f }, { "eq.highCut.freq", 18000.0f }, { "eq.highCut.slope", 1.0f },
                            { "space.send.low", 0.0f }, { "space.send.mid", 0.0f }, { "space.send.high", 0.0f },
                            { "space.size.a", 40.0f }, { "space.size.b", 40.0f }, { "space.decay.a", 1.8f }, { "space.decay.b", 1.8f },
                            { "space.damp.a", 6000.0f }, { "space.damp.b", 6000.0f }, { "space.predelay.a", 18.0f }, { "space.predelay.b", 18.0f },
                            { "space.link", 100.0f }, { "space.morph", 0.0f }, { "space.pan", 0.0f }, { "space.width", 100.0f }, { "space.mix", 100.0f } };
    for (auto& [id, want] : defaults)
    {
        char text[96];
        std::snprintf (text, sizeof text, "%s starts at exactly %.9g (it is %.9g)", id, double (want), double (get (p, id)));
        check (get (p, id) == want, text);
    }
}

// Knob positions mean what they meant in Phase 1, or automation would move.
void mapping()
{
    struct R { const char* id; float lo, hi, step, skew; };
    for (const R r : { R { "macro.axis", -100, 100, 0.1f, 1 }, { "out.mix", 0, 100, 0.1f, 1 }, { "in.trim", -24, 24, 0.1f, 1 },
                       { "out.trim", -24, 24, 0.1f, 1 }, { "width.mid", 0, 200, 0.1f, 1 }, { "decorr.mid", 0, 100, 0.1f, 1 },
                       { "decorr.haas", 0, 25, 0.01f, 1 }, { "out.bassMono", 0, 300, 1, 0.6f }, { "out.limit", -3, 0, 0.1f, 1 } })
    {
        ParalluxProcessor p;
        const juce::NormalisableRange<float> old (r.lo, r.hi, r.step, r.skew);
        auto* q = p.state().getParameter (r.id);
        double worst = 0;
        bool sits = true;
        for (int i = 0; i <= 5000; ++i)
        {
            const float n = float (i) / 5000.0f;
            q->setValueNotifyingHost (n);
            const float got = get (p, r.id), was = old.snapToLegalValue (old.convertFrom0to1 (n));
            worst = std::max (worst, std::fabs (double (got) - was));
            // Set again from its own saved position, it has to stay put.
            q->setValueNotifyingHost (q->getValue());
            sits = sits && get (p, r.id) == got;
        }
        // Half way between two steps the two may round apart, by one step.
        check (worst <= r.step * 1.01, std::string ("positions mean what they did: ") + r.id + ", furthest " + std::to_string (worst));
        check (sits, std::string ("a value does not drift when set again: ") + r.id);
    }
}

void savedProjects()
{
    // A Phase 1 project, into a plugin that had been set to something else.
    struct Old { const char *mode, *width, *decorr, *haas; };
    for (const Old o : { Old { "0.0", "100.0", "0.0", "0.0" }, { "0.0", "37.3", "0.0", "0.0" },
                         { "2.0", "142.9", "63.7", "7.5" }, { "1.0", "81.1", "0.0", "0.0" } })
    {
        ParalluxProcessor p;
        set (p, { { "width.low", 11.0f }, { "width.high", 22.0f }, { "decorr.low", 33.0f }, { "decorr.high", 44.0f },
                  { "split.lowMid", 555.0f }, { "split.midHigh", 6666.0f }, { "pan.low", -50.0f }, { "pan.mid", 60.0f },
                  { "pan.high", 70.0f }, { "pan.lfoDepth.low", 80.0f }, { "pan.lfoDepth.mid", 90.0f }, { "pan.lfoDepth.high", 99.0f }, { "split.solo", 2.0f },
                  { "dist.low", 50.0f }, { "dist.mid", 60.0f }, { "dist.high", 70.0f }, { "space.send.low", 50.0f }, { "space.send.mid", 60.0f },
                  { "space.send.high", 70.0f }, { "reverb.left", 10.0f }, { "reverb.centre", 20.0f }, { "reverb.right", 30.0f }, { "delay.left", 40.0f },
                  { "delay.centre", 50.0f }, { "delay.right", 60.0f }, { "shimmer.left", 70.0f }, { "shimmer.centre", 80.0f }, { "shimmer.right", 90.0f }, { "below.amount", 80.0f } });
        load (p, phase1 (o.mode, o.width, o.decorr, o.haas));
        const std::string at = std::string ("Phase 1 project, width ") + o.width + ": ";
        check (get (p, "width.low") == get (p, "width.mid") && get (p, "width.high") == get (p, "width.mid"), at + "widths follow mid");
        check (get (p, "decorr.low") == get (p, "decorr.mid") && get (p, "decorr.high") == get (p, "decorr.mid"), at + "decorrelation follows mid");
        check (get (p, "split.lowMid") == 160.0f && get (p, "split.midHigh") == 3200.0f, at + "crossovers are at their defaults");
        bool still = true;
        for (const char* id : { "pan.low", "pan.mid", "pan.high", "pan.lfoDepth.low", "pan.lfoDepth.mid", "pan.lfoDepth.high" })
            still = still && get (p, id) == 0.0f;
        check (get (p, "split.solo") == 0.0f, at + "nothing is soloed");
        check (still, at + "the panner is centred and still");
        bool near = true;
        for (const char* id : { "dist.low", "dist.mid", "dist.high", "space.send.low", "space.send.mid", "space.send.high" })
            near = near && get (p, id) == 0.0f;
        check (near && ! p.settings().usesRoom(), at + "nothing is pushed away or sent to the room");
        bool as = true;
        for (const char* id : { "reverb.left", "reverb.centre", "reverb.right" }) as = as && get (p, id) == 100.0f;
        for (const char* id : { "delay.left", "delay.centre", "delay.right", "shimmer.left", "shimmer.centre", "shimmer.right" }) as = as && get (p, id) == 0.0f;
        check (as, at + "all to the reverb, and nothing to the delay or the shimmer");
        check (get (p, "below.amount") == 0.0f, at + "at Land");
        check (std::fabs (get (p, "width.mid") - std::atof (o.width)) < 1e-3, at + "width itself is kept");

        // The sound: the same as the chain the Phase 1 plugin drove.
        prepare (p, 2, 2, 256);
        const Audio in = noise (2, 48000), got = play (p, in, 2, 256);
        px::Params one;
        one.widthMode = px::WidthMode (std::atoi (o.mode));
        one.width = get (p, "width.mid") / 100.0f; one.decorr = get (p, "decorr.mid") / 100.0f; one.haasMs = get (p, "decorr.haas");
        one.ceiling = juce::Decibels::decibelsToGain (get (p, "out.limit"));
        px::Chain c; c.prepare (48000.0, 256); c.setParams (one); c.snapSmoothers();
        Audio want = in;
        for (int i = 0; i < 48000; i += 256)
            c.process (want.getWritePointer (0) + i, want.getWritePointer (1) + i, std::size_t (std::min (256, 48000 - i)));
        check (largest (got, 0, want, 0) < 1e-6 && largest (got, 1, want, 1) < 1e-6, at + "it sounds as it did");

        // Saved again and reopened, it is a current project and changes no more.
        const auto again = save (p);
        ParalluxProcessor q;
        load (q, again);
        bool same = true;
        for (const char* id : kIds)
            if (get (p, id) != get (q, id))
            {
                same = false;
                std::printf ("FAIL  %s was %.9g, reopened as %.9g\n", id, double (get (p, id)), double (get (q, id)));
            }
        check (same, at + "it survives being saved again");
    }

    // A current project keeps what it was given, however unlike mid that is.
    {
        ParalluxProcessor p, q;
        Values v;
        float x = 3.0f;
        for (const char* id : kIds) { v.push_back ({ id, 0.0f }); (void) x; }
        for (auto* r : p.getParameters()) { x = std::fmod (x * 7.3f + 0.137f, 1.0f); r->setValueNotifyingHost (x); }
        load (q, save (p));
        for (const char* id : kIds) check (get (p, id) == get (q, id), std::string ("saved and reopened: ") + id);
        const auto xml = juce::AudioProcessor::getXmlFromBinary (save (p).getData(), int (save (p).getSize()));
        check (xml != nullptr && xml->getIntAttribute ("stateVersion") == 24, "projects are saved as version 24");
    }

    // Things that are not a project, or only part of one.
    {
        ParalluxProcessor p;
        set (p, "width.mid", 150.0f);
        load (p, blob ("<SOMETHINGELSE><PARAM id=\"width.mid\" value=\"20.0\"/></SOMETHINGELSE>"));
        check (get (p, "width.mid") == 150.0f, "another plugin's state changes nothing");
        const char junk[] = "not a project at all, just some bytes";
        p.setStateInformation (junk, int (sizeof junk));
        p.setStateInformation (junk, 0);
        p.setStateInformation (nullptr, 0);
        check (get (p, "width.mid") == 150.0f, "junk changes nothing");
        load (p, blob ("<PARALLUX><PARAM id=\"width.mid\" value=\"60.0\"/></PARALLUX>"));
        check (get (p, "width.low") == 60.0f && get (p, "width.high") == 60.0f, "a state with no version is completed the same way");
        load (p, blob ("<PARALLUX stateVersion=\"1\"><PARAM id=\"width.mid\"/><PARAM id=\"decorr.mid\" value=\"30.0\"/></PARALLUX>"));
        check (get (p, "width.low") == 100.0f && get (p, "decorr.low") == 30.0f, "a missing value falls back to the default");
        load (p, blob ("<PARALLUX stateVersion=\"2\"><PARAM id=\"width.mid\" value=\"60.0\"/><PARAM id=\"width.low\" value=\"0.0\"/></PARALLUX>"));
        check (get (p, "width.low") == 0.0f && get (p, "width.high") == 60.0f, "only what is missing is filled in");
        load (p, blob ("<PARALLUX/>"));
        check (get (p, "split.lowMid") == 160.0f, "an empty state is survived");
    }
}

void reachTheChain()
{
    // Each band's control moves its own tone and nobody else's.
    const double hz[3] { 40.0, 720.0, 14000.0 };
    const char* width[3] { "width.low", "width.mid", "width.high" };
    const char* decorr[3] { "decorr.low", "decorr.mid", "decorr.high" };
    for (int band = 0; band < 3; ++band)
        for (int t = 0; t < 3; ++t)
        {
            const Audio in = tone (hz[t], 48000);
            ParalluxProcessor p;
            set (p, width[band], 50.0f);
            prepare (p, 2, 2, 256);
            const double change = sideLevel (play (p, in, 2, 256), 24000) - sideLevel (in, 24000);
            check (std::fabs (change - (band == t ? -6.02 : 0.0)) < 0.1,
                   std::string (width[band]) + " on a " + std::to_string (int (hz[t])) + " Hz tone");

            ParalluxProcessor u;
            set (u, "width.mode", 2.0f);
            set (u, decorr[band], 100.0f);
            prepare (u, 1, 2, 256);
            Audio mono (1, 48000);
            for (int i = 0; i < 48000; ++i) mono.setSample (0, i, float (0.2 * std::sin (6.283185307179586 * hz[t] * i / 48000.0)));
            const double side = sideLevel (play (u, mono, 2, 256), 24000);
            check (band == t ? side > -20.0 : side < -55.0,
                   std::string (decorr[band]) + " on a " + std::to_string (int (hz[t])) + " Hz tone");
        }

    // The crossovers: a tone changes band when its crossover passes it.
    struct Split { const char *id, *width; double hz; float below, above; };
    for (const Split s : { Split { "split.lowMid", "width.low", 180.0, 40.0f, 800.0f },
                           { "split.midHigh", "width.high", 3000.0, 800.0f, 12000.0f } })
    {
        const Audio in = tone (s.hz, 48000);
        double level[2];
        for (int k = 0; k < 2; ++k)
        {
            ParalluxProcessor p;
            set (p, { { s.width, 0.0f }, { s.id, k == 0 ? s.below : s.above } });
            prepare (p, 2, 2, 256);
            level[k] = sideLevel (play (p, in, 2, 256), 24000) - sideLevel (in, 24000);
        }
        const bool low = std::string (s.id) == "split.lowMid";
        check (low ? level[0] > -1.0 && level[1] < -20.0 : level[0] < -20.0 && level[1] > -1.0, std::string (s.id) + " moves the crossover");
    }
}

// A host, as far as the auto-pan can tell.
struct Head final : juce::AudioPlayHead
{
    juce::Optional<double> ppq { 0.0 }, bpm { 120.0 };
    juce::Optional<TimeSignature> meter;
    bool playing = true, silent = false;

    juce::Optional<PositionInfo> getPosition() const override
    {
        if (silent) return {};
        PositionInfo i;
        i.setPpqPosition (ppq);
        i.setBpm (bpm);
        i.setTimeSignature (meter);
        i.setIsPlaying (playing);
        return i;
    }
};

// Plays a steady level through the plugin and gives back where it was panned,
// -1 to +1, at every sample. The song moves on if the host says where it is.
std::vector<double> track (ParalluxProcessor& p, Head* head, int n, int block = 64, double rate = 48000.0)
{
    p.setPlayHead (head);
    prepare (p, 2, 2, block, rate);
    std::vector<double> at;
    juce::MidiBuffer midi;
    const double start = head != nullptr && head->ppq ? *head->ppq : 0.0;
    for (int pos = 0; pos < n; pos += block)
    {
        if (head != nullptr && head->ppq && head->playing)
            head->ppq = start + pos * (head->bpm && *head->bpm > 0.0 ? *head->bpm : 120.0) / (60.0 * rate);
        Audio b (2, block);
        for (int c = 0; c < 2; ++c) for (int i = 0; i < block; ++i) b.setSample (c, i, 0.25f);
        p.processBlock (b, midi);
        for (int i = 0; i < block; ++i)
            at.push_back (std::atan2 (double (b.getSample (1, i)), double (b.getSample (0, i))) / 0.785398163397 - 1.0);
    }
    p.setPlayHead (nullptr);
    return at;
}

double away (const std::vector<double>& a, const std::function<double (double)>& want)
{
    double d = 0;
    for (std::size_t i = 0; i < a.size(); ++i) d = std::max (d, std::fabs (a[i] - want (double (i))));
    return d;
}

// What a control shows, typed back in, is the value it showed.
void typing()
{
    ParalluxProcessor p;
    for (const char* id : kIds)
    {
        auto* q = p.state().getParameter (id);
        bool same = true;
        for (int i = 0; i <= 40; ++i)
        {
            q->setValueNotifyingHost (float (i) / 40.0f);
            const juce::String shown = q->getCurrentValueAsText();
            const float before = get (p, id);
            q->setValueNotifyingHost (q->getValueForText (shown));
            // Bass mono is off anywhere below 20 Hz, and says so.
            const bool bothOff = std::string (id) == "out.bassMono" && before < 20.0f && get (p, id) < 20.0f;
            same = same && (bothOff || std::fabs (get (p, id) - before) < 0.051f);
        }
        check (same, std::string ("typing back what it shows: ") + id);
    }
    auto typed = [&] (const char* text)
    {
        auto* q = p.state().getParameter ("pan.mid");
        q->setValueNotifyingHost (q->getValueForText (text));
        return get (p, "pan.mid");
    };
    check (typed ("30 L") == -30.0f && typed ("30L") == -30.0f && typed ("30 l") == -30.0f, "30 L is left");
    check (typed ("30 R") == 30.0f && typed ("-30") == -30.0f && typed ("30") == 30.0f, "30 R, -30 and 30");
    check (typed ("Centre") == 0.0f && typed ("0") == 0.0f, "Centre");
}

void panner()
{
    const double pi2 = 6.283185307179586;
    const double hz[3] { 40.0, 720.0, 14000.0 };
    const char* pan[3] { "pan.low", "pan.mid", "pan.high" };
    const char* depth[3] { "pan.lfoDepth.low", "pan.lfoDepth.mid", "pan.lfoDepth.high" };

    for (int band = 0; band < 3; ++band)
        for (int t = 0; t < 3; ++t)
        {
            Audio mono (1, 48000);
            for (int i = 0; i < 48000; ++i) mono.setSample (0, i, float (0.2 * std::sin (pi2 * hz[t] * i / 48000.0)));
            ParalluxProcessor p;
            set (p, pan[band], -100.0f);
            prepare (p, 1, 2, 256);
            const Audio got = play (p, mono, 2, 256);
            double right = 0;
            for (int i = 24000; i < 48000; ++i) right = std::max (right, std::fabs (double (got.getSample (1, i))));
            check (band == t ? right < 0.01 : right > 0.18, std::string (pan[band]) + " on a " + std::to_string (int (hz[t])) + " Hz tone");

            ParalluxProcessor q;
            Head head;
            q.setPlayHead (&head);
            set (q, depth[band], 100.0f);
            prepare (q, 1, 2, 256);
            const Audio swung = play (q, mono, 2, 256);
            q.setPlayHead (nullptr);
            check (band == t ? sideLevel (swung, 0) > -45.0 : sideLevel (swung, 0) < -50.0,
                   std::string (depth[band]) + " on a " + std::to_string (int (hz[t])) + " Hz tone");
        }

    const Values all { { depth[0], 50.0f }, { depth[1], 50.0f }, { depth[2], 50.0f } };

    // Every rate, against the song: half a swing either side, from any position.
    const double bars[8] { 1.0 / 16, 1.0 / 8, 1.0 / 4, 1.0 / 2, 1, 2, 4, 8 };
    for (int r = 0; r < 8; ++r)
        for (double start : { 0.0, 7.3, -3.0 })
        {
            ParalluxProcessor p;
            Head head;
            head.ppq = start; head.bpm = 133.0;
            set (p, all);
            set (p, "pan.lfoRate", float (r));
            const auto a = track (p, &head, 48000);
            const double off = away (a, [&] (double i) { return 0.5 * std::sin (pi2 * (start + i * 133.0 / (60.0 * 48000.0)) / (4.0 * bars[r])); });
            check (off < 0.01, "rate " + std::to_string (r) + " from " + std::to_string (start) + " follows the song, off by " + std::to_string (off));
        }

    // Bars are the host's bars.
    for (auto [num, den] : { std::pair { 3, 4 }, { 6, 8 }, { 7, 8 }, { 4, 4 } })
    {
        ParalluxProcessor p;
        Head head;
        head.ppq = 1.0;
        head.meter = juce::AudioPlayHead::TimeSignature { num, den };
        set (p, all);
        const auto a = track (p, &head, 48000);
        const double quarters = 4.0 * num / den;
        check (away (a, [&] (double i) { return 0.5 * std::sin (pi2 * (1.0 + i / 24000.0) / quarters); }) < 0.01,
               "one bar of " + std::to_string (num) + "/" + std::to_string (den));
    }

    // Shape, against the triangle's known value; and free speed, off the song.
    {
        ParalluxProcessor p;
        Head head;
        set (p, all);
        set (p, "pan.lfoShape", 1.0f);
        const auto a = track (p, &head, 24000);
        check (away (a, [] (double i) { return 0.5 * i / 24000.0; }) < 0.01, "the triangle reaches the output");
        ParalluxProcessor r;
        set (r, all);
        set (r, "pan.lfoShape", 2.0f);
        const auto b = track (r, &head, 24000);
        ParalluxProcessor s;
        set (s, all);
        Head again;
        again.ppq = 0.0;
        check (away (b, [&] (double i) { return 0.5 * std::sin (pi2 * i / 96000.0); }) > 0.05, "random is not the sine");
        for (double f : { 0.5, 3.0, 11.0 })
        {
            ParalluxProcessor q;
            set (q, all);
            set (q, { { "pan.lfoSync", 0.0f }, { "pan.lfoHz", float (f) } });
            Head h;
            h.ppq = 5.5;
            const auto c = track (q, &h, 48000);
            check (away (c, [&] (double i) { return 0.5 * std::sin (pi2 * f * i / 48000.0); }) < 0.01, "free at " + std::to_string (f) + " Hz");
        }
    }

    // Hosts that say less than they might.
    {
        auto moves = [&] (Head* h)
        {
            ParalluxProcessor p;
            set (p, all);
            const auto a = track (p, h, 96000);
            return *std::max_element (a.begin(), a.end()) > 0.45 && *std::min_element (a.begin(), a.end()) < -0.45;
        };
        Head stopped, silent, nowhere, noTempo, odd, idle;
        stopped.playing = false;
        silent.silent = true;
        nowhere.ppq = {};
        noTempo.bpm = {};
        odd.bpm = 0.0;
        idle.bpm = 0.0;        // stopped, so nothing but the tempo moves it
        idle.playing = false;
        odd.meter = juce::AudioPlayHead::TimeSignature { 0, 0 };
        check (moves (nullptr), "with no play head the auto-pan runs at 120");
        check (moves (&silent), "with a play head that says nothing, too");
        check (moves (&stopped), "stopped, it keeps moving");
        check (moves (&nowhere), "playing with no position, it keeps moving");
        check (moves (&noTempo), "with no tempo it takes 120");
        check (moves (&odd), "a tempo of 0 and a 0/0 bar are ignored");
        check (moves (&idle), "stopped at a tempo of 0, it runs at 120");
    }

    // Two exports of the same song, random shape and all.
    {
        ParalluxProcessor p;
        set (p, all);
        set (p, "pan.lfoShape", 2.0f);
        Head a, b;
        a.ppq = b.ppq = 9.25;
        const auto first = track (p, &a, 48000), second = track (p, &b, 48000);
        check (first == second, "two exports of a random auto-pan are identical");
    }
}

void layouts()
{
    for (auto [in, out] : { std::pair { 1, 1 }, { 1, 2 }, { 2, 2 } })
    {
        ParalluxProcessor p;
        prepare (p, in, out, 256);
        const Audio src = noise (in, 24000), got = play (p, src, out, 256);
        const std::string at = std::to_string (in) + " in, " + std::to_string (out) + " out: ";
        bool exact = true;
        for (int c = 0; c < out; ++c) exact = exact && largest (got, c, src, std::min (c, in - 1)) == 0.0;
        check (exact, at + "the defaults are bit-exact in every channel");
    }
    {
        ParalluxProcessor p;
        juce::AudioProcessor::BusesLayout b;
        b.inputBuses.add (juce::AudioChannelSet::stereo());
        b.outputBuses.add (juce::AudioChannelSet::mono());
        b.outputBuses.add (juce::AudioChannelSet::disabled());
        b.outputBuses.add (juce::AudioChannelSet::disabled());
        check (! p.checkBusesLayoutSupported (b), "stereo in, mono out is refused");
    }

    const Values ultra { { "width.mode", 2.0f }, { "decorr.low", 100.0f }, { "decorr.mid", 100.0f }, { "decorr.high", 100.0f } };
    const Audio src = noise (1, 48000);
    {
        ParalluxProcessor p;
        set (p, ultra);
        prepare (p, 1, 2, 256);
        const Audio got = play (p, src, 2, 256);
        double fold = 0;
        for (int i = 0; i < 48000; ++i)
            fold = std::max (fold, std::fabs (0.5 * (double (got.getSample (0, i)) + got.getSample (1, i)) - src.getSample (0, i)));
        check (largest (got, 0, got, 1) > 0.1, "mono in, stereo out: Ultra makes it wide");
        check (fold < 1e-5, "mono in, stereo out: and its fold is the input");
    }
    {
        // A mono output can only be the fold. Half of the pair would be the
        // input with its decorrelated copy subtracted, which is a comb.
        ParalluxProcessor p;
        set (p, ultra);
        prepare (p, 1, 1, 256);
        check (largest (play (p, src, 1, 256), 0, src, 0) < 1e-5, "mono in, mono out: Ultra gives the fold");
    }

    // Blocks bigger than promised, and tiny ones.
    for (auto [in, out] : { std::pair { 1, 1 }, { 1, 2 }, { 2, 2 } })
    {
        ParalluxProcessor a, b;
        set (a, ultra); set (b, ultra);
        prepare (a, in, out, 64); prepare (b, in, out, 64);
        const Audio s = noise (in, 24000), x = play (a, s, out, 64), y = play (b, s, out, 5000);
        check (largest (x, 0, y, 0) < 1e-5 && largest (x, out - 1, y, out - 1) < 1e-5, "a block bigger than promised is handled");
        juce::MidiBuffer midi;
        Audio none (std::max (in, out), 0);
        a.processBlock (none, midi);
    }
}

void playback()
{
    // Every playback starts on the settings, not on a ramp towards them.
    const Audio in = noise (2, 48000);
    const Values v { { "width.low", 0.0f }, { "width.high", 160.0f }, { "in.trim", -6.0f }, { "split.lowMid", 300.0f } };
    ParalluxProcessor p;
    set (p, v);
    prepare (p, 2, 2, 256);
    const Audio first = play (p, in, 2, 256);
    p.releaseResources();
    p.prepareToPlay (48000.0, 256);
    const Audio second = play (p, in, 2, 256);
    check (largest (first, 0, second, 0) == 0.0 && largest (first, 1, second, 1) == 0.0, "two exports are identical");

    // Changed between plays: the next one starts on the new settings at once.
    set (p, { { "width.low", 100.0f }, { "width.mid", 0.0f }, { "width.high", 100.0f } });
    p.prepareToPlay (48000.0, 256);
    const Audio third = play (p, in, 2, 256);
    ParalluxProcessor q;
    set (q, v);
    set (q, { { "width.low", 100.0f }, { "width.mid", 0.0f }, { "width.high", 100.0f } });
    prepare (q, 2, 2, 256);
    check (largest (third, 0, play (q, in, 2, 256), 0) == 0.0, "settings changed while stopped are there from the first sample");

    ParalluxProcessor t;
    set (t, "out.trim", -20.0f);
    prepare (t, 2, 2, 256);
    const Audio quiet = play (t, in, 2, 256);
    check (std::fabs (quiet.getSample (0, 0) - 0.1f * in.getSample (0, 0)) < 1e-5f, "the first sample has the saved trim");

    ParalluxProcessor h;
    set (h, { { "width.mode", 2.0f }, { "decorr.low", 100.0f }, { "decorr.mid", 100.0f }, { "decorr.high", 100.0f }, { "decorr.haas", 20.0f } });
    prepare (h, 2, 2, 256);
    const Audio late = play (h, noise (2, 4800), 2, 256);
    const Audio src = noise (2, 4800);
    check (largest (late, 0, src, 0) > 0.01, "a saved Haas offset is heard");
    bool early = true;
    for (int i = 0; i < 900; ++i) early = early && std::fabs (late.getSample (0, i) - src.getSample (0, i)) < 1e-5f;
    check (early, "and its 20 ms is in place from the first sample");
    check (p.getLatencySamples() == px::Chain::latencySamples(), "the host is told the chain's latency");
}

void editor (const char* picture)
{
    // The listening editor's pages are gone (D-121); the front panel and its drawer are the window.
    // What they checked is checked there: each drawer page's controls (named, described, reachable,
    // not overlapping, inside the page) by drawer(), the front's by frontPanel(). Here: the window,
    // and that no two of all its controls are announced alike.
    (void) picture;
    ParalluxProcessor p;
    std::unique_ptr<juce::AudioProcessorEditor> e (p.createEditor());
    auto* ed = dynamic_cast<ParalluxEditor*> (e.get());
    check (ed != nullptr && ed->frontShown() && e->getWidth() == 1240 && e->getHeight() == 820, "the editor opens on the front panel");
    auto* d = drawerOf (e.get());
    if (d == nullptr) { check (false, "the editor has a drawer"); return; }
    std::map<juce::String, std::set<juce::String>> byTitle, byDescription;
    for (int pg = 0; pg < px::ui::Drawer::pages; ++pg)
        for (auto* c : d->controls (pg))
            if (c->getComponentID().isNotEmpty())
            {
                byTitle[c->getTitle()].insert (c->getComponentID());
                byDescription[c->getDescription()].insert (c->getComponentID());
            }
    for (auto* c : ed->frontPanel()->getChildren())
        if (c != d && c->getTitle().isNotEmpty())
        {
            const auto id = c->getComponentID().isNotEmpty() ? c->getComponentID() : c->getTitle();
            byTitle[c->getTitle()].insert (id);
            byDescription[c->getDescription()].insert (id);
        }
    bool alike = false;
    for (auto* m : { &byTitle, &byDescription })
        for (auto& [said, ids] : *m)
            if (ids.size() > 1) { alike = true; check (false, "announced alike: " + said.substring (0, 60).toStdString()); }
    check (! alike && byTitle.size() > 100, "no two controls are announced alike (" + std::to_string (byTitle.size()) + " of them)");
}

// The band editor: its curve against the real splitter, and every way of moving it.
void bandEditor()
{
    double worst = 0;
    for (double rate : { 44100.0, 48000.0, 96000.0 })
        for (auto [a, b] : { std::pair { 160.0, 3200.0 }, { 40.0, 12000.0 }, { 800.0, 800.0 } })
        {
            const BandCurve curve (a, b, rate);
            for (double hz : { 30.0, 160.0, 800.0, 2500.0, 9000.0, 17000.0 })
            {
                px::BandSplitter s;
                s.setFrequencies (float (a), float (b));
                s.prepare (rate);
                double e[3] {};
                const int settle = int (rate / 4), n = int (rate / 2);
                for (int i = 0; i < settle + n; ++i)
                {
                    const auto o = s.process (float (std::sin (6.283185307179586 * hz * i / rate)));
                    if (i >= settle) { e[0] += double (o.low) * o.low; e[1] += double (o.mid) * o.mid; e[2] += double (o.high) * o.high; }
                }
                const auto want = curve.at (hz);
                for (std::size_t k = 0; k < 3; ++k)
                    worst = std::max (worst, std::fabs (std::sqrt (2.0 * e[k] / n) - want[k]));
            }
        }
    check (worst < 0.002, "the curve is what the splitter does, off by " + std::to_string (worst));

    struct Gestures final : juce::AudioProcessorListener
    {
        int begun = 0, ended = 0;
        void audioProcessorParameterChanged (juce::AudioProcessor*, int, float) override {}
        void audioProcessorChanged (juce::AudioProcessor*, const ChangeDetails&) override {}
        void audioProcessorParameterChangeGestureBegin (juce::AudioProcessor*, int) override { ++begun; }
        void audioProcessorParameterChangeGestureEnd (juce::AudioProcessor*, int) override { ++ended; }
    } gestures;

    ParalluxProcessor p;
    BandEditor e (p);
    e.setVisible (true);
    e.setSize (900, 190);
    std::vector<BandEditor::Grip*> grips;
    for (auto* c : e.getChildren())
        if (auto* g = dynamic_cast<BandEditor::Grip*> (c)) grips.push_back (g);
    check (grips.size() == 5, "three nodes and two handles");
    if (grips.size() != 5) return;
    p.addListener (&gestures);

    auto event = [] (juce::Component* c, juce::Point<float> at, juce::Point<float> down)
    {
        const auto now = juce::Time::getCurrentTime();
        return juce::MouseEvent (juce::Desktop::getInstance().getMainMouseSource(), at, juce::ModifierKeys::leftButtonModifier,
                                 0.5f, 0.0f, 0.0f, 0.0f, 0.0f, c, c, now, down, now, 1, at != down);
    };
    const char* ids[5] { "width.low", "width.mid", "width.high", "split.lowMid", "split.midHigh" };
    const float start[5] { 100, 100, 100, 160, 3200 };
    auto onlyMoved = [&] (int k)
    {
        for (int i = 0; i < 5; ++i) if (i != k && get (p, ids[i]) != start[i]) return false;
        return get (p, "pan.mid") == 0.0f && get (p, "decorr.mid") == 0.0f;
    };
    for (int k = 0; k < 5; ++k)
    {
        auto* g = grips[std::size_t (k)];
        const std::string name = g->getTitle().toStdString();
        const bool sideways = k > 2;
        const auto range = p.state().getParameterRange (ids[k]);
        const juce::Point<float> down { 12.0f, 12.0f };
        // In the panel's terms: the grip moves under the pointer as it is dragged.
        const auto home = g->getPosition().toFloat();
        auto drag = [&] (float by)
        {
            const auto to = sideways ? juce::Point<float> (by, 0.0f) : juce::Point<float> (0.0f, -by);
            g->mouseDrag (event (g, down + home + to - g->getPosition().toFloat(), down));
        };

        gestures.begun = gestures.ended = 0;
        g->mouseDown (event (g, down, down));
        drag (0.0f);
        g->mouseUp (event (g, down, down));
        check (gestures.begun == 0 && get (p, ids[k]) == start[k], "a click writes nothing: " + name);

        g->mouseDown (event (g, down, down));
        drag (30.0f);
        const float once = get (p, ids[k]);
        // 868 pixels are three decades across, 118 are 200% up.
        const float want = sideways ? start[k] * std::pow (1000.0f, 30.0f / 868.0f) : start[k] + 200.0f * 30.0f / 118.0f;
        check (std::fabs (once - want) <= (sideways ? 1.0f : 0.11f), "dragging moves it by what was dragged: " + name
               + ", " + std::to_string (once) + " for " + std::to_string (want));
        drag (30.0f);
        check (get (p, ids[k]) == once, "held still, it stays: " + name);
        check (onlyMoved (k), "and moves nothing else: " + name);
        drag (5000.0f);
        check (get (p, ids[k]) == range.end, "it stops at the end of its range: " + name);
        check (e.getLocalBounds().contains (g->getBounds()), "still inside the panel there: " + name);
        drag (-5000.0f);
        check (get (p, ids[k]) == range.start, "and at the start: " + name);
        check (e.getLocalBounds().contains (g->getBounds()), "inside the panel there too: " + name);
        check (gestures.begun == 1 && gestures.ended == 0, "one gesture while dragging: " + name);
        g->mouseUp (event (g, down, down));
        check (gestures.ended == 1, "ended on letting go: " + name);

        g->mouseDoubleClick (event (g, down, down));
        check (get (p, ids[k]) == start[k], "a double click restores the default exactly: " + name);

        check (g->keyPressed (juce::KeyPress (juce::KeyPress::upKey)) && get (p, ids[k]) > start[k], "the up key: " + name);
        set (p, ids[k], start[k]);
        check (g->keyPressed (juce::KeyPress (juce::KeyPress::rightKey)) && get (p, ids[k]) > start[k], "the right key: " + name);
        set (p, ids[k], start[k]);
        check (g->keyPressed (juce::KeyPress (juce::KeyPress::downKey)) && get (p, ids[k]) < start[k], "the down key: " + name);
        set (p, ids[k], start[k]);
        check (g->keyPressed (juce::KeyPress (juce::KeyPress::leftKey)) && get (p, ids[k]) < start[k], "the left key: " + name);
        check (! g->keyPressed (juce::KeyPress ('q')), "other keys are left to the host: " + name);
        set (p, ids[k], start[k]);

        const auto before = g->getPosition();
        set (p, ids[k], sideways ? start[k] * 1.5f : 150.0f);
        const bool right = sideways ? g->getX() > before.x : g->getY() < before.y;
        check (right, "it follows its knob: " + name);
        set (p, ids[k], start[k]);
        check (g->getPosition() == before, "and back: " + name);

        check (g->getTitle().isNotEmpty() && g->getDescription().isNotEmpty() && g->getHelpText().isNotEmpty()
               && g->getWantsKeyboardFocus(), "titled, described and on the keyboard: " + name);
        const auto handler = g->createAccessibilityHandler();
        auto* value = handler->getValueInterface();
        check (handler->getRole() == juce::AccessibilityRole::slider && value != nullptr, "announced as a slider: " + name);
        if (value == nullptr) continue;
        check (value->getCurrentValue() == double (start[k])
               && value->getCurrentValueAsString() == p.state().getParameter (ids[k])->getCurrentValueAsText(), "and says its value: " + name);
        value->setValue (sideways ? start[k] * 1.25 : 125.0);
        check (get (p, ids[k]) == (sideways ? start[k] * 1.25f : 125.0f) && onlyMoved (k), "a screen reader can set it: " + name);
        value->setValue (1.0e9);
        check (get (p, ids[k]) == range.end, "but not past its range: " + name);
        value->setValue (-1.0e9);
        check (get (p, ids[k]) == range.start, "at either end: " + name);
        value->setValueAsString (sideways ? (k == 3 ? "321 Hz" : "4321 Hz") : "43.2 %");
        check (std::fabs (get (p, ids[k]) - (sideways ? (k == 3 ? 321.0f : 4321.0f) : 43.2f)) < 1.0e-3f, "nor by typing: " + name);
        const auto said = value->getRange();
        check (said.getMinimumValue() == double (range.start) && said.getMaximumValue() == double (range.end), "and it says its range: " + name);
        set (p, ids[k], start[k]);
    }

    // Both crossovers at 800 Hz: every handle and node can still be reached,
    // with the mid band anywhere.
    for (float w : { 0.0f, 100.0f, 200.0f })
    {
        set (p, { { "split.lowMid", 800.0f }, { "split.midHigh", 800.0f }, { "width.mid", w } });
        for (auto* g : grips)
            check (e.getComponentAt (g->getBounds().getCentre()) == g, "reachable with the crossovers together: " + g->getTitle().toStdString());
    }
    set (p, { { "split.lowMid", 160.0f }, { "split.midHigh", 3200.0f }, { "width.mid", 100.0f } });

    int told = -1;
    e.onFocus = [&] (int b) { told = b; };
    for (int b : { 0, 2, 1 })
    {
        auto* g = grips[std::size_t (b)];
        g->mouseDown (event (g, { 12, 12 }, { 12, 12 }));
        g->mouseUp (event (g, { 12, 12 }, { 12, 12 }));
        check (told == b && e.focusedBand() == b, "clicking a node focuses its band, " + std::to_string (b));
    }
    for (auto [x, b] : { std::pair { 60.0f, 0 }, { 450.0f, 1 }, { 850.0f, 2 } })
    {
        e.mouseDown (event (&e, { x, 60.0f }, { x, 60.0f }));
        check (told == b, "clicking the curve focuses the band under it, " + std::to_string (b));
    }

    // What it says about splitting is what the chain does.
    check (! p.splits(), "at the defaults nothing is split");
    for (auto [id, v] : { std::pair { "width.low", 50.0f }, { "pan.high", 20.0f }, { "pan.lfoDepth.low", 20.0f }, { "split.solo", 2.0f } })
    {
        ParalluxProcessor q;
        set (q, id, v);
        check (q.splits(), std::string ("bands differ by ") + id);
    }

    // Closed in the middle of a drag.
    gestures.begun = gestures.ended = 0;
    {
        BandEditor f (p);
        f.setSize (900, 190);
        auto* g = dynamic_cast<BandEditor::Grip*> (f.getChildComponent (0));
        check (g != nullptr, "the first thing in it is a node");
        if (g == nullptr) return;
        g->mouseDown (event (g, { 12, 12 }, { 12, 12 }));
        g->mouseDrag (event (g, { 12, 2 }, { 12, 12 }));
    }
    check (gestures.begun == 1 && gestures.ended == 1, "closing the window mid-drag ends the gesture");
    p.removeListener (&gestures);

    // In the real window: on the drawer's Field page, and the chosen band's six with it.
    ParalluxProcessor w;
    std::unique_ptr<juce::AudioProcessorEditor> window (w.createEditor());
    auto* d = drawerOf (window.get());
    BandEditor* panel = nullptr;
    if (d != nullptr) { d->show (px::ui::Drawer::Field); for (auto* c : d->controls (px::ui::Drawer::Field)) if (auto* b = dynamic_cast<BandEditor*> (c)) panel = b; }
    check (panel != nullptr && panel->isVisible() && d->getLocalBounds().contains (panel->getBounds()), "the window has a band editor");
    if (panel == nullptr) return;
    for (int b : { 0, 2, 1 })
    {
        panel->focusBand (b);
        d->refresh();
        const char* names[3] { "Low ", "Mid ", "High " };
        int lit = 0, wrong = 0;
        for (auto* c : d->controls (px::ui::Drawer::Field))
            if (dynamic_cast<px::ui::Dial*> (c) != nullptr && c->isVisible())
                for (int o = 0; o < 3; ++o)
                    if (c->getTitle().startsWith (names[o])) (o == b ? lit : wrong) += 1;
        check (lit == 6 && wrong == 0, "the focused band's six controls are the ones shown, " + std::to_string (b));
    }
    // The curves are where the arithmetic puts them, at the rate in use.
    for (double rate : { 44100.0, 96000.0 })
    {
        ParalluxProcessor q;
        set (q, { { "width.low", 60.0f }, { "width.mid", 100.0f }, { "width.high", 160.0f }, { "split.lowMid", 160.0f }, { "split.midHigh", 12000.0f } });
        prepare (q, 2, 2, 256, rate);
        BandEditor drawn (q);
        drawn.setSize (900, 190);
        const auto image = drawn.createComponentSnapshot (drawn.getLocalBounds());
        const BandCurve curve (160.0, 12000.0, rate);
        const double widths[3] { 60.0, 100.0, 160.0 };
        for (auto [hz, b] : { std::pair { 120.0, 0 }, { 250.0, 0 }, { 120.0, 1 }, { 250.0, 1 }, { 8000.0, 1 }, { 8000.0, 2 }, { 11000.0, 2 }, { 14500.0, 1 } })
        {
            const double x = 16.0 + 868.0 * std::log (hz / 20.0) / std::log (1000.0);
            const double y = 154.0 - 118.0 * widths[b] * curve.at (hz)[std::size_t (b)] / 200.0;
            const auto want = BandEditor::bandColour (b);
            int nearest = 1000;
            for (int dy = -1; dy <= 1; ++dy)
            {
                const auto got = image.getPixelAt (int (x), int (y) + dy);
                nearest = std::min (nearest, std::abs (got.getRed() - want.getRed()) + std::abs (got.getGreen() - want.getGreen())
                                             + std::abs (got.getBlue() - want.getBlue()));
            }
            check (nearest < 120, "the curve of band " + std::to_string (b) + " is drawn at " + std::to_string (int (hz)) + " Hz, rate "
                   + std::to_string (int (rate)) + ", off in colour by " + std::to_string (nearest));
        }
    }
    const auto alike = panel->createComponentSnapshot (panel->getLocalBounds());
    set (w, "width.low", 30.0f);
    const auto apart = panel->createComponentSnapshot (panel->getLocalBounds());
    int different = 0;
    for (int y = 0; y < alike.getHeight(); ++y)
        for (int x = 0; x < alike.getWidth(); ++x)
            if (alike.getPixelAt (x, y) != apart.getPixelAt (x, y)) ++different;
    check (different > 500, "the picture changes when the bands do, by " + std::to_string (different) + " pixels");
}

// The field display: what it shows is what is heard.
// Solo, from the host to the sound and to the band editor.
void solo()
{
    const double hz[3] { 40.0, 720.0, 14000.0 };
    for (int s = 0; s < 4; ++s)
        for (int t = 0; t < 3; ++t)
            for (int outs : { 2, 1 })
            {
                ParalluxProcessor p;
                set (p, "split.solo", float (s));
                prepare (p, outs, outs, 256);
                Audio in (outs, 24000);
                for (int c = 0; c < outs; ++c)
                    for (int i = 0; i < 24000; ++i) in.setSample (c, i, float (0.2 * std::sin (6.283185307179586 * hz[t] * i / 48000.0)));
                const Audio out = play (p, in, outs, 256);
                double peak = 0;
                for (int i = 12000; i < 24000; ++i) peak = std::max (peak, std::fabs (double (out.getSample (0, i))));
                const bool heard = s == 0 || s == t + 1;
                check (heard ? std::fabs (peak - 0.2) < 0.006 : peak < 0.007, "solo " + std::to_string (s) + " on " + std::to_string (int (hz[t]))
                       + " Hz, " + std::to_string (outs) + " out, peak " + std::to_string (peak));
            }

    ParalluxProcessor p;
    auto* c = dynamic_cast<juce::AudioParameterChoice*> (p.state().getParameter ("split.solo"));
    check (c != nullptr && c->choices == juce::StringArray { "Off", "Low", "Mid", "High" }, "solo's choices and their order are the permanent ones");

    // The band editor says so, at once, and differently for each band.
    set (p, { { "width.low", 60.0f }, { "width.high", 150.0f } });
    BandEditor e (p);
    e.setSize (610, 190);
    const char* said[4] { "", "Solo: Low", "Solo: Mid", "Solo: High" };
    auto far = [] (juce::Colour a, juce::Colour b)
    { return std::abs (a.getRed() - b.getRed()) + std::abs (a.getGreen() - b.getGreen()) + std::abs (a.getBlue() - b.getBlue()); };
    std::vector<juce::Image> curves;
    for (int s = 0; s < 4; ++s)
    {
        set (p, "split.solo", float (s));
        curves.push_back (e.createComponentSnapshot (e.getLocalBounds()));
        int lettering = 0;
        for (int y = 2; y < 20; ++y) for (int x = 500; x < 600; ++x) if (far (curves.back().getPixelAt (x, y), juce::Colour (0xff22150f)) > 100) ++lettering;
        check (s == 0 ? lettering == 0 : lettering > 40, std::string ("the band editor says: ") + said[s]);
        const double at[3] { 30.0, 500.0, 15000.0 }, widths[3] { 60.0, 100.0, 150.0 };
        const BandCurve curve (160.0, 3200.0, 48000.0);
        for (int b = 0; b < 3; ++b)
        {
            const bool full = s == 0 || s == b + 1;
            const auto want = BandEditor::bandColour (b);
            const double x = 16.0 + 578.0 * std::log (at[b] / 20.0) / std::log (1000.0);
            const double y = 154.0 - 118.0 * widths[b] * curve.at (at[b])[std::size_t (b)] / 200.0;
            int nearest = 1000;
            for (int dy = -1; dy <= 1; ++dy) nearest = std::min (nearest, far (curves.back().getPixelAt (int (x), int (y) + dy), want));
            check (full ? nearest < 120 : nearest > 120, "curve " + std::to_string (b) + (full ? " full under solo " : " faint under solo ")
                   + std::to_string (s) + ", " + std::to_string (nearest));
        }
    }
    auto differ = [] (const juce::Image& a, const juce::Image& b)
    {
        int n = 0;
        for (int y = 2; y < 20; ++y) for (int x = 500; x < 600; ++x) if (a.getPixelAt (x, y) != b.getPixelAt (x, y)) ++n;
        return n;
    };
    check (differ (curves[1], curves[2]) > 10 && differ (curves[2], curves[3]) > 10 && differ (curves[1], curves[3]) > 10, "each solo is named for its own band");
}

// The meters: what is heard, only while watched, and never a change to it.
void meters()
{
    const Values busy { { "width.mode", 2.0f }, { "decorr.mid", 60.0f }, { "width.low", 30.0f }, { "pan.high", 40.0f }, { "split.lowMid", 300.0f },
                        { "split.midHigh", 2000.0f }, { "pan.lfoDepth.mid", 50.0f } };
    auto same = [] (const px::Meter::Reading& a, const px::Meter::Reading& b)
    { return a.correlation == b.correlation && a.monoDb == b.monoDb && a.width == b.width && a.peak == b.peak && a.truePeak == b.truePeak; };

    for (int outs : { 2, 1 })
    {
        const Audio in = noise (outs, 48000);
        ParalluxProcessor plain, watched;
        set (plain, busy);
        set (watched, busy);
        prepare (plain, outs, outs, 256);
        prepare (watched, outs, outs, 256);
        const Audio a = play (plain, in, outs, 256);
        check (same (plain.metered(), px::Meter::Reading {}), "nothing is measured unwatched, " + std::to_string (outs) + " out");
        watched.startMetering();
        const Audio b = play (watched, in, outs, 256);
        bool exact = true;
        for (int c = 0; c < outs; ++c) exact = exact && largest (a, c, b, c) == 0.0;
        check (exact, "watched or not, the sound is the same to the bit, " + std::to_string (outs) + " out");

        // What it reads is the measurement core's answer for the plugin's own
        // output: the pair, also when what leaves is its fold.
        px::Chain chain;
        chain.prepare (48000.0, 256);
        chain.setTransport (0.0, 120.0, false);
        auto p = plain.settings();
        chain.setParams (p);
        chain.snapSmoothers();
        px::Meter m;
        m.setFrequencies (300.0f, 2000.0f);
        m.prepare (48000.0);
        for (int pos = 0; pos < 48000; pos += 256)
        {
            const int n = std::min (256, 48000 - pos);
            std::vector<float> l (256), r (256);
            for (int i = 0; i < n; ++i) { l[std::size_t (i)] = in.getSample (0, pos + i); r[std::size_t (i)] = in.getSample (outs - 1, pos + i); }
            chain.setTransport (0.0, 120.0, false);
            chain.setParams (p);
            chain.process (l.data(), r.data(), std::size_t (n));
            m.process (l.data(), r.data(), std::size_t (n));
        }
        const auto got = watched.metered(), want = m.read();
        bool near = std::fabs (got.correlation - want.correlation) < 1e-4f && std::fabs (got.monoDb - want.monoDb) < 1e-3f
                 && std::fabs (got.peak - want.peak) < 1e-5f && std::fabs (got.truePeak - want.truePeak) < 1e-5f;
        for (std::size_t k = 0; k < 3; ++k) near = near && std::fabs (got.width[k] - want.width[k]) < 1e-4f;
        check (near && got.width[0] > 0.0f && got.truePeak > 0.0f, "it reads what the core reads of the output, " + std::to_string (outs) + " out");

        // Clearing the peaks, then watching stopped and started again.
        watched.clearPeaks();
        check (watched.metered().peak == 0.0f && watched.metered().truePeak == 0.0f, "cleared at once, before the next block");
        Audio quiet (outs, 4800);
        quiet.clear();
        for (int i = 0; i < 4800; ++i) for (int c = 0; c < outs; ++c) quiet.setSample (c, i, 0.01f);
        (void) play (watched, quiet, outs, 256);
        watched.clearPeaks();
        (void) play (watched, quiet, outs, 256);
        check (watched.metered().peak > 0.0f && watched.metered().peak < 0.1f, "and stays cleared: only what came after");
        // One clear is one clear: a peak after it is held again.
        Audio spike (outs, 256);
        spike.clear();
        for (int c = 0; c < outs; ++c) spike.setSample (c, 3, 0.15f);
        (void) play (watched, spike, outs, 256);
        const float held1 = watched.metered().peak;
        (void) play (watched, quiet, outs, 256);
        check (held1 > 0.02f && watched.metered().peak >= held1, "after a clear, peaks are held again");
        watched.stopMetering();
        const auto last = watched.metered();
        (void) play (watched, in, outs, 256);
        check (same (last, watched.metered()), "unwatched again, it stops");
        // Past the plugin's own tail, which would rightly be measured.
        for (int k = 0; k < 10; ++k) (void) play (watched, quiet, outs, 256);
        watched.startMetering();
        check (same (watched.metered(), px::Meter::Reading {}), "watched again, it shows nothing old");
        (void) play (watched, quiet, outs, 256);
        {
            // As a plugin does that never heard the loud part.
            ParalluxProcessor fresh;
            set (fresh, busy);
            prepare (fresh, outs, outs, 256);
            for (int k = 0; k < 11; ++k) (void) play (fresh, quiet, outs, 256);
            fresh.startMetering();
            (void) play (fresh, quiet, outs, 256);
            check (watched.metered().peak < 0.1f && std::fabs (watched.metered().width[1] - fresh.metered().width[1]) < 0.3f,
                   "and remembers nothing old, peak " + std::to_string (watched.metered().peak) + ", width "
                   + std::to_string (watched.metered().width[1]) + " for " + std::to_string (fresh.metered().width[1]));
        }
        watched.startMetering();
        watched.stopMetering();
        const auto held = watched.metered();
        (void) play (watched, in, outs, 256);
        check (! same (held, watched.metered()), "two watchers: it goes on until the last leaves");
        watched.prepareToPlay (48000.0, 256);
        check (same (watched.metered(), px::Meter::Reading {}), "starting again clears it");
    }

    // A block longer than was promised, in mono, where it goes in pieces.
    {
        ParalluxProcessor p;
        prepare (p, 1, 1, 64);
        p.startMetering();
        Audio in (1, 1000);
        in.clear();
        in.setSample (0, 5, 0.5f);
        (void) play (p, in, 1, 1000);
        check (p.metered().peak == 0.5f, "every piece of a long block is measured");
    }

    // What is measured (the readout that showed it went with the listening window, D-122).
    ParalluxProcessor p;
    set (p, "out.limit", 0.0f);
    prepare (p, 2, 2, 256);
    p.startMetering();
    {
        auto feed = [&] (double mid, double side, double hz)
        {
            Audio a (2, 96000);
            for (int i = 0; i < 96000; ++i)
            {
                const double w = 6.283185307179586 * hz * i / 48000.0;
                a.setSample (0, i, float (mid * std::sin (w) + side * std::cos (w)));
                a.setSample (1, i, float (mid * std::sin (w) - side * std::cos (w)));
            }
            (void) play (p, a, 2, 256);
            return p.metered();
        };
        check (p.metered().truePeak == 0.0f && p.metered().peak == 0.0f, "with nothing played there is no peak");
        auto m = feed (0.3, 0.3, 720.0);
        check (std::fabs (m.monoDb + 3.0f) < 0.1f && std::fabs (m.width[1] - 0.5f) < 0.02f, "half side: mono loss 3 dB, the mid band 50% side");
        m = feed (0.0, 0.3, 720.0);
        check (m.correlation < -0.99f && std::fabs (m.width[1] - 1.0f) < 0.02f, "nothing but side: correlation -1, all side");
        m = feed (0.3, 0.0, 720.0);
        check (m.correlation > 0.99f && std::fabs (m.monoDb) < 0.05f, "mono: correlation +1, nothing lost");
        const double hz[3] { 40.0, 720.0, 14000.0 };
        for (int b = 0; b < 3; ++b)
        {
            m = feed (0.3, 0.3, hz[b]);
            check (std::fabs (m.width[std::size_t (b)] - 0.5f) < 0.02f, "fed half side, band " + std::to_string (b) + " reads 50% side: " + std::to_string (m.width[std::size_t (b)]));
        }
        // A wave over the ceiling between samples under it: the true peak sees it, and clearing clears it.
        Audio a (2, 48000);
        for (int i = 0; i < 48000; ++i)
            for (int c = 0; c < 2; ++c) a.setSample (c, i, float (1.3 * std::min (1.0, i / 4000.0) * std::sin (6.283185307179586 * (0.25 * i + 0.125))));
        (void) play (p, a, 2, 256);
        check (p.metered().peak <= 1.0f && p.metered().truePeak > 1.2f, "the true peak is over the ceiling where the samples are not");
        p.clearPeaks();
        check (p.metered().truePeak == 0.0f && p.metered().peak == 0.0f, "and clearing the peaks clears it");
    }
    p.stopMetering();
    const auto after = p.metered();
    (void) play (p, noise (2, 4800), 2, 256);
    check (same (after, p.metered()), "closing the window stops the measuring");

    ParalluxProcessor w;
    prepare (w, 2, 2, 256);
    {
        std::unique_ptr<juce::AudioProcessorEditor> window (w.createEditor());
        (void) play (w, noise (2, 4800), 2, 256);
        check (w.metered().peak > 0.0f, "an open window measures");
    }
    const auto closed = w.metered();
    (void) play (w, tone (720.0, 4800), 2, 256);
    check (same (closed, w.metered()), "a closed one does not");
}

// What the window says when a setting is doing nothing, and when nothing plays.
void hints()
{
    auto wave = [] (int channels, double mid, double side, int n)
    {
        Audio a (channels, n);
        for (int i = 0; i < n; ++i)
        {
            const double w = 6.283185307179586 * 700.0 * i / 48000.0;
            a.setSample (0, i, float (mid * std::sin (w) + side * std::cos (w)));
            if (channels > 1) a.setSample (1, i, float (mid * std::sin (w) - side * std::cos (w)));
        }
        return a;
    };
    // Mono input: said in Classic and 180, with any layout, and about the input rather than the
    // output; on the front panel's box now (D-122).
    for (auto [in, out] : { std::pair { 2, 2 }, { 1, 2 }, { 1, 1 } })
        for (float mode : { 0.0f, 1.0f, 2.0f })
        {
            ParalluxProcessor p;
            set (p, { { "width.mode", mode }, { "decorr.mid", 100.0f }, { "decorr.low", 100.0f }, { "decorr.high", 100.0f } });
            prepare (p, in, out, 256);
            std::unique_ptr<juce::AudioProcessorEditor> e (p.createEditor());
            auto* f = dynamic_cast<ParalluxEditor*> (e.get())->frontPanel();
            f->tick();
            check (! f->monoHint(), "no hint before anything plays");
            (void) play (p, wave (in, 0.3, 0.0, 24000), out, 256);
            f->tick();
            check (f->monoHint() == (mode < 2.0f) && f->dialogue().second.startsWith ("Mono input:") == (mode < 2.0f),
                   "mono input, mode " + std::to_string (int (mode)) + ", " + std::to_string (in) + " in " + std::to_string (out) + " out");
        }
    {
        ParalluxProcessor p;
        set (p, { { "width.low", 0.0f }, { "width.mid", 0.0f }, { "width.high", 0.0f } });
        prepare (p, 2, 2, 256);
        std::unique_ptr<juce::AudioProcessorEditor> e (p.createEditor());
        auto* f = dynamic_cast<ParalluxEditor*> (e.get())->frontPanel();
        (void) play (p, wave (2, 0.3, 0.2, 24000), 2, 256);
        f->tick();
        check (p.metered().correlation > 0.999f && ! f->monoHint(), "a stereo input made mono by the settings is not called mono");
        (void) play (p, wave (2, 0.3, 0.0, 144000), 2, 256);
        f->tick();
        check (f->monoHint(), "then a mono one is");
        for (int i = 0; i < 10; ++i) f->tick();
        check (f->monoHint(), "it stays between blocks");
        for (int i = 0; i < 10; ++i) f->tick();
        check (! f->monoHint(), "and goes when the host stops sending");
        (void) play (p, wave (2, 0.3, 0.0, 4800), 2, 256);
        f->tick();
        check (f->monoHint(), "and returns");
        set (p, "width.mode", 2.0f);
        f->tick();
        check (! f->monoHint(), "Ultra is the answer to it");
        set (p, "width.mode", 1.0f);
        Audio none (2, 48000);
        none.clear();
        (void) play (p, none, 2, 256);
        f->tick();
        check (! f->monoHint(), "silence is not a mono input");
    }

    // Opened again, nothing old.
    {
        ParalluxProcessor p;
        prepare (p, 2, 2, 256);
        p.startMetering();
        (void) play (p, wave (2, 0.5, 0.0, 24000), 2, 256);
        check (p.signal().level > 0.4f && p.signal().monoInput, "watched, there is a signal");
        p.stopMetering();
        const auto last = p.signal();
        (void) play (p, wave (2, 0.1, 0.1, 24000), 2, 256);
        check (p.signal().blocks == last.blocks && p.signal().level == last.level, "unwatched, nothing is taken");
        p.startMetering();
        check (p.signal().level == 0.0f && ! p.signal().monoInput, "opened again it shows nothing old");
        (void) play (p, wave (2, 0.01, 0.01, 256), 2, 256);
        check (p.signal().level < 0.02f && ! p.signal().monoInput, "and remembers nothing old");
        (void) play (p, wave (2, 0.5, 0.0, 24000), 2, 256);
        p.prepareToPlay (48000.0, 256);
        check (p.signal().level == 0.0f && ! p.signal().monoInput, "starting again clears it");
    }

    // Controls that are doing nothing are faint, and can still be used (in the drawer, D-121).
    ParalluxProcessor p;
    std::unique_ptr<juce::AudioProcessorEditor> window (p.createEditor());
    auto* d = drawerOf (window.get());
    if (d == nullptr) { check (false, "hints: the drawer"); return; }
    auto find = [&] (const char* title) -> juce::Component* { return titled (d, title); };
    d->refresh();
    check (find ("Haas Offset") != nullptr && find ("Haas Offset")->getAlpha() < 0.5f, "faint from the start, before anything is touched");
    for (float mode : { 0.0f, 2.0f, 1.0f, 2.0f, 0.0f })
    {
        set (p, "width.mode", mode);
        d->refresh();
        for (const char* t : { "Low Decorr", "Mid Decorr", "High Decorr", "Haas Offset" })
        {
            auto* c = find (t);
            check (c != nullptr && (c->getAlpha() < 0.5f) == (mode < 2.0f) && c->isEnabled(), std::string (t) + " in mode " + std::to_string (int (mode)));
        }
        for (const char* t : { "Low Width", "Mid Width", "High Width", "Low Pan", "Output Ceiling" })
            check (find (t) != nullptr && find (t)->getAlpha() == 1.0f, std::string (t) + " is never faint");
        // The split is its handle on the curve, announced as the handle: found by its parameter.
        check (byId (d, "split.lowMid") != nullptr && byId (d, "split.lowMid")->getAlpha() == 1.0f, "Low-Mid Split is never faint");
    }
    auto* limit = find ("Output Ceiling");
    check (limit != nullptr && limit->getDescription().contains ("Does nothing while every other control is at its default"),
           "the ceiling says when it does not act");
    auto* a = titled (dynamic_cast<ParalluxEditor*> (window.get())->frontPanel(), "Axis");
    // Connected now (D-76): lit, and it says where it goes.
    check (a != nullptr && a->getAlpha() == 1.0f && a->getDescription().contains ("Below Place") && a->getDescription().contains ("Land")
           && a->getDescription().contains ("Sky") && a->getDescription().contains ("Space") && a->getDescription().contains ("Heaven"), "the Axis says where it goes");
    // A project saved in Ultra opens with them lit.
    ParalluxProcessor u;
    set (u, "width.mode", 2.0f);
    std::unique_ptr<juce::AudioProcessorEditor> second (u.createEditor());
    if (auto* d2 = drawerOf (second.get())) { d2->refresh(); check (titled (d2, "Haas Offset") != nullptr && titled (d2, "Haas Offset")->getAlpha() == 1.0f, "opened in Ultra, they are lit"); }
}

// Distance and the room: each control against the chain set the same way.
void room()
{
    const Audio in = noise (2, 24000);
    auto through = [&] (const px::Params& q)
    {
        px::Chain c;
        c.prepare (48000.0, 256);
        c.setParams (q);
        c.snapSmoothers();
        Audio out = in;
        for (int i = 0; i < 24000; i += 256)
            c.process (out.getWritePointer (0) + i, out.getWritePointer (1) + i, std::size_t (std::min (256, 24000 - i)));
        return out;
    };
    struct Move { const char* id; float to; std::function<void (px::Params&)> change; };
    const std::vector<Move> moves {
        { "dist.low",         35.5f,   [] (px::Params& q) { q.distLow = 0.355f; } },
        { "dist.mid",         35.5f,   [] (px::Params& q) { q.dist = 0.355f; } },
        { "dist.high",        35.5f,   [] (px::Params& q) { q.distHigh = 0.355f; } },
        { "dist.air",         250.0f, [] (px::Params& q) { q.air = 2.5f; } },
        { "dist.horizon",     400.0f, [] (px::Params& q) { q.horizon = 400.0f; } },
        { "space.send.low",   62.5f,   [] (px::Params& q) { q.sendLow = 0.625f; } },
        { "space.send.mid",   62.5f,   [] (px::Params& q) { q.send = 0.625f; } },
        { "space.send.high",  62.5f,   [] (px::Params& q) { q.sendHigh = 0.625f; } },
        { "space.size.a",     12.5f,   [] (px::Params& q) { q.space.a.size = 0.125f; } },
        { "space.size.b",     12.5f,   [] (px::Params& q) { q.space.b.size = 0.125f; } },
        { "space.decay.a",    0.75f,   [] (px::Params& q) { q.space.a.decay = 0.75f; } },
        { "space.decay.b",    0.75f,   [] (px::Params& q) { q.space.b.decay = 0.75f; } },
        { "space.damp.a",     2000.0f, [] (px::Params& q) { q.space.a.damp = 2000.0f; } },
        { "space.damp.b",     2000.0f, [] (px::Params& q) { q.space.b.damp = 2000.0f; } },
        { "space.predelay.a", 77.5f,   [] (px::Params& q) { q.space.a.preMs = 77.5f; } },
        { "space.predelay.b", 77.5f,   [] (px::Params& q) { q.space.b.preMs = 77.5f; } },
        { "space.link",       30.0f,   [] (px::Params& q) { q.space.link = 0.3f; } },
        { "space.morph",      -40.0f,  [] (px::Params& q) { q.space.morph = -0.4f; } },
        { "space.pan",        -55.0f,  [] (px::Params& q) { q.space.pan = -0.55f; } },
        { "space.width",      170.0f,  [] (px::Params& q) { q.space.width = 1.7f; } },
        { "space.mix",        25.0f,   [] (px::Params& q) { q.space.level = 0.25f; } } };

    // From a place where every one of them can be heard: all bands away, the two
    // rooms unlinked and unlike.
    const Values start { { "dist.low", 50.0f }, { "dist.mid", 60.0f }, { "dist.high", 70.0f }, { "space.send.low", 10.0f },
                         { "space.send.mid", 20.0f }, { "space.send.high", 30.0f }, { "space.link", 0.0f }, { "space.size.b", 60.0f } };
    px::Params base;
    base.perBand = true;
    base.ceiling = juce::Decibels::decibelsToGain (-0.3f);
    base.dist = 0.6f; base.distLow = 0.5f; base.distHigh = 0.7f;
    base.send = 0.2f; base.sendLow = 0.1f; base.sendHigh = 0.3f;
    base.space.link = 0.0f; base.space.b.size = 0.6f;
    const Audio was = through (base);
    for (const Move& m : moves)
    {
        ParalluxProcessor p;
        set (p, start);
        set (p, m.id, m.to);
        prepare (p, 2, 2, 256);
        const Audio got = play (p, in, 2, 256);
        auto q = base;
        m.change (q);
        const Audio want = through (q);
        check (largest (got, 0, want, 0) < 1e-6 && largest (got, 1, want, 1) < 1e-6, std::string (m.id) + " reaches the chain");
        check (largest (want, 0, was, 0) + largest (want, 1, was, 1) > 1e-3, std::string (m.id) + " can be heard there");

        // And by itself it changes nothing, unless it is one that sends.
        const bool sends = std::string (m.id).rfind ("dist.", 0) == 0 ? std::string (m.id) != "dist.air" && std::string (m.id) != "dist.horizon" : std::string (m.id).rfind ("space.send", 0) == 0;
        ParalluxProcessor alone;
        set (alone, m.id, m.to);
        prepare (alone, 2, 2, 256);
        const Audio one = play (alone, in, 2, 256);
        check ((largest (one, 0, in, 0) == 0.0 && largest (one, 1, in, 1) == 0.0) == ! sends, std::string (m.id) + (sends ? " by itself is heard" : " by itself nulls"));
    }

    // The ranges, and what the ends read.
    struct R { const char* id; float lo, hi; const char *low, *high; };
    for (const R r : { R { "dist.low", 0, 100, "0.0 %", "100.0 %" }, { "dist.mid", 0, 100, "0.0 %", "100.0 %" }, { "dist.high", 0, 100, "0.0 %", "100.0 %" },
                       { "dist.air", 0, 300, "0.0 %", "300.0 %" }, { "dist.horizon", 5, 1000, "5 m", "1000 m" }, { "space.send.low", 0, 100, "0.0 %", "100.0 %" },
                       { "space.send.mid", 0, 100, "0.0 %", "100.0 %" }, { "space.send.high", 0, 100, "0.0 %", "100.0 %" },
                       { "space.size.a", 0, 100, "0.0 %", "100.0 %" }, { "space.size.b", 0, 100, "0.0 %", "100.0 %" },
                       { "space.decay.a", 0.2f, 12, "0.20 s", "12.00 s" }, { "space.decay.b", 0.2f, 12, "0.20 s", "12.00 s" },
                       { "space.damp.a", 1000, 20000, "1000 Hz", "20000 Hz" }, { "space.damp.b", 1000, 20000, "1000 Hz", "20000 Hz" },
                       { "space.predelay.a", 0, 250, "0.0 ms", "250.0 ms" }, { "space.predelay.b", 0, 250, "0.0 ms", "250.0 ms" },
                       { "space.link", 0, 100, "0.0 %", "100.0 %" }, { "space.morph", -100, 100, "100.0 A", "100.0 B" },
                       { "space.pan", -100, 100, "100.0 L", "100.0 R" }, { "space.width", 0, 200, "0.0 %", "200.0 %" }, { "space.mix", 0, 100, "0.0 %", "100.0 %" } })
    {
        ParalluxProcessor p;
        auto* q = p.state().getParameter (r.id);
        q->setValueNotifyingHost (0.0f);
        const bool low = get (p, r.id) == r.lo && q->getCurrentValueAsText() == r.low;
        q->setValueNotifyingHost (1.0f);
        check (low && get (p, r.id) == r.hi && q->getCurrentValueAsText() == r.high, std::string ("the range of ") + r.id);
        // A value does not drift when it is set again from its own position, and
        // the middle of the knob is somewhere useful.
        bool sits = true;
        for (int i = 0; i <= 1000; ++i)
        {
            q->setValueNotifyingHost (float (i) / 1000.0f);
            const float v = get (p, r.id);
            q->setValueNotifyingHost (q->getValue());
            sits = sits && get (p, r.id) == v;
        }
        check (sits, std::string ("does not drift: ") + r.id);
    }
    for (auto [id, middle] : { std::pair { "dist.air", 150.0f }, { "dist.horizon", 71.0f }, { "space.damp.a", 6000.0f }, { "space.damp.b", 6000.0f },
                               { "space.decay.a", 1.8f }, { "space.decay.b", 1.8f }, { "space.predelay.a", 62.5f }, { "space.predelay.b", 62.5f } })
    {
        ParalluxProcessor p;
        p.state().getParameter (id)->setValueNotifyingHost (0.5f);
        check (std::fabs (get (p, id) - middle) < 0.01f * middle, std::string ("the middle of the knob: ") + id);
    }
    {
        ParalluxProcessor p;
        auto* q = p.state().getParameter ("space.morph");
        auto typed = [&] (const char* s) { q->setValueNotifyingHost (q->getValueForText (s)); return get (p, "space.morph"); };
        check (typed ("30 A") == -30.0f && typed ("30b") == 30.0f && typed ("-20") == -20.0f && typed ("Own rooms") == 0.0f, "morph can be typed");
        check (q->getCurrentValueAsText() == "Own rooms", "and reads as what it does in the middle");
    }

    // The tail the host is told about.
    {
        ParalluxProcessor p;
        set (p, { { "space.decay.a", 5.0f }, { "space.decay.b", 8.0f }, { "space.predelay.b", 200.0f } });
        check (p.getTailLengthSeconds() == 0.0, "no tail while nothing is sent");
        set (p, "space.send.low", 1.0f);
        check (std::fabs (p.getTailLengthSeconds() - 10.218) < 0.01, "linked, room A's tail");
        set (p, "space.link", 50.0f);
        check (std::fabs (p.getTailLengthSeconds() - 16.4) < 0.01, "unlinked, the longer one's");
        set (p, { { "space.send.low", 0.0f }, { "dist.high", 10.0f } });
        check (p.getTailLengthSeconds() > 16.0, "Distance alone has one too");
        set (p, { { "space.link", 100.0f }, { "dist.horizon", 1000.0f } });
        check (std::fabs (p.getTailLengthSeconds() - (10.0 * std::pow (1000.0 / 71.0, 0.2) + 0.218)) < 0.02, "a far horizon's is longer");
        // And it is long enough: what is left after it is under -100 dB.
        ParalluxProcessor q;
        set (q, { { "dist.mid", 100.0f }, { "dist.low", 100.0f }, { "dist.high", 100.0f }, { "space.decay.a", 0.5f }, { "space.predelay.a", 250.0f } });
        prepare (q, 2, 2, 256);
        Audio a = noise (2, 48000 * 3);
        for (int c = 0; c < 2; ++c) for (int i = 4800; i < a.getNumSamples(); ++i) a.setSample (c, i, 0.0f);
        const Audio o = play (q, a, 2, 256);
        double left = 0.0;
        for (int i = 4800 + int (48000 * q.getTailLengthSeconds()); i < o.getNumSamples(); ++i) left = std::max (left, std::fabs (double (o.getSample (0, i))));
        check (left < 2e-6, "what is left after the tail: " + std::to_string (left * 1e6) + "e-6");
    }

    // Two exports alike, and starting again does not replay the last tail.
    {
        ParalluxProcessor p;
        set (p, start);
        prepare (p, 2, 2, 256);
        const Audio first = play (p, in, 2, 256);
        p.releaseResources();
        p.prepareToPlay (48000.0, 256);
        const Audio second = play (p, in, 2, 256);
        check (largest (first, 0, second, 0) == 0.0 && largest (first, 1, second, 1) == 0.0, "two exports with a room are identical");
    }

    // A project saved before the room plays as it did, whatever was set before.
    {
        ParalluxProcessor p;
        set (p, { { "width.low", 30.0f }, { "pan.high", 40.0f } });
        auto xml = juce::AudioProcessor::getXmlFromBinary (save (p).getData(), int (save (p).getSize()));
        xml->setAttribute ("stateVersion", 4);
        for (int i = xml->getNumChildElements(); --i >= 0;)
            if (const auto id = xml->getChildElement (i)->getStringAttribute ("id"); id.startsWith ("dist.") || id.startsWith ("space.")
                || id.startsWith ("reverb.") || id.startsWith ("delay.") || id.startsWith ("shimmer.") || id.startsWith ("below.") || id.startsWith ("duck.") || id.startsWith ("trans.") || id.startsWith ("tex.") || id.startsWith ("axis.") || id.startsWith ("grain.") || id.startsWith ("env.") || id.startsWith ("eq.") || id == "out.parallel" || id == "macro.width" || id == "macro.depth" || id == "macro.shimtex" || id == "macro.shine" || id == "tone.bright")
                xml->removeChildElement (xml->getChildElement (i), true);
        check (xml->getNumChildElements() == 28, "a version 4 project has its 28 parameters");
        {
            // A version 5 one had a frequency where the air is now.
            ParalluxProcessor five;
            set (five, { { "dist.air", 250.0f }, { "dist.horizon", 900.0f } });
            load (five, blob ("<PARALLUX stateVersion=\"5\"><PARAM id=\"dist.air\" value=\"6000.0\"/><PARAM id=\"dist.mid\" value=\"40.0\"/></PARALLUX>"));
            check (get (five, "dist.air") == 100.0f && get (five, "dist.mid") == 40.0f && get (five, "dist.horizon") == 71.0f, "a version 5 project's air is dropped");
            load (five, blob ("<PARALLUX stateVersion=\"6\"><PARAM id=\"dist.air\" value=\"30.0\"/><PARAM id=\"dist.horizon\" value=\"300.0\"/></PARALLUX>"));
            check (get (five, "dist.air") == 30.0f && get (five, "dist.horizon") == 300.0f, "a version 6 project's is kept");
        }
        juce::MemoryBlock m;
        juce::AudioProcessor::copyXmlToBinary (*xml, m);
        ParalluxProcessor q;
        set (q, start);
        load (q, m);
        prepare (p, 2, 2, 256);
        prepare (q, 2, 2, 256);
        const Audio a = play (p, in, 2, 256), b = play (q, in, 2, 256);
        check (! q.settings().usesRoom() && largest (a, 0, b, 0) == 0.0 && largest (a, 1, b, 1) == 0.0, "a version 4 project sounds as it did");
    }

    // Room B's own controls are not shown while it is room A (D-116), and come back as Link comes
    // down; room A's are always there and lit.
    ParalluxProcessor p;
    std::unique_ptr<juce::AudioProcessorEditor> window (p.createEditor());
    auto* d = drawerOf (window.get());
    if (d == nullptr) { check (false, "room: the drawer"); return; }
    d->show (px::ui::Drawer::Room);
    for (float link : { -1.0f, 99.9f, 100.0f, 0.0f, 100.0f })
    {
        if (link >= 0.0f) set (p, "space.link", link);
        d->refresh();
        const bool linked = link < 0.0f || link >= 100.0f;
        int seen = 0;
        for (auto* c : d->controls (px::ui::Drawer::Room))
        {
            if (dynamic_cast<juce::Slider*> (c) == nullptr) continue;
            const juce::String n = c->getTitle();
            if (n.endsWith (" B"))
            {
                ++seen;
                check (c->isVisible() == ! linked && (linked || c->getAlpha() == 1.0f) && c->isEnabled(), n.toStdString() + " with link at " + std::to_string (link));
            }
            else if (n.endsWith (" A")) check (c->isVisible() && c->getAlpha() == 1.0f, n.toStdString() + " is always there, and never faint");
        }
        check (seen == 4, "room B has four controls");
    }
    ParalluxProcessor u;
    set (u, "space.link", 20.0f);
    std::unique_ptr<juce::AudioProcessorEditor> second (u.createEditor());
    if (auto* d2 = drawerOf (second.get()))
    {
        d2->show (px::ui::Drawer::Room);
        d2->refresh();
        auto* size = titled (d2, "Size B");
        check (size != nullptr && size->isVisible() && size->getAlpha() == 1.0f, "opened unlinked, room B is there and lit");
    }
}

// Left, centre and right; the delay and the shimmer: each control against the chain
// set the same way.
void sides()
{
    const Audio in = noise (2, 24000);
    auto through = [&] (const px::Params& q)
    {
        px::Chain c;
        c.prepare (48000.0, 256);
        c.setParams (q);
        c.snapSmoothers();
        Audio out = in;
        for (int i = 0; i < 24000; i += 256)
            c.process (out.getWritePointer (0) + i, out.getWritePointer (1) + i, std::size_t (std::min (256, 24000 - i)));
        return out;
    };
    struct Move { const char* id; float to; std::function<void (px::Params&)> change; };
    const std::vector<Move> moves {
        { "reverb.left",      12.5f,   [] (px::Params& q) { q.reverb.left = 0.125f; } },
        { "reverb.centre",    12.5f,   [] (px::Params& q) { q.reverb.centre = 0.125f; } },
        { "reverb.right",     12.5f,   [] (px::Params& q) { q.reverb.right = 0.125f; } },
        { "delay.left",       87.5f,   [] (px::Params& q) { q.echo.left = 0.875f; } },
        { "delay.centre",     87.5f,   [] (px::Params& q) { q.echo.centre = 0.875f; } },
        { "delay.right",      87.5f,   [] (px::Params& q) { q.echo.right = 0.875f; } },
        { "shimmer.left",     87.5f,   [] (px::Params& q) { q.halo.left = 0.875f; } },
        { "shimmer.centre",   87.5f,   [] (px::Params& q) { q.halo.centre = 0.875f; } },
        { "shimmer.right",    87.5f,   [] (px::Params& q) { q.halo.right = 0.875f; } },
        { "delay.time",       2.0f,    [] (px::Params& q) { q.delay.seconds = 0.125f; } },
        { "delay.feedback",   75.0f,   [] (px::Params& q) { q.delay.feedback = 0.75f; } },
        { "delay.pingpong",   25.0f,   [] (px::Params& q) { q.delay.pingpong = 0.25f; } },
        { "delay.tone",       2000.0f, [] (px::Params& q) { q.delay.tone = 2000.0f; } },
        { "delay.width",      170.0f,  [] (px::Params& q) { q.delay.width = 1.7f; } },
        { "delay.pan",        -55.0f,  [] (px::Params& q) { q.delay.pan = -0.55f; } },
        { "shimmer.amount",   90.0f,   [] (px::Params& q) { q.shimmer.amount = 0.9f; } },
        { "shimmer.interval", 1.0f,    [] (px::Params& q) { q.shimmer.interval = -5; } },
        { "shimmer.feedback", 80.0f,   [] (px::Params& q) { q.shimmer.feedback = 0.8f; } },
        { "shimmer.tone",     2000.0f, [] (px::Params& q) { q.shimmer.tone = 2000.0f; } } };
    // From a place where every one of them can be heard.
    const Values start { { "space.send.low", 100.0f }, { "space.send.mid", 100.0f }, { "space.send.high", 100.0f }, { "delay.left", 40.0f }, { "delay.centre", 40.0f },
                         { "delay.right", 40.0f }, { "shimmer.left", 40.0f }, { "shimmer.centre", 40.0f }, { "shimmer.right", 40.0f }, { "delay.time", 0.0f } };
    px::Params base;
    base.perBand = true;
    base.ceiling = juce::Decibels::decibelsToGain (-0.3f);
    base.send = base.sendLow = base.sendHigh = 1.0f;
    base.echo = base.halo = { 0.4f, 0.4f, 0.4f };
    base.delay.seconds = 0.0625f;
    const Audio was = through (base);
    for (const Move& m : moves)
    {
        ParalluxProcessor p;
        set (p, start);
        set (p, m.id, m.to);
        prepare (p, 2, 2, 256);
        const Audio got = play (p, in, 2, 256);
        auto q = base;
        m.change (q);
        const Audio want = through (q);
        check (largest (got, 0, want, 0) < 1e-6 && largest (got, 1, want, 1) < 1e-6, std::string (m.id) + " reaches the chain");
        check (largest (want, 0, was, 0) + largest (want, 1, was, 1) > 1e-3, std::string (m.id) + " can be heard there");
        // By itself, with nothing sent, it changes nothing, unless it is what the delay or the shimmer
        // gets: those are heard on their own (D-182).
        const bool own = m.id == std::string ("delay.left") || m.id == std::string ("delay.centre") || m.id == std::string ("delay.right")
                      || std::string (m.id) == "shimmer.left" || std::string (m.id) == "shimmer.centre" || std::string (m.id) == "shimmer.right";
        ParalluxProcessor alone;
        set (alone, m.id, m.to);
        prepare (alone, 2, 2, 256);
        const Audio one = play (alone, in, 2, 256);
        check ((largest (one, 0, in, 0) == 0.0 && largest (one, 1, in, 1) == 0.0) == ! own, std::string (m.id) + (own ? " by itself is heard" : " by itself nulls"));
    }

    // The time, every note, at every tempo and bar the host may have; and free.
    const char* names[13] { "1/32", "1/16 triplet", "1/16", "1/8 triplet", "1/16 dotted", "1/8", "1/4 triplet", "1/8 dotted", "1/4", "1/4 dotted", "1/2", "1 bar", "2 bars" };
    const double quarters[11] { 0.125, 1.0 / 6, 0.25, 1.0 / 3, 0.375, 0.5, 2.0 / 3, 0.75, 1, 1.5, 2 };
    for (double bpm : { 120.0, 87.0, 174.0 })
        for (auto [num, den] : { std::pair { 4, 4 }, { 3, 4 }, { 6, 8 } })
            for (int k = 0; k < 13; ++k)
            {
                ParalluxProcessor p;
                Head head;
                head.bpm = bpm;
                head.meter = juce::AudioPlayHead::TimeSignature { num, den };
                set (p, "delay.time", float (k));
                p.setPlayHead (&head);
                prepare (p, 2, 2, 256);
                (void) play (p, noise (2, 256), 2, 256);
                p.setPlayHead (nullptr);
                const double want = (k < 11 ? quarters[k] : (k - 10) * 4.0 * num / den) * 60.0 / bpm;
                check (std::fabs (p.settings().delay.seconds - want) < 1e-6 * want + 1e-7 && p.state().getParameter ("delay.time")->getCurrentValueAsText() == names[k],
                       std::string (names[k]) + " at " + std::to_string (bpm) + ", " + std::to_string (num) + "/" + std::to_string (den));
                set (p, { { "delay.sync", 0.0f }, { "delay.ms", 333.0f } });
                check (std::fabs (p.settings().delay.seconds - 0.333f) < 1e-6, "and free it is its milliseconds");
            }
    // A host with no tempo, and a new playback, are at 120.
    {
        ParalluxProcessor p;
        Head head;
        head.bpm = 90.0;
        p.setPlayHead (&head);
        prepare (p, 2, 2, 256);
        (void) play (p, noise (2, 256), 2, 256);
        check (std::fabs (p.settings().delay.seconds - 0.333333f) < 1e-5, "the host's tempo");
        p.setPlayHead (nullptr);
        (void) play (p, noise (2, 256), 2, 256);
        check (p.settings().delay.seconds == 0.25f, "none is 120");
        p.setPlayHead (&head);
        (void) play (p, noise (2, 256), 2, 256);
        p.setPlayHead (nullptr);
        p.prepareToPlay (48000.0, 256);
        check (p.settings().delay.seconds == 0.25f, "and so is a new playback until it says");
    }
    for (const auto* i : { &px::param::echoL, &px::param::echoC, &px::param::echoR, &px::param::haloL, &px::param::haloC, &px::param::haloR })
        check (juce::String (i->description).contains (i == &px::param::echoC || i == &px::param::haloC ? "All of a mono sound is this" : "A mono sound has none: use Centre"), std::string (i->name) + " says what a mono sound needs");
    // Every interval.
    {
        const int semis[6] { -12, -5, 5, 7, 12, 19 };
        const char* text[6] { "-12", "-5", "+5", "+7", "+12", "+19" };
        ParalluxProcessor p;
        for (int k = 0; k < 6; ++k)
        {
            set (p, "shimmer.interval", float (k));
            check (p.settings().shimmer.interval == semis[k] && p.state().getParameter ("shimmer.interval")->getCurrentValueAsText() == text[k], std::string ("the interval ") + text[k]);
        }
        check (juce::String (px::param::shimInterval.description).contains ("octave up, stays in harmony") && juce::String (px::param::shimInterval.description).contains ("cloud"),
               "its description says which are harmonious");
    }

    struct R { const char* id; float lo, hi; const char *low, *high; };
    for (const R r : { R { "delay.ms", 1, 2000, "1.0 ms", "2000.0 ms" }, { "delay.feedback", 0, 95, "0.0 %", "95.0 %" }, { "delay.pingpong", 0, 100, "0.0 %", "100.0 %" },
                       { "delay.tone", 1000, 20000, "1000 Hz", "20000 Hz" }, { "delay.width", 0, 200, "0.0 %", "200.0 %" }, { "delay.pan", -100, 100, "100.0 L", "100.0 R" },
                       { "shimmer.amount", 0, 100, "0.0 %", "100.0 %" }, { "shimmer.feedback", 0, 90, "0.0 %", "90.0 %" }, { "shimmer.tone", 1000, 16000, "1000 Hz", "16000 Hz" },
                       { "delay.time", 0, 12, "1/32", "2 bars" }, { "delay.sync", 0, 1, "Off", "On" }, { "shimmer.interval", 0, 5, "-12", "+19" },
                       { "reverb.left", 0, 100, "0.0 %", "100.0 %" }, { "reverb.centre", 0, 100, "0.0 %", "100.0 %" }, { "reverb.right", 0, 100, "0.0 %", "100.0 %" },
                       { "delay.left", 0, 100, "0.0 %", "100.0 %" }, { "delay.centre", 0, 100, "0.0 %", "100.0 %" }, { "delay.right", 0, 100, "0.0 %", "100.0 %" },
                       { "shimmer.left", 0, 100, "0.0 %", "100.0 %" }, { "shimmer.centre", 0, 100, "0.0 %", "100.0 %" }, { "shimmer.right", 0, 100, "0.0 %", "100.0 %" } })
    {
        ParalluxProcessor p;
        auto* q = p.state().getParameter (r.id);
        q->setValueNotifyingHost (0.0f);
        const bool low = get (p, r.id) == r.lo && q->getCurrentValueAsText() == r.low;
        q->setValueNotifyingHost (1.0f);
        check (low && get (p, r.id) == r.hi && q->getCurrentValueAsText() == r.high, std::string ("the range of ") + r.id);
        bool sits = true;
        for (int i = 0; i <= 1000; ++i)
        {
            q->setValueNotifyingHost (float (i) / 1000.0f);
            const float v = get (p, r.id);
            q->setValueNotifyingHost (q->getValue());
            sits = sits && get (p, r.id) == v;
        }
        check (sits, std::string ("does not drift: ") + r.id);
    }
    for (auto [id, middle] : { std::pair { "delay.ms", 250.0f }, { "delay.tone", 6000.0f }, { "shimmer.tone", 5000.0f } })
    {
        ParalluxProcessor p;
        p.state().getParameter (id)->setValueNotifyingHost (0.5f);
        check (std::fabs (get (p, id) - middle) < 0.01f * middle, std::string ("the middle of the knob: ") + id);
    }

    // The tail, for each alone: long enough, and only when it is used.
    for (int k : { 0, 1, 2 })
    {
        ParalluxProcessor p;
        set (p, { { "space.send.mid", 100.0f }, { "space.send.low", 100.0f }, { "space.send.high", 100.0f }, { "reverb.left", 0.0f }, { "reverb.centre", 0.0f }, { "reverb.right", 0.0f },
                  { "space.decay.a", 0.4f }, { "delay.sync", 0.0f }, { "delay.ms", 700.0f }, { "delay.feedback", 30.0f } });
        check (p.getTailLengthSeconds() == 0.0, "with all nine at 0 there is no tail");
        for (const char* s : { ".left", ".centre", ".right" })
        {
            const std::string id = std::string (k == 0 ? "reverb" : k == 1 ? "delay" : "shimmer") + s;
            set (p, id.c_str(), 1.0f);
            check (p.getTailLengthSeconds() > 0.5, "any of them has one: " + id);
            set (p, id.c_str(), 0.0f);
        }
        for (const char* s : { ".left", ".centre", ".right" }) set (p, (std::string (k == 0 ? "reverb" : k == 1 ? "delay" : "shimmer") + s).c_str(), 100.0f);
        prepare (p, 2, 2, 256);
        const double told = p.getTailLengthSeconds();
        Audio a = noise (2, int (48000 * (told + 2.0)) / 256 * 256);
        for (int c = 0; c < 2; ++c) for (int i = 4800; i < a.getNumSamples(); ++i) a.setSample (c, i, 0.0f);
        const Audio o = play (p, a, 2, 256);
        double left = 0.0;
        for (int i = 4800 + int (48000 * told); i < o.getNumSamples(); ++i) left = std::max ({ left, std::fabs (double (o.getSample (0, i))), std::fabs (double (o.getSample (1, i))) });
        check (left < 2e-6, "the tail told is long enough, " + std::to_string (k) + ": " + std::to_string (told) + " s, left " + std::to_string (left * 1e6) + "e-6");
    }
    {
        ParalluxProcessor p;
        set (p, { { "space.send.mid", 50.0f }, { "delay.centre", 50.0f }, { "delay.sync", 0.0f }, { "delay.ms", 2000.0f }, { "delay.feedback", 95.0f } });
        check (std::fabs (p.getTailLengthSeconds() - (2.0 * (1.0 + std::ceil (6.0 / -std::log10 (0.95))) + 0.1)) < 0.01, "a long feedback has a long one");
        set (p, "delay.feedback", 0.0f);
        check (p.getTailLengthSeconds() > 2.0 && p.getTailLengthSeconds() < 4.0, "and none, one echo");
    }
    // 2 bars at 40 bpm are 12 s, and are halved to 6.
    {
        ParalluxProcessor p;
        Head head;
        head.bpm = 40.0;
        set (p, { { "space.send.mid", 100.0f }, { "reverb.left", 0.0f }, { "reverb.centre", 0.0f }, { "reverb.right", 0.0f }, { "delay.centre", 100.0f }, { "delay.time", 12.0f }, { "delay.feedback", 0.0f } });
        p.setPlayHead (&head);
        prepare (p, 2, 2, 256);
        (void) play (p, noise (2, 256), 2, 256);
        p.setPlayHead (nullptr);
        check (std::fabs (p.getTailLengthSeconds() - 6.1) < 0.01, "a time too long is halved in the tail as well");
    }

    // Two exports alike, with all of it on.
    {
        ParalluxProcessor p;
        set (p, start);
        prepare (p, 2, 2, 256);
        const Audio first = play (p, in, 2, 256);
        p.releaseResources();
        p.prepareToPlay (48000.0, 256);
        const Audio second = play (p, in, 2, 256);
        check (largest (first, 0, second, 0) == 0.0 && largest (first, 1, second, 1) == 0.0, "two exports with all of it are identical");
    }
    // Every layout of channels.
    for (auto [ins, outs] : { std::pair { 1, 1 }, { 1, 2 }, { 2, 2 } })
    {
        ParalluxProcessor p;
        set (p, start);
        prepare (p, ins, outs, 256);
        const Audio a = play (p, noise (ins, 24000), outs, 256);
        bool finite = true;
        double most = 0;
        for (int c = 0; c < outs; ++c) for (int i = 0; i < 24000; ++i) { finite = finite && std::isfinite (a.getSample (c, i)); most = std::max (most, std::fabs (double (a.getSample (c, i)))); }
        check (finite && most < 1.0 && most > 0.1, std::to_string (ins) + " in, " + std::to_string (outs) + " out, with all of it");
    }
    // A version 6 project: as it was, but for what was chosen (D-65), and nothing new sent.
    {
        ParalluxProcessor p;
        set (p, { { "width.low", 30.0f }, { "dist.mid", 40.0f } });
        auto xml = juce::AudioProcessor::getXmlFromBinary (save (p).getData(), int (save (p).getSize()));
        xml->setAttribute ("stateVersion", 6);
        for (int i = xml->getNumChildElements(); --i >= 0;)
            if (const auto id = xml->getChildElement (i)->getStringAttribute ("id"); id.startsWith ("reverb.") || id.startsWith ("delay.") || id.startsWith ("shimmer.") || id.startsWith ("below.") || id.startsWith ("duck.") || id.startsWith ("trans.") || id.startsWith ("tex.") || id.startsWith ("axis.") || id.startsWith ("grain.") || id.startsWith ("env.") || id.startsWith ("eq.") || id == "out.parallel" || id == "macro.width" || id == "macro.depth" || id == "macro.shimtex" || id == "macro.shine" || id == "tone.bright")
                xml->removeChildElement (xml->getChildElement (i), true);
        check (xml->getNumChildElements() == 49, "a version 6 project has its 49 parameters");
        juce::MemoryBlock m;
        juce::AudioProcessor::copyXmlToBinary (*xml, m);
        ParalluxProcessor q;
        set (q, start);
        set (q, { { "reverb.left", 5.0f }, { "reverb.centre", 5.0f }, { "reverb.right", 5.0f } });
        load (q, m);
        bool as = get (q, "dist.mid") == 40.0f && get (q, "dist.air") == 100.0f;
        for (const char* id : { "reverb.left", "reverb.centre", "reverb.right" }) as = as && get (q, id) == 100.0f;
        for (const char* id : { "delay.left", "delay.centre", "delay.right", "shimmer.left", "shimmer.centre", "shimmer.right" }) as = as && get (q, id) == 0.0f;
        check (as, "a version 6 project sends nothing new, and keeps the rest");
    }

    // Of the two times, only the one in use is shown, in the same place (D-119).
    ParalluxProcessor p;
    std::unique_ptr<juce::AudioProcessorEditor> window (p.createEditor());
    auto* d = drawerOf (window.get());
    if (d == nullptr) { check (false, "sides: the drawer"); return; }
    d->show (px::ui::Drawer::Lcr);
    for (float sync : { -1.0f, 0.0f, 1.0f, 0.0f })
    {
        if (sync >= 0.0f) set (p, "delay.sync", sync);
        d->refresh();
        const bool on = sync != 0.0f;
        int seen = 0;
        for (auto* c : d->controls (px::ui::Drawer::Lcr))
        {
            const bool time = c->getTitle() == "Delay Time", free = c->getTitle() == "Delay Speed";
            if (! time && ! free) continue;
            ++seen;
            check (c->isVisible() == (time ? on : ! on) && c->isEnabled(), std::string (time ? "the note" : "the milliseconds") + " with sync " + std::to_string (sync));
        }
        check (seen == 2, "there are two times");
    }
    ParalluxProcessor u;
    set (u, "delay.sync", 0.0f);
    std::unique_ptr<juce::AudioProcessorEditor> second (u.createEditor());
    if (auto* d2 = drawerOf (second.get()))
    {
        d2->show (px::ui::Drawer::Lcr);
        d2->refresh();
        auto* speed = titled (d2, "Delay Speed");
        check (speed != nullptr && speed->isVisible() && speed->getAlpha() == 1.0f, "opened free, the milliseconds are there and lit");
    }
}

// Underground and Underwater: each control against the chain set the same way.
void below()
{
    const Audio in = noise (2, 24000);
    auto through = [&] (const px::Params& q)
    {
        px::Chain c;
        c.prepare (48000.0, 256);
        c.setParams (q);
        c.snapSmoothers();
        Audio out = in;
        for (int i = 0; i < 24000; i += 256)
            c.process (out.getWritePointer (0) + i, out.getWritePointer (1) + i, std::size_t (std::min (256, 24000 - i)));
        return out;
    };
    struct Move { const char* id; float to; std::function<void (px::Params&)> change; };
    const std::vector<Move> moves {
        { "below.amount", 35.0f, [] (px::Params& q) { q.below.amount = 0.35f; } },
        { "below.mode", 1.0f, [] (px::Params& q) { q.below.place = px::Place::Underwater; } },
        { "below.cutoff", -0.5f, [] (px::Params& q) { q.below.cutoff = -0.5f; } },
        { "below.slope", 1.0f, [] (px::Params& q) { q.below.slope = 1; } },
        { "below.reso", -5.0f, [] (px::Params& q) { q.below.reso = -0.05f; } },
        { "below.weight", -4.5f, [] (px::Params& q) { q.below.weight = -4.5f; } },
        { "below.weightFreq", 1.0f, [] (px::Params& q) { q.below.weightAt = 1; } },
        { "below.narrow", -50.0f, [] (px::Params& q) { q.below.narrow = -0.5f; } },
        { "below.comb", 25.0f, [] (px::Params& q) { q.below.ring = 0.25f; } },
        { "below.combTune", 1.0f, [] (px::Params& q) { q.below.ringAt = 1; } },
        { "below.warble", 75.0f, [] (px::Params& q) { q.below.warble = 0.75f; } },
        { "below.warbleRate", 2.0f, [] (px::Params& q) { q.below.warbleRate = 2; } },
        { "below.diffuse", 50.0f, [] (px::Params& q) { q.below.smear = 0.5f; } },
        { "below.room", 50.0f, [] (px::Params& q) { q.below.room = 0.5f; } },
        { "below.drive", 30.0f, [] (px::Params& q) { q.below.drive = 0.3f; } },
        { "below.edge", 25.0f, [] (px::Params& q) { q.below.edge = 0.25f; } },
        { "below.tone", -1.0f, [] (px::Params& q) { q.below.tone = -1; } },
        { "below.press", 50.0f, [] (px::Params& q) { q.below.press = 0.5f; } },
        { "below.wide", 50.0f, [] (px::Params& q) { q.below.wide = 0.5f; } },
        { "below.chorus", 50.0f, [] (px::Params& q) { q.below.chorus = 0.5f; } },
        { "below.chorusRate", 1.0f, [] (px::Params& q) { q.below.chorusRate = 1; } },
        { "below.vast", 50.0f, [] (px::Params& q) { q.below.vast = 0.5f; } },
        { "below.vastTime", 1.0f, [] (px::Params& q) { q.below.vastTime = 1; } },
        { "below.drift", 50.0f, [] (px::Params& q) { q.below.drift = 0.5f; } },
        { "below.driftRate", 1.0f, [] (px::Params& q) { q.below.driftRate = 1; } },
        { "below.soft", 50.0f, [] (px::Params& q) { q.below.soft = 0.5f; } },
        { "below.leak", 50.0f, [] (px::Params& q) { q.below.leak = 0.5f; } },
        { "below.breathe", 50.0f, [] (px::Params& q) { q.below.breathe = 0.5f; } },
        { "below.breatheRate", 2.0f, [] (px::Params& q) { q.below.breatheRate = 2; } },
        { "below.scoop", 100.0f, [] (px::Params& q) { q.below.scoop = 1; } },
    };
    for (bool water : { false, true })
    {
        // From a place where every one of them can be heard.
        Values start { { "below.amount", 80.0f }, { "below.mode", water ? 1.0f : 0.0f }, { "below.warble", 10.0f }, { "below.chorus", 10.0f }, { "below.vast", 10.0f }, { "below.drift", 10.0f } };
        px::Params base;
        base.perBand = true;
        base.ceiling = juce::Decibels::decibelsToGain (-0.3f);
        base.below.amount = 0.8f;
        base.below.warble = 0.1f;
        base.below.chorus = base.below.vast = base.below.drift = 0.1f;
        start.push_back ({ "below.breathe", 10.0f });
        start.push_back ({ "below.scoop", 0.0f });       // on in a new instance; here with the engine's own 0
        base.below.breathe = 0.1f;
        base.below.place = water ? px::Place::Underwater : px::Place::Underground;
        if (water) { start.push_back ({ "below.weight", 6.0f }); start.push_back ({ "below.drive", 50.0f }); base.below.weight = 6; base.below.drive = 0.5f; }
        const Audio was = through (base);
        for (const Move& m : moves)
        {
            const std::string at = std::string (m.id) + (water ? ", underwater," : ", underground,");
            ParalluxProcessor p;
            set (p, start);
            set (p, m.id, m.to);
            prepare (p, 2, 2, 256);
            const Audio got = play (p, in, 2, 256);
            auto q = base;
            m.change (q);
            const Audio want = through (q);
            check (largest (got, 0, want, 0) < 1e-6 && largest (got, 1, want, 1) < 1e-6, at + " reaches the chain");
            // Half a second of noise on Earth has no note that stands out: Scoop rightly leaves it.
            check ((water && std::string (m.id) == "below.mode") || (! water && std::string (m.id) == "below.scoop") || largest (want, 0, was, 0) + largest (want, 1, was, 1) > 1e-4, at + " can be heard there");
            if (std::string (m.id) == "below.amount") continue;
            // By itself, at Land, it changes nothing.
            ParalluxProcessor alone;
            set (alone, m.id, m.to);
            prepare (alone, 2, 2, 256);
            const Audio one = play (alone, in, 2, 256);
            check (largest (one, 0, in, 0) == 0.0 && largest (one, 1, in, 1) == 0.0, at + " by itself nulls");
        }
    }

    struct R { const char* id; float lo, hi; const char *low, *high; };
    for (const R r : { R { "below.amount", 0, 100, "0.0 %", "100.0 %" }, { "below.mode", 0, 1, "Underground", "Underwater" }, { "below.cutoff", -1, 6, "-1.00 oct", "+6.00 oct" },
                       { "below.slope", 0, 4, "Place's own", "48 dB" }, { "below.reso", -100, 100, "-100.0 %", "+100.0 %" }, { "below.weight", -12, 12, "-12.0 dB", "+12.0 dB" },
                       { "below.weightFreq", -0.4f, 2, "-0.40 oct", "+2.00 oct" }, { "below.narrow", -100, 100, "-100.0 %", "+100.0 %" }, { "below.comb", -100, 100, "-100.0 %", "+100.0 %" },
                       { "below.combTune", -2, 2, "-2.00 oct", "+2.00 oct" }, { "below.warble", -100, 100, "-100.0 %", "+100.0 %" }, { "below.warbleRate", -3, 4, "-3.00 oct", "+4.00 oct" },
                       { "below.diffuse", -100, 100, "-100.0 %", "+100.0 %" }, { "below.room", -100, 100, "-100.0 %", "+100.0 %" }, { "below.drive", -100, 100, "-100.0 %", "+100.0 %" },
                       { "below.edge", 0, 100, "0.0 %", "100.0 %" }, { "below.tone", -1.5f, 3, "-1.50 oct", "+3.00 oct" },
                       { "below.press", -100, 100, "-100.0 %", "+100.0 %" }, { "below.wide", -100, 100, "-100.0 %", "+100.0 %" }, { "below.chorus", -100, 100, "-100.0 %", "+100.0 %" }, { "below.chorusRate", -4, 1.4f, "-4.00 oct", "+1.40 oct" }, { "below.vast", -100, 100, "-100.0 %", "+100.0 %" }, { "below.vastTime", -2, 1.2f, "-2.00 oct", "+1.20 oct" }, { "below.drift", -100, 100, "-100.0 %", "+100.0 %" }, { "below.driftRate", -2, 2, "-2.00 oct", "+2.00 oct" },
                       { "below.soft", -100, 100, "-100.0 %", "+100.0 %" }, { "below.leak", -100, 100, "-100.0 %", "+100.0 %" }, { "below.breathe", -100, 100, "-100.0 %", "+100.0 %" }, { "below.breatheRate", -2.8f, 2.7f, "-2.80 oct", "+2.70 oct" } })
    {
        ParalluxProcessor p;
        auto* q = p.state().getParameter (r.id);
        q->setValueNotifyingHost (0.0f);
        const bool low = get (p, r.id) == r.lo && q->getCurrentValueAsText() == r.low;
        q->setValueNotifyingHost (1.0f);
        check (low && get (p, r.id) == r.hi && q->getCurrentValueAsText() == r.high, std::string ("the range of ") + r.id);
        bool sits = true;
        for (int i = 0; i <= 1000; ++i)
        {
            q->setValueNotifyingHost (float (i) / 1000.0f);
            const float v = get (p, r.id);
            q->setValueNotifyingHost (q->getValue());
            sits = sits && get (p, r.id) == v;
        }
        check (sits, std::string ("does not drift: ") + r.id);
        // What is added is nothing in the middle of the knob, and reads so.
        if (r.lo < 0)
        {
            q->setValueNotifyingHost (0.5f);
            const auto text = q->getCurrentValueAsText();
            check (get (p, r.id) == 0.0f && (text == "0 %" || text == "0 dB" || text == "0 oct"), std::string ("nothing is added in the middle of ") + r.id);
            check (q->getValueForText ("+0.2") > 0.5f && q->getValueForText ("-0.2") < 0.5f, std::string ("typed, more and less: ") + r.id);
        }
    }
    {
        ParalluxProcessor p;
        const char* names[5] { "Place's own", "12 dB", "24 dB", "36 dB", "48 dB" };
        for (int k = 0; k < 5; ++k)
        {
            set (p, "below.slope", float (k));
            check (p.settings().below.slope == k && p.state().getParameter ("below.slope")->getCurrentValueAsText() == names[k], std::string ("the slope ") + names[k]);
        }
    }

    // The tail: only when it is down, long enough for the longest ring, and over the room's.
    {
        ParalluxProcessor p;
        check (p.getTailLengthSeconds() == 0.0, "at Land there is no tail");
        set (p, { { "space.send.mid", 100.0f } });
        const double room = p.getTailLengthSeconds();
        set (p, "below.amount", 0.1f);
        check (p.getTailLengthSeconds() == room + 3.0, "below, the room's and its own");
        set (p, { { "space.send.mid", 0.0f }, { "below.amount", 100.0f } });
        check (p.getTailLengthSeconds() == 3.0, "and alone, its own");
        for (float mode : { 0.0f, 1.0f })
        {
            set (p, { { "below.mode", mode }, { "below.comb", 100.0f }, { "below.combTune", -2.0f }, { "below.room", 100.0f }, { "below.diffuse", 100.0f }, { "below.reso", 100.0f }, { "below.cutoff", -1.0f }, { "below.weight", 12.0f } });
            prepare (p, 2, 2, 256);
            const double told = p.getTailLengthSeconds();
            Audio a = noise (2, int (48000 * (told + 3.0)));
            for (int c = 0; c < 2; ++c) for (int i = 48000; i < a.getNumSamples(); ++i) a.setSample (c, i, 0.0f);
            const Audio o = play (p, a, 2, 256);
            double left = 0.0;
            for (int i = int (48000 * (told + 1.0)); i < o.getNumSamples(); ++i) left = std::max ({ left, std::fabs (double (o.getSample (0, i))), std::fabs (double (o.getSample (1, i))) });
            check (left < 2e-6, "the tail told is long enough: left " + std::to_string (left * 1e6) + "e-6");
        }
    }

    // Two exports alike, and every layout of channels.
    const Values start { { "below.amount", 100.0f }, { "below.mode", 1.0f }, { "below.drive", 50.0f }, { "space.send.mid", 100.0f } };
    {
        ParalluxProcessor p;
        set (p, start);
        prepare (p, 2, 2, 256);
        const Audio first = play (p, in, 2, 256);
        p.releaseResources();
        p.prepareToPlay (48000.0, 256);
        const Audio second = play (p, in, 2, 256);
        check (largest (first, 0, second, 0) == 0.0 && largest (first, 1, second, 1) == 0.0, "two exports from below are identical");
        check (p.getLatencySamples() == 0, "and there is no latency");
    }
    for (auto [ins, outs] : { std::pair { 1, 1 }, { 1, 2 }, { 2, 2 } })
    {
        ParalluxProcessor p;
        set (p, start);
        prepare (p, ins, outs, 256);
        const Audio a = play (p, noise (ins, 24000), outs, 256);
        bool finite = true;
        double most = 0;
        for (int c = 0; c < outs; ++c) for (int i = 0; i < 24000; ++i) { finite = finite && std::isfinite (a.getSample (c, i)); most = std::max (most, std::fabs (double (a.getSample (c, i)))); }
        check (finite && most < 1.0 && most > 0.001, std::to_string (ins) + " in, " + std::to_string (outs) + " out, from below");
    }
    // A version 7 project is at Land, whatever was there before it was opened.
    {
        ParalluxProcessor p;
        set (p, { { "width.low", 30.0f }, { "delay.left", 40.0f } });
        auto xml = juce::AudioProcessor::getXmlFromBinary (save (p).getData(), int (save (p).getSize()));
        xml->setAttribute ("stateVersion", 7);
        for (int i = xml->getNumChildElements(); --i >= 0;)
            if (const auto id = xml->getChildElement (i)->getStringAttribute ("id"); id.startsWith ("below.") || id.startsWith ("duck.") || id.startsWith ("trans.") || id.startsWith ("tex.") || id.startsWith ("axis.") || id.startsWith ("grain.") || id.startsWith ("env.") || id.startsWith ("eq.") || id == "out.parallel" || id == "macro.width" || id == "macro.depth" || id == "macro.shimtex" || id == "macro.shine" || id == "tone.bright")
                xml->removeChildElement (xml->getChildElement (i), true);
        check (xml->getNumChildElements() == 70, "a version 7 project has its 70 parameters");
        juce::MemoryBlock m;
        juce::AudioProcessor::copyXmlToBinary (*xml, m);
        ParalluxProcessor q;
        set (q, start);
        load (q, m);
        check (get (q, "below.amount") == 0.0f && get (q, "delay.left") == 40.0f && get (q, "width.low") == 30.0f, "a version 7 project is at Land, and keeps the rest");
    }
    // What is added, says so; and the two that need saying.
    for (const auto* i : { &px::param::belowReso, &px::param::belowWeight, &px::param::belowNarrow, &px::param::belowRing, &px::param::belowWarble, &px::param::belowSmear, &px::param::belowRoom, &px::param::belowDrive,
                           &px::param::belowPress, &px::param::belowWide, &px::param::belowChorus, &px::param::belowVast, &px::param::belowDrift,
                           &px::param::belowSoft, &px::param::belowLeak, &px::param::belowBreathe })
        check (juce::String (i->description).startsWith ("Added to"), std::string (i->name) + " says it is added");
    check (juce::String (px::param::belowDrive.description).contains ("Underwater has none") && juce::String (px::param::belowSlope.description).contains ("48 dB in both"), "the drive and the slope say what the places have");
}

// Pictures for the website (D-144): test_plugin --shots folder. The window at twice its size, in
// an off-screen window so its pictures move, playing a made-up chord with a soft beat (never the
// test-audio files, which are private), in every zone and on every page of the drawer.
int shots (const char* folder)
{
    const juce::File dir = juce::File::getCurrentWorkingDirectory().getChildFile (folder);
    dir.createDirectory();
    px::ui::setWelcomeSeen (true, false);
    ParalluxProcessor p;
    prepare (p, 2, 2, 512);
    std::unique_ptr<juce::AudioProcessorEditor> e (p.createEditor());
    auto* ed = dynamic_cast<ParalluxEditor*> (e.get());
    auto* c = ed->frontPanel();
    e->setTopLeftPosition (-6000, -6000);
    e->addToDesktop (0);
    e->setVisible (true);
    px::ui::World* world = nullptr;
    for (auto* k : c->getChildren()) if (auto* w = dynamic_cast<px::ui::World*> (k)) world = w;
    // A minor-seventh chord, nearly mono (what Parallux is for), and a soft knock twice a second.
    double t = 0.0;
    juce::Random knock (7);
    auto sound = [&] (int n)
    {
        Audio a (2, n);
        for (int i = 0; i < n; ++i, t += 1.0 / 48000.0)
        {
            const double beat = std::fmod (t, 0.5), hit = beat < 0.08 ? std::exp (-beat * 60.0) * (knock.nextFloat() * 2.0f - 1.0f) : 0.0;
            for (int ch = 0; ch < 2; ++ch)
            {
                double v = 0.0;
                for (double f : { 220.0, 261.63, 329.63, 392.0 })
                    v += std::sin (juce::MathConstants<double>::twoPi * f * t + ch * 0.05) * 0.06;
                a.setSample (ch, i, float (v * (0.8 + 0.2 * std::sin (t * 1.3)) + hit * 0.3));
            }
        }
        return a;
    };
    // Play and let the window draw for a while: its timers run, the world walks, the meters fill.
    auto live = [&] (double seconds)
    {
        for (double s = 0.0; s < seconds; s += 0.04)
        {
            (void) play (p, sound (1920), 2, 512);
            if (world != nullptr) world->advance();
            juce::Thread::sleep (8);
            juce::Timer::callPendingTimersSynchronously();
        }
    };
    auto shot = [&] (const juce::String& name)
    {
        const auto out = dir.getChildFile (name + ".png");
        out.deleteFile();
        juce::FileOutputStream st (out);
        juce::PNGImageFormat().writeImageToStream (e->createComponentSnapshot (e->getLocalBounds(), true, 2.0f), st);
        std::printf ("%s\n", out.getFullPathName().toRawUTF8());
    };
    auto preset = [&] (const char* name)
    {
        for (int i = 0; i < p.getNumPrograms(); ++i) if (p.getProgramName (i) == name) { p.setCurrentProgram (i); return; }
        std::printf ("no preset %s\n", name);
    };
    auto* console = dynamic_cast<px::ui::Console*> (c);
    // Each zone by the preset that stands in it, so the preset bar says where it is.
    struct Zone { const char* name; const char* preset; };
    int n = 1;
    for (auto z : { Zone { "land", "Init (Land)" }, Zone { "sky", "Above: Sky" }, Zone { "space", "Above: Space" }, Zone { "heaven", "Above: Heaven" },
                    Zone { "underground", "Below: Buried" }, Zone { "underworld", "Below: Deep and Dark" }, Zone { "underwater", "Below: Submerged" },
                    Zone { "deep-sea", "Below: Deep Sea" } })
    {
        preset (z.preset);
        live (2.5);
        shot (juce::String (n++).paddedLeft ('0', 2) + "-front-" + z.name);
    }
    // Standing on the crust over Hell, cracking (D-151); unnumbered, so the others keep their names.
    preset ("Below: Buried");
    set (p, "macro.axis", -67.0f);
    live (2.5);
    shot ("front-crust");
    // Out of the studio, up through its ceiling and down through its floor, rotting (D-178).
    preset ("Init (Land)");
    set (p, "macro.axis", 14.0f);
    live (2.5);
    shot ("front-ceiling");
    preset ("Init (Land)");
    live (1.0);
    set (p, "macro.axis", -28.0f);
    live (2.5);
    shot ("front-zombie");
    // The drawer's pages, each with a preset that sets it working.
    const char* tabs[] { "field", "room", "lcr", "texture", "grains", "envelopes", "below", "eq", "meters" };
    const char* with[] { "Studio: Mono to Stereo", "Studio: Small Room", "Above: Ping-Pong Echoes", "Above: Distant Soundscape",
                         "Above: Grain Halo", "Above: Circling Pan", "Below: Deep Sea", "Above: Sky", "Above: Space" };
    for (int pg = 0; pg < px::ui::Drawer::pages; ++pg)
    {
        preset (with[pg]);
        console->openDrawer (true);
        console->advancedDrawer().show (pg);
        live (3.0);
        shot (juce::String (n++).paddedLeft ('0', 2) + "-drawer-" + tabs[pg]);
    }
    console->openDrawer (false);
    preset ("Above: Heaven");
    live (1.0);
    console->showWelcome (true);
    live (0.3);
    shot (juce::String (n++).paddedLeft ('0', 2) + "-welcome");
    console->showWelcome (false);
    px::ui::setHighContrast (true, false);
    px::ui::colour::useHighContrast (true);
    console->openDrawer (true);
    console->advancedDrawer().show (px::ui::Drawer::Grains);
    preset ("Above: Grain Halo");
    live (2.0);
    shot (juce::String (n++).paddedLeft ('0', 2) + "-high-contrast");
    px::ui::setHighContrast (false, false);
    px::ui::colour::useHighContrast (false);
    console->openDrawer (false);
    e->removeFromDesktop();
    return 0;
}

// Input at +12 dBFS through both trims at +24 dB: +60 dBFS is the most the plugin may give, or
// 48 dB over a block's own input where that is more (a 3e38 passes Land as it came). Its own clamps
// are at 1e6, so a loop that ran away would be far over it.
constexpr double kSoakMost = 1000.0;

// The robustness pass (F-6b, D-148): what a host and a session can throw at the plugin, at random.
// Input of every kind, the odd NaN and infinity among it; every parameter moved at random, often;
// presets loaded, everything randomised, MIDI notes; blocks of any size up to the most it was told;
// the rate and the block size changed and prepared again. The output has to stay finite and bounded.
struct Soak { long long samples = 0, nonFinite = 0, moves = 0, over = 0; int blocks = 0, prepares = 0, programs = 0; double peak = 0.0; };

Soak soak (double seconds, juce::int64 seed)
{
    ParalluxProcessor p;
    juce::Random r (seed);
    const auto& params = p.getParameters();
    static constexpr double kRates[] { 44100.0, 48000.0, 88200.0, 96000.0, 192000.0 };
    static constexpr int kBlocks[] { 16, 32, 64, 128, 256, 512, 1024, 2048 };
    double rate = 48000.0;
    int most = 512;
    prepare (p, 2, 2, most, rate);
    Soak s;
    s.prepares = 1;

    enum Kind { silence, noise, sine, square, dc, clicks, hot, tiny, kinds };
    int kind = noise, left = 0;
    float amp = 0.3f;
    double hz = 220.0, phase = 0.0;
    const long long total = (long long) (seconds * 48000.0);
    Audio b (2, 2048);
    juce::MidiBuffer midi;
    bool noteOn = false;

    while (s.samples < total)
    {
        if (r.nextInt (3000) == 0)
        {
            // The host changes its mind: as a host does it, released and prepared again.
            rate = kRates[r.nextInt (5)];
            most = kBlocks[r.nextInt (8)];
            p.releaseResources();
            p.setRateAndBufferSizeDetails (rate, most);
            p.prepareToPlay (rate, most);
            ++s.prepares;
        }
        const int n = r.nextInt (4) == 0 ? 1 + r.nextInt (most) : most;

        if (--left <= 0)
        {
            kind = r.nextInt (int (kinds));
            amp = float (std::pow (10.0, -3.0 * r.nextDouble()));      // -60 to 0 dB
            hz = 20.0 * std::pow (1000.0, r.nextDouble());              // 20 Hz to 20 kHz
            left = 1 + r.nextInt (200);
        }
        for (int i = 0; i < n; ++i)
        {
            phase += hz / rate;
            if (phase >= 1.0) phase -= 1.0;
            for (int c = 0; c < 2; ++c)
            {
                float v = 0.0f;
                switch (kind)
                {
                    case noise:  v = amp * (2.0f * r.nextFloat() - 1.0f); break;
                    case sine:   v = amp * float (std::sin (6.283185307179586 * (phase + 0.25 * c))); break;
                    case square: v = phase < 0.5 ? 1.0f : -1.0f; break;
                    case dc:     v = c == 0 ? amp : -amp; break;
                    case clicks: v = r.nextInt (2000) == 0 ? (r.nextBool() ? 1.0f : -1.0f) : 0.0f; break;
                    case hot:    v = 4.0f * (2.0f * r.nextFloat() - 1.0f); break;
                    case tiny:   v = 1.0e-30f * (2.0f * r.nextFloat() - 1.0f); break;
                    default:     break;
                }
                b.setSample (c, i, v);
            }
        }
        if (r.nextInt (400) == 0)
        {
            // What a broken plugin before this one might send.
            static const float bad[] { std::numeric_limits<float>::quiet_NaN(), std::numeric_limits<float>::infinity(),
                                       -std::numeric_limits<float>::infinity(), 3.0e38f };
            b.setSample (r.nextInt (2), r.nextInt (n), bad[r.nextInt (4)]);
        }

        // Automation: a few controls most blocks; now and then all of them, or a preset.
        if (r.nextInt (3) == 0)
            for (int k = 1 + r.nextInt (4); k > 0; --k)
            {
                params[r.nextInt (params.size())]->setValueNotifyingHost (r.nextFloat());
                ++s.moves;
            }
        if (r.nextInt (50) == 0)
        {
            // The Axis slammed to an end, or to the middle.
            set (p, "macro.axis", float (100 * (r.nextInt (3) - 1)));
            ++s.moves;
        }
        if (r.nextInt (1500) == 0) { juce::Random q (r.nextInt64()); p.randomise (q); }
        if (r.nextInt (1500) == 0) { p.setCurrentProgram (r.nextInt (p.getNumPrograms())); ++s.programs; }

        midi.clear();
        if (r.nextInt (40) == 0)
        {
            midi.addEvent (noteOn ? juce::MidiMessage::noteOff (1, 60) : juce::MidiMessage::noteOn (1, 60, 0.8f), r.nextInt (n));
            noteOn = ! noteOn;
        }

        juce::AudioBuffer<float> view (b.getArrayOfWritePointers(), 2, n);
        double inPeak = 0.0;
        for (int c = 0; c < 2; ++c) for (int i = 0; i < n; ++i) inPeak = std::max (inPeak, double (std::fabs (view.getSample (c, i))));
        p.processBlock (view, midi);
        // At Land the input passes bit for bit (rule 7), a 3e38 with it: what the plugin may not do
        // is make more than both trims give the block's own input, or +60 dBFS, whichever is more.
        const double most = std::max (kSoakMost, 256.0 * inPeak);
        double outPeak = 0.0;
        for (int c = 0; c < 2; ++c)
            for (int i = 0; i < n; ++i)
            {
                const float v = view.getSample (c, i);
                if (! std::isfinite (v)) ++s.nonFinite;
                else outPeak = std::max (outPeak, double (std::fabs (v)));
            }
        if (outPeak > most) ++s.over;
        if (inPeak <= 4.0) s.peak = std::max (s.peak, outPeak);     // what it made from ordinary input
        s.samples += n;
        ++s.blocks;
    }
    return s;
}

void printSoak (const Soak& s, double seconds)
{
    std::printf ("soak: %.0f s of audio in %d blocks, %lld moves, %d presets, prepared %d times; "
                 "peak %.2f (%.1f dBFS) from input up to +12, %lld samples not finite, %lld blocks over the bound\n",
                 seconds, s.blocks, s.moves, s.programs, s.prepares, s.peak, 20.0 * std::log10 (s.peak + 1e-30), s.nonFinite, s.over);
}

// test_plugin --soak <minutes> [seed]: a long run, reported a minute of audio at a time.
int soakFor (double minutes, juce::int64 seed)
{
    int bad = 0;
    for (int m = 0; m < int (std::ceil (minutes)); ++m)
    {
        const Soak s = soak (60.0, seed + m);
        printSoak (s, 60.0);
        if (s.nonFinite > 0 || s.over > 0) ++bad;
    }
    std::printf (bad ? "\n%d minutes went wrong\n" : "\nall good\n", bad);
    return bad ? 1 : 0;
}

void robustness()
{
    for (juce::int64 seed : { 1, 2, 3 })
    {
        const double seconds = 40.0;
        const Soak s = soak (seconds, seed);
        printSoak (s, seconds);
        check (s.nonFinite == 0, "soak " + std::to_string (seed) + ": every sample out is a number");
        check (s.over == 0, "soak " + std::to_string (seed) + ": no block out is over +60 dBFS, or both trims' +48 dB on its own input");
        check (s.prepares > 1 && s.programs > 0, "soak " + std::to_string (seed) + ": the rate changed and presets loaded on the way");
    }
}


// test_plugin --day <hours> [seed] (F-6d, D-152): the plugin left running as in a session. Audio on
// its own thread in real time, 256-sample blocks of changing material with now and then a NaN; the
// real window open and drawing on the message thread, where, as a host and a person would, controls
// move, the Axis is slammed, presets load, the project is saved and reopened, A and B stored and
// recalled, the drawer's pages turned and the rate changed with the audio stopped. Every sample is
// checked, and the memory: what the process holds after the first ten minutes against what it holds
// at the end. Built with PX_ASAN, the sanitizer watches all of it. Reported every ten minutes.
std::size_t privateBytes()
{
   #if JUCE_WINDOWS
    PxMemoryCounters m {};
    m.cb = sizeof m;
    return K32GetProcessMemoryInfo (GetCurrentProcess(), &m, sizeof m) ? m.PrivateUsage : 0;
   #else
    return 0;
   #endif
}

int dayRun (double hours, juce::int64 seed)
{
    ParalluxProcessor p;
    prepare (p, 2, 2, 256, 48000.0);
    std::unique_ptr<juce::AudioProcessorEditor> e (p.createEditor());
    auto* console = dynamic_cast<px::ui::Console*> (dynamic_cast<ParalluxEditor*> (e.get())->frontPanel());
    e->setTopLeftPosition (-6000, -6000);
    e->addToDesktop (0);
    e->setVisible (true);

    std::atomic<bool> stop { false }, pause { false }, paused { false };
    std::atomic<long long> blocks { 0 }, nonFinite { 0 }, over { 0 };
    std::atomic<double> rate { 48000.0 };
    std::thread audio ([&]
    {
        juce::Random r (seed * 7919 + 1);
        Audio b (2, 256);
        juce::MidiBuffer midi;
        double phase = 0.0, hz = 110.0;
        float amp = 0.2f;
        int kind = 0, left = 0;
        auto next = std::chrono::steady_clock::now();
        while (! stop)
        {
            if (pause) { paused = true; std::this_thread::sleep_for (std::chrono::milliseconds (2)); next = std::chrono::steady_clock::now(); continue; }
            paused = false;
            if (--left <= 0) { kind = r.nextInt (4); amp = float (std::pow (10.0, -2.5 * r.nextDouble())); hz = 30.0 * std::pow (300.0, r.nextDouble()); left = 1 + r.nextInt (400); }
            const double sr = rate;
            for (int i = 0; i < 256; ++i)
            {
                phase += hz / sr; if (phase >= 1.0) phase -= 1.0;
                for (int c = 0; c < 2; ++c)
                    b.setSample (c, i, kind == 0 ? 0.0f : kind == 1 ? amp * (2.0f * r.nextFloat() - 1.0f)
                                                 : kind == 2 ? amp * float (std::sin (6.283185307179586 * (phase + 0.1 * c)))
                                                             : (r.nextInt (3000) == 0 ? 0.9f : 0.0f));
            }
            if (r.nextInt (5000) == 0) b.setSample (r.nextInt (2), r.nextInt (256), std::numeric_limits<float>::quiet_NaN());
            midi.clear();
            if (r.nextInt (200) == 0) midi.addEvent (juce::MidiMessage::noteOn (1, 60, 0.8f), r.nextInt (256));
            double inPeak = 0.0;
            for (int c = 0; c < 2; ++c) for (int i = 0; i < 256; ++i) if (px::isFinite (b.getSample (c, i))) inPeak = std::max (inPeak, double (std::fabs (b.getSample (c, i))));
            p.processBlock (b, midi);
            double outPeak = 0.0;
            for (int c = 0; c < 2; ++c)
                for (int i = 0; i < 256; ++i)
                {
                    const float v = b.getSample (c, i);
                    if (! px::isFinite (v)) ++nonFinite; else outPeak = std::max (outPeak, double (std::fabs (v)));
                }
            if (outPeak > std::max (kSoakMost, 256.0 * inPeak)) ++over;
            ++blocks;
            next += std::chrono::microseconds (juce::int64 (256.0 / sr * 1.0e6));
            std::this_thread::sleep_until (next);
        }
    });

    struct Life final : juce::Timer
    {
        std::function<void()> tick;
        void timerCallback() override { tick(); }
    } life;
    juce::Random r (seed);
    const auto start = std::chrono::steady_clock::now();
    auto minutes = [&] { return std::chrono::duration<double> (std::chrono::steady_clock::now() - start).count() / 60.0; };
    long long moves = 0, presets = 0, reopened = 0, slots = 0, pages = 0, prepares = 0;
    std::size_t memAt10 = 0;
    double lastReport = 0.0;
    int bad = 0;
    life.tick = [&]
    {
        // About ten things a second, of these kinds.
        const int k = r.nextInt (1000);
        if (k < 600) { auto& ps = p.getParameters(); ps[r.nextInt (ps.size())]->setValueNotifyingHost (r.nextFloat()); ++moves; }
        else if (k < 650) { set (p, "macro.axis", float (100 * (r.nextInt (3) - 1))); ++moves; }
        else if (k < 660) { p.setCurrentProgram (r.nextInt (p.getNumPrograms())); ++presets; }
        else if (k < 665) { juce::MemoryBlock m; p.getStateInformation (m); p.setStateInformation (m.getData(), int (m.getSize())); ++reopened; }
        else if (k < 675) { if (r.nextBool()) p.storeSlot (r.nextInt (2)); else p.recallSlot (r.nextInt (2)); ++slots; }
        else if (k < 690)
        {
            if (r.nextInt (4) == 0) console->openDrawer (false);
            else { console->openDrawer (true); console->advancedDrawer().show (r.nextInt (px::ui::Drawer::pages)); }
            ++pages;
        }
        else if (k < 691) { juce::Random q (r.nextInt64()); p.randomise (q); }
        else if (k < 692 && r.nextInt (10) == 0)
        {
            // The host's settings changed: audio stopped, prepared again, started.
            static constexpr double kRates[] { 44100.0, 48000.0, 96000.0 };
            pause = true;
            while (! paused) std::this_thread::sleep_for (std::chrono::milliseconds (1));
            const double sr = kRates[r.nextInt (3)];
            p.releaseResources();
            p.setRateAndBufferSizeDetails (sr, 256);
            p.prepareToPlay (sr, 256);
            rate = sr;
            pause = false;
            ++prepares;
        }
        const double m = minutes();
        if (memAt10 == 0 && m >= 10.0) memAt10 = privateBytes();
        if (m - lastReport >= 10.0 || m >= hours * 60.0)
        {
            lastReport = m;
            std::printf ("day: %6.1f min, %lld blocks (%.1f min of audio), %lld moves, %lld presets, %lld reopened, %lld A/B, %lld pages, "
                         "%lld prepares; %lld not finite, %lld over; %.1f MB held\n",
                         m, blocks.load(), double (blocks.load()) * 256.0 / 48000.0 / 60.0, moves, presets, reopened, slots, pages, prepares,
                         nonFinite.load(), over.load(), double (privateBytes()) / 1048576.0);
            std::fflush (stdout);
        }
        if (m >= hours * 60.0) { juce::MessageManager::getInstance()->stopDispatchLoop(); }
    };
    life.startTimer (100);
    juce::MessageManager::getInstance()->runDispatchLoop();
    life.stopTimer();
    stop = true;
    audio.join();
    e = nullptr;

    const std::size_t memEnd = privateBytes();
    const double grew = memAt10 > 0 ? (double (memEnd) - double (memAt10)) / 1048576.0 : 0.0;
    if (nonFinite > 0 || over > 0) ++bad;
    // A little growth is the allocator and the sanitizer settling; a leak a minute is not that.
    if (memAt10 > 0 && grew > 64.0) ++bad;
    std::printf ("\nday: %.2f hours, %lld blocks; %lld samples not finite, %lld blocks over the bound; held %.1f MB at ten minutes, %.1f MB at the end (%+.1f MB)\n%s\n",
                 hours, blocks.load(), nonFinite.load(), over.load(), double (memAt10) / 1048576.0, double (memEnd) / 1048576.0, grew,
                 bad ? "something went wrong" : "all good");
    return bad ? 1 : 0;
}
// The Axis slammed end to end, and swept faster than a hand can, where a click would be found
// (F-6b, D-148). Played a low tone, so that a step stands out; the measure is the second
// difference, which a step makes large and a smooth sound does not. Parked anywhere on the Axis the
// plugin makes its own; slammed, nothing may be over twice the largest of those.
double bend (const Audio& a, int from)
{
    double most = 0.0;
    for (int c = 0; c < 2; ++c)
        for (int i = std::max (from, 2); i < a.getNumSamples(); ++i)
            most = std::max (most, std::fabs (double (a.getSample (c, i)) - 2.0 * a.getSample (c, i - 1) + a.getSample (c, i - 2)));
    return most;
}

void axisSlam()
{
    const int block = 64, second = 48000;
    Audio in (2, 12 * second);
    for (int i = 0; i < in.getNumSamples(); ++i)
    {
        const double w = 6.283185307179586 * 110.0 * i / second;
        in.setSample (0, i, float (0.3 * std::sin (w)));
        in.setSample (1, i, float (0.3 * std::sin (w + 0.3)));
    }
    for (int place : { 0, 1 })
    {
        const char* name = place == 0 ? "Earth" : "Water";
        // Parked: the most the plugin bends the tone by itself, anywhere on the Axis.
        double parked = 0.0;
        for (float axis : { -100.0f, -66.0f, -33.0f, 0.0f, 33.0f, 66.0f, 100.0f })
        {
            ParalluxProcessor p;
            prepare (p, 2, 2, block);
            set (p, "below.mode", float (place));
            set (p, "macro.axis", axis);
            // The yardstick as it has always been: Soften makes the parked cloud three times smoother,
            // and would shrink the limit the slam is held to (D-184).
            set (p, "grain.soften", 0.0f);
            Audio part (2, 3 * second);
            for (int c = 0; c < 2; ++c) part.copyFrom (c, 0, in, c, 0, part.getNumSamples());
            parked = std::max (parked, bend (play (p, part, 2, block), second));
        }

        // Slammed: from end to end every quarter second, then swept end to end in a tenth of one,
        // by the host, between blocks.
        ParalluxProcessor p;
        prepare (p, 2, 2, block);
        set (p, "below.mode", float (place));
        Audio out (2, in.getNumSamples());
        juce::MidiBuffer midi;
        for (int pos = 0; pos < in.getNumSamples(); pos += block)
        {
            const double t = double (pos) / second;
            float axis = 0.0f;
            if (t < 6.0) axis = int (t * 4.0) % 2 == 0 ? -100.0f : 100.0f;
            else { const double u = std::fmod ((t - 6.0) * 5.0, 2.0); axis = float (u < 1.0 ? -100.0 + 200.0 * u : 300.0 - 200.0 * u); }
            set (p, "macro.axis", axis);
            Audio b (2, block);
            for (int c = 0; c < 2; ++c) b.copyFrom (c, 0, in, c, pos, block);
            p.processBlock (b, midi);
            for (int c = 0; c < 2; ++c) out.copyFrom (c, pos, b, c, 0, block);
        }
        const double slammed = bend (out, second / 2);
        std::printf ("axis slam, %s: second difference parked %.4f, slammed %.4f (%.2f times)\n", name, parked, slammed, slammed / parked);
        check (slammed <= 2.0 * parked, std::string ("the Axis slammed end to end does not click, ") + name);
        bool finite = true;
        for (int c = 0; c < 2; ++c) for (int i = 0; i < out.getNumSamples(); ++i) finite = finite && std::isfinite (out.getSample (c, i));
        check (finite, std::string ("and every sample of it is a number, ") + name);
    }
}

// CPU of every factory preset through the whole plugin, 48 kHz, 64-sample blocks (D-147):
// test_plugin --cpu. Noise in, after a second to settle; the best of three runs of 10 seconds.
int presetCpu()
{
    ParalluxProcessor p;
    const Audio in = noise (2, 48000 * 10);
    std::printf ("%-32s %8s\n", "48 kHz, 64 samples", "% core");
    double worst = 0.0;
    std::string worstName;
    for (int i = 0; i < p.getNumPrograms(); ++i)
    {
        p.setCurrentProgram (i);
        prepare (p, 2, 2, 64);
        (void) play (p, noise (2, 48000), 2, 64);
        double best = 1e99;
        for (int rep = 0; rep < 3; ++rep)
        {
            const auto t0 = std::chrono::steady_clock::now();
            (void) play (p, in, 2, 64);
            best = std::min (best, std::chrono::duration<double> (std::chrono::steady_clock::now() - t0).count());
        }
        const double share = 100.0 * best / 10.0;
        if (share > worst) { worst = share; worstName = p.getProgramName (i).toStdString(); }
        std::printf ("%-32s %8.2f\n", p.getProgramName (i).toRawUTF8(), share);
    }
    std::printf ("worst: %s, %.2f%%\n", worstName.c_str(), worst);
    return 0;
}

// The factory presets (D-78).
// F-4 (D-137): every factory preset on real material, for tuning them, run by hand:
// test_plugin --presets a.wav b.wav ... Per preset and file, the level against the input (the
// sum of both sides' power), and the worst peak and the worst mono loss (the fold against the
// stereo, beyond what the input's own fold loses) over all the files.
int presetAudit (int count, char** files)
{
    struct Source { std::string name; Audio audio; double rate; };
    std::vector<Source> sources;
    for (int f = 0; f < count; ++f)
    {
        // The render tool's reader (a mono file comes back on both sides).
        wav::Audio w;
        if (auto err = wav::load (files[f], w); ! err.empty()) { std::printf ("cannot read %s: %s\n", files[f], err.c_str()); return 1; }
        // The first 20 seconds.
        const int n = int (std::min<std::size_t> (w.left.size(), std::size_t (w.sampleRate * 20)));
        Audio a (2, n);
        for (int i = 0; i < n; ++i) { a.setSample (0, i, w.left[size_t (i)]); a.setSample (1, i, w.right[size_t (i)]); }
        sources.push_back ({ juce::File (juce::String (files[f])).getFileNameWithoutExtension().substring (0, 8).toStdString(), std::move (a), w.sampleRate });
    }
    auto power = [] (const Audio& a, double& l, double& r, double& lr, float& peak)
    {
        l = r = lr = 0.0; peak = 0.0f;
        for (int i = 0; i < a.getNumSamples(); ++i)
        {
            const double x = a.getSample (0, i), y = a.getSample (1, i);
            l += x * x; r += y * y; lr += x * y;
            peak = std::max ({ peak, std::abs (float (x)), std::abs (float (y)) });
        }
    };
    std::printf ("%-32s", "level dB against the input");
    for (auto& s : sources) std::printf (" %8s", s.name.c_str());
    std::printf ("   peak dBFS  mono loss dB\n");
    ParalluxProcessor p;
    for (int i = 0; i < p.getNumPrograms(); ++i)
    {
        std::printf ("%-32s", p.getProgramName (i).toRawUTF8());
        float worstPeak = 0.0f;
        double worstLoss = 0.0;
        for (auto& s : sources)
        {
            p.setCurrentProgram (i);
            p.setRateAndBufferSizeDetails (s.rate, 512);     // stereo in and out, as a new instance is
            p.prepareToPlay (s.rate, 512);
            const Audio out = play (p, s.audio, 2, 512);
            double il, ir, ilr, ol, orr, olr; float ip, op;
            power (s.audio, il, ir, ilr, ip);
            power (out, ol, orr, olr, op);
            const double level = 10.0 * std::log10 (std::max (ol + orr, 1e-30) / std::max (il + ir, 1e-30));
            const double loss = 10.0 * std::log10 (std::max (0.5 * (ol + orr + 2 * olr), 1e-30) / std::max (ol + orr, 1e-30))
                              - 10.0 * std::log10 (std::max (0.5 * (il + ir + 2 * ilr), 1e-30) / std::max (il + ir, 1e-30));
            std::printf (" %+8.1f", level);
            worstPeak = std::max (worstPeak, op);
            worstLoss = std::min (worstLoss, loss);
        }
        std::printf ("   %+8.1f  %+8.1f\n", 20.0 * std::log10 (std::max (double (worstPeak), 1e-9)), worstLoss);
    }
    return 0;
}

void presets()
{
    ParalluxProcessor p;
    check (p.getNumPrograms() == px::presets::kCount && p.getNumPrograms() >= 20, "there are " + std::to_string (p.getNumPrograms()) + " presets");
    std::vector<std::string> names;
    for (int i = 0; i < p.getNumPrograms(); ++i) names.push_back (p.getProgramName (i).toStdString());
    auto sorted = names; std::sort (sorted.begin(), sorted.end());
    check (std::adjacent_find (sorted.begin(), sorted.end()) == sorted.end() && std::none_of (names.begin(), names.end(), [] (auto& n) { return n.empty(); }), "each has a name of its own");
    check (p.getProgramName (-1).isEmpty() && p.getProgramName (p.getNumPrograms()).isEmpty(), "and there is none outside them");
    // John's three groups (D-138), each started at its own end of the Axis.
    for (const char* group : { "Studio: ", "Above: ", "Below: " })
        check (std::count_if (names.begin(), names.end(), [group] (auto& n) { return n.rfind (group, 0) == 0; }) >= 1, std::string ("there are presets for ") + group);
    for (int i = 1; i < px::presets::kCount; ++i)
    {
        double axis = 0;
        for (const auto& v : px::presets::kAll[i].values) if (std::string (v.first) == "macro.axis") axis = v.second;
        const std::string n = names[std::size_t (i)];
        const bool fits = n.rfind ("Studio: ", 0) == 0 ? axis == 0 : n.rfind ("Above: ", 0) == 0 ? axis >= 33 : n.rfind ("Below: ", 0) == 0 && axis <= -33;
        check (fits, n + ": in its group and at its end of the Axis (" + std::to_string (axis) + ")");
    }
    const Audio in = noise (2, 48000 * 3);
    for (int i = 0; i < p.getNumPrograms(); ++i)
    {
        const std::string name = names[std::size_t (i)];
        ParalluxProcessor q;
        // From somewhere else first: every control it does not list goes back to its default.
        set (q, { { "width.mid", 37.0f }, { "space.send.mid", 61.0f }, { "below.amount", 44.0f }, { "macro.axis", 21.0f } });
        q.setCurrentProgram (i);
        check (q.getCurrentProgram() == i, name + ": it is the one chosen");
        bool as = true, moved = false;
        for (auto* r : q.getParameters())
            if (auto* w = dynamic_cast<juce::AudioProcessorParameterWithID*> (r))
            {
                const auto* listed = std::find_if (px::presets::kAll[i].values.begin(), px::presets::kAll[i].values.end(), [w] (auto& v) { return w->paramID == v.first; });
                auto* ranged = dynamic_cast<juce::RangedAudioParameter*> (r);
                // Without Scoop and Soften unless it names them, but for Init (D-184, D-185).
                if (listed == px::presets::kAll[i].values.end() && i > 0 && (w->paramID == "below.scoop" || w->paramID == "grain.soften")) as = as && r->getValue() == 0.0f;
                else if (listed == px::presets::kAll[i].values.end()) as = as && r->getValue() == ranged->getDefaultValue();
                else
                {
                    const float got = get (q, listed->first), want = float (listed->second), step = ranged->getNormalisableRange().interval;
                    as = as && std::fabs (got - want) <= std::max (step, 1e-4f * std::fabs (want)) + 1e-6f;
                    moved = moved || r->getValue() != ranged->getDefaultValue();
                }
            }
        check (as, name + ": what it sets is set, as written, and the rest is as new");
        check (i == 0 || moved, name + ": it changes something");
        {
            const std::string d = px::presets::kAll[i].description;
            check (d.size() >= 20 && d.size() <= 100 && d.back() == '.' && d.find ('\n') == std::string::npos,
                   name + ": one line, 20 to 100 characters, saying what it sounds like");
            for (int j = 0; j < i; ++j) check (d != px::presets::kAll[j].description, name + ": its description is its own");
        }
        for (const auto& v : px::presets::kAll[i].values) check (q.state().getParameter (v.first) != nullptr, name + ": " + v.first + " is a control");
        // What it sounds like: whole, bounded, not silent, and as loud as the input within reason.
        prepare (q, 2, 2, 256);
        const Audio out = play (q, in, 2, 256);
        double most = 0, e = 0, ein = 0; bool finite = true;
        for (int c = 0; c < 2; ++c) for (int k = 48000; k < out.getNumSamples(); ++k) { const double v = out.getSample (c, k); finite = finite && std::isfinite (v); most = std::max (most, std::fabs (v)); e += v * v; ein += double (in.getSample (c, k)) * in.getSample (c, k); }
        const double level = 10 * std::log10 (e / ein);
        check (finite && most <= 0.9661 && most > 0.001, name + ": bounded and heard (peak " + std::to_string (most) + ")");
        // Not silent and not exploding: on white noise, which below and far away take most of (D-78).
        check (level > -40 && level < 6, name + ": " + std::to_string (level) + " dB against white noise in");
        if (i == 0) check (largest (out, 0, in, 0) == 0.0 && largest (out, 1, in, 1) == 0.0, "Init is the input, to the bit");
        // Saved and opened, it is the same.
        ParalluxProcessor r; load (r, save (q));
        bool same = true; for (const char* id : kIds) same = same && get (r, id) == get (q, id);
        check (same, name + ": saved and opened, the same");
    }
    p.setCurrentProgram (-3); p.setCurrentProgram (999);
    check (p.getCurrentProgram() == 0, "a preset that is not there changes nothing");
}

// Readable Text (Stage F-5c, D-146): small text bigger, tracking cut, nothing lighter than
// semibold; off, every font exactly as asked; the window takes it at once.
void readable (const char* picture)
{
    using px::ui::plex;
    const auto offSmall = plex (8.0f, 500, 1.0f), offBig = plex (16.0f, 700, 0.0f);
   #if JUCE_WINDOWS
    // It starts on where Windows' own text size is over 100%: read from where Windows keeps it, and as
    // the number it is kept as (D-180). The value read here is the test's own, gone again after.
    {
        const juce::String folder ("HKEY_CURRENT_USER\\Software\\ParalluxTest"), key = folder + "\\TextScaleFactor";
        check (juce::StringArray::fromTokens (px::ui::kTextScaleKey, "\\", "").joinIntoString ("/") == "HKEY_CURRENT_USER/Software/Microsoft/Accessibility/TextScaleFactor",
               "Windows' text size is looked for where Windows keeps it");
        check (! px::ui::textScaleIsBigger (key), "with no text size set, Readable Text starts off");
        juce::WindowsRegistry::setValue (key, juce::uint32 (100));
        check (! px::ui::textScaleIsBigger (key), "at 100% too");
        juce::WindowsRegistry::setValue (key, juce::uint32 (150));
        check (px::ui::textScaleIsBigger (key), "and at 150% it starts on");
        juce::WindowsRegistry::deleteValue (key);
        juce::WindowsRegistry::deleteKey (folder);
    }
   #endif
    px::ui::setReadableText (true, false);
    const auto onSmall = plex (8.0f, 500, 1.0f), onBig = plex (16.0f, 700, 0.0f);
    check (onSmall.getHeight() >= plex (10.5f, 600, 0.0f).getHeight() - 1e-3f && onSmall.getHeight() > offSmall.getHeight() * 1.25f,
           "Readable Text: 8 px text is drawn at 10.5 px");
    check (onSmall.getExtraKerningFactor() < offSmall.getExtraKerningFactor() * 0.25f, "with its wide letter spacing cut");
    check (onSmall.getTypefacePtr() != nullptr && onSmall.getTypefacePtr() == plex (10.5f, 600).getTypefacePtr(), "and no lighter than semibold");
    check (onBig.getHeight() == offBig.getHeight() && onBig.getTypefacePtr() == offBig.getTypefacePtr(), "big text stays the size it is");
    // A label as wide as before or nearly: the layout does not move for it.
    const juce::String label ("REACH BACK: THE LAST SECOND");
    const float before = juce::GlyphArrangement::getStringWidth (offSmall, label), after = juce::GlyphArrangement::getStringWidth (onSmall, label);
    check (after <= before * 1.2f, "and a small label no more than a fifth wider (" + std::to_string (before) + " to " + std::to_string (after) + " px)");
    px::ui::setReadableText (false, false);
    check (plex (8.0f, 500, 1.0f) == offSmall, "off, every font as asked");
    {
        ParalluxProcessor p;
        std::unique_ptr<juce::AudioProcessorEditor> e (p.createEditor());
        const auto off = e->createComponentSnapshot (e->getLocalBounds());
        px::ui::setReadableText (true, false);
        e->repaint();
        const auto on = e->createComponentSnapshot (e->getLocalBounds());
        int differ = 0;
        for (int y = 0; y < off.getHeight(); y += 2) for (int x = 0; x < off.getWidth(); x += 2) differ += on.getPixelAt (x, y) != off.getPixelAt (x, y) ? 1 : 0;
        check (differ > 500, "the window takes it at once, the cached shell included (" + std::to_string (differ) + " points differ)");
        if (picture != nullptr)
            if (auto* c = dynamic_cast<px::ui::Console*> (dynamic_cast<ParalluxEditor*> (e.get())->frontPanel()))
            {
                const juce::File base = juce::File::getCurrentWorkingDirectory().getChildFile (picture);
                auto write = [&] (const juce::File& f) { f.deleteFile(); juce::FileOutputStream st (f); juce::PNGImageFormat().writeImageToStream (e->createComponentSnapshot (e->getLocalBounds()), st); };
                write (base);
                c->openDrawer (true);
                for (int pg = 0; pg < px::ui::Drawer::pages; ++pg)
                {
                    c->advancedDrawer().show (pg);
                    write (base.getSiblingFile (base.getFileNameWithoutExtension() + "-" + juce::String (pg + 1) + ".png"));
                }
                c->openDrawer (false);
            }
        px::ui::setReadableText (false, false);
    }
}

// High Contrast (Stage F-5b, D-143): every text colour at least 7:1 against the dark it is read on
// (WCAG's AAA for text), 4.5:1 on the shell's lightest plastic; off, every colour as it was.
void contrast (const char* picture)
{
    namespace K = px::ui::colour;
    auto lum = [] (juce::Colour c)
    {
        auto ch = [] (juce::uint8 v) { const double x = v / 255.0; return x <= 0.04045 ? x / 12.92 : std::pow ((x + 0.055) / 1.055, 2.4); };
        return 0.2126 * ch (c.getRed()) + 0.7152 * ch (c.getGreen()) + 0.0722 * ch (c.getBlue());
    };
    auto ratio = [&] (juce::Colour a, juce::Colour b) { const double x = lum (a), y = lum (b); return (std::max (x, y) + 0.05) / (std::min (x, y) + 0.05); };
    const std::vector<std::pair<const char*, juce::Colour*>> text { { "ink", &K::ink }, { "inkSoft", &K::inkSoft }, { "mist", &K::mist }, { "label", &K::label },
        { "faint", &K::faint }, { "pale", &K::pale }, { "muted", &K::muted }, { "boxSoft", &K::boxSoft }, { "tag", &K::tag }, { "bright", &K::bright } };
    std::vector<juce::Colour> before;
    for (auto& t : text) before.push_back (*t.second);
    const float dimBefore = K::dimmed;
    K::useHighContrast (true);
    double worstDark = 99, worstShell = 99;
    std::string worst;
    for (auto& [name, c] : text)
    {
        for (juce::Colour back : { juce::Colours::black, K::body2, K::bezel0, juce::Colour (0xff0b0b0e) })
            if (ratio (*c, back) < worstDark) { worstDark = ratio (*c, back); worst = name; }
        worstShell = std::min (worstShell, ratio (*c, K::body0));
    }
    check (worstDark >= 7.0, "High Contrast: every text colour 7:1 or more on the dark (worst " + worst + ", " + std::to_string (worstDark) + ")");
    check (worstShell >= 4.5, "and 4.5:1 or more on the shell's lightest grey (" + std::to_string (worstShell) + ")");
    check (K::dimmed >= 0.6f, "and an idle control is less dim");
    // The worst as drawn now, for the record: what High Contrast is for.
    double worstNow = 99;
    K::useHighContrast (false);
    for (auto& t : text) worstNow = std::min (worstNow, ratio (*t.second, K::body2));
    bool same = K::dimmed == dimBefore;
    for (size_t i = 0; i < text.size(); ++i) same = same && *text[i].second == before[i];
    check (same, "off, every colour is as it was (the faintest is " + std::to_string (worstNow) + ":1 as drawn)");
    // Chosen from the menu, the window takes it at once, the cached shell included.
    {
        ParalluxProcessor p;
        std::unique_ptr<juce::AudioProcessorEditor> e (p.createEditor());
        px::ui::setHighContrast (true, false);
        K::useHighContrast (true);
        const auto on = e->createComponentSnapshot (e->getLocalBounds());
        px::ui::setHighContrast (false, false);
        K::useHighContrast (false);
        const auto off = e->createComponentSnapshot (e->getLocalBounds());
        int differ = 0;
        for (int y = 0; y < off.getHeight(); y += 2) for (int x = 0; x < off.getWidth(); x += 2) differ += on.getPixelAt (x, y) != off.getPixelAt (x, y) ? 1 : 0;
        check (differ > 500, "the window is drawn lighter with it on (" + std::to_string (differ) + " points differ)");
    }
    {
        ParalluxProcessor p;
        px::ui::setHighContrast (true, false);
        std::unique_ptr<juce::AudioProcessorEditor> e (p.createEditor());
        check (K::label.getBrightness() > 0.9f, "a window opened with it on starts lighter");
        if (picture != nullptr)
            if (auto* c = dynamic_cast<px::ui::Console*> (dynamic_cast<ParalluxEditor*> (e.get())->frontPanel()))
            {
                c->openDrawer (true);
                c->advancedDrawer().show (px::ui::Drawer::Grains);
                const auto out = juce::File::getCurrentWorkingDirectory().getChildFile (picture);
                out.deleteFile();
                juce::FileOutputStream st (out);
                juce::PNGImageFormat().writeImageToStream (e->createComponentSnapshot (e->getLocalBounds()), st);
            }
        e.reset();
        px::ui::setHighContrast (false, false);
        K::useHighContrast (false);
    }
}

// The keyboard (Stage F-5a, D-142): every control the mouse can change, Tab reaches, on the front
// panel and on every page of the drawer.
void keyboard (const char* picture)
{
    ParalluxProcessor p;
    std::unique_ptr<juce::AudioProcessorEditor> e (p.createEditor());
    auto* c = dynamic_cast<px::ui::Console*> (dynamic_cast<ParalluxEditor*> (e.get())->frontPanel());
    if (c == nullptr) { check (false, "keyboard: a front panel"); return; }
    std::vector<std::pair<std::string, juce::Component*>> all;
    for (auto* k : c->getChildren())
        if (k->getDescription().isNotEmpty() && k->isVisible()) all.push_back ({ "front", k });
    auto& d = c->advancedDrawer();
    for (int page = 0; page < px::ui::Drawer::pages; ++page)
        for (auto* k : d.controls (page)) all.push_back ({ "page " + std::to_string (page), k });
    for (auto* t : d.tabs()) all.push_back ({ "tabs", t });
    all.push_back ({ "drawer", &d.closeButton() });
    // Displays that only show something are not controls; a picture with handles in it is reached
    // through its handles.
    auto display = [] (juce::Component* k)
    {
        return dynamic_cast<px::ui::World*> (k) != nullptr || dynamic_cast<px::ui::Grille*> (k) != nullptr || dynamic_cast<px::ui::GuardLight*> (k) != nullptr
            || dynamic_cast<px::ui::RoomView*> (k) != nullptr || dynamic_cast<px::ui::TextureView*> (k) != nullptr || dynamic_cast<px::ui::GrainCloud*> (k) != nullptr
            || dynamic_cast<px::ui::LcrView*> (k) != nullptr || dynamic_cast<px::ui::Goniometer*> (k) != nullptr || dynamic_cast<px::ui::WidthBars*> (k) != nullptr
            || dynamic_cast<HitLight*> (k) != nullptr;
    };
    std::function<bool (juce::Component*)> reached = [&] (juce::Component* k)
    {
        if (k->getWantsKeyboardFocus()) return true;
        for (auto* in : k->getChildren()) if (reached (in)) return true;
        return false;
    };
    int controls = 0;
    std::string missed;
    for (auto& [where, k] : all)
        if (! display (k))
        {
            ++controls;
            if (! reached (k)) missed += " " + where + ": " + k->getTitle().toStdString() + ";";
        }
    check (missed.empty(), "Tab reaches every control, " + std::to_string (controls) + " of them" + (missed.empty() ? std::string() : ", but not:" + missed));

    // The keys a dial answers to.
    auto dial = [&] (const char* id) -> juce::Slider*
    {
        for (auto* k : c->getChildren()) if (k->getComponentID() == id) return dynamic_cast<juce::Slider*> (k);
        return nullptr;
    };
    auto key = [] (juce::Component* k, int code, juce::ModifierKeys m = {}) { return k->keyPressed (juce::KeyPress (code, m, 0)); };
    if (auto* g = dial ("grain.mix"))
    {
        const float from = get (p, "grain.mix");
        check (key (g, juce::KeyPress::upKey) && get (p, "grain.mix") > from, "up turns a dial up");
        const float one = get (p, "grain.mix");
        key (g, juce::KeyPress::pageUpKey);
        check (get (p, "grain.mix") - one >= 5.0f * (one - from) - 1e-3f, "Page Up turns it further");
        key (g, juce::KeyPress::endKey);
        check (get (p, "grain.mix") == 100.0f, "End takes it to its top");
        key (g, juce::KeyPress::downKey);
        check (get (p, "grain.mix") < 100.0f, "down turns it down");
        key (g, juce::KeyPress::deleteKey);
        check (get (p, "grain.mix") == 0.0f, "Delete puts it back to its default, as a double-click does");
        check (! key (g, 'q'), "and other keys are left to the host");
    }
    else check (false, "keyboard: the Grains dial");
    if (auto* a = dial ("macro.axis"))
    {
        key (a, juce::KeyPress::upKey);
        check (get (p, "macro.axis") > 0.0f, "up moves the Axis up");
        key (a, juce::KeyPress::homeKey);
        check (get (p, "macro.axis") == -100.0f, "Home takes it to the bottom");
        key (a, juce::KeyPress::deleteKey);
        check (get (p, "macro.axis") == 0.0f, "Delete takes it back to Land");
    }
    else check (false, "keyboard: the Axis");
    for (auto* k : c->getChildren())
        if (auto* lcd = dynamic_cast<px::ui::CorrelationLcd*> (k))
        {
            key (lcd, juce::KeyPress::spaceKey);
            check (lcd->isHeld() && p.monoHolding(), "Space on the correlation meter holds the mono check");
            key (lcd, juce::KeyPress::spaceKey);
            check (! lcd->isHeld() && ! p.monoHolding(), "and again lets it go");
        }

    // Escape, and the ring.
    auto* ed = e.get();
    c->openDrawer (true);
    check (ed->keyPressed (juce::KeyPress (juce::KeyPress::escapeKey)) && ! c->drawerOpen(), "Escape closes the drawer");
    check (! ed->keyPressed (juce::KeyPress (juce::KeyPress::escapeKey)), "and with nothing open, Escape is the host's");
    auto* g = dial ("grain.mix");
    c->showFocus (g);
    check (g != nullptr && c->focusRing().contains (g->getBounds()) && c->focusRing().getWidth() <= g->getWidth() + 10, "the ring goes round what has the keyboard");
    if (picture != nullptr)
    {
        const auto out = juce::File::getCurrentWorkingDirectory().getChildFile (picture);
        out.deleteFile();
        juce::FileOutputStream st (out);
        juce::PNGImageFormat().writeImageToStream (ed->createComponentSnapshot (ed->getLocalBounds()), st);
    }
    c->openDrawer (true);
    auto& dr = c->advancedDrawer();
    dr.show (px::ui::Drawer::Field);
    juce::Component* inside = nullptr;
    for (auto* k : dr.controls (px::ui::Drawer::Field)) if (dynamic_cast<px::ui::Dial*> (k) != nullptr && k->isShowing()) { inside = k; break; }
    if (inside != nullptr)
    {
        c->showFocus (inside);
        const auto there = c->getLocalArea (inside, inside->getLocalBounds());
        check (c->focusRing().contains (there) && c->focusRing().getWidth() <= there.getWidth() + 10, "and round a dial in the drawer, drawn bigger as the drawer is");
    }
    c->openDrawer (false);
    c->showFocus (nullptr);
    check (c->focusRing().isEmpty(), "and is gone when nothing has it");
}

// The welcome (D-141): open the first time, the Axis in three sentences and how to check width;
// Got It closes it for good, the presets menu brings it back, and ADVANCED closes it.

void feedbackForm (const char* picture)
{
    // The beta's feedback form (Stage G, D-158): it opens over the screen, each control named and
    // described, and writes an email to Buff Terrier Audio with what the tester said and the setup.
    // Write Email and Open Gmail are not pressed here: they would open the email program or browser.
    ParalluxProcessor p;
    p.setRateAndBufferSizeDetails (48000.0, 256);     // as a host does before it prepares
    p.prepareToPlay (48000.0, 256);
    std::unique_ptr<juce::AudioProcessorEditor> e (p.createEditor());
    auto* c = dynamic_cast<px::ui::Console*> (dynamic_cast<ParalluxEditor*> (e.get())->frontPanel());
    if (c == nullptr) { check (false, "the front panel is there for the feedback form"); return; }
    c->showFeedback (true);
    auto* f = c->feedbackPanel();
    check (f != nullptr && f->isVisible() && ! c->screen().isVisible(), "Send Feedback opens the form over the screen");
    if (f == nullptr) return;
    {
        const auto h = f->createAccessibilityHandler();
        check (h != nullptr && h->getRole() == juce::AccessibilityRole::dialogWindow && f->getTitle() == "Send Feedback", "a screen reader reads it as a dialogue");
    }
    bool named = true;
    for (juce::Component* k : std::initializer_list<juce::Component*> { &f->kindBox(), &f->setupBox(), &f->words(), &f->emailButton(), &f->gmailButton(), &f->copyButton(), &f->reportsButton(), &f->closeButton() })
    {
        const auto h = k->createAccessibilityHandler();
        named = named && k->getTitle().isNotEmpty() && k->getDescription().isNotEmpty() && h != nullptr && k->isVisible() && ! k->getBounds().isEmpty()
                && f->getLocalBounds().contains (k->getBounds());
    }
    check (named, "every control in it has its title, description and handler, and lies inside it");

    // The testers' checklist (D-187), on a file of the test's own.
    {
        using M = px::checklist::Mark;
        auto& l = f->checklist();
        check (! f->listing() && ! l.isVisible() && f->checklistTab().getButtonText().endsWith ("/" + juce::String (px::checklist::kCount)), "the form first; the checklist a tab, with how far");
        std::set<std::string> ids;
        bool worded = true, both = false, every = false;
        for (const auto& it : px::checklist::kItems)
        {
            ids.insert (it.id);
            worded = worded && std::strlen (it.title) <= 24 && std::strlen (it.how) >= 20 && std::strlen (it.how) <= 140;
            every = every || it.everyBeta; both = both || ! it.everyBeta;
        }
        check (int (ids.size()) == px::checklist::kCount && worded && every && both, "each checkpoint its own id, a short title and a line on what to do; every beta's and this one's");
        f->showList (true);
        check (f->listing() && l.isVisible() && ! f->words().isVisible() && ! f->kindBox().isVisible(), "the Checklist tab shows it in place of the form");
        bool named = true;
        for (int i = 0; i < px::checklist::kCount; ++i)
            for (M m : { M::works, M::problem, M::skipped })
            {
                auto& b = l.button (i, m);
                named = named && b.getTitle().startsWith (px::checklist::kItems[i].title) && b.getDescription().isNotEmpty() && static_cast<juce::Component&> (b).createAccessibilityHandler() != nullptr;
            }
        for (juce::Component* k : std::initializer_list<juce::Component*> { &l, &f->formTab(), &f->checklistTab() })
            named = named && k->getTitle().isNotEmpty() && k->getDescription().isNotEmpty() && k->createAccessibilityHandler() != nullptr;
        check (named && f->getLocalBounds().contains (l.getBounds()), "each mark a button named for its checkpoint, described; the list inside the form");
        if (picture != nullptr)
        {
            auto shot = e->createComponentSnapshot (e->getLocalBounds(), true, 2.0f);
            juce::FileOutputStream out (juce::File::getCurrentWorkingDirectory().getChildFile ("checklist.png"));
            out.setPosition (0); out.truncate();
            juce::PNGImageFormat().writeImageToStream (shot, out);
        }
        l.button (0, M::works).onClick();
        l.button (4, M::skipped).onClick();
        check (l.mark (0) == M::works && l.mark (4) == M::skipped && l.tried() == 2 && f->checklistTab().getButtonText().contains ("2/"), "a mark is set, and counted");
        l.button (4, M::skipped).onClick();
        check (l.mark (4) == M::none && l.tried() == 1, "pressed again, cleared");
        f->words().setText ("");
        f->kindBox().setSelectedId (0);
        l.button (2, M::problem).onClick();
        const juce::String head = juce::String ("Checklist, ") + px::checklist::kItems[2].title + ": ";
        check (! f->listing() && f->words().isVisible() && f->words().getText() == head && f->kindBox().getSelectedId() == 1,
               "Problem takes the tester to the form, the checkpoint named, a bug chosen");
        {
            ::Checklist again;
            check (again.mark (0) == M::works && again.mark (2) == M::problem && again.tried() == 2, "the marks are kept on the computer");
        }
        const auto m = f->message();
        check (m.contains ("Checklist: 2 of " + juce::String (px::checklist::kCount) + " tried") && m.contains (juce::String ("Problem: ") + px::checklist::kItems[2].title)
                   && m.contains (juce::String ("Works: ") + px::checklist::kItems[0].title) && m.contains ("Not yet: "), "the email says how far, and each mark");
        l.setMark (0, M::none); l.setMark (2, M::none);
        f->kindBox().setSelectedId (0);
    }
    f->kindBox().setSelectedId (1);
    f->setupBox().setSelectedId (2);
    check (f->message().contains ("Checklist: 0 of "), "with nothing marked, the email says so");
    f->words().setText ("The Axis jumped at -70 & the sound clicked.\nTwice, 50% of the time.");
    const auto m = f->message();
    check (m.contains ("Kind: A bug or crash") && m.contains ("Listening on: Headphones") && m.contains ("The Axis jumped at -70"), "the email says what the tester chose and wrote");
    check (m.contains ("Parallux " + px::crashlog::label()) && m.contains ("Playing at 48000 Hz, blocks up to 256") && m.contains ("Preset: ") && m.contains ("System: " + juce::SystemStats::getOperatingSystemName())
               && m.contains ("Crash reports on this computer"), "and the build, rate, block, preset, system and crash reports");
    const auto link = f->link();
    const auto subjectAs = ("Parallux " + px::crashlog::label()).replace (" ", "%20");      // whichever beta this is
    check (link.startsWith ("mailto:buffterrieraudio@gmail.com?subject=" + subjectAs + "%3A%20A%20bug%20or%20crash&body=Kind%3A%20"),
           "Write Email addresses it to buffterrieraudio@gmail.com, with a subject");
    const auto body = link.fromFirstOccurrenceOf ("&body=", false, false);
    check (body.contains ("-70%20%26%20the%20sound%20clicked.%0D%0ATwice%2C%2050%25") && ! body.containsAnyOf (" \n\r&#?"),
           "the body is escaped whole, lines CR LF");
    check (juce::URL::removeEscapeChars (body).replace ("\r\n", "\n") == m, "and reads back as written");
    const auto gmail = f->gmailLink();
    check (gmail.startsWith ("https://mail.google.com/mail/?view=cm&fs=1&to=buffterrieraudio@gmail.com&su=" + subjectAs + "%3A%20A%20bug%20or%20crash&body=")
               && gmail.fromFirstOccurrenceOf ("&body=", false, false) == body, "Open Gmail gets the same subject and words (D-173)");
    std::printf ("  (email links here go to: %s)\n", ::Feedback::emailProgram().toRawUTF8());
    check (::Feedback::isBrowser ("C:\\Program Files\\Google\\Chrome\\Application\\chrome.exe") && ::Feedback::isBrowser ("C:\\x\\MSEdge.EXE")
               && ! ::Feedback::isBrowser ("C:\\x\\OUTLOOK.EXE") && ! ::Feedback::isBrowser ("C:\\Chrome\\thunderbird.exe") && ! ::Feedback::isBrowser ({}),
           "a web browser is told from an email program");
    const auto typed = f->words().getText();
    for (const auto& word : { juce::String ("a"), juce::String ("it clicked, then "), juce::String (juce::CharPointer_UTF8 ("\xc3\xa9\xe2\x80\x99 ")) })
    {
        f->words().setText (juce::String::repeatedString (word, 5000 / word.length()));
        bool cut = true;
        for (const auto& l : { f->link(), f->gmailLink() })
        {
            const auto t = juce::URL::removeEscapeChars (l.fromFirstOccurrenceOf ("&body=", false, false));
            cut = cut && l.length() < 2000 && l.length() > 1800 && t.contains ("Cut short here") && t.contains ("Playing at 48000 Hz") && t.contains ("Crash reports");
        }
        check (cut && f->message().contains (f->words().getText().trim()), "a long story is cut short in the links, the setup is not, and the copy is whole");
    }
    f->words().setText (typed);
    if (picture != nullptr)
    {
        auto shot = e->createComponentSnapshot (e->getLocalBounds(), true, 2.0f);
        juce::File (juce::File::getCurrentWorkingDirectory().getChildFile (picture)).deleteFile();
        juce::FileOutputStream out (juce::File::getCurrentWorkingDirectory().getChildFile (picture));
        juce::PNGImageFormat().writeImageToStream (shot, out);
    }
    f->closeButton().onClick();       // as a click does (triggerClick would itself wait in the queue)
    juce::MessageManager::callAsync ([] { juce::MessageManager::getInstance()->stopDispatchLoop(); });     // after the close it queued
    juce::MessageManager::getInstance()->runDispatchLoop();
    check (c->feedbackPanel() == nullptr && c->screen().isVisible(), "Close shuts it and the screen is back");
    c->showFeedback (true);
    check (c->feedbackPanel() != nullptr && c->feedbackPanel()->words().getText() == typed && ! c->screen().isVisible(), "opened again, what was typed is still there (D-173)");
    check (c->escape() && c->feedbackPanel() == nullptr && c->screen().isVisible(), "and Escape closes it");
}
// Scoop and the grains' Soften (D-184): on in a new instance, 0 in all that was made before.
void calmed (const char* picture)
{
    auto both = [] (ParalluxProcessor& p, float s, float g) { return std::fabs (get (p, "below.scoop") - s) < 0.06f && std::fabs (get (p, "grain.soften") - g) < 0.06f; };
    {
        ParalluxProcessor p;
        check (both (p, 97, 40) && std::fabs (p.settings().below.scoop - 0.97f) < 1e-3f && std::fabs (p.settings().grain.soften - 0.4f) < 1e-3f, "a new instance has Scoop at 97% and Soften at 40%");
        juce::MemoryBlock now;
        set (p, { { "below.scoop", 30.0f }, { "grain.soften", 80.0f } });
        p.storeSlot (0);
        p.getStateInformation (now);
        auto xml = juce::AudioProcessor::getXmlFromBinary (now.getData(), int (now.getSize()));
        ParalluxProcessor q;
        load (q, now);
        check (both (q, 30, 80), "saved with the project, and back");
        // As a project of the beta that is out has it: no word of either, in it or its slot.
        std::function<void (juce::XmlElement&)> strip = [&] (juce::XmlElement& x)
        {
            for (int i = x.getNumChildElements(); --i >= 0;)
            {
                auto* c = x.getChildElement (i);
                const auto id = c->getStringAttribute ("id");
                if (id == "below.scoop" || id == "grain.soften") x.removeChildElement (c, true); else strip (*c);
            }
        };
        strip (*xml);
        xml->setAttribute ("stateVersion", 19);
        juce::MemoryBlock old;
        juce::AudioProcessor::copyXmlToBinary (*xml, old);
        ParalluxProcessor r;
        load (r, old);
        check (both (r, 0, 0), "a project from before has neither");
        set (r, "below.scoop", 50.0f);
        r.recallSlot (0);
        check (both (r, 0, 0), "nor its slot");
        r.land();
        check (both (r, 97, 40), "Land is a new start, with both");
        r.setCurrentProgram (0);
        check (both (r, 97, 40), "and so is Init");
        for (int i = 1; i < px::presets::kCount; ++i)
        {
            // John (D-185): both in the Below presets, Soften wherever grains are played, neither elsewhere.
            r.setCurrentProgram (i);
            const bool below = juce::String (px::presets::kAll[i].name).startsWith ("Below:");
            const bool grains = r.settings().onAxis().grain.mix > 0.0f;
            check (both (r, below ? 97.0f : 0.0f, below || grains ? 40.0f : 0.0f),
                   std::string (px::presets::kAll[i].name) + (below ? " has Scoop and Soften" : grains ? " plays grains, and has Soften" : " has neither"));
        }
    }
    {
        // Down in Deep Sea the marks show the note it calms, and the page draws them.
        ParalluxProcessor p;
        prepare (p, 2, 2, 512);
        set (p, { { "macro.axis", -100.0f }, { "below.mode", 1.0f } });
        std::unique_ptr<juce::AudioProcessorEditor> e (p.createEditor());
        auto* d = drawerOf (e.get());
        dynamic_cast<ParalluxEditor*> (e.get())->frontPanel()->openDrawer (true);
        d->show (px::ui::Drawer::Below);
        bool seen = false;
        double phase[3] {};
        const double notes[12][3] { { 110, 0, 0 }, { 130.8, 0, 0 }, { 146.8, 0, 0 }, { 164.8, 0, 0 }, { 196, 0, 0 }, { 220, 0, 0 }, { 246.9, 0, 0 }, { 293.7, 0, 0 }, { 329.6, 0, 0 }, { 277.2, 0, 0 }, { 277.2, 0, 0 }, { 277.2, 0, 0 } };
        for (const auto& n : notes)
        {
            Audio a (2, 48000);
            for (int i = 0; i < 48000; ++i) { phase[0] += 6.283185307 * n[0] / 48000; const float v = float (0.1 * std::sin (phase[0])); a.setSample (0, i, v); a.setSample (1, i, v); }
            (void) play (p, a, 2, 512);
        }
        for (int k = 0; k < px::Scoop::kDips; ++k) seen = seen || (std::fabs (p.scooped (k).hz - 277.2) < 2 && p.scooped (k).db > 3);
        check (seen, "in Deep Sea it shows C#4 turned down");
        auto shot = [&] (const char* name)
        {
            if (picture == nullptr) return;
            const auto out = juce::File::getCurrentWorkingDirectory().getChildFile (name);
            out.deleteFile();
            juce::FileOutputStream st (out);
            juce::PNGImageFormat().writeImageToStream (e->createComponentSnapshot (e->getLocalBounds()), st);
        };
        d->refresh(); shot ("calm-below.png");
        set (p, { { "macro.axis", 0.0f }, { "grain.mix", 80.0f } });
        d->show (px::ui::Drawer::Grains); d->refresh(); shot ("calm-grains.png");
        for (const auto& [page, id] : { std::pair<int, const char*> { px::ui::Drawer::Below, "below.scoop" }, { px::ui::Drawer::Grains, "grain.soften" } })
        {
            bool there = false;
            for (auto* c : d->controls (page)) there = there || c->getComponentID() == id;
            check (there, std::string ("there is a dial ") + id);
        }
    }
}

// Any knob of the delay, the shimmer, the reverb and the room is heard when turned by hand (D-182);
// nothing saved before sounds any different; the pictures say when there is nothing to hear and why.
void knobsHeard (const char* picture)
{
    const Audio in = noise (2, 24000);
    auto quiet = [&] (ParalluxProcessor& p) { p.prepareToPlay (48000.0, 512); const Audio out = play (p, in, 2, 512); bool same = true;
        for (int ch = 0; ch < 2; ++ch) for (int i = 0; i < 24000; ++i) same = same && out.getSample (ch, i) == in.getSample (ch, i);
        return same; };
    using K = juce::KeyPress;
    struct Case { int page; const char* id; };
    const Case all[] { { 2, "delay.left" }, { 2, "delay.centre" }, { 2, "delay.right" }, { 2, "delay.time" }, { 2, "delay.feedback" }, { 2, "delay.pingpong" },
                       { 2, "delay.tone" }, { 2, "delay.width" }, { 2, "delay.pan" }, { 2, "shimmer.left" }, { 2, "shimmer.centre" }, { 2, "shimmer.right" },
                       { 2, "shimmer.amount" }, { 2, "shimmer.feedback" }, { 2, "shimmer.tone" }, { 2, "reverb.left" }, { 2, "space.send.mid.all" },
                       { 1, "space.size.a" }, { 1, "space.decay.a" }, { 1, "space.damp.a" }, { 1, "space.predelay.a" }, { 1, "space.link" }, { 1, "space.pan" },
                       { 1, "space.width" }, { 1, "space.mix" }, { 1, "dist.horizon" }, { 1, "space.send.mid.all" } };
    for (const auto& k : all)
    {
        ParalluxProcessor p;
        prepare (p, 2, 2, 512);
        std::unique_ptr<juce::AudioProcessorEditor> e (p.createEditor());
        auto* d = drawerOf (e.get());
        d->show (k.page);
        px::ui::Dial* dial = nullptr;
        for (auto* c : d->controls (k.page)) if (c->getComponentID() == k.id) dial = dynamic_cast<px::ui::Dial*> (c);
        if (dial == nullptr) { check (false, std::string ("there is a dial ") + k.id); continue; }
        const bool before = quiet (p);
        for (int n = 0; n < 2; ++n) dial->keyPressed (K (dial->getValue() >= dial->getMaximum() ? K::pageDownKey : K::pageUpKey));
        check (before && ! quiet (p), std::string ("silent until it is turned, and then heard: ") + k.id);
    }
    {
        // Not by anything but a hand.
        ParalluxProcessor p;
        prepare (p, 2, 2, 512);
        set (p, { { "delay.feedback", 80.0f }, { "space.size.a", 90.0f }, { "shimmer.amount", 90.0f } });
        check (get (p, "delay.centre") == 0.0f && get (p, "space.send.mid") == 0.0f && quiet (p), "automation of the same controls brings nothing up");
        p.wake ("space.size.a");
        check (get (p, "space.send.low") == 30.0f && get (p, "space.send.mid") == 30.0f && get (p, "space.send.high") == 30.0f && get (p, "delay.centre") == 0.0f, "a room knob brings the three Sends to 30%, and no delay");
        set (p, "space.send.mid", 5.0f);
        p.wake ("space.size.a");
        check (get (p, "space.send.mid") == 5.0f, "and leaves a Send that is up alone");
        p.wake ("delay.time");
        check (get (p, "delay.left") == 30.0f && get (p, "delay.centre") == 30.0f && get (p, "space.send.mid") == 5.0f, "a delay knob brings the Delay to 30%, and no more reverb");
    }
    {
        // The grains' own sends (D-190).
        ParalluxProcessor p;
        prepare (p, 2, 2, 512);
        set (p, "grain.delay", 60.0f);
        check (quiet (p) && get (p, "grain.mix") == 0.0f && p.getTailLengthSeconds() == 0.0, "the grains sent to the delay with no grains: the sound itself");
        p.wake ("grain.delay");
        check (get (p, "grain.mix") == 30.0f && get (p, "delay.centre") == 0.0f && p.settings().echoOfGrains() && ! p.settings().echoOfRow() && ! quiet (p), "turned by hand, it brings the grains to 30%, and not the Delay row");
        p.wake ("delay.time");
        check (get (p, "delay.centre") == 0.0f, "with the grains echoing, a delay knob is heard already and brings up nothing");
        p.wake ("shimmer.tone");
        check (get (p, "shimmer.centre") == 30.0f, "and a shimmer knob, not heard yet, brings the Shimmer up");
        set (p, { { "reverb.left", 0.0f }, { "reverb.centre", 0.0f }, { "reverb.right", 0.0f }, { "grain.mix", 45.0f }, { "grain.room", 50.0f } });
        p.wake ("grain.room");
        check (get (p, "reverb.centre") == 30.0f && get (p, "grain.mix") == 45.0f, "Grain Room brings the reverb up where there is none, and leaves the grains as they are");
        ParalluxProcessor r;
        prepare (r, 2, 2, 512);
        set (r, { { "grain.mix", 50.0f }, { "grain.room", 50.0f } });
        check (r.getTailLengthSeconds() > 1.0, "grains in the room have a tail for the host");
        set (r, { { "grain.mix", 0.0f }, { "macro.axis", -50.0f } });
        r.wake ("grain.delay");
        check (get (r, "grain.mix") == 0.0f, "below Land, where the set grains are gone, the Mix is left alone");
    }
    {
        // Saved before: no word of it, so as it was, to the bit.
        ParalluxProcessor p;
        prepare (p, 2, 2, 512);
        set (p, { { "delay.centre", 80.0f }, { "shimmer.centre", 50.0f } });
        check (! quiet (p) && p.effectsFree(), "in a new instance a Delay turned up is heard");
        juce::MemoryBlock now;
        p.getStateInformation (now);
        auto xml = juce::AudioProcessor::getXmlFromBinary (now.getData(), int (now.getSize()));
        check (xml->hasAttribute ("effectsFree"), "it is saved with the project");
        ParalluxProcessor again;
        prepare (again, 2, 2, 512);
        again.setStateInformation (now.getData(), int (now.getSize()));
        check (again.effectsFree() && ! quiet (again), "and comes back");
        xml->removeAttribute ("effectsFree");
        juce::MemoryBlock old;
        juce::AudioProcessor::copyXmlToBinary (*xml, old);
        ParalluxProcessor q;
        prepare (q, 2, 2, 512);
        q.setStateInformation (old.getData(), int (old.getSize()));
        check (! q.effectsFree() && quiet (q), "a project from before, with a Delay up and nothing sent, is silent as it was");
        q.storeSlot (0);
        q.setCurrentProgram (0);
        check (q.effectsFree(), "Init is the new way");
        q.recallSlot (0);
        check (! q.effectsFree() && quiet (q), "A keeps which it was");
        q.wake ("delay.centre");
        check (q.effectsFree() && ! quiet (q), "and turned by hand, it is heard");
        q.randomise (*std::make_unique<juce::Random> (3));
        check (! q.effectsFree(), "Rand is as it was tuned");
        q.land();
        check (q.effectsFree() && quiet (q), "Land is the sound itself");
    }
    {
        // The factory presets: each against the chain as it was before.
        int old = 0;
        bool same = true;
        for (int i = 0; i < px::presets::kCount; ++i)
        {
            ParalluxProcessor p;
            p.setCurrentProgram (i);
            auto now = p.settings(), was = now;
            was.effectsFree = false;
            old += p.effectsFree() ? 0 : 1;
            now = now.onAxis(); was = was.onAxis();
            same = same && ! px::Params::any (now.echoStraight()) && ! px::Params::any (now.haloStraight()) && now.echo.centre == was.echo.centre && now.halo.centre == was.halo.centre;
        }
        check (same && old > 0, "every factory preset has its delay and shimmer as it was made (" + std::to_string (old) + " set one)");
    }
    {
        // Send, one dial for the three bands: they keep how far apart they are.
        ParalluxProcessor p;
        std::unique_ptr<juce::AudioProcessorEditor> e (p.createEditor());
        auto* d = drawerOf (e.get());
        d->show (px::ui::Drawer::Lcr);
        px::ui::Dial* s = nullptr;
        for (auto* c : d->controls (px::ui::Drawer::Lcr)) if (c->getComponentID() == "space.send.mid.all") s = dynamic_cast<px::ui::Dial*> (c);
        if (s != nullptr)
        {
            set (p, { { "space.send.low", 10.0f }, { "space.send.mid", 40.0f }, { "space.send.high", 60.0f } });
            s->keyPressed (K (K::pageUpKey));
            check (std::fabs (get (p, "space.send.low") - 20.0f) < 0.11f && std::fabs (get (p, "space.send.mid") - 50.0f) < 0.11f && std::fabs (get (p, "space.send.high") - 70.0f) < 0.11f, "Send moves the three together");
            s->keyPressed (K (K::deleteKey));
            check (get (p, "space.send.low") == 0.0f && get (p, "space.send.mid") == 0.0f && get (p, "space.send.high") == 0.0f, "and Delete takes all three back");
            // With the Axis up, it takes them over from where they are heard.
            set (p, "macro.axis", 80.0f);
            const auto heard = p.settings().onAxis();
            for (auto* c : d->controls (px::ui::Drawer::Lcr)) if (auto* k = dynamic_cast<px::ui::Dial*> (c)) if (k->follows()) k->setHeard (p.heardFree());
            s->takeOver();
            const auto after = p.settings().onAxis();
            check (heard.send > 0.0f && std::fabs (after.send - heard.send) < 2e-3f && std::fabs (after.sendLow - heard.sendLow) < 2e-3f && std::fabs (after.sendHigh - heard.sendHigh) < 2e-3f
                       && p.owns (px::Params::Own::sendLow) && p.owns (px::Params::Own::sendHigh), "taken over from the Axis, none of the three jumps");
        }
        else check (false, "Send is on the L C R page");
    }
    {
        ParalluxProcessor p;
        prepare (p, 2, 2, 512);
        std::unique_ptr<juce::AudioProcessorEditor> e (p.createEditor());
        auto* d = drawerOf (e.get());
        auto view = [&] (int page, const char* t) -> juce::Component* { for (auto* c : d->controls (page)) if (c->getTitle() == t) return c; return nullptr; };
        auto* echoes = dynamic_cast<px::ui::LcrView*> (view (2, "Echoes"));
        auto* climb = dynamic_cast<px::ui::LcrView*> (view (2, "Shimmer Passes"));
        auto* room = dynamic_cast<px::ui::RoomView*> (view (1, "The Room"));
        check (echoes->silence() == "SILENT: TURN UP DELAY" && climb->silence() == "SILENT: TURN UP SHIMMER" && room->silence() == "SILENT: TURN UP SEND", "silent, each picture says what to turn");
        {
            // The GRAINS column (D-190).
            auto alpha = [&] (const char* id) { for (auto* c : d->controls (2)) if (c->getComponentID() == id) return c->getAlpha(); return -1.0f; };
            d->show (px::ui::Drawer::Lcr); d->refresh();
            check (alpha ("grain.room") > 0.0f && alpha ("grain.room") < 0.5f && alpha ("grain.delay") < 0.5f && alpha ("grain.shimmer") < 0.5f, "no grains: the GRAINS column is there, dimmed");
            set (p, { { "grain.mix", 50.0f }, { "grain.delay", 40.0f } }); d->refresh();
            check (alpha ("grain.room") == 1.0f && alpha ("grain.delay") == 1.0f && echoes->sent() && ! climb->sent(), "with grains it lights, and the echoes with what they send");
            set (p, { { "grain.mix", 0.0f }, { "grain.delay", 0.0f } }); d->refresh();
        }
        auto shot = [&] (const char* name)
        {
            if (picture == nullptr) return;
            const auto out = juce::File::getCurrentWorkingDirectory().getChildFile (name);
            out.deleteFile();
            juce::FileOutputStream st (out);
            juce::PNGImageFormat().writeImageToStream (e->createComponentSnapshot (e->getLocalBounds()), st);
        };
        dynamic_cast<ParalluxEditor*> (e.get())->frontPanel()->openDrawer (true);
        d->show (px::ui::Drawer::Lcr); shot ("heard-lcr-silent.png");
        d->show (px::ui::Drawer::Room); shot ("heard-room-silent.png");
        p.setEffectsFree (false);
        set (p, "delay.left", 50.0f);
        check (echoes->silence() == "SILENT: TURN UP SEND" && ! echoes->sent(), "in an older project, that the Send is what is missing");
        p.setEffectsFree (true);
        check (echoes->sent(), "and on its own it lights up");
        p.startMetering();
        Audio mono = noise (1, 24000), both (2, 24000);
        for (int ch = 0; ch < 2; ++ch) both.copyFrom (ch, 0, mono, 0, 0, 24000);
        (void) play (p, both, 2, 512);
        check (echoes->silence() == "MONO SOUND: TURN UP DELAY CENTRE", "on a mono sound, that Left alone hears nothing (" + echoes->silence().toStdString() + ")");
        p.stopMetering();
        set (p, { { "delay.centre", 50.0f }, { "space.send.mid", 20.0f }, { "shimmer.centre", 30.0f } });
        check (echoes->sent() && climb->sent() && room->silence().isEmpty(), "and with each up, all are lit");
        set (p, { { "grain.mix", 50.0f }, { "grain.room", 40.0f }, { "grain.delay", 60.0f }, { "grain.shimmer", 100.0f } });
        d->show (px::ui::Drawer::Lcr); d->refresh(); shot ("heard-lcr.png");
        set (p, { { "grain.mix", 0.0f }, { "grain.room", 0.0f }, { "grain.delay", 0.0f }, { "grain.shimmer", 0.0f } });
        d->show (px::ui::Drawer::Room); d->refresh(); shot ("heard-room.png");
        set (p, { { "delay.left", 0.0f }, { "delay.centre", 0.0f }, { "space.send.mid", 0.0f }, { "shimmer.centre", 0.0f }, { "macro.axis", 80.0f } });
        check (echoes->sent() && room->silence().isEmpty(), "and with the Axis up, which brings its own");
        check (p.getTailLengthSeconds() > 0.1, "with a tail for the host");
    }
}

// The update notice (D-181). The website here is this computer: a server that says one thing to
// whoever asks, or takes the request and says nothing. Nothing here goes online.
struct OnePage final : juce::Thread
{
    explicit OnePage (juce::String r) : juce::Thread ("one page"), reply (std::move (r)) { up = listener.createListener (0, "127.0.0.1"); startThread(); }
    ~OnePage() override { signalThreadShouldExit(); listener.close(); stopThread (4000); }
    juce::String address() const { return "http://127.0.0.1:" + juce::String (listener.getBoundPort()) + "/parallux-version.txt"; }
    void run() override
    {
        while (! threadShouldExit())
        {
            std::unique_ptr<juce::StreamingSocket> s (listener.waitForNextConnection());
            if (s == nullptr) return;
            char text[4096] {};
            int have = 0;
            while (have < 4095 && ! juce::String (text).contains ("\r\n\r\n") && s->waitUntilReady (true, 2000) == 1)
            {
                const int n = s->read (text + have, 4095 - have, false);
                if (n <= 0) break;
                have += n;
            }
            { const juce::ScopedLock l (lock); asked = juce::String (text); }
            if (reply.isEmpty()) { while (! threadShouldExit()) sleep (10); return; }
            s->write (reply.toRawUTF8(), int (reply.getNumBytesAsUTF8()));
        }
    }
    juce::String request() { const juce::ScopedLock l (lock); return asked; }
    static juce::String ok (const juce::String& body, const juce::String& status = "200 OK", const juce::String& more = {})
    {
        return "HTTP/1.1 " + status + "\r\nContent-Type: text/plain\r\n" + more + "Content-Length: " + juce::String (int (body.getNumBytesAsUTF8())) + "\r\nConnection: close\r\n\r\n" + body;
    }
    juce::StreamingSocket listener;
    juce::CriticalSection lock;
    juce::String reply, asked;
    bool up = false;
};

// By hand: test_plugin --look [address], what Parallux makes of the real file on the website.
int lookAt (const juce::String& address)
{
    px::ui::setNewestVersion ({}, false);
    px::ui::UpdateCheck u;
    u.look (address);
    for (int i = 0; i < 2000 && ! u.collect(); ++i) juce::Thread::sleep (10);
    const auto read = px::ui::newestVersion();
    std::printf ("%s\nsays the newest is: %s\nthis build: %s\nthe notice: %s\n", address.toRawUTF8(), read.isEmpty() ? "(no version read)" : read.toRawUTF8(),
                 px::crashlog::label().toRawUTF8(), px::ui::UpdateCheck::available().isEmpty() ? "not shown" : "shown");
    return read.isEmpty() ? 1 : 0;
}

void updateNotice (const char* picture)
{
    using px::ui::Version; using px::ui::UpdateCheck;
    auto newer = [] (const char* a, const char* b) { return Version::read (a).newerThan (Version::read (b)); };
    check (newer ("0.9.0 beta 2", "0.9.0 beta 1") && newer ("0.9.0 beta 10", "0.9.0 beta 9") && newer ("0.9.1 beta 1", "0.9.0 beta 7")
               && newer ("1.0.0", "0.9.9 beta 3") && newer ("0.9.0", "0.9.0 beta 12"), "a later beta is newer, and a release newer than its betas");
    check (! newer ("0.9.0 beta 1", "0.9.0 beta 1") && ! newer ("0.9.0 beta 1", "0.9.0 beta 2") && ! newer ("0.9.0 beta 3", "0.9.0") && ! newer ("0.8.9", "0.9.0"),
           "the same or an older one is not");
    bool none = true;
    for (const char* bad : { "", "beta 3", "0.9", "0.9.0 beta", "0.9.0 beta x", "0.9.0 gamma 3", "<!DOCTYPE html>", "99999.0.0", "-1.0.0", "0.9.0 beta 3 now" }) none = none && ! Version::read (bad).valid;
    check (none, "and anything else is no version at all");
    check (Version::read (px::crashlog::label()).valid, "this build's own name is one: " + px::crashlog::label().toStdString());
    check (UpdateCheck::due (0, 5000) && ! UpdateCheck::due (1000, 2000) && ! UpdateCheck::due (1000, 1000 + 86399999) && UpdateCheck::due (1000, 1000 + 86400000) && UpdateCheck::due (9000, 2000),
           "it looks once a day, and not never again if the clock is put back");

    auto after = [] (const juce::String& reply, const juce::String& before, juce::String* request = nullptr)
    {
        OnePage web (reply);
        check (web.up, "the test's own website is up");
        px::ui::setNewestVersion (before, false);
        UpdateCheck u;
        u.look (web.address());
        bool done = false;
        for (int i = 0; i < 1000 && ! (done = u.collect()); ++i) juce::Thread::sleep (10);
        check (done, "the look finishes");
        if (request != nullptr) *request = web.request();
        return px::ui::newestVersion();
    };
    juce::String request;
    check (after (OnePage::ok ("0.9.0 beta 99\r\nanything after\r\n"), {}, &request) == "0.9.0 beta 99", "it reads the version from the file's first line");
    std::printf ("  (all it sends: %s)\n", request.trim().replace ("\r\n", " | ").toRawUTF8());
    check (request.startsWith ("GET /parallux-version.txt HTTP/1.1") && ! request.containsIgnoreCase ("cookie") && ! request.contains ("?")
               && ! request.contains (juce::SystemStats::getLogonName()) && ! request.contains (juce::SystemStats::getComputerName()) && ! request.contains ("0.9.0"),
           "and asks for that file and nothing else: no cookie, name, computer or version");
    check (UpdateCheck::available() == "0.9.0 beta 99", "a newer one is there to be had");
    check (after (OnePage::ok (juce::String (juce::CharPointer_UTF8 ("\xef\xbb\xbf")) + "0.9.0 beta 98"), {}) == "0.9.0 beta 98", "as Notepad may save it, too");
    check (after (OnePage::ok ("<html>0.9.0 beta 99</html>"), "0.9.0 beta 1") == "0.9.0 beta 1", "a web page instead of the file changes nothing");
    check (after (OnePage::ok ("0.9.0 beta 99", "404 Not Found"), "0.9.0 beta 1") == "0.9.0 beta 1", "nor does the file not being there");
    check (after (OnePage::ok ("0.9.0 beta 99", "302 Found", "Location: http://127.0.0.1:1/\r\n"), "0.9.0 beta 1") == "0.9.0 beta 1", "nor being sent elsewhere");
    check (after (OnePage::ok (juce::String::repeatedString ("9", 200000)), "0.9.0 beta 1") == "0.9.0 beta 1", "nor something far too long");
    const auto wait = px::ui::lastUpdateCheck() + 86400000 - juce::Time::currentTimeMillis();
    check (wait > 3500000 && wait <= 3600000, "and then it looks again in an hour");
    check (after (OnePage::ok (px::crashlog::label()), "0.9.0 beta 99") == px::crashlog::label() && UpdateCheck::available().isEmpty(), "taken back on the website, the notice goes");
    {
        // A website that never answers, and one that is not there: the window must close at once.
        OnePage silent ({});
        for (const auto& where : { silent.address(), juce::String ("http://10.255.255.1/x"), juce::String (UpdateCheck::file).replace ("www.buffterrieraudio.com", "nowhere.invalid") })
        {
            auto u = std::make_unique<UpdateCheck>();
            u->look (where);
            juce::Thread::sleep (300);
            const double t = juce::Time::getMillisecondCounterHiRes();
            u.reset();
            const double ms = juce::Time::getMillisecondCounterHiRes() - t;
            check (ms < 500.0, "closed while it looks, it does not wait for the website (" + std::to_string (ms) + " ms)");
        }
    }

    ParalluxProcessor p;
    std::unique_ptr<juce::AudioProcessorEditor> e (p.createEditor());
    auto* c = dynamic_cast<ParalluxEditor*> (e.get())->frontPanel();
    auto& b = c->updateButton();
    check (! b.isVisible(), "with nothing newer there is no button");
    px::ui::setNewestVersion ("0.9.0 beta 99", false);
    c->showUpdate();
    check (b.isVisible() && b.getTitle() == "Parallux 0.9.0 beta 99 is out" && b.getDescription().isNotEmpty() && b.getHelpText().isNotEmpty() && static_cast<juce::Component&> (b).createAccessibilityHandler() != nullptr, "a newer one shows it, named for a screen reader");
    bool clear = c->getLocalBounds().contains (b.getBounds());
    for (auto* k : c->getChildren()) clear = clear && (k == &b || ! k->isVisible() || ! k->getBounds().intersects (b.getBounds()));
    check (clear, "in a place of its own");
    c->openDrawer (true);
    check (b.isVisible(), "there with the drawer open too");
    c->openDrawer (false);
    if (picture != nullptr)
    {
        const auto out = juce::File::getCurrentWorkingDirectory().getChildFile (picture);
        out.deleteFile();
        juce::FileOutputStream st (out);
        juce::PNGImageFormat().writeImageToStream (e->createComponentSnapshot (e->getLocalBounds()), st);
    }
    px::ui::setCheckForUpdates (false, false);
    c->showUpdate();
    check (! b.isVisible() && UpdateCheck::available().isEmpty(), "Check for Updates off takes it away");
    px::ui::setCheckForUpdates (true, false);
    px::ui::setNewestVersion ({}, false);
    px::ui::setLastUpdateCheck (0, false);
    c->showUpdate();
    {
        UpdateCheck u;
        u.lookIfDue();
        check (px::ui::lastUpdateCheck() == 0, "the tests themselves never go online");
    }
}

void welcome (const char* picture)
{
    px::ui::setWelcomeSeen (false, false);
    {
        ParalluxProcessor p;
        std::unique_ptr<juce::AudioProcessorEditor> e (p.createEditor());
        auto* c = dynamic_cast<px::ui::Console*> (dynamic_cast<ParalluxEditor*> (e.get())->frontPanel());
        auto* w = c != nullptr ? c->welcomePanel() : nullptr;
        check (w != nullptr && w->isVisible(), "the first time, the welcome is open");
        if (w == nullptr) { px::ui::setWelcomeSeen (true, false); return; }
        const auto words = px::ui::Welcome::words();
        int sentences = 0;
        for (int i = 1; i < 4; ++i) sentences += words[i].endsWith (".") && words[i].upToFirstOccurrenceOf (".", false, false).length() + 1 == words[i].length() ? 1 : 0;
        check (words.size() == 5 && sentences == 3 && words[1].contains ("Axis"), "it says what the Axis does, in three sentences");
        check (words[4].contains ("headphones") && words[4].contains ("mono"), "and how to check width: headphones, speakers, mono");
        {
            // Let go before Got It deletes the panel: a handler kept past its component is read after
            // it is freed (AddressSanitizer, D-152).
            const auto h = w->createAccessibilityHandler();
            check (w->isAccessible() && h != nullptr && h->getRole() == juce::AccessibilityRole::dialogWindow && w->getTitle() == "Welcome"
                       && w->getDescription().contains ("Axis"), "a screen reader reads it as a dialogue, with its words");
        }
        juce::Button* got = nullptr;
        for (auto* k : w->getChildren()) if (auto* b = dynamic_cast<juce::Button*> (k)) got = b;
        check (got != nullptr && got->getTitle() == "Got It" && got->getDescription().isNotEmpty() && got->isAccessible() && static_cast<juce::Component*> (got)->createAccessibilityHandler() != nullptr,
               "Got It has its title, description and handler");
        bool worldHidden = true;
        for (auto* k : c->getChildren()) if (dynamic_cast<px::ui::World*> (k) != nullptr) worldHidden = ! k->isVisible();
        check (worldHidden, "the world under it is not drawn while it is open");
        if (picture != nullptr)
        {
            const auto out = juce::File::getCurrentWorkingDirectory().getChildFile (picture);
            out.deleteFile();
            juce::FileOutputStream st (out);
            juce::PNGImageFormat().writeImageToStream (e->createComponentSnapshot (e->getLocalBounds()), st);
        }
        if (got != nullptr) got->onClick();
        check (c->welcomePanel() == nullptr && px::ui::welcomeSeen(), "Got It closes it, and it is seen");
        bool worldBack = false;
        for (auto* k : c->getChildren()) if (dynamic_cast<px::ui::World*> (k) != nullptr) worldBack = k->isVisible();
        check (worldBack, "and the world is back");
        c->showWelcome (true);
        check (c->welcomePanel() != nullptr, "the presets menu brings it back");
        c->openDrawer (true);
        check (c->welcomePanel() == nullptr && c->drawerOpen(), "ADVANCED closes it and opens the drawer");
        c->openDrawer (false);
    }
    {
        ParalluxProcessor p;
        std::unique_ptr<juce::AudioProcessorEditor> e (p.createEditor());
        auto* c = dynamic_cast<px::ui::Console*> (dynamic_cast<ParalluxEditor*> (e.get())->frontPanel());
        check (c != nullptr && c->welcomePanel() == nullptr, "once seen, it does not open by itself");
    }
    px::ui::setWelcomeSeen (true, false);
}

// The Land button (D-79): the Axis to 0 at once, and nothing else.
void landButton()
{
    ParalluxProcessor p;
    set (p, { { "macro.axis", 72.0f }, { "width.mid", 130.0f }, { "below.amount", 20.0f }, { "grain.mix", 80.0f }, { "out.trim", 3.0f }, { "out.mix", 70.0f } });
    p.setCurrentProgram (5);
    set (p, { { "macro.axis", 72.0f }, { "width.mid", 130.0f }, { "below.amount", 20.0f }, { "grain.mix", 80.0f }, { "out.trim", 3.0f }, { "out.mix", 70.0f } });
    std::unique_ptr<juce::AudioProcessorEditor> e (p.createEditor());
    auto* ed = dynamic_cast<ParalluxEditor*> (e.get());
    auto* land = ed != nullptr ? dynamic_cast<juce::Button*> (titled (ed->frontPanel(), "Land")) : nullptr;
    check (land != nullptr, "there is a Land button");
    if (land == nullptr) return;
    check (land->isVisible(), "it can be seen");
    check (land->getDescription().contains ("Init (Land)") && land->getDescription().contains ("save it as a preset") && land->getHelpText().isNotEmpty(), "it says what it does, and how to keep what you had");
    check (land->isAccessible() && static_cast<juce::Component*> (land)->createAccessibilityHandler() != nullptr, "a screen reader can reach it");
    // Its size is the front panel's (kLand, 56 by 56), checked with the panel's other buttons.
    const auto at = land->getBounds();
    check (ed->frontPanel()->getLocalBounds().contains (at), "it is in the window");
    for (auto* o : ed->frontPanel()->getChildren())
        if (o != land && o->isVisible() && o != &ed->frontPanel()->advancedDrawer()) check (! o->getBounds().intersects (at), "nothing covers it: " + o->getTitle().toStdString());
    if (land->onClick) land->onClick();
    // Everything back where Init has it (John, 2026-12-07: "Land should always go back to 0"),
    // but the levels stay, as Rand leaves them.
    bool allBack = true;
    for (auto* q : p.getParameters())
        if (auto* r = dynamic_cast<juce::RangedAudioParameter*> (q))
        {
            bool kept = false;
            for (const char* id : px::rand::kNever) kept = kept || r->getParameterID() == id;
            if (! kept && r->getValue() != r->getDefaultValue()) { allBack = false; std::printf ("  not back: %s\n", r->getParameterID().toRawUTF8()); }
        }
    check (allBack && get (p, "macro.axis") == 0.0f, "it puts the Axis at 0 and every other control back to Init");
    check (get (p, "out.trim") == 3.0f && get (p, "out.mix") == 70.0f, "the levels stay as they were");
    check (p.shownPresetName() == "Init (Land)" && p.getCurrentProgram() == 0, "and the preset field says Init (Land)");
    drawerOf (e.get());
    check (land->isVisible() && ! ed->frontPanel()->advancedDrawer().getBounds().intersects (at), "and it is there, uncovered, with the drawer open");
}

// Your own presets (D-124): saved as a file, listed, loaded back whole, and named in the field.
void userPresets()
{
    const auto folder = juce::File::getSpecialLocation (juce::File::tempDirectory).getChildFile ("parallux-test-presets");
    folder.deleteRecursively();
    ParalluxProcessor p;
    check (p.userPresets (folder).isEmpty(), "none to begin with");
    set (p, { { "macro.axis", -40.0f }, { "grain.mix", 55.0f }, { "below.mode", 1.0f }, { "out.trim", 2.0f } });
    const auto file = p.savePreset ("Tape / Room?", folder);
    check (file.existsAsFile() && file.getParentDirectory() == folder, "it is written to the folder, under a name the file system takes");
    check (p.shownPresetName() == "Tape / Room?", "the field shows the name as typed");
    check (p.savePreset ("   ", folder) == juce::File(), "an empty name saves nothing");
    p.savePreset ("Another", folder);
    const auto list = p.userPresets (folder);
    check (list.size() == 2 && list[0].getFileNameWithoutExtension() == "Another", "both are listed, in order");
    p.land();
    set (p, { { "env.width.amount", 40.0f } });
    check (p.loadPreset (file), "it loads");
    check (get (p, "macro.axis") == -40.0f && get (p, "grain.mix") == 55.0f && get (p, "below.mode") == 1.0f && get (p, "out.trim") == 2.0f,
           "everything saved comes back, the levels too");
    check (p.shownPresetName() == "Tape / Room?", "and the field shows its name");
    p.setCurrentProgram (1);
    check (p.shownPresetName() == p.getProgramName (1), "a factory preset takes the field back");
    // The name travels with the project.
    p.loadPreset (file);
    juce::MemoryBlock saved; p.getStateInformation (saved);
    ParalluxProcessor q; q.setStateInformation (saved.getData(), int (saved.getSize()));
    check (q.shownPresetName() == "Tape / Room?", "the project remembers which preset it was");
    // A factory preset too, as its number for the host (pluginval's state restoration, D-160),
    // into an instance showing another one.
    {
        ParalluxProcessor a, b;
        a.setCurrentProgram (23);
        juce::MemoryBlock m; a.getStateInformation (m);
        b.setCurrentProgram (7);
        b.setStateInformation (m.getData(), int (m.getSize()));
        check (b.getCurrentProgram() == 23 && b.shownPresetName() == b.getProgramName (23), "a project brings its factory preset's number and name back");
        check (! b.state().state.hasProperty ("program"), "and the number is not left in the parameters' state");
        // Saved again and reopened: the same preset. (Not byte for byte: properties kept from the
        // loaded tree come out in another order, as they always have.)
        juce::MemoryBlock again; b.getStateInformation (again);
        ParalluxProcessor c;
        c.setStateInformation (again.getData(), int (again.getSize()));
        check (c.getCurrentProgram() == 23, "and saving it again keeps it");
    }
    check (! p.loadPreset (folder.getChildFile ("missing.pxpreset")), "a missing file loads nothing");
    folder.deleteRecursively();
}

// A control taken over (D-165, John's "Takes over"): the table is whole, owned is saved and comes
// back wherever a state goes, a factory preset owns nothing, and a dial takes over from where it
// showed, without a jump, and gives it back on Delete.
void takesOver()
{
    using Own = px::Params::Own;
    // The Axis to Land or through it by hand puts Shimmer/Texture, Grains and Brightness back (D-176).
    {
        ParalluxProcessor p;
        px::ui::AxisSlider axis (p);
        auto up = [&] { set (p, { { "macro.shine", 60.0f }, { "grain.mix", 40.0f }, { "tone.bright", -50.0f }, { "macro.width", 150.0f }, { "tex.level", -30.0f } }); p.setOwned (Own::grainMix, true); };
        auto kept = [&] { return std::abs (get (p, "macro.shine") - 60.0f) < 0.1f && std::abs (get (p, "grain.mix") - 40.0f) < 0.1f && std::abs (get (p, "tone.bright") + 50.0f) < 0.1f && p.owns (Own::grainMix); };
        auto back = [&] { return get (p, "macro.shine") == 0.0f && get (p, "grain.mix") == 0.0f && std::abs (get (p, "tone.bright")) < 1e-4f && ! p.owns (Own::grainMix)
                                 && std::abs (get (p, "macro.width") - 150.0f) < 0.1f && std::abs (get (p, "tex.level") + 30.0f) < 0.1f; };
        auto hand = [&] (double v) { axis.setValue (v, juce::sendNotificationSync); };
        up(); hand (40.0); hand (80.0); hand (5.0);
        check (kept(), "leaving Land and moving above it leaves Shimmer/Texture, Grains and Brightness as set");
        hand (-5.0);
        check (back() && std::abs (get (p, "macro.axis") + 5.0f) < 0.01f, "down through Land puts the three back, and nothing else");
        up(); hand (-60.0);
        check (kept(), "set again below, they stay");
        hand (0.0);
        check (back(), "up to Land puts them back");
        up(); hand (30.0); hand (-30.0); up(); hand (30.0);
        check (back(), "and so does up through it");
        up(); axis.keyPressed (juce::KeyPress (juce::KeyPress::deleteKey));
        check (back() && get (p, "macro.axis") == 0.0f, "and Delete or a double-click, which is to Land");
        // The parameter moved by anything else: automation, a host's own slider.
        set (p, "macro.axis", 50.0f); up(); set (p, "macro.axis", -50.0f); set (p, "macro.axis", 0.0f);
        check (kept(), "automation through Land leaves them");
        // A preset at Land that sets them, after one in Heaven.
        hand (90.0); up();
        juce::MemoryBlock m; set (p, "macro.axis", 0.0f); p.getStateInformation (m);
        set (p, "macro.axis", -90.0f); p.setStateInformation (m.getData(), int (m.getSize()));
        check (kept(), "and so does opening a project at Land");
    }
    // Every one of the core's controls once, each a parameter, each read in its own units.
    {
        ParalluxProcessor p;
        int seen[px::Params::kOwnCount] {};
        bool units = true;
        for (const auto& e : px::owned::table())
        {
            ++seen[int (e.own)];
            auto* q = p.state().getParameter (e.info->id);
            if (q == nullptr) { units = false; continue; }
            const auto& r = q->getNormalisableRange();
            const float v = r.snapToLegalValue (r.start + 0.37f * (r.end - r.start));
            set (p, e.info->id, v);
            const float got = px::Params::field (p.settings(), e.own) * e.scale;
            if (std::abs (got - v) > 1e-3f * std::max (1.0f, std::abs (v))) { units = false; std::printf ("    %s: %g read as %g\n", e.info->id, v, got); }
            set (p, e.info->id, r.convertFrom0to1 (q->getDefaultValue()));
        }
        bool once = true;
        for (int n : seen) once = once && n == 1;
        check (once, "every control the Axis moves is one parameter, once");
        check (units, "and each reads as the core has it");
    }
    // Owned at Heaven: no grains; saved, it comes back owned and still has none.
    {
        ParalluxProcessor p;
        set (p, { { "macro.axis", 100.0f } });
        check (p.settings().onAxis().grain.mix > 0.5f, "Heaven brings its grains");
        p.setOwned (Own::grainMix, true);
        set (p, "grain.mix", 0.0f);
        check (p.settings().onAxis().grain.mix == 0.0f, "taken over at 0, Heaven has none");
        juce::MemoryBlock m; p.getStateInformation (m);
        ParalluxProcessor q; q.setStateInformation (m.getData(), int (m.getSize()));
        check (q.owns (Own::grainMix) && ! q.owns (Own::grainSize) && q.settings().onAxis().grain.mix == 0.0f, "a project brings it back taken over");
        check (! q.state().state.hasProperty ("owned"), "and owned is not left in the parameters' state");
        // A and B each keep their own.
        p.storeSlot (0);
        p.ownNone();
        check (! p.owns (Own::grainMix), "owning none frees it");
        p.recallSlot (0);
        check (p.owns (Own::grainMix), "A brings it back taken over");
        p.storeSlot (1);
        p.getStateInformation (m);
        ParalluxProcessor s; s.setStateInformation (m.getData(), int (m.getSize()));
        s.ownNone();
        s.recallSlot (1);
        check (s.owns (Own::grainMix), "a slot saved with the project keeps it");
        // A user preset too.
        const auto folder = juce::File::getSpecialLocation (juce::File::tempDirectory).getChildFile ("parallux-test-owned");
        folder.deleteRecursively();
        const auto file = p.savePreset ("Drums", folder);
        p.setCurrentProgram (1);
        check (! p.owns (Own::grainMix), "a factory preset owns nothing");
        // But the drum presets (D-166) take Heaven's grains over at 0, and own nothing else.
        int drums = 0;
        for (int k = 0; k < px::presets::kCount; ++k)
        {
            if (! juce::String (px::presets::kAll[k].name).contains ("for Drums")) continue;
            ++drums;
            p.setCurrentProgram (k);
            const auto heard = p.settings().onAxis();
            int ownedCount = 0;
            for (const auto& e : px::owned::table()) ownedCount += p.owns (e.own);
            check (p.owns (Own::grainMix) && ownedCount == 1 && heard.grain.mix == 0.0f && heard.shimmer.amount == 0.0f && heard.width > 1.5f,
                   juce::String (px::presets::kAll[k].name).toStdString() + ": Heaven, without its grains or shimmer");
            p.setCurrentProgram (1);
            check (! p.owns (Own::grainMix), "and the next preset frees them");
        }
        check (drums == 2, "two drum presets");
        // And the vocal ones (D-167), each as John's take.
        auto find = [] (const char* name) { for (int k = 0; k < px::presets::kCount; ++k) if (juce::String (px::presets::kAll[k].name) == name) return k; return -1; };
        const int vh = find ("Above: Heaven for Vocals"), vs = find ("Above: Space for Vocals"), vu = find ("Below: Underwater for Vocals"), vd = find ("Below: Deep Sea for Vocals");
        check (vh > 0 && vs > 0 && vu > 0 && vd > 0, "four vocal presets");
        if (vh > 0 && vs > 0 && vu > 0 && vd > 0)
        {
            p.setCurrentProgram (vh);
            auto h = p.settings().onAxis();
            check (p.owns (Own::grainMix) && h.grain.mix == 0.0f && std::abs (h.shimmer.amount - 0.8f) < 1e-4f && h.shaper.duck == 1.0f, "Heaven for Vocals: no grains, the choir, ducked");
            p.setCurrentProgram (vs);
            h = p.settings().onAxis();
            check (! p.owns (Own::grainMix) && h.shaper.duck == 1.0f && std::abs (p.settings().axis - 0.667f) < 1e-4f, "Space for Vocals: Space, ducked");
            p.setCurrentProgram (vu);
            h = p.settings().onAxis();
            check (h.below.place == px::Place::Underwater && std::abs (h.below.chorusRate - 1.4f) < 1e-3f && std::abs (h.below.cutoff - 0.5f) < 1e-3f, "Underwater for Vocals: brighter, a fast chorus");
            p.setCurrentProgram (vd);
            h = p.settings().onAxis();
            check (p.owns (Own::reso) && std::abs (h.below.reso + 0.15f) < 1e-4f
                   && std::abs (px::SubterraneanParams::underwater().reso + h.below.reso) < 1e-4f, "Deep Sea for Vocals: no resonance at all, Deep Sea's taken over");
            check (p.owns (Own::weight) && h.below.weight == 6.0f, "and 6 dB of weight, not Deep Sea's 12 (D-169)");
            p.setCurrentProgram (1);
        }
        p.loadPreset (file);
        check (p.owns (Own::grainMix), "a user preset brings it back taken over");
        p.land();
        check (! p.owns (Own::grainMix), "Land owns nothing");
        folder.deleteRecursively();
        // A project from before D-165 has no word for it: nothing owned, as it sounded.
        ParalluxProcessor old;
        old.setOwned (Own::send, true);
        auto tree = q.state().copyState();
        tree.setProperty ("stateVersion", 1, nullptr);
        juce::MemoryBlock o; old.copyXmlToBinary (*tree.createXml(), o);
        old.setStateInformation (o.getData(), int (o.getSize()));
        check (! old.owns (Own::send) && ! old.owns (Own::grainMix), "an older project owns nothing");
    }
    // The dial: it shows where the Axis has it, takes over from there, and Delete gives it back.
    {
        ParalluxProcessor p;
        set (p, { { "macro.axis", 100.0f } });
        px::ui::Dial d (p, px::param::grainMix, {}, false);
        d.setHeard (p.heardFree());
        const float heaven = p.settings().onAxis().grain.mix * 100.0f;
        check (d.follows() && ! d.isOwned() && std::abs (d.shownValue() - heaven) < 1e-3, "a free dial shows Heaven's grains (" + std::to_string (d.shownValue()) + "%)");
        check (d.getDescription().contains ("Follows the Axis"), "and says it follows the Axis");
        d.takeOver();
        check (d.isOwned() && std::abs (get (p, "grain.mix") - heaven) < 0.5f, "taken over, the control is set to where it showed");
        check (std::abs (p.settings().onAxis().grain.mix * 100.0f - heaven) < 0.5f, "so what is heard does not jump");
        check (d.getDescription().contains ("Taken over"), "and it says so");
        set (p, "macro.axis", 33.0f);
        check (std::abs (p.settings().onAxis().grain.mix * 100.0f - heaven) < 0.5f, "moving the Axis leaves it where it is");
        d.keyPressed (juce::KeyPress (juce::KeyPress::deleteKey));
        d.setHeard (p.heardFree());
        check (! d.isOwned() && get (p, "grain.mix") == 0.0f, "Delete gives it back to the Axis, at its default");
        check (p.settings().onAxis().grain.mix == p.heardFree().grain.mix, "and it follows the Axis again");
        // Shimmer/Texture's own (D-174): its dials show what it brings, take over from there, and then
        // stay put, off included, while the rest go on following it.
        {
            ParalluxProcessor r;
            set (r, "macro.shine", 50.0f);
            px::ui::Dial level (r, px::param::texLevel, {}, false), amount (r, px::param::shimAmount, {}, false), send (r, px::param::haloC, {}, false);
            auto tick = [&] { const auto f = r.heardFree(); for (auto* k : { &level, &amount, &send }) k->setHeard (f); };
            tick();
            const auto before = r.settings().onAxis();
            check (before.texture.levelDb > -55.0f && std::abs (level.shownValue() - before.texture.levelDb) < 1e-3 && std::abs (amount.shownValue() - 100.0 * before.shimmer.amount) < 1e-3
                       && std::abs (amount.shownValue() - 65.0) < 1e-3 && std::abs (send.shownValue() - 50.0) < 1e-3,     // Amount is 50% by itself, and half way to 80%
                   "Shimmer/Texture at 50% shows on Texture Level, Shimmer Amount and the shimmer sends");
            check (level.getDescription().contains ("Follows Shimmer/Texture,") && send.getDescription().contains ("Follows the Axis and Shimmer/Texture,"), "and they say they follow it");
            set (r, "macro.shine", 100.0f); tick();
            check (std::abs (level.shownValue() + 48.0) < 1e-3 && std::abs (amount.shownValue() - 80.0) < 1e-3, "they follow it up");
            level.takeOver(); amount.takeOver();
            auto now = r.settings().onAxis();
            check (std::abs (now.texture.levelDb + 48.0f) < 0.06f && std::abs (now.shimmer.amount - 0.8f) < 0.001f, "taken over, nothing jumps");
            set (r, { { "tex.level", -61.0f }, { "shimmer.amount", 0.0f } });
            now = r.settings().onAxis(); tick();
            check (now.texture.levelDb <= -60.5f && now.shimmer.amount == 0.0f && level.shownValue() <= -60.5 && now.halo.centre == 1.0f, "turned down, the texture and the shimmer are off with Shimmer/Texture still up");
            set (r, "tex.level", -40.0f);
            for (const float v : { 0.0f, 30.0f, 100.0f }) { set (r, "macro.shine", v); check (r.settings().onAxis().texture.levelDb == -40.0f, "and it stays put with Shimmer/Texture at " + std::to_string (int (v)) + "%"); }
            juce::MemoryBlock m; r.getStateInformation (m);
            ParalluxProcessor s; s.setStateInformation (m.getData(), int (m.getSize()));
            check (s.owns (Own::textureLevel) && s.owns (Own::shimmerAmount) && s.settings().onAxis().texture.levelDb == -40.0f, "a project brings them back so");
            level.keyPressed (juce::KeyPress (juce::KeyPress::deleteKey)); tick();
            check (! level.isOwned() && std::abs (level.shownValue() + 48.0) < 1e-3 && std::abs (r.settings().onAxis().texture.levelDb + 48.0f) < 1e-3f, "Delete gives it back to Shimmer/Texture");
        }
        px::ui::Dial w (p, px::param::macroWidth, {}, false);
        check (! w.follows(), "a front panel macro is not one of them");
        // The Below page's line of figures is what is heard too (D-171).
        ParalluxProcessor q;
        set (q, { { "below.mode", 1.0f }, { "macro.axis", -50.0f } });
        px::ui::Drawer dr (q);
        const auto at50 = dr.belowReadout();
        set (q, "macro.axis", -100.0f);
        const auto at100 = dr.belowReadout();
        check (at50.contains ("WEIGHT 0.0 dB") && at100.contains ("WEIGHT +12.0 dB") && at50 != at100,
               "the Below page reads Underwater's weight at -50 and Deep Sea's at -100 (" + at50.toStdString() + " | " + at100.toStdString() + ")");
        for (int k = 0; k < px::presets::kCount; ++k)
            if (juce::String (px::presets::kAll[k].name) == "Below: Deep Sea for Vocals")
            {
                q.setCurrentProgram (k);
                check (dr.belowReadout().contains ("RES 0%") && dr.belowReadout().contains ("WEIGHT +6.0 dB"), "and Deep Sea for Vocals as it is heard: " + dr.belowReadout().toStdString());
            }
    }
}

// The duck and the shaper (D-81): each reaches the chain, and is held to its range.
void shaper()
{
    struct Move { const char* id; float to; float px::ShaperParams::* field; float want; };
    for (const Move& m : { Move { "duck.amount", 60.0f, &px::ShaperParams::duck, 0.6f }, { "duck.release", 400.0f, &px::ShaperParams::releaseMs, 400.0f },
                           { "trans.attack", -35.0f, &px::ShaperParams::attack, -0.35f }, { "trans.sustain", 45.0f, &px::ShaperParams::sustain, 0.45f } })
    {
        ParalluxProcessor p; set (p, m.id, m.to);
        check (std::fabs (p.settings().shaper.*m.field - m.want) < 1e-5, std::string (m.id) + " reaches the chain");
    }
    struct R { const char* id; float lo, hi; const char *low, *high; };
    for (const R r : { R { "duck.amount", 0, 100, "0.0 %", "100.0 %" }, { "duck.release", 20, 800, "20.0 ms", "800.0 ms" }, { "trans.attack", -100, 100, "-100", "+100" }, { "trans.sustain", -100, 100, "-100", "+100" } })
    {
        ParalluxProcessor p; auto* q = p.state().getParameter (r.id);
        q->setValueNotifyingHost (0.0f); const bool low = get (p, r.id) == r.lo && q->getCurrentValueAsText() == r.low;
        q->setValueNotifyingHost (1.0f);
        check (low && get (p, r.id) == r.hi && q->getCurrentValueAsText() == r.high, std::string ("the range of ") + r.id);
    }
    { ParalluxProcessor p; p.state().getParameter ("duck.release")->setValueNotifyingHost (0.5f); check (std::fabs (get (p, "duck.release") - 180.0f) < 2.0f, "the middle of the release is 180 ms"); }
    // By themselves, at the defaults of the rest: the duck changes nothing, the shaper does.
    const Audio in = noise (2, 48000);
    ParalluxProcessor d; set (d, "duck.amount", 100.0f); prepare (d, 2, 2, 256); const Audio a = play (d, in, 2, 256);
    check (largest (a, 0, in, 0) == 0.0 && largest (a, 1, in, 1) == 0.0, "the duck by itself, with nothing sent, nulls");
    ParalluxProcessor s; set (s, "trans.attack", 60.0f); prepare (s, 2, 2, 256); const Audio b = play (s, in, 2, 256);
    check (largest (b, 0, in, 0) > 1e-3, "the shaper by itself is heard");
    // A version 9 project opens with neither.
    ParalluxProcessor v; set (v, "width.mid", 130.0f);
    auto xml = juce::AudioProcessor::getXmlFromBinary (save (v).getData(), int (save (v).getSize()));
    xml->setAttribute ("stateVersion", 9);
    for (int i = xml->getNumChildElements(); --i >= 0;) if (const auto id = xml->getChildElement (i)->getStringAttribute ("id"); id.startsWith ("duck.") || id.startsWith ("trans.") || id.startsWith ("tex.") || id.startsWith ("axis.") || id.startsWith ("grain.") || id.startsWith ("env.") || id.startsWith ("eq.") || id == "out.parallel" || id == "macro.width" || id == "macro.depth" || id == "macro.shimtex" || id == "macro.shine" || id == "tone.bright") xml->removeChildElement (xml->getChildElement (i), true);
    juce::MemoryBlock m; juce::AudioProcessor::copyXmlToBinary (*xml, m);
    ParalluxProcessor w; set (w, { { "duck.amount", 50.0f }, { "trans.attack", 40.0f } }); load (w, m);
    check (get (w, "duck.amount") == 0.0f && get (w, "trans.attack") == 0.0f && get (w, "width.mid") == 130.0f, "a version 9 project opens with neither, and keeps the rest");
}

// The texture field on the host (D-84): its eight controls reach the chain, read as they should,
// are off by default and in older projects, and are heard when turned up.
void texture()
{
    struct Move { const char* id; float to; std::function<bool (const px::TextureParams&)> ok; };
    for (const Move& m : { Move { "tex.type", 3.0f, [] (const px::TextureParams& t) { return t.type == px::TextureType::tape; } },
                           { "tex.level", -24.0f, [] (const px::TextureParams& t) { return t.levelDb == -24.0f; } },
                           { "tex.band", 3.0f, [] (const px::TextureParams& t) { return t.band == px::TextureBand::high; } },
                           { "tex.width", 120.0f, [] (const px::TextureParams& t) { return std::fabs (t.width - 1.2f) < 1e-6f; } },
                           { "tex.pan", -40.0f, [] (const px::TextureParams& t) { return std::fabs (t.pan + 0.4f) < 1e-6f; } },
                           { "tex.duck", 70.0f, [] (const px::TextureParams& t) { return std::fabs (t.duck - 0.7f) < 1e-6f; } },
                           { "tex.stop", 500.0f, [] (const px::TextureParams& t) { return t.stopMs == 500.0f; } },
                           { "tex.fade", 2000.0f, [] (const px::TextureParams& t) { return t.fadeMs == 2000.0f; } } })
    {
        ParalluxProcessor p; set (p, m.id, m.to);
        check (m.ok (p.settings().texture), std::string (m.id) + " reaches the chain");
    }
    struct R { const char* id; float lo, hi; const char *low, *high; };
    for (const R r : { R { "tex.level", -61, 0, "Off", "0.0 dB" }, { "tex.width", 0, 200, "0.0 %", "200.0 %" }, { "tex.duck", 0, 100, "0.0 %", "100.0 %" },
                       { "tex.stop", 0, 3000, "0.0 ms", "3000.0 ms" }, { "tex.fade", 0, 4000, "0.0 ms", "4000.0 ms" }, { "tex.type", 0, 3, "White", "Tape" }, { "tex.band", 0, 4, "Follow", "Full" } })
    {
        ParalluxProcessor p; auto* q = p.state().getParameter (r.id);
        q->setValueNotifyingHost (0.0f); const bool low = get (p, r.id) == r.lo && q->getCurrentValueAsText() == r.low;
        q->setValueNotifyingHost (1.0f);
        check (low && get (p, r.id) == r.hi && q->getCurrentValueAsText() == r.high, std::string ("the range of ") + r.id + ": " + q->getCurrentValueAsText().toStdString());
    }
    { ParalluxProcessor p; p.state().getParameter ("tex.fade")->setValueNotifyingHost (0.5f); check (std::fabs (get (p, "tex.fade") - 300.0f) < 3.0f, "the middle of Fade Out is 300 ms"); }
    { ParalluxProcessor p; set (p, "tex.level", -60.6f); check (p.state().getParameter ("tex.level")->getCurrentValueAsText() == "Off" && ! (p.settings().texture.levelDb > -60.5f), "under -60.5 dB the level reads Off and is off"); }
    // Off by default: the sound to the bit, whatever the rest of the texture is set to.
    const Audio in = noise (2, 48000);
    ParalluxProcessor d; set (d, { { "tex.width", 200.0f }, { "tex.duck", 100.0f }, { "tex.type", 0.0f } }); prepare (d, 2, 2, 256); const Audio a = play (d, in, 2, 256);
    check (largest (a, 0, in, 0) == 0.0 && largest (a, 1, in, 1) == 0.0, "the texture at Off, set otherwise, nulls");
    ParalluxProcessor h; set (h, "tex.level", -20.0f); prepare (h, 2, 2, 256); const Audio b = play (h, in, 2, 256);
    check (largest (b, 0, in, 0) > 1e-3 && largest (b, 1, in, 1) > 1e-3, "turned up, it is heard");
    // A version 10 project opens with it off.
    ParalluxProcessor v; set (v, "width.mid", 130.0f);
    auto xml = juce::AudioProcessor::getXmlFromBinary (save (v).getData(), int (save (v).getSize()));
    xml->setAttribute ("stateVersion", 10);
    for (int i = xml->getNumChildElements(); --i >= 0;) if (xml->getChildElement (i)->getStringAttribute ("id").startsWith ("tex.") || xml->getChildElement (i)->getStringAttribute ("id").startsWith ("axis.") || xml->getChildElement (i)->getStringAttribute ("id").startsWith ("grain.") || xml->getChildElement (i)->getStringAttribute ("id").startsWith ("env.")) xml->removeChildElement (xml->getChildElement (i), true);
    juce::MemoryBlock m; juce::AudioProcessor::copyXmlToBinary (*xml, m);
    ParalluxProcessor w; set (w, { { "tex.level", -10.0f }, { "tex.width", 50.0f } }); load (w, m);
    check (get (w, "tex.level") == -61.0f && get (w, "width.mid") == 130.0f, "a version 10 project opens with the texture off, and keeps the rest");
}

// Keep Level (D-87): on by default and in older projects, it reaches the chain, reads Off and On,
// stays at Land to the bit, and below the Axis gives back what the way down took, short of Land.
void keep()
{
    { ParalluxProcessor p; check (get (p, "axis.level") == 1.0f && p.settings().keepLevel, "Keep Level is on by default"); }
    { ParalluxProcessor p; set (p, "axis.level", 0.0f); check (! p.settings().keepLevel, "and Off reaches the chain"); }
    {
        ParalluxProcessor p; auto* q = p.state().getParameter ("axis.level");
        q->setValueNotifyingHost (0.0f); const bool off = q->getCurrentValueAsText() == "Off";
        q->setValueNotifyingHost (1.0f);
        check (off && q->getCurrentValueAsText() == "On", "it reads Off and On");
    }
    const Audio in = noise (2, 96000);
    { ParalluxProcessor p; set (p, "axis.level", 1.0f); prepare (p, 2, 2, 256); const Audio a = play (p, in, 2, 256);
      check (largest (a, 0, in, 0) == 0.0 && largest (a, 1, in, 1) == 0.0, "on, at Land: the sound to the bit"); }
    auto level = [&] (float axis, float on) { ParalluxProcessor p; set (p, { { "macro.axis", axis }, { "axis.level", on } }); prepare (p, 2, 2, 256);
        const Audio o = play (p, in, 2, 256); double e = 0, ei = 0;
        for (int c = 0; c < 2; ++c) for (int k = 48000; k < o.getNumSamples(); ++k) { e += double (o.getSample (c, k)) * o.getSample (c, k); ei += double (in.getSample (c, k)) * in.getSample (c, k); }
        return 10 * std::log10 (e / ei); };
    const double off = level (-100.0f, 0.0f), on = level (-100.0f, 1.0f);
    check (std::fabs (on - off - (6.45 + px::Depths::kKeepHellDb)) < 0.1 && on < 0.0, "at the bottom it gives back 6.45 + 4.5 dB in Hell (D-99) and stays under Land: " + std::to_string (off) + " to " + std::to_string (on) + " dB");
    // A version 11 project opens with it on, as John chose (D-87).
    ParalluxProcessor v; set (v, { { "width.mid", 130.0f }, { "axis.level", 0.0f } });
    auto xml = juce::AudioProcessor::getXmlFromBinary (save (v).getData(), int (save (v).getSize()));
    xml->setAttribute ("stateVersion", 11);
    for (int i = xml->getNumChildElements(); --i >= 0;) if (xml->getChildElement (i)->getStringAttribute ("id").startsWith ("axis.") || xml->getChildElement (i)->getStringAttribute ("id").startsWith ("grain.") || xml->getChildElement (i)->getStringAttribute ("id").startsWith ("env.")) xml->removeChildElement (xml->getChildElement (i), true);
    juce::MemoryBlock m; juce::AudioProcessor::copyXmlToBinary (*xml, m);
    ParalluxProcessor w; set (w, "axis.level", 0.0f); load (w, m);
    check (get (w, "axis.level") == 1.0f && get (w, "width.mid") == 130.0f, "a version 11 project opens with Keep Level on, and keeps the rest");
}

// The granular cloud on the host (D-90): its twelve controls reach the chain, read as they
// should, are silent by default and in older projects, and are heard when turned up.
void randomSettings()
{
    // The table: every control in it is one, its range inside the control's, never one of the kept.
    for (const auto& range : px::rand::kAll)
    {
        ParalluxProcessor p; auto* r = p.state().getParameter (range.id);
        bool kept = false; for (const char* id : px::rand::kNever) kept = kept || std::string (id) == range.id;
        check (r != nullptr && ! kept && range.lo <= range.hi && range.chance > 0.0f && range.chance <= 1.0f
               && r->getNormalisableRange().start <= range.lo && range.hi <= r->getNormalisableRange().end,
               std::string ("Rand's range for ") + range.id + " is inside the control's");
    }
    for (const char* id : px::rand::kNever) { ParalluxProcessor p; check (p.state().getParameter (id) != nullptr, std::string ("Rand keeps ") + id); }

    // Kept as they are; from Init otherwise; the same seed, the same setting.
    {
        ParalluxProcessor p; set (p, { { "out.trim", -4.0f }, { "in.trim", 2.0f }, { "out.corrGuard", 1.0f }, { "out.parallel", 1.0f }, { "below.cutoff", 1.0f } });
        juce::Random r (7); p.randomise (r);
        check (get (p, "out.trim") == -4.0f && get (p, "in.trim") == 2.0f && get (p, "out.corrGuard") == 1.0f && get (p, "out.parallel") == 1.0f,
               "Rand leaves the trims, the guard and the routing as they are");
        check (get (p, "below.cutoff") == p.state().getParameter ("below.cutoff")->convertFrom0to1 (p.state().getParameter ("below.cutoff")->getDefaultValue()),
               "and starts the rest from Init");
        ParalluxProcessor q; juce::Random s (7); q.randomise (s);
        ParalluxProcessor w; juce::Random t (7); w.randomise (t);
        bool same = true; for (const char* id : kIds) same = same && get (q, id) == get (w, id);
        check (same, "the same seed gives the same setting");
    }

    // Fifty presses on a drum loop with a held chord: every one bounded, heard and still there in mono.
    Audio in (2, 48000 * 3);
    {
        unsigned rng = 3;
        for (int i = 0; i < in.getNumSamples(); ++i)
        {
            const double t = double (i % 24000) / 48000.0, u = double (i) / 48000.0;
            rng = rng * 1664525u + 1013904223u;
            const double kick = 0.5 * std::sin (6.283185307179586 * 55 * t * (1 + 2 * std::exp (-t * 40))) * std::exp (-t * 18);
            const double hat = (i % 12000 < 1200 ? 0.15 * (double (rng >> 8) / 8388608.0 - 1.0) * std::exp (-double (i % 12000) / 300.0) : 0.0);
            const double chord = 0.06 * (std::sin (6.283185307179586 * 220 * u) + std::sin (6.283185307179586 * 277 * u) + std::sin (6.283185307179586 * 330 * u));
            in.setSample (0, i, float (kick + hat + chord + 0.03 * std::sin (6.283185307179586 * 440 * u)));
            in.setSample (1, i, float (kick + hat + chord - 0.03 * std::sin (6.283185307179586 * 440 * u)));
        }
    }
    double inPower = 0; for (int i = 48000; i < in.getNumSamples(); ++i) inPower += double (in.getSample (0, i)) * in.getSample (0, i) + double (in.getSample (1, i)) * in.getSample (1, i);
    int good = 0; double loudest = -1e9, quietest = 1e9, worstFold = 0, topPeak = 0; std::string bad;
    int moved = 0, axes = 0;
    for (int seed = 1; seed <= 50; ++seed)
    {
        ParalluxProcessor p; juce::Random r (juce::int64 (seed) * 0x9E3779B97F4A7C15LL); r.nextInt(); p.randomise (r);
        if (get (p, "macro.axis") != 0.0f) ++axes;
        for (const char* id : kIds) { auto* q = p.state().getParameter (id); if (q->getValue() != q->getDefaultValue()) { ++moved; break; } }
        prepare (p, 2, 2, 256);
        const Audio o = play (p, in, 2, 256);
        double e = 0, fold = 0, peak = 0; bool finite = true;
        for (int i = 48000; i < o.getNumSamples(); ++i)
        {
            const double a = o.getSample (0, i), b = o.getSample (1, i);
            finite = finite && std::isfinite (a) && std::isfinite (b);
            e += a * a + b * b; fold += 0.5 * (a + b) * (a + b); peak = std::max ({ peak, std::fabs (a), std::fabs (b) });
        }
        const double level = 10 * std::log10 (e / inPower), folded = 10 * std::log10 (fold / (0.5 * e));
        loudest = std::max (loudest, level); quietest = std::min (quietest, level); worstFold = std::min (worstFold, folded); topPeak = std::max (topPeak, peak);
        const bool ok = finite && peak <= 1.0 && level > -18.0 && level < 6.0 && folded > -6.0;
        if (ok) ++good; else bad += " " + std::to_string (seed) + " (" + std::to_string (level) + " dB, fold " + std::to_string (folded) + ")";
    }
    check (good == 50, "50 presses of Rand: every one bounded, heard and there in mono:" + (bad.empty() ? std::string (" all") : bad)
                       + "; level " + std::to_string (quietest) + " to " + std::to_string (loudest) + " dB, mono fold at worst " + std::to_string (worstFold)
                       + " dB, peak " + std::to_string (topPeak));
    check (moved == 50 && axes > 15 && axes < 45, "and every one is somewhere new (" + std::to_string (axes) + " of 50 off Land)");
}

// The front panel's macros (Stage F-1): neutral at their defaults, and each scales what the
// Advanced pages set.
// John, 2026-12-06: "the knobs dont seem to control their parameters". From Init, how far each
// front-panel control moves the sound, in dB of difference against what Init gives.
void heardFromInit()
{
    Audio in = noise (2, 96000);
    for (int i = 0; i < in.getNumSamples(); ++i)
        for (int c = 0; c < 2; ++c) in.setSample (c, i, in.getSample (c, i) * 0.5f + 0.2f * float (std::sin (2.0 * 3.14159265 * 220.0 * i / 48000.0)));
    auto render = [&] (std::initializer_list<std::pair<const char*, float>> to)
    {
        ParalluxProcessor p;
        prepare (p, 2, 2, 256);
        for (auto [id, v] : to) set (p, id, v);
        return play (p, in, 2, 256);
    };
    const Audio init = render ({});
    for (auto [name, id, v] : std::initializer_list<std::tuple<const char*, const char*, float>> {
             { "Shimmer/Texture 50%", "macro.shine", 50.0f }, { "Shimmer/Texture 100%", "macro.shine", 100.0f }, { "Grains 50%", "grain.mix", 50.0f }, { "Grains 100%", "grain.mix", 100.0f },
             { "Brightness +100%", "tone.bright", 100.0f }, { "Brightness -100%", "tone.bright", -100.0f }, { "Depth (Far) 50%", "macro.depth", 50.0f }, { "Depth (Far) 100%", "macro.depth", 100.0f },
             { "Width 200%", "macro.width", 200.0f }, { "Width 0%", "macro.width", 0.0f } })
    {
        const Audio o = render ({ { id, v } });
        double d = 0, e = 0;
        for (int c = 0; c < 2; ++c)
            for (int i = 48000; i < o.getNumSamples(); ++i) { const double x = o.getSample (c, i) - init.getSample (c, i); d += x * x; e += double (init.getSample (c, i)) * init.getSample (c, i); }
        const double db = 10 * std::log10 (d / e + 1e-30);
        std::printf ("  heard from Init: %-20s %7.1f dB\n", name, db);
        check (db > -40.0, std::string ("from Init, ") + name + " is heard");
    }
}

void macros()
{
    {
        ParalluxProcessor p;
        set (p, { { "width.low", 60.0f }, { "width.mid", 120.0f }, { "width.high", 180.0f }, { "dist.low", 0.0f }, { "dist.mid", 40.0f }, { "dist.high", 100.0f },
                  { "shimmer.left", 30.0f }, { "shimmer.centre", 50.0f }, { "shimmer.right", 80.0f }, { "tex.level", -30.0f } });
        const auto a = p.settings();
        auto pc = [&p] (const char* id) { return get (p, id) / 100.0f; };
        auto same = [] (float x, float y) { return std::fabs (x - y) < 1e-6f; };
        check (same (a.widthLow, pc ("width.low")) && same (a.width, pc ("width.mid")) && same (a.widthHigh, pc ("width.high")) && same (a.distLow, pc ("dist.low"))
               && same (a.dist, pc ("dist.mid")) && same (a.distHigh, pc ("dist.high")) && same (a.halo.left, pc ("shimmer.left")) && same (a.halo.centre, pc ("shimmer.centre"))
               && same (a.halo.right, pc ("shimmer.right")) && same (a.texture.levelDb, get (p, "tex.level")),
               "at their defaults the macros leave every value as the Advanced pages set it (the null test below shows it is bit for bit)");
        set (p, "macro.width", 50.0f);
        auto b = p.settings();
        check (std::fabs (b.widthLow - 0.3f) < 1e-6f && std::fabs (b.width - 0.6f) < 1e-6f && std::fabs (b.widthHigh - 0.9f) < 1e-6f, "Width at 50% halves every band's width");
        set (p, "macro.width", 200.0f);
        b = p.settings();
        check (std::fabs (b.widthLow - 1.2f) < 1e-6f && b.width == 2.0f && b.widthHigh == 2.0f, "Width at 200% doubles them, never past 200%");
        set (p, "macro.width", 0.0f);
        check (p.settings().widthLow == 0.0f && p.settings().width == 0.0f && p.settings().widthHigh == 0.0f, "Width at 0% is mono");
        set (p, { { "macro.width", 100.0f }, { "macro.depth", 50.0f } });
        b = p.settings();
        check (std::fabs (b.distLow - 0.5f) < 1e-6f && std::fabs (b.dist - 0.7f) < 1e-6f && b.distHigh == 1.0f, "Depth at 50% takes every band halfway to as far as it goes");
        set (p, "macro.depth", 100.0f);
        check (p.settings().distLow == 1.0f && p.settings().dist == 1.0f, "Depth at 100% is as far as they go");
        set (p, { { "macro.depth", 0.0f }, { "macro.shimtex", 50.0f } });
        b = p.settings();
        check (std::fabs (b.halo.centre - 0.25f) < 1e-6f && std::fabs (b.halo.right - 0.4f) < 1e-6f && std::fabs (b.texture.levelDb - (-30.0f - 6.0206f)) < 1e-3f,
               "Shimmer and Texture at 50% halves the shimmer sends and turns the bed down 6 dB");
        {
            ParalluxProcessor h;
            set (h, { { "macro.shine", 100.0f }, { "macro.axis", -100.0f } });
            auto s = h.settings();
            check (s.shimmer.interval == 3 && s.texture.type == px::TextureType::tape && std::fabs (s.texture.levelDb + 38.0f) < 1e-3f,
                   "Shimmer/Texture at the bottom of Hell: minor thirds and a tape bed 10 dB up (D-108)");
            set (h, "macro.axis", -80.0f);
            s = h.settings();
            check (s.shimmer.interval == 12 && s.texture.type != px::TextureType::tape && s.texture.levelDb > -48.0f && s.texture.levelDb < -38.0f,
                   "above halfway into Hell: the octave still, the bed already rising");
            set (h, { { "macro.axis", -100.0f }, { "below.mode", 1.0f } });
            s = h.settings();
            check (s.shimmer.interval == 12 && std::fabs (s.texture.levelDb + 48.0f) < 1e-3f, "Deep Sea is as it was");
            set (h, { { "below.mode", 0.0f }, { "shimmer.interval", 5.0f } });
            check (h.settings().shimmer.interval == 19, "an interval set on the Advanced page is kept in Hell");
            set (h, { { "shimmer.interval", 4.0f }, { "macro.shine", 0.0f } });
            check (h.settings().shimmer.interval == 12 && h.settings().texture.levelDb <= -60.5f, "at 0% Hell gets nothing from it");
        }
        set (p, "macro.shimtex", 0.0f);
        b = p.settings();
        check (b.halo.left == 0.0f && b.halo.centre == 0.0f && b.halo.right == 0.0f && b.texture.levelDb <= -60.5f, "at 0% neither: no shimmer sent, the bed off");
    }

    // The null holds with the macros at their defaults, and they are heard when moved.
    Audio in (2, 48000);
    for (int i = 0; i < in.getNumSamples(); ++i)
    {
        const double u = double (i) / 48000.0;
        in.setSample (0, i, float (0.3 * std::sin (6.283185307179586 * 220 * u) + 0.1 * std::sin (6.283185307179586 * 3100 * u)));
        in.setSample (1, i, float (0.3 * std::sin (6.283185307179586 * 220 * u) - 0.1 * std::sin (6.283185307179586 * 3100 * u)));
    }
    {
        ParalluxProcessor p; prepare (p, 2, 2, 256);
        const Audio o = play (p, in, 2, 256);
        check (largest (o, 0, in, 0) < 1e-6 && largest (o, 1, in, 1) < 1e-6, "with the macros at their defaults the plugin still nulls");
    }
    {
        ParalluxProcessor p; set (p, "macro.width", 0.0f); prepare (p, 2, 2, 256);
        const Audio o = play (p, in, 2, 256);
        check (sideLevel (o, 24000) < sideLevel (in, 24000) - 40.0, "Width at 0% is heard: the sides are gone");
    }
    {
        ParalluxProcessor p; set (p, "macro.depth", 100.0f); prepare (p, 2, 2, 256);
        const Audio o = play (p, in, 2, 256);
        check (largest (o, 0, in, 0, 24000) > 0.01, "Depth at 100% is heard");
    }
}

// The front panel (Stage F-1b): it opens first, every control on it can be read and reached and
// does what it says, nothing covers anything, and ADVANCED goes to the pages and back.
// Stage F-2 (D-131): the Meters page. The goniometer reads what the processor played, in order,
// one sample in two; the bars read the measurement core's width for each band.
void metersPage()
{
    ParalluxProcessor p;
    set (p, "out.limit", 0.0f);
    prepare (p, 2, 2, 256);
    // Where a pair lands: mono straight up, left alone up and to the left, out of phase across.
    {
        const auto mono = px::ui::Goniometer::place (0.5f, 0.5f), left = px::ui::Goniometer::place (0.5f, 0.0f), anti = px::ui::Goniometer::place (0.5f, -0.5f);
        check (std::abs (mono.x) < 1.0e-6f && mono.y < -0.7f && left.x < 0.0f && left.y < 0.0f && std::abs (anti.y) < 1.0e-6f && anti.x < -0.7f,
               "goniometer: mono is straight up, left alone up and left, out of phase flat across");
    }
    px::ui::Goniometer gonio (p);
    px::ui::WidthBars bars (p);
    gonio.take();
    check (gonio.points() == 0 && gonio.describe() == "No sound", "before anything plays it has nothing, and says so");
    // A ramp on the left, nothing on the right: the last points are the last samples, every other one.
    {
        Audio a (2, 4096);
        for (int i = 0; i < 4096; ++i) { a.setSample (0, i, float (i) * 1.0e-4f); a.setSample (1, i, 0.0f); }
        const auto out = play (p, a, 2, 256);
        std::array<float, ParalluxProcessor::kScope> l {}, r {};
        const int n = p.scope (l, r);
        bool stepped = n == ParalluxProcessor::kScope;
        for (int i = 1; i < n && stepped; ++i) stepped = std::abs ((l[size_t (i)] - l[size_t (i - 1)]) - 2.0e-4f) < 2.0e-5f;
        check (stepped && std::abs (l[size_t (n - 1)] - out.getSample (0, 4094)) < 1.0e-5f, "the scope keeps the last 1024 pairs, one in two, oldest first");
        gonio.take();
        check (gonio.points() == ParalluxProcessor::kScope && gonio.describe().contains ("leaning left"), "and a sound on the left leans left: " + gonio.describe().toStdString());
    }
    auto feed = [&] (double mid, double side, double hz)
    {
        Audio a (2, 96000);
        for (int i = 0; i < 96000; ++i)
        {
            const double w = 6.283185307179586 * hz * i / 48000.0;
            a.setSample (0, i, float (mid * std::sin (w) + side * std::cos (w)));
            a.setSample (1, i, float (mid * std::sin (w) - side * std::cos (w)));
        }
        (void) play (p, a, 2, 256);
    };
    feed (0.3, 0.0, 720.0);
    gonio.take();
    check (gonio.describe().startsWith ("0% side") && bars.percent (1) == 0, "mono: the goniometer 0% side, the mid bar 0%");
    feed (0.3, 0.3, 720.0);
    gonio.take();
    check (bars.percent (1) == 50 && gonio.describe().startsWith ("50% side"), "half side: the mid bar and the goniometer both 50%");
    check (! bars.quiet (1) && bars.quiet (0) && bars.quiet (2), "a tone in the mids: the low and high bands only leak, and read as quiet");
    check (bars.describe().contains ("Low quiet"), "and a screen reader hears that too");
    check (bars.describe().contains ("mid 50%") && bars.describe().contains ("Correlation"), "and a screen reader hears it: " + bars.describe().toStdString());
    feed (0.0, 0.3, 14000.0);
    check (bars.percent (2) >= 98, "all side in the highs: the high bar full, " + std::to_string (bars.percent (2)) + "%");
    // A quiet mix is turned up to be seen, no more than eight times.
    feed (0.003, 0.003, 720.0);
    for (int i = 0; i < 200; ++i) gonio.take();
    check (gonio.gain() > 7.9f && gonio.gain() <= 8.0f, "a mix at -50 dB is shown turned up eight times");
    feed (0.3, 0.3, 720.0);
    gonio.take();
    check (gonio.gain() < 3.0f, "and as soon as it is loud, turned back down");
    for (juce::Component* c : { static_cast<juce::Component*> (&gonio), static_cast<juce::Component*> (&bars) })
    {
        // Built as the window would ask for it (JUCE gives one out only to a component on screen).
        const auto h = c == &gonio ? gonio.createAccessibilityHandler() : bars.createAccessibilityHandler();
        check (h != nullptr && h->getValueInterface() != nullptr && h->getValueInterface()->isReadOnly() && h->getValueInterface()->getCurrentValueAsString().isNotEmpty()
               && c->getDescription().isNotEmpty(),
               c->getTitle().toStdString() + ": a screen reader reads its value, and it has its description");
    }
}

void frontPanel (const char* picture)
{
    ParalluxProcessor p;
    std::unique_ptr<juce::AudioProcessorEditor> e (p.createEditor());
    auto* ed = dynamic_cast<ParalluxEditor*> (e.get());
    check (ed != nullptr && ed->frontShown() && e->getWidth() == 1240 && e->getHeight() == 820, "the window opens on the front panel, 1240 by 820 (D-126)");
    if (ed == nullptr || ed->frontPanel() == nullptr) return;
    auto* f = ed->frontPanel();
    int shown = 0;
    juce::Component* corner = nullptr;
    for (auto* c : e->getChildren())
        if (dynamic_cast<juce::ResizableCornerComponent*> (c) != nullptr) corner = c;
        else if (c != f && c->isVisible()) ++shown;
    check (shown == 0, "and nothing of the pages behind it is there for the keyboard or a screen reader");

    // Step 5d (D-130): any size from 75% to 200%, the same shape, the panel scaled as one piece.
    {
        check (corner != nullptr && corner->isVisible() && corner->getTitle() == "Window Size" && corner->getDescription().isNotEmpty(),
               "the window's corner resizes it, and says so");
        auto* c = e->getConstrainer();
        check (c != nullptr && c->getMinimumWidth() == 930 && c->getMinimumHeight() == 615 && c->getMaximumWidth() == 2480 && c->getMaximumHeight() == 1640
               && std::abs (c->getFixedAspectRatio() - 1240.0 / 820.0) < 1.0e-9, "from 930 x 615 to 2480 x 1640, always 1240 to 820");
        for (float sc : { 0.75f, 1.5f, 2.0f, 1.0f })
        {
            ed->setScale (sc);
            const auto inWindow = e->getLocalArea (f, f->getLocalBounds());
            check (e->getWidth() == juce::roundToInt (1240 * sc) && e->getHeight() == juce::roundToInt (820 * sc) && f->getWidth() == 1240 && f->getHeight() == 820
                   && inWindow == e->getLocalBounds() && std::abs (ed->scale() - sc) < 1.0e-6f && std::abs (px::ui::windowScale() - sc) < 1.0e-6f,
                   "at " + std::to_string (juce::roundToInt (sc * 100)) + "% the panel, laid out at its own size, fills the window");
        }
        ed->setScale (3.0f);
        const bool big = e->getWidth() == 2480;
        ed->setScale (0.25f);
        check (big && e->getWidth() == 930, "no bigger than 200%, no smaller than 75%");
        ed->setScale (1.5f);
        // The pointer lands where it is drawn: a point on the Axis, at 150%, is at 1.5 times its place.
        juce::Component* axis = nullptr;
        for (auto* k : f->getChildren()) if (k->getTitle() == "Axis") axis = k;
        if (axis != nullptr)
        {
            const auto own = f->getLocalPoint (axis, axis->getLocalBounds().getCentre());
            const auto mid = e->getLocalPoint (axis, axis->getLocalBounds().getCentre());
            // (The window itself is never shown in the tests, so it is the panel that is asked.)
            check (std::abs (mid.x - own.x * 1.5f) <= 1.0f && std::abs (mid.y - own.y * 1.5f) <= 1.0f && f->getComponentAt (f->getLocalPoint (e.get(), mid)) == axis,
                   "and at 150% a point on the Axis is at 1.5 times its place, and finds it");
        }
        else check (false, "the Axis is on the panel");
        if (picture != nullptr)
        {
            const auto out = juce::File::getCurrentWorkingDirectory().getChildFile ("front-150.png");
            out.deleteFile();
            juce::FileOutputStream st (out);
            juce::PNGImageFormat().writeImageToStream (e->createComponentSnapshot (e->getLocalBounds()), st);
        }
        ed->setScale (1.0f);
    }

    std::vector<juce::Component*> controls;
    for (auto* c : f->getChildren()) if (dynamic_cast<px::ui::Drawer*> (c) == nullptr && c != &f->updateButton()) controls.push_back (c);     // (that one is hidden but for updateNotice())
    check (controls.size() == 26, "the front panel has its twenty-three controls (In since D-168), the world, the guard light and Hide (it has " + std::to_string (controls.size()) + ")");
    std::vector<juce::String> titles;
    for (auto* c : controls)
    {
        const std::string name = c->getTitle().toStdString();
        check (c->getTitle().isNotEmpty() && c->getDescription().isNotEmpty() && c->getHelpText().isNotEmpty(), "front: a title and a description: " + name);
        check (c->isAccessible() && c->createAccessibilityHandler() != nullptr, "front: an accessibility handler: " + name);
        check (c->isVisible() && ! c->getBounds().isEmpty() && f->getLocalBounds().contains (c->getBounds()), "front: seen, and inside the window: " + name);
        for (auto* o : controls)
            check (o == c || ! o->getBounds().intersects (c->getBounds()), "front: not overlapping: " + name + " and " + o->getTitle().toStdString());
        titles.push_back (c->getTitle());
    }
    std::sort (titles.begin(), titles.end());
    check (std::adjacent_find (titles.begin(), titles.end()) == titles.end(), "front: no two controls are announced alike");

    auto find = [&] (const char* title) -> juce::Component* { for (auto* c : controls) if (c->getTitle() == title) return c; return nullptr; };
    // A plain button runs what a click runs; a switch is flipped with its click message, which is
    // what its parameter listens for. (JUCE runs no message loop in a plugin's tests.)
    auto press = [&] (const char* title)
    {
        auto* b = dynamic_cast<juce::Button*> (find (title));
        if (b == nullptr) { check (false, std::string ("there is a button ") + title); return; }
        if (b->getClickingTogglesState()) b->setToggleState (! b->getToggleState(), juce::sendNotificationSync);
        else if (b->onClick) b->onClick();
    };

    // The dials and the Axis are the parameters themselves.
    for (auto [title, id, to] : std::initializer_list<std::tuple<const char*, const char*, float>> {
             { "Axis", "macro.axis", -40.0f }, { "Shimmer/Texture", "macro.shine", 30.0f }, { "Grain Mix", "grain.mix", 25.0f },
             { "Brightness", "tone.bright", 50.0f }, { "Dry/Wet", "out.mix", 70.0f }, { "Output Trim", "out.trim", -6.0f } })
    {
        auto* s = dynamic_cast<juce::Slider*> (find (title));
        check (s != nullptr, std::string ("front: there is a dial or slider for ") + title);
        if (s == nullptr) continue;
        s->setValue (to, juce::sendNotificationSync);
        check (std::fabs (get (p, id) - to) < 0.051f, std::string ("front: ") + title + " moves " + id);
        set (p, id, 0.0f);
        check (std::fabs (float (s->getValue()) - get (p, id)) < 0.051f, std::string ("front: and follows it: ") + title);
    }

    // The D-pad steps Width and Depth; Land, the switches, A/B and the presets.
    set (p, { { "macro.width", 100.0f }, { "macro.depth", 0.0f }, { "dist.low", 0.0f }, { "dist.mid", 30.0f }, { "dist.high", 95.0f } });
    press ("Wider"); press ("Wider");
    check (get (p, "macro.width") == 120.0f, "Wider twice: Width 120%");
    press ("Narrower");
    check (get (p, "macro.width") == 110.0f, "Narrower: 110%");
    press ("Farther");
    check (get (p, "dist.low") == 10.0f && get (p, "dist.mid") == 40.0f && get (p, "dist.high") == 100.0f && get (p, "macro.depth") == 0.0f,
           "Farther: every band's Distance 10% farther, none past 100%");
    press ("Nearer"); press ("Nearer");
    check (get (p, "dist.low") == 0.0f && get (p, "dist.mid") == 20.0f && get (p, "dist.high") == 80.0f, "Nearer twice: 20% nearer, none under 0%");
    set (p, "macro.axis", 55.0f);
    press ("Land");
    check (get (p, "macro.axis") == 0.0f, "Land puts the Axis back at 0");
    press ("Below Place");
    check (get (p, "below.mode") == 1.0f, "the Subterranean switch goes to Water");
    press ("Keep Level");
    check (get (p, "axis.level") == 0.0f, "Keep Level turns off");
    // A and B (D-126): a double-click saves into the slot, a click brings it back.
    auto* ballA = dynamic_cast<px::ui::SlotBall*> (find ("A"));
    auto* ballB = dynamic_cast<px::ui::SlotBall*> (find ("B"));
    check (ballA != nullptr && ballB != nullptr, "A and B are there");
    if (ballA == nullptr || ballB == nullptr) return;
    check (ballA->getDescription().contains ("Double-click to save") && ballA->getDescription().contains ("click to bring it back"), "A says how it works");
    check (! p.slotFilled (0) && ! p.slotFilled (1) && p.slot() == -1, "A and B start empty");
    auto click = [] (px::ui::SlotBall* b, int clicks)
    {
        // A real mouse: down and up, the second as a double-click, then the waiting out.
        const auto src = juce::Desktop::getInstance().getMainMouseSource();
        const juce::Point<float> at (10, 10);
        const auto t = juce::Time::getCurrentTime();
        for (int i = 1; i <= clicks; ++i)
        {
            const juce::MouseEvent down (src, at, juce::ModifierKeys::leftButtonModifier, 1.0f, 0, 0, 0, 0, b, b, t, at, t, i, false);
            const juce::MouseEvent up (src, at, {}, 1.0f, 0, 0, 0, 0, b, b, t, at, t, i, false);
            static_cast<juce::Component*> (b)->mouseDown (down); static_cast<juce::Component*> (b)->mouseUp (up);
        }
        const double until = juce::Time::getMillisecondCounterHiRes() + juce::MouseEvent::getDoubleClickTimeout() + 200;
        while (juce::Time::getMillisecondCounterHiRes() < until) { juce::Timer::callPendingTimersSynchronously(); juce::Thread::sleep (10); }
    };
    set (p, "width.mid", 150.0f);
    click (ballA, 1);
    check (get (p, "width.mid") == 150.0f && p.slot() == -1, "clicking an empty one changes nothing");
    click (ballA, 2);
    check (p.slotFilled (0) && ! p.slotFilled (1) && p.slot() == 0 && get (p, "width.mid") == 150.0f, "a double-click saves into A, changing nothing heard");
    set (p, "width.mid", 40.0f);
    click (ballB, 2);
    check (p.slotFilled (1) && p.slot() == 1 && get (p, "width.mid") == 40.0f, "and into B");
    set (p, "width.mid", 90.0f);
    click (ballA, 1);
    check (p.slot() == 0 && get (p, "width.mid") == 150.0f, "a click brings A back as it was saved");
    set (p, "width.mid", 60.0f);
    click (ballA, 2);
    click (ballB, 1); click (ballA, 1);
    check (get (p, "width.mid") == 60.0f, "a double-click saves what was there, never A's old one brought back first");
    if (auto h = ballB->createAccessibilityHandler()) h->getActions().invoke (juce::AccessibilityActionType::press);
    check (p.slot() == 1 && get (p, "width.mid") == 40.0f, "for a screen reader, B comes back at once");
    ballA->keyPressed (juce::KeyPress (juce::KeyPress::returnKey, juce::ModifierKeys::shiftModifier, 0));
    check (p.slot() == 0 && get (p, "width.mid") == 40.0f, "Shift+Enter saves");
    if (auto h = ballB->createAccessibilityHandler())
    {
        check (h->getActions().contains (juce::AccessibilityActionType::press) && h->getActions().contains (juce::AccessibilityActionType::showMenu), "a screen reader has both");
        set (p, "width.mid", 70.0f);
        h->getActions().invoke (juce::AccessibilityActionType::showMenu);
        set (p, "width.mid", 10.0f);
        h->getActions().invoke (juce::AccessibilityActionType::press);
        check (get (p, "width.mid") == 70.0f, "its menu saves and its press brings back");
    }
    {
        ParalluxProcessor q; load (q, save (p));
        check (q.slotFilled (0) && q.slotFilled (1) && q.slot() == 1 && get (q, "width.mid") == 70.0f, "a project keeps A and B and which was last");
        q.recallSlot (0);
        check (get (q, "width.mid") == 40.0f, "and A comes back from it");
    }
    {
        // A project from before D-125, when A/B switched between two live setups, B in use.
        ParalluxProcessor old;
        set (old, "width.mid", 70.0f);
        auto tree = old.state().copyState();
        tree.setProperty ("stateVersion", 19, nullptr);    // D-125 kept the version: the "setup" property marks it
        tree.setProperty ("setup", 1, nullptr);
        juce::ValueTree other { "OTHER_SETUP" };
        for (const auto& v : old.state().copyState())
        {
            auto c = v.createCopy();
            if (c["id"].toString() == "width.mid") c.setProperty ("value", 120.0f, nullptr);
            other.appendChild (c, nullptr);
        }
        tree.appendChild (other, nullptr);
        juce::MemoryBlock block;
        if (auto xml = tree.createXml()) juce::AudioProcessor::copyXmlToBinary (*xml, block);
        ParalluxProcessor q; q.setStateInformation (block.getData(), int (block.getSize()));
        check (get (q, "width.mid") == 70.0f && q.slot() == 1 && q.slotFilled (0) && q.slotFilled (1), "an old project opens as it was, in B");
        q.recallSlot (0);
        check (get (q, "width.mid") == 120.0f, "its other setup is in A");
        q.recallSlot (1);
        check (get (q, "width.mid") == 70.0f, "and the one in use is in B");
    }
    press ("Next Preset");
    check (p.getCurrentProgram() == 1 && std::all_of (px::presets::kAll[1].values.begin(), px::presets::kAll[1].values.end(),
                                                [&] (auto& v) { return get (p, v.first) == float (v.second); }),
           "the next preset is chosen and set");
    press ("Previous Preset"); press ("Previous Preset");
    check (p.getCurrentProgram() == p.getNumPrograms() - 1, "and the arrows go round");
    // Pointed at, the preset bar and its arrows say the preset in use and what it sounds like (D-140).
    for (const char* title : { "Presets", "Next Preset", "Previous Preset" })
        if (auto* over = find (title))
        {
            const auto at = over->getLocalBounds().getCentre().toFloat();
            const auto now = juce::Time::getCurrentTime();
            f->mouseMove (juce::MouseEvent (juce::Desktop::getInstance().getMainMouseSource(), at, juce::ModifierKeys(), 0.0f, 0.0f, 0.0f, 0.0f, 0.0f,
                                            over, over, now, at, now, 0, false));
            const auto box = dynamic_cast<px::ui::Console*> (f)->dialogue();
            check (box.first == p.getProgramName (p.getCurrentProgram()) && box.second == px::presets::kAll[p.getCurrentProgram()].description,
                   std::string ("pointed at ") + title + ", the box says the preset and what it sounds like");
        }
        else check (false, std::string ("there is a control ") + title);
    {
        // And away again, over the panel itself, so the box goes back to what it says unpointed.
        const auto now = juce::Time::getCurrentTime();
        f->mouseMove (juce::MouseEvent (juce::Desktop::getInstance().getMainMouseSource(), {}, juce::ModifierKeys(), 0.0f, 0.0f, 0.0f, 0.0f, 0.0f,
                                        f, f, now, {}, now, 0, false));
        check (dynamic_cast<px::ui::Console*> (f)->dialogue().first == dynamic_cast<px::ui::Console*> (f)->zone(), "pointed away, the box says where it is");
    }
    {
        auto* c = dynamic_cast<px::ui::Console*> (f);
        set (p, { { "macro.axis", 0.0f }, { "below.mode", 0.0f } });
        check (c->zone() == "Land", "at 0 the box says Land");
        set (p, "macro.axis", -90.0f);
        check (c->zone() == "Underworld", "at -90 in Earth, the Underworld");
        set (p, "below.mode", 1.0f);
        check (c->zone() == "Deep Sea", "and in Water, the deep sea");
        set (p, "macro.axis", 70.0f);
        check (c->zone() == "Space", "at +70, Space");
    }

    // The world (step 2): it shows where the Axis is, gliding there rather than jumping, the place
    // under the ground changes with the switch, and its name is the box's.
    {
        auto& w = dynamic_cast<px::ui::Console*> (f)->screen();
        auto run = [&] (int frames) { for (int i = 0; i < frames; ++i) w.advance(); };
        set (p, { { "macro.axis", 0.0f }, { "below.mode", 0.0f } });
        run (30);
        check (w.shownAxis() == 0.0f && w.shownZone() == "Land", "the world stands on Land at 0");
        set (p, "macro.axis", 100.0f);
        run (1);
        check (w.shownAxis() > 10.0f && w.shownAxis() < 90.0f, "a jump of the Axis is a glide in the world, not a cut");
        run (8);
        check (w.shownAxis() > 95.0f, "which is nearly there in a quarter of a second");
        run (30);
        check (w.shownAxis() == 100.0f && w.shownZone() == "Heaven", "and arrives: Heaven");
        set (p, { { "macro.axis", -100.0f }, { "below.mode", 1.0f } });
        run (60);
        check (w.shownWater() && w.shownZone() == "Deep Sea", "in Water at -100, the deep sea");
        // Every value the slider can take is a place in the column, and the order never turns back.
        float last = -1.0f;
        bool inside = true, down = true;
        for (int a = 100; a >= -100; --a)
        {
            const float y = px::ui::World::scrollAt (float (a));
            inside = inside && y >= 0.0f && y <= 624.0f - 104.0f;
            down = down && y >= last;
            last = y;
        }
        check (inside, "the window never runs off the column");
        check (down, "and moves one way only as the Axis goes down");

        // Step 5c. Reduced motion: no glide, and a still frame of where the Axis is (D-129).
        {
            px::ui::setReducedMotion (true, false);
            set (p, { { "macro.axis", 0.0f }, { "below.mode", 0.0f } });
            run (2);
            set (p, "macro.axis", 100.0f);
            run (1);
            check (w.shownAxis() == 100.0f && w.shownZone() == "Heaven", "reduced motion: the Axis's jump is a cut, not a glide");
            run (1);
            bool still = true;
            for (int i = 0; i < 60; ++i) { w.advance(); still = still && w.lastRepaintShare() == 0.0f; }
            check (still, "and then nothing moves: two seconds, not a block drawn again");
            set (p, "macro.axis", -100.0f);
            run (1);
            check (w.lastRepaintShare() > 0.0f && w.shownZone() == "Underworld", "a move of the Axis is still shown at once");
            px::ui::setReducedMotion (false, false);
            std::string seen;
            // Everywhere something moves of its own now, Land too: he breathes (D-151).
            for (float a : { 100.0f, 50.0f, 0.0f, -100.0f })
            {
                set (p, "macro.axis", a);
                run (60);
                int moving = 0;
                for (int i = 0; i < 60; ++i) { w.advance(); moving += w.lastRepaintShare() > 0.0f ? 1 : 0; }
                seen += std::to_string (int (a)) + ": " + std::to_string (moving) + "  ";
            }
            check (seen.find (": 0 ") == std::string::npos, "with motion back on, the world moves again (frames that moved, by Axis: " + seen + ")");
        }

        // D-151: he stands on the crust over Hell, breaks through at -70 and turns into the devil as he
        // does, with a flash and sparks; two points of give either way; Reduce Motion just puts him there.
        {
            set (p, { { "macro.axis", -60.0f }, { "below.mode", 0.0f } });
            run (60);
            check (w.shownForm() == "underground" && ! w.brokenThrough(), "at -60, bones, standing on the crust");
            set (p, "macro.axis", -72.0f);
            bool sawBreak = false, changedAsHeBroke = false;
            for (int i = 0; i < 30; ++i) { w.advance(); if (w.brokenThrough() && ! sawBreak) { sawBreak = true; changedAsHeBroke = w.shownForm() == "hell" && w.changing(); } }
            check (sawBreak && changedAsHeBroke, "past -70 he breaks through, and is the devil, changing, the frame he does");
            run (30);
            check (! w.changing() && w.shownForm() == "hell", "and the change is over within a second");
            set (p, "macro.axis", -69.0f);
            run (30);
            check (w.brokenThrough() && w.shownForm() == "hell", "back to -69 he stays through: no flicker at the line");
            set (p, "macro.axis", -66.0f);
            run (30);
            check (! w.brokenThrough() && ! w.holeShown() && w.shownForm() == "underground", "past -68 he is bones again, on the crust closed under him");
            set (p, "macro.axis", -40.0f);
            run (30);
            check (w.shownForm() == "underground", "and at -40 still bones, the crust mended");
            px::ui::setReducedMotion (true, false);
            set (p, "macro.axis", -100.0f);
            run (1);
            check (w.brokenThrough() && w.shownForm() == "hell" && ! w.changing(), "Reduce Motion: the devil at once, no fall and no flash");
            set (p, "macro.axis", 0.0f);
            run (1);
            check (w.shownForm() == "land" && ! w.changing(), "and back on Land at once");
            px::ui::setReducedMotion (false, false);
            set (p, "macro.axis", 30.0f);
            run (4);
            check (w.changing(), "with motion on, a change of form is shown");
            set (p, "macro.axis", -100.0f);
            set (p, "below.mode", 1.0f);
            run (60);
            check (! w.brokenThrough() && w.shownForm() == "deepsea", "in Water there is no crust, and the sea god as before");
            set (p, { { "macro.axis", 0.0f }, { "below.mode", 0.0f } });
            run (60);
        }

        // D-178: Land is a studio. He is held by its ceiling and its floor until each gives, each mends
        // behind him, and below it he rots as deep as the Axis is, with no flash, and heals coming up.
        {
            set (p, { { "macro.axis", 0.0f }, { "below.mode", 0.0f } });
            run (60);
            bool held = true;
            for (float a : { 5.0f, -3.0f, 11.0f, -1.0f, 0.0f }) { set (p, "macro.axis", a); run (30); held = held && ! w.throughCeiling() && ! w.throughFloor() && w.shownForm() == "land"; }
            check (held, "round 0, from -3 to +11, nothing breaks");
            set (p, "macro.axis", 13.0f);
            bool sawUp = false, changedUp = false;
            for (int i = 0; i < 30; ++i) { w.advance(); if (w.throughCeiling() && ! sawUp) { sawUp = true; changedUp = w.shownForm() == "sky" && w.changing(); } }
            check (sawUp && changedUp, "past +12 he breaks through the ceiling, and changes the frame he does");
            set (p, "macro.axis", 11.0f);
            run (30);
            check (w.throughCeiling() && w.shownForm() == "sky", "back to +11 he stays through: no flicker at the line");
            set (p, "macro.axis", 5.0f);
            run (30);
            check (! w.throughCeiling() && w.shownForm() == "land", "at +5 he is himself in the studio, the ceiling mended");
            set (p, "macro.axis", -5.0f);
            bool flashed = false, sawDown = false;
            for (int i = 0; i < 30; ++i) { w.advance(); sawDown = sawDown || w.throughFloor(); flashed = flashed || w.changing(); }
            check (sawDown && ! flashed && w.rottenness() < 0.05f, "past -4 he breaks through the floor, still the man, with no flash");
            float before = 0.0f;
            bool deeper = true;
            for (float a : { -12.0f, -20.0f, -28.0f, -36.0f, -46.0f }) { set (p, "macro.axis", a); for (int i = 0; i < 30; ++i) { w.advance(); flashed = flashed || w.changing(); } deeper = deeper && w.rottenness() > before + 0.1f; before = w.rottenness(); }
            check (deeper && before == 1.0f && ! flashed, "the deeper the more rotten, all bones by -46, and never a flash");
            set (p, "macro.axis", -20.0f);
            run (60);
            const float parked = w.rottenness();
            run (60);
            check (parked > 0.3f && parked < 0.5f && w.rottenness() == parked, "back up at -20 he has healed that far, and parked he stays as he is");
            set (p, "macro.axis", 0.0f);
            run (60);
            check (! w.throughFloor() && w.shownForm() == "land" && w.rottenness() == 0.0f, "and on Land he is whole, and the floor is");
            px::ui::setReducedMotion (true, false);
            bool atOnce = true;
            for (auto [a, form] : { std::pair<float, const char*> { 14.0f, "sky" }, { -20.0f, "underground" }, { 0.0f, "land" } })
            {
                set (p, "macro.axis", a);
                run (2);
                atOnce = atOnce && w.shownForm() == form && ! w.changing();
                w.advance();
                atOnce = atOnce && w.lastRepaintShare() == 0.0f;
            }
            check (atOnce, "Reduce Motion: through either way and back at once, and then still");
            px::ui::setReducedMotion (false, false);
            set (p, { { "macro.axis", 14.0f }, { "below.mode", 1.0f } });
            run (60);
            check (! w.throughCeiling() && w.shownForm() == "land", "in Water there is no ceiling: the island, and the sky from its edge as before");
            set (p, { { "macro.axis", 0.0f }, { "below.mode", 0.0f } });
            run (60);
        }

        // D-154: the critters keep the world under the ground moving: the worms and him at -20 (the
        // rabbit, which moved every frame, is gone, D-178), and the jellyfish at -100 in Water.
        {
            int burrow = 0, deep = 0;
            set (p, { { "macro.axis", -20.0f }, { "below.mode", 0.0f } });
            run (60);
            for (int i = 0; i < 60; ++i) { w.advance(); burrow += w.lastRepaintShare() > 0.0f ? 1 : 0; }
            set (p, { { "macro.axis", -100.0f }, { "below.mode", 1.0f } });
            run (60);
            for (int i = 0; i < 60; ++i) { w.advance(); deep += w.lastRepaintShare() > 0.0f ? 1 : 0; }
            check (burrow > 10 && deep == 60, "the worms dig and the jellyfish move every frame (" + std::to_string (burrow) + ", " + std::to_string (deep) + " of 60)");
            set (p, { { "macro.axis", 0.0f }, { "below.mode", 0.0f } });
            run (60);
        }
        set (p, "below.mode", 0.0f);
        for (auto [a, name] : std::initializer_list<std::pair<float, const char*>> { { 100, "Heaven" }, { 66, "Space" }, { 33, "Sky" }, { 0, "Land" },
                                                                                       { 10, "Land" }, { -40, "Underground" }, { -85, "Underworld" } })
        {
            set (p, "macro.axis", a);
            check (dynamic_cast<px::ui::Console*> (f)->zone() == name, std::string ("the box names ") + name + " where the world shows it");
        }

        // Step 3. The box folds to one line and the world grows into the room, and that is kept.
        auto* c = dynamic_cast<px::ui::Console*> (f);
        check (p.tipsShown() && c->box().getHeight() == 98 && w.getHeight() == 468, "the box starts open");
        press ("Hide or Show");
        check (! p.tipsShown() && w.rows() == 120 && w.getHeight() == 540 && c->box().getHeight() == 26, "Hide folds it to a line and the world is 72 px taller (16 rows at 4.5)");
        check (c->box().getY() > w.getBottom() && c->box().getBottom() < 677, "with the line under the world, inside the bezel");
        {
            ParalluxProcessor q; load (q, save (p));
            check (! q.tipsShown(), "a project keeps it folded");
        }
        bool inside120 = true;
        for (int a = 100; a >= -100; --a) { const float y = px::ui::World::scrollAt (float (a), 120); inside120 = inside120 && y >= 0.0f && y <= 624.0f - 120.0f; }
        check (inside120, "folded, the window still never runs off the column");
        press ("Hide or Show");
        check (p.tipsShown() && w.rows() == 104 && w.getHeight() == 468, "Show opens it again");

        // Held, the correlation meter makes what leaves the mono fold; let go, stereo again.
        prepare (p, 2, 2, 256);
        set (p, { { "macro.axis", 0.0f }, { "below.mode", 0.0f } });
        auto* lcd = dynamic_cast<px::ui::CorrelationLcd*> (find ("Correlation"));
        check (lcd != nullptr, "the correlation meter is there");
        if (lcd != nullptr)
        {
            const Audio in = noise (2, 4096);
            auto alike = [] (const Audio& o) { for (int i = 0; i < o.getNumSamples(); ++i) if (o.getSample (0, i) != o.getSample (1, i)) return false; return true; };
            check (! alike (play (p, in, 2, 256)), "stereo noise in is stereo out");
            lcd->hold (true);
            check (p.monoHolding() && alike (play (p, in, 2, 256)), "held: both sides are the fold");
            check (c->dialogue().first == "Mono", "and the box says so");
            lcd->hold (false);
            check (! p.monoHolding() && ! alike (play (p, in, 2, 256)), "let go: stereo again");
            auto h = lcd->createAccessibilityHandler();
            check (h != nullptr && h->getActions().invoke (juce::AccessibilityActionType::press) && p.monoHolding(), "a screen reader's press turns it on");
            if (h != nullptr) h->getActions().invoke (juce::AccessibilityActionType::press);
            check (! p.monoHolding(), "and off");
        }

        // The guard light: lit, and how much, while the guard pulls back a fold that cancels.
        auto* light = dynamic_cast<px::ui::GuardLight*> (find ("Guard"));
        check (light != nullptr, "the guard light is there");
        if (light != nullptr)
        {
            Audio in = noise (2, 48000);
            for (int i = 0; i < in.getNumSamples(); ++i) in.setSample (1, i, -0.9f * in.getSample (0, i));
            set (p, "out.corrGuard", 0.0f);
            (void) play (p, in, 2, 256);
            light->refresh();
            check (light->holding() == 0, "with the guard off it never lights");
            set (p, "out.corrGuard", 2.0f);
            (void) play (p, in, 2, 256);
            light->refresh();
            juce::Thread::sleep (1600);      // the D-pad, pressed above, has the box for a second and a half
            check (light->holding() > 0 && c->dialogue().second.contains ("guard is holding"), "Hard on a fold that cancels: lit, and the box says how much (holding " + std::to_string (light->holding()) + ", side " + std::to_string (p.signal().guardSide) + ", guard " + std::to_string (int (p.settings().guard)) + ")");
            set (p, "out.corrGuard", 0.0f);
        }

        // Pictures of the panel along the whole Axis, in both places, for looking at.
        if (picture != nullptr)
        {
            const juce::File base (juce::File::getCurrentWorkingDirectory().getChildFile (picture));
            int n = 0;
            for (auto [a, mode] : std::initializer_list<std::pair<float, float>> { { 0, 0 }, { 100, 0 }, { 66, 0 }, { 33, 0 }, { -40, 0 }, { -100, 0 }, { -40, 1 }, { -100, 1 }, { 0, 1 } })
            {
                set (p, { { "macro.axis", a }, { "below.mode", mode } });
                run (40);
                const auto out = n == 0 ? base : base.getSiblingFile (base.getFileNameWithoutExtension() + "-" + juce::String (n) + ".png");
                ++n;
                out.deleteFile();
                juce::FileOutputStream s (out);
                juce::PNGImageFormat().writeImageToStream (e->createComponentSnapshot (e->getLocalBounds()), s);
            }
            // Step 3: the guard holding, open; and folded, held for mono.
            auto shot = [&] (const char* name)
            {
                const auto out = base.getSiblingFile (base.getFileNameWithoutExtension() + name);
                out.deleteFile();
                juce::FileOutputStream s (out);
                juce::PNGImageFormat().writeImageToStream (e->createComponentSnapshot (e->getLocalBounds()), s);
            };
            set (p, { { "macro.axis", 40.0f }, { "below.mode", 0.0f }, { "out.corrGuard", 2.0f } });
            Audio in = noise (2, 48000);
            for (int i = 0; i < in.getNumSamples(); ++i) in.setSample (1, i, -0.9f * in.getSample (0, i));
            (void) play (p, in, 2, 256);
            run (40);
            if (light != nullptr) light->refresh();
            c->repaint();
            shot ("-guard.png");
            set (p, "out.corrGuard", 0.0f);
            press ("Hide or Show");
            if (lcd != nullptr) lcd->hold (true);
            run (2);
            shot ("-mono-folded.png");
            if (lcd != nullptr) lcd->hold (false);
            press ("Hide or Show");
        }
        set (p, { { "macro.axis", 0.0f }, { "below.mode", 0.0f } });
    }

    // The drawer (step 4a): ADVANCED opens it over the screen, in the same window.
    check (! f->drawerOpen(), "the drawer starts closed");
    press ("Advanced");
    check (ed->frontShown() && f->drawerOpen() && e->getWidth() == 1240 && e->getHeight() == 820, "ADVANCED opens the drawer, in the same window");
    auto& d = f->advancedDrawer();
    check (d.getBounds() == juce::Rectangle<int> (0, 0, 672, 584) && d.getBoundsInParent() == juce::Rectangle<int> (242, 20, 756, 657), "over the screen's bezel, its 672 x 584 drawn an eighth bigger (D-126)");
    for (const char* t : { "The World", "Presets", "Previous Preset", "Next Preset", "Hide or Show" })
        check (find (t) != nullptr && ! find (t)->isVisible(), std::string ("what it covers is out of the keyboard's way: ") + t);
    const auto tabs = d.tabs();
    check (tabs.size() == 9, "nine pages: the seven of the wireframes, Meters (D-131) and the EQ (D-197)");
    check (tabs.back()->getRight() <= d.closeButton().getX() - 4, "the nine tabs fit beside the X");
    std::vector<juce::Component*> heads (tabs.begin(), tabs.end());
    heads.push_back (&d.closeButton());
    for (auto* h : heads)
    {
        const std::string name = h->getTitle().toStdString();
        check (h->getTitle().isNotEmpty() && h->getDescription().isNotEmpty() && h->createAccessibilityHandler() != nullptr, "drawer: a title, a description and a handler: " + name);
        check (h->isVisible() && d.getLocalBounds().reduced (14).contains (h->getBounds()), "drawer: seen, inside: " + name);
        for (auto* o : heads) check (o == h || ! o->getBounds().intersects (h->getBounds()), "drawer: not overlapping: " + name + " and " + o->getTitle().toStdString());
    }
    auto fields = [&]
    {
        for (auto* k : d.controls (px::ui::Drawer::Envelopes))
            if (auto* b = dynamic_cast<juce::Button*> (k); b != nullptr && b->getTitle() == "Field Shapes") { b->onClick(); return; }
        check (false, "there is a button Field Shapes");
    };
    std::set<juce::String> reached;
    const juce::Rectangle<int> page (30, 74, 612, 444);
    for (int pg = 0; pg < int (tabs.size()); ++pg)
    {
        if (tabs[size_t (pg)]->onClick) tabs[size_t (pg)]->onClick();
        const std::string tab = tabs[size_t (pg)]->getTitle().toStdString();
        check (d.page() == pg && tabs[size_t (pg)]->getToggleState(), "its tab shows " + tab);
        std::vector<juce::Component*> cs;
        for (auto* c : d.controls (pg)) if (c->isVisible()) cs.push_back (c);
        check (! cs.empty(), tab + " has controls");
        int seen = 0;
        for (auto* c : d.getChildren()) if (c->isVisible()) ++seen;
        check (seen == int (cs.size()) + int (tabs.size()) + 1, tab + ": only its own controls are there for the keyboard (" + std::to_string (seen) + " seen)");
        // Every page's controls are counted, whichever band is chosen: the Field page shows one band's six at a time.
        if (pg == 1) { set (p, "space.link", 50.0f); d.refresh(); }      // room B's controls, shown once Link comes down
        // And the Envelopes page both ways round: the graph, and the four fields' own shapes (D-194).
        for (int band = 0; band < (pg == 0 ? 3 : pg == 5 ? 2 : 1); ++band)
        {
            if (pg == 5 && band == 1) fields();
            if (pg == 0) for (auto* c : d.controls (pg)) if (c->getTitle() == std::array<const char*, 3> { "Low Band", "Mid Band", "High Band" }[size_t (band)])
                if (auto* b = dynamic_cast<juce::Button*> (c); b != nullptr && b->onClick) b->onClick();
            // Shown for that band, or swapped in by its switch (Rate and Speed, as Sync has it).
            for (auto* c : d.controls (pg))
                if (c->isVisible() || c->getComponentID() == "pan.lfoHz" || c->getComponentID() == "pan.lfoRate"
                    || c->getComponentID() == "delay.ms" || c->getComponentID() == "delay.time")
                {
                    std::vector<juce::Component*> ids { c };
                    for (auto* k : c->getChildren()) ids.push_back (k);
                    for (auto* k : ids)
                    {
                        if (k->getComponentID().isNotEmpty() && p.state().getParameter (k->getComponentID()) != nullptr)
                            reached.insert (k->getComponentID());
                        // A dot on the Below curve moves a second setting up and down.
                        if (const auto also = k->getProperties()["also"].toString(); also.isNotEmpty() && p.state().getParameter (also) != nullptr)
                            reached.insert (also);
                    }
                }
        }
        if (pg == 5) fields();
        if (pg == 1) { set (p, "space.link", 100.0f); d.refresh(); }
        if (pg == 0) for (auto* c : d.controls (pg)) if (c->getTitle() == "Mid Band") if (auto* b = dynamic_cast<juce::Button*> (c); b != nullptr && b->onClick) b->onClick();
        for (auto* c : cs)
        {
            const std::string name = c->getTitle().toStdString();
            check (c->isVisible() && c->getTitle().isNotEmpty() && c->getDescription().isNotEmpty() && c->createAccessibilityHandler() != nullptr, tab + ": seen, with a title, a description and a handler: " + name);
            check (page.contains (c->getBounds()), tab + ": inside the page: " + name);
            for (auto* o : cs) check (o == c || ! o->getBounds().intersects (c->getBounds()), tab + ": not overlapping: " + name + " and " + o->getTitle().toStdString());
            if (c->getComponentID().isNotEmpty())
            {
                // The one dial that is three parameters has a name of its own (D-182).
                const bool all = c->getComponentID() == "space.send.mid.all";
                auto* q = p.state().getParameter (all ? juce::String ("space.send.mid") : c->getComponentID());
                check (q != nullptr && (all ? c->getTitle() == "Send" : q->getName (64) == c->getTitle()), tab + ": announced by its parameter's name: " + name);
            }
        }
        if (picture != nullptr)
        {
            const auto out = juce::File::getCurrentWorkingDirectory().getChildFile (picture).getSiblingFile ("drawer-" + juce::String (pg + 1) + ".png");
            out.deleteFile();
            juce::FileOutputStream st (out);
            juce::PNGImageFormat().writeImageToStream (e->createComponentSnapshot (e->getLocalBounds()), st);
        }
    }
    // Every parameter is on the front panel or on a page of the drawer.
    const std::vector<juce::String> onFront { "macro.axis", "macro.width", "macro.depth", "macro.shine", "tone.bright", "out.mix", "out.trim", "axis.level", "below.mode", "grain.mix" };
    for (auto* q : p.getParameters())
        if (auto* w = dynamic_cast<juce::AudioProcessorParameterWithID*> (q))
        {
            const bool front = std::find (onFront.begin(), onFront.end(), w->paramID) != onFront.end();
            check (front || reached.count (w->paramID) == 1, "reachable: " + w->paramID.toStdString());
        }

    // The Grains page (step 4h, wireframe 8).
    if (tabs[4]->onClick) tabs[4]->onClick();
    {
        auto title = [&] (const char* t) -> juce::Component* { for (auto* c : d.controls (4)) if (c->getTitle() == t) return c; return nullptr; };
        auto alphaOf = [&] (const char* id) { for (auto* c : d.controls (4)) if (c->getComponentID() == id) return c->getAlpha(); return -1.0f; };
        auto* cloud = dynamic_cast<px::ui::GrainCloud*> (title ("Grain Cloud"));
        auto* strip = dynamic_cast<px::ui::GrainCloud*> (title ("Grain Reach"));
        check (cloud != nullptr && strip != nullptr && cloud->isVisible() && strip->isVisible(), "Grains: the cloud and the strip it reaches back into");
        for (auto* id : { "grain.shape", "grain.freeze", "grain.scale", "grain.octave" })
        {
            bool seg = false;
            for (auto* c : d.controls (4)) if (c->getComponentID() == id) seg = dynamic_cast<px::ui::Segments*> (c) != nullptr;
            check (seg, std::string ("Grains: ") + id + " as segments");
        }
        set (p, "grain.mix", 0.0f); d.refresh();
        check (alphaOf ("grain.size") < 0.5f && alphaOf ("grain.room") < 0.5f && alphaOf ("grain.mix") == 1.0f, "Grains off: the grain dials dimmed, not the Mix");
        set (p, { { "grain.mix", 50.0f }, { "grain.density", 20.0f }, { "grain.pitch", 0.0f }, { "grain.spread", 100.0f }, { "grain.scale", 2.0f },
                  { "grain.panSpread", 0.0f }, { "grain.size", 120.0f } });
        d.refresh();
        check (alphaOf ("grain.size") == 1.0f, "and lit when it is on");
        if (cloud != nullptr)
        {
            const auto st = cloud->steps();
            check (std::find (st.begin(), st.end(), 7) != st.end() && std::find (st.begin(), st.end(), 2) == st.end() && std::find (st.begin(), st.end(), -24) != st.end(),
                   "Fifths: the lines at the fifths and octaves, not between");
            for (int i = 0; i <= 60; ++i) cloud->advance (1000.0 + i * 0.05);
            bool onScale = ! cloud->grains().empty(), centred = true;
            for (const auto& gr : cloud->grains())
            {
                onScale = onScale && std::find (st.begin(), st.end(), juce::roundToInt (gr.semis)) != st.end();
                centred = centred && gr.pan == 0.0f;
            }
            check (onScale && centred, "the grains drawn land on the scale's lines, and with Pan at 0 in the middle (" + std::to_string (cloud->grains().size()) + " drawn)");
            set (p, "grain.mix", 0.0f);
            for (int i = 1; i <= 40; ++i) cloud->advance (1003.0 + i * 0.05);
            check (cloud->grains().empty(), "with the Mix at 0, no new grains and the last die away");

            // Reduced motion (D-129): a still cloud from the same settings, the same every frame.
            px::ui::setReducedMotion (true, false);
            set (p, "grain.mix", 50.0f);
            cloud->advance (2000.0);
            const auto first = cloud->grains();
            for (int i = 1; i <= 40; ++i) cloud->advance (2000.0 + i * 0.05);
            bool same = first.size() == cloud->grains().size() && ! first.empty();
            for (size_t i = 0; same && i < first.size(); ++i)
                same = first[i].semis == cloud->grains()[i].semis && first[i].pan == cloud->grains()[i].pan;
            bool scaleOk = true;
            for (const auto& gr : cloud->grains()) scaleOk = scaleOk && std::find (st.begin(), st.end(), juce::roundToInt (gr.semis)) != st.end();
            check (same && scaleOk, "reduced motion: a still cloud, on the scale's lines, the same two seconds on (" + std::to_string (first.size()) + " grains)");
            set (p, "grain.mix", 0.0f);
            cloud->advance (2003.0);
            check (cloud->grains().empty(), "and empty when the grains are off");
            px::ui::setReducedMotion (false, false);
            cloud->advance (2004.0);
        }
        set (p, { { "grain.spread", 20.0f }, { "grain.panSpread", 60.0f }, { "grain.density", 8.0f } });
    }

    // The L C R page (step 4g, wireframe 7).
    if (tabs[2]->onClick) tabs[2]->onClick();
    {
        auto title = [&] (const char* t) -> juce::Component* { for (auto* c : d.controls (2)) if (c->getTitle() == t) return c; return nullptr; };
        auto shownId = [&] (const char* id) { for (auto* c : d.controls (2)) if (c->getComponentID() == id) return c->isVisible(); return false; };
        auto* echoes = dynamic_cast<px::ui::LcrView*> (title ("Echoes"));
        auto* climb = dynamic_cast<px::ui::LcrView*> (title ("Shimmer Passes"));
        check (echoes != nullptr && climb != nullptr && echoes->isVisible() && climb->isVisible(), "L C R: the echoes and the shimmer's climb");
        bool sends = true;
        for (auto* id : { "reverb.left", "reverb.centre", "reverb.right", "delay.left", "delay.centre", "delay.right", "shimmer.left", "shimmer.centre", "shimmer.right" })
            sends = sends && shownId (id);
        check (sends, "L C R: the nine sends, each a dial");
        set (p, "delay.sync", 1.0f); d.refresh();
        const bool noteShown = shownId ("delay.time") && ! shownId ("delay.ms");
        set (p, "delay.sync", 0.0f); d.refresh();
        check (noteShown && shownId ("delay.ms") && ! shownId ("delay.time"), "L C R: Time as a note while synced, in milliseconds while free");
        set (p, { { "delay.ms", 500.0f }, { "delay.feedback", 50.0f }, { "delay.pingpong", 100.0f }, { "delay.width", 100.0f }, { "delay.pan", 0.0f } });
        if (echoes != nullptr)
        {
            const auto list = echoes->echoList();
            check (list.size() >= 5 && std::fabs (list[0].at - 0.5f) < 1e-3f && std::fabs (list[1].at - 1.0f) < 1e-3f
                   && std::fabs (list[1].level - 0.5f) < 1e-3f && list[0].side * list[1].side < 0.0f,
                   "the echoes every 500 ms, half as loud each time, crossing from side to side");
            set (p, "delay.pingpong", 0.0f);
            check (std::fabs (echoes->echoList()[0].side) < 1e-4f, "with no ping-pong, they stay in the middle");
        }
        // The shimmer at its default, whatever preset an earlier test left it on (the last is a drum one, without shimmer).
        set (p, { { "delay.sync", 1.0f }, { "delay.ms", 250.0f }, { "delay.feedback", 25.0f }, { "delay.pingpong", 100.0f }, { "shimmer.amount", 50.0f } });
        if (climb != nullptr)
        {
            const auto passes = climb->passes();
            check (! passes.empty() && passes[0].semitones == p.settings().shimmer.interval && (passes.size() < 2 || passes[1].semitones == 2 * passes[0].semitones),
                   "the shimmer climbs by its interval each pass");
        }
    }

    // The four fields' own envelopes (step 4f, wireframe 6), behind the Envelopes page's button.
    if (tabs[5]->onClick) tabs[5]->onClick();
    fields();
    {
        auto title = [&] (const char* t) -> juce::Component* { for (auto* c : d.controls (5)) if (c->getTitle() == t) return c; return nullptr; };
        auto alphaOf = [&] (const char* id) { for (auto* c : d.controls (5)) if (c->getComponentID() == id) return c->getAlpha(); return -1.0f; };
        const char* cards[] { "Width Envelope", "Position Envelope", "Distance Envelope", "Texture Envelope" };
        bool all = true;
        for (auto* t : cards) all = all && dynamic_cast<px::ui::EnvCard*> (title (t)) != nullptr && title (t)->isVisible();
        check (all, "Envelopes: a card for each of the four fields");
        check (dynamic_cast<px::ui::Segments*> (title ("Envelope Trigger")) != nullptr || dynamic_cast<px::ui::Segments*> (title (px::param::envTrigger.name)) != nullptr,
               "Envelopes: the trigger as segments");
        auto* light = title (px::param::envLight.name);
        check (light != nullptr && light->isVisible(), "Envelopes: the hit light");
        set (p, "env.trigger", 2.0f); d.refresh();
        check (alphaOf ("env.sens") < 0.5f, "Sensitivity is dimmed unless the trigger is Transient");
        set (p, "env.trigger", 1.0f); d.refresh();
        check (alphaOf ("env.sens") == 1.0f, "and lit when it is");
        if (auto* card = dynamic_cast<px::ui::EnvCard*> (title ("Width Envelope")))
        {
            check (card->off(), "a card with its Amount at 0 is off");
            const auto c = card->corners();
            check (c.gx < c.xa && c.xa < c.xd && c.xd < c.xs && c.xs < c.xr && c.xr <= float (card->getWidth()), "the shape's corners in order, inside the card");
            // The attack point dragged to where 200 ms is drawn: the attack becomes 200 ms.
            const float gw = float (card->getWidth()) - 12.0f;
            const float x200 = c.gx + 0.25f * gw * std::log (201.0f) / std::log (2001.0f);
            card->point (0).moveTo ({ x200, c.top });
            check (std::fabs (get (p, "env.width.a") - 200.0f) < 2.0f, "dragging the attack point sets the attack (" + std::to_string (get (p, "env.width.a")) + " ms)");
            const auto c2 = card->corners();
            card->point (1).moveTo ({ c2.xd, c2.base - (c2.base - c2.top) * 0.4f });
            check (std::fabs (get (p, "env.width.s") - 40.0f) < 1.0f && std::fabs (get (p, "env.width.d") - 200.0f) < 2.0f,
                   "the decay point up and down sets the sustain and leaves the decay");
            check (card->point (1).getProperties()["also"].toString() == "env.width.s", "and a screen reader is told it moves the sustain too");
            check (card->readout().startsWith ("A 200 ms") && card->readout().contains ("S 40%"), "the readout under the shape: " + card->readout().toStdString());
            set (p, { { "env.width.a", 20.0f }, { "env.width.s", 100.0f } });
        }
        else check (false, "Envelopes: the width card");
        std::vector<juce::Component*> cs;
        for (auto* c : d.controls (5)) if (c->isVisible()) cs.push_back (c);
        bool apart = true;
        for (auto* c : cs) for (auto* o : cs) apart = apart && page.contains (c->getBounds()) && (o == c || ! o->getBounds().intersects (c->getBounds()));
        check (apart, "Envelopes: the four fields' cards inside the page, apart");
        fields();
        check (! title ("Width Envelope")->isVisible() && title ("Envelopes")->isVisible(), "and pressed again, the graph is back");
    }
    {
        // The white dot runs the shape as the envelope really does.
        ParalluxProcessor q;
        q.setRateAndBufferSizeDetails (48000.0, 480);
        q.prepareToPlay (48000.0, 480);
        set (q, { { "env.trigger", 1.0f }, { "env.width.amount", 100.0f }, { "env.width.a", 1.0f }, { "env.width.d", 2000.0f }, { "env.width.s", 50.0f } });
        const px::param::Info* ids[5] { &px::param::envWidthAmt, &px::param::envWidthA, &px::param::envWidthD, &px::param::envWidthS, &px::param::envWidthR };
        px::ui::EnvCard card (q, 0, "WIDTH", ids);
        card.setBounds (0, 0, 220, 180);
        check (! card.runner().has_value(), "Envelopes: no dot before a hit");
        Audio hit (2, 4800); hit.clear();
        for (int i = 0; i < 480; ++i) { hit.setSample (0, i, 0.8f * std::sin (0.2f * float (i))); hit.setSample (1, i, hit.getSample (0, i)); }
        play (q, hit, 2, 480);
        card.setBounds (0, 0, 220, 176);
        const auto at = card.runner();
        const auto c = card.corners();
        const int st = q.envelopeStage (0);
        // In Transient the gate lets go when the hit ends, so by now it may be in its release.
        const bool onIt = at.has_value() && at->y < c.base
                          && ((st == 2 && at->x > c.xa && at->x < c.xd) || (st == 4 && at->x >= c.xs && at->x < c.xr));
        check ((st == 2 || st == 4) && onIt, "after a hit, the dot is on the part of the shape the envelope is in (stage " + std::to_string (st) + ")");
        Audio quiet (2, 96000); quiet.clear();
        play (q, quiet, 2, 480);
        check (q.envelopeStage (0) == 0 && ! card.runner().has_value(), "and once it has died away, no dot");
    }

    // The Texture page (step 4e, wireframe 5).
    if (tabs[3]->onClick) tabs[3]->onClick();
    {
        auto title = [&] (const char* t) -> juce::Component* { for (auto* c : d.controls (3)) if (c->getTitle() == t) return c; return nullptr; };
        auto dimmedAt = [&] (px::ui::Drawer& dr, const char* id) { for (auto* c : dr.controls (3)) if (c->getComponentID() == id) return c->getAlpha() < 0.5f; return false; };
        auto* noise = dynamic_cast<px::ui::TextureView*> (title ("Texture Noise"));
        auto* last = dynamic_cast<px::ui::TextureView*> (title ("Texture Last Six Seconds"));
        auto* adds = dynamic_cast<px::ui::TextureView*> (title ("Texture Adds"));
        check (noise != nullptr && last != nullptr && adds != nullptr && noise->isVisible() && last->isVisible() && adds->isVisible(),
               "Texture: the noise, the last six seconds and the meter");
        check (dynamic_cast<px::ui::Segments*> (title ("Texture Source")) != nullptr && dynamic_cast<px::ui::Segments*> (title ("Texture Band")) != nullptr,
               "Texture: Source and Band as segments");
        set (p, "tex.level", -61.0f); d.refresh();
        check (adds != nullptr && ! adds->on() && adds->addsText() == "OFF" && dimmedAt (d, "tex.duck") && dimmedAt (d, "tex.fade") && ! dimmedAt (d, "tex.level"),
               "Texture off: the meter says so and the bed's dials are dimmed, not the level");
        set (p, "tex.level", -20.0f); d.refresh();
        check (adds != nullptr && adds->on() && ! dimmedAt (d, "tex.duck"), "Texture on: its dials wake");
        using TV = px::ui::TextureView;
        check (TV::shapeDb (0, 4, 300.0f, 200.0f, 2000.0f) == 0.0f && TV::shapeDb (1, 4, 4000.0f, 200.0f, 2000.0f) < -5.0f
               && TV::shapeDb (0, 1, 2000.0f, 200.0f, 2000.0f) < -70.0f && TV::shapeDb (0, 3, 100.0f, 200.0f, 2000.0f) < -100.0f,
               "Texture: pink falls, the low band ends at its split, the high band starts at its");
        set (p, "tex.level", -61.0f); d.refresh();
    }
    {
        // What the page reads comes from the bed itself: open with sound, shut after Stop After.
        ParalluxProcessor q;
        q.setRateAndBufferSizeDetails (48000.0, 480);
        q.prepareToPlay (48000.0, 480);
        set (q, { { "tex.level", -12.0f }, { "tex.duck", 0.0f }, { "tex.stop", 200.0f }, { "tex.fade", 100.0f } });
        px::ui::TextureView strip (q, px::ui::TextureView::history);
        play (q, tone (440.0, 24000), 2, 480);
        strip.take();
        const auto heard = strip.kept()[size_t (strip.newest())];
        check (q.textureSound() > 0.1f && q.textureOpen() > 0.9f && heard.sound > 0.5f && heard.bed > 0.9f, "Texture: with sound, the strip shows it and the bed open");
        Audio quiet (2, 48000); quiet.clear();
        play (q, quiet, 2, 480);
        strip.take();
        check (q.textureSound() < 0.001f && q.textureOpen() < 1.0e-3f && strip.kept()[size_t (strip.newest())].bed == 0.0f && strip.addsText() == "SHUT",
               "and a second after it stops, the bed has stopped and the strip shows that");
        set (q, "tex.duck", 100.0f);
        play (q, tone (440.0, 24000), 2, 480);
        check (q.textureOpen() > 0.0f && q.textureOpen() < 0.1f, "with Duck at 100%, the bed is down under the sound");
    }

    // The Room page (step 4d, wireframe 4).
    if (tabs[1]->onClick) tabs[1]->onClick();
    {
        auto title = [&] (const char* t) -> juce::Component* { for (auto* c : d.controls (1)) if (c->getTitle() == t) return c; return nullptr; };
        auto shownId = [&] (const char* id) { for (auto* c : d.controls (1)) if (c->getComponentID() == id) return c->isVisible(); return false; };
        auto* view = dynamic_cast<px::ui::RoomView*> (title ("The Room"));
        check (view != nullptr && view->isVisible(), "Room: the room from above");
        set (p, { { "space.link", 100.0f }, { "space.morph", 0.0f } }); d.refresh();
        check (view != nullptr && view->apart() == 0.0f && view->hearing() == "BOTH EARS HEAR ONE ROOM" && shownId ("space.size.a") && ! shownId ("space.size.b"),
               "Room: linked, one room for both ears, and room B's controls not shown");
        set (p, "space.link", 40.0f); d.refresh();
        check (view != nullptr && std::fabs (view->apart() - 0.6f) < 1e-5f && view->hearing() == "LEFT EAR HEARS A, RIGHT EAR HEARS B" && shownId ("space.size.b") && shownId ("space.predelay.b"),
               "Room: Link at 40%, room B splits off and its controls are there");
        if (picture != nullptr)
        {
            set (p, { { "space.size.b", 80.0f }, { "space.decay.b", 6.0f }, { "space.damp.b", 2000.0f } });
            const auto out = juce::File::getCurrentWorkingDirectory().getChildFile (picture).getSiblingFile ("drawer-room-split.png");
            out.deleteFile();
            juce::FileOutputStream st (out);
            juce::PNGImageFormat().writeImageToStream (e->createComponentSnapshot (e->getLocalBounds()), st);
            set (p, { { "space.size.b", 40.0f }, { "space.decay.b", 1.8f }, { "space.damp.b", 6000.0f } });
        }
        set (p, "space.morph", -100.0f);
        check (view != nullptr && view->hearing() == "BOTH EARS HEAR ROOM A", "Morph all the way to A: both ears hear room A");
        set (p, "space.morph", 30.0f);
        check (view != nullptr && view->hearing() == "EACH EAR ITS OWN ROOM, LEANING TO B 30%", "and part way to B");
        set (p, { { "space.link", 100.0f }, { "space.morph", 0.0f } }); d.refresh();
        check (! shownId ("dist.mid") && ! shownId ("space.send.mid"), "Room: each band's Distance and Send are on the Field page");
    }

    // The Below page (step 4c, wireframe 3).
    if (tabs[6]->onClick) tabs[6]->onClick();
    {
        auto title = [&] (const char* t) -> juce::Component* { for (auto* c : d.controls (6)) if (c->getTitle() == t) return c; return nullptr; };
        auto id = [&] (const char* i) -> juce::Component* { for (auto* c : d.controls (6)) if (c->getComponentID() == i) return c; return nullptr; };
        auto* curve = dynamic_cast<px::ui::BelowCurve*> (title ("Below Curve"));
        auto* earth = dynamic_cast<juce::Button*> (title ("Earth"));
        auto* water = dynamic_cast<juce::Button*> (title ("Water"));
        check (curve != nullptr && earth != nullptr && water != nullptr, "Below: the curve and the two places");
        if (curve != nullptr && earth != nullptr && water != nullptr)
        {
            water->onClick();
            check (get (p, "below.mode") == 1.0f, "Below: Water picks Underwater");
            d.refresh();
            auto* press = dynamic_cast<px::ui::Dial*> (id ("below.press"));
            auto* chorus = dynamic_cast<px::ui::Dial*> (id ("below.chorus"));
            check (press != nullptr && chorus != nullptr && press->own && chorus->own, "Below: its dials show what the place does");
            if (press != nullptr && chorus != nullptr)
            {
                check (press->own() == 0.0f && press->getAlpha() < 1.0f && std::fabs (chorus->own() - 0.5f) < 1e-6f && chorus->getAlpha() == 1.0f,
                       "Underwater: no press of its own, dimmed; its chorus at 50%, lit");
                earth->onClick();
                d.refresh();
                check (get (p, "below.mode") == 0.0f && std::fabs (press->own() - 0.6f) < 1e-6f && press->getAlpha() == 1.0f && chorus->getAlpha() < 1.0f,
                       "Earth: Underground's press at 60%, lit; no chorus, dimmed");
                set (p, "below.chorus", 30.0f); d.refresh();
                check (chorus->getAlpha() == 1.0f, "a chorus added to Underground is lit");
                set (p, "below.chorus", 0.0f);
            }
            // Every dial that adds to a place reads 0 to 100% across its whole turn, and no further: the
            // ends are the stage's own, 0 and 1, so there is no travel that does nothing (D-175).
            int dials = 0;
            bool ends = true, spans = true, named = true;
            for (const bool wet : { true, false })
            {
                (wet ? water : earth)->onClick();
                d.refresh();
                for (auto* c : d.controls (6))
                {
                    auto* k = dynamic_cast<px::ui::Dial*> (c);
                    if (k == nullptr || ! k->own) continue;
                    ++dials;
                    k->keyPressed (juce::KeyPress (juce::KeyPress::deleteKey));     // the preset before this set some
                    const auto* e = px::owned::find (k->getComponentID().toRawUTF8());
                    auto total = [&] { return 100.0f * (k->own() + px::Params::field (p.settings(), e->own)); };
                    named = named && k->getDescription().contains ("white dot") && k->readout() == juce::String (juce::roundToInt (100.0f * k->own())) + "%";
                    float was = -1.0f;
                    for (int i = 0; i <= 20; ++i)
                    {
                        k->setValue (k->proportionOfLengthToValue (i / 20.0), juce::sendNotificationSync);
                        p.setOwned (e->own, true);
                        const float t = total();
                        spans = spans && std::fabs (t - 5.0f * float (i)) < 0.11f && t > was && std::fabs (k->ringAt() * 100.0f - t) < 0.01f && k->readout() == juce::String (5 * i) + "%"
                                && k->getTextFromValue (k->getValue()) == k->readout() && std::fabs (k->valueToProportionOfLength (k->getValue()) - i / 20.0) < 0.002;
                        was = t;
                    }
                    k->keyPressed (juce::KeyPress (juce::KeyPress::homeKey));
                    ends = ends && std::fabs (total()) < 0.06f;
                    k->keyPressed (juce::KeyPress (juce::KeyPress::endKey));
                    ends = ends && std::fabs (total() - 100.0f) < 0.06f;
                    // Set past the end, as a project or a preset may be: it reads 100%, and one step down is heard.
                    k->setValue (100.0, juce::sendNotificationSync);
                    k->keyPressed (juce::KeyPress (juce::KeyPress::downKey));
                    ends = ends && std::fabs (total() - 99.0f) < 0.11f;
                    k->keyPressed (juce::KeyPress (juce::KeyPress::deleteKey));
                }
            }
            check (dials == 26, "Below: thirteen dials add to each place (" + std::to_string (dials) + " in the two)");
            check (named, "each reads the place's own at its default, and says what the white dot is");
            check (spans, "each turns from 0 to 100% evenly, all of its ring live, read out as it shows");
            check (ends, "Home and End are 0 and 100%, and one set past the end comes straight back");
            // The curve: the bottom of the Axis is not where it is now; the place's own low-pass.
            const auto now = curve->now(), deep = curve->deep();
            check (px::ui::BelowCurve::db (30.0, deep) > px::ui::BelowCurve::db (30.0, now) + 6.0f, "Below: Hell's curve has more weight than Underground's");
            check (px::ui::BelowCurve::db (2000.0, now) < -40.0f && std::fabs (px::ui::BelowCurve::db (40.0, now) - 4.0f) < 2.5f, "and Underground's low-pass closes above it: weight at 40 Hz, nothing at 2 kHz");
            // A dot is two settings: the cutoff's, sideways an octave up, and up for resonance.
            auto& cut = curve->dot (0);
            check (cut.getTitle() == "Cutoff and Resonance" && cut.getComponentID() == "below.cutoff" && cut.getProperties()["also"].toString() == "below.reso"
                   && cut.createAccessibilityHandler() != nullptr, "Below: the cutoff dot, announced, with what it moves");
            cut.moveTo ({ curve->xOf (360.0), curve->yOf (6.0 - 3.0 * 0.0) });
            check (std::fabs (get (p, "below.cutoff") - 1.0f) < 0.05f && std::fabs (get (p, "below.reso") - (100.0f - 5.0f)) < 1.0f,
                   "dragged to 360 Hz and +6 dB: the cutoff an octave up, the resonance most of the way (" + std::to_string (get (p, "below.cutoff")) + ", " + std::to_string (get (p, "below.reso")) + ")");
            set (p, { { "below.cutoff", 0.0f }, { "below.reso", 0.0f } });
            auto& tone = curve->dot (3);
            tone.moveTo ({ curve->xOf (3000.0), 0.0f });
            check (std::fabs (get (p, "below.tone") - 1.0f) < 0.05f, "the tone handle: Underground's last low-pass an octave up");
            set (p, "below.tone", 0.0f);
        }
    }

    // The Field page (step 4b, wireframe 2).
    if (tabs[0]->onClick) tabs[0]->onClick();
    {
        auto title = [&] (const char* t) -> juce::Component* { for (auto* c : d.controls (0)) if (c->getTitle() == t) return c; return nullptr; };
        auto* bandEditor = dynamic_cast<BandEditor*> (title ("Band Editor"));
        auto* lanes = dynamic_cast<px::ui::PanLanes*> (title ("Pan Lanes"));
        check (bandEditor != nullptr && lanes != nullptr && bandEditor->isVisible() && lanes->isVisible(), "Field: the band curve and the pan lanes");
        auto shownId = [&] (const char* id) { for (auto* c : d.controls (0)) if (c->getComponentID() == id) return c->isVisible(); return false; };
        check (bandEditor != nullptr && bandEditor->focusedBand() == 1 && shownId ("width.mid") && ! shownId ("width.high") && ! shownId ("dist.low"), "Field: the mid band's controls to start with");
        if (auto* b = dynamic_cast<juce::Button*> (title ("High Band")); b != nullptr && b->onClick) b->onClick();
        check (bandEditor != nullptr && bandEditor->focusedBand() == 2 && shownId ("width.high") && shownId ("space.send.high") && ! shownId ("width.mid"), "Field: High shows the high band's six");
        // Solo: the chosen band, and again to let go.
        auto* solo = dynamic_cast<juce::Button*> (title ("Solo"));
        if (solo != nullptr && solo->onClick) solo->onClick();
        check (get (p, "split.solo") == 3.0f, "Field: Solo solos the chosen band");
        if (solo != nullptr && solo->onClick) solo->onClick();
        check (get (p, "split.solo") == 0.0f, "and lets go");
        // A lane is its band's pan; touching it chooses the band.
        if (lanes != nullptr)
        {
            lanes->lane (0).setValue (-50.0, juce::sendNotificationSync);
            check (std::fabs (get (p, "pan.low") + 50.0f) < 0.6f, "Field: the low lane pans the low band");
            check (lanes->lane (0).getTitle() == "Low Pan" && lanes->lane (0).createAccessibilityHandler() != nullptr, "and a screen reader hears it as Low Pan");
            set (p, { { "pan.low", -40.0f }, { "pan.lfoDepth.low", 30.0f } });
            check (std::fabs (lanes->at (0) + 0.4f) < 0.31f, "its dot is its pan, give or take the swing");
            set (p, { { "pan.low", 0.0f }, { "pan.lfoDepth.low", 0.0f } });
        }
        // The crossovers' handles move their splits; the auto-pan's note or speed as Sync has it.
        if (bandEditor != nullptr)
        {
            BandEditor::Grip* handle = nullptr;
            for (auto* c : bandEditor->getChildren()) if (c->getComponentID() == "split.lowMid") handle = dynamic_cast<BandEditor::Grip*> (c);
            check (handle != nullptr && handle->getTitle() == "Low-Mid Handle", "Field: the low-mid handle");
            if (handle != nullptr) { handle->set (300.0f); check (std::fabs (get (p, "split.lowMid") - 300.0f) < 1.0f, "moves the low-mid split"); set (p, "split.lowMid", 160.0f); }
        }
        set (p, "pan.lfoSync", 1.0f); d.refresh();
        const bool synced = shownId ("pan.lfoRate") && ! shownId ("pan.lfoHz");
        set (p, "pan.lfoSync", 0.0f); d.refresh();
        check (synced && shownId ("pan.lfoHz") && ! shownId ("pan.lfoRate"), "Field: Rate while synced, Speed while free");
        set (p, "pan.lfoSync", 1.0f);
        // A choice as segments: each a button that says what it sets.
        if (auto* seg = dynamic_cast<px::ui::Segments*> (title ("Correlation Guard")))
        {
            check (seg->size() == 3 && seg->segment (1).getTitle() == "Correlation Guard: Soft", "Field: Guard as three segments, each announced");
            seg->segment (2).onClick();
            check (get (p, "out.corrGuard") == 2.0f && seg->chosen() == 2 && seg->segment (2).getToggleState(), "a segment sets it, and shows it");
            set (p, "out.corrGuard", 0.0f);
            check (seg->chosen() == 0, "and follows it");
        }
        else check (false, "Field: Guard is segments");
        if (auto* b = dynamic_cast<juce::Button*> (title ("Mid Band")); b != nullptr && b->onClick) b->onClick();
    }
    // Its dials and switches are the parameters themselves.
    if (tabs[0]->onClick) tabs[0]->onClick();
    auto pick = [&] (const char* id) -> juce::Component* { for (int pg = 0; pg < 7; ++pg) for (auto* c : d.controls (pg)) if (c->getComponentID() == id) return c; return nullptr; };
    if (auto* s2 = dynamic_cast<juce::Slider*> (pick ("width.low")))
    {
        s2->setValue (150.0, juce::sendNotificationSync);
        check (std::fabs (get (p, "width.low") - 150.0f) < 0.6f, "drawer: Width Low moves width.low");
        set (p, "width.low", 100.0f);
    }
    else check (false, "drawer: Width Low is a dial");
    if (auto* b = dynamic_cast<px::ui::Segments*> (pick ("tex.type")))
    {
        // A row of segments since step 4e (wireframe 5).
        if (b->segment (2).onClick) b->segment (2).onClick();
        check (get (p, "tex.type") == 2.0f && b->chosen() == 2 && b->segment (2).getTitle() == "Texture Source: " + p.state().getParameter ("tex.type")->getCurrentValueAsText(),
               "drawer: Texture Source is a switch that sets tex.type (" + b->segment (2).getTitle().toStdString() + ")");
        set (p, "tex.type", 0.0f);
        check (b->chosen() == 0 && b->segment (0).getToggleState(), "and follows it");
    }
    else check (false, "drawer: Texture Source is a switch");
    // What does nothing as things are set is dimmed, not hidden.
    set (p, { { "width.mode", float (int (px::WidthMode::Ultra)) }, { "space.link", 100.0f }, { "delay.sync", 0.0f } });
    d.refresh();
    const bool ultraLit = pick ("decorr.mid")->getAlpha() == 1.0f && pick ("space.size.b")->getAlpha() < 1.0f && pick ("delay.time")->getAlpha() < 1.0f && pick ("delay.ms")->getAlpha() == 1.0f;
    set (p, { { "width.mode", 0.0f }, { "space.link", 0.0f }, { "delay.sync", 1.0f } });
    d.refresh();
    const bool otherWay = pick ("decorr.mid")->getAlpha() < 1.0f && pick ("space.size.b")->getAlpha() == 1.0f && pick ("delay.time")->getAlpha() == 1.0f && pick ("delay.ms")->getAlpha() < 1.0f;
    check (ultraLit && otherWay, "dimmed while idle: decorrelation outside Ultra, room B while linked, the delay's speed or note");
    // Closing: its X, or ADVANCED again.
    d.closeButton().onClick();
    check (! f->drawerOpen() && f->screen().isVisible() && find ("Presets")->isVisible(), "its X closes it and the world is back");
    press ("Advanced"); press ("Advanced");
    check (! f->drawerOpen(), "ADVANCED opens and closes it");
}

void routing()
{
    // Field Select's control.
    {
        ParalluxProcessor p; auto* q = p.state().getParameter ("out.parallel");
        q->setValueNotifyingHost (0.0f); const bool both = q->getCurrentValueAsText() == "Both";
        q->setValueNotifyingHost (1.0f);
        check (both && q->getCurrentValueAsText() == "Right only" && get (p, "out.parallel") == 2.0f, "Field Select: Both, Left only, Right only");
    }
    // The buses: OUT 2 and OUT 3 stereo or off, and only with a stereo main output.
    {
        ParalluxProcessor p;
        auto layout = [] (juce::AudioChannelSet in, juce::AudioChannelSet out, juce::AudioChannelSet two, juce::AudioChannelSet three)
        {
            juce::AudioProcessor::BusesLayout b;
            b.inputBuses.add (in); b.outputBuses.add (out); b.outputBuses.add (two); b.outputBuses.add (three);
            return b;
        };
        const auto st = juce::AudioChannelSet::stereo(), mo = juce::AudioChannelSet::mono(), off = juce::AudioChannelSet::disabled();
        check (p.getBusCount (false) == 3 && p.getBus (false, 1)->getName() == "Left Field" && p.getBus (false, 2)->getName() == "Right Field"
               && ! p.getBus (false, 1)->isEnabledByDefault() && ! p.getBus (false, 2)->isEnabledByDefault(), "OUT 2 and OUT 3 are there, off until the host turns them on");
        check (p.checkBusesLayoutSupported (layout (st, st, st, st)) && p.checkBusesLayoutSupported (layout (mo, st, st, off)) && p.checkBusesLayoutSupported (layout (st, st, off, off)),
               "stereo buses beside a stereo output are taken");
        check (! p.checkBusesLayoutSupported (layout (st, st, mo, mo)) && ! p.checkBusesLayoutSupported (layout (mo, mo, st, st)),
               "a mono bus, or buses beside a mono output, are refused");
    }
    // With both on: OUT 2 is the left alone, OUT 3 the right alone, and the main output is as it was.
    const Audio in = noise (2, 4800);
    auto playAll = [&] (ParalluxProcessor& p)
    {
        juce::AudioProcessor::BusesLayout b;
        b.inputBuses.add (juce::AudioChannelSet::stereo());
        for (int i = 0; i < 3; ++i) b.outputBuses.add (juce::AudioChannelSet::stereo());
        check (p.setBusesLayout (b), "the host turns OUT 2 and OUT 3 on");
        p.setRateAndBufferSizeDetails (48000.0, 480);
        p.prepareToPlay (48000.0, 480);
        Audio out (6, in.getNumSamples());
        juce::MidiBuffer midi;
        for (int pos = 0; pos < in.getNumSamples(); pos += 480)
        {
            Audio blk (6, 480);
            blk.clear();
            for (int c = 0; c < 2; ++c) blk.copyFrom (c, 0, in, c, pos, 480);
            for (int c = 2; c < 6; ++c) for (int i = 0; i < 480; ++i) blk.setSample (c, i, 0.77f);   // what a host may leave there
            p.processBlock (blk, midi);
            for (int c = 0; c < 6; ++c) out.copyFrom (c, pos, blk, c, 0, 480);
        }
        return out;
    };
    auto silent = [] (const Audio& a, int c) { for (int i = 0; i < a.getNumSamples(); ++i) if (a.getSample (c, i) != 0.0f) return false; return true; };
    {
        ParalluxProcessor p; set (p, { { "width.mid", 160.0f } });
        const Audio o = playAll (p);
        bool sums = true;
        for (int i = 0; i < o.getNumSamples(); ++i)
            for (int c = 0; c < 2; ++c) sums = sums && o.getSample (2 + c, i) + o.getSample (4 + c, i) == o.getSample (c, i);
        check (largest (o, 2, o, 0) == 0.0 && silent (o, 3) && silent (o, 4) && largest (o, 5, o, 1) == 0.0,
               "OUT 2 carries the left alone and OUT 3 the right alone");
        check (sums, "and the two together are the main output, to the bit");
    }
    {
        ParalluxProcessor p; const Audio o = playAll (p);
        check (largest (o, 0, in, 0) == 0.0 && largest (o, 1, in, 1) == 0.0, "at the defaults the main output still nulls with the buses on");
    }
    {
        ParalluxProcessor l; set (l, "out.parallel", 1.0f); prepare (l, 2, 2, 256); const Audio a = play (l, in, 2, 256);
        ParalluxProcessor r; set (r, "out.parallel", 2.0f); prepare (r, 2, 2, 256); const Audio b = play (r, in, 2, 256);
        check (largest (a, 0, in, 0) == 0.0 && silent (a, 1) && silent (b, 0) && largest (b, 1, in, 1) == 0.0,
               "Left only keeps the left and silences the right; Right only the other way");
        ParalluxProcessor m; set (m, "out.parallel", 1.0f); prepare (m, 1, 1, 256); const Audio mono = noise (1, 4800); const Audio c = play (m, mono, 1, 256);
        check (largest (c, 0, mono, 0) == 0.0, "a mono output is left whole");
    }
    // A version 15 project opens with the whole field.
    ParalluxProcessor v; set (v, { { "width.mid", 130.0f } });
    auto xml = juce::AudioProcessor::getXmlFromBinary (save (v).getData(), int (save (v).getSize()));
    xml->setAttribute ("stateVersion", 15);
    for (int i = xml->getNumChildElements(); --i >= 0;) if (xml->getChildElement (i)->getStringAttribute ("id") == "out.parallel") xml->removeChildElement (xml->getChildElement (i), true);
    juce::MemoryBlock m; juce::AudioProcessor::copyXmlToBinary (*xml, m);
    ParalluxProcessor w; set (w, "out.parallel", 2.0f); load (w, m);
    check (get (w, "out.parallel") == 0.0f && get (w, "width.mid") == 130.0f, "a version 15 project opens with Both, and keeps the rest");
}

void envelopes()
{
    // Each control reaches the chain.
    {
        ParalluxProcessor p; set (p, { { "env.trigger", 2.0f }, { "env.sens", 80.0f }, { "env.width.amount", -40.0f }, { "env.pan.a", 150.0f },
                                       { "env.dist.d", 900.0f }, { "env.tex.s", 25.0f }, { "env.tex.r", 3000.0f } });
        const px::EnvParams e = p.settings().env;
        check (e.trigger == px::EnvTrigger::midi && std::fabs (e.sens - 0.8f) < 1e-6f && std::fabs (e.width.amount + 0.4f) < 1e-6f && e.position.attackMs == 150.0f
               && e.distance.decayMs == 900.0f && std::fabs (e.texture.sustain - 0.25f) < 1e-6f && e.texture.releaseMs == 3000.0f, "the envelopes' controls reach the chain");
    }
    // The ranges as the plan has them, and how they read.
    struct R { const char* id; float lo, hi; const char *low, *high; };
    for (const R r : { R { "env.trigger", 0, 2, "Off", "MIDI" }, { "env.sens", 0, 100, "0.0 %", "100.0 %" }, { "env.width.amount", -100, 100, "-100.0 %", "+100.0 %" },
                       { "env.pan.a", 1, 2000, "1 ms", "2.000 s" }, { "env.dist.d", 1, 4000, "1 ms", "4.000 s" }, { "env.tex.s", 0, 100, "0.0 %", "100.0 %" },
                       { "env.tex.r", 1, 8000, "1 ms", "8.000 s" } })
    {
        ParalluxProcessor p; auto* q = p.state().getParameter (r.id);
        q->setValueNotifyingHost (0.0f); const bool low = get (p, r.id) == r.lo && q->getCurrentValueAsText() == r.low;
        q->setValueNotifyingHost (1.0f);
        check (low && get (p, r.id) == r.hi && q->getCurrentValueAsText() == r.high, std::string ("the range of ") + r.id + ": " + q->getCurrentValueAsText().toStdString());
    }
    {
        ParalluxProcessor p; auto* q = p.state().getParameter ("env.width.r");
        check (std::fabs (q->getValueForText ("1.5 s") - q->getValueForText ("1500 ms")) < 1e-6f && std::fabs (q->convertFrom0to1 (q->getValueForText ("1.5 s")) - 1500.0f) < 2.0f,
               "a time typed in seconds or in ms");
        check (q->getCurrentValueAsText() == "400 ms" && p.state().getParameter ("env.width.a")->getCurrentValueAsText() == "20 ms", "the defaults read 400 ms and 20 ms");
    }
    check (ParalluxProcessor().acceptsMidi(), "it takes MIDI, for the envelopes");
    // By default the sound to the bit, whatever the times and the trigger.
    const Audio in = noise (2, 48000);
    {
        ParalluxProcessor d; set (d, { { "env.trigger", 2.0f }, { "env.sens", 100.0f }, { "env.width.a", 1.0f } }); prepare (d, 2, 2, 256);
        const Audio a = play (d, in, 2, 256);
        check (largest (a, 0, in, 0) == 0.0 && largest (a, 1, in, 1) == 0.0, "every Amount at 0 nulls, set otherwise");
    }
    {
        // A note lands where it was played: half way into a block, the sound goes right from there.
        ParalluxProcessor p; set (p, { { "env.trigger", 2.0f }, { "env.pan.amount", 100.0f }, { "env.pan.a", 1.0f }, { "env.pan.d", 1.0f }, { "env.pan.r", 2000.0f } });
        prepare (p, 2, 2, 512);
        Audio b (2, 512);
        double beforeL = 0, afterL = 0, afterIn = 0;
        for (int block = 0; block < 4; ++block)
        {
            for (int c = 0; c < 2; ++c) b.copyFrom (c, 0, in, c, block * 512, 512);
            juce::MidiBuffer midi;
            if (block == 3) midi.addEvent (juce::MidiMessage::noteOn (1, 60, (juce::uint8) 100), 200);
            p.processBlock (b, midi);
            if (block == 3)
            {
                for (int i = 0; i < 200; ++i) beforeL = std::max (beforeL, std::fabs (double (b.getSample (0, i)) - in.getSample (0, 3 * 512 + i)));
                for (int i = 300; i < 512; ++i) { afterL += double (b.getSample (0, i)) * b.getSample (0, i); afterIn += double (in.getSample (0, 3 * 512 + i)) * in.getSample (0, 3 * 512 + i); }
            }
        }
        check (beforeL < 1e-5 && 10 * std::log10 (afterL / afterIn) < -30,
               "a note at sample 200 moves the sound from there, not before (" + std::to_string (beforeL) + "; left after it " + std::to_string (10 * std::log10 (afterL / afterIn)) + " dB)");
        check (p.envelopeHits() == 1, "and the light hears it");
    }
    {
        // The light blinks with every Amount at 0, so the sensitivity can be set first.
        ParalluxProcessor p; prepare (p, 2, 2, 256);
        Audio k (2, 48000 * 2); k.clear();
        for (int i = 0; i < k.getNumSamples(); ++i)
        {
            const double t = double (i % 24000) / 48000.0;
            const float v = float (0.6 * std::sin (6.283185307179586 * 55 * t * (1 + 2 * std::exp (-t * 40))) * std::exp (-t * 18));
            k.setSample (0, i, v); k.setSample (1, i, v);
        }
        const Audio a = play (p, k, 2, 256);
        check (p.envelopeHits() == 4 && largest (a, 0, k, 0) == 0.0, "the light counts 4 kicks in 2 s with nothing moved (" + std::to_string (p.envelopeHits()) + "), and the sound nulls");
    }
    // A version 14 project opens with nothing moved.
    ParalluxProcessor v; set (v, { { "width.mid", 130.0f }, { "grain.room", 40.0f } });
    auto xml = juce::AudioProcessor::getXmlFromBinary (save (v).getData(), int (save (v).getSize()));
    xml->setAttribute ("stateVersion", 14);
    for (int i = xml->getNumChildElements(); --i >= 0;) if (xml->getChildElement (i)->getStringAttribute ("id").startsWith ("env.")) xml->removeChildElement (xml->getChildElement (i), true);
    juce::MemoryBlock m; juce::AudioProcessor::copyXmlToBinary (*xml, m);
    ParalluxProcessor w; set (w, { { "env.width.amount", 50.0f }, { "env.tex.amount", -30.0f } }); load (w, m);
    check (get (w, "env.width.amount") == 0.0f && get (w, "env.tex.amount") == 0.0f && get (w, "grain.room") == 40.0f && get (w, "width.mid") == 130.0f,
           "a version 14 project opens with nothing moved, and keeps the rest");
}

void grain()
{
    struct Move { const char* id; float to; std::function<bool (const px::GrainParams&)> ok; };
    for (const Move& m : { Move { "grain.mix", 40.0f, [] (const px::GrainParams& g) { return std::fabs (g.mix - 0.4f) < 1e-6f; } },
                           { "grain.size", 300.0f, [] (const px::GrainParams& g) { return g.sizeMs == 300.0f; } },
                           { "grain.density", 25.0f, [] (const px::GrainParams& g) { return g.density == 25.0f; } },
                           { "grain.pitch", -12.0f, [] (const px::GrainParams& g) { return g.pitch == -12.0f; } },
                           { "grain.spread", 70.0f, [] (const px::GrainParams& g) { return std::fabs (g.spread - 0.7f) < 1e-6f; } },
                           { "grain.scale", 6.0f, [] (const px::GrainParams& g) { return g.scale == px::GrainScale::maj7; } },
                           { "grain.position", 90.0f, [] (const px::GrainParams& g) { return std::fabs (g.position - 0.9f) < 1e-6f; } },
                           { "grain.panSpread", 10.0f, [] (const px::GrainParams& g) { return std::fabs (g.panSpread - 0.1f) < 1e-6f; } },
                           { "grain.reverse", 55.0f, [] (const px::GrainParams& g) { return std::fabs (g.reverse - 0.55f) < 1e-6f; } },
                           { "grain.freeze", 1.0f, [] (const px::GrainParams& g) { return g.freeze; } },
                           { "grain.shape", 1.0f, [] (const px::GrainParams& g) { return g.shape == px::GrainShape::clear; } },
                           { "grain.timing", 0.0f, [] (const px::GrainParams& g) { return g.timing == 0.0f; } },
                           { "grain.room", 70.0f, [] (const px::GrainParams& g) { return std::fabs (g.room - 0.7f) < 1e-6f; } },
                           { "grain.soften", 70.0f, [] (const px::GrainParams& g) { return std::fabs (g.soften - 0.7f) < 1e-6f; } },
                           { "grain.octave", 3.0f, [] (const px::GrainParams& g) { return g.octave == px::GrainOctave::both; } },
                           { "grain.delay", 70.0f, [] (const px::GrainParams& g) { return std::fabs (g.echo - 0.7f) < 1e-6f && g.halo == 0.0f; } },
                           { "grain.shimmer", 70.0f, [] (const px::GrainParams& g) { return std::fabs (g.halo - 0.7f) < 1e-6f && g.echo == 0.0f; } } })
    {
        ParalluxProcessor p; set (p, m.id, m.to);
        check (m.ok (p.settings().grain), std::string (m.id) + " reaches the chain");
    }
    struct R { const char* id; float lo, hi; const char *low, *high; };
    for (const R r : { R { "grain.mix", 0, 100, "Off", "100.0 %" }, { "grain.size", 20, 500, "20.0 ms", "500.0 ms" }, { "grain.density", 1, 40, "1 a second", "40 a second" },
                       { "grain.pitch", -24, 24, "-24 st", "+24 st" }, { "grain.scale", 0, 7, "Off", "Min 7th" }, { "grain.octave", 0, 3, "Off", "Both" }, { "grain.freeze", 0, 1, "Off", "On" },
                       { "grain.shape", 0, 1, "Smooth", "Clear" }, { "grain.timing", 0, 100, "0.0 %", "100.0 %" } })
    {
        ParalluxProcessor p; auto* q = p.state().getParameter (r.id);
        q->setValueNotifyingHost (0.0f); const bool low = get (p, r.id) == r.lo && q->getCurrentValueAsText() == r.low;
        q->setValueNotifyingHost (1.0f);
        check (low && get (p, r.id) == r.hi && q->getCurrentValueAsText() == r.high, std::string ("the range of ") + r.id + ": " + q->getCurrentValueAsText().toStdString());
    }
    { ParalluxProcessor p; p.state().getParameter ("grain.size")->setValueNotifyingHost (0.5f); check (std::fabs (get (p, "grain.size") - 120.0f) < 2.0f, "the middle of Grain Size is 120 ms"); }
    { ParalluxProcessor p; check (get (p, "grain.pitch") == 0.0f && p.state().getParameter ("grain.pitch")->getCurrentValueAsText() == "0 st", "Grain Pitch reads 0 st at the centre"); }
    // Silent by default: the sound to the bit, whatever the rest of the cloud is set to.
    const Audio in = noise (2, 48000);
    ParalluxProcessor d; set (d, { { "grain.reverse", 100.0f }, { "grain.pitch", 12.0f }, { "grain.freeze", 1.0f } }); prepare (d, 2, 2, 256); const Audio a = play (d, in, 2, 256);
    check (largest (a, 0, in, 0) == 0.0 && largest (a, 1, in, 1) == 0.0, "the cloud at Mix 0, set otherwise, nulls");
    ParalluxProcessor h; set (h, { { "grain.mix", 60.0f }, { "grain.density", 30.0f } }); prepare (h, 2, 2, 256); const Audio b = play (h, in, 2, 256);
    check (largest (b, 0, in, 0) > 1e-3 && largest (b, 1, in, 1) > 1e-3, "turned up, it is heard");
    // A version 12 project opens with it silent.
    ParalluxProcessor v; set (v, "width.mid", 130.0f);
    auto xml = juce::AudioProcessor::getXmlFromBinary (save (v).getData(), int (save (v).getSize()));
    xml->setAttribute ("stateVersion", 12);
    for (int i = xml->getNumChildElements(); --i >= 0;) if (xml->getChildElement (i)->getStringAttribute ("id").startsWith ("grain.") || xml->getChildElement (i)->getStringAttribute ("id").startsWith ("env.")) xml->removeChildElement (xml->getChildElement (i), true);
    juce::MemoryBlock m; juce::AudioProcessor::copyXmlToBinary (*xml, m);
    ParalluxProcessor w; set (w, { { "grain.mix", 50.0f }, { "grain.size", 300.0f } }); load (w, m);
    check (get (w, "grain.mix") == 0.0f && get (w, "width.mid") == 130.0f, "a version 12 project opens with the cloud silent, and keeps the rest");
    {
        // A version 13 project: the cloud as it was, dry (D-94).
        ParalluxProcessor s; set (s, { { "grain.mix", 50.0f }, { "width.mid", 130.0f } });
        juce::MemoryBlock m13; s.getStateInformation (m13);
        auto x13 = juce::AudioProcessor::getXmlFromBinary (m13.getData(), int (m13.getSize()));
        x13->setAttribute ("stateVersion", 13);
        for (int i = x13->getNumChildElements(); --i >= 0;) if (x13->getChildElement (i)->getStringAttribute ("id") == "grain.room") x13->removeChildElement (x13->getChildElement (i), true);
        juce::MemoryBlock back; juce::AudioProcessor::copyXmlToBinary (*x13, back);
        ParalluxProcessor v; set (v, { { "grain.room", 80.0f } }); load (v, back);
        check (get (v, "grain.room") == 0.0f && get (v, "grain.mix") == 50.0f, "a version 13 project opens with Grain Room at 0, and keeps the cloud");
    }
}

// Every earlier version (F-6c, D-149). For each, from none at all to 18, projects as that version
// wrote them: its own parameters at random, nothing newer. Each opens the same as a project, as a
// preset file and as a slot, into a fresh plugin and into one already in use; what it had is
// kept, and what it lacked takes the value that sounds as it did (the table below, written out
// here rather than read from migrate()) or else its default. Saved again it is version 19 and
// reopens the same. Then each damaged: values not numbers, missing, out of range or doubled.

#if JUCE_WINDOWS && ! defined (__SANITIZE_ADDRESS__)
// A fault in our own code, caught as FL Studio catches a plugin's (D-157). Kept apart: a function
// with __try may hold nothing that needs unwinding.
__declspec (noinline) void faultInOurCode() { volatile int* nowhere = nullptr; *nowhere = 1; }
bool faultCaught()
{
    __try { faultInOurCode(); }
    __except (1 /* EXCEPTION_EXECUTE_HANDLER */) { return true; }
    return false;
}
#endif

void crashLog()
{
    // The beta's crash log (Stage G, D-157): a fault in Parallux's own code leaves a report on this
    // computer, even when the host catches the fault and carries on; a C++ exception thrown and
    // caught does not; with no Parallux open, nothing is watched.
    namespace cl = px::crashlog;
    check (cl::label().startsWith (JucePlugin_VersionString) && cl::label().contains ("beta"), "the version testers see: Parallux " + cl::label().toStdString());
   #if JUCE_WINDOWS && ! defined (__SANITIZE_ADDRESS__)
    const auto dir = juce::File::getSpecialLocation (juce::File::tempDirectory).getChildFile ("px-crash-test");
    dir.deleteRecursively();
    dir.createDirectory();
    cl::useFolderForTests (dir);
    const int before = cl::written();
    {
        ParalluxProcessor p;
        p.prepareToPlay (48000.0, 256);
        cl::note ("the test's own step");
        try { throw std::runtime_error ("caught"); } catch (const std::exception&) {}
        check (cl::written() == before, "a C++ exception thrown and caught writes no report");
        const bool caught = faultCaught();
        const auto reports = dir.findChildFiles (juce::File::findFiles, false, "Crash *.txt");
        check (caught && cl::written() == before + 1 && reports.size() == 1, "a fault in its code, caught by the host, writes one report");
        const auto said = reports.isEmpty() ? juce::String() : reports[0].loadFileAsString();
        check (said.contains ("access violation (0xC0000005)") && said.contains ("writing address 0x0"), "the report says what the fault was");
        check (said.contains ("test_plugin.exe+0x") && said.contains ("Where it was"), "and where, as module and offset");
        check (said.contains ("playing at 48000 Hz, blocks up to 256") && said.contains ("the test's own step"), "and the last things Parallux did");
        check (said.contains ("sent nowhere"), "and that it was sent nowhere");
        check (reports.size() == 1 && reports[0].withFileExtension ("dmp").getSize() > 1000, "a minidump beside it");
    }
    faultCaught();
    check (cl::written() == before + 1, "with every Parallux closed, nothing is watched");
    for (int i = 0; i < 24; ++i)
        dir.getChildFile ("Crash 2000-01-01 00.00." + juce::String (i).paddedLeft ('0', 2) + ".000.txt").replaceWithText ("old");
    {
        ParalluxProcessor p;
    }
    check (dir.findChildFiles (juce::File::findFiles, false, "Crash *.txt").size() == 20, "the newest twenty reports are kept");
    cl::useFolderForTests ({});
    dir.deleteRecursively();
   #endif
}
// The four envelopes for any knob, on the host (D-193): the knobs' travel is the controls' own; what they are on and
// their shapes are kept with a project, a preset file and A and B, exactly; older projects have none; the tail.
void anyKnob()
{
    using K = px::Params::Knob;
    using E = ParalluxProcessor::Envelope;
    auto shape = [] (std::initializer_list<std::array<float, 3>> dots, int hold, bool held)
    {
        px::Shape q; q.points = int (dots.size()) + 1; q.hold = hold; q.held = held;
        int i = 1; for (const auto& d : dots) { q.ms[i] = d[0]; q.level[i] = d[1]; q.bend[i] = d[2]; ++i; }
        return q;
    };
    auto same = [] (const E& a, const E& b)
    {
        bool is = a.knob == b.knob && a.shape.points == b.shape.points && a.shape.hold == b.shape.hold && a.shape.held == b.shape.held;
        for (int i = 0; i < px::Shape::kMost; ++i) is = is && a.shape.ms[i] == b.shape.ms[i] && a.shape.level[i] == b.shape.level[i] && a.shape.bend[i] == b.shape.bend[i];
        return is;
    };
    auto all = [&] (const ParalluxProcessor& a, const ParalluxProcessor& b) { bool is = true; for (int n = 0; n < 4; ++n) is = is && same (a.envelope (n), b.envelope (n)); return is; };
    auto none = [&] (const ParalluxProcessor& a) { bool is = true; for (int n = 0; n < 4; ++n) is = is && a.envelope (n).knob == K::none; return is; };
    auto fill = [&] (ParalluxProcessor& p)
    {
        p.setEnvelope (0, { K::pan, shape ({ { 30.05f, 1, 0 }, { 600.33f, 0, 0.4f } }, 1, false) });
        p.setEnvelope (1, { K::width, shape ({ { 5, 0.8f, -1 }, { 120.7f, 0.3333f, 0.46f }, { 2000, 0, 1 } }, 2, true) });
        p.setEnvelope (2, { K::belowCutoff, shape ({ { 1, 0.1f, 0 }, { 2, 0.2f, 0.1f }, { 3, 0.3f, 0.2f }, { 4, 0.4f, 0.3f }, { 5, 0.5f, 0.4f }, { 6, 0.6f, 0.5f }, { 8000, 0, -0.123f } }, 6, true) });
        p.setEnvelope (3, { K::none, shape ({ { 77, 0.5f, 0 }, { 88, 0, 0 } }, 1, false) });     // drawn, and on nothing
        set (p, { { "env.1.amount", 50.0f }, { "env.2.amount", -30.0f }, { "env.3.amount", 100.0f }, { "env.4.amount", 80.0f } });
    };

    // Each knob's travel in dsp/chain.h is its control's.
    {
        struct M { K k; const char* id; float unit; };
        ParalluxProcessor p;
        int wrong = 0, seen = 0;
        for (const M& m : { M { K::axis, "macro.axis", 100 }, { K::widthLow, "width.low", 100 }, { K::widthMid, "width.mid", 100 }, { K::widthHigh, "width.high", 100 }, { K::width, "macro.width", 100 },
                            { K::distLow, "dist.low", 100 }, { K::distMid, "dist.mid", 100 }, { K::distHigh, "dist.high", 100 }, { K::depth, "macro.depth", 100 }, { K::bright, "tone.bright", 100 },
                            { K::mix, "out.mix", 100 }, { K::pan, "pan.mid", 100 }, { K::autoPan, "pan.lfoDepth.mid", 100 }, { K::send, "space.send.mid", 100 }, { K::decay, "space.decay.a", 1 }, { K::damp, "space.damp.a", 1 },
                            { K::roomWidth, "space.width", 100 }, { K::roomPan, "space.pan", 100 }, { K::delay, "delay.centre", 100 }, { K::delayFeedback, "delay.feedback", 100 }, { K::delayTone, "delay.tone", 1 }, { K::delayWidth, "delay.width", 100 },
                            { K::shimmer, "shimmer.centre", 100 }, { K::shimmerFeedback, "shimmer.feedback", 100 }, { K::shimmerTone, "shimmer.tone", 1 }, { K::duck, "duck.amount", 100 }, { K::attack, "trans.attack", 100 }, { K::sustain, "trans.sustain", 100 },
                            { K::texture, "tex.level", 1 }, { K::textureWidth, "tex.width", 100 }, { K::texturePan, "tex.pan", 100 }, { K::grains, "grain.mix", 100 }, { K::grainSize, "grain.size", 1 }, { K::grainDensity, "grain.density", 1 }, { K::grainPitch, "grain.pitch", 1 },
                            { K::grainSpread, "grain.spread", 100 }, { K::grainPosition, "grain.position", 100 }, { K::grainPan, "grain.panSpread", 100 }, { K::grainRoom, "grain.room", 100 }, { K::grainDelay, "grain.delay", 100 }, { K::grainShimmer, "grain.shimmer", 100 },
                            { K::below, "below.amount", 100 }, { K::belowCutoff, "below.cutoff", 1 }, { K::belowReso, "below.reso", 100 }, { K::belowWeight, "below.weight", 1 }, { K::belowNarrow, "below.narrow", 100 }, { K::belowWarble, "below.warble", 100 },
                            { K::belowSmear, "below.diffuse", 100 }, { K::belowRoom, "below.room", 100 }, { K::belowDrive, "below.drive", 100 } })
        {
            ++seen;
            auto* q = p.state().getParameter (m.id);
            const auto& t = px::Params::travel (m.k);
            if (q == nullptr) { ++wrong; std::printf ("      %s is not a control\n", m.id); continue; }
            const float lo = q->convertFrom0to1 (0) / m.unit, hi = q->convertFrom0to1 (1) / m.unit, mid = q->convertFrom0to1 (0.5f) / m.unit;
            const float far = 0.51f * q->getNormalisableRange().interval / m.unit + 1e-4f * (hi - lo);       // it lands on whole steps
            if (std::fabs (lo - t.lo) > 1e-4f * (hi - lo) || std::fabs (hi - t.hi) > 1e-4f * (hi - lo) || std::fabs (mid - t.centre) > far)
            { ++wrong; std::printf ("      %s goes %g, %g, %g and the table says %g, %g, %g\n", m.id, double (lo), double (mid), double (hi), double (t.lo), double (t.centre), double (t.hi)); }
        }
        check (wrong == 0 && seen == px::Params::kKnobCount, "every knob an envelope can move has its own control's travel (" + std::to_string (seen) + ")");
    }
    // They reach the chain, with their Amounts, and the front panel's Width as its dial would move it.
    {
        ParalluxProcessor p; fill (p);
        const auto s = p.settings();
        check (s.assigned[0].knob == K::pan && s.assigned[0].amount == 0.5f && s.assigned[0].shape.points == 3 && s.assigned[0].shape.ms[2] == 600.33f
               && std::fabs (s.assigned[1].amount + 0.3f) < 1e-6f && s.assigned[1].shape.held && s.assigned[2].shape.points == 8 && s.assigned[3].knob == K::none, "the envelopes reach the chain");
        ParalluxProcessor a, b;
        for (auto* q : { &a, &b }) set (*q, { { "width.low", 60.0f }, { "width.mid", 120.0f }, { "width.high", 90.0f }, { "macro.width", 50.0f }, { "dist.mid", 20.0f }, { "macro.depth", 10.0f } });
        a.setEnvelope (0, { K::width, {} }); a.setEnvelope (1, { K::depth, {} }); set (a, { { "env.1.amount", 25.0f }, { "env.2.amount", 40.0f } });
        set (b, { { "macro.width", 100.0f }, { "macro.depth", 50.0f } });
        const float top[4] { 1, 1, 1, 1 };
        const auto x = a.settings().withEnvelopes (top), y = b.settings();
        check (std::fabs (x.widthLow - y.widthLow) + std::fabs (x.width - y.width) + std::fabs (x.widthHigh - y.widthHigh) + std::fabs (x.distLow - y.distLow) + std::fabs (x.dist - y.dist) + std::fabs (x.distHigh - y.distHigh) < 1e-5f,
               "on the front panel's Width and Distance it moves the bands as they do");
    }
    const Audio in = noise (2, 48000);
    {
        ParalluxProcessor p; set (p, { { "env.1.amount", 100.0f }, { "env.4.amount", -100.0f } }); p.setEnvelope (1, { K::axis, {} });
        prepare (p, 2, 2, 256);
        const Audio a = play (p, in, 2, 256);
        check (largest (a, 0, in, 0) == 0.0 && largest (a, 1, in, 1) == 0.0, "an Amount on no knob, or a knob with no Amount, nulls");
    }
    // Kept exactly, and heard the same.
    {
        ParalluxProcessor p; fill (p); set (p, "env.sens", 90.0f);
        const auto project = save (p);
        ParalluxProcessor fresh; load (fresh, project);
        ParalluxProcessor used; used.setEnvelope (3, { K::axis, {} }); set (used, "env.4.amount", 100.0f); load (used, project);
        check (all (p, fresh) && all (p, used) && get (fresh, "env.2.amount") == -30.0f, "a project keeps them exactly, into a fresh plugin or one in use");
        Audio beats (2, 48000); beats.clear();
        for (int c = 0; c < 2; ++c) for (int i = 0; i < 48000; ++i) beats.setSample (c, i, in.getSample (c, i) * std::exp (-float (i % 12000) / 1500.0f));
        ParalluxProcessor off; load (off, project); set (off, { { "env.1.amount", 0.0f }, { "env.2.amount", 0.0f }, { "env.3.amount", 0.0f } });
        for (auto* q : { &p, &fresh, &off }) prepare (*q, 2, 2, 256);
        const Audio a = play (p, beats, 2, 256), b = play (fresh, beats, 2, 256), c = play (off, beats, 2, 256);
        check (largest (a, 0, b, 0) == 0.0 && largest (a, 1, b, 1) == 0.0 && largest (a, 0, c, 0) > 0.01, "and it plays as it did, to the bit, with them heard");
    }
    // A and B each their own, and inside a project; a preset file.
    {
        ParalluxProcessor p; fill (p); p.storeSlot (0);
        p.setEnvelope (0, { K::grains, shape ({ { 9, 1, 0 }, { 10, 0, 0 } }, 1, false) }); p.storeSlot (1);
        ParalluxProcessor a, q; fill (a);
        load (q, save (p));
        q.recallSlot (0); const bool first = all (q, a) && get (q, "env.1.amount") == 50.0f;
        q.recallSlot (1);
        check (first && all (q, p) && q.envelope (0).knob == K::grains, "A and B keep their own, in the project too");
        const auto folder = juce::File::getSpecialLocation (juce::File::tempDirectory).getChildFile ("parallux-test-envelopes");
        const auto file = a.savePreset ("Four", folder);
        ParalluxProcessor r; r.setEnvelope (3, { K::axis, {} });
        check (r.loadPreset (file) && all (r, a), "a preset file keeps them");
        folder.deleteRecursively();
    }
    // What has none.
    {
        ParalluxProcessor p; fill (p); p.setCurrentProgram (3); const bool preset = none (p) && get (p, "env.1.amount") == 0.0f;
        fill (p); p.land(); const bool land = none (p) && get (p, "env.1.amount") == 0.0f;
        fill (p); juce::Random random (4); p.randomise (random); const bool rand = none (p) && get (p, "env.1.amount") == 0.0f;
        check (preset && land && rand, "a factory preset, Land and Rand have none");
        fill (p); load (p, blob ("<PARALLUX stateVersion=\"22\"><PARAM id=\"width.mid\" value=\"130.0\"/><PARAM id=\"env.pan.amount\" value=\"40.0\"/></PARALLUX>"));
        check (none (p) && get (p, "env.1.amount") == 0.0f && get (p, "width.mid") == 130.0f && get (p, "env.pan.amount") == 40.0f && ! p.settings().assigns(), "a version 22 project opens with none, and keeps its field envelopes");
    }
    // Damaged text: safe, and each by itself.
    {
        ParalluxProcessor p;
        auto open = [&] (const juce::String& t) { load (p, blob ("<PARALLUX stateVersion=\"23\" envelopes=\"" + t + "\"/>")); };
        open ("nothing.known once 1|30 1 0|600 0 0;pan once 1|30 1 0|600 0 0.4;pan once 1|nan 1 0|600 0 0;pan");
        check (p.envelope (0).knob == K::none && p.envelope (0).shape.ms[1] == 30.0f && p.envelope (1).knob == K::pan && p.envelope (2).knob == K::none && p.envelope (3).knob == K::none, "a knob it has not got, or a line that is damaged, is on none; the rest open");
        std::mt19937 rng (193);
        const juce::String good = "pan held 2|30 1 0|60 0.5 0|600 0 0.4;axis once 1|5 1 0|400 0 0.4;grain.size once 1|5 1 0|400 0 0.4;decay held 9|5 1 0|1e9 0 4", with = "0123456789.-| ;aeonx";
        bool safe = true;
        set (p, { { "env.1.amount", 100.0f } });
        for (int k = 0; k < 3000; ++k)
        {
            juce::String t = good;
            for (int m = 1 + int (rng() % 5); --m >= 0;) { const int at = int (rng() % unsigned (t.length())); t = t.substring (0, at) + (rng() % 3 ? juce::String::charToString (with[int (rng() % unsigned (with.length()))]) : juce::String()) + t.substring (at + 1); }
            open (t);
            for (int n = 0; n < 4; ++n)
            {
                const auto e = p.envelope (n);
                safe = safe && e.shape.points >= 3 && e.shape.points <= 8 && e.shape.hold >= 1 && e.shape.hold <= e.shape.points - 2 && int (e.knob) >= -1 && int (e.knob) < px::Params::kKnobCount;
                for (int i = 1; i < e.shape.points; ++i) safe = safe && e.shape.ms[i] >= 1 && e.shape.ms[i] <= 8000 && e.shape.level[i] >= 0 && e.shape.level[i] <= 1 && std::fabs (e.shape.bend[i]) <= 1;
            }
        }
        check (safe, "3000 damaged lines, every one opened within its limits");
    }
    // The tail counts what one could open.
    {
        ParalluxProcessor p;
        p.setEnvelope (0, { K::send, {} }); const double before = p.getTailLengthSeconds();
        set (p, "env.1.amount", 60.0f); const double room = p.getTailLengthSeconds();
        ParalluxProcessor q; q.setEnvelope (2, { K::axis, {} }); set (q, "env.3.amount", -100.0f);
        check (before == 0.0 && room > 3.0 && q.getTailLengthSeconds() >= 3.0, "the tail is as long as an envelope can make it (" + std::to_string (room) + " s, under " + std::to_string (q.getTailLengthSeconds()) + " s)");
    }
    // Changed while it is being read: always one of the two, never half of each.
    {
        ParalluxProcessor p;
        const E a { K::pan, shape ({ { 10, 1, 0 }, { 10, 0, 0 } }, 1, false) }, b { K::axis, shape ({ { 20, 0.5f, 1 }, { 20, 0.5f, 1 }, { 20, 0.5f, 1 }, { 20, 0, 1 } }, 2, true) };
        p.setEnvelope (0, a);
        std::atomic<bool> stop { false };
        std::thread writer ([&] { for (int k = 0; ! stop; ++k) { p.setEnvelope (0, k % 2 ? a : b); std::this_thread::sleep_for (std::chrono::microseconds (20)); } });
        int torn = 0;
        for (int k = 0; k < 300000; ++k) { const auto e = p.envelope (0); if (! same (e, a) && ! same (e, b)) ++torn; }
        stop = true; writer.join();
        check (torn == 0, "read while it is changed, it is whole (" + std::to_string (torn) + " torn of 300000)");
    }
    // Moved at random while playing: finite, and under full scale.
    {
        ParalluxProcessor p; prepare (p, 2, 2, 256);
        std::mt19937 rng (7); auto unit = [&] { return float (rng() % 10001) / 10000.0f; };
        set (p, { { "env.sens", 90.0f }, { "space.send.mid", 30.0f }, { "delay.centre", 30.0f }, { "grain.mix", 30.0f } });
        bool fine = true;
        for (int k = 0; k < 600; ++k)
        {
            if (k % 4 == 0)
            {
                px::Shape q; q.points = 3 + int (rng() % 6); q.hold = 1 + int (rng() % 6); q.held = rng() % 2 == 0;
                for (int i = 1; i < 8; ++i) { q.ms[i] = 1 + 300 * unit() * unit(); q.level[i] = unit(); q.bend[i] = 2 * unit() - 1; }
                const int n = int (rng() % 4);
                p.setEnvelope (n, { K (int (rng() % 51) - 1), q }); set (p, ("env." + std::to_string (n + 1) + ".amount").c_str(), 200 * unit() - 100);
            }
            Audio x = noise (2, 256); x.applyGain (k % 16 < 3 ? 1.0f : 0.05f);
            juce::MidiBuffer midi; p.processBlock (x, midi);
            for (int c = 0; c < 2; ++c) for (int i = 0; i < 256; ++i) fine = fine && px::isFinite (x.getSample (c, i)) && std::fabs (x.getSample (c, i)) <= 1.0f;
        }
        check (fine, "assigned and drawn at random while it plays, it stays finite and under full scale");
    }
}

// The Envelopes page (D-194), used as a person would: the menu, the graph's dots and rings, its buttons and fields.
void envPage (const char* folder)
{
    using K = px::Params::Knob;
    ParalluxProcessor p;
    std::unique_ptr<juce::AudioProcessorEditor> e (p.createEditor());
    auto* c = dynamic_cast<px::ui::Console*> (dynamic_cast<ParalluxEditor*> (e.get())->frontPanel());
    if (c == nullptr) { check (false, "envelope page: a front panel"); return; }
    auto shot = [&] (const char* name)
    {
        if (folder == nullptr) return;
        const auto out = juce::File (juce::String (folder)).getChildFile (name);
        out.deleteFile();
        juce::FileOutputStream s (out);
        juce::PNGImageFormat().writeImageToStream (e->createComponentSnapshot (e->getLocalBounds(), true, 1.5f), s);
    };
    for (auto* k : c->getChildren()) if (k->getTitle() == "Advanced") if (auto* b = dynamic_cast<juce::Button*> (k)) b->onClick();
    auto& d = c->advancedDrawer();
    d.show (px::ui::Drawer::Envelopes);
    px::ui::EnvPanel* panel = nullptr;
    for (auto* k : d.controls (px::ui::Drawer::Envelopes)) if (auto* q = dynamic_cast<px::ui::EnvPanel*> (k)) panel = q;
    if (panel == nullptr) { check (false, "envelope page: its panel"); return; }
    auto& g = panel->graph();
    auto find = [&] (const char* t) -> juce::Component* { for (auto* k : panel->getChildren()) if (k->getTitle() == t) return k; return nullptr; };
    auto click = [&] (const char* t) { auto* b = dynamic_cast<juce::Button*> (find (t)); if (b == nullptr) { check (false, std::string ("envelope page: ") + t); return; } if (b->isEnabled() && b->onClick) b->onClick(); };
    auto type = [&] (const char* t, const char* v) { if (auto* l = dynamic_cast<juce::Label*> (find (t))) l->setText (v, juce::sendNotificationSync); };
    auto amount = [&] (int n) { return get (p, ("env." + std::to_string (n) + ".amount").c_str()); };
    shot ("env-empty.png");
    // Below 0 the correlation needle blinks: it is drawn both with it and without.
    {
        ParalluxProcessor q; prepare (q, 2, 2, 480);
        px::ui::CorrelationLcd lcd (q); lcd.setSize (180, 52);
        std::set<int> dark;
        for (int k = 0; k < 90; ++k)
        {
            Audio b = noise (2, 480); b.copyFrom (1, 0, b, 0, 0, 480); b.applyGain (1, 0, 480, -1.0f);
            juce::MidiBuffer m; q.processBlock (b, m); lcd.refresh();
            const auto pic = lcd.createComponentSnapshot (lcd.getLocalBounds());
            int n = 0; for (int x = 4; x < 90; ++x) if (pic.getPixelAt (x, 26).getBrightness() < 0.3f) ++n;
            if (k > 45) dark.insert (n > 3 ? 1 : 0);
        }
        check (lcd.shown() < -0.5f && (dark.size() == 2 || px::ui::reducedMotion()), "out of phase, the correlation needle blinks");
    }

    // Everything on it is seen, says what it is and is on its own.
    {
        std::vector<juce::Component*> cs;
        for (auto* k : panel->getChildren()) if (k->isVisible()) cs.push_back (k);
        std::string wrong;
        for (auto* k : cs)
        {
            if (k->getTitle().isEmpty() || k->getDescription().isEmpty() || k->createAccessibilityHandler() == nullptr || ! panel->getLocalBounds().contains (k->getBounds())) wrong += " " + k->getTitle().toStdString();
            for (auto* o : cs) if (o != k && o->getBounds().intersects (k->getBounds())) wrong += " " + k->getTitle().toStdString() + "/" + o->getTitle().toStdString();
        }
        check (cs.size() == 21 && wrong.empty(), "each of its controls has a title, a description and a handler, inside and apart (" + std::to_string (cs.size()) + ")" + wrong);
    }
    // The menu has every knob, and each names controls that are there.
    {
        int items = 0; std::set<int> knobs; bool there = true;
        for (juce::PopupMenu::MenuItemIterator i (*panel->menu().getRootMenu(), true); i.next();) if (i.getItem().itemID > 1) { ++items; knobs.insert (i.getItem().itemID - 2); }
        for (const auto& k : px::knobs::all()) for (const auto* i : k.controls) there = there && p.state().getParameter (i->id) != nullptr;
        check (items == px::Params::kKnobCount && int (knobs.size()) == items && *knobs.rbegin() == items - 1 && there, "the menu has all " + std::to_string (items) + " knobs, by page");
    }
    auto pick = [&] (K k) { panel->menu().setSelectedId (int (k) + 2, juce::sendNotificationSync); };
    pick (K::pan);
    check (p.envelope (0).knob == K::pan && amount (1) == 60.0f && panel->hint().contains ("Centre") && panel->hint().contains ("100.0 R"), "picked, it is on that knob with an Amount: " + panel->hint().toStdString());
    // What it needs is turned up, and said.
    click ("Envelope 2"); pick (K::delayFeedback);
    check (p.envelope (1).knob == K::delayFeedback && p.envelope (0).knob == K::pan && get (p, "delay.left") == 50.0f && get (p, "delay.right") == 50.0f && panel->hint().contains ("Delay was turned up"), "one that needs the Delay turns it up: " + panel->hint().toStdString());
    click ("Envelope 3"); pick (K::mix);
    check (amount (3) == -60.0f, "one at its top already goes the other way");
    // Every knob, picked in turn: the sound is changed by it, or it is at an end.
    {
        int silent = 0;
        for (const auto& k : px::knobs::all())
        {
            ParalluxProcessor q; px::ui::EnvPanel t (q); t.menu().setSelectedId (int (k.knob) + 2, juce::sendNotificationSync);
            set (q, "env.trigger", 2.0f);
            if (k.knob == K::mix) set (q, "space.send.mid", 40.0f);        // something wet for it to turn down
            ParalluxProcessor r; load (r, save (q)); set (r, "env.1.amount", 0.0f);
            Audio a = noise (2, 72000);       // knocks of it, with gaps to be heard in
            for (int ch = 0; ch < 2; ++ch) for (int i = 0; i < 72000; ++i) a.setSample (ch, i, a.getSample (ch, i) * std::exp (-float (i % 12000) / 2500.0f));
            Audio b (a);
            for (auto* w : { &q, &r })
            {
                prepare (*w, 2, 2, 480);
                Audio& x = w == &q ? a : b;
                for (int at = 0; at < 72000; at += 480)
                {
                    Audio block (2, 480); for (int ch = 0; ch < 2; ++ch) block.copyFrom (ch, 0, x, ch, at, 480);
                    juce::MidiBuffer m; if (at == 9600) { m.addEvent (juce::MidiMessage::noteOn (1, 60, (juce::uint8) 100), 0); m.addEvent (juce::MidiMessage::noteOff (1, 60), 1); }
                    w->processBlock (block, m); for (int ch = 0; ch < 2; ++ch) x.copyFrom (ch, at, block, ch, 0, 480);
                }
            }
            if (std::max (largest (a, 0, b, 0), largest (a, 1, b, 1)) < 1e-4) { ++silent; std::printf ("      %s is not heard\n", k.name); }
        }
        check (silent == 0, "each of the 50, just picked, is heard at the next note");
    }

    // The graph.
    click ("Envelope 1");
    auto s = [&] { return p.envelope (0).shape; };
    const auto was = s();
    auto at = [&] (bool ring, int i) { return g.handle (ring, i).getBounds().toFloat().getCentre(); };
    auto drag = [&] (bool ring, int i, float dx, float dy) { auto& h = g.handle (ring, i); const auto a = at (ring, i); h.press (a); for (int k = 1; k <= 5; ++k) h.moveTo (a + juce::Point<float> (dx, dy) * (float (k) / 5.0f)); h.letGo(); };
    drag (false, 1, 40, 30);
    check (s().ms[1] > was.ms[1] + 20 && s().level[1] < 0.9f && s().level[1] > 0.6f && s().ms[2] == was.ms[2], "a dot dragged: " + std::to_string (s().ms[1]) + " ms, " + std::to_string (s().level[1]));
    drag (false, 2, 60, -50);
    check (s().ms[2] > was.ms[2] && s().level[2] == 0.0f, "the last goes sideways only");
    { const float b = s().bend[2]; drag (true, 2, 0, -40); check (s().bend[2] < b - 0.1f, "a ring bends its line"); }
    {
        const auto o = g.layout(); const auto before = s();
        auto level = [&] (const px::Shape& q, float ms) { for (int i = 1; i < q.points; ++i) { if (ms <= q.ms[i]) return q.level[i - 1] + (q.level[i] - q.level[i - 1]) * px::ShapeRunner::along (ms / q.ms[i], q.bend[i]); ms -= q.ms[i]; } return 0.0f; };
        g.addAt (0.5f * (o.at[1].out + o.at[2].x));
        float off = 0, total = 0; for (int i = 1; i < before.points; ++i) total += before.ms[i];
        for (int k = 0; k <= 100; ++k) off = std::max (off, std::fabs (level (before, total * float (k) / 100) - level (s(), total * float (k) / 100)));
        check (s().points == 4 && off < 0.005f, "a new dot leaves the line as it was (" + std::to_string (off) + ")");
        g.handle (false, 2).keyPressed (juce::KeyPress (juce::KeyPress::upKey)); const float l = s().level[2];
        g.handle (false, 2).keyPressed (juce::KeyPress (juce::KeyPress::upKey));
        check (std::fabs (s().level[2] - l - 0.02f) < 1e-3f, "the arrow keys move it");
        g.handle (false, 2).keyPressed (juce::KeyPress (juce::KeyPress::deleteKey));
        check (s().points == 3, "and Delete removes it");
        for (int k = 0; k < 9; ++k) click ("Add Dot");
        const int most = s().points; for (int k = 0; k < 9; ++k) { g.choose (1); click ("Remove Dot"); }
        check (most == 8 && s().points == 3, "seven dots at most, two at least");
    }
    // The buttons and the fields.
    for (const char* t : { "Shape: Swell", "Shape: Backwards", "Shape: Bounce", "Shape: Pluck", "Shape: Hold" }) click (t);
    check (s().held && s().hold == 2 && s().points == 4, "Hold is a shape that holds");
    g.choose (1); click ("Hold Here"); const bool here = s().hold == 1; click ("Play Once"); const bool one = ! s().held; click ("Hold While It Lasts");
    check (here && one && s().held, "held at the chosen dot, once, and held again");
    g.choose (2); type ("Dot Time", "1.5 s"); type ("Dot Level", "35"); type ("Dot Bend", "-20");
    check (s().ms[2] == 1500.0f && std::fabs (s().level[2] - 0.35f) < 1e-6f && std::fabs (s().bend[2] + 0.2f) < 1e-6f, "typed: 1.5 s, 35 and -20");
    type ("Dot Time", "nonsense"); type ("Dot Level", "900");
    check (s().ms[2] == 1500.0f && s().level[2] == 1.0f, "nonsense is not taken, and too much is the most there is");
    // Where the knob sits is the knob, all three bands of it.
    set (p, { { "pan.low", -20.0f }, { "pan.mid", 0.0f }, { "pan.high", 20.0f } }); panel->refresh();
    panel->sits().setValue (0.6, juce::sendNotificationSync);
    check (std::fabs (get (p, "pan.low")) < 0.11f && std::fabs (get (p, "pan.mid") - 20.0f) < 0.11f && std::fabs (get (p, "pan.high") - 40.0f) < 0.11f, "Sits At turns the knob, its bands staying as far apart");
    // From elsewhere: another state shows.
    {
        ParalluxProcessor q; q.setEnvelope (0, { K::axis, {} }); q.setEnvelope (3, { K::duck, {} });
        load (p, save (q)); panel->refresh();
        check (panel->menu().getSelectedId() == int (K::axis) + 2 && g.envelope().shape.points == 3 && ! g.envelope().shape.held, "a project opened shows on the page");
        pick (K::none); check (p.envelope (0).knob == K::none && panel->hint().startsWith ("Pick"), "and Nothing takes it off");
    }
    // The white dot is on the line, where the envelope is.
    {
        set (p, "env.trigger", 2.0f); pick (K::pan); click ("Shape: Swell");
        prepare (p, 2, 2, 480);
        check (! g.runner().has_value(), "no white dot before a note");
        int on = 0, seen = 0;
        for (int k = 0; k < 120; ++k)
        {
            Audio b = noise (2, 480); juce::MidiBuffer m; if (k == 2) { m.addEvent (juce::MidiMessage::noteOn (1, 60, (juce::uint8) 100), 0); m.addEvent (juce::MidiMessage::noteOff (1, 60), 1); }
            p.processBlock (b, m);
            if (const auto r = g.runner())
            {
                ++seen;
                const auto run = p.envelopeRun (0); const auto o = g.layout(); const auto q = s();
                const float v = q.level[run.line - 1] + (q.level[run.line] - q.level[run.line - 1]) * px::ShapeRunner::along (run.along, q.bend[run.line]);
                if (std::fabs (r->y - (g.foot() - v * (g.foot() - g.top()))) < 1.0f && r->x >= o.at[size_t (run.line - 1)].out - 0.5f && r->x <= o.at[size_t (run.line)].x + 0.5f) ++on;
            }
            if (k == 60) { panel->refresh(); shot ("env-playing.png"); }
        }
        check (seen > 90 && on == seen && ! g.runner().has_value(), "the white dot runs along the line and is gone at its end (" + std::to_string (on) + " of " + std::to_string (seen) + ")");
    }
    click ("Envelope 2"); pick (K::width); click ("Shape: Hold");
    click ("Envelope 3"); pick (K::grainRoom); click ("Shape: Bounce"); shot ("env-bounce.png");
    click ("Envelope 2"); shot ("env-hold.png");
    set (p, "env.width.amount", 40.0f); d.refresh();
    for (auto* k : d.controls (px::ui::Drawer::Envelopes)) if (k->getTitle() == "Field Shapes") dynamic_cast<juce::Button*> (k)->onClick();
    shot ("env-fields.png");
}

// The output EQ in the plugin (D-197): its controls reach the chain, flat it is not there, and it is kept.
void outputEq()
{
    const Audio in = tone (1000.0, 48000), wide = noise (2, 48000);
    auto level = [] (const Audio& a) { double e = 0; for (int i = 24000; i < 48000; ++i) e += double (a.getSample (0, i)) * a.getSample (0, i); return 10 * std::log10 (e); };
    {
        ParalluxProcessor p;
        check (p.eqSettings().flat() && p.settings().isLand() && p.getTailLengthSeconds() == 0.0, "a new Parallux has it flat");
        set (p, { { "eq.lowCut.on", 1.0f }, { "eq.lowCut.freq", 55.0f }, { "eq.lowCut.slope", 2.0f }, { "eq.lowShelf.freq", 140.0f }, { "eq.lowShelf.gain", 4.5f }, { "eq.bell1.on", 0.0f }, { "eq.bell1.freq", 320.0f }, { "eq.bell1.gain", -6.0f },
                  { "eq.bell1.width", 0.35f }, { "eq.bell2.freq", 3100.0f }, { "eq.bell2.gain", 2.5f }, { "eq.bell2.width", 2.2f }, { "eq.highShelf.freq", 9000.0f }, { "eq.highShelf.gain", -3.5f }, { "eq.highCut.on", 1.0f }, { "eq.highCut.freq", 15000.0f }, { "eq.highCut.slope", 0.0f } });
        const auto s = p.settings().eq;
        auto is = [&] (int b, bool on, float hz, float db, float oct, int slope) { const auto& x = s.band[b]; return x.on == on && std::fabs (x.hz - hz) < 0.01f && std::fabs (x.db - db) < 1e-4f && std::fabs (x.octaves - oct) < 1e-4f && x.slope == slope; };
        check (s.on && is (0, true, 55, 0, 1, 2) && is (1, true, 140, 4.5f, 1, 1) && is (2, false, 320, -6, 0.35f, 1) && is (3, true, 3100, 2.5f, 2.2f, 1) && is (4, true, 9000, -3.5f, 1, 1) && is (5, true, 15000, 0, 1, 0), "every control of it reaches the chain, on its own band");
        // Kept in a project, in A and B and in a preset file; gone with a preset, Land and Rand; none in an older project.
        const auto project = save (p);
        auto alike = [&] (ParalluxProcessor& q) { for (const char* id : kIds) if (std::string (id).rfind ("eq.", 0) == 0 && get (q, id) != get (p, id)) return false; return true; };
        ParalluxProcessor q; load (q, project); const bool kept = alike (q);
        q.storeSlot (0); q.land(); const bool land = q.eqSettings().flat(); q.recallSlot (0);
        check (kept && land && alike (q), "a project and A keep it; Land has it flat");
        q.setCurrentProgram (3); const bool preset = q.eqSettings().flat(); load (q, project); juce::Random random (5); q.randomise (random);
        check (preset && q.eqSettings().flat(), "a factory preset and Rand have it flat");
        load (p, blob ("<PARALLUX stateVersion=\"23\"><PARAM id=\"width.mid\" value=\"100.0\"/></PARALLUX>"));
        prepare (p, 2, 2, 256); const Audio got = play (p, wide, 2, 256);
        check (p.eqSettings().flat() && p.eqSettings().on, "a version 23 project opens with it flat, whatever was set before");
        ParalluxProcessor fresh; prepare (fresh, 2, 2, 256); const Audio null = play (fresh, wide, 2, 256);
        check (largest (null, 0, wide, 0) == 0.0 && largest (null, 1, wide, 1) == 0.0 && largest (got, 0, wide, 0) == 0.0, "flat, the plugin nulls to the bit");
    }
    {
        ParalluxProcessor p; set (p, { { "eq.bell1.freq", 1000.0f }, { "eq.bell1.gain", 6.0f }, { "out.mix", 0.0f } }); prepare (p, 2, 2, 256);
        const double up = level (play (p, in, 2, 256)) - level (in);
        check (std::fabs (up - 6.0) < 0.05, "a bell at 6 dB is 6 dB, with Dry/Wet at 0% too (" + std::to_string (up) + ")");
        set (p, "eq.on", 0.0f); (void) play (p, wide, 2, 256); const Audio off = play (p, wide, 2, 256);
        check (largest (off, 0, wide, 0) == 0.0 && largest (off, 1, wide, 1) == 0.0, "switched off, the plugin nulls to the bit again");
        ParalluxProcessor narrow; set (narrow, { { "eq.bell2.freq", 20.0f }, { "eq.bell2.gain", 15.0f }, { "eq.bell2.width", 0.1f } });
        check (narrow.getTailLengthSeconds() > 5.0 && narrow.getTailLengthSeconds() < 12.0, "the host is told how long a narrow low bell rings (" + std::to_string (narrow.getTailLengthSeconds()) + " s)");
    }
    {
        ParalluxProcessor p; set (p, "eq.on", 0.0f); p.wake ("eq.lowCut.freq");
        const bool woke = get (p, "eq.on") == 1.0f && get (p, "eq.lowCut.on") == 1.0f && get (p, "eq.highCut.on") == 0.0f;
        set (p, { { "eq.on", 0.0f }, { "eq.bell1.on", 0.0f } }); p.wake ("eq.bell1.on"); p.wake ("eq.on");
        check (woke && get (p, "eq.on") == 0.0f && get (p, "eq.bell1.on") == 0.0f, "a band turned by hand comes on with the EQ; a switch is only itself");
        auto typed = [&] (const char* id, const char* text) { auto* q = p.state().getParameter (id); q->setValueNotifyingHost (q->getValueForText (text)); return get (p, id); };
        check (typed ("eq.bell1.freq", "2.5k") == 2500.0f && typed ("eq.bell1.freq", "3 kHz") == 3000.0f && typed ("eq.bell1.freq", "440 Hz") == 440.0f, "2.5k, 3 kHz and 440 Hz can be typed");
    }
}

// The EQ page (D-197), used as a person would: its dots by mouse, wheel and keys, its buttons and dials, and the sound behind it.
void eqPage (const char* folder)
{
    ParalluxProcessor p;
    std::unique_ptr<juce::AudioProcessorEditor> e (p.createEditor());
    auto* c = dynamic_cast<px::ui::Console*> (dynamic_cast<ParalluxEditor*> (e.get())->frontPanel());
    if (c == nullptr) { check (false, "EQ page: a front panel"); return; }
    auto shot = [&] (const char* name)
    {
        if (folder == nullptr) return;
        const auto file = juce::File (juce::String (folder)).getChildFile (name);
        file.deleteFile();
        juce::FileOutputStream s (file);
        juce::PNGImageFormat().writeImageToStream (e->createComponentSnapshot (e->getLocalBounds(), true, 1.5f), s);
    };
    c->openDrawer (true);
    auto& d = c->advancedDrawer();
    d.show (px::ui::Drawer::Eq);
    px::ui::EqPanel* panel = nullptr;
    for (auto* k : d.controls (px::ui::Drawer::Eq)) if (auto* q = dynamic_cast<px::ui::EqPanel*> (k)) panel = q;
    if (panel == nullptr) { check (false, "EQ page: its panel"); return; }
    auto& g = panel->graph();
    auto find = [&] (const juce::String& t) -> juce::Component* { for (auto* k : panel->getChildren()) if (k->getTitle() == t) return k; return nullptr; };
    auto click = [&] (const char* t) { auto* b = dynamic_cast<juce::Button*> (find (t)); if (b == nullptr) { check (false, std::string ("EQ page: ") + t); return; } b->onClick(); };
    shot ("eq-flat.png");
    // Everything on it, whichever band is shown.
    {
        std::string wrong; std::set<juce::String> said; int seen = 0;
        for (int b = 0; b < px::Eq::kBands; ++b)
        {
            panel->show (b);
            std::vector<juce::Component*> cs;
            for (auto* k : panel->getChildren()) if (k->isVisible()) cs.push_back (k);
            seen += int (cs.size());
            for (auto* k : cs)
            {
                said.insert (k->getTitle());
                if (k->getTitle().isEmpty() || k->getDescription().isEmpty() || k->createAccessibilityHandler() == nullptr || ! panel->getLocalBounds().contains (k->getBounds())) wrong += " " + k->getTitle().toStdString();
                for (auto* o : cs) if (o != k && o->getBounds().intersects (k->getBounds())) wrong += " " + k->getTitle().toStdString() + "/" + o->getTitle().toStdString();
            }
        }
        for (int b = 0; b < px::Eq::kBands; ++b) { auto& k = g.dot (b); said.insert (k.getTitle()); if (k.getDescription().isEmpty() || k.createAccessibilityHandler() == nullptr || ! k.getWantsKeyboardFocus() || ! g.getLocalBounds().contains (k.getBounds())) wrong += " " + k.getTitle().toStdString(); }
        check (seen == 6 * 9 + 6 + 14 && wrong.empty() && said.size() == 9 + 20 + 6, "each control has a title of its own, a description and a handler, inside and apart (" + std::to_string (seen) + ", " + std::to_string (said.size()) + ")" + wrong);
    }
    auto at = [&] (int b) { return g.dot (b).getBounds().toFloat().getCentre(); };
    auto drag = [&] (int b, float dx, float dy) { auto& k = g.dot (b); const auto a = at (b); k.press (a); for (int i = 1; i <= 5; ++i) k.moveTo (a + juce::Point<float> (dx, dy) * (float (i) / 5.0f)); k.letGo(); };
    // By the mouse.
    set (p, "eq.on", 0.0f); g.refresh();
    { const auto was = at (2); drag (2, 60, -40);
      check (g.chosen() == 2 && get (p, "eq.on") == 1.0f && std::fabs (get (p, "eq.bell1.freq") - g.hzAt (was.x + 60)) < 12.0f && std::fabs (get (p, "eq.bell1.gain") - g.dbAt (was.y - 40)) < 0.2f && at (2).getDistanceFrom (was + juce::Point<float> (60, -40)) < 1.5f,
             "a dot dragged goes with the mouse, and turns the EQ on: " + g.words (2).toStdString()); }
    { drag (0, 80, -50); check (get (p, "eq.lowCut.on") == 1.0f && get (p, "eq.lowCut.freq") > 40.0f && std::fabs (at (0).y - g.yOf (0)) < 1.0f, "a cut's goes sideways only, and comes on: " + g.words (0).toStdString()); }
    drag (4, 0, -1000); check (get (p, "eq.highShelf.gain") == 15.0f && get (p, "eq.highShelf.freq") == 8000.0f, "15 dB is the most");
    drag (4, 2000, 0); check (get (p, "eq.highShelf.freq") == 20000.0f && g.getLocalBounds().contains (g.dot (4).getBounds()), "and 20 kHz, still in the picture");
    {
        auto wheel = [&] (int b, float by) { juce::MouseWheelDetails w {}; w.deltaY = by; auto& k = g.dot (b); k.mouseWheelMove (juce::MouseEvent (juce::Desktop::getInstance().getMainMouseSource(), {}, {}, 0, 0, 0, 0, 0, &k, &k, {}, {}, {}, 1, false), w); };
        const float was = get (p, "eq.bell1.width"); wheel (2, 0.234f); const float more = get (p, "eq.bell1.width"); wheel (2, -0.234f); wheel (2, -0.234f);
        wheel (0, 0.234f); const float steep = get (p, "eq.lowCut.slope"); wheel (0, -0.234f); wheel (0, -0.234f); wheel (0, -0.234f);
        check (more > was * 1.1f && get (p, "eq.bell1.width") < was && steep == 2.0f && get (p, "eq.lowCut.slope") == 0.0f, "the wheel widens a bell and steepens a cut, a notch at a time");
    }
    shot ("eq-set.png");
    // By the keys.
    {
        using K = juce::KeyPress;
        auto key = [&] (int b, int code, bool shift = false) { g.dot (b).keyPressed (K (code, shift ? juce::ModifierKeys::shiftModifier : juce::ModifierKeys::noModifiers, 0)); };
        set (p, { { "eq.bell2.freq", 1000.0f }, { "eq.bell2.gain", 0.0f }, { "eq.bell2.width", 1.0f }, { "eq.lowCut.freq", 20.0f } }); g.refresh();
        key (3, K::upKey); key (3, K::upKey, true); key (3, K::rightKey); key (3, K::pageUpKey);
        check (get (p, "eq.bell2.gain") == 3.0f && get (p, "eq.bell2.freq") == 1059.0f && std::fabs (get (p, "eq.bell2.width") - 1.12f) < 1e-4f, "the arrows and Page Up move it: " + g.words (3).toStdString());
        key (0, K::upKey); check (get (p, "eq.lowCut.freq") == 21.0f, "a cut at the bottom still moves");
        key (3, K::returnKey); const bool off = get (p, "eq.bell2.on") == 0.0f; key (3, K::upKey); const bool on = get (p, "eq.bell2.on") == 1.0f; key (3, K::deleteKey);
        check (off && on && get (p, "eq.bell2.gain") == 0.0f && get (p, "eq.bell2.freq") == 2500.0f && get (p, "eq.bell2.width") == 1.0f, "Enter switches it, turning it brings it back on, Delete puts it back");
        auto handler = g.dot (3).createAccessibilityHandler();
        handler->getValueInterface()->setValue (-4.0);
        check (get (p, "eq.bell2.gain") == -4.0f && handler->getValueInterface()->getCurrentValueAsString() == "2.50 kHz, -4.0 dB, 1.00 octaves wide", "and a screen reader reads and moves it: " + handler->getValueInterface()->getCurrentValueAsString().toStdString());
    }
    // Buttons and dials.
    click ("Flat"); check (p.eqSettings().flat() && get (p, "eq.lowCut.freq") == 30.0f && get (p, "eq.highShelf.freq") == 8000.0f, "Flat puts all six back");
    click ("Show EQ High Cut");
    if (auto* dial = dynamic_cast<px::ui::Dial*> (find ("EQ High Cut Frequency")))
    {
        const bool dim = dial->isVisible() && dial->getAlpha() < 0.7f;
        dial->keyPressed (juce::KeyPress (juce::KeyPress::pageDownKey)); g.refresh();
        check (dim && get (p, "eq.highCut.on") == 1.0f && get (p, "eq.highCut.freq") < 15000.0f && dial->getAlpha() == 1.0f, "a cut's dial is dimmed while it is off, and turning it brings it on");
    }
    else check (false, "EQ page: the high cut's dial");
    click ("EQ High Cut"); const bool one = get (p, "eq.highCut.on") == 0.0f; click ("EQ"); const bool none = get (p, "eq.on") == 0.0f; click ("EQ");
    check (one && none && get (p, "eq.on") == 1.0f, "a band's switch, and the one for all");
    // The curve is where the sound is: in and out, as drawn, are a band's gain apart.
    {
        click ("Flat"); set (p, { { "eq.bell1.freq", 1000.0f }, { "eq.bell1.gain", -12.0f } }); g.refresh();
        prepare (p, 2, 2, 480); const Audio x = tone (1000.0, 4800);
        for (int k = 0; k < 40; ++k) { g.look(); (void) play (p, x, 2, 480); }
        const float before = g.level (false, 1000.0f), after = g.level (true, 1000.0f);
        check (std::fabs (before - after - 12.0f) < 0.5f && std::fabs (before - 10.0f * std::log10 (0.05f)) < 1.0f, "behind the curve, the sound going in and coming out: " + std::to_string (before) + " and " + std::to_string (after) + " dB");
        set (p, { { "eq.bell1.gain", 3.0f }, { "eq.bell1.freq", 220.0f }, { "eq.highShelf.gain", -6.0f }, { "eq.lowCut.on", 1.0f }, { "eq.lowCut.freq", 60.0f } }); g.refresh();
        Audio pink = noise (2, 4800); for (int ch = 0; ch < 2; ++ch) { float z = 0; for (int i = 0; i < 4800; ++i) { z += 0.06f * (pink.getSample (ch, i) - z); pink.setSample (ch, i, 2.0f * z + 0.1f * pink.getSample (ch, i)); } }
        for (int k = 0; k < 40; ++k) { g.look(); (void) play (p, pink, 2, 480); }
        shot ("eq-playing.png");
        for (int k = 0; k < 60; ++k) g.look();
        check (g.level (true, 1000.0f) < -76.0f, "and it falls away once the host stops");
    }
}

void everyVersion()
{
    // One value at a time first: what is not a number a float holds is the default; a number too
    // large for the control is its end. The plugin is fast-math, so "nan" once got through.
    for (const char* j : { "nan", "inf", "-inf", "1e40", "-1e40", "1e9", "-1e9", "abc", "" })
    {
        ParalluxProcessor t; set (t, "decorr.haas", 7.0f);
        load (t, blob (juce::String ("<PARALLUX stateVersion=\"19\"><PARAM id=\"decorr.haas\" value=\"") + j + "\"/></PARALLUX>"));
        const float v = get (t, "decorr.haas"), want = juce::String (j) == "1e9" ? 25.0f : 0.0f;
        check (px::isFinite (v) && v == want, std::string ("a saved decorr.haas of \"") + j + "\" opens as " + std::to_string (want));
    }
    std::mt19937 rng (149);
    auto unit = [&rng] { return std::uniform_real_distribution<float> (0.0f, 1.0f) (rng); };
    ParalluxProcessor scratch;
    auto ranged = [] (ParalluxProcessor& p)
    {
        std::vector<juce::RangedAudioParameter*> all;
        for (auto* q : p.getParameters()) if (auto* r = dynamic_cast<juce::RangedAudioParameter*> (q)) all.push_back (r);
        return all;
    };
    // What the parameter makes of v, as it holds it.
    auto held = [&] (const juce::String& id, float v) { auto* r = scratch.state().getParameter (id); return r->convertFrom0to1 (r->convertTo0to1 (v)); };
    auto messUp = [&] (ParalluxProcessor& p)
    {
        for (auto* r : ranged (p)) r->setValueNotifyingHost (unit());
        p.storeSlot (0);
        for (auto* r : ranged (p)) r->setValueNotifyingHost (unit());
    };
    auto allOf = [&] (ParalluxProcessor& p)
    {
        std::map<juce::String, float> m;
        for (auto* r : ranged (p)) m[r->getParameterID()] = r->convertFrom0to1 (r->getValue());
        return m;
    };
    const auto folder = juce::File::getSpecialLocation (juce::File::tempDirectory).getChildFile ("parallux-test-versions");
    folder.deleteRecursively();
    folder.createDirectory();

    for (int version = 0; version <= 18; ++version)
    {
        const auto at = "version " + std::to_string (version) + (version == 0 ? " (none written)" : "") + ": ";
        const int has = std::max (version, 1);       // a state with no version is Phase 1's
        juce::XmlElement xml ("PARALLUX");
        if (version > 0) xml.setAttribute ("stateVersion", version);
        std::map<juce::String, float> saved;
        for (auto* r : ranged (scratch))
            if (r->getVersionHint() <= has)
            {
                const float v = r->convertFrom0to1 (unit());
                auto* e = xml.createNewChildElement ("PARAM");
                e->setAttribute ("id", r->getParameterID());
                e->setAttribute ("value", double (v));
                saved[r->getParameterID()] = v;
            }

        // What it should open as.
        std::map<juce::String, float> want;
        for (auto* r : ranged (scratch))
        {
            const auto id = r->getParameterID();
            want[id] = saved.count (id) ? held (id, saved[id]) : r->convertFrom0to1 (r->getDefaultValue());
        }
        const std::map<juce::String, float> sameAs {
            { "width.low", saved["width.mid"] }, { "width.high", saved["width.mid"] },
            { "decorr.low", saved["decorr.mid"] }, { "decorr.high", saved["decorr.mid"] },
            { "split.lowMid", 160.0f }, { "split.midHigh", 3200.0f },
            { "pan.low", 0.0f }, { "pan.mid", 0.0f }, { "pan.high", 0.0f },
            { "pan.lfoDepth.low", 0.0f }, { "pan.lfoDepth.mid", 0.0f }, { "pan.lfoDepth.high", 0.0f }, { "split.solo", 0.0f },
            { "dist.low", 0.0f }, { "dist.mid", 0.0f }, { "dist.high", 0.0f },
            { "space.send.low", 0.0f }, { "space.send.mid", 0.0f }, { "space.send.high", 0.0f },
            { "dist.air", 100.0f }, { "dist.horizon", 71.0f },
            { "reverb.left", 100.0f }, { "reverb.centre", 100.0f }, { "reverb.right", 100.0f },
            { "delay.left", 0.0f }, { "delay.centre", 0.0f }, { "delay.right", 0.0f },
            { "shimmer.left", 0.0f }, { "shimmer.centre", 0.0f }, { "shimmer.right", 0.0f },
            { "below.amount", 0.0f }, { "tex.level", -61.0f }, { "axis.level", 1.0f }, { "grain.mix", 0.0f }, { "grain.room", 0.0f },
            { "env.width.amount", 0.0f }, { "env.pan.amount", 0.0f }, { "env.dist.amount", 0.0f }, { "env.tex.amount", 0.0f },
            { "out.parallel", 0.0f }, { "macro.width", 100.0f }, { "macro.depth", 0.0f }, { "macro.shimtex", 100.0f },
            { "macro.shine", 0.0f }, { "tone.bright", 0.0f }, { "below.scoop", 0.0f }, { "grain.soften", 0.0f }, { "grain.octave", 0.0f }, { "grain.delay", 0.0f }, { "grain.shimmer", 0.0f } };
        for (auto& [id, v] : sameAs)
            if (! saved.count (id)) want[id] = held (id, v);
        if (has < 6) want["dist.air"] = 100.0f;      // a frequency then, and dropped (D-58)

        auto agrees = [&] (ParalluxProcessor& p, const std::string& how)
        {
            const auto got = allOf (p);
            int wrong = 0;
            for (auto& [id, v] : want)
                if (got.at (id) != v)
                {
                    if (++wrong <= 3) std::printf ("      %s: %s is %g, not %g\n", how.c_str(), id.toRawUTF8(), double (got.at (id)), double (v));
                }
            check (wrong == 0, at + how);
        };

        juce::MemoryBlock project; juce::AudioProcessor::copyXmlToBinary (xml, project);
        ParalluxProcessor fresh; load (fresh, project);
        agrees (fresh, "opened as a project into a fresh plugin");
        ParalluxProcessor used; messUp (used); load (used, project);
        agrees (used, "into one already in use");
        check (! used.slotFilled (0) && ! used.slotFilled (1), at + "and the slots it had are gone with the rest");

        const auto file = folder.getChildFile ("v" + juce::String (version) + ".pxpreset");
        xml.writeTo (file);
        ParalluxProcessor viaPreset; messUp (viaPreset);
        check (viaPreset.loadPreset (file), at + "it loads as a preset file");
        agrees (viaPreset, "as a preset file, into a plugin in use");

        // As a slot inside a project of the same version: A and B were never in one so old, but
        // the path that reads them must be as careful as the rest.
        juce::XmlElement withSlot (xml);
        auto* a = withSlot.createNewChildElement ("SLOT_A");
        for (auto* e : xml.getChildIterator()) a->addChildElement (new juce::XmlElement (*e));
        juce::MemoryBlock slotted; juce::AudioProcessor::copyXmlToBinary (withSlot, slotted);
        ParalluxProcessor viaSlot; load (viaSlot, slotted);
        for (auto* r : ranged (viaSlot)) r->setValueNotifyingHost (unit());
        check (viaSlot.recallSlot (0), at + "a slot in it recalls");
        agrees (viaSlot, "as slot A, recalled over other settings");

        // Saved again, it is a current project, and reopens the same anywhere.
        const auto again = save (fresh);
        const auto x2 = juce::AudioProcessor::getXmlFromBinary (again.getData(), int (again.getSize()));
        check (x2 != nullptr && x2->getIntAttribute ("stateVersion") == 24, at + "saved again as version 24");
        ParalluxProcessor reopened; messUp (reopened); load (reopened, again);
        agrees (reopened, "saved again and reopened into one in use");

        // Damaged: about a quarter of what it names, each in one of these ways.
        juce::XmlElement bad (xml);
        const char* junk[] { "nan", "inf", "-inf", "", "abc", "1e40", "-1e40", "1e-45" };
        std::vector<juce::XmlElement*> kids;
        for (auto* e : bad.getChildIterator()) kids.push_back (e);
        for (auto* e : kids)
        {
            if (unit() > 0.25f) continue;
            switch (int (unit() * 4.0f))
            {
                case 0:  e->setAttribute ("value", junk[int (unit() * 7.99f)]); break;
                case 1:  e->removeAttribute ("value"); break;
                case 2:  { auto* twin = new juce::XmlElement (*e); twin->setAttribute ("value", double (unit() * 2e4f - 1e4f)); bad.addChildElement (twin); } break;
                default: e->setAttribute ("value", double (unit() < 0.5f ? -1e9 : 1e9)); break;
            }
        }
        bad.createNewChildElement ("PARAM")->setAttribute ("id", "no.such.thing");
        bad.createNewChildElement ("NOT_A_PARAM")->setAttribute ("value", 3.0);
        juce::MemoryBlock damaged; juce::AudioProcessor::copyXmlToBinary (bad, damaged);
        ParalluxProcessor d1; load (d1, damaged);
        ParalluxProcessor d2; messUp (d2); load (d2, damaged);
        const auto f1 = allOf (d1), f2 = allOf (d2);
        bool sane = true;
        for (auto* r : ranged (d2)) sane = sane && r->getValue() >= 0.0f && r->getValue() <= 1.0f && px::isFinite (r->getValue());
        for (auto& [id, v] : f1)
            if (f2.at (id) != v) std::printf ("      damaged: %s is %g fresh, %g in use\n", id.toRawUTF8(), double (v), double (f2.at (id)));
        check (sane && f1 == f2, at + "damaged, every value in range, and the same in a fresh plugin and one in use");
        prepare (d2, 2, 2, 512);
        Audio b = noise (2, 512);
        juce::MidiBuffer midi;
        bool finite = true;
        for (int k = 0; k < 40; ++k)
        {
            b = noise (2, 512);
            d2.processBlock (b, midi);
            for (int c = 0; c < 2; ++c) for (int i = 0; i < 512; ++i) finite = finite && px::isFinite (b.getSample (c, i));
        }
        check (finite, at + "and it plays, every sample a number");
    }

    // From a later version than this one: what it knows is opened, what it does not is passed over.
    {
        ParalluxProcessor p; messUp (p);
        load (p, blob ("<PARALLUX stateVersion=\"27\"><PARAM id=\"width.mid\" value=\"40.0\"/><PARAM id=\"some.future.thing\" value=\"3.0\"/></PARALLUX>"));
        check (get (p, "width.mid") == 40.0f && get (p, "macro.axis") == 0.0f && get (p, "tone.bright") == 0.0f,
               "a later version's project opens what it can, the rest at Init");
    }
    folder.deleteRecursively();
}

} // namespace

int main (int argc, char** argv)
{
    juce::ScopedJuceInitialiser_GUI init;
    // The tests mark a checklist of their own, never the tester's (D-187).
    {
        const auto mine = juce::File::getSpecialLocation (juce::File::tempDirectory).getChildFile ("Parallux test checklist.txt");
        mine.deleteFile();
        Checklist::useFile (mine);
    }
   #if JUCE_MAC
    juce::initialiseNSApplication();
   #endif
    // Whatever the person running the tests has chosen, the tests start with motion on and the
    // window at 100%, and never write either down (D-129, D-130).
    px::ui::keepSettingsInMemory();
    px::ui::setReducedMotion (false, false);
    px::ui::setWindowScale (1.0f, false);
    px::ui::setHighContrast (false, false);
    px::ui::setReadableText (false, false);
    px::ui::setWelcomeSeen (true, false);      // shut, but where welcome() opens it
    if (argc > 1 && std::string (argv[1]) == "--cpu") return presetCpu();
    if (argc > 2 && std::string (argv[1]) == "--day") return dayRun (std::atof (argv[2]), argc > 3 ? std::atoll (argv[3]) : 1);
    if (argc > 2 && std::string (argv[1]) == "--soak") return soakFor (std::atof (argv[2]), argc > 3 ? std::atoll (argv[3]) : 1);
    if (argc > 2 && std::string (argv[1]) == "--shots") return shots (argv[2]);
    if (argc > 1 && std::string (argv[1]) == "--look") return lookAt (argc > 2 ? argv[2] : px::ui::UpdateCheck::file);
    if (argc > 2 && std::string (argv[1]) == "--presets") return presetAudit (argc - 2, argv + 2);
    // --part 2 8: the second of eight parts, each a process of its own, all together every section
    // (scripts/test-plugin.ps1). Without it, the lot in turn. Each needs its own temp folder.
    int part = 1, partsOf = 1;
    if (argc > 3 && std::string (argv[1]) == "--part")
    {
        part = std::atoi (argv[2]); partsOf = std::atoi (argv[3]);
        if (partsOf < 1 || part < 1 || part > partsOf) { std::printf ("\nstopped: --part needs which, and of how many\n"); return 2; }
        argc -= 3; argv += 3;
    }
    // A picture is written only to a name ending .png, never over anything else: an older build
    // given --presets once wrote its picture over a test WAV (D-137).
    for (int i = 1; i < argc; ++i)
        if (! juce::String (argv[i]).endsWithIgnoreCase (".png"))
        {
            std::printf ("\nstopped: %s is not a picture's name (.png); nothing was run or written\n", argv[i]);
            return 2;
        }
    if (part == 1) parameters();
    {
        // Everything after this looks parameters up by these IDs.
        ParalluxProcessor p;
        for (const char* id : kIds)
            if (p.state().getParameter (id) == nullptr)
            {
                std::printf ("\nstopped: there is no parameter %s\n", id);
                return 1;
            }
    }
    struct Section { const char* name; std::function<void()> run; };
    const Section sections[] {
        { "mapping", [&] { mapping(); } },
        { "savedProjects", [&] { savedProjects(); } },
        { "reachTheChain", [&] { reachTheChain(); } },
        { "typing", [&] { typing(); } },
        { "panner", [&] { panner(); } },
        { "layouts", [&] { layouts(); } },
        { "playback", [&] { playback(); } },
        { "bandEditor", [&] { bandEditor(); } },
        { "solo", [&] { solo(); } },
        { "meters", [&] { meters(); } },
        { "hints", [&] { hints(); } },
        { "room", [&] { room(); } },
        { "sides", [&] { sides(); } },
        { "below", [&] { below(); } },
        { "presets", [&] { presets(); } },
        { "calmed", [&] { calmed (argc > 8 ? argv[8] : nullptr); } },             // ... calm-below.png, calm-grains.png
        { "knobsHeard", [&] { knobsHeard (argc > 8 ? argv[8] : nullptr); } },         // ... update.png heard.png (and others named heard-)
        { "updateNotice", [&] { updateNotice (argc > 7 ? argv[7] : nullptr); } },      // ... readable.png update.png
        { "readable", [&] { readable (argc > 6 ? argv[6] : nullptr); } },      // ... contrast.png readable.png
        { "contrast", [&] { contrast (argc > 5 ? argv[5] : nullptr); } },      // ... keys.png contrast.png
        { "keyboard", [&] { keyboard (argc > 4 ? argv[4] : nullptr); } },      // test_plugin a.png b.png welcome.png keys.png
        { "welcome", [&] { welcome (argc > 3 ? argv[3] : nullptr); } },    // test_plugin a.png b.png welcome.png
        { "landButton", [&] { landButton(); } },
        { "userPresets", [&] { userPresets(); } },
        { "takesOver", [&] { takesOver(); } },
        { "shaper", [&] { shaper(); } },
        { "texture", [&] { texture(); } },
        { "keep", [&] { keep(); } },
        { "grain", [&] { grain(); } },
        { "envelopes", [&] { envelopes(); } },
        { "anyKnob", [&] { anyKnob(); } },
        { "envPage", [&] { envPage (std::getenv ("PX_ENV_SHOT")); } },
        { "outputEq", [&] { outputEq(); } },
        { "eqPage", [&] { eqPage (std::getenv ("PX_EQ_SHOT")); } },
        { "routing", [&] { routing(); } },
        { "randomSettings", [&] { randomSettings(); } },
        { "robustness", [&] { robustness(); } },
        { "axisSlam", [&] { axisSlam(); } },
        { "everyVersion", [&] { everyVersion(); } },
        { "crashLog", [&] { crashLog(); } },
        { "feedbackForm", [&] { feedbackForm (std::getenv ("PX_FEEDBACK_SHOT")); } },
        { "macros", [&] { macros(); } },
        { "heardFromInit", [&] { heardFromInit(); } },
        { "metersPage", [&] { metersPage(); } },
        { "frontPanel", [&] { frontPanel (argc > 2 ? argv[2] : nullptr); } },
        { "editor", [&] { editor (argc > 1 ? argv[1] : nullptr); } },
    };
    int at = 0;
    for (const auto& one : sections)
    {
        if (at++ % partsOf != part - 1) continue;
        const double from = juce::Time::getMillisecondCounterHiRes();
        one.run();
        std::printf ("section %s: %.1f s\n", one.name, (juce::Time::getMillisecondCounterHiRes() - from) / 1000.0);
        std::fflush (stdout);
    }
    if (fails > 0) std::printf ("\n%d failed\n", fails);
    else std::printf ("\nall good\n");
    return fails ? 1 : 0;
}
