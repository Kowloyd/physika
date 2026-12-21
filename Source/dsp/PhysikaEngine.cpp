#include "PhysikaEngine.h"

namespace physika
{
PhysikaEngine::PhysikaEngine()
{
    const auto& reg = ParamRegistry::get();
    for (int m = 0; m < kNumModules; ++m) modules[(size_t) m] = createModule (m);
    base.resize ((size_t) reg.size());
    effective.resize ((size_t) reg.size());
    offsets.assign ((size_t) reg.size(), 0.0f);
    modNorm.reset (new std::atomic<float>[(size_t) reg.size()]);
    for (int i = 0; i < reg.size(); ++i)
    {
        base[(size_t) i] = effective[(size_t) i] = reg[i].defaultValue;
        modNorm[(size_t) i].store (reg[i].toNormalised (reg[i].defaultValue));
    }
    scope.reset (new std::atomic<float>[kScopeSize]);
    for (int i = 0; i < kScopeSize; ++i) scope[(size_t) i].store (0.0f);
    fixedLatency = 0;
    for (auto& m : modules) fixedLatency += m->maxLatencySamples();
}

void PhysikaEngine::prepare (double sr, int maxBlockSize)
{
    sampleRate = sr;
    maxBlock = std::max (1, maxBlockSize);
    for (auto& m : modules) m->prepare (sr, Module::kControlBlock);
    modEngine.prepare (sr);
    const size_t cb = (size_t) Module::kControlBlock;
    for (auto* v : { &dryL, &dryR, &sumL, &sumR }) v->assign (cb, 0.0f);
    for (int b = 0; b < kNumBranches; ++b) { brL[b].assign (cb, 0.0f); brR[b].assign (cb, 0.0f); }
    const int padMax = fixedLatency + 8;
    for (int ch = 0; ch < 2; ++ch)
    {
        dryDelay[ch].prepare (padMax);
        wetPad[ch].prepare (padMax);
        for (int b = 0; b < kNumBranches; ++b) { brDry[b][ch].prepare (padMax); brPad[b][ch].prepare (padMax); }
        loopLine[ch].prepare ((int) (sr * 1.05));
        loopDc[ch].prepare (sr, 30.0f);
    }
    reset();
}

void PhysikaEngine::reset()
{
    for (auto& m : modules) m->reset();
    modEngine.reset();
    for (int ch = 0; ch < 2; ++ch)
    {
        dryDelay[ch].reset(); wetPad[ch].reset(); loopLine[ch].reset(); loopDc[ch].reset(); loopLp[ch].reset();
        for (int b = 0; b < kNumBranches; ++b) { brDry[b][ch].reset(); brPad[b][ch].reset(); }
    }
    const auto& reg = ParamRegistry::get();
    inGain = dbToGain (base[(size_t) reg.inputGain]);
    outGain = dbToGain (base[(size_t) reg.outputGain]);
    dryWetCur = base[(size_t) reg.dryWet] * 0.01f;
    widthCur = base[(size_t) reg.width] * 0.01f;
    bypassCur = base[(size_t) reg.bypass] > 0.5f ? 1.0f : 0.0f;
    loopFbCur = 0.0f;
    for (int b = 0; b < kNumBranches; ++b) { brGainCur[b] = 0; brMixCur[b] = 1; brPanL[b] = brPanR[b] = 1; }
    applyTopology();
    topoGain = 1.0f; topoState = 0;
    snapBranches = true;
    for (int i = 0; i < kScopeSize; ++i) scope[(size_t) i].store (0.0f);
}

void PhysikaEngine::setParameter (int index, float v) noexcept
{
    if (index >= 0 && index < (int) base.size())
        base[(size_t) index] = ParamRegistry::get()[index].snap (v);
}

float PhysikaEngine::modulatedPlain (int param) const noexcept
{
    return ParamRegistry::get()[param].fromNormalised (modulatedNormalised (param));
}

void PhysikaEngine::copyScope (float* dest, int num) const noexcept
{
    num = std::min (num, kScopeSize);
    const int end = scopePos.load (std::memory_order_acquire);
    for (int i = 0; i < num; ++i)
        dest[i] = scope[(size_t) ((end - num + i + kScopeSize) % kScopeSize)].load (std::memory_order_relaxed);
}

//==============================================================================
bool PhysikaEngine::topologyChanged() const noexcept
{
    const auto& reg = ParamRegistry::get();
    for (int m = 0; m < kNumModules; ++m)
    {
        const auto& mi = reg.module (m);
        if ((int) base[(size_t) mi.laneParam] != activeLane[(size_t) m]) return true;
        if ((int) base[(size_t) mi.orderParam] != activeOrder[(size_t) m]) return true;
        const int q = (m == Shockwave || m == Cavitation) ? (int) base[(size_t) (mi.firstParam + ShockwaveModule::Quality)] : 0;
        if (q != activeQuality[(size_t) m]) return true;
    }
    return false;
}

void PhysikaEngine::applyTopology() noexcept
{
    const auto& reg = ParamRegistry::get();
    for (auto& l : chainLength) l = 0;
    for (int m = 0; m < kNumModules; ++m)
    {
        const auto& mi = reg.module (m);
        activeLane[(size_t) m]  = (int) base[(size_t) mi.laneParam];
        activeOrder[(size_t) m] = (int) base[(size_t) mi.orderParam];
        activeQuality[(size_t) m] = (m == Shockwave || m == Cavitation) ? (int) base[(size_t) (mi.firstParam + ShockwaveModule::Quality)] : 0;
    }
    // stable insertion by (order, module index)
    for (int m = 0; m < kNumModules; ++m)
    {
        const int lane = activeLane[(size_t) m];
        auto& c = chain[(size_t) lane];
        int pos = chainLength[(size_t) lane]++;
        while (pos > 0)
        {
            const int prev = c[(size_t) pos - 1];
            if (activeOrder[(size_t) prev] < activeOrder[(size_t) m] || (activeOrder[(size_t) prev] == activeOrder[(size_t) m] && prev < m)) break;
            c[(size_t) pos] = prev; --pos;
        }
        c[(size_t) pos] = m;
    }
    // latencies follow from the oversampling choice (Module::latencySamples is updated per block,
    // so compute them from the parameters directly)
    auto modLatency = [&] (int m)
    {
        if (m == Shockwave) return Oversampler::latencyFor (1 << activeQuality[(size_t) m]) + ShockwaveModule::kSteepeningSamples;
        if (m == Cavitation) return Oversampler::latencyFor (1 << activeQuality[(size_t) m]);
        return 0;
    };
    maxBranchLatency = 0;
    for (int lane = 0; lane < kNumLanes; ++lane)
    {
        int lat = 0;
        for (int i = 0; i < chainLength[(size_t) lane]; ++i) lat += modLatency (chain[(size_t) lane][(size_t) i]);
        laneLatency[(size_t) lane] = lat;
        if (lane >= LaneA && lane <= LaneD) maxBranchLatency = std::max (maxBranchLatency, lat);
    }
}

void PhysikaEngine::runChain (int lane, float* L, float* R, int n) noexcept
{
    const auto& reg = ParamRegistry::get();
    for (int i = 0; i < chainLength[(size_t) lane]; ++i)
    {
        const int m = chain[(size_t) lane][(size_t) i];
        modules[(size_t) m]->process (L, R, n, base[(size_t) reg.module (m).enabledParam] > 0.5f);
    }
}

float PhysikaEngine::meterBlock (const float* x, int n, float& rms) noexcept
{
    float pk = 0.0f, acc = 0.0f;
    for (int i = 0; i < n; ++i) { pk = std::max (pk, std::fabs (x[i])); acc += x[i] * x[i]; }
    rms = std::sqrt (acc / (float) std::max (1, n));
    return pk;
}

//==============================================================================
void PhysikaEngine::process (float* L, float* R, int numSamples, const TransportInfo& transport) noexcept
{
    ScopedFlushDenormals ftz;
    float ipkL = 0, ipkR = 0, opkL = 0, opkR = 0, irL = 0, irR = 0, orL = 0, orR = 0;
    ppqCursor = transport.ppqPosition;
    for (int start = 0; start < numSamples; start += Module::kControlBlock)
    {
        const int n = std::min (Module::kControlBlock, numSamples - start);
        TransportInfo t = transport;
        t.ppqPosition = ppqCursor;
        processControlBlock (L + start, R + start, n, t);
        ppqCursor += (double) n / sampleRate * transport.bpm / 60.0;
        // meters (input meter is taken inside processControlBlock into dry buffers)
        float r;
        ipkL = std::max (ipkL, meterBlock (dryL.data(), n, r)); irL = std::max (irL, r);
        ipkR = std::max (ipkR, meterBlock (dryR.data(), n, r)); irR = std::max (irR, r);
        opkL = std::max (opkL, meterBlock (L + start, n, r)); orL = std::max (orL, r);
        opkR = std::max (opkR, meterBlock (R + start, n, r)); orR = std::max (orR, r);
    }
    inMeter.peakL.store (ipkL); inMeter.peakR.store (ipkR); inMeter.rmsL.store (irL); inMeter.rmsR.store (irR);
    outMeter.peakL.store (opkL); outMeter.peakR.store (opkR); outMeter.rmsL.store (orL); outMeter.rmsR.store (orR);

    int pos = scopePos.load (std::memory_order_relaxed);
    for (int i = 0; i < numSamples; ++i)
    {
        scope[(size_t) pos].store (0.5f * (L[i] + R[i]), std::memory_order_relaxed);
        pos = (pos + 1) % kScopeSize;
    }
    scopePos.store (pos, std::memory_order_release);
}

void PhysikaEngine::processControlBlock (float* L, float* R, int n, const TransportInfo& t) noexcept
{
    const auto& reg = ParamRegistry::get();

    // ---- input gain ------------------------------------------------------------------------
    {
        const float target = dbToGain (base[(size_t) reg.inputGain]);
        const float step = (target - inGain) / (float) n;
        float pk = 0.0f;
        for (int i = 0; i < n; ++i) { inGain += step; L[i] *= inGain; R[i] *= inGain; pk = std::max (pk, std::max (std::fabs (L[i]), std::fabs (R[i]))); }
        inGain = target;
        inPeakBlock = pk;
    }

    // ---- modulation ------------------------------------------------------------------------
    modEngine.advance (base.data(), n, t, inPeakBlock, outPeakBlock, ccValue);
    std::fill (offsets.begin(), offsets.end(), 0.0f);
    const bool anyMod = modEngine.accumulate (base.data(), offsets.data());
    const auto& dests = reg.modDestinations();
    for (size_t k = 1; k < dests.size(); ++k)
    {
        const int p = dests[k];
        const auto& d = reg[p];
        float norm = d.toNormalised (base[(size_t) p]);
        if (anyMod && offsets[(size_t) p] != 0.0f) norm = clampf (norm + offsets[(size_t) p], 0.0f, 1.0f);
        effective[(size_t) p] = (anyMod && offsets[(size_t) p] != 0.0f) ? d.fromNormalised (norm) : base[(size_t) p];
        modNorm[(size_t) p].store (norm, std::memory_order_relaxed);
    }
    for (int s = 1; s < kNumModSources; ++s) srcValue[(size_t) s].store (modEngine.sourceValue (s), std::memory_order_relaxed);

    const float masterMix = effective[(size_t) reg.masterMix] * 0.01f;
    for (int m = 0; m < kNumModules; ++m)
    {
        const auto& mi = reg.module (m);
        for (int p = 0; p < mi.numParams; ++p)
        {
            const int gi = mi.firstParam + p;
            if (! reg[gi].modulatable) effective[(size_t) gi] = base[(size_t) gi];
        }
        if (m == Shockwave || m == Cavitation) // latency-relevant: switches together with the engine padding
            effective[(size_t) (mi.firstParam + ShockwaveModule::Quality)] = (float) activeQuality[(size_t) m];
        modules[(size_t) m]->setParameters (&effective[(size_t) mi.firstParam], masterMix);
    }

    // ---- topology change handling (fade out -> switch -> fade in) ---------------------------
    if (topoState == 0 && topologyChanged()) topoState = 1;

    // ---- dry path (aligned to the fixed engine latency) ------------------------------------
    for (int i = 0; i < n; ++i)
    {
        dryDelay[0].push (L[i]); dryDelay[1].push (R[i]);
        dryL[(size_t) i] = dryDelay[0].readInt (fixedLatency);
        dryR[(size_t) i] = dryDelay[1].readInt (fixedLatency);
    }

    // ---- global feedback loop input (loop delay >= 5 ms > control block -> causal) ---------
    const float loopTarget = effective[(size_t) reg.loopFeedback] * 0.01f;
    const float loopStep = (loopTarget - loopFbCur) / (float) n;
    const float loopDelay = clampf (base[(size_t) reg.loopTime] * 0.001f * (float) sampleRate, (float) Module::kControlBlock + 1.0f, (float) loopLine[0].maxDelay());
    const float toneHz = 400.0f * std::pow (45.0f, effective[(size_t) reg.loopTone] * 0.01f);
    loopLp[0].setCutoff (toneHz, (float) sampleRate); loopLp[1].setCutoff (toneHz, (float) sampleRate);
    if (loopTarget > 0.0f || loopFbCur > 0.0f)
    {
        float g = loopFbCur;
        for (int i = 0; i < n; ++i)
        {
            g += loopStep;
            L[i] += g * loopLine[0].read (loopDelay - (float) i);
            R[i] += g * loopLine[1].read (loopDelay - (float) i);
        }
    }
    loopFbCur = loopTarget;

    // ---- PRE ----------------------------------------------------------------------------------
    runChain (LanePre, L, R, n);

    // ---- parallel branches ----------------------------------------------------------------------
    bool anyBranch = false, anySolo = false;
    int audible = 0;
    for (int b = 0; b < kNumBranches; ++b)
    {
        anyBranch |= chainLength[(size_t) (LaneA + b)] > 0;
        anySolo |= base[(size_t) reg.branch[b].solo] > 0.5f;
    }
    if (anyBranch)
    {
        std::fill (sumL.begin(), sumL.begin() + n, 0.0f);
        std::fill (sumR.begin(), sumR.begin() + n, 0.0f);
        for (int b = 0; b < kNumBranches; ++b)
        {
            const int lane = LaneA + b;
            if (chainLength[(size_t) lane] == 0) continue;
            const auto& br = reg.branch[b];
            const bool on = base[(size_t) br.mute] < 0.5f && (! anySolo || base[(size_t) br.solo] > 0.5f);
            if (on) ++audible;
            const float gTarget = on ? dbToGain (base[(size_t) br.gain]) : 0.0f;
            const float pan = base[(size_t) br.pan] * 0.01f;
            const float plT = std::sqrt (0.5f * (1.0f - pan)) * 1.41421356f, prT = std::sqrt (0.5f * (1.0f + pan)) * 1.41421356f;
            const float mixT = base[(size_t) br.mix] * 0.01f;
            if (snapBranches) { brGainCur[b] = gTarget; brMixCur[b] = mixT; brPanL[b] = plT; brPanR[b] = prT; }
            if (gTarget == 0.0f && brGainCur[b] == 0.0f)
            {
                // silent branch: keep its alignment lines fed, skip DSP
                for (int i = 0; i < n; ++i) { brDry[b][0].push (L[i]); brDry[b][1].push (R[i]); brPad[b][0].push (0.0f); brPad[b][1].push (0.0f); }
                continue;
            }
            float* bl = brL[b].data(); float* bR = brR[b].data();
            std::memcpy (bl, L, sizeof (float) * (size_t) n);
            std::memcpy (bR, R, sizeof (float) * (size_t) n);
            runChain (lane, bl, bR, n);

            const float gS = (gTarget - brGainCur[b]) / (float) n, mS = (mixT - brMixCur[b]) / (float) n;
            const float plS = (plT - brPanL[b]) / (float) n, prS = (prT - brPanR[b]) / (float) n;
            const int lat = laneLatency[(size_t) lane];
            const int pad = maxBranchLatency - lat;
            for (int i = 0; i < n; ++i)
            {
                brGainCur[b] += gS; brMixCur[b] += mS; brPanL[b] += plS; brPanR[b] += prS;
                brDry[b][0].push (L[i]); brDry[b][1].push (R[i]);
                const float dl = brDry[b][0].readInt (lat), dr = brDry[b][1].readInt (lat);
                const float yl = (dl + (bl[i] - dl) * brMixCur[b]) * brGainCur[b] * brPanL[b];
                const float yr = (dr + (bR[i] - dr) * brMixCur[b]) * brGainCur[b] * brPanR[b];
                brPad[b][0].push (yl); brPad[b][1].push (yr);
                sumL[(size_t) i] += brPad[b][0].readInt (pad);
                sumR[(size_t) i] += brPad[b][1].readInt (pad);
            }
            brGainCur[b] = gTarget; brMixCur[b] = mixT; brPanL[b] = plT; brPanR[b] = prT;
        }
        const int mode = (int) base[(size_t) reg.sumMode];
        const float k = audible <= 1 ? 1.0f : (mode == 0 ? 1.0f : (mode == 1 ? 1.0f / std::sqrt ((float) audible) : 1.0f / (float) audible));
        for (int i = 0; i < n; ++i) { L[i] = sumL[(size_t) i] * k; R[i] = sumR[(size_t) i] * k; }
    }

    snapBranches = false;

    // ---- POST ---------------------------------------------------------------------------------
    runChain (LanePost, L, R, n);

    // ---- pad the wet path to the fixed latency --------------------------------------------------
    const int used = laneLatency[LanePre] + (anyBranch ? maxBranchLatency : 0) + laneLatency[LanePost];
    const int pad = std::max (0, fixedLatency - used);
    for (int i = 0; i < n; ++i)
    {
        wetPad[0].push (L[i]); wetPad[1].push (R[i]);
        L[i] = wetPad[0].readInt (pad); R[i] = wetPad[1].readInt (pad);
    }

    // ---- feed the protected loop (DC block, tone, soft limit) ---------------------------------
    for (int i = 0; i < n; ++i)
    {
        loopLine[0].push (fastTanh (loopLp[0].lowpass (loopDc[0].process (L[i]))));
        loopLine[1].push (fastTanh (loopLp[1].lowpass (loopDc[1].process (R[i]))));
    }

    // ---- topology fade --------------------------------------------------------------------------
    const float fadeStep = (float) n / (float) (0.006 * sampleRate);
    float tg0 = topoGain;
    if (topoState == 1) { topoGain = std::max (0.0f, topoGain - fadeStep); if (topoGain <= 0.0f) { applyTopology(); topoState = 2; } }
    else if (topoState == 2) { topoGain = std::min (1.0f, topoGain + fadeStep); if (topoGain >= 1.0f) topoState = 0; }
    const float tgStep = (topoGain - tg0) / (float) n;

    // ---- global dry/wet, bypass, width, output -----------------------------------------------------
    const float dwT = effective[(size_t) reg.dryWet] * 0.01f;
    const float byT = base[(size_t) reg.bypass] > 0.5f ? 1.0f : 0.0f;
    const float wT = effective[(size_t) reg.width] * 0.01f;
    const float oT = dbToGain (base[(size_t) reg.outputGain]);
    const float dwS = (dwT - dryWetCur) / (float) n, wS = (wT - widthCur) / (float) n, oS = (oT - outGain) / (float) n;
    const float byInc = 1.0f / std::max (1.0f, (float) (0.01 * sampleRate)); // 10 ms bypass crossfade
    float opk = 0.0f;
    for (int i = 0; i < n; ++i)
    {
        tg0 += tgStep; dryWetCur += dwS; widthCur += wS; outGain += oS;
        bypassCur = clampf (bypassCur + (byT > bypassCur ? byInc : (byT < bypassCur ? -byInc : 0.0f)), 0.0f, 1.0f);
        const float dl = dryL[(size_t) i], dr = dryR[(size_t) i];
        float wl = L[i] * tg0, wr = R[i] * tg0;
        float yl = dl + (wl - dl) * dryWetCur, yr = dr + (wr - dr) * dryWetCur;
        const float m = 0.5f * (yl + yr), s = 0.5f * (yl - yr) * widthCur;
        yl = m + s; yr = m - s;
        yl *= outGain; yr *= outGain;
        yl = yl + (dl - yl) * bypassCur; yr = yr + (dr - yr) * bypassCur; // bypass = aligned, untouched input
        L[i] = sanitize (yl); R[i] = sanitize (yr);
        opk = std::max (opk, std::max (std::fabs (L[i]), std::fabs (R[i])));
    }
    dryWetCur = dwT; widthCur = wT; outGain = oT;
    outPeakBlock = opk;
}

} // namespace physika
