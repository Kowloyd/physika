// PHYSIKA - DspTests.cpp
// Objective, signal-based tests of the framework-independent DSP engine.
// Build: part of the CMake project (target PhysikaDspTests) or standalone:
//   g++ -std=c++17 -O2 -I Source/dsp Tests/DspTests.cpp Source/dsp/*.cpp Source/dsp/modules/*.cpp -o dsp_tests
#include "PhysikaEngine.h"
#include "../Source/plugin/FactoryPresets.h"
#include <map>
#include <set>

#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <functional>
#include <new>
#include <string>

using namespace physika;

//==============================================================================
// allocation tracker: every heap allocation made while 'gTrackAllocs' is set is counted
static std::atomic<bool> gTrackAllocs { false };
static std::atomic<int>  gAllocCount { 0 };
void* operator new (size_t sz)
{
    if (gTrackAllocs.load (std::memory_order_relaxed)) gAllocCount.fetch_add (1);
    if (void* p = std::malloc (sz ? sz : 1)) return p;
    throw std::bad_alloc();
}
void* operator new[] (size_t sz) { return operator new (sz); }
void operator delete (void* p) noexcept { std::free (p); }
void operator delete[] (void* p) noexcept { std::free (p); }
void operator delete (void* p, size_t) noexcept { std::free (p); }
void operator delete[] (void* p, size_t) noexcept { std::free (p); }

//==============================================================================
static int gChecks = 0, gFailures = 0;
static std::string gSection;
#define CHECK(cond, ...) do { ++gChecks; if (! (cond)) { ++gFailures; std::printf ("  FAIL [%s] %s:%d: %s  ", gSection.c_str(), __FILE__, __LINE__, #cond); std::printf (__VA_ARGS__); std::printf ("\n"); } } while (0)
static void section (const std::string& s) { gSection = s; std::printf ("- %s\n", s.c_str()); }

static const double kRates[] = { 44100.0, 48000.0, 88200.0, 96000.0, 176400.0, 192000.0 };

struct Signal { std::vector<float> L, R; };

static Signal makeTestSignal (double sr, double seconds, uint32_t seed = 1)
{
    Signal s; const int n = (int) (sr * seconds);
    s.L.resize ((size_t) n); s.R.resize ((size_t) n);
    Random r (seed);
    for (int i = 0; i < n; ++i)
    {
        const double t = i / sr;
        const float tone = 0.3f * (float) std::sin (2 * M_PI * 220.0 * t) + 0.15f * (float) std::sin (2 * M_PI * 1375.0 * t);
        const float burst = (std::fmod (t, 0.5) < 0.05) ? 0.4f * r.nextBi() : 0.0f;
        s.L[(size_t) i] = tone + burst + 0.02f * r.nextBi();
        s.R[(size_t) i] = 0.8f * tone - burst + 0.02f * r.nextBi();
    }
    return s;
}

static Signal sine (double sr, double seconds, double hz, float amp)
{
    Signal s; const int n = (int) (sr * seconds);
    s.L.resize ((size_t) n); s.R.resize ((size_t) n);
    for (int i = 0; i < n; ++i) s.L[(size_t) i] = s.R[(size_t) i] = amp * (float) std::sin (2 * M_PI * hz * i / sr);
    return s;
}

static float rms (const std::vector<float>& x, size_t from = 0, size_t to = 0)
{
    if (to == 0 || to > x.size()) to = x.size();
    double a = 0; for (size_t i = from; i < to; ++i) a += (double) x[i] * x[i];
    return (float) std::sqrt (a / std::max<size_t> (1, to - from));
}

static bool allFinite (const Signal& s, float limit = 20.0f)
{
    for (size_t i = 0; i < s.L.size(); ++i)
        if (! std::isfinite (s.L[i]) || ! std::isfinite (s.R[i]) || std::fabs (s.L[i]) > limit || std::fabs (s.R[i]) > limit) return false;
    return true;
}

/** Goertzel power at frequency hz. */
static float goertzel (const std::vector<float>& x, double sr, double hz, size_t from = 0)
{
    const double w = 2 * M_PI * hz / sr, c = 2 * std::cos (w);
    double s1 = 0, s2 = 0;
    for (size_t i = from; i < x.size(); ++i) { const double s0 = x[i] + c * s1 - s2; s2 = s1; s1 = s0; }
    return (float) (s1 * s1 + s2 * s2 - c * s1 * s2) / (float) std::max<size_t> (1, x.size() - from);
}

//==============================================================================
/** Runs a module over a signal in host-sized blocks (block size varies to exercise edge cases). */
static Signal runModule (Module& m, const Signal& in, const float* params, bool enabled = true, float masterMix = 1.0f)
{
    Signal out = in;
    const int total = (int) in.L.size();
    int pos = 0, k = 0;
    static const int sizes[] = { 32, 7, 32, 1, 19, 32, 32, 13 };
    while (pos < total)
    {
        const int n = std::min (sizes[k++ % 8], total - pos);
        m.setParameters (params, masterMix);
        m.process (out.L.data() + pos, out.R.data() + pos, n, enabled);
        pos += n;
    }
    return out;
}

static std::vector<float> defaults (int moduleIndex)
{
    const auto& reg = ParamRegistry::get();
    const auto& mi = reg.module (moduleIndex);
    std::vector<float> p ((size_t) kMaxModuleParams, 0.0f);
    for (int i = 0; i < mi.numParams; ++i) p[(size_t) i] = reg[mi.firstParam + i].defaultValue;
    return p;
}

static float maxAlignedError (const Signal& a, const Signal& ref, int latency)
{
    float e = 0;
    for (size_t i = (size_t) latency; i < a.L.size(); ++i)
    {
        e = std::max (e, std::fabs (a.L[i] - ref.L[i - (size_t) latency]));
        e = std::max (e, std::fabs (a.R[i] - ref.R[i - (size_t) latency]));
    }
    return e;
}

static int expectedLatency (int m, const std::vector<float>& p)
{
    if (m == Shockwave) return Oversampler::latencyFor (1 << (int) p[ShockwaveModule::Quality]) + ShockwaveModule::kSteepeningSamples;
    if (m == Cavitation) return Oversampler::latencyFor (1 << (int) p[CavitationModule::Quality]);
    return 0;
}

//==============================================================================
static void testRegistry()
{
    section ("Parameter registry");
    const auto& reg = ParamRegistry::get();
    CHECK (reg.size() > 250, "only %d params", reg.size());
    for (int i = 0; i < reg.size(); ++i)
    {
        const auto& d = reg[i];
        for (float t : { 0.0f, 0.13f, 0.5f, 0.77f, 1.0f })
        {
            const float plain = d.fromNormalised (t);
            const float back = d.toNormalised (plain);
            if (d.kind == ParamKind::Float) CHECK (std::fabs (back - t) < 1.0e-3f, "%s round trip %f -> %f", d.id.c_str(), t, back);
        }
        CHECK (d.defaultValue >= d.minValue && d.defaultValue <= d.maxValue, "%s default out of range", d.id.c_str());
        CHECK (reg.indexOf (d.id) == i, "%s id lookup", d.id.c_str());
    }
    for (int m = 0; m < kNumModules; ++m)
    {
        const auto& mi = reg.module (m);
        CHECK (mi.numParams <= kMaxModuleParams, "%s too many params", mi.name.c_str());
        CHECK (mi.mixParam >= 0, "%s has no mix", mi.name.c_str());
    }
    // local enums must match the registry order
    CHECK (reg[reg.module (Doppler).firstParam + DopplerModule::Mix].id == "dop_mix", "doppler enum");
    CHECK (reg[reg.module (Larsen).firstParam + LarsenModule::Mix].id == "lar_mix", "larsen enum");
    CHECK (reg[reg.module (Shockwave).firstParam + ShockwaveModule::Quality].id == "shk_quality", "shockwave enum");
    CHECK (reg[reg.module (Cavitation).firstParam + CavitationModule::Quality].id == "cav_quality", "cavitation enum");
    CHECK (reg[reg.module (Absorption).firstParam + AbsorptionModule::Material].id == "abs_material", "absorption enum");
    CHECK (reg.modDestinations().size() > 90, "destinations %zu", reg.modDestinations().size());
    std::printf ("  %d parameters, %zu modulation destinations\n", reg.size(), reg.modDestinations().size() - 1);
}

static void testOversampler()
{
    section ("Oversampler latency and pass-band");
    for (int f : { 1, 2, 4 })
    {
        Oversampler os; os.prepare (256); os.setFactor (f); os.reset();
        std::vector<float> x (256, 0.0f), y (256, 0.0f);
        x[10] = 1.0f;
        float* hr = os.upsample (0, x.data(), 256);
        (void) hr;
        os.downsample (0, y.data(), 256);
        int peak = 0; for (int i = 0; i < 256; ++i) if (std::fabs (y[(size_t) i]) > std::fabs (y[(size_t) peak])) peak = i;
        CHECK (peak - 10 == os.latency(), "factor %d: peak at %d, expected latency %d", f, peak - 10, os.latency());
        CHECK (std::fabs (y[(size_t) peak] - 1.0f) < 0.15f || f == 1, "factor %d peak %f", f, y[(size_t) peak]);
        // pass-band gain at 1 kHz / 48 kHz
        Oversampler o2; o2.prepare (4800); o2.setFactor (f); o2.reset();
        std::vector<float> s (4800), out (4800);
        for (int i = 0; i < 4800; ++i) s[(size_t) i] = (float) std::sin (2 * M_PI * 1000.0 * i / 48000.0);
        o2.upsample (0, s.data(), 4800); o2.downsample (0, out.data(), 4800);
        CHECK (std::fabs (rms (out, 1000) / rms (s, 1000) - 1.0f) < 0.01f, "factor %d gain %f", f, rms (out, 1000) / rms (s, 1000));
    }
}

static void testModuleContracts()
{
    section ("Module contracts: audible / mix=0 / bypass / stereo / all sample rates");
    const auto& reg = ParamRegistry::get();
    for (double sr : kRates)
    {
        const Signal in = makeTestSignal (sr, 1.2);
        for (int m = 0; m < kNumModules; ++m)
        {
            auto mod = createModule (m);
            mod->prepare (sr, Module::kControlBlock);
            auto p = defaults (m);
            const int mix = reg.module (m).mixParam;
            p[(size_t) mix] = 100.0f;
            if (m == Cavitation) { p[CavitationModule::Threshold] = -30.0f; p[CavitationModule::Density] = 80.0f; }
            const int lat = expectedLatency (m, p);

            const Signal wet = runModule (*mod, in, p.data());
            CHECK (allFinite (wet), "%s @%.0f not finite/bounded", reg.module (m).name.c_str(), sr);
            CHECK (mod->latencySamples() == lat, "%s latency %d expected %d", reg.module (m).name.c_str(), mod->latencySamples(), lat);
            Signal diff = wet;
            for (size_t i = (size_t) lat; i < in.L.size(); ++i) { diff.L[i] = wet.L[i] - in.L[i - (size_t) lat]; diff.R[i] = wet.R[i] - in.R[i - (size_t) lat]; }
            const float change = rms (diff.L, (size_t) (sr * 0.2)) / rms (in.L, (size_t) (sr * 0.2));
            CHECK (change > 0.05f, "%s @%.0f inaudible (relative change %.4f)", reg.module (m).name.c_str(), sr, change);

            mod->reset();
            p[(size_t) mix] = 0.0f;
            const Signal dry = runModule (*mod, in, p.data());
            CHECK (maxAlignedError (dry, in, lat) < 1.0e-5f, "%s @%.0f mix=0 not transparent (err %g)", reg.module (m).name.c_str(), sr, maxAlignedError (dry, in, lat));

            mod->reset();
            p[(size_t) mix] = 100.0f;
            const Signal byp = runModule (*mod, in, p.data(), false);
            CHECK (maxAlignedError (byp, in, lat) == 0.0f, "%s @%.0f bypass not bit-exact", reg.module (m).name.c_str(), sr);

            // master mix scaling 0 == transparent as well
            mod->reset();
            const Signal mm = runModule (*mod, in, p.data(), true, 0.0f);
            CHECK (maxAlignedError (mm, in, lat) < 1.0e-5f, "%s master mix 0 not transparent", reg.module (m).name.c_str());

            // mono-to-stereo: left-only input must stay finite; report channel spread
            if (sr == 48000.0)
            {
                Signal mono = in; std::fill (mono.R.begin(), mono.R.end(), 0.0f);
                mod->reset();
                const Signal ms = runModule (*mod, mono, p.data());
                CHECK (allFinite (ms), "%s mono input", reg.module (m).name.c_str());
            }
        }
    }
}

//==============================================================================
static Signal runWith (int m, const std::vector<float>& p, const Signal& in, double sr)
{
    auto mod = createModule (m);
    mod->prepare (sr, Module::kControlBlock);
    return runModule (*mod, in, p.data());
}

static void testPhysics()
{
    const double sr = 48000.0;
    section ("Doppler: pitch rises on approach, falls on departure");
    {
        auto p = defaults (Doppler);
        p[DopplerModule::Speed] = 40; p[DopplerModule::Distance] = 5; p[DopplerModule::Trajectory] = 0;
        auto mod = createModule (Doppler); mod->prepare (sr, 32);
        const Signal in = sine (sr, 6.0, 500, 0.5f);
        float lo = 10, hi = 0;
        Signal buf = in;
        for (int pos = 0; pos + 32 <= (int) in.L.size(); pos += 32)
        {
            mod->setParameters (p.data(), 1.0f);
            mod->process (buf.L.data() + pos, buf.R.data() + pos, 32, true);
            if (pos > sr * 0.5) { lo = std::min (lo, mod->telemetry (1)); hi = std::max (hi, mod->telemetry (1)); }
        }
        // at 40 m/s the physical ratio range is 343/383 .. 343/303 (0.896 .. 1.132)
        CHECK (std::fabs (hi - 343.0f / 303.0f) < 0.01f, "max pitch ratio %f", hi);
        CHECK (std::fabs (lo - 343.0f / 383.0f) < 0.01f, "min pitch ratio %f", lo);
        std::printf ("  pitch ratio range %.3f .. %.3f (theory 0.896 .. 1.132)\n", lo, hi);
    }

    section ("Helmholtz: resonance follows f = freq / size");
    {
        auto p = defaults (Helmholtz);
        p[HelmholtzModule::Mix] = 100; p[HelmholtzModule::Q] = 20; p[HelmholtzModule::Cavity] = 0;
        Signal noise = makeTestSignal (sr, 2.0); Random r (7);
        for (size_t i = 0; i < noise.L.size(); ++i) noise.L[i] = noise.R[i] = 0.3f * r.nextBi();
        for (float size : { 1.0f, 2.0f })
        {
            p[HelmholtzModule::Freq] = 400; p[HelmholtzModule::Size] = size;
            const Signal y = runWith (Helmholtz, p, noise, sr);
            const float f0 = 400.0f / size;
            const float atRes = goertzel (y.L, sr, f0, 4800), off = goertzel (y.L, sr, f0 * 1.6, 4800);
            CHECK (atRes > 8.0f * off, "size %.1f: resonance not at %.0f Hz (%.3g vs %.3g)", size, f0, atRes, off);
        }
    }

    section ("Larsen: self-oscillates above unity loop gain, stays bounded, decays below");
    {
        auto p = defaults (Larsen); p[LarsenModule::Mix] = 100;
        Signal x = sine (sr, 8.0, 1, 0.0f); x.L[100] = x.R[100] = 0.5f;
        p[LarsenModule::Feedback] = 120; p[LarsenModule::Stability] = 50;
        Signal y = runWith (Larsen, p, x, sr);
        const float late = rms (y.L, (size_t) (sr * 6), (size_t) (sr * 8));
        CHECK (late > 0.01f, "no self oscillation (rms %f)", late);
        float peak = 0; for (float v : y.L) peak = std::max (peak, std::fabs (v));
        CHECK (peak < 1.0f, "unbounded howl (peak %f)", peak);
        p[LarsenModule::Feedback] = 30;
        y = runWith (Larsen, p, x, sr);
        CHECK (rms (y.L, (size_t) (sr * 6), (size_t) (sr * 8)) < 1.0e-4f, "low feedback should decay");
    }

    section ("Interference: 0 deg constructive, 180 deg destructive");
    {
        auto p = defaults (Interference);
        p[InterferenceModule::Delay] = 0; p[InterferenceModule::Depth] = 100; p[InterferenceModule::Modulation] = 0;
        p[InterferenceModule::Spread] = 0; p[InterferenceModule::StereoPhase] = 0; p[InterferenceModule::Mix] = 100;
        const Signal in = sine (sr, 1.0, 300, 0.5f);
        p[InterferenceModule::Phase] = 0;   const float c = rms (runWith (Interference, p, in, sr).L, 9600);
        p[InterferenceModule::Phase] = 180; const float d = rms (runWith (Interference, p, in, sr).L, 9600);
        CHECK (c > 0.3f, "constructive level %f", c);
        CHECK (d < 0.1f * c, "destructive %f vs constructive %f", d, c);
        std::printf ("  constructive %.3f, destructive %.4f (%.1f dB)\n", c, d, gainToDb (d / c));
    }

    section ("Dispersion: direction decides which band arrives first");
    {
        auto p = defaults (Dispersion);
        p[DispersionModule::Amount] = 100; p[DispersionModule::Resonance] = 0; p[DispersionModule::Modulation] = 0; p[DispersionModule::Mix] = 100;
        auto arrival = [&] (float dir, float hz)
        {
            p[DispersionModule::Direction] = dir;
            Signal imp = sine (sr, 0.2, 1, 0.0f); imp.L[0] = imp.R[0] = 1.0f;
            const Signal y = runWith (Dispersion, p, imp, sr);
            // band-limited energy centroid via a resonator at hz
            SvfTPT f; f.set (hz, 4.0f, (float) sr);
            double num = 0, den = 0;
            for (size_t i = 0; i < y.L.size(); ++i) { const float v = f.bandpassNorm (y.L[i]); num += i * v * v; den += v * v; }
            return (float) (num / std::max (1e-12, den));
        };
        const float bias = arrival (0, 300) - arrival (0, 3000); // measurement filter's own delay difference
        const float lowFirst = arrival (100, 300) - arrival (100, 3000) - bias;
        const float highFirst = arrival (-100, 300) - arrival (-100, 3000) - bias;
        // the analytic display model must agree in sign
        auto pd = p; pd[DispersionModule::Direction] = -100;
        CHECK (DispersionModule::groupDelayMs (pd.data(), 300, (float) sr) > DispersionModule::groupDelayMs (pd.data(), 3000, (float) sr), "model: lows delayed");
        pd[DispersionModule::Direction] = 100;
        CHECK (DispersionModule::groupDelayMs (pd.data(), 3000, (float) sr) > DispersionModule::groupDelayMs (pd.data(), 300, (float) sr), "model: highs delayed");
        CHECK (lowFirst < -20, "direction +100 should delay highs (low-high centroid %f samples)", lowFirst);
        CHECK (highFirst > 20, "direction -100 should delay lows (low-high centroid %f samples)", highFirst);
        std::printf ("  low-vs-high arrival difference: %+.1f / %+.1f samples\n", lowFirst, highFirst);
    }

    section ("Diffraction: large obstacles shadow high frequencies");
    {
        auto p = defaults (Diffraction); p[DiffractionModule::Depth] = 100; p[DiffractionModule::Response] = 0;
        const Signal hf = sine (sr, 1.0, 6000, 0.5f);
        p[DiffractionModule::Obstacle] = 0.1f; const float small = rms (runWith (Diffraction, p, hf, sr).L, 4800);
        p[DiffractionModule::Obstacle] = 8.0f; const float big = rms (runWith (Diffraction, p, hf, sr).L, 4800);
        CHECK (big < 0.5f * small, "HF through big obstacle %f vs small %f", big, small);
    }

    section ("Refraction: gradient sign = upward shadow vs downward focusing");
    {
        auto p = defaults (Refraction); p[RefractionModule::Amount] = 100; p[RefractionModule::Depth] = 0;
        const Signal hf = sine (sr, 1.0, 4000, 0.5f);
        p[RefractionModule::Gradient] = -100; const float up = rms (runWith (Refraction, p, hf, sr).L, 9600);
        p[RefractionModule::Gradient] = 100;  const float dn = rms (runWith (Refraction, p, hf, sr).L, 9600);
        CHECK (up < dn, "upward refraction (shadow zone) should be weaker: %f vs %f", up, dn);
        CHECK (std::fabs (RefractionModule::speedOfSound (20, 1) - 343.2f) < 0.5f, "c(20 degC) = %f", RefractionModule::speedOfSound (20, 1));
    }

    section ("Beating: amplitude pulsates at the frequency difference");
    {
        auto p = defaults (Beating);
        p[BeatingModule::Diff] = 4; p[BeatingModule::Rate] = 0.01f; p[BeatingModule::Depth] = 100; p[BeatingModule::Ratio] = 1;
        p[BeatingModule::Stereo] = 0; p[BeatingModule::Shape] = 0; p[BeatingModule::Mix] = 100;
        const Signal y = runWith (Beating, p, sine (sr, 2.0, 1000, 0.4f), sr);
        std::vector<float> envl;
        for (size_t w = 4800; w + 240 < y.L.size(); w += 240) envl.push_back (rms (y.L, w, w + 240));
        const float mx = *std::max_element (envl.begin(), envl.end()), mn = *std::min_element (envl.begin(), envl.end());
        CHECK (mx > 4.0f * mn, "beat depth max %f min %f", mx, mn);
        // count beats in 1.5 s: should be ~ 4 Hz * (1 +/- 0.3 drift) * 1.5 s
        int beats = 0; for (size_t i = 1; i + 1 < envl.size(); ++i) if (envl[i] < envl[i - 1] && envl[i] <= envl[i + 1] && envl[i] < 0.4f * mx) ++beats;
        CHECK (beats >= 4 && beats <= 9, "beats counted %d", beats);
    }

    section ("Absorption: DSP response equals the displayed model (GUI integrity)");
    {
        auto p = defaults (Absorption);
        p[AbsorptionModule::Material] = 2; p[AbsorptionModule::High] = 100; p[AbsorptionModule::Mix] = 100;
        Biquad f[AbsorptionModule::kFilters];
        AbsorptionModule::designFilters (p.data(), (float) sr, f);
        for (float hz : { 125.0f, 1000.0f, 4000.0f, 10000.0f })
        {
            float model = 1; for (auto& b : f) model *= b.magnitudeAt (hz, (float) sr);
            const Signal y = runWith (Absorption, p, sine (sr, 0.6, hz, 0.25f), sr);
            const float measured = rms (y.L, 9600) / (0.25f / std::sqrt (2.0f));
            CHECK (std::fabs (gainToDb (measured) - gainToDb (model)) < 0.5f, "%.0f Hz: measured %.2f dB, model %.2f dB", hz, gainToDb (measured), gainToDb (model));
        }
        float alpha[6]; AbsorptionModule::absorptionCoefficients (p.data(), alpha);
        CHECK (alpha[5] > alpha[0], "carpet absorbs more at 4 kHz than 125 Hz");
    }

    section ("Diffusion: density increases echo density");
    {
        auto p = defaults (Diffusion); p[DiffusionModule::Mix] = 100; p[DiffusionModule::Reflection] = 0; p[DiffusionModule::Random] = 0;
        Signal imp = sine (sr, 0.3, 1, 0.0f); imp.L[0] = imp.R[0] = 1.0f;
        auto density = [&] (float d)
        {
            p[DiffusionModule::Density] = d;
            const Signal y = runWith (Diffusion, p, imp, sr);
            int cnt = 0; for (size_t i = 0; i < (size_t) (sr * 0.1); ++i) cnt += std::fabs (y.L[i]) > 1.0e-3f;
            return cnt;
        };
        const int lo = density (0), hi = density (100);
        CHECK (hi > 3 * lo, "echo density %d vs %d", hi, lo);
    }

    section ("Shockwave: harmonics grow with intensity; oversampling reduces aliasing");
    {
        auto p = defaults (Shockwave); p[ShockwaveModule::Mix] = 100; p[ShockwaveModule::Compression] = 0; p[ShockwaveModule::Transient] = 0;
        const Signal in = sine (sr, 1.0, 200, 0.7f);
        auto thd = [&] (const Signal& y) { const float f = goertzel (y.L, sr, 200, 4800); float h = 0; for (int k = 2; k <= 6; ++k) h += goertzel (y.L, sr, 200.0 * k, 4800); return std::sqrt (h / f); };
        p[ShockwaveModule::Intensity] = 0;  p[ShockwaveModule::Saturation] = 0; const float t0 = thd (runWith (Shockwave, p, in, sr));
        p[ShockwaveModule::Intensity] = 100; const float t1 = thd (runWith (Shockwave, p, in, sr));
        CHECK (t1 > 5 * t0 + 0.01f, "THD %f -> %f", t0, t1);
        // aliasing: 7 kHz sine at 44.1 kHz, hard drive; alias products land on non-harmonic bins
        const double sr2 = 44100.0;
        p[ShockwaveModule::Intensity] = 100; p[ShockwaveModule::Saturation] = 100; p[ShockwaveModule::Fold] = 60;
        const Signal hi = sine (sr2, 0.5, 7000, 0.8f);
        auto alias = [&] (int q)
        {
            p[ShockwaveModule::Quality] = (float) q;
            const Signal y = runWith (Shockwave, p, hi, sr2);
            // 3rd harmonic 21 kHz is legal; 5th (35 kHz) aliases to 9.1 kHz, 7th (49 kHz) to 4.9 kHz
            return goertzel (y.L, sr2, 9100, 4410) + goertzel (y.L, sr2, 4900, 4410);
        };
        const float a1 = alias (0), a4 = alias (2);
        CHECK (a4 < 0.1f * a1, "alias energy 1x %g vs 4x %g", a1, a4);
        std::printf ("  THD %.3f -> %.3f, alias reduction 4x vs 1x: %.1f dB\n", t0, t1, 10 * std::log10 (a1 / std::max (a4, 1e-20f)));
    }

    section ("Cavitation: bubbles only below the rarefaction threshold");
    {
        auto p = defaults (Cavitation); p[CavitationModule::Threshold] = -12; p[CavitationModule::Density] = 90; p[CavitationModule::Mix] = 100;
        auto events = [&] (float amp)
        {
            auto mod = createModule (Cavitation); mod->prepare (sr, 32);
            Signal s = sine (sr, 1.0, 120, amp);
            runModule (*mod, s, p.data());
            return mod->telemetry (3);
        };
        CHECK (events (0.1f) == 0.0f, "quiet signal produced bubbles");
        CHECK (events (0.9f) > 10.0f, "loud signal produced only %f bubbles", events (0.9f));
    }
}

//==============================================================================
static void setP (PhysikaEngine& e, const std::string& id, float v)
{
    const int i = ParamRegistry::get().indexOf (id);
    if (i < 0) { std::printf ("unknown param %s\n", id.c_str()); std::abort(); }
    e.setParameter (i, v);
}

static Signal runEngine (PhysikaEngine& e, const Signal& in, int block = 512, TransportInfo t = {})
{
    Signal out = in;
    for (size_t pos = 0; pos < in.L.size(); pos += (size_t) block)
    {
        const int n = (int) std::min<size_t> ((size_t) block, in.L.size() - pos);
        e.process (out.L.data() + pos, out.R.data() + pos, n, t);
        t.ppqPosition += n / e.getSampleRate() * t.bpm / 60.0;
    }
    return out;
}

static void testEngine()
{
    const double sr = 48000.0;
    const Signal in = makeTestSignal (sr, 1.5, 3);

    section ("Engine: default state is a latency-aligned bit-exact pass-through");
    {
        PhysikaEngine e; e.prepare (sr, 512);
        CHECK (e.latencySamples() == 60, "fixed latency %d", e.latencySamples());
        const Signal y = runEngine (e, in);
        CHECK (maxAlignedError (y, in, e.latencySamples()) < 1.0e-6f, "pass-through error %g", maxAlignedError (y, in, e.latencySamples()));
    }

    section ("Engine: serial (PRE) == single parallel branch");
    {
        for (const char* pre : { "abs", "itf", "shk" })
        {
            PhysikaEngine a, b; a.prepare (sr, 512); b.prepare (sr, 512);
            for (auto* e : { &a, &b }) { setP (*e, std::string (pre) + "_on", 1); setP (*e, "itf_modulation", 0); } // time-invariant settings
            setP (b, std::string (pre) + "_lane", LaneA);
            a.reset(); b.reset(); // apply the routing immediately (as after loading a state)
            const Signal ya = runEngine (a, in), yb = runEngine (b, in);
            CHECK (maxAlignedError (ya, yb, 0) < 1.0e-5f, "%s serial vs parallel differ (%g)", pre, maxAlignedError (ya, yb, 0));
        }
    }

    section ("Engine: hybrid routing keeps every path sample-aligned");
    {
        PhysikaEngine e; e.prepare (sr, 512);
        // PRE: Absorption, A: Shockwave 4x, B: Cavitation 2x + Beating, POST: Dispersion -- all with mix 0
        setP (e, "abs_on", 1); setP (e, "abs_mix", 0);
        setP (e, "shk_on", 1); setP (e, "shk_mix", 0); setP (e, "shk_lane", LaneA); setP (e, "shk_quality", 2);
        setP (e, "cav_on", 1); setP (e, "cav_mix", 0); setP (e, "cav_lane", LaneB); setP (e, "cav_quality", 1);
        setP (e, "bea_on", 1); setP (e, "bea_mix", 0); setP (e, "bea_lane", LaneB);
        setP (e, "dsp_on", 1); setP (e, "dsp_mix", 0); setP (e, "dsp_lane", LanePost);
        setP (e, "sum_mode", 2); // average -> two identical aligned branches == input
        e.reset();
        const Signal y = runEngine (e, in);
        CHECK (maxAlignedError (y, in, e.latencySamples()) < 1.0e-5f, "misaligned hybrid paths (err %g)", maxAlignedError (y, in, e.latencySamples()));
    }

    section ("Engine: two parallel branches sum linearly");
    {
        auto single = [&] (const char* m, int lane)
        {
            PhysikaEngine e; e.prepare (sr, 512);
            setP (e, std::string (m) + "_on", 1); setP (e, std::string (m) + "_lane", lane); setP (e, "sum_mode", 0);
            setP (e, "itf_modulation", 0);
            e.reset();
            return runEngine (e, in);
        };
        const Signal a = single ("abs", LaneA), b = single ("itf", LaneB);
        PhysikaEngine e; e.prepare (sr, 512);
        setP (e, "abs_on", 1); setP (e, "abs_lane", LaneA); setP (e, "itf_on", 1); setP (e, "itf_lane", LaneB); setP (e, "sum_mode", 0);
        setP (e, "itf_modulation", 0);
        e.reset();
        const Signal y = runEngine (e, in);
        Signal s = a; for (size_t i = 0; i < s.L.size(); ++i) { s.L[i] += b.L[i]; s.R[i] += b.R[i]; }
        CHECK (maxAlignedError (y, s, 0) < 1.0e-4f, "parallel sum error %g", maxAlignedError (y, s, 0));

        setP (e, "brb_solo", 1); e.reset();
        CHECK (maxAlignedError (runEngine (e, in), b, 0) < 1.0e-4f, "solo B != B alone");
        setP (e, "brb_solo", 0); setP (e, "brb_mute", 1); e.reset();
        CHECK (maxAlignedError (runEngine (e, in), a, 0) < 1.0e-4f, "mute B != A alone");
    }

    section ("Engine: processing order matters for nonlinear chains");
    {
        PhysikaEngine a, b; a.prepare (sr, 512); b.prepare (sr, 512);
        for (auto* e : { &a, &b }) { setP (*e, "shk_on", 1); setP (*e, "shk_intensity", 100); setP (*e, "shk_saturation", 100); setP (*e, "abs_on", 1); setP (*e, "abs_high", 100); setP (*e, "abs_material", 5); }
        setP (a, "abs_order", 0); setP (a, "shk_order", 1);
        setP (b, "abs_order", 1); setP (b, "shk_order", 0);
        a.reset(); b.reset();
        CHECK (maxAlignedError (runEngine (a, in), runEngine (b, in), 0) > 0.01f, "order had no effect");
    }

    section ("Engine: global controls (bypass, dry/wet, width, output)");
    {
        PhysikaEngine e; e.prepare (sr, 512);
        setP (e, "shk_on", 1); setP (e, "shk_intensity", 100); setP (e, "bypass", 1); e.reset();
        CHECK (maxAlignedError (runEngine (e, in), in, e.latencySamples()) < 1.0e-6f, "bypass not transparent");
        setP (e, "bypass", 0); setP (e, "drywet", 0); e.reset();
        CHECK (maxAlignedError (runEngine (e, in), in, e.latencySamples()) < 1.0e-6f, "dry/wet 0 not transparent");
        setP (e, "drywet", 100); setP (e, "width", 0); e.reset();
        const Signal y = runEngine (e, in);
        float d = 0; for (size_t i = 4800; i < y.L.size(); ++i) d = std::max (d, std::fabs (y.L[i] - y.R[i]));
        CHECK (d < 1.0e-6f, "width 0 not mono (%g)", d);
        setP (e, "width", 100); setP (e, "shk_on", 0); setP (e, "out_gain", -6.0206f); e.reset();
        const Signal o = runEngine (e, in);
        CHECK (std::fabs (rms (o.L, 9600) / rms (in.L, 9600) - 0.5f) < 0.01f, "output gain");
    }

    section ("Modulation: LFO and step sequencer move their destinations");
    {
        PhysikaEngine e; e.prepare (sr, 512);
        const auto& reg = ParamRegistry::get();
        const auto& dests = reg.modDestinations();
        int destIndex = -1;
        const int target = reg.indexOf ("hel_freq");
        for (size_t k = 1; k < dests.size(); ++k) if (dests[k] == target) destIndex = (int) k;
        CHECK (destIndex > 0, "hel_freq not a destination");
        setP (e, "hel_on", 1); setP (e, "mod1_src", SrcLfo1); setP (e, "mod1_dst", (float) destIndex); setP (e, "mod1_depth", 50);
        setP (e, "lfo1_rate", 2);
        float lo = 1, hi = 0;
        Signal buf = in;
        for (size_t pos = 0; pos + 512 <= buf.L.size(); pos += 512)
        {
            e.process (buf.L.data() + pos, buf.R.data() + pos, 512, {});
            lo = std::min (lo, e.modulatedNormalised (target)); hi = std::max (hi, e.modulatedNormalised (target));
        }
        CHECK (hi - lo > 0.8f, "LFO sweep range %f", hi - lo);

        // tempo-synced step sequencer follows the host timeline
        PhysikaEngine s; s.prepare (sr, 512);
        setP (s, "seq_sync", 1); setP (s, "seq_div", 9 /* 1/4 */); setP (s, "seq_smooth", 0); setP (s, "seq_pol", 1);
        setP (s, "seq_length", 4);
        TransportInfo t; t.bpm = 120; t.isPlaying = true; t.ppqPosition = 2.1; // step 3 (index 2)
        Signal one = sine (sr, 512.0 / sr, 100, 0.1f);
        s.process (one.L.data(), one.R.data(), 512, t);
        CHECK (std::fabs (s.sourceValue (SrcSeq) - 0.60f) < 0.02f, "seq value %f (expected step 3 = 0.60)", s.sourceValue (SrcSeq));
    }

    section ("Stability: maximum global feedback + every module + fuzzed parameters");
    {
        PhysikaEngine e; e.prepare (sr, 512);
        const auto& reg = ParamRegistry::get();
        Random r (99);
        for (int m = 0; m < kNumModules; ++m) e.setParameter (reg.module (m).enabledParam, 1);
        setP (e, "loop_fb", 90); setP (e, "lar_feedback", 120);
        bool ok = true;
        Signal buf = makeTestSignal (sr, 20.0, 5);
        for (size_t pos = 0; pos + 512 <= buf.L.size(); pos += 512)
        {
            if ((pos / 512) % 40 == 0)
                for (int i = 0; i < reg.size(); ++i)
                    if (reg[i].group == ParamGroup::Module && reg[i].kind == ParamKind::Float)
                        e.setParameter (i, reg[i].fromNormalised (r.next01()));
            e.process (buf.L.data() + pos, buf.R.data() + pos, 512, {});
            for (size_t i = pos; i < pos + 512; ++i) if (! std::isfinite (buf.L[i]) || std::fabs (buf.L[i]) > 20.0f) ok = false;
        }
        CHECK (ok, "unstable output under fuzzing");
        std::printf ("  20 s fuzzed, peak %.2f\n", (double) *std::max_element (buf.L.begin(), buf.L.end()));
    }

    section ("Topology changes while running are click-safe (fade) and finite");
    {
        PhysikaEngine e; e.prepare (sr, 512);
        setP (e, "abs_on", 1); setP (e, "abs_mix", 0);
        Signal buf = sine (sr, 256.0 * 187 / sr, 440, 0.5f);
        float maxJump = 0;
        for (size_t pos = 0; pos + 256 <= buf.L.size(); pos += 256)
        {
            if (pos == 256 * 40) setP (e, "abs_lane", LaneC);
            if (pos == 256 * 80) setP (e, "shk_quality", 2);
            e.process (buf.L.data() + pos, buf.R.data() + pos, 256, {});
        }
        int jumpAt = 0;
        for (size_t i = 1; i < buf.L.size(); ++i) if (std::fabs (buf.L[i] - buf.L[i - 1]) > maxJump) { maxJump = std::fabs (buf.L[i] - buf.L[i - 1]); jumpAt = (int) i; }
        CHECK (maxJump < 0.1f, "discontinuity %f at %d", maxJump, jumpAt); // a 440 Hz sine at 0.5 changes < 0.03 per sample
    }

    section ("Real-time safety: zero heap allocations inside process()");
    {
        PhysikaEngine e; e.prepare (sr, 1024);
        const auto& reg = ParamRegistry::get();
        for (int m = 0; m < kNumModules; ++m) e.setParameter (reg.module (m).enabledParam, 1);
        setP (e, "shk_lane", LaneA); setP (e, "cav_lane", LaneB); setP (e, "dfs_lane", LanePost); setP (e, "mod1_src", 1); setP (e, "mod1_dst", 3); setP (e, "mod1_depth", 40);
        Signal buf = makeTestSignal (sr, 1.0);
        gAllocCount = 0; gTrackAllocs = true;
        for (size_t pos = 0; pos + 1024 <= buf.L.size(); pos += 1024) e.process (buf.L.data() + pos, buf.R.data() + pos, 1024, {});
        setP (e, "abs_lane", LaneD); // topology change inside the audio thread
        for (size_t pos = 0; pos + 1024 <= buf.L.size(); pos += 1024) e.process (buf.L.data() + pos, buf.R.data() + pos, 1024, {});
        gTrackAllocs = false;
        CHECK (gAllocCount.load() == 0, "%d allocations in the audio thread", gAllocCount.load());
    }
}

//==============================================================================
static void applyFactory (PhysikaEngine& e, const FactoryPreset& fp)
{
    const auto& reg = ParamRegistry::get();
    for (int i = 0; i < reg.size(); ++i) e.setParameter (i, reg[i].defaultValue);
    for (auto& kv : fp.values) e.setParameter (reg.indexOf (kv.first), kv.second);
    int slot = 0;
    for (auto& m : fp.mods)
    {
        const int target = reg.indexOf (m.destinationId); int di = 0;
        for (size_t k = 1; k < reg.modDestinations().size(); ++k) if (reg.modDestinations()[k] == target) di = (int) k;
        e.setParameter (reg.slot[slot].source, (float) m.source); e.setParameter (reg.slot[slot].destination, (float) di);
        e.setParameter (reg.slot[slot].depth, m.depth); ++slot;
    }
    e.reset();
}

static void testFactoryBank()
{
    section ("Factory bank: 300 presets, 25 per category, valid, unique");
    const auto& reg = ParamRegistry::get();
    const auto& bank = factoryPresets();
    CHECK (bank.size() == 300, "bank has %zu presets", bank.size());
    std::map<std::string, int> perCat; std::set<std::string> names; std::set<std::vector<float>> states;
    for (auto& fp : bank)
    {
        ++perCat[fp.category];
        CHECK (names.insert (fp.name).second, "duplicate name %s", fp.name.c_str());
        std::vector<float> st ((size_t) reg.size());
        for (int i = 0; i < reg.size(); ++i) st[(size_t) i] = reg[i].defaultValue;
        for (auto& kv : fp.values)
        {
            const int i = reg.indexOf (kv.first);
            CHECK (i >= 0, "%s: unknown id %s", fp.name.c_str(), kv.first.c_str());
            if (i >= 0) { CHECK (kv.second >= reg[i].minValue && kv.second <= reg[i].maxValue, "%s: %s out of range", fp.name.c_str(), kv.first.c_str()); st[(size_t) i] = reg[i].snap (kv.second); }
        }
        for (auto& m : fp.mods)
        {
            const int i = reg.indexOf (m.destinationId);
            CHECK (i >= 0 && reg[i].modulatable, "%s: bad mod destination %s", fp.name.c_str(), m.destinationId.c_str());
            st.push_back ((float) m.source); st.push_back ((float) i); st.push_back (m.depth);
        }
        CHECK (states.insert (st).second, "%s duplicates another preset", fp.name.c_str());
    }
    CHECK (perCat.size() == 12, "%zu categories", perCat.size());
    for (auto& kv : perCat) CHECK (kv.second == 25, "%s has %d presets", kv.first.c_str(), kv.second);

    section ("Factory bank: every preset finite, audible and level-safe on an unseen test signal (+/- 14 dB, peak < +3 dBFS at -6 dBFS input)");
    const double sr = 48000.0;
    Signal in = makeTestSignal (sr, 3.0, 21);
    { float pk = 0; for (size_t i = 0; i < in.L.size(); ++i) pk = std::max (pk, std::max (std::fabs (in.L[i]), std::fabs (in.R[i])));
      for (size_t i = 0; i < in.L.size(); ++i) { in.L[i] *= 0.5f / pk; in.R[i] *= 0.5f / pk; } } // input peaks at -6 dBFS
    const float dryRms = std::sqrt (0.5f * (rms (in.L) * rms (in.L) + rms (in.R) * rms (in.R)));
    int loud = 0, quiet = 0; float worstHi = -100, worstLo = 100;
    for (auto& fp : bank)
    {
        PhysikaEngine e; e.prepare (sr, 512); applyFactory (e, fp);
        TransportInfo t; t.isPlaying = true;
        const Signal y = runEngine (e, in, 512, t);
        CHECK (allFinite (y, 4.0f), "%s not finite/bounded", fp.name.c_str());
        const float wetRms = std::sqrt (0.5f * (rms (y.L) * rms (y.L) + rms (y.R) * rms (y.R)));
        const float diff = gainToDb (wetRms / dryRms);
        float pk = 0; for (size_t i = 0; i < y.L.size(); ++i) pk = std::max (pk, std::max (std::fabs (y.L[i]), std::fabs (y.R[i])));
        worstHi = std::max (worstHi, diff); worstLo = std::min (worstLo, diff);
        if (diff > 6.0f) ++loud;
        if (diff < -6.0f) ++quiet;
        CHECK (std::fabs (diff) <= 14.0f, "%s level %+.1f dB vs dry", fp.name.c_str(), diff);
        CHECK (pk < 1.413f, "%s peak %.2f (> +3 dBFS for a -6 dBFS input)", fp.name.c_str(), pk);
    }
    std::printf ("  level vs dry: %+.1f .. %+.1f dB over %zu presets (%d above +6 dB, %d below -6 dB)\n", worstLo, worstHi, bank.size(), loud, quiet);
}

//==============================================================================
static void testPerformance()
{
    section ("CPU cost per module (48 kHz stereo, 512-sample host blocks)");
    const double sr = 48000.0;
    const Signal in = makeTestSignal (sr, 4.0);
    for (int m = 0; m < kNumModules; ++m)
    {
        PhysikaEngine e; e.prepare (sr, 512);
        e.setParameter (ParamRegistry::get().module (m).enabledParam, 1);
        Signal buf = in;
        const auto t0 = std::chrono::steady_clock::now();
        for (size_t pos = 0; pos + 512 <= buf.L.size(); pos += 512) e.process (buf.L.data() + pos, buf.R.data() + pos, 512, {});
        const double sec = std::chrono::duration<double> (std::chrono::steady_clock::now() - t0).count();
        std::printf ("  %-13s %6.2f %% of one core\n", ParamRegistry::get().module (m).name.c_str(), 100.0 * sec / 4.0);
    }
    PhysikaEngine idle; idle.prepare (sr, 512);
    Signal buf = in;
    const auto t0 = std::chrono::steady_clock::now();
    for (size_t pos = 0; pos + 512 <= buf.L.size(); pos += 512) idle.process (buf.L.data() + pos, buf.R.data() + pos, 512, {});
    std::printf ("  %-13s %6.2f %% (all modules off)\n", "engine idle", 100.0 * std::chrono::duration<double> (std::chrono::steady_clock::now() - t0).count() / 4.0);
}

int main()
{
    std::printf ("PHYSIKA DSP test suite\n");
    testRegistry();
    testOversampler();
    testModuleContracts();
    testPhysics();
    testEngine();
    testFactoryBank();
    testPerformance();
    std::printf ("\n%d checks, %d failures\n", gChecks, gFailures);
    return gFailures == 0 ? 0 : 1;
}
