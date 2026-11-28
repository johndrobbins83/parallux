# Parallux - session rules

Read `docs/STATUS.md`, `docs/DECISIONS.md` and the relevant sections of
`docs/plan/` before writing any code. These rules come from the build playbook's
"Session rules and file templates"; the playbook is the long form.

1. Read STATUS, DECISIONS and the relevant plan sections before writing any code.
2. One stage step or one module step per session. Finish with tests passing,
   `STATUS.md` updated, a commit and a push, and a short list of what John should
   listen for on monitors, on headphones and in mono.
3. DSP core: C++17, float, no JUCE or OS calls; nothing in `process()` allocates
   memory, takes a lock or touches a file. Every module implements the shared
   interface in `dsp/chain.h`.
4. Never rename or remove a parameter ID once any build has been shared; add new
   IDs instead.
5. Every change that affects sound must pass the standard set, and the mono-sum
   and correlation numbers must not get worse than the ones recorded in
   `STATUS.md` for that module without John's explicit say-so. Never loosen a
   test threshold to make it pass.
6. The guard stage is never bypassed to make a module sound better, and no module
   may rely on the guard to stay bounded. Each has to be safe on its own.
7. The plugin nulls at `macro.axis` 0 with every trim at its default. Any change
   that breaks the null test is a bug, however good it sounds.
8. The Subterranean stage is subtractive, with one exception: `below.drive`, the
   mono saturation behind Underground's slightly broken quality. It is
   gain-compensated, so turning it up must not read as louder. Nothing else in
   the below chain adds makeup gain, saturation or excitement to flatter the
   result. Level matching for an A/B belongs in the render tool, not in the
   audio path.
9. The Axis is one continuous control, not two effects with a switch. Any change
   to one direction's curve is checked by sweeping the whole range, end to end,
   and the null at the centre is tested automatically.
10. Latency: everything is zero-latency except the binaural renderer, which
    reports its latency honestly and keeps the dry path aligned with it.
11. If the code has to differ from the playbook's "Modules at a glance", update
    `docs/plan/` and record why in `DECISIONS.md`.
12. Ask John only for items in "What you provide" and for listening decisions;
    make other calls yourself and note them.
13. Third-party code only under MIT, BSD, Apache-2.0 or another license
    compatible with the one chosen in Stage A, with its notice added to
    `THIRD_PARTY.md` in the same commit. HRTF data carries its own attribution
    conditions; read them before using a set.
14. Work only inside this folder. Never force-push, rewrite pushed history, or use
    `--dangerously-skip-permissions`.
15. New ideas go in `docs/LATER.md`, not into the current step.
16. Note in `STATUS.md` the date of the `docs/plan/` export you read. If John says
    the doc changed since, ask for a fresh export before building on it.
17. Every new UI control gets an accessibility handler and its one-line
    description in the same commit.
18. Keep each session to one sub-step and commit after each, so a usage limit
    never strands work.

## Build commands

```
.\scripts\test-core.ps1        # DSP tests + render null test. Seconds. Use this.
.\scripts\setup-plugin.ps1     # one-time: fetch JUCE, build the VST3
cmake --build build --config Release    # after setup, for plugin changes
```

## Conventions

- CMake options are prefixed `PX_`. The DSP target is `px_dsp`, namespace `px`.
- Tests are plain executables with their own `main()`, registered with ctest by
  adding the name to the `foreach` in `dsp/tests/CMakeLists.txt`.
- The render tool links `px_dsp` and nothing else, so a bad render is always the
  DSP's fault and never the wrapper's.
