# Status

Stage C - design and wireframes: DONE 2026-12-06. Wireframes (design/wireframes/main.html), style
  frame A, the palette (design/style/palette.html), IBM Plex Sans, the logo (design/logo). Stage F-1, final art, in steps: (1) the shell and the front panel, (2) the game screen, (3) the
  dialogue box, meters, mono check and guard light, (4) the drawer's pages, (5) the 2% CPU check.
  Step 1a done 2026-12-06: the front panel's macros, Width, Depth and Shimmer/Texture (D-101),
  state version 17, on the Field page for now. Step 1b done 2026-12-06: the front panel in JUCE,
  opening first, with A/B setups (D-102); ADVANCED reaches the listening pages until step 4.
  Step 2 done 2026-12-06: the world on the screen, the 8-bit column scrolled by the Axis with
  the figure, NPCs, fire and depths as in the wireframe (D-103).
  Step 3 done 2026-12-06: the box folds to a line, the correlation meter held is the mono check,
  the guard light shows what it holds back (D-105). The right column loosened at John's asking:
  smaller tick rings clear of the titles, more room between dials and below them.
  OPEN, John 2026-12-06: "the knobs dont seem to control their parameters". Measured from Init
  (plugin test heardFromInit): Shimmer/Texture and Air change nothing (Shimmer/Texture scales
  what the Advanced pages set, and Init sets none; Air needs Depth above 0); Grains (-11 dB at
  50%), Depth (-1.5 dB at 50%) and Width (-11 dB) are heard. John's answers: Far/Near push all
  three Distance knobs (done, D-106); Shimmer/Texture works on its own from 0% (done, D-107,
  John's pick E: +3.8 dB and correlation -0.42 at full on his wide piano); in Hell it climbs
  by minor thirds over a louder tape bed (D-108). Below Land the filter closes sooner
  (amount^0.7) and Underwater's chorus and vastness come in sooner (amount^0.5), D-109;
  AIR's place on the front panel is now Brightness, ±8 dB above 2.5 kHz (D-110); below Land the
  grains as set are gone by -5, and in the depths the Grains dial adds to their cloud (D-111).
  All of John's 2026-12-06 front-panel points are now answered.
  Done 2026-12-06: in the Deep Sea the merman becomes a sea god, John's idea, sprite approved by
  John first (D-112).
  Step 4, the drawer's pages, in sub-steps (D-113). 4a done 2026-12-06: ADVANCED opens the drawer
  over the screen, seven tabs, every control on its page as a dial or a switch, idle ones dimmed;
  the listening editor's pages are no longer reachable from the window. 4b done 2026-12-06: the
  Field page as wireframe 2 (D-114): band curve, pan lanes, the chosen band's six, shared controls.
  4c done 2026-12-06: the Below page as wireframe 3 (D-115): place cards, the curve in the place
  with its dots, the dials showing the place's total. 4d done 2026-12-06: the Room page as
  wireframe 4 (D-116): the room from above, room B once Link comes down. 4e done 2026-12-06:
  the Texture page as wireframe 5 (D-117): the noise, the real last six seconds of sound and bed,
  the ADDS meter. 4f done 2026-12-06: the Envelopes page as wireframe 6 (D-118): a card per field,
  its points dragged, the dot running the real envelope. 4g done 2026-12-06: the L C R page as
  wireframe 7 (D-119): the sends, the echoes and the shimmer's climb. 4h done 2026-12-06: the
  Grains page as wireframe 8 (D-120): the cloud on the scale's lines, the reach strip. Every page
  is now its wireframe. 4i done 2026-12-07: the old listening pages and the drawer's grid removed,
  their tests moved to the drawer and the front panel (D-121). Step 4 is done.
  Step 5a done 2026-12-07: FieldDisplay and MeterDisplay removed, the mono-input hint moved to the
  dialogue box (D-122). 5b under way 2026-12-07 (D-123): ui_cpu measures the window; first
  cuts took the front from 5.4% to 1.5% still and 17% to 7.6% sweeping (D-123 correction); Field, Room and
  Envelopes 1.5%; L C R, Texture, Grains and Below 2.9-4.9% (the floor with no drawing is 1.0%).
  Part 3: the sweep and those four pages.
  John's notes 2026-12-07 done (D-124): Underworld for Hell, room over the drawer's dials, Land
  resets everything but the levels, Save current settings as... in the preset menu.
  A and B are two quick-save slots, an arrow to save and the letter to recall (D-125).
  Front panel re-laid at 1240 x 820 (D-126): the display and the drawer an eighth bigger, Advanced
  bigger with A and B under it (click recalls, double-click saves), the wordmark centred, the
  D-pad readout on hover only. The CPU numbers in D-123 predate it and are to be measured again.
  An empty band's width meter now falls to none within a second (D-127). Land and Rand stay at
  56 px; no true-peak readout (John, 2026-12-07).
  5b part 3 (D-123), monitors awake: idle front 1.3%, still 1.8% (ok); sweeping 7.3%; pages
  2.1-7.4% (Below worst). Budget restated (D-128): 2% still; moving, 2% above a bare window
  animating at 30 Hz (1.9-2.4% here). ui_cpu judges each against its own. Over: the sweep (5.7%),
  Below (7.7%), Texture (6.6%), Grains (5.8%), L C R (5.3%), against about 3.9%. Next: those, in order.
  Part 5 (D-123): the sweep 7.4% -> 7.0% side by side; the figures drift 2 points between runs, so
  compare against out/base. What is left is outside our drawing; a kernel profile needs admin rights.
  Part 6 (D-123): the drawer pages draw only what changes; every page inside the budget (Below
  2.4%, Texture 2.3%, Grains 3.6%, L C R 2.2%). Left over: the Axis sweep (6.8% front, 5.8% Below).
  5c done (D-129): Reduce Motion, in the presets menu, kept per person, from Windows by default.
  5d done (D-130): Window Size 75-200%, by the corner or the presets menu, kept per person.
  Open from 5b: the Axis sweep (and Grains at 200%). F-2 done (D-131): the Meters tab,
  a goniometer, measured width per band (leaking bands read QUIET), correlation, mono loss; 3.5%.
  F-3 part 1 (D-132): the Axis measured end to end (render --sweep); smooth through 0; a valley
  of 8 dB around -84 before Hell; width spent by +40; the lows go wide above (D-10 bass mono never
  built). Part 2 (D-133): the Axis brings bass mono in at 120 Hz; the valley before Hell filled
  (largest step down 3.3 dB, was 8.4). +50 is fine as it is (John, D-134). Open: Hell 0.4-0.8 dB
  quieter with bass mono below. Part 3 (D-135): render --reach measures where the Axis takes a
  control's travel away (Heaven: Width 50%, Grains 0%, Send 30%, Decay 29%). Built (D-136): the Axis
  moves where a control's default lands, its ends stay its ends; every control above Land live end to
  end, the places as tuned. The below place controls left as they were (LATER.md). F-3 done but for
  John's listening. F-4, presets and first run, part 1 (D-137): test_plugin --presets audits every
  preset on real files; the below presets' Output Trim taken out, they now sit near the input
  (-7 to +5 dB). Part 2 (D-138): 38 presets in John's three groups, Studio, Above, Below, built from the front panel; names say the sound (D-139),
  each with its one-line description in the dialogue box (D-140). The welcome, the first-run
  panel (D-141). F-4 done but for John's listening. F-5a (D-142): the keyboard; Tab
  reaches all 162 controls, arrows on every dial, Escape, a focus ring. 5b (D-143): High Contrast,
  in the presets menu, every text colour 7:1 or more. Website packet in website/
  (D-144). Mac before launch (John, D-145). 5c (D-146): Readable Text.
  F-5 done. F-6a (D-147): CPU with everything on 7.8% of a core at worst (target 8%), Stereo
  with no space engine 0.7% (target 3%); worst preset 6.8%. F-6b (D-148): the soak (random
  input, NaNs, every parameter, presets, MIDI, any block size, rate changes) and the Axis slam;
  two hours of audio clean. F-6c (D-149): every earlier version (none to 18) opens as a project,
  preset file and slot, fresh or over other settings, as it sounded; damaged states open in range.
  Fixed: slots left unnamed parameters as they were; a saved "nan" reached a parameter.
  John's game-screen notes: prototype (D-150), his picks built (D-151): the figure moves, changes
  with a flash and sparks, and breaks through a crust to Hell at -70; Reduce Motion off until chosen.
  Worms, the rabbit's burrow and the jellyfish (D-153 prototype, D-154 built). The sea god on legs,
  flapping, standing on the floor (D-155). F-6d (D-152): --day,
  the plugin running as a session under AddressSanitizer; the suite clean under it; the 24-hour run
  started 2026-12-11 15:15, result to come. Then the window's CPU (LATER.md, John: "at some point").
  Window CPU part 1 (D-156): the sweep's slider and Axis number cut to a fiftieth and a seventh a
  frame; still over (6.3-7.4%), measured beside the day run. Part 2 after it: quiet re-measure, Grains, Meters.
Stage G started 2026-12-11 at John's asking, beside F's last items (D-157). 1a done: version 0.9.0 "beta 1",
  a local crash log (vectored handler, only faults in our code, %APPDATA%\Parallux\Crash Reports,
  nothing sent), "Show Crash Reports" in the menu, a .pdb with each Release build (keep the one for
  each beta handed out). 1b done (D-158): Send Feedback, a form writing an email to
  buffterrieraudio@gmail.com in the tester's own email program, with the setup. 1c done (D-159):
  scripts\package-beta.ps1 makes dist\Parallux-0.9.0-beta-1-windows.zip (tests first; symbols kept
  in dist\symbols). 2 started (D-160): docs\HOST_MATRIX.md (eleven checks per host, the matrix,
  what the tests already prove) and scripts\host-matrix.ps1 (pluginval, strictness 10, editor open,
  4 rates, blocks 32-1,024). Its first run found the preset number missing from saved projects;
  fixed, passes, beta 1 re-packaged. Next: John runs the FL row; trial hosts after; testers.
  Mac (D-161): docs\MAC_AU.md, the steps for an AU on a Mac (build with -DPX_AU=ON, auval, Logic,
  signing); not yet built on a Mac; due at launch (D-145).
  Website packet brought up to date (D-162): screenshots redrawn, three from FL, copy and specs.
  John's play-through (D-163): presets to show in the drawer (proposal, waiting on his go); vocal
  below and drums in Heaven measured, A/B files in parallux-renders\_auditions for his ears.
  His picks built (D-164): no Leak at Deep Sea, no warble of Underwater's own.
  Item 1, "Takes over" (D-165): steps 1 and 2 of 3 done: the core (Params::Own, test_own) and the plugin
  (owned saved with the state, the drawer shows what is heard, takesOver test); signed off by John.
  Drum presets (D-166): Above: Heaven for Drums, and its Tight one, from his picks; 40 presets now.
  Vocal presets (D-167): Heaven, Space, Underwater and Deep Sea for Vocals, from his picks; 44 now.
  In on the front panel (D-168), left of Dry/Wet. Deep Sea for Vocals at 6 dB weight (D-169); website screenshots
  redrawn with In (D-170), but for the three from FL. Below page readout shows what is heard (D-171).
  Mac beta (D-172, 2026-12-13): GitHub builds, checks and packages it on [mac] or Run workflow
  (docs\MAC_AU.md). First one passed 2026-12-13 (run 49150529090, 58970ec): all tests on Apple
  Silicon, the plugin's on Intel too, auval, pluginval 10 on AU and VST3. Not yet heard in any Mac
  host: next, John's tester in Ableton Live. CI green on every job again (it had been red off Windows).
  F-6d's 24 hours ended 2026-12-12 15:15: 17.3 million blocks, nothing not finite or over, no ASan
  error, but FAILED its memory check (+211 MB against 64, about 5 MB an hour by the end). The same
  session (seed 1000) two hours without the sanitizer, 2026-12-13: passed, 145.1 MB at ten minutes,
  139.8 at the end. So the growth is the sanitizer's own (it keeps freed memory), not a leak. F-6d done.
  Feedback form (D-173, 2026-12-14): Write Email opens Gmail where email links go to a browser, an Open
  Gmail button, and closing keeps what was typed. Works in FL (John, 2026-12-14).
  Shimmer/Texture (D-174, 2026-12-14): the Advanced dials it moves show what it brings, and one turned
  there stays put. "Feels right now" (John, 2026-12-14). Below page dials (D-175, 2026-12-14): 0 to 100%, all
  live; sound unchanged. The Axis by hand to or through Land puts
  Shimmer/Texture, Grains and Brightness back (D-176). Signed off by John, 2026-12-14
  ("sounds good you can package this"): both beta 1 zips made from the commit that added this line.
  Both are in dist, every CI job passed. FL 2025 row of HOST_MATRIX: all eleven passed (John, 2026-12-14), the
  CLAP too, so it is in the Windows zip (D-177). The packaged VST3 passed host-matrix.ps1 (2026-12-14). Next: testers, the Mac in Live first. The long runs of this build:
  --day 8 and --soak 120, seed 1214, started
  2026-12-14 12:46 (out/soak). The soak passed: 120 one-minute runs, nothing not
  finite, nothing over. The day run passed too, 8 hours to 20:46: 6.9 million
  blocks, 186,000 moves, 2,924 presets, 1,451 reopened; nothing not finite or over; held 136.3 MB
  at ten minutes, 140.0 at the end (+3.7, limit 64), flat at 156-157 MB with the window open from
  30 minutes on. Beta 1 has no checks left but the hosts and testers.
  Window CPU part 2, measured again 2026-12-14 (other programs using 14-22% of the PC; floor 2.09%,
  budget 4.09%): over only with the Axis sweeping (5.2% front, 5.1% Below) and on Meters (4.6%);
  Grains (3.5%) is inside now.
  The Mac beta installed in Ableton Live on a Mac (John, 2026-12-18): the first Mac host. Checks 1 to
  10 of HOST_MATRIX there still to report.
  John's game-screen notes 2026-12-19 (D-178): Land as a recording studio, broken out of through ceiling
  and floor, and the figure rotting to bones on the way down: prototype web-proto/studio.html, then
  built in the plugin the same day (D-179), all 38 tests passing, installed for FL. For beta 2. Next: John sees it
  in FL; the website packet and DEMO_VIDEOS.md brought up to date when beta 2 is packaged.
  Readable Text now starts on where Windows' text size is over 100% (D-180); beta 1 never did. For beta 2.
  The update notice (D-181): a button under the wordmark when buffterrieraudio.com/parallux-version.txt names a
  newer version, opening the testers' page; Check for Updates in the presets menu. For beta 2, installed for FL.
  It passed on the Mac too (run 50560053136).
  Every delay, shimmer, reverb and room knob is heard when turned (D-182); Send on the L C R and Room pages. Saved
  projects and presets as they were. For beta 2, installed for FL; John to hear it.
  Scoop (Below page) and Soften (Grains page) are in, at John's 97% and 40% in a new instance, 0 in older projects
  (D-183, D-184). The Below presets have both and those that play grains Soften (D-185). Grains: the three sevenths on Scale and
  an Octave switch (D-186). The testers' checklist, a tab of Send Feedback (D-187). Installed for FL; John to hear.
  Beta 2 then has all that was settled for it (2026-12-19). For beta 3: one big
  envelope page, four assignable envelopes with curves; and a six-band EQ on its own tab, last before the guard.
  Beta 2 packaged (D-188, 2026-12-21): both zips made from the commit that last changed this line. Then, once the testers'
  page has beta 2, John uploads dist\parallux-version.txt. Website packet brought up to date for beta 2 (2026-12-21,
  website\Parallux Beta 2 Website Packet.zip); John to retake the three FL screenshots. DEMO_VIDEOS.md
  brought up to date for beta 2 (2026-12-22): the studio, its breaks and the rotting, timed from World.cpp.
  The website plays the Axis itself (D-189, 2026-12-22): web-panel/, the chain as WebAssembly with the world. Live since
  2026-12-22; not yet tried on a real phone. A change to the sound or the art means building it again (web-panel/README.md).
  For beta 3: the grains' own sends, a GRAINS column on the L C R page (D-190, 2026-12-26); John to hear it. Beta 2 is
  live (parallux-version.txt says so, 2026-12-26). The envelopes' test page is made
  (web-proto/envelope.html, D-191); John, 2026-12-26: "this is perfect". Into the plugin in three
  steps: 1, the engine, done 2026-12-26 (D-192, test_assign; no plugin control yet); 2, saving, presets, A/B,
  done 2026-12-26 (D-193, state version 23, test section anyKnob); 3, the page, done
  2026-12-26 (D-194, test section envPage); John to hear and see it. Next, the EQ.
  Beta 3 packaged (D-195, 2026-12-27), without the EQ: both zips made from the commit that added this line. Once the
  testers' page has beta 3, John uploads dist\parallux-version.txt. The website packet and DEMO_VIDEOS.md are still beta 2's.
  The EQ's test page is made (web-proto/eq.html, D-196, 2026-12-27); John to try it and pick. Then the plugin.
  The EQ is in the plugin (D-197, 2026-12-27): dsp/output/eq.h, core test eq, plugin tests outputEq and eqPage, the EQ page.
  Beta 3's zips made again with it, from the commit that added this line. John to hear the EQ, the envelopes and the
  grains' sends. Core: 41 tests pass. Plugin: 46 sections pass.
  OPEN: over the CPU budget by 1.5 to 3.5 points on 2026-12-26, and as much so in the commit before (measured by turns): the front with the
  Axis sweeping, the Below page with it sweeping, and the Meters page. Plan export read: docs/plan, unchanged.
Stage: B - workshop and repo setup: DONE 2026-11-28
  Blank plugin loads in FL (John); CI green on every job, run 46153312924.
Phase 1 - Above, core: SIGNED OFF by John 2026-11-28, tag phase-1.
  Tags starting with v publish a public release from CI, so phase tags do not.
  Listened on the 16:47 build; the Haas fix (D-30) was built after it and is
  bit-identical for a Haas setting that is not moving.
Phase 2 - Bands and panner: SIGNED OFF by John 2026-11-29 ("Phase 2 Signed off"),
  tag phase-2. Signed off on the installed 16:04 build (f1d927f). What was listened to
  was not itemised. Bands (session 11), panner (session 13), band editor (session 14),
  field display (session 15), solo (session 16).
Phase 3 - Distance, space, below and the Axis: SIGNED OFF by John 2026-12-02 ("signing off on
  phase 3"), tag phase-3, on the 13:27 build of 70e63c4 (D-81), installed.
Phase 4 - Binaural: CUT TO 1.1 by John 2026-12-04 (D-82), the playbook's cut line.
  1.0 is Phases 1, 2, 3, 5 and 6.
Phase 5 - Texture, granular cloud, field envelopes: SIGNED OFF by John 2026-12-05 ("all good
  proceed"), tag phase-5, on the installed 12:51 build of 6db93fa (D-96).
Phase 6 - Routing, Rand, the Axis's ends: SIGNED OFF by John 2026-12-05 ("sign off on it"), tag
  phase-6, on the installed 15:08 build of 364ed2c: OUT 2, OUT 3 and Field Select (D-97), Rand
  (D-98), Hell and Deep Sea at the bottom and the poles louder (D-99). Stage E (Phases 1-6) done;
  Phase 4 is in 1.1 (D-82).
Was: Phase 3. Distance and Space are on the host (D-53) and installed (7:57 build, aa9de97),
  not signed off. Distance to the horizon (D-58) is installed (11:04 build, c4b8a3d); John,
  2026-11-30: "Distance sounds good in FL". Of the L/C/R page's shimmer: "It is in tune
  now". Shimmer, delay and L/C/R are on the host (D-66) and installed (20:11 build,
  b6e8c7a). Underground and Underwater (D-69, D-71) were installed over it (10:19
  build, 3a2a909): John, 2026-12-01, "sounds pretty good", with hot spots and distortion, which
  D-73 is for. The 13:57 build (267644b, D-73) was installed, and not spoken of.
  The 14:39 build (26c0207, D-74) was installed; John on it: distortion, feedback, resonant
  squealing (D-75). Installed now: the 17:31 build, 2026-12-01, of 4db8b2b (D-75), on John's
  "you can install now" before CI's TSan job had finished; it then passed too. sha256
  checked, run from there. John, 2026-12-01, on it: "sounds good". Not a sign-off of Phase 3.
  The 20:12 build (d60c311, D-76): John, "I really like the axis", a little distortion at the top
  on a kick (D-77). The build of 0399a2d (D-77) was installed. John: Underground and Underwater "sond good", above a
  tad distorted on louder samples (D-79). Installed now: the 08:43 build of 5493768 (D-78 presets,
  D-79), on John's "install now" before TSan had finished; it then passed too. sha256
  checked. John, 2026-12-02, on it: "sounds great. i approve", for this build (Below,
  the Axis, the presets, the Land button). Phase 3 not signed off: duck and transient shaper
  are not built, and delay, shimmer and L/C/R have had no listen of their own.
  Stage D: D-4 done (session 7); D-1 crossover (session 8),
  pan law and LFO (session 9) done.
Last session: 2026-12-05 (session 64) - Phase 5 signed off, tag phase-5; Phase 6 begins: OUT 2, OUT 3
  and Field Select (D-97). Project version 16. FL routes an effect's buses only to its own track:
  Field Select for FL; John: "it works". Then Rand (D-98). Then Hell at the bottom and the poles
  louder (D-99).
Session before: 2026-12-05 (session 63) - the cloud on the Axis and John's four cloud presets (D-92);
  then none below until Hell, a dark cloud there, and Heaven's at full mix (D-93); then Grain Room,
  the cloud into the room, on the Axis too (D-94); then the field envelopes' DSP, John's choices held
  and carries on (D-95); and on the host, with MIDI and an Envelopes page (D-96).
Session before: 2026-12-05 (session 62) - the field envelopes' page, web-proto/envelopes.html (D-91):
  four ADSRs on the transient detector, six starts, two ear choices. Nothing in the plugin changed.
Session before: 2026-12-05 (session 61) - the granular cloud on the host (D-90): a Granular page
  with its twelve controls, a wet bus in the chain. Project version 13.
Session before: 2026-12-05 (session 60) - the granular cloud's DSP (D-89): dsp/above/granular.h,
  test_granular, wired into nothing, so nothing to install. The scales and Freeze mended, here and
  on the page. 14 planted bugs, all caught.
Session before: 2026-12-05 (session 59) - the granular cloud's page, web-proto/granular.html (D-88):
  grains from the last 4 s, scattered in pitch and place, Freeze, six starts and three ear
  choices. Nothing in the plugin changed.
Session before: 2026-12-05 (session 58) - Keep Level (D-87): below the Axis the sound is turned back
  up by a fixed amount, to about 3 dB under Land at the bottom on John's tracks (was 7 to 14).
  axis.level, a menu under the Land button, on by default. Project version 12. John, on the
  texture field (D-86): "Texture sounds good".
Session before: 2026-12-04 (session 57) - the texture field on the host (D-86): a Texture page with
  its eight controls, tex.pan, tex.stop and tex.fade new. Project version 11.
Session before: 2026-12-04 (session 56) - the Axis glitch John heard at +60 to +65 (D-85): the
  rooms glide to their size and crossfade over 250 ms, and Below is gone above the centre. John, on the installed 17:06
  build: "axis sounds good". His Deep Sea and Hell settings are in LATER.md.
Session before: 2026-12-04 (session 55) - the texture field's DSP (D-84): dsp/above/texture.h,
  test_texture, wired into nothing, so nothing to install. 22 planted bugs, 21 caught once four
  checks were added; the last changes nothing.
Session before: 2026-12-04 (session 54) - Phase 5 begins: the texture field's brief and ear
  prototype, web-proto/texture.html (D-83), with John's five starts and the gate (Stop after,
  Fade out). Nothing in the plugin changed.
Session before: 2026-12-04 (session 53) - Phase 4, Binaural, cut to 1.1 (D-82), John's choice.
  Documents only; nothing in the plugin changed, nothing to install.
Session before: 2026-12-02 (session 52) - the wet duck and the transient shaper in the DSP and on
  the host (D-81): dsp/above/shaper.h, 103 parameters, state version 10. 41 planted bugs, 35 caught.
Session before: 2026-12-02 (session 51) - the wet duck and the transient shaper: the ear
  prototype, web-proto/duck.html (D-80). Nothing in the plugin changed.
Session before: 2026-12-02 (session 50) - above the Axis, a loud sound is turned down before the
  ceiling, not cut by it; a Land button (D-79).
Session before: 2026-12-02 (session 49) - 26 factory presets in the host's preset menu (D-78):
  plugin/Presets.h.
Session before: 2026-12-02 (session 48) - the shimmer pitches nothing under 120 Hz (D-77). John on
  the 20:12 build: "I really like the axis", with a little distortion at the top on a kick.
Session before: 2026-12-01 (session 47) - the places along the Axis (D-76): dsp/above/places.h,
  macro.axis connected. 33 planted bugs, 31 caught.
Session before: 2026-12-01 (session 46) - below does not squeal with its knobs pushed (D-75).
  25 planted bugs, 24 caught. John on the 14:39 build: distortion, feedback, resonant
  squealing, with a screenshot of the Below page.
Session before: 2026-12-01 (session 45) - softer attacks, the leak and the breath in the DSP
  and on the host (D-74): dsp/below/soft.h, 99 parameters, state version 9. 79 planted bugs
  in the DSP, 72 caught; the wrapper, 25, 25 caught.
Session before: 2026-12-01 (session 44) - below no longer clips a hot sound, and its hot spots
  are down (D-73): dsp/output/ease.h. John on the 10:19 build in FL: "sounds pretty good".
  45 planted bugs, 40 caught. CI's pluginval step failed once, on 833a184, whose plugin code
  is 3a2a909's, after 1 s; 400 runs here pass. Not explained; a failed download is likely.
Session before: 2026-12-01 (session 43) - leak, breath and softer attacks: the ear prototype,
  web-proto/notes.html (D-72). Nothing in the plugin changed.
Session before: 2026-12-01 (session 42) - Underground compacted and Underwater wide, wet and
  vast, in the DSP and on the host (D-71): dsp/below/press.h and water.h, 95 parameters.
  Planted bugs: 151 in the DSP, 133 caught; the wrapper, 46, 46 caught.
Session before: 2026-12-01 (session 41) - a wider Underwater: the ear prototype,
  web-proto/water.html (D-70). Nothing in the plugin changed.
Session before: 2026-12-01 (session 40) - Underground and Underwater on the host (D-69): 87
  parameters, state version 8, a fourth page. Planted bugs: chain 47, 44 caught (one more given a check since, not rerun); wrapper 95, 94 caught, the other a default JUCE fills in.
Session before: 2026-12-01 (session 39) - the DSP of Underground and Underwater (D-68):
  dsp/below/subterranean.h, wired into nothing, so nothing to install. 127 planted bugs,
  118 caught.
Session before: 2026-11-30 (session 38) - Underground and Underwater: brief and ear
  prototype, web-proto/below.html (D-67). Nothing in the plugin changed.
Session before: 2026-11-30 (session 37) - reverb, delay and shimmer by left, centre and
  right on the host (D-66): 70 parameters, state version 7, a third page.
Session before: 2026-11-30 (session 36) - left, centre and right in the chain (D-65): the
  split, the nine amounts, the delay and the shimmer's own room. No controls yet, so
  nothing to install.
Session before: 2026-11-30 (session 35) - shimmer's DSP again, in tune (D-64):
  dsp/engine/harmonic.h, and back to both rooms. No parameters, so nothing to install.
Session before: 2026-11-30 (session 34) - L/C/R: brief and ear prototype, web-proto/lcr.html
  (D-61). Found: the shimmer page's Amount slider did nothing and others moved it, so
  John's choice there has to be heard again; and D-56's left and right were one signal.
Session before: 2026-11-30 (session 33) - the ping-pong delay's DSP (D-60):
  dsp/above/delay.h, wired into nothing, so nothing to install. 139 planted bugs, 129
  caught.
Session before: 2026-11-30 (session 32) - the ping-pong delay: brief and ear prototype,
  web-proto/delay.html (D-59). Nothing in the plugin changed. Installed: the 11:04 build
  (c4b8a3d), not signed off.
Session before: 2026-11-30 (session 31) - Distance to the horizon in the plugin (D-58): 49
  parameters, state version 6. Two limits put to John and settled by him.
Session before: 2026-11-30 (session 30) - the direction settled, and the horizon page for
  Distance, web-proto/horizon.html (D-56, D-57). Nothing in the plugin changed.
Session before: 2026-11-30 (session 29) - shimmer's DSP (D-55): dsp/engine/shifter.h and
  the loop in dsp/above/space.h, with no parameters, so nothing to install. 129 planted
  bugs, 121 caught.
Session before: 2026-11-30 (session 28) - shimmer: the brief and the ear prototype,
  web-proto/shimmer.html (D-54). Measured in Node with the page's own code and run live
  in Edge. Found and fixed: Feedback at 90% made it weaker, and two controls clicked
  when moved. Nothing in the plugin changed.
Session before: 2026-11-30 (session 27) - Distance and Space on the host (D-53): 20 new
  parameters, a second page in the window, the unused pre-delay removed. Chain: 96
  planted bugs, 88 caught; wrapper: 89, 88 caught.
Session before: 2026-11-29 (session 26) - the space engine's DSP (D-52):
  dsp/above/space.h, wired into nothing, so nothing to install. 132 planted bugs,
  127 caught; the other five make no difference.
Session before: 2026-11-29 (session 25) - the space engine's brief and ear prototype,
  web-proto/space.html (D-50). Distance's left and right check is exact again (John:
  "restore"). It failed on GCC; the code was
  changed, not the check. Space settled on the recommendations (D-51). Nothing in the plugin changed.
Session before: 2026-11-29 (session 24) - D-1, the delay network (D-49):
  dsp/engine/fdn.h, wired into nothing. 113 planted bugs, 107 caught. Two
  faults found and fixed: a moved setting never quite arrived, and a size waiting for
  a fade already changed the losses (found by CI). Nothing to install.
Session before: 2026-11-29 (session 23) - the Distance DSP (D-48): dsp/above/distance.h,
  wired into nothing, so nothing to install. John on the page: "This sounds amazing.
  Love it". 92 planted bugs: 84 caught at first, all 92 after new checks. A first
  fade of the filter moved 8 kHz 0.54 dB in one step of 1%; made longer, 0.34.
Session before: 2026-11-29 (session 22) - Distance: the brief and the ear prototype,
  web-proto/distance.html (D-47). Measured offline in Edge and run live; its first
  meters read left and right at different moments, fixed. Nothing in the plugin changed.
Session before: 2026-11-29 (session 21) - the Output Ceiling's description says what
  it does (D-44). Text only; no sound code changed. Installed on John's PC (16:04 build).
Session before: 2026-11-29 (session 20) - D-1, the transient detector (D-46):
  `dsp/engine/transient.h`, wired into nothing. 32 planted bugs, 31 caught; the
  other cannot show on this compiler. Nothing to install.
Session before: 2026-11-29 (session 19) - the window says when a setting does nothing
  (D-45): level and "No signal" on the meter, "Mono input: use Ultra", Decorr and
  Haas faint outside Ultra, the Axis marked as not connected. From John's
  screenshot: Correlation +1.00, 180, Solo on Mid, Decorr at 100. All 51 planted
  bugs caught, five only after new checks. The chain was not touched.
Session before: 2026-11-29 (session 18) - the meter wired in (D-44), in the header of the
  listening window, running only while it is open. Sound identical to the bit
  watched or not. All 41 planted bugs caught, three only after new checks. Installed
  on John's PC (10:49 build).
  John, listening to that build: "Testing now sounding good, the classic and 180
  modes are very subtle almost imperceptable". Measured: on the beat loop (corr
  0.99) Classic 200% reaches only 0.97 and 180 at 100% 0.84; on the vocal and
  bassline both modes move it a lot. Then, on the meter build: "I am hearing no
  difference on vocals when I am in classic and 180 mode". The installed VST3 in
  a small host: FUNK VOCAL goes from +0.50 to -0.21 (Classic 200%) and -0.06
  (180); folded to mono, both leave every sample unchanged while the three widths
  match, since there is no side to scale (D-28). Asked what Correlation reads in
  FL. Not a sign-off.
Session before: 2026-11-29 (session 17) - D-2, the metering core (D-43):
  `dsp/output/meter.h`, correlation, mono-sum difference, width per band, sample
  and true peak. Not wired in, so nothing audible changed and nothing was
  installed. 39 planted bugs, 38 caught; tightening a check found the first true
  peak filter reading 0.17 dB low near the top, so it was made longer.
Session before: 2026-11-29 (session 16) - solo: `split.solo`, dry and wet alike (D-42).
  State version 4. 35 planted bugs, 33 caught, one of them only after a new check
  (a project saved soloed has to start soloed); the other two cannot be heard.
  21 of 22 renders of saved projects bit-identical, the other within -150 dBFS.
Session before: 2026-11-29 (session 15) - field display beside the band editor (D-41).
  It shows settings and auto-pan, checked against where the sound is. All 31
  planted bugs caught, four of them only after new checks. The chain is
  bit-identical to before in 120 random settings. The band editor's build had
  the window reading a value the audio thread writes; fixed.
Session before: 2026-11-29 (session 14) - band editor in the listening window (D-40):
  nodes for width, handles for the crossovers, no new parameters. 39 planted
  bugs, 37 caught; 6 got past the first tests and 4 of those showed gaps, now
  closed. The other two repeat a clamp JUCE makes itself. Its picture check found
  two bugs before that: curves not drawn, and a frame drawn from stale settings.
Session before: 2026-11-28 (session 13) - panner on the host: pan and auto-pan
  depth per band, rate, speed, shape and sync, locked to the host's song (D-39).
  Eight real saved projects play bit-identically. Pan knobs accept "30 L".
  All 23 planted bugs on the wrapper have now been run, in a separate copy: 22
  are caught. One was not at first (a tempo of 0 while the host is stopped) and
  has a check now; a wrong ID used to crash the tests and is now reported. The
  one left cannot be heard: without the panner's migration JUCE fills in the
  same defaults itself.
Session before: 2026-11-28 (session 12) - panner DSP: position and auto-pan depth
  per band, stereo pan (D-38). John on the bands: "splits sound clean".
Session before: 2026-11-28 (session 11) - width and decorrelation per band and both
  crossovers on the host (D-36). Phase 1 projects load with low and high copied
  from mid; six real ones were bit-identical before the fixes below. First tests
  of the wrapper (plugin/tests), also in CI. Three wrapper bugs fixed: mono in /
  stereo out had a silent right channel, mono out gave half the pair, and
  playback started on stale settings so two exports differed.
Session before: 2026-11-28 (session 10) - band splitter in the chain (D-34). Bands
  set alike give the Phase 1 output; only differing bands split, with a crossfade.
  Two Phase 1 bugs found and fixed: Output Trim and Mix could pass the ceiling,
  and the plugin did not return to its null after a control was moved and put
  back (D-28's doing). The fixes are installed on John's PC (19:02 build).
Session before: 2026-11-28 (session 9) - D-1 pan law and LFO, neither wired in yet
  (D-33). Planted bugs found three gaps in the LFO tests; all closed, and every
  planted bug is now caught.
Session before: 2026-11-28 (session 8) - D-1 crossover: LR4 three-band splitter,
  sums flat within 0.00001 dB at 44.1/48/96/192 kHz, no latency, glides when moved.
  Ten planted bugs each caught. Not wired into the chain: that is Phase 2 (D-32).
  John, asked about the Ultra lean (D-31): "sounds good signed off".
Session before: 2026-11-28 (session 7) - D-4. The render tool reaches every
  control; the standard set runs in ctest at 44.1/48/96/192 kHz, 13 settings,
  5 bands; --report, --bench, --fold, --match; scripts\report.ps1 (D-31).
  13 planted bugs were each caught, with the unmutated control passing.
Session before: 2026-11-28 (session 6) - width modes fixed (D-28), found by running
  John's test audio. Classic and Ultra were identical, 180 panned mono left and
  did nothing at width 100%, and switching mode clicked. test_modes covers all
  of it. Chain input is now checked for bad numbers before any filter sees it.
Also session 6: install-dev.cmd; Haas crossfades when moved and no longer replays
  old audio after a bypass (D-30, test_haas). John listened in FL: "it sounds
  good", then signed Phase 1 off.
Session before: 2026-11-28 (session 5) - Phase 1 parameters on the host:
  width.mode, width.mid, decorr.mid, decorr.haas, out.bassMono, out.corrGuard,
  out.limit (D-27), with a plain listening editor in the house colours, every
  control titled and described for screen readers. Parameter pointers cached,
  so processBlock no longer builds Strings. Question 10 vs the null settled
  (DECISIONS table + D-21). Earlier the same day: Stage B closed, Stage A
  answered, CI green.
Next step: Stage C, design, audited 2026-12-05. Its "done when" is approved wireframes, one
  style frame, the palette, the font and the logo, recorded in DECISIONS; none is recorded yet.
  Exists: the generated pixel-art mock (design/zones, zones-preview.html: eight zones, six figure
  states, NPCs, the motion) and a generated logo sheet (design/logo), both 2026-11-28 and never
  approved; the house orange (D-23); the listening build's editor, provisional (D-40). Missing:
  the five wireframes, the three style frames, band and guard colours, a UI font, the asset
  pipeline, the motion timings. Out of date: the mock's bottom zones (deep rock, the deep) are
  not Hell and Deep Sea (D-99, LATER), Heaven is a zone the plan does not have, and the plan's
  main window still shows Binaural (1.1, D-82) and Through the wall (not built).
  John: pixel art, "like a nintendo" (D-100). The mock now has Hell, Deep Sea and the devil.
  John on the mock: "looks good", once he stood on the island and went in and out of the water
  without a jump. Wireframe 1, the main window, is design/wireframes/main.html. Round 1 (D-100):
  8-bit for the world only, the rest a high-definition vintage handheld console, bigger (1120 x
  700), detailed dials, a dialogue box that explains what is pointed at. Round 2 done (D-100): dark
  grey shell, preset bar and list on the screen, the D-pad for width and distance, A/B, mono on the
  correlation display, the inflated logo; then the top dials became Shimmer · Texture and Grains,
  Width and Depth on the D-pad with an LCD readout; text panels on black, and the instructions
  fold away with HIDE / SHOW. Signed off 2026-12-05 in the black shell.
- Wireframe 2, the band editor (the drawer's Field page, main.html#drawer=0): signed off
  2026-12-05 with the pan lanes kept and the band colours settled. 
- Wireframe 3, Below (the drawer's Below page, below.html): signed off 2026-12-05
  ("keep the total"). 
- Wireframe 4, Room, Texture, Envelopes (room.html, texture.html, envelopes.html): signed off
  2026-12-05. 
- Wireframe 5, the mono check and the guard (main.html): approved 2026-12-05.
- L C R and Grains (lcr.html, grains.html): approved 2026-12-05, after a pass that
  checks every page for overlaps (main.html#check). All wireframes are signed off.
- Style frames (design/style/frames.html): three options, A Factory, B Studio, C Toy, for John to
  pick one. Then the palette, the font shortlist and the logo.
- Palette (design/style/palette.html): measured and fixed (cancel red, the tags over the zones);
  approved 2026-12-05 with the guard at #ffb020. Style frame A chosen.
- Font: IBM Plex Sans, chosen 2026-12-05 (design/fonts/ibmplexsans). 
- Logo (design/logo/render.html): approved 2026-12-06. Stage C done.
  After them, Stage C's style frames, palette, font and logo.
  Stage F's Axis tuning carries on from D-99, by ear, alongside.
  John, on the cloud's 08:08 build (D-90): "love it. proceed".
  John, on Keep Level's 06:47 build (D-87): "SOunds great. proceed".
  John, on the 11:41 build: "ultra works on the vocal". The rest of D-1 is an ADSR and a seeded noise generator. Open in D-2: the DC blocker, which would break
  the null at the defaults unless John decides where it may act. Still open in
  Stage D: the rest of D-1 (ADSR, noise), none of it
  needed by Phase 2; true peak and metering core (D-2);
  FL answers (D-5). D-3 and Stage C have not been audited.
Not in CI yet (playbook step 3): CMake presets. The workflow passes its
  options on the command line; presets are a later tidy-up, not a blocker.
Also ready now, no toolchain needed:
  web-proto\width.html         Phase 1: decorrelator and expander
  web-proto\distance.html      Phase 3: Distance, with a stand-in room
  web-proto\space.html         Phase 3: Space, with the real network
  web-proto\delay.html         Phase 3: the ping-pong delay, by itself (D-59)
  web-proto\lcr.html           Phase 3: reverb, delay, shimmer by left, centre, right (D-61)
  web-proto\horizon.html       Phase 3: Distance, from 1 m to the horizon (D-57)
  web-proto\shimmer.html       Phase 3: Shimmer, in the real rooms
  web-proto\below.html         Phase 3: Underground and Underwater, the drive last (D-67)
  web-proto\water.html         Phase 3: Underwater wider, drifting, with a slight chorus (D-70)
  web-proto\duck.html          Phase 3: the wet duck and the transient shaper (D-80)
  web-proto\texture.html       Phase 5: the texture field, a noise bed (D-83)
  web-proto\notes.html         Phase 3: leak, breath, softer attacks below (D-72)
  web-proto\subterranean.html  Phase 3: Underground and Underwater (the 1.0
                               modes; Through the wall is still in the page
                               but cut from 1.0), measured targets preloaded,
                               A/B against reference\underground.wav etc.
Waiting on John: more test audio (have: stereo vocal, beat loop, bassline, noise,
  pads (corr 0.92), surf guitar (stereo, corr 0.85), drum bus (A Funky Kind of
  Thing1, corr 0.74), one MP3 to re-export as WAV; missing: wide pad, too-wide track).
  Soundgoodizer: at the end of the chain before the last EQ, preset A, half way;
  the dry and wet pair still to come. Stage A is fully answered;
  Parallux is paid, and DECISIONS.md lists the release gate that follows.
Known issues: the Axis drives the places (D-76); its curves are John's to tune by ear.
  FIXED 2026-12-06 (D-104): John heard distortion artifacts in the default Hell on a bare
  piano. Not clipping; Hell's Drive (0.594 in all). Four renders of his piano, level-matched;
  he chose Drive 0.15. Deep Sea had the same artifacts (John) and the same fix: Drive 0.15.
  Ultra adds level (+2 to +4 dB per channel on
  John's vocal, folded to mono) and can tilt the image; level-match before
  judging. The limiter costs more than D-22's 0.5 dB fold on hot files
  (bassline, Ultra, width 180%: -0.64 dB as is), open.
  The ceiling is a sample-peak clip, and stays one (D-44). It does not act while
  every other control is at its default, and its description now says so (D-44).
Null test: passing (-1000 dBFS, bit-exact at the defaults)
Mono-sum deltas: see the Phase 1 table. Reference targets are in
  reference\MEASUREMENTS.md: heaven -2.2 dB, underwater and underground 0.0 dB
Correlation targets: heaven -0.01, underwater +0.99, underground +1.00
Plan export read: 2026-11-27 (docs\plan\01-build-playbook.md, 153 KB)
Architecture added since the first export: Subterranean modes (Underground,
  Underwater; Through the wall since cut in Stage A), two-sided space engine with Link and Morph,
  Delay bus, Wet duck, Transient shaper, Shimmer, Granular cloud.
  19 modules, 106 parameter IDs, about 49 sessions.
Sessions used: 65 of about 49 (Phase 4's ~3 cut, D-82)
Underground and Underwater, the record for rule 5 (D-74, by test_below): Underground is mono
  to the bit. Underwater, uncorrelated noise in: correlation 0.75, mono fold -0.60 dB (John,
  D-74; 0.76 and -0.56 in D-71, 0.997 and -0.007 before D-70). A hundredth of the Axis moves at most 0.80 dB in
  Underground and 0.98 in Underwater.

## Phase 1 — Above, core (signed off 2026-11-28)

Written and tested in the container, committed here:

| Module | File | State |
|---|---|---|
| Smoothing | `dsp/engine/smooth.h` | done |
| Mid/side | `dsp/engine/ms.h` | done, tested |
| All-pass | `dsp/engine/allpass.h` | done |
| One-pole | `dsp/engine/onepole.h` | done |
| Decorrelator | `dsp/above/decorrelator.h` | done, tested — 8 non-harmonic stages, optional Haas |
| Expander | `dsp/above/expander.h` | done, tested — Classic / Wide180 / Ultra, crossfaded (D-28) |
| Guard stage | `dsp/output/guard.h` | done, tested — bass mono, correlation guard, ceiling, NaN trap |
| Chain | `dsp/chain.h` | rewritten around the above |

Measured here, `test_decorr` and `test_guard`:

| | correlation | mono fold |
|---|---|---|
| defaults | +1.0000 | +0.000 dB |
| Ultra 100% | −0.0006 | +0.000 dB |
| Ultra 180% | −0.5288 | +0.000 dB |
| width 200% | −0.2974 | +0.000 dB |
| 180, width 100%, narrow source (dry +0.5994) | −0.0027 | −0.000 dB |
| Ultra + 18 ms Haas | −0.0005 | −0.000 dB |
| Ultra 180%, limiter working | −0.5322 | −0.354 dB |

Reference target was heaven at correlation −0.01 and −2.2 dB fold. The plugin
matches the correlation and costs nothing at the fold — see D-22.

Core test suites pass, test_texture among them (34 with the render null test): `null`, `ms`, `decorr`, `guard`, `modes`, `haas`, `crossover`,
`pan`, `lfo`, `bands`, `panner`, `solo`, `meter`, `transient`,
`standard`, plus the render null test.

Left/right balance, Ultra d100, John's vocal folded to mono (dB, + is left):
20-120 -15.3, 120-500 +8.7, 500-2k -1.1, 2k-8k -0.3, 8k-20k +3.1, all +1.8.
Correlation is 0.000 in every band. Not gated; John accepted it by ear 2026-11-28 (D-31).

CPU, F-6a (D-147), 48 kHz, 64 samples, render --bench: EVERYTHING 5.1% at Heaven, 7.8% at
Underworld and Deep Sea; the Axis alone 1.2% Sky, 1.7% Space, 3.5% Heaven, 3.8% Underworld, 4.4%
Deep Sea; Stereo without the space engine 0.7% at most. Presets (test_plugin --cpu): worst Sunken
Cathedral 6.8%, Studio 1.4% at most.

Earlier, CPU at 48 kHz, 64 samples, John's PC: chain 0.09-0.11% of a core, 0.34% split, 0.42-0.51% split and panned, 0.25% with the
correlation guard working.

## Phase 3 — Distance and Space (D-53, Distance as D-58 has it)

Whole files, defaults otherwise (horizon 71 m, air 100%), every band alike; fold against
the dry mono. The record for rule 5; the one before it was accepted with D-58.
`test_room` judges the chain; the room changes the fold on purpose, so the standard
set's fold checks do not apply to it.

| File | Distance 50%: fold, corr | Distance 100%: fold, corr, level | Send 100%: fold, corr |
|---|---|---|---|
| drum bus | -12.0 dB, +0.19 | -17.8 dB, +0.08, -15.7 dB | +3.9 dB, +0.29 |
| bassline | -12.1, +0.09 | -17.7, +0.00, -15.1 | +2.9, +0.21 |
| beat loop | -12.0, +0.28 | -17.9, +0.13, -15.5 | +3.9, +0.41 |
| vocal | -13.1, +0.11 | -19.4, -0.01, -17.5 | +3.0, +0.22 |
| intro pads | -12.8, +0.47 | -18.6, +0.37, -17.1 | +3.2, +0.57 |
| surf guitar | -13.1, +0.16 | -19.2, +0.01, -16.5 | +3.0, +0.30 |
| record lead-in | -16.6, +0.29 | -24.6, +0.36, -24.8 | +0.8, +0.28 |

With the split and the drift of D-65; accepted by John 2026-11-30 ("1 yes"). Far away is
nearly all room, whose two ears have nothing in common. A send at 100% makes a track
about 4 to 5 dB louder, so a hot one reaches the ceiling.
