#include "PluginProcessor.h"
#include "PluginEditor.h"
#include "ParamInfo.h"

namespace {
constexpr int kStateVersion = 1;   // versioned from the first build, so saved
                                   // projects keep opening as the plugin grows
}

juce::AudioProcessorValueTreeState::ParameterLayout ParalluxProcessor::layout()
{
    using namespace juce;
    namespace P = px::param;
    AudioProcessorValueTreeState::ParameterLayout l;

    // IDs are permanent once a build has been shared (playbook, session rule 4).
    auto pct = [] (float v, int) { return String (v, 1) + " %"; };
    auto db  = [] (float v, int) { return String (v, 1) + " dB"; };
    auto ms  = [] (float v, int) { return String (v, 1) + " ms"; };
    auto hz  = [] (float v, int) { return v < 20.0f ? String ("Off") : String (roundToInt (v)) + " Hz"; };

    auto fl = [&] (const P::Info& i, NormalisableRange<float> r, float def, auto toText)
    {
        l.add (std::make_unique<AudioParameterFloat> (
            ParameterID { i.id, kStateVersion }, i.name, r, def,
            AudioParameterFloatAttributes().withStringFromValueFunction (toText)));
    };
    auto choice = [&] (const P::Info& i, StringArray items, int def)
    {
        l.add (std::make_unique<AudioParameterChoice> (
            ParameterID { i.id, kStateVersion }, i.name, items, def));
    };

    fl (P::axis,    { -100.0f, 100.0f, 0.1f }, 0.0f, [] (float v, int) { return String (v, 1); });
    fl (P::mix,     { 0.0f, 100.0f, 0.1f },   100.0f, pct);
    fl (P::inTrim,  { -24.0f, 24.0f, 0.1f },  0.0f, db);
    fl (P::outTrim, { -24.0f, 24.0f, 0.1f },  0.0f, db);

    // Phase 1. Ranges and defaults from the playbook's parameter list, except
    // that bass mono and the guard default to off so the plugin nulls (D-21).
    choice (P::widthMode, { "Classic", "180", "Ultra" }, 0);
    fl (P::width,    { 0.0f, 200.0f, 0.1f }, 100.0f, pct);
    fl (P::decorr,   { 0.0f, 100.0f, 0.1f }, 0.0f, pct);
    fl (P::haas,     { 0.0f, 25.0f, 0.01f }, 0.0f, ms);
    fl (P::bassMono, { 0.0f, 300.0f, 1.0f, 0.6f }, 0.0f, hz);
    choice (P::corrGuard, { "Off", "Soft", "Hard" }, 0);
    fl (P::ceiling,  { -3.0f, 0.0f, 0.1f }, -0.3f, db);

    return l;
}

ParalluxProcessor::ParalluxProcessor()
    : AudioProcessor (BusesProperties()
                          .withInput  ("Input",  juce::AudioChannelSet::stereo(), true)
                          .withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      params (*this, nullptr, "PARALLUX", layout())
{
    // Looked up once here, so processBlock never builds a String or searches.
    namespace P = px::param;
    auto raw = [this] (const P::Info& i) { return params.getRawParameterValue (i.id); };
    pAxis = raw (P::axis);   pMix = raw (P::mix);
    pInTrim = raw (P::inTrim); pOutTrim = raw (P::outTrim);
    pWidthMode = raw (P::widthMode); pWidth = raw (P::width);
    pDecorr = raw (P::decorr); pHaas = raw (P::haas);
    pBassMono = raw (P::bassMono); pCorrGuard = raw (P::corrGuard);
    pCeiling = raw (P::ceiling);
}

void ParalluxProcessor::prepareToPlay (double sampleRate, int maxBlockSize)
{
    chain.prepare (sampleRate, maxBlockSize);
    setLatencySamples (px::Chain::latencySamples());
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
    p.axis    = pAxis->load() / 100.0f;
    p.mix     = pMix->load() / 100.0f;
    p.trimIn  = juce::Decibels::decibelsToGain (pInTrim->load());
    p.trimOut = juce::Decibels::decibelsToGain (pOutTrim->load());

    p.widthMode = px::WidthMode (juce::roundToInt (pWidthMode->load()));
    p.width     = pWidth->load() / 100.0f;
    p.decorr    = pDecorr->load() / 100.0f;
    p.haasMs    = pHaas->load();
    const float bass = pBassMono->load();
    p.bassMonoHz = bass < 20.0f ? 0.0f : bass;
    p.guard     = px::GuardMode (juce::roundToInt (pCorrGuard->load()));
    p.ceiling   = juce::Decibels::decibelsToGain (pCeiling->load());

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
