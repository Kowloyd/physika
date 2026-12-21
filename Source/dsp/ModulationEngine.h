// PHYSIKA - ModulationEngine.h
// Global modulation sources (4 LFOs, 2 envelope followers, 2 random generators, step sequencer,
// MIDI CC) and the 16-slot matrix. Runs at control rate (every <= 32 samples) inside the audio
// thread, completely independent of the GUI. Real-time safe.
#pragma once

#include "DspCommon.h"
#include "ParamRegistry.h"

namespace physika
{
struct TransportInfo
{
    double bpm = 120.0;
    double ppqPosition = 0.0;
    bool   isPlaying = false;
};

class ModulationEngine
{
public:
    void prepare (double sampleRate);
    void reset();

    /** Advances all sources by n samples. params = plain base values of every registry parameter.
        inPeak / outPeak = block peaks used by the envelope followers. ccValue = 0..1. */
    void advance (const float* params, int n, const TransportInfo& transport,
                  float inPeak, float outPeak, float ccValue) noexcept;

    /** Current value of a source (bipolar sources -1..1, unipolar 0..1). */
    float sourceValue (int src) const noexcept { return src > 0 && src < kNumModSources ? value[src] : 0.0f; }

    /** Adds the matrix contribution (normalised units) for every destination into offsets[]
        (size = registry size). Returns true if any slot is active. */
    bool accumulate (const float* params, float* offsets) const noexcept;

private:
    double sr = 48000.0;
    double lfoPhase[kNumLfos] {}, rndPhase[kNumRandoms] {}, seqPhase = 0.0;
    float  lfoHold[kNumLfos] {}, rndTarget[kNumRandoms] {}, rndCurrent[kNumRandoms] {};
    float  envState[kNumEnvs] {}, seqValue = 0.0f, ccState = 0.0f;
    float  value[kNumModSources] {};
    Random rng { 0x5EEDu };
    double lastPpq = -1.0;
};

} // namespace physika
