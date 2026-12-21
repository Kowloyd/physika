// PHYSIKA - Oversampler.h
// Linear-phase half-band FIR oversampler (1x / 2x / 4x), polyphase, allocation-free after prepare().
// Latency is an INTEGER number of base-rate samples so the dry path can be aligned exactly:
//   1x: 0 samples, 2x: 19 samples, 4x: 24 samples.
#pragma once

#include "DspCommon.h"

namespace physika
{
class HalfbandFIR
{
public:
    void design (int numTaps, float kaiserBeta)
    {
        taps = numTaps;
        h.assign ((size_t) numTaps, 0.0f);
        const int c = (numTaps - 1) / 2;
        auto bessel0 = [] (double x) { double sum = 1, term = 1; for (int k = 1; k < 30; ++k) { term *= (x / (2 * k)) * (x / (2 * k)); sum += term; } return sum; };
        double sum = 0;
        for (int n = 0; n < numTaps; ++n)
        {
            const double t = n - c;
            const double sinc = t == 0 ? 1.0 : std::sin (M_PI * t / 2.0) / (M_PI * t / 2.0);
            const double r = (2.0 * n) / (numTaps - 1) - 1.0;
            const double w = bessel0 (kaiserBeta * std::sqrt (std::max (0.0, 1.0 - r * r))) / bessel0 (kaiserBeta);
            h[(size_t) n] = (float) (0.5 * sinc * w);
            sum += h[(size_t) n];
        }
        for (auto& v : h) v = (float) (v / sum);
        hist.assign ((size_t) numTaps * 2, 0.0f);
        pos = 0;
    }
    void reset() { std::fill (hist.begin(), hist.end(), 0.0f); pos = 0; }

    /** Push one sample at the high rate and get one filtered output (direct form, mirrored buffer). */
    inline float process (float x) noexcept
    {
        pos = (pos == 0 ? taps : pos) - 1;
        hist[(size_t) pos] = x;
        hist[(size_t) (pos + taps)] = x;
        const float* hp = hist.data() + pos;
        const int c = (taps - 1) / 2;
        float acc = h[(size_t) c] * hp[c];
        for (int k = (c + 1) & 1; k < taps; k += 2) acc += h[(size_t) k] * hp[k]; // taps at even distance from the centre are zero
        return acc;
    }
    /** Push without computing the output (decimator's discarded phase). */
    inline void push (float x) noexcept
    {
        pos = (pos == 0 ? taps : pos) - 1;
        hist[(size_t) pos] = x;
        hist[(size_t) (pos + taps)] = x;
    }
    int numTaps() const noexcept { return taps; }

private:
    std::vector<float> h, hist;
    int taps = 1, pos = 0;
};

class Oversampler
{
public:
    static constexpr int kMaxFactor = 4;

    void prepare (int maxBlock)
    {
        for (int ch = 0; ch < 2; ++ch)
        {
            up1[ch].design (39, 7.5f);  dn1[ch].design (39, 7.5f);
            up2[ch].design (19, 7.0f);  dn2[ch].design (19, 7.0f);
            pad[ch].prepare (8);
            buf[ch].assign ((size_t) maxBlock * kMaxFactor + 8, 0.0f);
        }
    }
    void reset()
    {
        for (int ch = 0; ch < 2; ++ch) { up1[ch].reset(); dn1[ch].reset(); up2[ch].reset(); dn2[ch].reset(); pad[ch].reset(); }
    }
    void setFactor (int f) noexcept { factor = (f >= 4 ? 4 : (f >= 2 ? 2 : 1)); }
    int  getFactor() const noexcept { return factor; }

    /** Latency in base-rate samples for a given factor. */
    static int latencyFor (int f) noexcept { return f >= 4 ? 24 : (f >= 2 ? 19 : 0); }
    int latency() const noexcept { return latencyFor (factor); }

    /** Upsamples n base-rate samples. Returns the high-rate buffer (n * factor samples). */
    float* upsample (int ch, const float* in, int n) noexcept
    {
        float* out = buf[(size_t) ch].data();
        if (factor == 1) { std::memcpy (out, in, sizeof (float) * (size_t) n); return out; }
        if (factor == 2)
        {
            for (int i = 0; i < n; ++i) { out[2 * i] = 2.0f * up1[ch].process (in[i]); out[2 * i + 1] = 2.0f * up1[ch].process (0.0f); }
            return out;
        }
        for (int i = 0; i < n; ++i)
        {
            const float a = 2.0f * up1[ch].process (in[i]);
            const float b = 2.0f * up1[ch].process (0.0f);
            out[4 * i + 0] = 2.0f * up2[ch].process (a);
            out[4 * i + 1] = 2.0f * up2[ch].process (0.0f);
            out[4 * i + 2] = 2.0f * up2[ch].process (b);
            out[4 * i + 3] = 2.0f * up2[ch].process (0.0f);
        }
        return out;
    }

    /** Downsamples the internal high-rate buffer (already processed in place) into out (n samples). */
    void downsample (int ch, float* out, int n) noexcept
    {
        const float* in = buf[(size_t) ch].data();
        if (factor == 1) { std::memcpy (out, in, sizeof (float) * (size_t) n); return; }
        if (factor == 2)
        {
            // evaluate the filter on the even (original-sample) phase, then feed the odd phase
            for (int i = 0; i < n; ++i) { out[i] = dn1[ch].process (in[2 * i]); dn1[ch].push (in[2 * i + 1]); }
            return;
        }
        for (int i = 0; i < n; ++i)
        {
            float s[4];
            for (int k = 0; k < 4; ++k) { pad[ch].push (in[4 * i + k]); s[k] = pad[ch].readInt (2); } // +2 high-rate samples -> integer latency
            const float a = dn2[ch].process (s[0]); dn2[ch].push (s[1]);
            const float b = dn2[ch].process (s[2]); dn2[ch].push (s[3]);
            out[i] = dn1[ch].process (a); dn1[ch].push (b);
        }
    }

private:
    HalfbandFIR up1[2], dn1[2], up2[2], dn2[2];
    DelayLine pad[2];
    std::vector<float> buf[2];
    int factor = 1;
};

} // namespace physika
