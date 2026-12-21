#include "Module.h"

namespace physika
{
Module::Module (int idx) : moduleIndex (idx)
{
    const auto& reg = ParamRegistry::get();
    const auto& mi = reg.module (idx);
    numParams = mi.numParams;
    mixIndex  = mi.mixParam;
    for (int p = 0; p < numParams; ++p)
    {
        const auto& d = reg[mi.firstParam + p];
        target[p] = smoothed[p] = d.defaultValue;
        isChoice[p] = d.kind != ParamKind::Float;
    }
}

void Module::prepare (double sr, int maxBlockSize)
{
    sampleRate = sr; srf = (float) sr; maxBlock = std::max (1, maxBlockSize);
    for (int ch = 0; ch < 2; ++ch)
    {
        dryDelay[ch].prepare (64);
        dryBuf[ch].assign ((size_t) maxBlock, 0.0f);
    }
    prepareDsp (sr, maxBlock);
    reset();
}

void Module::reset()
{
    for (auto& d : dryDelay) d.reset();
    resetDsp();
    firstUpdate = true;
    snapRamps = true;
    rmsState = 0.0f;
    activityLevel.store (0.0f);
}

void Module::setParameters (const float* plain, float mixScale) noexcept
{
    for (int p = 0; p < numParams; ++p) target[p] = plain[p];
    masterScale = clampf (mixScale, 0.0f, 1.0f);
}

void Module::process (float* L, float* R, int n, bool enabled) noexcept
{
    if (n <= 0) return;

    // ---- parameter smoothing (block-rate one pole, ~25 ms) ---------------------------------
    const float a = firstUpdate ? 1.0f : 1.0f - std::exp (-(float) n / (srf * 0.025f));
    for (int p = 0; p < numParams; ++p)
        smoothed[p] = (isChoice[p] || firstUpdate) ? target[p] : smoothed[p] + (target[p] - smoothed[p]) * a;
    firstUpdate = false;

    updateParameters (smoothed);   // always: keeps latency-relevant settings (oversampling) current
    currentLatency = dspLatency();

    // ---- keep the dry path (latency aligned) -----------------------------------------------
    for (int ch = 0; ch < 2; ++ch)
    {
        float* x = ch == 0 ? L : R;
        float* d = dryBuf[ch].data();
        for (int i = 0; i < n; ++i) { dryDelay[ch].push (x[i]); d[i] = dryDelay[ch].readInt (currentLatency); }
    }

    const float enableTarget = enabled ? 1.0f : 0.0f;
    mixTarget = (mixIndex >= 0 ? smoothed[mixIndex] * 0.01f : 1.0f) * masterScale;
    if (snapRamps) { enableGain = enableTarget; mixCurrent = mixTarget; wasProcessing = enabled; snapRamps = false; }
    if (! enabled && enableGain <= 0.0f)
    {
        // fully bypassed: no DSP cost, output is the latency-aligned dry signal
        std::memcpy (L, dryBuf[0].data(), sizeof (float) * (size_t) n);
        std::memcpy (R, dryBuf[1].data(), sizeof (float) * (size_t) n);
        wasProcessing = false;
        activityLevel.store (0.0f, std::memory_order_relaxed);
        return;
    }
    if (! wasProcessing) { resetDsp(); wasProcessing = true; } // no stale tails after re-enable

    processDsp (L, R, n);

    // ---- wet / dry + enable ramps (linear, phase-aligned because dry is latency-matched) ---
    // 10 ms enable/bypass fade
    const float dir   = enableTarget > enableGain ? 1.0f : (enableTarget < enableGain ? -1.0f : 0.0f);
    const float enInc = dir / std::max (1.0f, srf * 0.01f);
    const float mixStep = (mixTarget - mixCurrent) / (float) n;
    float acc = 0.0f;
    const float* dl = dryBuf[0].data();
    const float* dr = dryBuf[1].data();
    for (int i = 0; i < n; ++i)
    {
        enableGain = clampf (enableGain + enInc, 0.0f, 1.0f);
        mixCurrent += mixStep;
        const float w = mixCurrent * enableGain;
        float l = sanitize (L[i]), r = sanitize (R[i]);
        l = clampf (l, -16.0f, 16.0f); r = clampf (r, -16.0f, 16.0f); // hard safety ceiling (+24 dBFS)
        acc += l * l + r * r;
        L[i] = dl[i] + (l - dl[i]) * w;
        R[i] = dr[i] + (r - dr[i]) * w;
    }
    mixCurrent = mixTarget;
    const float blockRms = std::sqrt (acc / (2.0f * (float) n));
    rmsState += (blockRms - rmsState) * 0.3f;
    activityLevel.store (rmsState * enableGain, std::memory_order_relaxed);
}

} // namespace physika
