#include "PresetManager.h"
#include "PluginProcessor.h"
#include "FactoryPresets.h"

using namespace physika;

PresetManager::PresetManager (PhysikaProcessor& p) : processor (p) {}

const juce::StringArray& PresetManager::categories()
{
    static const juce::StringArray c { "Acoustic Physics", "Motion", "Resonance", "Experimental", "Cinematic", "Sound Design",
                                       "Ambient", "Percussion", "Electronic", "Industrial", "Destruction", "Spatial Effects" };
    return c;
}

juce::File PresetManager::userPresetDirectory()
{
    return juce::File::getSpecialLocation (juce::File::userApplicationDataDirectory)
               .getChildFile ("PHYSIKA").getChildFile ("User Presets");
}

int PresetManager::getNumFactoryPresets() { return (int) factoryPresets().size(); }

juce::String PresetManager::sanitiseFileName (const juce::String& s)
{
    return juce::File::createLegalFileName (s.trim()).substring (0, 64);
}

void PresetManager::refresh()
{
    presets.clear();
    const auto& bank = factoryPresets();
    for (int i = 0; i < (int) bank.size(); ++i)
    {
        Preset p; p.name = juce::String (bank[(size_t) i].name); p.category = juce::String (bank[(size_t) i].category);
        p.isFactory = true; p.factoryIndex = i;
        presets.add (p);
    }
    juce::Array<Preset> user;
    for (const auto& f : userPresetDirectory().findChildFiles (juce::File::findFiles, true, "*.physika"))
    {
        if (auto xml = juce::XmlDocument::parse (f))
        {
            Preset p; p.file = f; p.isFactory = false;
            p.name = xml->getStringAttribute ("name", f.getFileNameWithoutExtension());
            p.category = xml->getStringAttribute ("category", f.getParentDirectory().getFileName());
            user.add (p);
        }
    }
    std::sort (user.begin(), user.end(), [] (const Preset& a, const Preset& b)
               { return a.category == b.category ? a.name.compareNatural (b.name) < 0 : a.category < b.category; });
    presets.addArray (user);
}

//==============================================================================
void PresetManager::applyFactoryPreset (int index)
{
    const auto& bank = factoryPresets();
    if (index < 0 || index >= (int) bank.size()) return;
    const auto& fp = bank[(size_t) index];
    const auto& reg = ParamRegistry::get();

    // build the target state: defaults + overrides + modulation routes
    std::vector<float> values ((size_t) reg.size());
    for (int i = 0; i < reg.size(); ++i) values[(size_t) i] = reg[i].defaultValue;
    for (const auto& kv : fp.values)
    {
        const int i = reg.indexOf (kv.first);
        jassert (i >= 0); // typo in the factory bank
        if (i >= 0) values[(size_t) i] = reg[i].snap (kv.second);
    }
    int slot = 0;
    for (const auto& m : fp.mods)
    {
        if (slot >= kNumModSlots) break;
        const int target = reg.indexOf (m.destinationId);
        const auto& dests = reg.modDestinations();
        int destIndex = 0;
        for (size_t k = 1; k < dests.size(); ++k) if (dests[k] == target) destIndex = (int) k;
        jassert (destIndex > 0);
        values[(size_t) reg.slot[slot].source] = (float) m.source;
        values[(size_t) reg.slot[slot].destination] = (float) destIndex;
        values[(size_t) reg.slot[slot].depth] = m.depth;
        ++slot;
    }

    processor.undoManager.beginNewTransaction ("Load preset");
    processor.clearAllMidiMappings();
    for (int i = 0; i < reg.size(); ++i)
    {
        auto* p = processor.parameter (i);
        p->beginChangeGesture();
        p->setValueNotifyingHost (p->convertTo0to1 (values[(size_t) i]));
        p->endChangeGesture();
    }
    processor.undoManager.beginNewTransaction();
    currentName = juce::String (fp.name);
}

std::unique_ptr<juce::XmlElement> PresetManager::createPresetXml (const juce::String& name, const juce::String& category) const
{
    auto xml = std::make_unique<juce::XmlElement> ("PhysikaPreset");
    xml->setAttribute ("format", kFormatVersion);
    xml->setAttribute ("stateVersion", PhysikaProcessor::kStateVersion);
    xml->setAttribute ("name", name);
    xml->setAttribute ("category", category);
    xml->setAttribute ("product", "PHYSIKA");
    auto state = processor.captureState();
    state.setProperty ("presetName", name, nullptr);
    if (auto s = state.createXml()) xml->addChildElement (s.release());
    return xml;
}

bool PresetManager::applyPresetXml (const juce::XmlElement& xml)
{
    if (! xml.hasTagName ("PhysikaPreset")) return false;
    if (xml.getIntAttribute ("format", 0) > kFormatVersion) return false; // written by a newer version
    if (auto* s = xml.getChildByName ("PHYSIKA_STATE"))
    {
        processor.restoreState (juce::ValueTree::fromXml (*s), true);
        currentName = xml.getStringAttribute ("name", "Untitled");
        return true;
    }
    return false;
}

bool PresetManager::loadPreset (int index)
{
    if (index < 0 || index >= presets.size()) return false;
    const auto& p = presets.getReference (index);
    bool ok = false;
    if (p.isFactory) { applyFactoryPreset (p.factoryIndex); ok = true; }
    else if (auto xml = juce::XmlDocument::parse (p.file)) ok = applyPresetXml (*xml);
    if (ok) currentIndex = index;
    return ok;
}

bool PresetManager::loadNext (int delta)
{
    if (presets.isEmpty()) return false;
    const int n = presets.size();
    const int next = ((currentIndex < 0 ? (delta > 0 ? -1 : 0) : currentIndex) + delta + n) % n;
    return loadPreset (next);
}

//==============================================================================
juce::String PresetManager::saveUserPreset (const juce::String& nameIn, const juce::String& categoryIn)
{
    const auto name = sanitiseFileName (nameIn);
    if (name.isEmpty()) return "Please enter a preset name.";
    const auto category = categories().contains (categoryIn) ? categoryIn : juce::String ("Sound Design");
    auto dir = userPresetDirectory().getChildFile (category);
    auto file = dir.getChildFile (name + ".physika");
    int userCount = 0;
    for (auto& p : presets) userCount += p.isFactory ? 0 : 1;
    if (! file.existsAsFile() && userCount >= kMaxUserPresets) return "The user bank is full (300 presets). Delete or overwrite one.";
    if (! dir.createDirectory()) return "Cannot create " + dir.getFullPathName();
    auto xml = createPresetXml (nameIn.trim(), category);
    if (! xml->writeTo (file)) return "Cannot write " + file.getFullPathName();
    currentName = nameIn.trim();
    refresh();
    for (int i = 0; i < presets.size(); ++i) if (presets[i].file == file) currentIndex = i;
    return {};
}

juce::String PresetManager::renameUserPreset (int index, const juce::String& newName)
{
    if (index < 0 || index >= presets.size() || presets[index].isFactory) return "Factory presets cannot be renamed.";
    auto p = presets[index];
    auto xml = juce::XmlDocument::parse (p.file);
    if (xml == nullptr) return "Cannot read preset.";
    const auto clean = sanitiseFileName (newName);
    if (clean.isEmpty()) return "Please enter a name.";
    auto target = p.file.getSiblingFile (clean + ".physika");
    if (target.existsAsFile() && target != p.file) return "A preset with this name already exists.";
    xml->setAttribute ("name", newName.trim());
    if (auto* s = xml->getChildByName ("PHYSIKA_STATE")) s->setAttribute ("presetName", newName.trim());
    if (! xml->writeTo (target)) return "Cannot write preset.";
    if (target != p.file) p.file.deleteFile();
    if (currentIndex == index) currentName = newName.trim();
    refresh();
    return {};
}

juce::String PresetManager::deleteUserPreset (int index)
{
    if (index < 0 || index >= presets.size() || presets[index].isFactory) return "Factory presets cannot be deleted.";
    if (! presets[index].file.deleteFile()) return "Cannot delete preset file.";
    if (currentIndex == index) currentIndex = -1;
    refresh();
    return {};
}

juce::String PresetManager::exportPreset (const juce::File& destination) const
{
    auto xml = createPresetXml (currentName, "Sound Design");
    return xml->writeTo (destination.withFileExtension ("physika")) ? juce::String() : "Cannot write " + destination.getFullPathName();
}

juce::String PresetManager::importPreset (const juce::File& source)
{
    auto xml = juce::XmlDocument::parse (source);
    if (xml == nullptr || ! xml->hasTagName ("PhysikaPreset")) return "Not a PHYSIKA preset.";
    if (xml->getIntAttribute ("format", 0) > kFormatVersion) return "This preset was made with a newer PHYSIKA version.";
    const auto category = categories().contains (xml->getStringAttribute ("category")) ? xml->getStringAttribute ("category") : juce::String ("Sound Design");
    auto dir = userPresetDirectory().getChildFile (category);
    dir.createDirectory();
    auto target = dir.getNonexistentChildFile (sanitiseFileName (xml->getStringAttribute ("name", source.getFileNameWithoutExtension())), ".physika", false);
    if (! source.copyFileTo (target)) return "Cannot copy preset.";
    refresh();
    for (int i = 0; i < presets.size(); ++i) if (presets[i].file == target) loadPreset (i);
    return {};
}
