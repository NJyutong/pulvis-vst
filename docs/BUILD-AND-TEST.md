# Building and verifying Pulvis 1.0

The [backend review](BACKEND-REVIEW.md) records measured Windows results. The macOS build and AU checks are prepared for a Mac runner. No macOS validation result is claimed here.

## Windows x64

Use Visual Studio 2022 with Desktop development with C++, a Windows SDK, CMake 3.25 or newer, PowerShell 7.3 or newer, Git and Node.js. Start in the repository root. The CMake project links the MSVC runtime statically. Csound stays dynamically loaded from each plugin.

### Dependencies

1. Clone the [Steinberg SDK](https://github.com/steinbergmedia/vst3sdk/tree/v3.8.1_build_84) with its submodules.
2. Get the Windows zip from the [Csound 7.0.0 release](https://github.com/csound/csound/releases/tag/7.0.0). Save it as `deps/csound-win.zip`. Unpack its Windows setup executable with [innounp](https://www.rathlev-home.de/tools/prog-e.html) in `deps/innounp`. The literal directory name `{app}` comes from the archive. A system Csound installation is unnecessary.
3. For optional DAW checks, use [REAPER](https://www.reaper.fm/download.php) or another VST3 host. The original host acceptance used REAPER 7.86 x64.
4. For the installer, use [Inno Setup](https://jrsoftware.org/isdl.php) with the English, Simplified Chinese and Russian language files. The tested compiler was 7.1.1 x64.

```powershell
git clone --branch v3.8.1_build_84 --depth 1 --recurse-submodules https://github.com/steinbergmedia/vst3sdk.git deps/vst3sdk
Expand-Archive -LiteralPath deps/csound-win.zip -DestinationPath deps
& ./deps/innounp/innounp.exe -x -y -ddeps/csound ./deps/csound-windows-7.0.0/Csound7-windows_x86_64-7.0.0-7619.exe
```

| Windows input | SHA-256 |
|---|---|
| Csound archive | `EC90BD6E4D4374158C442712763AB7E43C260C8C610869B7C6C0E5AEEDC4F3B0` |
| `deps/csound/{app}/bin/csound7_64.dll` | `83128E2D1A1D42D4B0643553DAEE5709E2BA55145B9F522E8609660FAEFE96E4` |
| `deps/csound/{app}/plugins64/deprecated.dll` | `8D2B728A06EE58BBF087EA3363CD2F8888F49C2B3DA3C6EE081534D214C439BF` |
| pluginval.exe | `F4AC5C31C5544A434F73E686B816861D92C22AE849D69AD693681CBC9522FCD8` |
| Inno Setup 7.1.1 x64 setup | `8A5A6711C3766A6E5FB74F280BA0E3551E719CE94538D901FDBD1F8F9920B3F0` |

### Build and verify

```powershell
cmake -S . -B build -G "Visual Studio 17 2022" -A x64
cmake --build build --config Release --target PulvisFreezeFX PulvisGrainOsc PulvisGrainSample validator pulvis_instrument_stress
node tests/phrase.mjs build/fixture.wav
& ./build/validation/Release/pulvis_instrument_stress.exe --regression build/VST3/Release build/fixture.wav
& ./build/validation/Release/pulvis_instrument_stress.exe --matrix build/VST3/Release build/fixture.wav
```

The VST3 targets produce three bundles in `build/VST3/Release`. Run Steinberg Validator on each complete bundle. The host harness exercises the regressions and 160 SDK cases. For a DAW check use 48 kHz and 128 frames, confirm the loaded paths, save and reopen the project, restore a Freeze snapshot, relink a Sample slot and check the rendered WAV.

Windows installer inputs are defined in [Pulvis.iss](../installer/windows/Pulvis.iss). The payload contains the three validated VST3 bundles, `LICENSE` and `PACKAGE-README.txt` renamed to `README.txt`. The installer places the plugins under Common Files and the notices and uninstaller under Program Files.

### Larger WAV tests

```powershell
node tests/stress-fixtures.mjs build/stress
& ./build/validation/Release/pulvis_instrument_stress.exe 'build/VST3/Release/Pulvis Grain Sample.vst3' build/stress/old.wav build/stress/new.wav 4 0 128 2
```

Set `$env:PULVIS_PROFILE_CYCLES="1"` for per-thread cycle statistics. Leave it unset for normal timing runs. Use `pulvis_instrument_stress.exe --compare <old.vst3> <new.vst3> <file.wav>` to compare four seconds of stereo output at 128 frames. The two test files each occupy 256 MiB logically. The last arguments select four instances, strict audio checks, block size and two replacement rounds. Repeat with 256 and 512 frames to compare timing. An over-budget group is a measured duration on this computer and does not by itself establish an audible dropout.

For the optional engine smoke tests, use a shell with CMake on PATH after host acceptance.

```powershell
cmake --build build --config Release --target pulvis_engine_smoke pulvis_engine_smoke_osc
$qa = 'build'
node tests/phrase.mjs "$qa/fixture.wav"
$v = 'build/VST3/Release'
$fx = "$v/Pulvis Freeze FX.vst3/Contents/x86_64-win/Pulvis Freeze FX.vst3"
& ./build/validation/Release/pulvis_engine_smoke.exe $fx "$v/Pulvis Grain Sample.vst3/Contents/x86_64-win/Pulvis Grain Sample.vst3" "$qa/fixture.wav" "$qa/smoke-Sample"
& ./build/validation/Release/pulvis_engine_smoke_osc.exe $fx "$v/Pulvis Grain Osc.vst3/Contents/x86_64-win/Pulvis Grain Osc.vst3" "$qa/fixture.wav" "$qa/smoke-Osc"
```

## macOS VST3 and Audio Units

The [workflow](../.github/workflows/macos.yml) starts on a push to main or master, a matching version tag, or a manual run in **Actions → Build macOS VST3 and AU**. It uses a fresh macOS 15 runner, installs the resulting package on that runner and tests the installed plugins. It has read access to repository contents and does not publish releases.

All build and packaging steps live in the workflow. It fetches pinned SDKs into `deps`, verifies the Csound archive and extracts it without running the upstream installer. The runner uses Xcode, CMake, Python 3 and Git.

| Dependency | Pinned input |
|---|---|
| VST 3 SDK 3.8.1 build 84 | `3cdf9ca5d1f5b1b21e0a86832aa4abe55607bd96` |
| [Apple AudioUnitSDK 1.3.0](https://github.com/apple/AudioUnitSDK/tree/AudioUnitSDK-1.3.0) | `e789bc83ddc07cbf80e7bfaf84f1ade975287400` |
| [Csound macOS 7.0.0](https://github.com/csound/csound/releases/download/7.0.0/csound-macos-7.0.0.zip) | SHA-256 `A3FC98B7B5E4BF40DE10A904977991EA20F97686E7207C0105E6E91A0F0FCE67` |
| CsoundLib64 before packaging | SHA-256 `54F8DD8946654A453830754E03960E902D8E4F6F91DB4FD5E829D43E66C34CE1` |
| libdeprecated.dylib before packaging | SHA-256 `1CC43D7F6DD5FDA7B55AB7B4133A2A652F9B6906654C35D4D472168D759EA020` |

The target is macOS 12 or later, arm64 and x86_64. The [Steinberg AU wrapper](https://steinbergmedia.github.io/vst3_dev_portal/pages/Tutorials/Audio%2BUnit.html) receives a private copy of its VST3 bundle, including the score, engine, opcode and licenses. No symlink points to a developer build. AU metadata uses these stable identifiers.

| Plugin | AU type | Subtype | Manufacturer |
|---|---|---|---|
| Pulvis Freeze FX | aufx | PlFz | Plvs |
| Pulvis Grain Osc | aumu | PlOs | Plvs |
| Pulvis Grain Sample | aumu | PlSm | Plvs |

The workflow checks both architecture slices and signatures, runs Steinberg Validator and tests all three AU registrations with `auval`. The host tests execute on the runner's native architecture. Only a passing run uploads the installer artifact **Pulvis-1.0-macos-universal**. The AppKit test opens each installed VST3 and AU in a separate process. It checks VST3 parameter clicks at the default size, captures three size and language combinations, opens Settings and tests the embedded AU view at 1000 × 600. Diagnostic logs and screenshots go to the **macos-checks** artifact. On a test Mac where the resulting package has already been installed, run `bash tests/verify-macos.sh` from the same checkout.

Before public distribution, test the actual editors, MIDI and sample relinking, save/reopen, offline bounce, an upgrade and removal in Logic Pro and a VST3 host on each intended architecture. The project includes no signing keys. Default builds use ad hoc code signatures and an unsigned package. See [Apple's notarization guide](https://developer.apple.com/documentation/security/notarizing-macos-software-before-distribution).

## Source tree

Use the contents of this folder as the repository root, including `.github`, `.gitattributes` and `.gitignore`. Run `python3 tests/check-release.py --export` before building in a clean checkout. This checks links, licenses, metadata and source hygiene. Keep local scripts, packages, SDKs, recordings and test results outside this tree. Actions stores downloads and checksums as run artifacts. It has no release publishing step.
