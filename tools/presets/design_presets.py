#!/usr/bin/env python3
"""PHYSIKA - extended factory bank (252 presets, 21 per category).

Each entry below is a deliberate design: a module combination, a routing and settings chosen
for a sound in its category. The script only expands the compact notation into C++.
Run:  python3 tools/presets/design_presets.py  ->  Source/plugin/FactoryPresetsExtended.inc
Lanes: PRE=0, A=1, B=2, C=3, D=4, POST=5.  Mod sources: 1-4 LFO, 5-6 Env, 7-8 Random, 9 Seq, 10 CC.
"""
import os

PRE, A, B, C, D, POST = range(6)
LFO1, LFO2, LFO3, LFO4, ENV1, ENV2, RND1, RND2, SEQ, CC = range(1, 11)


def M(prefix, lane=None, order=None, **params):
    """One module: switched on, optional lane/order, parameters by their short IDs."""
    d = {prefix + "_on": 1}
    if lane is not None: d[prefix + "_lane"] = lane
    if order is not None: d[prefix + "_order"] = order
    for k, v in params.items(): d[prefix + "_" + k] = v
    return d


def G(**params):
    """Global / branch / source parameters by full ID."""
    return dict(params)


BANK = []


def P(category, name, *parts, mods=()):
    values = {}
    for p in parts: values.update(p)
    BANK.append((name, category, values, list(mods)))


# ======================================================================= ACOUSTIC PHYSICS
c = "Acoustic Physics"
P(c, "Train Platform", M("dop", speed=33, distance=4, depth=85, stereo=90), M("abs", material=0, high=50, damping=30))
P(c, "Helmholtz Jar", M("hel", freq=140, q=22, size=1.4, material=3, cavity=35, mix=55))
P(c, "Open Window Leak", M("dif", aperture=0.6, obstacle=3.0, distance=6, depth=90, edge=40), M("abs", material=4, low=40))
P(c, "Standing Wave Room", M("itf", phase=0, delay=5.8, depth=70, modulation=10, spread=20), M("abs", material=0, mid=30))
P(c, "Wood Panel Studio", M("abs", material=1, low=55, mid=30, high=20, thickness=18), M("dfs", order=11, time=14, mix=25))
P(c, "Carpeted Lounge", M("abs", material=2, low=10, mid=60, high=95, thickness=12, damping=15))
P(c, "Foam Booth", M("abs", material=5, low=25, mid=90, high=100, thickness=80, density=40))
P(c, "Glass Atrium", M("abs", material=4, low=70, mid=20, high=5), M("dfs", order=11, time=70, reflection=45, mix=40, diffusion=50))
P(c, "Brick Courtyard", M("abs", material=7, high=30, damping=25), M("dfs", order=11, time=55, scatter=80, mix=35))
P(c, "Two Rooms Apart", M("dif", aperture=0.9, obstacle=4, distance=8, depth=80), M("dfs", order=11, time=40, mix=30), M("abs", order=10, material=1, high=50))
P(c, "Beat Frequency Lab", M("bea", diff=1.0, rate=0.01, depth=100, ratio=1, stereo=0, shape=0))
P(c, "Phase Cancel Study", M("itf", phase=180, delay=0.3, depth=85, modulation=0, stereophase=20))
P(c, "Dispersive Spring Line", M("dsp", amount=80, direction=-90, freq=700, resonance=55, time=35, mix=55))
P(c, "Inversion Night Air", M("ref", gradient=90, amount=60, depth=25, density=1.2), M("abs", material=0, damping=55, order=10))
P(c, "Hot Asphalt Shimmer", M("ref", gradient=-70, amount=70, shift=60, depth=70, stereo=60))
P(c, "Shock Tube", M("shk", intensity=60, transient=40, compression=20, quality=2), M("hel", order=11, freq=95, q=10, mix=35))
P(c, "Hydrophone Bubbles", M("cav", density=55, threshold=-22, resonance=1800, collapse=60, mix=40), M("abs", material=6, high=40, order=11))
P(c, "Microphone Feedback Test", M("lar", feedback=96, freq=1250, resonance=12, stability=80, delay=8, mix=30))
P(c, "Edge Wave Study", M("dif", aperture=4, obstacle=1.0, distance=1.5, edge=100, dispersion=80, depth=100))
P(c, "Resonating Cavity Pair", M("hel", lane=A, freq=180, q=25, mix=100), M("hel", lane=A), G(bra_pan=-50),
  M("dsp", lane=B, direction=-40, mix=100), G(brb_pan=50, sum_mode=1))
P(c, "Speed Of Sound Gradient", M("ref", gradient=40, amount=90, shift=40, direction=60, stereo=80), mods=[(LFO1, "ref_gradient", 60)])

# ======================================================================= MOTION
c = "Motion"
P(c, "Highway Pass", M("dop", speed=30, distance=10, depth=80, stereo=80), M("abs", order=11, material=0, damping=35))
P(c, "Race Car Lap", M("dop", speed=85, distance=6, trajectory=1, depth=70, pitch=120))
P(c, "Drone Circling", M("dop", speed=12, distance=8, trajectory=1, stereo=100, depth=55), M("dfs", lane=POST, time=40, mix=25))
P(c, "Walking Away", M("dop", speed=2, distance=2, trajectory=3, depth=100, stereo=60), M("abs", lane=POST, high=70, damping=50))
P(c, "Incoming Rush", M("dop", speed=45, distance=3, trajectory=2, depth=100, accel=70))
P(c, "Pendulum Swing", M("dop", speed=6, distance=1.5, trajectory=4, stereo=100, depth=40, pitch=80))
P(c, "Slow Merry-Go-Round", M("dop", speed=4, distance=4, trajectory=1, stereo=90, depth=35, pitch=60), M("bea", lane=POST, diff=0.3, depth=40))
P(c, "Tremolo Rotor", M("dop", speed=25, distance=1, trajectory=1, stereo=100, depth=50, pitch=40))
P(c, "Sweeping Searchlight", M("dop", speed=8, distance=5, trajectory=1, stereo=100), mods=[(LFO1, "dop_direction", 100)])
P(c, "Wobbling Source", M("dop", speed=15, distance=3, trajectory=4, pitch=150, accel=50), mods=[(RND1, "dop_speed", 30)])
P(c, "Passing Crowd", M("dop", lane=A, speed=3, distance=3), G(bra_pan=-60), M("dop", lane=A),
  M("ref", lane=B, amount=60, stereo=80), G(brb_pan=60), M("dfs", lane=POST, mix=30, time=60))
P(c, "Air Current Drift", M("ref", amount=55, shift=55, depth=60, stereo=90, gradient=20), mods=[(LFO2, "ref_direction", 80)], )
P(c, "Rising Gust", M("ref", amount=85, gradient=-50, shift=70, depth=90), M("abs", lane=POST, high=30, damping=20), mods=[(ENV1, "ref_shift", 40)])
P(c, "Orbit Of Echoes", M("dop", speed=10, distance=6, trajectory=1, stereo=100), M("dfs", order=11, time=90, reflection=55, mix=40))
P(c, "Elevator Shaft", M("dop", speed=4, distance=4, trajectory=2, depth=45), M("hel", order=11, freq=75, q=8, size=2, mix=40))
P(c, "Doppler Vibrato", M("dop", speed=3, distance=1, trajectory=1, pitch=200, stereo=30, depth=10))
P(c, "Motion Sickness", M("dop", speed=20, distance=2, trajectory=4, pitch=170), M("itf", lane=POST, offset=0.4, depth=60), mods=[(LFO3, "dop_speed", 40)])
P(c, "Distant Freight", M("dop", speed=18, distance=40, depth=100, stereo=40), M("abs", order=11, material=0, high=100, damping=80))
P(c, "Spinning Top", M("dop", speed=60, distance=1, trajectory=1, stereo=100, pitch=60, depth=20), M("bea", lane=POST, diff=6, depth=50))
P(c, "Tempo Synced Orbit", M("dop", speed=10, distance=3, trajectory=1, stereo=100), G(lfo1_sync=1, lfo1_div=14), mods=[(LFO1, "dop_direction", 100)])
P(c, "Bird Flyover", M("dop", speed=16, distance=5, depth=75, stereo=90, accel=30), M("dfs", lane=POST, time=25, mix=20, width=150))

# ======================================================================= RESONANCE
c = "Resonance"
P(c, "Clay Pot Ring", M("hel", freq=260, q=16, material=3, cavity=45, damping=35, mix=55))
P(c, "Plastic Tube", M("hel", freq=410, q=14, material=4, cavity=70, mix=50))
P(c, "Metal Drum Shell", M("hel", freq=190, q=30, material=2, cavity=90, damping=15, mix=50), M("shk", order=11, intensity=20, mix=40))
P(c, "Wine Glass", M("hel", freq=880, q=55, material=1, cavity=60, damping=5, feedback=30, mix=45))
P(c, "Big Bottle Choir", M("hel", freq=110, q=20, size=2.5, material=1, mix=60), mods=[(LFO1, "hel_freq", 25)])
P(c, "Hollow Log", M("hel", freq=150, q=11, material=0, cavity=55, damping=40, mix=50), M("abs", order=11, material=1, high=35))
P(c, "Ringing Room Mode", M("lar", feedback=90, freq=180, resonance=20, stability=85, delay=30, mix=30))
P(c, "Feedback Flute", M("lar", feedback=101, freq=1760, resonance=24, stability=75, delay=4, damping=50, mix=35))
P(c, "Resonant Chirp", M("dsp", amount=90, direction=-80, freq=300, resonance=85, time=20, mix=50))
P(c, "Cavity Envelope", M("hel", freq=300, q=18, mix=55), mods=[(ENV1, "hel_freq", 50)])
P(c, "Stepped Resonator", M("hel", freq=220, q=28, material=2, mix=60), G(seq_div=6, seq_smooth=5), mods=[(SEQ, "hel_freq", 70)])
P(c, "Dual Bodies", M("hel", lane=A, freq=120, q=12, mix=100), G(bra_pan=-45), M("dsp", lane=B, direction=-60, freq=900, mix=100), G(brb_pan=45))
P(c, "Singing Bowl", M("hel", freq=520, q=60, material=2, cavity=100, damping=0, feedback=60, mix=40), M("bea", lane=POST, diff=1.4, depth=60))
P(c, "Tuned Pipes", M("hel", freq=330, q=35, material=2, mix=50), M("itf", lane=POST, phase=0, delay=3.03, depth=60, modulation=0))
P(c, "Resonance Swarm", M("hel", freq=400, q=30, mix=50), mods=[(RND1, "hel_freq", 40), (RND2, "hel_q", 30)])
P(c, "Low Body Thump", M("hel", freq=60, q=8, size=1.6, material=0, damping=50, mix=45))
P(c, "Larsen Organ", M("lar", feedback=103, freq=440, resonance=26, stability=65, delay=2.3, mix=40), mods=[(SEQ, "lar_freq", 30)])
P(c, "Boxed Resonance", M("hel", freq=240, q=12, cavity=80, material=4, mix=45), M("dfs", order=11, time=6, mix=30, diffusion=80))
P(c, "Glass Harp Feedback", M("hel", freq=1100, q=45, material=1, feedback=80, mix=40), mods=[(LFO2, "hel_feedback", 15)])
P(c, "Resonant Absorber", M("abs", material=6, low=90, mid=40), M("hel", order=11, freq=150, q=15, mix=40))
P(c, "Sympathetic Strings", M("hel", lane=A, freq=196, q=40, material=2), M("hel", lane=A), M("lar", lane=B, feedback=92, freq=294, resonance=28, stability=90), G(sum_mode=1, brb_gain=-6))

# ======================================================================= EXPERIMENTAL
c = "Experimental"
P(c, "Particle Accelerator", M("dop", speed=110, distance=1, trajectory=1, pitch=200), M("dsp", order=11, direction=90, mix=50))
P(c, "Quantum Foam", M("cav", density=100, threshold=-38, resonance=9000, random=100, micro=80, mix=55), M("bea", lane=POST, diff=23, depth=50))
P(c, "Inverse Echo Medium", M("dsp", amount=100, direction=100, freq=1500, spread=4, resonance=70, time=80, mix=60))
P(c, "Granular Refraction", M("ref", amount=100, shift=100, depth=100), mods=[(RND1, "ref_shift", 60), (RND2, "ref_density", 60)])
P(c, "Frequency Shift Ghost", M("itf", offset=-3.5, depth=90, delay=12, modulation=50, mix=60))
P(c, "Interference Arpeggio", M("itf", delay=6, depth=100, modulation=0), G(seq_div=3, seq_smooth=0), mods=[(SEQ, "itf_delay", 80)])
P(c, "Unstable Cavity", M("hel", freq=500, q=50, feedback=90, mix=55), mods=[(RND1, "hel_freq", 60)])
P(c, "Absorbing Shockwave", M("shk", intensity=90, fold=40, quality=2), M("abs", order=11, material=5, high=100, mid=60))
P(c, "Diffracted Chaos", M("dif", aperture=0.05, obstacle=9, distance=0.5, depth=100, dispersion=100), mods=[(RND1, "dif_aperture", 50)])
P(c, "Self-Oscillating Space", M("dfs", reflection=100, diffusion=90, time=30, mix=60), G(loop_fb=70, loop_time=40, loop_tone=40))
P(c, "Envelope Bubbles", M("cav", density=70, mix=55), mods=[(ENV1, "cav_density", 60), (ENV1, "cav_resonance", 40)])
P(c, "Beat Mangler", M("bea", diff=27, depth=100, shape=60, ratio=3.7), M("shk", lane=POST, fold=50, mix=50))
P(c, "Chirp Cascade", M("dsp", lane=A, direction=-100, freq=250, mix=100), M("dsp", lane=B, direction=100, freq=2500, mix=100), G(sum_mode=1))
P(c, "Wobbling Medium", M("ref", amount=60, density=6, depth=50), mods=[(LFO1, "ref_density", 50)], )
P(c, "Larsen Glitch", M("lar", feedback=110, delay=1, resonance=3, saturation=90, stability=40, mix=45), mods=[(RND1, "lar_freq", 70)])
P(c, "Phase Rotation Field", M("itf", offset=0.15, depth=100, delay=0, stereophase=180, mix=100))
P(c, "Random Walls", M("dfs", time=60, mix=50), M("abs", order=0), mods=[(RND1, "abs_high", 70), (RND2, "dfs_scatter", 70)])
P(c, "Modulated Obstacle", M("dif", obstacle=5, depth=100), mods=[(LFO1, "dif_obstacle", 80)])
P(c, "Triple Phenomenon", M("dop", lane=A, trajectory=4, speed=10), M("cav", lane=B, density=80), M("dsp", lane=C, direction=-70), G(sum_mode=2))
P(c, "Sidechained Medium", M("ref", amount=70, depth=70), M("bea", lane=POST, depth=70), mods=[(ENV2, "ref_amount", -60), (ENV2, "bea_depth", -60)])
P(c, "Seq Shock Steps", M("shk", intensity=50, quality=2), G(seq_div=6), mods=[(SEQ, "shk_intensity", 60), (SEQ, "shk_fold", 40)])

# ======================================================================= CINEMATIC
c = "Cinematic"
P(c, "Canyon Echo", M("dfs", time=150, reflection=60, scatter=70, mix=40), M("abs", order=11, material=7, high=60, damping=60), G(loop_fb=45, loop_time=420, loop_tone=35))
P(c, "Underwater Scene", M("abs", material=6, high=100, mid=60, damping=90), M("cav", order=11, density=30, threshold=-30, resonance=900, mix=35))
P(c, "Spaceship Fly-By", M("dop", speed=100, distance=15, pitch=170, depth=95), M("dsp", order=11, direction=-60, mix=40))
P(c, "Heartbeat Tension", M("bea", diff=1.1, depth=90, shape=60), M("abs", lane=POST, high=60), G(drywet=85))
P(c, "Explosion Aftermath", M("shk", intensity=80, transient=90, quality=2), M("dfs", order=11, time=130, reflection=65, mix=50, width=170))
P(c, "Ghost Corridor", M("dif", aperture=0.4, obstacle=3, distance=10), M("dfs", order=11, time=90, mix=45), M("itf", lane=POST, offset=-0.6, depth=50))
P(c, "Slow Approach Horror", M("dop", speed=1.5, trajectory=2, distance=4, depth=55), M("bea", order=11, diff=0.5, depth=70), M("abs", lane=POST, high=50))
P(c, "Epic Hall", M("dfs", time=140, diffusion=85, density=100, reflection=55, width=180, mix=45))
P(c, "Distant Battle", M("abs", material=0, high=95, damping=85), M("ref", order=11, amount=60, depth=60, gradient=60), M("dfs", lane=POST, time=110, mix=40))
P(c, "Through The Door", M("dif", aperture=0.8, obstacle=2.1, distance=3, depth=100), M("abs", order=11, material=1, high=60))
P(c, "Rising Dread", M("dsp", direction=-80, resonance=70, mix=50), M("bea", lane=POST, diff=0.3, depth=60), mods=[(LFO1, "dsp_freq", 50)], )
P(c, "Wide Panorama", M("dfs", width=200, time=70, mix=35), M("ref", order=0, stereo=100, amount=40, depth=30))
P(c, "Time Freeze", M("dsp", amount=100, direction=-100, resonance=95, time=150, mix=65), G(loop_fb=50, loop_time=600, loop_tone=50))
P(c, "Submarine Sonar", M("lar", feedback=95, freq=1100, resonance=28, delay=180, stability=85, mix=30), M("abs", lane=POST, material=6, high=80))
P(c, "Storm Front", M("ref", amount=90, gradient=-80, shift=80, depth=90), M("dfs", lane=POST, time=120, mix=40), mods=[(RND1, "ref_amount", 30)])
P(c, "Memory Flashback", M("itf", offset=0.25, delay=9, depth=80), M("dfs", order=11, time=60, mix=45), M("abs", lane=POST, high=55, damping=40))
P(c, "Monster Breath", M("hel", freq=70, q=6, size=3, mix=50), M("cav", order=11, threshold=-34, density=40, resonance=500, turbulence=90, mix=30))
P(c, "Trailer Impact", M("shk", intensity=75, threshold=-24, compression=70, transient=100, harmonics=30, quality=2), M("dfs", lane=POST, time=90, mix=30))
P(c, "Lost Signal", M("ref", amount=80, density=4, shift=70), M("bea", lane=POST, diff=9, shape=40, depth=70), M("abs", lane=POST, high=60))
P(c, "Alien Landscape", M("bea", diff=0.8, ratio=2.7, depth=90), M("dsp", order=11, direction=70, mix=40), M("dfs", lane=POST, time=100, mix=40))
P(c, "Final Shot Echo", M("dfs", time=150, reflection=70, mix=45, width=160), G(loop_fb=60, loop_time=750, loop_tone=30))

# ======================================================================= SOUND DESIGN
c = "Sound Design"
P(c, "Robot Voice", M("bea", diff=35, depth=100, ratio=1, shape=30), M("hel", lane=POST, freq=900, q=6, mix=40))
P(c, "Telephone Through Wall", M("dif", aperture=0.06, obstacle=0.5, depth=90), M("abs", order=11, material=7, low=70))
P(c, "Radio Tuning", M("itf", offset=12, depth=100, delay=1), mods=[(RND1, "itf_offset", 60)])
P(c, "Laser Zap", M("dsp", amount=100, direction=-100, freq=3000, resonance=50, time=5, mix=80))
P(c, "Force Field", M("bea", diff=15, depth=80, shape=50), M("lar", lane=POST, feedback=80, freq=2200, mix=25))
P(c, "Magnetic Hum", M("hel", freq=50, q=40, material=2, feedback=40, mix=35), M("bea", order=11, diff=2, depth=60))
P(c, "Creaking Door", M("lar", feedback=92, freq=700, resonance=10, saturation=70, delay=3, mix=40), mods=[(ENV1, "lar_freq", 50)])
P(c, "Water Drops", M("cav", density=35, threshold=-28, collapse=85, resonance=2200, micro=20, random=70, mix=55))
P(c, "Glass Shatter Layer", M("cav", density=100, collapse=100, micro=100, resonance=8000, mix=50), M("hel", lane=POST, material=1, freq=2000, q=30, mix=30))
P(c, "Engine Room", M("hel", freq=85, q=10, material=2, mix=40), M("shk", order=11, saturation=60, intensity=40), M("bea", lane=POST, diff=3.3, depth=60))
P(c, "Cartoon Spring", M("dsp", amount=100, direction=-100, freq=500, resonance=80, time=12, mix=60))
P(c, "Wind Tunnel", M("ref", amount=100, shift=90, depth=100, stereo=100), M("abs", lane=POST, high=40), mods=[(RND1, "ref_gradient", 70)])
P(c, "Sci-Fi Door", M("dop", speed=50, distance=1, trajectory=3, pitch=200), M("dsp", order=11, direction=-70, freq=1200, mix=50))
P(c, "Monster Growl", M("shk", intensity=90, fold=60, harmonics=60, quality=2), M("hel", order=11, freq=110, q=6, mix=40))
P(c, "Toy Megaphone", M("dif", aperture=0.08, obstacle=0.2), M("shk", order=11, saturation=80), M("hel", lane=POST, freq=1300, q=5, mix=40))
P(c, "Haunted Music Box", M("bea", diff=0.6, depth=60), M("itf", order=11, offset=-0.3, depth=40), M("dfs", lane=POST, time=80, mix=40))
P(c, "Metal Pipe Hit", M("hel", freq=620, q=50, material=2, cavity=100, mix=55))
P(c, "Rubber Room", M("abs", material=5, low=40, mid=60, high=70, thickness=120), M("hel", order=11, material=4, freq=180, q=4, mix=30))
P(c, "Electric Arc", M("cav", density=90, threshold=-36, micro=100, resonance=11000, turbulence=100, mix=50), M("lar", lane=POST, feedback=70, freq=3500, mix=20))
P(c, "Hologram Flicker", M("itf", offset=8, depth=90), M("bea", order=11, diff=20, shape=80, depth=90), mods=[(RND1, "bea_diff", 40)])
P(c, "Time Stretch Smear", M("dsp", direction=-60, amount=90, time=100, resonance=60, mix=60), M("dfs", order=11, time=50, mix=40))

# ======================================================================= AMBIENT
c = "Ambient"
P(c, "Snowfield", M("abs", material=6, high=80, damping=50), M("dfs", order=11, time=130, diffusion=90, random=80, mix=55, width=170))
P(c, "Slow Tide", M("ref", amount=40, depth=40, stereo=70), M("dfs", lane=POST, time=110, mix=45), G(lfo1_rate=0.04), mods=[(LFO1, "ref_gradient", 70)])
P(c, "Cathedral Mist", M("dfs", time=150, reflection=75, diffusion=85, mix=50), M("abs", order=11, material=7, high=55), G(loop_fb=35, loop_time=900, loop_tone=40))
P(c, "Drifting Clouds", M("dop", speed=1, distance=10, trajectory=1, stereo=100, depth=20, pitch=50), M("dfs", order=11, time=120, mix=50))
P(c, "Glass Garden", M("hel", material=1, freq=1300, q=40, mix=35), M("dfs", order=11, time=100, mix=45), M("bea", lane=POST, diff=0.25, depth=40))
P(c, "Deep Ocean Bed", M("abs", material=3, high=100, mid=70, damping=80), M("dfs", order=11, time=150, mix=55), M("bea", lane=POST, diff=0.1, depth=50))
P(c, "Evening Breeze", M("ref", amount=50, shift=40, depth=50, stereo=90), M("abs", order=11, high=40, damping=30))
P(c, "Warm Blanket", M("abs", material=3, high=75, mid=30), M("dfs", order=11, time=40, mix=35))
P(c, "Shimmer Field", M("dsp", direction=90, amount=70, mix=40), M("dfs", order=11, time=140, mix=50, width=190), M("bea", lane=POST, diff=0.4, depth=30))
P(c, "Breathing Room", M("dfs", time=80, mix=40), mods=[(LFO1, "dfs_mix", 25), (LFO2, "dfs_time", 30)])
P(c, "Distant Bells", M("hel", material=2, freq=700, q=50, mix=40), M("abs", order=11, high=80, damping=70), M("dfs", lane=POST, time=130, mix=50))
P(c, "Frozen Lake", M("dsp", direction=-50, freq=2000, resonance=40, mix=40), M("dfs", order=11, time=150, mix=50), M("abs", lane=POST, low=40))
P(c, "Soft Focus", M("abs", high=60, damping=40), M("itf", order=11, depth=30, offset=0.08, delay=8))
P(c, "Night Forest", M("ref", gradient=80, amount=50, depth=30), M("dfs", order=11, time=90, scatter=90, mix=45), M("cav", lane=POST, density=10, threshold=-40, mix=20))
P(c, "Endless Drone", M("dfs", reflection=85, time=150, mix=50), G(loop_fb=65, loop_time=1000, loop_tone=25))
P(c, "Rain On Glass", M("cav", density=25, threshold=-36, resonance=4500, collapse=70, micro=30, mix=30), M("abs", lane=POST, material=4, low=50))
P(c, "Hazy Horizon", M("ref", amount=60, density=2, depth=50), M("abs", order=11, high=70, damping=60), M("dfs", lane=POST, time=120, mix=45))
P(c, "Aurora", M("bea", diff=0.15, ratio=1.5, depth=70, stereo=2), M("dfs", lane=POST, time=140, mix=50, width=200))
P(c, "Cave Drips", M("cav", density=15, threshold=-34, resonance=1600, mix=35), M("dfs", lane=POST, time=110, reflection=55, mix=50))
P(c, "Parallel Clouds", M("dfs", lane=A, time=150, mix=100), G(bra_pan=-70), M("ref", lane=B, amount=50), M("dsp", lane=B, direction=-40), G(brb_pan=70, sum_mode=1))
P(c, "Slow Bloom", M("dfs", time=120, mix=45), M("abs", order=0), mods=[(ENV2, "dfs_mix", 40), (ENV2, "abs_high", -50)])

# ======================================================================= PERCUSSION
c = "Percussion"
P(c, "Tight Snare Room", M("shk", transient=60, compression=40, mix=60), M("dfs", order=11, time=8, mix=20))
P(c, "Wooden Box Kit", M("hel", freq=210, q=9, material=0, damping=45, mix=40), M("abs", order=11, material=1))
P(c, "Metal Bin Kit", M("hel", freq=310, q=25, material=2, cavity=80, mix=45))
P(c, "Clay Drum Body", M("hel", freq=130, q=10, material=3, mix=45), M("shk", order=11, transient=40, mix=50))
P(c, "Transient Shaper Hard", M("shk", transient=100, compression=0, intensity=10, saturation=0, mix=100))
P(c, "Parallel Smash", M("shk", lane=A, intensity=70, compression=100, threshold=-30, mix=100), G(bra_gain=-6), M("abs", lane=B, mix=0), G(sum_mode=0))
P(c, "Lo-Fi Room Drums", M("abs", material=2, high=80), M("shk", order=11, saturation=60, intensity=40), M("dfs", lane=POST, time=15, mix=25))
P(c, "Gated Hall", M("dfs", time=60, reflection=60, mix=45), M("bea", lane=POST, diff=4, shape=100, depth=100, mix=60))
P(c, "Bubble Hats", M("cav", density=70, threshold=-30, resonance=6000, micro=60, mix=40))
P(c, "Tom Resonator", M("hel", freq=110, q=14, size=1.1, mix=45), mods=[(ENV1, "hel_freq", -30)])
P(c, "Stepped Kit Tuning", M("hel", freq=180, q=18, mix=45), G(seq_div=3, seq_smooth=0), mods=[(SEQ, "hel_freq", 50)])
P(c, "Distant Drum Line", M("abs", high=80, damping=60), M("dfs", order=11, time=100, mix=45), M("ref", lane=POST, amount=50, depth=40))
P(c, "Sonic Clap", M("dsp", direction=-90, freq=1800, resonance=40, time=10, mix=40), M("shk", order=0, transient=60))
P(c, "Slap Echo Room", M("dfs", time=90, diffusion=10, density=10, reflection=40, mix=35))
P(c, "Marching Doppler", M("dop", speed=3, distance=3, depth=70), M("dfs", lane=POST, time=50, mix=30))
P(c, "Bottle Percussion", M("hel", freq=480, q=30, material=1, mix=50), M("cav", order=11, density=20, mix=30))
P(c, "Shaker Spread", M("dfs", width=200, scatter=100, time=10, mix=40), M("itf", order=0, stereophase=180, depth=40, delay=0.5))
P(c, "Dub Snare Spring", M("dsp", direction=-90, resonance=70, time=40, mix=40), M("abs", order=11, high=50))
P(c, "Crushed Room", M("dfs", time=30, mix=50), M("shk", order=11, intensity=80, compression=90, threshold=-35, quality=2))
P(c, "Hand Drum Body", M("hel", freq=95, q=7, material=0, damping=55, mix=40), M("dif", order=11, obstacle=0.6, depth=40))
P(c, "Percussion Under Glass", M("abs", material=4, low=60), M("dif", order=11, aperture=0.2, obstacle=1, depth=80), M("hel", lane=POST, material=1, freq=900, q=20, mix=25))

# ======================================================================= ELECTRONIC
c = "Electronic"
P(c, "Ducked Space", M("dfs", time=60, reflection=50, mix=60), M("abs", order=11, high=40), mods=[(ENV1, "dfs_mix", -60)])
P(c, "Synced Ping Pong", M("itf", delay=30, depth=90, spread=100, stereophase=180, mix=60), G(lfo1_sync=1, lfo1_div=6), mods=[(LFO1, "itf_phase", 50)])
P(c, "Formant Sequencer", M("hel", freq=700, q=8, mix=60), G(seq_div=3, seq_smooth=15), mods=[(SEQ, "hel_freq", 60)])
P(c, "Bit Folder", M("shk", fold=90, intensity=20, quality=2, mix=70))
P(c, "Wobble Bass", M("hel", freq=200, q=10, mix=70), G(lfo1_sync=1, lfo1_div=6), mods=[(LFO1, "hel_freq", 60)])
P(c, "Acid Resonance", M("lar", feedback=88, freq=900, resonance=18, saturation=80, delay=2, mix=40), mods=[(ENV1, "lar_freq", 60)])
P(c, "Phaser Sweep", M("itf", delay=1.5, depth=95, modulation=60, spread=50, mix=100), mods=[(LFO2, "itf_delay", 40)])
P(c, "Trance Gate", M("bea", diff=8, shape=100, depth=100, ratio=1, mix=100))
P(c, "Glitch Stutter", M("dsp", direction=-100, time=10, resonance=90, mix=60), mods=[(RND1, "dsp_mix", 60)])
P(c, "Detuned Supersaw Space", M("bea", diff=0.7, ratio=1.5, depth=90, stereo=3), M("dfs", lane=POST, time=60, mix=30))
P(c, "Club Stereo Widener", M("itf", delay=12, stereophase=180, depth=40, spread=100, mix=50), G(width=150))
P(c, "Techno Rumble", M("dfs", time=40, reflection=60, mix=40), M("abs", order=11, high=100, mid=60), M("shk", lane=POST, saturation=60, mix=50))
P(c, "Synth Pluck Body", M("hel", freq=500, q=20, mix=40), M("dsp", order=11, direction=-60, mix=30))
P(c, "Random Filter Steps", M("abs", mix=100), G(rnd1_sync=1, rnd1_div=6, rnd1_smooth=0), mods=[(RND1, "abs_high", 80)])
P(c, "Euclidean Shock", M("shk", intensity=60, quality=2), G(seq_div=3, seq_s1=100, seq_s2=0, seq_s3=0, seq_s4=100, seq_s5=0, seq_s6=100, seq_s7=0, seq_s8=0), mods=[(SEQ, "shk_mix", 80)])
P(c, "Riser Sweep", M("dsp", direction=90, mix=50), G(lfo1_wave=2, lfo1_rate=0.12), mods=[(LFO1, "dsp_freq", 70)])
P(c, "Electro Comb", M("itf", delay=3.4, depth=100, modulation=0, phase=0, mix=100))
P(c, "Vocoder Bands", M("bea", diff=40, ratio=4, depth=100, shape=20), M("abs", lane=POST, material=5, low=80))
P(c, "Downtempo Space", M("dfs", time=70, mix=35), M("ref", order=0, amount=30, depth=30), G(lfo1_sync=1, lfo1_div=15), mods=[(LFO1, "dfs_mix", 20)])
P(c, "Hard Clip Drive", M("shk", intensity=100, saturation=100, threshold=-6, compression=0, quality=2, mix=80))
P(c, "Resonant Pulse", M("lar", feedback=97, freq=150, resonance=10, delay=60, stability=70, mix=40), G(lfo1_sync=1, lfo1_div=9), mods=[(LFO1, "lar_feedback", 20)])

# ======================================================================= INDUSTRIAL
c = "Industrial"
P(c, "Foundry", M("shk", intensity=60, saturation=60, quality=2), M("dfs", order=11, time=110, mix=40), M("hel", lane=POST, material=2, freq=120, mix=30))
P(c, "Conveyor Belt", M("bea", diff=5, shape=60, depth=90), M("hel", order=11, material=2, freq=240, mix=35))
P(c, "Compressor Hiss", M("cav", density=100, threshold=-40, turbulence=100, resonance=12000, micro=10, mix=45))
P(c, "Hydraulic Press", M("shk", intensity=90, compression=100, threshold=-30, transient=80), M("hel", order=11, freq=60, q=6, mix=40))
P(c, "Rusted Tank", M("hel", freq=95, q=35, material=2, cavity=100, feedback=50, mix=50), M("shk", lane=POST, fold=30, mix=40))
P(c, "Generator Hum", M("lar", feedback=94, freq=100, resonance=30, delay=10, stability=85, mix=30), M("bea", order=11, diff=1.5))
P(c, "Metal Corridor", M("dfs", time=60, diffusion=30, reflection=70, mix=45), M("hel", order=0, material=2, freq=400, q=30, mix=30))
P(c, "Grinder", M("shk", fold=70, harmonics=80, quality=2), M("cav", order=11, density=80, turbulence=90, mix=40))
P(c, "Air Duct", M("hel", freq=160, q=12, material=4, size=3, mix=40), M("ref", order=11, amount=70, shift=50))
P(c, "Steam Hammer", M("shk", transient=100, intensity=70), M("cav", order=11, threshold=-26, density=90, resonance=7000, mix=40))
P(c, "Broken Speaker", M("shk", fold=50, saturation=90, harmonics=-80, quality=0), M("dif", order=11, aperture=0.05, obstacle=0.3))
P(c, "Factory Larsen", M("lar", feedback=105, freq=330, saturation=90, stability=50, delay=70, mix=45))
P(c, "Chain Rattle", M("cav", density=80, threshold=-24, collapse=100, micro=100, resonance=3000, mix=50), M("dfs", lane=POST, time=30, mix=30))
P(c, "Sheet Metal Plate", M("dsp", direction=80, freq=1500, spread=3.5, resonance=70, mix=50), M("hel", order=0, material=2, freq=800, q=20, mix=30))
P(c, "Turbine Spin", M("dop", speed=70, distance=1, trajectory=1, pitch=100, stereo=100), M("shk", order=11, saturation=50))
P(c, "Welding Sparks", M("cav", density=100, threshold=-38, micro=100, resonance=10000, collapse=90, mix=55))
P(c, "Pressure Leak", M("cav", density=60, turbulence=100, resonance=5000), M("lar", order=11, feedback=85, freq=4000, mix=25))
P(c, "Iron Lung", M("hel", freq=75, q=9, size=2.5, mix=45), mods=[(LFO1, "hel_size", 30)], )
P(c, "Machine Shop", M("shk", lane=A, intensity=60), M("hel", lane=B, material=2, freq=500, q=30), M("dfs", lane=POST, time=70, mix=35), G(sum_mode=1))
P(c, "Corroded Signal", M("bea", diff=13, depth=80), M("shk", order=11, fold=40, quality=2), M("abs", lane=POST, material=7, high=40))
P(c, "Industrial Pulse", M("lar", feedback=99, freq=600, resonance=8, delay=150, stability=60, mix=40), M("shk", lane=POST, saturation=70, mix=50))

# ======================================================================= DESTRUCTION
c = "Destruction"
P(c, "Meltdown", M("shk", intensity=100, fold=100, harmonics=100, quality=2), M("lar", order=11, feedback=100, saturation=100, mix=40))
P(c, "Shattered Reality", M("cav", density=100, collapse=100, micro=100, threshold=-38, mix=70), M("dsp", order=11, direction=-100, mix=50))
P(c, "Obliterator", M("shk", intensity=100, threshold=-40, compression=100, saturation=100, quality=2, mix=100))
P(c, "Feedback Inferno", M("lar", feedback=115, saturation=100, stability=20, delay=40), G(loop_fb=70, loop_time=200))
P(c, "Implosion", M("dop", speed=120, trajectory=2, distance=1, pitch=200), M("shk", order=11, intensity=100, transient=100, quality=2))
P(c, "Data Corruption", M("bea", diff=40, shape=100, ratio=4), M("shk", order=11, fold=100, quality=0), mods=[(RND1, "bea_diff", 70)])
P(c, "Crushing Depth", M("cav", threshold=-40, density=100, turbulence=100, resonance=400), M("abs", lane=POST, high=100, damping=100))
P(c, "Torn Speaker", M("shk", fold=100, harmonics=-100, saturation=100, quality=0), M("dif", order=11, aperture=0.02, obstacle=0.1))
P(c, "Chaos Engine", M("lar", feedback=112, stability=30, saturation=90), M("cav", order=11, density=90), mods=[(RND1, "lar_freq", 80), (RND2, "lar_delay", 60)])
P(c, "Wall Of Noise", M("cav", density=100, threshold=-40, turbulence=100, micro=100, resonance=8000), M("dfs", lane=POST, time=40, reflection=90, mix=60))
P(c, "Blown Fuse", M("shk", intensity=100, saturation=100), mods=[(SEQ, "shk_mix", 100)], )
P(c, "Atomized", M("cav", density=100, random=100), M("dsp", order=11, direction=100, resonance=100, mix=60), M("ref", lane=POST, shift=100, amount=100))
P(c, "Crusher Parallel", M("shk", lane=A, fold=100, intensity=100, quality=2), M("cav", lane=B, density=100, threshold=-40), G(sum_mode=0, bra_gain=-6, brb_gain=-6))
P(c, "Screaming Metal", M("lar", feedback=110, freq=2600, resonance=25, saturation=100), M("hel", order=11, material=2, freq=1300, q=50, mix=40))
P(c, "Detonation Chain", M("shk", transient=100, intensity=100, quality=2), M("dsp", order=11, direction=-100, time=80, resonance=80, mix=50))
P(c, "Total Interference", M("itf", offset=20, depth=100, delay=0.1, phase=180), M("shk", order=11, fold=80))
P(c, "Broken Physics", M("dop", speed=120, trajectory=4, pitch=200, distance=1), M("ref", order=11, amount=100, shift=100), M("cav", lane=POST, density=100))
P(c, "Overdriven Room", M("dfs", time=80, reflection=95, mix=60), M("shk", lane=POST, saturation=100, intensity=80))
P(c, "Rupture", M("shk", intensity=100, threshold=-36, harmonics=100, quality=2), M("cav", order=11, collapse=100, density=100), mods=[(ENV1, "cav_density", 50)])
P(c, "Grind To Dust", M("shk", fold=100, quality=2), M("abs", order=11, material=5, high=100), M("cav", lane=POST, density=80, turbulence=100))
P(c, "Final Collapse", M("lar", feedback=120, stability=10, saturation=100), M("shk", order=11, intensity=100, quality=2), G(loop_fb=80, loop_time=150))

# ======================================================================= SPATIAL EFFECTS
c = "Spatial Effects"
P(c, "Small Room", M("dfs", time=10, mix=30, diffusion=60), M("abs", order=11, material=1, high=40))
P(c, "Medium Hall", M("dfs", time=45, mix=35, reflection=40))
P(c, "Large Stadium", M("dfs", time=150, reflection=50, scatter=90, mix=40, width=190), M("abs", order=11, material=0, damping=70))
P(c, "Behind Curtain", M("abs", material=3, high=90, mid=60), M("dif", order=11, aperture=1.0, obstacle=2))
P(c, "Next Room Over", M("dif", aperture=0.05, obstacle=3, distance=4, depth=100), M("abs", order=11, material=7, high=70))
P(c, "Open Field", M("abs", damping=40), M("ref", order=11, amount=40, gradient=30, depth=20))
P(c, "Haas Widener", M("itf", delay=15, depth=60, stereophase=0, spread=100, modulation=0, mix=50), G(width=140))
P(c, "Mono To Wide", M("dfs", width=200, time=6, mix=40, diffusion=70), M("itf", order=0, stereophase=180, spread=100, depth=30))
P(c, "Circling Listener", M("dop", speed=6, distance=2, trajectory=1, stereo=100, depth=40, pitch=30))
P(c, "Corner Placement", M("dif", obstacle=1, aperture=4, distance=2, dispersion=100), G(width=130))
P(c, "Tunnel", M("hel", freq=90, q=5, size=3, mix=30), M("dfs", order=11, time=70, diffusion=30, reflection=60, mix=45))
P(c, "Balcony View", M("dif", aperture=2, obstacle=1.2, distance=12), M("dfs", order=11, time=90, mix=40), M("abs", lane=POST, high=50))
P(c, "Underground Car Park", M("dfs", time=120, reflection=65, diffusion=40, mix=45), M("abs", order=11, material=0, low=30))
P(c, "Near And Far", M("dif", lane=A, obstacle=0.3, depth=20), G(bra_pan=-30), M("dfs", lane=B, time=100, mix=100), M("abs", lane=B, high=80, damping=60), G(brb_pan=30, brb_gain=-3))
P(c, "Rotating Speaker", M("dop", speed=18, distance=1, trajectory=1, stereo=100, depth=60, pitch=50), M("abs", lane=POST, high=30))
P(c, "Valley Echo", M("dfs", time=150, density=20, diffusion=20, reflection=50, mix=35), G(loop_fb=40, loop_time=650, loop_tone=40))
P(c, "Elevated Inversion", M("ref", gradient=100, amount=90, depth=20, direction=50))
P(c, "Shadow Zone", M("ref", gradient=-100, amount=90, depth=30), M("abs", order=11, high=40))
P(c, "Diffuse Surround", M("dfs", width=180, scatter=100, random=80, time=50, mix=45), M("ref", order=0, stereo=100, amount=30))
P(c, "Close Mic Presence", M("abs", material=5, low=0, mid=0, high=0, damping=0), M("hel", order=11, freq=1800, q=1, mix=15), G(width=110))
P(c, "Three Room Blend", M("dfs", lane=A, time=12, mix=100), M("dfs", lane=A), M("abs", lane=B, material=3, high=80), M("dif", lane=C, obstacle=3), G(sum_mode=2))


def cpp_str(s): return '"' + s.replace('"', '\\"') + '"'


def main():
    names = [n for n, *_ in BANK]
    assert len(names) == len(set(names)), "duplicate names"
    per = {}
    for n, cat, v, m in BANK: per[cat] = per.get(cat, 0) + 1
    assert all(x == 21 for x in per.values()) and len(per) == 12, per
    out = ["// GENERATED by tools/presets/design_presets.py - do not edit by hand.", "// 252 designed presets, 21 per category."]
    for n, cat, v, mods in BANK:
        vals = ", ".join("{ %s, %s }" % (cpp_str(k), (repr(float(x)) + "f" if isinstance(x, float) else str(x))) for k, x in v.items())
        ms = ", ".join("{ %d, %s, %s }" % (s, cpp_str(d), str(dep)) for s, d, dep in mods)
        out.append("{ %s, %s, { %s }, { %s } }," % (cpp_str(n), cpp_str(cat), vals, ms))
    path = os.path.join(os.path.dirname(__file__), "..", "..", "Source", "plugin", "FactoryPresetsExtended.inc")
    with open(path, "w") as f: f.write("\n".join(out) + "\n")
    print("wrote", len(BANK), "presets to", os.path.normpath(path))


if __name__ == "__main__":
    main()
