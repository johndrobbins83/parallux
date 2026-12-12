# Plugin Build Template

The method Parallux was built with, made reusable for any audio plugin. Give this file to Claude
at the start of a new plugin; it becomes that plugin's playbook once Stage A fills in Part 2.

Written 2026-12-11 from the Parallux build (JUCE, C++17, VST3 and CLAP, Windows and FL Studio,
about 160 recorded decisions to a beta). Its companion is **Plugin Beta Protocol.docx**, which is
Stage F's gate and all of Stage G in full detail.

---

## For the owner: how to start a new plugin

1. Make an empty folder, for example `C:\dev\<plugin>`, and a `docs\plan\` folder inside it.
2. Put this file in `docs\plan\`. Add anything you already have: a description of the plugin,
   reference audio you made, sketches, the names of plugins it should feel like.
3. Open a terminal in the folder, start `claude`, and paste the kickoff prompt below with
   "Today's step: Stage A".
4. Stage A turns your description into Part 2 of this file (the plugin's own spec) and a list of
   questions with recommended answers. You answer them, or say "go with your recommendations".
5. From then on, one step per session, the same kickoff prompt each time with the step filled in.

### Kickoff prompt

Paste this as the first message of every session, brackets filled in:

```
You're building [PLUGIN NAME], [one-sentence description of what it does to sound].
I'm the owner: a producer on a Windows PC with [HOST AND VERSION], monitors, headphones
and a mono reference. You're running in Claude Code inside [C:\dev\folder].

Read docs/plan/ first (the playbook, "Read this first" onward), then CLAUDE.md,
docs/STATUS.md and docs/DECISIONS.md if they exist yet.

Today's step: [e.g. Stage E, Phase 2, the filter module, step 3 of 7].

Do only that step, following the session rules. Finish by running the tests, updating
docs/STATUS.md, committing and pushing, and giving me a short list of exactly what to
listen for, on monitors, on headphones and in mono.
```

Short follow-ups work too once a session is going: "proceed", "go with your recommendations",
"install now", "what is next step?". The handoff files carry the context, not the prompt.

---

# Part 1 · The method

Everything in Part 1 applies to every plugin unchanged. Part 2 is the plugin's own spec.

## Read this first (for Claude)

### Who's who

"The owner" (or "you") is the producer who listens to and signs off every build. "Claude" is the
AI session doing the build work. Claude cannot hear: the owner's ears are the final test of every
step, and no module passes on test results alone.

### When two sources disagree

1. `docs/DECISIONS.md` beats everything, once a decision is recorded there.
2. Part 2 ("Modules at a glance" and the parameter list) beats the stage sections on *how*
   something is built: chain order, algorithms, ranges, IDs.
3. The stage sections beat everything else on *process*: order of work, tools, gates, tests.
4. If it is still unclear, ask the owner and record the answer in `DECISIONS.md`.

### Reading order for every session

1. This playbook: "Read this first", Part 2, the current stage, then "Session rules".
2. `docs/DECISIONS.md`, for everything settled since.
3. `docs/STATUS.md`, for where the last session stopped.

## The handoff files

Stage B creates these and every session keeps them current. They are the memory of the project;
a session's own memory is not.

| File | What it holds |
| --- | --- |
| `CLAUDE.md` | The session rules and code conventions. Claude Code reads it automatically. |
| `docs/STATUS.md` | Current stage and step, what was done last, what is next, what waits on the owner, known issues, the recorded measurements, the plan export date. |
| `docs/DECISIONS.md` | Every settled decision, numbered D-1, D-2 and on, never renumbered. Sessions cite them ("D-82") instead of re-arguing. |
| `docs/LATER.md` | The parking lot. Good ideas that are not this step. Reviewed once per stage. |
| `docs/plan/` | This playbook. If the code has to differ from it, the plan is updated in the same commit and the reason goes in `DECISIONS.md`. |

### `docs/STATUS.md` template

```
# Status
Stage: E · Phase 2 · [module]
Step: 4 of 7 (render tests)
Last session: [date] - [what was done, with numbers]
Next step: [the very next thing]
Waiting on owner: [listening check of build X on monitors / headphones / mono]
Known issues: [each with an issue number]
Measurements (latest renders): [the plugin's key numbers, e.g. mono-sum per band, null]
Null test: passing (-118 dBFS)
Plan export read: [date]
Sessions used: [n] of about [estimate]
```

Then one dated paragraph per stage below it, newest first: what was signed off, by whom, on which
build, and the tag.

### `docs/DECISIONS.md` entry format

```
**D-42 · [Short title] ([date]).** [Owner's words, quoted, if they decided it.]
[The decision, in enough detail that a session can build from it.]
Why: [the reason, especially if it differs from the plan]
My calls: [anything Claude decided itself under rule 12, so the owner can overturn it]
```

Quote the owner's actual words ("go with your recommendations", "sounds good") so it is always
clear what was approved and what was Claude's own call.

## Session rules (these go into `CLAUDE.md`)

Generic rules first; Stage A adds the plugin's own (see Part 2, "Signature rules").

1. Read `docs/STATUS.md`, `docs/DECISIONS.md` and the relevant sections of `docs/plan/` before
   writing any code.
2. One stage step or one module step per session. Finish with tests passing, `STATUS.md` updated,
   a commit and a push, and a short list of what the owner should listen for on monitors, on
   headphones and in mono.
3. DSP core: C++17, float, no JUCE or OS calls; nothing in `process()` allocates memory, takes a
   lock or touches a file. Every module implements the shared interface in `dsp/chain.h`.
4. Never rename or remove a parameter ID once any build has been shared; add new IDs instead, at
   the end of the list, so host automation positions never move.
5. Every change that affects sound passes the standard set, and the recorded measurements in
   `STATUS.md` must not get worse without the owner's explicit say-so. Never loosen a test
   threshold to make it pass.
6. The safety stage (limiter, NaN guard, DC block) is never bypassed to make a module sound
   better, and no module may rely on it to stay bounded. Each module is safe on its own.
7. The plugin nulls at its defaults. Any change that breaks the null test is a bug, however good
   it sounds.
8. Latency: zero unless a module truly needs it; then it is reported honestly to the host and the
   dry path is kept aligned. Never hide latency.
9. If the code has to differ from the plan, update `docs/plan/` and record why in `DECISIONS.md`.
10. Ask the owner only for items in "What you provide" and for listening decisions; make other
    calls yourself and note them in `DECISIONS.md` as "my calls".
11. Third-party code only under a licence compatible with the one chosen in Stage A (MIT, BSD,
    Apache-2.0 for an AGPL project), with its notice added to `THIRD_PARTY.md` in the same commit.
12. Work only inside the project folder. Never force-push, rewrite pushed history, or use
    `--dangerously-skip-permissions`.
13. When the owner is not watching, do not stop to ask about anything already settled. If
    something really needs the owner, write it under "Waiting on owner" and carry on with work
    that does not depend on it.
14. `test-audio/` is private: never in demos, a public repo, or anywhere outside the folder.
15. New ideas go in `docs/LATER.md`, not into the current step.
16. Note in `STATUS.md` the date of the `docs/plan/` export you read.
17. Every new UI control gets an accessibility handler and its one-line description in the same
    commit; the description lives in one place and feeds the hover text, the screen-reader label
    and the manual.
18. Keep each session to one sub-step and commit after each, so a usage limit never strands work.
19. After every plugin build, run `scripts\install-dev.cmd` so the host sees the new build. If the
    host has the plugin loaded, say so and ask the owner to remove it or close the host.

## Setting up Claude Code (once per PC)

1. Install Git for Windows (default options), then Claude Code
   (`irm https://claude.ai/install.ps1 | iex` in PowerShell). Check with `claude --version` and
   `claude doctor`.
2. Auto mode as the default, in `C:\Users\<you>\.claude\settings.json` (a project's own settings
   file cannot set it):
   ```
   { "permissions": { "defaultMode": "auto" } }
   ```
3. Start Claude only inside the project folder. Never use bypass mode. Let it commit and push
   after every step, so anything can be rolled back.
4. Optional: `claude remote-control --permission-mode auto` to follow and reply from your phone.
   Set Windows not to sleep while plugged in.
5. Visual Studio Community with "Desktop development with C++", CMake, and `git lfs install` and
   `git config --global core.longpaths true` once. Excluding `C:\dev` from Defender scanning speeds
   builds a lot.

## Your part in every loop (the owner)

Install the build (`scripts\install-dev.cmd`), play it, report back using the stage's checklist.
Three listens, every time:

1. **Monitors**: is the effect real, and did the balance survive it?
2. **Headphones**: detail, placement, anything only headphones reveal.
3. **Mono**: through the plugin's mono button and then one speaker. What did the effect cost?

A step that passes two and fails the third is not done. Most problems are inaudible on the first
listen and obvious on the third.

Reporting back can be short. "Sounds good", "too much at the top", "click when I automate X" are
all enough; Claude asks for more if it needs it.

## Roadmap

Nine stages, a gate on each. Nothing starts until the stage before it is signed off, and the gate
is always something the owner can hear or see, never "the code is written".

| Stage | Goal | Sessions | Gate |
| --- | --- | --- | --- |
| A · Lock decisions | A written decision log and a frozen parameter list | 1 | `DECISIONS.md` complete and marked approved |
| B · Workshop and repo | A loadable blank plugin, built automatically on every push | 1-2 | It loads in the host, nulls, and CI is green |
| C · Design | Agreement on look and behaviour before any UI code | 2 | Wireframes, one style frame, palette and font approved |
| D · Pipeline | Engine blocks, safety stage, parameters, render tool, host behaviour | 4-5 | Every box in the Stage D checklist ticked, null test included |
| E · Modules | The engine, one module at a time | most of the build | Every module signed off on monitors, headphones and in mono |
| F · Presets and polish | Meters, curves, presets, accessibility, performance, robustness | 6+ | A full mix processed with no surprises, inside the CPU budgets |
| G · Beta | Other people's rooms, speakers and hosts | 2 weeks | No open crash, click or [signature] bugs; host matrix passed |
| H · Release | 1.0 anyone can install | 3 | Published and installing cleanly on a fresh PC |
| I · Later | Post-1.0 items | after 1.0 | Each signed off on its own, or recorded as not wanted |

Keep a running session count in `STATUS.md` against the estimate. Decide a **cut line** in
Stage A: the module that moves to 1.1 if the build runs more than 50% over. Never cut the safety
stage or the tests.

## Stage A · Lock decisions

One session. **Goal:** no later session reopens a settled question.

1. Claude writes Part 2 of this playbook from the owner's description: the idea, the signature
   rules, modules at a glance, the parameter list, the claims.
2. Claude gathers every open question into `docs/DECISIONS.md`, each with a **recommended
   answer**. Always include:
   - The name, the maker name, and the two 4-character codes (permanent once shared).
   - Formats: VST3, CLAP (cheap with clap-juce-extensions), Standalone, AU (needs a Mac and a
     paid Apple account to ship signed), AAX (post-1.0 at most).
   - Selling model (just for you, free, paid) and so the licence. JUCE is AGPLv3 or the paid JUCE
     licence; AGPLv3 with copyright held by the maker keeps a commercial licence possible later.
     Not legal advice.
   - The default state: a null at the defaults, nothing "enhanced" on load.
   - Supported sample rates (44.1 to 192 kHz) and that nothing assumes a fixed block size.
   - The cut line.
   - The plugin's own questions.
3. The owner answers each, or accepts the recommendation.
4. **Freeze the parameter list**: permanent ID, range, default, Rand range, display name grouped by
   module ("Filter: Cutoff") so the host's automation list stays readable, and a one-line
   description for hover help, screen reader and manual.
5. **Write down the claims**: what the release page will say the plugin does, and what it will
   not. This stops a marketing sentence becoming a feature request later.

**Done when** `DECISIONS.md` is complete and the owner has written "approved" in it.

## Stage B · Workshop and repo setup

**Goal:** a loadable blank plugin, built automatically on every push.

The owner: install the tools above, create an empty private GitHub repo, copy 8-12 private test
loops into `test-audio\` (chosen for this plugin: what it is for, what it must not break, and one
source that is already "too much").

Claude:

1. The skeleton:
   ```
   CLAUDE.md  THIRD_PARTY.md  LICENSE  .gitattributes (LF/CRLF, Git LFS for test-audio)
   docs/      STATUS.md  DECISIONS.md  LATER.md  plan/
   dsp/       framework-free C++17: engine blocks, one folder per module, chain.h, tests/
   render/    command-line tool: WAV in, WAV out, benchmarks, the test harness
   plugin/    the JUCE shell: processor, editor, UI, plugin tests
   web-proto/ browser ear prototypes
   design/    wireframes, style frames, decision pages (HTML)
   presets/   scripts/   test-audio/ (LFS, private)   .github/workflows/
   ```
2. Pinned submodules: JUCE, clap-juce-extensions. Nothing else unless Stage A said so.
3. CMake for Windows (Visual Studio generator), Linux (clang) and macOS; options prefixed `PX_`
   or the plugin's own prefix.
4. CI on every push: Windows and Linux builds, unit tests, the render harness, the plugin tests,
   pluginval at strictness 10, and three Linux clang jobs on the DSP core: AddressSanitizer,
   ThreadSanitizer, RealtimeSanitizer (`-fsanitize=realtime`, Clang 20+). macOS only on version
   tags, to save minutes. Failing checks printed as annotations so they read without signing in.
5. Scripts: `setup-plugin.ps1` (one-time fetch and first build), `test-core.ps1` (DSP tests and
   the null test in seconds), `install-dev.cmd` (copy the Release build into
   `Common Files\VST3`, refuse with a clear message if the host has it loaded, check the copy).
6. The blank plugin: passes audio untouched, every parameter from Stage A declared, a versioned
   save format from the first build. The **null test** (input minus output below -100 dBFS) runs
   on every push from here on.

**Owner's test:** load it in the host on a track; it passes audio, its parameters appear in the
automation list, a saved project reopens. **Done when** that works and CI is green.

## Stage C · Design

Two sessions. **Goal:** agreement before any UI code.

- Grayscale clickable HTML wireframes in `design/`, opened in a browser: the main view (the one or
  two big controls, the display that shows what the effect is doing, three or so trims), the
  advanced drawer, the meters, first-run, at the plugin's real size and scalable 75-200%.
- Then one style frame in colour, the palette, the font (licence allows embedding) and the logo.
- The display must show the cost as clearly as the effect. That is what separates a tool from a
  toy.

**Done when** the owner has approved the wireframes, one style frame, the palette and the font.

## Stage D · Pipeline

About five sessions, before any real module exists.

- **D-1 Engine blocks** in `dsp/engine/`, each unit-tested: whatever the modules share
  (smoothers, filters, crossovers that sum flat, LFOs with host sync, envelopes, noise with a
  seed). Framework-free, nothing allocated in `process()`.
- **D-2 Safety stage and measurement core**, built second because everything is tested through it:
  DC blocker, NaN/infinity guard (silence, never propagate), true-peak limiter, plus whatever
  the meters will show, computed once so meters and DSP never disagree.
- **D-3 Parameter system**: every ID through `AudioProcessorValueTreeState`, smoothing on
  everything audio-rate, macros and their curves, Init and Rand, a versioned save format.
- **D-4 Render tool and the standard set** (below), plus CPU benchmarks per module at 48 kHz and a
  64-sample buffer. The render tool links the DSP core and nothing else, so a bad render is always
  the DSP's fault, never the wrapper's.
- **D-5 Host behaviour**: mono, stereo and mono-in/stereo-out layouts; latency reporting;
  offline export equal to live; sample-rate changes; extra buses if any. Answer host questions by
  running them in the owner's host, and record the answers as dated facts. Never assume.

### The standard set (gates every module)

| Test | What it proves |
| --- | --- |
| Null | Defaults in, nothing out, below -100 dBFS. Catches the whole class of "quietly doing something at its defaults" bugs. |
| Safety | Silence in, silence out; a full-scale square wave cannot pass the ceiling; denormals and NaN survived. |
| Latency | Reported latency equals measured, sample for sample. |
| Sweep | Frequency response at representative settings: shows comb filtering and resonances. |
| [Signature measurements] | The plugin's own: e.g. mono-sum and correlation for a stereo tool, gain reduction accuracy for a compressor, aliasing for a saturator. Recorded per module in `STATUS.md`. |
| Determinism | Two exports of the same settings are identical. |
| Random blocks | Random block sizes and sample rates, including odd sizes (100, 441, 1000). |

### Owner's Stage D checklist

- At the defaults the plugin is inaudible: A/B against bypass and hear nothing.
- The null test passes in the render tool and in the host (record, invert, sum against dry).
- Every parameter appears in the host's automation list under a readable name.
- Moving a knob fast makes no zipper noise or clicks.
- Mono track, stereo track, mono-to-stereo all work.
- A full-scale square wave cannot pass the ceiling.
- No dropouts at 64 and 512-sample buffers.
- A saved project reopens with every setting intact.
- An offline export matches the live result, twice in a row.
- 44.1 to 48 to 96 kHz with no clicks and nothing retuned.

## Stage E · Modules

The longest stage. Every module goes through the same seven steps, usually over two or three
sessions, and nothing moves to the next module until the owner signs off.

1. **Brief.** Re-read the module's row in Part 2 and its parameters; list choices still open.
2. **Ear prototype.** A browser page (Web Audio) in `web-proto/` with just that module's controls,
   running on the test loops, with a mono button beside it. The owner plays with it and says what
   to change. Ranges and defaults are settled here, where changing them is cheap.
3. **DSP.** The module in `dsp/`, on the shared interface, framework-free, unit-tested at the
   extremes of every range.
4. **Render tests.** The standard set, the module's own tests, CPU against its budget, and demo
   renders of every loop (stereo and the mono fold, so the cost is audible without a knob).
5. **Plugin integration.** New parameter IDs at the end of the list, a state-version bump, older
   projects open with the module neutral; UI, display and meters; descriptions and accessibility.
6. **Owner's test.** Install, load, the listening checklist below.
7. **Sign-off.** Owner approves or lists fixes; Claude fixes, updates `STATUS.md`, tags the build
   (`phase-2`, for example).

**Decision pages.** When there are real choices (two curve shapes, three ways to lay out a page),
Claude makes an HTML page in `design/` showing each option, with audio or pictures where it helps,
and a recommendation. The owner answers in a line ("1 yes, 2 the second one, 3 yes") or "go with
your recommendations". The answer and the owner's words go in `DECISIONS.md`.

**Reference renders.** If the owner has audio that shows the target sound, measure it (spectrum,
level, the signature measurements) and design to the numbers, then confirm by ear. Measurements
overrule first-draft rules when they disagree; record it.

**Level-match every A/B.** Louder always sounds better. The render tool matches loudness before a
comparison; the audio path never adds makeup gain to flatter a result.

### Listening checklist (every module)

- Monitors: obvious at 50% of its range, still musical at 100%.
- Monitors: the centre of the mix stays put; nothing important wanders or loses weight.
- Headphones: what is heard matches what the display shows.
- Mono: within the agreed loss, and nothing disappears.
- No clicks when any parameter moves quickly.
- Every control useful across its whole range, no dead spots.
- Defaults sound good on a vocal, a synth, a drum loop and a full mix.
- Stacked with the earlier modules, still sounds intentional.
- Works at 44.1, 48 and 96 kHz, and at 64 and 512-sample buffers.

### A module is done when (Claude checks before asking for sign-off)

- Every test in the standard set and the module's own tests pass.
- Its measurements are recorded in `STATUS.md`.
- Every parameter has a range, a default, a Rand range and at least one render test.
- CPU within budget at 48 kHz and a 64-sample buffer, measured.
- Nothing in `process()` allocates, locks or touches a file (RealtimeSanitizer in CI).
- Init restores the defaults and the plugin nulls again; 20 presses of Rand all usable.
- Display, editor and meters agree with the DSP.
- Description and hover text written; `STATUS.md` and `DECISIONS.md` updated; build tagged.

## Stage F · Presets and polish

About six sessions. **Goal:** the finished instrument.

1. **Final art**, drawn from cached layers, animating at 30 frames a second and stopping when the
   window is hidden. Budget: under 2% of a core when still; while moving, no more than 2 points
   above a bare window of the same size animating at 30 Hz on the same machine (the "floor").
   Measure with a tool, not by feel; cut particles and parallax first if over.
2. **Meters that mean something**, fed from the measurement core, never a second calculation.
3. **Curves**: the main controls tuned on real material so half travel is a setting you would use
   and full travel is the edge of taste. The owner judges; Claude proposes firmer or gentler.
4. **Presets** in a few named groups, each with a one-line description, plus a first-run panel
   that explains the plugin in three sentences. Presets come after the curves are signed off.
5. **Comfort and accessibility**: scaling 75-200%, hover help, keyboard navigation, an
   accessibility handler (role, name, value) on every custom control, high contrast, reduced
   motion, a readable-font option.
6. **Performance and robustness**: the full Stage F gate in **Plugin Beta Protocol.docx**, Part 1:
   the null, a long soak with bad input and every block size and rate, the automation slam test,
   state migration from every earlier version, a 24-hour AddressSanitizer run, audio CPU targets,
   window CPU, CI, accessibility, and the owner's full-mix sign-off.

**Done when** the owner has processed a full mix start to finish with no surprises, the CPU targets
are met, and they would put it on a client's master.

## Stage G · Beta

About two weeks. Follow **Plugin Beta Protocol.docx**, Parts 2 and 3:

1. The beta build: version label, a local crash log (nothing sent), a feedback form that writes
   an email in the tester's own email program, a zip with install and uninstall scripts, symbols
   kept, the licence's source offer.
2. 3-5 testers, chosen for their listening setups, not their skills.
3. The host matrix: `docs/HOST_MATRIX.md` with checks per host (load, track types, a send,
   automation, export against live, project reopened, rates and buffers, buses, two instances,
   the feedback form, CLAP) and `scripts\host-matrix.ps1`, which runs pluginval at strictness 10
   **with the editor open**, at 44.1, 48, 88.2 and 96 kHz and blocks 32 to 1,024 including odd
   sizes, twice in random order. Run it before every beta: in Parallux it found a state bug that
   CI's pluginval had passed for weeks.
4. The listening matrix: each tester runs three presets on monitors, headphones, a phone or laptop
   speaker and a Bluetooth speaker. A preset that only works in one place is retuned, not defended.
5. The accessibility pass: Narrator, keyboard only, colour-blindness simulator, high contrast,
   reduced motion.

**Done when** there are no open crash, click or [signature] bugs, every host has passed, no preset
fails the listening matrix, and the accessibility pass is complete.

## Stage H · Release

About three sessions. Version and changelog (search plugin databases and trademarks for the name
first); an installer (Inno Setup or similar) with an uninstaller; signing; a manual with a quick
start and every control generated from the parameter list; `THIRD_PARTY.md` and an About box;
a release page with honest claims, demos and a Trust section (signing, checksums, the open repo,
test results, and that it was built with Claude Code and tuned by ear). Tested on a clean Windows
machine with no build tools.

## Mac and the Audio Unit

Decide in Stage A whether a Mac release is in 1.0. Either way, set it up so it costs nothing until
someone is at a Mac:

- In the plugin's CMake, an opt-in switch: `option(PX_AU ... OFF)` and
  `if(APPLE AND PX_AU) list(APPEND PX_FORMATS AU)`. Keep platform code behind `#if JUCE_WINDOWS`
  (and the like) from the start, and let CI build macOS on version tags as a portability check.
- On the Mac: Xcode, Homebrew (`cmake git git-lfs`), clone with `--recursive`, then
  `cmake -B build-mac -G Xcode -DPX_BUILD_PLUGIN=ON -DPX_AU=ON "-DCMAKE_OSX_ARCHITECTURES=arm64;x86_64"`
  and `cmake --build build-mac --config Release`. Run the plugin tests there.
- Install into `~/Library/Audio/Plug-Ins/Components` (and `VST3`, `CLAP`), then
  `killall -9 AudioComponentRegistrar` so macOS sees the new build.
- `auval -a` shows the AU's type and codes; `auval -v <type> <plugin code> <maker code>` must
  end with AU VALIDATION SUCCEEDED, or Logic refuses it. The type is `aufx` for an effect,
  `aumf` for an effect that takes MIDI, `aumu` for an instrument. pluginval on the `.component`
  too.
- Logic: Settings > Plug-in Manager, Reset & Rescan; then a Logic row in the host matrix. Logic
  gives an effect no extra outputs, so plan a fallback for any extra-bus feature.
- To share: unsigned builds need `xattr -dr com.apple.quarantine <file>` on each tester's Mac.
  For release: Apple Developer Program, a Developer ID certificate, `codesign --options runtime
  --timestamp`, `xcrun notarytool submit --wait`, `xcrun stapler staple`, a signed `.pkg`.

Parallux's full step-by-step version is `docs/MAC_AU.md` in its repo.

## Stage I · Later

Everything in `LATER.md` that survived review, each priced, with its dependency and a "worth it
if". Each is signed off on its own or recorded as not wanted.

## The failure modes of AI-written plugins, and what stops each

| Failure mode | What stops it |
| --- | --- |
| Compiles and sounds wrong | The owner's ears gate every module, on three playback systems |
| Sounds fine and measures wrong | The standard set measures what the module claims |
| Allocation in the audio thread | Rule 3, a framework-free core, RealtimeSanitizer in CI |
| Subtly unstable DSP | Tests at range extremes, the NaN guard, soak and slam runs |
| Plan and code drift apart | Rule 9: plan updated in the same commit, reason in `DECISIONS.md` |
| Confident wrong answers about the host | Host questions answered by running them; dated facts in `DECISIONS.md` |
| Quietly loosened tests | Rule 5, and measurements written into `STATUS.md` |
| Scope creep | `LATER.md` and rule 15 |
| Over-helpful defaults | The null at defaults, on every push |
| Presets hiding a bad curve | Presets only after curves are signed off; the listening matrix |
| Licence sloppiness | `THIRD_PARTY.md` in the same commit as the dependency |
| Claims outrunning the build | The claims list from Stage A |
| Work lost mid-session | Commit after every sub-step |

## Lessons from Parallux worth carrying over

- **The null test and RealtimeSanitizer** together catch most of what goes wrong in AI-written
  audio code. Set both up in Stage B and never let them go red.
- **Decision pages beat long chat questions.** An HTML page with the options side by side and a
  recommendation gets a one-line answer and a better decision.
- **Ear prototypes in the browser** settle ranges and defaults in minutes, before any C++.
- **New parameters at the end, a state version bump, old projects open neutral.** Rule 4 plus a
  test that opens a saved state from every earlier version (`everyVersion()`) kept every project
  opening through 19 state versions.
- **Save everything the host can ask back for.** The preset (program) number has to travel in the
  saved state, or a reopened project shows the wrong preset name. pluginval's state-restoration
  test only catches it with some random seeds: run it with several.
- **FL Studio, checked on the owner's machine:** FL does not route an effect's extra output buses
  to other mixer tracks; they only leave by the effect's own track. Plan a fallback from the
  start (Parallux's "Field Select": copies of the plugin on separate tracks, each passing one
  part). Still worth asking in Stage D, and recording the answer: whether FL changes block size
  between calls (never assume a fixed one), whether Smart Disable cuts a reverb's tail (report the
  tail length), and whether the window scales right at the owner's Windows display scaling.
- **Window CPU** is a real cost in a host with many instances. Cache layers, draw static parts
  into a backdrop once, cache text layout (laying out glyphs each frame was a large share of the
  frame), and when there are several dirty rectangles in Direct2D a whole-frame clip can cost more
  than the drawing. Measure against a bare-window floor.
- **The local crash log** (a vectored exception handler that only reacts to faults inside the
  plugin's own module, a stack walk, a minidump, breadcrumbs of recent actions) plus a `.pdb`
  kept for every build handed out turns a tester's crash into a file and line.
- **One sub-step per session, commit and push each time.** Usage limits and crashes never cost
  more than one step.
- **Run the install script after every build**, and tell the owner when the host has the old build
  locked, rather than leaving a stale plugin in place.

## Master checklist

- [ ] Claude Code installed, auto mode on, running in the project folder
- [ ] `DECISIONS.md` approved: name, codes, formats, licence, claims, cut line, plugin questions
- [ ] Parameter list frozen: ID, range, default, Rand range, display name, description
- [ ] Repo, submodules, CMake and CI in place; CI green on Windows and Linux
- [ ] Blank plugin loads in the host, passes audio, nulls to -100 dBFS
- [ ] Wireframes, style frame, palette, font and logo approved
- [ ] Engine blocks, safety stage and measurement core built and unit-tested
- [ ] Render tool and standard set in CI
- [ ] Stage D checklist ticked, host questions answered and recorded
- [ ] Every module signed off on monitors, headphones and in mono
- [ ] Cut-line module signed off, or formally moved to 1.1
- [ ] Meters agree with the DSP
- [ ] Curves tuned; presets made and described
- [ ] CPU targets met (audio and window)
- [ ] Stage F gate passed (Plugin Beta Protocol, Part 1)
- [ ] Beta run; host matrix and listening matrix passed; accessibility pass complete
- [ ] Installer tested on a clean machine; signed; credits in place
- [ ] Manual and an honest release page
- [ ] 1.0 published and installing cleanly on a fresh PC

---

# Part 2 · This plugin's spec (Stage A fills this in)

Everything below is a template. Stage A replaces each bracket with the plugin's real answer, and
from then on this part is the plugin's source of truth on how it is built.

## The idea

[Two or three paragraphs: what the plugin does to sound, the one organising idea, who it is for,
and what it must never do. Parallux's was "one Axis: up is ultra-wide space, down is buried
underground, and the middle is a true null".]

**The honest limit:** [What the plugin cannot do, said plainly, e.g. "rear placement is a headphone
effect". It sets the claims and stops impossible feature requests.]

## Signature rules

[The rules that only this plugin needs, added to `CLAUDE.md` after the generic ones. Parallux's:
the mono-sum and correlation numbers never get worse; the Axis is one continuous control with a
null at its centre, swept end to end on every change; the below stage is subtractive, with one
gain-compensated exception. Aim for two to four. Each must be testable.]

## Modules at a glance

| Module | What it does | Algorithm | Key parameters | CPU budget | Phase |
| --- | --- | --- | --- | --- | --- |
| [Safety stage] | DC, NaN, limiter | [..] | out.limit | [..] | D |
| [Module 1] | [..] | [..] | [..] | [..] | 1 |
| [..] | | | | | |

**Phase 1 is the product in miniature**: [the smallest set of modules that proves the idea; if it
is not good, nothing on top matters].

**Cut line:** [the module that moves to 1.1 if the build runs over].

## Parameter list

| ID | Display name | Range | Default | Rand range | Description (one line) |
| --- | --- | --- | --- | --- | --- |
| [module.param] | [Module: Name] | [..] | [..] | [..] | [..] |

IDs are permanent once any build has been shared.

## What you provide

| What | Details | Needed by |
| --- | --- | --- |
| PC, host, audio interface | Host and version; ASIO driver, 128-sample buffer | Stage B |
| Monitors, headphones, a mono reference | A phone or Bluetooth speaker counts | Stage D |
| GitHub account | A private repo, pushed with your own sign-in | Stage B |
| Test audio | 8-12 WAVs chosen for this plugin [list what] | Stage B |
| Name and maker | Product name, maker, two 4-character codes | Stage A |
| Licence decision | Selling model, and so the licence | Stage A |
| Reference plugins | Which ones you own, for "feel" A/Bs (never cloned) | Phase 1 |
| Logo, font, look | Approve Claude's shortlists | Stage C |
| Listening sign-off | Every module, three listens | Every module |
| Beta testers | 3-5, chosen for their setups | Stage G |
| Demo audio | Loops you made or licensed, not the private test set | Stage H |
| Code-signing certificate (optional) | Removes SmartScreen warnings | Stage H |

## Claims

**The release page may claim:** [..]

**It will not claim:** [..]

## Plugin-specific hurdles

| Hurdle | Warning sign | How to avoid it |
| --- | --- | --- |
| [The big one for this kind of plugin] | [..] | [..] |
| Loudness bias | Everything louder sounds better | Level-matched A/Bs in the render tool |
| [..] | | |
