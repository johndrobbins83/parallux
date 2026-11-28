# Parallux: As Above So Below

Spatial plugin built on one axis. Up: mono to ultra-wide, per-band panning,
distance, air, and 360-degree placement on headphones. Down: the Subterranean
stage - low-passed, weighted, presence-scooped, narrowed and sealed - in
Underground, Underwater and Through-the-wall modes.

VST3 / CLAP / Standalone. Windows first, built with JUCE 9 + CMake.
Framework-free C++17 DSP core.

## Layout

| Path | What lives here |
| --- | --- |
| `docs/plan/` | Markdown export of the build playbook. Read "Read this first" before anything else. |
| `dsp/chain.h` | The one interface the plugin and the render tool both talk to |
| `dsp/engine/` | Shared blocks: crossovers, all-passes, M/S, pan law, smoothing, FDN, noise, LFO, ADSR, transient detector |
| `dsp/above/` | Decorrelator, expander, panner, distance, space engine, texture field |
| `dsp/below/` | Subterranean: low-pass, earth EQ, comb body, warble, diffuser, sealed space |
| `dsp/binaural/` | HRIR loading, partitioned convolution, placement |
| `dsp/output/` | Bass mono, correlation guard, limiter, bad-number guard |
| `dsp/tests/` | Plain executables, their own `main()`, no framework needed |
| `render/` | Offline render tool: WAV in, WAV out, plus the null, mono-sum and correlation measurements |
| `plugin/` | JUCE wrapper, parameters, editor |
| `design/zones/` | The five-zone background art (see the playbook appendix) |
| `presets/factory/` | Factory presets |
| `web-proto/` | Browser prototypes for ear tests before any C++ is written |
| `test-audio/` | Dry test material. **Private - gitignored, never published.** |
| `scripts/` | `setup-plugin.ps1` for the first VST3 build, `test-core.ps1` for the fast loop |

## Ground rules

- Nothing in `process()` allocates, locks, or touches a file.
- At the defaults, with the Axis at 0, the plugin is a null: input minus output
  below -100 dBFS. `render --null` and `test_null` both prove it on every build.
- The guard stage runs last and is never bypassed to make a module sound better.
  No module may rely on it to stay bounded.
- Mono-sum and correlation numbers per module are recorded in `docs/STATUS.md`.
  A change that makes them worse needs explicit sign-off (session rule 5).
- Everything is zero-latency except the binaural renderer, which reports its
  latency honestly and keeps the dry path aligned.
- The Subterranean stage is subtractive. No makeup gain or saturation to flatter
  the result; level matching for an A/B belongs in the render tool.
- `test-audio/` never appears in a demo, a screenshot or a public repo.
- "180 degrees" and "360 degrees" are two separate claims. The second one means
  headphones.

## Fast loop

```
.\scripts\test-core.ps1          # DSP tests + null test, seconds
.\build-core\Release\render.exe --measure test-audio\vocal-mono.wav
```

## Status

Stage B: the blank plugin builds and loads in FL; CI (with pluginval and the
sanitizers) runs on every push. Stage A answered (docs/DECISIONS.md). Next: Phase 1.

## Licence

Copyright (C) 2026 Buff Terrier Audio.

Parallux is free software under the GNU Affero General Public License v3, in
`LICENSE`. Third-party code and its licences are listed in `THIRD_PARTY.md`.
