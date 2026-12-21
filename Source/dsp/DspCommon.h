// PHYSIKA - Advanced Acoustic Phenomena Processor
// DspCommon.h : small, allocation-free DSP building blocks shared by all modules.
// Pure C++17, no JUCE dependency. All buffers are allocated in prepare(), never in process().
#pragma once

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <vector>

namespace physika
{
constexpr float kPi     = 3.14159265358979323846f;
constexpr float kTwoPi  = 6.28318530717958647692f;
constexpr float kSpeedOfSound = 343.0f; // m/s at 20 degC

inline float clampf (float x, float lo, float hi) noexcept { return x < lo ? lo : (x > hi ? hi : x); }
inline float dbToGain (float db) noexcept { return std::pow (10.0f, db * 0.05f); }
inline float gainToDb (float g) noexcept  { return 20.0f * std::log10 (std::max (g, 1.0e-9f)); }
inline float lerp (float a, float b, float t) noexcept { return a + (b - a) * t; }

/** Flushes denormals / NaN / Inf. Used on every recursive state variable. */
inline float sanitize (float x) noexcept
{
    if (! std::isfinite (x)) return 0.0f;
    return std::fabs (x) < 1.0e-15f ? 0.0f : x;
}

/** Bounded soft clipper, |y| < 1 for all x, cheap rational tanh approximation. */
inline float fastTanh (float x) noexcept
{
    x = clampf (x, -4.97f, 4.97f);
    const float x2 = x * x;
    const float a  = x * (135135.0f + x2 * (17325.0f + x2 * (378.0f + x2)));
    const float b  = 135135.0f + x2 * (62370.0f + x2 * (3150.0f + x2 * 28.0f));
    return a / b;
}

/** Sets the CPU flush-to-zero / denormals-are-zero flags for the current scope (x86 + ARM). */
class ScopedFlushDenormals
{
public:
    ScopedFlushDenormals() noexcept;
    ~ScopedFlushDenormals() noexcept;
private:
    intptr_t previous = 0;
};

//==============================================================================
/** Deterministic, lock-free, allocation-free random generator (xorshift32). */
struct Random
{
    uint32_t state = 0x12345678u;
    explicit Random (uint32_t seed = 0x12345678u) noexcept : state (seed ? seed : 1u) {}
    inline uint32_t nextU32() noexcept { state ^= state << 13; state ^= state >> 17; state ^= state << 5; return state; }
    inline float next01() noexcept   { return (float) (nextU32() >> 8) * (1.0f / 16777216.0f); }
    inline float nextBi() noexcept   { return next01() * 2.0f - 1.0f; }
};

//==============================================================================
/** One-pole smoother operating per sample. */
struct OnePoleSmoother
{
    float value = 0.0f, target = 0.0f, coeff = 0.0f;
    void prepare (double sampleRate, float timeMs) noexcept
    {
        coeff = timeMs <= 0.0f ? 1.0f : 1.0f - std::exp (-1.0f / (float (sampleRate) * timeMs * 0.001f));
    }
    void snap (float v) noexcept { value = target = v; }
    inline float next() noexcept { value += (target - value) * coeff; return value; }
};

/** Linear ramp across a block - used for gains so that the end of block lands exactly on target. */
struct LinearRamp
{
    float current = 0.0f;
    template <typename Fn>
    void apply (float target, int n, Fn&& fn) noexcept
    {
        const float step = n > 0 ? (target - current) / (float) n : 0.0f;
        for (int i = 0; i < n; ++i) { current += step; fn (i, current); }
        current = target;
    }
};

//==============================================================================
/** DC blocker (first-order high-pass at ~10-20 Hz). */
struct DcBlocker
{
    float x1 = 0.0f, y1 = 0.0f, r = 0.995f;
    void prepare (double sr, float cutoffHz = 12.0f) noexcept { r = std::exp (-kTwoPi * cutoffHz / (float) sr); }
    void reset() noexcept { x1 = y1 = 0.0f; }
    inline float process (float x) noexcept
    {
        const float y = x - x1 + r * y1;
        x1 = x; y1 = sanitize (y);
        return y1;
    }
};

/** Topology-preserving one-pole filter (stable under fast modulation). */
struct OnePoleTPT
{
    float g = 0.0f, s = 0.0f;
    void setCutoff (float hz, float sr) noexcept
    {
        hz = clampf (hz, 1.0f, sr * 0.49f);
        const float wd = std::tan (kPi * hz / sr);
        g = wd / (1.0f + wd);
    }
    void reset() noexcept { s = 0.0f; }
    inline float lowpass (float x) noexcept
    {
        const float v = (x - s) * g;
        const float y = v + s;
        s = sanitize (y + v);
        return y;
    }
    inline float highpass (float x) noexcept { return x - lowpass (x); }
};

/** Zavalishin state-variable filter (TPT). Provides LP/BP/HP simultaneously. */
struct SvfTPT
{
    float g = 0.0f, k = 1.0f, a1 = 0.0f, a2 = 0.0f, a3 = 0.0f;
    float ic1 = 0.0f, ic2 = 0.0f;
    float lp = 0.0f, bp = 0.0f, hp = 0.0f;

    void set (float hz, float q, float sr) noexcept
    {
        hz = clampf (hz, 5.0f, sr * 0.47f);
        q  = std::max (q, 0.05f);
        g  = std::tan (kPi * hz / sr);
        k  = 1.0f / q;
        a1 = 1.0f / (1.0f + g * (g + k));
        a2 = g * a1;
        a3 = g * a2;
    }
    void reset() noexcept { ic1 = ic2 = lp = bp = hp = 0.0f; }
    inline void process (float x) noexcept
    {
        const float v3 = x - ic2;
        const float v1 = a1 * ic1 + a2 * v3;
        const float v2 = ic2 + a2 * ic1 + a3 * v3;
        ic1 = sanitize (2.0f * v1 - ic1);
        ic2 = sanitize (2.0f * v2 - ic2);
        lp = v2; bp = v1; hp = x - k * v1 - v2;
    }
    /** Constant-peak-gain band-pass (peak = 1 at centre). */
    inline float bandpassNorm (float x) noexcept { process (x); return bp * k; }
};

//==============================================================================
/** Direct-form-I biquad with RBJ cookbook designs. Coefficients are recomputed at control rate. */
struct Biquad
{
    float b0 = 1, b1 = 0, b2 = 0, a1 = 0, a2 = 0;
    float x1 = 0, x2 = 0, y1 = 0, y2 = 0;

    void reset() noexcept { x1 = x2 = y1 = y2 = 0.0f; }
    inline float process (float x) noexcept
    {
        const float y = b0 * x + b1 * x1 + b2 * x2 - a1 * y1 - a2 * y2;
        x2 = x1; x1 = x; y2 = y1; y1 = sanitize (y);
        return y1;
    }
    void setNormalised (double B0, double B1, double B2, double A0, double A1, double A2) noexcept
    {
        b0 = float (B0 / A0); b1 = float (B1 / A0); b2 = float (B2 / A0);
        a1 = float (A1 / A0); a2 = float (A2 / A0);
    }
    void setPeak (float hz, float q, float gainDb, float sr) noexcept
    {
        const double A = std::pow (10.0, gainDb / 40.0), w = 2.0 * M_PI * clampf (hz, 10.0f, sr * 0.45f) / sr;
        const double al = std::sin (w) / (2.0 * q), c = std::cos (w);
        setNormalised (1 + al * A, -2 * c, 1 - al * A, 1 + al / A, -2 * c, 1 - al / A);
    }
    void setLowShelf (float hz, float gainDb, float sr) noexcept
    {
        const double A = std::pow (10.0, gainDb / 40.0), w = 2.0 * M_PI * clampf (hz, 10.0f, sr * 0.45f) / sr;
        const double c = std::cos (w), s = std::sin (w), al = s / 2.0 * std::sqrt (2.0), sa = 2 * std::sqrt (A) * al;
        setNormalised (A * ((A + 1) - (A - 1) * c + sa), 2 * A * ((A - 1) - (A + 1) * c), A * ((A + 1) - (A - 1) * c - sa),
                       (A + 1) + (A - 1) * c + sa, -2 * ((A - 1) + (A + 1) * c), (A + 1) + (A - 1) * c - sa);
    }
    void setHighShelf (float hz, float gainDb, float sr) noexcept
    {
        const double A = std::pow (10.0, gainDb / 40.0), w = 2.0 * M_PI * clampf (hz, 10.0f, sr * 0.45f) / sr;
        const double c = std::cos (w), s = std::sin (w), al = s / 2.0 * std::sqrt (2.0), sa = 2 * std::sqrt (A) * al;
        setNormalised (A * ((A + 1) + (A - 1) * c + sa), -2 * A * ((A - 1) + (A + 1) * c), A * ((A + 1) + (A - 1) * c - sa),
                       (A + 1) - (A - 1) * c + sa, 2 * ((A - 1) - (A + 1) * c), (A + 1) - (A - 1) * c - sa);
    }
    void setAllpass (float hz, float q, float sr) noexcept
    {
        const double w = 2.0 * M_PI * clampf (hz, 10.0f, sr * 0.45f) / sr, al = std::sin (w) / (2.0 * q), c = std::cos (w);
        setNormalised (1 - al, -2 * c, 1 + al, 1 + al, -2 * c, 1 - al);
    }
    void setLowpass (float hz, float q, float sr) noexcept
    {
        const double w = 2.0 * M_PI * clampf (hz, 10.0f, sr * 0.45f) / sr, al = std::sin (w) / (2.0 * q), c = std::cos (w);
        setNormalised ((1 - c) / 2, 1 - c, (1 - c) / 2, 1 + al, -2 * c, 1 - al);
    }
    void setHighpass (float hz, float q, float sr) noexcept
    {
        const double w = 2.0 * M_PI * clampf (hz, 10.0f, sr * 0.45f) / sr, al = std::sin (w) / (2.0 * q), c = std::cos (w);
        setNormalised ((1 + c) / 2, -(1 + c), (1 + c) / 2, 1 + al, -2 * c, 1 - al);
    }
    /** Magnitude response at frequency hz (used by the GUI so the display == the DSP). */
    float magnitudeAt (float hz, float sr) const noexcept
    {
        const double w = 2.0 * M_PI * hz / sr;
        const double cr = std::cos (w), ci = -std::sin (w), c2r = std::cos (2 * w), c2i = -std::sin (2 * w);
        const double nr = b0 + b1 * cr + b2 * c2r, ni = b1 * ci + b2 * c2i;
        const double dr = 1 + a1 * cr + a2 * c2r, di = a1 * ci + a2 * c2i;
        return (float) std::sqrt ((nr * nr + ni * ni) / std::max (1e-20, dr * dr + di * di));
    }
};

/** First-order all-pass: H(z) = (a + z^-1) / (1 + a z^-1). */
struct Allpass1
{
    float a = 0.0f, x1 = 0.0f, y1 = 0.0f;
    void reset() noexcept { x1 = y1 = 0.0f; }
    inline float process (float x) noexcept
    {
        const float y = a * x + x1 - a * y1;
        x1 = x; y1 = sanitize (y);
        return y1;
    }
};

//==============================================================================
/** Power-of-two circular delay line with fractional (cubic Hermite) reads. */
class DelayLine
{
public:
    void prepare (int maxDelaySamples)
    {
        int size = 1;
        while (size < maxDelaySamples + 8) size <<= 1;
        buffer.assign ((size_t) size, 0.0f);
        mask = size - 1;
        writePos = 0;
    }
    void reset() noexcept { std::fill (buffer.begin(), buffer.end(), 0.0f); writePos = 0; }
    int  maxDelay() const noexcept { return mask - 4; }

    inline void push (float x) noexcept { buffer[(size_t) writePos] = x; writePos = (writePos + 1) & mask; }

    /** Integer read: delay of 0 returns the most recently pushed sample. */
    inline float readInt (int d) const noexcept { return buffer[(size_t) ((writePos - 1 - d) & mask)]; }

    /** Fractional read with 4-point, 3rd order Hermite interpolation. delay >= 1 recommended. */
    inline float read (float delay) const noexcept
    {
        delay = clampf (delay, 0.0f, (float) (mask - 4));
        const int   di = (int) delay;
        const float f  = delay - (float) di;
        const float xm1 = readInt (di - 1 < 0 ? 0 : di - 1);
        const float x0  = readInt (di);
        const float x1  = readInt (di + 1);
        const float x2  = readInt (di + 2);
        const float c0 = x0;
        const float c1 = 0.5f * (x1 - xm1);
        const float c2 = xm1 - 2.5f * x0 + 2.0f * x1 - 0.5f * x2;
        const float c3 = 0.5f * (x2 - xm1) + 1.5f * (x0 - x1);
        return ((c3 * f + c2) * f + c1) * f + c0;
    }
private:
    std::vector<float> buffer { std::vector<float> (16, 0.0f) };
    int mask = 15, writePos = 0;
};

//==============================================================================
/** 90-degree phase-difference network (Olli Niemitalo's 8th order IIR all-pass pair).
    Produces an analytic signal (re, im) - the basis for single-sideband frequency shifting,
    i.e. physically correct interference/beating of two close frequencies. */
class HilbertIIR
{
public:
    void reset() noexcept { for (auto& s : st) s = {}; bDelay = 0.0f; }
    inline void process (float x, float& re, float& im) noexcept
    {
        static constexpr float ca[4] = { 0.6923878f, 0.9360654322959f, 0.9882295226860f, 0.9987488452737f };
        static constexpr float cb[4] = { 0.4021921162426f, 0.8561710882420f, 0.9722909545651f, 0.9952884791278f };
        float a = x, b = x;
        for (int i = 0; i < 4; ++i) a = stage (st[i], ca[i] * ca[i], a);
        for (int i = 0; i < 4; ++i) b = stage (st[4 + i], cb[i] * cb[i], b);
        re = a;                 // path A
        im = bDelay; bDelay = b; // path B, one-sample delayed for 90 degrees
    }
private:
    struct S { float x1 = 0, x2 = 0, y1 = 0, y2 = 0; };
    static inline float stage (S& s, float c, float x) noexcept
    {
        const float y = c * (x + s.y2) - s.x2;
        s.x2 = s.x1; s.x1 = x; s.y2 = s.y1; s.y1 = sanitize (y);
        return s.y1;
    }
    S st[8];
    float bDelay = 0.0f;
};

/** Quadrature oscillator for SSB shifting. */
struct QuadOsc
{
    double phase = 0.0;
    inline void advance (double hz, double sr) noexcept
    {
        phase += hz / sr;
        phase -= std::floor (phase);
    }
};

//==============================================================================
/** Peak + RMS envelope follower. */
struct EnvelopeFollower
{
    float env = 0.0f, att = 0.0f, rel = 0.0f;
    void prepare (double sr, float attackMs, float releaseMs) noexcept
    {
        att = 1.0f - std::exp (-1.0f / (float (sr) * std::max (attackMs, 0.01f) * 0.001f));
        rel = 1.0f - std::exp (-1.0f / (float (sr) * std::max (releaseMs, 0.01f) * 0.001f));
    }
    void reset() noexcept { env = 0.0f; }
    inline float process (float x) noexcept
    {
        const float a = std::fabs (x);
        env += (a - env) * (a > env ? att : rel);
        env = sanitize (env);
        return env;
    }
};

} // namespace physika
