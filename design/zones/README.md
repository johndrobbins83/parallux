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
| `column_earth_x1.png` | heaven - space - sky - land - underground - deep rock |
| `column_water_x1.png` | heaven - space - sky - island - underwater - the deep |
| `sky_flap.gif` | The cape flap on its own, for checking the timing |
| `pal.py` `draw.py` `zones.py` `chars.py` `npcs.py` | The generators |
| `build_preview.py` | Re-embeds the PNGs into the preview after a regenerate |

Regenerate: edit a colour in `pal.py` or a sprite in `chars.py`, re-run the
generators, then `python build_preview.py`.

## The motion

- **Take-off.** Above the ground line his arms go wide and celestial fire grows
  around him with the Axis - about 30 flame pixels at the bottom of the travel,
  200 at the top, re-scattered every few frames so it flickers rather than
  pulses.
- **Pushed under.** Below the ground line he is driven down a shaft and the hole
  follows him, lip crumbs and all. His depth tracks the Axis, so the scroll and
  the fall are the same gesture.
- **The splash.** Crossing the surface in water mode fires a three-frame splash
  at the waterline.
- **He changes at the ground line**, not at a zone boundary: under the soil he
  is bones, under the water he is a merman.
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
