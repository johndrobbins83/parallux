#include "PluginProcessor.h"
#include "PluginEditor.h"

namespace {
constexpr int kStateVersion = 1;   // versioned from the first build, so saved
                                   // projects keep opening as the plugin grows
}

juce::AudioProcessorValueTreeState::ParameterLayout ParalluxProcessor::layout()
{
    using namespace juce;
    AudioProcessorValueTreeState::ParameterLayout l;

    // IDs are permanent once a build has been shared (playbook, session rule 4).
    l.add (std::make_unique<AudioParameterFloat> (
        ParameterID { "macro.axis", kStateVersion }, "Axis",
        NormalisableRange<float> (-100.0f, 100.0f, 0.1f), 0.0f));

    l.add (std::make_unique<AudioParameterFloat> (
        ParameterID { "out.mix", kStateVersion }, "Dry/Wet",
        NormalisableRange<float> (0.0f, 100.0f, 0.1f), 100.0f));

    l.add (std::make_unique<AudioParameterFloat> (
        ParameterID { "in.trim", kStateVersion }, "Input Trim",
        NormalisableRange<float> (-24.0f, 24.0f, 0.1f), 0.0f));

    l.add (std::make_unique<AudioParameterFloat> (
        ParameterID { "out.trim", kStateVersion }, "Output Trim",
        NormalisableRange<float> (-24.0f, 24.0f, 0.1f), 0.0f));

    return l;
}

ParalluxProcessor::ParalluxProcessor()
    : AudioProcessor (BusesProperties()
                          .withInput  ("Input",  juce::AudioChannelSet::stereo(), true)
                          .withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      params (*this, nullptr, "PARALLUX", layout())
{
}

void ParalluxProcessor::prepareToPlay (double sampleRate, int maxBlockSize)
{
    chain.prepare (sampleRate, maxBlockSize);
}

bool ParalluxProcessor::isBusesLayoutSupported (const BusesLayout& l) const
{
    const auto in  = l.getMainInputChannelSet();
    const auto out = l.getMainOutputChannelSet();

    if (in.isDisabled() || out.isDisabled())
        return false;

    // Mono in / stereo out matters more here than in most plugins: making a mono
    // source wide is the main thing Parallux is for.
    const bool monoIn   = in  == juce::AudioChannelSet::mono();
    const bool stereoIn = in  == juce::AudioChannelSet::stereo();
    const bool monoOut   = out == juce::AudioChannelSet::mono();
    const bool stereoOut = out == juce::AudioChannelSet::stereo();

    if (! (monoIn || stereoIn) || ! (monoOut || stereoOut))
        return false;

    return ! (stereoIn && monoOut);   // never fold the host's stereo down for it
}

void ParalluxProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    juce::ScopedNoDenormals noDenormals;

    const int numIn  = getTotalNumInputChannels();
    const int numOut = getTotalNumOutputChannels();
    const int n      = buffer.getNumSamples();

    // Mono in, stereo out: copy the left channel across before processing, so
    // the chain always sees two channels and never has to branch.
    if (numIn == 1 && numOut > 1)
        buffer.copyFrom (1, 0, buffer, 0, 0, n);

    for (int ch = numIn; ch < numOut; ++ch)
        buffer.clear (ch, 0, n);

    px::Params p;
    p.axis    = params.getRawParameterValue ("macro.axis")->load() / 100.0f;
    p.mix     = params.getRawParameterValue ("out.mix")->load() / 100.0f;
    p.trimIn  = juce::Decibels::decibelsToGain (params.getRawParameterValue ("in.trim")->load());
    p.trimOut = juce::Decibels::decibelsToGain (params.getRawParameterValue ("out.trim")->load());

    chain.setParams (p);

    float* left  = buffer.getWritePointer (0);
    float* right = numOut > 1 ? buffer.getWritePointer (1) : left;

    chain.process (left, right, std::size_t (n));
}

juce::AudioProcessorEditor* ParalluxProcessor::createEditor()
{
    return new ParalluxEditor (*this);
}

void ParalluxProcessor::getStateInformation (juce::MemoryBlock& dest)
{
    auto tree = params.copyState();
    tree.setProperty ("stateVersion", kStateVersion, nullptr);

    if (auto xml = tree.createXml())
        copyXmlToBinary (*xml, dest);
}

void ParalluxProcessor::setStateInformation (const void* data, int size)
{
    if (auto xml = getXmlFromBinary (data, size))
    {
        auto tree = juce::ValueTree::fromXml (*xml);
        if (tree.isValid())
            params.replaceState (tree);   // migration by version lands in Stage F
    }
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new ParalluxProcessor();
}
