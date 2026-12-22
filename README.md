# Pulvis 1.0 · Granular synthesis for VST3 and Audio Units

<div align="center">

**English** · [简体中文](README.zh-CN.md) · [Русский](README.ru.md)

</div>

> [!IMPORTANT]
> **Commercial licensing and enquiries · [njyutongz@gmail.com](mailto:njyutongz@gmail.com)**
>
> **Free licenses**
>
> - **Personal Free** — Hobbyists and independent musicians can make and release music for noncommercial purposes, free forever. Students, teachers and researchers can use Pulvis for noncommercial study, teaching and academic research.
> - **Emerging Creator** — Independent musicians, producers, composers, arrangers and small studios starting out can self-declare eligibility if making music is their main activity and they have **no more than 20,000 followers or subscribers on any one platform**. Counts across platforms are never added together.
>
> **Free commercial use for independent musicians** — Independent musicians with **fewer than 10,000 followers or subscribers on their largest platform** may produce and release their own commercial music without a separate license, payment or activation.
>
> **Paid**　Commercial Project · Commercial Artist · Commercial Studio · Enterprise · OEM / Integration
>
> **Activation** · Personal Free is ready on first launch. Self-declare Emerging Creator in Settings. Neither requires a code or internet access. Only Commercial Artist and Commercial Project use online codes. For Commercial Studio, Enterprise or OEM / Integration, [contact the rightsholder](mailto:njyutongz@gmail.com) to arrange terms and a separate license.

<p align="center"><strong>Freeze time. Let tones climb.</strong></p>

Pulvis is a granular synthesis suite for Windows and macOS. Turn the decay of a piano chord into a sustained pad, scan a field recording one grain at a time, or build a shifting lead from a single waveform. One audio effect and two MIDI instruments share the same controls for grain length, density and spread.

<p align="center"><a href="https://pulvis.cnquake.xyz/"><img src="assets/osc-en.png" width="760" alt="Grain Osc playing a MIDI note"></a></p>

<p align="center"><a href="assets/freeze-en.png"><img src="assets/freeze-en.png" width="46%" alt="Freeze FX playing a captured snapshot"></a> <a href="assets/sample-en.png"><img src="assets/sample-en.png" width="46%" alt="Grain Sample scanning a WAV file"></a></p>

## Plugins

- **Pulvis Freeze FX** records the last eight seconds of live audio. Stop the recorder with the snowflake or take a snapshot to play while recording continues.
- **Pulvis Grain Sample** plays grains from eight external WAV slots. Each slot has its own MIDI root note. Scan the file, hold a position or reverse the grains.
- **Pulvis Grain Osc** creates grains from a sine, triangle, sawtooth or square wave. Adjust phase warp and scatter to move from a steady tone to a wider texture.

All three default to stereo. A mono output averages the two channels. Freeze accepts mono or stereo input. The instruments follow the most recently pressed note and return to the last key still held.

## Free and paid licenses

Include your intended use and the license you’re interested in. Personal Free requires no registration or activation.

| Cost | License | Coverage |
|---|---|---|
| Free | Personal Free | Personal noncommercial music production and release, noncommercial education and research |
| Free | Independent musician exception (§4) | Own commercial music, under 10,000 followers on the largest platform |
| Free | Emerging Creator | Noncommercial use by eligible independent creators and small studios who self-declare under §3 |
| Paid | Commercial Project | One named commercial music project (Single Project License) |
| Paid | Commercial Artist | One artist’s commercial work (Lifetime Artist License for a perpetual buyout) |
| Paid | Commercial Studio | One named studio’s commercial work (Lifetime Studio License for a perpetual buyout) |
| Paid | Enterprise | Organizational use under a separate agreement |
| Paid | OEM / Integration | Product integration, bundling or white labeling under a separate agreement |

Use the highest single-platform count under §3, without adding platforms or counting monthly listeners. This exception is personal and excludes studios and companies. At 10,000 or more, new commercial production or release requires a paid license. The 90-day transition in §3 does not extend this exception. See the [commercial terms](COMMERCIAL_LICENSE.md) for buyouts and separately agreed fixed terms.

## Downloads and installation

<p align="center"><a href="https://github.com/NJyutong/pulvis-vst/releases"><img src="assets/windows-x64.png" width="231" alt="Windows x64 · VST3"></a> <a href="https://github.com/NJyutong/pulvis-vst/releases"><img src="assets/macos-arm64.png" width="231" alt="macOS Apple Silicon · VST3 + AUv2"></a> <a href="https://github.com/NJyutong/pulvis-vst/releases"><img src="assets/macos-x64.png" width="231" alt="macOS Intel · VST3 + AUv2"></a></p>

Both buttons open the official release list. Choose a published version and check its system requirements and license. The PSAL 1.0 candidate is still under review. The filenames below describe its packaging.

### Windows x64 · VST3

1. Close your DAW. From **Releases**, download `Pulvis-VST3-1.0-windows-x64.exe`. Double-click the installer, choose a language and approve the system installation. It includes Csound and installs all three plugins in `C:\Program Files\Common Files\VST3`. The current installer is unsigned. Check its SHA-256 against `SHA256SUMS.txt`.
2. For manual installation, use `Pulvis-VST3-1.0-windows-x64-psal.zip` instead. Copy the complete `.vst3` folders to the location above or to `%LOCALAPPDATA%\Programs\Common\VST3` if your host scans it. Keep one copy of each plugin.
3. Restart the DAW, rescan plugins and search for **Pulvis**. Insert **Freeze FX** on an audio track and **Grain Osc** or **Grain Sample** on an instrument track that receives MIDI.

### macOS 12+ · VST3 and AUv2

The universal installer `Pulvis-1.0-macos-universal.pkg` includes VST3 and AUv2 for Apple silicon and Intel. Close your DAW before installation. The [macOS workflow](.github/workflows/macos.yml) checks both formats. Test packages lack Developer ID signing and notarization and may be blocked by macOS.

The installer targets `/Library/Audio/Plug-Ins/VST3` and `/Library/Audio/Plug-Ins/Components`. Rescan your DAW and select AU in Logic Pro. The Mac build uses the same resizable panel, controls and Field, Wave and FFT views as Windows. Use **Option-click** for numeric input and **Control-click** for a right-click. The screenshots were captured on Windows.

<details>
<summary>Updating or removing Pulvis</summary>

Back up your projects and WAVs and close the DAW. Run the new installer to update. To remove an installer-based Windows copy, use **Settings → Apps → Installed apps → Pulvis VST3**. For a manual installation or on macOS, remove only the three Pulvis bundles from each applicable folder. Keep the older **Grain Instrument** for projects that use it. Its tracks do not migrate automatically.

</details>

The [CsModular edition](https://github.com/NJyutong/csmodular-pulvis) is distributed separately.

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

Starting with the first official release under [Pulvis Source-Available License v1.0](LICENSE) (PSAL-1.0), new official versions of Pulvis will use PSAL-1.0 exclusively. Pulvis is source-available under this license, which is not OSI-approved. Personal noncommercial use, noncommercial education and research are free. Eligible emerging creators and small studios may self-declare under §3 (up to 20,000 followers on the largest single platform, 90 calendar days after crossing the threshold). Outside the independent musician exception in §4, commercial music production or release requires a signed one-time license and payment. Enterprise and integration rights require separate agreements.

You may study, privately modify and compile source and share clearly identified modified source noncommercially under §6. Unauthorized binary distribution, repackaging, resale and commercial integration are prohibited. The De-Claude clause restricts Anthropic and Claude processing under §8. Contact the rightsholder at njyutongz@gmail.com privately for commercial terms. The full license and signed agreements govern.

Open **Settings → License Manager** to view your local license ID. Free use requires no registration. Copy your PV code and choose **Activate → Paste & activate**. No file is required. When you choose Paste & activate, the plugin sends your activation code, local ID and computer-name and device digests to the Pulvis service on Cloudflare. The service stores the signed grant (holder, agreement reference, scope, versions and term), binding and activation time. The issuer can view the binding and activation time. Periodic status checks send only a serial digest. Cloudflare also processes connection IP addresses. No raw device identifier, computer name, project or audio is sent. Offline use retains the last verified status and the original expiry. Contact the rightsholder for reissue after a computer name or device change.

[Commercial licensing](COMMERCIAL_LICENSE.md) · [Sources](SOURCES.md) · [Third-party notices](THIRD_PARTY_NOTICES.md) · [Documentation](docs/README.md)
