// PHYSIKA - tools/presets/calibrate.cpp
// Measures every factory preset on a fixed reference programme (drums, plucked strings, pad) and
// writes Source/plugin/FactoryPresetsTrim.inc: an output trim per preset so that it plays back at
// about the RMS level of its input, with peaks kept below -1 dBFS.
// Build:  g++ -std=c++17 -O2 -I Source/dsp tools/presets/calibrate.cpp Source/plugin/FactoryPresets.cpp \
//             Source/dsp/*.cpp Source/dsp/modules/*.cpp -o calibrate && ./calibrate Source/plugin/FactoryPresetsTrim.inc
#include "PhysikaEngine.h"
#include "../../Source/plugin/FactoryPresets.h"
#include <cstdio>
#include <string>
#include <thread>
using namespace physika;
static const double SR = 48000.0, BPM = 120.0;
struct Buf { std::vector<float> L, R; };

static Buf drums (double sec)
{
    Buf b; int n = int (SR * sec); b.L.assign (n, 0); b.R.assign (n, 0); Random r (7);
    const double beat = 60.0 / BPM;
    for (int i = 0; i < n; ++i)
    {
        double t = i / SR, pb = std::fmod (t, beat * 4) / beat; // position in bar (beats)
        double tk = std::fmod (t, beat * 2); if (pb >= 1.5 && pb < 2.0) tk = t - (std::floor (t / (beat * 4)) * beat * 4 + 1.5 * beat); // extra kick on 2-and
        float kick = 0; if (tk >= 0 && tk < 0.5) { double f = 45 + 110 * std::exp (-tk * 30); static double ph = 0; ph += f / SR; kick = 0.9f * std::sin (2 * M_PI * ph) * std::exp (-tk * 7); }
        double ts = std::fmod (t + beat, beat * 2);
        float sn = ts < 0.3 ? (0.45f * r.nextBi() * std::exp (-ts * 18) + 0.3f * std::sin (2 * M_PI * 185 * ts) * std::exp (-ts * 25)) : 0;
        double th = std::fmod (t, beat / 2);
        static float hp = 0; float nz = r.nextBi(); float hh = nz - hp; hp = nz;
        float hat = th < 0.08 ? 0.18f * hh * std::exp (-th * 60) * (std::fmod (t, beat) < beat / 2 ? 1.0f : 0.6f) : 0;
        b.L[i] = kick + sn + hat * 0.8f; b.R[i] = kick + sn * 0.9f + hat;
    }
    return b;
}

static Buf pluck (double sec)
{
    Buf b; int n = int (SR * sec); b.L.assign (n, 0); b.R.assign (n, 0); Random r (3);
    const double chords[4][4] = { { 57, 60, 64, 69 }, { 53, 57, 60, 65 }, { 48, 55, 60, 64 }, { 55, 59, 62, 67 } };
    const double step = 60.0 / BPM / 4; // 16ths
    std::vector<float> line (4096); int len = 100, pos = 0; float last = 0; int nextNote = 0, k = 0;
    for (int i = 0; i < n; ++i)
    {
        if (i >= nextNote)
        {
            int bar = int ((i / SR) / (60.0 / BPM * 4)) % 4; static const int pat[8] = { 0, 1, 2, 3, 2, 1, 3, 1 };
            double midi = chords[bar][pat[k % 8]] + ((k % 16) >= 8 ? 12 : 0);
            double f = 440 * std::pow (2.0, (midi - 69) / 12); len = int (SR / f); pos = 0;
            for (int j = 0; j < len; ++j) line[j] = r.nextBi() * 0.5f;
            ++k; nextNote = int (k * step * SR);
        }
        int j = pos % len, j2 = (pos + 1) % len; float y = 0.498f * (line[j] + line[j2]); line[j] = y; ++pos;
        last = y; float pan = (k % 2) ? 0.65f : 0.35f;
        b.L[i] = y * 1.4f * std::sqrt (1 - pan); b.R[i] = y * 1.4f * std::sqrt (pan);
    }
    (void) last; return b;
}

static Buf pad (double sec)
{
    Buf b; int n = int (SR * sec); b.L.assign (n, 0); b.R.assign (n, 0);
    const double notes[2][4] = { { 45, 57, 60, 64 }, { 41, 53, 57, 64 } };
    double ph[2][4][3] = {}; float lpL = 0, lpR = 0;
    for (int i = 0; i < n; ++i)
    {
        double t = i / SR; int c = int (t / 4.0) % 2; float sL = 0, sR = 0;
        for (int v = 0; v < 4; ++v) for (int d = 0; d < 3; ++d)
        {
            double f = 440 * std::pow (2.0, (notes[c][v] - 69) / 12) * (1 + (d - 1) * 0.004);
            ph[c][v][d] += f / SR; ph[c][v][d] -= std::floor (ph[c][v][d]);
            float s = float (2 * ph[c][v][d] - 1) * 0.07f; (d == 0 ? sL : (d == 2 ? sR : (sL += s * 0.5f, sR))) += s;
        }
        float cut = 0.04f + 0.03f * std::sin (2 * M_PI * 0.15 * t);
        lpL += (sL - lpL) * cut; lpR += (sR - lpR) * cut;
        float env = std::min (1.0, t / 0.8) * std::min (1.0, (sec - t) / 0.5);
        b.L[i] = lpL * env * 1.6f; b.R[i] = lpR * env * 1.6f;
    }
    return b;
}


static void applyPreset (PhysikaEngine& e, const FactoryPreset& fp)
{
    const auto& reg = ParamRegistry::get();
    std::vector<float> v ((size_t) reg.size());
    for (int i = 0; i < reg.size(); ++i) v[(size_t) i] = reg[i].defaultValue;
    for (auto& kv : fp.values) v[(size_t) reg.indexOf (kv.first)] = reg[reg.indexOf (kv.first)].snap (kv.second);
    int slot = 0;
    for (auto& m : fp.mods)
    {
        const int target = reg.indexOf (m.destinationId); int di = 0;
        for (size_t k = 1; k < reg.modDestinations().size(); ++k) if (reg.modDestinations()[k] == target) di = (int) k;
        v[(size_t) reg.slot[slot].source] = (float) m.source; v[(size_t) reg.slot[slot].destination] = (float) di; v[(size_t) reg.slot[slot].depth] = m.depth; ++slot;
    }
    for (int i = 0; i < reg.size(); ++i) e.setParameter (i, v[(size_t) i]);
    e.reset();
}

int main (int argc, char** argv)
{
    // reference programme: 6 s each of drums, plucks and pad, separated by 0.5 s silence
    Buf ref;
    for (int k = 0; k < 3; ++k)
    {
        Buf b = k == 0 ? drums (6.0) : (k == 1 ? pluck (6.0) : pad (6.0));
        ref.L.insert (ref.L.end(), b.L.begin(), b.L.end()); ref.R.insert (ref.R.end(), b.R.begin(), b.R.end());
        ref.L.resize (ref.L.size() + (size_t) (0.5 * SR), 0.0f); ref.R.resize (ref.L.size(), 0.0f);
    }
    // programme peak at -6 dBFS (typical headroom), so a preset may add up to 5 dB of crest
    float refPk = 0; for (size_t i = 0; i < ref.L.size(); ++i) refPk = std::max (refPk, std::max (std::fabs (ref.L[i]), std::fabs (ref.R[i])));
    for (size_t i = 0; i < ref.L.size(); ++i) { ref.L[i] *= 0.5f / refPk; ref.R[i] *= 0.5f / refPk; }
    double dryAcc = 0; for (size_t i = 0; i < ref.L.size(); ++i) dryAcc += ref.L[i] * ref.L[i] + ref.R[i] * ref.R[i];
    const double dryDb = 10 * std::log10 (dryAcc / (2.0 * ref.L.size()));

    const auto& bank = factoryPresetsUntrimmed();
    std::vector<float> trims (bank.size(), 0.0f), wetDbs (bank.size(), 0.0f), peaks (bank.size(), 0.0f);
    auto work = [&] (size_t first, size_t step)
    {
        for (size_t p = first; p < bank.size(); p += step)
        {
            PhysikaEngine e; e.prepare (SR, 512); applyPreset (e, bank[p]);
            Buf out = ref; TransportInfo t; t.bpm = BPM; t.isPlaying = true;
            for (size_t i = 0; i < out.L.size(); i += 512)
            {
                const int n = (int) std::min<size_t> (512, out.L.size() - i);
                e.process (out.L.data() + i, out.R.data() + i, n, t);
                t.ppqPosition += n / SR * BPM / 60.0;
            }
            double acc = 0; float pk = 0;
            for (size_t i = 0; i < out.L.size(); ++i) { acc += out.L[i] * out.L[i] + out.R[i] * out.R[i]; pk = std::max (pk, std::max (std::fabs (out.L[i]), std::fabs (out.R[i]))); }
            const double wetDb = 10 * std::log10 (std::max (1e-12, acc / (2.0 * out.L.size())));
            float trim = (float) (dryDb - wetDb);
            trim = std::max (-18.0f, std::min (18.0f, trim));
            const float peakAfter = 20.0f * std::log10 (std::max (1e-9f, pk)) + trim;
            if (peakAfter > -1.0f) trim -= peakAfter + 1.0f;                 // keep peaks below -1 dBFS
            trims[p] = std::round (trim * 10.0f) / 10.0f; wetDbs[p] = (float) wetDb; peaks[p] = pk;
        }
    };
    const unsigned nt = std::max (1u, std::thread::hardware_concurrency());
    std::vector<std::thread> threads;
    for (unsigned k = 0; k < nt; ++k) threads.emplace_back (work, k, nt);
    for (auto& th : threads) th.join();

    FILE* f = fopen (argc > 1 ? argv[1] : "FactoryPresetsTrim.inc", "w");
    fprintf (f, "// GENERATED by tools/presets/calibrate.cpp - output trim (dB) per factory preset.\n");
    for (size_t p = 0; p < bank.size(); ++p)
    {
        fprintf (f, "{ \"%s\", %.1ff },\n", bank[p].name.c_str(), trims[p]);
        printf ("%-28s raw %+6.1f dB  peak %5.2f  trim %+5.1f dB\n", bank[p].name.c_str(), wetDbs[p] - dryDb, peaks[p], trims[p]);
    }
    fclose (f);
    return 0;
}
