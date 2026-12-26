#pragma once

// The Envelopes page (D-194), as its test page (web-proto/envelope.html, D-191): four envelopes, one large graph whose
// dots and lines are dragged, and for each what it moves, where that knob sits and how far it goes.

#include "Console.h"
#include "PluginProcessor.h"
#include "ParamInfo.h"

namespace px::ui {

// The chosen envelope's shape. Its dots and rings are components of their own, so that Tab and a screen reader find them.
class EnvGraph final : public juce::Component
{
public:
    explicit EnvGraph (ParalluxProcessor&);
    ~EnvGraph() override;
    void paint (juce::Graphics&) override;
    void resized() override;
    void mouseDoubleClick (const juce::MouseEvent&) override;
    std::unique_ptr<juce::AccessibilityHandler> createAccessibilityHandler() override;

    void show (int n);                              // which of the four
    int shown() const noexcept { return which; }
    void refresh();                                 // what is set, if it has changed

    using Envelope = ParalluxProcessor::Envelope;
    const Envelope& envelope() const noexcept { return env; }
    void set (const Envelope&, bool done = true);   // done: the end of a move, so the host is told
    int chosen() const noexcept { return dot; }     // the dot the fields below are for, from 1
    void choose (int i);
    std::function<void()> onChange;
    // Thirty times a second, from the window's own clock (Console::tick): what moves here is then in the same frame as
    // the meters, where a clock of its own made a second one.
    void tick();

    // Where each dot is: x where its line ends, out where the next begins (past the stretch it holds for), y its level.
    struct At { float x, y, out; };
    struct Layout { float scale; std::array<At, std::size_t (px::Shape::kMost)> at; };
    Layout layout() const;
    float top() const noexcept { return 24.0f; }
    float foot() const noexcept { return float (getHeight()) - 22.0f; }
    void addAt (float x);                           // a dot on the line there, which stays as it is
    void remove (int i);
    std::optional<juce::Point<float>> runner() const;   // the white dot, or nothing while it rests

    class Handle;
    Handle& handle (bool ring, int i);              // i from 1

private:
    friend class Handle;
    void place();
    void redraw() { stale = true; repaint(); }
    void draw (juce::Graphics&) const;              // all but what moves by itself: kept as a picture
    juce::Image kept;
    float keptAt = 0.0f;
    bool stale = true;
    juce::String now() const;                       // the knob's value, moved as it is
    int ticks = 0;
    ParalluxProcessor& proc;
    std::vector<std::unique_ptr<Handle>> dots, rings;
    Envelope env;
    int which = 0, dot = 1;
    float held = 0.0f;                              // the scale while a dot is dragged, or 0
    std::optional<juce::Point<float>> drawnAt;
    juce::String drawnNow;
};

class EnvGraph::Handle final : public juce::Component
{
public:
    Handle (EnvGraph&, bool ring, int i);
    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;
    void mouseDoubleClick (const juce::MouseEvent&) override;
    bool keyPressed (const juce::KeyPress&) override;
    void focusGained (FocusChangeType) override;
    void focusLost (FocusChangeType) override { repaint(); }
    std::unique_ptr<juce::AccessibilityHandler> createAccessibilityHandler() override;
    void moveTo (juce::Point<float> inGraph);       // since it was pressed
    void press (juce::Point<float> inGraph);
    void letGo();
    const bool ring;
    const int index;

private:
    EnvGraph& graph;
    px::Shape was;
    juce::Point<float> from;
    float scale = 1.0f;
    bool dragging = false, moved = false;
};

class EnvPanel final : public juce::Component
{
public:
    explicit EnvPanel (ParalluxProcessor&);
    ~EnvPanel() override;
    void paint (juce::Graphics&) override;
    void resized() override;
    std::unique_ptr<juce::AccessibilityHandler> createAccessibilityHandler() override;

    void show (int n);
    EnvGraph& graph() noexcept { return *picture; }
    juce::ComboBox& menu() noexcept { return knobs; }
    juce::Slider& sits() noexcept;
    void assign (px::Params::Knob);                 // by hand: made to be heard, and with an Amount
    juce::String hint() const;                      // what it does as set, in a line
    void refresh();
    void tick();

private:
    class Sits;
    void give (std::unique_ptr<juce::Button>, juce::Rectangle<int>);
    void field (juce::Label&, const px::param::Info&, juce::Rectangle<int>, std::function<void (px::Shape&, int, float)>);
    ParalluxProcessor& proc;
    std::vector<std::unique_ptr<juce::Button>> tabs, buttons;
    juce::Button *hold = nullptr, *once = nullptr, *holdHere = nullptr, *add = nullptr, *take = nullptr;
    juce::ComboBox knobs;
    std::unique_ptr<Sits> sitsAt;
    std::vector<std::unique_ptr<Dial>> amounts;
    std::unique_ptr<EnvGraph> picture;
    juce::Label time, level, bend;
    juce::String raised, hintShown;
    int ticks = 0;
    std::array<float, 4> bars {};
    std::array<int, 4> onKnob { -1, -1, -1, -1 };
};

} // namespace px::ui
