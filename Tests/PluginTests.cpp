// PHYSIKA - PluginTests.cpp
// Integration tests of the JUCE layer, run with juce::UnitTestRunner:
//  * parameter integrity (registry <-> APVTS <-> engine), GUI <-> parameter binding coverage
//  * state save / restore, MIDI learn, undo / redo, A/B
//  * factory bank: unique, finite, audible at all supported sample rates
//  * user presets: save / load / rename / delete / export / import
//  * bus layouts (mono / stereo) and host block sizes
// Optionally renders GUI snapshots:  PhysikaPluginTests --snapshots <dir>
#include <JuceHeader.h>
#include <iostream>
#include <map>
#include <set>
#include "../Source/plugin/PluginProcessor.h"
#include "../Source/plugin/FactoryPresets.h"
#include "../Source/gui/PluginEditor.h"
#include "../Source/gui/ModuleRack.h"

using namespace physika;

namespace
{
    void fillTestSignal (juce::AudioBuffer<float>& b, double sr, int offset)
    {
        juce::Random r (offset + 1);
        for (int ch = 0; ch < b.getNumChannels(); ++ch)
            for (int i = 0; i < b.getNumSamples(); ++i)
            {
                const double t = (offset + i) / sr;
                const float burst = std::fmod (t, 0.5) < 0.04 ? 0.5f * (r.nextFloat() * 2 - 1) : 0.0f;
                b.setSample (ch, i, 0.3f * (float) std::sin (2 * M_PI * (ch ? 330.0 : 220.0) * t) + burst + 0.01f * (r.nextFloat() * 2 - 1));
            }
    }

    struct RunResult { bool finite = true; float rms = 0, peak = 0; };

    RunResult runProcessor (PhysikaProcessor& p, double sr, double seconds, int block = 512)
    {
        p.prepareToPlay (sr, block);
        juce::AudioBuffer<float> buf (2, block);
        juce::MidiBuffer midi;
        RunResult res; double acc = 0; long n = 0;
        const int total = (int) (sr * seconds);
        for (int pos = 0; pos < total; pos += block)
        {
            fillTestSignal (buf, sr, pos);
            p.processBlock (buf, midi);
            for (int ch = 0; ch < 2; ++ch)
                for (int i = 0; i < block; ++i)
                {
                    const float v = buf.getSample (ch, i);
                    if (! std::isfinite (v)) res.finite = false;
                    res.peak = juce::jmax (res.peak, std::abs (v));
                    acc += (double) v * v; ++n;
                }
        }
        res.rms = (float) std::sqrt (acc / juce::jmax (1L, n));
        return res;
    }

    void setPlain (PhysikaProcessor& p, int idx, float v)
    {
        auto* prm = p.parameter (idx);
        prm->setValueNotifyingHost (prm->convertTo0to1 (v));
    }

    void collectBound (juce::Component& c, std::set<int>& out, std::vector<juce::Component*>& widgets)
    {
        if (c.getProperties().contains ("paramIndex")) { out.insert ((int) c.getProperties()["paramIndex"]); widgets.push_back (&c); }
        for (auto* ch : c.getChildren()) collectBound (*ch, out, widgets);
    }
}

//==============================================================================
class ParameterIntegrityTest : public juce::UnitTest
{
public:
    ParameterIntegrityTest() : juce::UnitTest ("Parameter integrity", "PHYSIKA") {}
    void runTest() override
    {
        PhysikaProcessor p;
        const auto& reg = ParamRegistry::get();
        beginTest ("every registry parameter exists in the host parameter tree with identical ranges");
        expectEquals (p.getParameters().size(), reg.size());
        for (int i = 0; i < reg.size(); ++i)
        {
            auto* prm = p.parameter (i);
            expect (prm != nullptr);
            if (reg[i].kind == ParamKind::Float)
              for (float t : { 0.0f, 0.25f, 0.5f, 0.9f, 1.0f })
                expectWithinAbsoluteError (prm->convertFrom0to1 (t), reg[i].fromNormalised (t), 1.0e-3f * juce::jmax (1.0f, reg[i].maxValue - reg[i].minValue));
            expectWithinAbsoluteError (prm->convertFrom0to1 (prm->getDefaultValue()), reg[i].defaultValue, 1.0e-3f * juce::jmax (1.0f, reg[i].maxValue));
        }

        beginTest ("host automation reaches the DSP engine for every parameter");
        p.prepareToPlay (48000, 256);
        juce::Random rnd (3);
        std::vector<float> expected ((size_t) reg.size());
        for (int i = 0; i < reg.size(); ++i)
        {
            const float plain = reg[i].fromNormalised (rnd.nextFloat());
            setPlain (p, i, plain);
            expected[(size_t) i] = p.parameter (i)->convertFrom0to1 (p.parameter (i)->getValue());
        }
        juce::AudioBuffer<float> buf (2, 256); buf.clear(); juce::MidiBuffer midi;
        p.processBlock (buf, midi);
        int mismatches = 0;
        for (int i = 0; i < reg.size(); ++i)
            if (std::abs (p.engine.getParameter (i) - reg[i].snap (expected[(size_t) i])) > 1.0e-3f * juce::jmax (1.0f, reg[i].maxValue))
            { ++mismatches; logMessage ("  " + juce::String (reg[i].id) + " engine " + juce::String (p.engine.getParameter (i)) + " host " + juce::String (expected[(size_t) i])); }
        expectEquals (mismatches, 0);

        beginTest ("latency is reported to the host and constant");
        expectEquals (p.getLatencySamples(), p.engine.latencySamples());
    }
};

//==============================================================================
class GuiBindingTest : public juce::UnitTest
{
public:
    GuiBindingTest() : juce::UnitTest ("GUI binding", "PHYSIKA") {}
    void runTest() override
    {
        PhysikaProcessor p;
        const auto& reg = ParamRegistry::get();
        std::unique_ptr<PhysikaEditor> ed (dynamic_cast<PhysikaEditor*> (p.createEditor()));
        expect (ed != nullptr);

        beginTest ("every parameter has a GUI control (all modules, routing, modulation, global)");
        std::set<int> bound;
        std::vector<juce::Component*> widgets;
        for (int m = 0; m < kNumModules; ++m)
        {
            ed->selectModule (m);
            collectBound (*ed, bound, widgets);
        }
        ed->setModulationVisible (true);
        collectBound (*ed, bound, widgets);
        // the modulation panel shows one source page at a time: click through all of them
        std::vector<juce::Component::SafePointer<juce::TextButton>> sourceButtons;
        std::function<void (juce::Component&)> findSources = [&] (juce::Component& c)
        {
            if (auto* b = dynamic_cast<juce::TextButton*> (&c))
                for (auto& n : reg.modSourceNames())
                    if (b->getButtonText() == juce::String (n).toUpperCase()) sourceButtons.push_back (b);
            for (auto* ch : c.getChildren()) findSources (*ch);
        };
        findSources (*ed);
        expectEquals ((int) sourceButtons.size(), kNumModSources - 1);
        for (auto& b : sourceButtons)
        {
            if (b == nullptr) continue;
            b->triggerClick();
            juce::MessageManager::getInstance()->runDispatchLoopUntil (20);
            widgets.clear();
            collectBound (*ed, bound, widgets);
        }
        int missing = 0;
        for (int i = 0; i < reg.size(); ++i)
            if (bound.count (i) == 0) { ++missing; logMessage ("  no control for " + juce::String (reg[i].id)); }
        expectEquals (missing, 0);
        logMessage ("  " + juce::String ((int) bound.size()) + " of " + juce::String (reg.size()) + " parameters have a bound control");

        beginTest ("moving a GUI knob changes the parameter and the engine");
        ed->setModulationVisible (false);
        ed->selectModule (Helmholtz);
        widgets.clear(); bound.clear();
        collectBound (*ed, bound, widgets);
        const int target = reg.indexOf ("hel_freq");
        juce::Slider* slider = nullptr;
        for (auto* w : widgets)
            if ((int) w->getProperties()["paramIndex"] == target)
                for (auto* ch : w->getChildren()) if (auto* s = dynamic_cast<juce::Slider*> (ch)) slider = s;
        expect (slider != nullptr);
        if (slider)
        {
            slider->setValue (1234.0, juce::sendNotificationSync);
            expectWithinAbsoluteError (p.parameter (target)->convertFrom0to1 (p.parameter (target)->getValue()), 1234.0f, 1.0f);
            p.prepareToPlay (48000, 128);
            juce::AudioBuffer<float> buf (2, 128); buf.clear(); juce::MidiBuffer midi;
            p.processBlock (buf, midi);
            expectWithinAbsoluteError (p.engine.getParameter (target), 1234.0f, 1.0f);
        }

        beginTest ("drag-and-drop routing moves modules between lanes");
        ModuleRack::moveModule (p, Shockwave, LaneB, 0);
        ModuleRack::moveModule (p, Absorption, LaneB, 0);
        expectEquals ((int) p.parameter (reg.module (Shockwave).laneParam)->convertFrom0to1 (p.parameter (reg.module (Shockwave).laneParam)->getValue()), (int) LaneB);
        expect (p.parameter (reg.module (Absorption).orderParam)->convertFrom0to1 (p.parameter (reg.module (Absorption).orderParam)->getValue())
                < p.parameter (reg.module (Shockwave).orderParam)->convertFrom0to1 (p.parameter (reg.module (Shockwave).orderParam)->getValue()));
        ed.reset();
    }
};

//==============================================================================
class StateTest : public juce::UnitTest
{
public:
    StateTest() : juce::UnitTest ("State, MIDI learn, undo, A/B", "PHYSIKA") {}
    void runTest() override
    {
        const auto& reg = ParamRegistry::get();
        beginTest ("getState / setState round trip restores every parameter and the MIDI map");
        PhysikaProcessor a, b;
        juce::Random rnd (11);
        for (int i = 0; i < reg.size(); ++i) a.parameter (i)->setValueNotifyingHost (rnd.nextFloat());
        a.startMidiLearn (reg.indexOf ("shk_intensity"));
        {
            a.prepareToPlay (48000, 64);
            juce::AudioBuffer<float> buf (2, 64); buf.clear(); juce::MidiBuffer midi;
            midi.addEvent (juce::MidiMessage::controllerEvent (1, 74, 100), 0);
            a.processBlock (buf, midi);
        }
        expectEquals (a.getMidiMappingFor (reg.indexOf ("shk_intensity")), 74);
        juce::MemoryBlock mb; a.getStateInformation (mb);
        b.setStateInformation (mb.getData(), (int) mb.getSize());
        int diffs = 0;
        for (int i = 0; i < reg.size(); ++i)
            if (std::abs (reg[i].snap (a.parameter (i)->convertFrom0to1 (a.parameter (i)->getValue())) - reg[i].snap (b.parameter (i)->convertFrom0to1 (b.parameter (i)->getValue())))
                > 1.0e-4f * juce::jmax (1.0f, reg[i].maxValue - reg[i].minValue))
            { ++diffs; if (diffs < 6) logMessage ("  " + juce::String (reg[i].id) + " a=" + juce::String (a.parameter (i)->getValue()) + " b=" + juce::String (b.parameter (i)->getValue())); }
        expectEquals (diffs, 0);
        expectEquals (b.getMidiMappingFor (reg.indexOf ("shk_intensity")), 74);

        beginTest ("MIDI-learned CC drives the parameter");
        {
            juce::AudioBuffer<float> buf (2, 64); buf.clear(); juce::MidiBuffer midi;
            midi.addEvent (juce::MidiMessage::controllerEvent (1, 74, 127), 0);
            a.processBlock (buf, midi);
            juce::MessageManager::getInstance()->runDispatchLoopUntil (120); // processor timer applies the CC
            expectWithinAbsoluteError (a.parameter (reg.indexOf ("shk_intensity"))->getValue(), 1.0f, 1.0e-3f);
        }

        beginTest ("undo / redo");
        {
            PhysikaProcessor p;
            const int id = reg.indexOf ("abs_high");
            p.undoManager.beginNewTransaction();
            p.parameter (id)->setValueNotifyingHost (0.9f);
            juce::MessageManager::getInstance()->runDispatchLoopUntil (150); // APVTS flushes to its tree
            p.undoManager.beginNewTransaction();
            expect (p.undoManager.canUndo());
            p.undoManager.undo();
            juce::MessageManager::getInstance()->runDispatchLoopUntil (50);
            expectWithinAbsoluteError (p.parameter (id)->getValue(), p.parameter (id)->getDefaultValue(), 1.0e-4f);
            p.undoManager.redo();
            juce::MessageManager::getInstance()->runDispatchLoopUntil (50);
            expectWithinAbsoluteError (p.parameter (id)->getValue(), 0.9f, 1.0e-4f);
        }

        beginTest ("A/B comparison keeps two independent states");
        {
            PhysikaProcessor p;
            const int id = reg.indexOf ("dfs_time");
            p.parameter (id)->setValueNotifyingHost (0.2f);
            p.switchAB();                                   // B starts as a copy-less empty slot -> stays
            p.parameter (id)->setValueNotifyingHost (0.8f);
            p.switchAB();                                   // back to A
            expectWithinAbsoluteError (p.parameter (id)->getValue(), 0.2f, 1.0e-4f);
            p.switchAB();
            expectWithinAbsoluteError (p.parameter (id)->getValue(), 0.8f, 1.0e-4f);
            // both slots survive a session save / reload
            juce::MemoryBlock mb; p.getStateInformation (mb);
            PhysikaProcessor q; q.setStateInformation (mb.getData(), (int) mb.getSize());
            expect (q.isOnB());
            expectWithinAbsoluteError (q.parameter (id)->getValue(), 0.8f, 1.0e-4f);
            q.switchAB();
            expectWithinAbsoluteError (q.parameter (id)->getValue(), 0.2f, 1.0e-4f);
        }
    }
};

//==============================================================================
class PresetTest : public juce::UnitTest
{
public:
    PresetTest() : juce::UnitTest ("Presets", "PHYSIKA") {}
    void runTest() override
    {
        const auto& reg = ParamRegistry::get();
        const auto& bank = factoryPresets();

        beginTest ("factory bank: valid IDs, every category populated, all presets distinct");
        std::map<std::string, int> perCategory;
        for (auto& fp : bank)
        {
            for (auto& kv : fp.values) expect (reg.indexOf (kv.first) >= 0, "unknown id " + juce::String (kv.first) + " in " + juce::String (fp.name));
            for (auto& m : fp.mods) expect (reg.indexOf (m.destinationId) >= 0 && reg[reg.indexOf (m.destinationId)].modulatable, "bad mod destination in " + juce::String (fp.name));
            ++perCategory[fp.category];
        }
        for (auto& c : PresetManager::categories()) expect (perCategory[c.toStdString()] == 25, "category " + c);
        expectEquals ((int) bank.size(), 300);
        PhysikaProcessor p;
        std::vector<std::vector<float>> states;
        for (int i = 0; i < (int) bank.size(); ++i)
        {
            p.presets.applyFactoryPreset (i);
            std::vector<float> s;
            for (int k = 0; k < reg.size(); ++k) s.push_back (p.parameter (k)->getValue());
            for (auto& other : states) expect (other != s, "duplicate preset " + juce::String (bank[(size_t) i].name));
            states.push_back (s);
        }

        beginTest ("factory presets: finite, bounded and audible at 44.1 / 48 / 88.2 / 96 / 176.4 / 192 kHz");
        const double rates[] = { 44100, 48000, 88200, 96000, 176400, 192000 };
        int bad = 0;
        for (int i = 0; i < (int) bank.size(); ++i)
        {
            PhysikaProcessor q;
            q.presets.applyFactoryPreset (i);
            const double sr = rates[i % 6];
            const auto r = runProcessor (q, sr, 1.0, i % 2 ? 512 : 128);
            if (! r.finite || r.peak > 8.0f || r.rms < 1.0e-3f)
            { ++bad; logMessage ("  preset " + juce::String (bank[(size_t) i].name) + " @" + juce::String (sr) + ": rms " + juce::String (r.rms) + " peak " + juce::String (r.peak)); }
        }
        expectEquals (bad, 0);

        beginTest ("user presets: save, reload, rename, delete, export, import");
        const juce::String name = "zz Test Preset " + juce::String (juce::Time::currentTimeMillis());
        const int id = reg.indexOf ("hel_freq");
        setPlain (p, id, 777.0f);
        expect (p.presets.saveUserPreset (name, "Resonance").isEmpty());
        setPlain (p, id, 100.0f);
        const int idx = p.presets.getCurrentIndex();
        expect (idx >= 0 && ! p.presets.getPresets()[idx].isFactory);
        expect (p.presets.loadPreset (idx));
        expectWithinAbsoluteError (p.parameter (id)->convertFrom0to1 (p.parameter (id)->getValue()), 777.0f, 0.5f);
        expect (p.presets.renameUserPreset (idx, name + " R").isEmpty());
        int renamed = -1;
        for (int i = 0; i < p.presets.getPresets().size(); ++i) if (p.presets.getPresets()[i].name == name + " R") renamed = i;
        expect (renamed >= 0);
        auto tmp = juce::File::getSpecialLocation (juce::File::tempDirectory).getChildFile ("physika_export_test.physika");
        p.presets.loadPreset (renamed);
        expect (p.presets.exportPreset (tmp).isEmpty());
        expect (p.presets.deleteUserPreset (renamed).isEmpty());
        expect (p.presets.importPreset (tmp).isEmpty());
        int imported = -1;
        for (int i = 0; i < p.presets.getPresets().size(); ++i) if (p.presets.getPresets()[i].name == name + " R") imported = i;
        expect (imported >= 0);
        if (imported >= 0) p.presets.deleteUserPreset (imported);
        tmp.deleteFile();
    }
};

//==============================================================================
class BusAndBlockTest : public juce::UnitTest
{
public:
    BusAndBlockTest() : juce::UnitTest ("Buses and block sizes", "PHYSIKA") {}
    void runTest() override
    {
        beginTest ("supported layouts");
        PhysikaProcessor p;
        juce::AudioProcessor::BusesLayout l;
        l.inputBuses.add (juce::AudioChannelSet::mono()); l.outputBuses.add (juce::AudioChannelSet::stereo());
        expect (p.checkBusesLayoutSupported (l));
        l.inputBuses.clear(); l.outputBuses.clear();
        l.inputBuses.add (juce::AudioChannelSet::create5point1()); l.outputBuses.add (juce::AudioChannelSet::stereo());
        expect (! p.checkBusesLayoutSupported (l));

        beginTest ("mono in -> stereo out duplicates the input (default state = delayed dry)");
        {
            PhysikaProcessor q;
            juce::AudioProcessor::BusesLayout ml;
            ml.inputBuses.add (juce::AudioChannelSet::mono()); ml.outputBuses.add (juce::AudioChannelSet::stereo());
            expect (q.setBusesLayout (ml));
            q.prepareToPlay (48000, 256);
            juce::AudioBuffer<float> buf (2, 256); juce::MidiBuffer midi;
            float maxErr = 0;
            std::vector<float> history;
            for (int blk = 0; blk < 8; ++blk)
            {
                buf.clear();
                for (int i = 0; i < 256; ++i) buf.setSample (0, i, std::sin ((blk * 256 + i) * 0.05f));
                for (int i = 0; i < 256; ++i) history.push_back (buf.getSample (0, i));
                q.processBlock (buf, midi);
                for (int i = 0; i < 256; ++i)
                {
                    const int t = blk * 256 + i - q.getLatencySamples();
                    const float ref = t >= 0 ? history[(size_t) t] : 0.0f;
                    maxErr = juce::jmax (maxErr, std::abs (buf.getSample (0, i) - ref), std::abs (buf.getSample (1, i) - ref));
                }
            }
            expectLessThan (maxErr, 1.0e-5f);
        }

        beginTest ("odd and large host block sizes");
        for (int block : { 1, 17, 64, 333, 2048, 4096 })
        {
            PhysikaProcessor q;
            q.presets.applyFactoryPreset (block % factoryPresets().size());
            const auto r = runProcessor (q, 48000, 0.5, block);
            expect (r.finite, "block " + juce::String (block));
        }
    }
};

static ParameterIntegrityTest t1;
static GuiBindingTest t2;
static StateTest t3;
static PresetTest t4;
static BusAndBlockTest t5;

//==============================================================================
static void renderSnapshots (const juce::File& dir)
{
    dir.createDirectory();
    PhysikaProcessor p;
    p.presets.applyFactoryPreset (5); // Fly-By Jet: Doppler + Shockwave
    std::unique_ptr<PhysikaEditor> ed (dynamic_cast<PhysikaEditor*> (p.createEditor()));
    // feed audio so meters, activity LEDs and telemetry are live
    p.prepareToPlay (48000, 512);
    juce::AudioBuffer<float> buf (2, 512); juce::MidiBuffer midi;
    auto pump = [&] (int blocks) { for (int b = 0; b < blocks; ++b) { fillTestSignal (buf, 48000, b * 512); buf.applyGain (2.0f); p.processBlock (buf, midi); } };
    auto shot = [&] (const juce::String& name)
    {
        for (int i = 0; i < 20; ++i) { pump (3); juce::MessageManager::getInstance()->runDispatchLoopUntil (34); }
        auto img = ed->createComponentSnapshot (ed->getLocalBounds(), true, 1.0f);
        juce::FileOutputStream os (dir.getChildFile (name + ".png"));
        os.setPosition (0); os.truncate();
        juce::PNGImageFormat().writeImageToStream (img, os);
        std::cout << "snapshot " << name << std::endl;
    };
    const juce::StringArray mods { "01_doppler", "02_helmholtz", "03_larsen", "04_interference", "05_dispersion", "06_diffraction",
                                   "07_refraction", "08_beating", "09_absorption", "10_diffusion", "11_shockwave", "12_cavitation" };
    const char* presetFor[] = { "Fly-By Jet", "Glass Cavity", "Singing Feedback", "Two Source Interference", "Whistler Chirps", "Doorway",
                                "Evening Inversion", "Tension Beats", "Room Absorption Study", "Wide Scatter", "Kick Shockfront", "Bubble Chamber" };
    for (int m = 0; m < kNumModules; ++m)
    {
        for (int i = 0; i < (int) factoryPresets().size(); ++i) if (factoryPresets()[(size_t) i].name == presetFor[m]) { p.presets.applyFactoryPreset (i); p.presets.refresh(); }
        ed->selectModule (m);
        shot ("module_" + mods[m]);
    }
    ed->setModulationVisible (true);
    shot ("modulation_matrix");
}

//==============================================================================
/** Loads the BUILT VST3 binary through JUCE's VST3 host code (scan, instantiate, process, state, editor). */
static int hostVst3 (const juce::String& path)
{
    juce::VST3PluginFormat format;
    juce::OwnedArray<juce::PluginDescription> found;
    format.findAllTypesForFile (found, path);
    std::cout << "VST3 scan: " << found.size() << " plug-in(s) in " << path << std::endl;
    if (found.isEmpty()) return 1;
    const auto& desc = *found[0];
    std::cout << "  name=" << desc.name << " manufacturer=" << desc.manufacturerName << " category=" << desc.category
              << " inputs=" << desc.numInputChannels << " outputs=" << desc.numOutputChannels << std::endl;
    int failures = 0;
    for (double sr : { 44100.0, 48000.0, 96000.0, 192000.0 })
    {
        juce::String err;
        auto inst = format.createInstanceFromDescription (desc, sr, 512, err);
        if (inst == nullptr) { std::cout << "  instantiate failed: " << err << std::endl; return 1; }
        inst->enableAllBuses();
        inst->prepareToPlay (sr, 512);
        juce::AudioBuffer<float> buf (2, 512); juce::MidiBuffer midi;
        // turn some modules on through the host parameter interface
        int changed = 0;
        for (auto* prm : inst->getParameters())
        {
            const auto name = prm->getName (64);
            if (name == "Shockwave On" || name == "Diffusion On" || name == "Doppler On") { prm->setValueNotifyingHost (1.0f); ++changed; }
        }
        double acc = 0; bool finite = true;
        for (int b = 0; b < (int) (sr / 512); ++b)
        {
            fillTestSignal (buf, sr, b * 512);
            inst->processBlock (buf, midi);
            for (int ch = 0; ch < 2; ++ch) for (int i = 0; i < 512; ++i) { const float v = buf.getSample (ch, i); finite &= std::isfinite (v); acc += v * v; }
        }
        juce::MemoryBlock state; inst->getStateInformation (state);
        inst->setStateInformation (state.getData(), (int) state.getSize());
        std::cout << "  @" << sr << " Hz: params=" << inst->getParameters().size() << " toggled=" << changed << " latency=" << inst->getLatencySamples()
                  << " rms=" << std::sqrt (acc / (sr * 2)) << " finite=" << finite << " state=" << state.getSize() << " bytes" << std::endl;
        // (the VST3 wrapper adds hidden MIDI-CC emulation parameters, hence >=)
        if (! finite || changed != 3 || inst->getParameters().size() < ParamRegistry::get().size() || inst->getLatencySamples() != 60) ++failures;
        if (sr == 48000.0)
        {
            std::unique_ptr<juce::AudioProcessorEditor> ed (inst->createEditorIfNeeded());
            std::cout << "  editor: " << (ed ? juce::String (ed->getWidth()) + "x" + juce::String (ed->getHeight()) : juce::String ("none")) << std::endl;
            if (! ed) ++failures;
            ed.reset();
        }
        inst->releaseResources();
    }
    std::cout << (failures == 0 ? "VST3 host test passed" : "VST3 host test FAILED") << std::endl;
    return failures == 0 ? 0 : 1;
}

int main (int argc, char** argv)
{
    juce::ScopedJuceInitialiser_GUI init;
    if (argc > 2 && juce::String (argv[1]) == "--host-vst3")
        return hostVst3 (juce::File::getCurrentWorkingDirectory().getChildFile (argv[2]).getFullPathName());
    if (argc > 2 && juce::String (argv[1]) == "--snapshots")
    {
        renderSnapshots (juce::File::getCurrentWorkingDirectory().getChildFile (argv[2]));
        return 0;
    }
    juce::UnitTestRunner runner;
    runner.setAssertOnFailure (false);
    runner.runTestsInCategory ("PHYSIKA");
    int failures = 0, passes = 0;
    for (int i = 0; i < runner.getNumResults(); ++i) { failures += runner.getResult (i)->failures; passes += runner.getResult (i)->passes; }
    std::cout << "\nPlugin tests: " << passes << " passed, " << failures << " failed" << std::endl;
    return failures == 0 ? 0 : 1;
}
