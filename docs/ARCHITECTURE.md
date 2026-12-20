# Plugin and audio architecture

Version 1.0 source contains Freeze FX, Grain Osc and Grain Sample. The [backend review](BACKEND-REVIEW.md) covers the current buses and lifecycle. The 0.6.2 REAPER report covers only the earlier Freeze FX and combined Grain Instrument builds.

## Runtime shape

DAW host ⇄ VST3 processor and controller ⇄ Csound runtime ⇄ Pulvis granular orchestra

The controller creates a native editor. The editor sends parameter edits through the VST controller and requests display data through VST connection messages. The processor owns the audio engine. Each bundle has its own Csound dynamic library, required opcode module, generated CSD and license notices. CMake generates separate grain CSDs, embedding the VST-adapted core and only the corresponding Pro Grain Osc or Grain Sample module. Each grain bundle stores its score as `Contents/Resources/Grain.csd`.

## Freeze FX signal path

1. The host supplies mono or stereo input and normalized parameter queues to `Processor::process`.
2. The processor applies parameter events at their sample offsets and sends the audio to the Freeze engine.
3. The engine moves audio through Csound in 32-sample blocks and exposes controls through Csound channels.
4. Csound records the live ring, launches grains from the live ring or a private snapshot, and writes stereo output. The VST3 boundary supports mono or stereo input independently of the output. Both instruments have one event input and no audio input. All three default to stereo. For a negotiated mono output, the adapter averages left and right after the effect or crossfade, updates both meter lanes with that mono value and writes only channel zero with a one-bit silence mask. Block lengths and sample precision are taken from the host.
5. A Capture rising edge copies the current ring to the inactive snapshot table. The engine publishes the chronological PCM to a reader-safe buffer.
6. The processor stores parameters, sample rate and captured mono PCM in component state.

Freeze preserves its class IDs and parameter IDs 0–18. Parameters 19–23 append pitch scale, tempo sync, CPU quality, scale mode and key root. State readers accept versions 1–4; the current writer uses version 4 with all 24 normalized parameters and the optional snapshot PCM.

## Grain Osc and Grain Sample signal path

1. The host sends MIDI events and parameter changes to the selected plugin's processor.
2. The processor tracks held notes with last-note priority. It reads events even on an output-free flush. Suspending processing clears held notes and pending attacks without unloading tables. An isolated short note between control ticks produces one gate pulse at the next tick. Several attacks within one 32-frame period share the latest note. A release followed by a new attack within a period restarts the grain scheduler even if Csound never saw the gate go low.
3. Grain Osc calls Pro's `GrainOsc` module with the selected waveform. Grain Sample calls Pro's `GrainSample` module with the selected sample table and slot root note.
4. Each plugin has its own class/controller IDs, factory name, visible parameter set and generated CSD. Neither bundle registers the removed Grain Instrument product.
5. WAV frames and sample rate populate Csound tables. The first WAV channel is used as the mono grain source. The audio callback does not load or hash files. During an asynchronous file replacement with at least 4,194,304 summed slot frames, one worker at a time initializes the private Csound tables within a loaded Sample module. Duplicate slots count toward this conservative threshold. Hashing and WAV input precede the lock. The worker rechecks the restore epoch after waiting. This worker lock is independent of the processor gate. Audio and project restore paths never acquire it. The tradeoff is queueing time for simultaneous large edits. The slot footer refreshes from the controller revision on load completion, even without mouse movement.
6. Per-slot path, SHA-256 and MIDI root note are saved in plugin state; WAV PCM remains external.

Csound warms up with default controls. The first host period initializes the held position or phase warp from actual project parameters, including when Hold is already active. The WAV reader checks RIFF boundaries, frame alignment, byte rate and the full extensible subtype GUID. The first of 1–8 channels supplies mono PCM. Files are limited to 60 seconds, 256 MiB and 8–384 kHz.

The module source text is copied byte-for-byte from Pulvis Pro. The Csound core adapter supplies VST channels, host tempo, display data, saved Freeze snapshots and the VST CPU mode selection.

## UI and communication

Freeze has a native family editor. Grain Osc and Grain Sample share `src/grain_view.inc`. The common design uses the 800 × 480 family composition, dark title bar, display, parameter card and footer, with steel, sage and brass accents. `src/editor_view.hpp` defines editor events for all three plugins and handles Windows VST3 content scaling. AppKit uses logical points. The controller remembers logical width only for its lifetime. Windows applies the host scale once. The width range is 680–1400 pixels on Windows and 680–1400 points on macOS, with a 5:3 aspect ratio. Project state and DSP stay independent of display scale.

The grain display supports Field, Wave and FFT. Both instruments use output audio for the FFT. Each plugin shows the selected grain window. The editor requests a display frame at 33 ms intervals. The processor publishes Csound display values without waiting. FFT mode requests 2,048 recent stereo-averaged samples. The editor applies a Hann window and computes a radix-2 FFT on a logarithmic 20 Hz–20 kHz axis. Closing FFT view lets its PCM history expire. WAV decode builds 480 peak bins once. Freeze builds its 560-column snapshot overview on the reader side once per capture, using the same pinned chronological buffer as project saves.

A separate peak accumulator measures both channels after any engine crossfade. The display consumes those peaks at UI rate. Direct2D, DirectWrite, AppKit, Core Graphics, hover state and animated transitions live in the editor. They never alter DSP parameter timing. The rendering and input code share the logical coordinate system and settings geometry.

English, Simplified Chinese and Russian are available on every panel. Language and view are controller-local choices. Settings and the top-right `⋯` provide view, tempo sync, pitch quantize, key, CPU mode and language. Footer chips open the same settings, and right-click opens settings; sample-specific right-click behavior is retained for the file plot and slot root. Knob edits use VST gestures and remain automatable.

## Stable parameter identifiers

Freeze IDs are the enum positions in `src/engine.hpp`; IDs 0–18 retain the previous 0.6.x order, and new controls append after them. Grain IDs are positions in `InstrumentControl` in `src/instrument_engine.hpp`. Grain Osc and Grain Sample expose different subsets of this shared enum; keep IDs and ranges stable once 1.0 is accepted.

Freeze retains its previous processor/controller class IDs. Grain Osc and Grain Sample use new class IDs. The old Grain Instrument class is no longer registered, by explicit product decision; old Instrument projects do not resolve to the new plugins automatically.

## Saved state layouts

All fields are little-endian.

### Freeze component state

| Version | Layout |
|---|---|
| 1 | int32 version, eight normalized float64 parameters |
| 2 | int32 version, eight normalized float64 parameters, snapshot rate, int32 PCM frame count, mono float32 PCM |
| 3 | int32 version, 19 normalized float64 parameters, snapshot rate, int32 PCM frame count, mono float32 PCM |
| 4 | int32 version, 24 normalized float64 parameters, snapshot rate, int32 PCM frame count, mono float32 PCM |

Both readers validate the complete record before committing changes. The controller checks the audio in bounded chunks and discards it. Capture resets to zero on restore. Readers supply defaults for parameters absent from older state. PCM is limited to eight seconds and resampled to the active host rate.

### Grain component state

The state begins with magic `0x33564950`, then int32 version 2 and 24 normalized controls. It then stores eight records containing an int32 UTF-8 path length and path, an int32 hash length and SHA-256 text, and an int32 MIDI root note. Sample PCM is not stored. Grain Instrument's old version 1 state is intentionally unsupported because that plugin was deleted and no project migration was requested.

## Host adapters

`src/runtime_library.hpp` resolves the VST3 resource directory using the Windows module handle or the macOS bundle handle. The Windows build uses LoadLibraryExW and BCrypt. The Mac build opens its private Csound library with dlopen and uses CommonCrypto to hash WAVs. Both readers use the same RIFF checks and SHA-256 representation. Absolute paths can differ across machines. The Locate operation checks the original content before accepting a new path.

Each AUv2 component wraps its own signed copy of the corresponding VST3 at `Contents/Resources/plugin.vst3`. AU and VST3 have separate host identities. They share processors, state readers and controllers. Both platforms use `EditorEvents`, the same control layout and the same parameter gestures. AppKit dispatches pointer and keyboard events in logical points. Core Graphics and Direct2D implement the drawing primitives. The attached view polls the display and sample messages at about 30 Hz.

## Thread and ownership boundaries

- `process()` owns audio-thread parameter application, Csound block rendering, MIDI event handling and output.
- UI and state operations may allocate and access files. Keep them out of the audio callback.
- Engine replacement prepares a new runtime before publishing it at a process boundary. Retired Csound runtimes are destroyed from control or lifecycle code.
- Display publication uses a bounded try-lock; the audio path skips a display update if the reader is busy.
- A WAV load copies the bank metadata under a short lock. A worker decodes, checks any expected hash and builds the replacement Csound runtime outside that lock. Publication rechecks the project generation, active sample rate and current root notes. A state restore invalidates older pending loads. A warmup and a 50 ms crossfade preserve the outgoing sound while the replacement starts.
- Instrument gate-off stops new grains even in tempo sync. Held grains complete their windows. The adapter reserves headroom before the Pro limiter and applies interpolated gain and MIDI velocity together before the final output limit.

## Short audio buffers

Grain Sample reuses windowed sinc weights for 1× through 4× integer strides in Auto and Balanced modes. The score obtains the weights from Csound using an impulse, keyed by absolute rate and fractional position per voice. The native reader checks the full filter footprint at both ends of a 32-frame period. Wrapped reads and fractional rates retain the regular table reader. Eco and HQ keep their original filters. Configure with `PULVIS_FIXED_READ=OFF` for a reference build.

Between grain births, rendering compacts the ordered list of live voices in place. The instrument only produces display data on demand. Overlapping async requests for the same path share the decode, while a later request reopens the file. The audio thread attempts the bank handoff only after the worker publishes a ready flag.

## Latency and tail

All three plugins declare 32 samples of latency. Freeze declares an infinite tail because grains can continue from its snapshot. Grain Osc and Grain Sample report a conservative 400 ms envelope tail plus 64 samples for a queued attack and buffered output.
