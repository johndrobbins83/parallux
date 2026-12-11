# Zone art and motion - mock-up

Generated art, not the shipping set. It exists to agree the look, the palette,
the character progression and the motion before anyone paints the real column.

**Open `zones-preview.html` first.** Everything below is drawn there, live, on a
canvas - the Axis scrolls the world, the mode button swaps what is under the
ground line, and Auto sweeps it end to end.

| File | What it is |
| --- | --- |
| `zones-preview.html` | The motion study. One self-contained page, no assets to load. |
| `motion_check.png` | Nine frames across the whole Axis, for checking placement without a browser |
| `figure_check.png` | Each figure on its own zone: the silhouette check from Stage C |
| `char_sheet.png` | All six character states side by side |
| `zone_<name>_x1.png` | Eight zones at 1x, 160 x 104 each |
| `char_<stage>_x1.png` | Character states; `sky`/`sky2` are the two cape frames |
| `npc_<kind>_<n>.png` | NPC frames: fish, shark, bird, ufo, sat, angel, splash |
| `column_earth_x1.png` | heaven - space - sky - land - underground - hell |
| `column_water_x1.png` | heaven - space - sky - island - underwater - deep sea |
| `zone_hell_x1.png`, `zone_deep_sea_x1.png` | The two lower levels (D-99, D-100), which replace deep rock and the deep at the foot of the columns |
| `char_hell_x1.png` | The little devil the skeleton turns into in Hell |
| `char_deepsea_x1.png`, `char_deepsea2_x1.png` | The sea god the merman turns into in the Deep Sea (D-112), 28 x 35: on green legs, his wings up and down (D-155) |
| `depths_check.png` | Hell with the devil and Deep Sea with the sea god, at 4x |
| `depths.js` | Their generator, in Node (no Python on this machine): `node depths.js` redraws them, puts them in both columns and rebuilds the preview from `preview_tpl.html` |
| `sky_flap.gif` | The cape flap on its own, for checking the timing |
| `pal.py` `draw.py` `zones.py` `chars.py` `npcs.py` | The generators |
| `build_preview.py` | Re-embeds the PNGs into the preview after a regenerate |

Regenerate: edit a colour in `pal.py` or a sprite in `chars.py`, re-run the
generators, then `python build_preview.py`; then `node depths.js`, which puts
Hell and Deep Sea back at the foot of the columns and rebuilds the preview.
(`zone_underground_deep_x1.png` and `zone_underwater_deep_x1.png` are the old
bottom tiles, kept for reference.)

## The motion

- **Take-off.** Above the ground line his arms go wide and celestial fire grows
  around him with the Axis - about 30 flame pixels at the bottom of the travel,
  200 at the top, re-scattered every few frames so it flickers rather than
  pulses.
- **Pushed under.** Below the ground line he is driven down a shaft and the hole
  follows him, lip crumbs and all. His depth tracks the Axis, so the scroll and
  the fall are the same gesture.
- **At 0 he stands on the surface**: the grass, or the island's sand. Going up he
  lifts off over the first steps; going down he is pushed into the hole, or hops
  off the island into the sea. His feet never jump (John, 2026-12-05).
- **The splash.** Crossing the surface in water mode fires a three-frame splash
  at the waterline.
- **He changes at the ground line**, not at a zone boundary: under the soil he
  is bones, under the water he is a merman.
- **The bottom.** From -70, where Hell and Deep Sea come into the sound (D-99),
  the window's centre is in the bottom tile; at -100 it is at its foot. In Hell
  the skeleton turns into a little devil and embers rise off the lava lake; in
  Deep Sea the merman sinks off the shelf edge into the dark, among a few cold
  lights, and turns into a tentacled sea god.
- **NPCs.** Birds in the sky, UFOs and satellites in space, angels in heaven,
  fish at both water depths and a shark that passes every few seconds.
- **The cape** is two frames at about six a second, and only animates in the sky.

## What is deliberate

- **One palette across every zone** (`pal.py`), so the column reads as one world.
- **Dithering instead of gradients**, with long dithered seams between colour
  stops. That is what makes the zones fold into each other.
- **The ground line is the anchor.** Land's grass line, the island's waterline
  and underground's soil line all sit at the same place, so the mode swap shifts
  nothing.
- **The Axis mapping is piecewise**, not linear: 0 stands him on the ground line,
  +100 is the top of heaven, -100 is the bottom of the deep. Linear across six
  tiles left him still standing in the field at -70.
- **Heaven has a colonnade** - two fluted columns, capitals, a gold arch and a
  stone floor - after the reference John sent.

## What is not final

- 160 x 104 per zone is mock-up resolution. Stage C authors the real column at
  1800 x 5600 (2x), ground line at y = 2800.
- No parallax layers yet: one flat image per zone, where the spec wants base,
  mid and fore.
- The NPCs are placed by a seeded random rather than composed. Real ones should
  avoid the figure box and the meters.
- Every effect here is cheap by construction, but none of it has been measured
  against the 2% UI budget. That happens when it is real code in the plugin.
