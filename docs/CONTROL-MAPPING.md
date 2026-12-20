# VST parameter and control mapping

This page records the 1.0 source mappings. Grain Osc and Grain Sample share an internal enum but expose different parameter subsets because their sound source is fixed per plugin. Treat these IDs and ranges as the new parameter contract once host acceptance begins.

## Freeze FX

Freeze IDs 0–18 preserve the existing parameter order. They are the 18 panel controls; Bypass is in the header. IDs 19–23 are appended for the shared settings and do not move the original parameters.

| ID | Control | Host range / default | Csound channel | UI |
|---:|---|---|---|---|
| 0 | Capture | 0–1 / 0, momentary | `capture` | Left action |
| 1 | Play snapshot source | 0–1 / 0 | `source` | Live / Snapshot action |
| 2 | Dry / Wet | 0–100% / 50% | `mix` | Main row |
| 3 | Density | 0–24 gr/s / 18 | `density` | Main row |
| 4 | Grain length | 2–400 ms / 140 ms | `size` | Main row |
| 5 | Lookback | 0–100% / 0% | `position` | Main row |
| 6 | Output | -24–12 dB / -3 dB | `gain` | Lower row |
| 7 | Bypass | 0–1 / 0 | `bypass` | Header |
| 8 | Direction | 0 Forward, 1 Reverse / 0 | `reverse` | Lower action |
| 9 | Freeze recording | 0–1 / 0 | `freeze` | Left action |
| 10 | Feedback | 0–0.95 / 0 | `feedback` | Lower row |
| 11 | Pitch | -48–48 st / 0 | `pitch` | Main row |
| 12 | Pitch scatter | 0–24 st / 0 | `pitch_jitter` | Lower row |
| 13 | Position scatter | 0–100% / 0% | `pos_jitter` | Lower row |
| 14 | Window | 0 Hann, 1 Triangle, 2 Blackman / Hann | `window` | Display lens |
| 15 | Pan | 0–100% / 50% | `pan` | Lower row |
| 16 | Spread | 0–100% / 35% | `spread` | Lower row |
| 17 | Seed | 0–65534 / 19 | `seed` | Lower row |
| 18 | Time scatter | 0–100% / 0% | `time_jitter` | Lower row |
| 19 | Pitch quantize | 0–7 / Free | `pulvis_85_scale` | Footer / Settings |
| 20 | Tempo sync | 0–8 / Free | `pulvis_85_sync` | Footer / Settings |
| 21 | CPU quality | 0–3 / Auto | `pulvis_quality` | Footer / Settings |
| 22 | Scale mode | 0–1 / 0 | `pulvis_85_scalemode` | Core setting |
| 23 | Key root | 0–11 / C | `pulvis_85_keyroot` | Footer / Settings |

Freeze always uses relative intervals. IDs 22 and 23 remain available for compatibility with prior automation and state. Changing the key has no effect on a live or captured signal. Freeze disables key selection in the panel. Both instruments use the key for all active scales, including octave and pentatonic choices.

The original panel controls are laid out as five main knobs, nine lower cells, three recorder/source actions and a selectable grain window. Settings expose Field/Wave/FFT and the appended sync, quantize, key and CPU controls. State reader supports Freeze versions 1–4; the current writer is version 4.

## Grain Osc

Internal IDs not listed here are not registered as host parameters for Grain Osc.

| ID | Control | Host range / default | Csound channel | UI |
|---:|---|---|---|---|
| 1 | Waveform | 0 Sine, 1 Triangle, 2 Saw, 3 Square / Sine | `wave` | Four waveform actions |
| 2 | Density | 0–48 gr/s / 24 | `density` | Main row |
| 3 | Grain length | 2–400 ms / 80 ms | `size` | Main row |
| 6 | Output | -24–12 dB / -12 dB | `gain` | Lower row |
| 7 | Pan | 0–127 / 64 | `pan` | Lower row |
| 8 | Window | 0–2 / Hann | `window` | Display lens |
| 9 | Pitch | -48–48 st / 0 | `pitch` | Main row |
| 10 | Phase warp | 0–127 / 0 | `warp` | Main row |
| 11 | Phase scatter | 0–127 / 0 | `pos_jitter` | Lower row |
| 12 | Pitch scatter | 0–24 st / 0 | `pitch_jitter` | Lower row |
| 13 | Spread | 0–127 / 64 | `spread` | Main row |
| 14 | Hold | 0 Follow, 1 Hold / Follow | `hold` | Action |
| 16 | Seed | 0–65534 / 1 | `seed` | Lower row |
| 17 | Time scatter | 0–100% / 0% | `time_jitter` | Lower row |
| 19 | Pitch quantize | 0–7 / Free | `pulvis_90_scale` | Footer / Settings |
| 20 | Tempo sync | 0–8 / Free | `pulvis_90_sync` | Footer / Settings |
| 21 | CPU quality | 0–3 / Auto | `pulvis_quality` | Footer / Settings |
| 22 | Scale mode | Fixed at 1 | `pulvis_90_scalemode` | Internal state field, hidden from host |
| 23 | Key root | 0–11 / C | `pulvis_90_keyroot` | Footer / Settings |

Incoming MIDI pitch is relative to MIDI note 57 (220 Hz). Host tempo feeds the Pro grain-sync engine. The FFT view displays harmonic distribution from the actual oscillator output.

## Grain Sample

Internal IDs not listed here are not registered as host parameters for Grain Sample.

| ID | Control | Host range / default | Csound channel | UI |
|---:|---|---|---|---|
| 2 | Density | 0–24 gr/s / 12 | `density` | Main row |
| 3 | Grain length | 2–400 ms / 80 ms | `size` | Main row |
| 4 | Position | 0–127 / 32 | `position` | Main row |
| 5 | Sample slot | 1–8 / 1 | `slot` | Eight slot actions |
| 6 | Output | -24–12 dB / -12 dB | `gain` | Lower row |
| 7 | Pan | 0–127 / 64 | `pan` | Lower row |
| 8 | Window | 0–2 / Hann | `window` | Display lens |
| 9 | Pitch | -48–48 st / 0 | `pitch` | Main row |
| 11 | Position scatter | 0–127 / 8 | `pos_jitter` | Lower row |
| 12 | Pitch scatter | 0–24 st / 0 | `pitch_jitter` | Lower row |
| 13 | Spread | 0–127 / 64 | `spread` | Lower row |
| 14 | Hold | 0 Follow, 1 Hold / Follow | `hold` | Lower action |
| 15 | Direction | 0 Forward, 1 Reverse / Forward | `reverse` | Lower action |
| 16 | Seed | 0–65534 / 1 | `seed` | Lower row |
| 17 | Time scatter | 0–100% / 0% | `time_jitter` | Lower row |
| 18 | Scan | -100–100% / 0% | `scan` | Main row |
| 19 | Pitch quantize | 0–7 / Free | `pulvis_90_scale` | Footer / Settings |
| 20 | Tempo sync | 0–8 / Free | `pulvis_90_sync` | Footer / Settings |
| 21 | CPU quality | 0–3 / Auto | `pulvis_quality` | Footer / Settings |
| 22 | Scale mode | Fixed at 1 | `pulvis_90_scalemode` | Internal state field, hidden from host |
| 23 | Key root | 0–11 / C | `pulvis_90_keyroot` | Footer / Settings |

Sample slot path, SHA-256 and MIDI root note are saved as plugin-state metadata, not automatable parameters. WAV PCM remains external. Slot root defaults to MIDI 60; changing it shifts the sample's MIDI root independently of the Key setting.

## Source parity and verification

`GrainOsc.txt` and `GrainSample.txt` are byte-identical copies of the Pro modules. Their host parameter ranges are adapted to VST parameters and are recorded above. See [previous checks](BACKEND-REVIEW.md) for MIDI and host validation. A full control-by-control comparison with Pulvis Pro remains open.
