# Status

Stage: B - workshop and repo setup
Step: 6 of 6 (blank plugin) done; step 4 (CI) written, waiting on its first
  green run
Last session: 2026-11-28 - first local plugin build (clean, JUCE 9.0.6, D-24);
  John confirmed it loads in FL, passes audio and survives save/reopen.
  CI added in .github/workflows/ci.yml. Fixed a fast-math hole in the NaN
  guard on GCC/Clang (D-25).
  Stage A answered by John (DECISIONS.md table): Through the wall cut from
  1.0, `below.` prefix frozen, AGPLv3 (LICENSE added), Mac/AAX deferred.
Next step: CI green on Windows and Linux at
  github.com/johndrobbins83/parallux/actions. That closes Stage B. Then
  Phase 1: expose the width/decorr/guard parameters to the host.
Not in CI yet (playbook step 3): CMake presets. The workflow passes its
  options on the command line; presets are a later tidy-up, not a blocker.
Also ready now, no toolchain needed:
  web-proto\width.html         Phase 1: decorrelator and expander
  web-proto\subterranean.html  Phase 3: Underground and Underwater (the 1.0
                               modes; Through the wall is still in the page
                               but cut from 1.0), measured targets preloaded,
                               A/B against reference\underground.wav etc.
Waiting on John: Stage A question 14 (selling model: just for you / free /
  paid), not blocking; test audio into test-audio\
Known issues: the plugin declares only macro.axis, out.mix, in.trim, out.trim.
  The Phase 1 chain parameters (width, decorr, haas, bass mono, ceiling) are
  not exposed to the host yet; that is a Phase 1 step, not this one.
Null test: passing (-1000 dBFS, chain is a pass-through)
Mono-sum deltas: no module exists yet. Reference targets are in
  reference\MEASUREMENTS.md: heaven -2.2 dB, underwater and underground 0.0 dB
Correlation targets: heaven -0.01, underwater +0.99, underground +1.00
Plan export read: 2026-11-27 (docs\plan\01-build-playbook.md, 153 KB)
Architecture added since the first export: Subterranean modes (Underground,
  Underwater; Through the wall since cut in Stage A), two-sided space engine with Link and Morph,
  Delay bus, Wet duck, Transient shaper, Shimmer, Granular cloud.
  19 modules, 106 parameter IDs, about 49 sessions.
Sessions used: 4 of about 49

## Phase 1 — Above, core (in progress)

Written and tested in the container, committed here:

| Module | File | State |
|---|---|---|
| Smoothing | `dsp/engine/smooth.h` | done |
| Mid/side | `dsp/engine/ms.h` | done, tested |
| All-pass | `dsp/engine/allpass.h` | done |
| One-pole | `dsp/engine/onepole.h` | done |
| Decorrelator | `dsp/above/decorrelator.h` | done, tested — 8 non-harmonic stages, optional Haas |
| Expander | `dsp/above/expander.h` | done, tested — Classic / Wide180 / Ultra |
| Guard stage | `dsp/output/guard.h` | done, tested — bass mono, correlation guard, ceiling, NaN trap |
| Chain | `dsp/chain.h` | rewritten around the above |

Measured here, `test_decorr` and `test_guard`:

| | correlation | mono fold |
|---|---|---|
| defaults | +1.0000 | +0.000 dB |
| Ultra 100% | −0.0006 | +0.000 dB |
| Ultra 180% | −0.5288 | +0.000 dB |
| width 200% | −0.2974 | +0.000 dB |
| Ultra + 18 ms Haas | −0.0005 | −0.000 dB |
| Ultra 180%, limiter working | −0.5322 | −0.354 dB |

Reference target was heaven at correlation −0.01 and −2.2 dB fold. The plugin
matches the correlation and costs nothing at the fold — see D-22.

Four test suites pass: `null`, `ms`, `decorr`, `guard`.
