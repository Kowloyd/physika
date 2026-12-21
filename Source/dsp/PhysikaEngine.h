// PHYSIKA - PhysikaEngine.h
// The complete audio engine, independent of any plugin framework:
//   input gain -> [PRE serial chain] -> [parallel branches A..D, each a serial chain with
//   gain / pan / wet-dry / mute / solo] -> [POST serial chain] -> latency pad -> global dry/wet
//   -> bypass -> stereo width -> output gain, plus a protected global feedback loop.
// Routing is defined by per-module parameters (lane + order), so it is automatable, undoable and
// stored in presets. Topology changes are applied with a short fade-out / fade-in.
// The engine reports a CONSTANT latency (sum of the modules' maximum latencies) and pads every
// path to it, so serial, parallel, bypass and dry signals are always sample-aligned.
// Real-time contract: process() performs no allocation, no locking, no system calls.
#pragma once

#include "Modules.h"
#include "ModulationEngine.h"
#include <array>
#include <atomic>

namespace physika
{
class PhysikaEngine
{
public:
    PhysikaEngine();

    void prepare (double sampleRate, int maxBlockSize);
    void reset();

    /** Base (un-modulated) value from the host/automation, plain units. Real-time safe. */
    void setParameter (int index, float plainValue) noexcept;
    float getParameter (int index) const noexcept { return base[(size_t) index]; }

    /** Latest value of the MIDI CC selected as modulation source (0..1). */
    void setModCCValue (float v01) noexcept { ccValue = v01; }

    void process (float* left, float* right, int numSamples, const TransportInfo& transport) noexcept;

    int latencySamples() const noexcept { return fixedLatency; }
    double getSampleRate() const noexcept { return sampleRate; }

    // ---- read-only state for the GUI (lock-free) -----------------------------------------
    Module& module (int m) noexcept { return *modules[(size_t) m]; }
    const Module& module (int m) const noexcept { return *modules[(size_t) m]; }
    float modulatedNormalised (int param) const noexcept { return modNorm[(size_t) param].load (std::memory_order_relaxed); }
    float modulatedPlain (int param) const noexcept;
    float sourceValue (int src) const noexcept { return srcValue[(size_t) src].load (std::memory_order_relaxed); }
    struct Meter { std::atomic<float> peakL { 0 }, peakR { 0 }, rmsL { 0 }, rmsR { 0 }; };
    const Meter& inputMeter() const noexcept { return inMeter; }
    const Meter& outputMeter() const noexcept { return outMeter; }
    static constexpr int kScopeSize = 2048;
    /** Copies the most recent output samples (mono) into dest (oldest first). */
    void copyScope (float* dest, int num) const noexcept;
    /** Current topology: lane of each module, execution order inside the lane. */
    int laneOf (int m) const noexcept { return activeLane[(size_t) m]; }

private:
    void applyTopology() noexcept;
    bool topologyChanged() const noexcept;
    void runChain (int lane, float* L, float* R, int n) noexcept;
    void processControlBlock (float* L, float* R, int n, const TransportInfo& t) noexcept;
    static float meterBlock (const float* x, int n, float& rms) noexcept;

    double sampleRate = 48000.0;
    int maxBlock = 512;
    int fixedLatency = 0;

    std::array<std::unique_ptr<Module>, kNumModules> modules;
    ModulationEngine modEngine;

    std::vector<float> base, effective, offsets;
    std::unique_ptr<std::atomic<float>[]> modNorm;
    std::array<std::atomic<float>, kNumModSources> srcValue {};

    // topology
    std::array<int, kNumModules> activeLane {}, activeOrder {}, activeQuality {};
    std::array<std::array<int, kNumModules>, kNumLanes> chain {};
    std::array<int, kNumLanes> chainLength {}, laneLatency {};
    int maxBranchLatency = 0;
    float topoGain = 1.0f; int topoState = 0; // 0 steady, 1 fading out, 2 fading in

    // buffers (allocated in prepare)
    std::vector<float> dryL, dryR, brL[kNumBranches], brR[kNumBranches], sumL, sumR;
    DelayLine dryDelay[2], wetPad[2], brDry[kNumBranches][2], brPad[kNumBranches][2];
    DelayLine loopLine[2];
    DcBlocker loopDc[2];
    OnePoleTPT loopLp[2];

    // smoothed controls
    float inGain = 1, outGain = 1, dryWetCur = 1, widthCur = 1, bypassCur = 0, loopFbCur = 0;
    float brGainCur[kNumBranches] {}, brPanL[kNumBranches] {}, brPanR[kNumBranches] {}, brMixCur[kNumBranches] {};
    bool snapBranches = true;
    float inPeakBlock = 0, outPeakBlock = 0, ccValue = 0;
    double ppqCursor = 0.0;

    Meter inMeter, outMeter;
    std::unique_ptr<std::atomic<float>[]> scope;
    std::atomic<int> scopePos { 0 };
};

} // namespace physika
