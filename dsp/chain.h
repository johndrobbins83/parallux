// The chain: the one thing the plugin and the render tool both talk to.
//
// Phase 1 of the Above half: decorrelator, expander, guard stage. Everything
// else in the playbook arrives behind this same interface.
//
// Rules this file exists to enforce (session rules 3 and 7):
//   - no allocation, no locks, no file I/O inside process()
//   - at the defaults the output is bit-for-bit the input
#pragma once

#include "engine/ms.h"
#include "engine/smooth.h"
#include "engine/finite.h"
#include "engine/realtime.h"
#include "above/decorrelator.h"
#include "above/expander.h"
#include "output/guard.h"

#include <cstddef>
#include <cmath>

namespace px {

struct Params
{
    float axis    = 0.0f;       // macro.axis, -1 to +1
    float mix     = 1.0f;       // out.mix
    float trimIn  = 1.0f;       // in.trim, linear
    float trimOut = 1.0f;       // out.trim, linear

    float width   = 1.0f;       // width.<band>, 1.0 = 100%
    float decorr  = 0.0f;       // decorr.<band>, 0-1
    float haasMs  = 0.0f;       // decorr.haas
    WidthMode widthMode = WidthMode::Classic;

    // Both of these default to off, and the Axis curve turns them on as soon
    // as it leaves zero. The playbook asked for bass mono on by default AND for
    // the plugin to null at its defaults, and those two cannot both be true:
    // summing the lows to the centre is a change. The null is the stronger
    // promise - loading the plugin must not alter the track - so protection
    // arrives with the width that needs it. Recorded in DECISIONS.md.
    float bassMonoHz = 0.0f;    // out.bassMono, 0 = off
    GuardMode guard  = GuardMode::Off;
    float ceiling    = 0.9661f; // out.limit, linear

    bool isNeutral() const
    {
        return axis == 0.0f && mix == 1.0f && trimIn == 1.0f && trimOut == 1.0f
            && widthMode != WidthMode::Wide180
            && width == 1.0f && decorr == 0.0f && haasMs == 0.0f;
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
        for (auto* s : { &sWidth_, &sSep_, &sDecorr_, &sTrimIn_, &sTrimOut_, &sMix_ })
            s->prepare (sampleRate, 20.0f);
        snapSmoothers();
        reset();
    }

    void reset()
    {
        decorr_.reset();
        exp_.reset();
        guard_.reset();
    }

    void setParams (const Params& p)
    {
        params_ = p;
        sWidth_.setTarget (p.width);
        sSep_.setTarget (separation());
        sDecorr_.setTarget (decorrAmount());
        sTrimIn_.setTarget (p.trimIn);
        sTrimOut_.setTarget (p.trimOut);
        sMix_.setTarget (p.mix);
        decorr_.setHaasMs (p.haasMs);
        guard_.setBassMono (p.bassMonoHz);
        guard_.setGuardMode (p.guard);
        guard_.setCeiling (p.ceiling);
    }

    // Jump every ramp to its target. For start-up and tests, not mid-playback.
    void snapSmoothers()
    {
        decorr_.snapHaas();
        snapGains();
    }

    void snapGains()
    {
        sWidth_.snap (params_.width);   sDecorr_.snap (decorrAmount());
        sSep_.snap (separation());
        sTrimIn_.snap (params_.trimIn); sTrimOut_.snap (params_.trimOut);
        sMix_.snap (params_.mix);
    }

    void process (float* left, float* right, std::size_t numSamples) PX_NONBLOCKING
    {
        const bool inert = params_.isNeutral()
                        && params_.guard == GuardMode::Off
                        && params_.bassMonoHz <= 0.0f
                        && settled();

        if (inert)
        {
            snapGains();

            // Bit-exact pass-through, except that a bad number never reaches
            // the host even on the path that does nothing else.
            for (std::size_t i = 0; i < numSamples; ++i)
            {
                if (!px::isFinite (left[i]))  left[i]  = 0.0f;
                if (!px::isFinite (right[i])) right[i] = 0.0f;

                // Kept fed, so switching on never replays what was in its
                // memory when it was switched off. The result is not used.
                (void) decorr_.process (encode (px::finiteOrZero (left[i]), px::finiteOrZero (right[i])).mid);
            }
            return;
        }

        for (std::size_t i = 0; i < numSamples; ++i)
        {
            // Checked on the way in: a NaN that reached a filter would stay there.
            const float dryL = px::finiteOrZero (left[i]);
            const float dryR = px::finiteOrZero (right[i]);
            const float tin = sTrimIn_.next();
            float l = dryL * tin, r = dryR * tin;

            MS ms = encode (l, r);
            const float d = decorr_.process (ms.mid);
            ms.side = exp_.side (ms.mid, ms.side, d, sWidth_.next(), sSep_.next(), sDecorr_.next());
            decode (ms, l, r);

            guard_.process (l, r);

            const float tout = sTrimOut_.next(), mix = sMix_.next();
            l = dryL + (l * tout - dryL) * mix;
            r = dryR + (r * tout - dryR) * mix;

            left[i] = l; right[i] = r;
        }
    }

    // What the host is told. Everything so far is zero-latency; the binaural
    // renderer (Phase 4) will change this, and the standard set checks it.
    static constexpr int latencySamples() noexcept { return 0; }

    const Guard& guard() const noexcept { return guard_; }
    double sampleRate() const { return sampleRate_; }

private:
    // The mode, as smoothable amounts: only 180 separates, only Ultra adds.
    float separation() const noexcept   { return params_.widthMode == WidthMode::Wide180 ? 1.0f : 0.0f; }
    float decorrAmount() const noexcept { return params_.widthMode == WidthMode::Ultra ? params_.decorr : 0.0f; }

    // Bypassing mid-ramp would be a click, so pass-through waits for the ramps.
    bool settled() const noexcept
    {
        for (const auto* s : { &sWidth_, &sSep_, &sDecorr_, &sTrimIn_, &sTrimOut_, &sMix_ })
            if (! s->settled()) return false;
        return true;
    }

    double sampleRate_ = 48000.0;
    Params params_;
    Decorrelator decorr_;
    Expander exp_;
    Guard guard_;
    Smooth sWidth_, sSep_, sDecorr_, sTrimIn_, sTrimOut_, sMix_;
};

} // namespace px
