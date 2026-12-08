# Parallux: specifications

| | |
|---|---|
| Developer | Buff Terrier Audio |
| Version | 0.1.0, before release |
| Platform | Windows 10 and 11, 64-bit |
| Plugin formats | VST3, CLAP |
| Hosts | Any VST3 or CLAP host. Built and tested in FL Studio. |
| Channels | Mono or stereo in, stereo out |
| Extra outputs | OUT 2 and OUT 3 carry the left and right halves of the field; Field Select does the same on the main output for hosts that do not route an effect's extra outputs (FL Studio) |
| Sample rates | 44.1 to 192 kHz |
| Latency | Zero |
| Bypass | At Land (Axis 0), with every control at its default, the output equals the input bit for bit |
| Bands | Three (low, mid, high), crossovers adjustable |
| Width modes | Classic, 180, Ultra (width from a mono source) |
| Mono safety | Width on the sides only, so the mono fold keeps the original's level; bass mono (Axis-driven at 120 Hz, or by hand up to 300 Hz); correlation guard Off, Soft or Hard |
| Metering | Correlation meter (hold to hear the mono fold), goniometer, measured width per band, mono loss in dB, a guard light |
| Effects inside | Two-room space engine, ping-pong delay, shimmer, granular cloud, texture bed, envelopes, transient shaper, ducker, Brightness shelf, Underground and Underwater stages |
| Presets | 38 factory presets (Studio, Above, Below); your own saved to Documents, Parallux, Presets |
| Parameters | Over 150, all automatable |
| Window | 1240 x 820 at 100%, resizable from 75% to 200% |
| Accessibility | Full keyboard control, screen-reader support, High Contrast, Reduce Motion, hover descriptions |
| Not in this version | macOS / AU, AAX (Pro Tools), binaural headphone mode |
