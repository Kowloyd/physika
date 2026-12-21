// MODULE 04 - INTERFERENCE
// Superposition of two coherent wavefronts. The input is turned into an analytic signal
// (re + j im) with a 90-degree all-pass network; the second wavefront is the same signal
// rotated by a phase angle, optionally rotating continuously (frequency offset = single-sideband
// shift) and travelling a different path length (delay). Summation gives constructive (0 deg)
// and destructive (180 deg) interference and moving comb structures when delay/offset change.
//   y = (re + depth * Rot(theta) * analytic(t - tau)) / (1 + depth)
#include "../Modules.h"

namespace physika
{
float InterferenceModule::combMagnitude (float hz, float delayMs, float phaseDeg, float depth) noexcept
{
    // |1 + depth * e^{-j(2 pi f tau + phi)}| / (1 + depth)
    const float ang = kTwoPi * hz * delayMs * 0.001f + phaseDeg * kPi / 180.0f;
    const float re = 1.0f + depth * std::cos (ang), im = -depth * std::sin (ang);
    return std::sqrt (re * re + im * im) / (1.0f + depth);
}

void InterferenceModule::prepareDsp (double sr, int)
{
    for (auto& l : line) l.prepare ((int) (sr * 0.06));
}

void InterferenceModule::resetDsp()
{
    for (int ch = 0; ch < 2; ++ch) { hilbert[ch].reset(); line[ch].reset(); rot[ch] = 0.0; curDelay[ch] = -1.0f; }
    lfo = 0.0;
}

void InterferenceModule::updateParameters (const float* p)
{
    phase = p[Phase] * kPi / 180.0f;
    offset = p[Offset];
    delayMs = p[Delay];
    depth = p[Depth] * 0.01f;
    mod = p[Modulation] * 0.01f;
    stereoPhase = p[StereoPhase] * kPi / 180.0f;
    spread = p[Spread] * 0.01f;
}

void InterferenceModule::processDsp (float* L, float* R, int n)
{
    lfo += 0.21 * n / sampleRate;
    lfo -= std::floor (lfo);
    const float sweep = std::sin (kTwoPi * (float) lfo);
    const float norm = 1.0f / (1.0f + depth);
    for (int ch = 0; ch < 2; ++ch)
    {
        float* x = ch == 0 ? L : R;
        const float side = ch == 0 ? -1.0f : 1.0f;
        float dMs = delayMs * (1.0f + side * 0.5f * spread) * (1.0f + 0.6f * mod * sweep * side) + 0.02f;
        const float targetDelay = clampf (dMs * 0.001f * srf, 0.0f, (float) line[ch].maxDelay());
        if (curDelay[ch] < 0.0f) curDelay[ch] = targetDelay; // snap after reset
        const float dStep = (targetDelay - curDelay[ch]) / (float) n;
        const float basePhase = phase + side * 0.5f * stereoPhase;
        const double inc = offset / sampleRate;
        for (int i = 0; i < n; ++i)
        {
            float re, im;
            hilbert[ch].process (x[i], re, im);
            rot[ch] += inc; rot[ch] -= std::floor (rot[ch]);
            const float th = basePhase + kTwoPi * (float) rot[ch];
            const float shifted = re * std::cos (th) - im * std::sin (th);
            line[ch].push (shifted);
            curDelay[ch] += dStep;
            x[i] = (re + depth * line[ch].read (curDelay[ch])) * norm;
        }
        if (ch == 0)
        {
            setTelemetry (0, std::fmod (basePhase + kTwoPi * (float) rot[0], kTwoPi));
            setTelemetry (1, curDelay[0] / srf * 1000.0f);
        }
    }
}

} // namespace physika
