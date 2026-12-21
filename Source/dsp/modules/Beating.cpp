// MODULE 08 - BEATING
// Two tones of slightly different frequency f and f + df superpose into a tone whose amplitude
// pulsates at |df|. Here every partial of the input gets a partner shifted by df (single-sideband
// shift of the analytic signal), so the whole sound beats - not a tremolo, a true superposition.
// A second partner at df * Harmonic Ratio adds a second beat layer. Rate lets df drift slowly
// (organic, like two slightly detuned strings). Stereo Offset detunes df between ears (binaural
// beating). Shape adds an amplitude gate synchronised to the beat phase for sharper pulses.
#include "../Modules.h"

namespace physika
{
float BeatingModule::beatEnvelope (const float* p, float t) noexcept
{
    const float depth = p[Depth] * 0.01f;
    const float th1 = kTwoPi * p[Diff] * t + p[Phase] * kPi / 180.0f;
    const float th2 = kTwoPi * p[Diff] * p[Ratio] * t;
    // |1 + d e^{j th1} + 0.5 d e^{j th2}| / (1 + 1.5 d)
    const float re = 1.0f + depth * std::cos (th1) + 0.5f * depth * std::cos (th2);
    const float im = depth * std::sin (th1) + 0.5f * depth * std::sin (th2);
    float env = std::sqrt (re * re + im * im) / (1.0f + 1.5f * depth);
    const float shape = p[Shape] * 0.01f;
    const float pulse = std::pow (0.5f + 0.5f * std::cos (th1), 1.0f + 8.0f * shape);
    return env * (1.0f - shape + shape * pulse);
}

void BeatingModule::prepareDsp (double, int) {}

void BeatingModule::resetDsp()
{
    for (int ch = 0; ch < 2; ++ch) { hilbert[ch].reset(); ph1[ch] = ph2[ch] = 0.0; }
    drift = 0.0;
}

void BeatingModule::updateParameters (const float* p)
{
    diff = p[Diff]; rate = p[Rate]; depth = p[Depth] * 0.01f; phase = p[Phase] * kPi / 180.0f;
    ratio = p[Ratio]; stereo = p[Stereo]; shape = p[Shape] * 0.01f;
}

void BeatingModule::processDsp (float* L, float* R, int n)
{
    drift += rate * n / sampleRate; drift -= std::floor (drift);
    const float df = diff * (1.0f + 0.3f * std::sin (kTwoPi * (float) drift));
    const float norm = 1.0f / (1.0f + 1.5f * depth);
    for (int ch = 0; ch < 2; ++ch)
    {
        float* x = ch == 0 ? L : R;
        const double f1 = df + (ch == 0 ? -0.5f : 0.5f) * stereo;
        const double f2 = f1 * ratio;
        for (int i = 0; i < n; ++i)
        {
            float re, im;
            hilbert[ch].process (x[i], re, im);
            ph1[ch] += f1 / sampleRate; ph1[ch] -= std::floor (ph1[ch]);
            ph2[ch] += f2 / sampleRate; ph2[ch] -= std::floor (ph2[ch]);
            const float t1 = kTwoPi * (float) ph1[ch] + phase, t2 = kTwoPi * (float) ph2[ch];
            const float c1 = re * std::cos (t1) - im * std::sin (t1);
            const float c2 = re * std::cos (t2) - im * std::sin (t2);
            float y = (re + depth * (c1 + 0.5f * c2)) * norm;
            if (shape > 0.0f)
            {
                const float pulse = std::pow (0.5f + 0.5f * std::cos (t1), 1.0f + 8.0f * shape);
                y *= 1.0f - shape + shape * pulse * 1.6f;
            }
            x[i] = y;
        }
    }
    setTelemetry (0, (float) ph1[0]);
    setTelemetry (1, df);
}

} // namespace physika
