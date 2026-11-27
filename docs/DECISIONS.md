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
