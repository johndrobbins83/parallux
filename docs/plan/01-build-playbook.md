# Parallux: As Above So Below — Build playbook

Nov 14, 2026 · @John

The start-to-finish process for building **Parallux: As Above So Below**, a spatial plugin built on one axis: upward into ultra-wide, airy, 360-degree space, and downward into narrow, filtered, buried-underground sound. Written so a fresh Claude session can pick up any step and do it right. Nine stages, a gate on each, with the specs, the parameter list and the test checklists in one place.

## Read this first

This doc is the complete plan for **Parallux**: a spatial plugin, VST3 and CLAP, whose single organising idea is a vertical axis. Turn it up and audio spreads from dead centre to ultra-wide, gets placed by frequency range, picks up distance and air, and — on headphones — goes behind and above the listener. Turn it down and the same audio is pulled the other way: narrowed, low-passed, weighted at the bottom, stripped of presence, until it sounds like it is coming from under the floor. **As above, so below** is the product, not just the subtitle.

The plugin is three stages, and keeping them straight in your head is most of understanding this doc. The **stereo stage** (band splitter, mid/side expander, decorrelator, panners, distance and reverb, texture fields) works on speakers and headphones alike and is the part that has to be mono-safe. The **binaural stage** (HRTF placement, elevation, rear positioning) produces the real 360-degree illusion, and it only works on headphones. The **below stage** — called Subterranean in the UI, with Underground, Underwater and Through-the-wall modes — is the inverse of both: it takes space away rather than adding it, and it is the only part of the chain that is subtractive by design. Every module belongs to one of the three, and the UI says which way the axis is pointing — a design that blurs them produces a plugin that sounds impressive on headphones and collapses on a club system.

Above and below are not a single parameter sweep in opposite directions. Going up is addition — side energy, early reflections, air, movement. Going down is occlusion — a low-pass closing, a low shelf filling in, presence scooped out, width folding toward the centre, and a small dead space replacing the big live one. They share one control on the front panel (the Axis), they share the band splitter, and they are otherwise separate chains. The axis is continuous, and the middle of it is a true null: at Axis 0 the plugin does nothing at all.

### Reading order for a build session

1. This doc: this section, "Setting up Claude Code on your PC", "Modules at a glance" and the stage you have been given, then "Session rules and file templates". The sections after the stages (the hurdles, "Gaps closed in the final review" and "Avoiding the vibe-coded plugin problems") explain why some steps exist; the stage steps already include everything they add.
2. `docs/DECISIONS.md` in the repo, for everything settled since this doc was written.
3. `docs/STATUS.md`, for where the last session stopped.

Until those files exist (Stage A and B make them), this doc is the only source.

### Who's who

"You" in the checklists is the project owner: a producer on a Windows PC with FL Studio, monitors, headphones and a mono reference, who listens to and signs off every build. "Claude" is the AI session doing the build work. In the kickoff prompt, "me" and "my" are the owner.

### When two sources disagree

- `docs/DECISIONS.md` beats everything below, once a decision is recorded there.
- "Modules at a glance" beats the stage sections on how something is built: chain order, algorithms, ranges, parameter IDs.
- The stage sections beat everything else on process: order of work, tools, gates, what you test.
- If it is still unclear, ask the owner and record the answer in `DECISIONS.md`.

### Numbers and names

- **Stages A–I** are this doc's steps. **Phases 1–6** are the build order inside Stage E, and Stage D is the pipeline that comes before all of them.
- **Bands** are the three frequency ranges the field is split into (Low, Mid, High). **Fields** are the four things a band can have aimed at it: width, position, distance and texture. The product description's "frequency fields" are a band plus the fields assigned to it.
- **180 degrees** in this doc means full left-to-right separation in front of the listener, which is what a stereo pair can deliver. **360** means the headphone-only binaural mode. The two words are never used loosely in the UI or on the release page, for the reason in "Gaps closed", item 7.

### One thing to settle before Phase 4

The honest limit of this plugin is that rear and overhead placement is a headphone effect. On two speakers, a listener hears width, depth and movement, but not sound from behind them, and no amount of DSP changes that. Phase 4 (the binaural stage) therefore ships with its mode clearly labelled, a headphone-recommended note in the UI, and a stereo fallback that degrades to width and depth rather than to phase mush. Decide in Stage A whether the binaural mode is in 1.0 or in 1.1, and record it in `DECISIONS.md` before Phase 4 starts.

## Modules at a glance

Fifteen modules in a fixed order. Everything in the chain is minimum-phase and zero-latency except the binaural renderer, which reports its latency to the host.

```
IN (mono or stereo)
  |
  +-- 1  Input stage ........ trim, polarity, mono fold, DC block
  +-- 2  Band splitter ...... LR4 crossovers -> LOW | MID | HIGH
  |                              |
  |         per band:            +-- 3  Decorrelator  (mono -> usable side)
  |                              +-- 4  Expander      (mid/side width, 180, Ultra)
  |                              +-- 5  Panner        (position + auto-pan)
  |                              +-- 7  Distance      (send level, air, pre-delay)
  |                              +-- 14 Elevation/rear (binaural mode only)
  |
  +-- 6  Transient shaper ... on the DRY: attack up, sustain down
  |
  |   ===== ABOVE: four independent wet buses ==========================
  +-- 8  Space engine ....... two-sided FDN reverb (A / B) + SHIMMER in the loop
  +-- 9  Delay .............. its own bus, its own signal, sync'd or free
  +-- 11 Texture field ...... noise bed, band-matched, own width
  +-- 12 Granular cloud ..... grains from a rolling buffer, scattered
  |        |
  |        +-- 10 Wet duck ... keyed from the dry's transients: pushes every wet
  |                           bus down on the hit, lets it swell between hits
  +-- 13 Field envelopes .... one ADSR per field
  |
  |   ===== BELOW (Subterranean) =======================================
  +-- 15 Subterranean stage . narrow -> soften -> low-pass (breathing) -> weight -> comb body -> warble
  |                           -> diffuser -> sealed space -> narrow -> press -> saturation
  |                           -> water (chorus, wide, drift, vast) -> last low-pass (D-71)
  |                           modes: Underground | Underwater | Through the wall
  |
  +-- 16 Renderer ........... Stereo (M/S shuffler) OR Binaural (HRTF)
  +-- Brightness ............ a ±8 dB first-order shelf at 2.5 kHz, both sides alike (D-110)
  +-- 17 Guard stage ........ bass mono, correlation guard, limiter, NaN guard
  +-- 18 Meters ............. goniometer, correlation, axis, mono-sum check
  +-- 19 Output routing ..... OUT main + OUT 2 (left field) + OUT 3 (right field)
```

The guard stage is always last and always on. The space engine and the texture field are the only modules that add signal that was not in the input, so both are muted at their defaults. The below stage sits after them deliberately: occlusion applies to the space as well as the source, because a room heard through a floor is muffled too — putting it earlier would leave bright reverb on a buried signal, which is the single most common way this effect gets built wrong.

| # | Module | Half | Phase | What it does and how it is built |
| --- | --- | --- | --- | --- |
| 1 | Input stage | all | D | Trim, polarity invert, a mono-fold control for narrowing before widening, and a 5 Hz one-pole high-pass as a DC block. |
| 2 | Band splitter | above | 2 | Two Linkwitz-Riley 4th-order crossovers give three bands that sum flat when every field is neutral. Minimum-phase, so no added latency. Drawn para-EQ style: bands are nodes on a curve, crossovers are the handles between them. Shared with the Subterranean stage. |
| 3 | Decorrelator | above | 1 | Makes a usable side signal out of mono. A cascade of 6–8 first-order all-pass sections per channel with different coefficients each side, plus an optional Haas delay of 0–25 ms. Checked against the dry mono sum on every render. |
| 4 | Expander | above | 1 | The width control. M = (L+R)/2, S = (L−R)/2, side gain per band, then back to L/R. Classic is 0–200%; 180 lifts the existing side to the level of the mid (full left-to-right separation, so mono stays centred); Ultra is the only mode that adds the decorrelated side, and carries its own mono allowance. |
| 5 | Panner | above | 2 | Places each band left to right with a constant-power sin/cos law, plus an auto-pan LFO with host sync, three shapes and per-band depth. |
| 6 | Transient shaper | above | 3 | Sits on the **dry** path only: attack up, sustain down, so the source keeps its edge while the wet buses carry the space. |
| 7 | Distance | above | 3 | Pushes a band away: direct level down, pre-delay 0–120 ms, air-absorption low-pass, and more send to the wet buses, all on one control. |
| 8 | Space engine | above | 3 | Two independent 8-line feedback delay networks, side A and side B, each with its own size, decay, damping and pre-delay, with Link, Morph and a return pan over the top — plus **shimmer**, a pitch shift inside the feedback loop. Takes a send per band. Detailed below. |
| 9 | Delay | above | 3 | Its own bus with its own signal, parallel to the reverb: time (host-sync or free), feedback, ping-pong, filtering in the loop, its own width and pan. |
| 10 | Wet duck | above | 3 | Keyed from the dry's transients, it pushes every wet bus down on the hit and lets it swell between hits. One amount, one release. |
| 11 | Texture field | above | 5 | The ambience bed. White, pink, air or tape noise through a band-matched bandpass, with its own width, position and ducking. |
| 12 | Granular cloud | above | 5 | Grains cut from a rolling buffer of the input and scattered across the field: size, density, pitch (quantised to a scale if you want), position jitter, pan spread, reverse, and a freeze. Feeds the wet buses rather than the dry, so it stacks with shimmer instead of competing with it. The top of the Axis is where it lives. Detailed below. |
| 13 | Field envelopes | all | 5 | One ADSR per field (width, position, distance, texture), each with an amount control. Transient-triggered by default, or host MIDI notes. From beta 3 also four envelopes of up to eight points with bent lines, each on any of 50 knobs, drawn on one graph (D-191 to D-194). |
| 14 | Elevation and rear | binaural | 4 | Up, down and behind. Azimuth and elevation per band through the HRTF set. In Stereo mode it falls back to spectral shelf cues plus reverb balance, labelled as a hint rather than a position. |
| 15 | Subterranean stage | below | 3 | The inverse of the chain above it, in three modes: Underground, Underwater, Through the wall. Resonant low-pass, earth EQ, comb body, warble, diffuser, width collapse, mono saturation, small sealed space. Detailed below. |
| 16 | Renderer | all | 4 | Stereo is an M/S shuffler; Binaural is partitioned FFT convolution against the shipped HRIR set, latency reported to the host and the dry path kept aligned. |
| 17 | Guard stage | all | 1 | Bass mono below a settable cutoff, a correlation guard that pulls back side gain when the mono sum starts cancelling, a true-peak limiter, and a NaN and denormal guard. |
| 18 | Meters | all | F | Goniometer, correlation read-out, per-band width bars, the axis read-out, and a mono-sum check button that plays the fold with its level difference in dB. |
| 19 | Output routing | all | 6 | Main L/R, plus OUT 2 carrying the left half of the field and OUT 3 the right half, as separate VST3 buses. |
| 20 | Output EQ | all | after H | Six bands on the finished sound, after Trim and Dry/Wet and before the guard: low cut, low shelf, two bells with bandwidth, high shelf, high cut. Flat by default, and then not run, so the null holds. What it turns up is eased under the ceiling. Added at John's request (D-196, D-197). |

### Parameter list

Every parameter gets a permanent ID, a range, a default and a one-line description written once, which feeds the hover help, the screen-reader label and the manual. IDs never change after the first build anyone else uses, or saved projects break. `<band>` means three IDs, one each for `low`, `mid` and `high`. `<field>` means four, one each for `width`, `pan`, `dist` and `tex`.

| ID | Control | Range | Default |
| --- | --- | --- | --- |
| `macro.axis` | **The Axis** | −100 (below) to +100 (above): Below Place, Land, Sky, Space, Heaven (D-76) | 0 |
| `in.trim` | Input trim | −24 to +24 dB | 0 dB |
| `in.polarity` | Invert right channel | off / on | off |
| `in.monoFold` | Narrow before widening | 0–100% | 0% |
| `split.bands` | Band count | 1 / 2 / 3 | 3 |
| `split.lowMid` | Low-mid crossover | 40–800 Hz | 160 Hz |
| `split.midHigh` | Mid-high crossover | 0.8–12 kHz | 3.2 kHz |
| `split.solo` | Solo a band | off / low / mid / high | off |
| `width.mode` | Width algorithm | Classic / 180 / Ultra | Classic |
| `width.<band>` | Band width | 0–200% | 100% |
| `decorr.<band>` | Decorrelation amount (Ultra mode) | 0–100% | 0% |
| `decorr.haas` | Haas offset | 0–25 ms | 0 ms |
| `pan.<band>` | Band position | −100 (L) to +100 (R) | 0 |
| `pan.lfoDepth.<band>` | Auto-pan depth | 0–100% | 0% |
| `pan.lfoRate` | Auto-pan rate, synced | 1/16 bar to 8 bars | 1 bar |
| `pan.lfoHz` | Auto-pan speed, free | 0.01–20 Hz | 1 Hz |
| `pan.lfoShape` | Auto-pan shape | sine / triangle / random | sine |
| `pan.lfoSync` | Sync to host | off / on | on |
| `dist.<band>` | Band distance | 0–100% | 0% |
| `dist.predelay` | Pre-delay | 0–120 ms | 18 ms |
| `dist.air` | Air absorption | 1–20 kHz | 20 kHz |
| `space.size`.\<side> | Room size | 0–100% | 40% |
| `space.decay`.\<side> | Decay time | 0.2–12 s | 1.8 s |
| `space.damp`.\<side> | Damping | 1–20 kHz | 6 kHz |
| `space.send.<band>` | Band send to space | 0–100% | 0% |
| `space.width` | Space width | 0–200% | 140% |
| `space.mix` | Space return level | 0–100% | 0% |
| `tex.type` | Texture source | white / pink / air / tape | pink |
| `tex.level` | Texture level | off, −60 to 0 dB | off |
| `tex.band` | Texture band | follow / low / mid / high / full | follow |
| `tex.width` | Texture width | 0–200% | 160% |
| `tex.duck` | Duck from input | 0–100% | 0% |
| `tex.pan` | Texture position (D-83) | L100–R100 | centre |
| `tex.stop` | Texture stop after (D-83) | 0–3 s | 1.5 s |
| `tex.fade` | Texture fade out (D-83) | 0–4 s, 0 a hard stop | 300 ms |
| `axis.level` | Keep Level: below the Axis, turned back up short of Land (D-87) | off / on | on |
| `env.<field>.amount` | Envelope depth | −100 to +100% | 0% |
| `env.<field>.a` | Attack | 1 ms to 2 s | 20 ms |
| `env.<field>.d` | Decay | 1 ms to 4 s | 200 ms |
| `env.<field>.s` | Sustain | 0–100% | 100% |
| `env.<field>.r` | Release | 1 ms to 8 s | 400 ms |
| `env.1.amount` to `env.4.amount` | How far each of the four envelopes moves its knob (D-193) | −100 to +100% | 0% |
| `eq.on` | The output EQ, all six bands (D-197) | off / on | on |
| `eq.lowCut`, `eq.highCut` `.on` `.freq` `.slope` | The two cuts | off / on; 20 to 2000 Hz, 500 to 20000 Hz; 12 / 24 / 48 dB an octave | off; 30 Hz, 18000 Hz; 24 dB |
| `eq.lowShelf`, `eq.highShelf` `.on` `.freq` `.gain` | The two shelves | off / on; 20 to 2000 Hz, 500 to 20000 Hz; −15 to +15 dB | on; 100 Hz, 8000 Hz; 0 dB |
| `eq.bell1`, `eq.bell2` `.on` `.freq` `.gain` `.width` | The two bells | off / on; 20 to 20000 Hz; −15 to +15 dB; 0.1 to 4 octaves | on; 400 Hz, 2500 Hz; 0 dB; 1 octave |
| `env.trigger` | Envelope trigger | off / transient / MIDI | transient |
| `env.sens` | Transient sensitivity | 0–100% | 50% |
| `bin.mode` | Render mode | Stereo / Binaural | Stereo |
| `bin.azimuth.<band>` | Band azimuth | −180 to +180 degrees | 0 |
| `bin.elevation.<band>` | Band elevation | −40 to +60 degrees | 0 |
| `bin.crossfeed` | Headphone crossfeed | 0–100% | 0% |
| `below.amount` | Below depth | 0–100% | 0% |
| `below.cutoff` | Low-pass cutoff | 120 Hz to 20 kHz | 20 kHz |
| `below.slope` | Low-pass slope | 12 / 24 / 36 / 48 dB per octave (D-68) | 24 dB |
| `below.reso` | Low-pass resonance | 0–100% | 10% |
| `below.weight` | Earth EQ: low weight | 0 to +12 dB, 30–160 Hz (D-68) | 0 dB |
| `below.occlude` | Earth EQ: presence scoop | 0 to −12 dB, 1.5–6 kHz | 0 dB |
| `below.tilt` | Earth EQ: spectral tilt | −6 to +6 dB | 0 dB |
| `below.rumble` | Sub resonance | 0–100% | 0% |
| `below.narrow` | Width collapse | 0–100% | 0% |
| `below.room` | Sealed space | 0–100% | 0% |
| `below.scoop` | The notes the place makes boom, turned down, 6 dB at most (D-184) | 0–100% | 97% |
| `out.bassMono` | Bass mono below | off, 20–300 Hz | 120 Hz |
| `out.corrGuard` | Correlation guard | off / soft / hard | soft |
| `out.limit` | Output ceiling | −3 to 0 dBTP | −0.3 dBTP |
| `out.trim` | Output trim | −24 to +24 dB | 0 dB |
| `out.mix` | Dry/wet | 0–100% | 100% |
| `out.parallel` | Field Select (D-97): which half the main output carries; OUT 2 and OUT 3 always carry the halves | Both / Left only / Right only | Both |
| `macro.width` | Width (the D-pad, left and right; D-101): scales all three band widths from where the Field page sets them | 0–200% | 100% (as set) |
| `macro.depth` | Depth (the D-pad, up and down; D-101): takes all three bands' distance towards the farthest | 0–100% | 0% (as set) |
| `macro.shimtex` | Shimmer/Texture Scale (Advanced page; D-101): scales the shimmer sends and the texture level from where they are set | 0–100% | 100% (as set) |
| `tone.bright` | Brightness (front dial, where AIR was; D-110): the top of the whole sound up or down, a first-order shelf at 2.5 kHz | −100 to +100% (±8 dB) | 0% (not run) |
| `macro.shine` | Shimmer/Texture (front dial; D-107): adds a wide, climbing shimmer and a faint texture bed on top of what is set | 0–100% | 0% (nothing added) |

The front panel's Air dial is `dist.air` itself and its Grains dial `grain.mix`, so `macro.air` was never built (D-101).

A hundred and six parameter IDs once the `<band>` and `<field>` groups are expanded. **The Axis is the whole front panel for a first-time user.** At 0 the plugin is a null. Positive values drive a curve across the width, distance, space and air parameters; negative values drive the below stage's cutoff, shelf, scoop, narrow and sealed room together, so one gesture takes a sound from overhead to underground. The three Above trims and the ten `below.*` controls are what the Axis is moving, and touching one directly takes it off the Axis until Init puts it back — the same relationship a macro has to its targets everywhere else.

**Defaults are deliberately inert**: at the defaults the plugin is a null, a flat pass-through, so the first thing anyone hears is their own audio.

### The Subterranean stage

The Axis-down half of the plugin, and the part with the most character, so it gets its own section. The parameter prefix stays `below.` because it is the bottom of the Axis; the UI calls it **Subterranean**, and `below.mode` chooses what kind of below it is.

The three modes are not three effects. They are one chain — low-pass, earth EQ, comb body, warble, diffuser, narrow, sealed space — with different coefficient sets and different extras brought forward, which is why a mode switch is a crossfade rather than a rebuild. Two of them are physical models of real occlusion, and the third is the one people actually reach for most:

- **Underground.** Sound through earth, concrete or a floor. Earth absorbs high frequencies steeply and conducts low mids, so the low-pass sits low with a little resonance, the shelf fills in weight, presence is scooped out, and a low comb body adds the thud a solid mass gives back. The space is small, dead and sealed. Dry, heavy, close but buried.
- **Underwater.** Different physics, not a darker Underground. Sound moves about four times faster in water, which collapses the time difference between your ears, so localisation goes with it: underwater is **narrow but diffuse**, not wide. The high-frequency loss is steeper than earth's, moving water puts a slow warble on everything, and the body of water rings. So Underwater leans on three extras the other modes barely use: `below.warble` (slow pitch and delay modulation), `below.diffuse` (smear, so the source stops having an edge) and `below.comb` tuned higher. Optional bubble noise sits on top.
- **Through the wall.** The neighbour's party. A wall cavity resonance rather than a mass, so the comb is mid-tuned and narrower, the scoop is deeper than Underground's, and the sealed space becomes the *other* room — you hear its reverb more than the source. Cheap to add once the other two exist, and the most used of the three in practice. **Decide in Stage A** whether it ships in 1.0 or waits.

#### Extra parameters

These extend the parameter list above.

| ID | Control | Range | Default |
| --- | --- | --- | --- |
| `below.mode` | Subterranean mode | Underground / Underwater / Through the wall | Underground |
| `below.warble` | Warble depth | 0–100% | 0% |
| `below.warbleRate` | Warble rate | 0.05–8 Hz | 0.6 Hz |
| `below.comb` | Comb body amount | 0–100% | 0% |
| `below.combTune` | Comb body frequency | 40 Hz–1.2 kHz | 180 Hz |
| `below.diffuse` | Diffusion and smear | 0–100% | 0% |
| `below.bubble` | Bubble and debris noise | off, −60 to 0 dB | off |

#### Mode starting points

What each mode sets at full Axis-down, before Phase 3 tuning. These are the numbers to argue with by ear, not finished values, and every one of them is a `DECISIONS.md` entry once settled.

| Control | Underground | Underwater | Through the wall |
| --- | --- | --- | --- |
| `below.cutoff` | 180 Hz | 245 Hz | 450 Hz |
| `below.slope` | 48 dB | 48 dB | 24 dB |
| `below.reso` | 5% | 15% | 25% |
| `below.weight` | +4 dB at 40 Hz | 0 dB | +4 dB |
| `below.occlude` | left out (D-67) | left out (D-67) | −10 dB |
| `below.tilt` | left out (D-67) | left out (D-67) | −1 dB |
| `below.rumble` | left out (D-67) | left out (D-67) | 10% |
| `below.narrow` | 100%, fully mono | 92% | 70% |
| `below.comb` | 15% at 120 Hz | 35% at 300 Hz | 35% at 220 Hz |
| `below.warble` | 0% | 25% (3 cents) at 0.4 Hz | 0% |
| `below.diffuse` | 10% | 70% | 25% |
| `below.room` | 25%, 0.2 s | 40%, 0.2 s | 45%, the next room |
| `below.bubble` | left out (D-67) | left out (D-67) | off |
| `below.drive` | 5%, hard edge | 0% | — |
| `below.tone` | 1500 Hz | 6000 Hz | — |
| `below.press` | 60% | 0% | — |
| `below.wide` | 0% | 40% | — |
| `below.chorus` | 0% | 50% at 2.2 /s | — |
| `below.vast` | 0% | 22%, 3.5 s | — |
| `below.drift` | 0% | 15% at 0.12 /s | — |
| `below.soft` | 50% | 40% | — |
| `below.leak` | 50% | 0% | — |
| `below.breathe` | 0% | 40% at 0.15 /s | — |

Underground and Underwater above are settled by John and built (D-67, D-68, D-71: Underwater is wide, drifting and wet, where this plan had it narrow and no chorus); the third column is the first draft. On the host (D-69) the place holds these numbers, and the cutoff, resonance, weight, narrow, comb, warble, diffuse, room and drive controls are added to them: 0 is the preset. `below.weightFreq`, `below.edge` and `below.tone` are new; `below.bubble`, `below.occlude`, `below.tilt` and `below.rumble` do not exist.

**These are measured, not guessed.** John made three reference renders of the same source on 2026-11-25 — heaven, underwater and underground — and the numbers above come from analysing them. They live in `reference/` in the repo, gitignored, with the full analysis in `reference/MEASUREMENTS.md`. What the measurements changed from the first draft of this table: the knee is far lower than specced (200–300 Hz, not 700 Hz and 1.1 kHz), Underground is **fully mono** rather than 70% narrowed, the weight shelf is smaller because both below modes keep 80–200 Hz intact rather than boosting it, and the sealed space is shorter — the references reach −30 dB in 0.15–0.18 s. The distinguishing feature of Underwater is confirmed as **slope, not corner**: 24–36 dB per octave against Underground's 12–18, measured over the same octave. Warble could not be separated from the source material's own rhythm, so it has no reference number yet and is tuned by ear in Phase 3.

Two rules keep the modes honest. **A mode must be recognisable with the Axis alone**, no advanced tweaking: if a listener cannot tell Underwater from Underground at full travel, the coefficient sets are too close. And **Underwater is not a chorus pedal**: the warble modulates delay and pitch by a few cents at most, under a second of cycle, with the diffuser doing the real work. If it sounds like modulation rather than like water, the depth is too high and the diffusion too low.

### The space engine, both sides

The space engine runs **two independent reverbs, one per side**, and that is what lets it do something a stereo reverb cannot: put the left ear in a small dead room and the right in a long bright one. Each side has its own size, decay, damping and pre-delay, written `space.size.<side>` and so on, where `<side>` is `a` (left) or `b` (right).

Three controls sit on top of the two sides, and they are the reason this is one feature rather than two reverbs bolted together:

- **Link** (`space.link`, 0–100%, default 100%). At 100% side B mirrors side A, which is an ordinary stereo reverb with one set of controls and half the UI showing. Turn it down and the two sides separate by that proportion, so asymmetry is a thing you dial in rather than a thing you have to build by hand. Most users will never leave 100%, and that is fine — the default has to be the simple case.
- **Morph** (`space.morph`, −100 to +100, default 0). The crossfade, and the control worth automating. At −100 both channels hear room A; at 0 each channel hears its own room; at +100 both hear room B. So one sweep takes the listener from one room, through a space split between two, into the other — and because it is a parameter like any other, an LFO or an envelope can drive it. `space.morphRate`, `space.morphDepth` and `space.morphSync` make that built in rather than something you have to draw in automation.
- **Return pan** (`space.pan`, −100 to +100, default 0). Pans the wet return only, independent of the dry. Constant-power, same law as the band panner. With the two sides set differently, this is what decides whether the asymmetry reads as "wider" or as "leaning".

| ID | Control | Range | Default |
| --- | --- | --- | --- |
| `space.link` | Link side B to side A | 0–100% | 100% |
| `space.morph` | Which side both channels hear | −100 (A) to +100 (B) | 0 |
| `space.morphDepth` | Morph LFO depth | 0–100% | 0% |
| `space.morphRate` | Morph LFO rate | 1/4 bar to 16 bars, or 0.01–5 Hz | 4 bars |
| `space.morphSync` | Sync morph to host | off / on | on |
| `space.pan` | Wet return pan | −100 to +100 | 0 |
| `space.predelay.<side>` | Pre-delay per side | 0–250 ms | 18 ms |

Four things to get right, and they are the difference between this sounding expensive and sounding broken:

1. **It costs two reverbs.** Truly independent size means two delay networks; there is no sharing that trick away. The space engine is already the most expensive module, so Phase 3 measures it with both sides running and the Link at 0, and if it will not fit the budget the lines drop from eight to six per side before anything else is cut.
2. **In mono it muddies rather than cancels.** Two uncorrelated reverb tails sum to roughly +3 dB instead of cancelling, so the level survives — but the character does not, and a mix with the sides set far apart turns to mush on a phone. The harness therefore measures mono-sum delta with the Link at 0 and the sides deliberately mismatched, and that measurement is a gate on the module, not a note.
3. **Asymmetry on the wet only, never the dry.** The two pre-delays are what tempts a Haas-style trick on the source itself. The dry path stays untouched: everything asymmetric happens after the send, which is why this is mono-safer than the decorrelator and may be pushed harder.
4. **The Subterranean sealed space stays single-sided.** Being enclosed is a symmetric sensation; a buried sound with two different rooms around it reads as a mistake rather than as a place. Below the Axis, one room, mono-leaning, as before.

The morph is also the one place in the plugin where reverb becomes movement rather than depth, which makes it the natural partner to the auto-pan. Worth trying them at related rates once both exist.

### The wet buses, the duck and the transient shaper

This section exists because of how John actually made the reference renders, which turned out to be a better architecture than the one first written here. The original plan had one reverb and a pre-delay. The references were made with **three things the plan was missing**, and the measurements back all three up.

**Separate, independent wet buses.** Reverb and delay each get their own send and their own signal, in parallel, rather than a delay feeding a reverb. The heaven reference measures a 13 ms inter-channel offset and a 6 dB average level difference between channels with 4 dB of spread — that is not a phase trick on one signal, it is genuinely different content on each side, which is what independent buses give you and a single stereo reverb does not.

**A transient-keyed duck on the wet.** The dry's transients push every wet bus down on the hit, and the wet swells back between hits. This is the trick that lets an enormous space sit behind a rhythm without smearing it, and it is measurable: the underwater reference has the **softest attacks and the highest crest factor** of the three files, which is what ducking the wet does to an envelope.

**A transient shaper on the dry.** Attack up, sustain down, so the source stays sharp while the space does the work. Also measurable: heaven has the **sharpest attacks** of the three (99th-percentile envelope rise of 52 per ms against underwater's 25) while being by far the widest. Crisp source, washed surroundings, and the two do not fight.

| ID | Control | Range | Default |
| --- | --- | --- | --- |
| `delay.time` | Delay time | 1/32 to 2 bars, or 1–2000 ms | 1/8 |
| `delay.sync` | Sync to host | off / on | on |
| `delay.feedback` | Feedback | 0–95% | 25% |
| `delay.pingpong` | Ping-pong | 0–100% | 0% |
| `delay.tone` | Low-pass in the loop | 1–20 kHz | 8 kHz |
| `delay.width` | Delay return width | 0–200% | 140% |
| `delay.pan` | Delay return pan | −100 to +100 | 0 |
| `delay.mix` | Delay return level | 0–100% | 0% |
| `duck.amount` | Wet duck depth | 0–100% | 0% |
| `duck.release` | Wet duck release | 20–800 ms | 180 ms |
| `duck.targets` | What gets ducked | not built: all three are ducked (D-81) | all |
| `trans.attack` | Dry attack | −100 to +100 | 0 |
| `trans.sustain` | Dry sustain | −100 to +100 | 0 |
| `below.drive` | Subterranean saturation | 0–100% | 0% |

Four notes on building these:

1. **The duck is keyed from the dry, pre-everything.** Taking the key from the wet would make it chase its own tail, and taking it after the Subterranean stage would mean the key disappears exactly when the low-pass closes. One detector, on the dry input, shared by all three buses.
2. **The duck is not a compressor on the output.** It is a gain on the wet returns only, so the dry never moves. That is what keeps the rhythm intact, and it is why it cannot be confused with the guard stage's limiter.
3. **The delay is a bus, not an insert.** Its own filtering, feedback, width and pan, summing with the reverb return rather than running through it. At its default mix of 0% it does nothing, like every other wet module here.
4. **Subterranean saturation is voiced, not makeup.** `below.drive` is a mono saturation stage near the end of the below chain, and it is how the underground reference gets its slightly broken quality. Gain-compensated, so turning it up must not read as louder.

### Shimmer and granular: the top of the Axis

These two are what make the top of the travel somewhere rather than just wide. Neither appears in the heaven reference, which is reverb, delay and duck — so this is new creative ground rather than something being matched, and it is tuned by ear from the start.

**Shimmer** is a pitch shift inside the space engine's feedback loop: the tail comes back a fifth or an octave up, and what returns is pitched up again, so the sound climbs as it decays. It lives inside module 8 rather than being its own bus, because the feedback path is the whole trick.

**Granular cloud** is its own module: grains cut from a rolling buffer of the input and scattered across the field, with their own size, density, pitch, pan spread and reverse. It feeds the wet buses, so it stacks with shimmer rather than competing with it, and a freeze turns the last second of input into a pad that holds while the source moves on.

| ID | Control | Range | Default |
| --- | --- | --- | --- |
| `shimmer.amount` | Shimmer level in the loop | 0–100% | 0% |
| `shimmer.interval` | Transposition | −12, −5, +5, +7, +12, +19 semitones | +12 |
| `shimmer.feedback` | Shimmer regeneration | 0–90% | 40% |
| `shimmer.tone` | Low-pass on the shifted path | 1–16 kHz | 6 kHz |
| `shimmer.blur` | Grain size of the shifter | 40–200 ms | 90 ms |
| `grain.mix` | Granular return level | 0–100% | 0% |
| `grain.size` | Grain length | 20–500 ms | 120 ms |
| `grain.density` | Grains per second | 1–40 | 8 |
| `grain.pitch` | Grain transposition | −24 to +24 semitones | 0 |
| `grain.spread` | Pitch scatter | 0–100% | 20% |
| `grain.scale` | Quantise scattered pitches | off / octaves / fifths / major / minor / dom 7th / maj 7th / min 7th (D-186) | fifths |
| `grain.position` | Buffer position jitter | 0–100% | 30% |
| `grain.panSpread` | Pan scatter | 0–100% | 60% |
| `grain.reverse` | Chance a grain plays backwards | 0–100% | 0% |
| `grain.freeze` | Hold the buffer | off / on | off |
| `grain.shape` | Grain window (D-88) | Smooth / Clear | Smooth |
| `grain.timing` | Even to random grain timing (D-88) | 0–100% | 50% |
| `grain.room` | The cloud sent into the room (D-94) | 0–100% | 0% |
| `grain.delay` | The cloud sent to the delay, by itself (D-190) | 0–100% | 0% |
| `grain.shimmer` | The cloud sent to the shimmer, by itself (D-190) | 0–100% | 0% |
| `grain.octave` | Two grains in three an octave away (D-186) | off / up / down / both | off |
| `grain.soften` | No ticks: longer grains, clicks held down, a softer top (D-184) | 0–100% | 40% |

Five things that decide whether these sound expensive or amateur:

1. **Shimmer in a feedback loop can run away.** Pitch shifting up adds energy at the top every pass, so the shifted path is low-passed (`shimmer.tone`, defaulting to 6 kHz) and `shimmer.feedback` is capped at 90%. The guard stage catches the rest, but a module that needs the guard to stay bounded is a module that is not finished (session rule 6).
2. **Grain-based transposition is the right cheap choice here.** A phase vocoder sounds better in isolation, but the reverb smears a grain shifter's artefacts into exactly the texture shimmer is for, so two crossfaded varispeed taps with a Hann window is both cheaper and more idiomatic. Revisit only if it sounds bad on sustained material, where grain shifters are weakest.
3. **Pan-scattered grains decorrelate, so they cost mono.** `grain.panSpread` at 100% with high density is the one place outside Ultra width that can push the mono fold past the gate. The granular module gets its own mono-sum measurement at full spread, and the correlation guard sees its output like everything else.
4. **Quantise the pitch scatter by default.** Unquantised ±24 semitones of scatter is where granular turns into mush on anything tonal. Defaulting `grain.scale` to fifths keeps it musical on a pad and out of the way on drums, and `off` is there for anyone who wants the mush.
5. **Freeze has to be click-free and obvious.** Crossfade into the held buffer over about 20 ms, and the UI has to show that it is frozen, or someone will leave it on and wonder why the plugin stopped responding to the track.

Both are driven by the Axis at the top of its travel: above roughly +60, shimmer and granular come in together on the Axis curve, so one gesture takes a dry source up into a pitched, grain-scattered wash. They stay fully available in the drawer for anyone who wants them without the rest of the Axis. *(As built, D-92: by John's choice the cloud comes in from Sky, reaches his Space setting at Space and his Heaven setting at Heaven, and below only from -80, to a dark cloud at the bottom (D-93). It plays beside the wet buses, and Grain Room sends it into them, by hand and more toward Heaven and at the bottom (D-94).)*

**What this costs the schedule.** Shimmer is about 2 sessions inside Phase 3; granular is about 3 of its own in Phase 5. That takes the project to roughly 49 sessions, and it sharpens the cut-line question: if something has to give, **cut Phase 4, the binaural mode, before cutting these**. Shimmer and granular serve the half of the plugin the name promises and work on every system; the 360 mode is headphone-only and the hardest thing here to get right.

## Glossary

| Term | Meaning |
| --- | --- |
| Mid, side, M/S | Mid is the part both channels share, (L+R)/2; side is what differs, (L−R)/2. Every width control in this plugin is a gain on the side signal. Turning side up past a point is what makes a mix fall apart in mono, which is why the guard stage exists. |
| Width, expansion | How far apart the two channels sound. 100% is the input untouched, 0% is mono, 200% is the side doubled. |
| 180 degrees | Full left-to-right separation across a speaker pair, with nothing in the middle. The widest honest claim for the stereo stage. |
| 360, binaural | The headphone-only mode, where HRTF filtering puts sounds behind, above and below the listener. Called Binaural in the UI, never "3D". |
| Correlation | How alike the two channels are, from +1 (identical, so mono) through 0 (unrelated) to −1 (one is the other inverted, so silent in mono). The meter shows it and the guard acts on it. |
| Mono compatibility | Whether the mix survives being summed to one channel, which is what a phone speaker, a club fill and most Bluetooth speakers do. The test is always the mono-sum button, never a guess. |
| Decorrelation | Making two channels different enough to sound wide without making them cancel. Done here with all-pass networks rather than comb-filtering delays, so the mono sum keeps its level. |
| All-pass section | A filter that leaves the level of every frequency alone and changes only its phase. Cascading several with different coefficients per channel is the clean way to widen a mono source. |
| Haas effect | A delay under about 30 ms between channels reads as direction rather than echo. Cheap width, but it combs in mono, so it is off by default and capped at 25 ms. |
| ITD, ILD | The two natural direction cues: the time difference between ears, and the level difference. The panner uses level; the Haas control and the HRTF use time. |
| HRTF, HRIR | Head-related transfer function: how a head, ears and shoulders colour a sound from a given direction. Its impulse-response form, the HRIR, is what the binaural renderer convolves with. |
| SOFA | The AES standard file format HRTF sets ship in. Steam Audio and libmysofa both read it; custom-set import is a Stage I item. |
| Ambisonics | A way of storing a whole sound field independent of speakers, decoded to headphones or any layout afterwards. Not in 1.0; the Stage I route if the plugin ever needs more than two channels out. |
| Band | One of the three frequency ranges, Low, Mid and High, set by the two crossovers. |
| Field | One of the four things that can be aimed at a band: width, position, distance and texture. Each has its own ADSR. |
| Linkwitz-Riley, LR4 | The crossover used to split the bands. Two cascaded Butterworth filters per slope; the bands sum flat and add no latency. |
| Para-EQ selector | The band editor drawn as an EQ curve: bands are nodes you drag, crossovers are the handles between them. |
| Distance cue | What makes something sound far away: less direct level, a little pre-delay, less treble, and more of the room. All four move together on one control. |
| Direct-to-reverberant ratio | The balance of dry source to room sound. The strongest distance cue there is, and the reason distance is a send rather than a volume knob. |
| Air absorption | High frequencies lost over distance, modelled as a gentle low-pass that closes as distance rises. |
| Pre-delay | The gap before the room answers. Long pre-delay keeps a source close with a big space behind it; short pre-delay pushes it into the space. |
| Space engine, FDN | The reverb. A feedback delay network: a set of delay lines fed through a mixing matrix, cheap and smooth, with no impulse response to license. |
| Texture field | The noise bed: filtered noise with its own width, position and envelope, for ambience that the source alone cannot give. |
| Goniometer | The dot-cloud display that shows where energy sits between the channels. Tall and narrow is mono, round is wide, a diagonal line means one side dominates. |
| Bass mono | Summing everything below a cutoff to the centre. Standard practice for anything going to vinyl or a club system, and on by default at 120 Hz. |
| Correlation guard | The automatic back-off: when the mono sum starts cancelling, side gain is pulled down just enough, with a light that shows when it is working. |
| True peak, dBTP | The real peak of the reconstructed waveform, which can exceed the sample peak. The output ceiling is set in dBTP. |
| Guard stage | Bass mono, correlation guard, limiter and bad-number guard, always last and always on. |
| Parallel outputs | OUT 2 and OUT 3, carrying the left and right halves of the processed field as their own buses, for routing to separate mixer tracks. |
| Macro | One of the three front-panel controls (Width, Depth, Air), each driving a curve across many parameters. |
| Init, Rand | Init restores the defaults, which are a flat pass-through. Rand gives a random setting within musical ranges. |
| Render tool, harness, standard set | The render tool is the command-line program that runs the DSP on WAV files. The harness is its automated test suite, and "standard set" means the null test, the mono-sum test, the correlation test, the sweep test and the safety tests. |
| Null test | Rendering the plugin at its defaults and subtracting the input. Anything above −100 dBFS is a bug. |
| PDC | Plugin delay compensation: the host lining tracks back up after a plugin reports latency. Binaural mode depends on it. |
| CI | GitHub Actions, which builds and tests every push (Windows and Linux; macOS on version tags). |
| JUCE, CLAP | The framework the plugin shell is built with, and the second plugin format it is built as alongside VST3. |
| The Axis | The front-panel control that runs from −100 (fully below) through 0 (a true null) to +100 (fully above). Everything else in the plugin is either what the Axis drives or a trim on top of it. |
| Above, below | The two directions of the Axis. Above is additive: width, air, distance, movement. Below is subtractive: a closing low-pass, weight added at the bottom, presence taken out, width folded in, and a small dead space. |
| Occlusion | What a solid object between the source and the listener does to a sound: high frequencies lost, low frequencies conducted, presence gone, and the room heard rather than the source. The below stage is an occlusion model, which is why it is subtractive rather than just narrow. |
| Earth EQ | The two-band EQ inside the below stage: a low shelf that fills in weight the way a floor or a wall conducts bass, and a wide scoop at 1.5–6 kHz that takes out the presence the ear uses to judge nearness. Together with the low-pass they are what makes "underground" read as a place rather than as a filter sweep. |
| Sealed space | The below stage's own small, dark, early-reflection-only room, with no bright reflections and no long tail — the opposite of the space engine above it. It is what stops a buried sound from also sounding dry and close. |
| Side A, side B | The space engine's two independent reverbs, A on the left and B on the right, each with its own size, decay, damping and pre-delay. Link collapses them to one; Morph decides which one both channels hear. |
| Morph | The crossfade between the two sides of the space engine, from room A everywhere, through a room per channel, to room B everywhere. Automatable, with its own LFO, which is how reverb becomes movement rather than only depth. |

## How to use this playbook

Work through nine stages in order, one step or one module per Claude session, and end every session with a written handoff. That rhythm is what lets a new session continue without re-deriving anything.

### Kickoff prompt

Paste this as the first message of every build session, filling in the brackets:

```
You're continuing Parallux: As Above So Below, a spatial plugin built on one axis.
Up: mono to ultra-wide, per-band panning, distance, air, and 360-degree placement
on headphones. Down: low-passed, weighted, presence-scooped, narrowed and sealed,
so the signal sounds like it's underground. Built in FL Studio on my Windows PC.
You're running in Claude Code inside the parallux folder (C:\dev\parallux).

Read the plan first. It's in docs/plan/: a Markdown export of the Parallux build
playbook. Start with its "Read this first" section, then "Modules at a glance". If
docs/plan/ is missing or looks out of date, stop and tell me so I can re-export it;
the live doc is https://claude.ai/artifact/2waiAymhQLnw7C5864sCoW but it needs my
sign-in.

Then read CLAUDE.md, docs/STATUS.md and docs/DECISIONS.md (they don't exist yet in
Stage A).

Today's step: [e.g. Stage E, Phase 3, Below stage, step 4 of 7].

Do only that step, following the playbook's session rules. Finish by running the
tests, updating docs/STATUS.md, committing and pushing, and giving me a short list
of exactly what to listen for — on monitors, on headphones and in mono.
```

### Handoff files

Stage B creates these in the repo, and every session keeps them current:

- `CLAUDE.md`: the session rules and code conventions (see "Session rules and file templates"). Claude reads it automatically when working in the repo.
- `docs/STATUS.md`: current stage and step, what was done last, what is next, what is waiting on you, known issues.
- `docs/DECISIONS.md`: every settled decision, so no session reopens one.
- `docs/plan/`: a Markdown export of this doc, so code sessions have the specs next to the code. It is Claude's main copy of the plan, because Claude Code cannot open the doc link, which needs your sign-in. You re-export it from the doc's menu whenever the doc changes.
- `docs/LATER.md`: the parking lot. Anything that is a good idea but not this stage goes here instead of into the build.

### Where the code runs

Claude works on your PC through Claude Code, a terminal program (setup in the next section). It edits the code in `C:\dev\parallux`, builds with Visual Studio's compiler, runs the render tool and the tests, and commits and pushes to GitHub. GitHub Actions also builds Windows, Linux and macOS on every push, which checks the other platforms and runs the Linux-only sanitizers. If a session ever runs in the cloud instead, the steps are the same, except that you download the Windows build from CI.

### Your part in every loop

Install the new build with `scripts\install-dev.cmd`, play it, and report back using the stage's checklist. Claude cannot hear anything, so your ears are the final test on every step, and for this plugin that means three listens, every time:

1. **Monitors**, for whether the width is real and the balance survived it.
2. **Headphones**, for placement, depth and anything the binaural mode claims.
3. **Mono**, through the mono-sum button and then through one speaker, for what the width cost you.

A module that passes two of those and fails the third is not done. Most of the ways this plugin can go wrong are inaudible on the first listen and obvious on the third, which is why the mono check is in every checklist rather than saved for the end.

## Setting up Claude Code on your PC

Claude Code is Claude running in a terminal window on your PC. Started inside the `parallux` folder, it reads and edits the code, runs Visual Studio's compiler, the render tool and the tests, and commits and pushes to GitHub, all on your machine. In auto mode it works through a whole step without stopping to ask before each command. Do this setup once, before Stage A.

If you already have Claude Code installed and working from an earlier project, skip to step 4 and just make the new folder.

You need a Claude Pro, Max, Team or Enterprise plan (the free plan does not include Claude Code), Windows 10 version 1809 or later, and an internet connection. Installing it does not need administrator rights.

1. Install Git for Windows from git-scm.com with the default options. Claude Code uses its Git Bash for shell commands (without it, Claude Code falls back to PowerShell), and its Credential Manager remembers your GitHub sign-in.
2. Install Claude Code. Open PowerShell (Start menu, type "PowerShell") and run:

```
irm https://claude.ai/install.ps1 | iex
```

In Command Prompt instead (the prompt has no "PS" in front), run:

```
curl -fsSL https://claude.ai/install.cmd -o install.cmd && install.cmd && del install.cmd
```

It updates itself in the background from then on.

3. Check it. Close the window, open a new one, and run `claude --version`, then `claude doctor`. If `claude` is not found, see Anthropic's "Troubleshoot installation and login" page.
4. Make the project folder and put the plan in it:

```
mkdir C:\dev\parallux\docs\plan
cd C:\dev\parallux
```

Export this doc to Markdown from the doc's menu and save the files into `C:\dev\parallux\docs\plan`.

5. Start Claude and sign in. In that folder, run `claude`. The first time, a browser window opens so you can sign in to your Claude account.
6. Turn on auto mode. In auto mode Claude runs commands and edits files without asking, while a separate safety check blocks risky actions such as downloading and running scripts, sending data out, force-pushing or otherwise throwing away work, and mass deletions. Recent versions start in auto mode by default; the current mode is shown under the prompt box. To be sure, start with `claude --permission-mode auto`, or press Shift+Tab during a session to cycle through the modes. To make it the default for every session, put this in `C:\Users\<your user name>\.claude\settings.json` (create the file if it does not exist):

```
{
  "permissions": {
    "defaultMode": "auto"
  }
}
```

It has to go in this user file: auto mode set in a project's own `.claude/settings.json` is ignored.

7. Project permissions. In Stage B, Claude adds `.claude/settings.json` to the repo, so routine build commands never prompt and dangerous ones are always refused, whatever the mode:

```
{
  "permissions": {
    "allow": [
      "Bash(cmake *)",
      "Bash(ctest *)",
      "Bash(git status*)",
      "Bash(git add *)",
      "Bash(git commit *)",
      "Bash(git pull*)",
      "Bash(git push origin *)"
    ],
    "deny": [
      "Bash(git push *--force*)",
      "Bash(git push * -f*)",
      "Bash(git reset --hard*)",
      "Bash(git clean *)"
    ]
  }
}
```

If Claude Code is running its commands through PowerShell (no Git Bash), Claude adds the same rules written as `PowerShell(...)` instead of `Bash(...)`.

8. Start each build session. Open a terminal, run `cd C:\dev\parallux`, then `claude`, and paste the kickoff prompt with the brackets filled in.
9. Leave it working and follow along from your phone (optional). Start the session with Remote Control instead:

```
claude remote-control --permission-mode auto
```

The first time, answer `y` to enable it. Press the spacebar for a QR code and scan it with the Claude app; you can then follow and reply to the session from your phone or at claude.ai/code. The PC has to stay on and the terminal window open, so set Windows not to sleep while plugged in (Settings, System, Power).

**Safety.** Auto mode cuts down the questions but does not guarantee safety. Start Claude only inside `C:\dev\parallux`, and let it commit and push after every step so anything can be rolled back. Never use `--dangerously-skip-permissions` (bypass mode) on this PC: it switches every check off, and Anthropic recommends it only inside an isolated container or virtual machine.

**What still needs you.** Claude cannot hear audio. You install each local build with `scripts\install-dev.cmd` (made in Stage B; after a one-time setup run as administrator, it needs no special rights), listen on monitors, headphones and in mono, and work through the checklists, plus anything in "What you provide".

Reference: Anthropic's Claude Code docs, pages "Advanced setup" (code.claude.com/docs/en/setup), "Choose a permission mode" (code.claude.com/docs/en/permission-modes), "Configure permissions" (code.claude.com/docs/en/permissions) and "Remote Control" (code.claude.com/docs/en/remote-control).

## Roadmap

Nine stages, a gate on each. Nothing starts until the stage before it is signed off, and the gate is always something you can hear or see, never "the code is written".

| Stage | Goal | Sessions | Gate |
| --- | --- | --- | --- |
| A · Lock decisions | A written decision log, so no later session reopens a settled question | 1 | `DECISIONS.md` complete and marked approved |
| B · Workshop and repo setup | A loadable blank plugin, built automatically on every push | 2 | It loads in FL Studio and CI is green |
| C · Design and wireframes | Agreement on how it looks and how the Axis and the band editor behave, before any UI code | 2 | You have approved the wireframes, one style frame, the palette and the font |
| D · Pipeline | All the plumbing: engine blocks, guard stage, parameters, render tool, host behaviour | 5 | Every box in the Stage D checklist ticked, including the null test |
| E · Modules (Phases 1–6) | The actual engine, both directions of the Axis, one module at a time | \~30 | Every module signed off on monitors, headphones and in mono |
| F · Presets and polish | The finished instrument: meters, Axis curves, presets, performance | 6 | A full mix processed start to finish with no surprises, inside the CPU budget |
| G · Beta | Other people's rooms, speakers and ears find what yours did not | 2 weeks | No open crash, click or mono-collapse bugs, and the host matrix has passed |
| H · Release | A version 1.0 anyone can install | 3 | 1.0 published and installing cleanly on a fresh PC |
| I · Later | Ambisonics, custom HRTF sets, head tracking, a hardware port | decided after 1.0 | Each item signed off on its own, or recorded as not wanted |

Stages D–F are the build; A–C come before any audio code, and G–I take it to release and beyond.

**Roughly 49 sessions plus two weeks of beta**, which at one session a day most days is about two months of evenings to 1.0. That is an estimate, not a promise: `STATUS.md` keeps a running count against it, and if Phase 4 runs more than 50% over, the cut line in Stage E takes it out of 1.0 rather than letting the date slide.

This is a mixing and mastering tool as much as a creative one, which changes the order of priorities from a glitch or distortion plugin. **Phase 1 is the whole product in miniature**: width, decorrelation and the guard stage. If that trio is not clean, mono-safe and musical, nothing built on top of it matters, so it gets its own phase and its own sign-off before a single band is split.

## What you provide

Everything Claude cannot make or decide for you, with the stage that first needs it.

| What | Details | Needed by |
| --- | --- | --- |
| Windows PC, FL Studio, audio interface | Tell Claude the FL Studio version in Stage A; install the interface's ASIO driver and set the buffer to 128 samples | Stage B |
| Monitors, headphones and a mono reference | All three, because this plugin is judged on all three. The mono reference can be a single monitor, a phone speaker or a Bluetooth speaker — something unglamorous that represents where the mix will actually get checked | Stage D |
| GitHub account | Private repo `stress-test`, which Claude Code pushes to with your own GitHub sign-in | Stage B |
| Test audio | 8–12 WAVs at 44.1 or 48 kHz, and this set matters more than usual: a **mono** vocal, a **mono** synth or guitar, a **mono** bass, a mono drum loop, a wide stereo pad, a stereo drum bus, a full mix, and one already-too-wide track that needs narrowing. Mono sources are the main thing this plugin is for, so most of the set is mono | Stage B |
| Name and maker | Final product name, manufacturer name, and two 4-character codes (plugin and manufacturer); Claude can propose them | Stage A |
| License decision | Just for you, free release or paid; sets the JUCE licence and the code license | Stage A |
| Reference plugins | Fruity Stereo Enhancer, Fruity Stereo Shaper and Spreader ship with FL Studio, so those A/Bs cost nothing. Say in Stage A which others you own — the plugin description names Sprite and Ether, which are the AIR plugins bundled with MPC; confirm those are the ones you meant | Phase 1 (FL ones), Phase 3 (the rest) |
| HRTF set decision | Which head-related transfer function data ships with the plugin, from the options in "Gaps closed", item 8 | Stage A (choice), Phase 4 (in the build) |
| Logo or wordmark | SVG or a 2000 px transparent PNG, plus the font's name and license if it came from a font | Stage C |
| Font | A font whose license allows embedding in software; approve Claude's shortlist | Stage C |
| Look and colors | Approve one style frame and the palette, including the colors the three bands get in the band editor and the goniometer | Stage C |
| Listening sign-off | Every module's checklist in Stage E, on monitors, headphones and in mono | Every module |
| Beta testers | 3–5 people, ideally at least one who mixes on headphones only and one who plays their mixes on a big system | Stage G |
| Demo audio | Loops you made or licensed for demos — not the private test set | Stage H |
| Code-signing certificate (optional) | Removes Windows SmartScreen warnings on public downloads | Stage H |
| Apple Developer account (optional) | Only for a signed Mac release | Stage H |
| Mac or a Mac tester (optional) | Only for a Mac release; needed for the listening checks and `auval` | Stage H |
| Zone backgrounds | Two columns (earth and water), three layers each, painted or generated to the spec in "Making the zone backgrounds". Yours to make; Claude wires them up | Stage C (approved look), Stage F (final files) |

Also needed: a paid Claude plan before Stage A (Pro or above; Max recommended for Stage E's longer sessions).

### About the reference plugins

This plugin is **inspired by** a category, not cloned from one product. Fruity Stereo Enhancer's phase-offset and stereo-separation controls, Fruity Stereo Shaper's left/right matrix and its 30 ms stereoising delay, Spreader's mono-safe widening, and the width-and-space sections in the AIR plugins are all reference points for *what a control should feel like* and *what range is musical*. None of them is reverse-engineered, and no preset, curve or impulse response is copied from any of them.

Where an A/B is called for in a phase, it is a judgement call about musicality: does our 60% width sound like a sensible 60%, or does it sound broken. Claude writes the comparison into `DECISIONS.md` as a tuning note, never as "match plugin X". If you do not own a plugin named in a phase, say so and that phase's A/B is dropped; the objective tests in the harness are what actually gate the module.

## Stage A · Lock decisions

One Claude Code session in `C:\dev\stress-test`, after the setup above, with this doc's Markdown export already in `docs\plan\`. Stage B later makes that folder the GitHub repo.

**Goal:** a written decision log, so no later session reopens a settled question.

1. Claude gathers every open question into `docs/DECISIONS.md`, each with a recommended answer. Today that list is:

| Question | Recommended answer |
| --- | --- |
| How the name is used | **Parallux** is the product name and **As Above So Below** is the subtitle. Recommend: the plugin registers as "Parallux" (plugin lists truncate, and nobody types a subtitle), the subtitle appears on the UI header, the splash and the release page, and the repo and folders are `parallux`. Search plugin databases and trademarks for "Parallux" before Stage H |
| Is the binaural (360) mode in 1.0? | Yes, as Phase 4, but behind the cut line: if it slips, it becomes 1.1 and the mode selector ships showing "Binaural — coming soon". The axis still works without it |
| How much of the below stage is exposed? | Both: the Axis drives all ten `below.*` controls through one curve, and the advanced drawer exposes them individually. The brief says simple, and one knob satisfies that; hiding the filters entirely would make the plugin less useful to the people most likely to buy it |
| Which HRTF set ships? | Start with the MIT KEMAR set through a small built-in loader ("Gaps closed", item 8); keep Steam Audio as the fallback if the quality is not there |
| Band count | Three, fixed. Five is a later idea and goes in `LATER.md`; three bands cover the use cases and keep the UI simple, which was a design requirement |
| Parallel L/R outputs in 1.0? | Yes if Stage D proves FL Studio routes them (item 3); otherwise 1.0 ships the main bus only and the parallel buses move to 1.1 |
| Is the Ultra width mode in 1.0? | Yes. It is the top end of the axis, and the guard stage is what makes it safe |
| Envelope trigger default | Transient detection, because it works with no host setup. MIDI triggering stays available for anyone who wants it |
| Default state | A flat pass-through at Axis 0, null to −100 dBFS. No "enhanced" default, so nobody is sold a change they did not choose |
| Bass mono default | On, below 120 Hz. Settable and switchable, but on by default |
| CLAP build alongside VST3 | Yes, through clap-juce-extensions; it costs one CMake target and gets you Bitwig and Reaper users |
| Mac and Logic | Decide now: an Audio Unit from the same JUCE code is cheap to build but needs a Mac or a Mac tester plus a $99/year Apple Developer membership to ship signed |
| Pro Tools (AAX) | Post-1.0 at most; needs Avid's developer program and signing |
| Selling model | Decide now, because it sets the license: just for you, a free release, or paid (item 6) |
| Code license | See below. Settle it in this session |
| Plugin and manufacturer codes | Claude proposes a pair, for example `Prlx` and `BfTr`; they are permanent once anyone else has a build |
| Minimum sample rate support | 44.1 to 192 kHz, with the crossovers, the low-pass and the HRTF resampled rather than assumed |
| Which Subterranean modes ship in 1.0? | Underground and Underwater are the two you asked for and both are gates on Phase 3. Through the wall costs little once they exist and is probably the most used of the three, so recommend all three — but it is the one to cut if Phase 3 runs long, because the other two are the ones the name promises |
| Does Ultra get an exemption from the mono gate? | Yes, and visibly. The heaven reference loses 2.2 dB in mono, uniformly across the spectrum rather than in notches, with 4.45 dB of ripple against a first-draft gate of 1 dB and 2 dB. So the gate as written would reject the target sound. Recommend: Classic and 180 hold the strict gate, Ultra is allowed about 2.5 dB and 5 dB, the correlation meter shows the cost live, and the manual calls Ultra a creative mode rather than a mix-safe one. The alternative is holding the gate and accepting a narrower heaven |

Also add the items marked "Decide in Stage A" in "Gaps closed in the final review".

2. You answer each one, or accept the recommendation.
3. **Licensing.** JUCE is dual-licensed: AGPLv3 (your code must be open source) or the JUCE licence, with tiers set by revenue; the EULA is the binding text. The VST 3 SDK has been MIT since 3.8. If you want this plugin to sit alongside your other projects under one policy, AGPLv3 with copyright held by the maker entity is the simplest answer, and it keeps a commercial license possible later; outside contributions then need a contributor agreement to keep that possible. This is not legal advice; talk to a lawyer before any licensing deal. Third-party code goes in `THIRD_PARTY.md` with its notice: clap-juce-extensions is MIT, Steam Audio is Apache-2.0, libmysofa is BSD-3-Clause. Note that Apache-2.0 and BSD code can go into an AGPL project but not the other way round, so anything GPL-only (the IEM Plugin Suite, for example) is a reading reference and never a dependency.
4. **Freeze the parameter list.** Take the table in "Modules at a glance" and make it real: every parameter gets its permanent ID, range, default, Rand range and a display name grouped by module ("Width: Low") so FL's automation list stays readable. Each also gets the one-line description that feeds the hover help, the screen-reader label and the manual. IDs never change after the first build anyone else uses.
5. **Write down the claims.** One short section in `DECISIONS.md` listing exactly what the plugin will claim on its release page, and what it will not. "180-degree stereo expansion" and "headphone 360 placement" are claims the build can meet; "true 3D on any speakers" is not. Settling the wording now stops a marketing sentence from quietly becoming a feature request in Phase 4.

**Done when** `DECISIONS.md` is complete and you have written "approved" in it.

## Stage B · Workshop and repo setup

About an hour on your PC, then one or two Claude sessions. **Goal:** a loadable blank plugin, built automatically on every push.

### On your PC

- Install Visual Studio Community 2026 with the "Desktop development with C++" workload, keeping its defaults (CMake's generator is "Visual Studio 18 2026").
- Install Git, CMake 4.5 or newer, and VS Code. Then, in a terminal, run `git lfs install` and `git config --global core.longpaths true` once. Optionally exclude `C:\dev` from Windows Defender scanning, which speeds up builds a lot.
- Install your audio interface's ASIO driver and set the buffer to 128 samples.
- Create the private GitHub repo `parallux` (empty, no README); Claude connects the `C:\dev\parallux` folder to it.
- Copy your test loops into `C:\dev\parallux\test-audio\`. They stay private.
- Check that Claude Code is running in auto mode in `C:\dev\parallux`.

### In the session

1. Create the repo skeleton:

```
parallux/
  CLAUDE.md             session rules
  THIRD_PARTY.md        licenses and credits
  docs/STATUS.md        current stage, next step, known issues
  docs/DECISIONS.md     settled decisions (from Stage A)
  docs/LATER.md         the parking lot
  docs/plan/            Markdown export of this doc
  dsp/engine/           shared blocks: crossovers, all-passes, M/S, FDN, smoothers
  dsp/modules/          one folder per module, framework-free C++17
  dsp/below/            low-pass, earth EQ, narrow, sealed space
  dsp/hrtf/             HRIR loading, resampling and the partitioned convolver
  render/               command-line tool: WAV in, WAV out, benchmarks, test harness
  plugin/               JUCE shell: VST3, CLAP, Standalone, UI
  web-proto/            browser ear-test prototypes
  design/               wireframes and style frames (HTML)
  presets/              factory presets
  scripts/              install-dev.cmd and other helpers
  .claude/settings.json Claude Code permission rules
  test-audio/           your loops (Git LFS)
  .gitattributes        line endings; Git LFS for test-audio and HRIR data
  .github/workflows/    CI
```

2. Add pinned dependencies as git submodules: JUCE 9 (9.0.5 is what Pickle Dick pins, so Parallux matches it), clap-juce-extensions, Catch2 for unit tests. Nothing else yet — the HRTF decision from Stage A adds at most one more in Phase 4, and every other module in this plugin, the below stage included, is written from scratch rather than pulled in.
3. Add CMake presets for Debug and Release on Windows (MSVC through the Visual Studio generator, so builds work from any terminal, Claude Code's included), Linux (clang) and macOS, building VST3, CLAP and Standalone, plus an Audio Unit on macOS if Stage A chose a Mac release.
4. Set up CI: on every push, build on Windows and Linux (macOS only on version tags, to save Actions minutes), run the unit tests, the render harness and pluginval at its strictest level, plus three Linux clang jobs, one each with AddressSanitizer, ThreadSanitizer and RealtimeSanitizer (`-fsanitize=realtime`, Clang 20 or later), since the first two cannot share a build. Upload the Windows VST3 and Standalone as downloads, and make a release zip on a version tag.
5. Add the scripts, as PowerShell to match Pickle Dick: `scripts/setup-plugin.ps1` for the one-time JUCE fetch and first plugin build, `scripts/test-core.ps1` for the fast DSP loop, and an install step that copies the local Release build into `C:\Program Files\Common Files\VST3\Parallux Dev`, stopping with a clear message if FL Studio still has the old build loaded. A project `.claude/settings.json` is optional, not a step: neither Pickle Dick nor Easter Eggs has one, and auto mode works without it.
6. Build the blank plugin: a JUCE shell that passes audio through untouched, with the parameter list from Stage A already declared and nothing else. Then run the null test from the render tool: input minus output must be below −100 dBFS. That test runs on every push from here on, and it is the single most useful test this project has, because every module is later judged by what it does *relative* to this null.

### Your test

Run `scripts\setup-dev-folder.cmd` once as administrator, then `scripts\install-dev.cmd`, open FL, and load Parallux on a mixer track. It should load, pass audio, show its parameters in FL's automation list, and survive saving and reopening the project.

**Done when** that works and CI is green.

## Stage C · Design and wireframes

Two sessions. **Goal:** agreement on how Parallux looks and behaves before any UI code is written.

A spatial plugin lives or dies on its display. Width, position, distance and occlusion are invisible, so the UI has to show them, and it has to show the cost as clearly as the effect — that is what separates a tool from a toy. At the same time the brief says it must be **fairly simple to use**, which means the first screen is the Axis, a picture and three trims, and everything per-band or per-filter hides in a drawer until asked for.

### Wireframes

Grayscale, clickable HTML mock-ups, saved as HTML files in the repo's `design/` folder that you open in a browser and click through:

1. **Main window, simple view.** The Axis as the one large control, drawn vertically — up is above, down is below, centre is the null — with the field display beside it: a side-on view of the listener where the three bands are blobs whose left-right position is pan, whose spread is width, whose distance from the listener is distance, and which sink below the floor line as the Axis goes down. The three Above trims (Width, Depth, Air) under it; dry/wet, output trim and the mode switch (Stereo / Binaural) across the bottom; the goniometer, correlation read-out, axis read-out and guard light in the header; an Advanced button that opens the drawer. Designed at 900 × 560, scalable 75–200%.
2. **Advanced drawer: the band editor.** Para-EQ style: a frequency curve with the three bands as draggable nodes and the two crossovers as handles between them. Click a band to focus it; its width, pan, distance, send and solo controls appear underneath. Under the curve, one pan lane per band shows where it is panned and where the auto-pan has it, and is dragged to pan (added in Stage C, DECISIONS). Shows what the field display cannot: exactly where one crossover ends and the next begins.
3. **Advanced drawer: Subterranean.** The mode selector first — Underground, Underwater, Through the wall — then the low-pass (cutoff, slope, resonance) drawn on the same curve style as the band editor, with the earth EQ's shelf and scoop as curves on the same graph, and narrow, comb body, warble, diffusion, bubble and sealed space as controls beside it. Switching mode animates the curve and the controls to the new mode's settings, so you can see what a mode is rather than only hear it. The extras each mode barely uses are dimmed rather than hidden, so nothing moves around under your hands. This is the screen that has to make Subterranean look like a place rather than a filter bank, so it is worth a round of its own.
4. **Advanced drawer: space, texture and envelopes.** The space engine and the texture field as two panels. The space panel is the harder one: two sides of controls (size, decay, damping, pre-delay) with the Link control deciding how much of the B side is even shown, plus Morph, return pan, width and return level. At Link 100% it has to look like an ordinary reverb; the second side appears as the Link comes down. The texture field (type, level, band, width, duck) is the simple one, each with a small meter showing how much it is contributing, and the four ADSR editors with their amount controls, trigger selector, transient sensitivity and a light that blinks on each detected hit.
5. **The mono check and the guard.** How the mono-sum button looks while held, what the correlation meter shows as the width goes past safe, and what the guard light does when it acts. Also the Binaural mode's headphone notice: what it says, where it sits, and how it stops being annoying after the first time.

### Visual design

- **The figure and the zones.** The centrepiece, and the thing that makes the Axis explain itself: a stylised silhouette of a person, with the background changing according to where on the Axis the signal sits — **space** at the very top, **sky** below it, **ground level** at the null, then **underground** or **underwater** below, whichever Subterranean mode is selected (and the next room for Through the wall). The Axis value moves the figure; the mode decides which world is under the floor. Approve the five zones, the figure's style and how literal the art is before any of it is drawn.
- **How the zones blend.** They cross-dissolve rather than cut, over roughly 250 ms, with the figure staying put and the world moving around it. Decide in Stage C whether zone changes are continuous with the Axis (the horizon rising as you descend) or stepped at thresholds; continuous looks better and costs more to build, so it is worth one prototype in the browser before committing.
- **Style frames:** 3 options for the finished main window, each showing at least two zones so the range of the art is clear; you pick one.
- **Palette:** one color per band, used consistently across the field display, the band editor and the meters, checked for contrast and color-blindness. Plus a guard color that reads as a warning without reading as an error, and a palette per zone that keeps the meters and text legible against all five backgrounds — which is the real constraint on how dramatic the art can get.
- **Font:** a shortlist of fonts whose licenses allow embedding; you pick one.
- **Logo:** your wordmark cleaned up as SVG, a small icon from it at 16–256 px, and a social image for the release page.
- **Motion:** the figure and the zones move, so decide the smoothing now — fast enough to feel connected to the knob, slow enough not to jitter on every transient. The default is about 60 ms for the band blobs and 250 ms for a zone change. Reduced motion flattens all of it to a static frame of the current zone, which has to look deliberate rather than broken.
- **Asset pipeline.** Decide here, because it sets the work for Stage F: layered and procedural (gradients, vector shapes and particle layers drawn in code, composited at runtime) keeps the installer small and scales cleanly to 200%, but has a ceiling on how painterly it can look. Illustrated layers (one painted PNG set per zone, pre-rendered at two or three scales) look as good as the illustrator is, and cost install size and a redraw whenever the layout changes. A hybrid — painted backgrounds, procedural figure, procedural particles — is usually the right answer.

### Making the zone backgrounds

> **As built (D-100, D-103).** The world is 8-bit pixel art, not a painted column: two columns of six 160 × 104 tiles (heaven, space, sky, land, underground or underwater, hell or the deep sea), 160 × 624 each, in `design/zones` and built into the plugin from `plugin/resources/world`. They are drawn at that size and shown four times as big on the front panel's 640 × 416 screen with no smoothing, so there is no 2× master, no base/mid/fore split and no parallax. The Axis scrolls the column on the piecewise mapping in `plugin/World.cpp`, the shown Axis glides to the parameter (most of the way in about 250 ms), and the change between Earth and Water is a clean cut on the next frame (John asked for it over a dissolve), with the surface fixed on the ground line. The text below is the original painted-art procedure, kept for reference.

The owner paints or generates these; Claude wires them up. The whole design rests on one decision: **the zones are not five pictures, they are one continuous vertical world that the Axis scrolls through.** That makes the blend a scroll rather than a cross-dissolve, which is cheaper, looks better and removes every alignment problem between zones. There are two worlds, because the mode decides what is under the floor:

- **Earth column** — space, sky, ground, underground. Used by Underground mode and by Through the wall.
- **Water column** — the same top half, with underwater below the surface. Used by Underwater mode.

Switching mode cross-fades between the two columns at the same scroll position, so the surface stays put and only what is beneath it changes.

#### Canvas and geometry

Authored at 2×, so the UI stays sharp at 200% scale.

| What | Value |
| --- | --- |
| Plugin window, 1× | 900 × 560 |
| Viewport, 2× | 1800 × 1120 |
| Column canvas, 2× | 1800 × 5600 (five viewport heights) |
| Ground line | exactly 2800 px from the top, the vertical centre of the canvas |
| Axis mapping | +100 = top edge of canvas at top of viewport; 0 = ground line at viewport centre; −100 = bottom edge of canvas at bottom of viewport |
| Figure box | centre 700 × 700 of the viewport: keep it calm and mid-value, the silhouette sits here |
| Top safe strip | top 110 px of the viewport, under the header (meters, guard light): quiet and dark |
| Bottom safe strip | bottom 90 px of the viewport, under the mode switch and trims: quiet and dark |
| Zone centres, from the top of the canvas | space 560, sky 1680, ground 2800, below 3920 and 5040 |

#### The eight steps

1. **Set up the file.** One 1800 × 5600 canvas at 2×. Put guides at the ground line (2800), at each zone centre, and a 700 × 700 figure box that you can slide up and down the column to check any scroll position. Work in a format with layers you can export separately.
2. **Block the whole column in grayscale first.** Values only, no colour, no detail. This is the step that decides whether the plugin is usable: white meters and text sit over this art at every scroll position, so the column wants to read mid-to-dark overall, with its lightest passage around the sky zone and its darkest at the bottom. Slide the figure box down the whole column and check that nothing gets busy or light enough to swallow a readout.
3. **Generate or paint the five zones as overlapping tiles.** Five tiles at 1800 × 1400, each centred on its zone centre, so every tile overlaps its neighbours by about 280 px. If you are generating them, do all five in one sitting from the same style sentence and the same reference or seed, or the column will not look like one world; then paint over the overlaps by hand so the seams disappear. Art direction per zone is below.
4. **Stitch and resolve the transitions.** Drop the tiles into the column, blend the overlaps, and make the three thresholds read as crossings rather than as cuts: atmosphere thinning into space at the top, the horizon and the ground plane at the centre, and the soil-and-strata transition below. The transitions are where the illusion is won, so they get as much time as the zones.
5. **Build the water column.** Duplicate the file, keep everything above the ground line untouched, and replace the bottom half: a water surface seen from below at the ground line, then deepening water, then a dark seabed at the bottom edge. The surface has to sit exactly on the ground line so the mode cross-fade does not jump.
6. **Split each column into three layers.** `base` is opaque and holds the sky, water and ground masses. `mid` is transparent and holds the silhouetted terrain, strata, the water surface and anything that should move slightly faster than the base. `fore` is transparent and holds the small stuff — stars, dust, soil particles, bubbles, debris — which the plugin drifts and parallaxes. Keep `fore` sparse: it is the layer that is dropped first if the UI budget is tight.
7. **Check legibility, then export.** Screenshot the approved wireframe, lay it over the column at five or six scroll positions, and confirm every piece of text and every meter still reads — a contrast ratio of 4.5:1 or better against the art behind it. Then export: `base` as JPEG at quality 85, `mid` and `fore` as PNG with alpha, run them through a PNG compressor, and keep the two columns together under about 12 MB. Name them `earth_base.jpg`, `earth_mid.png`, `earth_fore.png` and the same for `water_`, in `design/zones/`.
8. **Hand them over and test in the plugin.** Claude moves them to the plugin's resources and wires the scroll to `macro.axis` and the column cross-fade to `below.mode`. Then you sweep the Axis end to end at 75% and at 200% UI scale, in Underground and in Underwater, and check three things: the scroll is smooth and never shows a seam or a canvas edge, the mode cross-fade does not shift the surface, and the UI stays inside its 2% budget with the window open.

#### Art direction per zone

Keep one style across all five. Nothing in the art may contain text, a logo, a recognisable character or anything traceable to another product's artwork, and reference images stay out of the repo.

| Zone | What it is | Values and palette | Detail to include | Keep out |
| --- | --- | --- | --- | --- |
| Space | Above the atmosphere, weightless, airless | Darkest and coolest; near-black with a faint rim of atmosphere at the bottom edge | Stars, a dust band, a very faint planetary curve at the lower edge | Bright nebulae behind the figure box; anything that competes with the header meters |
| Sky | High air, cloud, light | Lightest passage in the column; this is the one zone where text legibility is at risk | Cloud layers at two depths for parallax, a sun glow off-centre | Pure white anywhere near the figure box or the safe strips |
| Ground | Standing on the surface at the null, where the plugin does nothing | Mid-value, neutral, calmest of the five | A simple horizon, a flat plane, a hint of grass, stone or dust at the base | Landmarks, buildings, anything that suggests a specific place |
| Underground | Below the soil line: earth, strata, roots, concrete | Warm dark; browns, ochres, dull reds | Soil strata as horizontal bands, roots, a buried pipe or stonework, falling dust in `fore` | Caves large enough to read as open space — this zone is about being enclosed |
| Underwater | Below the surface, pressure and diffusion | Cool dark; blue-greens getting denser downward | The surface seen from beneath at the ground line, light shafts, suspended particles, bubbles in `fore`, a dark seabed at the bottom | Fish and wrecks; keep it abstract so it reads as a condition rather than a scene |

One more thing that is easy to get wrong: the figure is drawn by the plugin, not painted into the art, so every zone has to work with the same silhouette in front of it. That means a mid-value, low-detail passage behind the figure box in all five zones, and lighting that comes from roughly the same direction throughout the column — from above, since that is what the whole piece is about.

**Two review rounds per screen**, then it is final; a third round on the same screen means the screen gets simplified instead. Final art happens in Stage F, from these approved frames.

**Done when** you have approved the wireframes, one style frame, the palette, the font and the logo files, and they are recorded in `DECISIONS.md`.

## Stage D · Pipeline

About 5 sessions, one step each, **before any spatial module exists**. Goal: all the plumbing working on your PC, in FL Studio, with the guard stage already in place, so Phase 1 can be judged on sound alone.

**D-1 · Engine blocks.** The shared building blocks in `dsp/engine/`, each with unit tests: Linkwitz-Riley crossovers (LR4, minimum-phase, verified to sum flat within 0.1 dB), first-order all-pass sections, the M/S encoder and decoder, a constant-power pan law, parameter smoothers, an LFO with host sync, a transient detector, an ADSR, an 8-line FDN, and a seeded noise generator. Every block is framework-free C++17 and allocates nothing in `process()`.

**D-2 · Guard stage and metering core.** Built second, not last, because every later module is tested through it: the DC blocker, bass mono, the correlation guard, a true-peak limiter at `out.limit` (default −0.3 dBTP), and the bad-number guard that catches NaN and infinity and replaces them with silence rather than letting them propagate into the host. Plus the measurement core the meters later display: running correlation, per-band width, and the mono-sum difference in dB.

**D-3 · Parameter system.** All the IDs from Stage A declared through `AudioProcessorValueTreeState`, with smoothing on everything audio-rate, the three macros and their curves, Init and Rand, and a versioned save format from the first build so presets and projects keep opening as the plugin changes.

**D-4 · Render tool and harness.** The command-line tool that runs the DSP on WAV files, plus the standard set that gates every later module: the **null test** (defaults in, nothing out, below −100 dBFS), the **mono-sum test** (level of the mono fold compared against the dry mono, reported in dB per band), the **correlation test** (correlation of the output on a mono input, per band), the **sweep test** (frequency response of the mono sum, which is where comb filtering shows up as ripple), the **latency test** (reported latency matches measured latency, sample for sample), and the safety tests (silence in, silence out; a full-scale square wave in, nothing above the ceiling out; denormals and NaN survived). Also CPU benchmarks per module at 48 kHz and a 64-sample buffer.

**D-5 · Host behaviour and the FL Studio answers.** Mono and stereo layouts, including mono-in/stereo-out, which this plugin needs more than most. Latency reporting, offline-render equality, sample-rate changes, and the extra output buses for the parallel L/R feature, with the FL Studio questions below answered for real rather than assumed.

### Your test checklist

- At the defaults, the plugin is inaudible: A/B against bypass and hear nothing
- The null test passes in the render tool and in FL (record the output, invert, sum against the dry)
- Every parameter appears in FL's automation list under a readable name
- Moving a knob fast produces no zipper noise or clicks
- The plugin works on a mono track, a stereo track, and a mono track routed to a stereo bus
- Bass mono can be heard doing its job: a wide sub bass collapses to the centre below the cutoff
- The guard light comes on when you force the width past safe, and the sound pulls back rather than cancelling
- A full-scale square wave cannot get past the ceiling
- No dropouts at 64 and 512-sample buffers
- A saved project reopens with every setting intact
- An offline export matches what you heard live, twice in a row
- Sample rate changes from 44.1 to 48 to 96 kHz with no clicks and no retuned crossovers

### FL Studio questions to answer

- Does FL route the plugin's second and third output buses to separate mixer tracks, and how does that appear in the wrapper? If not, which of the fallbacks in "Gaps closed", item 3, do we take?
- Does FL compensate the latency the binaural mode reports, on the mixer track and on a send?
- Does Smart Disable switch Stress Test off during silence in a way that loses the space engine's tail? If so, the plugin reports its tail length, and the manual says to turn Smart Disable off for it.
- Does FL change the audio block size between calls? Nothing may assume a fixed block size; the stress test with random block sizes stays in the harness either way.
- Does the plugin's own window scale correctly at your Windows display scaling?

Answers go in `DECISIONS.md`.

**Done when** every box is ticked and the FL questions are answered.

## Stage E · Modules (Phases 1–6)

The longest stage. Every module goes through the same seven steps, usually over two or three sessions, and nothing moves to the next module until you sign off.

1. **Brief.** Claude re-reads the module's row in "Modules at a glance" and its parameters, and lists any choices still open for you.
2. **Ear prototype.** A browser version (Web Audio) with just that module's controls, running on your test loops, with a mono-sum button right next to the width control. You play with it and say what to change; ranges and defaults are settled here, because changing them is cheap now and expensive later.
3. **DSP.** Implement the module in `dsp/modules/<module>/` on the shared interface, framework-free, with unit tests.
4. **Render tests.** Run the standard set plus the module's own tests, check CPU against its budget, and render demo WAVs of every test loop — each one twice, once as stereo and once as the mono fold, so you can hear the cost without touching a knob.
5. **Plugin integration.** Parameters, Axis mapping, the field display and the band editor, the module's own meter contribution.
6. **Your test.** Remove Parallux from the FL project (or close FL), run `scripts\install-dev.cmd`, load it again, then work through the listening checklist below — monitors, headphones, mono.
7. **Sign-off.** You approve or list fixes; Claude fixes, updates `STATUS.md` and tags the build (for example `v0.3-below`).

### Build order

| Phase | Modules | Also built in this phase | Sessions |
| --- | --- | --- | --- |
| 1 | Decorrelator, Expander | Guard-stage tuning against real material; the mono-sum button | \~4 |
| 2 | Band splitter, Panner | The para-EQ band editor, the field display, auto-pan LFO with host sync | \~4 |
| 3 | Distance, Space engine (two sides, plus shimmer), Delay, Wet duck, Transient shaper, **Subterranean stage and its modes** | The Axis itself: both directions, their curves, the null in the middle, the axis read-out, and the space engine's two sides with Link, Morph and return pan | \~13 |
| 4 | Renderer (binaural), Elevation and rear | HRIR loading and resampling, partitioned convolution, crossfeed, latency reporting, the headphone notice | \~3 |
| 5 | Texture field, Granular cloud, Field envelopes | Transient detector tuning; the four ADSR editors | \~5 |
| 6 | Output routing | Parallel L/R buses, final Axis and trim curves, Init and Rand ranges | \~1 |

**Phase 1 is the whole product in miniature.** A decorrelator and a width control, judged on mono material, is where this plugin is won or lost: if a mono vocal can be made to sound genuinely wide and still survive the mono fold within about 1 dB, everything after it is detail. Spend the sessions here rather than saving them for the 360 mode.

**Phase 3 is where the plugin gets its name.** Distance, space and the below stage land together on purpose, because the Axis cannot be tuned in one direction at a time — the point at which "far above" stops and "under the floor" starts has to be judged by sweeping through it. The Subterranean stage is cheap DSP — a handful of filters, a comb, a modulator and a small room — so the sessions go on the curves rather than the code: how fast the low-pass closes against how fast the shelf fills in, whether the sweep is continuous or has a hole in the middle where the sound is neither placed nor buried, and whether each mode is recognisable from the Axis alone. Build Underground first and get it right; Underwater is then a second coefficient set plus the warble and the diffuser, and Through the wall is a third set plus the other room.

**Phase 3 is now oversized**, at roughly eleven sessions, because the reference renders showed the space work needs a delay bus, a wet duck and a transient shaper as well as distance, the two-sided reverb and the Subterranean stage. Split it the moment it drags rather than letting one phase run for a fortnight: distance and the two wet buses first, then the duck and the transient shaper, then Subterranean and its modes. Each of those three is a sign-off of its own.

### Listening checklist (every module)

- **Monitors:** the effect is obvious at 50% of its range and still musical at 100%
- **Monitors:** the centre of the mix stays put — the kick and the lead vocal do not wander or lose weight
- **Headphones:** placement matches what the field display is showing
- **Mono:** the mono fold loses no more than about 1 dB of level in Classic and 180 modes, or 2.5 dB in Ultra, and nothing disappears
- **Mono:** the sweep test shows no comb ripple deeper than about 2 dB, or 5 dB in Ultra; the heaven reference measures 4.45 dB once the source's own spectral structure is taken out of the metric
- **The Axis:** sweeping −100 to +100 by hand is continuous and musical, with no jump, no hole in the middle and a real null at 0
- **Below:** at full Axis-down the signal is buried but still *there* in the mix — occluded, not merely quiet or dull, and still recognisable as the same part
- No clicks when a parameter is moved quickly, including the crossovers and the low-pass
- Every control is useful across its whole range, with no dead spots
- Defaults sound good on a mono vocal, a mono synth, a drum loop and a full mix
- Stacked with the earlier modules, it still sounds intentional, not broken
- Works at 44.1, 48 and 96 kHz, and at 64 and 512-sample buffers
- The CPU meter stays calm with it and every earlier module on
- On an already-wide source it narrows as sensibly as it widens

### A module is done when

Claude checks all of this before asking for your sign-off:

- Every test in the standard set passes, plus the module's own tests
- The mono-sum and correlation numbers are recorded in `STATUS.md` for the module's demo renders, so a later change that makes them worse is visible
- Every parameter has a range, a default, a Rand range and at least one render test
- CPU is within its budget at 48 kHz and a 64-sample buffer, measured not estimated
- Nothing in `process()` allocates, locks or touches a file, confirmed by RealtimeSanitizer in CI
- Init restores the defaults and the plugin nulls again; 20 presses of Rand all sound usable and none trips the guard permanently
- The field display, the band editor and the meters agree with what the DSP is actually doing
- Its manual entry and hover text are drafted from the parameter list, demo renders are saved, `STATUS.md` and `DECISIONS.md` are updated and the build is tagged

### Cut line

If time gets short, ship 1.0 with Phases 1, 2, 3, 5 and 6, shimmer and granular included — a three-band spatial expander with distance, space, texture and envelopes, which is a complete product — and make Phase 4, the binaural 360 mode, version 1.1, with the mode selector showing "Binaural — coming soon". Take the cut line without further debate if Phase 4 runs more than 50% over its session estimate. The reverse cut is not available: the guard stage and the mono tests are never cut, because they are the difference between a plugin people trust and one they uninstall after one mix.

## Stage F · Presets and polish

About 6 sessions. **Goal:** the finished plugin, where the display tells the truth, the three macros are enough for most work, and the presets show what it is for.

1. **Final art.** The approved style frame built for real: knobs, the Axis control, the figure and its five zones, the field display, the band editor curve and the font, drawn from pre-rendered frames and cached layers so the UI costs almost no CPU. Everything animated redraws at 30 frames a second, not 60, stops when the window is hidden, and holds a hard budget: the whole UI, zone transitions included, stays under 2% of a core when nothing moves, and while anything moves costs no more than 2% of a core above a bare window of the same size animating at 30 frames a second on the same machine (D-123 part 4: that floor alone is 2.2-2.4%), measured with a profiler rather than by feel. Particles and parallax are the first thing cut if it does not.
2. **Meters that mean something.** The goniometer, the correlation read-out, per-band width bars, the axis read-out and the guard light, all fed from the measurement core built in D-2 rather than from a second set of calculations that could disagree with it. The mono-sum button is given its final behaviour: hold to hear the fold, with the level difference shown in dB next to it while held. A mix engineer should be able to use this plugin without reaching for a separate metering plugin to check what it did.
3. **Axis curves.** The heart of the polish stage. The Axis tuned against real material so that half travel in either direction is a setting you would actually use, full travel is the edge of taste rather than the edge of the parameter, and the sweep through zero is smooth in both directions. Then the three Above trims and the ten below controls checked at the extremes of the Axis, so a trim never fights the macro that is driving it. This is tuning work, so it is yours to judge: Claude proposes curves, you listen and say firmer or gentler.
4. **Presets and first run.** 30–42 factory presets built from the front panel (the Advanced pages are for going further), in three groups (John, D-138): **Studio**, at Land, practical work on space (width, mono to stereo, narrow, mono the bass, push back, a small room); **Above**, from Sky up, escalating from wide pads and soundscapes to the experiments; **Below**, its mirror, from under the floor to the Underworld and the Deep Sea, then the experiments — made together with you, each with a one-line description. Plus a first-run panel that explains the Axis in three sentences and recommends headphones for Binaural.
5. **Comfort and accessibility.** UI scaling 75–200%, hover descriptions and a help line (each switchable, with a "?" button), keyboard navigation, a JUCE accessibility handler with role, name and value on every custom control, a high-contrast option, reduced motion that stops the field display animating, and a readable-font option. Every control's description comes from the one written in the parameter list, so the hover text, the screen-reader label and the manual can never drift apart.
6. **Performance and robustness.** Profile with all three bands, the space engine, the texture field, the below stage and Binaural mode on at once; target under 8% of one core at 48 kHz with a 64-sample buffer, and under 3% in Stereo mode with the space engine off. Fix hot spots. Then the robustness pass: long random-input and random-automation runs with no crashes — including automation that slams the Axis from end to end, which is the most likely way a user finds a click — preset migration from every earlier version, and a day of the plugin left running on a loop with the sanitizers on.

**Done when** you have processed a full mix start to finish with no surprises, the CPU targets are met, and you would put this on a client's master.

## Stage G · Beta

About 2 weeks. **Goal:** other people's rooms, speakers, headphones and ears find what yours did not. A spatial plugin needs this more than most, because width is the one thing that sounds different in every room.

1. **The beta build**, with a feedback form and a local crash log (saved on the tester's machine; nothing is sent automatically).
2. **3–5 testers for 2 weeks**, chosen for their listening setups rather than their skills: at least one who mixes on headphones only, one who plays their mixes on a big system, and one who works mostly in mono-ish environments (a podcast or broadcast background is ideal). Issues tracked in the repo.
3. **Test matrix.** FL Studio plus Ableton Live, Reaper, Bitwig, and Cubase or Studio One (all have free trials, so you can run some yourself). In each: VST3 and CLAP where supported; mono, stereo and mono-to-stereo tracks; latency compensation checked with Binaural mode on, on a track and on a send; automation recorded and played back; an offline export compared against the live result; the parallel buses routed if the host supports them. Windows 10 and 11; 44.1, 48 and 96 kHz; buffers from 32 to 1,024. Logic on a Mac if there is an AU release.
4. **The listening matrix**, which is this plugin's real beta. Each tester runs three presets through their own material on: monitors or hi-fi speakers, headphones, a phone or laptop speaker, and a Bluetooth speaker. What we are looking for is any preset that sounds great on one and bad on another — and when one turns up, the preset gets retuned, not defended.
5. **Accessibility pass.** Windows Narrator reads every control, the whole plugin works from the keyboard alone, the UI still reads in a color-blindness simulator and in high-contrast mode, and reduced motion stops the field display animating.

Then fix, re-test and freeze features for 1.0.

**Done when** there are no open crash, click or mono-collapse bugs, every host in the matrix has passed, no preset fails the listening matrix, and the accessibility pass is complete.

## Stage H · Release

About 3 sessions. **Goal:** a version 1.0 anyone can install.

1. **Version and changelog.** Tag 1.0; changelog written from the `STATUS.md` history. Before tagging, search plugin databases and trademarks for the name. The plugin goes online only to read the newest version's number from the website, about once a day, and can be told not to (D-181, John, 2026-12-19; until then it had no network access): the version shows in the About box, and new versions are announced by its notice, on the release page and an optional mailing list.
2. **Installer.** A Windows installer (Inno Setup, for example) that installs the VST3, the CLAP, the Standalone, the HRIR data and the factory presets, with an uninstaller.
3. **Signing.** Sign the installer and plugin (Microsoft Artifact Signing or a certificate). On Mac, sign and notarize, and run Apple's `auval` check on the AU.
4. **Manual.** A quick start (one mono track taken up to wide and down to buried in two minutes), the Axis and the three trims, every control generated from the parameter list, and a section this plugin specifically needs: **"How to check your width"** — what the correlation meter means, why to hold the mono button, what bass mono is for, and why Binaural wants headphones. Plus troubleshooting, a routing page per host for the parallel buses, and where presets are stored for backups.
5. **Credits.** `THIRD_PARTY.md` and an About box with every license notice, including the HRTF data's attribution, which is a condition of using most published sets.
6. **Release page and demo.** Product page; a 60-second demo video that shows the field display moving while the audio plays, because this effect needs to be seen to be understood; audio examples, each given twice, stereo and mono, so nobody has to take the mono claim on trust. Price, store, free demo and refund policy from the selling model chosen in Stage A. Demo audio only from loops you made or licensed. A Trust section listing signing, checksums, the open repo, the test results and the AI disclosure, announced in your own words.
7. **Mac (optional).** Only if Stage A chose it: ship the AU and the VST3, signed and notarized through the Apple Developer Program, after a Mac owner runs the checklists.

After 1.0, low priority: Pro Tools. Add JUCE's AAX target, join Avid's developer program, sign the AAX build, and run the checklists in Pro Tools.

**Done when** 1.0 is published and installs cleanly on a fresh PC.

## Stage I · Later

Decided after 1.0 ships, not before. Each item is independent, each gets its own gate, and anything not taken up is recorded in `DECISIONS.md` as not wanted so no later session re-proposes it. Everything here is also what `docs/LATER.md` feeds into.

**I-1 · Custom HRTF import.** Load any SOFA file so a user can bring their own measured or personalised HRTF, which is the single biggest quality jump available to the binaural mode. libmysofa (BSD-3-Clause) reads the format; the work is resampling, validating and failing gracefully on a file that is not a head-related set. Needs: a handful of SOFA files to test against, including a deliberately broken one.

**I-2 · Ambisonic and multichannel output.** An ambisonic bus (first order, four channels, then third order if there is demand) so the field can be decoded by the host instead of folded to two channels, plus 5.1 and 7.1.4 output layouts for anyone working to picture. This is the honest route to "real" 3D on speakers, and it changes the plugin from a stereo tool into a spatial one. Biggest unknown is how FL Studio handles multichannel buses; check before committing a session to it.

**I-3 · Head tracking.** Azimuth and elevation driven by an external tracker over OSC or a MIDI CC, so the field stays fixed while the listener turns. Fun, niche, and genuinely useful for anyone mixing for headphones. Only worth it after I-1.

**I-4 · Hardware port.** The DSP core is framework-free and allocation-free in `process()` precisely so it can be lifted out, so a port to a groovebox or an embedded host is a question of a host wrapper and a CPU budget, not a rewrite. The band splitter, expander and panner are cheap; the space engine and the binaural convolver are not, so a port ships an Eco profile: one crossover instead of two, the FDN at half its lines, a shorter HRIR, and Binaural mode off by default.

**I-5 · External key and sidechain.** A sidechain input so the field envelopes can be triggered by another track, and a mid/side key so the width can follow something other than the signal being widened. Small work, well-liked feature; the only catch is that hosts expose sidechain buses differently, so it needs the host matrix re-run.

| Item | Rough cost | Depends on | Worth it if |
| --- | --- | --- | --- |
| I-1 Custom HRTF import | 2 sessions | Phase 4 shipped | Anyone asks about personalised HRTFs, which headphone mixers will |
| I-2 Ambisonic output | 4–5 sessions | Host multichannel support confirmed | You want this plugin used on anything mixed to picture |
| I-3 Head tracking | 2 sessions | I-1 | Headphone mixing becomes the plugin's main use |
| I-4 Hardware port | 5+ sessions | A target device with a published SDK | A device you own can host it |
| I-5 External key and sidechain | 2 sessions | — | The envelopes get used more than expected |

**Done when** each item you took on is signed off on its own, and the ones you did not are written down as declined.

## Session rules and file templates

These rules go into `CLAUDE.md` in Stage B, and every session follows them.

1. Read `docs/STATUS.md`, `docs/DECISIONS.md` and the relevant sections of `docs/plan/` before writing any code.
2. One stage step or one module step per session. Finish with tests passing, `STATUS.md` updated, a commit and a push, and a short list of what the owner should listen for on monitors, on headphones and in mono.
3. DSP core: C++17, float, no JUCE or OS calls; nothing in `process()` allocates memory, takes a lock or touches a file. Every module implements the shared interface.
4. Never rename or remove a parameter ID once any build has been shared; add new IDs instead.
5. Every change that affects sound must pass the standard set, and the **mono-sum and correlation numbers must not get worse** than the ones recorded in `STATUS.md` for that module without the owner's explicit say-so. Never loosen a test threshold to make it pass.
6. The guard stage is never bypassed to make a module sound better, and no module is allowed to rely on the guard to stay bounded. Each has to be safe on its own; the guard is a seatbelt, not a design feature.
7. The plugin nulls at `macro.axis` 0 with every trim at its default. Any change that breaks the null test is a bug, however good it sounds.
8. The Subterranean stage is subtractive in character, with one deliberate exception: below.drive, the mono saturation that gives Underground its slightly broken quality, because the reference was made that way. It is gain-compensated, so turning it up must not read as louder. Nothing else in the below chain adds makeup gain or excitement to flatter the result, and level matching for an A/B belongs in the render tool rather than the audio path. This rule originally forbade saturation outright; the reference measurements overruled it.
9. The Axis is one continuous control, not two effects with a switch. Any change to one direction's curve is checked by sweeping the whole range, end to end, and the null at the centre is tested automatically.
10. Latency: everything is zero-latency except the binaural renderer, which reports its latency honestly and keeps the dry path aligned with it. Never hide latency by delaying the dry signal without reporting it.
11. If the code has to differ from "Modules at a glance", update `docs/plan/` and record why in `DECISIONS.md`.
12. Ask the owner only for items in "What you provide" and for listening decisions; make other calls yourself and note them.
13. Third-party code only under MIT, BSD, Apache-2.0 or another license compatible with the one chosen in Stage A, with its notice added to `THIRD_PARTY.md`. HRTF data carries its own attribution conditions; read them before using a set, and record which set and which license in `DECISIONS.md`.
14. Work only inside the `parallux` folder. Never force-push, rewrite pushed history, or use `--dangerously-skip-permissions`.
15. When the owner is not watching, do not stop to ask about anything this doc or `DECISIONS.md` already settles. If something really needs the owner, write it under "Waiting on owner" in `STATUS.md` and carry on with work that does not depend on it.
16. `test-audio/` is private: never put it in demos, a public repo or anywhere outside this folder.
17. New ideas go in `docs/LATER.md`, not into the current step. A feature that is not in this doc or `DECISIONS.md` does not get built in Stage E, however small it looks.
18. Note in `STATUS.md` the date of the `docs/plan/` export you read. If the owner says the doc changed since, ask for a fresh export before building on it.
19. Every new UI control gets an accessibility handler and its one-line description in the same commit, and any change to what a parameter does updates its description too.
20. Keep each session to one sub-step and commit after each, so a usage limit never strands work.

### `docs/STATUS.md` template

```
# Status
Stage: E · Phase 3 · Distance engine
Step: 4 of 7 (render tests)
Last session: 2026-12-02 — pre-delay and air absorption in; CPU 0.9% per band
Next step: wire the depth macro and integrate into the field display
Waiting on owner: listening check of build v0.3-distance (monitors / headphones / mono)
Known issues: space engine tail clipped on offline export at 96 kHz (#14)
Mono-sum deltas (latest renders): low −0.2 dB, mid −0.6 dB, high −0.9 dB
Correlation on mono input: low 0.98, mid 0.71, high 0.44
Null test: passing (−118 dBFS)
Plan export read: 2026-11-14
Sessions used: 21 of about 37 (Phase 3 estimate: 4, used so far: 3)
```

### `docs/DECISIONS.md` entry format

```
## 2026-11-28 · Distance is one control, not four
Decision: dist.<band> moves level, pre-delay, air absorption and space send together
Why: the ear reads the direct-to-reverberant ratio, and four separate knobs let a
user build a setting that measures as distant but doesn't sound it
Decided by: [you]
```

The `LATER.md` list is how scope creep gets handled without an argument: it goes on the list, the current step finishes, and the list is reviewed once per stage.

## Hurdles that could stall the build

The five likeliest stall points, most likely first: **mono collapse** (Phase 1), **loudness bias in your own listening** (every phase), **the binaural mode sounding like a filter rather than a position** (Phase 4), **FL Studio not routing the parallel buses** (Stage D), and **endless tuning of the width curve** (Stage E). Each has a fix planned in from the start.

### The big one

| Hurdle | Warning sign | How to avoid it |
| --- | --- | --- |
| Mono collapse and phase cancellation | The mix sounds huge on headphones and thin, hollow or missing parts on a phone, a club fill or a Bluetooth speaker. The correlation meter sits near zero or below | Decorrelation by all-pass networks rather than delays; the mono-sum test in the harness on every render with its numbers recorded per module; the correlation guard in the chain from D-2 onward; bass mono on by default; a mono-sum button in the UI you are told to hold in every single checklist. This is not one safeguard, it is five, because this is the failure that would make the plugin worthless |

### Across the whole project

| Hurdle | Warning sign | How to avoid it |
| --- | --- | --- |
| Loudness bias | Everything you widen sounds better, and everything you narrow sounds worse | Widening raises perceived loudness, so every A/B is level-matched: the render tool normalises both files to the same integrated loudness before you compare, and the plugin's own dry/wet is gain-compensated. Without this you will tune the whole plugin too wide |
| Width adaptation | A setting that sounded enormous five minutes ago now sounds normal, so you push it further | The ear adapts to width within seconds. Judge in short bursts, start every session from bypass, and trust the recorded numbers over your memory of yesterday |
| Scope creep | New modules or a fourth band before Stage F | New ideas go in `docs/LATER.md`, reviewed once per stage. Session rule 15 |
| Sessions drift or redo work | A session re-derives a decision or rewrites a working module | `STATUS.md` and `DECISIONS.md` read first, every session, and updated at the end of every session |
| Specs and code drift | The doc describes behaviour the code no longer has | Session rule 9: the code differing from the plan means the plan gets updated in the same commit |
| Slow test loop | More than about 20 minutes between a change and hearing it | The render tool and the Standalone for quick listens; the plugin reload only when a build needs testing in FL. Demo renders generated in batch, stereo and mono together |
| A Claude usage limit hits mid-step | "Usage limit reached" and the session stops | Commit after every sub-step so `STATUS.md` and Git hold the progress; check `/status` before a long run; Max plan for Stage E |
| Auto mode blocks a step the build needs | Claude stops to ask, or auto mode pauses after repeated blocks | Approve it once, or add a narrow allow rule to `.claude/settings.json`; never switch to bypass mode |
| The PC sleeps or the terminal closes | Work stops overnight | Windows set not to sleep while plugged in; Remote Control to check in from your phone |
| Claude builds from an old copy of the plan | Code matches an outdated spec | Re-export the doc after every change; `STATUS.md` records which export was read |
| Private-repo CI minutes run out | Actions jobs queue or fail to start | macOS only on version tags; the sanitizer jobs build the DSP core and render tool, not the whole plugin |
| Test audio bloats the repo | Clones get slow | Git LFS for `test-audio/` and the HRIR data, set up in Stage B before the first commit |

### Stages A–C

| Hurdle | Warning sign | How to avoid it |
| --- | --- | --- |
| Decision paralysis | Stage A open for weeks | Accept the recommendations; every one of them is reversible except the parameter IDs and the name |
| Name clash | Another plugin or a trademark already uses the name | Search plugin databases and trademarks in Stage A, not Stage H; the name appears in the plugin code and the installer, so changing it late is a day of work |
| HRTF choice deferred | Phase 4 starts with no data set chosen | It is a Stage A decision with a short list in "Gaps closed", item 8. Phase 4 does not start without it |
| Design churn | A third review round on the same screen | Two rounds per screen, then the screen gets simplified rather than redrawn |
| Font license | A font whose license forbids embedding in software | Shortlist only fonts whose license allows embedding; check before you fall in love with one |
| The UI promises more than the DSP does | A wireframe shows a sound placed behind the listener in Stereo mode | The mode switch is in the wireframes from the first draft, and the field display draws rear positions differently when Binaural is off |

### Stage D

| Hurdle | Warning sign | How to avoid it |
| --- | --- | --- |
| FL does not route the extra buses | OUT 2 and OUT 3 never appear in the mixer | Answered for real in D-5, with three fallbacks in "Gaps closed", item 3, and the feature behind a Stage A decision |
| Latency not compensated | Binaural mode puts the track out of time with the rest | Latency reported through the host API and verified by the latency test; checked on a track and on a send in Stage G |
| Mono-in, stereo-out not supported | A mono track gets a mono output, so nothing widens | The layout is declared in Stage B and tested in D-5; it is the main use case, so it is a gate, not a nice-to-have |
| The null test fails for a silly reason | Defaults are not quite a pass-through | Usually a smoother starting at the wrong value, a crossover not summing flat, or denormal handling. Fix the cause; never relax the threshold |
| Block size changes between calls | Rare clicks or timing slips in FL only | Nothing assumes a fixed block size; the harness stress-tests with random block sizes |
| Sample rate change retunes nothing | Crossovers land at the wrong frequency at 96 kHz | Every filter recalculates from the host sample rate in `prepareToPlay`, and the sweep test runs at all three rates in CI |
| Smart Disable kills the tail | The space engine cuts off after silence | The plugin reports its tail length; the manual says to turn Smart Disable off for it |

### Stage E

| Hurdle | Warning sign | How to avoid it |
| --- | --- | --- |
| The decorrelator combs | Width comes with a hollow, phasey, flanged quality | All-pass networks rather than delays; the sweep test on the mono sum gates every build; the Haas control stays off by default and capped at 25 ms |
| Width that works on one source only | Great on pads, awful on vocals | Every checklist tests a mono vocal, a mono synth, a drum loop and a full mix. A module that needs a different setting per source needs a better curve, not more presets |
| Crossover smear | The band editor sounds mushy around the crossovers even with all fields neutral | LR4 minimum-phase crossovers verified to sum flat within 0.1 dB as a unit test, and the band-sum null test in the standard set |
| The space engine rings | A metallic or pitched quality in the reverb tail | FDN delay-line lengths chosen as mutually prime numbers, light modulation on the lines, and damping on by default; A/B the tail against silence at high decay settings |
| The transient detector misfires | Envelopes pumping on sustained material, or missing soft hits | Sensitivity control plus a hold time, and a visible blink light so you can see what it is detecting rather than guessing |
| Front-back confusion in Binaural mode | "Behind" sounds like "in front with the treble turned down" | A generic HRTF gives this to everyone; it is not a bug you can fully fix. Mitigate with a little pre-delay and reverb difference for rear positions, label the mode honestly, and judge it against a commercial binaural panner rather than against hope |
| Binaural CPU blow-up | The meter jumps when Binaural is switched on | Partitioned convolution with a short HRIR, one convolver per band rather than per source, and a measured budget in the module's gate |
| The guard fights the macros | The guard light is on constantly at normal macro settings | The macro curves are tuned after the guard exists, not before, and a macro at 100% must not need the guard. If it does, the curve is wrong |
| Prototype and plugin disagree | The browser prototype sounds different from the build | Same algorithm in both, with the prototype treated as a sketch for ranges and feel; the render tool is the reference, not the browser |
| Endless tuning of one curve | Days on the width macro | Two rounds, then it ships and goes on the `LATER.md` list for 1.1. Record the numbers so a later pass starts where this one stopped |
| The below stage sounds like a DJ filter | Axis-down is just "muffled", and a stock low-pass does the same job | Underground is a place, not a filter: the low shelf, the presence scoop, the width collapse and the sealed space are what make it read as somewhere rather than as less treble. If the A/B against a plain low-pass is not obvious, the curve is wrong — and that A/B is a gate on the module |
| A hole in the middle of the Axis | Around ±20 the sound is neither placed nor buried, just slightly odd | The curves start from a true null and the first 20% of travel in each direction is tuned to do something audible and tasteful. Session rule 9: every curve change is checked by sweeping the whole range rather than auditioning the ends |
| Below-stage bass build-up | Everything buried also gets boomy, and a mix with three instances loses its low end | The low shelf is capped at +9 dB and gain-compensated against the low-pass, the sub resonance is off by default, and the module's gate includes a loudness match: Axis-down at full travel must not read louder than bypass |
| The modes are only presets | Underwater is Underground with the cutoff moved, and nobody can tell them apart in a blind listen | Each mode's gate is a blind A/B: played back to back at full Axis-down, you name which is which. Underwater earns its place through the warble and the diffuser, not through a lower cutoff; if those two are off, the mode is not finished |
| The two-sided space engine blows the CPU budget | The meter jumps when the Link comes off 100% | Two independent sizes means two delay networks, so this is expected rather than a bug. Phase 3 measures it with Link at 0 and both sides running; if it will not fit, the lines drop from eight to six per side before anything else is cut |
| Asymmetric rooms turn to mush in mono | A mix with the two sides set far apart sounds thick and smeared on a phone, though the level holds up | Two uncorrelated tails sum to about +3 dB rather than cancelling, so the correlation guard sees nothing wrong. The module's own gate is a mono-sum measurement taken with Link at 0 and the sides deliberately mismatched, plus the ear test on a phone speaker |

### Stages F–H

| Hurdle | Warning sign | How to avoid it |
| --- | --- | --- |
| The limiter hides problems | Everything sounds squashed; the ceiling light is always on | It is a seatbelt: every module must stay bounded on its own (session rule 6), and the light makes overuse visible |
| Meters disagree with the DSP | The goniometer shows width the ear cannot hear | Meters are fed from the measurement core built in D-2, never from a second calculation |
| Presets only work on your material | Testers report that half the presets sound wrong | Presets made with you from a spread of sources, then run through the Stage G listening matrix on four playback systems |
| HRIR data missing from the installer | Binaural mode is silent or falls back on a fresh machine | The installer test runs on a clean Windows VM with no build tools, and Binaural mode is checked there specifically |
| Attribution missing | An HRTF set shipped without its credit | `THIRD_PARTY.md` and the About box are written in the same commit that adds any data set, and its license is read first |
| Windows install warnings | SmartScreen or antivirus flags the installer | Sign the installer; publish checksums; the Trust section on the release page |
| Demo audio licensing | A demo video using a loop you do not own | Demo audio only from material you made or licensed; the private test set never leaves the repo |
| Release admin drags | Weeks between "done" and "published" | Build the installer, the manual and the release page as Stage H steps with their own sessions, not as an afterthought |
| The animation eats the plugin's budget | CPU climbs with the window open, or the UI stutters while the audio is fine | The UI gets its own 2% budget, measured separately from the DSP: 30 fps, cached layers, redraw only what changed, nothing animating while the window is hidden. A plugin whose GUI costs more than its DSP gets uninstalled by exactly the people who would have bought it |
| Install size balloons | Painted art for five zones at several scales turns a 20 MB installer into 200 MB | Decide the asset pipeline in Stage C; prefer layered and procedural where it holds up, compress aggressively, and ship at most two scales with the rest interpolated |

## Gaps closed in the final review

Eight things the plan did not cover until its last review, each with the solution and the stage it lands in. The ones marked **Decide in Stage A** go on the Stage A decision list.

### 1 · Latency and delay compensation

Everything in the stereo stage is minimum-phase and runs at zero latency, which is what lets the plugin sit on a track you are recording through. The binaural renderer is the exception: convolution needs a block, so Binaural mode has latency.

- Partitioned convolution with a short first partition keeps it low, around 128 samples at 48 kHz, and the exact figure is reported to the host.
- The dry path inside the plugin is delayed to match, so the dry/wet control stays phase-correct.
- The latency test in the harness compares reported against measured latency, sample for sample, on every push.
- Switching modes changes the reported latency, which some hosts handle badly mid-playback. The mode switch therefore crossfades over about 20 ms and the manual says to set the mode before recording rather than during.

**Lands in:** Stage D (reporting and the test), Phase 4 (the convolver), Stage G (checked in every host).

### 2 · What the correlation guard actually does

"A guard that stops mono collapse" is easy to write and easy to get wrong, so here is the behaviour, settled:

- It measures the correlation of the output and the level of the mono fold against the level of the dry mono, per band, over about a 50 ms window.
- When the mono fold is more than a set amount below the dry (3 dB in Soft, 1.5 dB in Hard), it reduces side gain in that band only, by the smallest amount that brings it back, with an attack of about 10 ms and a release of about 200 ms.
- It never adds gain, never touches the mid, and never acts on content below the bass-mono cutoff, which is already summed.
- The light shows which band it is acting on, so it reads as information rather than as an error.
- Off is a real option, for anyone mixing for headphones only and willing to own that choice.

**Lands in:** Stage D (D-2), tuned against real material in Phase 1.

### 3 · Parallel L/R outputs — what actually works

The plugin declares a main stereo bus plus two extra buses, OUT 2 and OUT 3, carrying the left and right halves of the processed field. VST3 supports that; hosts vary in whether they expose it for an *effect* plugin, and FL Studio's support for multiple outputs has historically been strongest for generators. D-5 answers it on your machine rather than guessing, and there are three fallbacks in order of preference:

1. The buses work and FL exposes them: ship as designed.
2. The buses exist but FL will not route them: ship them anyway for the hosts that do (Reaper, Live and Bitwig all handle this), document it per host, and tell FL users to use fallback 3.
3. A **Field Select** control (`out.parallel` becomes a three-way: Both / Left only / Right only) so two instances on two mixer tracks give the same result with no multi-bus routing at all. Costs a little CPU, works everywhere, and is the one that goes in the manual's FL section.

**Decide in Stage A** whether this feature is in 1.0 at all, given that fallback 3 is the one most FL users would end up using.

**Lands in:** Stage D (the answer), Phase 6 (the implementation), Stage H (the manual's routing page).

### 4 · Budget

| Item | Cost | When | Notes |
| --- | --- | --- | --- |
| Claude plan | Monthly subscription | From the start | Pro has a 5-hour and a weekly limit, which long auto-mode sessions can hit. Max gives more room for Stage E. `/status` in Claude Code shows what is left |
| JUCE | Free, or a paid tier by revenue | Stage A | Free under AGPL (open source), or the JUCE licence's free tier for low revenue; check the current tiers on juce.com before deciding |
| HRTF data | Free, or licensed | Stage A | Several published sets are free with attribution; a commercially licensed set is an option if the free ones do not satisfy (item 8) |
| Windows code signing | Monthly or yearly | Stage H | Microsoft's Artifact Signing service or a certificate from a certificate authority; not needed for the beta |
| Apple Developer Program | $99 a year | Stage H | Only for a Mac release |
| GitHub | Free | Stage B | Private repos get limited Actions minutes; see the CI hurdle above |

If a Claude usage limit is hit mid-step, nothing is lost: the session's commits and `STATUS.md` let the next session pick up where it stopped. Do not set an `ANTHROPIC_API_KEY` environment variable on this PC, because Claude Code would then bill API usage instead of using the plan.

### 5 · Timeline

Adding up the stage estimates: A 1 session, B 2, C 2, D 5, E about 30, F 6, H 3, plus two weeks of beta in Stage G. That is **about** 49 sessions, or roughly two months of evenings at one session a day most days. Phase 4 is the one most likely to overrun, which is why it is the cut line rather than Phase 5. `STATUS.md` keeps a running count, and if the count passes 48 before Stage F, the honest move is to ship 1.0 without the binaural mode — which the below stage makes easier to live with, because the plugin still has both ends of its axis without it.

### 6 · Selling model

**Decide in Stage A.** It sets the license, the signing spend and how much of Stage H exists at all.

| Model | What it means | Fits if |
| --- | --- | --- |
| Just for you | No installer, no signing, no support | You want the tool, not the product |
| Free release | Installer, signing optional, a release page, no payment plumbing | You want it used and credited, and AGPL suits you |
| Paid | All of the above plus a store, a demo build and a refund policy | You want revenue from it, which also argues for a non-AGPL JUCE tier and a commercially clean HRTF set |

No copy protection either way: a licence check is work, annoys honest buyers, and is bypassed within a week.

### 7 · What "180" and "360" honestly mean

The plugin's description promises "the ultimate spatial audio experience" and sound that is "behind and far away". Both are achievable, but not in the same place, and this is the item most likely to cause a bad review if it is left vague.

- **On two speakers**, the honest maximum is full left-to-right separation plus convincing depth. A listener hears sound beyond the speakers and far behind the plane of the speakers, but not behind their own head. There is no DSP fix for that: the reflections of their own room arrive from the front.
- **On headphones**, HRTF filtering genuinely puts sound behind, above and below, with the usual caveat that a generic head shape means some listeners get front-back confusion.
- **Therefore:** Stereo mode is the default, Binaural mode says "headphones recommended" the first time it is used, and the release page claims "180-degree stereo expansion with depth" and "360-degree placement on headphones" as two separate sentences. The field display draws rear positions with a different mark when Binaural is off, so the UI cannot imply something the output does not do.

This costs nothing and buys the plugin a reputation for telling the truth, which for a spatial tool is the whole marketing problem.

**Lands in:** Stage A (the claims list), Stage C (the UI), Phase 4 (the mode), Stage H (the copy).

### 8 · HRTF data and its license

The binaural mode needs head-related impulse responses, and that data is somebody's work, usually an academic lab's, with licence terms of its own. **Decide in Stage A**, and verify the current terms on the source page before shipping rather than trusting a summary:

- **Steam Audio** (Valve) is fully open source under Apache-2.0 as of version 4.5.2 and ships with a built-in HRTF, plus SOFA support. Apache-2.0 is permissive and works for a paid release as well as a free one, which makes this the safest default if its sound holds up.
- **Published academic sets** (the MIT KEMAR measurements and the various university databases) are free to use with attribution, but their terms differ and some are non-commercial only. Read the actual notice for the set you want, not a forum post about it.
- **`libmysofa`** (BSD-3-Clause) reads the SOFA format, which is the route to Stage I's custom-set import and worth building against from the start even if 1.0 ships one set.
- Whatever is chosen, its notice goes in `THIRD_PARTY.md` and the About box in the same commit that adds the data, and the data itself is tracked in Git LFS.

If no set's terms suit a paid release, the fallback is to ship Binaural mode with a small built-in set generated from a published spherical-head model — worse sounding, nobody's property — and let users import their own SOFA file for quality. That is a worse product but a shippable one, and it is better to know that now than in Phase 4.

**Lands in:** Stage A (the choice), Phase 4 (the loader and the convolver), Stage H (credits and the installer).

## Avoiding the vibe-coded plugin problems

Parallux is written by an AI session on your machine, which is a fine way to build a plugin and a very efficient way to build a bad one. These are the specific failure modes of AI-written audio code, and what in this plan stops each. None of them is solved by a better prompt; each is solved by a test, a gate or a rule that a session cannot talk its way past.

| Failure mode | What it looks like | What stops it here |
| --- | --- | --- |
| Code that compiles and sounds wrong | Every test green, every listen bad | Your ears are the gate on every module, on three playback systems. No module passes on test results alone |
| Code that sounds fine and measures wrong | A width that is really a volume boost, or a "distance" that is just a low-pass | The standard set measures what the module claims: correlation, mono-sum delta, sweep response, latency. A claim with no measurement is not a feature |
| Allocation in the audio thread | Occasional clicks or dropouts under load, impossible to reproduce | Session rule 3, plus RealtimeSanitizer in CI on every push. The DSP core is framework-free so there is nowhere to hide a `new` |
| Plausible DSP that is subtly unstable | A filter that rings or blows up at an extreme setting, found by a user | Unit tests at the extremes of every range, denormal and NaN guards, the bad-number guard in the chain, and long random-automation runs in Stage F |
| Drift between what the doc says and what the code does | Two sessions later, nobody knows which is right | Session rule 9: the plan is updated in the same commit as the deviation, and `DECISIONS.md` records why |
| Confident wrong answers about the host | "FL supports this" when it does not | D-5 answers host questions by running them on your machine, and the answers go in `DECISIONS.md` as facts with a date |
| Quietly loosened tests | A threshold edged up until the suite passes | Session rule 5 forbids it, and the mono-sum and correlation numbers are written into `STATUS.md` per module, so a regression is visible rather than inferred |
| Scope that grows every session | A fourth band, a second reverb, a spectral mode nobody asked for | `LATER.md` and session rule 15. Any feature not in this doc or `DECISIONS.md` does not get built in Stage E |
| Over-helpful defaults | The plugin "enhances" the moment it loads, so nobody knows what it did | The defaults null to −100 dBFS, enforced by a test on every push |
| A preset pack standing in for a design | Thirty presets hiding one badly tuned curve | Presets come in Stage F, after the curves are signed off, and the Stage G listening matrix retunes any preset that only works in one room |
| Licence and attribution sloppiness | A data set or a library shipped without its notice | Session rule 11, plus `THIRD_PARTY.md` written in the same commit as the dependency |
| Claims that outrun the build | A release page promising 3D on speakers | The claims list is a Stage A deliverable and item 7 above says what may be claimed |
| Work lost mid-session | A usage limit or a crash takes a half-finished module with it | Commit after every sub-step; `STATUS.md` and Git are the handoff, not the session's memory |

**Two things the plan leans on hardest.** RealtimeSanitizer (`-fsanitize=realtime`, Clang 20 or later) catches real-time safety violations that no listening test would, and the null test catches the whole class of bugs where the plugin is quietly doing something at its defaults. Both run on every push, both are cheap, and between them they cover most of what goes wrong in AI-written audio code.

**And one honest note for the release page.** This plugin is built by an AI session with a human doing every listening decision, and the repo shows exactly that. Say so in the Trust section rather than leaving it to be discovered: "written with Claude Code, tuned and signed off by ear, test results in the repo" is a stronger position than silence, and for a plugin whose whole value rests on trusting what it does to your mix, the openness is the point.

## Master checklist

Tick each one as its gate is passed. If a box is not ticked, the stage is not done, whatever the code says.

- [ ] Claude Code installed, auto mode on, running in `C:\dev\parallux`
- [ ] `DECISIONS.md` complete and marked approved, including how the name is used, the license, the HRTF set, the claims list and whether Binaural and the parallel buses are in 1.0
- [ ] Parameter list frozen: every ID, range, default, Rand range and one-line description
- [ ] Repo, submodules, CMake presets and CI in place; CI green on Windows and Linux
- [ ] Blank plugin loads in FL Studio, passes audio, and nulls to −100 dBFS
- [x] Wireframes, one style frame, the palette, the font and the logo approved
- [ ] Engine blocks and the guard stage built and unit-tested, with the measurement core feeding them
- [ ] Render tool and the standard set running in CI: null, mono-sum, correlation, sweep, latency, safety
- [ ] Stage D checklist fully ticked, including mono-in/stereo-out and the FL Studio answers
- [ ] Phase 1 signed off: a mono vocal made genuinely wide, surviving the mono fold within about 1 dB
- [ ] Subterranean signed off: every shipping mode is tellable apart on the Axis alone, each is clearly a place and not a low-pass, and none reads louder than bypass
- [ ] The Axis sweeps end to end with no hole, no click and a true null at 0
- [ ] Phases 2, 3, 5 and 6 signed off, each on monitors, headphones and in mono
- [ ] Phase 4 signed off, or formally cut to 1.1 with the mode labelled in the UI
- [ ] Meters agree with the DSP; the mono-sum button shows its difference in dB
- [ ] Axis curves tuned so that full travel in either direction needs no help from the guard
- [ ] 30–42 factory presets made, both halves of the axis covered, each tested on four playback systems
- [ ] CPU targets met: under 8% of a core with everything on, under 3% in Stereo mode
- [ ] Accessibility pass complete: Narrator, keyboard-only, high contrast, reduced motion
- [ ] Beta run with 3–5 testers; no open crash, click or mono-collapse bugs; host matrix passed
- [ ] Installer built and tested on a clean Windows machine, Binaural mode included
- [ ] Signed, with `THIRD_PARTY.md`, the About box and every data-set attribution in place
- [ ] Manual written, including "How to check your width" and what the Axis does in each direction
- [ ] Release page honest: 180 degrees and 360 degrees claimed as two separate things, demos given in stereo and in mono, and the below half demonstrated as well as the above
- [ ] 1.0 published and installing cleanly on a fresh PC

## Appendix · Zone art production

> **As built (D-100, D-103).** The world is 8-bit pixel art, not a painted column: two columns of six 160 × 104 tiles (heaven, space, sky, land, underground or underwater, hell or the deep sea), 160 × 624 each, in `design/zones` and built into the plugin from `plugin/resources/world`. They are drawn at that size and shown four times as big on the front panel's 640 × 416 screen with no smoothing, so there is no 2× master, no base/mid/fore split and no parallax. The Axis scrolls the column on the piecewise mapping in `plugin/World.cpp`, the shown Axis glides to the parameter (most of the way in about 250 ms), and the change between Earth and Water is a clean cut on the next frame (John asked for it over a dissolve), with the surface fixed on the ground line. The text below is the original painted-art procedure, kept for reference.

The eight steps in Stage C, expanded into the full procedure. Written for an image generator plus a layered editor; where tools differ the Photoshop name is given, and Affinity Photo, Krita and GIMP all have the same thing under another name. Nothing here tells you what the art should look like — that is yours. It is the geometry, the order of work and the checks, which are the parts that are expensive to get wrong and have to be redone from the start.

### What you are handing over

Six files, in `design/zones/`.

| File | Size | Format | Contents | Target weight |
| --- | --- | --- | --- | --- |
| `earth_base.jpg` | 1800 × 5600 | JPEG, quality 85 | Opaque: space, sky, ground mass, soil mass | 3–4 MB |
| `earth_mid.png` | 1800 × 5600 | PNG-24 + alpha | Terrain silhouettes, strata edges, clouds that parallax | 1.5–2.5 MB |
| `earth_fore.png` | 1800 × 5600 | PNG-24 + alpha | Stars, dust, falling soil. Sparse | 0.5–1 MB |
| `water_base.jpg` | 1800 × 5600 | JPEG, quality 85 | Same top half, water below the surface | 3–4 MB |
| `water_mid.png` | 1800 × 5600 | PNG-24 + alpha | The surface from beneath, light shafts, seabed edge | 1.5–2.5 MB |
| `water_fore.png` | 1800 × 5600 | PNG-24 + alpha | Bubbles, suspended particles | 0.5–1 MB |

Under 12 MB for all six. And the one idea everything else follows from: **this is not five pictures, it is one tall world, and the Axis scrolls a window down it.**

### Step 1 · Lock the style before making anything

1. Write **one style sentence**, and keep it to one sentence. Everything you generate uses it word for word. Roughly: *painted, slightly abstract, soft edges, limited palette, light from directly above, two or three value groups, no text, no figures.* The "light from directly above" clause is not decoration — it is what stops five tiles from looking like five different worlds.
2. Collect **three reference images** for your own eye only. They stay out of the repo; `design/` holds original art only.
3. Fix the **value plan** for the column before the palette: darkest at the very top, lightest through the sky zone, mid at ground, darkening again to the bottom. Write down a rough luminance target per zone — space 10–20%, sky 45–65%, ground 35–45%, underground 15–25%, underwater 12–22%.
4. Fix a **palette per zone**: two or three colours each, cool at the top, neutral at ground, warm below in earth, cool below in water. Put the hex values in `DECISIONS.md` along with the style sentence, so nothing drifts between sittings.

### Step 2 · Set up the master file

1. New document, **1800 × 5600 px, 72 dpi, sRGB, 8-bit**. One file for the earth column; the water column is a duplicate of it later.
2. Guides. A horizontal guide at **y = 2800** — the ground line, and the single most important measurement in the file. Then guides at the five zone centres: **560, 1680, 2800, 3920, 5040**.
3. Make a **viewport rectangle**: 1800 × 1120, on its own layer, 50% red fill, which you slide up and down the column to see exactly what the plugin shows at any Axis position. Inside it mark the **top safe strip** (top 110 px) and the **bottom safe strip** (bottom 90 px), where the header and the mode switch sit, and a **figure box** of 700 × 700 centred in it, where the silhouette stands.
4. Drop in a screenshot of the approved wireframe at 2× as a locked layer above everything, at about 40% opacity. You will toggle it constantly.
5. Layer groups, in this order top to bottom: **00\_UI** (viewport, guides, wireframe — never exported), **10\_FORE**, **20\_MID**, **30\_BASE**. Working in these groups from the start is what makes Step 7 a ten-minute job instead of an afternoon.

### Step 3 · The grayscale pass, and the test that comes before colour

Do the whole column in grayscale first. This is the step people skip and then pay for, because the plugin draws white meters and text over this art at every scroll position.

1. In **30\_BASE**, lay a vertical gradient down the full 5600 px following the value plan from Step 1. Block the five zones in with no more than five values total. No detail, no texture, no colour.
2. Slide the viewport down the column in ten steps, roughly 500 px at a time. At each stop, two things: the **figure box** stays mid-value and quiet, and the **safe strips** stay dark — under 25% at the top, under 30% at the bottom.
3. Now the test. Put white 14 px text in the header and footer positions on a temporary layer, slide the viewport down again, and read it at every stop. Anywhere it strains, darken that passage of the base. The sky zone is where this fails, every time, because it is the lightest part of the column.
4. Only once the grayscale column passes all ten stops do you add colour. If the values are right, almost any palette works; if they are wrong, no palette saves it.

### Step 4 · Generate the five tiles

1. Generate **five tiles at 1800 × 1400** — that is 280 px of overlap with each neighbour, which is what you need to blend them. Generate at your tool's largest size and upscale to exactly 1800 × 1400; do not generate small and stretch.
2. **Consistency method**, which matters more than any single image: all five in one sitting, the same style sentence verbatim, the same seed or the same style-reference image, and the first good tile used as the style reference for the other four. Generate four variants per zone and pick on **value match to the grayscale column**, not on which is prettiest alone.
3. **Reject immediately**, no matter how good it looks: anything with text, a watermark or a signature; anything with a recognisable character, mascot or a copy of an existing artwork; light coming from the side or below; a horizon that fights your guides; anything busy through the middle where the figure stands.
4. Save tiles as `zone_space_v3.png` and so on, in a scratch folder outside the repo until they are stitched.

Prompt skeleton — your style sentence, then the zone subject:

```
[STYLE SENTENCE]

space        the view from above the atmosphere: black field, faint star dust, a thin
             band of atmospheric glow entering the bottom edge, nothing bright in
             the centre

sky          high open sky, two separate layers of cloud, sun glow off to one side
             above the frame, pale but never white, empty through the middle

ground       standing at ground level, a simple flat horizon across the middle, bare
             earth or short grass receding, calm and neutral, no landmarks

underground  a cross-section below the soil line: horizontal strata of earth, clay and
             stone, roots, a dim shaft of warm light from above, enclosed and heavy

underwater   below the surface looking down into deep water: the surface seen from
             beneath at the top edge, light shafts, suspended particles, cool
             blue-green darkening toward the bottom
```

### Step 5 · Stitch the column

1. Import each tile onto its own layer inside **30\_BASE** and position it by its zone centre guide: space at 560, sky at 1680, ground at 2800, underground at 3920 and 5040 if you made two tiles for the lower stretch.
2. Blend the overlaps with **layer masks**, not the eraser, so every one stays adjustable. A soft round brush at about 400 px, black on the mask, working from the top tile down. Where two tiles disagree in value, mask the weaker one out rather than trying to split the difference.
3. Unify the colour: a **gradient map** or a **curves** layer clipped to the whole 30\_BASE group, at 10–25% opacity. This is what makes five generated images read as one painting, and it is worth more than another round of generating.
4. Now paint the **three transitions** by hand, each about 300 px tall. They are where the illusion is won or lost: atmosphere thinning into the black at the top, the horizon and ground plane through the centre, and the soil line below, where the ground plane becomes a cross-section. A generator will not give you these; they have to be painted across the seam.
5. Keep a flattened copy as a checkpoint at the end of the session, named with the date. Never flatten the master.

### Step 6 · Build the water column

1. Duplicate the whole file. Everything **above y = 2800 stays untouched** — same sky, same space, same colour layers. If the top halves of the two columns differ at all, the mode cross-fade flashes.
2. The **water surface sits exactly on y = 2800**, seen from beneath. That is the same line as the ground plane in the earth column, which is what keeps the surface still when the mode changes.
3. Below it, three stretches: **2800–3600**, bright surface light and caustics; **3600–4800**, open water, light shafts, suspended particles; **4800–5600**, a dark seabed to the bottom edge.
4. Cool the palette but **keep the earth column's value plan**, target for target. Check it by stacking the two files and toggling the top one at 50% opacity: the values should barely move, only the hues.

### Step 7 · Split into base, mid and fore

The split rule: `base` must be a complete picture on its own, with nothing cut out of it.

1. **30\_BASE** holds the sky, the space field, the ground mass, the soil and the water. Where a mid element sits in front of something, **paint or clone behind it** so the base has no hole. If the plugin ever parallaxes mid by even a few pixels, a hole shows as a hard edge.
2. **20\_MID** holds what should move slightly faster than the base: terrain silhouettes, strata edges, the water surface, the nearer cloud layer, the seabed edge. Nothing here is essential to the composition — it reads as a world even with mid hidden.
3. **10\_FORE** holds particles only: stars, dust, falling soil, bubbles. Sparse, and sparser than instinct says — between 200 and 600 marks across the whole 5600 px column, none larger than about 6 px, at 30–60% opacity. No large shapes here, because this is the layer dropped first if the UI budget is tight.
4. Alpha cleanup on both transparent layers: no single-pixel fringes, and matte the edges against **mid-grey rather than white**, or every element gets a pale halo against the dark zones.
5. Hide **00\_UI**, then export each group separately with the full 1800 × 5600 canvas — all three files must be the same dimensions, or the layers will not line up.

### Step 8 · The two checks that decide whether this art can ship

**Legibility.** Lay the wireframe screenshot over the column at six scroll positions: the two extremes, the two zone centres above and below the ground line, the ground line itself, and the worst case in the sky zone. At each one, eyedropper the art behind each piece of text and each meter and check the contrast against a WCAG calculator: **4.5:1 or better**. Where it fails, do not redraw the art — add a **scrim**: a black gradient layer inside 30\_BASE, 0 to 15%, running down from the top edge of the viewport and up from the bottom, baked into the base on export. A scrim is invisible and fixes almost every failure here.

**The silhouette.** The figure is drawn by the plugin, not painted into the art, so paste a flat black shape roughly fitting the 700 × 700 figure box and slide it down the column with the viewport. It has to read at every single scroll position. Where it disappears into a dark zone, lighten a soft pocket behind it at about 20% — a broad dodge, not a halo or an outline, which would look like a sticker. Where it washes out against the sky, darken the same way.

If either check fails in a way a scrim or a pocket cannot fix, the fix is the value plan in Step 3, not the detail. Go back rather than patching forward.

### Step 9 · Export and compress

1. **sRGB, 8-bit, metadata stripped**, every file. An embedded colour profile or an EXIF block is weight for nothing and can shift the colour in the plugin.
2. `base` files: **JPEG, quality 85, progressive off**. There is no transparency in them and JPEG saves several megabytes over PNG at a quality nobody can see at this scale.
3. `mid` and `fore`: **PNG-24 with alpha**, then compressed — `pngquant --quality=65-90` followed by `oxipng -o4`, or ImageOptim if you prefer a GUI. Check the alpha survived; aggressive quantising can band a soft gradient in the alpha channel.
4. Check the weights against the table at the top. If the total is over 12 MB, the honest reductions in order are: thin the `fore` layer, drop JPEG quality to 80, simplify the `mid` layer. Do not reduce the canvas size — that costs sharpness at 200% UI scale, which is visible, unlike any of the above.
5. Name them exactly `earth_base.jpg`, `earth_mid.png`, `earth_fore.png`, `water_base.jpg`, `water_mid.png`, `water_fore.png`, and put them in `design/zones/`.

### Step 10 · Hand over and test in the plugin

1. Drop the six files in `design/zones/` and tell the session they are there. Claude moves them into the plugin's resources, wires the vertical scroll to `macro.axis`, the column cross-fade to `below.mode`, and sets the parallax factors — base 1.0, mid about 1.15, fore about 1.35, tuned by eye afterwards.
2. Then your test, which is the gate: sweep the Axis end to end at **75% and at 200% UI scale**, in Underground and in Underwater, and check four things. The scroll never shows a seam or runs off the end of the canvas. The mode cross-fade leaves the surface exactly where it was. Text and meters read at every position. The UI stays inside its 2% budget with the window open and the Axis moving.
3. Anything that fails goes back to the step that owns it — seams to Step 5, a jumping surface to Step 6, legibility to Step 8, CPU to the `fore` layer — and the files are re-exported. The wiring does not change.

### What usually goes wrong

| Problem | Why it happened | Fix |
| --- | --- | --- |
| The five zones look like five pictures | Generated across separate sittings, or without a shared style reference | One sitting, one style sentence, one seed, and a single gradient-map layer over the whole base group. Step 5 point 3 is the cheap fix; regenerating is the expensive one |
| A seam shows while scrolling | Blended with the eraser instead of masks, or overlaps under 280 px | Masks only, 400 px soft brush, and regenerate any tile that came back under 1800 × 1400 |
| Meters vanish in the sky zone | Colour was added before the grayscale pass was signed off | A scrim layer first; if that is not enough, the sky zone's value target was too high — back to Step 3 |
| The silhouette disappears in one zone | Each zone was judged on its own, never with the figure in front of it | The black-shape pass in Step 8, then a broad 20% dodge or burn behind the figure box. Never an outline or a halo |
| The surface jumps when the mode switches | The water surface is not exactly on y = 2800, or the two columns' top halves drifted apart | Rebuild the water column as a duplicate of the earth file rather than as a new painting |
| Hard edges appear once parallax is on | The base has holes where mid elements were cut out | Paint behind every mid element so the base is complete on its own |
| Pale halos around particles and terrain | Transparent layers matted against white | Re-matte against mid-grey and redo the alpha cleanup |
| The installer doubles in size | Painted layers exported as PNG, or at more than one scale | `base` as JPEG 85, one 2× set only, `pngquant` then `oxipng` on the two transparent layers |
| The UI eats CPU with the window open | The `fore` layer is too dense, or it animates while hidden | Thin `fore` to a few hundred small marks; the stop-when-hidden rule is Claude's side, in Stage F |

### Tick list

- [ ] Style sentence, three references and the per-zone palette and value targets written into `DECISIONS.md`
- [ ] Master file at 1800 × 5600, guides at 2800 and the five zone centres, viewport, figure box and safe strips in place
- [ ] Layer groups 00\_UI / 10\_FORE / 20\_MID / 30\_BASE set up before any painting
- [ ] Grayscale column passes all ten viewport stops with white text legible at every one
- [ ] Five tiles generated at 1800 × 1400 in one sitting, picked on value match, nothing rejected on sight kept
- [ ] Column stitched with masks, unified with one colour layer, three transitions painted by hand
- [ ] Water column built as a duplicate, surface exactly on y = 2800, values matched to earth
- [ ] Layers split with a complete `base`, a non-essential `mid` and a sparse `fore`, alpha matted against grey
- [ ] Legibility check passed at six scroll positions, 4.5:1 or better, scrim added if needed
- [ ] Silhouette check passed at every scroll position in both columns
- [ ] Six files exported, compressed, correctly named, under 12 MB in total, in `design/zones/`
- [ ] In-plugin sweep passed at 75% and 200% scale in both modes, inside the 2% UI budget
