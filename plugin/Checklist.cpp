#include "Checklist.h"
#include "Console.h"

namespace
{
namespace C = px::ui::colour;
namespace L = px::checklist;
using px::ui::text;

juce::File& override()
{
    static juce::File f;
    return f;
}

const char* const kMarkNames[] { "", "Works", "Problem", "Skipped" };
const char* const kMarkWords[] { "", "WORKS", "PROBLEM", "SKIP" };
const char* const kMarkHelp[] {
    "",
    "Mark it as working for you. Press again to clear it.",
    "Mark it as a problem, and write about it in the form: what you did, and what you heard or saw. Press again to clear it.",
    "Mark it as not tried, or not something you can try. Press again to clear it."
};

juce::Colour markColour (L::Mark m)
{
    return m == L::Mark::works ? juce::Colour (0xff5fbf6a) : m == L::Mark::problem ? C::cancel : C::muted;
}

constexpr int kRowH = 50, kHeadH = 24, kButtonW = 64;

// A group's heading.
struct Head final : juce::Component
{
    explicit Head (juce::String t) : title (std::move (t)) { setTitle (title); setInterceptsMouseClicks (false, false); }
    void paint (juce::Graphics& g) override
    {
        text (g, title.toUpperCase(), 2.0f, float (getHeight()) - 8.0f, 10, C::gold, juce::Justification::centredLeft, 700, 2);
    }
    std::unique_ptr<juce::AccessibilityHandler> createAccessibilityHandler() override
    {
        return std::make_unique<juce::AccessibilityHandler> (*this, juce::AccessibilityRole::staticText);
    }
    juce::String title;
};
}

// One checkpoint: its title and what to do, and the three marks.
struct Checklist::Row final : juce::Component
{
    Row (Checklist& o, int i) : owner (o), item (i)
    {
        const auto& it = L::kItems[i];
        setTitle (it.title);
        setDescription (it.how);
        setHelpText (it.how);
        for (int m = 1; m <= 3; ++m)
        {
            auto& b = buttons[m - 1];
            b.setButtonText (kMarkWords[m]);
            b.setTitle (juce::String (it.title) + ": " + kMarkNames[m]);
            b.setDescription (kMarkHelp[m]);
            b.setHelpText (kMarkHelp[m]);
            b.setClickingTogglesState (false);
            b.onClick = [this, m] { owner.setMark (item, Mark (m)); };
            addAndMakeVisible (b);
        }
        refresh();
    }
    void refresh()
    {
        const auto now = owner.mark (item);
        for (int m = 1; m <= 3; ++m)
        {
            auto& b = buttons[m - 1];
            const bool on = int (now) == m;
            b.setToggleState (on, juce::dontSendNotification);
            b.setColour (juce::TextButton::buttonColourId, on ? markColour (Mark (m)) : juce::Colour (0xff1c1c21));
            b.setColour (juce::TextButton::buttonOnColourId, markColour (Mark (m)));
            b.setColour (juce::TextButton::textColourOffId, C::pale);
            b.setColour (juce::TextButton::textColourOnId, juce::Colours::black);
        }
        repaint();
    }
    void resized() override
    {
        for (int m = 0; m < 3; ++m)
            buttons[m].setBounds (getWidth() - (3 - m) * (kButtonW + 6), (getHeight() - 24) / 2, kButtonW, 24);
    }
    void paint (juce::Graphics& g) override
    {
        const auto now = owner.mark (item);
        g.setColour (markColour (now).withAlpha (now == Mark::none ? 0.0f : 1.0f));
        g.fillRoundedRectangle (0.0f, 8.0f, 3.0f, float (getHeight()) - 16.0f, 1.5f);
        const float w = float (getWidth() - 3 * (kButtonW + 6) - 18);
        text (g, L::kItems[item].title, 12.0f, 12.0f, 13, C::paper, juce::Justification::centredLeft, 700, 0.2f);
        g.setColour (C::inkSoft);
        g.setFont (px::ui::plex (11, 500));
        g.drawFittedText (L::kItems[item].how, juce::Rectangle<int> (12, 20, int (w), 28), juce::Justification::topLeft, 2, 0.95f);
        g.setColour (juce::Colours::white.withAlpha (0.07f));
        g.fillRect (0, getHeight() - 1, getWidth(), 1);
    }
    std::unique_ptr<juce::AccessibilityHandler> createAccessibilityHandler() override
    {
        return std::make_unique<juce::AccessibilityHandler> (*this, juce::AccessibilityRole::group);
    }
    Checklist& owner;
    const int item;
    juce::TextButton buttons[3];
};

Checklist::Checklist()
{
    setTitle ("Tester Checklist");
    setDescription ("The checkpoints for this beta. Mark each Works, Problem or Skipped as you try it; the marks are kept on this computer and go with your feedback.");
    load();
    bool every = false, fresh = false;
    for (int i = 0; i < L::kCount; ++i)
    {
        if (L::kItems[i].everyBeta && ! every) { every = true; rows.push_back (std::make_unique<Head> ("Every beta")); }
        if (! L::kItems[i].everyBeta && ! fresh) { fresh = true; rows.push_back (std::make_unique<Head> ("New in this beta")); }
        auto r = std::make_unique<Row> (*this, i);
        itemRows.push_back (r.get());
        rows.push_back (std::move (r));
    }
    for (auto& r : rows) content.addAndMakeVisible (*r);
    viewport.setViewedComponent (&content, false);
    viewport.setScrollBarsShown (true, false);
    viewport.setScrollBarThickness (8);
    viewport.getVerticalScrollBar().setColour (juce::ScrollBar::thumbColourId, C::paper.withAlpha (0.35f));
    addAndMakeVisible (viewport);
}

Checklist::~Checklist() = default;

std::unique_ptr<juce::AccessibilityHandler> Checklist::createAccessibilityHandler()
{
    return std::make_unique<juce::AccessibilityHandler> (*this, juce::AccessibilityRole::list);
}

juce::File Checklist::file()
{
    if (override() != juce::File()) return override();
    return juce::File::getSpecialLocation (juce::File::userApplicationDataDirectory).getChildFile ("Parallux").getChildFile ("Checklist.txt");
}

void Checklist::useFile (const juce::File& f) { override() = f; }

void Checklist::load()
{
    marks.clear();
    juce::StringArray lines;
    file().readLines (lines);
    for (const auto& line : lines)
    {
        const auto id = line.upToFirstOccurrenceOf ("=", false, false).trim();
        const auto word = line.fromFirstOccurrenceOf ("=", false, false).trim();
        for (int m = 1; m <= 3; ++m)
            if (id.isNotEmpty() && word == kMarkNames[m]) marks[id] = Mark (m);
    }
}

void Checklist::save() const
{
    // Every mark kept, this beta's or not: one tried in an earlier beta is still tried.
    juce::String out ("# Parallux tester checklist: the marks, kept on this computer.\n");
    for (const auto& [id, m] : marks) out << id << "=" << kMarkNames[int (m)] << "\n";
    file().getParentDirectory().createDirectory();
    file().replaceWithText (out);
}

Checklist::Mark Checklist::mark (int item) const
{
    if (item < 0 || item >= L::kCount) return Mark::none;
    const auto f = marks.find (L::kItems[item].id);
    return f == marks.end() ? Mark::none : f->second;
}

void Checklist::setMark (int item, Mark m)
{
    if (item < 0 || item >= L::kCount) return;
    const bool again = mark (item) == m;
    if (again || m == Mark::none) marks.erase (L::kItems[item].id);
    else marks[L::kItems[item].id] = m;
    save();
    itemRows[size_t (item)]->refresh();
    repaint();
    if (onChange) onChange();
    if (! again && m == Mark::problem && onProblem) onProblem (item);
}

int Checklist::tried() const
{
    int n = 0;
    for (int i = 0; i < L::kCount; ++i) n += mark (i) != Mark::none ? 1 : 0;
    return n;
}

juce::String Checklist::summary() const
{
    juce::StringArray by[4];
    for (int i = 0; i < L::kCount; ++i) by[int (mark (i))].add (L::kItems[i].title);
    juce::String s ("Checklist: " + juce::String (tried()) + " of " + juce::String (L::kCount) + " tried");
    for (int m : { 2, 1, 3, 0 })
        if (! by[m].isEmpty()) s << "\n" << (m == 0 ? juce::String ("Not yet") : juce::String (kMarkNames[m])) << ": " << by[m].joinIntoString (", ");
    return s;
}

juce::Button& Checklist::button (int item, Mark m) { return itemRows[size_t (item)]->buttons[int (m) - 1]; }

void Checklist::resized()
{
    viewport.setBounds (getLocalBounds().withTrimmedTop (22));
    const int w = viewport.getWidth() - 12;
    int y = 0;
    for (auto& r : rows)
    {
        const int h = dynamic_cast<Row*> (r.get()) != nullptr ? kRowH : kHeadH;
        r->setBounds (0, y, w, h);
        y += h;
    }
    content.setSize (w, y);
}

void Checklist::paint (juce::Graphics& g)
{
    text (g, "Mark each as you try it. The marks stay on this computer and go with every email you write here.", 2.0f, 8.0f, 11,
          C::inkSoft, juce::Justification::centredLeft, 500, 0.2f);
    text (g, juce::String (tried()) + " OF " + juce::String (L::kCount) + " TRIED", float (getWidth()), 8.0f, 10, C::gold, juce::Justification::centredRight, 700, 1);
}
