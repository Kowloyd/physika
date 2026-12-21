// PHYSIKA - PluginProcessor.h
// JUCE AudioProcessor wrapper around the framework-independent PhysikaEngine.
// Responsibilities: parameter tree (built from ParamRegistry), lock-free parameter transfer to the
// engine, MIDI (learn + modulation CC), host transport, state/preset persistence, A/B and undo.
#pragma once

#include <JuceHeader.h>
#include "../dsp/PhysikaEngine.h"
#include "PresetManager.h"

class PhysikaProcessor : public juce::AudioProcessor,
                         private juce::Timer
{
public:
    PhysikaProcessor();
    ~PhysikaProcessor() override;

    //==============================================================================
    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout& layouts) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    using AudioProcessor::processBlock;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return "PHYSIKA"; }
    bool acceptsMidi() const override { return true; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 3.0; }

    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return presets.getCurrentPresetName(); }
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock& destData) override;
    void setStateInformation (const void* data, int sizeInBytes) override;

    //==============================================================================
    static constexpr int kStateVersion = 1;

    /** Full plugin state (parameters + MIDI map) as a ValueTree (used by presets and A/B). */
    juce::ValueTree captureState();
    void restoreState (const juce::ValueTree& state, bool asUndoableAction = true);
    /** Sets every parameter to its default value. */
    void resetToDefaults();

    // MIDI learn ------------------------------------------------------------------
    void startMidiLearn (int paramIndex) noexcept { learnTarget.store (paramIndex); }
    void cancelMidiLearn() noexcept { learnTarget.store (-1); }
    int  getMidiLearnTarget() const noexcept { return learnTarget.load(); }
    int  getMidiMappingFor (int paramIndex) const noexcept; // CC number or -1
    void clearMidiMapping (int paramIndex) noexcept;
    void clearAllMidiMappings() noexcept;

    // A/B comparison ----------------------------------------------------------------
    void switchAB();
    void copyCurrentToOther();
    bool isOnB() const noexcept { return abIsB; }

    //==============================================================================
    juce::UndoManager undoManager;
    juce::AudioProcessorValueTreeState apvts;
    physika::PhysikaEngine engine;
    PresetManager presets;

    juce::RangedAudioParameter* parameter (int registryIndex) const { return params[(size_t) registryIndex]; }

private:
    static juce::AudioProcessorValueTreeState::ParameterLayout createLayout();
    void timerCallback() override;
    void handleMidi (const juce::MidiBuffer& midi) noexcept;

    std::vector<juce::RangedAudioParameter*> params;
    std::vector<std::atomic<float>*> raw;

    juce::AudioBuffer<float> scratch; // preallocated stereo work buffer (mono buses)

    // MIDI: CC -> parameter map, written by the audio thread on learn, read by both threads
    std::array<std::atomic<int>, 128> ccMap;
    std::atomic<int> learnTarget { -1 };
    struct CCEvent { int param; float value; };
    juce::AbstractFifo ccFifo { 512 };
    std::array<CCEvent, 512> ccEvents {};
    std::array<std::atomic<float>, 128> lastCC;

    juce::ValueTree abOther;
    bool abIsB = false;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (PhysikaProcessor)
};
