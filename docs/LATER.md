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
- The granular cloud into the room (the plan's "feeds the wet buses"), as well as beside it (D-90).
- The Axis bringing the cloud in above +60 with the shimmer, as the plan has it: it changes
  Heaven, so John hears it first (D-90).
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

## The two lower levels: Deep Sea and Hell
John, 2026-12-04, two screenshots of the Below page, "for the 2 lower levels" (with his note
above: a Deep Sea frame, and the skeleton going down to Hell). Not built: which settings a new
place at the bottom of the Axis starts from is a step of its own. Amount 0 in both, so the Axis
is the whole Amount. Every other control as in both unless said.
- Deep Sea, Underwater, Axis -76.6: Press +24.0%, Drive +54.4%, Edge 100%, Tone 0, Cutoff
  +0.44 oct, Slope place's own, Resonance +100%, Narrow +85.6%, Breathe +67.2% at +0.59 oct,
  Weight +12.0 dB at 0 oct, Ring 0% at 0 oct, Soften +27.2%, Leak +48.8%, Warble +73.6% at
  +1.91 oct, Smear 100%, Room +100%, Wide 100%, Drift 100% at +1.46 oct, Chorus 100% at
  +1.40 oct, Vastness 100%, Vast Length +1.20 oct.
- Hell, Underground, Axis -73.0: as Deep Sea but Press 0%, Breathe Speed 0 oct, Soften 0%,
  Leak 0%, Room -50.4%, Chorus Speed 0 oct, Vastness +49.6%.
