# Parallux demo videos: scenes, scripts and timing

Seven videos: a 60-second main film, a 15-second teaser, four 20-second shorts and a 2:30
walkthrough. Names, numbers and presets are checked against the plugin (0.9.0 beta 2).

## How the timing works

**Everything is cut to 120 BPM in 4/4, where one bar is exactly 2 seconds.** Bar 1 starts at 0:00,
bar 2 at 0:02, bar 5 at 0:08. Use a track at 120 and every time below falls on the beat. At another
tempo, follow the bar numbers and let the seconds move.

**Automate the Axis in the DAW; don't drag it by hand.** Every take is then identical, and the
character changes exactly on the downbeat. The points below use straight lines between them.

The character changes form with a flash that lasts 0.4 seconds:

| Going | The Axis passes | What you see |
|---|---|---|
| Up, Earth | +7 to +12 | The studio's ceiling holds him and cracks |
| Up, Earth | +12 | **He breaks through the ceiling** as the caped flyer (the box says Sky from +16) |
| Up, Water | +16 | The caped flyer: Sky. No studio on Water: Land is an island |
| Up | +50 | The wizard: Space |
| Up | +84 | The robed figure: Heaven |
| Down, Earth | -1 to -4 | The studio's floor cracks |
| Down, Earth | -4 | **The floor breaks** and he drops through, still himself |
| Down, Earth | -4 to -45 | He rots as he sinks, with no flash: pale, green, half a skull, then bones by -45. He heals coming back up |
| Down, Earth | about -50 | He lands on the crust and it starts to crack |
| Down, Earth | -70 | **The crust breaks** and he falls through as the devil: Underworld |
| Down, Water | about -6 | The merman: Underwater |
| Down, Water | -70 | The sea god: Deep Sea |

Write -71 for the crust, +13 for the ceiling and -5 for the floor, so they can't land a hair short. To
break one again, go back far enough for it to close: above -68 for the crust, below +10 for the ceiling,
above -2 for the floor.

## Set-up for every video

1. **Preset Init (Land)**, Keep Level on, the text box under the screen open (it names the place, and
   the numbers above are for the open box). **Reduce Motion off**, or there is no flash and no fall.
2. Window Size 200% on a 4K screen (2480 x 1640), 150% on a 1440p one, 125% on a 1080p one. Record the
   screen at 60 frames a second, with the mouse pointer hidden or out of the frame.
3. **Export the sound from the DAW** and lay it under the picture. Don't use the recorder's sound.
4. Flip Earth/Water only while the Axis is at 0, where nothing below is heard. The picture at Land jumps
   between the studio (Earth) and the island (Water). For a rise that breaks the ceiling, be on Earth.
5. Don't turn up the processed parts to flatter them. Set one level for the whole video.
6. Use music you own. A pad or chord loop with a vocal shows the most; plain drums show the least.
7. Put **"Headphones on"** on screen for the first 2 seconds. A phone speaker hides most of the width.
8. Turn the music down about 6 dB under the voice, and back up for every move of the Axis.
9. **Vertical versions (1080 x 1920):** the game screen across the top, a close crop of the Axis below
   it, captions between the two. Keep text out of the top 250 and bottom 350 pixels, where apps put
   their own buttons.

**End card, every video:** the wordmark (`website/logo/parallux-wordmark.svg`), "As Above, So Below",
"Buff Terrier Audio", and one line:
- before launch: **Coming soon to Windows and Mac** + the sign-up address
- from launch: **Out now for Windows and Mac** + the product page

---

## 1. Main film: "One control" (1:00, landscape)

For the product page, YouTube and meetings.

**Axis automation**

| Time | Bar.beat | Axis | |
|---|---|---|---|
| 0:00 | 1.1 | 0 | Land |
| 0:07 | 4.3 | 0 | starts to rise |
| 0:08 | 5.1 | +13 | **breaks the ceiling**: flyer |
| 0:10 | 6.1 | +50 | wizard |
| 0:12 | 7.1 | +84 | Heaven |
| 0:13 | 7.3 | +100 | hold |
| 0:18 | 10.1 | +100 | starts back |
| 0:20 | 11.1 | 0 | Land |
| 0:22 | 12.1 | 0 | starts down |
| 0:23 | 12.3 | -5 | **breaks the floor** |
| 0:26 | 14.1 | -50 | bones, on the crust |
| 0:28 | 15.1 | -71 | **breaks** |
| 0:29 | 15.3 | -100 | hold |
| 0:34 | 18.1 | -100 | starts back |
| 0:36 | 19.1 | 0 | Land. Switch to Water |
| 0:38 | 20.1 | 0 | starts down |
| 0:42 | 22.1 | -71 | sea god |
| 0:43 | 22.3 | -100 | hold |
| 0:46 | 24.1 | -100 | cut away. Axis to 0, then switch to Earth |
| 0:51 | 26.3 | 0 | starts to rise |
| 0:52 | 27.1 | +13 | **breaks the ceiling**: flyer |
| 0:54 | 28.1 | +50 | wizard |
| 0:56 | 29.1 | +84 | Heaven, cut to the end card |

**Scenes and voice**

| Time | Picture | Voice | On screen |
|---|---|---|---|
| 0:00-0:04 | The whole plugin at Land, then a slow push in on the character in the studio | "This is your sound. Untouched." | Headphones on |
| 0:04-0:07 | Close on the Axis | "This is the Axis. Push it up." | |
| 0:07-0:13 | The game screen fills the frame: the ceiling cracks, then through it on 0:08; wizard, Heaven on the downbeats | (music only) | SKY, SPACE, HEAVEN as each arrives |
| 0:13-0:18 | Hold at Heaven, the whole plugin | "It gets wider, farther and brighter, all the way to Heaven." | |
| 0:18-0:22 | Down through the clouds and the roof to Land | "Back to Land, and it's your sound again." | LAND |
| 0:22-0:26 | Through the floor on 0:23, rotting to bones on the way down | "Pull it down, and it sinks underground." | UNDERGROUND |
| 0:26-0:30 | The crust cracks, glows, breaks on 0:28 | (music only: let the hit land) | |
| 0:30-0:34 | The devil in the lava | "Break through, and you're in the Underworld." | UNDERWORLD |
| 0:34-0:38 | Back up to Land, healing as he rises; close on the switch as it goes to Water, the whole plugin as the studio becomes the island | "Or flip one switch, and it's water." | |
| 0:38-0:43 | Merman, jellyfish, sea god on 0:42 | (music only) | UNDERWATER |
| 0:43-0:46 | Hold on the sea floor | "Down to the Deep Sea." | DEEP SEA |
| 0:46-0:51 | Cut: the preset menu scrolling (0:46), then ADVANCED opening (0:48) | "Start from forty-four presets, or open up every control." | 44 presets |
| 0:51-0:56 | The rise again, full frame, through the ceiling on 0:52 | (music only) | |
| 0:56-1:00 | End card | "Parallux. As above, so below." | End card |

Record 0:46-0:51 as a separate take. Let the music ring out under the end card.

---

## 2. Teaser: "One slider" (0:15, vertical, no voice)

| Time | Bar.beat | Axis | Picture | On screen |
|---|---|---|---|---|
| 0:00 | 1.1 | 0 | The character in the studio, the Axis below | One slider. |
| 0:01 | 1.3 | 0 | starts to rise | |
| 0:02 | 2.1 | +13 | **through the ceiling**: flyer | SKY |
| 0:04 | 3.1 | +50 | wizard | SPACE |
| 0:06 | 4.1 | +84 | Heaven | HEAVEN |
| 0:07 | 4.3 | +100 | hold | |
| 0:08 | 5.1 | +100 | the drop starts | Now pull it down. |
| 0:09 | 5.3 | -50 | through the floor, hits the crust as bones | |
| 0:10 | 6.1 | -71 | **breaks through** | UNDERWORLD |
| 0:10.5 | 6.2 | -100 | hold in the lava | |
| 0:12 | 7.1 | | End card to 0:15 | End card |

Choose music whose drop is on bar 6, so the beat and the crust break together.

---

## 3. Shorts (0:20 each, vertical)

In A to C, load the preset and automate **Dry/Wet**: 0% is the original, 100% the preset. The change is
then exactly on the bar. Where there are several presets, record the whole clip once with each and cut
between the takes on the downbeat, with a 10 ms fade at each cut.

### A. Mono to stereo

Source: a mono vocal, guitar or synth. Preset: **Studio: Mono to Stereo**.

| Time | Picture | Voice | On screen |
|---|---|---|---|
| 0:00-0:04 | The plugin, Dry/Wet at 0% | "This was recorded in mono." | MONO |
| 0:04-0:10 | Dry/Wet jumps to 100% on 0:04; the correlation meter moves off +1 | "One preset, and it has real width." | STEREO |
| 0:10-0:15 | Press and hold the CORRELATION meter from 0:10 to 0:14 | "Hold the meter to check it in mono. It's still all there." | HOLD: MONO |
| 0:15-0:17 | Let go: the width is back | (music only) | |
| 0:17-0:20 | End card | (none) | End card |

### B. One vocal, three places

Source: a dry vocal.

| Time | Preset | Voice | On screen |
|---|---|---|---|
| 0:00-0:04 | Dry/Wet 0% | (the vocal alone) | One vocal. Three places. |
| 0:04-0:08 | Above: Space for Vocals | (the vocal alone) | SPACE: the room opens between the words |
| 0:08-0:12 | Above: Heaven for Vocals | (the vocal alone) | HEAVEN: a choir of shimmer behind it |
| 0:12-0:16 | Below: Underwater for Vocals | (the vocal alone) | UNDERWATER: submerged, still clear |
| 0:16-0:20 | End card | (the tail rings out) | End card |

No speaking over a vocal. Pick a line with gaps in it: Space and Heaven for Vocals swell in the gaps.

### C. One drum loop, three places

Source: a dry drum loop.

| Time | Preset | Voice | On screen |
|---|---|---|---|
| 0:00-0:04 | Dry/Wet 0% | (the drums alone) | One drum loop. |
| 0:04-0:08 | Above: Heaven for Drums | (the drums alone) | HEAVEN: wide and high |
| 0:08-0:12 | Above: Heaven for Drums, Tight | (the drums alone) | TIGHT: the room ducks on every hit |
| 0:12-0:16 | Below: Basement Rave | (the drums alone) | BASEMENT RAVE: through the floor |
| 0:16-0:20 | End card | (the tail rings out) | End card |

### D. The party downstairs

A build and a drop made with the Axis alone. Source: a full track with its drop on bar 5. Preset:
Init (Land), Subterranean on Earth.

| Time | Bar.beat | Axis | Picture | On screen |
|---|---|---|---|---|
| 0:00 | 1.1 | -60 | Bones on the cracking crust, the track muffled | POV: the party is upstairs |
| 0:06 | 4.1 | -60 | Starts to rise, healing | Open the door... |
| 0:07.5 | 4.4 | -35 | Nearly there | |
| 0:08 | 5.1 | 0 | **Land, on the drop:** himself again in the studio, the track in full | (nothing: let it hit) |
| 0:14 | 8.1 | 0 | The whole plugin | One slider did that. |
| 0:16 | 9.1 | | End card to 0:20 | End card |

---

## 4. Walkthrough (2:30, landscape)

For YouTube and the product page. Record the picture in sections, and the voice in one sitting.

| Time | Picture | Voice |
|---|---|---|
| 0:00-0:08 | The whole plugin at Land, music playing | "This is Parallux. It puts a sound somewhere else, and it starts with one control: the Axis." |
| 0:08-0:14 | Close on the Axis at 0 | "In the middle is Land. Here, your sound passes through untouched." |
| 0:14-0:22 | Rise: 0 at 0:15, +13 at 0:16 (through the ceiling), +50 at 0:18, +84 at 0:20, +100 at 0:21 | (music only) |
| 0:22-0:30 | Hold at Heaven, then back to Land by 0:30 | "Going up, it gets wider, farther and brighter: Sky, then Space, then Heaven." |
| 0:30-0:38 | Down on Earth: 0 at 0:30, -5 at 0:31 (through the floor), -50 at 0:34, -71 at 0:36, -100 at 0:37 | "Going down, it gets muffled and heavy, as if it's underground." |
| 0:38-0:44 | Hold in the Underworld, back to Land by 0:44 | "At the bottom you break through, into the Underworld." |
| 0:44-0:50 | Close on Subterranean going from Earth to Water | "This switch swaps the earth for water." |
| 0:50-0:58 | 0 at 0:50, -71 at 0:54, -100 at 0:55, hold; cut back to Land at 0:58 | "Now it goes Underwater, and down to the Deep Sea." |
| 0:58-1:06 | Axis at +50. The D-pad: WIDE twice, then FAR twice | "The pad makes it wider or narrower, and moves it nearer or farther." |
| 1:06-1:14 | Turn SHIMMER · TEXTURE up to 50% | "Shimmer adds a wide, climbing glow on top." |
| 1:14-1:22 | Turn GRAINS up to 50% | "Grains break the sound into a cloud." |
| 1:22-1:28 | Turn BRIGHTNESS up, then back to 0 | "And Brightness lifts or darkens the top." |
| 1:28-1:34 | Press LAND: everything goes back | "Lost? Press Land, and you're back where you started." |
| 1:34-1:44 | Preset Studio: Wide Mix. Hold the CORRELATION meter from 1:38 to 1:42 | "Width is no use if it vanishes in mono. Hold this meter to hear your mix in mono, and check." |
| 1:44-1:54 | Open the preset menu; step through Studio, Above and Below | "There are forty-four presets. Studio is for mixing, Above is for space, and Below is for the depths." |
| 1:54-2:02 | Double-click A, change something, double-click B, then click A and B | "Double-click A or B to save a setting. Click to bring it back." |
| 2:02-2:16 | Press ADVANCED; show Field, Room, Grains and Meters, 3 seconds each | "When you want more, Advanced opens everything: three bands, two rooms, echoes, grains, envelopes, and meters that show what mono will cost you." |
| 2:16-2:24 | Close the drawer, Subterranean on Earth; rise from Land to Heaven, +84 at 2:22 | "It adds no latency, and every control can be automated." |
| 2:24-2:30 | End card | "Parallux, from Buff Terrier Audio. As above, so below." |

---

## What is safe to say

True, and can go in any caption:
- At Land, with everything at its default, the sound passes through bit for bit.
- Zero latency. 44 presets. Over 150 parameters, all automatable.
- Windows 10 and 11; macOS 11 or later, Apple Silicon and Intel.
- VST3 and CLAP, plus Audio Unit on the Mac.
- The width controls work on the sides only, so folding to mono keeps the original's level.

Avoid:
- **"Everything is mono safe."** That is the width controls. Shimmer, grains and rooms lose some of
  themselves in mono, as any such effect does. Use the Studio presets for mono shots.
- **"Works in every DAW."** It is built and tested in FL Studio. Name another host once its row in
  `docs/HOST_MATRIX.md` is filled in.
- **"Hell"** for the bottom of the Axis. The plugin says Underworld.
- **A price or a date** in the picture. Put them in the post's text, where they can be changed.

## Order to make them

The teaser first: it is one take, and it tests the recording set-up. Then the main film, whose takes
also cover most of the walkthrough. Then the shorts, one a week.
