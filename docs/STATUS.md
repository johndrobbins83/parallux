# Status

Stage: B - workshop and repo setup
Step: 6 of 6 (blank plugin), partly done
Last session: 2026-11-19 - repo skeleton, chain interface, render tool with null,
  mono-sum and correlation measurements, null test, JUCE wrapper written
Next step: build the plugin with .\scripts\setup-plugin.ps1, load it in FL,
  confirm it passes audio and reopens with its state. Then Stage A's decision list.
Also ready now: web-proto/width.html, the Phase 1 ear prototype. Open it in a
  browser, drop in a mono vocal or synth, and settle the width and decorrelation
  ranges before any C++ is written (Stage E, step 2).
Waiting on John: the Stage A answers in DECISIONS.md; test audio into test-audio/
Known issues: the JUCE wrapper (plugin/) was written in a cloud session with no
  JUCE present, so it has never been compiled. Expect a small number of compile
  fixes on the first local build; that is the first job, not a surprise.
Null test: passing (-1000 dBFS, chain is a pass-through)
Mono-sum deltas: n/a - no module exists yet
Correlation on mono input: n/a
Plan export read: 2026-11-19 (docs/plan/01-build-playbook.md, exported from the doc)
Sessions used: 1 of about 40
