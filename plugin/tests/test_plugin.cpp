// The wrapper: saved projects, parameters reaching the chain, bus layouts, and
// the editor's controls. The DSP has its own tests; this is everything around it.
//
//   test_plugin [picture.png]     also saves a picture of the editor
#include "PluginEditor.h"
#include "PluginProcessor.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <initializer_list>
#include <memory>
#include <string>
#include <utility>
#include <vector>

namespace {

int fails = 0;
void check (bool ok, const std::string& what)
{
    std::printf ("%s  %s\n", ok ? "pass" : "FAIL", what.c_str());
    if (! ok) ++fails;
}

using Values = std::vector<std::pair<const char*, float>>;
using Audio = juce::AudioBuffer<float>;

// Every ID, in host order. The order is as permanent as the IDs: add at the end.
const std::vector<const char*> kIds {
    "macro.axis", "out.mix", "in.trim", "out.trim", "width.mode", "width.mid", "decorr.mid", "decorr.haas",
    "out.bassMono", "out.corrGuard", "out.limit",
    "width.low", "width.high", "decorr.low", "decorr.high", "split.lowMid", "split.midHigh" };

void set (ParalluxProcessor& p, const char* id, float v)
{
    auto* q = p.state().getParameter (id);
    q->setValueNotifyingHost (q->convertTo0to1 (v));
}

float get (ParalluxProcessor& p, const char* id) { return p.state().getRawParameterValue (id)->load(); }

void set (ParalluxProcessor& p, const Values& v) { for (auto& [id, x] : v) set (p, id, x); }

juce::MemoryBlock save (ParalluxProcessor& p) { juce::MemoryBlock m; p.getStateInformation (m); return m; }
void load (ParalluxProcessor& p, const juce::MemoryBlock& m) { p.setStateInformation (m.getData(), int (m.getSize())); }

juce::MemoryBlock blob (const juce::String& xml)
{
    juce::MemoryBlock m;
    if (auto e = juce::parseXML (xml)) juce::AudioProcessor::copyXmlToBinary (*e, m);
    return m;
}

// As the Phase 1 plugin wrote them: captured from that build, not made up.
juce::MemoryBlock phase1 (const char* mode, const char* width, const char* decorr, const char* haas)
{
    auto param = [] (const char* id, const char* v) { return juce::String ("<PARAM id=\"") + id + "\" value=\"" + v + "\"/>"; };
    return blob ("<PARALLUX stateVersion=\"1\">" + param ("decorr.haas", haas) + param ("decorr.mid", decorr)
                 + param ("in.trim", "0.0") + param ("macro.axis", "0.0") + param ("out.bassMono", "0.0")
                 + param ("out.corrGuard", "0.0") + param ("out.limit", "-0.2999999523162842") + param ("out.mix", "100.0")
                 + param ("out.trim", "0.0") + param ("width.mid", width) + param ("width.mode", mode) + "</PARALLUX>");
}

void prepare (ParalluxProcessor& p, int in, int out, int block, double rate = 48000.0)
{
    auto channels = [] (int n) { return n == 1 ? juce::AudioChannelSet::mono() : juce::AudioChannelSet::stereo(); };
    juce::AudioProcessor::BusesLayout b;
    b.inputBuses.add (channels (in));
    b.outputBuses.add (channels (out));
    check (p.setBusesLayout (b), "layout " + std::to_string (in) + " in, " + std::to_string (out) + " out is accepted");
    p.setRateAndBufferSizeDetails (rate, block);
    p.prepareToPlay (rate, block);
}

Audio noise (int channels, int n)
{
    Audio a (channels, n);
    unsigned rng = 1;
    for (int i = 0; i < n; ++i)
        for (int c = 0; c < channels; ++c)
        {
            rng = rng * 1664525u + 1013904223u;
            a.setSample (c, i, float (double (rng >> 8) / 8388608.0 - 1.0) * 0.2f);
        }
    return a;
}

Audio tone (double hz, int n)
{
    Audio a (2, n);
    for (int i = 0; i < n; ++i)
    {
        const double w = 6.283185307179586 * hz * i / 48000.0;
        a.setSample (0, i, float (0.2 * std::sin (w) + 0.1 * std::cos (w)));
        a.setSample (1, i, float (0.2 * std::sin (w) - 0.1 * std::cos (w)));
    }
    return a;
}

// Plays `in` through an already prepared plugin, in blocks.
Audio play (ParalluxProcessor& p, const Audio& in, int outs, int block)
{
    Audio out (outs, in.getNumSamples());
    juce::MidiBuffer midi;
    for (int pos = 0; pos < in.getNumSamples(); pos += block)
    {
        const int n = std::min (block, in.getNumSamples() - pos);
        Audio b (std::max (outs, in.getNumChannels()), n);
        b.clear();
        for (int c = 0; c < b.getNumChannels(); ++c)
        {
            // What a host leaves in a channel the plugin has no input for.
            if (c < in.getNumChannels()) b.copyFrom (c, 0, in, c, pos, n);
            else for (int i = 0; i < n; ++i) b.setSample (c, i, 0.77f);
        }
        p.processBlock (b, midi);
        for (int c = 0; c < outs; ++c) out.copyFrom (c, pos, b, c, 0, n);
    }
    return out;
}

double largest (const Audio& a, int ca, const Audio& b, int cb, int from = 0)
{
    double d = 0;
    for (int i = from; i < a.getNumSamples(); ++i)
        d = std::max (d, std::fabs (double (a.getSample (ca, i)) - b.getSample (cb, i)));
    return d;
}

double sideLevel (const Audio& a, int from)
{
    double e = 0;
    for (int i = from; i < a.getNumSamples(); ++i)
    {
        const double s = 0.5 * (a.getSample (0, i) - a.getSample (1, i));
        e += s * s;
    }
    return 10.0 * std::log10 (e / (a.getNumSamples() - from) + 1e-30);
}

void parameters()
{
    ParalluxProcessor p;
    std::vector<std::string> ids;
    for (auto* q : p.getParameters())
        if (auto* r = dynamic_cast<juce::AudioProcessorParameterWithID*> (q))
            ids.push_back (r->paramID.toStdString());
    check (ids == std::vector<std::string> (kIds.begin(), kIds.end()), "the parameter IDs and their order are the permanent ones");

    for (const char* id : kIds)
        if (auto* r = p.state().getParameter (id))
        {
            const bool late = std::find_if (kIds.begin() + 11, kIds.end(), [&] (auto* k) { return std::string (k) == id; }) != kIds.end();
            check (r->getVersionHint() == (late ? 2 : 1), std::string ("version hint of ") + id);
        }
    check (get (p, "split.lowMid") == 160.0f && get (p, "split.midHigh") == 3200.0f && get (p, "width.low") == 100.0f
           && get (p, "width.high") == 100.0f && get (p, "decorr.low") == 0.0f && get (p, "decorr.high") == 0.0f,
           "the new parameters have the playbook's defaults");
    const Values defaults { { "width.mid", 100.0f }, { "width.low", 100.0f }, { "width.high", 100.0f }, { "out.mix", 100.0f },
                            { "in.trim", 0.0f }, { "out.trim", 0.0f }, { "macro.axis", 0.0f }, { "split.lowMid", 160.0f },
                            { "split.midHigh", 3200.0f } };
    for (auto& [id, want] : defaults)
    {
        char text[96];
        std::snprintf (text, sizeof text, "%s starts at exactly %.9g (it is %.9g)", id, double (want), double (get (p, id)));
        check (get (p, id) == want, text);
    }
}

// Knob positions mean what they meant in Phase 1, or automation would move.
void mapping()
{
    struct R { const char* id; float lo, hi, step, skew; };
    for (const R r : { R { "macro.axis", -100, 100, 0.1f, 1 }, { "out.mix", 0, 100, 0.1f, 1 }, { "in.trim", -24, 24, 0.1f, 1 },
                       { "out.trim", -24, 24, 0.1f, 1 }, { "width.mid", 0, 200, 0.1f, 1 }, { "decorr.mid", 0, 100, 0.1f, 1 },
                       { "decorr.haas", 0, 25, 0.01f, 1 }, { "out.bassMono", 0, 300, 1, 0.6f }, { "out.limit", -3, 0, 0.1f, 1 } })
    {
        ParalluxProcessor p;
        const juce::NormalisableRange<float> old (r.lo, r.hi, r.step, r.skew);
        auto* q = p.state().getParameter (r.id);
        double worst = 0;
        bool sits = true;
        for (int i = 0; i <= 5000; ++i)
        {
            const float n = float (i) / 5000.0f;
            q->setValueNotifyingHost (n);
            const float got = get (p, r.id), was = old.snapToLegalValue (old.convertFrom0to1 (n));
            worst = std::max (worst, std::fabs (double (got) - was));
            // Set again from its own saved position, it has to stay put.
            q->setValueNotifyingHost (q->getValue());
            sits = sits && get (p, r.id) == got;
        }
        // Half way between two steps the two may round apart, by one step.
        check (worst <= r.step * 1.01, std::string ("positions mean what they did: ") + r.id + ", furthest " + std::to_string (worst));
        check (sits, std::string ("a value does not drift when set again: ") + r.id);
    }
}

void savedProjects()
{
    // A Phase 1 project, into a plugin that had been set to something else.
    struct Old { const char *mode, *width, *decorr, *haas; };
    for (const Old o : { Old { "0.0", "100.0", "0.0", "0.0" }, { "0.0", "37.3", "0.0", "0.0" },
                         { "2.0", "142.9", "63.7", "7.5" }, { "1.0", "81.1", "0.0", "0.0" } })
    {
        ParalluxProcessor p;
        set (p, { { "width.low", 11.0f }, { "width.high", 22.0f }, { "decorr.low", 33.0f }, { "decorr.high", 44.0f },
                  { "split.lowMid", 555.0f }, { "split.midHigh", 6666.0f } });
        load (p, phase1 (o.mode, o.width, o.decorr, o.haas));
        const std::string at = std::string ("Phase 1 project, width ") + o.width + ": ";
        check (get (p, "width.low") == get (p, "width.mid") && get (p, "width.high") == get (p, "width.mid"), at + "widths follow mid");
        check (get (p, "decorr.low") == get (p, "decorr.mid") && get (p, "decorr.high") == get (p, "decorr.mid"), at + "decorrelation follows mid");
        check (get (p, "split.lowMid") == 160.0f && get (p, "split.midHigh") == 3200.0f, at + "crossovers are at their defaults");
        check (std::fabs (get (p, "width.mid") - std::atof (o.width)) < 1e-3, at + "width itself is kept");

        // The sound: the same as the chain the Phase 1 plugin drove.
        prepare (p, 2, 2, 256);
        const Audio in = noise (2, 48000), got = play (p, in, 2, 256);
        px::Params one;
        one.widthMode = px::WidthMode (std::atoi (o.mode));
        one.width = get (p, "width.mid") / 100.0f; one.decorr = get (p, "decorr.mid") / 100.0f; one.haasMs = get (p, "decorr.haas");
        one.ceiling = juce::Decibels::decibelsToGain (get (p, "out.limit"));
        px::Chain c; c.prepare (48000.0, 256); c.setParams (one); c.snapSmoothers();
        Audio want = in;
        for (int i = 0; i < 48000; i += 256)
            c.process (want.getWritePointer (0) + i, want.getWritePointer (1) + i, std::size_t (std::min (256, 48000 - i)));
        check (largest (got, 0, want, 0) < 1e-6 && largest (got, 1, want, 1) < 1e-6, at + "it sounds as it did");

        // Saved again and reopened, it is a current project and changes no more.
        const auto again = save (p);
        ParalluxProcessor q;
        load (q, again);
        bool same = true;
        for (const char* id : kIds)
            if (get (p, id) != get (q, id))
            {
                same = false;
                std::printf ("FAIL  %s was %.9g, reopened as %.9g\n", id, double (get (p, id)), double (get (q, id)));
            }
        check (same, at + "it survives being saved again");
    }

    // A current project keeps what it was given, however unlike mid that is.
    {
        ParalluxProcessor p, q;
        Values v;
        float x = 3.0f;
        for (const char* id : kIds) { v.push_back ({ id, 0.0f }); (void) x; }
        for (auto* r : p.getParameters()) { x = std::fmod (x * 7.3f + 0.137f, 1.0f); r->setValueNotifyingHost (x); }
        load (q, save (p));
        for (const char* id : kIds) check (get (p, id) == get (q, id), std::string ("saved and reopened: ") + id);
        const auto xml = juce::AudioProcessor::getXmlFromBinary (save (p).getData(), int (save (p).getSize()));
        check (xml != nullptr && xml->getIntAttribute ("stateVersion") == 2, "projects are saved as version 2");
    }

    // Things that are not a project, or only part of one.
    {
        ParalluxProcessor p;
        set (p, "width.mid", 150.0f);
        load (p, blob ("<SOMETHINGELSE><PARAM id=\"width.mid\" value=\"20.0\"/></SOMETHINGELSE>"));
        check (get (p, "width.mid") == 150.0f, "another plugin's state changes nothing");
        const char junk[] = "not a project at all, just some bytes";
        p.setStateInformation (junk, int (sizeof junk));
        p.setStateInformation (junk, 0);
        p.setStateInformation (nullptr, 0);
        check (get (p, "width.mid") == 150.0f, "junk changes nothing");
        load (p, blob ("<PARALLUX><PARAM id=\"width.mid\" value=\"60.0\"/></PARALLUX>"));
        check (get (p, "width.low") == 60.0f && get (p, "width.high") == 60.0f, "a state with no version is completed the same way");
        load (p, blob ("<PARALLUX stateVersion=\"1\"><PARAM id=\"width.mid\"/><PARAM id=\"decorr.mid\" value=\"30.0\"/></PARALLUX>"));
        check (get (p, "width.low") == 100.0f && get (p, "decorr.low") == 30.0f, "a missing value falls back to the default");
        load (p, blob ("<PARALLUX stateVersion=\"2\"><PARAM id=\"width.mid\" value=\"60.0\"/><PARAM id=\"width.low\" value=\"0.0\"/></PARALLUX>"));
        check (get (p, "width.low") == 0.0f && get (p, "width.high") == 60.0f, "only what is missing is filled in");
        load (p, blob ("<PARALLUX/>"));
        check (get (p, "split.lowMid") == 160.0f, "an empty state is survived");
    }
}

void reachTheChain()
{
    // Each band's control moves its own tone and nobody else's.
    const double hz[3] { 40.0, 720.0, 14000.0 };
    const char* width[3] { "width.low", "width.mid", "width.high" };
    const char* decorr[3] { "decorr.low", "decorr.mid", "decorr.high" };
    for (int band = 0; band < 3; ++band)
        for (int t = 0; t < 3; ++t)
        {
            const Audio in = tone (hz[t], 48000);
            ParalluxProcessor p;
            set (p, width[band], 50.0f);
            prepare (p, 2, 2, 256);
            const double change = sideLevel (play (p, in, 2, 256), 24000) - sideLevel (in, 24000);
            check (std::fabs (change - (band == t ? -6.02 : 0.0)) < 0.1,
                   std::string (width[band]) + " on a " + std::to_string (int (hz[t])) + " Hz tone");

            ParalluxProcessor u;
            set (u, "width.mode", 2.0f);
            set (u, decorr[band], 100.0f);
            prepare (u, 1, 2, 256);
            Audio mono (1, 48000);
            for (int i = 0; i < 48000; ++i) mono.setSample (0, i, float (0.2 * std::sin (6.283185307179586 * hz[t] * i / 48000.0)));
            const double side = sideLevel (play (u, mono, 2, 256), 24000);
            check (band == t ? side > -20.0 : side < -55.0,
                   std::string (decorr[band]) + " on a " + std::to_string (int (hz[t])) + " Hz tone");
        }

    // The crossovers: a tone changes band when its crossover passes it.
    struct Split { const char *id, *width; double hz; float below, above; };
    for (const Split s : { Split { "split.lowMid", "width.low", 180.0, 40.0f, 800.0f },
                           { "split.midHigh", "width.high", 3000.0, 800.0f, 12000.0f } })
    {
        const Audio in = tone (s.hz, 48000);
        double level[2];
        for (int k = 0; k < 2; ++k)
        {
            ParalluxProcessor p;
            set (p, { { s.width, 0.0f }, { s.id, k == 0 ? s.below : s.above } });
            prepare (p, 2, 2, 256);
            level[k] = sideLevel (play (p, in, 2, 256), 24000) - sideLevel (in, 24000);
        }
        const bool low = std::string (s.id) == "split.lowMid";
        check (low ? level[0] > -1.0 && level[1] < -20.0 : level[0] < -20.0 && level[1] > -1.0, std::string (s.id) + " moves the crossover");
    }
}

void layouts()
{
    for (auto [in, out] : { std::pair { 1, 1 }, { 1, 2 }, { 2, 2 } })
    {
        ParalluxProcessor p;
        prepare (p, in, out, 256);
        const Audio src = noise (in, 24000), got = play (p, src, out, 256);
        const std::string at = std::to_string (in) + " in, " + std::to_string (out) + " out: ";
        bool exact = true;
        for (int c = 0; c < out; ++c) exact = exact && largest (got, c, src, std::min (c, in - 1)) == 0.0;
        check (exact, at + "the defaults are bit-exact in every channel");
    }
    {
        ParalluxProcessor p;
        juce::AudioProcessor::BusesLayout b;
        b.inputBuses.add (juce::AudioChannelSet::stereo());
        b.outputBuses.add (juce::AudioChannelSet::mono());
        check (! p.checkBusesLayoutSupported (b), "stereo in, mono out is refused");
    }

    const Values ultra { { "width.mode", 2.0f }, { "decorr.low", 100.0f }, { "decorr.mid", 100.0f }, { "decorr.high", 100.0f } };
    const Audio src = noise (1, 48000);
    {
        ParalluxProcessor p;
        set (p, ultra);
        prepare (p, 1, 2, 256);
        const Audio got = play (p, src, 2, 256);
        double fold = 0;
        for (int i = 0; i < 48000; ++i)
            fold = std::max (fold, std::fabs (0.5 * (double (got.getSample (0, i)) + got.getSample (1, i)) - src.getSample (0, i)));
        check (largest (got, 0, got, 1) > 0.1, "mono in, stereo out: Ultra makes it wide");
        check (fold < 1e-5, "mono in, stereo out: and its fold is the input");
    }
    {
        // A mono output can only be the fold. Half of the pair would be the
        // input with its decorrelated copy subtracted, which is a comb.
        ParalluxProcessor p;
        set (p, ultra);
        prepare (p, 1, 1, 256);
        check (largest (play (p, src, 1, 256), 0, src, 0) < 1e-5, "mono in, mono out: Ultra gives the fold");
    }

    // Blocks bigger than promised, and tiny ones.
    for (auto [in, out] : { std::pair { 1, 1 }, { 1, 2 }, { 2, 2 } })
    {
        ParalluxProcessor a, b;
        set (a, ultra); set (b, ultra);
        prepare (a, in, out, 64); prepare (b, in, out, 64);
        const Audio s = noise (in, 24000), x = play (a, s, out, 64), y = play (b, s, out, 5000);
        check (largest (x, 0, y, 0) < 1e-5 && largest (x, out - 1, y, out - 1) < 1e-5, "a block bigger than promised is handled");
        juce::MidiBuffer midi;
        Audio none (std::max (in, out), 0);
        a.processBlock (none, midi);
    }
}

void playback()
{
    // Every playback starts on the settings, not on a ramp towards them.
    const Audio in = noise (2, 48000);
    const Values v { { "width.low", 0.0f }, { "width.high", 160.0f }, { "in.trim", -6.0f }, { "split.lowMid", 300.0f } };
    ParalluxProcessor p;
    set (p, v);
    prepare (p, 2, 2, 256);
    const Audio first = play (p, in, 2, 256);
    p.releaseResources();
    p.prepareToPlay (48000.0, 256);
    const Audio second = play (p, in, 2, 256);
    check (largest (first, 0, second, 0) == 0.0 && largest (first, 1, second, 1) == 0.0, "two exports are identical");

    // Changed between plays: the next one starts on the new settings at once.
    set (p, { { "width.low", 100.0f }, { "width.mid", 0.0f }, { "width.high", 100.0f } });
    p.prepareToPlay (48000.0, 256);
    const Audio third = play (p, in, 2, 256);
    ParalluxProcessor q;
    set (q, v);
    set (q, { { "width.low", 100.0f }, { "width.mid", 0.0f }, { "width.high", 100.0f } });
    prepare (q, 2, 2, 256);
    check (largest (third, 0, play (q, in, 2, 256), 0) == 0.0, "settings changed while stopped are there from the first sample");

    ParalluxProcessor t;
    set (t, "out.trim", -20.0f);
    prepare (t, 2, 2, 256);
    const Audio quiet = play (t, in, 2, 256);
    check (std::fabs (quiet.getSample (0, 0) - 0.1f * in.getSample (0, 0)) < 1e-5f, "the first sample has the saved trim");

    ParalluxProcessor h;
    set (h, { { "width.mode", 2.0f }, { "decorr.low", 100.0f }, { "decorr.mid", 100.0f }, { "decorr.high", 100.0f }, { "decorr.haas", 20.0f } });
    prepare (h, 2, 2, 256);
    const Audio late = play (h, noise (2, 4800), 2, 256);
    const Audio src = noise (2, 4800);
    check (largest (late, 0, src, 0) > 0.01, "a saved Haas offset is heard");
    bool early = true;
    for (int i = 0; i < 900; ++i) early = early && std::fabs (late.getSample (0, i) - src.getSample (0, i)) < 1e-5f;
    check (early, "and its 20 ms is in place from the first sample");
    check (p.getLatencySamples() == px::Chain::latencySamples(), "the host is told the chain's latency");
}

void editor (const char* picture)
{
    ParalluxProcessor p;
    std::unique_ptr<juce::AudioProcessorEditor> e (p.createEditor());
    check (e != nullptr, "the editor opens");
    if (e == nullptr) return;

    std::vector<juce::Component*> controls;
    for (auto* c : e->getChildren())
        if (dynamic_cast<juce::Slider*> (c) != nullptr || dynamic_cast<juce::ComboBox*> (c) != nullptr)
            controls.push_back (c);
    check (controls.size() == kIds.size(), "every parameter has a control");

    std::vector<juce::String> titles, descriptions;
    for (auto* c : controls)
    {
        const std::string name = c->getTitle().toStdString();
        check (c->getTitle().isNotEmpty() && c->getDescription().isNotEmpty() && c->getHelpText().isNotEmpty(),
               "a title and a description: " + name);
        check (c->isAccessible() && c->createAccessibilityHandler() != nullptr, "an accessibility handler: " + name);
        check (! c->getBounds().isEmpty() && e->getLocalBounds().contains (c->getBounds()), "inside the window: " + name);
        check (c->getWidth() >= 70, "wide enough to read: " + name);
        for (auto* o : controls)
            check (o == c || ! o->getBounds().intersects (c->getBounds()), "not overlapping: " + name);
        for (auto* l : e->getChildren())
            if (auto* label = dynamic_cast<juce::Label*> (l); label != nullptr && label->getAttachedComponent() != c)
                if (label->getBounds().intersects (c->getBounds())) check (false, "covered by a label: " + name);
        titles.push_back (c->getTitle());
        descriptions.push_back (c->getDescription());
    }
    for (auto* list : { &titles, &descriptions })
    {
        std::sort (list->begin(), list->end());
        check (std::adjacent_find (list->begin(), list->end()) == list->end(), "no two controls are announced alike");
    }

    if (picture != nullptr)
    {
        juce::File f (juce::File::getCurrentWorkingDirectory().getChildFile (picture));
        f.deleteFile();
        juce::FileOutputStream s (f);
        juce::PNGImageFormat().writeImageToStream (e->createComponentSnapshot (e->getLocalBounds()), s);
    }
}

} // namespace

int main (int argc, char** argv)
{
    juce::ScopedJuceInitialiser_GUI init;
    parameters();
    mapping();
    savedProjects();
    reachTheChain();
    layouts();
    playback();
    editor (argc > 1 ? argv[1] : nullptr);
    if (fails > 0) std::printf ("\n%d failed\n", fails);
    else std::printf ("\nall good\n");
    return fails ? 1 : 0;
}
