# Pulvis VST family UI and interaction mapping

## Shared editor

Both platforms render the same 800 × 480 layout, with widths from 680 to 1400. `src/editor_view.hpp` defines events handled by `src/freeze_view.cpp` and `src/grain_view.inc`. Windows uses Win32 and Direct2D. AppKit maps Option-click to numeric input, Control-click to right-click, and file URLs to the Sample slot under the pointer. Core Graphics draws the same shapes using logical points. Native font metrics may differ. Verify text fit in all three languages, Retina scaling, drag and drop, parameter edits and reduced motion in both Mac formats.

## Windows design source order

The local design reference is `pulvis-ui-mockup.html`. The family UI specification defines shared family rules. The individual Pulvis Pro Freeze, Grain Osc and Grain Sample designs supply plugin-specific control behavior and names. The earlier `pro-review-2026-12.md` describes the 0.6.0 UI and is historical where it conflicts with the family mockup.

## Shared composition

- The 800 × 480 logical canvas opens at 1000 × 600 pixels when the host requests 125%. Physical resizing uses a 5:3 ratio from 680 × 408 to 1400 × 840.
- Header: 40 px high, matte dark title bar, Pulvis mark and plugin name. A compact language toggle and `⋯` settings entry sit at the right.
- Display: x16, y48, 768 × 152. The plot is 560 × 112 at x28, y78; the grain-window lens is 168 px wide at x604.
- Parameter card: x16, y208, 768 × 232. It shares the primary knob row and lower secondary-control row, with each plugin's action controls at the left.
- Footer: y450. Hover help appears on the left; Sync, Quantize, Key and CPU chips open settings; active-grain count sits at the right.
- Input: vertical knob drag maps 200 logical pixels across the range; Shift reduces movement to one fifth; double-click resets; Alt-click opens numeric entry; wheel changes one percent or one stepped value. Edits use VST begin/perform/end gestures.
- The language button cycles through English, Simplified Chinese and Russian. A new controller starts in English. Top-right `⋯`, footer chips and right-click open Settings. The menu provides View, Sync, CPU, Quantize, Key, Language, Reset and About.

## Shared family colors

The current source uses these colors from the interaction mockup:

| Surface or plugin | Color |
|---|---|
| Base / title / divider | `#1C1D20` / `#18191C` / `#2C2E33` |
| Display / grid / axis | `#141518` / `#1D1F23` / `#26282D` |
| Panel / raised controls / track | `#222327` / `#2A2C30` / `#34363B` |
| Text primary / secondary / muted | `#E6E6E3` / `#9A9BA0` / `#64666C` |
| Freeze steel | accent `#7FA7D9`, deep `#2F4560`, soft `#B9CFEA` |
| Grain Osc sage | accent `#67B89A`, deep `#2A4C40`, soft `#A9D8C5` |
| Grain Sample brass | accent `#D2B45A`, deep `#54482A`, soft `#E7D7A2` |

## Freeze FX

The original 18 Freeze parameters occupy the panel: five primary knobs (`Lookback`, `Density`, `Length`, `Pitch`, `Dry / Wet`); nine lower controls (`Feedback`, `Position scatter`, `Time scatter`, `Pitch scatter`, `Spread`, `Pan`, `Seed`, `Direction`, `Output`); three left-side actions (`Freeze`, momentary `Capture`, `Live / Snapshot`); and the selectable window curve in the display lens. Bypass remains in the header.

The display supports Field, Wave and FFT. The lens shows Hann, Triangle or Blackman and the grain timing marks. Tempo sync, pitch quantize, key and CPU quality are exposed as footer chips and in Settings. Freeze IDs 19–23 append these controls while the original IDs stay fixed.

## Grain Osc

The sage-themed instrument embeds Pro's `GrainOsc` algorithm and provides Sine, Triangle, Saw and Square actions. Its five main knobs are Pitch, Phase warp, Density, Length and Spread; the lower row contains Phase scatter, Pitch scatter, Time scatter, Pan, Seed and Output. Hold and Key/Quantize are direct actions. The display lens shows the current grain window; the FFT view carries the harmonic distribution.

## Grain Sample

The brass-themed instrument embeds Pro's `GrainSample` algorithm. The five main knobs are Position, Scan, Density, Length and Pitch. The lower row contains Position scatter, Pitch scatter, Time scatter, Spread, Pan, Seed, Hold, Direction and Output. Eight sample slots form the left action area. Click a slot to select it. Double-click the slot or click its filename to browse. Dropping one WAV onto a specific slot targets that slot. A drop elsewhere uses the current slot. The display shows the selected waveform, duration, sample rate and per-slot root note. Clicking the root changes it up by one semitone; right-click changes it down. The FFT view analyzes the actual output.

## Settings and common ranges

| Setting | Options |
|---|---|
| View | Field, Wave, FFT |
| Window | Hann, Triangle, Blackman; click the lens to cycle |
| Sync | Free, 1/1, 1/2, 1/4, 1/8, 1/8T, 1/16, 1/16T, 1/32 |
| Quantize | Free, Oct, Oct+5, Maj Pent, Min Pent, Major, Minor, Dorian |
| Key | C through B on either MIDI instrument with any scale active. Freeze uses relative intervals. |
| CPU | Auto, Eco, Balanced, HQ |

## Native finish and motion

The HTML geometry is the baseline. Retain the original six-branched snowflake, material depth, distinct sample file icons and coordinated motion. Keep these details when comparing a new build with the earlier flat Canvas reference.

- The steel Freeze key uses six arms and twelve branch tips in both states. The selected key lights the snowflake. A quick Capture sends a momentary high value for at least 80 ms so a short click survives host parameter coalescing. The Live / Snap selector moves over 140 ms.
- Live shows the eight-second ring. Snap fits the captured duration into 560 columns, oldest to newest, with the actual duration in the toolbar. Drag in the Snap Field plot to change Lookback. Drag in the Sample waveform to change Position.
- Grain Osc shows the active carrier pitch and incoming note and velocity. The idle pitch reference is A3 at zero transposition.
- Sample uses a folded file and plus sign for an empty slot. The selected slot has a brass outline and small light. Loading uses moving bars, a loaded slot uses a thumbnail from its source and a missing or failed file shows a warning triangle. Locate checks the original hash. Replace accepts a different file.
- The stereo meter reads the final L/R output in dBFS, down to −60 dBFS. Its numerical value is the higher held sample peak. It holds for 1.2 seconds. A full-scale sample latches CLIP. Click the meter to clear. This is a sample peak indicator, not a true-peak or loudness measurement.
- Shift can be pressed or released mid-drag without changing the existing value. Shift-wheel uses one tenth of the ordinary continuous step. Discrete parameters retain their step.
- Direct2D uses a software target with cached brushes and DirectWrite text layouts. Hover fades over 140 ms, click feedback lasts 190 ms, and the settings sheet moves 7 logical pixels over 160 ms. A temporary 16 ms repaint timer runs during transitions. The separate display poll stays at 33 ms. The Windows client-area animation preference controls decorative transitions. The display and meter still follow audio when transitions are disabled.

## Host capture

See the [earlier run record](BACKEND-REVIEW.md) for native REAPER captures, verification coverage and open items.
