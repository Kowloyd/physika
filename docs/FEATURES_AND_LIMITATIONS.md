# Implemented features and known limitations

## Implemented
* 12 independent module classes with their own parameters, prepare/reset, sample-rate handling,
  bypass, wet/dry and smoothing (see [MODULES.md](MODULES.md)).
* Hybrid routing: PRE → 4 parallel branches → POST; per-branch gain, pan, wet/dry, mute, solo;
  three sum modes; drag-and-drop ordering; routing stored as automatable parameters.
* Protected global feedback loop (5–1000 ms, tone, ≤ 90 %).
* Modulation: 4 LFOs (6 waves, phase, polarity, smoothing, free or host-synced), 2 envelope followers
  (input or output), 2 smooth random generators (free/synced), 8-step sequencer (free/synced, glide,
  length, polarity), MIDI CC source; 16 slots; 113 destinations (every continuous module parameter
  plus dry/wet, master mix, width, loop feedback, loop tone). Runs in the audio thread, independent
  of the GUI.
* Global: input gain, output gain, dry/wet, master mix (scales every module's mix), stereo width,
  latency-compensated global bypass, input/output peak meters with peak hold.
* Constant, reported latency (60 samples); mono→mono, mono→stereo, stereo→stereo, stereo→mono.
* Presets: 48 factory presets in 12 categories, user presets (save, overwrite, rename, delete,
  categories, import, export, limit 300), versioned XML, complete state incl. routing, modulation and
  MIDI-learn map.
* MIDI learn on every knob (right-click), mapping saved with the state.
* A/B comparison with copy, undo/redo, GUI scaling 50–150 % (menu + free resize with fixed aspect).
* GUI: rack-style instrument look (panels, screws, aluminium rails, black knobs with white pointers,
  amber LEDs, 7-segment preset display, vertical brand strip with bypass switch), model-driven
  visualisation per module, modulation rings on knobs, activity LEDs, meters.
* Tests: DSP suite, plug-in suite (JUCE UnitTest), VST3 host-load test, GUI snapshot renderer.

## Known limitations (open items)
1. **Factory bank: 48 presets, not 300.** The 48 are individually designed and tested; the
   remaining 252 have **not** been generated, because filling the bank with variations would
   break the "no copies" requirement. The format, categories and loader support any number.
2. **Only the Linux VST3 and Standalone were built and tested.** Windows, macOS (both
   architectures), AU, `auval` and Logic Pro have not been compiled or run; the code uses only
   portable JUCE/C++ and CMake handles universal binaries, but that is not proof — see BUILD.md.
3. pluginval has not been run.
4. Routing changes (lane, order, oversampling) use a 6 ms fade-out / fade-in of the wet path
   (≈ 12 ms dip), not a true crossfade between two topologies.
5. Oversampling exists for Shockwave and Cavitation. Larsen's saturation is not oversampled (it is
   a soft tanh inside a band-limited loop).
6. Choice parameters (trajectory, material, oversampling, LFO wave, …) are not modulation
   destinations.
7. MIDI-learned CCs are applied to parameters on the message thread at 30 Hz (so they show up as
   host automation). For tighter timing use the *MIDI CC* modulation source (32-sample control rate).
8. The A/B slots live in memory only (not saved with the session).
9. The global feedback loop has a minimum delay of 5 ms (keeps it causal at the 32-sample control
   rate).
10. Interface text uses the system sans font (no embedded font).
11. Undo transactions are closed every ~200 ms when no mouse drag is in progress, so a fast series
    of separate clicks can be merged into one undo step.
12. Refraction, Diffraction and Cavitation are physically *informed* approximations (documented in
    the source headers), not field simulations.
