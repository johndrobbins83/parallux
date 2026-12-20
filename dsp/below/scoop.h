// Scoop (D-183, D-184). The below stage makes some
// notes much louder than the ones beside them: its smear, its sealed room and its ring line up at a few
// pitches (a C#4 comes out of Deep Sea 12 dB over its neighbours). This finds those and turns them down.
//
// It listens to what goes into the stage and what comes out, a semitone at a time, so a bell's own
// note, loud going in as well, is left alone: only what the stage adds counts. What it learns of a pitch
// it keeps, since the stage does the same to it each time. Then up to eight narrow dips, only ever
// down, no delay. At amount 0 it is the sound, to the bit.
#pragma once
#include "above/distance.h"
#include "engine/finite.h"
#include "engine/realtime.h"
#include <algorithm>
#include <array>
#include <cmath>

namespace px {

class Scoop
{
public:
    static constexpr int kBands = 60, kDips = 8;        // A1 (55 Hz) up, a semitone each
    static constexpr float kDeepest = 6.0f;             // dB
    static constexpr double kQ = 8.0;                   // about two semitones wide

    void prepare (double sampleRate) noexcept
    {
        sr_ = sampleRate;
        every_ = std::max (1, int (sampleRate / 6000.0));
        const double slow = sampleRate / every_;
        for (int k = 0; k < kBands; ++k)
        {
            const double f = hz (k), wide = std::max (5.0, 0.05 * f), keep = std::exp (-3.14159265 * wide / slow);
            turnR_[k] = float (keep * std::cos (6.283185307 * f / slow));
            turnI_[k] = float (keep * std::sin (6.283185307 * f / slow));
            scale_[k] = float ((1.0 - keep) * (1.0 - keep));
        }
        smooth_ = float (1.0 - std::exp (-1.0 / (0.08 * slow)));
        reset();
    }

    void reset() noexcept
    {
        for (auto& e : ear_) e = {};
        for (auto& s : sum_) s = 0.0f;
        for (int k = 0; k < kBands; ++k) { learned_[k] = 0.0f; sure_[k] = 0.0f; }
        for (auto& d : dips_) d = {};
        count_ = look_ = 0;
        whole_ = 0.0f;
        was_ = shown_ = {};
    }

    // 0 to 1: the share of each peak taken out, and of kDeepest, the most that is (John, D-184).
    void set (float amount) noexcept { if (isFinite (amount)) amount_ = std::clamp (amount, 0.0f, 1.0f); }

    // The stage was moved: what is known of it is less sure, so that it is learned again quickly.
    void loosen() noexcept { for (auto& s : sure_) s = std::min (s, 0.5f); }

    // Another place: nothing is known of it.
    void forget() noexcept
    {
        learned_ = sure_ = was_ = shown_ = {};
        whole_ = 0.0f;
    }

    // Whether it has anything to do. Not, it need not be run: it starts from nothing (reset()).
    bool active() const noexcept
    {
        if (amount_ > 0.0f) return true;
        for (const auto& d : dips_) if (d.band >= 0 && (d.db > 0.001f || d.cut > 0.0f)) return true;
        return false;
    }

    // in: what went into the stage; out: what came out of it.
    StereoFrame process (const StereoFrame& in, const StereoFrame& out) noexcept PX_NONBLOCKING
    {
        sum_[0] += finiteOrZero (in.left);  sum_[1] += finiteOrZero (in.right);
        sum_[2] += finiteOrZero (out.left); sum_[3] += finiteOrZero (out.right);
        if (++count_ >= every_)
        {
            for (int e = 0; e < 4; ++e) { listen (ear_[e], sum_[e] / float (every_)); sum_[e] = 0.0f; }
            count_ = 0;
            if (++look_ >= 60) { look_ = 0; learn(); }      // a hundred times a second
        }
        StereoFrame y = out;
        for (auto& d : dips_) if (d.db > 0.001f || d.want > 0.0f || d.cut > 0.0f) d.run (y);
        return y;
    }

    // For the picture: how far each semitone is turned down now, dB.
    float down (int k) const noexcept { float v = 0.0f; for (const auto& d : dips_) if (d.band == k) v += d.db; return v; }
    struct Shown { int band = -1; float db = 0.0f; };
    Shown dip (int n) const noexcept { const auto& d = dips_[std::size_t (n)]; return { d.db > 0.3f ? d.band : -1, d.db }; }
    static double hz (int k) noexcept { return 55.0 * std::pow (2.0, k / 12.0); }

private:
    struct Ear { std::array<float, kBands> ar {}, ai {}, br {}, bi {}, power {}; };

    void listen (Ear& e, float x) noexcept
    {
        x += 1.0e-18f;      // so that what dies away never becomes a denormal
        for (int k = 0; k < kBands; ++k)
        {
            const float ar = turnR_[k] * e.ar[k] - turnI_[k] * e.ai[k] + x, ai = turnR_[k] * e.ai[k] + turnI_[k] * e.ar[k];
            const float br = turnR_[k] * e.br[k] - turnI_[k] * e.bi[k] + ar, bi = turnR_[k] * e.bi[k] + turnI_[k] * e.br[k] + ai;
            e.ar[k] = ar; e.ai[k] = ai; e.br[k] = br; e.bi[k] = bi;
            const float a = (br * br + bi * bi) * scale_[k] * scale_[k];
            e.power[k] += (a - e.power[k]) * smooth_ + 1.0e-24f;
        }
    }

    void learn() noexcept
    {
        std::array<float, kBands> in;
        float most = 0.0f;
        for (int k = 0; k < kBands; ++k) { in[k] = ear_[0].power[k] + ear_[1].power[k]; most = std::max (most, in[k]); }
        // Where a note is going in now: not while it dies away, as the stage rings on after it.
        for (int k = 1; k + 1 < kBands; ++k)
        {
            const bool held = in[k] > 0.7f * was_[k];
            if (held && in[k] > 1.0e-9f && in[k] > 0.002f * most && in[k] >= in[k - 1] && in[k] >= in[k + 1])
            {
                const float by = 10.0f * std::log10 ((ear_[2].power[k] + ear_[3].power[k]) / in[k] + 1.0e-6f);
                const float step = std::max (0.005f, 0.3f * (1.0f - sure_[k]));
                learned_[k] += (by - learned_[k]) * step;
                sure_[k] = std::min (1.0f, sure_[k] + 0.04f);
            }
            was_[k] = std::max (in[k], was_[k] * 0.97f);
        }
        // How loud the stage is as a whole: the middle one of the notes that still come through it, those
        // within 20 dB of the loudest, since the low-pass has taken the others away. Until three are
        // known, no change.
        std::array<float, kBands> all;
        int known = 0;
        float loudest = -100.0f;
        for (int k = 0; k < kBands; ++k) if (sure_[k] > 0.3f) loudest = std::max (loudest, learned_[k]);
        for (int k = 0; k < kBands; ++k) if (sure_[k] > 0.3f && learned_[k] > loudest - 20.0f) all[std::size_t (known++)] = learned_[k];
        float whole = 0.0f;
        if (known >= 3)
        {
            std::nth_element (all.begin(), all.begin() + known / 2, all.begin() + known);
            whole = std::min (3.0f, all[std::size_t (known / 2)]);
        }
        whole_ += (whole - whole_) * 0.02f;
        // Over what is learned of its neighbours, or, where nothing is yet, of the whole.
        std::array<float, kBands> over {};
        for (int k = 0; k < kBands; ++k)
        {
            if (sure_[k] < 0.3f || learned_[k] < whole_ - 8.0f) continue;
            std::array<float, 15> near;
            int n = 0;
            for (int j = std::max (0, k - 7); j <= std::min (kBands - 1, k + 7); ++j) if (j != k) near[std::size_t (n++)] = sure_[j] > 0.3f ? learned_[j] : whole_;
            std::nth_element (near.begin(), near.begin() + n / 2, near.begin() + n);
            over[k] = std::max (0.0f, learned_[k] - std::clamp (near[std::size_t (n / 2)], whole_ - 6.0f, whole_ + 1.0f) - 1.5f) * sure_[k];
        }
        for (int k = 0; k < kBands; ++k)        // the taller of two beside each other
            if ((k > 0 && over[k - 1] > over[k]) || (k + 1 < kBands && over[k + 1] >= over[k] && over[k] > 0.0f)) shown_[k] = 0.0f;
            else shown_[k] = over[k];
        for (auto& d : dips_) d.want = d.band >= 0 ? wanted (d.band) : 0.0f;
        for (int n = 0; n < kDips; ++n)
        {
            int best = -1;
            for (int k = 0; k < kBands; ++k)
            {
                bool taken = false;
                for (const auto& d : dips_) taken = taken || d.band == k;
                if (! taken && shown_[k] > 0.5f && (best < 0 || shown_[k] > shown_[best])) best = k;
            }
            if (best < 0 || amount_ <= 0.0f) break;
            // A dip moves only once it is flat; the least wanted gives way to one wanted more.
            Dip* free = nullptr;
            for (auto& d : dips_) if (d.band < 0 || (d.want <= 0.0f && d.db < 0.02f)) free = &d;
            if (free == nullptr)
            {
                Dip* least = &dips_[0];
                for (auto& d : dips_) if (d.want < least->want) least = &d;
                if (least->want < wanted (best) - 1.0f) least->want = 0.0f;
                break;
            }
            *free = {};
            free->band = best;
            free->want = wanted (best);
        }
        for (auto& d : dips_)
        {
            d.db += (d.want - d.db) * (d.want > d.db ? 0.12f : 0.03f);     // 80 ms down, 300 back
            if (d.want <= 0.0f && d.db < 0.001f) d.db = 0.0f;
            d.aim (sr_);
        }
    }

    float wanted (int k) const noexcept { return amount_ * std::min (shown_[k], kDeepest); }

    // A peaking cut whose coefficients glide to the next hundredth of a second.
    struct Dip
    {
        int band = -1;
        float want = 0.0f, db = 0.0f, k = 0.0f, g = 0.0f, cut = 0.0f, to = 0.0f, glide = 0.0f;
        float s[2][2] {};
        void aim (double sr) noexcept
        {
            if (band < 0) return;
            g = float (std::tan (3.14159265358979 * hz (band) / sr));
            k = float (1.0 / kQ);
            to = 1.0f - std::pow (10.0f, -db / 20.0f);      // the share of the band taken out
            glide = float (1.0 / (0.01 * sr));
        }
        static float tiny (float v) noexcept { return std::fabs (v) < 1.0e-20f ? 0.0f : v; }
        void run (StereoFrame& y) noexcept
        {
            cut += std::clamp (to - cut, -glide, glide);
            float* v[2] { &y.left, &y.right };
            for (int c = 0; c < 2; ++c)
            {
                // The band itself, 1 at its middle, from a state-variable filter; and that much less of it.
                const float bp = (s[c][0] + g * (*v[c] - s[c][1])) / (1.0f + g * (g + k)), lp = s[c][1] + g * bp;
                s[c][0] = tiny (2.0f * bp - s[c][0]);
                s[c][1] = tiny (2.0f * lp - s[c][1]);
                *v[c] -= cut * k * bp;
            }
        }
    };

    double sr_ = 48000.0;
    int every_ = 8, count_ = 0, look_ = 0;
    float whole_ = 0.0f, smooth_ = 0.01f, amount_ = 0.0f;
    std::array<float, kBands> turnR_ {}, turnI_ {}, scale_ {}, learned_ {}, sure_ {}, was_ {}, shown_ {};
    std::array<Ear, 4> ear_ {};
    std::array<float, 4> sum_ {};
    std::array<Dip, kDips> dips_ {};
};

} // namespace px
