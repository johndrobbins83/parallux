// The output EQ (D-196, D-197): six bands on the finished sound, after the trim and Dry/Wet and before the last ceiling. Low cut, low
// shelf, two bells with bandwidth, high shelf, high cut. Both sides alike, so the mono fold is only EQed, never thinned.
// A band that does nothing is not run at all: flat, it is the sound to the bit. No latency.
//
// Each section is a state-variable filter (Simper's, trapezoidal), which stays bounded while its corner moves. Settings
// glide over 20 ms, worked out every 16 samples counted from its own start, and straight lines between, so the host's
// block size changes nothing.
#pragma once
#include "engine/finite.h"
#include "engine/realtime.h"
#include "engine/smooth.h"
#include <algorithm>
#include <cmath>

namespace px {

struct EqBand
{
    bool on = false;
    float hz = 1000.0f;
    float db = 0.0f;            // shelves and bells
    float octaves = 1.0f;       // bells: the width between the points at half the gain in dB
    int slope = 1;              // cuts: 0, 1, 2 for 12, 24, 48 dB an octave
};

struct EqSettings
{
    enum { LowCut, LowShelf, BellA, BellB, HighShelf, HighCut, kBands };
    bool on = true;
    // Nothing to do: off, or every band off or at 0 dB.
    bool flat() const noexcept
    {
        if (on) for (int b = 0; b < kBands; ++b) if (band[b].on && (b == LowCut || b == HighCut || band[b].db != 0.0f)) return false;
        return true;
    }
    EqBand band[kBands] { { false, 30, 0, 1, 1 }, { true, 100, 0, 1, 1 }, { true, 400, 0, 1, 1 },
                          { true, 2500, 0, 1, 1 }, { true, 8000, 0, 1, 1 }, { false, 18000, 0, 1, 1 } };
};

class Eq
{
public:
    static constexpr int kBands = EqSettings::kBands, kStages = 4, kStep = 16;
    static constexpr float kMostDb = 15.0f, kNarrowest = 0.1f, kWidest = 4.0f, kLowest = 20.0f, kHighest = 20000.0f;

    void prepare (double sampleRate)
    {
        rate_ = sampleRate;
        for (int b = 0; b < kBands; ++b)
        {
            Band& n = band_[b];
            n.kind = b;
            for (Smooth* s : { &n.pitch, &n.db, &n.octaves }) s->prepare (sampleRate / kStep);
            for (auto& s : n.stage) { s.wet.prepare (sampleRate / kStep); s.damp.prepare (sampleRate / kStep); }
        }
        set (EqSettings {});
        reset();
    }

    // Silence inside, and every setting where it is going at once.
    void reset() noexcept
    {
        for (auto& b : band_) { b.snap(); b.clear(); place (b, true); }
        count_ = 0;
    }

    // Bad numbers leave what was there (D-29).
    void set (const EqSettings& s) noexcept
    {
        for (int i = 0; i < kBands; ++i)
        {
            Band& b = band_[i];
            const EqBand& to = s.band[i];
            const bool on = s.on && to.on;
            if (isFinite (to.hz)) b.pitch.setTarget (std::log2 (std::clamp (to.hz, kLowest, kHighest)));
            if (isFinite (to.octaves)) b.octaves.setTarget (std::clamp (to.octaves, kNarrowest, kWidest));
            if (cut (i))
            {
                const int stages = stagesOf (to.slope);
                for (int k = 0; k < kStages; ++k)
                {
                    if (k < stages) b.stage[k].damp.setTarget (damping (stages, k));
                    b.stage[k].wet.setTarget (on && k < stages ? 1.0f : 0.0f);
                }
            }
            else if (! on) b.db.setTarget (0.0f);
            else if (isFinite (to.db)) b.db.setTarget (std::clamp (to.db, -kMostDb, kMostDb));
            // Asleep, it has nothing to glide from.
            if (! b.awake) { b.pitch.snap (b.pitch.target()); b.octaves.snap (b.octaves.target()); for (auto& k : b.stage) k.damp.snap (k.damp.target()); }
            b.moving = b.moving || ! b.settled();
        }
    }

    bool active() const noexcept { for (const auto& b : band_) if (b.awake || b.moving) return true; return false; }

    void process (float& l, float& r) noexcept PX_NONBLOCKING
    {
        if (count_ == 0) for (auto& b : band_) if (b.moving) place (b, false);
        count_ = (count_ + 1) % kStep;
        if (! active()) return;
        float x[2] { l, r };
        for (auto& b : band_)
        {
            if (! b.awake) continue;
            for (int k = 0; k < (cut (b.kind) ? kStages : 1); ++k)
            {
                Stage& s = b.stage[k];
                if (! s.awake) continue;
                if (b.gliding) for (int i = 0; i < kNumbers; ++i) s.now[i] += s.by[i];
                const float g = s.now[G], a1 = 1.0f / (1.0f + g * (g + s.now[K])), a2 = g * a1, a3 = g * a2;
                for (int c = 0; c < 2; ++c)
                {
                    const float v3 = x[c] - s.z2[c], v1 = a1 * s.z1[c] + a2 * v3, v2 = s.z2[c] + a2 * s.z1[c] + a3 * v3;
                    s.z1[c] = 2.0f * v1 - s.z1[c];
                    s.z2[c] = 2.0f * v2 - s.z2[c];
                    x[c] = s.now[M0] * x[c] + s.now[M1] * v1 + s.now[M2] * v2;
                }
            }
        }
        // A bad number must not stay inside for good.
        if (! isFinite (x[0]) || ! isFinite (x[1])) { for (auto& b : band_) b.clear(); x[0] = x[1] = 0.0f; }
        l = x[0]; r = x[1];
    }

    // How long it goes on ringing, down to -120 dB, after the sound stops: a narrow bell low down is the longest.
    static double ringSeconds (const EqSettings& s) noexcept
    {
        double longest = 0.0;
        for (int b = 0; s.on && b < kBands; ++b)
        {
            const EqBand& n = s.band[b];
            if (! n.on || (! cut (b) && n.db == 0.0f)) continue;
            for (int k = 0; k < (cut (b) ? stagesOf (n.slope) : 1); ++k)
            {
                float c[kNumbers];
                numbers (b, std::log2 (std::clamp (n.hz, kLowest, kHighest)), std::clamp (n.db, -kMostDb, kMostDb), std::clamp (n.octaves, kNarrowest, kWidest), damping (cut (b) ? stagesOf (n.slope) : 1, k), 1.0f, 192000.0, c);
                // The slower of the poles of 1 / (s^2 + k s + 1), at its corner; a little over ln 10^6, for a sum of two starts higher.
                const double half = 0.5 * double (c[K]), slow = half > 1.0 ? half - std::sqrt (half * half - 1.0) : half;
                longest = std::max (longest, 14.6 / (slow * std::atan (double (c[G])) * 2.0 * 192000.0));
            }
        }
        return longest;
    }

    // What a band, or all of them, do to a steady tone, in dB: from the numbers the sound is made with, so a drawn curve
    // is what is heard, the top of it as the sample rate bends it.
    static float responseDb (const EqSettings& s, int b, float hz, double sampleRate) noexcept
    {
        const EqBand& n = s.band[b];
        if (! s.on || ! n.on || (! cut (b) && n.db == 0.0f)) return 0.0f;
        const int stages = cut (b) ? stagesOf (n.slope) : 1;
        double db = 0.0;
        for (int k = 0; k < stages; ++k)
        {
            float c[kNumbers];
            numbers (b, std::log2 (std::clamp (n.hz, kLowest, kHighest)), std::clamp (n.db, -kMostDb, kMostDb), std::clamp (n.octaves, kNarrowest, kWidest), damping (stages, k), 1.0f, sampleRate, c);
            const double w = std::tan (kPi * std::min (double (hz), 0.4999 * sampleRate) / sampleRate) / double (c[G]);
            // m0 + (m1 s + m2) / (s^2 + k s + 1), at s = jw
            const double re = 1.0 - w * w, im = double (c[K]) * w, d = re * re + im * im;
            const double nr = double (c[M2]), ni = double (c[M1]) * w;
            const double hr = double (c[M0]) + (nr * re + ni * im) / d, hi = (ni * re - nr * im) / d;
            db += 10.0 * std::log10 (hr * hr + hi * hi + 1.0e-20);
        }
        return float (db);
    }
    static float responseDb (const EqSettings& s, float hz, double sampleRate) noexcept
    {
        float db = 0.0f;
        for (int b = 0; b < kBands; ++b) db += responseDb (s, b, hz, sampleRate);
        return db;
    }

private:
    static constexpr double kPi = 3.14159265358979323846;
    enum { G, K, M0, M1, M2, kNumbers };
    struct Stage
    {
        float now[kNumbers] {}, to[kNumbers] {}, by[kNumbers] {}, z1[2] {}, z2[2] {};
        Smooth wet, damp;
        bool awake = false;
    };
    struct Band
    {
        int kind = 0;
        Smooth pitch, db, octaves;
        Stage stage[kStages];
        bool awake = false, moving = false, gliding = false;

        bool settled() const noexcept
        {
            for (const auto& s : stage) if (! s.wet.settled() || ! s.damp.settled()) return false;
            return pitch.settled() && db.settled() && octaves.settled();
        }
        void snap() noexcept
        {
            for (Smooth* s : { &pitch, &db, &octaves }) s->snap (s->target());
            for (auto& s : stage) { s.wet.snap (s.wet.target()); s.damp.snap (s.damp.target()); }
        }
        void clear() noexcept { for (auto& s : stage) s.z1[0] = s.z1[1] = s.z2[0] = s.z2[1] = 0.0f; }
    };

    static constexpr bool cut (int b) noexcept { return b == EqSettings::LowCut || b == EqSettings::HighCut; }
    static constexpr int stagesOf (int slope) noexcept { return slope <= 0 ? 1 : slope == 1 ? 2 : 4; }
    // Butterworth: 1/Q of each of a cut's sections, the gentlest first.
    static float damping (int stages, int k) noexcept { return float (2.0 * std::cos (kPi * (2 * k + 1) / (4 * stages))); }

    static void numbers (int b, float pitch, float db, float octaves, float damp, float wet, double rate, float* c) noexcept
    {
        const double hz = std::min (std::exp2 (double (pitch)), 0.49 * rate);
        double g = std::tan (kPi * hz / rate);
        const double a = std::pow (10.0, double (db) / 40.0), root = std::sqrt (2.0);
        switch (b)
        {
            case EqSettings::LowCut:
            case EqSettings::HighCut:
            {
                // Faded in and out against the sound without it.
                const float w = wet;
                c[G] = float (g); c[K] = damp;
                if (b == EqSettings::LowCut) { c[M0] = 1.0f; c[M1] = -damp * w; c[M2] = -w; }
                else                         { c[M0] = 1.0f - w; c[M1] = 0.0f; c[M2] = w; }
                return;
            }
            case EqSettings::LowShelf:
                g /= std::sqrt (a);
                c[G] = float (g); c[K] = float (root); c[M0] = 1.0f; c[M1] = float (root * (a - 1.0)); c[M2] = float (a * a - 1.0);
                return;
            case EqSettings::HighShelf:
                g *= std::sqrt (a);
                c[G] = float (g); c[K] = float (root); c[M0] = float (a * a); c[M1] = float (root * (1.0 - a) * a); c[M2] = float (1.0 - a * a);
                return;
            default:
            {
                const double k = 2.0 * std::sinh (0.5 * 0.69314718055994531 * double (octaves)) / a;
                c[G] = float (g); c[K] = float (k); c[M0] = 1.0f; c[M1] = float (k * (a * a - 1.0)); c[M2] = 0.0f;
            }
        }
    }

    // The next 16 samples of a band: from where its numbers are to where the glide has them next.
    void place (Band& b, bool now) noexcept
    {
        const bool there = now || b.settled();
        if (there) b.snap();
        const float pitch = b.pitch.next(), db = b.db.next(), octaves = b.octaves.next();
        b.awake = false;
        for (int k = 0; k < (cut (b.kind) ? kStages : 1); ++k)
        {
            Stage& s = b.stage[k];
            const float wet = s.wet.next(), damp = s.damp.next();
            const bool wanted = cut (b.kind) ? wet != 0.0f || s.wet.target() != 0.0f : db != 0.0f || b.db.target() != 0.0f;
            if (! wanted) { s.awake = false; s.z1[0] = s.z1[1] = s.z2[0] = s.z2[1] = 0.0f; continue; }
            float to[kNumbers];
            numbers (b.kind, pitch, db, octaves, damp, wet, rate_, to);
            // Where the last line was going, exactly, so that small errors never add up. Woken, it starts as nothing.
            if (! s.awake && ! now) { numbers (b.kind, pitch, 0.0f, octaves, damp, 0.0f, rate_, s.to); }
            for (int i = 0; i < kNumbers; ++i)
            {
                s.now[i] = now ? to[i] : s.to[i];
                s.by[i] = now ? 0.0f : (to[i] - s.now[i]) / float (kStep);
                s.to[i] = to[i];
            }
            s.awake = b.awake = true;
        }
        // One more line after it has arrived, to end on the very numbers; then it is still.
        b.gliding = false;
        if (b.awake) for (auto& s : b.stage) if (s.awake) for (float v : s.by) if (v != 0.0f) b.gliding = true;
        b.moving = ! there || b.gliding;
    }

    double rate_ = 48000.0;
    Band band_[kBands];
    int count_ = 0;
};

} // namespace px
