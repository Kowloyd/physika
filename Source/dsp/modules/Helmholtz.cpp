// MODULE 02 - HELMHOLTZ
// A Helmholtz resonator is a mass (air plug in the neck) on a spring (air volume):
//      f0 = c / (2 pi) * sqrt(A / (V * L))
// Scaling every dimension by "Body Size" s gives A ~ s^2, V ~ s^3, L ~ s  ->  f0 ~ 1/s.
// The neck resonance is a 2nd-order mass-spring-damper, implemented with a TPT state-variable
// band-pass (stable under modulation). Real cavities also show higher (inharmonic) cavity modes;
// two of these are added with ratios/gains/damping taken from the selected wall material.
// Damping lowers the effective Q (viscous + radiation losses). Feedback re-injects the radiated
// sound into the neck (sustained ringing) through a soft limiter and a DC blocker.
#include "../Modules.h"

namespace physika
{
namespace
{
    struct MaterialData { float ratio2, ratio3, gain2, gain3, dampScale, brightness; };
    constexpr MaterialData kMaterials[5] = {
        { 2.10f, 3.60f, 0.50f, 0.30f, 1.00f, 0.55f }, // wood
        { 2.76f, 5.40f, 0.70f, 0.50f, 0.35f, 1.00f }, // glass
        { 2.92f, 4.95f, 0.80f, 0.60f, 0.25f, 0.90f }, // metal
        { 1.90f, 3.10f, 0.35f, 0.15f, 1.60f, 0.35f }, // clay
        { 2.30f, 3.90f, 0.45f, 0.25f, 1.20f, 0.70f }, // plastic
    };
}

HelmholtzModule::Modes HelmholtzModule::computeModes (const float* p) noexcept
{
    const auto& m = kMaterials[(int) clampf (p[Material], 0, 4)];
    const float cavity  = p[Cavity] * 0.01f;
    const float damping = p[Damping] * 0.01f;
    const float f0 = clampf (p[Freq] / std::max (0.05f, p[Size]), 10.0f, 18000.0f);
    const float qEff = std::max (0.3f, p[Q] / (1.0f + 4.0f * damping * m.dampScale));
    const float stretch = 0.6f + 0.8f * cavity;
    Modes out {};
    out.freq[0] = f0;
    out.freq[1] = f0 * (1.0f + (m.ratio2 - 1.0f) * stretch);
    out.freq[2] = f0 * (1.0f + (m.ratio3 - 1.0f) * stretch);
    out.gain[0] = 1.0f;
    out.gain[1] = m.gain2 * cavity;
    out.gain[2] = m.gain3 * cavity;
    out.q[0] = qEff;
    out.q[1] = std::max (0.3f, qEff * (1.2f - damping * m.dampScale * 0.5f));
    out.q[2] = std::max (0.3f, qEff * (1.4f - damping * m.dampScale * 0.7f));
    out.brightness = m.brightness * (1.0f - 0.6f * damping);
    return out;
}

float HelmholtzModule::magnitudeAt (const Modes& m, float hz) noexcept
{
    // normalised band-pass: |H| = 1 / sqrt(1 + Q^2 (f/fc - fc/f)^2), phases ignored for display
    float sum = 0.0f;
    for (int k = 0; k < 3; ++k)
    {
        const float r = hz / m.freq[k] - m.freq[k] / hz;
        sum += m.gain[k] / std::sqrt (1.0f + m.q[k] * m.q[k] * r * r);
    }
    return sum;
}

void HelmholtzModule::prepareDsp (double sr, int)
{
    for (auto& d : dc) d.prepare (sr, 15.0f);
}

void HelmholtzModule::resetDsp()
{
    for (auto& ch : res) for (auto& r : ch) r.reset();
    for (auto& t : tone) t.reset();
    for (auto& d : dc) d.reset();
    fbState[0] = fbState[1] = 0.0f;
}

void HelmholtzModule::updateParameters (const float* p)
{
    modes = computeModes (p);
    feedback = p[Feedback] * 0.01f;
    for (int ch = 0; ch < 2; ++ch)
    {
        for (int k = 0; k < 3; ++k) res[ch][k].set (modes.freq[k], modes.q[k], srf);
        tone[ch].setCutoff (2000.0f + 16000.0f * modes.brightness, srf);
    }
    setTelemetry (0, modes.freq[0]);
}

void HelmholtzModule::processDsp (float* L, float* R, int n)
{
    // input normalisation keeps the loudness roughly independent of Q
    const float inGain = 1.0f / std::sqrt (std::max (1.0f, modes.q[0] * 0.25f));
    float peak = 0.0f;
    for (int ch = 0; ch < 2; ++ch)
    {
        float* x = ch == 0 ? L : R;
        for (int i = 0; i < n; ++i)
        {
            const float drive = x[i] * inGain + feedback * fastTanh (fbState[ch]);
            float y = 0.0f;
            for (int k = 0; k < 3; ++k) y += modes.gain[k] * res[ch][k].bandpassNorm (drive);
            y = dc[ch].process (tone[ch].lowpass (y));
            fbState[ch] = y;
            x[i] = y;
            peak = std::max (peak, std::fabs (y));
        }
    }
    setTelemetry (1, peak);
}

} // namespace physika
