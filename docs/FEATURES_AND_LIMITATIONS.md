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
* Presets: 300 factory presets, 25 in each of the 12 categories, every one loudness-calibrated
  (output trim measured on a reference programme), user presets (save, overwrite, rename, delete,
  categories, import, export, limit 300), versioned XML, complete state incl. routing, modulation and
  MIDI-learn map.
* MIDI learn on every knob (right-click), mapping saved with the state.
* A/B comparison with copy (both slots saved with the session), undo/redo, GUI scaling 50–150 % (menu + free resize with fixed aspect).
* GUI: rack-style instrument look (panels, screws, aluminium rails, black knobs with white pointers,
  amber LEDs, 7-segment preset display, vertical brand strip with bypass switch), model-driven
  visualisation per module, modulation rings on knobs, activity LEDs, meters.
* Tests: DSP suite, plug-in suite (JUCE UnitTest), VST3 host-load test, GUI snapshot renderer.
* Continuous integration (GitHub Actions): Windows x64 (MSVC), macOS universal binary with `auval`,
  Linux; every job runs the test suites, the VST3 host test and pluginval at strictness 10.

## Known limitations (open items)
1. **No listening tests.** All 300 presets are checked by measurement (finite, bounded, unique,
   level-safe, loudness-trimmed), not by ear. The 48 core presets were designed individually; the
   252 extended presets were designed as compact recipes in `tools/presets/design_presets.py`
   (deliberate module/routing/parameter choices per sound) and have not been tuned by ear.
2. **No DAW session tests.** Logic Pro, Ableton Live, Cubase, Reaper, Pro Tools (AAX is not built)
   have not been tried; validation is by `auval` (passed), pluginval strictness 10 (passed on Windows,
   macOS and Linux) and JUCE's VST3 host code in CI.
3. Loudness: trims match the RMS of the reference programme. On very different material the level
   still varies by preset (measured spread on an unseen test signal: about -13 to +3 dB).
4. Routing changes (lane, order, oversampling) use a 6 ms fade-out / fade-in of the wet path
   (about 12 ms dip), not a true crossfade between two topologies.
5. Oversampling exists for Shockwave and Cavitation. Larsen's saturation is not oversampled (it is
   a soft tanh inside a band-limited loop).
6. Choice parameters (trajectory, material, oversampling, LFO wave, ...) are not modulation
   destinations.
7. MIDI-learned CCs are applied to parameters on the message thread at 30 Hz (so they show up as
   host automation). For tighter timing use the *MIDI CC* modulation source (32-sample control rate).
8. The global feedback loop has a minimum delay of 5 ms (keeps it causal at the 32-sample control
   rate).
9. Interface text uses the system sans font (no embedded font).
10. Undo transactions are closed every ~200 ms when no mouse drag is in progress, so a fast series
    of separate clicks can be merged into one undo step.
11. Refraction, Diffraction and Cavitation are physically *informed* approximations (documented in
    the source headers), not field simulations.
12. The binaries are not code-signed or notarised (needs the owner's Apple / Windows certificates).
