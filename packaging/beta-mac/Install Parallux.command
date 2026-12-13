#!/bin/bash
# Parallux beta - installs the plugin for this user: Audio Unit, VST3 and CLAP.
# In Terminal: type "bash ", drag this file in, press Return. No password is needed.
here="$(cd "$(dirname "$0")" && pwd)"
to="$HOME/Library/Audio/Plug-Ins"

for p in Parallux.component Parallux.vst3 Parallux.clap; do
    if [ ! -d "$here/$p" ]; then
        echo "$p is not beside this file. Unzip the whole download first, then run this again."
        exit 1
    fi
done

put() {  # the bundle, the folder it goes in
    mkdir -p "$to/$2" && rm -rf "$to/$2/$1" && ditto "$here/$1" "$to/$2/$1" || {
        echo "Could not copy $1 into $to/$2. Nothing else was changed; please tell us what it says above."
        exit 1
    }
    # The mark macOS puts on downloads, off these three only: the beta is not yet registered with Apple.
    xattr -dr com.apple.quarantine "$to/$2/$1" 2>/dev/null || true
}
put Parallux.component Components
put Parallux.vst3 VST3
put Parallux.clap CLAP

# So macOS looks for Audio Units again, and Logic sees this one.
killall -9 AudioComponentRegistrar 2>/dev/null || true

echo
echo "Parallux is installed in $to"
echo "Ableton Live: Settings, Plug-Ins, turn on Use VST3 Plug-In System Folders, then Rescan."
echo "Logic: Audio FX, Audio Units, Buff Terrier Audio, Parallux."
