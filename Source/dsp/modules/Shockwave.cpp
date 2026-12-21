// MODULE 11 - SHOCKWAVE
// In a finite-amplitude wave the local propagation speed grows with pressure (c + beta * u), so
// compressions overtake rarefactions and the waveform steepens into an N-shaped shock front
// (Burgers' equation). This module reproduces that mechanism directly: an amplitude-dependent
// propagation delay at the oversampled rate (peaks arrive earlier than troughs), followed by the
// nonlinear stages of a high-pressure source: compression, transient emphasis, even/odd
// harmonic asymmetry, wave folding and saturation. Everything nonlinear runs at 1x/2x/4x with
// linear-phase oversampling; the dry path is delayed by the exact same latency.
#include "../Modules.h"

namespace physika
{
float ShockwaveModule::shape (const float* p, float x) noexcept
{
    const float drive = 1.0f + p[Intensity] * 0.02f;
    x *= drive;
    const float h = p[Harmonics] * 0.01f;
    x = clampf (x, -3.0f, 3.0f);
    if (h > 0) x = x + 0.35f * h * (x * x - 0.25f);        // even harmonics (asymmetry, DC removed later)
    else       x = x + 0.20f * h * x * x * x;               // odd harmonics
    const float f = p[Fold] * 0.01f;
    if (f > 0) { const float g = 1.0f + 5.0f * f; x = x + (std::sin (g * x * kPi * 0.5f) - x) * f; }
    const float s = p[Saturation] * 0.01f;
    if (s > 0) { const float d = 1.0f + 9.0f * s; x = x + (fastTanh (d * x) / fastTanh (d) - x) * s; }
    x /= std::sqrt (drive);
    return 2.0f * fastTanh (0.5f * x); // output ceiling (+6 dBFS), transparent at normal levels
}

void ShockwaveModule::renderCycle (const float* p, float* out, int n) noexcept
{
    // implicit (Burgers) solution of a steepened sine: y = sin(phi + beta * y)
    const float beta = p[Intensity] * 0.0085f;
    for (int i = 0; i < n; ++i)
    {
        const float ph = kTwoPi * (float) i / (float) n;
        float y = std::sin (ph);
        for (int it = 0; it < 12; ++it) y = std::sin (ph + beta * y);
        out[i] = shape (p, y);
    }
}

void ShockwaveModule::prepareDsp (double sr, int maxBlockSize)
{
    os.prepare (maxBlockSize);
    for (int ch = 0; ch < 2; ++ch)
    {
        steep[ch].prepare (kSteepeningSamples * 2 * Oversampler::kMaxFactor + 8);
        dc[ch].prepare (sr, 10.0f);
        fast[ch].prepare (sr, 0.5f, 8.0f);
        slow[ch].prepare (sr, 15.0f, 120.0f);
        comp[ch].prepare (sr, 3.0f, 90.0f);
        tmp[ch].assign ((size_t) maxBlockSize, 0.0f);
    }
}

void ShockwaveModule::resetDsp()
{
    os.reset();
    for (int ch = 0; ch < 2; ++ch) { steep[ch].reset(); dc[ch].reset(); fast[ch].reset(); slow[ch].reset(); comp[ch].reset(); }
    grDb = 0; boost = 1;
}

void ShockwaveModule::updateParameters (const float* p)
{
    std::memcpy (params, p, sizeof (params));
    const int q = (int) p[Quality];
    os.setFactor (q == 0 ? 1 : (q == 1 ? 2 : 4));
}

void ShockwaveModule::processDsp (float* L, float* R, int n)
{
    const float thrDb = params[Threshold];
    const float ratio = 1.0f + params[Compression] * 0.09f;
    const float transient = params[Transient] * 0.01f;
    float maxGr = 0.0f, maxBoost = 1.0f;

    // ---- base rate: compression + transient emphasis --------------------------------------
    for (int ch = 0; ch < 2; ++ch)
    {
        float* x = ch == 0 ? L : R;
        for (int i = 0; i < n; ++i)
        {
            const float e  = comp[ch].process (x[i]);
            const float eDb = gainToDb (e);
            float gr = 0.0f;
            const float over = eDb - thrDb;
            if (over > 3.0f) gr = over * (1.0f - 1.0f / ratio);
            else if (over > -3.0f) gr = (over + 3.0f) * (over + 3.0f) / 12.0f * (1.0f - 1.0f / ratio); // 6 dB soft knee
            const float makeup = (-thrDb) * (1.0f - 1.0f / ratio) * 0.3f;
            const float f = fast[ch].process (x[i]), s = slow[ch].process (x[i]);
            const float b = 1.0f + transient * 3.0f * clampf ((f - s) / (s + 1.0e-3f), 0.0f, 2.0f);
            tmp[ch][(size_t) i] = x[i] * dbToGain (makeup - gr) * b;
            maxGr = std::max (maxGr, gr); maxBoost = std::max (maxBoost, b);
        }
    }

    // ---- oversampled: amplitude-dependent propagation + shaping ---------------------------
    const int factor = os.getFactor();
    const float tau0 = (float) (kSteepeningSamples * factor);
    const float k = params[Intensity] * 0.01f * (tau0 - 2.0f) / 1.5f;
    for (int ch = 0; ch < 2; ++ch)
    {
        float* hr = os.upsample (ch, tmp[ch].data(), n);
        const int m = n * factor;
        for (int i = 0; i < m; ++i)
        {
            const float x = hr[i];
            steep[ch].push (x);
            const float d = clampf (tau0 - k * clampf (x, -1.5f, 1.5f), 1.0f, 2.0f * tau0 - 1.0f);
            hr[i] = shape (params, steep[ch].read (d));
        }
        float* out = ch == 0 ? L : R;
        os.downsample (ch, out, n);
        for (int i = 0; i < n; ++i) out[i] = dc[ch].process (out[i]);
    }
    setTelemetry (0, maxGr);
    setTelemetry (1, maxBoost);
}

} // namespace physika
