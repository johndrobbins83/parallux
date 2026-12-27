#pragma once

#include "chain.h"
#include "output/meter.h"

#include <juce_audio_processors/juce_audio_processors.h>

#include <array>

// The wrapper declares the parameters the chain reads and passes audio through
// px::Chain. So far: width and decorrelation per band, the crossovers, the
// panner with its host-synced auto-pan, distance and the space engine, and the guard stage's controls; the rest of the playbook's list lands with the modules that use them.
class ParalluxProcessor final : public juce::AudioProcessor
{
public:
    ParalluxProcessor();
    ~ParalluxProcessor() override;

    void prepareToPlay (double sampleRate, int maxBlockSize) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout&) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return "Parallux"; }
    bool acceptsMidi() const override { return true; }      // notes for the field envelopes (D-95)
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override;

    // The factory presets (D-78), in the host's own preset menu.
    int getNumPrograms() override;
    int getCurrentProgram() override { return program; }
    void setCurrentProgram (int) override;
    const juce::String getProgramName (int) override;
    void changeProgramName (int, const juce::String&) override {}

    // Rand (D-98): from Init, a random setting within the ranges in Rand.h. On the message thread.
    void randomise (juce::Random&);

    // Land (D-124): every control back where Init (Land) has it, the Axis at 0, except what Rand
    // never touches either (the levels, the guard, the routing), so it never jumps in level.
    void land();

    // The user's own presets (D-124): whole settings saved as files, one per preset, in
    // DocumentsParalluxPresets (or the folder given, for the tests). The name shown in the
    // preset field is the last one loaded or saved, until a factory preset is chosen.
    static juce::File presetFolder();
    juce::Array<juce::File> userPresets (const juce::File& folder = presetFolder()) const;
    juce::File savePreset (const juce::String& name, const juce::File& folder = presetFolder());
    bool loadPreset (const juce::File&);
    juce::String shownPresetName() const;
    // What the shown preset sounds like, in one line; empty for a user preset (D-140).
    juce::String shownPresetDescription() const;

    // A and B (D-125, John 2026-12-07): two quick-save slots. Storing puts what is set now into a
    // slot; recalling brings a slot back whole. Both are kept with the project. On the message
    // thread. slot() is the one last stored or recalled, -1 for neither.
    void storeSlot (int k);
    bool recallSlot (int k);
    bool slotFilled (int k) const noexcept { return k >= 0 && k < 2 && slots[k].isValid(); }
    int slot() const noexcept { return lastSlot; }

    // The mono hold (Stage F-1 step 3, wireframe 1): while the correlation meter is held, what
    // leaves is the mono fold of the output, taken after the meters so they still read the stereo.
    // For listening only: not a parameter, not saved, and let go when the window closes.
    void holdMono (bool on) noexcept { monoHeld.store (on, std::memory_order_relaxed); }
    bool monoHolding() const noexcept { return monoHeld.load (std::memory_order_relaxed); }

    // Whether the dialogue box is open or folded to one line (wireframe 1). The window's own
    // state, kept with the project, not a parameter (D-100).
    bool tipsShown() const noexcept { return tips.load (std::memory_order_relaxed); }
    void showTips (bool on) noexcept { tips.store (on, std::memory_order_relaxed); }

    void getStateInformation (juce::MemoryBlock&) override;
    void setStateInformation (const void*, int) override;

    juce::AudioProcessorValueTreeState& state() { return params; }

    // Whether the settings make the chain split the signal, for the display.
    bool splits() const noexcept { return readParams().splits(); }
    px::Params settings() const noexcept { return readParams(); }

    // The output EQ (D-197): as set; how far the ceiling is turning down what it makes (1 not at all); and the sound
    // before and after it, kept while the page asks.
    px::EqSettings eqSettings() const noexcept;
    float eqHeld() const noexcept { return shownEqHeld.load (std::memory_order_relaxed); }
    px::EqTap& eqTap() noexcept { return *tap; }

    // A control taken over (D-165): owned, it is heard as set wherever the Axis is; free, it
    // follows the Axis. Saved with the state, A and B and user presets; a factory preset, Land and
    // Rand own none. For the window's thread, read on the audio thread with each block's settings.
    bool owns (px::Params::Own c) const noexcept;
    void setOwned (px::Params::Own c, bool on) noexcept;
    void ownNone() noexcept;                         // and the four envelopes on no knob
    // The four envelopes for any knob (D-193): what each is on, and its shape. Saved with the state, A and
    // B and user presets, as a line of text; a factory preset, Land and Rand have none. Their Amounts are
    // parameters (env.1.amount to env.4.amount); these are not, so a host cannot automate them.
    // Set on the message thread; the audio thread reads them with each block's settings.
    static constexpr int kEnvelopes = px::Params::kAssigned;
    struct Envelope { px::Params::Knob knob = px::Params::Knob::none; px::Shape shape; };
    Envelope envelope (int n) const noexcept;
    // By hand. done: the host is told the project has changed; not while a dot is still being dragged.
    void setEnvelope (int n, const Envelope&, bool done = true);
    // For the page: how high one is now, which line of its shape it is on (0 at rest) and how far along it.
    struct Run { float height = 0.0f; int line = 0; float along = 0.0f; };
    Run envelopeRun (int n) const noexcept
    {
        const auto& r = shownRun[std::size_t (n)];
        return { r.height.load (std::memory_order_relaxed), r.line.load (std::memory_order_relaxed), r.along.load (std::memory_order_relaxed) };
    }
    // The delay and the shimmer heard on their own, whatever Send is at (D-182). On in a new instance,
    // Land and the presets that set neither; off in a project, preset file or A/B slot from before,
    // which then sounds as it did until one of their dials is turned by hand while both are silent.
    bool effectsFree() const noexcept { return freeOn.load (std::memory_order_relaxed); }
    void setEffectsFree (bool on) noexcept { freeOn.store (on, std::memory_order_relaxed); }
    // A control of the reverb, the room, the delay or the shimmer about to be moved by hand (D-182):
    // if what it shapes is silent because nothing reaches it, that is brought up to 30%, so that it is
    // heard. From the window only, never from automation, a preset or a project (as D-176).
    void wake (const juce::String& id);
    // The Axis brought to Land, or across it, by hand (D-176): Shimmer/Texture, Grains and Brightness
    // go back to their defaults, the grains following the Axis again. Never from automation, a
    // preset or a project: a plugin that moves its own controls then would not export as it played.
    void passedLand();
    // What the drawer shows a free control at: the Advanced pages, the front panel's Shimmer/Texture
    // (D-174) and the Axis, nothing owned, without the panel's other macros (on top, the panel's).
    px::Params heardFree() const noexcept { return readParams (false).onAxisFree(); }
    // Where the auto-pan had got to at the end of the last block, -1 to +1.
    // What Scoop turns down now: up to eight notes, by how much. hz 0: none.
    struct Scooped { double hz = 0.0; float db = 0.0f; };
    Scooped scooped (int n) const noexcept
    {
        const float v = shownScoop[std::size_t (n)].load (std::memory_order_relaxed);
        if (v <= 0.0f) return {};
        const int band = int (v / 100.0f) - 1;
        return { px::Scoop::hz (band), v - 100.0f * float (band + 1) };
    }
    float sweep() const noexcept { return shownSweep.load (std::memory_order_relaxed); }
    // How many hits or notes have started the envelopes, for the light (D-95).
    int envelopeHits() const noexcept { return shownHits.load (std::memory_order_relaxed); }
    // For the Texture page: the sound coming in (linear peak) and how open the bed is (0 to 1).
    float textureSound() const noexcept { return shownTexSound.load (std::memory_order_relaxed); }
    float textureOpen() const noexcept { return shownTexOpen.load (std::memory_order_relaxed); }
    // For the Envelopes page: each field's envelope now, 0 to 1, and its stage (px::Adsr::Stage).
    float envelopeLevel (int field) const noexcept { return shownEnv[size_t (field)].load (std::memory_order_relaxed); }
    int envelopeStage (int field) const noexcept { return shownStage[size_t (field)].load (std::memory_order_relaxed); }

    // The output's measurements, taken only while something is watching. All of
    // these are for the window's thread.
    void startMetering() noexcept;
    void stopMetering() noexcept { watchers.fetch_sub (1, std::memory_order_relaxed); }
    px::Meter::Reading metered() const noexcept;
    void clearPeaks() noexcept;

    // For the goniometer (Stage F-2, D-131): the output's last kScope pairs, one sample in every
    // kScopeStep, as left and right; written on the audio thread while metering, without a lock or
    // an allocation, and copied out here oldest first. Returns how many there are (0 to kScope).
    static constexpr int kScope = 1024, kScopeStep = 2;
    int scope (std::array<float, kScope>& left, std::array<float, kScope>& right) const noexcept;

    // What there is to measure. Taken with the measurements, while watched.
    struct Signal
    {
        float level = 0.0f;            // of the output, linear
        bool monoInput = false;        // there is an input and it has no side
        unsigned blocks = 0;           // moves on with every block: the host is playing us
        float guardSide = 1.0f;        // what the correlation guard leaves of the side: 1, not holding
    };
    Signal signal() const noexcept;

private:
    static juce::AudioProcessorValueTreeState::ParameterLayout layout();
    px::Params readParams (bool macros = true) const noexcept;
    void readTransport() noexcept;
    bool beginMetering (const px::Params&) noexcept;
    void publish (const px::Meter::Reading&) noexcept;
    void publishSignal() noexcept;

    juce::AudioProcessorValueTreeState params;
    juce::ValueTree slots[2];       // A and B, each a whole state, or invalid while empty
    juce::String userPreset;        // the user preset last loaded or saved, empty for a factory one
    void apply (const juce::ValueTree&);   // every parameter in the tree, each as one gesture
    void complete (juce::ValueTree&) const; // migrated, then every parameter given a value (D-149)
    int lastSlot = -1;
    int program = 0;
    std::array<std::atomic<std::uint64_t>, 2> ownBits {};
    std::atomic<bool> freeOn { true };
    // An envelope as the audio thread takes it, without a lock: each change is written to the next of four copies
    // and only then pointed to, so there is always a whole one, however long the writer is held up. A copy's count is
    // odd while it is written, which tells a reader if four changes went by while it read.
    struct Drawn
    {
        struct Copy
        {
            std::atomic<unsigned> count { 0 };
            std::atomic<int> knob { -1 }, points { 3 }, hold { 1 };
            std::atomic<bool> held { false };
            std::array<std::atomic<float>, std::size_t (px::Shape::kMost)> ms {}, level {}, bend {};
        };
        std::array<Copy, 4> copies;
        std::atomic<unsigned> latest { 0 };
    };
    juce::CriticalSection drawing;                   // between writers: the window and a host opening a project
    std::array<Drawn, std::size_t (kEnvelopes)> drawn;
    void draw (int n, Envelope) noexcept;            // made safe, rounded to what is saved, and put there
    juce::String envelopesText() const;
    void envelopesFrom (const juce::String&) noexcept;
    void mark (juce::ValueTree&) const;              // what a saved tree has beside the parameters
    std::array<std::atomic<float>*, std::size_t (kEnvelopes)> pAssigned {};
    static double tailOf (const px::Params&) noexcept;
    juce::String ownedText() const;                 // the owned controls' IDs, for a saved tree
    void ownFrom (const juce::ValueTree&) noexcept;  // and back: none, if the tree names none
    px::Chain chain;
    const std::unique_ptr<px::EqTap> tap = std::make_unique<px::EqTap>();       // large, so not inside
    std::atomic<float> shownEqHeld { 1.0f };
    std::atomic<float>* pEqOn {};
    // on, freq, gain, width, slope; null where a band has none.
    std::array<std::array<std::atomic<float>*, 5>, std::size_t (px::Eq::kBands)> pEq {};
    px::Meter meter;                    // the audio thread's, as is metering
    px::Presence inThere, outThere;
    bool metering = false;
    std::atomic<float> sLevel { 0.0f };
    std::atomic<bool> sMono { false };
    std::atomic<unsigned> sBlocks { 0 };
    std::atomic<float> sGuard { 1.0f };
    std::atomic<bool> monoHeld { false }, tips { true };
    std::atomic<int> watchers { 0 };
    std::atomic<bool> clearAsked { false };
    std::atomic<float> mCorr { 1.0f }, mMono { 0.0f }, mPeak { 0.0f }, mTrue { 0.0f };
    std::array<std::atomic<float>, 3> mWidth {};
    std::array<std::atomic<float>, 3> mBandDb { -200.0f, -200.0f, -200.0f };
    std::array<std::atomic<float>, kScope> scopeL {}, scopeR {};
    std::atomic<int> scopeAt { 0 }, scopeFilled { 0 };
    int scopeSkip = 0;
    void feedScope (const float* l, const float* r, int n) noexcept;
    std::vector<float> monoRight;   // the other half of the pair, when the output is mono

    std::atomic<float> *pAxis {}, *pMix {}, *pInTrim {}, *pOutTrim {},
                       *pWidthMode {}, *pWidth {}, *pDecorr {}, *pHaas {},
                       *pBassMono {}, *pCorrGuard {}, *pCeiling {}, *pParallel {},
                       *pWidthLow {}, *pWidthHigh {}, *pDecorrLow {}, *pDecorrHigh {},
                       *pLowMid {}, *pMidHigh {},
                       *pPanLow {}, *pPan {}, *pPanHigh {}, *pDepthLow {}, *pDepth {}, *pDepthHigh {},
                       *pLfoRate {}, *pLfoHz {}, *pLfoShape {}, *pLfoSync {}, *pSolo {},
                       *pDistLow {}, *pDist {}, *pDistHigh {}, *pAir {}, *pSendLow {}, *pSend {}, *pSendHigh {},
                       *pSizeA {}, *pSizeB {}, *pDecayA {}, *pDecayB {}, *pDampA {}, *pDampB {}, *pPreA {}, *pPreB {},
                       *pLink {}, *pMorph {}, *pSpacePan {}, *pSpaceWidth {}, *pSpaceMix {}, *pHorizon {},
                       *pDelayTime {}, *pDelayMs {}, *pDelaySync {}, *pDelayFeedback {}, *pDelayPing {}, *pDelayTone {}, *pDelayWidth {}, *pDelayPan {},
                       *pShimAmount {}, *pShimInterval {}, *pShimFeedback {}, *pShimTone {};
    // Reverb, delay and shimmer, by left, centre and right.
    std::array<std::array<std::atomic<float>*, 3>, 3> pSends {};

    // below.*, in the order they are declared.
    static constexpr std::size_t kBelows = 30;
    std::array<std::atomic<float>*, kBelows> pBelow {};
    std::atomic<float> *pDuck {}, *pDuckRelease {}, *pAttack {}, *pSustain {};
    std::atomic<float> *pTexType {}, *pTexLevel {}, *pTexBand {}, *pTexWidth {}, *pTexPan {}, *pTexDuck {}, *pTexStop {}, *pTexFade {};
    std::atomic<float> *pKeep {};
    std::atomic<float> *pMacroWidth {}, *pMacroDepth {}, *pMacroShimTex {}, *pShine {}, *pBright {};
    static constexpr std::size_t kGrains = 17;
    std::array<std::atomic<float>*, kGrains> pGrain {};
    // env.trigger, env.sens, then amount, a, d, s, r for width, pan, dist and tex (D-95).
    static constexpr std::size_t kEnvs = 22;
    std::array<std::atomic<float>*, kEnvs> pEnv {};

    // The chain, with each MIDI note taken at its own sample (D-95).
    void run (float* l, float* r, int len, int from, const juce::MidiBuffer& midi) noexcept;
    void route (juce::AudioBuffer<float>&, int n) noexcept;

    // Written by the audio thread; the window reads it too, through readParams().
    std::atomic<double> quartersPerBar { 4.0 }, tempo { 120.0 };
    void showScoop() noexcept
    {
        for (std::size_t n = 0; n < shownScoop.size(); ++n)
        {
            const auto d = chain.scoop().dip (int (n));
            shownScoop[n].store (d.band < 0 ? 0.0f : float (d.band + 1) * 100.0f + d.db, std::memory_order_relaxed);
        }
    }
    std::array<std::atomic<float>, px::Scoop::kDips> shownScoop {};     // the semitone and 1, times 100, and the dB
    std::atomic<float> shownSweep { 0.0f };
    std::atomic<int> shownHits { 0 };
    std::atomic<float> shownTexSound { 0.0f }, shownTexOpen { 0.0f };
    std::array<std::atomic<float>, 4> shownEnv {};
    std::array<std::atomic<int>, 4> shownStage {};
    struct ShownRun { std::atomic<float> height { 0.0f }, along { 0.0f }; std::atomic<int> line { 0 }; };
    std::array<ShownRun, std::size_t (kEnvelopes)> shownRun;
    void showRuns() noexcept
    {
        for (int n = 0; n < kEnvelopes; ++n)
        {
            auto& r = shownRun[std::size_t (n)];
            r.height.store (chain.shape (n).value(), std::memory_order_relaxed);
            r.along.store (chain.shape (n).at(), std::memory_order_relaxed);
            r.line.store (chain.shape (n).line(), std::memory_order_relaxed);
        }
    }

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (ParalluxProcessor)
};
