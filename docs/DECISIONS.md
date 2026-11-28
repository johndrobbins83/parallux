# Decisions

Settled decisions, so no session reopens one. Entry format:

```
## YYYY-MM-DD - Title
Decision: what was decided
Why: the reasoning, briefly
Decided by: John | Claude
```

Nothing below the line marked OPEN is settled. John answers each, or accepts the
recommendation, and then it moves above the line with a date.

## 2026-11-19 - Project conventions follow Pickle Dick
Decision: same layout, same CMake shape, same PowerShell scripts, same
framework-free DSP core with the plugin target opt-in. Option prefix PX_, DSP
target px_dsp, namespace px.
Why: one set of habits across both plugins, and the Pickle Dick setup is already
proven on this machine.
Decided by: John

## 2026-11-19 - The plugin nulls at Axis 0
Decision: at the defaults the output is bit-for-bit the input, enforced by
test_null and render --null on every build.
Why: no "enhanced" default, and every later module is measured against the null
rather than against taste.
Decided by: Claude, from the playbook

---

# OPEN - Stage A decision list

Recommendations are in the playbook's Stage A table. Answer each with a line, or
write "accept" to take the recommendation.

1. How the name is used - plugin registers as "Parallux", subtitle on the UI,
   splash and release page. Repo and folders `parallux`.
   -> recommendation: accept. Answer:
2. Is the binaural (360) mode in 1.0? -> yes, Phase 4, behind the cut line. Answer:
3. Which Subterranean modes ship in 1.0? -> all three, Through the wall first to
   cut if Phase 3 runs long. Answer:
4. How much of the Subterranean stage is exposed? -> both: Axis drives all ten
   below.* controls, advanced drawer exposes them. Answer:
5. Which HRTF set ships? -> MIT KEMAR first, Steam Audio as fallback. Verify the
   licence terms on the source page before shipping. Answer:
6. Band count -> three, fixed. Answer:
7. Parallel L/R outputs in 1.0? -> yes if Stage D proves FL routes them, else the
   Field Select fallback. Answer:
8. Is the Ultra width mode in 1.0? -> yes. Answer:
9. Envelope trigger default -> transient detection. Answer:
10. Bass mono default -> on, below 120 Hz. Answer:
11. CLAP alongside VST3 -> yes. Answer:
12. Mac and Logic -> needs a Mac or a tester plus $99/yr Apple Developer. Answer:
13. Pro Tools (AAX) -> post-1.0 at most. Answer:
14. Selling model -> just for you / free / paid. Sets the licence. Answer:
15. Code licence -> AGPLv3 with copyright held by Buff Terrier Audio keeps a
    commercial licence possible later. Not legal advice. Answer:
16. Plugin and manufacturer codes -> Prlx and Btra (Btra matches Pickle Dick).
    Already in plugin/CMakeLists.txt; permanent once a build is shared. Answer:
17. Minimum sample rate support -> 44.1 to 192 kHz, everything recalculated from
    the host rate. Answer:
18. Parameter prefix for the Subterranean stage -> `below.` as written, or `subt.`
    Free to change now, frozen after Stage A. Answer:

---

## Settled in Phase 1

**D-21 · Bass mono and the correlation guard default to off.**
The playbook asked for two things that cannot both be true: bass mono on by
default at 120 Hz, and a plugin that nulls at its defaults. Summing the lows to
the centre is a change to the audio, so with it on by default the plugin alters
every stereo track the moment it is loaded. The null is the stronger promise, so
both protections start off and the Axis curve turns them on as soon as it leaves
zero — they arrive with the width that needs them. `test_null` holds the null;
`test_guard` holds the protection.

**D-22 · The Ultra mono allowance is not needed.**
Stage A asked how much mono loss Ultra may cost, and the reference measurement
(heaven, −2.2 dB) set the expectation. The M/S architecture makes the question
moot: `decode()` is defined so the mono fold equals the mid exactly, and the
expander only ever scales the side, so the fold does not move at any width, in
any mode, with or without Haas. Measured: **0.000 dB at Ultra 100%, 180% and
width 200%**, with correlation −0.0006 at Ultra 100% against the −0.01 of the
reference. The only thing that costs the fold is the output limiter, because
limiting is not phase-linear: −0.354 dB when it is actually working on a hot
Ultra signal. Gate stays at 0.5 dB and is on the limiter, not the widener.

**D-23 · House colour is orange.**
One ramp, in `design/logo/pal.py`, used by the logo, the plugin chrome and the
prototypes: `VOID 120c0a` → `DEEP 22150f` → `UMBER 3a2114` → `RUST 683618` →
`EMBER ba561a` → `ORANGE e87c26` → `AMBER f8aa48` → `CREAM fce2ba`. Signal
colours (green ok, red clip) stay as they are — they have a job and must not be
orange. The zone art keeps its own palette: those are places, not chrome.

**D-24 · Bundle ID is `com.buffterrieraudio.parallux`.**
JUCE builds the bundle ID from the company name, and "Buff Terrier Audio" has
spaces in it, which is not a valid ID (CMake warned). It is set explicitly in
`plugin/CMakeLists.txt`. Changed before any build was shared; after that it is
as permanent as a parameter ID, because hosts use it to find saved instances.

**D-25 · The NaN guard checks bits, not `std::isfinite`.**
The core builds with `-ffast-math` on GCC and Clang, which implies
`-ffinite-math-only` and lets the compiler fold `std::isfinite(x)` to true. The
guard's bad-number trap, and the test that checks it, could then disappear from
Linux and macOS builds while still passing on MSVC. `px::isFinite`
(`dsp/engine/finite.h`) tests the IEEE-754 exponent bits instead, which no float
mode can optimise away. Use it, never `std::isfinite` or `std::isnan`, anywhere
in the core. Fast-math stays on: it is worth having, and this was the only place
it mattered.

**D-26 · RealtimeSanitizer watches `Chain::process`.**
`PX_NONBLOCKING` (`dsp/engine/realtime.h`) marks it `[[clang::nonblocking]]` in
the RTSan CI job only, so every test that calls the chain also proves session
rule 3: no allocation, lock or blocking call inside `process()`. Any new
top-level audio entry point gets the same marker.
