// PHYSIKA - Module.h
// Common base of the 12 phenomenon modules. The base owns everything every module needs
// in exactly the same way: parameter smoothing, bypass ramps, phase-aligned wet/dry mixing,
// latency-compensated bypass path, activity metering and GUI telemetry.
// Derived classes only implement the physics (100 % wet, in place).
#pragma once

#include "DspCommon.h"
#include "ParamRegistry.h"
#include <atomic>

namespace physika
{
class Module
{
public:
    explicit Module (int moduleIndex);
    virtual ~Module() = default;

    int index() const noexcept { return moduleIndex; }
    const ModuleInfo& info() const noexcept { return ParamRegistry::get().module (moduleIndex); }

    /** Allocates everything. Must be called before process(); may allocate. */
    void prepare (double sampleRate, int maxBlockSize);
    /** Clears all state (no allocation). */
    void reset();

    /** Sets target values (plain units, already modulated) for the module's DSP parameters.
        mixScale = global "Master Mix" multiplier. Real-time safe. */
    void setParameters (const float* plainValues, float mixScale) noexcept;

    /** Processes n samples in place (n <= maxBlockSize). enabled=false -> latency-matched dry signal.
        Real-time safe: no allocation, no locks. */
    void process (float* left, float* right, int n, bool enabled) noexcept;

    /** Constant processing latency (base-rate samples). The bypass path is delayed identically. */
    int latencySamples() const noexcept { return currentLatency; }
    /** Upper bound of latencySamples() over all settings. */
    virtual int maxLatencySamples() const noexcept { return 0; }

    float activity() const noexcept { return activityLevel.load (std::memory_order_relaxed); }
    bool  isActive() const noexcept { return enableGain > 0.0f; }

    /** Up to four values describing the internal state (used by the visualisers). */
    float telemetry (int i) const noexcept { return tele[i & 3].load (std::memory_order_relaxed); }

    static constexpr int kControlBlock = 32; // modulation / coefficient update interval

protected:
    virtual void prepareDsp (double sampleRate, int maxBlockSize) = 0;
    virtual void resetDsp() = 0;
    /** Called once per process() call with smoothed plain parameter values. */
    virtual void updateParameters (const float* p) = 0;
    /** 100 % wet processing, in place. */
    virtual void processDsp (float* left, float* right, int n) = 0;
    /** Latency of processDsp for the current settings. */
    virtual int dspLatency() const noexcept { return 0; }

    void setTelemetry (int i, float v) noexcept { tele[i & 3].store (v, std::memory_order_relaxed); }

    double sampleRate = 48000.0;
    float  srf = 48000.0f;
    int    maxBlock = 512;

private:
    const int moduleIndex;
    int numParams = 0, mixIndex = -1;
    float target[kMaxModuleParams] {}, smoothed[kMaxModuleParams] {};
    bool  isChoice[kMaxModuleParams] {};
    bool  firstUpdate = true;
    bool  snapRamps = true; // after reset(): start at the requested state instead of fading
    float mixTarget = 1.0f, mixCurrent = 1.0f, masterScale = 1.0f;
    float enableGain = 0.0f;
    bool  wasProcessing = false;
    int   currentLatency = 0;
    DelayLine dryDelay[2];
    std::vector<float> dryBuf[2];
    float rmsState = 0.0f;
    std::atomic<float> activityLevel { 0.0f };
    std::atomic<float> tele[4] {};
};

} // namespace physika
