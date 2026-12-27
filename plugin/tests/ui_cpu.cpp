// What the window costs (Stage F step 5b): the real editor on the desktop, JUCE's own message loop
// driving its timers and painting, and audio played through the processor in real time on its own
// thread, as a host would. It measures the CPU time of the message thread (where the timers run and
// everything is painted) and of the whole process less the audio thread, against the wall clock,
// in each scenario; the plan's budget is 2% of a core (playbook, Stage F, "Final art").
//
// Not a ctest: it depends on the machine and what else runs on it. Run it with the release build:
//   build\plugin\tests\Release\ui_cpu.exe [seconds per scenario, default 8]

#include "PluginEditor.h"
#include "PluginProcessor.h"
#include "Drawer.h"
#include "EnvPanel.h"
#include "UserSettings.h"

#include <windows.h>
#include <tlhelp32.h>

#include <algorithm>
#include <atomic>
#include <cmath>
#include <cstdio>
#include <functional>
#include <random>
#include <thread>
#include <vector>

namespace {

// Threads' time in cycles, which Windows counts exactly (its thread times come in 15.6 ms ticks,
// too coarse for a 2% budget), turned into seconds at the rate the cycle counter runs.
double cyclesPerSecond = 1.0;

double cpuSeconds (HANDLE thread)
{
    ULONG64 cycles = 0;
    if (! QueryThreadCycleTime (thread, &cycles)) return 0.0;
    return double (cycles) / cyclesPerSecond;
}

// Every thread of this process, whatever started it (the graphics back end has its own).
double processSeconds()
{
    double sum = 0.0;
    HANDLE snap = CreateToolhelp32Snapshot (TH32CS_SNAPTHREAD, 0);
    if (snap == INVALID_HANDLE_VALUE) return 0.0;
    THREADENTRY32 te { sizeof (THREADENTRY32) };
    for (BOOL ok = Thread32First (snap, &te); ok; ok = Thread32Next (snap, &te))
        if (te.th32OwnerProcessID == GetCurrentProcessId())
            if (HANDLE h = OpenThread (THREAD_QUERY_LIMITED_INFORMATION, FALSE, te.th32ThreadID))
            {
                sum += cpuSeconds (h);
                CloseHandle (h);
            }
    CloseHandle (snap);
    return sum;
}

void calibrate()
{
    // Busy for a quarter of a second on this thread: cycles against the wall clock.
    ULONG64 c0 = 0, c1 = 0;
    QueryThreadCycleTime (GetCurrentThread(), &c0);
    const double t0 = juce::Time::getMillisecondCounterHiRes();
    volatile double x = 0.0;
    while (juce::Time::getMillisecondCounterHiRes() - t0 < 250.0) x = x + 1.0;
    QueryThreadCycleTime (GetCurrentThread(), &c1);
    cyclesPerSecond = double (c1 - c0) / ((juce::Time::getMillisecondCounterHiRes() - t0) / 1000.0);
}

struct Scenario
{
    const char* name;
    std::function<void()> enter;
    bool sweep = false;
    bool silent = false;
    bool still = false;          // nothing on screen moves: 2% flat, not the floor and 2%
};

// The floor (D-128): this same program run as a bare window animating at 30 Hz, its process
// figure read from what it prints. -1 if it could not be measured.
double measureFloor (double seconds)
{
    juce::ChildProcess child;
    const auto self = juce::File::getSpecialLocation (juce::File::currentExecutableFile).getFullPathName();
    if (! child.start (juce::StringArray { self, juce::String (seconds), "floor" })) return -1.0;
    const auto out = child.readAllProcessOutput();
    const int at = out.indexOf ("process");
    return at < 0 ? -1.0 : out.substring (at + 7).trim().getDoubleValue();
}
double floorPercent = -1.0;

class Run final : private juce::Timer
{
public:
    Run (ParalluxProcessor& p, ParalluxEditor& e, double secondsEach, juce::String only) : proc (p), editor (e), each (secondsEach)
    {
        mainThread = OpenThread (THREAD_QUERY_INFORMATION, FALSE, GetCurrentThreadId());
        auto& front = *editor.frontPanel();
        auto drawerPage = [&front] (int page) { return [&front, page] { front.openDrawer (true); front.advancedDrawer().show (page); }; };
        const char* pages[] { "drawer: Field", "drawer: Room", "drawer: L C R", "drawer: Texture", "drawer: Grains", "drawer: Envelopes", "drawer: Below", "drawer: EQ", "drawer: Meters" };
        list.push_back ({ "front, no sound", [&front] { front.openDrawer (false); }, false, true });
        list.push_back ({ "front, world hidden", [&front] { front.openDrawer (false); front.screen().setVisible (false); } });
        list.push_back ({ "front, Axis still", [&front] { front.openDrawer (false); front.screen().setVisible (true); } });
        list.push_back ({ "front, sweeping, world hidden", [&front] { front.openDrawer (false); front.screen().setVisible (false); }, true });
        list.push_back ({ "front, Axis sweeping", [&front] { front.openDrawer (false); front.screen().setVisible (true); }, true });
        for (int pg = 0; pg < 9; ++pg) list.push_back ({ pages[pg], drawerPage (pg) });
        // All four on a knob and started again and again, so the white dot, the bars and the value never rest.
        list.push_back ({ "drawer: Envelopes, four playing", [this, drawerPage]
        {
            using K = px::Params::Knob;
            const K on[] { K::pan, K::width, K::send, K::bright };
            for (int n = 0; n < 4; ++n)
            {
                px::Shape s; s.ms[1] = 400.0f; s.ms[2] = 600.0f;
                proc.setEnvelope (n, { on[n], s });
                proc.state().getParameter ("env." + juce::String (n + 1) + ".amount")->setValueNotifyingHost (0.8f);
            }
            auto* t = proc.state().getParameter ("env.trigger");
            t->setValueNotifyingHost (t->convertTo0to1 (2.0f));
            notes = true;
            drawerPage (5)();
        } });
        list.push_back ({ "drawer: Below, Axis sweeping", [this, drawerPage]
        {
            notes = false;
            for (int n = 0; n < 4; ++n) proc.setEnvelope (n, {});
            drawerPage (6)();
        }, true });
        list.push_back ({ "drawer: Room, no sound", drawerPage (1), false, true });
        list.push_back ({ "window minimised", [this, &front] { front.openDrawer (false); if (auto* peer = editor.getPeer()) peer->setMinimised (true); }, false, false, true });
        list.push_back ({ "window minimised, Axis sweeping", [] {}, true, false, true });
        // Only the scenarios whose names contain this, if it is given.
        if (only.isNotEmpty())
            list.erase (std::remove_if (list.begin(), list.end(), [&] (const Scenario& x) { return ! juce::String (x.name).containsIgnoreCase (only); }), list.end());
        audio = std::thread ([this] { play(); });
        begin (0);
        startTimer (50);
    }

    ~Run() override
    {
        stopTimer();
        running = false;
        if (audio.joinable()) audio.join();
        if (mainThread != nullptr) CloseHandle (mainThread);
    }

    bool failed = false;

private:
    void begin (int i)
    {
        at = i;
        list[size_t (i)].enter();
        sweeping = list[size_t (i)].sweep;
        silent = list[size_t (i)].silent;
        warm = true;
        started = juce::Time::getMillisecondCounterHiRes();
    }

    void timerCallback() override
    {
        const double now = juce::Time::getMillisecondCounterHiRes();
        if (warm && now - started > 1000.0)
        {
            // A second to settle (the drawer opening, the Axis catching up), then measure.
            warm = false;
            started = now;
            ui0 = cpuSeconds (mainThread);
            all0 = processSeconds() - audioSeconds.load();
            return;
        }
        if (warm || now - started < each * 1000.0) return;
        const double wall = (now - started) / 1000.0;
        const double ui = 100.0 * (cpuSeconds (mainThread) - ui0) / wall;
        const double all = 100.0 * (processSeconds() - audioSeconds.load() - all0) / wall;
        // Still: 2% flat. Moving: 2% above the floor (D-128).
        const double budget = list[size_t (at)].still || floorPercent < 0.0 ? 2.0 : floorPercent + 2.0;
        const bool over = all > budget;
        failed = failed || over;
        std::printf ("%-32s message thread %5.2f%%   process less audio %5.2f%%   budget %4.2f%%  %s\n", list[size_t (at)].name, ui, all, budget, over ? "OVER" : "ok");
        std::fflush (stdout);
        if (at + 1 < int (list.size())) begin (at + 1);
        else { stopTimer(); juce::MessageManager::getInstance()->stopDispatchLoop(); }
    }

    void play()
    {
        // 10 ms blocks of quiet noise in real time, as a host's audio thread; the Axis moved from
        // here while sweeping, as host automation is.
        HANDLE self = OpenThread (THREAD_QUERY_INFORMATION, FALSE, GetCurrentThreadId());
        std::mt19937 rng (7);
        std::uniform_real_distribution<float> u (-0.2f, 0.2f);
        juce::AudioBuffer<float> b (2, 480);
        juce::MidiBuffer midi;
        auto* axis = proc.state().getParameter ("macro.axis");
        auto next = std::chrono::steady_clock::now();
        double phase = 0.0;
        int blocks = 0;
        while (running)
        {
            for (int c = 0; c < 2; ++c) for (int i = 0; i < 480; ++i) b.setSample (c, i, silent ? 0.0f : u (rng));
            if (sweeping)
            {
                phase += 0.01 / 8.0;                    // end to end and back in 16 s
                const double t = std::fmod (phase, 2.0);
                axis->setValueNotifyingHost (float (t < 1.0 ? t : 2.0 - t));
            }
            midi.clear();
            if (notes && ++blocks % 90 == 0)
            {
                midi.addEvent (juce::MidiMessage::noteOn (1, 60, (juce::uint8) 100), 0);
                midi.addEvent (juce::MidiMessage::noteOff (1, 60), 1);
            }
            proc.processBlock (b, midi);
            audioSeconds.store (cpuSeconds (self));
            next += std::chrono::milliseconds (10);
            std::this_thread::sleep_until (next);
        }
        CloseHandle (self);
    }

    ParalluxProcessor& proc;
    ParalluxEditor& editor;
    const double each;
    std::vector<Scenario> list;
    int at = 0;
    bool warm = true;
    double started = 0.0, ui0 = 0.0, all0 = 0.0;
    HANDLE mainThread = nullptr;
    std::thread audio;
    std::atomic<bool> running { true }, sweeping { false }, silent { false }, notes { false };
    std::atomic<double> audioSeconds { 0.0 };
};

} // namespace

int main (int argc, char** argv)
{
    juce::ScopedJuceInitialiser_GUI init;
    // Motion on, whatever is saved for the person running it; PX_REDUCED=1 measures reduced motion.
    px::ui::keepSettingsInMemory();
    px::ui::setReducedMotion (std::getenv ("PX_REDUCED") != nullptr, false);
    px::ui::setWelcomeSeen (true, false);
    px::ui::setWindowScale (1.0f, false);
    calibrate();
    const double each = argc > 1 ? juce::jmax (2.0, std::atof (argv[1])) : 12.0;
    ParalluxProcessor proc;
    proc.setRateAndBufferSizeDetails (48000.0, 480);
    proc.prepareToPlay (48000.0, 480);
    if (argc > 2 && juce::String (argv[2]).startsWith ("floor"))
    {
        // The floor: a bare JUCE window the same size, nothing of ours in it, repainting one small
        // square (or, "floor big", a 720 x 468 area) 30 times a second; "floor still", nothing at all.
        // What a frame costs here at all. Settles for a second, then measures.
        struct Bare final : juce::Component, juce::Timer
        {
            explicit Bare (bool b, bool moving) : big (b) { setOpaque (true); setSize (1240, 820); if (moving) startTimerHz (std::getenv ("PX_HZ") ? std::atoi (std::getenv ("PX_HZ")) : 30); }
            void paint (juce::Graphics& g) override
            {
                if (mode == 1) g.drawImageTransformed (back, {});
                else if (mode == 2) g.drawImageAt (back, 0, 0);
                else if (mode == 3) { for (auto r : g.getClipBounds().isEmpty() ? juce::RectangleList<int>() : juce::RectangleList<int> (g.getClipBounds())) g.drawImage (back, r.toFloat(), juce::RectanglePlacement::doNotResize); }
                else g.fillAll (juce::Colour (0xff202024));
                g.setColour (juce::Colour (0xff000000 | juce::uint32 (n * 2654435761u))); g.fillRect (area()); }
            juce::Rectangle<int> area() const { return big ? juce::Rectangle<int> (260, 88, 720, 468) : juce::Rectangle<int> (145, 176, 52, 52); }
            void timerCallback() override { ++n; repaint (area()); if (multi) { repaint (39, 77, 180, 52); repaint (0, 150, 140, 410); repaint (734, 574, 154, 36); repaint (1035, 46, 168, 108); }
                for (int i = 0; i < blocks; ++i) repaint (260 + (i * 37) % 700, 88 + ((i * 53) / 7) % 450, 9, 9); }
            int blocks = std::getenv ("PX_BLOCKS") ? std::atoi (std::getenv ("PX_BLOCKS")) : 0;
            bool big; juce::uint32 n = 0; int mode = 0; bool multi = false; juce::Image back;
        } bare (juce::String (argv[2]).contains ("big"), juce::String (argv[2]) != "floor still");
        // "floor image", "floor image at", "floor image part": the same, over a window-sized picture.
        // "floor multi": four more small areas each frame, apart from each other, as a sweep has.
        bare.multi = juce::String (argv[2]).contains ("multi");
        bare.mode = juce::String (argv[2]).contains ("image part") ? 3 : juce::String (argv[2]).contains ("image at") ? 2 : juce::String (argv[2]).contains ("image") ? 1 : 0;
        if (bare.mode != 0)
        {
            bare.back = juce::Image (juce::Image::ARGB, 1240, 820, true);
            juce::Graphics b (bare.back);
            b.setGradientFill (juce::ColourGradient (juce::Colours::darkgrey, 0, 0, juce::Colours::black, 0, 820, false));
            b.fillAll();
        }
        bare.addToDesktop (juce::ComponentPeer::windowHasTitleBar | juce::ComponentPeer::windowAppearsOnTaskbar);
        bare.setVisible (true);
        bare.setTopLeftPosition (0, 0);
        HANDLE main = OpenThread (THREAD_QUERY_INFORMATION, FALSE, GetCurrentThreadId());
        double t0 = 0.0, ui0 = 0.0, all0 = 0.0;
        juce::Timer::callAfterDelay (1000, [&] { t0 = juce::Time::getMillisecondCounterHiRes(); ui0 = cpuSeconds (main); all0 = processSeconds(); });
        juce::Timer::callAfterDelay (int (1000.0 + each * 1000.0), [&]
        {
            const double wall = (juce::Time::getMillisecondCounterHiRes() - t0) / 1000.0;
            std::printf ("bare window, %-12s message thread %5.2f%%   process %5.2f%%\n", argv[2],
                         100.0 * (cpuSeconds (main) - ui0) / wall, 100.0 * (processSeconds() - all0) / wall);
            juce::MessageManager::getInstance()->stopDispatchLoop();
        });
        juce::MessageManager::getInstance()->runDispatchLoop();
        CloseHandle (main);
        return 0;
    }
    std::unique_ptr<juce::AudioProcessorEditor> made (proc.createEditor());
    auto* editor = dynamic_cast<ParalluxEditor*> (made.get());
    if (editor == nullptr) { std::printf ("no editor\n"); return 1; }
    editor->setTopLeftPosition (80, 80);
    editor->addToDesktop (juce::ComponentPeer::windowHasTitleBar | juce::ComponentPeer::windowAppearsOnTaskbar);
    editor->setVisible (true);
    // PX_SCALE=0.75 and so on: the window at that size, as the host's own scaling would show it.
    if (const char* sc = std::getenv ("PX_SCALE")) editor->setScaleFactor (float (std::atof (sc)));
    // PX_SIZE=1.5 and so on: the window's own size setting (D-130), as the corner or the menu sets it.
    if (const char* sz = std::getenv ("PX_SIZE")) editor->setScale (float (std::atof (sz)));
    editor->setTopLeftPosition (0, 0);
    {
        // Where the window is, against the screen it is on: a window bigger than its screen costs more.
        const auto* d = juce::Desktop::getInstance().getDisplays().getDisplayForRect (editor->getScreenBounds());
        if (d != nullptr)
            std::printf ("display %s at scale %.2f; window %s\n", d->userArea.toString().toRawUTF8(), d->scale, editor->getScreenBounds().toString().toRawUTF8());
    }
    if (auto* peer = editor->getPeer(); peer != nullptr && std::getenv ("PX_ENGINE") != nullptr)
    {
        peer->setCurrentRenderingEngine (std::atoi (std::getenv ("PX_ENGINE")));
        std::printf ("engine %s\n", peer->getAvailableRenderingEngines()[peer->getCurrentRenderingEngine()].toRawUTF8());
    }
    if (argc > 2 && juce::String (argv[2]) == "frames")
    {
        // A fingerprint of the world's pictures: 400 frames, Earth and Water, the Axis from Heaven to
        // the bottom, each painted and hashed. Work on how a frame is made must leave it unchanged.
        auto& w = editor->frontPanel()->screen();
        auto* axis = proc.state().getParameter ("macro.axis");
        auto* place = proc.state().getParameter ("below.mode");
        juce::uint64 hash = 1469598103934665603ull;
        for (int i = 0; i < 400; ++i)
        {
            place->setValueNotifyingHost (i < 200 ? 0.0f : 1.0f);
            axis->setValueNotifyingHost (float (std::abs ((i % 200) - 100)) / 100.0f);
            w.advance();
            const auto shot = w.createComponentSnapshot (w.getLocalBounds(), true, 1.0f);
            const juce::Image::BitmapData px (shot, juce::Image::BitmapData::readOnly);
            for (int y = 0; y < shot.getHeight(); ++y)
                for (int x = 0; x < shot.getWidth(); ++x)
                    hash = (hash ^ px.getPixelColour (x, y).getARGB()) * 1099511628211ull;
        }
        std::printf ("world frames fingerprint %016llx\n", (unsigned long long) hash);
        return 0;
    }
    if (argc > 2 && juce::String (argv[2]) == "paint")
    {
        // Where the time goes: each part painted alone into an image, 60 times, on the software
        // renderer. Relative costs, to know what to work on; the run below is the measurement.
        auto time = [] (const char* name, juce::Component& c, juce::Rectangle<int> area)
        {
            juce::Image img (juce::Image::ARGB, juce::jmax (1, area.getWidth()), juce::jmax (1, area.getHeight()), true, juce::SoftwareImageType());
            const double t0 = juce::Time::getMillisecondCounterHiRes();
            for (int i = 0; i < 60; ++i)
            {
                juce::Graphics g (img);
                g.setOrigin (-area.getPosition());
                c.paintEntireComponent (g, false);
            }
            std::printf ("%-28s %7.3f ms a paint\n", name, (juce::Time::getMillisecondCounterHiRes() - t0) / 60.0);
        };
        auto& front = *editor->frontPanel();
        time ("whole window, front", *editor, editor->getLocalBounds());
        time ("world alone", front.screen(), front.screen().getLocalBounds());
        {
            // A frame of the world's own work (the art put together at 160 x 104), still and while
            // the Axis moves.
            auto* axis = proc.state().getParameter ("macro.axis");
            for (bool moving : { false, true })
            {
                const double t0 = juce::Time::getMillisecondCounterHiRes();
                for (int i = 0; i < 120; ++i)
                {
                    if (moving) axis->setValueNotifyingHost (float (i % 60) / 60.0f);
                    front.screen().advance();
                }
                std::printf ("%-28s %7.3f ms a frame\n", moving ? "world frame, Axis moving" : "world frame, Axis still",
                             (juce::Time::getMillisecondCounterHiRes() - t0) / 120.0);
            }
        }
        auto& d = front.advancedDrawer();
        front.openDrawer (true);
        const char* pages[] { "drawer Field", "drawer Room", "drawer L C R", "drawer Texture", "drawer Grains", "drawer Envelopes", "drawer Below", "drawer EQ", "drawer Meters" };
        for (int pg = 0; pg < 9; ++pg) { d.show (pg); time (pages[pg], d, d.getLocalBounds()); }
        {
            // What the drawer's own timer does ten times a second, and the panel's thirty.
            const double t0 = juce::Time::getMillisecondCounterHiRes();
            for (int i = 0; i < 100; ++i) d.refresh();
            const double t1 = juce::Time::getMillisecondCounterHiRes();
            for (int i = 0; i < 100; ++i) front.tick();
            const double t2 = juce::Time::getMillisecondCounterHiRes();
            d.show (5);
            for (auto* c : d.controls (5))
                if (auto* e = dynamic_cast<px::ui::EnvPanel*> (c))
                {
                    proc.setEnvelope (0, { px::Params::Knob::pan, {} });
                    const double t3 = juce::Time::getMillisecondCounterHiRes();
                    for (int i = 0; i < 300; ++i) e->refresh();
                    const double t4 = juce::Time::getMillisecondCounterHiRes();
                    for (int i = 0; i < 300; ++i) e->graph().tick();
                    std::printf ("%-28s %7.3f ms\n%-28s %7.3f ms\n", "envelopes refresh", (t4 - t3) / 300.0, "envelope graph tick", (juce::Time::getMillisecondCounterHiRes() - t4) / 300.0);
                    time ("envelopes: bars", *e, { 0, 33, e->getWidth(), 4 });
                    time ("envelopes: dot", *e, { 300, 200, 20, 20 });
                }
            std::printf ("%-28s %7.3f ms\n%-28s %7.3f ms\n", "drawer refresh", (t1 - t0) / 100.0, "panel tick", (t2 - t1) / 100.0);
        }
        return 0;
    }
    floorPercent = measureFloor (each);
    std::printf ("Parallux window CPU, %.0f s each. Budget (D-128): 2%% of a core still; moving, 2%% above\n"
                 "the floor, a bare window animating at 30 Hz, measured just now at %.2f%%\n", each, floorPercent);
    bool failed = false;
    {
        Run run (proc, *editor, each, argc > 2 ? juce::String (argv[2]) : juce::String());
        juce::MessageManager::getInstance()->runDispatchLoop();
        failed = run.failed;
    }
    made.reset();
    return failed ? 1 : 0;
}
