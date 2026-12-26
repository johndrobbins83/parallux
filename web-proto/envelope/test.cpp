// The envelope page's engine, checked natively: the shapes, and every knob on offer moved hard by an envelope.
//   test <folder>   and writes what the WebAssembly build is compared with (test.mjs)
#include "engine.cpp"
#include <chrono>
#include <array>
#include <cstdio>
#include <functional>
#include <string>
#include <vector>

static int fails = 0;
static void check (bool ok, const std::string& what) { std::printf ("%s  %s\n", ok ? "pass" : "FAIL", what.c_str()); if (! ok) ++fails; }
using Sound = std::vector<float>;       // left, right, left ...
static int find (const char* id) { for (int k = 0; k < ev_knobs(); ++k) if (! std::strcmp (ev_knob_text (k, 0), id)) return k; return -1; }

static void shape (int n, int k, float amount, std::vector<std::array<float, 3>> pts, int hold, bool held)
{
    ev_env (n, k, amount, int (pts.size()) + 1, hold, held);
    for (std::size_t i = 0; i < pts.size(); ++i) ev_point (n, int (i) + 1, pts[i][0], pts[i][1], pts[i][2]);
    ev_done (n);
}
static Sound play (const Sound& in, const std::function<void (int)>& each = {})
{
    Sound out (in.size());
    const int N = 128;
    for (std::size_t at = 0; at + 2 * N <= in.size(); at += 2 * N)
    {
        if (each) each (int (at / 2));
        for (int i = 0; i < N; ++i) { ev_left()[i] = in[at + 2 * i]; ev_right()[i] = in[at + 2 * i + 1]; }
        ev_song (100, double (at / 2) / 48000 * 100 / 60);
        ev_process (N);
        for (int i = 0; i < N; ++i) { out[at + 2 * i] = ev_left()[i]; out[at + 2 * i + 1] = ev_right()[i]; }
    }
    return out;
}
static Sound tone (double seconds)
{
    Sound s;
    for (int i = 0; i < int (seconds * 48000); ++i)
    {
        const double t = i / 48000.0, a = std::min (1.0, t / 0.2);
        s.push_back (float (a * (0.12 * std::sin (6.283185307 * 110 * t) + 0.08 * std::sin (6.283185307 * 165 * t))));
        s.push_back (float (a * (0.12 * std::sin (6.283185307 * 110 * t) + 0.08 * std::sin (6.283185307 * 220 * t + 1))));
    }
    return s;
}
// The loudest 5 ms over 3 kHz, where this low sound has nothing of its own: a click.
static double click (const Sound& s, std::size_t from)
{
    double most = 1e-14;
    const double k = std::exp (-6.283185307 * 3000 / 48000);
    for (int c = 0; c < 2; ++c)
    {
        double z[4] {}, e = 0;
        for (std::size_t i = std::size_t (c); i < s.size(); i += 2)
        {
            double y = s[i];
            for (double& h : z) { h = k * h + (1 - k) * y; y -= h; }
            e += (y * y - e) / 240;
            if (i > 2 * from) most = std::max (most, e);
        }
    }
    return 10 * std::log10 (most);
}
static void need (int k)
{
    const std::string n = ev_knob_text (k, 4);
    const auto c = n.find (':');
    if (c != std::string::npos) ev_base (find (n.substr (0, c).c_str()), std::stof (n.substr (c + 1)));
}

int main (int argc, char** argv)
{
    // The shape by itself.
    {
        px::ShapeRunner r; r.prepare (48000);
        px::Shape s; s.points = 4; s.hold = 2;
        const float ms[] { 0, 10, 20, 30 }, lv[] { 0, 1, 0.5f, 0 };
        for (int i = 0; i < 4; ++i) { s.ms[i] = ms[i]; s.level[i] = lv[i]; s.bend[i] = i == 3 ? 0.5f : 0; }
        r.set (s); r.start();
        float top = 0; int when = 0;
        for (int i = 1; i <= 480 + 960 + 4800; ++i) { const float v = r.next(); if (v > top) { top = v; when = i; } }
        check (top == 1.0f && std::abs (when - 480) <= 1, "a 10 ms line gets to its point in 10 ms");
        check (r.value() == 0.5f && r.line() == 2, "it waits at the hold point while held");
        r.letGo();
        for (int i = 0; i < 720; ++i) r.next();
        check (std::fabs (r.value() - 0.5f * (1 - px::ShapeRunner::along (0.5f, 0.5f))) < 0.002f && r.value() < 0.05f, "let go, a bent line falls quickly first");
        for (int i = 0; i < 721; ++i) r.next();
        check (r.value() == 0.0f && r.line() == 0, "and is at rest in its time");
        s.held = false; r.set (s); r.start();
        for (int i = 0; i < 48 * 61; ++i) r.next();
        check (r.line() == 0, "played once, it waits nowhere");
        r.start(); for (int i = 0; i < 240; ++i) r.next();
        const float was = r.value(); r.start();
        check (std::fabs (r.next() - was) < 0.01f, "a new hit carries on from where it is");
        bool fine = true;
        for (float b = -1; b <= 1; b += 0.125f) { float last = 0; for (int i = 0; i <= 100; ++i) { const float v = px::ShapeRunner::along (i / 100.0f, b); fine = fine && v >= last - 1e-6f && v <= 1.00001f; last = v; } fine = fine && std::fabs (last - 1) < 1e-5f; }
        check (fine, "every bend goes from 0 to 1 and never back");
    }
    const Sound in = tone (3.0);
    {
        ev_init (48000);
        shape (0, find ("axis"), 0.0f, { { 5, 1, 0 }, { 50, 0, 0 } }, 1, false);
        ev_clear();
        const Sound out = play (in, [] (int i) { if (i % 12032 == 0) { ev_hand (1); ev_hand (0); } });
        double d = 0; for (std::size_t i = 0; i < in.size(); ++i) d = std::max (d, std::fabs (double (in[i]) - out[i]));
        check (d < 1e-7, "with nothing moved it is the sound itself");
    }
    // Every knob: from its default (with what it needs up), its whole travel in 5 ms and back in 60, four times a second,
    // against the louder of the two ends standing still.
    std::printf ("\nclicks over 3 kHz, dBFS: moved / standing still\n");
    for (int k = 0; k < ev_knobs(); ++k)
        for (float way : { 1.0f, -1.0f })
        {
            const float lo = ev_knob_number (k, 0), hi = ev_knob_number (k, 1), def = ev_knob_number (k, 2);
            if ((way > 0 && def >= hi) || (way < 0 && def <= lo)) continue;
            double still = -200;
            for (bool end : { false, true })
            {
                ev_init (48000); need (k); if (end) ev_base (k, way > 0 ? hi : lo); ev_clear();
                still = std::max (still, click (play (in), 48000));
            }
            ev_init (48000); need (k);
            shape (0, k, way, { { 5, 1, 0 }, { 30, 1, 0 }, { 60, 0, 0 } }, 1, false);
            ev_listen (0, 0.5f); ev_clear();
            const Sound out = play (in, [] (int i) { if (i % 12032 == 0) { ev_hand (1); ev_hand (0); } });
            float most = 0; bool fine = true;
            for (float v : out) { fine = fine && px::isFinite (v); most = std::max (most, std::fabs (v)); }
            const double c = click (out, 48000);
            std::printf ("      %-18s %s %7.1f / %7.1f%s\n", ev_knob_text (k, 0), way > 0 ? "up  " : "down", c, still, c > -60 && c > still + 6 ? "   <-- clicks" : "");
            if (! fine || most > 1.0f) check (false, std::string (ev_knob_text (k, 0)) + " stays finite and under full scale");
        }
    // What it costs, with four envelopes on, and what the WebAssembly is held against. No shimmer: it is never the same twice (D-190).
    if (argc > 1)
    {
        const Sound x = tone (4.0);
        auto save = [&] (const char* n, const Sound& s) { std::FILE* f = std::fopen ((std::string (argv[1]) + "/" + n + ".f32").c_str(), "wb"); if (f) { std::fwrite (s.data(), 4, s.size(), f); std::fclose (f); } };
        save ("in", x);
        ev_init (48000);
        ev_base (find ("delay"), 30); ev_base (find ("send"), 20);
        shape (0, find ("axis"), 1, { { 200, 1, 0.3f }, { 300, 0.2f, -0.3f }, { 200, 0, 0 } }, 1, false);
        shape (1, find ("below.cutoff"), 0.5f, { { 50, 1, 0 }, { 200, 0, 0.4f } }, 1, false);
        shape (2, find ("pan"), -0.4f, { { 20, 1, 0 }, { 400, 0, 0.4f } }, 1, false);
        shape (3, find ("delay.feedback"), 0.6f, { { 100, 1, 0 }, { 300, 0, 0 } }, 1, false);
        ev_clear();
        const auto t0 = std::chrono::steady_clock::now();
        save ("four", play (x, [] (int i) { if (i % 24064 == 0) { ev_hand (1); ev_hand (0); } }));
        std::printf ("\nfour envelopes: %.1f%% of a core\n", 100 * std::chrono::duration<double> (std::chrono::steady_clock::now() - t0).count() / 4.0);
    }
    std::printf (fails ? "\n%d failed\n" : "\nall good\n", fails);
    return fails ? 1 : 0;
}
