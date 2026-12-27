#include "PluginProcessor.h"
#include "PluginEditor.h"
#include "ParamInfo.h"
#include "Presets.h"
#include "Rand.h"
#include "Owned.h"
#include "CrashLog.h"

#include <algorithm>
#include <cmath>
#include <functional>
#include <iterator>
#include <cstdint>
#include <cstring>
#include <limits>
#include <set>

namespace {
// Saved projects carry this, so they keep opening as the plugin grows.
//   1  Phase 1: width.mid and decorr.mid drive the whole signal
//   2  Phase 2: three bands
//   3  Phase 2: the panner, which older projects get centred and still
//   4  Phase 2: solo, which older projects get off
//   5  Phase 3: distance and the room, which older projects send nothing to
//   6  Phase 3: Distance to a horizon. dist.air was a frequency in 5 and is now an
//      amount, so a 5's is dropped
//   7  Phase 3: left, centre and right; the delay and the shimmer, which older
//      projects send nothing to
//   8  Phase 3: Underground and Underwater, which older projects are not in
//   9  Phase 3: softer attacks, the leak and the breath (D-74), which the places have
//      and an 8 gets with them
//  10  Phase 3: the wet duck and the transient shaper (D-81), which older projects are without
//  11  Phase 5: the texture field (D-84), off in older projects
//  ...
//  17  Stage F-1: the front panel's Width, Depth and Shimmer and Texture macros, neutral in older projects
//  18  The front panel's own Shimmer/Texture (D-107), adding nothing in older projects
//  19  Brightness (D-110), untouched in older projects
//  20  Scoop and the grains' Soften (D-184), both at 0 in older projects, which sound as they did
//  21  The grains' Octave (D-186), off in older projects
//  22  The grains' own sends to the delay and the shimmer (D-190), at 0 in older projects
//  23  The four envelopes for any knob (D-193): their Amounts, 0 in older projects, and "envelopes", what they are on
//  24  The output EQ (D-197), flat in older projects, as it is by default
constexpr int kStateVersion = 24;

// The version each parameter first appeared in. Never changes for an ID.
constexpr int kPhase1 = 1, kPhase2 = 2, kPanner = 3, kSolo = 4, kRoom = 5, kHorizon = 6, kSides = 7, kBelow = 8, kBreath = 9, kShaper = 10, kTexture = 11, kKeep = 12, kGrain = 13, kGrainRoom = 14, kEnv = 15, kRouting = 16, kMacros = 17, kShine = 18, kBright = 19, kSoften = 20, kOctave = 21, kGrainSends = 22, kAnyKnob = 23, kEq = 24;

// delay.time's choices: quarter notes, or bars of the host's. Never reordered.
struct DelayNote { const char* name; double quarters; double bars; };
constexpr DelayNote kDelayNotes[] {
    { "1/32", 0.125, 0 }, { "1/16 triplet", 1.0 / 6, 0 }, { "1/16", 0.25, 0 }, { "1/8 triplet", 1.0 / 3, 0 }, { "1/16 dotted", 0.375, 0 },
    { "1/8", 0.5, 0 }, { "1/4 triplet", 2.0 / 3, 0 }, { "1/8 dotted", 0.75, 0 }, { "1/4", 1, 0 }, { "1/4 dotted", 1.5, 0 }, { "1/2", 2, 0 },
    { "1 bar", 0, 1 }, { "2 bars", 0, 2 } };

// shimmer.interval's choices, in semitones. Never reordered.
constexpr int kIntervals[] { -12, -5, 5, 7, 12, 19 };

// pan.lfoRate's choices, in bars. Never reordered: projects save the position.
constexpr double kRateBars[] { 1.0 / 16, 1.0 / 8, 1.0 / 4, 1.0 / 2, 1.0, 2.0, 4.0, 8.0 };

// A range that snaps to whole steps counted from zero. JUCE's own snapping adds
// start + interval * n in float, and whether that lands on exactly 0 or 100 is up
// to the compiler: on Linux it did not, and the plugin never nulled (D-37). The
// mapping to 0-1 is JUCE's, so automation means what it always did.
juce::NormalisableRange<float> steps (float lo, float hi, int perUnit, float skew = 1.0f)
{
    // Used by the mapping too: JUCE does not snap on every path, the first
    // default among them.
    auto snap = [perUnit] (float a, float b, float v)
    {
        return juce::jlimit (a, b, float (std::round (double (v) * perUnit) / perUnit));
    };
    juce::NormalisableRange<float> r {
        lo, hi,
        [skew, snap] (float a, float b, float p) { return snap (a, b, a + (b - a) * (skew == 1.0f ? p : std::pow (p, 1.0f / skew))); },
        [skew] (float a, float b, float v) { const float p = (v - a) / (b - a); return skew == 1.0f ? p : std::pow (p, skew); },
        snap };
    r.interval = 1.0f / float (perUnit);
    return r;
}

// One of the six that say how much of the left, centre and right the delay and the shimmer get.
bool isEffectSend (const juce::String& id)
{
    namespace P = px::param;
    for (const auto* i : { &P::echoL, &P::echoC, &P::echoR, &P::haloL, &P::haloC, &P::haloR }) if (id == i->id) return true;
    return false;
}

// Gives a saved state whatever it was saved too early to have, chosen so that it
// sounds as it did. Goes by what is missing rather than by version alone, so a
// state with no version, or a damaged one, is completed the same way.
void migrate (juce::ValueTree& tree)
{
    namespace P = px::param;
    auto find = [&tree] (const char* id) { return tree.getChildWithProperty ("id", id); };
    auto add = [&] (const P::Info& i, const juce::var& value)
    {
        if (find (i.id).isValid() || value.isVoid())
            return;
        juce::ValueTree v { "PARAM" };
        v.setProperty ("id", i.id, nullptr);
        v.setProperty ("value", value, nullptr);
        tree.appendChild (v, nullptr);
    };
    auto mid = [&] (const P::Info& i, float otherwise)
    {
        const auto v = find (i.id);
        return v.hasProperty ("value") ? v["value"] : juce::var (otherwise);
    };

    const auto width = mid (P::width, 100.0f), decorr = mid (P::decorr, 0.0f);
    add (P::widthLow,   width);
    add (P::widthHigh,  width);
    add (P::decorrLow,  decorr);
    add (P::decorrHigh, decorr);
    add (P::lowMid,     160.0f);
    add (P::midHigh,    3200.0f);

    // Before the panner: centred and still.
    for (const auto* i : { &P::panLow, &P::pan, &P::panHigh, &P::depthLow, &P::depth, &P::depthHigh })
        add (*i, 0.0f);
    add (P::solo, 0.0f);

    // Before distance and the room: nothing pushed away and nothing sent.
    for (const auto* i : { &P::distLow, &P::dist, &P::distHigh, &P::sendLow, &P::send, &P::sendHigh })
        add (*i, 0.0f);

    // A frequency would be read as a great deal of air.
    if (int (tree.getProperty ("stateVersion", 0)) < 6)
        tree.removeChild (find (P::air.id), nullptr);
    add (P::air, 100.0f);
    add (P::horizon, px::Distance::kHorizon);

    // Before left, centre and right: everything to the reverb, and nothing to the rest.
    for (const auto* i : { &P::reverbL, &P::reverbC, &P::reverbR })
        add (*i, 100.0f);
    for (const auto* i : { &P::echoL, &P::echoC, &P::echoR, &P::haloL, &P::haloC, &P::haloR })
        add (*i, 0.0f);

    // Before Underground and Underwater: at Land.
    add (P::belowAmount, 0.0f);

    // Before the texture field: off.
    add (P::texLevel, -61.0f);

    // Before Keep Level: on, as John chose for every project (D-87).
    add (P::keepLevel, 1.0f);

    // Before the granular cloud: silent.
    add (P::grainMix, 0.0f);

    // Before Grain Room: the cloud dry, as it was (D-94).
    add (P::grainRoom, 0.0f);

    // Before the field envelopes: nothing moved (D-95).
    for (const auto* i : { &P::envWidthAmt, &P::envPanAmt, &P::envDistAmt, &P::envTexAmt })
        add (*i, 0.0f);

    // Before Field Select: the whole field (D-97).
    add (P::parallel, 0.0f);

    // Before the front panel's macros: neutral.
    add (P::macroWidth, 100.0f);
    add (P::macroDepth, 0.0f);
    add (P::macroShimTex, 100.0f);

    // Before the front panel's own Shimmer/Texture: nothing added (D-107).
    add (P::shine, 0.0f);

    // Before Brightness: untouched (D-110).
    add (P::bright, 0.0f);

    // Before Scoop and Soften: neither (D-184). A new instance starts with both on.
    add (P::belowScoop, 0.0f);
    add (P::grainSoften, 0.0f);

    // Before Octave: off (D-186).
    add (P::grainOctave, 0.0f);

    // Before the grains' own sends: none (D-190).
    add (P::grainDelay, 0.0f);
    add (P::grainShimmer, 0.0f);

    // Before the four envelopes for any knob: they do nothing (D-193).
    for (const auto* i : { &P::env1Amt, &P::env2Amt, &P::env3Amt, &P::env4Amt })
        add (*i, 0.0f);
}
}

juce::AudioProcessorValueTreeState::ParameterLayout ParalluxProcessor::layout()
{
    using namespace juce;
    namespace P = px::param;
    AudioProcessorValueTreeState::ParameterLayout l;

    // IDs are permanent once a build has been shared (playbook, session rule 4).
    auto pct = [] (float v, int) { return String (v, 1) + " %"; };
    auto db  = [] (float v, int) { return String (v, 1) + " dB"; };
    auto ms  = [] (float v, int) { return String (v, 1) + " ms"; };
    auto hz  = [] (float v, int) { return v < 20.0f ? String ("Off") : String (roundToInt (v)) + " Hz"; };

    auto fl = [&] (const P::Info& i, NormalisableRange<float> r, float def, auto toText, int since = kPhase1,
                   std::function<float (const String&)> fromText = [] (const String& s) { return s.getFloatValue(); })
    {
        l.add (std::make_unique<AudioParameterFloat> (
            ParameterID { i.id, since }, i.name, r, def,
            AudioParameterFloatAttributes().withStringFromValueFunction (toText)
                                           .withValueFromStringFunction (fromText)));
    };
    auto choice = [&] (const P::Info& i, StringArray items, int def, int since = kPhase1)
    {
        l.add (std::make_unique<AudioParameterChoice> (
            ParameterID { i.id, since }, i.name, items, def));
    };

    fl (P::axis,    steps (-100.0f, 100.0f, 10), 0.0f, [] (float v, int) { return String (v, 1); });
    fl (P::mix,     steps (0.0f, 100.0f, 10),   100.0f, pct);
    fl (P::inTrim,  steps (-24.0f, 24.0f, 10),  0.0f, db);
    fl (P::outTrim, steps (-24.0f, 24.0f, 10),  0.0f, db);

    // Phase 1. Ranges and defaults from the playbook's parameter list, except
    // that bass mono and the guard default to off so the plugin nulls (D-21).
    choice (P::widthMode, { "Classic", "180", "Ultra" }, 0);
    fl (P::width,    steps (0.0f, 200.0f, 10), 100.0f, pct);
    fl (P::decorr,   steps (0.0f, 100.0f, 10), 0.0f, pct);
    fl (P::haas,     steps (0.0f, 25.0f, 100), 0.0f, ms);
    fl (P::bassMono, steps (0.0f, 300.0f, 1, 0.6f), 0.0f, hz);
    choice (P::corrGuard, { "Off", "Soft", "Hard" }, 0);
    fl (P::ceiling,  steps (-3.0f, 0.0f, 10), -0.3f, db);

    // Phase 2, the bands. After the Phase 1 parameters, so a host that goes by
    // position still finds those where they were.
    auto range = [] (float lo, float hi, float centre)
    {
        // The skew that puts centre at the middle of the knob.
        return steps (lo, hi, 1, std::log (0.5f) / std::log ((centre - lo) / (hi - lo)));
    };
    fl (P::widthLow,   steps (0.0f, 200.0f, 10), 100.0f, pct, kPhase2);
    fl (P::widthHigh,  steps (0.0f, 200.0f, 10), 100.0f, pct, kPhase2);
    fl (P::decorrLow,  steps (0.0f, 100.0f, 10), 0.0f, pct, kPhase2);
    fl (P::decorrHigh, steps (0.0f, 100.0f, 10), 0.0f, pct, kPhase2);
    fl (P::lowMid,     range (40.0f, 800.0f, 160.0f), 160.0f, hz, kPhase2);
    fl (P::midHigh,    range (800.0f, 12000.0f, 3200.0f), 3200.0f, hz, kPhase2);

    // The panner, after everything before it for the same reason.
    auto side = [] (float v, int)
    {
        return v == 0.0f ? String ("Centre") : String (std::abs (v), 1) + (v < 0.0f ? " L" : " R");
    };
    auto fromSide = [] (const String& s)
    {
        const auto t = s.trim().toUpperCase();
        return t.endsWithChar ('L') ? -std::abs (t.getFloatValue()) : t.getFloatValue();
    };
    auto perSecond = [] (float v, int) { return String (v, 2) + " Hz"; };
    for (const auto* i : { &P::panLow, &P::pan, &P::panHigh })
        fl (*i, steps (-100.0f, 100.0f, 10), 0.0f, side, kPanner, fromSide);
    for (const auto* i : { &P::depthLow, &P::depth, &P::depthHigh })
        fl (*i, steps (0.0f, 100.0f, 10), 0.0f, pct, kPanner);
    choice (P::lfoRate, { "1/16 bar", "1/8 bar", "1/4 bar", "1/2 bar", "1 bar", "2 bars", "4 bars", "8 bars" }, 4, kPanner);
    fl (P::lfoHz, steps (0.01f, 20.0f, 100, std::log (0.5f) / std::log ((1.0f - 0.01f) / (20.0f - 0.01f))), 1.0f, perSecond, kPanner);
    choice (P::lfoShape, { "Sine", "Triangle", "Random" }, 0, kPanner);
    choice (P::lfoSync, { "Off", "On" }, 1, kPanner);
    choice (P::solo, { "Off", "Low", "Mid", "High" }, 0, kSolo);

    // Distance and the room, after everything before them.
    auto seconds = [] (float v, int) { return String (v, 2) + " s"; };
    auto rooms = [] (float v, int)
    {
        return v == 0.0f ? String ("Own rooms") : String (std::abs (v), 1) + (v < 0.0f ? " A" : " B");
    };
    auto fromRooms = [] (const String& s)
    {
        const auto t = s.trim().toUpperCase();
        return t.endsWithChar ('A') ? -std::abs (t.getFloatValue()) : t.getFloatValue();
    };
    for (const auto* i : { &P::distLow, &P::dist, &P::distHigh })
        fl (*i, steps (0.0f, 100.0f, 10), 0.0f, pct, kRoom);
    fl (P::air, steps (0.0f, 300.0f, 10), 100.0f, pct, kRoom);
    for (const auto* i : { &P::sendLow, &P::send, &P::sendHigh })
        fl (*i, steps (0.0f, 100.0f, 10), 0.0f, pct, kRoom);
    for (const auto* i : { &P::sizeA, &P::sizeB })
        fl (*i, steps (0.0f, 100.0f, 10), 40.0f, pct, kRoom);
    for (const auto* i : { &P::decayA, &P::decayB })
        fl (*i, steps (0.2f, 12.0f, 100, std::log (0.5f) / std::log ((1.8f - 0.2f) / (12.0f - 0.2f))), 1.8f, seconds, kRoom);
    for (const auto* i : { &P::dampA, &P::dampB })
        fl (*i, range (1000.0f, 20000.0f, 6000.0f), 6000.0f, hz, kRoom);
    for (const auto* i : { &P::preA, &P::preB })
        fl (*i, steps (0.0f, 250.0f, 10, 0.5f), 18.0f, ms, kRoom);
    fl (P::link,       steps (0.0f, 100.0f, 10), 100.0f, pct, kRoom);
    fl (P::morph,      steps (-100.0f, 100.0f, 10), 0.0f, rooms, kRoom, fromRooms);
    fl (P::spacePan,   steps (-100.0f, 100.0f, 10), 0.0f, side, kRoom, fromSide);
    fl (P::spaceWidth, steps (0.0f, 200.0f, 10), 100.0f, pct, kRoom);
    fl (P::spaceMix,   steps (0.0f, 100.0f, 10), 100.0f, pct, kRoom);

    auto metres = [] (float v, int) { return String (roundToInt (v)) + " m"; };
    fl (P::horizon, range (px::Distance::kNear, px::Distance::kFar, px::Distance::kHorizon), px::Distance::kHorizon, metres, kHorizon);

    for (const auto* i : { &P::reverbL, &P::reverbC, &P::reverbR })
        fl (*i, steps (0.0f, 100.0f, 10), 100.0f, pct, kSides);
    for (const auto* i : { &P::echoL, &P::echoC, &P::echoR, &P::haloL, &P::haloC, &P::haloR })
        fl (*i, steps (0.0f, 100.0f, 10), 0.0f, pct, kSides);
    StringArray notes, semitones;
    for (const auto& n : kDelayNotes) notes.add (n.name);
    for (const int s : kIntervals) semitones.add ((s > 0 ? "+" : "") + String (s));
    choice (P::delayTime, notes, 5, kSides);
    fl (P::delayMs,       range (1.0f, 2000.0f, 250.0f), 250.0f, ms, kSides);
    choice (P::delaySync, { "Off", "On" }, 1, kSides);
    fl (P::delayFeedback, steps (0.0f, 95.0f, 10), 25.0f, pct, kSides);
    fl (P::delayPing,     steps (0.0f, 100.0f, 10), 100.0f, pct, kSides);
    fl (P::delayTone,     range (1000.0f, 20000.0f, 6000.0f), 8000.0f, hz, kSides);
    fl (P::delayWidth,    steps (0.0f, 200.0f, 10), 100.0f, pct, kSides);
    fl (P::delayPan,      steps (-100.0f, 100.0f, 10), 0.0f, side, kSides, fromSide);
    fl (P::shimAmount,    steps (0.0f, 100.0f, 10), 50.0f, pct, kSides);
    choice (P::shimInterval, semitones, 4, kSides);
    fl (P::shimFeedback,  steps (0.0f, 90.0f, 10), 40.0f, pct, kSides);
    fl (P::shimTone,      range (1000.0f, 16000.0f, 5000.0f), 6000.0f, hz, kSides);

    // Underground and Underwater: what is added to the place's own.
    auto sign = [] (float v) { return String (v > 0.0f ? "+" : ""); };
    auto more = [sign] (float v, int) { return v == 0.0f ? String ("0 %") : sign (v) + String (v, 1) + " %"; };
    auto moreDb = [sign] (float v, int) { return v == 0.0f ? String ("0 dB") : sign (v) + String (v, 1) + " dB"; };
    auto octaves = [sign] (float v, int) { return v == 0.0f ? String ("0 oct") : sign (v) + String (v, 2) + " oct"; };
    // With 0 in the middle of the knob, whichever way it reaches further.
    auto about = [] (float lo, float hi) { return steps (lo, hi, 100, lo == -hi ? 1.0f : std::log (0.5f) / std::log (-lo / (hi - lo))); };
    fl (P::belowAmount, steps (0.0f, 100.0f, 10), 0.0f, pct, kBelow);
    choice (P::belowMode, { "Underground", "Underwater" }, 0, kBelow);
    fl (P::belowCutoff, about (-1.0f, 6.0f), 0.0f, octaves, kBelow);
    choice (P::belowSlope, { "Place's own", "12 dB", "24 dB", "36 dB", "48 dB" }, 0, kBelow);
    fl (P::belowReso, steps (-100.0f, 100.0f, 10), 0.0f, more, kBelow);
    fl (P::belowWeight, steps (-12.0f, 12.0f, 10), 0.0f, moreDb, kBelow);
    fl (P::belowWeightAt, about (-0.4f, 2.0f), 0.0f, octaves, kBelow);
    fl (P::belowNarrow, steps (-100.0f, 100.0f, 10), 0.0f, more, kBelow);
    fl (P::belowRing, steps (-100.0f, 100.0f, 10), 0.0f, more, kBelow);
    fl (P::belowRingAt, about (-2.0f, 2.0f), 0.0f, octaves, kBelow);
    fl (P::belowWarble, steps (-100.0f, 100.0f, 10), 0.0f, more, kBelow);
    fl (P::belowWarbleRate, about (-3.0f, 4.0f), 0.0f, octaves, kBelow);
    for (const auto* i : { &P::belowSmear, &P::belowRoom, &P::belowDrive })
        fl (*i, steps (-100.0f, 100.0f, 10), 0.0f, more, kBelow);
    fl (P::belowEdge, steps (0.0f, 100.0f, 10), 100.0f, pct, kBelow);
    fl (P::belowTone, about (-1.5f, 3.0f), 0.0f, octaves, kBelow);
    fl (P::belowPress, steps (-100.0f, 100.0f, 10), 0.0f, more, kBelow);
    fl (P::belowWide, steps (-100.0f, 100.0f, 10), 0.0f, more, kBelow);
    fl (P::belowChorus, steps (-100.0f, 100.0f, 10), 0.0f, more, kBelow);
    fl (P::belowChorusRate, about (-4.0f, 1.4f), 0.0f, octaves, kBelow);
    fl (P::belowVast, steps (-100.0f, 100.0f, 10), 0.0f, more, kBelow);
    fl (P::belowVastTime, about (-2.0f, 1.2f), 0.0f, octaves, kBelow);
    fl (P::belowDrift, steps (-100.0f, 100.0f, 10), 0.0f, more, kBelow);
    fl (P::belowDriftRate, about (-2.0f, 2.0f), 0.0f, octaves, kBelow);
    fl (P::belowSoft, steps (-100.0f, 100.0f, 10), 0.0f, more, kBreath);
    fl (P::belowLeak, steps (-100.0f, 100.0f, 10), 0.0f, more, kBreath);
    fl (P::belowBreathe, steps (-100.0f, 100.0f, 10), 0.0f, more, kBreath);
    fl (P::belowBreatheRate, about (-2.8f, 2.7f), 0.0f, octaves, kBreath);

    // The duck and the shaper (D-81).
    auto signedText = [] (float v, int) { return v == 0.0f ? String ("0") : (v > 0.0f ? String ("+") : String()) + String (roundToInt (v)); };
    fl (P::duckAmount, steps (0.0f, 100.0f, 10), 0.0f, pct, kShaper);
    fl (P::duckRelease, steps (20.0f, 800.0f, 1, std::log (0.5f) / std::log ((180.0f - 20.0f) / (800.0f - 20.0f))), 180.0f, ms, kShaper);
    fl (P::transAttack, steps (-100.0f, 100.0f, 1), 0.0f, signedText, kShaper);
    fl (P::transSustain, steps (-100.0f, 100.0f, 1), 0.0f, signedText, kShaper);

    // The texture field (D-84). Off is the bottom of the level, under -60 dB.
    choice (P::texType, { "White", "Pink", "Air", "Tape" }, 1, kTexture);
    auto texDb = [] (float v, int) { return v <= -60.5f ? String ("Off") : String (v, 1) + " dB"; };
    auto fromTexDb = [] (const String& s) { return s.trim().equalsIgnoreCase ("off") ? -61.0f : s.getFloatValue(); };
    fl (P::texLevel, steps (-61.0f, 0.0f, 10), -61.0f, texDb, kTexture, fromTexDb);
    choice (P::texBand, { "Follow", "Low", "Mid", "High", "Full" }, 0, kTexture);
    fl (P::texWidth, steps (0.0f, 200.0f, 10), 160.0f, pct, kTexture);
    fl (P::texPan, steps (-100.0f, 100.0f, 10), 0.0f, side, kTexture, fromSide);
    fl (P::texDuck, steps (0.0f, 100.0f, 10), 0.0f, pct, kTexture);
    fl (P::texStop, steps (0.0f, 3000.0f, 1), 1500.0f, ms, kTexture);
    fl (P::texFade, steps (0.0f, 4000.0f, 1, std::log (0.5f) / std::log (300.0f / 4000.0f)), 300.0f, ms, kTexture);

    choice (P::keepLevel, { "Off", "On" }, 1, kKeep);

    // The granular cloud (D-90): the plan's ten and John's two (D-88).
    auto grainPct = [] (float v, int) { return v <= 0.0f ? String ("Off") : String (v, 1) + " %"; };
    auto semis = [] (float v, int) { const int k = roundToInt (v); return (k > 0 ? "+" : "") + String (k) + " st"; };
    auto grainsASecond = [] (float v, int) { return String (roundToInt (v)) + " a second"; };
    fl (P::grainMix, steps (0.0f, 100.0f, 10), 0.0f, grainPct, kGrain);
    fl (P::grainSize, steps (20.0f, 500.0f, 1, std::log (0.5f) / std::log (100.0f / 480.0f)), 120.0f, ms, kGrain);
    fl (P::grainDensity, steps (1.0f, 40.0f, 1), 8.0f, grainsASecond, kGrain);
    fl (P::grainPitch, steps (-24.0f, 24.0f, 1), 0.0f, semis, kGrain);
    fl (P::grainSpread, steps (0.0f, 100.0f, 10), 20.0f, pct, kGrain);
    // Saved by place in the list: new ones only ever go on the end (D-186).
    choice (P::grainScale, { "Off", "Octaves", "Fifths", "Major", "Minor", "Dom 7th", "Maj 7th", "Min 7th" }, 2, kGrain);
    fl (P::grainPosition, steps (0.0f, 100.0f, 10), 30.0f, pct, kGrain);
    fl (P::grainPan, steps (0.0f, 100.0f, 10), 60.0f, pct, kGrain);
    fl (P::grainReverse, steps (0.0f, 100.0f, 10), 0.0f, pct, kGrain);
    choice (P::grainFreeze, { "Off", "On" }, 0, kGrain);
    choice (P::grainShape, { "Smooth", "Clear" }, 0, kGrain);
    fl (P::grainTiming, steps (0.0f, 100.0f, 10), 50.0f, pct, kGrain);
    fl (P::grainRoom, steps (0.0f, 100.0f, 10), 0.0f, pct, kGrainRoom);

    // The field envelopes (D-95). Times read in ms, and in seconds from 1 s; typed either way.
    auto time = [] (float v, int) { return v < 1000.0f ? String (roundToInt (v)) + " ms" : String (v / 1000.0f, 3) + " s"; };
    std::function<float (const String&)> fromTime = [] (const String& s)
    {
        const auto t = s.trim().toLowerCase();
        return t.endsWith ("ms") || ! t.endsWith ("s") ? t.getFloatValue() : t.getFloatValue() * 1000.0f;
    };
    auto signedPct = [] (float v, int) { return (v > 0.0f ? "+" : "") + String (v, 1) + " %"; };
    choice (P::envTrigger, { "Off", "Transient", "MIDI" }, 1, kEnv);
    fl (P::envSens, steps (0.0f, 100.0f, 10), 50.0f, pct, kEnv);
    const P::Info* envs[4][5] { { &P::envWidthAmt, &P::envWidthA, &P::envWidthD, &P::envWidthS, &P::envWidthR },
                                { &P::envPanAmt,   &P::envPanA,   &P::envPanD,   &P::envPanS,   &P::envPanR },
                                { &P::envDistAmt,  &P::envDistA,  &P::envDistD,  &P::envDistS,  &P::envDistR },
                                { &P::envTexAmt,   &P::envTexA,   &P::envTexD,   &P::envTexS,   &P::envTexR } };
    for (const auto& e : envs)
    {
        fl (*e[0], steps (-100.0f, 100.0f, 10), 0.0f, signedPct, kEnv);
        fl (*e[1], range (1.0f, 2000.0f, 60.0f), 20.0f, time, kEnv, fromTime);
        fl (*e[2], range (1.0f, 4000.0f, 250.0f), 200.0f, time, kEnv, fromTime);
        fl (*e[3], steps (0.0f, 100.0f, 10), 100.0f, pct, kEnv);
        fl (*e[4], range (1.0f, 8000.0f, 500.0f), 400.0f, time, kEnv, fromTime);
    }

    // Output routing (D-97): the plan's fallback, Field Select, in place of its off/on.
    choice (P::parallel, { "Both", "Left only", "Right only" }, 0, kRouting);

    // The front panel's macros (Stage F-1). Neutral at their defaults, so the plugin nulls.
    fl (P::macroWidth, steps (0.0f, 200.0f, 10), 100.0f, pct, kMacros);
    fl (P::macroDepth, steps (0.0f, 100.0f, 10), 0.0f, pct, kMacros);
    fl (P::macroShimTex, steps (0.0f, 100.0f, 10), 100.0f, pct, kMacros);
    fl (P::shine, steps (0.0f, 100.0f, 10), 0.0f, pct, kShine);
    fl (P::bright, steps (-100.0f, 100.0f, 10), 0.0f, pct, kBright);

    // On from the start, where John set them by ear on the test page (D-184).
    auto orOff = [] (float v, int) { return v <= 0.0f ? String ("Off") : String (v, 1) + " %"; };
    fl (P::belowScoop, steps (0.0f, 100.0f, 10), 97.0f, orOff, kSoften);
    fl (P::grainSoften, steps (0.0f, 100.0f, 10), 40.0f, orOff, kSoften);
    choice (P::grainOctave, { "Off", "Up", "Down", "Both" }, 0, kOctave);

    // The grains' own sends (D-190); to the reverb it is Grain Room.
    fl (P::grainDelay, steps (0.0f, 100.0f, 10), 0.0f, pct, kGrainSends);
    fl (P::grainShimmer, steps (0.0f, 100.0f, 10), 0.0f, pct, kGrainSends);

    // The four envelopes for any knob (D-193).
    for (const auto* i : { &P::env1Amt, &P::env2Amt, &P::env3Amt, &P::env4Amt })
        fl (*i, steps (-100.0f, 100.0f, 10), 0.0f, signedPct, kAnyKnob);

    // The output EQ (D-197): frequencies by octaves, as they are heard. Its bands' own ranges are the page's.
    auto byOctave = [] (float lo, float hi, int perUnit)
    {
        auto snap = [perUnit] (float a, float b, float v) { return juce::jlimit (a, b, float (std::round (double (v) * perUnit) / perUnit)); };
        NormalisableRange<float> r { lo, hi,
            [snap] (float a, float b, float p) { return snap (a, b, float (double (a) * std::pow (double (b) / double (a), double (p)))); },
            [] (float a, float b, float v) { return float (std::log (double (v) / double (a)) / std::log (double (b) / double (a))); }, snap };
        r.interval = 1.0f / float (perUnit);
        return r;
    };
    auto gain = [] (float v, int) { return (v > 0.0f ? "+" : "") + String (v, 1) + " dB"; };
    auto wide = [] (float v, int) { return String (v, 2) + " oct"; };
    std::function<float (const String&)> fromHz = [] (const String& s) { return s.getFloatValue() * (s.containsIgnoreCase ("k") ? 1000.0f : 1.0f); };
    choice (P::eqOn, { "Off", "On" }, 1, kEq);
    choice (P::eqLowCutOn, { "Off", "On" }, 0, kEq);
    fl (P::eqLowCutHz, byOctave (20.0f, 2000.0f, 1), 30.0f, hz, kEq, fromHz);
    choice (P::eqLowCutSlope, { "12 dB", "24 dB", "48 dB" }, 1, kEq);
    choice (P::eqLowShelfOn, { "Off", "On" }, 1, kEq);
    fl (P::eqLowShelfHz, byOctave (20.0f, 2000.0f, 1), 100.0f, hz, kEq, fromHz);
    fl (P::eqLowShelfDb, steps (-px::Eq::kMostDb, px::Eq::kMostDb, 10), 0.0f, gain, kEq);
    choice (P::eqBell1On, { "Off", "On" }, 1, kEq);
    fl (P::eqBell1Hz, byOctave (20.0f, 20000.0f, 1), 400.0f, hz, kEq, fromHz);
    fl (P::eqBell1Db, steps (-px::Eq::kMostDb, px::Eq::kMostDb, 10), 0.0f, gain, kEq);
    fl (P::eqBell1Oct, byOctave (px::Eq::kNarrowest, px::Eq::kWidest, 100), 1.0f, wide, kEq);
    choice (P::eqBell2On, { "Off", "On" }, 1, kEq);
    fl (P::eqBell2Hz, byOctave (20.0f, 20000.0f, 1), 2500.0f, hz, kEq, fromHz);
    fl (P::eqBell2Db, steps (-px::Eq::kMostDb, px::Eq::kMostDb, 10), 0.0f, gain, kEq);
    fl (P::eqBell2Oct, byOctave (px::Eq::kNarrowest, px::Eq::kWidest, 100), 1.0f, wide, kEq);
    choice (P::eqHighShelfOn, { "Off", "On" }, 1, kEq);
    fl (P::eqHighShelfHz, byOctave (500.0f, 20000.0f, 1), 8000.0f, hz, kEq, fromHz);
    fl (P::eqHighShelfDb, steps (-px::Eq::kMostDb, px::Eq::kMostDb, 10), 0.0f, gain, kEq);
    choice (P::eqHighCutOn, { "Off", "On" }, 0, kEq);
    fl (P::eqHighCutHz, byOctave (500.0f, 20000.0f, 1), 18000.0f, hz, kEq, fromHz);
    choice (P::eqHighCutSlope, { "12 dB", "24 dB", "48 dB" }, 1, kEq);
    return l;
}

ParalluxProcessor::ParalluxProcessor()
    : AudioProcessor (BusesProperties()
                          .withInput  ("Input",  juce::AudioChannelSet::stereo(), true)
                          .withOutput ("Output", juce::AudioChannelSet::stereo(), true)
                          // OUT 2 and OUT 3 (D-97): the left and the right of the field, each a
                          // bus of its own, off until the host turns them on.
                          .withOutput ("Left Field", juce::AudioChannelSet::stereo(), false)
                          .withOutput ("Right Field", juce::AudioChannelSet::stereo(), false)),
      params (*this, nullptr, "PARALLUX", layout())
{
    px::crashlog::attach();
    // Looked up once here, so processBlock never builds a String or searches.
    namespace P = px::param;
    auto raw = [this] (const P::Info& i) { return params.getRawParameterValue (i.id); };
    pAxis = raw (P::axis);   pMix = raw (P::mix);
    pInTrim = raw (P::inTrim); pOutTrim = raw (P::outTrim);
    pWidthMode = raw (P::widthMode); pWidth = raw (P::width);
    pDecorr = raw (P::decorr); pHaas = raw (P::haas);
    pBassMono = raw (P::bassMono); pCorrGuard = raw (P::corrGuard);
    pCeiling = raw (P::ceiling);
    pParallel = raw (P::parallel);
    pWidthLow = raw (P::widthLow);   pWidthHigh = raw (P::widthHigh);
    pDecorrLow = raw (P::decorrLow); pDecorrHigh = raw (P::decorrHigh);
    pLowMid = raw (P::lowMid);       pMidHigh = raw (P::midHigh);
    pPanLow = raw (P::panLow);       pPan = raw (P::pan);     pPanHigh = raw (P::panHigh);
    pDepthLow = raw (P::depthLow);   pDepth = raw (P::depth); pDepthHigh = raw (P::depthHigh);
    pLfoRate = raw (P::lfoRate);     pLfoHz = raw (P::lfoHz);
    pLfoShape = raw (P::lfoShape);   pLfoSync = raw (P::lfoSync);
    pSolo = raw (P::solo);
    pDistLow = raw (P::distLow); pDist = raw (P::dist); pDistHigh = raw (P::distHigh);
    pAir = raw (P::air);
    pSendLow = raw (P::sendLow); pSend = raw (P::send); pSendHigh = raw (P::sendHigh);
    pSizeA = raw (P::sizeA);     pSizeB = raw (P::sizeB);
    pDecayA = raw (P::decayA);   pDecayB = raw (P::decayB);
    pDampA = raw (P::dampA);     pDampB = raw (P::dampB);
    pPreA = raw (P::preA);       pPreB = raw (P::preB);
    pLink = raw (P::link);       pMorph = raw (P::morph);
    pSpacePan = raw (P::spacePan); pSpaceWidth = raw (P::spaceWidth); pSpaceMix = raw (P::spaceMix);
    pHorizon = raw (P::horizon);
    const P::Info* sends[3][3] { { &P::reverbL, &P::reverbC, &P::reverbR }, { &P::echoL, &P::echoC, &P::echoR }, { &P::haloL, &P::haloC, &P::haloR } };
    for (std::size_t k = 0; k < 3; ++k) for (std::size_t s = 0; s < 3; ++s) pSends[k][s] = raw (*sends[k][s]);
    pDelayTime = raw (P::delayTime);         pDelayMs = raw (P::delayMs);       pDelaySync = raw (P::delaySync);
    pDelayFeedback = raw (P::delayFeedback); pDelayPing = raw (P::delayPing);   pDelayTone = raw (P::delayTone);
    pDelayWidth = raw (P::delayWidth);       pDelayPan = raw (P::delayPan);
    pShimAmount = raw (P::shimAmount);       pShimInterval = raw (P::shimInterval);
    pShimFeedback = raw (P::shimFeedback);   pShimTone = raw (P::shimTone);
    pDuck = raw (P::duckAmount); pDuckRelease = raw (P::duckRelease); pAttack = raw (P::transAttack); pSustain = raw (P::transSustain);
    pTexType = raw (P::texType); pTexLevel = raw (P::texLevel); pTexBand = raw (P::texBand); pTexWidth = raw (P::texWidth);
    pTexPan = raw (P::texPan); pTexDuck = raw (P::texDuck); pTexStop = raw (P::texStop); pTexFade = raw (P::texFade);
    pKeep = raw (P::keepLevel);
    pMacroWidth = raw (P::macroWidth); pMacroDepth = raw (P::macroDepth); pMacroShimTex = raw (P::macroShimTex); pShine = raw (P::shine); pBright = raw (P::bright);
    const P::Info* env[kEnvs] { &P::envTrigger, &P::envSens,
                                &P::envWidthAmt, &P::envWidthA, &P::envWidthD, &P::envWidthS, &P::envWidthR,
                                &P::envPanAmt,   &P::envPanA,   &P::envPanD,   &P::envPanS,   &P::envPanR,
                                &P::envDistAmt,  &P::envDistA,  &P::envDistD,  &P::envDistS,  &P::envDistR,
                                &P::envTexAmt,   &P::envTexA,   &P::envTexD,   &P::envTexS,   &P::envTexR };
    for (std::size_t k = 0; k < kEnvs; ++k) pEnv[k] = raw (*env[k]);
    const P::Info* grain[kGrains] { &P::grainMix, &P::grainSize, &P::grainDensity, &P::grainPitch, &P::grainSpread, &P::grainScale,
                                    &P::grainPosition, &P::grainPan, &P::grainReverse, &P::grainFreeze, &P::grainShape, &P::grainTiming,
                                    &P::grainRoom, &P::grainSoften, &P::grainOctave, &P::grainDelay, &P::grainShimmer };
    for (std::size_t k = 0; k < kGrains; ++k) pGrain[k] = raw (*grain[k]);
    const P::Info* below[kBelows] { &P::belowAmount, &P::belowMode, &P::belowCutoff, &P::belowSlope, &P::belowReso, &P::belowWeight, &P::belowWeightAt, &P::belowNarrow, &P::belowRing, &P::belowRingAt, &P::belowWarble, &P::belowWarbleRate, &P::belowSmear, &P::belowRoom, &P::belowDrive, &P::belowEdge, &P::belowTone,
                                      &P::belowPress, &P::belowWide, &P::belowChorus, &P::belowChorusRate, &P::belowVast, &P::belowVastTime, &P::belowDrift, &P::belowDriftRate,
                                      &P::belowSoft, &P::belowLeak, &P::belowBreathe, &P::belowBreatheRate, &P::belowScoop };
    for (std::size_t k = 0; k < kBelows; ++k) pBelow[k] = raw (*below[k]);
    const P::Info* assigned[kEnvelopes] { &P::env1Amt, &P::env2Amt, &P::env3Amt, &P::env4Amt };
    for (int n = 0; n < kEnvelopes; ++n) { pAssigned[std::size_t (n)] = raw (*assigned[n]); draw (n, {}); }
    pEqOn = raw (P::eqOn);
    const P::Info* eq[px::Eq::kBands][5] { { &P::eqLowCutOn, &P::eqLowCutHz, nullptr, nullptr, &P::eqLowCutSlope }, { &P::eqLowShelfOn, &P::eqLowShelfHz, &P::eqLowShelfDb, nullptr, nullptr },
                                           { &P::eqBell1On, &P::eqBell1Hz, &P::eqBell1Db, &P::eqBell1Oct, nullptr }, { &P::eqBell2On, &P::eqBell2Hz, &P::eqBell2Db, &P::eqBell2Oct, nullptr },
                                           { &P::eqHighShelfOn, &P::eqHighShelfHz, &P::eqHighShelfDb, nullptr, nullptr }, { &P::eqHighCutOn, &P::eqHighCutHz, nullptr, nullptr, &P::eqHighCutSlope } };
    for (std::size_t b = 0; b < pEq.size(); ++b) for (std::size_t k = 0; k < 5; ++k) pEq[b][k] = eq[b][k] != nullptr ? raw (*eq[b][k]) : nullptr;
    chain.setEqTap (tap.get());
}

ParalluxProcessor::~ParalluxProcessor() { px::crashlog::detach(); }

void ParalluxProcessor::prepareToPlay (double sampleRate, int maxBlockSize)
{
    px::crashlog::note ("playing at " + juce::String (sampleRate, 0) + " Hz, blocks up to " + juce::String (maxBlockSize));
    chain.prepare (sampleRate, maxBlockSize);

    // Start on the settings. Left to processBlock they would be ramped to from
    // whatever was last there, so no two exports would begin alike.
    chain.setTransport (0.0, 120.0, false);
    quartersPerBar = 4.0;
    tempo = 120.0;
    const auto start = readParams();
    chain.setParams (start);
    chain.snapSmoothers();
    meter.setFrequencies (start.lowMidHz, start.midHighHz);
    meter.prepare (sampleRate);
    inThere.prepare (sampleRate);
    outThere.prepare (sampleRate);
    metering = false;
    publish ({});
    publishSignal();
    shownSweep.store (chain.sweep(), std::memory_order_relaxed); showScoop(); showRuns(); shownEqHeld.store (chain.eqHeld(), std::memory_order_relaxed);

    monoRight.assign (std::size_t (juce::jmax (1, maxBlockSize)), 0.0f);
    setLatencySamples (px::Chain::latencySamples());
}

bool ParalluxProcessor::isBusesLayoutSupported (const BusesLayout& l) const
{
    const auto in  = l.getMainInputChannelSet();
    const auto out = l.getMainOutputChannelSet();

    if (in.isDisabled() || out.isDisabled())
        return false;

    // Mono in / stereo out matters more here than in most plugins: making a mono
    // source wide is the main thing Parallux is for.
    const bool monoIn   = in  == juce::AudioChannelSet::mono();
    const bool stereoIn = in  == juce::AudioChannelSet::stereo();
    const bool monoOut   = out == juce::AudioChannelSet::mono();
    const bool stereoOut = out == juce::AudioChannelSet::stereo();

    if (! (monoIn || stereoIn) || ! (monoOut || stereoOut))
        return false;

    if (stereoIn && monoOut)
        return false;   // never fold the host's stereo down for it

    // OUT 2 and OUT 3: stereo or off, and only beside a stereo main output.
    for (int b = 1; b < l.outputBuses.size(); ++b)
    {
        const auto set = l.getChannelSet (false, b);
        if (! set.isDisabled() && (set != juce::AudioChannelSet::stereo() || ! stereoOut))
            return false;
    }
    return l.inputBuses.size() == 1;
}

px::EqSettings ParalluxProcessor::eqSettings() const noexcept
{
    px::EqSettings s;
    s.on = pEqOn->load() > 0.5f;
    for (std::size_t b = 0; b < pEq.size(); ++b)
    {
        const auto& from = pEq[b];
        auto& to = s.band[b];
        to.on = from[0]->load() > 0.5f;
        to.hz = from[1]->load();
        if (from[2] != nullptr) to.db = from[2]->load();
        if (from[3] != nullptr) to.octaves = from[3]->load();
        if (from[4] != nullptr) to.slope = juce::roundToInt (from[4]->load());
    }
    return s;
}

px::Params ParalluxProcessor::readParams (bool macros) const noexcept
{
    px::Params p;
    p.eq = eqSettings();
    p.own[0] = ownBits[0].load (std::memory_order_relaxed);
    p.own[1] = ownBits[1].load (std::memory_order_relaxed);
    p.axis    = pAxis->load() / 100.0f;
    p.mix     = pMix->load() / 100.0f;
    p.trimIn  = juce::Decibels::decibelsToGain (pInTrim->load());
    p.trimOut = juce::Decibels::decibelsToGain (pOutTrim->load());

    p.widthMode = px::WidthMode (juce::roundToInt (pWidthMode->load()));
    p.width     = pWidth->load() / 100.0f;
    p.decorr    = pDecorr->load() / 100.0f;
    p.haasMs    = pHaas->load();
    const float bass = pBassMono->load();
    p.bassMonoHz = bass < 20.0f ? 0.0f : bass;
    p.guard     = px::GuardMode (juce::roundToInt (pCorrGuard->load()));
    p.ceiling   = juce::Decibels::decibelsToGain (pCeiling->load());

    p.perBand    = true;
    p.widthLow   = pWidthLow->load() / 100.0f;
    p.widthHigh  = pWidthHigh->load() / 100.0f;
    p.decorrLow  = pDecorrLow->load() / 100.0f;
    p.decorrHigh = pDecorrHigh->load() / 100.0f;
    p.lowMidHz   = pLowMid->load();
    p.midHighHz  = pMidHigh->load();

    p.solo      = px::Solo (juce::jlimit (0, 3, juce::roundToInt (pSolo->load())));

    p.panLow    = pPanLow->load() / 100.0f;
    p.pan       = pPan->load() / 100.0f;
    p.panHigh   = pPanHigh->load() / 100.0f;
    p.depthLow  = pDepthLow->load() / 100.0f;
    p.depth     = pDepth->load() / 100.0f;
    p.depthHigh = pDepthHigh->load() / 100.0f;
    const int rate = juce::jlimit (0, int (std::size (kRateBars)) - 1, juce::roundToInt (pLfoRate->load()));
    p.lfoQuarters = kRateBars[rate] * quartersPerBar;
    p.lfoHz     = double (pLfoHz->load());
    p.lfoShape  = px::LfoShape (juce::roundToInt (pLfoShape->load()));
    p.lfoSync   = pLfoSync->load() > 0.5f;

    p.distLow   = pDistLow->load() / 100.0f;
    p.dist      = pDist->load() / 100.0f;
    p.distHigh  = pDistHigh->load() / 100.0f;
    p.air       = pAir->load() / 100.0f;
    p.horizon   = pHorizon->load();
    p.sendLow   = pSendLow->load() / 100.0f;
    p.send      = pSend->load() / 100.0f;
    p.sendHigh  = pSendHigh->load() / 100.0f;
    p.space.a   = { pSizeA->load() / 100.0f, pDecayA->load(), pDampA->load(), pPreA->load() };
    p.space.b   = { pSizeB->load() / 100.0f, pDecayB->load(), pDampB->load(), pPreB->load() };
    p.space.link  = pLink->load() / 100.0f;
    p.space.morph = pMorph->load() / 100.0f;
    p.space.pan   = pSpacePan->load() / 100.0f;
    p.space.width = pSpaceWidth->load() / 100.0f;
    p.space.level = pSpaceMix->load() / 100.0f;

    auto three = [this] (std::size_t k) { return px::Amounts { pSends[k][0]->load() / 100.0f, pSends[k][1]->load() / 100.0f, pSends[k][2]->load() / 100.0f }; };
    p.reverb = three (0);
    p.echo   = three (1);
    p.halo   = three (2);
    p.effectsFree = effectsFree();
    const auto& note = kDelayNotes[juce::jlimit (0, int (std::size (kDelayNotes)) - 1, juce::roundToInt (pDelayTime->load()))];
    const double quarters = note.bars > 0.0 ? note.bars * quartersPerBar : note.quarters;
    p.delay.seconds  = pDelaySync->load() > 0.5f ? float (quarters * 60.0 / tempo) : pDelayMs->load() / 1000.0f;
    p.delay.feedback = pDelayFeedback->load() / 100.0f;
    p.delay.pingpong = pDelayPing->load() / 100.0f;
    p.delay.tone     = pDelayTone->load();
    p.delay.width    = pDelayWidth->load() / 100.0f;
    p.delay.pan      = pDelayPan->load() / 100.0f;
    p.shimmer.amount   = pShimAmount->load() / 100.0f;
    p.shimmer.interval = kIntervals[juce::jlimit (0, int (std::size (kIntervals)) - 1, juce::roundToInt (pShimInterval->load()))];
    p.shimmer.feedback = pShimFeedback->load() / 100.0f;
    p.shimmer.tone     = pShimTone->load();

    p.shaper = { pAttack->load() / 100.0f, pSustain->load() / 100.0f, pDuck->load() / 100.0f, pDuckRelease->load() };

    p.texture.type    = px::TextureType (juce::jlimit (0, 3, juce::roundToInt (pTexType->load())));
    p.texture.band    = px::TextureBand (juce::jlimit (0, 4, juce::roundToInt (pTexBand->load())));
    p.texture.levelDb = pTexLevel->load();
    p.texture.width   = pTexWidth->load() / 100.0f;
    p.texture.pan     = pTexPan->load() / 100.0f;
    p.texture.duck    = pTexDuck->load() / 100.0f;
    p.texture.stopMs  = pTexStop->load();
    p.texture.fadeMs  = pTexFade->load();
    p.keepLevel       = pKeep->load() > 0.5f;

    auto grain = [this] (std::size_t k) { return pGrain[k]->load(); };
    p.grain.mix       = grain (0) / 100.0f;
    p.grain.sizeMs    = grain (1);
    p.grain.density   = grain (2);
    p.grain.pitch     = grain (3);
    p.grain.spread    = grain (4) / 100.0f;
    p.grain.scale     = px::GrainScale (juce::jlimit (0, 7, juce::roundToInt (grain (5))));
    p.grain.position  = grain (6) / 100.0f;
    p.grain.panSpread = grain (7) / 100.0f;
    p.grain.reverse   = grain (8) / 100.0f;
    p.grain.freeze    = grain (9) > 0.5f;
    p.grain.shape     = px::GrainShape (juce::jlimit (0, 1, juce::roundToInt (grain (10))));
    p.grain.timing    = grain (11) / 100.0f;
    p.grain.room      = grain (12) / 100.0f;
    p.grain.soften    = grain (13) / 100.0f;
    p.grain.octave    = px::GrainOctave (juce::jlimit (0, 3, juce::roundToInt (grain (14))));
    p.grain.echo      = grain (15) / 100.0f;
    p.grain.halo      = grain (16) / 100.0f;

    auto env = [this] (std::size_t k) { return pEnv[k]->load(); };
    p.env.trigger = px::EnvTrigger (juce::jlimit (0, 2, juce::roundToInt (env (0))));
    p.env.sens    = env (1) / 100.0f;
    px::EnvShape* shapes[4] { &p.env.width, &p.env.position, &p.env.distance, &p.env.texture };
    for (std::size_t f = 0; f < 4; ++f)
    {
        const std::size_t k = 2 + 5 * f;
        shapes[f]->amount    = env (k) / 100.0f;
        shapes[f]->attackMs  = env (k + 1);
        shapes[f]->decayMs   = env (k + 2);
        shapes[f]->sustain   = env (k + 3) / 100.0f;
        shapes[f]->releaseMs = env (k + 4);
    }

    for (int n = 0; n < kEnvelopes; ++n)
    {
        const auto e = envelope (n);
        p.assigned[n] = { e.knob, pAssigned[std::size_t (n)]->load() / 100.0f, e.shape };
    }

    auto below = [this] (std::size_t k) { return pBelow[k]->load(); };
    p.below.amount     = below (0) / 100.0f;
    p.below.place      = px::Place (juce::jlimit (0, 1, juce::roundToInt (below (1))));
    p.below.cutoff     = below (2);
    p.below.slope      = juce::jlimit (0, 4, juce::roundToInt (below (3)));
    p.below.reso       = below (4) / 100.0f;
    p.below.weight     = below (5);
    p.below.weightAt   = below (6);
    p.below.narrow     = below (7) / 100.0f;
    p.below.ring       = below (8) / 100.0f;
    p.below.ringAt     = below (9);
    p.below.warble     = below (10) / 100.0f;
    p.below.warbleRate = below (11);
    p.below.smear      = below (12) / 100.0f;
    p.below.room       = below (13) / 100.0f;
    p.below.drive      = below (14) / 100.0f;
    p.below.edge       = below (15) / 100.0f;
    p.below.tone       = below (16);
    p.below.press      = below (17) / 100.0f;
    p.below.wide       = below (18) / 100.0f;
    p.below.chorus     = below (19) / 100.0f;
    p.below.chorusRate = below (20);
    p.below.vast       = below (21) / 100.0f;
    p.below.vastTime   = below (22);
    p.below.drift      = below (23) / 100.0f;
    p.below.driftRate  = below (24);
    p.below.soft       = below (25) / 100.0f;
    p.below.leak       = below (26) / 100.0f;
    p.below.breathe    = below (27) / 100.0f;
    p.below.breatheRate = below (28);
    p.below.scoop      = below (29) / 100.0f;

    // The front panel's macros (Stage F-1), on top of what the Advanced pages set. Each is left
    // alone at its default, so the values above pass through bit for bit and the plugin nulls.
    // Without the macros, for the drawer's dials, Shimmer/Texture alone is put in (D-174).
    if (macros)
    {
        const float w = pMacroWidth->load() / 100.0f, d = pMacroDepth->load() / 100.0f, st = pMacroShimTex->load() / 100.0f;
        // What the bands are made from, for an envelope on one of these or on a band (D-192).
        p.front = { true, w, d, { p.widthLow, p.width, p.widthHigh }, { p.distLow, p.dist, p.distHigh } };
        if (w != 1.0f)
            for (float* b : { &p.widthLow, &p.width, &p.widthHigh })
                *b = juce::jlimit (0.0f, 2.0f, *b * w);
        if (d != 0.0f)
            for (float* b : { &p.distLow, &p.dist, &p.distHigh })
                *b += d * (1.0f - *b);
        if (st != 1.0f)
        {
            p.halo = { p.halo.left * st, p.halo.centre * st, p.halo.right * st };
            p.texture.levelDb = st <= 0.0f ? -61.0f : std::max (-61.0f, p.texture.levelDb + 20.0f * std::log10 (st));
        }
        p.brightness = juce::jlimit (-1.0f, 1.0f, pBright->load() / 100.0f);
    }
    // The front panel's Shimmer/Texture (D-107), on top of all that: John's pick E, 2026-12-06, of six
    // renders on his piano ("less texture but more shimmer, and the shimmer needs to be wider"). At
    // full: 45% more sent to the room in every band, everything sent to the shimmer, which climbs to
    // Amount 80% and Feedback 60% and comes back twice the room's width, and a bed at -48 dB.
    // One that is taken over is left as set, at any amount of this (D-174, John: "independent once
    // they are manually turned").
    using Own = px::Params::Own;
    auto moves = [&] (Own c) { return ! macros || ! p.owns (c); };
    if (const float x = juce::jlimit (0.0f, 1.0f, pShine->load() / 100.0f); x > 0.0f)
    {
        for (const Own c : { Own::sendLow, Own::send, Own::sendHigh })
            if (moves (c)) { float& s = px::Params::field (p, c); s = juce::jmin (1.0f, s + 0.45f * x); }
        for (const Own c : { Own::haloL, Own::haloC, Own::haloR })
            if (moves (c)) { float& h = px::Params::field (p, c); h = juce::jmin (1.0f, h + x); }
        p.haloSent = { x, x, x };       // what this adds is of what is sent, as it was tuned (D-182)
        if (moves (Own::shimmerAmount))   p.shimmer.amount   += x * juce::jmax (0.0f, 0.8f - p.shimmer.amount);
        if (moves (Own::shimmerFeedback)) p.shimmer.feedback += x * juce::jmax (0.0f, 0.6f - p.shimmer.feedback);
        p.shimmerWidth = 1.0f + x;
        // Hell's darker version (D-108), John: "the texture should go up more to give it sort of a creepy
        // tape vibe subtly and ... the shimmer should shift to a minor chord tone". From -70 down in
        // Underground the bed rises, to 10 dB louder at the bottom; from halfway in (-85) it is tape and
        // the shimmer climbs by minor thirds (John's pick of three), stacking into a diminished chord.
        // An interval cannot glide, so it changes at one point. An interval or a bed type set on the
        // Advanced pages is kept. Heaven and Deep Sea are as they were.
        const float hell = p.below.place == px::Place::Underground && p.axis < 0.0f ? px::Depths::weight (-p.axis) : 0.0f;
        const bool dark = hell >= 0.5f;
        if (dark && p.shimmer.interval == 12) p.shimmer.interval = 3;
        const float bed = -48.0f + 10.0f * hell + 20.0f * std::log10 (x);
        if (! moves (Own::textureLevel))
        {
            // Its level is the user's; in Hell it stays the tape it was taken over as.
            if (dark && p.texture.type == px::TextureType (0)) p.texture.type = px::TextureType::tape;
        }
        else if (p.texture.levelDb <= -60.5f)
        {
            p.texture.levelDb = bed;
            if (dark) p.texture.type = px::TextureType::tape;
        }
        else
            p.texture.levelDb = 10.0f * std::log10 (std::pow (10.0f, 0.1f * p.texture.levelDb) + std::pow (10.0f, 0.1f * bed));
    }
    return p;
}

// How long the sound goes on after the input stops, so that a host does not cut
// it off: the room down to -120 dB. Whichever room is longer, since a link in
// between lies between them.
double ParalluxProcessor::getTailLengthSeconds() const
{
    const auto p = readParams();
    double tail = tailOf (p.onAxis());
    // And with each envelope at its top or not at all, whichever lasts longest: one can open the room, or take
    // the Axis under (D-193).
    if (p.assigns())
        for (int which = 1; which < (1 << kEnvelopes); ++which)
        {
            float at[kEnvelopes];
            for (int n = 0; n < kEnvelopes; ++n) at[n] = (which >> n) & 1 ? 1.0f : 0.0f;
            tail = juce::jmax (tail, tailOf (p.withEnvelopes (at).onAxis()));
        }
    return tail + px::Eq::ringSeconds (p.eq);
}

double ParalluxProcessor::tailOf (const px::Params& p) noexcept
{
    // The ring, on its lowest pitch, takes 3 s; the large reverb, two of its lengths down to -120 dB.
    const auto place = p.below.settings();
    const double under = p.below.amount > 0.0f ? 3.0 + (place.water.vast > 0.0f ? 2.0 * double (juce::jlimit (0.5f, 8.0f, place.water.vastSeconds)) : 0.0) : 0.0;
    if (! p.sends() && ! p.echoHeard() && ! p.haloHeard()) return under;
    const auto rooms = p.placed();
    const auto& a = rooms.a;
    const auto& b = rooms.link >= 1.0f ? a : rooms.b;
    const double longer = double (juce::jmax (a.decay, b.decay)), first = 0.001 * double (juce::jmax (a.preMs, b.preMs)) + 0.2;
    double tail = 0.0;
    if (p.sends() && px::Params::any (p.reverb)) tail = 2.0 * longer + first;
    // What climbs goes round again and lasts longer.
    if (p.haloHeard()) tail = juce::jmax (tail, 4.0 * longer + first + 1.0);
    if (p.echoHeard())
    {
        double gap = double (p.delay.seconds);
        while (gap > double (px::PingPong::kLongest)) gap *= 0.5;
        const double again = p.delay.feedback > 0.001f ? 6.0 / -std::log10 (double (p.delay.feedback)) : 0.0;
        tail = juce::jmax (tail, gap * (1.0 + std::ceil (again)) + 0.1);
    }
    return tail + under;
}

// Whatever the host does not say keeps its usual value: 4/4, 120 bpm, stopped.
// A host that plays without saying where counts as stopped, so the auto-pan runs
// on at its tempo instead of being held at one place.
void ParalluxProcessor::readTransport() noexcept
{
    double song = 0.0, bpm = 120.0;
    bool playing = false;
    quartersPerBar = 4.0;

    if (auto* head = getPlayHead())
        if (const auto at = head->getPosition())
        {
            if (const auto v = at->getBpm(); v && *v > 0.0)
                bpm = *v;
            if (const auto v = at->getTimeSignature(); v && v->numerator > 0 && v->denominator > 0)
                quartersPerBar = 4.0 * v->numerator / v->denominator;
            if (const auto v = at->getPpqPosition())
            {
                song = *v;
                playing = at->getIsPlaying();
            }
        }

    tempo = bpm;
    chain.setTransport (song, bpm, playing);
}

void ParalluxProcessor::startMetering() noexcept
{
    // Nothing from the last time a window was open.
    if (watchers.load (std::memory_order_relaxed) == 0)
    {
        publish ({});
        scopeFilled.store (0, std::memory_order_relaxed);
        sLevel.store (0.0f, std::memory_order_relaxed);
        sMono.store (false, std::memory_order_relaxed);
        sGuard.store (1.0f, std::memory_order_relaxed);
    }
    watchers.fetch_add (1, std::memory_order_relaxed);
}

void ParalluxProcessor::publish (const px::Meter::Reading& r) noexcept
{
    const auto relaxed = std::memory_order_relaxed;
    mCorr.store (r.correlation, relaxed);
    mMono.store (r.monoDb, relaxed);
    for (std::size_t b = 0; b < 3; ++b) { mWidth[b].store (r.width[b], relaxed); mBandDb[b].store (r.bandDb[b], relaxed); }
    mPeak.store (r.peak, relaxed);
    mTrue.store (r.truePeak, relaxed);
}

void ParalluxProcessor::feedScope (const float* l, const float* r, int n) noexcept
{
    // The audio thread's: a fixed ring, relaxed stores, nothing else (session rule 3).
    const auto relaxed = std::memory_order_relaxed;
    int at = scopeAt.load (relaxed), filled = scopeFilled.load (relaxed);
    for (int i = 0; i < n; ++i)
    {
        // One in every kScopeStep, counted across blocks.
        if (scopeSkip == 0)
        {
            const float a = l[i], b = r[i];
            scopeL[size_t (at)].store (px::isFinite (a) ? a : 0.0f, relaxed);
            scopeR[size_t (at)].store (px::isFinite (b) ? b : 0.0f, relaxed);
            at = (at + 1) % kScope;
            if (filled < kScope) ++filled;
        }
        scopeSkip = (scopeSkip + 1) % kScopeStep;
    }
    scopeAt.store (at, std::memory_order_release);
    scopeFilled.store (filled, relaxed);
}

int ParalluxProcessor::scope (std::array<float, kScope>& left, std::array<float, kScope>& right) const noexcept
{
    const int at = scopeAt.load (std::memory_order_acquire), filled = scopeFilled.load (std::memory_order_relaxed);
    for (int i = 0; i < filled; ++i)
    {
        const size_t k = size_t ((at - filled + i + kScope) % kScope);
        left[size_t (i)] = scopeL[k].load (std::memory_order_relaxed);
        right[size_t (i)] = scopeR[k].load (std::memory_order_relaxed);
    }
    return filled;
}

px::Meter::Reading ParalluxProcessor::metered() const noexcept
{
    const auto relaxed = std::memory_order_relaxed;
    px::Meter::Reading r;
    r.correlation = mCorr.load (relaxed);
    r.monoDb = mMono.load (relaxed);
    for (std::size_t b = 0; b < 3; ++b) { r.width[b] = mWidth[b].load (relaxed); r.bandDb[b] = mBandDb[b].load (relaxed); }
    r.peak = mPeak.load (relaxed);
    r.truePeak = mTrue.load (relaxed);
    return r;
}

void ParalluxProcessor::publishSignal() noexcept
{
    sLevel.store (outThere.level(), std::memory_order_relaxed);
    sMono.store (inThere.mono(), std::memory_order_relaxed);
    sGuard.store (chain.guard().sideGain(), std::memory_order_relaxed);
    sBlocks.fetch_add (1, std::memory_order_relaxed);
}

ParalluxProcessor::Signal ParalluxProcessor::signal() const noexcept
{
    return { sLevel.load (std::memory_order_relaxed), sMono.load (std::memory_order_relaxed), sBlocks.load (std::memory_order_relaxed),
             sGuard.load (std::memory_order_relaxed) };
}

void ParalluxProcessor::clearPeaks() noexcept
{
    clearAsked.store (true, std::memory_order_relaxed);
    mPeak.store (0.0f, std::memory_order_relaxed);
    mTrue.store (0.0f, std::memory_order_relaxed);
}

// Whether to measure this block. It costs about as much as a split chain, so
// only while something is watching.
bool ParalluxProcessor::beginMetering (const px::Params& p) noexcept
{
    meter.setFrequencies (p.lowMidHz, p.midHighHz);
    const bool wanted = watchers.load (std::memory_order_relaxed) > 0;
    if (wanted && ! metering)
    {
        meter.reset();
        inThere.reset();
        outThere.reset();
    }
    metering = wanted;
    if (clearAsked.exchange (false, std::memory_order_relaxed)) meter.clearPeaks();
    return wanted;
}

// OUT 2 and OUT 3 carry the left and the right of the field, so that the two together are the main
// output; then Field Select keeps one half of the main output, or both (D-97). The meters have
// read the whole field already.
void ParalluxProcessor::route (juce::AudioBuffer<float>& buffer, int n) noexcept
{
    const float* left = buffer.getReadPointer (0);
    const float* right = buffer.getReadPointer (1);
    for (int b = 1; b <= 2; ++b)
    {
        if (b >= getBusCount (false) || ! getBus (false, b)->isEnabled()) continue;
        auto out = getBusBuffer (buffer, false, b);
        if (out.getNumChannels() < 2) continue;
        out.copyFrom (b == 1 ? 0 : 1, 0, b == 1 ? left : right, n);
        out.clear (b == 1 ? 1 : 0, 0, n);
    }
    const int select = juce::roundToInt (pParallel->load());
    if (select == 1) buffer.clear (1, 0, n);
    else if (select == 2) buffer.clear (0, 0, n);
}

void ParalluxProcessor::run (float* l, float* r, int len, int from, const juce::MidiBuffer& midi) noexcept
{
    int done = 0;
    for (const auto m : midi)
    {
        const int at = m.samplePosition - from;
        if (at < 0 || at >= len) continue;
        const auto& msg = m.getMessage();
        if (! msg.isNoteOnOrOff()) continue;
        if (at > done) { chain.process (l + done, r + done, std::size_t (at - done)); done = at; }
        if (msg.isNoteOn()) chain.noteOn(); else chain.noteOff();
    }
    if (done < len) chain.process (l + done, r + done, std::size_t (len - done));
}

void ParalluxProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi)
{
    juce::ScopedNoDenormals noDenormals;

    // The main buses only: with OUT 2 and OUT 3 on, the buffer holds their channels too.
    const int numIn  = getMainBusNumInputChannels();
    const int numOut = getMainBusNumOutputChannels();
    const int n      = buffer.getNumSamples();

    // Mono in, stereo out: copy the left channel across before processing, so
    // the chain always sees two channels and never has to branch.
    if (numIn == 1 && numOut > 1)
        buffer.copyFrom (1, 0, buffer, 0, 0, n);
    else
        for (int ch = numIn; ch < buffer.getNumChannels(); ++ch)
            buffer.clear (ch, 0, n);

    readTransport();
    const auto p = readParams();
    chain.setParams (p);
    const bool measure = beginMetering (p);

    if (numOut > 1)
    {
        if (measure)
            inThere.process (buffer.getReadPointer (0), buffer.getReadPointer (1), std::size_t (n));
        run (buffer.getWritePointer (0), buffer.getWritePointer (1), n, 0, midi);
        if (measure)
        {
            meter.process (buffer.getReadPointer (0), buffer.getReadPointer (1), std::size_t (n));
            outThere.process (buffer.getReadPointer (0), buffer.getReadPointer (1), std::size_t (n));
            feedScope (buffer.getReadPointer (0), buffer.getReadPointer (1), n);
            publish (meter.read());
            publishSignal();
        }
        // Held for mono: both sides get the fold, after the meters have read the stereo.
        if (monoHeld.load (std::memory_order_relaxed))
        {
            float* l = buffer.getWritePointer (0);
            float* r = buffer.getWritePointer (1);
            for (int i = 0; i < n; ++i) l[i] = r[i] = 0.5f * (l[i] + r[i]);
        }
        shownSweep.store (chain.sweep(), std::memory_order_relaxed); showScoop(); showRuns(); shownEqHeld.store (chain.eqHeld(), std::memory_order_relaxed);
        shownHits.store (chain.envelopes().hits(), std::memory_order_relaxed);
        shownTexSound.store (float (chain.texture().heard()), std::memory_order_relaxed);
        shownTexOpen.store (float (chain.texture().open()), std::memory_order_relaxed);
        for (int k = 0; k < 4; ++k)
        {
            shownEnv[size_t (k)].store (chain.envelopes().envelope (k), std::memory_order_relaxed);
            shownStage[size_t (k)].store (chain.envelopes().stage (k), std::memory_order_relaxed);
        }
        route (buffer, n);
        return;
    }

    // Mono out: the chain still makes a pair, and what leaves is its fold. In
    // pieces, because a host may send a longer block than it said it would.
    float* left = buffer.getWritePointer (0);
    const int most = int (monoRight.size());
    for (int pos = 0; pos < n && most > 0; pos += most)
    {
        const int len = juce::jmin (most, n - pos);
        float* l = left + pos;
        float* r = monoRight.data();
        std::copy_n (l, len, r);
        if (measure)
            inThere.process (l, r, std::size_t (len));
        run (l, r, len, pos, midi);
        if (measure)
        {
            meter.process (l, r, std::size_t (len));
            outThere.process (l, r, std::size_t (len));
            feedScope (l, r, len);
        }
        for (int i = 0; i < len; ++i)
            l[i] = 0.5f * (l[i] + r[i]);
    }
    if (measure)
    {
        publish (meter.read());
        publishSignal();
    }
    shownSweep.store (chain.sweep(), std::memory_order_relaxed); showScoop(); showRuns(); shownEqHeld.store (chain.eqHeld(), std::memory_order_relaxed);
    shownHits.store (chain.envelopes().hits(), std::memory_order_relaxed);
    shownTexSound.store (float (chain.texture().heard()), std::memory_order_relaxed);
    shownTexOpen.store (float (chain.texture().open()), std::memory_order_relaxed);
    for (int k = 0; k < 4; ++k)
    {
        shownEnv[size_t (k)].store (chain.envelopes().envelope (k), std::memory_order_relaxed);
        shownStage[size_t (k)].store (chain.envelopes().stage (k), std::memory_order_relaxed);
    }
}

int ParalluxProcessor::getNumPrograms() { return px::presets::kCount; }

const juce::String ParalluxProcessor::getProgramName (int index)
{
    return index >= 0 && index < px::presets::kCount ? juce::String (px::presets::kAll[index].name) : juce::String();
}

// Every control to its default, and then what the preset sets.
void ParalluxProcessor::setCurrentProgram (int index)
{
    px::crashlog::note ("preset " + juce::String (index + 1) + ": " + getProgramName (index));
    if (index < 0 || index >= px::presets::kCount) return;
    program = index;
    userPreset = {};
    ownNone();
    for (auto* q : getParameters())
        if (auto* r = dynamic_cast<juce::RangedAudioParameter*> (q))
            r->setValueNotifyingHost (r->getDefaultValue());
    // Scoop and Soften are in the presets that name them, and in no other (D-185). Init is a new
    // instance (D-184).
    if (index > 0)
        for (const auto* i : { &px::param::belowScoop, &px::param::grainSoften })
            if (auto* r = params.getParameter (i->id)) r->setValueNotifyingHost (0.0f);
    for (const auto& [id, value] : px::presets::kAll[index].values)
        if (auto* r = params.getParameter (id))
            r->setValueNotifyingHost (r->convertTo0to1 (float (value)));
    for (const char* id : px::presets::kAll[index].owned)
        if (const auto* o = px::owned::find (id)) setOwned (o->own, true);
    // One that sends to the delay or the shimmer was made with its Send over them (D-182).
    for (const auto& [id, value] : px::presets::kAll[index].values)
        if (isEffectSend (id) && value > 0) setEffectsFree (false);
}

void ParalluxProcessor::wake (const juce::String& id)
{
    namespace P = px::param;
    // A band of the EQ turned while it, or the whole EQ, is off: both on (D-197). Its own switch is only itself.
    if (id.startsWith ("eq."))
    {
        const auto band = id.upToLastOccurrenceOf (".", false, false) + ".on";
        if (id == band || id == P::eqOn.id) return;
        for (const auto& i : { band, juce::String (P::eqOn.id) })
            if (auto* q = params.getParameter (i); q != nullptr && q->getValue() < 0.5f)
            {
                q->beginChangeGesture();
                q->setValueNotifyingHost (1.0f);
                q->endChangeGesture();
            }
        return;
    }
    const bool echoRow = isEffectSend (id) && id.startsWith ("delay."), haloRow = isEffectSend (id) && id.startsWith ("shimmer.");
    const bool echoKnob = ! echoRow && id.startsWith ("delay."), haloKnob = ! haloRow && id.startsWith ("shimmer.");
    const bool reverbRow = id.startsWith ("reverb.");
    const bool roomKnob = id == P::horizon.id || (id.startsWith ("space.") && ! id.startsWith ("space.send."));
    const bool grainSend = id == P::grainRoom.id || id == P::grainDelay.id || id == P::grainShimmer.id;
    if (! (echoRow || haloRow || echoKnob || haloKnob || reverbRow || roomKnob || grainSend)) return;

    auto raise = [this] (std::initializer_list<const P::Info*> all)
    {
        for (const auto* i : all)
            if (auto* q = params.getParameter (i->id))
            {
                q->beginChangeGesture();
                q->setValueNotifyingHost (q->convertTo0to1 (30.0f));
                q->endChangeGesture();
            }
    };
    const auto p = readParams().onAxis();
    if (grainSend)
    {
        // Grains to send, and for the reverb a way into it (D-190). Below Land the set grains are gone
        // whatever the Mix is (D-111), so it is left alone there.
        if (! (p.grain.mix > 0.0f) && pAxis->load() >= 0.0f) raise ({ &P::grainMix });
        if (id == P::grainRoom.id && ! px::Params::any (p.reverb)) raise ({ &P::reverbL, &P::reverbC, &P::reverbR });
        return;
    }
    if (reverbRow || roomKnob)
    {
        if (! p.usesRoom()) raise ({ &P::sendLow, &P::send, &P::sendHigh });
        if (roomKnob && ! px::Params::any (p.reverb)) raise ({ &P::reverbL, &P::reverbC, &P::reverbR });
        return;
    }
    // On their own from here, if neither is heard now (nothing reaches them), or neither is set: so
    // nothing already playing jumps.
    const auto set = readParams (false);
    if (! effectsFree() && ! p.echoOfRow() && ! p.haloOfRow()) setEffectsFree (true);
    else if (! effectsFree() && ! px::Params::any (set.echo) && pSends[2][0]->load() + pSends[2][1]->load() + pSends[2][2]->load() <= 0.0f) setEffectsFree (true);
    if (echoKnob && ! px::Params::any (p.echo) && ! p.echoOfGrains()) raise ({ &P::echoL, &P::echoC, &P::echoR });
    if (haloKnob && ! px::Params::any (p.halo) && ! p.haloOfGrains()) raise ({ &P::haloL, &P::haloC, &P::haloR });
}

void ParalluxProcessor::randomise (juce::Random& random)
{
    auto to = [] (juce::RangedAudioParameter* r, float normalised)
    {
        r->beginChangeGesture();
        r->setValueNotifyingHost (normalised);
        r->endChangeGesture();
    };
    // From Init, but levels, safety and routing stay as they are.
    ownNone();
    for (auto* q : getParameters())
        if (auto* r = dynamic_cast<juce::RangedAudioParameter*> (q))
        {
            bool keep = false;
            for (const char* id : px::rand::kNever) keep = keep || r->getParameterID() == id;
            if (! keep) to (r, r->getDefaultValue());
        }
    for (const auto& range : px::rand::kAll)
    {
        // Drawn either way, so that one control's chance never shifts what the next one gets.
        const float roll = random.nextFloat(), at = random.nextFloat();
        auto* r = params.getParameter (range.id);
        if (r == nullptr || roll >= range.chance) continue;
        float v = range.lo + at * (range.hi - range.lo);
        if (range.whole) v = float (juce::roundToInt (v));
        to (r, r->convertTo0to1 (v));
    }
    setEffectsFree (false);     // its ranges were tuned with the Send over the delay and the shimmer (D-182)
}

void ParalluxProcessor::land()
{
    for (auto* q : getParameters())
        if (auto* r = dynamic_cast<juce::RangedAudioParameter*> (q))
        {
            bool keep = false;
            for (const char* id : px::rand::kNever) keep = keep || r->getParameterID() == id;
            if (keep || r->getValue() == r->getDefaultValue()) continue;
            r->beginChangeGesture();
            r->setValueNotifyingHost (r->getDefaultValue());
            r->endChangeGesture();
        }
    program = 0;
    userPreset = {};
    ownNone();
}

void ParalluxProcessor::passedLand()
{
    for (const auto* i : { &px::param::shine, &px::param::grainMix, &px::param::bright })
        if (auto* q = params.getParameter (i->id); q != nullptr && q->getValue() != q->getDefaultValue())
        {
            q->beginChangeGesture();
            q->setValueNotifyingHost (q->getDefaultValue());
            q->endChangeGesture();
        }
    setOwned (px::Params::Own::grainMix, false);
}

bool ParalluxProcessor::owns (px::Params::Own c) const noexcept
{
    const int k = int (c);
    return k >= 0 && k < px::Params::kOwnCount && ((ownBits[size_t (k >> 6)].load (std::memory_order_relaxed) >> (k & 63)) & 1u);
}

void ParalluxProcessor::setOwned (px::Params::Own c, bool on) noexcept
{
    const int k = int (c);
    if (k < 0 || k >= px::Params::kOwnCount) return;
    const std::uint64_t bit = std::uint64_t (1) << (k & 63);
    if (on) ownBits[size_t (k >> 6)].fetch_or (bit, std::memory_order_relaxed);
    else ownBits[size_t (k >> 6)].fetch_and (~bit, std::memory_order_relaxed);
}

void ParalluxProcessor::ownNone() noexcept
{
    for (auto& b : ownBits) b.store (0, std::memory_order_relaxed);
    setEffectsFree (true);
    for (int n = 0; n < kEnvelopes; ++n) draw (n, {});
}

ParalluxProcessor::Envelope ParalluxProcessor::envelope (int n) const noexcept
{
    const auto& all = drawn[std::size_t (juce::jlimit (0, kEnvelopes - 1, n))];
    const auto relaxed = std::memory_order_relaxed;
    Envelope e;
    // Again only if four changes went by meanwhile; never waited for.
    for (int again = 0; again < 8; ++again)
    {
        const auto& d = all.copies[all.latest.load (std::memory_order_acquire)];
        const unsigned before = d.count.load (std::memory_order_acquire);
        e.knob = px::Params::Knob (d.knob.load (relaxed));
        e.shape.points = d.points.load (relaxed); e.shape.hold = d.hold.load (relaxed); e.shape.held = d.held.load (relaxed);
        for (std::size_t i = 0; i < d.ms.size(); ++i)
        {
            e.shape.ms[i] = d.ms[i].load (relaxed); e.shape.level[i] = d.level[i].load (relaxed); e.shape.bend[i] = d.bend[i].load (relaxed);
        }
        std::atomic_thread_fence (std::memory_order_acquire);
        if ((before & 1u) == 0 && d.count.load (relaxed) == before) break;
    }
    return e;
}

void ParalluxProcessor::draw (int n, Envelope e) noexcept
{
    if (n < 0 || n >= kEnvelopes) return;
    const px::Shape usual;
    const juce::ScopedLock lock (drawing);
    auto& all = drawn[std::size_t (n)];
    const unsigned to = (all.latest.load (std::memory_order_relaxed) + 1) % unsigned (all.copies.size());
    auto& d = all.copies[to];
    const auto relaxed = std::memory_order_relaxed;
    // Rounded to what the text holds, so that it opens as it was saved.
    auto fit = [] (float v, float otherwise, float lo, float hi, double perUnit)
    {
        return float (std::round (double (juce::jlimit (lo, hi, px::isFinite (v) ? v : otherwise)) * perUnit) / perUnit);
    };
    const int points = juce::jlimit (3, px::Shape::kMost, e.shape.points);
    d.count.fetch_add (1, relaxed);
    std::atomic_thread_fence (std::memory_order_release);
    d.knob.store (int (e.knob) >= 0 && int (e.knob) < px::Params::kKnobCount ? int (e.knob) : -1, relaxed);
    d.points.store (points, relaxed); d.hold.store (juce::jlimit (1, points - 2, e.shape.hold), relaxed); d.held.store (e.shape.held, relaxed);
    for (int i = 0; i < px::Shape::kMost; ++i)
    {
        const std::size_t k = std::size_t (i);
        const bool line = i > 0 && i < points;
        const int u = juce::jmin (i, usual.points - 1);
        d.ms[k].store (line ? fit (e.shape.ms[i], usual.ms[u], 1.0f, 8000.0f, 100.0) : 0.0f, relaxed);
        d.level[k].store (line && i < points - 1 ? fit (e.shape.level[i], usual.level[u], 0.0f, 1.0f, 10000.0) : 0.0f, relaxed);
        d.bend[k].store (line ? fit (e.shape.bend[i], usual.bend[u], -1.0f, 1.0f, 10000.0) : 0.0f, relaxed);
    }
    d.count.fetch_add (1, std::memory_order_release);
    all.latest.store (to, std::memory_order_release);
}

void ParalluxProcessor::setEnvelope (int n, const Envelope& e, bool done)
{
    draw (n, e);
    if (done) updateHostDisplay (ChangeDetails().withNonParameterStateChanged (true));
}

// "pan once 1|30 1 0|600 0 0.4;- ...": what it is on, or -; held or once; the dot it is held at; then each dot's
// time in ms, level and bend. Four of them, in order.
juce::String ParalluxProcessor::envelopesText() const
{
    juce::StringArray all;
    for (int n = 0; n < kEnvelopes; ++n)
    {
        const auto e = envelope (n);
        juce::String t = e.knob == px::Params::Knob::none ? "-" : px::Params::travel (e.knob).id;
        t << (e.shape.held ? " held " : " once ") << e.shape.hold;
        for (int i = 1; i < e.shape.points; ++i)
            t << "|" << juce::String (double (e.shape.ms[i]), 2) << " " << juce::String (double (e.shape.level[i]), 4) << " " << juce::String (double (e.shape.bend[i]), 4);
        all.add (t);
    }
    return all.joinIntoString (";");
}

// And back. One that is damaged, or on a knob this version has not got, is on none.
void ParalluxProcessor::envelopesFrom (const juce::String& text) noexcept
{
    const auto all = juce::StringArray::fromTokens (text, ";", {});
    for (int n = 0; n < kEnvelopes; ++n)
    {
        Envelope e;
        const auto parts = juce::StringArray::fromTokens (all[n], "|", {});
        const auto head = juce::StringArray::fromTokens (parts[0], " ", {});
        const int points = parts.size();                // the start is not written, and the first part is the head
        bool good = head.size() == 3 && points >= 3 && points <= px::Shape::kMost;
        if (good)
        {
            e.knob = px::Params::knobOf (head[0].toRawUTF8());
            e.shape.held = head[1] == "held";
            e.shape.hold = head[2].getIntValue();
            e.shape.points = points;
            for (int i = 1; i < points; ++i)
            {
                const auto dot = juce::StringArray::fromTokens (parts[i], " ", {});
                float v[3] {};
                for (int k = 0; k < 3; ++k)
                {
                    good = good && dot.size() == 3 && dot[k].isNotEmpty() && dot[k].containsOnly ("-.0123456789");
                    v[k] = good ? dot[k].getFloatValue() : 0.0f;
                }
                e.shape.ms[i] = v[0]; e.shape.level[i] = v[1]; e.shape.bend[i] = v[2];
            }
        }
        draw (n, good ? e : Envelope {});
    }
}

void ParalluxProcessor::mark (juce::ValueTree& tree) const
{
    tree.setProperty ("stateVersion", kStateVersion, nullptr);
    tree.setProperty ("owned", ownedText(), nullptr);
    tree.setProperty ("effectsFree", effectsFree(), nullptr);
    tree.setProperty ("envelopes", envelopesText(), nullptr);
}

juce::String ParalluxProcessor::ownedText() const
{
    juce::StringArray ids;
    for (const auto& e : px::owned::table())
        if (owns (e.own)) ids.add (e.info->id);
    return ids.joinIntoString (",");
}

void ParalluxProcessor::ownFrom (const juce::ValueTree& tree) noexcept
{
    ownNone();
    for (const auto& id : juce::StringArray::fromTokens (tree.getProperty ("owned").toString(), ",", {}))
        if (const auto* e = px::owned::find (id.trim().toRawUTF8())) setOwned (e->own, true);
    setEffectsFree (bool (tree.getProperty ("effectsFree", false)));      // not named: from before D-182
    envelopesFrom (tree.getProperty ("envelopes").toString());              // not named: from before D-193, on no knob
}

juce::File ParalluxProcessor::presetFolder()
{
    return juce::File::getSpecialLocation (juce::File::userDocumentsDirectory).getChildFile ("Parallux").getChildFile ("Presets");
}

juce::Array<juce::File> ParalluxProcessor::userPresets (const juce::File& folder) const
{
    auto files = folder.findChildFiles (juce::File::findFiles, false, "*.pxpreset");
    std::sort (files.begin(), files.end(), [] (const juce::File& a, const juce::File& b)
               { return a.getFileNameWithoutExtension().compareNatural (b.getFileNameWithoutExtension()) < 0; });
    return files;
}

juce::File ParalluxProcessor::savePreset (const juce::String& name, const juce::File& folder)
{
    const auto clean = juce::File::createLegalFileName (name.trim());
    if (clean.isEmpty() || ! folder.createDirectory()) return {};
    auto tree = params.copyState();
    mark (tree);
    tree.setProperty ("presetName", name.trim(), nullptr);
    const auto file = folder.getChildFile (clean + ".pxpreset");
    auto xml = tree.createXml();
    if (xml == nullptr || ! xml->writeTo (file)) return {};
    userPreset = name.trim();
    return file;
}

bool ParalluxProcessor::loadPreset (const juce::File& file)
{
    px::crashlog::note ("preset file: " + file.getFileName());
    auto xml = juce::XmlDocument::parse (file);
    if (xml == nullptr) return false;
    auto tree = juce::ValueTree::fromXml (*xml);
    if (! tree.hasType (params.state.getType())) return false;
    complete (tree);    // anything the file does not name goes back to where Init has it
    ownFrom (tree);     // a file from before D-165 owns none, as it sounded
    apply (tree);
    userPreset = tree.getProperty ("presetName", file.getFileNameWithoutExtension()).toString();
    return true;
}

juce::String ParalluxProcessor::shownPresetName() const
{
    return userPreset.isNotEmpty() ? userPreset : juce::String (px::presets::kAll[juce::jlimit (0, px::presets::kCount - 1, program)].name);
}

juce::String ParalluxProcessor::shownPresetDescription() const
{
    return userPreset.isNotEmpty() ? juce::String() : juce::String (px::presets::kAll[juce::jlimit (0, px::presets::kCount - 1, program)].description);
}

// A saved state made whole. migrate() gives what an older version had no word for its
// sound-alike value; anything still missing, or not a number, gets its default here.
// Left to JUCE, a parameter the state does not name keeps whatever it had before, so an
// old project or slot opened into a plugin already in use took on that use (D-149).
void ParalluxProcessor::complete (juce::ValueTree& tree) const
{
    // A damaged state can name a parameter twice. JUCE's own loading takes the last and
    // apply() the first, so the first is kept and the rest dropped, the same either way.
    {
        std::set<juce::String> seen;
        for (int i = 0; i < tree.getNumChildren(); ++i)
            if (const auto id = tree.getChild (i).getProperty ("id").toString(); id.isNotEmpty() && ! seen.insert (id).second)
                tree.removeChild (i--, nullptr);
    }
    migrate (tree);
    for (auto* q : getParameters())
        if (auto* r = dynamic_cast<juce::RangedAudioParameter*> (q))
        {
            auto v = tree.getChildWithProperty ("id", r->getParameterID());
            if (! v.isValid())
            {
                v = juce::ValueTree { "PARAM" };
                v.setProperty ("id", r->getParameterID(), nullptr);
                tree.appendChild (v, nullptr);
            }
            // A number a float can hold, which is what it becomes: 1e40 is no more a setting than
            // "nan" is. NaN and infinity are told by their bits, since the build is fast-math and
            // a comparison may be compiled as if neither could happen (dsp/engine/finite.h).
            const double d = v.hasProperty ("value") ? double (v["value"]) : 0.0;
            std::uint64_t bits;
            std::memcpy (&bits, &d, sizeof bits);
            const bool number = (bits & 0x7ff0000000000000ull) != 0x7ff0000000000000ull
                                && std::abs (d) <= double (std::numeric_limits<float>::max());
            if (! v.hasProperty ("value") || ! number)
                v.setProperty ("value", r->convertFrom0to1 (r->getDefaultValue()), nullptr);
        }
}

void ParalluxProcessor::apply (const juce::ValueTree& tree)
{
    // Each parameter as one gesture, so the host records it like any other move.
    for (auto* q : getParameters())
        if (auto* r = dynamic_cast<juce::RangedAudioParameter*> (q))
        {
            const auto v = tree.getChildWithProperty ("id", r->getParameterID());
            if (! v.hasProperty ("value")) continue;
            const float to = r->convertTo0to1 (float (v["value"]));
            if (to == r->getValue()) continue;
            r->beginChangeGesture();
            r->setValueNotifyingHost (to);
            r->endChangeGesture();
        }
}

juce::AudioProcessorEditor* ParalluxProcessor::createEditor()
{
    px::crashlog::note ("window opened");
    return new ParalluxEditor (*this);
}

void ParalluxProcessor::storeSlot (int k)
{
    if (k < 0 || k > 1) return;
    slots[k] = params.copyState();
    mark (slots[k]);
    lastSlot = k;
}

bool ParalluxProcessor::recallSlot (int k)
{
    if (! slotFilled (k)) return false;
    auto t = slots[k].createCopy();
    complete (t);
    ownFrom (t);
    apply (t);
    lastSlot = k;
    return true;
}

void ParalluxProcessor::getStateInformation (juce::MemoryBlock& dest)
{
    auto tree = params.copyState();
    mark (tree);
    tree.setProperty ("slot", lastSlot, nullptr);
    tree.setProperty ("tips", tipsShown(), nullptr);
    tree.setProperty ("userPreset", userPreset, nullptr);
    // The factory preset's number, so the host's program and the preset field come back with
    // the project (D-160; pluginval's state restoration found it missing).
    tree.setProperty ("program", program, nullptr);
    // A and B travel inside, each as the same kind of tree under its own name.
    for (int k = 0; k < 2; ++k)
        if (slots[k].isValid())
        {
            juce::ValueTree s { k == 0 ? "SLOT_A" : "SLOT_B" };
            s.setProperty ("owned", slots[k].getProperty ("owned"), nullptr);
            s.setProperty ("effectsFree", slots[k].getProperty ("effectsFree", false), nullptr);
            s.setProperty ("envelopes", slots[k].getProperty ("envelopes"), nullptr);
            for (const auto& v : slots[k]) s.appendChild (v.createCopy(), nullptr);
            tree.appendChild (s, nullptr);
        }

    if (auto xml = tree.createXml())
        copyXmlToBinary (*xml, dest);
}

void ParalluxProcessor::setStateInformation (const void* data, int size)
{
    px::crashlog::note ("project state: " + juce::String (size) + " bytes");
    if (auto xml = getXmlFromBinary (data, size))
    {
        auto tree = juce::ValueTree::fromXml (*xml);
        // Only our own state. Anything else would load as all defaults.
        if (tree.hasType (params.state.getType()))
        {
            // A slot's tree, from a child of the saved one.
            auto unpack = [&] (const juce::ValueTree& child)
            {
                juce::ValueTree t { params.state.getType() };
                for (const auto& v : child) t.appendChild (v.createCopy(), nullptr);
                t.setProperty ("stateVersion", tree.getProperty ("stateVersion"), nullptr);
                t.setProperty ("owned", child.getProperty ("owned"), nullptr);
                t.setProperty ("effectsFree", child.getProperty ("effectsFree", false), nullptr);
                t.setProperty ("envelopes", child.getProperty ("envelopes"), nullptr);
                complete (t);
                return t;
            };
            slots[0] = slots[1] = {};
            lastSlot = -1;
            if (tree.hasProperty ("setup"))
            {
                // Before D-125 A/B switched between two live setups: the one in use goes to its own
                // letter, as it is now, and the other, if it was ever opened, to the other letter.
                const int on = juce::jlimit (0, 1, int (tree.getProperty ("setup")));
                const auto other = tree.getChildWithName ("OTHER_SETUP");
                if (other.isValid()) { slots[1 - on] = unpack (other); tree.removeChild (other, nullptr); }
                tree.removeProperty ("setup", nullptr);
                auto now = tree.createCopy();
                complete (now);
                for (int i = now.getNumChildren(); --i >= 0;)
                    if (! now.getChild (i).hasProperty ("id")) now.removeChild (i, nullptr);
                slots[on] = now;
                lastSlot = on;
            }
            for (int k = 0; k < 2; ++k)
                if (const auto s = tree.getChildWithName (k == 0 ? "SLOT_A" : "SLOT_B"); s.isValid())
                {
                    slots[k] = unpack (s);
                    tree.removeChild (s, nullptr);
                }
            if (tree.hasProperty ("slot")) lastSlot = juce::jlimit (-1, 1, int (tree.getProperty ("slot")));
            tree.removeProperty ("slot", nullptr);
            showTips (bool (tree.getProperty ("tips", true)));
            userPreset = tree.getProperty ("userPreset", juce::String()).toString();
            tree.removeProperty ("userPreset", nullptr);
            // Projects saved before D-160 have no number: Init, as a new instance shows.
            program = juce::jlimit (0, px::presets::kCount - 1, int (tree.getProperty ("program", 0)));
            tree.removeProperty ("program", nullptr);
            // Projects saved before D-165 own none, and sound as they did.
            ownFrom (tree);
            tree.removeProperty ("owned", nullptr);
            tree.removeProperty ("effectsFree", nullptr);
            tree.removeProperty ("envelopes", nullptr);
            complete (tree);
            params.replaceState (tree);
        }
    }
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new ParalluxProcessor();
}
