// The chain: the one thing the plugin and the render tool both talk to.
//
// Everything audible in Parallux lives behind this interface, so a bug that can
// be heard is reproducible in the render tool with no JUCE present. Stage B
// ships it as a pass-through on purpose: the null test below proves the harness
// measures nothing when nothing is being done, and every module added later is
// judged by what it changes relative to that null.
//
// Rules this file exists to enforce (Build playbook, session rules 3 and 7):
//   - no allocation, no locks, no file I/O inside process()
//   - at the defaults the output is bit-for-bit the input
#pragma once

#include <cstddef>

namespace px {

// The Axis runs -1 (fully below) through 0 (a true null) to +1 (fully above).
// Nothing reads it yet; it is here so the null is explicit rather than implied.
struct Params
{
    float axis = 0.0f;      // macro.axis
    float mix  = 1.0f;      // out.mix
    float trimIn  = 1.0f;   // in.trim, linear
    float trimOut = 1.0f;   // out.trim, linear

    // True when every parameter is at the value Init restores. The null test
    // asserts that this state is an exact pass-through.
    bool isNeutral() const
    {
        return axis == 0.0f && mix == 1.0f && trimIn == 1.0f && trimOut == 1.0f;
    }
};

class Chain
{
public:
    void prepare (double sampleRate, int /*maxBlockSize*/)
    {
        sampleRate_ = sampleRate;
        reset();
    }

    void reset() {}

    void setParams (const Params& p) { params_ = p; }

    // Interleaved-free, stereo in place. Mono callers pass the same pointer
    // twice; the renderer and the plugin both do that rather than branching.
    void process (float* left, float* right, std::size_t numSamples)
    {
        if (params_.isNeutral())
            return;                 // Stage B: the only path that exists yet.

        (void) left; (void) right; (void) numSamples;
    }

    double sampleRate() const { return sampleRate_; }

private:
    double sampleRate_ = 48000.0;
    Params params_;
};

} // namespace px
