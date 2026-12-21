# Pulvis VST3 1.0 backend review

Historical Windows x64 tests · GPL-3.0-only

The measurements below predate the 1.0 version change. No 1.0 binaries have been validated yet.

## 128-frame source revision · 2026-12-20

Four Grain Sample instances ran serially at 48 kHz. Each group had a 2.667 ms budget. Each run covered two six-second rounds of loading 256 MiB WAV files at 192 kHz during playback. Each row summarizes four completed runs, or 18,000 groups per version. The reported P99 is the median of the four per-run 99th percentiles. The maximum is the worst individual group.

| Test | P99 before → after | Maximum before → after | Over budget before → after |
|---|---|---|---|
| Alternating versions | 0.980 → 0.753 ms | 7.282 → 18.902 ms | 19 → 10 |
| Alternating versions with thread cycle counters | 1.007 → 0.840 ms | 5.082 → 7.911 ms | 3 → 3 |
| Separate batches taken at different times | 0.928 → 0.837 ms | 8.817 → 58.790 ms | 3 → 73 |

The two alternating tests reversed run order on successive pairs. The last uninstrumented pair was restarted after an interrupted run. All completed replacements matched the requested level on all four instances. No measured output block was silent. A late host callback can still cause an underrun on a live device.

The median of the per-run median cycle counts fell from 1.463 million to 0.766 million per group. This supports a reduction in rendering cost. Deadline misses remain variable. In the separate batch, 67 of 73 misses occurred in a single run. These figures do not establish the cause of the longest stalls. The host harness does not exercise a physical ASIO device.

### Audio comparison

- The Windows VST3 harness rendered four seconds of stereo output at 128 frames per callback for each of seven inputs. The inputs were a 48 kHz phrase, two large level fixtures and four seeded noise files at 48, 96, 144 and 192 kHz. Each noise file held 51,767 mono PCM16 frames made with Python’s `random.Random(33).randbytes(2 * 51767)`. All 2,688,000 float32 values matched the pre-optimization modules exactly. The comparison uses deterministic MIDI events and excludes asynchronous replacements.
- The direct engine comparison covered integral steps 1–4, reverse playback, seams, fractional pitch, Auto and Balanced modes. The maximum absolute difference between the cached and original sinc readers was 2.724 × 10⁻¹³ in double precision.
- Two Freeze snapshot renders, four Grain Osc waveform renders and one Grain Sample render matched the prior Windows WAV files byte for byte.

These results apply to the tested Windows audio path. The current Mac workflow includes VST3 and AU editor checks. A successful Mac run and host testing are still pending.

## Earlier packaged Windows build · 2026-12-19

The following host checks, timing figures and package identifiers describe the previous build. They predate the optimizations and shared editor in this source tree.

### Reproduced defects

The SDK harness loaded the previous DLLs through the normal plugin interfaces. All four regression groups initially failed. The same groups passed on the packaged build.

| Area | Reproduction and effect | Correction |
|---|---|---|
| Grain Osc and Grain Sample | Press at sample 3 and release at sample 9 of a 128-frame block. Both changes used to fall between Csound control periods, so the note produced silence. | Latch a gate attack until the next 32-frame period and restart the grain scheduler on a new attack. |
| MIDI lifecycle | Release a sustained note during a zero-frame flush, or stop and resume processing without deactivating the plugin. Both instruments kept playing. | Consume events on output-free calls. Clear held keys and pending attacks when processing stops. Include the control and output periods in the tail bound. |
| Freeze project restore | Truncate the final byte of a version 2 snapshot. The processor rejected the state while the controller accepted the parameters. | Both readers validate all fields and finite PCM. The controller checks bounded chunks before applying any parameters. The processor keeps its previous state on failure. |
| WAV decoding | Corrupt the trailing byte of an extensible PCM subtype GUID. The old reader accepted the first two bytes as the format tag. | Check the complete subtype GUID, extension size, valid bits, channel mask, frame alignment, byte rate and RIFF bounds. Publish a new slot only after successful decoding. |

Additional checks cover a non-ASCII WAV path, extension fields, IEEE float data, non-finite samples, changed file hashes, a truncated sample bank and Freeze versions 1–4. A changed WAV retains its saved identity for relinking. WAV audio remains external.

The Csound warm-up period previously supplied the position when a project opened with Hold enabled. Both engines now initialize from the first host block. The smoke tests check initialization at 72%, a move to 22% while held, release, and tempo changes from 120 to 90 BPM. Freeze shows relative intervals and disables the ineffective key selector. On the instruments, key selection applies to every active scale. All existing class IDs, parameter IDs and serialized layouts remain unchanged.

### Release verification

| Check | Result |
|---|---|
| Steinberg Validator | 47 passed, 0 failed on each of the three build bundles and again on each extracted bundle |
| SDK host matrix | 160 passed across 44.1, 48, 88.2, 96 and 192 kHz, offline and real-time modes, float32 and float64, mono and stereo layouts |
| pluginval 1.0.4 | Strictness 10 passed on all three plugins |
| REAPER 7.86 x64 | Verified module paths, three editor languages, 680/800/1400 px widths, quick Capture, MIDI playback, external WAV hash and C4 root, save and reopen |
| Offline render | 192,000 stereo frames at 48 kHz, 24-bit PCM. Peak 0.301638 and RMS 0.100817. The original Freeze input was muted on replay. |
| Engine smoke | Four oscillator shapes, 44.1 kHz playback of 48 kHz input, 96 to 48 kHz snapshot conversion, FFT data, gate release, tempo and velocity ratio 127 |
| Sample replacement | Four instances, two changes per run using 256 MiB files, 48 kHz. All swaps matched the target and all six runs produced continuous non-silent audio. See timing below. |
| Windows runtime | Static MSVC runtime. Import tables for the three modules, Csound and its opcode list only Windows system libraries. |
| Installer | The final EXE was unpacked and its 36 plugin files, LICENSE and README matched the accepted ZIP. The same Inno script with an isolated destination passed install, upgrades in two more languages and uninstall. An unrelated file survived. |

### Timing under sample replacement

The harness measured the combined processing time of four instances running serially. Each run covered two six-second rounds. The upper end varied across runs even on the same machine.

| Buffer at 48 kHz | Runs | Group budget | P99 per run | Worst group | Over budget |
|---|---:|---:|---:|---:|---:|
| 128 frames | 4 | 2.667 ms | 0.882–1.417 ms | 8.197 ms | 10 / 18,000 |
| 256 frames | 1 | 5.333 ms | 1.836 ms | 9.566 ms | 1 / 2,250 |
| 512 frames | 1 | 10.667 ms | 2.966 ms | 5.094 ms | 0 / 1,126 |

Two of the four 128-frame runs had no overruns. The other runs had one and nine. At 128 frames the largest measured commit was about 1,206 MiB. A 512-frame buffer is worth trying during heavy sample replacement. The runs used software timing and cannot determine whether a hardware driver would drop samples.

### Artifact identity

The initial DAW check detected an older system install. Listing the build directory last in REAPER's test scan order restored the correct module selection. The harness still checks all loaded paths. Packaging now verifies source and bundle digests without relinking the tested binaries.

On 2026-12-20, a fresh build of all three plugins from the exported Windows source passed the four regression groups. The plugins extracted directly from the final EXE passed all four groups and 160 SDK cases. The three extracted bundles match the REAPER and Validator inputs byte for byte.

An additional attempt to run Steinberg Validator directly on the EXE extraction could not start. Windows denied access to the freshly linked validator.exe and the file disappeared from the build directory. The cause was not established. The 47-test results above are from the earlier successful checks on the build and ZIP extractions. The validation tool is absent from both installers.

| Artifact | SHA-256 |
|---|---|
| Earlier Windows manual ZIP | `A7D090355BD05CD74BF813C74E7F974C80C350EA1B2C74D2E2254609DBD5972F` |
| Earlier Windows installer | `0B4D90B38A9A35FF3641B42B3590BEAB039D97F8D2EAAC909F4E1B3EF95E9C1C` |
| Bundle tree recorded by build, REAPER and SDK harness | `5AA1E3ED9865C731393F5B3FA0006A3BF81D439E8DEEFBB7664C14D76A20EB1A` |

## Remaining limits

- No privileged system installation was performed. The final EXE is unsigned. The macOS deliverable needs its first Xcode build, installed VST3 and AU tests, a real host run, signing and notarization. Windows host results apply only to Windows.

- The MIDI instruments use last-note priority. The DSP can deliver one attack per control period. Multiple attacks inside a single period can merge.
- Project loading can still take time when resolving and hashing large WAV files. Keep the source files with the project. Test library relocation in your DAW before archiving.
- The stress figures describe one machine. Real-time results depend on drivers, patch and load. A high output setting reached the limiter on three oscillator waveforms in the smoke render. Leave headroom when layering tracks.
- REAPER used Dummy Audio. The current build has no fresh Cubase, Audition, mixed-DPI or physical ASIO acceptance run. Earlier installation results belong to different binaries.

See [Build and verification](BUILD-AND-TEST.md) for reproduction steps.
