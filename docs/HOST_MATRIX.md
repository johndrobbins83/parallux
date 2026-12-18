# Host matrix

Stage G, step 3 of the playbook (D-160). Every host in the table passes every check
below before the beta ends. A check that fails gets an issue in the repo and a line in
"Found" at the bottom; the row is re-run on the build that fixes it.

## What is already proved without a host

These run on every build and every push, so a host row does not repeat them:

| Check | Where |
| --- | --- |
| Mono, stereo, and mono in to stereo out accepted; stereo in to mono out refused | `layouts()` in `plugin/tests/test_plugin.cpp` |
| OUT 2 and OUT 3 can be switched on, and only in the layouts that make sense | `routing()` |
| Latency reported to the host is the chain's, and is 0 (Binaural, the only mode with latency, is 1.1, D-82) | `playback()`, `below()` |
| Two exports of the same settings are identical, in every layout | `panner()`, `playback()`, `room()`, `sides()`, `below()` |
| Saved projects from every earlier version open the same | `savedProjects()`, `everyVersion()` |
| Bad input, every block size and rate, and parameters slammed | `robustness()`, `axisSlam()`, the 24-hour run (D-152) |
| pluginval at strictness 10, editor not opened | CI, every push |
| pluginval at strictness 10 with the editor opened, at 44.1, 48, 88.2 and 96 kHz, blocks 32, 64, 100, 128, 256, 441, 512, 1000 and 1,024, twice in random order | `scripts\host-matrix.ps1`, before each beta |

## The checks, in each host

Use a short loop with a clear stereo image and a mono vocal or bass. "Matches" means by
ear on headphones, and where the host can do it, a null against the live recording.

1. **Loads.** The plugin shows up after a rescan, opens, and its window resizes without
   smearing or a blank frame. Close and reopen the window five times while playing.
2. **Tracks.** On a mono track, a stereo track, and a mono track widened to stereo: the
   sound widens, and nothing is silent on one side.
3. **Send.** On a send or return with the dry track also playing: no comb filtering or
   flanging at Axis 0 (proves the host and the plugin agree on latency, 0).
4. **Automation.** Record the Axis moving end to end, then play it back: it follows, and
   there are no clicks. Automate one trim and one switch (Field Select or a mode) too.
5. **Export.** Export the loop offline and compare it with a live recording of the same
   pass: they match. Export once more at a different buffer size: still matches.
6. **Project.** Save, close the host, open the project: every setting and the preset name
   are back, and it sounds the same.
7. **Rates and buffers.** At 44.1, 48 and 96 kHz, and at the host's smallest buffer
   (32 or 64) and at 1,024: no clicks, no dropouts, the meters move.
8. **Buses.** If the host routes an effect's extra outputs, OUT 2 and OUT 3 reach their own
   channels. If it does not (FL routes them only to the effect's own track), Field Select
   gives the same result.
9. **Two at once.** Two instances on two tracks, different presets: they do not affect each
   other, and both windows can be open.
10. **Feedback and crash log.** In Send Feedback, Write Email and Open Gmail each open the
    email filled in (typing does not start the host playing); Show Crash Reports opens the
    folder.
11. **CLAP**, where the host loads CLAP: checks 1 to 6 again with `Parallux.clap`. It joined the
    Windows package on 2026-12-14, once FL Studio had passed it (D-177).
    `scripts\install-clap.cmd` puts the last one built where hosts look (it asks for permission).

## The matrix

Windows 11 unless noted. P = passed, F = failed (see Found), - = not run, n/a = the host
cannot do it.

| Host | Version | Who | 1 | 2 | 3 | 4 | 5 | 6 | 7 | 8 | 9 | 10 | 11 |
| --- | --- | --- | --- | --- | --- | --- | --- | --- | --- | --- | --- | --- | --- |
| FL Studio | 2025 (25.2.5) | John, 2026-12-14, build 3613a6f | P | P | P | P | P | P | P | P | P | P | P |
| Ableton Live | trial | - | - | - | - | - | - | - | - | - | - | - | n/a |
| Reaper | trial | - | - | - | - | - | - | - | - | - | - | - | - |
| Bitwig | trial | - | - | - | - | - | - | - | - | - | - | - | - |
| Cubase or Studio One | trial | - | - | - | - | - | - | - | - | - | - | - | - |
| Any host on Windows 10 | | a tester | - | - | - | - | - | - | - | - | - | - | - |
| Logic Pro (Mac, AU) | | a tester | - | - | - | - | - | - | - | - | - | - | - |
| Ableton Live (Mac, VST3) | | John's tester, 2026-12-18: installed | - | - | - | - | - | - | - | - | - | - | - |

The Mac rows are for the Mac beta (D-172): its zip and how to install it are in MAC_AU.md.
Ableton Live on the Mac: the Mac beta installed and Live took it (John, 2026-12-18). Checks 1 to
10 not yet reported, so none is marked passed.

## Automated runs

| Date | Build | Result |
| --- | --- | --- |
| 2026-12-11 | 0.9.0 beta 1 as first packaged (c80a16e) | Failed, seed 1211: "Program not restored on setStateInformation" (1 of 154). Found 1 |
| 2026-12-11 | with the fix (D-160) | Passed, seed 1211, both runs |
| 2026-12-14 | the packaged Windows VST3, from dist (code as 3613a6f; D-177) | Passed, seed 1211, both runs |

## Found

1. **The preset number was not saved with the project** (pluginval, 2026-12-11). A project
   reopened, or a host restoring its state, got the right sound but the preset field said
   Init (Land) or whatever that instance had shown before, and the host's program number
   was wrong. CI's pluginval passed: whether the test lands on a different program before
   restoring depends on the random seed (the same build passed the second repeat). Fixed in D-160: the number is saved and restored, with a test in
   `userPresets()`. Beta 1 was re-packaged with the fix before anyone had it.
