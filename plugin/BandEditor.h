#pragma once

#include "PluginProcessor.h"
#include "ParamInfo.h"

#include <array>
#include <functional>

// How much of each band is heard at a frequency, 0 to 1: the LR4 crossovers of
// dsp/engine/crossover.h, including what the sample rate does to them near the
// top. test_plugin holds it against the real splitter.
struct BandCurve
{
    BandCurve (double lowMidHz, double midHighHz, double sampleRate);
    std::array<double, 3> at (double hz) const;

private:
    double rate, g1, g2;
};

// The para-EQ style band editor (playbook, Stage C screen 2), as a plain panel of
// the listening build. The curve's height is width: 0 at the bottom, 200% at the
// top. It only moves parameters that have knobs of their own.
class BandEditor final : public juce::Component, private juce::Timer
{
public:
    explicit BandEditor (ParalluxProcessor&);
    ~BandEditor() override = default;

    // A band was clicked or reached by keyboard: 0 low, 1 mid, 2 high.
    std::function<void (int)> onFocus;
    int focusedBand() const { return focused; }
    void focusBand (int);

    static juce::Colour bandColour (int band);

    // The drawer's Field page (step 4b) draws it as wireframe 2 does: on black, the bands filled,
    // a white line for what they add up to, the crossovers as handles with their frequency. The
    // listening editor keeps the plain look until it goes.
    void useDrawerLook();

    void paint (juce::Graphics&) override;
    void resized() override;
    void mouseDown (const juce::MouseEvent&) override;

    // A node (a band's width, dragged up and down) or a handle (a crossover,
    // dragged sideways).
    class Grip final : public juce::Component
    {
    public:
        Grip (BandEditor&, const px::param::Info& parameter, const px::param::Info& spoken, int band, bool sideways);
        ~Grip() override;

        float value() const { return current; }
        void set (float);                        // one complete change
        void nudge (int steps);

        void paint (juce::Graphics&) override;
        void mouseDown (const juce::MouseEvent&) override;
        void mouseDrag (const juce::MouseEvent&) override;
        void mouseUp (const juce::MouseEvent&) override;
        void mouseDoubleClick (const juce::MouseEvent&) override;
        bool keyPressed (const juce::KeyPress&) override;
        void focusGained (FocusChangeType) override;
        void focusLost (FocusChangeType) override { repaint(); }
        std::unique_ptr<juce::AccessibilityHandler> createAccessibilityHandler() override;

        juce::RangedAudioParameter& param;

    private:
        void endDrag();

        BandEditor& owner;
        const int band;
        const bool sideways;
        float current = 0.0f, from = 0.0f;
        juce::Point<float> grabbed;
        bool dragging = false;
        juce::ParameterAttachment attachment;
    };

private:
    void timerCallback() override;
    void place();
    void paintDrawer (juce::Graphics&);
    juce::Rectangle<float> plot() const;
    float xOf (double hz) const;
    double hzAt (float x) const;
    float yOf (double percent) const;

    ParalluxProcessor& proc;
    Grip low, mid, high, lowMid, midHigh;
    int focused = 1;
    bool split = false;
    int solo = 0;            // 0 off, or the band it is on, counted from 1
    double shownRate = 0.0;
    bool drawer = false;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (BandEditor)
};
