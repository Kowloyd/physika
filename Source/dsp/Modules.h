// PHYSIKA - Modules.h
// Declarations of the 12 phenomenon modules. Every module exposes static "model" functions
// that the GUI calls to draw its visualisation, so the display is computed with the very same
// formulas the DSP uses (no decorative graphics).
#pragma once

#include "Module.h"
#include "Oversampler.h"
#include <memory>

namespace physika
{
//==============================================================================
class DopplerModule : public Module
{
public:
    enum P { Speed, Distance, Direction, Trajectory, Pitch, Stereo, Accel, Depth, Mix };
    DopplerModule() : Module (ModuleId::Doppler) {}
    /** Source position (metres, listener at origin facing +y) for path phase in [0,1). */
    static void sourcePosition (int trajectory, double phase, float distance, float directionDeg, float& x, float& y) noexcept;
    static float pathLength (int trajectory, float distance) noexcept;
protected:
    void prepareDsp (double, int) override;
    void resetDsp() override;
    void updateParameters (const float* p) override;
    void processDsp (float* L, float* R, int n) override;
private:
    float tapDelay (int ear, double phase, double incPerSample) const noexcept;
    DelayLine line;
    OnePoleTPT air[2];
    double phase = 0.0;
    float speed = 0, distance = 8, direction = 0, pitch = 1, stereo = 0.7f, accel = 0, depth = 0.6f;
    int trajectory = 0;
    float lastDelay[2] {};
};

//==============================================================================
class HelmholtzModule : public Module
{
public:
    enum P { Freq, Q, Size, Cavity, Damping, Material, Feedback, Mix };
    HelmholtzModule() : Module (ModuleId::Helmholtz) {}
    struct Modes { float freq[3], gain[3], q[3]; float brightness; };
    /** Main Helmholtz resonance f = freq / size plus two material/cavity overtone modes. */
    static Modes computeModes (const float* p) noexcept;
    /** Magnitude of the resonator bank at hz (same normalised band-pass sum the DSP runs). */
    static float magnitudeAt (const Modes& m, float hz) noexcept;
protected:
    void prepareDsp (double, int) override;
    void resetDsp() override;
    void updateParameters (const float* p) override;
    void processDsp (float* L, float* R, int n) override;
private:
    SvfTPT res[2][3];
    OnePoleTPT tone[2];
    DcBlocker dc[2];
    Modes modes {};
    float feedback = 0, fbState[2] {};
};

//==============================================================================
class LarsenModule : public Module
{
public:
    enum P { Feedback, Freq, Resonance, Saturation, Stability, Delay, Stereo, Damping, Mix };
    LarsenModule() : Module (ModuleId::Larsen) {}
protected:
    void prepareDsp (double, int) override;
    void resetDsp() override;
    void updateParameters (const float* p) override;
    void processDsp (float* L, float* R, int n) override;
private:
    DelayLine loop[2];
    SvfTPT room[2];
    OnePoleTPT damp[2];
    DcBlocker dc[2];
    float agcEnv[2] {}, agcGain[2] { 1, 1 };
    float gain = 0.7f, drive = 1, ceiling = 0.5f, stereo = 0.3f, delaySamples = 500, delayCurrent = 500;
    float agcAtt = 0, agcRel = 0;
};

//==============================================================================
class InterferenceModule : public Module
{
public:
    enum P { Phase, Offset, Delay, Depth, Modulation, StereoPhase, Spread, Mix };
    InterferenceModule() : Module (ModuleId::Interference) {}
    /** Steady-state magnitude of re + depth * shifted(delay, phase) at frequency hz (offset = 0 case). */
    static float combMagnitude (float hz, float delayMs, float phaseDeg, float depth) noexcept;
protected:
    void prepareDsp (double, int) override;
    void resetDsp() override;
    void updateParameters (const float* p) override;
    void processDsp (float* L, float* R, int n) override;
private:
    HilbertIIR hilbert[2];
    DelayLine line[2];
    double rot[2] {}, lfo = 0.0;
    float phase = kPi, offset = 0, delayMs = 2, depth = 0.8f, mod = 0.2f, stereoPhase = 0.5f, spread = 0.3f;
    float curDelay[2] { 96, 96 };
};

//==============================================================================
class DispersionModule : public Module
{
public:
    enum P { Amount, Freq, Spread, Direction, Resonance, Time, Modulation, Mix };
    static constexpr int kFirstOrder = 16, kSecondOrder = 8;
    DispersionModule() : Module (ModuleId::Dispersion) {}
    /** Group delay (ms) of the dispersive network at hz - used for the propagation display. */
    static float groupDelayMs (const float* p, float hz, float sampleRate) noexcept;
    static float firstOrderCoefficient (const float* p, float sampleRate) noexcept;
    static float stageFrequency (const float* p, int stage, float modOct = 0.0f) noexcept;
    static float stageQ (const float* p, int stage) noexcept;
protected:
    void prepareDsp (double, int) override;
    void resetDsp() override;
    void updateParameters (const float* p) override;
    void processDsp (float* L, float* R, int n) override;
private:
    Allpass1 ap1[2][kFirstOrder];
    Biquad ap2[2][kSecondOrder];
    DelayLine fbLine[2];
    DcBlocker dc[2];
    float params[8] {};
    double lfo = 0.0;
    float feedback = 0, timeSamples = 1000;
};

//==============================================================================
class DiffractionModule : public Module
{
public:
    enum P { Aperture, Obstacle, Distance, Response, Edge, Dispersion, Depth, Mix };
    DiffractionModule() : Module (ModuleId::Diffraction) {}
    struct Geometry { float shadowHz, apertureHz, edgeHz, edgeDelayMs[2], edgeGain; };
    static Geometry computeGeometry (const float* p) noexcept;
protected:
    void prepareDsp (double, int) override;
    void resetDsp() override;
    void updateParameters (const float* p) override;
    void processDsp (float* L, float* R, int n) override;
private:
    DelayLine line[2];
    Biquad shadow[2], aperture[2], tiltLo[2], tiltHi[2];
    OnePoleTPT edgeLp[2][2];
    Geometry geo {};
    float depth = 0.7f, spread = 0.4f;
    float edgeDelay[2][2] {};
};

//==============================================================================
class RefractionModule : public Module
{
public:
    enum P { Amount, Density, Gradient, Shift, Direction, Depth, Stereo, Mix };
    RefractionModule() : Module (ModuleId::Refraction) {}
    /** Speed of sound for temperature (degC) and relative medium density: c = 331.3 sqrt(1 + T/273.15) / sqrt(rho). */
    static float speedOfSound (float tempC, float density) noexcept;
    /** Extra travel time (ms) of the refracted ray over the direct ray. */
    static float refractedExtraMs (float curvature, float density) noexcept;
protected:
    void prepareDsp (double, int) override;
    void resetDsp() override;
    void updateParameters (const float* p) override;
    void processDsp (float* L, float* R, int n) override;
private:
    struct Noise { float cur = 0, target = 0, phase = 0; };
    float noise (Noise& s, float rateHz, int n) noexcept;
    DelayLine line[2];
    OnePoleTPT lpDirect[2], lpRefr[2];
    Random rng { 0xC0FFEEu };
    Noise turb[4];
    float amount = 0.5f, density = 1, gradient = 0.3f, shift = 0.3f, direction = 0, depth = 0.5f, stereo = 0.5f;
    float dDirect[2] { 100, 100 }, dRefr[2] { 100, 100 };
};

//==============================================================================
class BeatingModule : public Module
{
public:
    enum P { Diff, Rate, Depth, Phase, Ratio, Stereo, Shape, Mix };
    BeatingModule() : Module (ModuleId::Beating) {}
    /** Amplitude envelope of a sinusoid superposed with its shifted copies, at time t (seconds). */
    static float beatEnvelope (const float* p, float t) noexcept;
protected:
    void prepareDsp (double, int) override;
    void resetDsp() override;
    void updateParameters (const float* p) override;
    void processDsp (float* L, float* R, int n) override;
private:
    HilbertIIR hilbert[2];
    double ph1[2] {}, ph2[2] {}, drift = 0.0;
    float diff = 3, rate = 0.2f, depth = 0.8f, phase = 0, ratio = 2, stereo = 0.5f, shape = 0;
};

//==============================================================================
class AbsorptionModule : public Module
{
public:
    enum P { Low, Mid, High, Material, Thickness, Density, Damping, Mix };
    static constexpr int kBands = 6, kFilters = 7;
    AbsorptionModule() : Module (ModuleId::Absorption) {}
    static const float* bandCentres() noexcept;
    /** Effective absorption coefficient alpha per octave band (125 Hz ... 4 kHz). */
    static void absorptionCoefficients (const float* p, float alpha[kBands]) noexcept;
    /** Designs the filter cascade the DSP uses; the GUI multiplies their magnitudes. */
    static void designFilters (const float* p, float sampleRate, Biquad out[kFilters]) noexcept;
protected:
    void prepareDsp (double, int) override;
    void resetDsp() override;
    void updateParameters (const float* p) override;
    void processDsp (float* L, float* R, int n) override;
private:
    Biquad filt[2][kFilters];
};

//==============================================================================
class DiffusionModule : public Module
{
public:
    enum P { Diffusion, Density, Reflection, Scatter, Time, Width, Random, Mix };
    static constexpr int kTaps = 8, kStages = 6;
    DiffusionModule() : Module (ModuleId::Diffusion) {}
    /** Early-reflection tap (time ms, gain) for channel ch - same pattern the DSP uses. */
    static void tap (const float* p, int ch, int i, float& timeMs, float& gain) noexcept;
protected:
    void prepareDsp (double, int) override;
    void resetDsp() override;
    void updateParameters (const float* p) override;
    void processDsp (float* L, float* R, int n) override;
private:
    DelayLine erLine[2], ap[2][kStages], fb[2];
    OnePoleTPT fbTone[2];
    float tapT[2][kTaps] {}, tapG[2][kTaps] {}, apLen[2][kStages] {}, apW[kStages] {};
    float g = 0.5f, reflection = 0.3f, width = 1, random = 0.3f, timeMs = 25, fbState[2] {};
    double lfo = 0.0;
};

//==============================================================================
class ShockwaveModule : public Module
{
public:
    enum P { Intensity, Threshold, Fold, Compression, Harmonics, Transient, Saturation, Mix, Quality };
    static constexpr int kSteepeningSamples = 12; // constant base-rate latency of the propagation stage
    ShockwaveModule() : Module (ModuleId::Shockwave) {}
    int maxLatencySamples() const noexcept override { return Oversampler::latencyFor (4) + kSteepeningSamples; }
    /** Static waveshaper (after steepening) - also used for the transfer-curve display. */
    static float shape (const float* p, float x) noexcept;
    /** One cycle of a sine after steepening + shaping, n points (display). */
    static void renderCycle (const float* p, float* out, int n) noexcept;
protected:
    void prepareDsp (double, int) override;
    void resetDsp() override;
    void updateParameters (const float* p) override;
    void processDsp (float* L, float* R, int n) override;
    int dspLatency() const noexcept override { return os.latency() + kSteepeningSamples; }
private:
    Oversampler os;
    DelayLine steep[2];
    DcBlocker dc[2];
    EnvelopeFollower fast[2], slow[2], comp[2];
    float params[9] {};
    float grDb = 0, boost = 1;
    std::vector<float> tmp[2];
};

//==============================================================================
class CavitationModule : public Module
{
public:
    enum P { Density, Threshold, Collapse, Turbulence, Micro, Resonance, Random, Mix, Quality };
    static constexpr int kMaxBubbles = 48;
    CavitationModule() : Module (ModuleId::Cavitation) {}
    int maxLatencySamples() const noexcept override { return Oversampler::latencyFor (4); }
    /** Minnaert resonance of an air bubble in water: f ~= 3.26 m/s / R  (R in metres). */
    static float minnaertRadiusMm (float hz) noexcept { return 3.26f / std::max (hz, 1.0f) * 1000.0f; }
protected:
    void prepareDsp (double, int) override;
    void resetDsp() override;
    void updateParameters (const float* p) override;
    void processDsp (float* L, float* R, int n) override;
    int dspLatency() const noexcept override { return os.latency(); }
private:
    struct Bubble { bool alive = false, collapsed = false; int life = 0; float amp = 0, w = 0, decay = 0, y1 = 0, y2 = 0, panL = 0.7f, panR = 0.7f, burst = 0; };
    Oversampler os;
    Bubble bubbles[kMaxBubbles];
    DelayLine bubbleDelay[2];
    EnvelopeFollower env;
    physika::Random rng { 0xBADA55u };
    float params[9] {};
    float events = 0;
    std::vector<float> bubbleBuf[2];
};

std::unique_ptr<Module> createModule (int moduleIndex);

} // namespace physika
