# Parallux website packet

Everything for the Parallux product page, ready to upload.

| What | Where |
|---|---|
| Taglines, descriptions (one line, short, long), the feature list, captions | `copy.md` |
| Specifications table | `specs.md` |
| All 44 factory presets with their descriptions | `presets.md`, and `presets.csv` for a site that imports tables |
| Screenshots, 2480 x 1640 (the window at 200%) | `screenshots/` |
| Logo | `logo/` |

## Logo files

| File | Use |
|---|---|
| `parallux-wordmark.svg` | The wordmark as on the plugin, with its gradient and depth. Use this on dark backgrounds. |
| `parallux-wordmark-flat.svg` | One flat colour, for small sizes, light backgrounds or print. |
| `parallux-wordmark-2000.png` | The wordmark as a 2000 x 601 PNG with a transparent background. |
| `parallux-icon.svg`, `parallux-icon-small.svg` | The square mark; the small one is simplified for 32 px and under. |
| `parallux-icon-16.png` to `parallux-icon-256.png` | The mark as PNGs, for favicons and app icons. |
| `parallux-social.png` | 1200 x 630, for link previews (Open Graph and Twitter cards). |

The SVGs are pure shapes with no fonts, so they look the same everywhere.

## Screenshots

Taken from the real plugin, playing a made-up chord, by `test_plugin --shots website/screenshots`.
Run that again after the interface changes and every picture is redone the same way. The captions
are in `copy.md`. Last redone 2026-12-21 for beta 2: the recording studio at Land, the zombie on
the way down (the rabbit is gone), the Grains page with Soften, Octave and the 7th chords, and
Scoop on the Below page. `front-ceiling.png`, `front-zombie.png` and `front-crust.png` show
details close up. The CPU figures in `copy.md` and `specs.md` were measured again the same day.

`screenshots/in-fl-studio/` has Parallux open in FL Studio 2025, captured from the screen
(2026-12-11, beta 1: the field and the Land screen in them are from before the studio; retake
them with beta 2), for a "here it is in a DAW" picture: the whole screen, the plugin window with FL's
title bar, and the panel alone. The FL user name and the update notice are painted out. These are
not redone by the command above: open Parallux in FL and capture again.

Price and release date are TBA, and the audio examples come separately (see "Availability" at the
end of `copy.md`).
