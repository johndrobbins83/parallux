# Later

The parking lot. Anything that is a good idea but not this stage goes here
instead of into the build (session rule 15). Reviewed once per stage.

## From the planning conversation

- Five bands instead of three.
- Ambisonic and multichannel output buses (Stage I-2).
- Binaural (360) mode, Phase 4: cut to 1.1 on 2026-12-04 (D-82). HRIR loader,
  partitioned convolution, elevation and rear, latency reporting, headphone notice.
- Custom SOFA HRTF import (Stage I-1).
- Head tracking over OSC or MIDI CC (Stage I-3).
- Hardware port with an Eco profile (Stage I-4).
- External key and sidechain for the field envelopes (Stage I-5).
- MIDI clock out for the standalone.
- A fourth Subterranean mode, if one earns its place by ear.
- Through the wall, the third Subterranean mode. Cut from 1.0 in Stage A
  (2026-11-28, question 3). Its ear prototype stays in web-proto/subterranean.html.
- Sales: one-time membership covering all Buff Terrier plugins, or a proper
  store. Decides licence keys / activation. Release work, after 1.0 sounds right.
- A Link for the bands, so one knob moves low, mid and high together, as the one
  Width did in Phase 1.

## Listening references

- Saturation, for `below.drive` (Phase 3). John, 2026-11-28: "I accomplished a
  lot of the saturation, especially in the under elements, with FL Soundgoodizer.
  Really good saturation." It is a reference for the character by ear;
  `below.drive` is our own design and stays gain-compensated. To ask John before
  voicing it: which preset (A-D), what amount, where in the chain, and whether a
  dry and wet pair of the same sound can go in `reference/`. Level-match any
  comparison. CLAUDE.md rule 8 now excepts `below.drive` (John, 2026-11-28).
  John, 2026-11-29: "I put it at end of chain before last eq." Still to ask: the
  preset, the amount and the dry and wet pair.
  John, 2026-11-30: "SOundgodizer is preset A half way dial." Still to come: the dry
  and wet pair.

## Underground, from what John looked up (2026-12-01)

Source buried, listener on the surface is what is built. Not built, in the order worth trying:
- A leak: the source at -30 to -40 dB through a 2-4 kHz band, so that something seems to be in
  the way. Would be an addition to a subtractive stage (rule 8).
- Softer attacks before the low-pass, 6-10 dB. Press holds the hits after it.
- A cavity: a few irregular modes around 120-250 Hz, +4 to 8 dB, in place of the one ring.
- The sub bed: noise at 30-60 Hz, barely heard. below.rumble and bubble were left out (D-67).
- Even harmonics for thud, low-passed again. John found the drive too hot (D-70).
- Listener buried, as a place of its own: the order changes, the room after the last low-pass.
- Irregular rooms from recorded impulses.
Its warning: a corner under 200 Hz loses words. Underground is at 180 Hz, by John's ear; Below
Cutoff at +1 to +1.5 octaves is 360 to 510 Hz for a vocal.

## Underwater, from what John sent (2026-12-01)

Listener and source both underwater is what is built. Not built, in the order worth trying:
- A cutoff that breathes, +-100 to 200 Hz, slowly and irregularly. Subtractive, so rule 8 holds.
- The pitch wobble irregular, not one sine, 10-30 cents. It is 3 cents, regular, and Drift turns
  slowly; below.warble goes to 12.
- Softer attacks. Smear does some of it.
- The room's return darker than the sound, 250-500 Hz. The vast is damped at 1100 Hz.
- A low-mid lift, 150-400 Hz (an addition, rule 8), and a high-pass at 60-80 Hz. Only the sides
  and the room have one now, at 80.
- The texture: rumble, sparse bubbles, a faint sparkle. Bubbles were left out (D-67).
- Voices from the surface, as a place of its own: 200 Hz, much quieter, a moving comb.
- Going under as one gesture: 200-500 ms, with the movement coming in. For the Axis and the places.
Where they differ from what John has chosen by ear: the notes say near mono, and a slow chorus of
0.2-1 a second, and no long reverb. John asked for wider, a fast chorus and some vastness, and then
"both sound great" (D-70, D-71). John's ear stands; Below Wide, Chorus Speed and Vast Length turn back.

## Ease for the rest (2026-12-01)

A sound over the ceiling passes clean at the defaults and is cut once any control is in use (width,
sends, distance). Below is eased now (D-73). The rest would change sounds that are signed off.

## For the zones art (Stage C/F)

John, 2026-12-04:
- Add a "Deep Sea" frame below Underwater. The backgrounds do not match the Axis yet: the art's
  zones and the places along the Axis (D-76) should line up.
- Underground: at the bottom of the Axis the skeleton could push down to Hell and turn into a
  little devil.

## The two lower levels: built (D-99), and in the mock (D-100)
Hell and Deep Sea are at the bottom of the Axis and of the zone mock, with the little devil.
- John, 2026-12-06: in the Deep Sea the merman morphs into Cthulhu, as the skeleton turns into the
  devil in Hell. Our own pixel sprite of a tentacled sea god (Lovecraft's stories are public domain;
  no game's or artist's version copied). Planned as its own sub-step after F-1 step 3, sprite shown
  to John for approval first. BUILT 2026-12-06 (D-112).
- The correlation meter's dashed second needle from wireframe 1: the correlation before the guard
  pulled the width back. Needs the meter to measure ahead of the guard (D-105).
- DONE in the dials, 2026-12-14 (D-175), without changing the sound. The curve's dots are left. Was:
- The below controls' own reach (D-136): each is "more or less than the place" over -100 to +100,
  and a place's value sits at or near an end of what the below stage takes, so about half of each
  control does nothing at any Axis, Land included (render --reach). Hell and Deep Sea take more of
  some (Underground's Narrow 8%, Underwater's Smear 15% at -100). Remapping only the Axis's share
  made some better and others worse in both ways tried; the fix is to spread each control's
  -100 to +100 over what is left between the place's value and the stage's limits, which changes
  what every below control does at every setting. A design call for John, with renders.

## The game screen, John 2026-12-11
BUILT 2026-12-11 (D-150 prototype, D-151 in the plugin).
- The background animation is not working (to check in FL, with Reduce Motion off: D-129).
- Animate the character.
- Transform the character.
- The skeleton should break through to Hell, and when he breaks through, that is when he turns
  into the devil (the transformation happens at the moment of the break, not before; see D-99,
  D-103).

## More for the background, John 2026-12-11
After F-6d, as the game-screen notes were: a prototype for John's approval, then the plugin.
- Digging worms in the underground.
- A rabbit that burrows from the land into the ground.
- The deep sea's jellyfish animated.
- And (John, 2026-12-11) the window's CPU over budget with the Axis sweeping (7.2%) and on the
  Grains page (4.5%, at the edge): its own step after these (D-123 left the sweep open).

## Parallux for MPC, John 2026-12-13
The likeliest form of the hardware port with an Eco profile (Stage I-4). After the desktop beta
settles, and only with a real MPC to test on (to ask John: which model he or a tester has).
- Akai's free MIT kit, github.com/inmusic-software/mpc-plugin-builder-sdk, makes plugins for
  standalone MPCs on MPC OS 3.10.1 (2026-11-12) or later. The VST3 does not load there; it is its
  own build.
- For: the DSP core is C++17 with no JUCE, as the kit expects; stereo effects are supported; the
  kit says it builds on Windows; plugins may be sold (Akai does not review, sign or distribute).
- CPU is the main risk. Akai's guide: a few percent of a core, well under 15% at 128 frames.
  Everything on is 7.8% at worst on John's PC, Stereo without the space engine 0.7% (F-6a). An
  older MPC (32-bit, Cortex-A17 class) is guessed at ten times slower; not measured.
- The screen is new work: Akai's knobs, sliders, XY pads and images, described in JSON. No custom
  drawing and no audio meters, so the game screen does not carry over.
- Also: 44.1 kHz only, processing in place, any block size; the host nudges parameter 0 on every
  prepare, so `macro.axis` should not be parameter 0. Beta on Akai's side: the user turns it on in
  Preferences, and a plugin crash takes the MPC down.
- Scope: the Axis, the core stereo controls, the mono check, a few presets; a lighter space engine
  if it fits.
- First step, one or two sessions: the engine and the Axis alone, CPU measured on a real MPC. Go on
  or stop on that number.

## Envelopes, from the test page 2026-12-26
Not on the page (D-191); for after John has picked.
- Starting on every beat or bar of the host, for pads that have no hits.
- An envelope that goes round again by itself, as an LFO of any shape.
- From the test page but not in the plugin (D-194): "Start from" scenes, and a button that plays a hit by hand.

## The EQ, from the test page 2026-12-27
- Its bands on the envelopes' list of knobs, and moved by presets or the Axis. In the plugin (D-197) presets, Land and Rand put it back to flat.
- Hearing one band alone while its dot is held.
- The test page's "Start from" settings.

## Chords for the grains and the shimmer, John 2027-01-01
"It would be great to be able to assign chords to the grains and shimmer, using a LCD screen dropdown
menu. Also assign a root key or auto assign as it is now." After beta 3.
- A chord menu drawn as an LCD, on the Grains page and for the shimmer on L C R, and a root beside it: Auto, or C to B.
- Auto is what there is now: nothing finds a key. Grain steps and the shimmer's interval are counted from
  whatever note is played. A set root has to know the played note first, so it needs pitch detection:
  sound for single notes, to be tried by ear on chords and full mixes.
- The grains have the 7ths (D-186); more chords there are more rows in a table. The shimmer has one interval,
  so a chord is two to four shifters at once: measure the CPU first.
- New parameter IDs (rule 4), and Auto by default, so saved projects sound as they did.
