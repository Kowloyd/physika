# PHYSIKA — Advanced Acoustic Phenomena Processor

Stereo hybrid multi-effect (VST3 / AU / Standalone) built from **12 DSP models of physical and
acoustic phenomena**, a **serial / parallel / hybrid routing engine**, a **16-slot modulation
matrix** and a rack-style GUI.

One portable C++17 code base, JUCE 8 + CMake, for Windows, macOS (Apple Silicon + Intel,
universal binary) and Linux.

![PHYSIKA](docs/screenshots/module_01_doppler.png)

| | |
|---|---|
| Modules | Doppler, Helmholtz, Larsen, Interference, Dispersion, Diffraction, Refraction, Beating, Absorption, Diffusion, Shockwave, Cavitation |
| Routing | PRE chain → 4 parallel branches (gain, pan, wet/dry, mute, solo) → POST chain, plus a protected global feedback loop |
| Modulation | 4 LFOs, 2 envelope followers, 2 random generators, 8-step sequencer, MIDI CC → 16 slots → 113 destinations |
| Parameters | 274 host-automatable parameters, all with a GUI control, all MIDI-learnable |
| Presets | 48 hand-designed factory presets in 12 categories, 300 user preset slots, versioned XML, import/export |
| Latency | constant 60 samples at every sample rate, reported to the host; every path is aligned |
| Sample rates | 44.1 / 48 / 88.2 / 96 / 176.4 / 192 kHz (all tested) |

---

## Brzi start (crnogorski)

```bash
# Linux / macOS
cmake -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --config Release -j8
ctest --test-dir build -C Release --output-on-failure
```
Windows: otvorite "x64 Native Tools Command Prompt for VS 2022" i pokrenite iste komande.
JUCE se automatski preuzima (FetchContent). Rezultati su u `build/PHYSIKA_artefacts/Release/`.
Detalji: [docs/BUILD.md](docs/BUILD.md). Spisak urađenog i ograničenja: [docs/FEATURES_AND_LIMITATIONS.md](docs/FEATURES_AND_LIMITATIONS.md).

---

## Project layout

```
CMakeLists.txt                 one build for all platforms / formats / tests
Source/
  dsp/                         framework-independent engine (pure C++17, no JUCE)
    DspCommon.h/.cpp           smoothers, TPT filters, biquads, delay lines, Hilbert, FTZ
    ParamRegistry.h/.cpp       single source of truth for all 274 parameters
    Module.h/.cpp              base class: smoothing, bypass, aligned wet/dry, latency, telemetry
    Oversampler.h              linear-phase half-band 1x/2x/4x with integer latency
    Modules.h                  the 12 module classes + their static "model" functions
    modules/*.cpp              one file per phenomenon
    ModulationEngine.h/.cpp    sources + matrix (control rate, independent of the GUI)
    PhysikaEngine.h/.cpp       routing engine, global controls, meters, scope
  plugin/
    PluginProcessor.h/.cpp     JUCE AudioProcessor: APVTS from the registry, MIDI learn, state, A/B, undo
    PresetManager.h/.cpp       factory + user presets, rename/delete/overwrite/import/export
    FactoryPresets.h/.cpp      the factory bank
  gui/
    Theme.*                    rack look & feel (panels, screws, rails, knobs, LEDs)
    Widgets.*                  parameter-bound knob/switch/selector, 7-segment display, LED meter
    ModuleRack.*               left panel, drag-and-drop routing
    Visualizer.*               centre measuring screen (12 model-driven views)
    Panels.*                   parameters, routing/global, modulation matrix, header, I/O strip
    PluginEditor.*             1200x800 canvas, scalable 50-150 %
Tests/
  DspTests.cpp                 signal-based tests of every module and the engine (no JUCE)
  PluginTests.cpp              JUCE UnitTests + VST3 host test + GUI snapshots
docs/                          architecture, module physics, build, test report, limitations
```

## Documentation
* [docs/ARCHITECTURE.md](docs/ARCHITECTURE.md) — threads, data flow, routing, latency, real-time rules
* [docs/MODULES.md](docs/MODULES.md) — what each module computes and why
* [docs/BUILD.md](docs/BUILD.md) — Windows, macOS (Apple Silicon / Intel), Linux, Logic Pro notes
* [docs/TEST_REPORT.md](docs/TEST_REPORT.md) — what was actually built and measured
* [docs/FEATURES_AND_LIMITATIONS.md](docs/FEATURES_AND_LIMITATIONS.md) — implemented features, known limitations, open items
