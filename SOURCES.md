# Sources, versions and notices

## Pulvis Pro granular modules

Grain Osc and Grain Sample are ported from the MIT-licensed Pulvis Pro modules at commit `59c8e524e4bad9927a6031a47bc5c107be9c521b`. The VST source copies are byte-for-byte identical to `modules/GrainOsc.txt` and `modules/GrainSample.txt` in `csmodular-pulvis-pro`:

| Source | SHA-256 |
|---|---|
| `vendor/pulvis/GrainOsc.txt` | `f0a123a48711d20b84c88f54acf33cdf1e49225f05c7595b5a7eba0542a90069` |
| `vendor/pulvis/GrainSample.txt` | `efe74d602f38a6c5bcfd77605551445078fecfe1200d9175aa864e5b661b970d` |

The shared engine adapts Pro's `csound/GrainCore.txt` (upstream SHA-256 `bd902621da815aaca8e144c6a130c5813e8ae8670b013ffc56d49ffd1c0be088`). The SHA-256 of `vendor/pulvis/GrainCore.txt` is `14794965da4ec1b9875903974d4be0131ea473faa538c07c5977679de67a43c2`. The VST adapter adds host tempo, parameter and display channels, saved snapshots and CPU modes. Changes on 2026-12-19 preserve short MIDI attacks between control periods and initialize held positions from the first host block. The 128-frame optimization renders directly from the ordered voice list between grain births and requests the instrument display only while a view is reading it. Grain Sample reuses Csound's sinc weights for integer playback steps with the local opcode in src/fixed_read.cpp. CMake embeds this core in each plugin's Csound score and includes the appropriate Pro module for each instrument.

The shared family UI follows the Pulvis family mockup and the individual Pro module designs as functional references. Native Win32 views use a dark Pro-style title bar, the shared graphite chassis and display, and steel, sage, or brass accents. The VST views do not include the Pro React/Tauri renderer.

## Steinberg VST3 SDK

The plugins use Steinberg VST 3 SDK 3.8.1 build 84 under the SDK's MIT license. Its license is packaged under each bundle's `Contents/Resources/licenses/Steinberg-MIT.txt`. [SDK source](https://github.com/steinbergmedia/vst3sdk/tree/v3.8.1_build_84)

## Csound runtime

Windows builds with `PULVIS_REBUILT_CSOUND=ON` use a separate Csound 7.0.0 build from commit `c58f4de6b8056b9356f31615b395b3bfd9bd0775`. For those builds the following upstream Windows binary description does not apply. Each plugin carries `Contents/Resources/licenses/Csound-source.zip` (source, build instructions and scripts) and `CSOUND-NOTICES.txt`. The external libsndfile codec stack and libsamplerate are disabled. The in-tree mpadec decoder remains under LGPL-2.1-or-later. See [runtime delivery](tools/csound/README.md). Csound, its opcode module and their individual components retain their own licenses. Users may modify the work for their own use, reverse engineer it to debug those modifications, and substitute interface-compatible libraries.

Historical packages included the upstream Csound 7.0.0 Windows x64 runtime DLL and the required `deprecated.dll` opcode module. The Csound library is LGPL-2.1-or-later. Its license is shipped in each bundle under `Contents/Resources/licenses/Csound-LGPL.txt`. The runtime is dynamically loaded from the VST3 bundle and is not statically linked. [Csound 7.0.0 source](https://github.com/csound/csound/tree/7.0.0) · [binary release](https://github.com/csound/csound/releases/tag/7.0.0)

## macOS and Audio Units

The macOS audit workflow builds Csound 7.0.0 for Intel and Apple Silicon from the same pinned source, without external codecs. Each bundle includes Csound-source.zip and CSOUND-NOTICES.txt. The build copies CsoundLib64 and libdeprecated.dylib into each plugin, updates the local library identifier and signs the embedded files. No system Csound installation is needed. The library is replaceable under Contents/Frameworks and the opcode under Contents/Resources/csound/opcodes. Re-sign modified bundles before loading them.

Audio Units use the Steinberg AUv2 wrapper and [Apple AudioUnitSDK 1.3.0](https://github.com/apple/AudioUnitSDK/tree/AudioUnitSDK-1.3.0). The AU bundle includes the Apple SDK license alongside the Pulvis and Steinberg notices. The macOS editor uses AppKit and the same parameter, MIDI, sample and state implementation as the Windows version.

## Pulvis code and distribution

Copyright © 2026 Zhang Shengwei. This candidate uses [PSAL-1.0](LICENSE). Prior [GPL-3.0-only](licenses/Historical-GPL-3.0.txt) rights remain intact. [Monocypher 4.0.2](https://github.com/LoupVaillant/Monocypher/tree/0d85f98c9d9b0227e42cf795cb527dff372b40a4) provides Ed25519 verification under [BSD-2-Clause](licenses/Monocypher.txt). See [third-party notices](THIRD_PARTY_NOTICES.md).

The original MIT notice for the Pulvis Pro code and the selected CsModular UI attribution to Gleb Rogozinski are preserved in [Pulvis-Pro-MIT.txt](licenses/Pulvis-Pro-MIT.txt). The independent Steinberg and Csound notices remain in effect. REAPER and pluginval are external test tools and are not included in the plugin ZIP.

The Windows x64 and both macOS download badges are original, unmodified files from the Pulvis CsModular edition (assets/downloads, 876b4bb). The editor previews are native Pulvis VST3 windows captured in the isolated REAPER test with generated audio. No third-party samples or DAW project files are included.

For candidate builds use the matching Git revision and the source archive in each plugin. Older binary hashes in docs/BUILD-AND-TEST.md apply only to historical builds.
