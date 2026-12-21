// MODULE 07 - REFRACTION
// Sound speed depends on the medium:  c = 331.3 * sqrt(1 + T/273.15) / sqrt(rho_rel).
// A vertical temperature gradient bends rays (Snell's law): with a temperature inversion
// (positive gradient here) rays curve back down and a second, refracted ray reaches the listener
// in addition to the direct ray; with a lapse gradient (negative) rays curve upward, the direct
// ray enters a shadow zone and loses level and high frequencies.
// The model propagates the signal along two rays with separate delay lines:
//   direct ray     : turbulent fluctuation of the travel time
//   refracted ray  : extra arc length (curvature = gradient * Refraction) at the medium's speed,
//                    plus its own fluctuation.
// Time-varying travel time produces the audible frequency drift (Frequency Shift sets the size of
// the travel-time fluctuation; it is a consequence of the propagation, not a pitch shifter).
// Density slows the medium (longer arc delays) and raises high-frequency absorption.
// Direction pans the refracted arrival; Stereo Movement decorrelates the two ears' turbulence.
#include "../Modules.h"

namespace physika
{
float RefractionModule::speedOfSound (float tempC, float density) noexcept
{
    return 331.3f * std::sqrt (std::max (0.01f, 1.0f + tempC / 273.15f)) / std::sqrt (std::max (0.05f, density));
}

float RefractionModule::refractedExtraMs (float curvature, float density) noexcept
{
    const float pathM = 40.0f;                    // modelled propagation distance
    const float extraLen = pathM * 0.12f * curvature * curvature; // arc vs chord
    return 1000.0f * extraLen / speedOfSound (20.0f, density) * 8.0f; // x8: perceptual scale of the arc
}

void RefractionModule::prepareDsp (double sr, int)
{
    for (auto& l : line) l.prepare ((int) (sr * 0.15));
}

void RefractionModule::resetDsp()
{
    for (int ch = 0; ch < 2; ++ch) { line[ch].reset(); lpDirect[ch].reset(); lpRefr[ch].reset(); dDirect[ch] = dRefr[ch] = -1.0f; }
    for (auto& t : turb) t = {};
}

float RefractionModule::noise (Noise& s, float rateHz, int n) noexcept
{
    // band-limited random walk: new target every 1/rate seconds, cosine interpolation
    s.phase += rateHz * (float) n / srf;
    if (s.phase >= 1.0f) { s.phase -= std::floor (s.phase); s.cur = s.target; s.target = rng.nextBi(); }
    const float w = 0.5f - 0.5f * std::cos (kPi * s.phase);
    return s.cur + (s.target - s.cur) * w;
}

void RefractionModule::updateParameters (const float* p)
{
    amount = p[Amount] * 0.01f; density = p[Density]; gradient = p[Gradient] * 0.01f;
    shift = p[Shift] * 0.01f; direction = p[Direction] * 0.01f; depth = p[Depth] * 0.01f; stereo = p[Stereo] * 0.01f;
}

void RefractionModule::processDsp (float* L, float* R, int n)
{
    const float rate = 0.05f + 1.6f * amount * amount + 0.3f * depth;
    float nz[4];
    for (int k = 0; k < 4; ++k) nz[k] = noise (turb[k], rate * (1.0f + 0.37f * (float) k), n);

    const float curvature = gradient * amount * (1.0f + 0.5f * depth * nz[2]);
    const float extraMs = refractedExtraMs (curvature, density);
    const float fluctMs = shift * 6.0f * depth;
    const float densityLp = 18000.0f / std::sqrt (density);
    const float up = gradient < 0 ? -gradient * amount : 0.0f;   // shadow-zone strength
    const float down = gradient > 0 ? gradient * amount : 0.0f;  // inversion strength
    const float gDirect = 1.0f - 0.7f * up;
    const float gRefr = 0.15f + 0.75f * down;
    const float panR = clampf (0.5f + 0.5f * direction + 0.25f * stereo * nz[3], 0.0f, 1.0f);

    for (int ch = 0; ch < 2; ++ch)
    {
        // ears share the turbulence for stereo = 0, fully independent fluctuations for stereo = 1
        const float a = nz[0], b = ch == 0 ? nz[0] : nz[0] + (nz[1] - nz[0]) * stereo;
        const float tDirect = clampf ((3.0f + fluctMs * (ch == 0 ? a : b)) * 0.001f * srf, 2.0f, (float) line[ch].maxDelay());
        const float tRefr = clampf ((3.0f + extraMs + fluctMs * 0.7f * (ch == 0 ? b : a)) * 0.001f * srf, 2.0f, (float) line[ch].maxDelay());
        if (dDirect[ch] < 0) { dDirect[ch] = tDirect; dRefr[ch] = tRefr; }
        const float s1 = (tDirect - dDirect[ch]) / (float) n, s2 = (tRefr - dRefr[ch]) / (float) n;
        lpDirect[ch].setCutoff (densityLp * (1.0f - 0.85f * up), srf);
        lpRefr[ch].setCutoff (densityLp * 0.6f, srf);
        const float pan = ch == 0 ? std::sqrt (1.0f - panR) : std::sqrt (panR);
        float* x = ch == 0 ? L : R;
        for (int i = 0; i < n; ++i)
        {
            line[ch].push (x[i]);
            dDirect[ch] += s1; dRefr[ch] += s2;
            const float d = lpDirect[ch].lowpass (line[ch].read (dDirect[ch]));
            const float r = lpRefr[ch].lowpass (line[ch].read (dRefr[ch]));
            x[i] = (gDirect * d + gRefr * 1.41f * pan * r) / (1.0f + 0.5f * gRefr);
        }
    }
    setTelemetry (0, curvature);
    setTelemetry (1, nz[0]);
    setTelemetry (2, extraMs);
    setTelemetry (3, panR);
}

} // namespace physika
