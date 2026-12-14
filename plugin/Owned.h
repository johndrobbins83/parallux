#pragma once

// A control taken over (D-165): which parameter each of the core's Params::Own is, and how its
// value reads in the parameter's own units. Owned is saved with the state as a property listing
// their IDs, so the parameters and their IDs stay as they are (session rule 4).

#include "ParamInfo.h"
#include "chain.h"
#include <array>
#include <cstring>

namespace px::owned {

using Own = px::Params::Own;

struct Entry { const px::param::Info* info; Own own; float scale; };    // parameter = field * scale

inline const std::array<Entry, px::Params::kOwnCount>& table()
{
    namespace P = px::param;
    static const std::array<Entry, px::Params::kOwnCount> t { {
        { &P::width, Own::width, 100 }, { &P::widthLow, Own::widthLow, 100 }, { &P::widthHigh, Own::widthHigh, 100 },
        { &P::dist, Own::dist, 100 }, { &P::distLow, Own::distLow, 100 }, { &P::distHigh, Own::distHigh, 100 },
        { &P::send, Own::send, 100 }, { &P::sendLow, Own::sendLow, 100 }, { &P::sendHigh, Own::sendHigh, 100 },
        { &P::sizeA, Own::sizeA, 100 }, { &P::decayA, Own::decayA, 1 }, { &P::dampA, Own::dampA, 1 },
        { &P::sizeB, Own::sizeB, 100 }, { &P::decayB, Own::decayB, 1 }, { &P::dampB, Own::dampB, 1 },
        { &P::echoL, Own::echoL, 100 }, { &P::echoC, Own::echoC, 100 }, { &P::echoR, Own::echoR, 100 },
        { &P::haloL, Own::haloL, 100 }, { &P::haloC, Own::haloC, 100 }, { &P::haloR, Own::haloR, 100 },
        { &P::delayFeedback, Own::feedback, 100 },
        { &P::transAttack, Own::attack, 100 }, { &P::transSustain, Own::sustain, 100 },
        { &P::duckAmount, Own::duck, 100 }, { &P::duckRelease, Own::release, 1 },
        { &P::grainMix, Own::grainMix, 100 }, { &P::grainSize, Own::grainSize, 1 }, { &P::grainDensity, Own::grainDensity, 1 },
        { &P::grainPitch, Own::grainPitch, 1 }, { &P::grainSpread, Own::grainSpread, 100 }, { &P::grainPosition, Own::grainPosition, 100 },
        { &P::grainPan, Own::grainPanSpread, 100 }, { &P::grainReverse, Own::grainReverse, 100 }, { &P::grainTiming, Own::grainTiming, 100 },
        { &P::grainRoom, Own::grainRoom, 100 },
        { &P::belowAmount, Own::belowAmount, 100 }, { &P::belowCutoff, Own::cutoff, 1 }, { &P::belowReso, Own::reso, 100 },
        { &P::belowWeight, Own::weight, 1 }, { &P::belowWeightAt, Own::weightAt, 1 }, { &P::belowNarrow, Own::narrow, 100 },
        { &P::belowRing, Own::ring, 100 }, { &P::belowRingAt, Own::ringAt, 1 }, { &P::belowWarble, Own::warble, 100 },
        { &P::belowWarbleRate, Own::warbleRate, 1 }, { &P::belowSmear, Own::smear, 100 }, { &P::belowRoom, Own::belowRoom, 100 },
        { &P::belowDrive, Own::drive, 100 }, { &P::belowTone, Own::tone, 1 }, { &P::belowPress, Own::press, 100 },
        { &P::belowWide, Own::wide, 100 }, { &P::belowChorus, Own::chorus, 100 }, { &P::belowChorusRate, Own::chorusRate, 1 },
        { &P::belowVast, Own::vast, 100 }, { &P::belowVastTime, Own::vastTime, 1 }, { &P::belowDrift, Own::drift, 100 },
        { &P::belowDriftRate, Own::driftRate, 1 }, { &P::belowSoft, Own::soft, 100 }, { &P::belowLeak, Own::leak, 100 },
        { &P::belowBreathe, Own::breathe, 100 }, { &P::belowBreatheRate, Own::breatheRate, 1 },
        { &P::shimAmount, Own::shimmerAmount, 100 }, { &P::shimFeedback, Own::shimmerFeedback, 100 }, { &P::texLevel, Own::textureLevel, 1 },
    } };
    return t;
}

// What moves a free one: the Axis, the front panel's Shimmer/Texture (D-174), or both.
inline bool byAxis (Own c) noexcept { return c != Own::shimmerAmount && c != Own::shimmerFeedback && c != Own::textureLevel; }
inline bool byShine (Own c) noexcept
{
    return ! byAxis (c) || c == Own::send || c == Own::sendLow || c == Own::sendHigh || c == Own::haloL || c == Own::haloC || c == Own::haloR;
}

inline const Entry* find (const char* id) noexcept
{
    for (const auto& e : table())
        if (std::strcmp (e.info->id, id) == 0) return &e;
    return nullptr;
}

} // namespace px::owned
