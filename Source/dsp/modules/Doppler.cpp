// MODULE 01 - DOPPLER
// A point source moves along a trajectory around a listener with two ears. Each ear reads the
// (mono) source signal from a delay line with delay = distance(t) / c. Because the delay changes
// continuously, the instantaneous pitch ratio is 1 - d(delay)/dt: the physical Doppler shift,
// including the binaural differences between the ears. Distance also drives 1/r attenuation and
// air absorption. Non-periodic paths crossfade into their next cycle so there is never a jump.
#include "../Modules.h"

namespace physika
{
static constexpr float kMaxPathHalf = 150.0f;

float DopplerModule::pathLength (int t, float d) noexcept
{
    const float L = std::min (6.0f * d + 20.0f, kMaxPathHalf);
    switch (t)
    {
        case 0:  return 2.0f * L;
        case 1:  return kTwoPi * 0.9f * d;
        case 2:
        case 3:  return std::max (1.0f, L - d);
        default: return 6.1f * 2.0f * d;
    }
}

void DopplerModule::sourcePosition (int t, double ph, float d, float dirDeg, float& x, float& y) noexcept
{
    const float L = std::min (6.0f * d + 20.0f, kMaxPathHalf);
    const float u = (float) ph;
    float px = 0, py = 0;
    switch (t)
    {
        case 0: px = -L + 2.0f * L * u; py = d; break;                                     // linear pass-by
        case 1: px = 0.9f * d * std::cos (kTwoPi * u); py = d + 0.9f * d * std::sin (kTwoPi * u); break; // orbit
        case 2: px = 0.35f * d; py = L - (L - d) * u; break;                               // approach
        case 3: px = 0.35f * d; py = d + (L - d) * u; break;                               // depart
        default: px = 2.0f * d * std::sin (kTwoPi * u); py = 1.5f * d + d * std::sin (2.0f * kTwoPi * u); break; // figure 8
    }
    const float a = dirDeg * kPi / 180.0f, c = std::cos (a), s = std::sin (a);
    x = px * c - py * s;
    y = px * s + py * c;
}

void DopplerModule::prepareDsp (double sr, int)
{
    const float maxDist = std::sqrt (kMaxPathHalf * kMaxPathHalf + 80.0f * 80.0f);
    line.prepare ((int) (sr * (2.0 * maxDist / kSpeedOfSound + 0.05)));
}

void DopplerModule::resetDsp()
{
    line.reset();
    for (auto& a : air) a.reset();
    phase = 0.0;
    lastDelay[0] = lastDelay[1] = 0.0f;
}

void DopplerModule::updateParameters (const float* p)
{
    speed = p[Speed]; distance = p[Distance]; direction = p[Direction];
    trajectory = (int) p[Trajectory]; pitch = p[Pitch] * 0.01f; stereo = p[Stereo] * 0.01f;
    accel = p[Accel] * 0.009f; depth = p[Depth] * 0.01f;
}

float DopplerModule::tapDelay (int ear, double ph, double incPerSample) const noexcept
{
    // The sound heard now left the source at the emission (retarded) time t_e = t - D, where
    // D = r(t_e) / c'. Solved by fixed-point iteration (contraction factor v/c' < 1).
    // c' = c / pitch: pitch = 0 -> no Doppler, 1 = physical, 2 = exaggerated.
    const float earX = (ear == 0 ? -1.0f : 1.0f) * (0.09f + 0.6f * stereo);
    float dSamples = 0.0f;
    for (int it = 0; it < 4; ++it)
    {
        float x, y;
        sourcePosition (trajectory, ph - (double) dSamples * incPerSample, distance, direction, x, y);
        const float r = std::sqrt ((x - earX) * (x - earX) + y * y);
        dSamples = (distance + (r - distance) * pitch) / kSpeedOfSound * srf;
        if (pitch <= 0.0f) break;
    }
    return dSamples + 2.0f;
}

void DopplerModule::processDsp (float* L, float* R, int n)
{
    const float len = pathLength (trajectory, distance);
    const bool periodic = (trajectory == 1 || trajectory == 4);
    const double baseInc = speed / (len * srf);
    float x = 0, y = 0;

    // per-block air absorption and level (distance at block start)
    sourcePosition (trajectory, phase, distance, direction, x, y);
    const float rNow = std::max (0.3f, std::sqrt (x * x + y * y));
    const float att  = std::pow (clampf (distance / rNow, 0.02f, 3.0f), depth);
    const float cutoff = 20000.0f / (1.0f + depth * rNow * 0.08f);
    const float azim = clampf (x / rNow, -1.0f, 1.0f); // -1 left ... +1 right
    const float gl = att * (1.0f - 0.45f * stereo * std::max (0.0f, azim));
    const float gr = att * (1.0f - 0.45f * stereo * std::max (0.0f, -azim));
    for (auto& a : air) a.setCutoff (cutoff, srf);

    for (int i = 0; i < n; ++i)
    {
        line.push (0.5f * (L[i] + R[i]));
        const double inc = baseInc * (1.0 + accel * std::cos (kTwoPi * (phase - 0.5)));
        phase += inc;
        if (phase >= 1.0) phase -= 1.0;

        float out[2];
        for (int ear = 0; ear < 2; ++ear)
        {
            const float d = tapDelay (ear, phase, inc);
            float s = line.read (d);
            if (! periodic && phase > 0.92)
            {
                const float t = (float) ((phase - 0.92) / 0.08);
                const float w = 0.5f - 0.5f * std::cos (kPi * t);
                const float d2 = tapDelay (ear, phase - 1.0, inc);
                s = s * (1.0f - w) + line.read (d2) * w;
            }
            out[ear] = air[ear].lowpass (s);
            if (i == n - 1)
            {
                const float ratio = 1.0f - (d - lastDelay[ear]) / (float) n; // instantaneous pitch ratio of the primary tap
                if (ear == 0 && lastDelay[ear] > 0.0f && std::fabs (d - lastDelay[ear]) < 0.5f * (float) n)
                    setTelemetry (1, clampf (ratio, 0.25f, 4.0f));
                lastDelay[ear] = d;
            }
        }
        L[i] = out[0] * gl;
        R[i] = out[1] * gr;
    }
    setTelemetry (0, (float) phase);
    setTelemetry (2, x);
    setTelemetry (3, y);
}

} // namespace physika
