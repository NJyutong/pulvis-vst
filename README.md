# Pulvis 1.0 — Granular Synthesis Plugins for VST3 and Audio Units

<div align="center">

**English** · [简体中文](README.zh-CN.md) · [Русский](README.ru.md)

</div>

<p align="center"><a href="https://pulvis.cnquake.xyz/"><img src="assets/osc-en.png" width="760" alt="Grain Osc playing a MIDI note"></a></p>

<p align="center"><strong>Freeze time. Let tones climb.</strong></p>

<p align="center">One Csound effect and two MIDI instruments. Windows VST3 is tested. macOS VST3 and AU are pending verification.</p>

<p align="center"><a href="assets/freeze-en.png"><img src="assets/freeze-en.png" width="46%" alt="Freeze FX playing a captured snapshot"></a> <a href="assets/sample-en.png"><img src="assets/sample-en.png" width="46%" alt="Grain Sample scanning a WAV file"></a></p>

## Installation

<p align="center"><img src="assets/windows-x64.png" width="231" alt="Windows x64"></p>

### Windows x64 · VST3

1. Close your DAW. From **Releases**, download `Pulvis-VST3-1.0-windows-x64.exe`. Double-click the installer, choose a language and approve the system installation. It includes Csound and installs all three plugins in `C:\Program Files\Common Files\VST3`. The current installer is unsigned. Check its SHA-256 against `SHA256SUMS.txt`.
2. For manual installation, use `Pulvis-VST3-1.0-windows-x64-psal.zip` instead. Copy the complete `.vst3` folders to the location above or to `%LOCALAPPDATA%\Programs\Common\VST3` if your host scans it. Keep one copy of each plugin.
3. Restart the DAW, rescan plugins and search for **Pulvis**. Insert **Freeze FX** on an audio track and **Grain Osc** or **Grain Sample** on an instrument track that receives MIDI.

### macOS 12+ · VST3 and AUv2

The [macOS workflow](.github/workflows/macos.yml) targets Apple Silicon and Intel. **Mac builds and host tests are pending.** After a successful run, download the installer artifact from Actions, unzip it and double-click `Pulvis-1.0-macos-universal.pkg`. The default test package has no Developer ID signature or notarization. macOS may block it. For distribution, see [building and signing](docs/BUILD-AND-TEST.md).

The installer targets `/Library/Audio/Plug-Ins/VST3` and `/Library/Audio/Plug-Ins/Components`. Rescan your DAW and select AU in Logic Pro. The Mac build uses the same resizable panel, controls and Field, Wave and FFT views as Windows. Use **Option-click** for numeric input and **Control-click** for a right-click. The screenshots were captured on Windows.

<details>
<summary>Updating or removing Pulvis</summary>

Back up your projects and WAVs and close the DAW. Run the new installer to update. To remove an installer-based Windows copy, use **Settings → Apps → Installed apps → Pulvis VST3**. For a manual installation or on macOS, remove only the three Pulvis bundles from each applicable folder. Keep the older **Grain Instrument** for projects that use it. Its tracks do not migrate automatically.

</details>

The [CsModular edition](https://github.com/NJyutong/csmodular-pulvis) is distributed separately. See the [backend review](docs/BACKEND-REVIEW.md) for test results and limitations.

## Plugins

- **Pulvis Freeze FX** records the last eight seconds of live audio. Stop the recorder with the snowflake or take a snapshot to play while recording continues.
- **Pulvis Grain Sample** plays grains from eight external WAV slots. Each slot has its own MIDI root note. Scan the file, hold a position or reverse the grains.
- **Pulvis Grain Osc** creates grains from a sine, triangle, sawtooth or square wave. Adjust phase warp and scatter to move from a steady tone to a wider texture.

All three default to stereo. A mono output averages the two channels. Freeze accepts mono or stereo input. The instruments follow the most recently pressed note and return to the last key still held.

## Quick Start

1. **Play a note.** Turn down the track level, insert Grain Osc, then hold MIDI note 60. Try a triangle wave, set **Length** to 120 ms and slowly increase **Spread**.
2. **Freeze the sound.** Insert Freeze FX after Grain Osc. Play for two seconds and press **Capture**. This switches to **Snap**. Raise **Dry / Wet** to 100%, release the note and drag across the snapshot in **Field** view. Switch back to **Live** to follow the input.
3. **Play your own WAV.** Put Grain Sample on another instrument track. Double-click a numbered slot or drop a WAV onto it. Play MIDI 60, then drag the waveform. Click **Root** to raise the source note by a semitone or right-click to lower it.
4. **Save the project.** Freeze stores its captured mono audio in the project. Sample saves the path, SHA-256 and root note for each slot. Keep the original WAV files with your project.

### Panel and Settings

- Click the language button to cycle through **English**, **简体中文** and **Русский**, or choose a language under **⋯ → Language**. Each editor starts in English when its controller is created. The DAW lists the original English plugin names.
- Click **⋯**, a footer setting or right-click the panel to open Settings. **Field** shows grains, **Wave** shows the source and **FFT** shows the output spectrum. Click the window curve to cycle through Hann, Triangle and Blackman.
- Drag a knob vertically. Hold **Shift** for smaller steps. Use **Alt-click** on Windows or **Option-click** on Mac to type a value. Double-click to reset. Click the output meter to clear a peak warning.

## Controls

| Control | What it changes |
|---|---|
| Density / Length | 0–24 grains/s for Freeze and Sample, 0–48 for Osc. Grain length is 2–400 ms. |
| Pitch / Pitch scatter | Transpose by −48 to +48 semitones. Randomize pitch by up to 24 semitones. |
| Lookback / Position / Phase warp | Read further back in Freeze, select a point in the WAV or bend the oscillator cycle. |
| Scatter / Seed | Vary the starting position, phase or timing. Seed selects the random sequence. |
| Pan / Spread / Output | Set stereo placement, width and output gain from −24 to +12 dB. |
| Feedback / Dry / Wet | Freeze feeds up to 95% back into the recorder. Blend the direct and processed signals. |
| Scan / Hold / Direction | Sample scans at −100 to +100% of the file per second. Hold fixes the position. Reverse changes grain playback in Sample and Freeze. |
| Tempo sync | Choose Free for manual density or a division from 1/1 to 1/32, including 1/8T and 1/16T. |
| Pitch quantize / Key root | The instruments snap pitches to a scale and key. Freeze quantizes intervals relative to Pitch. |
| CPU mode | Auto, Eco, Balanced or HQ. Try Eco first if the sound breaks up. |

## WAV Support and Troubleshooting

- **WAV formats** include little-endian RIFF/WAVE PCM 8/16/24/32-bit, IEEE float 32/64-bit and standard extensible PCM or float. Use 1–8 channels at 8–384 kHz, up to **60 seconds and 256 MiB per file**. Only the first channel feeds the grains.
- **Missing WAV** indicates that the file is absent, unreadable or has changed. Choose **Locate** for an identical copy or **Replace** to accept different audio. A failed replacement leaves the previous sample available.
- **No sound** usually means a missing MIDI route, an empty slot or a snapshot that has not been captured. Check the track monitor, output routing and Density in Free mode. No demo WAV is bundled.
- **Clicks under load** can often be reduced by shortening grains, reducing Density or increasing your DAW buffer. Changing several large samples at once uses extra memory.
- If replacing several large samples causes clicks, try a 512-frame buffer.

## License

Copyright © 2026 Zhang Shengwei

This audit candidate uses the [Pulvis Source-Available License v1.0](LICENSE) (PSAL-1.0). It is not OSI-approved open source. Earlier GPL-3.0-only grants remain valid. Personal noncommercial use, noncommercial education and research are free. Eligible emerging creators and small studios may self-declare under §3 (up to 20,000 followers on the largest single platform, 90 calendar days after crossing the threshold). Commercial music production or release requires a signed one-time license and payment. Enterprise and integration rights require separate agreements.

You may study, privately modify and compile source and share clearly identified modified source noncommercially under §6. Unauthorized binary distribution, repackaging, resale and commercial integration are prohibited. The De-Claude clause restricts Anthropic and Claude processing under §8. Contact the rightsholder at njyutongz@gmail.com privately for commercial terms. The full license and signed agreements govern.

Open Settings → License Manager to declare eligibility, inspect terms or import and remove an offline certificate. Free use needs no account or activation. This candidate ships without a production signing public key. [Commercial terms](COMMERCIAL_LICENSE.md) · [FAQ](LICENSING_FAQ.md) · [Third-party notices](SOURCES.md)

All users, including Personal Free users, get a random local license ID when a plugin editor first opens. The three plugins share it per OS account. The binding code combines this ID with a digest derived from the ID and computer name. No hardware serial is read. Nothing is sent automatically. After renaming the computer, request a replacement commercial certificate for the same grant without repurchasing it. Free use continues offline.
