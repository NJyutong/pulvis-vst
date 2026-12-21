# Project overview

Version 1.0 includes three Windows x64 VST3 plugins and an unverified macOS VST3 and AUv2 port. See the [backend review](BACKEND-REVIEW.md) for verified host behavior and remaining checks.

## Product identity

Pulvis Pro is the modular audio product. CsModular is the modular host that runs Pulvis modules. This repository is a separate Pulvis VST3 codebase for standard VST3 hosts. CsModular does not have a Pro edition.

## Current products

The 1.0 source defines three plugins:

1. **Pulvis Freeze FX** — a mono or stereo granular effect with a live ring buffer, captured snapshot and project-state persistence.
2. **Pulvis Grain Osc** — a MIDI granular instrument using the Pulvis Pro oscillator module and its four carrier waveforms.
3. **Pulvis Grain Sample** — a MIDI granular instrument using eight external WAV slots, scan, hold, reverse, per-slot root note and relinking.

Grain Instrument was removed as a registered product and CMake target. Grain Osc and Grain Sample have separate VST3 class IDs and separate generated Csound scores. They use the Pro modules in `vendor/pulvis/GrainOsc.txt` and `GrainSample.txt` with the shared VST adapter in `GrainCore.txt`. The 0.6.x package and its historical projects are not evidence of the 1.0 implementation.

## Product goal and design source

Bring Pulvis Pro granular engines into DAWs while retaining host automation, MIDI, resizable native windows, project save and restore, and WAV rendering. The family interaction mockup `pulvis-ui-mockup.html` is the primary UI reference. The family specification supplies the shared structure; the separate Freeze, Osc and Sample Pro designs guide each plugin's controls and behavior. See [UI and interaction mapping](UI-RESTORE.md).

The Windows editor is 800 × 480 at its default size, maintains a 5:3 ratio and constrains host resizing from 680 × 408 to 1400 × 840. It shares a dark Pro-style header, display, parameter card, footer chips, English, Simplified Chinese and Russian labels and settings overlay. The per-plugin accents are Freeze steel, Osc sage and Sample brass.

## Project boundaries

- The Windows x64 installer distributes VST3.
- The macOS 12+ target builds VST3 and AUv2 for Apple Silicon and Intel. Validation on macOS remains pending.
- Windows and macOS share a resizable 800 × 480 design, parameter gestures, visualizations and sample controls.
- Audio engine: Csound 7, dynamically loaded from each plugin bundle.
- Windows uses native Win32 editors drawn with Direct2D and DirectWrite embedded in VST3 views.
- Sound modules: MIT-licensed Pulvis Pro modules with the VST-specific core adapter.
- REAPER 7.86 x64 testing uses a private QA profile and Dummy Audio.
- [PSAL-1.0](../LICENSE) is the candidate license. Earlier GPL grants remain valid. [Sources and notices](../SOURCES.md) records the third-party terms.

## Directory map

| Path | Contents |
|---|---|
| `src/plugin.cpp` | Freeze VST3 component, processor, controller, parameters and state |
| `src/engine.cpp`, `src/engine.hpp` | Freeze Csound runtime, display, capture and snapshot restoration |
| `src/freeze_view.cpp`, `src/freeze_view.hpp` | Freeze family editor, displays, controls and resizing |
| `src/instrument.cpp` | Grain Osc/Sample MIDI processing, controller, sample state, messages and factories |
| `src/instrument_engine.cpp`, `src/instrument_engine.hpp` | WAV reader, hashes, sample state, Csound runtime and MIDI grain rendering |
| `src/fixed_read.cpp` | Reuses the Csound sinc response within integral-step Sample voices |
| `src/grain_view.inc` | Shared family editor for Grain Osc and Grain Sample |
| `src/Freeze.csd.in`, `src/Grain.csd.in` | Freeze and grain Csound templates; CMake generates one grain score per plugin |
| `src/editor_view.hpp` | VST3 content scale and controller-local logical editor width |
| `src/panel.hpp`, `canvas.hpp`, `editor_controls.hpp`, `motion.hpp` | Shared drawing, controls, gestures, animation and 5:3 size constraint |
| `src/display.hpp`, `spectrum.hpp` | Output peak tracking, display requests and editor-side spectrum |
| `vendor/pulvis/` | Pro Grain Osc / Grain Sample modules and shared VST core |
| `CMakeLists.txt` | Generates scores and defines the Windows and macOS targets |
| `platform/macos/` | AppKit events, Core Graphics rendering, AU wrapper configuration and metadata |
| `installer/` | Windows setup definition and localized macOS installer resources |
| `.github/workflows/` | Build and validate the Mac installer on a disposable runner |
| `docs/` | Current design, architecture, mapping and versioned release checks |

## Release status

See [build and test](BUILD-AND-TEST.md) for the REAPER and packaging workflow.
