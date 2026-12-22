# The website's Axis panel

Parallux's Axis to play in a web page: the plugin's own sound code, built as WebAssembly, on five dry loops, with the pixel world following. The Axis, Earth or Water, Land and Random, and nothing else. Why it's built this way: `docs/DECISIONS.md`, D-189.

## Put it on the website

Everything the page needs is in `web-panel/dist/` (1.7 MB; a visitor loads about 0.2 MB as they reach it, then 0.5 MB on the first Play and 0.25 MB for each other loop).

1. Copy the whole `dist` folder into the website as `public/axis-panel/`. `index.html` in it is only a try-out page: leave it out.
2. In the page: `<script type="module" src="/axis-panel/axis-panel.js" is:inline></script>` once, and `<axis-panel clips="/audio/parallux/"></axis-panel>` where it goes.

`clips` is where recordings of each loop at each place are (`vocal-heaven.mp3`, `vocal-dry.mp3` ...). They play instead when a device can't keep up (over 80% of its time for two seconds running), or has no AudioWorklet. `<axis-panel recorded>` plays them always, to check them.

The panel needs `https://` or `localhost`: opening the file from a folder won't work. Its font is the site's to set: `--axis-font`.

## Change or add loops

An MP3 in `web-panel/loops/`, and a line in `src/loops.json`: its name, length in seconds, beats, and how much to turn it up or down before Parallux (`gainDb`). The MP3 holds the loop with 0.3 s of its own end before it and 0.3 s of its own start after it. The panel takes one loop's length from inside, so whatever silence an MP3 adds at the front, it repeats without a gap.

## Build it

1. **The engine** (`axis-engine.wasm`) is built by GitHub when `web-panel/` or `dsp/` changes, or by hand; nothing extra is installed on the Windows PC. There it's held against the native build at every place. `[skip ci]` in a commit skips it too, so run it by hand then:

   ```
   gh workflow run web-panel.yml
   gh run list --workflow web-panel.yml -L 1
   gh run download <the run's number> -n axis-engine -D web-panel/dist
   ```

2. **Put it together**, from Git Bash: `bash web-panel/pack.sh`

Do both again when the sound or the art changes. Two things are copies and have to be kept in step by hand: the plugin's starting settings (`opened()` in `engine/AxisPanel.cpp`) and the world's drawing (`src/world.js`, from `web-proto/studio.html`).
