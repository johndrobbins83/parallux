#!/bin/bash
# Parallux beta - removes the plugin. Your own presets and settings are left in place.
# In Terminal: type "bash ", drag this file in, press Return.
to="$HOME/Library/Audio/Plug-Ins"
rm -rf "$to/Components/Parallux.component" "$to/VST3/Parallux.vst3" "$to/CLAP/Parallux.clap"
killall -9 AudioComponentRegistrar 2>/dev/null || true
echo "Parallux is removed."
