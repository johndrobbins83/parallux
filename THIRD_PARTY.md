# Third-party code and data

Every dependency, with its license and why it is here. A dependency is added in
the same commit as its entry in this file (session rule 13).

## In the build now

| What | License | Why |
| --- | --- | --- |
| JUCE 9 (submodule pinned at 9.0.6) | AGPLv3 or the JUCE licence (dual) | Plugin wrapper, VST3/CLAP/Standalone, GUI. Settled in Stage A along with this project's own license. |
| clap-juce-extensions | MIT | Builds the CLAP format from the same JUCE target. Optional: its absence never stops the VST3. |

## Design files (in design/fonts; ships in the plugin from Stage F)

| What | License | Why |
| --- | --- | --- |
| Archivo Black (The Archivo Black Project Authors) | SIL OFL 1.1 | The letters of the wordmark (design/logo), turned into outlines. The logo files are artwork made with the font, which the OFL allows freely; the font file itself stays in design/fonts with its OFL.txt and does not ship. |
| opentype.js 1.3.4 (Frederik De Bleser) | MIT | Design tool only: design/logo/make_wordmark.js reads the font to make the outlines. Installed by npm, never committed or shipped. |
| IBM Plex Sans (IBM Corp., Reserved Font Name "Plex") | SIL OFL 1.1 | The plugin's font, chosen in Stage C. The Medium, SemiBold and Bold files are built into the plugin (plugin/resources) with IBMPlexSans-OFL.txt beside them in the binary, so the licence travels with it. A modified version, such as a subset, must not keep the name Plex. |

OFL fonts can be bundled with any software, AGPL or commercial; the one rule is that the
font is not sold on its own and its licence ships with it.

## CI tools (downloaded by GitHub Actions, never linked or shipped)

| What | License | Why |
| --- | --- | --- |
| pluginval (Tracktion), latest release | GPL-3.0 | Validates the built VST3 at strictness 10 on every push. Runs as a separate program against the plugin, so its license does not reach Parallux. |
| LLVM / Clang 20 or newer, from the runner's Ubuntu packages | Apache-2.0 with LLVM exception | Compiler for the ASan, TSan and RealtimeSanitizer jobs. |

## Expected later

| What | License | Why |
| --- | --- | --- |
| Catch2 | BSL-1.0 | Unit tests once the plain-`main()` executables outgrow themselves. |
| HRTF data set | depends on the set | The binaural stage (Phase 4). Decided in Stage A; see "Gaps closed", item 8, in the playbook. Its notice and attribution go in this file and in the About box in the same commit that adds the data. |
| libmysofa | BSD-3-Clause | Reads SOFA files, for custom HRTF import (Stage I-1). |
| Steam Audio | Apache-2.0 | Fallback HRTF and binaural rendering if the chosen data set does not hold up. |

Note on direction: Apache-2.0, BSD and MIT code can go into an AGPL project, but
not the reverse. Anything GPL-only is a reading reference, never a dependency.
