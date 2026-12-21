// MODULE 12 - CAVITATION   (physical-model-inspired, not a fluid simulation)
// When the rarefaction phase of an intense wave drops the pressure below a threshold, vapour
// bubbles nucleate, grow for a short time and collapse violently. Each collapse emits a sharp
// broadband micro-transient and the bubble rings at its Minnaert resonance (f ~ 3.26 / R).
// Model:
//  * the rarefaction (negative) half of the waveform is limited at -threshold (a liquid cannot
//    sustain large tension), oversampled because it is a hard nonlinearity;
//  * below threshold bubbles are spawned stochastically (Bubble Density, Randomness), grow for a
//    lifetime set by Collapse, then collapse: damped resonator at a randomised Minnaert frequency
//    around Resonance + a short noise burst (Micro Transients);
//  * Turbulence jitters bubble frequencies and adds envelope-following flow noise.
// Bubble output is delayed by the oversampler latency so it stays aligned with its trigger.
#include "../Modules.h"

namespace physika
{
void CavitationModule::prepareDsp (double sr, int maxBlockSize)
{
    os.prepare (maxBlockSize);
    for (int ch = 0; ch < 2; ++ch)
    {
        bubbleDelay[ch].prepare (64);
        bubbleBuf[ch].assign ((size_t) maxBlockSize, 0.0f);
    }
    env.prepare (sr, 1.0f, 60.0f);
}

void CavitationModule::resetDsp()
{
    os.reset();
    for (auto& b : bubbles) b = {};
    for (auto& d : bubbleDelay) d.reset();
    env.reset();
    events = 0;
}

void CavitationModule::updateParameters (const float* p)
{
    std::memcpy (params, p, sizeof (params));
    const int q = (int) p[Quality];
    os.setFactor (q == 0 ? 1 : (q == 1 ? 2 : 4));
}

void CavitationModule::processDsp (float* L, float* R, int n)
{
    const float density = params[Density] * 0.01f;
    const float thr = dbToGain (params[Threshold]);
    const float collapse = params[Collapse] * 0.01f;
    const float turb = params[Turbulence] * 0.01f;
    const float micro = params[Micro] * 0.01f;
    const float rnd = params[Random] * 0.01f;
    const float srScale = 48000.0f / srf;
    int alive = 0;
    float lastFreq = telemetry (1), lastAmp = 0.0f;

    // ---- bubble field (base rate) ---------------------------------------------------------
    for (int i = 0; i < n; ++i)
    {
        const float pressure = 0.5f * (L[i] + R[i]);
        const float e = env.process (pressure);
        if (pressure < -thr)
        {
            const float excess = clampf ((-pressure - thr) / thr, 0.0f, 4.0f);
            const float chance = density * density * 0.006f * std::min (1.0f, excess * 3.0f + 0.1f) * srScale * (1.0f + rnd * rng.nextBi() * 0.5f);
            if (rng.next01() < chance)
                for (auto& b : bubbles)
                    if (! b.alive)
                    {
                        b = {};
                        b.alive = true;
                        b.life = (int) (srf * 0.001f * (0.2f + 4.0f * (1.0f - collapse)) * (1.0f + rnd * 0.8f * rng.nextBi()));
                        const float f = clampf (params[Resonance] * std::pow (2.0f, rnd * 1.3f * rng.nextBi()), 60.0f, srf * 0.45f);
                        b.w = kTwoPi * f / srf;
                        const float q = 6.0f + 40.0f * (1.0f - turb) * (1.0f - 0.5f * collapse);
                        b.decay = std::exp (-kPi * f / (q * srf));
                        b.amp = std::min (1.0f, 0.25f + excess) * (0.25f + 0.75f * collapse) * std::max (thr, 0.05f) * 2.0f;
                        const float pan = 0.5f + 0.5f * rnd * rng.nextBi();
                        b.panL = std::sqrt (1.0f - pan); b.panR = std::sqrt (pan);
                        lastFreq = f;
                        break;
                    }
        }
        float outL = 0.0f, outR = 0.0f;
        for (auto& b : bubbles)
        {
            if (! b.alive) continue;
            if (! b.collapsed)
            {
                if (--b.life <= 0)
                {
                    b.collapsed = true;
                    b.y1 = b.amp * std::sin (b.w); b.y2 = 0.0f;           // impulse-excited damped sine
                    b.burst = (float) (int) (srf * 0.00025f * (1.0f + 2.0f * micro));
                    events += 1.0f; lastAmp = b.amp;
                }
                continue;
            }
            const float w = b.w * (1.0f + turb * 0.04f * rng.nextBi());
            const float y = 2.0f * b.decay * std::cos (w) * b.y1 - b.decay * b.decay * b.y2;
            b.y2 = b.y1; b.y1 = sanitize (y);
            float s = y;
            if (b.burst > 0.0f) { s += micro * b.amp * 1.5f * rng.nextBi(); b.burst -= 1.0f; }
            outL += s * b.panL; outR += s * b.panR;
            if (std::fabs (b.y1) + std::fabs (b.y2) < 1.0e-5f && b.burst <= 0.0f) b.alive = false;
        }
        const float flow = turb * 0.08f * e * rng.nextBi();
        bubbleDelay[0].push (outL + flow);
        bubbleDelay[1].push (outR - flow);
        bubbleBuf[0][(size_t) i] = bubbleDelay[0].readInt (os.latency());
        bubbleBuf[1][(size_t) i] = bubbleDelay[1].readInt (os.latency());
    }
    for (auto& b : bubbles) alive += b.alive ? 1 : 0;

    // ---- rarefaction limiting (oversampled hard nonlinearity) -----------------------------
    const int factor = os.getFactor();
    for (int ch = 0; ch < 2; ++ch)
    {
        float* x = ch == 0 ? L : R;
        float* hr = os.upsample (ch, x, n);
        for (int i = 0; i < n * factor; ++i)
        {
            const float v = hr[i];
            if (v < -thr) hr[i] = -thr - thr * 0.35f * fastTanh ((-v - thr) / thr);
        }
        os.downsample (ch, x, n);
        const float* b = bubbleBuf[ch].data();
        for (int i = 0; i < n; ++i) x[i] += b[i];
    }

    setTelemetry (0, (float) alive);
    setTelemetry (1, lastFreq);
    if (lastAmp > 0.0f) setTelemetry (2, lastAmp);
    setTelemetry (3, events);
}

} // namespace physika
