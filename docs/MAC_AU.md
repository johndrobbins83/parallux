# Building the Audio Unit on a Mac

For Logic Pro, GarageBand and other Mac hosts. No Mac is needed to make the testers' zip (D-172):
GitHub builds it, tests it and packages it. Either push a commit with `[mac]` in its message, or on
github.com open the repo's **Actions > CI > Run workflow**. When the job "Plugin (macOS) + AU +
pluginval" is green, open that run and download **Parallux-macos** at the bottom (signed in to
GitHub). Inside is `Parallux-<version>-mac.zip`: that inner zip is what testers get, with its own
"Read me first.txt". The rest of this page is for building on a Mac by hand, and for the signed
release. The AU is off by default; `-DPX_AU=ON` below turns it on.

Two levels, do the first before the second:

- **A. On your own Mac**: build, install, validate, use in Logic. Free; needs only Xcode.
- **B. For other people's Macs**: sign and notarize. Needs the Apple Developer Program
  ($99 a year) and is Stage H work.

You can hand part A to Claude Code on the Mac: install Claude Code there, clone the repo, and say
"Follow docs/MAC_AU.md part A". It reads this file and runs the steps; you do the Logic checks.

## A. Build and use it on your own Mac

### 1. Tools (once)

1. Install **Xcode** from the App Store and open it once to accept the licence. Then in Terminal:
   ```
   xcode-select --install
   ```
2. Install **Homebrew** (from brew.sh), then:
   ```
   brew install cmake git git-lfs
   git lfs install
   ```

### 2. Get the code

```
mkdir -p ~/dev && cd ~/dev
git clone --recursive https://github.com/johndrobbins83/parallux.git
cd parallux
```

If the repo has been made private by then, sign in first (`brew install gh`, then
`gh auth login`) and clone with `gh repo clone johndrobbins83/parallux -- --recursive`.
If you cloned without `--recursive`: `git submodule update --init --recursive`.

### 3. Build

```
cmake -B build-mac -G Xcode -DPX_BUILD_PLUGIN=ON -DPX_AU=ON "-DCMAKE_OSX_ARCHITECTURES=arm64;x86_64"
cmake --build build-mac --config Release --parallel
```

The first build takes a while (JUCE). It makes a universal build that runs on Apple Silicon and
Intel Macs. What it produces, in `build-mac/plugin/Parallux_artefacts/Release/`:

| File | Format | For |
| --- | --- | --- |
| `AU/Parallux.component` | Audio Unit | Logic, GarageBand, MainStage, and most Mac hosts |
| `VST3/Parallux.vst3` | VST3 | Ableton Live, Cubase, Studio One, Reaper, Bitwig, FL Studio for Mac |
| `CLAP/Parallux.clap` | CLAP | Bitwig, Reaper |

### 4. Run the tests

```
ctest --test-dir build-mac -C Release -R "^plugin$" --output-on-failure
```

They should all pass (the crash-log test is Windows-only and is skipped). A failure here is a Mac
bug to fix before going further: tell Claude the failing lines.

### 5. Install

```
mkdir -p ~/Library/Audio/Plug-Ins/Components ~/Library/Audio/Plug-Ins/VST3 ~/Library/Audio/Plug-Ins/CLAP
cp -R build-mac/plugin/Parallux_artefacts/Release/AU/Parallux.component ~/Library/Audio/Plug-Ins/Components/
cp -R build-mac/plugin/Parallux_artefacts/Release/VST3/Parallux.vst3   ~/Library/Audio/Plug-Ins/VST3/
cp -R build-mac/plugin/Parallux_artefacts/Release/CLAP/Parallux.clap   ~/Library/Audio/Plug-Ins/CLAP/
killall -9 AudioComponentRegistrar 2>/dev/null || true
```

The last line makes macOS forget its cached list of Audio Units, so a new build is seen. Do it
after every reinstall. Close Logic before copying a new build over an old one.

### 6. Validate the AU

```
auval -a | grep -i parallux
```

It should list one line, like `aumf Prlx Btra  -  Buff Terrier Audio: Parallux`. The three codes
are the AU's type, plugin code and maker code. The type is `aumf` (a music effect, an effect that
also takes MIDI) because Parallux's envelopes can be triggered by MIDI (D-96). If the line shows
`aufx` instead, use that in the next command.

```
auval -v aumf Prlx Btra
```

It must end with **AU VALIDATION SUCCEEDED**. Logic runs the same check and refuses a plugin that
fails it. Then pluginval, as on Windows: download `pluginval_macOS.zip` from
github.com/Tracktion/pluginval/releases, unzip, and run

```
./pluginval.app/Contents/MacOS/pluginval --strictness-level 10 --validate-in-process \
  --sample-rates 44100,48000,88200,96000 --block-sizes 32,64,100,128,256,441,512,1000,1024 \
  --repeat 2 --randomise --validate ~/Library/Audio/Plug-Ins/Components/Parallux.component
```

and once more with the `.vst3` path. Both must say SUCCESS.

### 7. In Logic

1. Open Logic. It scans new plugins on launch. If Parallux is missing or marked failed: **Logic Pro
   > Settings > Plug-in Manager**, find Buff Terrier Audio, select Parallux, **Reset & Rescan
   Selection**, and tick "Use".
2. On a mono audio track, open an Audio FX slot: **Audio Units > Buff Terrier Audio > Parallux >
   Mono → Stereo**. That is the main use (a mono source made wide). On a stereo track choose
   Stereo.
3. Run the host matrix checks in `docs/HOST_MATRIX.md` (1 to 10) and add a Logic row. Two to
   expect: Logic does not give an effect plugin extra outputs, so OUT 2 and OUT 3 will not appear
   and Field Select is the way to split the field (as in FL); and Send Feedback opens Mail or
   whatever your default email program is.
4. Listen as always: monitors, headphones, mono.

### What works differently on a Mac

- **Crash log**: Windows only. On a Mac, "Show Crash Reports" opens an empty folder; a crash is
  recorded by macOS instead, under `~/Library/Logs/DiagnosticReports/` (the host's name, `.ips`).
  Send that file with a report.
- **Install scripts and the beta zip**: Windows only. A Mac beta needs its own package (part B).
- **Window CPU budgets**: measured on Windows with Direct2D. Check the CPU meter in Logic (or
  Activity Monitor) with the window open and the Axis moving; if it is much higher than on
  Windows, that is a Mac-specific fix.
- **Parameters**: each one keeps the version hint it first appeared with, so Logic's automation
  keeps working across updates (D-36).

## B. Sharing it with other Macs

A build from part A runs on the Mac that built it. Another Mac blocks it ("cannot be opened
because Apple cannot check it") unless it is signed and notarized.

### For a tester who trusts you (no Apple account)

Send them `Parallux-<version>-mac.zip` (top of this page). Its install script, run with `bash` from
Terminal as its read-me says, does this part for them. By hand instead: install the files as in
step 5, then run once in Terminal:

```
xattr -dr com.apple.quarantine ~/Library/Audio/Plug-Ins/Components/Parallux.component
xattr -dr com.apple.quarantine ~/Library/Audio/Plug-Ins/VST3/Parallux.vst3
```

Fine for a few testers you know, not for a public release.

### Signed and notarized (Stage H)

1. Join the **Apple Developer Program** ($99/year) with the account the plugin will be sold or
   given away under.
2. In Xcode > Settings > Accounts, add that Apple ID, then **Manage Certificates > + > Developer ID
   Application** (and **Developer ID Installer** if you will make a `.pkg`).
3. Make an app-specific password at account.apple.com (Sign-In and Security), then store it once:
   ```
   xcrun notarytool store-credentials notary --apple-id "<your Apple ID>" --team-id "<TEAM ID>" --password "<app-specific password>"
   ```
   The team ID is on developer.apple.com under Membership.
4. Sign each plugin with the hardened runtime and a timestamp:
   ```
   ID="Developer ID Application: <Your Name> (<TEAM ID>)"
   cd build-mac/plugin/Parallux_artefacts/Release
   codesign --force --deep --options runtime --timestamp --sign "$ID" AU/Parallux.component
   codesign --force --deep --options runtime --timestamp --sign "$ID" VST3/Parallux.vst3
   codesign --force --deep --options runtime --timestamp --sign "$ID" CLAP/Parallux.clap
   codesign --verify --deep --strict --verbose=2 AU/Parallux.component
   ```
5. Notarize and staple each one:
   ```
   ditto -c -k --keepParent AU/Parallux.component Parallux-AU.zip
   xcrun notarytool submit Parallux-AU.zip --keychain-profile notary --wait
   xcrun stapler staple AU/Parallux.component
   ```
   The same for the `.vst3` and the `.clap`. "Accepted" means done; if it says "Invalid", run
   `xcrun notarytool log <submission id> --keychain-profile notary` to see why.
6. Package: a `.pkg` installer (`pkgbuild` and `productbuild`, signed with the Developer ID
   Installer certificate, then notarized and stapled the same way) that puts each file in
   `/Library/Audio/Plug-Ins/<Components|VST3|CLAP>/`. Ask Claude to write it
   for it then. `scripts/package-mac.sh` makes the testers' zip and is the place to start.
7. Test on a Mac that has never had Parallux or Xcode: download, install, open in Logic, and run
   `auval -v aumf Prlx Btra` there too.

## Before shipping the AU

Record in `docs/DECISIONS.md` when the Mac build has passed part A and the Logic row of the host
matrix. The Mac release is due at launch (John, D-145: "I will get mac sorted before we launch"),
so part B is release work for 1.0: the plan's Stage H item 7 is not optional.
