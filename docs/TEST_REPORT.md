# Test report

## Continuous integration (GitHub Actions, `.github/workflows/build.yml`)

| Platform | Toolchain | Built | DSP tests | Plug-in tests | VST3 host test | pluginval (strictness 10) |
|---|---|---|---|---|---|---|
| Windows x64 | Visual Studio 18 2026, MSVC 19.52 | VST3, Standalone | 9350 / 0 failed | 49280 / 0 failed | passed (44.1–192 kHz, editor 1200×800) | **SUCCESS** |
| Linux x64 | Ubuntu 24.04, GCC | VST3, Standalone | 9350 / 0 failed | 49280 / 0 failed | passed | **SUCCESS** |
| macOS universal (arm64 + x86_64) | macOS 26, AppleClang 21 | VST3, AU, Standalone (`lipo`: x86_64 arm64) | 9350 / 0 failed | 49280 / 0 failed | passed | **SUCCESS** (VST3 and AU) + `auval`: **AU VALIDATION SUCCEEDED** |

Built plug-ins of each run are attached to the run as artifacts (Actions → run → *Artifacts*).

## DSP suite — `PhysikaDspTests` : 9350 checks, 0 failures
* Registry: 274 parameters, 113 modulation destinations, normalisation round trip, enum ↔ registry order.
* Oversampler: impulse latency exactly 0 / 19 / 24 samples, pass-band gain error < 1 %.
* Every module at 44.1 / 48 / 88.2 / 96 / 176.4 / 192 kHz with varying block sizes (1–32):
  finite and bounded, audible change, mix 0 transparent (< 1e-5), bypass **bit-exact** with the
  correct latency, master mix 0 transparent, mono input safe.
* Physics (see [MODULES.md](MODULES.md)): Doppler 0.896 … 1.131 (theory 0.896 … 1.132); interference
  −34.5 dB at 180°; dispersion arrival difference −164 / +154 samples; Shockwave alias reduction
  4x vs 1x 56.6 dB; Absorption measured response = displayed curve within 0.5 dB.
* Engine: default state = bit-exact pass-through delayed by 60 samples; serial ≡ single parallel
  branch; hybrid layout sample-aligned; branch sums linear; solo/mute; order matters for nonlinear
  chains; bypass, dry/wet, width, output gain; LFO and tempo-synced step sequencer; 20 s fuzzing with
  feedback at maximum stays finite; routing/oversampling changes while running are click-free;
  **0 heap allocations** in `process()`.
* Factory bank: 300 presets, 25 per category, every ID and range valid, no duplicate names or
  states; every preset finite and bounded; on an unseen test signal at −6 dBFS every preset stays
  within ±14 dB of the input level (measured −13.2 … +2.9 dB) and below +3 dBFS peak.

## Plug-in suite — `PhysikaPluginTests` : 49280 passed, 0 failed
* Every registry parameter exists in the APVTS with identical range/skew/default; host automation
  of all 274 parameters reaches the engine; reported latency = 60.
* 274 / 274 parameters have a bound GUI control; GUI knob → parameter → engine; drag-and-drop routing.
* State round trip incl. MIDI map; MIDI learn; undo / redo; A/B (both slots survive save/reload).
* Factory bank: 25 per category, no duplicates, all 300 finite, bounded and audible across all six
  sample rates; user presets save / reload / rename / export / delete / import.
* Bus layouts mono→stereo (exact), 5.1 rejected; host blocks 1 … 4096 samples.

## Loudness calibration
`tools/presets/calibrate.cpp` plays every preset over an 18 s reference programme (drums, plucked
strings, pad; peak −6 dBFS) and stores an output trim so the preset's RMS matches the input with
peaks below −1 dBFS (`Source/plugin/FactoryPresetsTrim.inc`, trims −16.8 … +9.8 dB).

## Not covered by automated tests
* Listening tests of the presets.
* Sessions in specific DAWs (Logic Pro, Ableton Live, Cubase, Reaper, FL Studio, Bitwig).
* Code signing / notarisation.
