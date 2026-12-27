// The chain: the one thing the plugin and the render tool both talk to.
//
// The Above half so far: decorrelator, expander, band splitter, panner, distance,
// space engine, below, guard stage. Everything else in the playbook arrives behind this
// same interface.
//
// There are two paths, and they differ only when the bands do. With every band
// set alike nothing is split, and the output is the Phase 1 output bit for bit.
// When one differs, the split path fades in. Its sum is all-passed (D-32), so
// the dry that out.mix blends with is all-passed along with it.
//
// The reverb, the delay and the shimmer each run only while something is sent to them
// and until the tail has died away (D-53, D-65), so at the defaults they cost nothing
// and add nothing.
//
// Rules this file exists to enforce (session rules 3 and 7):
//   - no allocation, no locks, no file I/O inside process()
//   - at the defaults the output is bit-for-bit the input
#pragma once

#include "engine/ms.h"
#include "engine/crossover.h"
#include "engine/smooth.h"
#include "engine/lfo.h"
#include "engine/pan.h"
#include "engine/finite.h"
#include "engine/placeat.h"
#include "engine/realtime.h"
#include "above/decorrelator.h"
#include "above/distance.h"
#include "above/expander.h"
#include "above/places.h"
#include "above/shaper.h"
#include "above/granular.h"
#include "engine/envelopes.h"
#include "engine/shape.h"
#include "above/texture.h"
#include "above/wet.h"
#include "below/scoop.h"
#include "below/keep.h"
#include "below/place.h"
#include "output/ease.h"
#include "output/bright.h"
#include "output/eq.h"
#include "output/eqtap.h"
#include "output/guard.h"

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <initializer_list>
#include <cmath>

namespace px {

enum class Solo { Off = 0, Low = 1, Mid = 2, High = 3 };

struct Params
{
    float axis    = 0.0f;       // macro.axis, -1 to +1
    bool  keepLevel = true;     // axis.level: below, the sound turned back up (D-87)
    float mix     = 1.0f;       // out.mix
    float trimIn  = 1.0f;       // in.trim, linear
    float trimOut = 1.0f;       // out.trim, linear

    float width   = 1.0f;       // width.<band>, 1.0 = 100%
    float decorr  = 0.0f;       // decorr.<band>, 0-1

    float pan     = 0.0f;       // pan.<band>, -1 left to +1 right
    float depth   = 0.0f;       // pan.lfoDepth.<band>, 0-1
    LfoShape lfoShape = LfoShape::Sine;
    bool   lfoSync     = true;
    double lfoQuarters = 4.0;   // one cycle, in quarter notes, when synced
    double lfoHz       = 1.0;   // and when not

    float dist    = 0.0f;       // dist.<band>, 0-1
    float send    = 0.0f;       // space.send.<band>, 0-1
    float air     = 1.0f;       // dist.air, 0-3, 1 as air is
    float horizon = Distance::kHorizon; // dist.horizon, metres
    SpaceParams space;          // the rest of space.*; its own shimmer is not used
    ShimmerParams shimmer { 0.5f, 12, 0.4f, 6000.0f };  // shimmer.*
    DelayParams delay;          // delay.*; the seconds from the tempo, by the caller
    Amounts reverb { 1.0f, 1.0f, 1.0f }, echo, halo;    // what left, centre and right send
    // The delay and the shimmer on their own (D-182): on, what is set on them is taken from the sound
    // itself, whatever is sent; what a place or Shimmer/Texture adds is still taken from what is sent,
    // as it was tuned. Off, all of it is, as in a project saved before.
    bool effectsFree = false;
    Amounts echoSent, haloSent;     // of echo and halo, what was added: up to this much is of what is sent
    static Amounts straight (const Amounts& all, const Amounts& sent) noexcept
    {
        return { std::max (0.0f, all.left - sent.left), std::max (0.0f, all.centre - sent.centre), std::max (0.0f, all.right - sent.right) };
    }
    static bool any (const Amounts& a) noexcept { return a.left > 0.0f || a.centre > 0.0f || a.right > 0.0f; }
    Amounts echoStraight() const noexcept { return effectsFree ? straight (echo, echoSent) : Amounts {}; }
    Amounts haloStraight() const noexcept { return effectsFree ? straight (halo, haloSent) : Amounts {}; }
    // Whether anything reaches each, as these settings stand (after onAxis()), for the window.
    bool sends() const noexcept { return usesRoom() || (grain.mix > 0.0f && grain.room > 0.0f); }
    // From the L C R page's rows, and from the grains by themselves (D-190).
    bool echoOfRow() const noexcept { return any (echoStraight()) || (sends() && any (echo)); }
    bool haloOfRow() const noexcept { return any (haloStraight()) || (sends() && any (halo)); }
    bool echoOfGrains() const noexcept { return grain.mix > 0.0f && grain.echo > 0.0f; }
    bool haloOfGrains() const noexcept { return grain.mix > 0.0f && grain.halo > 0.0f; }
    bool echoHeard() const noexcept { return echoOfRow() || echoOfGrains(); }
    bool haloHeard() const noexcept { return haloOfRow() || haloOfGrains(); }
    float shimmerWidth = 1.0f;  // the shimmer's return, times the room's width (D-107); 1 as the room
    float brightness = 0.0f;    // tone.bright, -1 to +1: the top, up to 8 dB either way (D-110)
    EqSettings eq;              // eq.*: the six bands on the finished sound, dry and all (D-197)

    Below below;                // below.*
    TextureParams texture;      // tex.* (D-83, D-84): the crossovers are the plugin's own
    GrainParams grain;          // grain.* (D-88 to D-90)
    EnvParams env;              // env.* (D-91, D-95): the field envelopes
    bool axisCloud = true;      // the Axis brings the cloud in (D-92); off only to hear the rest alone
    float lift = 0.0f;          // width made from mono in any mode, by the Axis (D-76), 0-1
    ShaperParams shaper;        // trans.attack, trans.sustain, duck.amount, duck.release (D-81)
    float placeGain = 1.0f;     // what a place above the Axis is turned down by, before the ceiling (D-79)
    float keepGain  = 1.0f;     // what below the Axis is turned back up by, before the ceiling (D-87)

    // width, decorr, pan, depth, dist and send above are the mid band's. With perBand off, the low and
    // high bands follow them.
    bool  perBand    = false;
    float widthLow   = 1.0f, widthHigh  = 1.0f;
    float decorrLow  = 0.0f, decorrHigh = 0.0f;
    float panLow     = 0.0f, panHigh   = 0.0f;
    float depthLow   = 0.0f, depthHigh = 0.0f;
    float distLow    = 0.0f, distHigh   = 0.0f;
    float sendLow    = 0.0f, sendHigh   = 0.0f;
    float lowMidHz   = 160.0f;  // split.lowMid
    float midHighHz  = 3200.0f; // split.midHigh
    Solo  solo       = Solo::Off; // split.solo: hear one band, dry and wet alike

    float haasMs  = 0.0f;       // decorr.haas
    WidthMode widthMode = WidthMode::Classic;

    // Both of these default to off, and the Axis curve turns them on as soon
    // as it leaves zero. The playbook asked for bass mono on by default AND for
    // the plugin to null at its defaults, and those two cannot both be true:
    // summing the lows to the centre is a change. The null is the stronger
    // promise - loading the plugin must not alter the track - so protection
    // arrives with the width that needs it. Recorded in DECISIONS.md. Built for bass mono in
    // D-133: with the control off, the Axis brings in 120 Hz, all of it by kBassIn either way.
    // The guard is left to the control: the mono loss stays near 2 dB without it (D-132).
    float bassMonoHz = 0.0f;    // out.bassMono, 0 = off
    float bassMonoAmount = 1.0f; // how much of the side under it goes: the Axis's, when the control is off
    static constexpr float kAxisBassHz = 120.0f, kBassIn = 0.1f;
    GuardMode guard  = GuardMode::Off;
    float ceiling    = 0.9661f; // out.limit, linear

    // Where on the way up an Amount set below is gone by (D-85).
    static constexpr float kBelowGone = 0.05f;

    // The controls the Axis moves, each of which can be taken over (D-165, John: "Takes over"), and
    // last the three only the front panel's Shimmer/Texture moves (D-174): the Axis leaves those be.
    // One that is owned is heard exactly as set, wherever the Axis is; the rest follow the Axis as
    // they always have. Nothing is owned by default, so the null and every place are as they were.
    enum class Own : int
    {
        width, widthLow, widthHigh, dist, distLow, distHigh, send, sendLow, sendHigh,
        sizeA, decayA, dampA, sizeB, decayB, dampB,
        echoL, echoC, echoR, haloL, haloC, haloR, feedback,
        attack, sustain, duck, release,
        grainMix, grainSize, grainDensity, grainPitch, grainSpread, grainPosition, grainPanSpread,
        grainReverse, grainTiming, grainRoom,
        belowAmount, cutoff, reso, weight, weightAt, narrow, ring, ringAt, warble, warbleRate, smear,
        belowRoom, drive, tone, press, wide, chorus, chorusRate, vast, vastTime, drift, driftRate,
        soft, leak, breathe, breatheRate,
        shimmerAmount, shimmerFeedback, textureLevel,
        count
    };
    static constexpr int kOwnCount = int (Own::count);
    std::uint64_t own[2] {};    // which controls are owned, a bit each

    bool owns (Own c) const noexcept { const int k = int (c); return (own[k >> 6] >> (k & 63)) & 1u; }
    void setOwned (Own c, bool on) noexcept
    {
        const int k = int (c);
        const std::uint64_t bit = std::uint64_t (1) << (k & 63);
        own[k >> 6] = on ? (own[k >> 6] | bit) : (own[k >> 6] & ~bit);
    }

    // The field behind each one, so that the window can show what is heard (onAxis's) and the
    // owned ones can be put back as set.
    static float& field (Params& p, Own c) noexcept
    {
        switch (c)
        {
            case Own::width: return p.width;            case Own::widthLow: return p.widthLow;
            case Own::widthHigh: return p.widthHigh;    case Own::dist: return p.dist;
            case Own::distLow: return p.distLow;        case Own::distHigh: return p.distHigh;
            case Own::send: return p.send;              case Own::sendLow: return p.sendLow;
            case Own::sendHigh: return p.sendHigh;
            case Own::sizeA: return p.space.a.size;     case Own::decayA: return p.space.a.decay;
            case Own::dampA: return p.space.a.damp;     case Own::sizeB: return p.space.b.size;
            case Own::decayB: return p.space.b.decay;   case Own::dampB: return p.space.b.damp;
            case Own::echoL: return p.echo.left;        case Own::echoC: return p.echo.centre;
            case Own::echoR: return p.echo.right;       case Own::haloL: return p.halo.left;
            case Own::haloC: return p.halo.centre;      case Own::haloR: return p.halo.right;
            case Own::feedback: return p.delay.feedback;
            case Own::attack: return p.shaper.attack;   case Own::sustain: return p.shaper.sustain;
            case Own::duck: return p.shaper.duck;       case Own::release: return p.shaper.releaseMs;
            case Own::grainMix: return p.grain.mix;     case Own::grainSize: return p.grain.sizeMs;
            case Own::grainDensity: return p.grain.density;   case Own::grainPitch: return p.grain.pitch;
            case Own::grainSpread: return p.grain.spread;     case Own::grainPosition: return p.grain.position;
            case Own::grainPanSpread: return p.grain.panSpread; case Own::grainReverse: return p.grain.reverse;
            case Own::grainTiming: return p.grain.timing;     case Own::grainRoom: return p.grain.room;
            case Own::belowAmount: return p.below.amount; case Own::cutoff: return p.below.cutoff;
            case Own::reso: return p.below.reso;        case Own::weight: return p.below.weight;
            case Own::weightAt: return p.below.weightAt; case Own::narrow: return p.below.narrow;
            case Own::ring: return p.below.ring;        case Own::ringAt: return p.below.ringAt;
            case Own::warble: return p.below.warble;    case Own::warbleRate: return p.below.warbleRate;
            case Own::smear: return p.below.smear;      case Own::belowRoom: return p.below.room;
            case Own::drive: return p.below.drive;      case Own::tone: return p.below.tone;
            case Own::press: return p.below.press;      case Own::wide: return p.below.wide;
            case Own::chorus: return p.below.chorus;    case Own::chorusRate: return p.below.chorusRate;
            case Own::vast: return p.below.vast;        case Own::vastTime: return p.below.vastTime;
            case Own::drift: return p.below.drift;      case Own::driftRate: return p.below.driftRate;
            case Own::soft: return p.below.soft;        case Own::leak: return p.below.leak;
            case Own::breathe: return p.below.breathe;  case Own::breatheRate: return p.below.breatheRate;
            case Own::shimmerAmount: return p.shimmer.amount;
            case Own::shimmerFeedback: return p.shimmer.feedback;
            case Own::textureLevel: return p.texture.levelDb;
            case Own::count: break;
        }
        return p.width;
    }
    static float field (const Params& p, Own c) noexcept { return field (const_cast<Params&> (p), c); }

    // The Axis, put into the controls (D-76). At 0, these settings exactly. Above, the place is
    // added to them; below, the Amount is. A control that is owned is then put back as set (D-165).
    Params onAxis() const noexcept
    {
        Params p = onAxisFree();
        if (own[0] | own[1])
            for (int k = 0; k < kOwnCount; ++k)
                // Above, what is below is gone (D-85), owned or not.
                if (owns (Own (k)) && ! (Own (k) == Own::belowAmount && axis > 0.0f)) field (p, Own (k)) = field (*this, Own (k));
        return p;
    }

    // The Axis alone, with nothing owned: what the window shows a control taking over from.
    Params onAxisFree() const noexcept
    {
        Params p = *this;
        if (! isFinite (axis) || axis == 0.0f) return p;
        const float a = std::clamp (axis, -1.0f, 1.0f);
        // What it does is in the rest now.
        p.axis = 0.0f;
        // The width the Axis brings, kept out of the lows (D-10, D-21, built in D-133), unless the
        // control says otherwise.
        if (! (bassMonoHz > 0.0f))
        {
            p.bassMonoHz = kAxisBassHz;
            p.bassMonoAmount = std::min (std::fabs (a) / kBassIn, 1.0f);
        }
        if (a < 0.0f)
        {
            // The Amount control, all of its travel live on the way down (D-136).
            p.below.amount = placeAt (below.amount, -a, 0.0f, 0.0f, 1.0f);
            // The lowest of it: Hell, or Deep Sea under the water, John's own (D-99).
            Depths::add (p.below, Depths::weight (-a));
            // Turned back up by a fixed amount for the way down, after below and before the
            // ceiling, as a place above is turned down (D-87).
            if (keepLevel) p.keepGain = KeepLevel::gain (p.below.amount, below.place) * Depths::keep (Depths::weight (-a), below.place);
            // Below, what is above is gone (D-111), as D-85 has it the other way: the cloud as set fades
            // out over the first steps down, and is off from there. In Hell and Deep Sea the set mix
            // turns their own cloud up instead (addCloud).
            p.grain.mix = std::clamp (grain.mix * (1.0f + a / kBelowGone), 0.0f, 1.0f);
            addCloud (p, CloudPlaces::at (a), true);
            return p;
        }
        // Above, what is below is gone (D-85): an Amount set in the drawer fades out over the
        // first steps up, so that crossing the centre does not step, and is off from there.
        p.below.amount = std::clamp (below.amount * (1.0f - a / kBelowGone), 0.0f, 1.0f);
        const Place3 at = Places::at (a);
        // The place moves where each control's default lands, and its ends stay its ends (D-136):
        // at every default the place is as tuned, and every control is live across its travel.
        const Params d;
        const Room r0;
        auto add = [] (float& v, float by, float def, float lo, float hi) { v = placeAt (v, by, def, lo, hi); };
        for (float* w : { &p.width, &p.widthLow, &p.widthHigh }) add (*w, at.width, d.width, 0.0f, 2.0f);
        for (float* s : { &p.dist, &p.distLow, &p.distHigh }) add (*s, at.dist, d.dist, 0.0f, 1.0f);
        for (float* s : { &p.send, &p.sendLow, &p.sendHigh }) add (*s, at.send, d.send, 0.0f, 1.0f);
        add (p.lift, at.lift, d.lift, 0.0f, 1.0f);
        for (Room* r : { &p.space.a, &p.space.b })
        {
            add (r->size, at.size, r0.size, 0.0f, 1.0f);
            r->decay = placeAtRatio (r->decay, at.decayTimes, r0.decay, 0.2f, 12.0f);
            r->damp = placeAtRatio (r->damp, at.dampTimes, r0.damp, 1000.0f, 20000.0f);
        }
        for (Amounts* m : { &p.echo, &p.halo, &p.echoSent, &p.haloSent })
        {
            const float by = m == &p.echo || m == &p.echoSent ? at.echo : at.halo;
            for (float* v : { &m->left, &m->centre, &m->right }) add (*v, by, 0.0f, 0.0f, 1.0f);
        }
        add (p.delay.feedback, at.feedback, d.delay.feedback, 0.0f, 0.95f);
        add (p.shaper.attack, at.attack, d.shaper.attack, -1.0f, 1.0f);
        add (p.shaper.sustain, at.sustain, d.shaper.sustain, -1.0f, 1.0f);
        add (p.shaper.duck, at.duck, d.shaper.duck, 0.0f, 1.0f);
        add (p.shaper.releaseMs, at.releaseMs, d.shaper.releaseMs, 20.0f, 800.0f);
        p.placeGain = std::pow (10.0f, 0.05f * at.trimDb);
        addCloud (p, CloudPlaces::at (a));
        return p;
    }

    // The cloud the Axis brings (D-92), added to the cloud as set: with the Granular page at its
    // defaults, a place is John's shot exactly. Its scale and shape are the place's half way in,
    // unless they are set otherwise on the page.
    void addCloud (Params& p, const CloudPlaces::At& c, bool under = false) const noexcept
    {
        if (! axisCloud || ! (c.weight > 0.0f)) return;
        const GrainParams d;
        const float w = c.weight;
        // Under Land (D-111, John: 0% "as you tuned it", the dial "adding more on top"): the place's
        // cloud as it is, and the Grains dial takes it the rest of the way to all of it.
        if (under)
        {
            const float more = std::clamp (grain.mix, 0.0f, 1.0f);
            p.grain.mix = std::clamp (p.grain.mix + w * (c.g.mix + more * (1.0f - c.g.mix)), 0.0f, 1.0f);
        }
        // The place's cloud whole as soon as it is there, its mix alone fading it in (D-99): so a step
        // of the Axis is the same grains a little louder, never other grains, and nothing on the
        // way sits off the place's scale. Between Space and Heaven the place itself moves (at()).
        // Each control's default lands on the place, its ends stay its ends (D-136). Pitch is the
        // one added as it is: a transposition, in semitones on the scale, moves the whole travel.
        auto add = [] (float set, float place, float def, float lo, float hi) { return placeAt (set, place - def, def, lo, hi); };
        if (! under) p.grain.mix = placeAt (grain.mix, w * c.g.mix, 0.0f, 0.0f, 1.0f);
        p.grain.sizeMs    = add (grain.sizeMs, c.g.sizeMs, d.sizeMs, 20.0f, 500.0f);
        p.grain.density   = add (grain.density, c.g.density, d.density, 1.0f, 40.0f);
        p.grain.pitch     = std::clamp (grain.pitch + (c.g.pitch - d.pitch), -24.0f, 24.0f);
        p.grain.spread    = add (grain.spread, c.g.spread, d.spread, 0.0f, 1.0f);
        p.grain.position  = add (grain.position, c.g.position, d.position, 0.0f, 1.0f);
        p.grain.panSpread = add (grain.panSpread, c.g.panSpread, d.panSpread, 0.0f, 1.0f);
        p.grain.reverse   = add (grain.reverse, c.g.reverse, d.reverse, 0.0f, 1.0f);
        p.grain.timing    = add (grain.timing, c.g.timing, d.timing, 0.0f, 1.0f);
        p.grain.room      = add (grain.room, c.g.room, d.room, 0.0f, 1.0f);
        if (grain.scale == d.scale) p.grain.scale = c.g.scale;
        if (grain.shape == d.shape) p.grain.shape = c.g.shape;
    }

    // The knobs an envelope can move (D-191), by the names they are saved under. New ones go on the end.
    // lo, hi and centre (the value at the middle of the knob) are the plugin's own, in these fields' units.
    enum class Knob : int
    {
        none = -1,
        axis, widthLow, widthMid, widthHigh, width, distLow, distMid, distHigh, depth, bright, mix, pan, autoPan,
        send, decay, damp, roomWidth, roomPan, delay, delayFeedback, delayTone, delayWidth,
        shimmer, shimmerFeedback, shimmerTone, duck, attack, sustain, texture, textureWidth, texturePan,
        grains, grainSize, grainDensity, grainPitch, grainSpread, grainPosition, grainPan, grainRoom, grainDelay, grainShimmer,
        below, belowCutoff, belowReso, belowWeight, belowNarrow, belowWarble, belowSmear, belowRoom, belowDrive,
        count
    };
    static constexpr int kKnobCount = int (Knob::count);
    struct Travel { const char* id; float lo, hi, centre; };
    static const Travel& travel (Knob k) noexcept
    {
        static constexpr Travel all[kKnobCount] {
            { "axis", -1, 1, 0 }, { "width.low", 0, 2, 1 }, { "width.mid", 0, 2, 1 }, { "width.high", 0, 2, 1 }, { "width", 0, 2, 1 },
            { "dist.low", 0, 1, 0.5f }, { "dist.mid", 0, 1, 0.5f }, { "dist.high", 0, 1, 0.5f }, { "depth", 0, 1, 0.5f },
            { "bright", -1, 1, 0 }, { "mix", 0, 1, 0.5f }, { "pan", -1, 1, 0 }, { "autopan", 0, 1, 0.5f },
            { "send", 0, 1, 0.5f }, { "decay", 0.2f, 12, 1.8f }, { "damp", 1000, 20000, 6000 }, { "room.width", 0, 2, 1 }, { "room.pan", -1, 1, 0 },
            { "delay", 0, 1, 0.5f }, { "delay.feedback", 0, 0.95f, 0.475f }, { "delay.tone", 1000, 20000, 6000 }, { "delay.width", 0, 2, 1 },
            { "shimmer", 0, 1, 0.5f }, { "shimmer.feedback", 0, 0.9f, 0.45f }, { "shimmer.tone", 1000, 16000, 5000 },
            { "duck", 0, 1, 0.5f }, { "attack", -1, 1, 0 }, { "sustain", -1, 1, 0 },
            { "texture", -61, 0, -30.5f }, { "texture.width", 0, 2, 1 }, { "texture.pan", -1, 1, 0 },
            { "grains", 0, 1, 0.5f }, { "grain.size", 20, 500, 120 }, { "grain.density", 1, 40, 20.5f }, { "grain.pitch", -24, 24, 0 },
            { "grain.spread", 0, 1, 0.5f }, { "grain.position", 0, 1, 0.5f }, { "grain.pan", 0, 1, 0.5f }, { "grain.room", 0, 1, 0.5f },
            { "grain.delay", 0, 1, 0.5f }, { "grain.shimmer", 0, 1, 0.5f },
            { "below", 0, 1, 0.5f }, { "below.cutoff", -1, 6, 0 }, { "below.reso", -1, 1, 0 }, { "below.weight", -12, 12, 0 },
            { "below.narrow", -1, 1, 0 }, { "below.warble", -1, 1, 0 }, { "below.smear", -1, 1, 0 }, { "below.room", -1, 1, 0 }, { "below.drive", -1, 1, 0 } };
        return all[std::clamp (int (k), 0, kKnobCount - 1)];
    }
    static Knob knobOf (const char* id) noexcept
    {
        for (int k = 0; k < kKnobCount; ++k)
        {
            const char *a = travel (Knob (k)).id, *b = id;
            while (*a != 0 && *a == *b) { ++a; ++b; }
            if (*a == *b) return Knob (k);
        }
        return Knob::none;
    }
    // A knob's value moved by so much of its travel, 0 to 1, as the plugin's dials turn (JUCE's skew).
    static float moved (const Travel& t, float v, float by) noexcept
    {
        const float at = std::clamp ((v - t.lo) / (t.hi - t.lo), 0.0f, 1.0f);
        if (2.0f * t.centre == t.lo + t.hi) return t.lo + (t.hi - t.lo) * std::clamp (at + by, 0.0f, 1.0f);
        const float skew = std::log (0.5f) / std::log ((t.centre - t.lo) / (t.hi - t.lo));
        return t.lo + (t.hi - t.lo) * std::pow (std::clamp (std::pow (at, skew) + by, 0.0f, 1.0f), 1.0f / skew);
    }

    // The front panel's Width and Depth are already in the bands above (the plugin puts them there). So that an
    // envelope can move them, or a band under them, it says here what they were made from; on by `has`.
    struct Front { bool has = false; float width = 1.0f, depth = 0.0f, widths[3] { 1, 1, 1 }, dists[3] {}; } front;

    // The four envelopes for any knob (John, D-191). amount: -1 to +1, the knob's whole travel, from where it is set.
    static constexpr int kAssigned = 4;
    struct Assigned { Knob knob = Knob::none; float amount = 0.0f; Shape shape; } assigned[kAssigned];
    bool assigns() const noexcept
    {
        for (const auto& a : assigned) if (int (a.knob) >= 0 && int (a.knob) < kKnobCount && a.amount != 0.0f && isFinite (a.amount)) return true;
        return false;
    }

    // These settings with the envelopes at these heights. Two on one knob add up; one over several bands moves each
    // from where it is, so they stay as far apart. At 0 nothing is touched, to the bit.
    Params withEnvelopes (const float (&heights)[kAssigned]) const noexcept
    {
        float by[kKnobCount] {};
        bool any = false;
        for (int n = 0; n < kAssigned; ++n)
        {
            const auto& a = assigned[n];
            const float d = std::clamp (finiteOrZero (a.amount), -1.0f, 1.0f) * heights[n];
            if (int (a.knob) < 0 || int (a.knob) >= kKnobCount || d == 0.0f) continue;
            by[int (a.knob)] += d;
            any = true;
        }
        Params p = *this;
        if (! any) return p;
        auto move = [&by] (Knob k, std::initializer_list<float*> fields)
        {
            const float d = by[int (k)];
            if (d != 0.0f) for (float* f : fields) *f = moved (travel (k), *f, d);
        };
        auto on = [&by] (Knob k) { return by[int (k)] != 0.0f; };

        if (on (Knob::widthLow) || on (Knob::widthMid) || on (Knob::widthHigh) || on (Knob::width))
        {
            float w[3] { widthLow, width, widthHigh }, all = 1.0f;
            if (front.has) { for (int i = 0; i < 3; ++i) w[i] = front.widths[i]; all = front.width; }
            move (Knob::widthLow, { &w[0] }); move (Knob::widthMid, { &w[1] }); move (Knob::widthHigh, { &w[2] }); move (Knob::width, { &all });
            p.widthLow = std::clamp (w[0] * all, 0.0f, 2.0f); p.width = std::clamp (w[1] * all, 0.0f, 2.0f); p.widthHigh = std::clamp (w[2] * all, 0.0f, 2.0f);
        }
        if (on (Knob::distLow) || on (Knob::distMid) || on (Knob::distHigh) || on (Knob::depth))
        {
            float s[3] { distLow, dist, distHigh }, all = 0.0f;
            if (front.has) { for (int i = 0; i < 3; ++i) s[i] = front.dists[i]; all = front.depth; }
            move (Knob::distLow, { &s[0] }); move (Knob::distMid, { &s[1] }); move (Knob::distHigh, { &s[2] }); move (Knob::depth, { &all });
            for (float& v : s) v = std::clamp (v + all * (1.0f - v), 0.0f, 1.0f);
            p.distLow = s[0]; p.dist = s[1]; p.distHigh = s[2];
        }
        move (Knob::axis, { &p.axis });
        move (Knob::bright, { &p.brightness });
        move (Knob::mix, { &p.mix });
        move (Knob::pan, { &p.panLow, &p.pan, &p.panHigh });
        move (Knob::autoPan, { &p.depthLow, &p.depth, &p.depthHigh });
        move (Knob::send, { &p.sendLow, &p.send, &p.sendHigh });
        move (Knob::decay, { &p.space.a.decay, &p.space.b.decay });
        move (Knob::damp, { &p.space.a.damp, &p.space.b.damp });
        move (Knob::roomWidth, { &p.space.width });
        move (Knob::roomPan, { &p.space.pan });
        move (Knob::delay, { &p.echo.left, &p.echo.centre, &p.echo.right });
        move (Knob::delayFeedback, { &p.delay.feedback });
        move (Knob::delayTone, { &p.delay.tone });
        move (Knob::delayWidth, { &p.delay.width });
        move (Knob::shimmer, { &p.halo.left, &p.halo.centre, &p.halo.right });
        move (Knob::shimmerFeedback, { &p.shimmer.feedback });
        move (Knob::shimmerTone, { &p.shimmer.tone });
        move (Knob::duck, { &p.shaper.duck });
        move (Knob::attack, { &p.shaper.attack });
        move (Knob::sustain, { &p.shaper.sustain });
        move (Knob::texture, { &p.texture.levelDb });
        move (Knob::textureWidth, { &p.texture.width });
        move (Knob::texturePan, { &p.texture.pan });
        move (Knob::grains, { &p.grain.mix });
        move (Knob::grainSize, { &p.grain.sizeMs });
        move (Knob::grainDensity, { &p.grain.density });
        move (Knob::grainPitch, { &p.grain.pitch });
        if (on (Knob::grainPitch)) p.grain.pitch = std::round (p.grain.pitch);      // semitones, as the knob
        move (Knob::grainSpread, { &p.grain.spread });
        move (Knob::grainPosition, { &p.grain.position });
        move (Knob::grainPan, { &p.grain.panSpread });
        move (Knob::grainRoom, { &p.grain.room });
        move (Knob::grainDelay, { &p.grain.echo });
        move (Knob::grainShimmer, { &p.grain.halo });
        move (Knob::below, { &p.below.amount });
        move (Knob::belowCutoff, { &p.below.cutoff });
        move (Knob::belowReso, { &p.below.reso });
        move (Knob::belowWeight, { &p.below.weight });
        move (Knob::belowNarrow, { &p.below.narrow });
        move (Knob::belowWarble, { &p.below.warble });
        move (Knob::belowSmear, { &p.below.smear });
        move (Knob::belowRoom, { &p.below.room });
        move (Knob::belowDrive, { &p.below.drive });
        return p;
    }

    // Only a difference that can be heard counts: decorr acts in Ultra alone.
    bool bandsDiffer() const
    {
        return perBand
            && (widthLow != width || widthHigh != width
                || panLow != pan || panHigh != pan || depthLow != depth || depthHigh != depth
                || distLow != dist || distHigh != dist || sendLow != send || sendHigh != send
                || (widthMode == WidthMode::Ultra && (decorrLow != decorr || decorrHigh != decorr)));
    }

    // The rooms as the horizon has them: a far one is bigger and longer, and at the
    // default they are as they are set.
    static Room opened (Room r, const float& horizon)
    {
        if (! isFinite (horizon)) return r;
        const float k = std::pow (std::clamp (horizon, Distance::kNear, Distance::kFar) / Distance::kHorizon, 0.2f);
        r.size += 0.25f * std::log2 (k);
        r.decay *= k;
        return r;
    }
    SpaceParams placed() const
    {
        SpaceParams s = space;
        s.a = opened (space.a, horizon);
        s.b = opened (space.b, horizon);
        return s;
    }

    // Whether any band is pushed away or sent to the room.
    bool usesRoom() const
    {
        return dist != 0.0f || send != 0.0f
            || (perBand && (distLow != 0.0f || distHigh != 0.0f || sendLow != 0.0f || sendHigh != 0.0f));
    }

    // A solo needs the bands apart even when they are set alike.
    bool splits() const { return bandsDiffer() || solo != Solo::Off; }

    bool isNeutral() const { return isLand() && ! (below.amount > 0.0f); }

    // Neutral but for what is below.
    bool isLand() const
    {
        return ! splits() && ! usesRoom() && axis == 0.0f && lift == 0.0f && placeGain == 1.0f
            && shaper.attack == 0.0f && shaper.sustain == 0.0f && mix == 1.0f && trimIn == 1.0f && trimOut == 1.0f
            && widthMode != WidthMode::Wide180
            && pan == 0.0f && depth == 0.0f
            && width == 1.0f && decorr == 0.0f && haasMs == 0.0f
            && ! (texture.levelDb > -60.5f)
            && ! (grain.mix > 0.0f)
            && ! any (echoStraight()) && ! any (haloStraight())
            && brightness == 0.0f
            && eq.flat()
            && ! env.any();
    }
};

class Chain
{
public:
    void prepare (double sampleRate, int maxBlockSize)
    {
        sampleRate_ = sampleRate;
        decorr_.prepare (sampleRate, maxBlockSize);
        exp_.prepare (sampleRate);
        guard_.prepare (sampleRate);
        // Off, as the controls start (the guard alone starts at 120 Hz).
        guard_.setBassMono (0.0f);
        guard_.snapBassMono();
        ease_.prepare (sampleRate);
        bright_.prepare (sampleRate);
        eq_.prepare (sampleRate);
        eqEase_.prepare (sampleRate);
        heldBack_ = float (1.0 - std::exp (-1.0 / (0.3 * sampleRate)));
        for (auto* s : { &splitL_, &splitR_, &splitD_ })
            s->prepare (sampleRate);
        for (auto* d : { &dist_, &distLow_, &distMid_, &distHigh_ })
            d->prepare (sampleRate);
        wet_.prepare (sampleRate);
        shaper_.prepare (sampleRate);
        texture_.prepare (sampleRate);
        granular_.prepare (sampleRate);
        envelopes_.prepare (sampleRate);
        for (auto& r : shapes_) r.prepare (sampleRate);
        below_.prepare (sampleRate);
        scoop_.prepare (sampleRate);
        // Run the filters this long before they are heard, then fade.
        warmLen_ = std::max (1, int (0.050 * sampleRate));
        fadeStep_ = float (1.0 / (0.020 * sampleRate));
        lfo_.prepare (sampleRate);
        for (auto* s : { &sPan_, &sPanLow_, &sPanHigh_, &sDepth_, &sDepthLow_, &sDepthHigh_,
                         &sWidthLow_, &sWidthHigh_, &sDecorrLow_, &sDecorrHigh_, &sSoloLow_, &sSoloMid_, &sSoloHigh_ })
            s->prepare (sampleRate, 20.0f);
        for (auto* s : { &sWidth_, &sSep_, &sDecorr_, &sTrimIn_, &sTrimOut_, &sMix_, &sPlace_, &sKeep_, &sGrainRoom_ })
            s->prepare (sampleRate, 20.0f);
        snapSmoothers();
        reset();
    }

    void reset()
    {
        decorr_.reset();
        exp_.reset();
        resetSplit();
        for (auto* d : { &dist_, &distLow_, &distMid_, &distHigh_ })
            d->reset();
        wet_.reset();
        shaper_.reset();
        texture_.reset();
        granular_.reset();
        envelopes_.reset();
        for (auto& r : shapes_) r.reset();
        started_ = 0; sinceMoved_ = 0; wasOpen_ = false;
        below_.reset();
        scoop_.reset();
        lfo_.reset();
        sweep_ = 0.0f;
        guard_.reset();
        ease_.reset();
        bright_.reset();
        eq_.reset();
        eqEase_.reset();
        eqHeld_ = 1.0f;
    }

    void setParams (const Params& asSet)
    {
        assigns_ = asSet.assigns();
        for (int n = 0; n < Params::kAssigned; ++n) shapes_[n].set (asSet.assigned[n].shape);
        if (! assigns_) { apply (asSet); return; }
        asSet_ = asSet;
        applyMoved();
    }

    // The settings as the envelopes have them now (D-191).
    void applyMoved()
    {
        float at[Params::kAssigned];
        for (int n = 0; n < Params::kAssigned; ++n) at[n] = shapes_[n].value();
        apply (asSet_.withEnvelopes (at));
    }

    void apply (const Params& asSet)
    {
        const Params p = asSet.onAxis();
        params_ = p;
        sWidth_.setTarget (p.width);
        sSep_.setTarget (separation());
        sDecorr_.setTarget (decorrAmount());
        sPan_.setTarget (p.pan);
        sPanLow_.setTarget (ownOrMid (p.panLow, p.pan));
        sPanHigh_.setTarget (ownOrMid (p.panHigh, p.pan));
        sDepth_.setTarget (p.depth);
        sDepthLow_.setTarget (ownOrMid (p.depthLow, p.depth));
        sDepthHigh_.setTarget (ownOrMid (p.depthHigh, p.depth));
        lfo_.setShape (p.lfoShape);
        if (p.lfoSync) lfo_.setSynced (p.lfoQuarters, bpm_);
        else           lfo_.setFree (p.lfoHz);
        sWidthLow_.setTarget (ownOrMid (p.widthLow, p.width));
        sWidthHigh_.setTarget (ownOrMid (p.widthHigh, p.width));
        sDecorrLow_.setTarget (bandDecorr (p.decorrLow));
        sDecorrHigh_.setTarget (bandDecorr (p.decorrHigh));
        sSoloLow_.setTarget (heard (Solo::Low));
        sSoloMid_.setTarget (heard (Solo::Mid));
        sSoloHigh_.setTarget (heard (Solo::High));
        for (auto* s : { &splitL_, &splitR_, &splitD_ })
            s->setFrequencies (p.lowMidHz, p.midHighHz);
        sTrimIn_.setTarget (p.trimIn);
        sTrimOut_.setTarget (p.trimOut);
        sMix_.setTarget (p.mix);
        bright_.setAmount (p.brightness);
        eq_.set (p.eq);
        sPlace_.setTarget (p.placeGain);
        sKeep_.setTarget (p.keepGain);
        if (isFinite (p.grain.room)) sGrainRoom_.setTarget (std::clamp (p.grain.room, 0.0f, 1.0f));
        for (auto* d : { &dist_, &distMid_ })
        {
            d->setDistance (p.dist);
            d->setSend (p.send);
        }
        distLow_.setDistance (ownOrMid (p.distLow, p.dist));
        distLow_.setSend (ownOrMid (p.sendLow, p.send));
        distHigh_.setDistance (ownOrMid (p.distHigh, p.dist));
        distHigh_.setSend (ownOrMid (p.sendHigh, p.send));
        for (auto* d : { &dist_, &distLow_, &distMid_, &distHigh_ })
        {
            d->setHorizon (p.horizon);
            d->setAir (p.air);
        }
        const Amounts echoOwn = p.echoStraight(), haloOwn = p.haloStraight();
        wetSet_ = { p.placed(), p.shimmer, p.delay, p.reverb, Params::straight (p.echo, echoOwn), Params::straight (p.halo, haloOwn), echoOwn, haloOwn, p.grain.echo, p.grain.halo, p.shimmerWidth };
        if (roomAt_[0] < 0.0f) snapRooms();
        sendWet();
        distBase_[0] = ownOrMid (p.distLow, p.dist); distBase_[1] = p.dist; distBase_[2] = ownOrMid (p.distHigh, p.dist);
        envelopes_.setParams (p.env);
        TextureParams bed = p.texture;
        // The texture envelope can bring in a bed that is set off: from -60 dB, faded in with it.
        texLifted_ = ! (bed.levelDb > -60.5f) && (p.env.texture.amount != 0.0f || envelopes_.armed (3));
        if (texLifted_) bed.levelDb = -60.0f;
        bed.lowMid = p.lowMidHz;
        bed.midHigh = p.midHighHz;
        texture_.setParams (bed);
        granular_.setParams (p.grain);
        {
            const SubterraneanParams s = p.below.settings();
            below_.setParams (s);
            scoop_.set (p.below.scoop);
            // What Scoop has learned is of the stage as it was.
            const std::array<float, 5> at { s.amount, std::log2 (std::max (1.0f, s.cutoff)), s.reso, s.ring, std::log2 (std::max (1.0f, s.ringHz)) };
            float off = 0.0f;
            for (std::size_t k = 0; k < at.size(); ++k) off = std::max (off, std::fabs (at[k] - scoopAt_[k]));
            if (p.below.place != scoopPlace_) { scoopPlace_ = p.below.place; scoopAt_ = at; scoop_.forget(); }
            else if (off > 0.02f) { scoopAt_ = at; scoop_.loosen(); }
        }
        shaper_.setParams (p.shaper);
        shaper_.setCeiling (p.ceiling);
        decorr_.setHaasMs (p.haasMs);
        guard_.setBassMono (p.bassMonoHz, p.bassMonoAmount);
        guard_.setGuardMode (p.guard);
        guard_.setCeiling (p.ceiling);
    }

    // Where the song is, for the auto-pan. Call before setParams, every block.
    void setTransport (double songQuarters, double bpm, bool playing) noexcept
    {
        song_ = songQuarters;
        bpm_ = bpm;
        playing_ = playing;
    }

    // Jump every ramp to its target. For start-up and tests, not mid-playback.
    // A MIDI note for the field envelopes, taken at the next sample (D-95). The host splits its
    // block at each note so that it lands where it was played.
    void noteOn() noexcept  { envelopes_.noteOn(); }
    void noteOff() noexcept { envelopes_.noteOff(); }

    // Where one of the four envelopes is: its height, which line it is on (0 at rest) and how far along it.
    const ShapeRunner& shape (int n) const noexcept { return shapes_[std::clamp (n, 0, Params::kAssigned - 1)]; }

    // For the tests.
    const FieldEnvelopes& envelopes() const noexcept { return envelopes_; }
    const Texture& texture() const noexcept { return texture_; }

    void snapSmoothers()
    {
        decorr_.snapHaas();
        guard_.snapBassMono();
        for (auto* s : { &splitL_, &splitR_, &splitD_ })
            s->snap();
        snapSplit();
        for (auto* d : { &dist_, &distLow_, &distMid_, &distHigh_ })
            d->snap();
        snapRooms();
        sendWet();
        wet_.snap();
        shaper_.snap();
        texture_.snap();
        granular_.snap();
        envelopes_.snap();
        below_.snap();
        ease_.snap (below_.heard());
        bright_.snap();
        eq_.reset();
        eqEase_.reset();
        lfo_.snap();
        snapGains();
        sKeep_.snap (params_.keepGain);
        sGrainRoom_.snap (sGrainRoom_.target());
    }

    void snapRooms() noexcept
    {
        roomAt_ = { wetSet_.space.a.size, wetSet_.space.b.size };
    }

    void sendWet() noexcept
    {
        WetParams w = wetSet_;
        w.space.a.size = roomAt_[0];
        w.space.b.size = roomAt_[1];
        wet_.setParams (w);
    }

    void glideRooms (std::size_t n) noexcept
    {
        const float step = float (double (n) / (double (kRoomGlideSeconds) * sampleRate_));
        const float want[2] { wetSet_.space.a.size, wetSet_.space.b.size };
        bool moved = false;
        for (int k = 0; k < 2; ++k)
        {
            float& at = roomAt_[std::size_t (k)];
            if (at == want[k] || ! isFinite (want[k])) continue;
            at = std::fabs (want[k] - at) <= step ? want[k] : at + (want[k] > at ? step : -step);
            moved = true;
        }
        if (moved) sendWet();
    }

    void snapGains()
    {
        sWidth_.snap (params_.width);   sDecorr_.snap (decorrAmount());
        sSep_.snap (separation());
        sPan_.snap (params_.pan);
        sPanLow_.snap (ownOrMid (params_.panLow, params_.pan));
        sPanHigh_.snap (ownOrMid (params_.panHigh, params_.pan));
        sDepth_.snap (params_.depth);
        sDepthLow_.snap (ownOrMid (params_.depthLow, params_.depth));
        sDepthHigh_.snap (ownOrMid (params_.depthHigh, params_.depth));
        sWidthLow_.snap (ownOrMid (params_.widthLow, params_.width));
        sWidthHigh_.snap (ownOrMid (params_.widthHigh, params_.width));
        sDecorrLow_.snap (bandDecorr (params_.decorrLow));
        sDecorrHigh_.snap (bandDecorr (params_.decorrHigh));
        sSoloLow_.snap (heard (Solo::Low));
        sSoloMid_.snap (heard (Solo::Mid));
        sSoloHigh_.snap (heard (Solo::High));
        sTrimIn_.snap (params_.trimIn); sTrimOut_.snap (params_.trimOut);
        sMix_.snap (params_.mix);
        sPlace_.snap (params_.placeGain);
        // Where nothing is processed nothing is turned up: from here it rises with below (D-87).
        // Not in settled(): resting at 1 under a target, it would keep Land from arming below.
        sKeep_.snap (1.0f);
    }

    // With an envelope on a knob, in steps: the knobs are moved every 32 samples, wherever the host cuts its
    // blocks, and each then glides over its own 20 ms. With none, whole, as it always was.
    void process (float* left, float* right, std::size_t numSamples) PX_NONBLOCKING
    {
        for (std::size_t at = 0; at < numSamples;)
        {
            if (assigns_ && sinceMoved_ >= kMoveEvery) { applyMoved(); sinceMoved_ = 0; }
            const std::size_t n = assigns_ ? std::min (numSamples - at, std::size_t (kMoveEvery - sinceMoved_)) : numSamples - at;
            run (left + at, right + at, n);
            at += n;
            if (assigns_) sinceMoved_ += int (n);
            // The song goes on with it, or the auto-pan would be put back to the block's start by each step (and by each
            // MIDI note, which cuts the block too).
            if (playing_) song_ += double (n) * bpm_ / (60.0 * sampleRate_);
        }
    }

private:
    // One sample of the envelopes on the sound as it comes in: the fields', and the four for any knob, which start and
    // are held with them.
    FieldEnvelopes::Out envelopesNext (float l, float r) noexcept
    {
        const auto out = envelopes_.process (l, r);
        if (envelopes_.hits() != started_) { started_ = envelopes_.hits(); for (auto& s : shapes_) s.start(); }
        if (wasOpen_ && ! envelopes_.open()) for (auto& s : shapes_) s.letGo();
        wasOpen_ = envelopes_.open();
        for (auto& s : shapes_) (void) s.next();
        return out;
    }

    void run (float* left, float* right, std::size_t numSamples) PX_NONBLOCKING
    {
        glideRooms (numSamples);
        const bool land = params_.isLand()
                        && params_.guard == GuardMode::Off
                        && params_.bassMonoHz <= 0.0f
                        && guard_.bassMonoIdle()
                        && settled()
                        && ! splitting()
                        && dist_.settled()
                        && ! wet_.running()
                        && ! shaper_.shaping()
                        && ! texture_.active()
                        && ! granular_.active()
                        && ! envelopes_.armed()
                        && ! bright_.active()
                        && ! eq_.active() && eqEase_.settled();
        EqTap* const tap = tap_ != nullptr && tap_->wanted (int (numSamples)) ? tap_ : nullptr;

        // A sound over the ceiling passes at Land and may not below. So that the one does not step
        // to the other, it is eased down before what is below begins, and up again after it.
        const bool arming = land && below_.waiting() && ! ease_.full();
        const bool inert = land && (arming || ! below_.heard());

        if (inert)
        {
            if (scooped_) { scoop_.reset(); scooped_ = false; }
            snapGains();
            dist_.reset();

            // Bit-exact pass-through, except that a bad number never reaches
            // the host even on the path that does nothing else.
            for (std::size_t i = 0; i < numSamples; ++i)
            {
                if (!px::isFinite (left[i]))  left[i]  = 0.0f;
                if (!px::isFinite (right[i])) right[i] = 0.0f;
                if (tap != nullptr) tap->put (left[i], right[i], left[i], right[i]);

                // Kept fed, so switching on never replays what was in its
                // memory when it was switched off. The result is not used.
                if (arming || ! ease_.settled()) ease_.process (left[i], right[i], params_.ceiling, arming);
                if (! arming && below_.active()) (void) below_.process ({ left[i], right[i] });
                (void) decorr_.process (encode (px::finiteOrZero (left[i]), px::finiteOrZero (right[i])).mid);
                // The cloud's buffer too, so that turned up it plays the sound of now, not of before.
                (void) granular_.process (left[i], right[i]);
                (void) envelopesNext (left[i], right[i]);     // its light still blinks
            }
            eqHeld_ = 1.0f;
            return;
        }

        const bool wantSplit = params_.splits();
        lfo_.syncTo (song_, playing_);

        // The bands' own distances stand still while nothing is split.
        if (wantSplit && ! splitting()) resetDistances();
        const bool far = params_.usesRoom() || ! distancesSettled() || envelopes_.armed (2);
        const bool moved = envelopes_.armed();
        // The cloud sent to the room (D-94): the room runs for it too, while there is a cloud to send.
        const bool cloudToRoom = granular_.active() && (sGrainRoom_.target() != 0.0f || sGrainRoom_.current() != 0.0f);
        // And to the delay and the shimmer by itself (D-190).
        const bool cloudToWet = granular_.active() && wet_.grains();
        if (! far)
        {
            dist_.reset();
            resetDistances();
        }

        for (std::size_t i = 0; i < numSamples; ++i)
        {
            // Checked on the way in: a NaN that reached a filter would stay there.
            float dryL = px::finiteOrZero (left[i]);
            float dryR = px::finiteOrZero (right[i]);
            const float inL = dryL, inR = dryR;
            const float tin = sTrimIn_.next();
            float l = dryL * tin, r = dryR * tin;
            // The field envelopes, from the sound as it comes in (D-95).
            // With every Amount at 0 each is exactly 0, and nothing is moved; it still listens, so
            // its light blinks while the sensitivity is set.
            const FieldEnvelopes::Out mod = envelopesNext (inL, inR);
            // Distance is far work to work out: every 32 samples, under its own 20 ms glide.
            if (moved && (i & 31) == 0 && envelopes_.armed (2))
            {
                const float dl = std::clamp (distBase_[0] + mod.distance, 0.0f, 1.0f);
                const float dm = std::clamp (distBase_[1] + mod.distance, 0.0f, 1.0f);
                const float dh = std::clamp (distBase_[2] + mod.distance, 0.0f, 1.0f);
                dist_.setDistance (dm); distMid_.setDistance (dm); distLow_.setDistance (dl); distHigh_.setDistance (dh);
            }
            // Read from the dry as it comes in: the shaper's gain on the direct sound, and the duck's on the wet.
            const Shaper::Gains shaped = shaper_.active() ? shaper_.process (dryL, dryR) : Shaper::Gains {};

            MS ms = encode (l, r);
            const float d = decorr_.process (ms.mid);
            float width = sWidth_.next();
            const float sep = sSep_.next(), decorr = sDecorr_.next();
            float widthLow = sWidthLow_.next(), widthHigh = sWidthHigh_.next();
            if (mod.width != 0.0f)
            {
                width = std::clamp (width + mod.width, 0.0f, 2.0f);
                widthLow = std::clamp (widthLow + mod.width, 0.0f, 2.0f);
                widthHigh = std::clamp (widthHigh + mod.width, 0.0f, 2.0f);
            }
            const float decorrLow = sDecorrLow_.next(), decorrHigh = sDecorrHigh_.next();
            const float soloLow = sSoloLow_.next(), soloMid = sSoloMid_.next(), soloHigh = sSoloHigh_.next();
            const float sweep = lfo_.next();
            sweep_ = sweep;
            const float pan     = std::clamp (position (sPan_,     sDepth_,     sweep) + mod.position, -1.0f, 1.0f);
            const float panLow  = std::clamp (position (sPanLow_,  sDepthLow_,  sweep) + mod.position, -1.0f, 1.0f);
            const float panHigh = std::clamp (position (sPanHigh_, sDepthHigh_, sweep) + mod.position, -1.0f, 1.0f);
            ms.side = exp_.side (ms.mid, ms.side, d, width, sep, decorr);
            ms = panned (ms, pan);
            decode (ms, l, r);
            StereoFrame sent;
            // The sound itself, for the delay and the shimmer on their own (D-182): as panned and as wide
            // as it is, before its distance.
            const bool straight = wet_.straight();
            StereoFrame sound { l, r };
            if (far) dist_.process (l, r, sent);

            if (wantSplit || splitting())
            {
                // The decorrelator is linear, so splitting its output is the
                // same as decorrelating each band, for a third of the work.
                auto bl = splitL_.process (dryL), br = splitR_.process (dryR), bd = splitD_.process (d);

                // Before anything else, so that the dry is soloed with the wet
                // and Dry/Wet means the same as it does with every band on.
                if (soloLow != 1.0f || soloMid != 1.0f || soloHigh != 1.0f)
                {
                    for (auto* b : { &bl, &br, &bd })
                    {
                        b->low *= soloLow; b->mid *= soloMid; b->high *= soloHigh;
                    }
                }

                MS lo = encode (bl.low * tin, br.low * tin);
                MS mi = encode (bl.mid * tin, br.mid * tin);
                MS hi = encode (bl.high * tin, br.high * tin);
                lo.side = exp_.bandSide (lo.side, bd.low,  widthLow,  sep, decorrLow);
                mi.side = exp_.bandSide (mi.side, bd.mid,  width,     sep, decorr);
                hi.side = exp_.bandSide (hi.side, bd.high, widthHigh, sep, decorrHigh);
                lo = panned (lo, panLow);
                mi = panned (mi, pan);
                hi = panned (hi, panHigh);
                float sl, sr;
                StereoFrame bandSent, bandSound;
                if (straight) decode ({ lo.mid + mi.mid + hi.mid, lo.side + mi.side + hi.side }, bandSound.left, bandSound.right);
                if (far)
                {
                    StereoFrame a, b, c;
                    decode (lo, a.left, a.right);
                    decode (mi, b.left, b.right);
                    decode (hi, c.left, c.right);
                    distLow_.process (a.left, a.right, bandSent);
                    distMid_.process (b.left, b.right, bandSent);
                    distHigh_.process (c.left, c.right, bandSent);
                    sl = a.left + b.left + c.left;
                    sr = a.right + b.right + c.right;
                }
                else
                    decode ({ lo.mid + mi.mid + hi.mid, lo.side + mi.side + hi.side }, sl, sr);

                advanceSplit (wantSplit);
                sent.left  += (bandSent.left  - sent.left)  * split_;
                sent.right += (bandSent.right - sent.right) * split_;
                if (straight)
                {
                    sound.left  += (bandSound.left  - sound.left)  * split_;
                    sound.right += (bandSound.right - sound.right) * split_;
                }
                l += (sl - l) * split_;
                r += (sr - r) * split_;
                dryL += (bl.low + bl.mid + bl.high - dryL) * split_;
                dryR += (br.low + br.mid + br.high - dryR) * split_;
            }

            l *= shaped.direct;
            r *= shaped.direct;
            // The granular cloud: a wet bus from the sound as it comes in (D-90), and sent to the
            // room as well, as much as Grain Room says (D-94). Silent, it still keeps the sound.
            const Granular::Out cloud = granular_.process (inL, inR);
            const float toRoom = sGrainRoom_.next();
            if (toRoom != 0.0f)
            {
                sent.left  += cloud.left * toRoom;
                sent.right += cloud.right * toRoom;
                sound.left  += cloud.left * toRoom;
                sound.right += cloud.right * toRoom;
            }
            if (far || cloudToRoom || cloudToWet || straight || wet_.running())
            {
                const StereoFrame wet = wet_.process (sent, far || cloudToRoom, sound, { cloud.left, cloud.right }, cloudToWet);
                l += wet.left * shaped.wet;
                r += wet.right * shaped.wet;
            }
            // The texture field: a wet bus like the rest, so the wet duck acts on it too, and it
            // goes under with them. It follows and ducks to the sound as it comes in (D-84).
            if (texture_.active())
            {
                const Texture::Out bed = texture_.process (inL, inR);
                // Moved by its envelope: 36 dB up at the peak at Amount 100%, down below 0. A bed set
                // off comes in from nothing with it.
                float g = 1.0f;
                if (mod.texture != 0.0f || texLifted_)
                {
                    g = std::exp (kTexReach * mod.texture);
                    if (texLifted_) g *= std::max (0.0f, mod.texture);
                }
                l += bed.left * shaped.wet * g;
                r += bed.right * shaped.wet * g;
            }
            // The cloud itself, the same as the texture field.
            if (granular_.active() || cloud.left != 0.0f || cloud.right != 0.0f)
            {
                l += cloud.left * shaped.wet;
                r += cloud.right * shaped.wet;
            }

            // Everything that is heard goes under, the room with it.
            if (below_.active())
            {
                const StereoFrame over { l, r };
                const StereoFrame under = below_.process (over);
                l = under.left;
                r = under.right;
                // The notes the stage makes far louder than the rest, turned down (D-184): as much of
                // that as there is of the stage, so that at Land there is none of either.
                if (scoop_.active() && below_.heard())
                {
                    const StereoFrame even = scoop_.process (over, under);
                    const float share = below_.presence();
                    l += (even.left - l) * share;
                    r += (even.right - r) * share;
                    scooped_ = true;
                }
                else if (scooped_) { scoop_.reset(); scooped_ = false; }
            }

            // A loud sound is turned down under the ceiling, not cut off at it (D-73).
            // Where Land is next, until it is there: it is let go there, past the guard.
            // Above the Axis, the place is turned down here, where the ceiling has not yet cut it;
            // after it, a loud sound would be cut first and turned down after (D-79).
            const float placed = sPlace_.next();
            if (placed != 1.0f) { l *= placed; r *= placed; }
            // Below, the way down turned back up, to a little under Land (D-87).
            const float kept = sKeep_.next();
            if (kept != 1.0f) { l *= kept; r *= kept; }
            // And where the shaper turns the hits up (D-81).
            const bool easing = below_.heard() || params_.lift > 0.0f || params_.shaper.attack > 0.0f || params_.shaper.sustain > 0.0f;
            if (easing || ! ease_.settled()) ease_.process (l, r, params_.ceiling, land || easing);

            // Brightness (D-110), before the guard, so that what it turns up is held like the rest.
            bright_.process (l, r);
            guard_.process (l, r);

            const float tout = sTrimOut_.next(), mix = sMix_.next();
            l = dryL + (l * tout - dryL) * mix;
            r = dryR + (r * tout - dryR) * mix;
            // The EQ, last of all but the ceiling (D-197). What it turns up is eased under that, not cut off at it.
            const float toEqL = l, toEqR = r;
            eq_.process (l, r);
            const bool eqOn = eq_.active();
            const float made = eqOn ? std::max (std::fabs (l), std::fabs (r)) : 0.0f;
            if (eqOn || ! eqEase_.settled()) eqEase_.process (l, r, params_.ceiling, eqOn);
            guard_.limit (l, r);        // the trim and the mix come after the guard
            const float share = made > 0.1f ? std::max (std::fabs (l), std::fabs (r)) / made : 1.0f;
            eqHeld_ = share < eqHeld_ ? share : eqHeld_ + (1.0f - eqHeld_) * heldBack_;
            if (tap != nullptr) tap->put (toEqL, toEqR, l, r);

            left[i] = l; right[i] = r;
        }
    }

public:
    // What the host is told. Everything so far is zero-latency; the binaural
    // renderer (Phase 4) will change this, and the standard set checks it.
    static constexpr int latencySamples() noexcept { return 0; }

    const Guard& guard() const noexcept { return guard_; }

    // For the window: how far the ceiling is turning down what the EQ makes, 1 not at all; and where the sound before
    // and after the EQ is kept to be drawn (null: nowhere). Set before playing.
    float eqHeld() const noexcept { return eqHeld_; }
    void setEqTap (EqTap* t) noexcept { tap_ = t; }

    // What Scoop turns down now, for a display.
    const Scoop& scoop() const noexcept { return scoop_; }

    // The auto-pan's last value, -1 to +1, for a display.
    float sweep() const noexcept { return sweep_; }
    double sampleRate() const { return sampleRate_; }
    float roomSize (int side) const noexcept { return roomAt_[side ? 1u : 0u]; }

    // How fast a room's size moves: all the way, 0 to 1, in this many seconds. A change of size
    // re-tunes the room in a crossfade; one big step, or one every block as the Axis moves,
    // is heard as a stutter in the tail (D-85). Small steps, one after another, are not.
    static constexpr float kRoomGlideSeconds = 6.0f;


private:
    // The mode, as smoothable amounts: only 180 separates, only Ultra adds.
    float separation() const noexcept   { return params_.widthMode == WidthMode::Wide180 ? 1.0f : 0.0f; }
    // Above the Axis it is made in any mode (D-76).
    float decorrAmount() const noexcept { return std::min (1.0f, (params_.widthMode == WidthMode::Ultra ? params_.decorr : 0.0f) + params_.lift); }

    // A band's own setting, or the mid band's when the bands are not separate.
    float ownOrMid (float own, float mid) const noexcept { return params_.perBand ? own : mid; }
    float bandDecorr (float own) const noexcept
    {
        return std::min (1.0f, (params_.widthMode == WidthMode::Ultra ? ownOrMid (own, params_.decorr) : 0.0f) + params_.lift);
    }

    float heard (Solo band) const noexcept { return params_.solo == Solo::Off || params_.solo == band ? 1.0f : 0.0f; }

    // Where a band sits now: its position, moved by the sweep, held to the ends.
    static float position (Smooth& pan, Smooth& depth, float sweep) noexcept
    {
        return std::clamp (pan.next() + depth.next() * sweep, -1.0f, 1.0f);
    }

    // Off is split_ 0 with warm_ at warmLen_. On the way in the filters run
    // unheard while warm_ counts down, then split_ fades up. On the way out
    // split_ fades down and the filters are cleared for next time.
    bool splitting() const noexcept { return split_ > 0.0f || warm_ < warmLen_; }

    void snapSplit() noexcept
    {
        split_ = params_.splits() ? 1.0f : 0.0f;
        warm_ = split_ > 0.0f ? 0 : warmLen_;
    }

    void clearSplit() noexcept
    {
        for (auto* s : { &splitL_, &splitR_, &splitD_ })
            s->reset();
    }

    void resetSplit() noexcept { clearSplit(); snapSplit(); }

    void resetDistances() noexcept
    {
        for (auto* d : { &distLow_, &distMid_, &distHigh_ })
            d->reset();
    }

    bool distancesSettled() const noexcept
    {
        return dist_.settled()
            && (! splitting() || (distLow_.settled() && distMid_.settled() && distHigh_.settled()));
    }

    void advanceSplit (bool want) noexcept
    {
        if (want)
        {
            if (warm_ > 0) --warm_;
            else split_ = std::min (1.0f, split_ + fadeStep_);
            return;
        }
        split_ = std::max (0.0f, split_ - fadeStep_);
        if (split_ == 0.0f)
        {
            clearSplit();
            warm_ = warmLen_;
        }
    }

    // Bypassing mid-ramp would be a click, so pass-through waits for the ramps.
    bool settled() const noexcept
    {
        for (const auto* s : { &sPan_, &sPanLow_, &sPanHigh_, &sDepth_, &sDepthLow_, &sDepthHigh_,
                               &sWidthLow_, &sWidthHigh_, &sDecorrLow_, &sDecorrHigh_,
                               &sSoloLow_, &sSoloMid_, &sSoloHigh_,
                               &sWidth_, &sSep_, &sDecorr_, &sTrimIn_, &sTrimOut_, &sMix_, &sPlace_ })
            if (! s->settled()) return false;
        return true;
    }

    double sampleRate_ = 48000.0;
    Params params_;
    Decorrelator decorr_;
    Expander exp_;
    Guard guard_;
    Ease ease_;
    Bright bright_;
    Eq eq_;
    Ease eqEase_;
    EqTap* tap_ = nullptr;
    float eqHeld_ = 1.0f, heldBack_ = 1.0f;
    BandSplitter splitL_, splitR_, splitD_;
    int warm_ = 1, warmLen_ = 1;
    float split_ = 0.0f, fadeStep_ = 1.0f;
    Distance dist_;                             // the whole signal's, and each band's
    Distance distLow_, distMid_, distHigh_;
    Wet wet_;
    Texture texture_;
    Granular granular_;
    FieldEnvelopes envelopes_;
    static constexpr int kMoveEvery = 32;
    Params asSet_;                              // before the envelopes, while any moves a knob
    ShapeRunner shapes_[Params::kAssigned];
    int started_ = 0, sinceMoved_ = 0;
    bool assigns_ = false, wasOpen_ = false;
    float distBase_[3] {};
    bool texLifted_ = false;
    static constexpr float kTexReach = 36.0f * 0.11512925f;     // 36 dB, as ln 10 / 20 a dB
    // The rooms' sizes as the wet has them, gliding to what is set (D-85).
    WetParams wetSet_ {};
    std::array<float, 2> roomAt_ { -1.0f, -1.0f };
    Subterranean below_;
    Scoop scoop_;
    std::array<float, 5> scoopAt_ {};
    Place scoopPlace_ = Place::Underground;
    bool scooped_ = false;
    Shaper shaper_;
    Lfo lfo_;
    float sweep_ = 0.0f;
    double song_ = 0.0, bpm_ = 120.0;
    bool playing_ = false;
    Smooth sPan_, sPanLow_, sPanHigh_, sDepth_, sDepthLow_, sDepthHigh_;
    Smooth sSoloLow_, sSoloMid_, sSoloHigh_;
    Smooth sWidthLow_, sWidthHigh_, sDecorrLow_, sDecorrHigh_;
    Smooth sWidth_, sSep_, sDecorr_, sTrimIn_, sTrimOut_, sMix_, sPlace_, sKeep_, sGrainRoom_;
};

} // namespace px
