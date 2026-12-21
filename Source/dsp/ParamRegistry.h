// PHYSIKA - ParamRegistry.h
// Single source of truth for every parameter in the product. The JUCE layer builds its
// AudioProcessorValueTreeState from this table, the DSP engine uses the same indices,
// ranges and skew math, and the GUI builds its controls from it. Nothing is declared twice.
//
// COMPATIBILITY RULE: parameter IDs are permanent. Choice lists and the modulation-destination
// list may only be APPENDED to, never reordered, so old presets and sessions keep loading.
#pragma once

#include <string>
#include <vector>

namespace physika
{
enum class ParamKind { Float, Choice, Bool, Int };

enum class ParamGroup { Module, Lane, Global, ModSource, ModSlot };

struct ParamDef
{
    std::string id, name, unit;
    ParamKind kind = ParamKind::Float;
    float minValue = 0.0f, maxValue = 1.0f, defaultValue = 0.0f;
    float centre = 0.0f;              // skew centre (0 = linear). Same meaning as juce::NormalisableRange::setSkewForCentre
    std::vector<std::string> choices; // for Choice
    bool modulatable = false;
    ParamGroup group = ParamGroup::Global;
    int owner = -1;                   // module index / lane index / slot index

    float skew() const noexcept;
    float toNormalised (float plain) const noexcept;
    float fromNormalised (float norm) const noexcept;
    float snap (float plain) const noexcept; // clamps, rounds Int/Choice/Bool
};

constexpr int kNumModules   = 12;
constexpr int kNumLanes     = 6;   // PRE, A, B, C, D, POST
constexpr int kNumBranches  = 4;   // A..D (parallel branches)
constexpr int kNumModSlots  = 16;
constexpr int kNumLfos      = 4;
constexpr int kNumEnvs      = 2;
constexpr int kNumRandoms   = 2;
constexpr int kSeqSteps     = 8;
constexpr int kMaxModuleParams = 10;

enum ModuleId { Doppler = 0, Helmholtz, Larsen, Interference, Dispersion, Diffraction,
                Refraction, Beating, Absorption, Diffusion, Shockwave, Cavitation };

enum LaneId { LanePre = 0, LaneA, LaneB, LaneC, LaneD, LanePost };

enum ModSourceId { SrcNone = 0, SrcLfo1, SrcLfo2, SrcLfo3, SrcLfo4, SrcEnv1, SrcEnv2,
                   SrcRnd1, SrcRnd2, SrcSeq, SrcMidiCC, kNumModSources };

struct ModuleInfo
{
    std::string prefix, name, shortName, description;
    int firstParam = 0;   // index of first DSP parameter in the registry
    int numParams  = 0;   // DSP parameters (incl. mix and quality choices)
    int mixParam   = -1;  // local index of the module's wet/dry parameter
    int enabledParam = 0, laneParam = 0, orderParam = 0; // global indices
};

class ParamRegistry
{
public:
    static const ParamRegistry& get();

    const std::vector<ParamDef>& all() const noexcept { return defs; }
    int size() const noexcept { return (int) defs.size(); }
    const ParamDef& operator[] (int i) const { return defs[(size_t) i]; }
    int indexOf (const std::string& id) const; // -1 if unknown

    const ModuleInfo& module (int m) const { return modules[(size_t) m]; }

    // Global parameter indices
    int inputGain, outputGain, dryWet, masterMix, width, bypass, sumMode, loopFeedback, loopTime, loopTone;
    struct Branch { int gain, pan, mix, mute, solo; };
    Branch branch[kNumBranches];

    struct Lfo  { int rate, wave, phase, sync, division, polarity, smooth; };
    struct Env  { int attack, release, gain, source; };
    struct Rnd  { int rate, smooth, sync, division; };
    struct Seq  { int rate, sync, division, smooth, length, polarity; int step[kSeqSteps]; };
    struct Slot { int source, destination, depth; };
    Lfo lfo[kNumLfos]; Env env[kNumEnvs]; Rnd rnd[kNumRandoms]; Seq seq; int ccNumber, ccSmooth;
    Slot slot[kNumModSlots];

    /** Modulation destinations: index 0 = "None", index k = registry index modDestinations[k]. */
    const std::vector<int>& modDestinations() const noexcept { return destinations; }
    const std::vector<std::string>& modSourceNames() const noexcept { return sourceNames; }
    const std::vector<std::string>& laneNames() const noexcept { return lanes; }
    const std::vector<std::string>& syncDivisionNames() const noexcept { return divisions; }
    /** Length of a sync division in quarter notes (beats). */
    static double divisionInBeats (int divisionIndex) noexcept;

private:
    ParamRegistry();
    int add (ParamDef d);
    std::vector<ParamDef> defs;
    std::vector<ModuleInfo> modules;
    std::vector<int> destinations;
    std::vector<std::string> sourceNames, lanes, divisions;
};

} // namespace physika
