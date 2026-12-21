#include "Feedback.h"
#include "Console.h"
#include "CrashLog.h"
#include "ParamInfo.h"
#include "PluginProcessor.h"
#include <juce_audio_processors/juce_audio_processors.h>
#include <algorithm>
#include <iterator>

namespace
{
namespace P = px::param;
namespace C = px::ui::colour;
using px::ui::plex;
using px::ui::text;

constexpr int kMaxLink = 2000;      // of the link as escaped, where a space counts as three

const char* const kinds[] { "A bug or crash", "How it sounds", "An idea", "Something else" };
const char* const setups[] { "Monitors", "Headphones", "A laptop or phone speaker", "A Bluetooth speaker", "More than one of these" };

void style (juce::TextButton& b, const P::Info& info, bool main)
{
    b.setButtonText (juce::String (info.name).toUpperCase());
    b.setTitle (info.name);
    b.setDescription (info.description);
    b.setHelpText (info.description);
    b.setColour (juce::TextButton::buttonColourId, main ? C::accent : juce::Colour (0xff2a2a30));
    b.setColour (juce::TextButton::textColourOffId, main ? juce::Colours::black : C::paper);
}

void style (juce::ComboBox& c, const P::Info& info, const char* const* items, int count)
{
    for (int i = 0; i < count; ++i) c.addItem (items[i], i + 1);
    c.setTextWhenNothingSelected ("Choose...");
    c.setTitle (info.name);
    c.setDescription (info.description);
    c.setHelpText (info.description);
    c.setColour (juce::ComboBox::backgroundColourId, juce::Colour (0xff18181c));
    c.setColour (juce::ComboBox::textColourId, C::paper);
    c.setColour (juce::ComboBox::outlineColourId, juce::Colours::white.withAlpha (0.18f));
    c.setColour (juce::ComboBox::arrowColourId, C::accent);
    c.setColour (juce::ComboBox::focusedOutlineColourId, C::accent);
}

juce::String chosen (const juce::ComboBox& c)
{
    return c.getSelectedId() > 0 ? c.getText() : juce::String ("(not said)");
}

// Every byte but the unreserved ones written as %XX, so the link survives any email program; lines
// end CR LF, as mail wants.
juce::String escaped (const juce::String& s)
{
    const auto utf8 = s.replace ("\r\n", "\n").replace ("\n", "\r\n").toStdString();
    juce::String out;
    for (unsigned char ch : utf8)
    {
        if (juce::CharacterFunctions::isLetterOrDigit (juce::juce_wchar (ch)) && ch < 128) out << juce::String::charToString (juce::juce_wchar (ch));
        else if (ch == '-' || ch == '_' || ch == '.' || ch == '~') out << juce::String::charToString (juce::juce_wchar (ch));
        else out << "%" << juce::String::toHexString (int (ch)).paddedLeft ('0', 2).toUpperCase();
    }
    return out;
}
}

Feedback::Feedback (ParalluxProcessor& p) : proc (p)
{
    setTitle (P::feedback.name);
    setDescription (P::feedback.description);
    style (kind, P::feedbackKind, kinds, int (std::size (kinds)));
    style (setup, P::feedbackSetup, setups, int (std::size (setups)));
    what.setMultiLine (true, true);
    what.setReturnKeyStartsNewLine (true);
    what.setTitle (P::feedbackText.name);
    what.setDescription (P::feedbackText.description);
    what.setHelpText (P::feedbackText.description);
    what.setTextToShowWhenEmpty ("What you did, what you heard or saw, and what you expected...", C::paper.withAlpha (0.4f));
    what.setFont (plex (14, 500));
    what.setColour (juce::TextEditor::backgroundColourId, juce::Colour (0xff18181c));
    what.setColour (juce::TextEditor::textColourId, C::paper);
    what.setColour (juce::TextEditor::outlineColourId, juce::Colours::white.withAlpha (0.18f));
    what.setColour (juce::TextEditor::focusedOutlineColourId, C::accent);
    what.onEscapeKey = [this] { if (onClose) onClose(); };
    style (email, P::feedbackEmail, true);
    style (gmail, P::feedbackGmail, false);
    style (copy, P::feedbackCopy, false);
    style (reports, P::crashReports, false);
    reports.setButtonText ("CRASH REPORTS");
    style (close, P::feedbackClose, false);
    email.onClick = [this] { send (false); };
    gmail.onClick = [this] { send (true); };
    copy.onClick = [this]
    {
        juce::SystemClipboard::copyTextToClipboard (message());
        say ("Copied: paste it into an email to " + juce::String (address) + ".");
    };
    reports.onClick = []
    {
        auto folder = px::crashlog::folder();
        folder.createDirectory();
        folder.startAsProcess();
    };
    close.onClick = [this] { if (onClose) onClose(); };
    for (juce::Component* c : std::initializer_list<juce::Component*> { &kind, &setup, &what, &email, &gmail, &copy, &reports, &close, &formButton, &listButton })
        addAndMakeVisible (c);

    // The testers' checklist (D-187): a Problem goes straight to the form, to be written about.
    style (formButton, P::feedbackFormTab, false);
    style (listButton, P::feedbackListTab, false);
    formButton.setButtonText ("FORM");
    formButton.onClick = [this] { showList (false); };
    listButton.onClick = [this] { showList (true); };
    list.onChange = [this] { tabs(); };
    list.onProblem = [this] (int item)
    {
        showList (false);
        if (kind.getSelectedId() == 0) kind.setSelectedId (1, juce::dontSendNotification);
        const auto head = "Checklist, " + juce::String (px::checklist::kItems[item].title) + ": ";
        if (! what.getText().contains (head))
            what.setText (what.getText().trimEnd() + (what.getText().trim().isEmpty() ? "" : "\n\n") + head, juce::dontSendNotification);
        what.grabKeyboardFocus();
        what.moveCaretToEnd();
    };
    addChildComponent (list);
    tabs();
}

void Feedback::tabs()
{
    listButton.setButtonText ("CHECKLIST " + juce::String (list.tried()) + "/" + juce::String (px::checklist::kCount));
    for (auto* b : { &formButton, &listButton })
    {
        const bool on = (b == &listButton) == showingList;
        b->setColour (juce::TextButton::buttonColourId, on ? C::gold : juce::Colour (0xff2a2a30));
        b->setColour (juce::TextButton::textColourOffId, on ? juce::Colours::black : C::paper);
    }
}

void Feedback::showList (bool on)
{
    showingList = on;
    list.setVisible (on);
    for (juce::Component* c : std::initializer_list<juce::Component*> { &kind, &setup, &what })
        c->setVisible (! on);
    tabs();
    repaint();
}

std::unique_ptr<juce::AccessibilityHandler> Feedback::createAccessibilityHandler()
{
    return std::make_unique<juce::AccessibilityHandler> (*this, juce::AccessibilityRole::dialogWindow);
}

juce::File Feedback::keptFolder()
{
    return juce::File::getSpecialLocation (juce::File::userApplicationDataDirectory).getChildFile ("Parallux").getChildFile ("Feedback");
}

juce::String Feedback::setupLines() const
{
    juce::StringArray lines;
    lines.add ("Parallux " + px::crashlog::label());
    lines.add ("Host: " + juce::String (juce::PluginHostType().getHostDescription()));
    lines.add ("System: " + juce::SystemStats::getOperatingSystemName());
    lines.add (proc.getSampleRate() > 0.0 ? "Playing at " + juce::String (proc.getSampleRate(), 0) + " Hz, blocks up to " + juce::String (proc.getBlockSize())
                                          : juce::String ("Not playing yet"));
    lines.add ("Preset: " + proc.shownPresetName());
    auto crashes = px::crashlog::folder().findChildFiles (juce::File::findFiles, false, "Crash *.txt");
    std::sort (crashes.begin(), crashes.end(), [] (const juce::File& a, const juce::File& b) { return a.getFileName() > b.getFileName(); });
    lines.add (crashes.isEmpty() ? juce::String ("Crash reports on this computer: none")
                                 : "Crash reports on this computer: " + juce::String (crashes.size()) + ", the newest " + crashes[0].getFileNameWithoutExtension()
                                       + " (attach it from Show Crash Reports)");
    return lines.joinIntoString ("\n");
}

juce::String Feedback::subject() const
{
    return "Parallux " + px::crashlog::label() + ": " + (kind.getSelectedId() > 0 ? kind.getText() : juce::String ("Feedback"));
}

juce::String Feedback::message() const { return messageWith (what.getText().trim()); }

juce::String Feedback::messageWith (const juce::String& words) const
{
    return "Kind: " + chosen (kind) + "\nListening on: " + chosen (setup)
         + "\n\nWhat happened:\n" + (words.isEmpty() ? juce::String ("(Only the checklist.)") : words)
         + "\n\n" + list.summary()
         + "\n\nAbout the setup:\n" + setupLines() + "\n";
}

juce::String Feedback::link() const      { return linkFrom ("mailto:" + juce::String (address) + "?subject="); }
juce::String Feedback::gmailLink() const { return linkFrom ("https://mail.google.com/mail/?view=cm&fs=1&to=" + juce::String (address) + "&su="); }

juce::String Feedback::linkFrom (const juce::String& upToSubject) const
{
    const auto head = upToSubject + escaped (subject()) + "&body=";
    const auto words = what.getText().trim();
    auto out = head + escaped (messageWith (words));
    for (int keep = words.length(); out.length() >= kMaxLink && keep > 0;)
    {
        keep = juce::jmax (0, keep - juce::jmax (1, (out.length() - kMaxLink) / 9));      // a letter is 9 characters at most, bar an emoji's 12
        out = head + escaped (messageWith (words.substring (0, keep).trimEnd() + "...\n(Cut short here. The whole of it was copied: paste it in.)"));
    }
    return out;
}

juce::String Feedback::emailProgram()
{
   #if JUCE_WINDOWS
    // AssocQueryStringW, loaded by hand: the names in windows.h clash with JUCE's.
    using Query = long (__stdcall*) (int, int, const wchar_t*, const wchar_t*, wchar_t*, unsigned long*);
    constexpr int isProtocol = 0x1000, executable = 2;
    juce::DynamicLibrary dll ("shlwapi.dll");
    if (auto query = reinterpret_cast<Query> (dll.getFunction ("AssocQueryStringW")))
    {
        wchar_t path[1024] = {};
        unsigned long size = 1024;
        if (query (isProtocol, executable, L"mailto", nullptr, path, &size) == 0) return juce::String (path);
    }
   #endif
    return {};
}

bool Feedback::isBrowser (const juce::String& program)
{
    const auto name = program.replaceCharacter ('\\', '/').fromLastOccurrenceOf ("/", false, false).upToLastOccurrenceOf (".", false, false).toLowerCase();
    return juce::StringArray { "chrome", "msedge", "firefox", "brave", "opera", "launcher", "vivaldi", "iexplore", "chromium", "arc" }.contains (name);
}

void Feedback::reopened()
{
    said.clear();
    repaint();
}

void Feedback::say (const juce::String& s)
{
    said = s;
    repaint();
    juce::AccessibilityHandler::postAnnouncement (s, juce::AccessibilityHandler::AnnouncementPriority::medium);
}

void Feedback::send (bool toGmail)
{
    showList (false);       // what is said about it is said on the form
    if (what.getText().trim().isEmpty() && list.tried() == 0)
    {
        showList (false);
        say ("Say what happened first.");
        what.grabKeyboardFocus();
        return;
    }
    const auto body = message();
    juce::SystemClipboard::copyTextToClipboard (body);
    const auto folder = keptFolder();
    folder.createDirectory();
    folder.getChildFile ("Feedback " + juce::Time::getCurrentTime().formatted ("%Y-%m-%d %H.%M.%S") + ".txt")
          .replaceWithText ("To: " + juce::String (address) + "\nSubject: " + subject() + "\n\n" + body);
    // "Opened" means only that Windows passed the link on, so the form never promises. An email link
    // bound for a browser mostly shows an empty tab: Gmail's goes instead (D-173).
    toGmail = toGmail || isBrowser (emailProgram());
    bool opened = juce::Process::openDocument (toGmail ? gmailLink() : link(), {});
    if (! opened && ! toGmail)
    {
        toGmail = true;
        opened = juce::Process::openDocument (gmailLink(), {});
    }
    const auto paste = "paste it into an email to " + juce::String (address) + ".";
    say (! opened ? "Nothing opened.\nIt is copied: " + paste
         : toGmail ? "Gmail should open in your browser with it written out, for you to send.\nNothing there? It is copied: " + paste
                   : "Your email program should open with it written out, for you to send.\nNothing there? Press Open Gmail. It is also copied.");
}

void Feedback::resized()
{
    const auto card = getLocalBounds().reduced (28, 22);
    const int x = card.getX() + 30, w = card.getWidth() - 60, half = (w - 20) / 2;
    kind.setBounds (x, card.getY() + 84, half, 30);
    setup.setBounds (x + half + 20, card.getY() + 84, half, 30);
    what.setBounds (x, card.getY() + 146, w, 120);
    const int by = card.getBottom() - 52, bw = (w - 40) / 5;
    email.setBounds (x, by, bw, 34);
    gmail.setBounds (x + (bw + 10), by, bw, 34);
    copy.setBounds (x + 2 * (bw + 10), by, bw, 34);
    reports.setBounds (x + 3 * (bw + 10), by, bw, 34);
    close.setBounds (x + 4 * (bw + 10), by, bw, 34);
    formButton.setBounds (x + w - 214, card.getY() + 16, 70, 28);
    listButton.setBounds (x + w - 138, card.getY() + 16, 138, 28);
    list.setBounds (x, card.getY() + 66, w, by - card.getY() - 66 - 12);
}

void Feedback::paint (juce::Graphics& g)
{
    g.fillAll (juce::Colour (0xff0b0b0e));
    const auto card = getLocalBounds().toFloat().reduced (28, 22);
    g.setColour (juce::Colours::black);
    g.fillRoundedRectangle (card, 10);
    g.setColour (C::paper);
    g.drawRoundedRectangle (card, 10, 3);
    g.setColour (C::paper.withAlpha (0.3f));
    g.drawRoundedRectangle (card.reduced (5), 7, 1);
    const float x = card.getX() + 30;
    // On the left, for the tabs on the right (D-187).
    text (g, "SEND FEEDBACK", x, card.getY() + 30, 20, C::gold, juce::Justification::centredLeft, 700, 0.5f);
    text (g, "To " + juce::String (address) + ", from your own email: nothing is sent without you.", x, card.getY() + 54, 12,
          px::ui::colour::boxSoft, juce::Justification::centredLeft, 500, 0.2f);
    if (showingList)
    {
        return;
    }
    text (g, "KIND", x, card.getY() + 74, 10, C::ink, juce::Justification::centredLeft, 700, 1);
    text (g, "LISTENING ON", float (setup.getX()), card.getY() + 74, 10, C::ink, juce::Justification::centredLeft, 700, 1);
    text (g, "WHAT HAPPENED", x, card.getY() + 136, 10, C::ink, juce::Justification::centredLeft, 700, 1);
    // What goes with it, on one line, so the tester sees what they are sending.
    auto lines = juce::StringArray::fromLines (setupLines());
    // Fitted to the card: a crash report's long name ran past its edge.
    g.setColour (C::inkSoft);
    g.setFont (plex (11, 500));
    g.drawFittedText ("Sent with it: " + lines[0] + ", " + lines[1].fromFirstOccurrenceOf (": ", false, false) + ", " + lines[2].fromFirstOccurrenceOf (": ", false, false)
                          + ". " + lines[5].upToFirstOccurrenceOf (" (", false, false) + ".",
                      juce::Rectangle<int> (int (x), int (card.getY()) + 274, int (card.getWidth()) - 60, 16), juce::Justification::centredLeft, 1, 0.85f);
    const auto told = juce::StringArray::fromLines (said);
    for (int i = 0; i < told.size(); ++i)
        text (g, told[i], x, card.getY() + 308 + 18 * float (i), 12, C::warn, juce::Justification::centredLeft, 600, 0.2f);
}
