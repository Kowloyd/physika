// PHYSIKA - FactoryPresets.cpp
// 300 presets: 48 core presets (4 per category) + 252 extended (FactoryPresetsExtended.inc, 21 per category). Every preset is a distinct configuration of modules,
// routing and modulation (verified by the test suite: unique states, finite and audible output).
// Lane values: 0 PRE, 1 A, 2 B, 3 C, 4 D, 5 POST.
// Mod sources: 1-4 LFO, 5-6 Env, 7-8 Random, 9 Step Seq, 10 MIDI CC.
#include "FactoryPresets.h"
#include <algorithm>

namespace physika
{
const std::vector<FactoryPreset>& factoryPresetsUntrimmed()
{
    static const std::vector<FactoryPreset> bank = {
        // ===================== ACOUSTIC PHYSICS =====================
        { "Passing Siren", "Acoustic Physics",
          { { "dop_on", 1 }, { "dop_speed", 28 }, { "dop_distance", 6 }, { "dop_trajectory", 0 }, { "dop_depth", 70 }, { "dop_stereo", 80 } }, {} },
        { "Bottle Neck", "Acoustic Physics",
          { { "hel_on", 1 }, { "hel_freq", 220 }, { "hel_q", 18 }, { "hel_size", 1.2f }, { "hel_material", 1 }, { "hel_cavity", 55 }, { "hel_mix", 60 } }, {} },
        { "Room Absorption Study", "Acoustic Physics",
          { { "abs_on", 1 }, { "abs_material", 2 }, { "abs_low", 10 }, { "abs_mid", 45 }, { "abs_high", 85 }, { "abs_thickness", 25 },
            { "dfs_on", 1 }, { "dfs_order", 11 }, { "dfs_mix", 30 }, { "dfs_time", 18 } }, {} },
        { "Two Source Interference", "Acoustic Physics",
          { { "itf_on", 1 }, { "itf_phase", 150 }, { "itf_delay", 1.2f }, { "itf_depth", 90 }, { "itf_modulation", 35 }, { "itf_spread", 50 } }, {} },

        // ===================== MOTION =====================
        { "Orbiting Source", "Motion",
          { { "dop_on", 1 }, { "dop_trajectory", 1 }, { "dop_speed", 14 }, { "dop_distance", 4 }, { "dop_stereo", 100 }, { "dop_depth", 45 } }, {} },
        { "Fly-By Jet", "Motion",
          { { "dop_on", 1 }, { "dop_speed", 95 }, { "dop_distance", 18 }, { "dop_accel", 60 }, { "dop_depth", 90 },
            { "shk_on", 1 }, { "shk_lane", 5 }, { "shk_intensity", 35 }, { "shk_saturation", 25 }, { "shk_mix", 50 } }, {} },
        { "Figure Eight Drift", "Motion",
          { { "dop_on", 1 }, { "dop_trajectory", 4 }, { "dop_speed", 9 }, { "dop_distance", 3 }, { "dop_pitch", 160 },
            { "dfs_on", 1 }, { "dfs_lane", 5 }, { "dfs_mix", 25 } },
          { { 1, "dop_direction", 40 } } },
        { "Wind Shear", "Motion",
          { { "ref_on", 1 }, { "ref_amount", 80 }, { "ref_gradient", 70 }, { "ref_shift", 65 }, { "ref_depth", 80 }, { "ref_stereo", 90 },
            { "lfo1_rate", 0.07f } },
          { { 1, "ref_direction", 70 } } },

        // ===================== RESONANCE =====================
        { "Glass Cavity", "Resonance",
          { { "hel_on", 1 }, { "hel_freq", 640 }, { "hel_q", 40 }, { "hel_material", 1 }, { "hel_cavity", 80 }, { "hel_damping", 10 }, { "hel_feedback", 40 }, { "hel_mix", 70 } }, {} },
        { "Wooden Body", "Resonance",
          { { "hel_on", 1 }, { "hel_freq", 120 }, { "hel_q", 9 }, { "hel_size", 1.6f }, { "hel_material", 0 }, { "hel_cavity", 60 }, { "hel_damping", 45 }, { "hel_mix", 45 },
            { "abs_on", 1 }, { "abs_material", 1 }, { "abs_order", 11 } }, {} },
        { "Singing Feedback", "Resonance",
          { { "lar_on", 1 }, { "lar_feedback", 104 }, { "lar_freq", 660 }, { "lar_resonance", 14 }, { "lar_stability", 70 }, { "lar_delay", 21 }, { "lar_mix", 35 } },
          { { 5, "lar_feedback", -25 } } },
        { "Resonant Tube Sweep", "Resonance",
          { { "hel_on", 1 }, { "hel_freq", 300 }, { "hel_q", 25 }, { "hel_material", 2 }, { "hel_mix", 65 }, { "lfo2_rate", 0.12f }, { "lfo2_wave", 1 } },
          { { 2, "hel_freq", 45 } } },

        // ===================== EXPERIMENTAL =====================
        { "Bubble Chamber", "Experimental",
          { { "cav_on", 1 }, { "cav_density", 85 }, { "cav_threshold", -26 }, { "cav_collapse", 75 }, { "cav_micro", 70 }, { "cav_resonance", 3800 }, { "cav_random", 80 }, { "cav_mix", 60 } }, {} },
        { "Whistler Chirps", "Experimental",
          { { "dsp_on", 1 }, { "dsp_amount", 100 }, { "dsp_direction", -100 }, { "dsp_freq", 400 }, { "dsp_resonance", 70 }, { "dsp_time", 55 }, { "dsp_mix", 70 } }, {} },
        { "Random Medium", "Experimental",
          { { "ref_on", 1 }, { "ref_amount", 100 }, { "ref_shift", 100 }, { "ref_depth", 100 }, { "ref_density", 3.5f },
            { "bea_on", 1 }, { "bea_lane", 5 }, { "bea_diff", 0.7f }, { "bea_depth", 60 } },
          { { 7, "bea_diff", 35 }, { 8, "ref_gradient", 60 } } },
        { "Stepped Interference", "Experimental",
          { { "itf_on", 1 }, { "itf_delay", 4 }, { "itf_depth", 100 }, { "itf_modulation", 0 }, { "seq_div", 6 }, { "seq_smooth", 5 } },
          { { 9, "itf_phase", 100 } } },

        // ===================== CINEMATIC =====================
        { "Distant Thunder Space", "Cinematic",
          { { "abs_on", 1 }, { "abs_material", 0 }, { "abs_high", 90 }, { "abs_damping", 60 },
            { "dfs_on", 1 }, { "dfs_time", 120 }, { "dfs_reflection", 70 }, { "dfs_density", 100 }, { "dfs_mix", 55 }, { "dfs_width", 160 },
            { "shk_on", 1 }, { "shk_order", 0 }, { "shk_intensity", 25 }, { "shk_mix", 40 } }, {} },
        { "Approaching Threat", "Cinematic",
          { { "dop_on", 1 }, { "dop_trajectory", 2 }, { "dop_speed", 6 }, { "dop_distance", 4 }, { "dop_depth", 65 },
            { "lar_on", 1 }, { "lar_lane", 5 }, { "lar_feedback", 85 }, { "lar_freq", 180 }, { "lar_mix", 20 } }, {} },
        { "Tension Beats", "Cinematic",
          { { "bea_on", 1 }, { "bea_diff", 0.35f }, { "bea_rate", 0.05f }, { "bea_depth", 100 }, { "bea_ratio", 3 }, { "bea_stereo", 0.4f },
            { "dfs_on", 1 }, { "dfs_lane", 5 }, { "dfs_time", 80 }, { "dfs_mix", 35 } }, {} },
        { "Slow Motion Shock", "Cinematic",
          { { "shk_on", 1 }, { "shk_intensity", 70 }, { "shk_transient", 80 }, { "shk_compression", 60 }, { "shk_quality", 2 },
            { "dsp_on", 1 }, { "dsp_lane", 5 }, { "dsp_direction", -70 }, { "dsp_mix", 45 } }, {} },

        // ===================== SOUND DESIGN =====================
        { "Shattered Glass Room", "Sound Design",
          { { "hel_on", 1 }, { "hel_material", 1 }, { "hel_freq", 1400 }, { "hel_q", 30 }, { "hel_lane", 1 },
            { "cav_on", 1 }, { "cav_lane", 2 }, { "cav_density", 70 }, { "cav_resonance", 7000 },
            { "dfs_on", 1 }, { "dfs_lane", 5 }, { "dfs_mix", 40 } }, {} },
        { "Alien Transmission", "Sound Design",
          { { "itf_on", 1 }, { "itf_offset", 7 }, { "itf_depth", 100 }, { "itf_delay", 0.5f },
            { "bea_on", 1 }, { "bea_diff", 11 }, { "bea_shape", 70 }, { "bea_order", 4 }, { "lfo3_rate", 0.3f } },
          { { 3, "itf_offset", 30 } } },
        { "Metal Plate Dispersion", "Sound Design",
          { { "dsp_on", 1 }, { "dsp_direction", 90 }, { "dsp_amount", 90 }, { "dsp_freq", 900 }, { "dsp_spread", 3 }, { "dsp_resonance", 55 },
            { "hel_on", 1 }, { "hel_material", 2 }, { "hel_mix", 30 }, { "hel_order", 5 } }, {} },
        { "Behind The Wall", "Sound Design",
          { { "dif_on", 1 }, { "dif_obstacle", 6 }, { "dif_aperture", 0.15f }, { "dif_distance", 3 }, { "dif_depth", 100 }, { "dif_edge", 20 },
            { "abs_on", 1 }, { "abs_material", 7 }, { "abs_mid", 60 } }, {} },

        // ===================== AMBIENT =====================
        { "Morning Fog", "Ambient",
          { { "dfs_on", 1 }, { "dfs_time", 140 }, { "dfs_diffusion", 85 }, { "dfs_reflection", 60 }, { "dfs_random", 70 }, { "dfs_mix", 60 },
            { "abs_on", 1 }, { "abs_material", 3 }, { "abs_order", 0 }, { "abs_high", 70 }, { "bea_on", 1 }, { "bea_lane", 5 }, { "bea_diff", 0.2f }, { "bea_depth", 40 } }, {} },
        { "Breathing Cavity", "Ambient",
          { { "hel_on", 1 }, { "hel_freq", 90 }, { "hel_q", 12 }, { "hel_size", 2 }, { "hel_mix", 40 }, { "lfo1_rate", 0.05f },
            { "dfs_on", 1 }, { "dfs_lane", 5 }, { "dfs_time", 90 }, { "dfs_mix", 45 } },
          { { 1, "hel_size", 30 } } },
        { "Floating Beats", "Ambient",
          { { "bea_on", 1 }, { "bea_diff", 0.12f }, { "bea_rate", 0.02f }, { "bea_depth", 70 }, { "bea_stereo", 1.5f },
            { "ref_on", 1 }, { "ref_amount", 30 }, { "ref_depth", 40 }, { "ref_order", 9 } }, {} },
        { "Parallel Haze", "Ambient",
          { { "dfs_on", 1 }, { "dfs_lane", 1 }, { "dfs_time", 110 }, { "dfs_mix", 100 }, { "bra_gain", -3 }, { "bra_pan", -40 },
            { "dsp_on", 1 }, { "dsp_lane", 2 }, { "dsp_direction", -50 }, { "dsp_mix", 100 }, { "brb_pan", 40 },
            { "abs_on", 1 }, { "abs_lane", 5 }, { "abs_high", 50 } }, {} },

        // ===================== PERCUSSION =====================
        { "Drum Room Snap", "Percussion",
          { { "shk_on", 1 }, { "shk_transient", 70 }, { "shk_compression", 50 }, { "shk_intensity", 30 }, { "shk_mix", 70 },
            { "dfs_on", 1 }, { "dfs_time", 12 }, { "dfs_mix", 25 }, { "dfs_reflection", 10 } }, {} },
        { "Hollow Tom", "Percussion",
          { { "hel_on", 1 }, { "hel_freq", 95 }, { "hel_q", 6 }, { "hel_material", 0 }, { "hel_mix", 50 }, { "hel_damping", 55 } }, {} },
        { "Kick Shockfront", "Percussion",
          { { "shk_on", 1 }, { "shk_intensity", 85 }, { "shk_threshold", -20 }, { "shk_harmonics", 40 }, { "shk_saturation", 40 }, { "shk_quality", 2 } }, {} },
        { "Rattling Bubbles", "Percussion",
          { { "cav_on", 1 }, { "cav_threshold", -20 }, { "cav_density", 60 }, { "cav_collapse", 90 }, { "cav_micro", 90 }, { "cav_resonance", 1500 }, { "cav_mix", 45 } }, {} },

        // ===================== ELECTRONIC =====================
        { "Synced Beat Gate", "Electronic",
          { { "bea_on", 1 }, { "bea_diff", 4 }, { "bea_shape", 85 }, { "bea_depth", 100 }, { "bea_ratio", 1 }, { "seq_div", 3 } },
          { { 9, "bea_diff", 25 } } },
        { "Comb Riser", "Electronic",
          { { "itf_on", 1 }, { "itf_delay", 8 }, { "itf_offset", 0.5f }, { "itf_depth", 95 }, { "lfo1_rate", 0.1f }, { "lfo1_wave", 2 } },
          { { 1, "itf_delay", -60 } } },
        { "Feedback Arp", "Electronic",
          { { "lar_on", 1 }, { "lar_feedback", 98 }, { "lar_resonance", 18 }, { "lar_delay", 6 }, { "lar_mix", 40 }, { "seq_div", 6 } },
          { { 9, "lar_freq", 55 } } },
        { "Folded Bass", "Electronic",
          { { "shk_on", 1 }, { "shk_fold", 65 }, { "shk_intensity", 40 }, { "shk_harmonics", -50 }, { "shk_quality", 2 },
            { "abs_on", 1 }, { "abs_order", 11 }, { "abs_material", 5 }, { "abs_high", 40 } }, {} },

        // ===================== INDUSTRIAL =====================
        { "Factory Hall", "Industrial",
          { { "dfs_on", 1 }, { "dfs_time", 95 }, { "dfs_reflection", 65 }, { "dfs_diffusion", 40 }, { "dfs_mix", 45 },
            { "hel_on", 1 }, { "hel_material", 2 }, { "hel_freq", 160 }, { "hel_mix", 35 } }, {} },
        { "Pipe Howl", "Industrial",
          { { "lar_on", 1 }, { "lar_feedback", 110 }, { "lar_freq", 240 }, { "lar_resonance", 9 }, { "lar_saturation", 75 }, { "lar_delay", 45 }, { "lar_mix", 45 } }, {} },
        { "Rusty Machine", "Industrial",
          { { "cav_on", 1 }, { "cav_turbulence", 80 }, { "cav_resonance", 900 }, { "shk_on", 1 }, { "shk_fold", 30 }, { "shk_saturation", 70 },
            { "bea_on", 1 }, { "bea_diff", 17 }, { "bea_lane", 5 }, { "bea_mix", 40 } }, {} },
        { "Steam Valve", "Industrial",
          { { "cav_on", 1 }, { "cav_threshold", -30 }, { "cav_density", 100 }, { "cav_turbulence", 100 }, { "cav_resonance", 9000 }, { "cav_mix", 70 },
            { "dif_on", 1 }, { "dif_lane", 5 }, { "dif_obstacle", 0.4f } }, {} },

        // ===================== DESTRUCTION =====================
        { "Total Collapse", "Destruction",
          { { "shk_on", 1 }, { "shk_intensity", 100 }, { "shk_fold", 80 }, { "shk_saturation", 100 }, { "shk_quality", 2 },
            { "cav_on", 1 }, { "cav_density", 100 }, { "cav_collapse", 100 }, { "cav_mix", 70 }, { "out_gain", -6 } }, {} },
        { "Runaway Feedback", "Destruction",
          { { "lar_on", 1 }, { "lar_feedback", 120 }, { "lar_stability", 30 }, { "lar_saturation", 100 }, { "lar_mix", 60 },
            { "loop_fb", 55 }, { "loop_time", 90 }, { "out_gain", -6 } }, {} },
        { "Sonic Boom", "Destruction",
          { { "dop_on", 1 }, { "dop_speed", 120 }, { "dop_distance", 12 }, { "dop_pitch", 200 },
            { "shk_on", 1 }, { "shk_intensity", 100 }, { "shk_transient", 100 }, { "shk_order", 0 } }, {} },
        { "Shredded Signal", "Destruction",
          { { "shk_on", 1 }, { "shk_lane", 1 }, { "shk_fold", 100 }, { "shk_quality", 2 }, { "bra_pan", -60 },
            { "cav_on", 1 }, { "cav_lane", 2 }, { "cav_threshold", -36 }, { "cav_density", 100 }, { "brb_pan", 60 },
            { "itf_on", 1 }, { "itf_lane", 5 }, { "itf_offset", -13 } },
          { { 8, "shk_intensity", 60 } } },

        // ===================== SPATIAL EFFECTS =====================
        { "Wide Scatter", "Spatial Effects",
          { { "dfs_on", 1 }, { "dfs_width", 200 }, { "dfs_scatter", 90 }, { "dfs_time", 35 }, { "dfs_mix", 50 } }, {} },
        { "Doorway", "Spatial Effects",
          { { "dif_on", 1 }, { "dif_aperture", 0.9f }, { "dif_obstacle", 2.2f }, { "dif_distance", 2 }, { "dif_dispersion", 70 } }, {} },
        { "Evening Inversion", "Spatial Effects",
          { { "ref_on", 1 }, { "ref_gradient", 100 }, { "ref_amount", 70 }, { "ref_direction", -40 }, { "ref_depth", 30 },
            { "abs_on", 1 }, { "abs_damping", 40 }, { "abs_order", 0 } }, {} },
        { "Four Corners", "Spatial Effects",
          { { "dop_on", 1 }, { "dop_lane", 1 }, { "dop_trajectory", 1 }, { "dop_speed", 5 }, { "bra_pan", -80 },
            { "dfs_on", 1 }, { "dfs_lane", 2 }, { "dfs_time", 60 }, { "brb_pan", 80 },
            { "ref_on", 1 }, { "ref_lane", 3 }, { "brc_pan", -30 }, { "dif_on", 1 }, { "dif_lane", 4 }, { "brd_pan", 30 },
            { "sum_mode", 1 } }, {} },

        // ===================== EXTENDED BANK (21 per category) =====================
        #include "FactoryPresetsExtended.inc"
    };
    return bank;
}

namespace
{
    struct Trim { const char* name; float dB; };
    // Output trims measured by tools/presets/calibrate.cpp: each preset plays back at roughly
    // the loudness of its input with peaks below -1 dBFS on the reference material.
    const Trim kTrims[] = {
        #include "FactoryPresetsTrim.inc"
    };
}

const std::vector<FactoryPreset>& factoryPresets()
{
    static const std::vector<FactoryPreset> bank = []
    {
        auto b = factoryPresetsUntrimmed();
        for (auto& p : b)
            for (const auto& t : kTrims)
                if (p.name == t.name && t.dB != 0.0f)
                {
                    float base = 0.0f;
                    for (auto it = p.values.begin(); it != p.values.end(); ++it)
                        if (it->first == "out_gain") { base = it->second; p.values.erase (it); break; }
                    p.values.push_back ({ "out_gain", std::max (-36.0f, std::min (12.0f, base + t.dB)) });
                }
        return b;
    }();
    return bank;
}
} // namespace physika
