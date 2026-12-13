#!/bin/bash
# Parallux - make the Mac beta package, on a Mac (D-172). CI runs it; by hand, from the repo's root:
#
#   bash scripts/package-mac.sh [build folder, default build-mac]
#
# Takes a Release build that is already made and tested, and writes dist/Parallux-<version>-mac.zip.
# The plugins are signed ad hoc (Apple Silicon runs nothing unsigned), not with an Apple account:
# testers install with the script inside, and a public release needs docs/MAC_AU.md part B.
set -euo pipefail
cd "$(dirname "$0")/.."
build="${1:-build-mac}"
art="$build/plugin/Parallux_artefacts/Release"

version=$(sed -nE 's/^ *VERSION +([0-9]+\.[0-9]+\.[0-9]+).*/\1/p' CMakeLists.txt | head -1)
label=$(sed -nE 's/^PX_RELEASE_LABEL:STRING=(.*)$/\1/p' "$build/CMakeCache.txt")
shown="$version${label:+ $label}"
name="Parallux-${shown// /-}"
if [ -n "$(git status --porcelain --untracked-files=no)" ]; then
    echo "There are uncommitted changes. Commit them first, so the package matches a commit."; exit 1
fi
commit=$(git rev-parse --short=7 HEAD)
built=$(date "+%Y-%m-%d %H:%M")

stage="dist/$name-mac"
rm -rf "$stage" "dist/$name-mac.zip"
mkdir -p "$stage"
ditto "$art/AU/Parallux.component" "$stage/Parallux.component"
ditto "$art/VST3/Parallux.vst3" "$stage/Parallux.vst3"
ditto "$art/CLAP/Parallux.clap" "$stage/Parallux.clap"
for p in "$stage"/Parallux.*; do
    codesign --force --deep --sign - "$p"
    codesign --verify --deep --strict "$p"
    lipo "$p/Contents/MacOS/Parallux" -verify_arch arm64 x86_64
done
cp packaging/beta-mac/*.command "$stage/"
chmod +x "$stage"/*.command
sed -e "s/{VERSION}/$shown/" -e "s/{BUILT}/$built/" -e "s/{COMMIT}/$commit/" "packaging/beta-mac/Read me first.txt" > "$stage/Read me first.txt"
cp LICENSE "$stage/LICENSE.txt"
cp THIRD_PARTY.md "$stage/THIRD_PARTY.txt"

# ditto, not zip: it keeps the bundles and their signatures whole.
ditto -c -k --keepParent "$stage" "dist/$name-mac.zip"
echo "Package:  dist/$name-mac.zip"
shasum -a 256 "dist/$name-mac.zip"
