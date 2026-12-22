// The Axis panel's engine natively: writes what goes in and what comes out at every place and through a sweep, for
// engine.test.mjs to hold the WebAssembly against. AxisPanelTest <folder>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <string>
#include <vector>

extern "C" {
void pp_init (double); float* pp_left(); float* pp_right(); void pp_axis (float); void pp_water (int); void pp_song (double, double); void pp_process (int); void pp_clear();
}

namespace
{
constexpr int kBlock = 128, kBlocks = 1500;     // 4 s at 48 kHz
void save (const std::string& file, const std::vector<float>& x)
{
    std::FILE* f = std::fopen (file.c_str(), "wb");
    if (f == nullptr || std::fwrite (x.data(), sizeof (float), x.size(), f) != x.size()) { std::printf ("FAIL: cannot write %s\n", file.c_str()); std::exit (1); }
    std::fclose (f);
}
// A chord with a hit twice a second, wider on top: something for every part of the chain to work on.
std::vector<float> input()
{
    std::vector<float> x (2 * kBlock * kBlocks);
    std::uint32_t s = 7;
    for (int i = 0; i < kBlock * kBlocks; ++i)
    {
        const double t = i / 48000.0, h = std::fmod (t, 0.5);
        s = s * 1664525u + 1013904223u;
        const double noise = double (std::int32_t (s)) / 2147483648.0 * std::exp (-h * 30.0) * 0.25;
        double l = noise, r = noise;
        const double hz[] { 110.0, 220.0, 277.18, 329.63, 1318.5 };
        for (int k = 0; k < 5; ++k)
        {
            l += 0.06 * std::sin (6.283185307179586 * hz[k] * t);
            r += 0.06 * std::sin (6.283185307179586 * hz[k] * t + 0.3 * k);
        }
        x[std::size_t (2 * i)] = float (l); x[std::size_t (2 * i + 1)] = float (r);
    }
    return x;
}
} // namespace

int main (int argc, char** argv)
{
    if (argc < 2) return 1;
    const std::string dir = std::string (argv[1]) + "/";
    const auto in = input();
    save (dir + "in.f32", in);
    struct { const char* name; float axis; int water; } runs[] { { "land", 0, 0 }, { "sky", 0.33f, 0 }, { "space", 0.66f, 0 }, { "heaven", 1, 0 },
        { "underground", -0.5f, 0 }, { "underworld", -1, 0 }, { "underwater", -0.5f, 1 }, { "deep-sea", -1, 1 }, { "sweep", 2, 0 } };
    int failed = 0;
    for (const auto& run : runs)
    {
        pp_init (48000.0);
        pp_water (run.water);
        if (run.axis <= 1.0f) pp_axis (run.axis);
        pp_clear();
        std::vector<float> out (in.size());
        double peak = 0.0;
        for (int b = 0; b < kBlocks; ++b)
        {
            if (run.axis > 1.0f) pp_axis (float (std::sin (6.283185307179586 * b / kBlocks)));
            for (int i = 0; i < kBlock; ++i) { pp_left()[i] = in[std::size_t (2 * (b * kBlock + i))]; pp_right()[i] = in[std::size_t (2 * (b * kBlock + i) + 1)]; }
            pp_song (100.0, b * kBlock / 48000.0 * 100.0 / 60.0);
            pp_process (kBlock);
            for (int i = 0; i < kBlock; ++i)
            {
                const std::size_t k = std::size_t (2 * (b * kBlock + i));
                out[k] = pp_left()[i]; out[k + 1] = pp_right()[i];
                peak = std::fmax (peak, std::fmax (std::fabs (out[k]), std::fabs (out[k + 1])));
            }
        }
        if (! (peak > 0.01 && peak <= 1.0)) { std::printf ("FAIL: %s peaks at %f\n", run.name, peak); ++failed; }
        if (run.axis == 0.0f)
            for (std::size_t k = 0; k < in.size(); ++k) if (std::fabs (out[k] - in[k]) > 1.0e-7f) { std::printf ("FAIL: Land is not the sound as it came in\n"); ++failed; break; }
        save (dir + run.name + ".f32", out);
        std::printf ("%s: peak %.3f\n", run.name, peak);
    }
    return failed;
}
