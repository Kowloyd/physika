// MODULE 05 - DISPERSION
// In a dispersive medium (stiff strings, springs, plates, ionospheric/water waves) the
// propagation speed depends on frequency, so an impulse arrives as a chirp. This is modelled
// with the group delay of all-pass networks:
//  * Direction < 0 ("lows delayed", highs arrive first - a falling chirp, like a whistler or a
//      spring): 16 first-order all-passes, tau(w) = (1 - a^2) / (1 + 2 a cos w + a^2), whose
//      break frequency moves from fs/4 (neutral, a = 0) down to Frequency as the strength grows.
//  * Direction > 0 ("highs delayed", rising chirp): 8 second-order all-passes spread from
//      Frequency up over Spread octaves, with Q rising towards the top so the delay grows with
//      frequency; Resonance sharpens them.
//  * Both networks are always in series and neutral at zero strength, so the module is a pure
//      all-pass (no comb filtering) for any setting.
//  * The dispersed wave can recirculate through a delay (Time) - repeated, ever more smeared
//      arrivals like a spring tank; recirculation gain follows Resonance.
// Modulation slowly moves the band (a drifting medium).
#include "../Modules.h"

namespace physika
{
namespace
{
    float strengthLow (const float* p)  { return p[DispersionModule::Amount] * 0.01f * std::max (0.0f, -p[DispersionModule::Direction] * 0.01f); }
    float strengthHigh (const float* p) { return p[DispersionModule::Amount] * 0.01f * std::max (0.0f,  p[DispersionModule::Direction] * 0.01f); }
}

float DispersionModule::firstOrderCoefficient (const float* p, float sr) noexcept
{
    const float s = strengthLow (p);
    const float fc = std::exp (s * std::log (std::max (20.0f, p[Freq])) + (1.0f - s) * std::log (sr * 0.25f));
    const float t = std::tan (kPi * clampf (fc, 10.0f, sr * 0.45f) / sr);
    return (t - 1.0f) / (t + 1.0f);
}

float DispersionModule::stageFrequency (const float* p, int k, float modOct) noexcept
{
    const float t = kSecondOrder > 1 ? (float) k / (float) (kSecondOrder - 1) : 0.0f;
    return clampf (p[Freq] * std::pow (2.0f, t * p[Spread] + modOct), 20.0f, 20000.0f);
}

float DispersionModule::stageQ (const float* p, int k) noexcept
{
    const float t = kSecondOrder > 1 ? (float) k / (float) (kSecondOrder - 1) : 0.0f;
    const float rise = std::pow (2.0f, 1.5f * t * p[Spread]);
    return clampf (0.3f + strengthHigh (p) * (1.5f + p[Resonance] * 0.06f) * rise, 0.3f, 40.0f);
}

float DispersionModule::groupDelayMs (const float* p, float hz, float sr) noexcept
{
    const float w = kTwoPi * hz / sr;
    const float a = firstOrderCoefficient (p, sr);
    float total = kFirstOrder * (1.0f - a * a) / (1.0f + 2.0f * a * std::cos (w) + a * a);
    for (int k = 0; k < kSecondOrder; ++k)
    {
        Biquad bq; bq.setAllpass (stageFrequency (p, k), stageQ (p, k), sr);
        auto phaseAt = [&] (float ww)
        {
            const double cr = std::cos (ww), ci = -std::sin (ww), c2r = std::cos (2 * ww), c2i = -std::sin (2 * ww);
            const double nr = bq.b0 + bq.b1 * cr + bq.b2 * c2r, ni = bq.b1 * ci + bq.b2 * c2i;
            const double dr = 1 + bq.a1 * cr + bq.a2 * c2r, di = bq.a1 * ci + bq.a2 * c2i;
            return std::atan2 (ni, nr) - std::atan2 (di, dr);
        };
        const float dw = 1.0e-3f;
        double dphi = phaseAt (w + dw) - phaseAt (w - dw);
        while (dphi > M_PI) dphi -= 2 * M_PI;
        while (dphi < -M_PI) dphi += 2 * M_PI;
        total += (float) (-dphi / (2.0 * dw));
    }
    return total / sr * 1000.0f;
}

void DispersionModule::prepareDsp (double sr, int)
{
    for (auto& f : fbLine) f.prepare ((int) (sr * 0.21));
    for (auto& d : dc) d.prepare (sr, 10.0f);
}

void DispersionModule::resetDsp()
{
    for (int ch = 0; ch < 2; ++ch)
    {
        for (auto& a : ap1[ch]) a.reset();
        for (auto& b : ap2[ch]) b.reset();
        fbLine[ch].reset(); dc[ch].reset();
    }
    lfo = 0.0;
}

void DispersionModule::updateParameters (const float* p)
{
    std::memcpy (params, p, sizeof (params));
    feedback = p[Resonance] * 0.01f * 0.8f;
    timeSamples = clampf (p[Time] * 0.001f * srf, 1.0f, (float) fbLine[0].maxDelay());
    setTelemetry (0, firstOrderCoefficient (p, srf));
    setTelemetry (1, feedback);
}

void DispersionModule::processDsp (float* L, float* R, int n)
{
    lfo += 0.17 * n / sampleRate; lfo -= std::floor (lfo);
    const float modOct = params[Modulation] * 0.01f * 0.8f * std::sin (kTwoPi * (float) lfo);
    float pm[8]; std::memcpy (pm, params, sizeof (pm));
    for (int ch = 0; ch < 2; ++ch)
    {
        pm[Freq] = params[Freq] * std::pow (2.0f, modOct * (ch == 0 ? 1.0f : -1.0f));
        const float a = firstOrderCoefficient (pm, srf);
        for (auto& s : ap1[ch]) s.a = a;
        for (int k = 0; k < kSecondOrder; ++k)
            ap2[ch][k].setAllpass (stageFrequency (pm, k), stageQ (pm, k), srf);

        float* x = ch == 0 ? L : R;
        const float tSamples = timeSamples * (ch == 0 ? 1.0f : 1.07f);
        for (int i = 0; i < n; ++i)
        {
            float v = x[i] + feedback * fbLine[ch].read (tSamples);
            for (auto& s : ap1[ch]) v = s.process (v);
            for (auto& b : ap2[ch]) v = b.process (v);
            v = dc[ch].process (fastTanh (v * 0.5f) * 2.0f); // loop safety
            fbLine[ch].push (v);
            x[i] = v;
        }
    }
}

} // namespace physika
