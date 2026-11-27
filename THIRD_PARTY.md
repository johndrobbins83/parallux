# Third-party code and data

Every dependency, with its license and why it is here. A dependency is added in
the same commit as its entry in this file (session rule 13).

## In the build now

| What | License | Why |
| --- | --- | --- |
| JUCE 9 (9.0.5 is what Pickle Dick pins) | AGPLv3 or the JUCE licence (dual) | Plugin wrapper, VST3/CLAP/Standalone, GUI. Settled in Stage A along with this project's own license. |
| clap-juce-extensions | MIT | Builds the CLAP format from the same JUCE target. Optional: its absence never stops the VST3. |

## Expected later

| What | License | Why |
| --- | --- | --- |
| Catch2 | BSL-1.0 | Unit tests once the plain-`main()` executables outgrow themselves. |
| HRTF data set | depends on the set | The binaural stage (Phase 4). Decided in Stage A; see "Gaps closed", item 8, in the playbook. Its notice and attribution go in this file and in the About box in the same commit that adds the data. |
| libmysofa | BSD-3-Clause | Reads SOFA files, for custom HRTF import (Stage I-1). |
| Steam Audio | Apache-2.0 | Fallback HRTF and binaural rendering if the chosen data set does not hold up. |

Note on direction: Apache-2.0, BSD and MIT code can go into an AGPL project, but
not the reverse. Anything GPL-only is a reading reference, never a dependency.
