#!/usr/bin/env bash
# Puts the whole panel together in web-panel/dist, ready to copy to the website (README.md). The engine (axis-engine.wasm)
# must be there already.
set -euo pipefail
cd "$(dirname "$0")"
[ -f dist/axis-engine.wasm ] || { echo "Missing web-panel/dist/axis-engine.wasm: see README.md"; exit 1; }
mkdir -p dist/loops
cp src/* dist/
cp loops/*.mp3 dist/loops/
# The plugin's own pictures, in one file
node -e '
  const fs = require("fs"), dir = "../plugin/resources/world/", art = {};
  for (const f of fs.readdirSync(dir).sort()) if (f.endsWith(".png") && !f.startsWith("npc_splash")) art[f.replace(/(_x1)?\.png$/, "")] = "data:image/png;base64," + fs.readFileSync(dir + f).toString("base64");
  fs.writeFileSync("dist/world-art.json", JSON.stringify(art));'
du -sh dist
