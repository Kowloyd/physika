// MODULE 06 - DIFFRACTION
// Physically informed approximation of sound meeting an obstacle with an aperture:
//  * Shadow:  wavelengths shorter than the obstacle (f > c / size) cannot bend into the
//             geometric shadow -> the direct path is low-passed at c / size.
//  * Aperture: an opening transmits wavelengths smaller than ~2x its width well, longer ones
//             poorly -> high-pass at c / (2 * width).
//  * Edge waves: each edge of the obstacle re-radiates a delayed, low-passed wave (the
//             Biot-Tolstoy-Medwin edge-diffraction picture). Extra path = 2 (sqrt(h^2 + D^2) - D),
//             h = half obstacle size, D = listener distance. Sharp edges diffract more HF than
//             rounded ones (Edge Character). The two edges are placed left/right (Dispersion
//             sets the asymmetry of their paths), which creates the characteristic spatial smear.
//  * Freq Response is a tilt of the whole result; Depth blends free-field vs. diffracted field.
#include "../Modules.h"

namespace physika
{
DiffractionModule::Geometry DiffractionModule::computeGeometry (const float* p) noexcept
{
    Geometry g {};
    const float c = kSpeedOfSound;
    const float h = 0.5f * p[Obstacle];
    const float D = p[Distance];
    g.shadowHz   = clampf (c / p[Obstacle], 30.0f, 18000.0f);
    g.apertureHz = clampf (c / (2.0f * p[Aperture]), 20.0f, 12000.0f);
    const float edge = p[Edge] * 0.01f;
    g.edgeHz = clampf ((c / (kPi * std::max (0.05f, h))) * (4.0f - 3.2f * edge) + 300.0f, 200.0f, 16000.0f);
    const float asym = p[Dispersion] * 0.01f;
    for (int e = 0; e < 2; ++e)
    {
        const float he = h * (1.0f + (e == 0 ? -0.6f : 0.6f) * asym);
        const float extra = 2.0f * (std::sqrt (he * he + D * D) - D);
        g.edgeDelayMs[e] = 1000.0f * extra / c + 0.05f;
    }
    // edge-wave amplitude falls with distance relative to the obstacle size
    g.edgeGain = clampf (0.5f * h / (h + 0.25f * D), 0.05f, 0.5f);
    return g;
}

void DiffractionModule::prepareDsp (double sr, int)
{
    for (auto& l : line) l.prepare ((int) (sr * 0.12));
}

void DiffractionModule::resetDsp()
{
    for (int ch = 0; ch < 2; ++ch)
    {
        line[ch].reset(); shadow[ch].reset(); aperture[ch].reset(); tiltLo[ch].reset(); tiltHi[ch].reset();
        edgeLp[ch][0].reset(); edgeLp[ch][1].reset();
        edgeDelay[ch][0] = edgeDelay[ch][1] = -1.0f;
    }
}

void DiffractionModule::updateParameters (const float* p)
{
    geo = computeGeometry (p);
    depth = p[Depth] * 0.01f;
    spread = p[Dispersion] * 0.01f;
    const float tilt = p[Response] * 0.01f * 9.0f;
    for (int ch = 0; ch < 2; ++ch)
    {
        shadow[ch].setLowpass (geo.shadowHz, 0.6f, srf);
        aperture[ch].setHighpass (geo.apertureHz, 0.6f, srf);
        tiltLo[ch].setLowShelf (500.0f, -tilt, srf);
        tiltHi[ch].setHighShelf (2500.0f, tilt, srf);
        edgeLp[ch][0].setCutoff (geo.edgeHz, srf);
        edgeLp[ch][1].setCutoff (geo.edgeHz * 0.8f, srf);
    }
    setTelemetry (0, geo.shadowHz);
    setTelemetry (1, geo.edgeDelayMs[0]);
    setTelemetry (2, geo.apertureHz);
    setTelemetry (3, geo.edgeDelayMs[1]);
}

void DiffractionModule::processDsp (float* L, float* R, int n)
{
    for (int ch = 0; ch < 2; ++ch)
    {
        float* x = ch == 0 ? L : R;
        float target[2];
        for (int e = 0; e < 2; ++e)
        {
            target[e] = clampf (geo.edgeDelayMs[e] * 0.001f * srf, 1.0f, (float) line[ch].maxDelay());
            if (edgeDelay[ch][e] < 0.0f) edgeDelay[ch][e] = target[e]; // snap after reset
        }
        // edge nearest to this ear dominates (spatial cue)
        const float near = ch == 0 ? 0 : 1;
        const float gNear = geo.edgeGain * (1.0f + 0.6f * spread), gFar = geo.edgeGain * (1.0f - 0.6f * spread);
        for (int i = 0; i < n; ++i)
        {
            const float in = x[i];
            line[ch].push (in);
            for (int e = 0; e < 2; ++e) edgeDelay[ch][e] += (target[e] - edgeDelay[ch][e]) * 0.002f;
            const float e0 = edgeLp[ch][0].lowpass (line[ch].read (edgeDelay[ch][0]));
            const float e1 = edgeLp[ch][1].lowpass (line[ch].read (edgeDelay[ch][1]));
            const float edges = near == 0 ? (gNear * e0 + gFar * e1) : (gFar * e0 + gNear * e1);
            const float direct = aperture[ch].process (shadow[ch].process (in));
            const float diffracted = 0.75f * direct + edges;
            float y = in + (diffracted - in) * depth;
            y = tiltHi[ch].process (tiltLo[ch].process (y));
            x[i] = y;
        }
    }
}

} // namespace physika
