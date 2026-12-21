// PHYSIKA - PresetManager.h
// Factory bank (compiled in) + user presets on disk, versioned XML format:
//   <PhysikaPreset format="1" stateVersion="1" name=".." category=".." author="..">
//     <PHYSIKA_STATE ...parameters...> <MidiMap .../> </PHYSIKA_STATE>
//   </PhysikaPreset>
// A preset stores the complete state: every module parameter, routing (lanes/order/branches),
// modulation sources and matrix, global controls and MIDI-learn assignments.
#pragma once

#include <JuceHeader.h>

class PhysikaProcessor;

class PresetManager
{
public:
    static constexpr int kMaxUserPresets = 300;
    static constexpr int kFormatVersion = 1;

    struct Preset
    {
        juce::String name, category;
        bool isFactory = false;
        int factoryIndex = -1;
        juce::File file;
    };

    explicit PresetManager (PhysikaProcessor& p);

    static const juce::StringArray& categories();
    static juce::File userPresetDirectory();

    /** Rescans the user folder. Factory presets come first, then user presets (by category, name). */
    void refresh();
    const juce::Array<Preset>& getPresets() const noexcept { return presets; }

    bool loadPreset (int index);
    bool loadNext (int delta);
    juce::String getCurrentPresetName() const { return currentName; }
    int getCurrentIndex() const noexcept { return currentIndex; }

    /** Saves (or overwrites) a user preset. Returns an error message or empty string. */
    juce::String saveUserPreset (const juce::String& name, const juce::String& category);
    juce::String renameUserPreset (int index, const juce::String& newName);
    juce::String deleteUserPreset (int index);
    juce::String exportPreset (const juce::File& destination) const;
    juce::String importPreset (const juce::File& source);

    /** Builds the XML for the current state (used by save and export). */
    std::unique_ptr<juce::XmlElement> createPresetXml (const juce::String& name, const juce::String& category) const;
    bool applyPresetXml (const juce::XmlElement& xml);

    /** Applies factory preset n to the processor (also used by the tests). */
    void applyFactoryPreset (int factoryIndex);
    static int getNumFactoryPresets();

    void setCurrentName (const juce::String& n) { currentName = n; }

private:
    static juce::String sanitiseFileName (const juce::String& s);
    PhysikaProcessor& processor;
    juce::Array<Preset> presets;
    juce::String currentName { "Init" };
    int currentIndex = -1;
};
