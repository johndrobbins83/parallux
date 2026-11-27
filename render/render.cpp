// The render tool: WAV in, WAV out, through the same chain the plugin uses, with
// the measurements the Build playbook's standard set is built from.
//
//   render in.wav out.wav [--axis -1..+1] [--mix 0..1]
//   render --measure in.wav          mono-sum delta and correlation, no output
//   render --null                    the harness gate: defaults must change nothing
//
// It links px_dsp and nothing else. If a render sounds wrong, the DSP is wrong;
// the plugin wrapper cannot be blamed, because it is not here.
#include "chain.h"
#include "wav.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <string>
#include <vector>

namespace {

double toDb (double linear)
{
    return linear > 0.0 ? 20.0 * std::log10 (linear) : -1000.0;
}

double rms (const std::vector<float>& v)
{
    double sum = 0.0;
    for (float s : v) sum += double (s) * double (s);
    return v.empty() ? 0.0 : std::sqrt (sum / double (v.size()));
}

// What the mono fold costs, in dB, against the dry mono of the same material.
// Positive means the fold is louder; the number that matters is how negative it
// gets, because that is cancellation.
double monoSumDelta (const wav::Audio& a)
{
    std::vector<float> fold (a.frames());
    for (std::size_t i = 0; i < a.frames(); ++i)
        fold[i] = 0.5f * (a.left[i] + a.right[i]);

    std::vector<float> ref (a.frames());
    for (std::size_t i = 0; i < a.frames(); ++i)
        ref[i] = 0.5f * (std::abs (a.left[i]) + std::abs (a.right[i]));

    const double f = rms (fold), r = rms (ref);
    return (f > 0.0 && r > 0.0) ? toDb (f / r) : -1000.0;
}

// +1 identical, 0 unrelated, -1 one is the other inverted.
double correlation (const wav::Audio& a)
{
    double sl = 0.0, sr = 0.0, slr = 0.0;
    for (std::size_t i = 0; i < a.frames(); ++i)
    {
        const double l = a.left[i], r = a.right[i];
        sl += l * l; sr += r * r; slr += l * r;
    }
    const double d = std::sqrt (sl * sr);
    return d > 0.0 ? slr / d : 1.0;
}

void runChain (wav::Audio& audio, const px::Params& params)
{
    px::Chain chain;
    chain.prepare (audio.sampleRate, 512);
    chain.setParams (params);

    // Uneven blocks on purpose: nothing may assume a fixed block size.
    const std::size_t sizes[] = { 64, 512, 7, 128, 1, 333 };
    std::size_t pos = 0, b = 0;
    while (pos < audio.frames())
    {
        const std::size_t len = std::min (sizes[b++ % 6], audio.frames() - pos);
        chain.process (audio.left.data() + pos, audio.right.data() + pos, len);
        pos += len;
    }
}

void report (const char* label, const wav::Audio& a)
{
    std::printf ("%-10s  mono-sum %+6.2f dB   correlation %+5.3f   peak %6.1f dBFS\n",
                 label, monoSumDelta (a), correlation (a),
                 toDb (std::max (rms (a.left), rms (a.right)) * 1.4142));
}

int nullTest()
{
    wav::Audio a;
    a.sampleRate = 48000.0;
    a.left.resize (48000);
    a.right.resize (48000);

    unsigned rng = 1u;
    for (std::size_t i = 0; i < a.frames(); ++i)
    {
        const double t = double (i) / 48000.0;
        rng = rng * 1664525u + 1013904223u;
        const double noise = (double (rng >> 8) / 8388608.0 - 1.0) * 0.1;
        a.left[i]  = float (0.35 * std::sin (6.283185307179586 * 220.0 * t) + noise);
        a.right[i] = float (0.35 * std::sin (6.283185307179586 * 220.0 * t) - noise);
    }

    const wav::Audio dry = a;
    runChain (a, px::Params {});

    double peak = 0.0;
    for (std::size_t i = 0; i < a.frames(); ++i)
        peak = std::max (peak, std::max (std::abs (double (a.left[i])  - dry.left[i]),
                                         std::abs (double (a.right[i]) - dry.right[i])));

    const double db = toDb (peak);
    const bool ok = db < -100.0;
    std::printf ("null test: residual %.1f dBFS  ->  %s\n", db, ok ? "pass" : "FAIL");
    return ok ? 0 : 1;
}

void usage()
{
    std::printf ("usage:\n"
                 "  render in.wav out.wav [--axis -1..+1] [--mix 0..1]\n"
                 "  render --measure in.wav\n"
                 "  render --null\n");
}

} // namespace

int main (int argc, char** argv)
{
    if (argc < 2) { usage(); return 2; }

    if (std::strcmp (argv[1], "--null") == 0)
        return nullTest();

    if (std::strcmp (argv[1], "--measure") == 0)
    {
        if (argc < 3) { usage(); return 2; }
        wav::Audio a;
        if (auto err = wav::load (argv[2], a); ! err.empty())
        {
            std::printf ("error: %s\n", err.c_str());
            return 1;
        }
        std::printf ("%s: %zu frames, %.0f Hz, %d channel(s)\n",
                     argv[2], a.frames(), a.sampleRate, a.sourceChannels);
        report ("input", a);
        return 0;
    }

    if (argc < 3) { usage(); return 2; }

    px::Params params;
    for (int i = 3; i + 1 < argc; i += 2)
    {
        if (std::strcmp (argv[i], "--axis") == 0) params.axis = float (std::atof (argv[i + 1]));
        else if (std::strcmp (argv[i], "--mix") == 0) params.mix = float (std::atof (argv[i + 1]));
        else { std::printf ("unknown option %s\n", argv[i]); return 2; }
    }

    wav::Audio a;
    if (auto err = wav::load (argv[1], a); ! err.empty())
    {
        std::printf ("error: %s\n", err.c_str());
        return 1;
    }

    report ("input", a);
    runChain (a, params);
    report ("output", a);

    if (auto err = wav::save (argv[2], a); ! err.empty())
    {
        std::printf ("error: %s\n", err.c_str());
        return 1;
    }

    std::printf ("wrote %s\n", argv[2]);
    return 0;
}
