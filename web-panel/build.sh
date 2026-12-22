#!/usr/bin/env bash
# Builds the Axis panel's engine for the web: web-panel/dist/axis-engine.wasm. Run by GitHub (.github/workflows/web-panel.yml)
# on Ubuntu 24.04, with its packaged clang 18 and WebAssembly libraries; nothing is downloaded or needed on a Windows PC.
set -euo pipefail
cd "$(dirname "$0")/.."
CXX=${CXX:-clang++-18}
OUT=web-panel/dist
mkdir -p "$OUT"
exports=()
for f in $(grep -oE '^PX_EXPORT .*\bpp_[a-z_]+' web-panel/engine/AxisPanel.cpp | grep -oE 'pp_[a-z_]+' | sort -u); do exports+=("-Wl,--export=$f"); done
"$CXX" --target=wasm32-wasi -mexec-model=reactor -std=c++17 -O3 -msimd128 -ffast-math -fno-exceptions -fno-rtti -DNDEBUG \
    -Idsp -Wl,--strip-all -Wl,-z,stack-size=1048576 "${exports[@]}" web-panel/engine/AxisPanel.cpp -o "$OUT/axis-engine.wasm"
ls -l "$OUT/axis-engine.wasm"
