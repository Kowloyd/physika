// MODULE 03 - LARSEN
// Acoustic feedback: speaker -> air path (delay) -> room/microphone resonance (band-pass) ->
// amplifier (gain + saturation) -> speaker. With loop gain >= 1 the system self-oscillates at
// the frequencies where the loop phase is a multiple of 2 pi - exactly like a real Larsen howl.
// Safety: soft saturation bounds every sample, an automatic gain control holds the loop energy
// below a ceiling set by "Stability", a DC blocker removes offset build-up, non-finite values
// reset the loop, and the base class enforces a hard +24 dBFS ceiling.
#include "../Modules.h"

namespace physika
{
void LarsenModule::prepareDsp (double sr, int)
{
    for (auto& l : loop) l.prepare ((int) (sr * 0.26));
    for (auto& d : dc) d.prepare (sr, 20.0f);
    agcAtt = 1.0f - std::exp (-1.0f / ((float) sr * 0.004f));
    agcRel = 1.0f - std::exp (-1.0f / ((float) sr * 0.25f));
}

void LarsenModule::resetDsp()
{
    for (int ch = 0; ch < 2; ++ch)
    {
        loop[ch].reset(); room[ch].reset(); damp[ch].reset(); dc[ch].reset();
        agcEnv[ch] = 0.0f; agcGain[ch] = 1.0f;
    }
    delayCurrent = delaySamples;
}

void LarsenModule::updateParameters (const float* p)
{
    gain    = p[Feedback] * 0.01f;
    drive   = 1.0f + p[Saturation] * 0.08f;
    const float stability = p[Stability] * 0.01f;
    ceiling = dbToGain (-3.0f - 21.0f * stability);
    stereo  = p[Stereo] * 0.005f; // 0 .. 0.5 cross-coupling
    delaySamples = clampf (p[Delay] * 0.001f * srf, 2.0f, (float) loop[0].maxDelay());
    const float dampHz = 18000.0f * std::pow (0.04f, p[Damping] * 0.01f);
    for (int ch = 0; ch < 2; ++ch)
    {
        room[ch].set (p[Freq] * (ch == 0 ? 1.0f : 1.013f), p[Resonance], srf);
        damp[ch].setCutoff (dampHz, srf);
    }
    setTelemetry (2, gain);
}

void LarsenModule::processDsp (float* L, float* R, int n)
{
    const float dStep = (delaySamples - delayCurrent) / (float) n;
    const float satNorm = 1.0f / drive; // unity small-signal gain: saturation only compresses
    float level = 0.0f, gr = 1.0f;
    for (int i = 0; i < n; ++i)
    {
        delayCurrent += dStep;
        const float a = loop[0].read (delayCurrent);
        const float b = loop[1].read (delayCurrent * 1.0137f); // slightly different path lengths per side
        const float fb[2] = { a + b * stereo, b + a * stereo }; // cross-coupled loops (direct path kept at unity)
        float* x[2] = { L + i, R + i };
        for (int ch = 0; ch < 2; ++ch)
        {
            float v = *x[ch] + gain * fb[ch];
            v = room[ch].bandpassNorm (v);
            v = damp[ch].lowpass (v);
            v = fastTanh (v * drive) * satNorm;           // amplifier saturation
            v = dc[ch].process (v);
            // automatic gain control (keeps the howl controllable)
            const float e = std::fabs (v);
            agcEnv[ch] += (e - agcEnv[ch]) * (e > agcEnv[ch] ? agcAtt : agcRel);
            const float targetGain = agcEnv[ch] > ceiling ? ceiling / agcEnv[ch] : 1.0f;
            agcGain[ch] += (targetGain - agcGain[ch]) * (targetGain < agcGain[ch] ? agcAtt * 4.0f : agcRel);
            v *= agcGain[ch];
            if (! std::isfinite (v)) { resetDsp(); v = 0.0f; }
            loop[ch].push (v);
            *x[ch] = v;
            level = std::max (level, e);
            gr = std::min (gr, agcGain[ch]);
        }
    }
    setTelemetry (0, level);
    setTelemetry (1, gr);
}

} // namespace physika
