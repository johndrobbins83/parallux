#pragma once

// The knobs an envelope can move (D-191), as the Envelopes page lists them: where each is, its name, the controls it
// is made of (the one shown first), and what has to be up for it to be heard, and to what it is brought when not.

#include "ParamInfo.h"
#include "chain.h"

#include <vector>

namespace px::knobs {

using K = px::Params::Knob;
namespace P = px::param;

struct Entry
{
    K knob;
    const char* page;
    const char* name;
    std::vector<const P::Info*> controls;
    K needs = K::none;
    float to = 0.0f;                    // in that knob's own units, as its dial shows them
};

inline const std::vector<Entry>& all()
{
    static const std::vector<Entry> list {
        { K::axis, "Front panel", "Axis", { &P::axis } }, { K::width, "Front panel", "Width", { &P::macroWidth } }, { K::depth, "Front panel", "Depth", { &P::macroDepth } },
        { K::bright, "Front panel", "Brightness", { &P::bright } }, { K::grains, "Front panel", "Grains", { &P::grainMix } }, { K::mix, "Front panel", "Dry/Wet", { &P::mix } },
        { K::widthLow, "Field", "Width, low band", { &P::widthLow } }, { K::widthMid, "Field", "Width, middle band", { &P::width } }, { K::widthHigh, "Field", "Width, high band", { &P::widthHigh } },
        { K::distLow, "Field", "Distance, low band", { &P::distLow } }, { K::distMid, "Field", "Distance, middle band", { &P::dist } }, { K::distHigh, "Field", "Distance, high band", { &P::distHigh } },
        { K::pan, "Field", "Pan, whole sound", { &P::pan, &P::panLow, &P::panHigh } }, { K::autoPan, "Field", "Auto-pan depth", { &P::depth, &P::depthLow, &P::depthHigh } },
        { K::send, "Room", "Reverb send", { &P::send, &P::sendLow, &P::sendHigh } }, { K::decay, "Room", "Reverb decay", { &P::decayA, &P::decayB }, K::send, 40 },
        { K::damp, "Room", "Reverb damping", { &P::dampA, &P::dampB }, K::send, 40 }, { K::roomWidth, "Room", "Reverb width", { &P::spaceWidth }, K::send, 40 }, { K::roomPan, "Room", "Reverb pan", { &P::spacePan }, K::send, 40 },
        { K::delay, "L C R", "Delay", { &P::echoC, &P::echoL, &P::echoR } }, { K::delayFeedback, "L C R", "Delay feedback", { &P::delayFeedback }, K::delay, 50 },
        { K::delayTone, "L C R", "Delay tone", { &P::delayTone }, K::delay, 50 }, { K::delayWidth, "L C R", "Delay width", { &P::delayWidth }, K::delay, 50 },
        { K::shimmer, "L C R", "Shimmer", { &P::haloC, &P::haloL, &P::haloR } }, { K::shimmerFeedback, "L C R", "Shimmer feedback", { &P::shimFeedback }, K::shimmer, 50 }, { K::shimmerTone, "L C R", "Shimmer tone", { &P::shimTone }, K::shimmer, 50 },
        { K::duck, "L C R", "Duck depth", { &P::duckAmount }, K::send, 50 }, { K::attack, "L C R", "Shaper attack", { &P::transAttack } }, { K::sustain, "L C R", "Shaper sustain", { &P::transSustain } },
        { K::texture, "Texture", "Texture level", { &P::texLevel } }, { K::textureWidth, "Texture", "Texture width", { &P::texWidth }, K::texture, -24 }, { K::texturePan, "Texture", "Texture pan", { &P::texPan }, K::texture, -24 },
        { K::grainSize, "Grains", "Grain size", { &P::grainSize }, K::grains, 60 }, { K::grainDensity, "Grains", "Grain density", { &P::grainDensity }, K::grains, 60 }, { K::grainPitch, "Grains", "Grain pitch", { &P::grainPitch }, K::grains, 60 },
        { K::grainSpread, "Grains", "Grain pitch scatter", { &P::grainSpread }, K::grains, 60 }, { K::grainPosition, "Grains", "Grain reach back", { &P::grainPosition }, K::grains, 60 }, { K::grainPan, "Grains", "Grain pan scatter", { &P::grainPan }, K::grains, 60 },
        { K::grainRoom, "Grains", "Grains to the reverb", { &P::grainRoom }, K::grains, 60 }, { K::grainDelay, "Grains", "Grains to the delay", { &P::grainDelay }, K::grains, 60 }, { K::grainShimmer, "Grains", "Grains to the shimmer", { &P::grainShimmer }, K::grains, 60 },
        { K::below, "Below", "Below amount", { &P::belowAmount } }, { K::belowCutoff, "Below", "Below cutoff", { &P::belowCutoff }, K::below, 70 }, { K::belowReso, "Below", "Below resonance", { &P::belowReso }, K::below, 70 },
        { K::belowWeight, "Below", "Below weight", { &P::belowWeight }, K::below, 70 }, { K::belowNarrow, "Below", "Below narrow", { &P::belowNarrow }, K::below, 70 }, { K::belowWarble, "Below", "Below warble", { &P::belowWarble }, K::below, 70 },
        { K::belowSmear, "Below", "Below smear", { &P::belowSmear }, K::below, 70 }, { K::belowRoom, "Below", "Below room", { &P::belowRoom }, K::below, 70 }, { K::belowDrive, "Below", "Below drive", { &P::belowDrive }, K::below, 70 } };
    return list;
}

inline const Entry* find (K k)
{
    for (const auto& e : all()) if (e.knob == k) return &e;
    return nullptr;
}

} // namespace px::knobs
