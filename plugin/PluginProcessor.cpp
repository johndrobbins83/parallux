#include "PluginProcessor.h"
#include "PluginEditor.h"
#include "ParamInfo.h"

#include <algorithm>

namespace {
// Saved projects carry this, so they keep opening as the plugin grows.
//   1  Phase 1: width.mid and decorr.mid drive the whole signal
//   2  Phase 2: three bands
constexpr int kStateVersion = 2;

// The version each parameter first appeared in. Never changes for an ID.
constexpr int kPhase1 = 1, kPhase2 = 2;

// Gives a saved state whatever it was saved too early to have, chosen so that it
// sounds as it did. Goes by what is missing rather than by version alone, so a
// state with no version, or a damaged one, is completed the same way.
void migrate (juce::ValueTree& tree)
{
    namespace P = px::param;
    auto find = [&tree] (const char* id) { return tree.getChildWithProperty ("id", id); };
    auto add = [&] (const P::Info& i, const juce::var& value)
    {
        if (find (i.id).isValid() || value.isVoid())
            return;
        juce::ValueTree v { "PARAM" };
        v.setProperty ("id", i.id, nullptr);
        v.setProperty ("value", value, nullptr);
        tree.appendChild (v, nullptr);
    };
    auto mid = [&] (const P::Info& i, float otherwise)
    {
        const auto v = find (i.id);
        return v.hasProperty ("value") ? v["value"] : juce::var (otherwise);
    };

    const auto width = mid (P::width, 100.0f), decorr = mid (P::decorr, 0.0f);
    add (P::widthLow,   width);
    add (P::widthHigh,  width);
    add (P::decorrLow,  decorr);
    add (P::decorrHigh, decorr);
    add (P::lowMid,     160.0f);
    add (P::midHigh,    3200.0f);
}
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

    auto fl = [&] (const P::Info& i, NormalisableRange<float> r, float def, auto toText, int since = kPhase1)
    {
        l.add (std::make_unique<AudioParameterFloat> (
            ParameterID { i.id, since }, i.name, r, def,
            AudioParameterFloatAttributes().withStringFromValueFunction (toText)));
    };
    auto choice = [&] (const P::Info& i, StringArray items, int def)
    {
        l.add (std::make_unique<AudioParameterChoice> (
            ParameterID { i.id, kPhase1 }, i.name, items, def));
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

    // Phase 2, the bands. After the Phase 1 parameters, so a host that goes by
    // position still finds those where they were.
    auto range = [] (float lo, float hi, float centre)
    {
        NormalisableRange<float> r { lo, hi, 1.0f };
        r.setSkewForCentre (centre);
        return r;
    };
    fl (P::widthLow,   { 0.0f, 200.0f, 0.1f }, 100.0f, pct, kPhase2);
    fl (P::widthHigh,  { 0.0f, 200.0f, 0.1f }, 100.0f, pct, kPhase2);
    fl (P::decorrLow,  { 0.0f, 100.0f, 0.1f }, 0.0f, pct, kPhase2);
    fl (P::decorrHigh, { 0.0f, 100.0f, 0.1f }, 0.0f, pct, kPhase2);
    fl (P::lowMid,     range (40.0f, 800.0f, 160.0f), 160.0f, hz, kPhase2);
    fl (P::midHigh,    range (800.0f, 12000.0f, 3200.0f), 3200.0f, hz, kPhase2);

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
    pWidthLow = raw (P::widthLow);   pWidthHigh = raw (P::widthHigh);
    pDecorrLow = raw (P::decorrLow); pDecorrHigh = raw (P::decorrHigh);
    pLowMid = raw (P::lowMid);       pMidHigh = raw (P::midHigh);
}

void ParalluxProcessor::prepareToPlay (double sampleRate, int maxBlockSize)
{
    chain.prepare (sampleRate, maxBlockSize);

    // Start on the settings. Left to processBlock they would be ramped to from
    // whatever was last there, so no two exports would begin alike.
    chain.setParams (readParams());
    chain.snapSmoothers();

    monoRight.assign (std::size_t (juce::jmax (1, maxBlockSize)), 0.0f);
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

px::Params ParalluxProcessor::readParams() const noexcept
{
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

    p.perBand    = true;
    p.widthLow   = pWidthLow->load() / 100.0f;
    p.widthHigh  = pWidthHigh->load() / 100.0f;
    p.decorrLow  = pDecorrLow->load() / 100.0f;
    p.decorrHigh = pDecorrHigh->load() / 100.0f;
    p.lowMidHz   = pLowMid->load();
    p.midHighHz  = pMidHigh->load();
    return p;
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
    else
        for (int ch = numIn; ch < numOut; ++ch)
            buffer.clear (ch, 0, n);

    chain.setParams (readParams());

    if (numOut > 1)
    {
        chain.process (buffer.getWritePointer (0), buffer.getWritePointer (1), std::size_t (n));
        return;
    }

    // Mono out: the chain still makes a pair, and what leaves is its fold. In
    // pieces, because a host may send a longer block than it said it would.
    float* left = buffer.getWritePointer (0);
    const int most = int (monoRight.size());
    for (int pos = 0; pos < n && most > 0; pos += most)
    {
        const int len = juce::jmin (most, n - pos);
        float* l = left + pos;
        float* r = monoRight.data();
        std::copy_n (l, len, r);
        chain.process (l, r, std::size_t (len));
        for (int i = 0; i < len; ++i)
            l[i] = 0.5f * (l[i] + r[i]);
    }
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
        // Only our own state. Anything else would load as all defaults.
        if (tree.hasType (params.state.getType()))
        {
            migrate (tree);
            params.replaceState (tree);
        }
    }
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new ParalluxProcessor();
}
