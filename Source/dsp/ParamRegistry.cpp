#include "ParamRegistry.h"
#include <cmath>
#include <stdexcept>

namespace physika
{
//==============================================================================
float ParamDef::skew() const noexcept
{
    if (kind != ParamKind::Float || centre <= minValue || centre >= maxValue) return 1.0f;
    return std::log (0.5f) / std::log ((centre - minValue) / (maxValue - minValue));
}

float ParamDef::toNormalised (float plain) const noexcept
{
    const float range = maxValue - minValue;
    if (range <= 0.0f) return 0.0f;
    float p = (snap (plain) - minValue) / range;
    p = p < 0 ? 0 : (p > 1 ? 1 : p);
    const float s = skew();
    return s == 1.0f ? p : std::pow (p, s);
}

float ParamDef::fromNormalised (float norm) const noexcept
{
    norm = norm < 0 ? 0 : (norm > 1 ? 1 : norm);
    const float s = skew();
    const float p = (s == 1.0f || norm <= 0.0f) ? norm : std::exp (std::log (norm) / s);
    return snap (minValue + (maxValue - minValue) * p);
}

float ParamDef::snap (float v) const noexcept
{
    v = v < minValue ? minValue : (v > maxValue ? maxValue : v);
    if (kind != ParamKind::Float) v = std::round (v);
    return v;
}

//==============================================================================
namespace
{
    ParamDef F (std::string id, std::string name, float mn, float mx, float def, std::string unit = {}, float centre = 0.0f, bool mod = true)
    {
        ParamDef d; d.id = std::move (id); d.name = std::move (name); d.unit = std::move (unit);
        d.kind = ParamKind::Float; d.minValue = mn; d.maxValue = mx; d.defaultValue = def; d.centre = centre; d.modulatable = mod;
        return d;
    }
    ParamDef P (std::string id, std::string name, float def) { return F (std::move (id), std::move (name), 0.0f, 100.0f, def, "%"); }
    ParamDef C (std::string id, std::string name, std::vector<std::string> choices, int def)
    {
        ParamDef d; d.id = std::move (id); d.name = std::move (name); d.kind = ParamKind::Choice;
        d.minValue = 0; d.maxValue = (float) choices.size() - 1; d.defaultValue = (float) def; d.choices = std::move (choices);
        return d;
    }
    ParamDef B (std::string id, std::string name, bool def)
    {
        ParamDef d; d.id = std::move (id); d.name = std::move (name); d.kind = ParamKind::Bool;
        d.minValue = 0; d.maxValue = 1; d.defaultValue = def ? 1.0f : 0.0f; return d;
    }
    ParamDef I (std::string id, std::string name, int mn, int mx, int def)
    {
        ParamDef d; d.id = std::move (id); d.name = std::move (name); d.kind = ParamKind::Int;
        d.minValue = (float) mn; d.maxValue = (float) mx; d.defaultValue = (float) def; return d;
    }

    struct ModuleSpec { std::string prefix, name, shortName, description; std::vector<ParamDef> params; };

    std::vector<ModuleSpec> moduleSpecs()
    {
        const std::vector<std::string> quality { "1x", "2x", "4x" };
        return {
            { "dop", "Doppler", "DOPPLER", "Moving point source with two-ear propagation delays",
              { F ("speed", "Speed", 0, 120, 20, "m/s", 20), F ("distance", "Distance", 1, 50, 8, "m", 10),
                F ("direction", "Direction", -180, 180, 0, "deg"), C ("trajectory", "Trajectory", { "Linear Pass", "Circular", "Approach", "Depart", "Figure 8" }, 0),
                F ("pitch", "Pitch Shift", 0, 200, 100, "%"), P ("stereo", "Stereo Movement", 70), P ("accel", "Acceleration", 0),
                P ("depth", "Depth", 60), P ("mix", "Mix", 100) } },
            { "hel", "Helmholtz", "HELMHOLTZ", "Resonant cavity: neck air mass on a volume spring plus cavity modes",
              { F ("freq", "Resonance Freq", 30, 2000, 180, "Hz", 200), F ("q", "Q", 0.5f, 60, 8, "", 8),
                F ("size", "Body Size", 0.25f, 4, 1, "x", 1), P ("cavity", "Cavity", 40), P ("damping", "Damping", 30),
                C ("material", "Material", { "Wood", "Glass", "Metal", "Clay", "Plastic" }, 0),
                F ("feedback", "Feedback", 0, 95, 0, "%"), P ("mix", "Mix", 50) } },
            { "lar", "Larsen", "LARSEN", "Controlled acoustic feedback loop (speaker -> room -> microphone)",
              { F ("feedback", "Feedback", 0, 120, 70, "%"), F ("freq", "Frequency", 60, 8000, 900, "Hz", 900),
                F ("resonance", "Resonance", 0.5f, 30, 6, "", 5), P ("saturation", "Saturation", 40), P ("stability", "Stability", 60),
                F ("delay", "Feedback Delay", 1, 250, 12, "ms", 30), P ("stereo", "Stereo Feedback", 30), P ("damping", "Damping", 30),
                P ("mix", "Mix", 40) } },
            { "itf", "Interference", "INTERFERENCE", "Two coherent wavefronts with phase, frequency and path differences",
              { F ("phase", "Phase", 0, 360, 180, "deg"), F ("offset", "Freq Offset", -20, 20, 0, "Hz"), F ("delay", "Delay", 0, 30, 2, "ms", 5),
                P ("depth", "Depth", 80), P ("modulation", "Modulation", 20), F ("stereophase", "Stereo Phase", 0, 180, 30, "deg"),
                P ("spread", "Spread", 30), P ("mix", "Mix", 100) } },
            { "dsp", "Dispersion", "DISPERSION", "Frequency-dependent propagation speed (all-pass dispersive medium)",
              { P ("amount", "Dispersion", 50), F ("freq", "Frequency", 100, 8000, 1200, "Hz", 1000), F ("spread", "Spread", 0, 4, 2, "oct"),
                F ("direction", "Direction", -100, 100, -60, "%"), P ("resonance", "Resonance", 30), F ("time", "Time", 1, 200, 30, "ms", 40),
                P ("modulation", "Modulation", 10), P ("mix", "Mix", 60) } },
            { "dif", "Diffraction", "DIFFRACTION", "Sound bending around an obstacle and through an aperture",
              { F ("aperture", "Aperture", 0.02f, 4, 0.5f, "m", 0.5f), F ("obstacle", "Obstacle Size", 0.05f, 10, 1.5f, "m", 1.5f),
                F ("distance", "Distance", 0.5f, 30, 4, "m", 5), F ("response", "Freq Response", -100, 100, 0, "%"),
                P ("edge", "Edge Character", 50), P ("dispersion", "Dispersion", 40), P ("depth", "Depth", 70), P ("mix", "Mix", 100) } },
            { "ref", "Refraction", "REFRACTION", "Propagation through a medium with a fluctuating sound-speed gradient",
              { P ("amount", "Refraction", 50), F ("density", "Medium Density", 0.1f, 10, 1, "x", 1),
                F ("gradient", "Temp Gradient", -100, 100, 30, "%"), P ("shift", "Frequency Shift", 30),
                F ("direction", "Direction", -100, 100, 0, "%"), P ("depth", "Depth", 50), P ("stereo", "Stereo Movement", 50), P ("mix", "Mix", 100) } },
            { "bea", "Beating", "BEATING", "Superposition of the signal with frequency-shifted copies",
              { F ("diff", "Freq Difference", 0.05f, 40, 3, "Hz", 4), F ("rate", "Rate", 0.01f, 10, 0.2f, "Hz", 0.5f), P ("depth", "Depth", 80),
                F ("phase", "Phase", 0, 360, 0, "deg"), F ("ratio", "Harmonic Ratio", 1, 4, 2, "x"), F ("stereo", "Stereo Offset", 0, 10, 0.5f, "Hz", 1),
                P ("shape", "Shape", 0), P ("mix", "Mix", 100) } },
            { "abs", "Absorption", "ABSORPTION", "Frequency-dependent energy loss of real materials",
              { P ("low", "Low Absorption", 20), P ("mid", "Mid Absorption", 40), P ("high", "High Absorption", 60),
                C ("material", "Material", { "Concrete", "Wood Panel", "Carpet", "Heavy Curtain", "Glass", "Acoustic Foam", "Mineral Wool", "Brick" }, 1),
                F ("thickness", "Thickness", 1, 300, 50, "mm", 50), F ("density", "Density", 10, 200, 60, "kg/m3", 60), P ("damping", "Damping", 20), P ("mix", "Mix", 100) } },
            { "dfs", "Diffusion", "DIFFUSION", "Scattering surfaces producing dense decorrelated reflections",
              { P ("diffusion", "Diffusion", 60), P ("density", "Density", 60), P ("reflection", "Reflection", 30), P ("scatter", "Scatter", 50),
                F ("time", "Time", 2, 150, 25, "ms", 30), F ("width", "Stereo Width", 0, 200, 100, "%"), P ("random", "Randomness", 30), P ("mix", "Mix", 50) } },
            { "shk", "Shockwave", "SHOCKWAVE", "Nonlinear wave steepening (amplitude-dependent propagation speed)",
              { P ("intensity", "Intensity", 40), F ("threshold", "Threshold", -40, 0, -12, "dB"), P ("fold", "Wave Folding", 0),
                P ("compression", "Compression", 30), F ("harmonics", "Harmonics", -100, 100, 0, "%"), P ("transient", "Transient", 20),
                P ("saturation", "Saturation", 30), P ("mix", "Mix", 100), C ("quality", "Oversampling", quality, 1) } },
            { "cav", "Cavitation", "CAVITATION", "Rarefaction-triggered bubbles collapsing into micro-transients",
              { P ("density", "Bubble Density", 40), F ("threshold", "Threshold", -40, 0, -18, "dB"), P ("collapse", "Collapse", 50),
                P ("turbulence", "Turbulence", 30), P ("micro", "Micro Transients", 40), F ("resonance", "Resonance", 200, 12000, 2500, "Hz", 2000),
                P ("random", "Randomness", 50), P ("mix", "Mix", 50), C ("quality", "Oversampling", quality, 1) } },
        };
    }
}

//==============================================================================
const ParamRegistry& ParamRegistry::get()
{
    static const ParamRegistry instance;
    return instance;
}

int ParamRegistry::add (ParamDef d)
{
    for (auto& e : defs)
        if (e.id == d.id) throw std::logic_error ("duplicate parameter id " + d.id);
    defs.push_back (std::move (d));
    return (int) defs.size() - 1;
}

int ParamRegistry::indexOf (const std::string& id) const
{
    for (size_t i = 0; i < defs.size(); ++i)
        if (defs[i].id == id) return (int) i;
    return -1;
}

double ParamRegistry::divisionInBeats (int i) noexcept
{
    static constexpr double beats[] = { 0.125, 1.0 / 6.0, 0.1875, 0.25, 1.0 / 3.0, 0.375, 0.5, 2.0 / 3.0, 0.75,
                                        1.0, 4.0 / 3.0, 1.5, 2.0, 3.0, 4.0, 8.0, 16.0 };
    constexpr int n = (int) (sizeof (beats) / sizeof (beats[0]));
    return beats[i < 0 ? 0 : (i >= n ? n - 1 : i)];
}

ParamRegistry::ParamRegistry()
{
    lanes = { "PRE", "A", "B", "C", "D", "POST" };
    divisions = { "1/32", "1/16T", "1/32D", "1/16", "1/8T", "1/16D", "1/8", "1/4T", "1/8D",
                  "1/4", "1/2T", "1/4D", "1/2", "1/2D", "1 bar", "2 bars", "4 bars" };
    sourceNames = { "None", "LFO 1", "LFO 2", "LFO 3", "LFO 4", "Env 1", "Env 2", "Random 1", "Random 2", "Step Seq", "MIDI CC" };

    // ---- Modules -------------------------------------------------------------
    auto specs = moduleSpecs();
    for (int m = 0; m < kNumModules; ++m)
    {
        auto& s = specs[(size_t) m];
        ModuleInfo info;
        info.prefix = s.prefix; info.name = s.name; info.shortName = s.shortName; info.description = s.description;
        info.firstParam = (int) defs.size();
        info.numParams  = (int) s.params.size();
        for (int p = 0; p < info.numParams; ++p)
        {
            auto d = s.params[(size_t) p];
            if (d.id == "mix") info.mixParam = p;
            if (d.kind == ParamKind::Choice) d.modulatable = false;
            d.id = s.prefix + "_" + d.id;
            d.group = ParamGroup::Module; d.owner = m;
            add (std::move (d));
        }
        modules.push_back (info);
    }
    // routing parameters of each module (kept after DSP params so module param blocks stay contiguous)
    for (int m = 0; m < kNumModules; ++m)
    {
        auto& info = modules[(size_t) m];
        auto on = B (info.prefix + "_on", info.name + " On", false);               on.group = ParamGroup::Module; on.owner = m;
        auto ln = C (info.prefix + "_lane", info.name + " Lane", lanes, LanePre);   ln.group = ParamGroup::Module; ln.owner = m;
        auto od = I (info.prefix + "_order", info.name + " Order", 0, kNumModules - 1, m); od.group = ParamGroup::Module; od.owner = m;
        info.enabledParam = add (on);
        info.laneParam    = add (ln);
        info.orderParam   = add (od);
    }

    // ---- Parallel branches A-D -----------------------------------------------
    for (int b = 0; b < kNumBranches; ++b)
    {
        const std::string p = std::string ("br") + char ('a' + b) + "_";
        const std::string n = std::string ("Branch ") + char ('A' + b) + " ";
        auto set = [&] (ParamDef d) { d.group = ParamGroup::Lane; d.owner = b; return add (std::move (d)); };
        branch[b].gain = set (F (p + "gain", n + "Gain", -24, 12, 0, "dB"));
        branch[b].pan  = set (F (p + "pan", n + "Pan", -100, 100, 0, "%"));
        branch[b].mix  = set (P (p + "mix", n + "Mix", 100));
        branch[b].mute = set (B (p + "mute", n + "Mute", false));
        branch[b].solo = set (B (p + "solo", n + "Solo", false));
    }

    // ---- Global ---------------------------------------------------------------
    auto g = [&] (ParamDef d) { d.group = ParamGroup::Global; return add (std::move (d)); };
    inputGain    = g (F ("in_gain", "Input Gain", -24, 24, 0, "dB", 0, false));
    outputGain   = g (F ("out_gain", "Output Gain", -36, 12, 0, "dB", 0, false));
    dryWet       = g (P ("drywet", "Dry/Wet", 100));
    masterMix    = g (P ("master_mix", "Master Mix", 100));
    width        = g (F ("width", "Stereo Width", 0, 200, 100, "%"));
    bypass       = g (B ("bypass", "Global Bypass", false));
    sumMode      = g (C ("sum_mode", "Parallel Sum", { "Sum", "Equal Power", "Average" }, 1));
    loopFeedback = g (F ("loop_fb", "Loop Feedback", 0, 90, 0, "%"));
    loopTime     = g (F ("loop_time", "Loop Time", 5, 1000, 120, "ms", 150));
    loopTone     = g (P ("loop_tone", "Loop Tone", 60));
    for (int id : { dryWet, masterMix, width, loopFeedback, loopTone }) defs[(size_t) id].modulatable = true;

    // ---- Modulation sources ---------------------------------------------------
    const std::vector<std::string> waves { "Sine", "Triangle", "Saw Up", "Saw Down", "Square", "Sample & Hold" };
    auto s = [&] (ParamDef d, int owner) { d.group = ParamGroup::ModSource; d.owner = owner; d.modulatable = false; return add (std::move (d)); };
    for (int i = 0; i < kNumLfos; ++i)
    {
        const std::string p = "lfo" + std::to_string (i + 1) + "_", n = "LFO " + std::to_string (i + 1) + " ";
        lfo[i].rate     = s (F (p + "rate", n + "Rate", 0.01f, 20, 0.5f + 0.35f * (float) i, "Hz", 1), SrcLfo1 + i);
        lfo[i].wave     = s (C (p + "wave", n + "Wave", waves, i % 3), SrcLfo1 + i);
        lfo[i].phase    = s (F (p + "phase", n + "Phase", 0, 360, 0, "deg"), SrcLfo1 + i);
        lfo[i].sync     = s (B (p + "sync", n + "Sync", false), SrcLfo1 + i);
        lfo[i].division = s (C (p + "div", n + "Division", divisions, 9), SrcLfo1 + i);
        lfo[i].polarity = s (C (p + "pol", n + "Polarity", { "Bipolar", "Unipolar" }, 0), SrcLfo1 + i);
        lfo[i].smooth   = s (P (p + "smooth", n + "Smoothing", 0), SrcLfo1 + i);
    }
    for (int i = 0; i < kNumEnvs; ++i)
    {
        const std::string p = "env" + std::to_string (i + 1) + "_", n = "Env " + std::to_string (i + 1) + " ";
        env[i].attack  = s (F (p + "attack", n + "Attack", 0.1f, 500, i == 0 ? 5.0f : 40.0f, "ms", 20), SrcEnv1 + i);
        env[i].release = s (F (p + "release", n + "Release", 5, 3000, i == 0 ? 120.0f : 600.0f, "ms", 200), SrcEnv1 + i);
        env[i].gain    = s (F (p + "gain", n + "Sensitivity", -24, 36, 12, "dB"), SrcEnv1 + i);
        env[i].source  = s (C (p + "source", n + "Source", { "Input", "Output" }, 0), SrcEnv1 + i);
    }
    for (int i = 0; i < kNumRandoms; ++i)
    {
        const std::string p = "rnd" + std::to_string (i + 1) + "_", n = "Random " + std::to_string (i + 1) + " ";
        rnd[i].rate     = s (F (p + "rate", n + "Rate", 0.01f, 30, 2, "Hz", 2), SrcRnd1 + i);
        rnd[i].smooth   = s (P (p + "smooth", n + "Smoothing", 50), SrcRnd1 + i);
        rnd[i].sync     = s (B (p + "sync", n + "Sync", false), SrcRnd1 + i);
        rnd[i].division = s (C (p + "div", n + "Division", divisions, 6), SrcRnd1 + i);
    }
    seq.rate     = s (F ("seq_rate", "Step Seq Rate", 0.05f, 30, 4, "Hz", 4), SrcSeq);
    seq.sync     = s (B ("seq_sync", "Step Seq Sync", true), SrcSeq);
    seq.division = s (C ("seq_div", "Step Seq Division", divisions, 3), SrcSeq);
    seq.smooth   = s (P ("seq_smooth", "Step Seq Glide", 10), SrcSeq);
    seq.length   = s (I ("seq_length", "Step Seq Length", 1, kSeqSteps, kSeqSteps), SrcSeq);
    seq.polarity = s (C ("seq_pol", "Step Seq Polarity", { "Bipolar", "Unipolar" }, 1), SrcSeq);
    static constexpr float stepDefaults[kSeqSteps] = { 100, 25, 60, 10, 85, 40, 70, 0 };
    for (int i = 0; i < kSeqSteps; ++i)
        seq.step[i] = s (P ("seq_s" + std::to_string (i + 1), "Step " + std::to_string (i + 1), stepDefaults[i]), SrcSeq);
    ccNumber = s (I ("cc_number", "Mod CC Number", 0, 127, 1), SrcMidiCC);
    ccSmooth = s (P ("cc_smooth", "Mod CC Smoothing", 30), SrcMidiCC);

    // ---- Modulation destinations (append-only) --------------------------------
    destinations.push_back (-1); // "None"
    for (int i = 0; i < (int) defs.size(); ++i)
        if (defs[(size_t) i].modulatable) destinations.push_back (i);
    std::vector<std::string> destNames { "None" };
    for (size_t k = 1; k < destinations.size(); ++k)
    {
        const auto& d = defs[(size_t) destinations[k]];
        destNames.push_back (d.group == ParamGroup::Module ? modules[(size_t) d.owner].shortName + " " + d.name : d.name);
    }

    for (int k = 0; k < kNumModSlots; ++k)
    {
        const std::string p = "mod" + std::to_string (k + 1) + "_", n = "Mod " + std::to_string (k + 1) + " ";
        auto sl = [&] (ParamDef d) { d.group = ParamGroup::ModSlot; d.owner = k; d.modulatable = false; return add (std::move (d)); };
        slot[k].source      = sl (C (p + "src", n + "Source", sourceNames, 0));
        slot[k].destination = sl (C (p + "dst", n + "Destination", destNames, 0));
        slot[k].depth       = sl (F (p + "depth", n + "Depth", -100, 100, 0, "%"));
    }
}

} // namespace physika
