#pragma once

#include "chain.h"

#include <juce_audio_processors/juce_audio_processors.h>

// The wrapper declares the parameters the chain reads and passes audio through
// px::Chain. Phase 1 adds width, decorrelation and the guard stage's controls;
// the rest of the playbook's list lands with the modules that use them.
class ParalluxProcessor final : public juce::AudioProcessor
{
public:
    ParalluxProcessor();
    ~ParalluxProcessor() override = default;

    void prepareToPlay (double sampleRate, int maxBlockSize) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout&) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return "Parallux"; }
    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 0.0; }

    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return "Default"; }
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock&) override;
    void setStateInformation (const void*, int) override;

    juce::AudioProcessorValueTreeState& state() { return params; }

private:
    static juce::AudioProcessorValueTreeState::ParameterLayout layout();

    juce::AudioProcessorValueTreeState params;
    px::Chain chain;

    std::atomic<float> *pAxis {}, *pMix {}, *pInTrim {}, *pOutTrim {},
                       *pWidthMode {}, *pWidth {}, *pDecorr {}, *pHaas {},
                       *pBassMono {}, *pCorrGuard {}, *pCeiling {};

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (ParalluxProcessor)
};
