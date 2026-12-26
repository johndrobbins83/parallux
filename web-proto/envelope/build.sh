#!/usr/bin/env bash
# The envelope test page's engine for the web, as web-panel/build.sh makes the Axis panel's. Run by GitHub.
set -euo pipefail
cd "$(dirname "$0")/../.."
exports=()
for f in $(grep -oE '^PX_EXPORT [a-z* ]+ev_[a-z_]+' web-proto/envelope/engine.cpp | grep -oE 'ev_[a-z_]+$' | sort -u); do exports+=("-Wl,--export=$f"); done
"${CXX:-clang++-18}" --target=wasm32-wasi -mexec-model=reactor -std=c++17 -O3 -msimd128 -ffast-math -fno-exceptions -fno-rtti -DNDEBUG \
    -Idsp -Wl,--strip-all -Wl,-z,stack-size=1048576 "${exports[@]}" web-proto/envelope/engine.cpp -o web-proto/envelope/envelope.wasm
ls -l web-proto/envelope/envelope.wasm
