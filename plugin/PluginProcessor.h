#pragma once

#include "chain.h"

#include <juce_audio_processors/juce_audio_processors.h>

// The wrapper declares the parameters the chain reads and passes audio through
// px::Chain. So far: width and decorrelation per band, the crossovers, the
// panner with its host-synced auto-pan, and the guard stage's controls; the rest of the playbook's list lands with the modules that use them.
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

    // Whether the settings make the chain split the signal, for the display.
    bool splits() const noexcept { return readParams().splits(); }
    px::Params settings() const noexcept { return readParams(); }
    // Where the auto-pan had got to at the end of the last block, -1 to +1.
    float sweep() const noexcept { return shownSweep.load (std::memory_order_relaxed); }

private:
    static juce::AudioProcessorValueTreeState::ParameterLayout layout();
    px::Params readParams() const noexcept;
    void readTransport() noexcept;

    juce::AudioProcessorValueTreeState params;
    px::Chain chain;
    std::vector<float> monoRight;   // the other half of the pair, when the output is mono

    std::atomic<float> *pAxis {}, *pMix {}, *pInTrim {}, *pOutTrim {},
                       *pWidthMode {}, *pWidth {}, *pDecorr {}, *pHaas {},
                       *pBassMono {}, *pCorrGuard {}, *pCeiling {},
                       *pWidthLow {}, *pWidthHigh {}, *pDecorrLow {}, *pDecorrHigh {},
                       *pLowMid {}, *pMidHigh {},
                       *pPanLow {}, *pPan {}, *pPanHigh {}, *pDepthLow {}, *pDepth {}, *pDepthHigh {},
                       *pLfoRate {}, *pLfoHz {}, *pLfoShape {}, *pLfoSync {}, *pSolo {};

    // Written by the audio thread; the window reads it too, through readParams().
    std::atomic<double> quartersPerBar { 4.0 };
    std::atomic<float> shownSweep { 0.0f };

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (ParalluxProcessor)
};
