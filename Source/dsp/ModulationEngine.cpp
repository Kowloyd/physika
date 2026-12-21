#include "ModulationEngine.h"

namespace physika
{
void ModulationEngine::prepare (double sampleRate) { sr = sampleRate; reset(); }

void ModulationEngine::reset()
{
    for (auto& p : lfoPhase) p = 0.0;
    for (auto& p : rndPhase) p = 0.0;
    for (auto& v : lfoHold) v = 0.0f;
    for (int i = 0; i < kNumRandoms; ++i) rndTarget[i] = rndCurrent[i] = 0.0f;
    for (auto& e : envState) e = 0.0f;
    for (auto& v : value) v = 0.0f;
    seqPhase = 0.0; seqValue = 0.0f; ccState = 0.0f; lastPpq = -1.0;
}

namespace
{
    inline float smoothStep (float current, float target, float timeSec, int n, double sr) noexcept
    {
        if (timeSec <= 1.0e-4f) return target;
        const float a = 1.0f - std::exp (-(float) n / ((float) sr * timeSec));
        return current + (target - current) * a;
    }

    /** Advances a phase either freely (Hz) or tempo-synced (division). Returns true on wrap. */
    inline bool advancePhase (double& phase, bool sync, float rateHz, int division, int n, double sr, const TransportInfo& t) noexcept
    {
        const double before = phase;
        if (sync)
        {
            const double beats = ParamRegistry::divisionInBeats (division);
            if (t.isPlaying)
                phase = std::fmod (std::max (0.0, t.ppqPosition) / beats, 1.0);      // locked to the host timeline
            else
                phase += (t.bpm / 60.0) / beats * n / sr;                         // follows tempo while stopped
        }
        else
            phase += rateHz * n / sr;
        phase -= std::floor (phase);
        return phase < before;
    }
}

void ModulationEngine::advance (const float* p, int n, const TransportInfo& t, float inPeak, float outPeak, float cc) noexcept
{
    const auto& reg = ParamRegistry::get();

    // ---- LFOs -----------------------------------------------------------------
    for (int i = 0; i < kNumLfos; ++i)
    {
        const auto& d = reg.lfo[i];
        const bool wrapped = advancePhase (lfoPhase[i], p[d.sync] > 0.5f, p[d.rate], (int) p[d.division], n, sr, t);
        double ph = lfoPhase[i] + p[d.phase] / 360.0;
        ph -= std::floor (ph);
        const float x = (float) ph;
        float v = 0.0f;
        switch ((int) p[d.wave])
        {
            case 0: v = std::sin (kTwoPi * x); break;
            case 1: v = x < 0.5f ? 4.0f * x - 1.0f : 3.0f - 4.0f * x; break;
            case 2: v = 2.0f * x - 1.0f; break;
            case 3: v = 1.0f - 2.0f * x; break;
            case 4: v = x < 0.5f ? 1.0f : -1.0f; break;
            default: if (wrapped) lfoHold[i] = rng.nextBi(); v = lfoHold[i]; break;
        }
        if ((int) p[d.polarity] == 1) v = 0.5f * (v + 1.0f);
        value[SrcLfo1 + i] = smoothStep (value[SrcLfo1 + i], v, p[d.smooth] * 0.002f, n, sr);
    }

    // ---- Envelope followers -----------------------------------------------------
    for (int i = 0; i < kNumEnvs; ++i)
    {
        const auto& d = reg.env[i];
        const float level = ((int) p[d.source] == 0 ? inPeak : outPeak) * dbToGain (p[d.gain]);
        const float timeMs = level > envState[i] ? p[d.attack] : p[d.release];
        envState[i] = smoothStep (envState[i], level, timeMs * 0.001f, n, sr);
        value[SrcEnv1 + i] = clampf (envState[i], 0.0f, 1.0f);
    }

    // ---- Random generators -----------------------------------------------------
    for (int i = 0; i < kNumRandoms; ++i)
    {
        const auto& d = reg.rnd[i];
        if (advancePhase (rndPhase[i], p[d.sync] > 0.5f, p[d.rate], (int) p[d.division], n, sr, t))
            rndTarget[i] = rng.nextBi();
        const float period = p[d.sync] > 0.5f ? (float) (ParamRegistry::divisionInBeats ((int) p[d.division]) * 60.0 / std::max (20.0, t.bpm))
                                              : 1.0f / std::max (0.01f, p[d.rate]);
        rndCurrent[i] = smoothStep (rndCurrent[i], rndTarget[i], p[d.smooth] * 0.01f * period, n, sr);
        value[SrcRnd1 + i] = rndCurrent[i];
    }

    // ---- Step sequencer -----------------------------------------------------------
    {
        const auto& d = reg.seq;
        const int len = std::max (1, (int) p[d.length]);
        const double beats = ParamRegistry::divisionInBeats ((int) p[d.division]);
        double stepPos;
        if (p[d.sync] > 0.5f && t.isPlaying)
            stepPos = std::fmod (std::max (0.0, t.ppqPosition) / beats, (double) len);
        else
        {
            const double stepsPerSec = p[d.sync] > 0.5f ? (t.bpm / 60.0) / beats : (double) p[d.rate];
            seqPhase += stepsPerSec * n / sr;
            seqPhase = std::fmod (seqPhase, (double) len);
            stepPos = seqPhase;
        }
        const int step = std::min (len - 1, (int) stepPos);
        float v = p[d.step[step]] * 0.01f;
        if ((int) p[d.polarity] == 0) v = 2.0f * v - 1.0f;
        const float stepSec = (float) (p[d.sync] > 0.5f ? beats * 60.0 / std::max (20.0, t.bpm) : 1.0 / std::max (0.05f, p[d.rate]));
        seqValue = smoothStep (seqValue, v, p[d.smooth] * 0.01f * stepSec, n, sr);
        value[SrcSeq] = seqValue;
    }

    // ---- MIDI CC ----------------------------------------------------------------
    ccState = smoothStep (ccState, clampf (cc, 0.0f, 1.0f), p[reg.ccSmooth] * 0.003f, n, sr);
    value[SrcMidiCC] = ccState;
}

bool ModulationEngine::accumulate (const float* p, float* offsets) const noexcept
{
    const auto& reg = ParamRegistry::get();
    const auto& dests = reg.modDestinations();
    bool any = false;
    for (int k = 0; k < kNumModSlots; ++k)
    {
        const int src = (int) p[reg.slot[k].source];
        const int dst = (int) p[reg.slot[k].destination];
        const float depth = p[reg.slot[k].depth] * 0.01f;
        if (src <= 0 || dst <= 0 || dst >= (int) dests.size() || depth == 0.0f) continue;
        offsets[dests[(size_t) dst]] += depth * value[src];
        any = true;
    }
    return any;
}

} // namespace physika
