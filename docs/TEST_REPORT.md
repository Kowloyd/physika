# Test report

Environment: Linux x86-64 (Ubuntu 24.04), GCC 13.3, CMake 3.28, Ninja, JUCE 8.0.4, 2 CPU cores,
Xvfb for GUI tests. Build: Release, `PHYSIKA_MINIMAL_LINUX=ON` (the sandbox had no XRandR/ALSA
development headers).

## What was built here
| Target | Result |
|---|---|
| `PhysikaDsp` (pure C++) | built, `-Wall -Wextra` clean |
| `PHYSIKA_VST3` (Linux x86-64) | built |
| `PHYSIKA_Standalone` (Linux) | built, starts and runs (no audio device in the sandbox) |
| `PHYSIKA_AU`, Windows and macOS builds | **not built here** (needs macOS / Windows machines) |

## DSP suite — `PhysikaDspTests` : **1900 checks, 0 failures**
* Registry: 274 parameters, 113 modulation destinations, normalisation round trip, enum ↔ registry order.
* Oversampler: impulse latency exactly 0 / 19 / 24 samples, pass-band gain error < 1 %.
* Every module at 44.1 / 48 / 88.2 / 96 / 176.4 / 192 kHz with varying block sizes (1–32):
  finite and bounded, audible change, mix 0 transparent (< 1e-5), bypass **bit-exact** with
  correct latency, master mix 0 transparent, mono input safe.
* Physics: see the table in [MODULES.md](MODULES.md). Measured values:
  Doppler 0.896 … 1.131 (theory 0.896 … 1.132); interference −34.5 dB at 180°;
  dispersion arrival difference −164 / +154 samples; Shockwave alias reduction 4x vs 1x 56.6 dB.
* Engine: default state = bit-exact pass-through delayed by 60 samples; serial ≡ single parallel
  branch; hybrid layout (PRE + A 4x + B 2x + POST) sample-aligned; branch sums linear; solo/mute;
  order matters for nonlinear chains; bypass, dry/wet, width, output gain; LFO sweeps a destination;
  tempo-synced step sequencer follows the host position; 20 s fuzzing with feedback at maximum
  stays finite; routing/oversampling changes while running produce no discontinuity;
  **0 heap allocations** in `process()`.
* CPU, 48 kHz stereo, 512-sample blocks (one core of the test machine, includes the 0.5 % idle engine):

  | Module | % | Module | % | Module | % |
  |---|---|---|---|---|---|
  | Doppler | 1.2 | Dispersion | 1.7 | Absorption | 0.7 |
  | Helmholtz | 0.8 | Diffraction | 0.8 | Diffusion | 1.3 |
  | Larsen | 0.7 | Refraction | 0.7 | Shockwave (2x) | 1.5 |
  | Interference | 0.8 | Beating | 0.8 | Cavitation (2x) | 1.1 |

## Plug-in suite — `PhysikaPluginTests` : **2978 passed, 0 failed**
* Every registry parameter exists in the APVTS with identical range/skew/default.
* Host automation of all 274 parameters reaches the engine (0 mismatches); latency reported = 60.
* **274 / 274 parameters have a bound GUI control** (found by walking the component tree of every
  module page and every modulation-source page).
* Turning a GUI knob changes the parameter and the engine value; drag-and-drop routing works.
* State round trip restores all parameters and the MIDI map; MIDI learn (CC 74) controls the
  learned parameter; undo / redo; A/B keeps two states.
* Factory bank: valid IDs, every category ≥ 4 presets, no two presets identical, every preset
  finite, bounded and audible (rotating through all six sample rates and two block sizes).
* User presets: save, reload, rename, export, delete, import.
* Bus layouts: mono→stereo duplicates the input exactly; 5.1 rejected; host blocks 1 … 4096 samples.

## VST3 binary in a host — `--host-vst3`
JUCE's VST3 hosting code scanned and loaded the **built** `PHYSIKA.vst3`, then at 44.1 / 48 / 96 /
192 kHz: parameters set through the host interface, one second of audio processed (finite),
latency 60, state saved and restored (14 kB), editor opened (1200 × 800). Result: passed.
(The VST3 wrapper exposes JUCE's hidden MIDI-CC emulation parameters in addition to the 274.)

## Not done here — needs the target machines
* Windows and macOS builds, AU build, `auval`, Logic Pro, Ableton/Reaper/Cubase sessions.
* pluginval.
* Listening tests and tuning of the factory bank by ear on studio monitors.
