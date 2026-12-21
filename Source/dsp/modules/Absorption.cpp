// MODULE 09 - ABSORPTION
// Each reflection from a surface keeps (1 - alpha(f)) of the incident energy. alpha(f) comes
// from published octave-band absorption coefficients of real materials (125 Hz - 4 kHz).
// Porous absorbers move their absorption to lower frequencies when thicker (quarter-wavelength
// rule), so the band axis is rescaled with thickness; density scales flow resistivity (more
// absorption). Low/Mid/High set the number of reflections (0..4) applied in each region.
// The resulting per-band energy loss becomes a shelf/peak filter cascade. Damping adds the air
// absorption of the propagation path (strongly high-frequency).
// The GUI draws the product of these exact biquads.
#include "../Modules.h"

namespace physika
{
namespace
{
    constexpr float kCentres[6] = { 125, 250, 500, 1000, 2000, 4000 };
    constexpr float kAlpha[8][6] = {
        { 0.01f, 0.01f, 0.02f, 0.02f, 0.02f, 0.03f }, // concrete
        { 0.28f, 0.22f, 0.17f, 0.09f, 0.10f, 0.11f }, // wood panel
        { 0.02f, 0.06f, 0.14f, 0.37f, 0.60f, 0.65f }, // carpet
        { 0.07f, 0.31f, 0.49f, 0.75f, 0.70f, 0.60f }, // heavy curtain
        { 0.35f, 0.25f, 0.18f, 0.12f, 0.07f, 0.04f }, // glass
        { 0.08f, 0.25f, 0.60f, 0.90f, 0.95f, 0.90f }, // acoustic foam
        { 0.15f, 0.60f, 0.90f, 0.95f, 0.95f, 0.95f }, // mineral wool
        { 0.03f, 0.03f, 0.03f, 0.04f, 0.05f, 0.07f }, // brick
    };
    constexpr float kPorosity[8] = { 0.0f, 0.2f, 0.8f, 0.9f, 0.1f, 1.0f, 1.0f, 0.1f };
}

const float* AbsorptionModule::bandCentres() noexcept { return kCentres; }

void AbsorptionModule::absorptionCoefficients (const float* p, float alpha[kBands]) noexcept
{
    const int m = (int) clampf (p[Material], 0, 7);
    // thickness re-scales the frequency axis for porous materials (reference 50 mm)
    const float shift = std::log2 (clampf (p[Thickness] / 50.0f, 0.02f, 6.0f)) * kPorosity[m];
    const float dens = std::pow (clampf (p[Density] / 60.0f, 0.1f, 4.0f), 0.3f);
    for (int b = 0; b < kBands; ++b)
    {
        float pos = clampf ((float) b + shift, 0.0f, (float) kBands - 1.0f); // band index on the material curve
        const int i0 = (int) pos; const int i1 = std::min (i0 + 1, kBands - 1);
        const float a = kAlpha[m][i0] + (kAlpha[m][i1] - kAlpha[m][i0]) * (pos - (float) i0);
        alpha[b] = clampf (a * dens, 0.0f, 0.99f);
    }
}

void AbsorptionModule::designFilters (const float* p, float sr, Biquad out[kFilters]) noexcept
{
    float alpha[kBands];
    absorptionCoefficients (p, alpha);
    const float k[3] = { p[Low] * 0.04f, p[Mid] * 0.04f, p[High] * 0.04f }; // reflections per region
    const float region[kBands] = { k[0], k[0] * 0.6f + k[1] * 0.4f, k[1], k[1], k[1] * 0.4f + k[2] * 0.6f, k[2] };
    float db[kBands];
    for (int b = 0; b < kBands; ++b)
        db[b] = std::max (-40.0f, 10.0f * region[b] * std::log10 (std::max (1.0e-4f, 1.0f - alpha[b]))); // energy -> dB
    out[0].setLowShelf (180.0f, db[0], sr);
    out[1].setPeak (250.0f, 1.2f, db[1] - db[0] * 0.5f, sr);
    out[2].setPeak (500.0f, 1.2f, db[2] - (db[1] + db[3]) * 0.25f, sr);
    out[3].setPeak (1000.0f, 1.2f, db[3] - (db[2] + db[4]) * 0.25f, sr);
    out[4].setPeak (2000.0f, 1.2f, db[4] - db[5] * 0.5f, sr);
    out[5].setHighShelf (3000.0f, db[5], sr);
    out[6].setHighShelf (7000.0f, -24.0f * p[Damping] * 0.01f, sr); // air absorption
}

void AbsorptionModule::prepareDsp (double, int) {}

void AbsorptionModule::resetDsp()
{
    for (auto& ch : filt) for (auto& f : ch) f.reset();
}

void AbsorptionModule::updateParameters (const float* p)
{
    Biquad design[kFilters];
    designFilters (p, srf, design);
    for (int ch = 0; ch < 2; ++ch)
        for (int f = 0; f < kFilters; ++f)
        {
            auto& d = filt[ch][f];
            d.b0 = design[f].b0; d.b1 = design[f].b1; d.b2 = design[f].b2; d.a1 = design[f].a1; d.a2 = design[f].a2;
        }
}

void AbsorptionModule::processDsp (float* L, float* R, int n)
{
    for (int ch = 0; ch < 2; ++ch)
    {
        float* x = ch == 0 ? L : R;
        for (int i = 0; i < n; ++i)
        {
            float v = x[i];
            for (auto& f : filt[ch]) v = f.process (v);
            x[i] = v;
        }
    }
}

} // namespace physika
