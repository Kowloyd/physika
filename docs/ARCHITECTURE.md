# Architecture

## Layers

```
 GUI (message thread)          Plug-in layer (JUCE)                 DSP engine (pure C++17)
 ─────────────────────         ──────────────────────────           ──────────────────────────────
 Knob / Switch / Selector ──►  APVTS parameters (274)    ─atomics─► PhysikaEngine::setParameter
 ModuleRack drag & drop   ──►  (lane / order params)                 ├─ ModulationEngine (control rate)
 Visualizer  ◄── atomics ───   PhysikaProcessor ◄──── process() ──── ├─ 12 × Module (prepare/reset/process)
 Meters      ◄── atomics ───   PresetManager, MIDI learn, A/B, undo  └─ routing, loop, globals, meters
```

* `Source/dsp` has **no JUCE dependency**. It builds and is tested on its own (`PhysikaDspTests`).
* `ParamRegistry` is the single definition of every parameter (ID, name, range, skew, unit,
  choices, modulatable flag). The APVTS layout, the engine, the GUI and the tests are all generated
  from it, so a control cannot exist without a parameter, and a parameter cannot exist without DSP.
* Each module exposes **static model functions** (e.g. `HelmholtzModule::computeModes`,
  `AbsorptionModule::designFilters`, `DispersionModule::groupDelayMs`). The visualiser calls the same
  functions the DSP uses; the Absorption test checks that the measured response equals the drawn one
  within 0.5 dB.

## Threads and real-time rules

| Thread | Does | Never does |
|---|---|---|
| Audio | reads parameter atomics, runs the engine, publishes meters, scope, telemetry and modulated values as relaxed atomics, pushes MIDI-learn events into a lock-free FIFO | allocate, lock, call the OS, touch the GUI |
| Message | GUI, preset I/O, applies MIDI-learned CC values to parameters (30 Hz timer), undo transactions | touch engine internals except atomics |

The DSP test suite overrides global `operator new` and verifies **zero heap allocations** in
`process()`, including during a topology change and with all 12 modules active.

## Signal flow

```
in ─► input gain ─┬─────────────────────────────────────────────────────────► dry (delayed 60 smp)
                  │                                                                    │
                  ▼                                                                    ▼
          + loop return ─► PRE chain ─┬─► branch A ─ gain/pan/mix/mute/solo ─┐
                                      ├─► branch B ─ …                        ├─ Σ (Sum | Equal Power | Average)
                                      ├─► branch C ─ …                        │
                                      └─► branch D ─ …                       ─┘
                                                     ─► POST chain ─► pad to 60 smp ─► topology fade
                                                     └─► loop send (DC block, tone, tanh, ≤ 90 %)
                                      wet ─► global dry/wet ─► width (M/S) ─► output gain ─► bypass xfade ─► out
```

* **Serial**: put modules in PRE (or POST). **Parallel**: put them in branches A–D.
  **Hybrid**: any mix — e.g. Absorption in PRE, Shockwave in A, Cavitation+Beating in B, Dispersion in POST.
* Order inside a lane = the module's `order` parameter. Lane and order are host parameters, so
  routing is automatable, undoable and stored in presets.
* A branch with only bypassed modules still carries its (aligned) input, which is why the default
  sum mode is *Equal Power* and *Average* is available.
* Topology changes (lane, order, oversampling factor) fade the wet path out (6 ms), switch, and fade in.
  The dry path is untouched.

## Latency

* Every module reports its current latency; only the oversampled modules have one
  (Shockwave: oversampler + 12-sample steepening stage = 12/31/36 samples; Cavitation: 0/19/24).
* The engine reports a **constant 60 samples** (sum of the module maxima) and pads every path to it:
  bypassed modules delay their dry signal by their own latency, parallel branches are aligned to the
  longest branch, the wet path is padded to 60, and the global dry path is delayed by 60.
  Tests verify sample-exact alignment of serial, parallel and hybrid layouts and of global bypass.
* Constant latency means hosts never need to re-query it when oversampling or routing changes.

## Control rate and smoothing

* The engine processes in sub-blocks of ≤ 32 samples. Per sub-block: modulation sources advance,
  modulated values are computed (normalised domain, same skew as the host), modules receive targets.
* Module base: block-rate one-pole smoothing of all continuous parameters (25 ms), linear ramps
  for wet/dry, 10 ms enable/bypass fades. Delay times are interpolated per sample inside modules.
* Results are independent of the host block size (tested with blocks of 1 … 4096 samples).

## Safety

* Every recursive state goes through `sanitize()` (NaN/Inf/denormal guard); FTZ/DAZ is set per block.
* Feedback structures (Larsen, Helmholtz feedback, Dispersion recirculation, Diffusion reflection,
  global loop) use soft limiters, DC blockers and gain ceilings; Larsen adds an AGC and resets on
  non-finite values. A hard ±16 (+24 dBFS) ceiling is applied to every module's wet output.
* 20 s fuzzing with all modules on, Larsen at 120 % and the global loop at 90 % stays finite (peak < 1).

## Persistence

* Plug-in state = APVTS tree + `stateVersion` + preset name + MIDI map (stored by parameter **ID**).
* Missing parameters fall back to defaults; unknown ones are ignored → forward/backward tolerant.
* `ParamRegistry` rule: IDs are permanent; choice lists and the modulation-destination list are
  append-only.
