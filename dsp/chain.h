// The chain: the one thing the plugin and the render tool both talk to.
//
// Phases 1 and 2 of the Above half so far: decorrelator, expander, band
// splitter, guard stage. Everything else in the playbook arrives behind this
// same interface.
//
// There are two paths, and they differ only when the bands do. With every band
// set alike nothing is split, and the output is the Phase 1 output bit for bit.
// When one differs, the split path fades in. Its sum is all-passed (D-32), so
// the dry that out.mix blends with is all-passed along with it.
//
// Rules this file exists to enforce (session rules 3 and 7):
//   - no allocation, no locks, no file I/O inside process()
//   - at the defaults the output is bit-for-bit the input
#pragma once

#include "engine/ms.h"
#include "engine/crossover.h"
#include "engine/smooth.h"
#include "engine/finite.h"
#include "engine/realtime.h"
#include "above/decorrelator.h"
#include "above/expander.h"
#include "output/guard.h"

#include <algorithm>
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

    // width and decorr above are the mid band's. With perBand off, the low and
    // high bands follow them.
    bool  perBand    = false;
    float widthLow   = 1.0f, widthHigh  = 1.0f;
    float decorrLow  = 0.0f, decorrHigh = 0.0f;
    float lowMidHz   = 160.0f;  // split.lowMid
    float midHighHz  = 3200.0f; // split.midHigh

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

    // Only a difference that can be heard counts: decorr acts in Ultra alone.
    bool bandsDiffer() const
    {
        return perBand
            && (widthLow != width || widthHigh != width
                || (widthMode == WidthMode::Ultra && (decorrLow != decorr || decorrHigh != decorr)));
    }

    bool isNeutral() const
    {
        return ! bandsDiffer() && axis == 0.0f && mix == 1.0f && trimIn == 1.0f && trimOut == 1.0f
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
        for (auto* s : { &splitL_, &splitR_, &splitD_ })
            s->prepare (sampleRate);
        // Run the filters this long before they are heard, then fade.
        warmLen_ = std::max (1, int (0.050 * sampleRate));
        fadeStep_ = float (1.0 / (0.020 * sampleRate));
        for (auto* s : { &sWidthLow_, &sWidthHigh_, &sDecorrLow_, &sDecorrHigh_ })
            s->prepare (sampleRate, 20.0f);
        for (auto* s : { &sWidth_, &sSep_, &sDecorr_, &sTrimIn_, &sTrimOut_, &sMix_ })
            s->prepare (sampleRate, 20.0f);
        snapSmoothers();
        reset();
    }

    void reset()
    {
        decorr_.reset();
        exp_.reset();
        resetSplit();
        guard_.reset();
    }

    void setParams (const Params& p)
    {
        params_ = p;
        sWidth_.setTarget (p.width);
        sSep_.setTarget (separation());
        sDecorr_.setTarget (decorrAmount());
        sWidthLow_.setTarget (ownOrMid (p.widthLow, p.width));
        sWidthHigh_.setTarget (ownOrMid (p.widthHigh, p.width));
        sDecorrLow_.setTarget (bandDecorr (p.decorrLow));
        sDecorrHigh_.setTarget (bandDecorr (p.decorrHigh));
        for (auto* s : { &splitL_, &splitR_, &splitD_ })
            s->setFrequencies (p.lowMidHz, p.midHighHz);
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
        for (auto* s : { &splitL_, &splitR_, &splitD_ })
            s->snap();
        snapSplit();
        snapGains();
    }

    void snapGains()
    {
        sWidth_.snap (params_.width);   sDecorr_.snap (decorrAmount());
        sSep_.snap (separation());
        sWidthLow_.snap (ownOrMid (params_.widthLow, params_.width));
        sWidthHigh_.snap (ownOrMid (params_.widthHigh, params_.width));
        sDecorrLow_.snap (bandDecorr (params_.decorrLow));
        sDecorrHigh_.snap (bandDecorr (params_.decorrHigh));
        sTrimIn_.snap (params_.trimIn); sTrimOut_.snap (params_.trimOut);
        sMix_.snap (params_.mix);
    }

    void process (float* left, float* right, std::size_t numSamples) PX_NONBLOCKING
    {
        const bool inert = params_.isNeutral()
                        && params_.guard == GuardMode::Off
                        && params_.bassMonoHz <= 0.0f
                        && settled()
                        && ! splitting();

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

        const bool wantSplit = params_.bandsDiffer();

        for (std::size_t i = 0; i < numSamples; ++i)
        {
            // Checked on the way in: a NaN that reached a filter would stay there.
            float dryL = px::finiteOrZero (left[i]);
            float dryR = px::finiteOrZero (right[i]);
            const float tin = sTrimIn_.next();
            float l = dryL * tin, r = dryR * tin;

            MS ms = encode (l, r);
            const float d = decorr_.process (ms.mid);
            const float width = sWidth_.next(), sep = sSep_.next(), decorr = sDecorr_.next();
            const float widthLow = sWidthLow_.next(), widthHigh = sWidthHigh_.next();
            const float decorrLow = sDecorrLow_.next(), decorrHigh = sDecorrHigh_.next();
            ms.side = exp_.side (ms.mid, ms.side, d, width, sep, decorr);
            decode (ms, l, r);

            if (wantSplit || splitting())
            {
                // The decorrelator is linear, so splitting its output is the
                // same as decorrelating each band, for a third of the work.
                const auto bl = splitL_.process (dryL), br = splitR_.process (dryR), bd = splitD_.process (d);

                const MS lo = encode (bl.low, br.low), mi = encode (bl.mid, br.mid), hi = encode (bl.high, br.high);
                MS sum;
                sum.mid  = (lo.mid + mi.mid + hi.mid) * tin;
                sum.side = exp_.bandSide (lo.side * tin, bd.low,  widthLow,  sep, decorrLow)
                         + exp_.bandSide (mi.side * tin, bd.mid,  width,     sep, decorr)
                         + exp_.bandSide (hi.side * tin, bd.high, widthHigh, sep, decorrHigh);
                float sl, sr;
                decode (sum, sl, sr);

                advanceSplit (wantSplit);
                l += (sl - l) * split_;
                r += (sr - r) * split_;
                dryL += (bl.low + bl.mid + bl.high - dryL) * split_;
                dryR += (br.low + br.mid + br.high - dryR) * split_;
            }

            guard_.process (l, r);

            const float tout = sTrimOut_.next(), mix = sMix_.next();
            l = dryL + (l * tout - dryL) * mix;
            r = dryR + (r * tout - dryR) * mix;
            guard_.limit (l, r);        // the trim and the mix come after the guard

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

    // A band's own setting, or the mid band's when the bands are not separate.
    float ownOrMid (float own, float mid) const noexcept { return params_.perBand ? own : mid; }
    float bandDecorr (float own) const noexcept
    {
        return params_.widthMode == WidthMode::Ultra ? ownOrMid (own, params_.decorr) : 0.0f;
    }

    // Off is split_ 0 with warm_ at warmLen_. On the way in the filters run
    // unheard while warm_ counts down, then split_ fades up. On the way out
    // split_ fades down and the filters are cleared for next time.
    bool splitting() const noexcept { return split_ > 0.0f || warm_ < warmLen_; }

    void snapSplit() noexcept
    {
        split_ = params_.bandsDiffer() ? 1.0f : 0.0f;
        warm_ = split_ > 0.0f ? 0 : warmLen_;
    }

    void clearSplit() noexcept
    {
        for (auto* s : { &splitL_, &splitR_, &splitD_ })
            s->reset();
    }

    void resetSplit() noexcept { clearSplit(); snapSplit(); }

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
        for (const auto* s : { &sWidthLow_, &sWidthHigh_, &sDecorrLow_, &sDecorrHigh_,
                               &sWidth_, &sSep_, &sDecorr_, &sTrimIn_, &sTrimOut_, &sMix_ })
            if (! s->settled()) return false;
        return true;
    }

    double sampleRate_ = 48000.0;
    Params params_;
    Decorrelator decorr_;
    Expander exp_;
    Guard guard_;
    BandSplitter splitL_, splitR_, splitD_;
    int warm_ = 1, warmLen_ = 1;
    float split_ = 0.0f, fadeStep_ = 1.0f;
    Smooth sWidthLow_, sWidthHigh_, sDecorrLow_, sDecorrHigh_;
    Smooth sWidth_, sSep_, sDecorr_, sTrimIn_, sTrimOut_, sMix_;
};

} // namespace px
