// The field envelopes (D-91, D-95): on each hit of the sound, or each MIDI note, an envelope
// (attack, decay, sustain, release) for each of four fields: width, position, distance and the
// texture bed. Amount says how far, and which way, it moves that field from where it is set.
//
// John's choices on the page (D-95): the sustain is held while the sound lasts (within 12 dB of
// the hit's peak), or while the note is held; a new hit carries on from where the envelope is,
// climbing again from there, so fast hits make one movement and never a step.
#pragma once
#include "engine/finite.h"
#include "engine/realtime.h"
#include "engine/smooth.h"
#include "engine/transient.h"
#include <algorithm>
#include <cmath>

namespace px {

enum class EnvTrigger { off, transient, midi };

struct EnvShape
{
    float amount = 0.0f;        // env.<field>.amount, -1 to 1
    float attackMs = 20.0f;     // env.<field>.a, 1 ms to 2 s
    float decayMs = 200.0f;     // env.<field>.d, 1 ms to 4 s
    float sustain = 1.0f;       // env.<field>.s, 0 to 1
    float releaseMs = 400.0f;   // env.<field>.r, 1 ms to 8 s
};

struct EnvParams
{
    EnvShape width, position, distance, texture;
    EnvTrigger trigger = EnvTrigger::transient;     // env.trigger
    float sens = 0.5f;                              // env.sens, 0 to 1

    bool any() const noexcept
    {
        return width.amount != 0.0f || position.amount != 0.0f || distance.amount != 0.0f || texture.amount != 0.0f;
    }
};

// One envelope. The attack is a straight line to the top in its time; the decay and the release
// each go 99% of the way in theirs.
class Adsr
{
public:
    enum Stage { idle, attack, decay, sustain, release };

    void prepare (double sampleRate) noexcept { sr_ = sampleRate; set (EnvShape{}); reset(); }
    void reset() noexcept { v_ = 0.0; stage_ = idle; }

    void set (const EnvShape& s) noexcept
    {
        auto take = [] (float v, float lo, float hi, float was) { return isFinite (v) ? std::clamp (v, lo, hi) : was; };
        attackMs_ = take (s.attackMs, 1.0f, 2000.0f, attackMs_);
        decayMs_ = take (s.decayMs, 1.0f, 4000.0f, decayMs_);
        sustain_ = take (s.sustain, 0.0f, 1.0f, sustain_);
        releaseMs_ = take (s.releaseMs, 1.0f, 8000.0f, releaseMs_);
        up_ = 1.0 / std::max (1.0, double (attackMs_) * 0.001 * sr_);
        down_ = std::exp (-4.6 / std::max (1.0, double (decayMs_) * 0.001 * sr_));
        fade_ = std::exp (-4.6 / std::max (1.0, double (releaseMs_) * 0.001 * sr_));
    }

    // From where it is: a new hit carries on (John, D-95).
    void start() noexcept { stage_ = attack; }
    void letGo() noexcept { if (stage_ != idle && stage_ != release) stage_ = release; }

    float next() noexcept
    {
        switch (stage_)
        {
            case attack:
                v_ += up_;
                if (v_ >= 1.0) { v_ = 1.0; stage_ = decay; }
                break;
            case decay:
                v_ = sustain_ + (v_ - sustain_) * down_;
                if (std::fabs (v_ - sustain_) < 1.0e-5) { v_ = sustain_; stage_ = sustain; }
                break;
            case sustain:
                v_ = sustain_;
                break;
            case release:
                v_ *= fade_;
                if (v_ < 1.0e-5) { v_ = 0.0; stage_ = idle; }
                break;
            case idle: break;
        }
        return float (v_);
    }

    float value() const noexcept { return float (v_); }
    Stage stage() const noexcept { return stage_; }

private:
    double sr_ = 48000.0, v_ = 0.0, up_ = 0.0, down_ = 0.0, fade_ = 0.0;
    float attackMs_ = 20.0f, decayMs_ = 200.0f, sustain_ = 1.0f, releaseMs_ = 400.0f;
    Stage stage_ = idle;
};

class FieldEnvelopes
{
public:
    // What each field is moved by now: its envelope times its Amount, -1 to 1.
    struct Out { float width = 0.0f, position = 0.0f, distance = 0.0f, texture = 0.0f; };

    void prepare (double sampleRate)
    {
        sr_ = sampleRate;
        detector_.prepare (sampleRate);
        for (auto& e : env_) e.prepare (sampleRate);
        for (auto& a : amount_) a.prepare (sampleRate, 20.0f);
        least_ = std::max (1, int (0.005 * sampleRate));
        setParams (p_);
        reset();
    }

    void reset() noexcept
    {
        detector_.reset();
        for (auto& e : env_) e.reset();
        gate_ = false; peak_ = 0.0f; wait_ = 0; held_ = 0; on_ = off_ = false;
        hits_ = 0;
    }

    void snap() noexcept { for (auto& a : amount_) a.snap (a.target()); }

    // A bad number leaves that setting as it was (D-29).
    void setParams (const EnvParams& p) noexcept
    {
        const EnvShape* s[4] { &p.width, &p.position, &p.distance, &p.texture };
        for (int k = 0; k < 4; ++k)
        {
            env_[k].set (*s[k]);
            if (isFinite (s[k]->amount)) amount_[k].setTarget (std::clamp (s[k]->amount, -1.0f, 1.0f));
        }
        if (int (p.trigger) >= 0 && int (p.trigger) <= int (EnvTrigger::midi))
        {
            if (p.trigger != p_.trigger && gate_) letGo();
            p_.trigger = p.trigger;
        }
        if (isFinite (p.sens)) { p_.sens = std::clamp (p.sens, 0.0f, 1.0f); detector_.setSensitivity (p_.sens); }
    }

    // A MIDI note, from the host, taken at the next sample. Only while the trigger is MIDI.
    void noteOn() noexcept { if (p_.trigger == EnvTrigger::midi) on_ = true; }
    void noteOff() noexcept { if (p_.trigger == EnvTrigger::midi) off_ = true; }

    // Whether it may move anything: an Amount set, or one still gliding to 0.
    bool armed() const noexcept
    {
        for (const auto& a : amount_) if (a.target() != 0.0f || a.current() != 0.0f) return true;
        return false;
    }
    bool armed (int field) const noexcept { return amount_[field].target() != 0.0f || amount_[field].current() != 0.0f; }

    Out process (const float& left, const float& right) noexcept PX_NONBLOCKING
    {
        const bool found = detector_.process (left, right);
        bool hit = false;
        if (p_.trigger == EnvTrigger::transient)
            hit = found;
        else if (p_.trigger == EnvTrigger::midi)
        {
            // Held while any note is: a second note restarts from where it is, and the gate shuts
            // only when the last is let go.
            if (on_) { hit = true; ++held_; }
            if (off_ && held_ > 0 && --held_ == 0) letGo();
        }
        on_ = off_ = false;

        if (hit)
        {
            gate_ = true; peak_ = detector_.level(); wait_ = least_;
            ++hits_;
            for (auto& e : env_) e.start();
        }
        // Held by the sound: open while it stays within 12 dB of the hit's peak, 5 ms at least.
        if (gate_ && p_.trigger == EnvTrigger::transient)
        {
            peak_ = std::max (peak_, detector_.level());
            if (wait_ > 0) --wait_;
            else if (detector_.level() < 0.25f * peak_) letGo();
        }

        Out o;
        float* to[4] { &o.width, &o.position, &o.distance, &o.texture };
        for (int k = 0; k < 4; ++k)
        {
            const float a = amount_[k].next(), v = env_[k].next();
            *to[k] = a * v;
        }
        return o;
    }

    // For the tests.
    int hits() const noexcept { return hits_; }
    float envelope (int field) const noexcept { return env_[field].value(); }
    // For the page's picture too: where a field's envelope is in its shape (Adsr::Stage).
    int stage (int field) const noexcept { return int (env_[field].stage()); }
    bool open() const noexcept { return gate_; }

private:
    void letGo() noexcept
    {
        gate_ = false; held_ = 0;
        for (auto& e : env_) e.letGo();
    }

    double sr_ = 48000.0;
    EnvParams p_;
    TransientDetector detector_;
    Adsr env_[4];
    Smooth amount_[4];
    float peak_ = 0.0f;
    int least_ = 1, wait_ = 0, held_ = 0, hits_ = 0;
    bool gate_ = false, on_ = false, off_ = false;
};

} // namespace px
