#pragma once

// The EQ page (D-197), as its test page (web-proto/eq.html, D-196): the curve with a dot for each of the six bands, the
// sound going in and coming out behind it, and under it the chosen band's own controls.

#include "Console.h"
#include "DrawerParts.h"
#include "PluginProcessor.h"
#include "ParamInfo.h"

namespace px::ui {

// One band's controls, null where it has none, and how it is drawn.
struct EqBandInfo
{
    const char* name;
    const px::param::Info *on, *hz, *db, *octaves, *slope, *pick;
    juce::Colour colour;
};
const std::array<EqBandInfo, std::size_t (px::Eq::kBands)>& eqBands();

// The picture. Its dots are components of their own, so that Tab and a screen reader find them.
class EqGraph final : public juce::Component
{
public:
    explicit EqGraph (ParalluxProcessor&);
    ~EqGraph() override;
    void paint (juce::Graphics&) override;
    void resized() override;
    std::unique_ptr<juce::AccessibilityHandler> createAccessibilityHandler() override;

    int chosen() const noexcept { return band; }
    void choose (int);
    std::function<void()> onChange;
    void refresh();                                 // what is set, if it has changed
    void look();                                    // the sound now, for behind the curve

    float level (bool after, float hz) const;       // what is drawn there, dB: the sound coming out, or going in

    float xOf (float hz) const, hzAt (float x) const;
    float yOf (float db) const, dbAt (float y) const;
    juce::String words (int band) const;            // "2500 Hz, +3.0 dB, 1.00 oct"

    class Dot;
    Dot& dot (int b) { return *dots[std::size_t (b)]; }

    // By hand, each as one gesture: the band and the EQ are turned on with it.
    void put (const px::param::Info*, float value);
    void wider (int band, int steps);               // a bell's width, a cut's slope
    void back (int band);                           // to where it starts
    void flip (int band);                           // on or off

private:
    friend class Dot;
    static constexpr int kPoints = 124;
    void place();
    void rebuild();                                 // the lines, from what is set
    juce::RangedAudioParameter& param (const px::param::Info& i) const { return *proc.state().getParameter (i.id); }
    ParalluxProcessor& proc;
    std::vector<std::unique_ptr<Dot>> dots;
    px::EqSettings set;
    double rate = 48000.0;
    int band = 2;
    juce::Path all, one;
    // The sound, in and out: each point's level, smoothed, 0 to 1 of the picture's height.
    struct Line { std::array<float, std::size_t (kPoints)> power {}, height {}; };
    Line in, out;
    bool heard = false;
    unsigned lastCount = 0;
    int still = 0;
    std::vector<float> real, imag, window;
    void measure (int left, int right, Line&);
};

class EqGraph::Dot final : public juce::Component
{
public:
    Dot (EqGraph&, int band);
    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;
    void mouseDoubleClick (const juce::MouseEvent&) override;
    void mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails&) override;
    bool keyPressed (const juce::KeyPress&) override;
    void focusGained (FocusChangeType) override;
    void focusLost (FocusChangeType) override { repaint(); }
    std::unique_ptr<juce::AccessibilityHandler> createAccessibilityHandler() override;
    void press (juce::Point<float> inGraph);
    void moveTo (juce::Point<float> inGraph);
    void letGo();
    const int band;

private:
    EqGraph& graph;
    juce::Point<float> from;
    float hz = 0.0f, db = 0.0f, turned = 0.0f;
    bool pressed = false, moving = false;
};

class EqPanel final : public juce::Component
{
public:
    explicit EqPanel (ParalluxProcessor&);
    ~EqPanel() override;
    void paint (juce::Graphics&) override;
    void resized() override;
    std::unique_ptr<juce::AccessibilityHandler> createAccessibilityHandler() override;

    EqGraph& graph() noexcept { return picture; }
    void show (int band);
    void refresh();
    void tick();                                    // thirty times a second, from the window's own clock (Console::tick)
    juce::String hint() const;                      // the line at the top right

private:
    struct Own { int band; juce::Component* control; const char* label; };
    ParalluxProcessor& proc;
    EqGraph picture;
    std::unique_ptr<PanelButton> whole, flat;
    std::vector<std::unique_ptr<juce::Button>> picks, switches;
    std::vector<std::unique_ptr<juce::Component>> controls;
    std::vector<Own> own;
    juce::String hintShown;
    px::EqSettings drawn;
    int ticks = 0, heldFor = 0;
};

} // namespace px::ui
