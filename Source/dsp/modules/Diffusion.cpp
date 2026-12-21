// MODULE 10 - DIFFUSION
// A diffusing surface (Schroeder diffuser, rough walls) scatters an incident wavefront into
// many reflections with spread arrival times. Model:
//  1. early scattered reflections: 8 taps per ear whose times are spread around Time by Scatter
//     (fixed, decorrelated pseudo-random patterns per ear), with alternating polarity and
//     exponential energy decay;
//  2. a cascade of 6 Schroeder all-pass diffusers (mutually prime, per-ear different lengths)
//     whose coefficient is Diffusion and whose active count follows Density;
//  3. Reflection recirculates the diffused field (tone-controlled) for denser scattering;
//  4. Randomness slowly modulates the diffuser lengths, which breaks up periodic ringing
//     (the source of "metallic" colouration).
#include "../Modules.h"

namespace physika
{
namespace
{
    constexpr float kPattern[8] = { 0.13f, 0.27f, 0.36f, 0.48f, 0.59f, 0.71f, 0.86f, 1.0f };
    constexpr float kJitter[2][8] = { { 0.31f, -0.72f, 0.55f, -0.18f, 0.93f, -0.44f, 0.12f, -0.65f },
                                      { -0.58f, 0.24f, -0.91f, 0.67f, -0.06f, 0.82f, -0.37f, 0.49f } };
    constexpr float kApMs[2][6] = { { 4.71f, 3.59f, 12.73f, 9.31f, 7.07f, 5.43f },
                                    { 4.97f, 3.31f, 11.87f, 9.83f, 6.61f, 5.89f } };
}

void DiffusionModule::tap (const float* p, int ch, int i, float& timeMs, float& gain) noexcept
{
    const float scatter = p[Scatter] * 0.01f;
    const float t = kPattern[i] * (1.0f + 0.45f * scatter * kJitter[ch & 1][i]);
    timeMs = std::max (0.3f, p[Time] * t);
    gain = std::pow (0.82f, (float) i) * (i % 2 ? -1.0f : 1.0f) * (0.4f + 0.6f * scatter);
}

void DiffusionModule::prepareDsp (double sr, int)
{
    for (int ch = 0; ch < 2; ++ch)
    {
        erLine[ch].prepare ((int) (sr * 0.25));
        for (auto& a : ap[ch]) a.prepare ((int) (sr * 0.08));
        fb[ch].prepare ((int) (sr * 0.2));
    }
}

void DiffusionModule::resetDsp()
{
    for (int ch = 0; ch < 2; ++ch)
    {
        erLine[ch].reset(); fb[ch].reset(); fbTone[ch].reset(); fbState[ch] = 0.0f;
        for (auto& a : ap[ch]) a.reset();
    }
    lfo = 0.0;
}

void DiffusionModule::updateParameters (const float* p)
{
    for (int ch = 0; ch < 2; ++ch)
    {
        for (int i = 0; i < kTaps; ++i) { float t, gg; tap (p, ch, i, t, gg); tapT[ch][i] = t * 0.001f * srf; tapG[ch][i] = gg; }
        const float scale = clampf (p[Time] / 25.0f, 0.1f, 6.0f);
        for (int s = 0; s < kStages; ++s) apLen[ch][s] = clampf (kApMs[ch][s] * scale * 0.001f * srf, 2.0f, (float) ap[ch][s].maxDelay() - 16.0f);
        fbTone[ch].setCutoff (6000.0f, srf);
    }
    const float dens = p[Density] * 0.01f * (float) kStages;
    for (int s = 0; s < kStages; ++s) apW[s] = clampf (dens - (float) s + 1.0f, 0.0f, 1.0f);
    g = p[Diffusion] * 0.01f * 0.72f;
    reflection = p[Reflection] * 0.01f * 0.7f;
    width = p[Width] * 0.01f;
    random = p[Random] * 0.01f;
    timeMs = p[Time];
}

void DiffusionModule::processDsp (float* L, float* R, int n)
{
    lfo += 0.31 * n / sampleRate; lfo -= std::floor (lfo);
    float energy = 0.0f;
    for (int ch = 0; ch < 2; ++ch)
    {
        float* x = ch == 0 ? L : R;
        const float fbDelay = clampf (timeMs * 1.31f * 0.001f * srf, 1.0f, (float) fb[ch].maxDelay());
        float modOff[kStages];
        for (int s = 0; s < kStages; ++s)
            modOff[s] = random * 6.0f * std::sin (kTwoPi * (float) lfo * (1.0f + 0.23f * (float) s) + (float) (s + 3 * ch));
        for (int i = 0; i < n; ++i)
        {
            const float in = x[i] + reflection * fbState[ch];
            erLine[ch].push (in);
            float er = 0.0f;
            for (int t = 0; t < kTaps; ++t) er += tapG[ch][t] * erLine[ch].read (tapT[ch][t]);
            float v = 0.35f * er;
            for (int s = 0; s < kStages; ++s)
            {
                // Schroeder all-pass: y = -g v + d,  d-line input = v + g y
                const float d = ap[ch][s].read (apLen[ch][s] + modOff[s]);
                const float w = v + g * d;
                const float y = d - g * w;
                ap[ch][s].push (w);
                v = v + (y - v) * apW[s];
            }
            fb[ch].push (v);
            fbState[ch] = fastTanh (fbTone[ch].lowpass (fb[ch].read (fbDelay)));
            x[i] = v;
            energy += v * v;
        }
    }
    // stereo width (mid/side)
    for (int i = 0; i < n; ++i)
    {
        const float m = 0.5f * (L[i] + R[i]), s = 0.5f * (L[i] - R[i]) * width;
        L[i] = m + s; R[i] = m - s;
    }
    setTelemetry (0, std::sqrt (energy / (2.0f * (float) n)));
}

} // namespace physika
