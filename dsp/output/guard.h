// The guard stage. Always last, never bypassed, and no module may rely on it to
// stay bounded (session rule 6). Four jobs, in this order:
//
//   bass mono        everything below a cutoff is summed to the centre
//   correlation guard pulls the side back when the mono fold starts cancelling
//   limiter          a ceiling the output cannot pass
//   bad-number guard NaN and infinity are replaced with silence rather than
//                    being handed to the host
#pragma once
#include "engine/onepole.h"
#include "engine/finite.h"
#include "engine/smooth.h"
#include <initializer_list>
#include <cmath>

namespace px {

enum class GuardMode { Off = 0, Soft = 1, Hard = 2 };

class Guard
{
public:
    void prepare (double sampleRate)
    {
        sr_ = sampleRate;
        lpL_.prepare (sampleRate); lpR_.prepare (sampleRate);
        monoAmount_.prepare (sampleRate);
        setBassMono (120.0f);
        // envelopes: ~50 ms of measurement, 10 ms attack, 200 ms release
        measCoeff_ = float (std::exp (-1.0 / (0.050 * sampleRate)));
        atkCoeff_  = float (std::exp (-1.0 / (0.010 * sampleRate)));
        relCoeff_  = float (std::exp (-1.0 / (0.200 * sampleRate)));
        reset();
    }

    void reset()
    {
        lpL_.reset(); lpR_.reset();
        snapBassMono();
        foldEnv_ = refEnv_ = 0.0f; gain_ = 1.0f; peak_ = 0.0f;
        guardActive_ = false; limiting_ = false;
    }

    // Below hz, amount of the side is taken away: 1 all of it, the lows in the middle; 0 none.
    // The amount glides (20 ms), so the Axis can bring it in by steps (D-133); off (hz 0) it
    // glides to nothing at the cutoff it had.
    void setBassMono (float hz, float amount = 1.0f) noexcept
    {
        if (hz > 0.0f) { lpL_.setCutoff (hz); lpR_.setCutoff (hz); }
        monoAmount_.setTarget (hz > 0.0f && isFinite (amount) ? std::fmin (std::fmax (amount, 0.0f), 1.0f) : 0.0f);
        bassMonoOn_ = ! bassMonoIdle();
    }
    // Where it is going, at once: for a start, where there is nothing to glide from.
    void snapBassMono() noexcept { monoAmount_.snap (monoAmount_.target()); bassMonoOn_ = ! bassMonoIdle(); }
    // Off, and nothing left of it to glide out.
    bool bassMonoIdle() const noexcept { return monoAmount_.target() == 0.0f && monoAmount_.settled(); }

    void setGuardMode (GuardMode m) noexcept { guardMode_ = m; }
    void setCeiling (float linear) noexcept  { ceiling_ = linear; }

    void process (float& l, float& r) noexcept
    {
        if (bassMonoOn_)
        {
            const float lowL = lpL_.low (l), lowR = lpR_.low (r);
            const float highL = l - lowL, highR = r - lowR;
            const float lowM = 0.5f * (lowL + lowR), lowS = 0.5f * (lowL - lowR) * (1.0f - monoAmount_.next());
            l = highL + lowM + lowS;
            r = highR + lowM - lowS;
            if (bassMonoIdle()) { monoAmount_.snap (0.0f); bassMonoOn_ = false; }
        }

        if (guardMode_ != GuardMode::Off)
        {
            const float fold = 0.5f * (l + r);
            const float ref  = 0.5f * (std::fabs (l) + std::fabs (r));
            foldEnv_ = fold * fold + (foldEnv_ - fold * fold) * measCoeff_;
            refEnv_  = ref  * ref  + (refEnv_  - ref  * ref)  * measCoeff_;

            float want = 1.0f;
            if (refEnv_ > 1e-9f)
            {
                const float lossDb = 10.0f * std::log10 ((foldEnv_ + 1e-12f) / (refEnv_ + 1e-12f));
                const float allow = (guardMode_ == GuardMode::Soft) ? -3.0f : -1.5f;
                if (lossDb < allow)
                {
                    // Pull the side back by the smallest amount that recovers it.
                    want = std::pow (10.0f, (lossDb - allow) / 40.0f);
                    if (want < 0.25f) want = 0.25f;
                }
            }
            const float c = (want < gain_) ? atkCoeff_ : relCoeff_;
            gain_ = want + (gain_ - want) * c;
            guardActive_ = gain_ < 0.995f;

            const float mid = 0.5f * (l + r), side = 0.5f * (l - r) * gain_;
            l = mid + side; r = mid - side;
        }
        else { gain_ = 1.0f; guardActive_ = false; }

        limiting_ = false;
        for (float* s : { &l, &r })
        {
            if (!px::isFinite (*s)) { *s = 0.0f; continue; }   // bad-number guard
            if (*s >  ceiling_) { *s =  ceiling_; limiting_ = true; }
            if (*s < -ceiling_) { *s = -ceiling_; limiting_ = true; }
        }
        peak_ = std::fmax (std::fabs (l), std::fabs (r));
    }

    // The ceiling alone, for whatever the output trim and the mix did after
    // process(). Changes nothing that is already under it.
    void limit (float& l, float& r) noexcept
    {
        for (float* s : { &l, &r })
        {
            if (!px::isFinite (*s)) { *s = 0.0f; continue; }
            if (*s >  ceiling_) { *s =  ceiling_; limiting_ = true; }
            if (*s < -ceiling_) { *s = -ceiling_; limiting_ = true; }
        }
        peak_ = std::fmax (std::fabs (l), std::fabs (r));
    }

    bool guardActive() const noexcept { return guardActive_; }
    bool limiting()    const noexcept { return limiting_; }
    float sideGain()   const noexcept { return gain_; }

private:
    double sr_ = 48000.0;
    OnePole lpL_, lpR_;
    Smooth monoAmount_;
    bool bassMonoOn_ = true;
    GuardMode guardMode_ = GuardMode::Soft;
    float ceiling_ = 0.9661f;              // -0.3 dBTP
    float measCoeff_ = 0.0f, atkCoeff_ = 0.0f, relCoeff_ = 0.0f;
    float foldEnv_ = 0.0f, refEnv_ = 0.0f, gain_ = 1.0f, peak_ = 0.0f;
    bool guardActive_ = false, limiting_ = false;
};

} // namespace px
