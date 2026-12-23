#include "PluginProcessor.h"
#include "../gui/PluginEditor.h"

using namespace physika;

//==============================================================================
static juce::String num (float v, int decimals) { return decimals <= 0 ? juce::String (juce::roundToInt (v)) : juce::String (v, decimals); }

static juce::String formatValue (const ParamDef& d, float v)
{
    if (d.unit == "Hz")    return v >= 1000.0f ? num (v / 1000.0f, 2) + " kHz" : num (v, v < 10 ? 2 : (v < 100 ? 1 : 0)) + " Hz";
    if (d.unit == "ms")    return num (v, v < 10 ? 2 : 1) + " ms";
    if (d.unit == "dB")    return juce::String (v, 1) + " dB";
    if (d.unit == "%")     return juce::String (juce::roundToInt (v)) + " %";
    if (d.unit == "deg")   return juce::String (juce::roundToInt (v)) + juce::String::fromUTF8 ("\xc2\xb0");
    if (d.unit == "x")     return juce::String (v, 2) + "x";
    if (d.unit.empty())    return juce::String (v, 2);
    return num (v, v < 10 ? 2 : (v < 100 ? 1 : 0)) + " " + juce::String (d.unit);
}

juce::AudioProcessorValueTreeState::ParameterLayout PhysikaProcessor::createLayout()
{
    juce::AudioProcessorValueTreeState::ParameterLayout layout;
    const auto& reg = ParamRegistry::get();
    for (int i = 0; i < reg.size(); ++i)
    {
        const auto& d = reg[i];
        const juce::ParameterID pid { juce::String (d.id), 1 };
        switch (d.kind)
        {
            case ParamKind::Float:
            {
                juce::NormalisableRange<float> range (d.minValue, d.maxValue);
                if (d.centre > d.minValue && d.centre < d.maxValue) range.setSkewForCentre (d.centre);
                auto attrs = juce::AudioParameterFloatAttributes()
                                 .withLabel (juce::String (d.unit))
                                 .withStringFromValueFunction ([d] (float v, int) { return formatValue (d, v); });
                layout.add (std::make_unique<juce::AudioParameterFloat> (pid, juce::String (d.name), range, d.defaultValue, attrs));
                break;
            }
            case ParamKind::Choice:
            {
                juce::StringArray items;
                for (auto& c : d.choices) items.add (juce::String (c));
                layout.add (std::make_unique<juce::AudioParameterChoice> (pid, juce::String (d.name), items, (int) d.defaultValue));
                break;
            }
            case ParamKind::Bool:
                layout.add (std::make_unique<juce::AudioParameterBool> (pid, juce::String (d.name), d.defaultValue > 0.5f));
                break;
            case ParamKind::Int:
                layout.add (std::make_unique<juce::AudioParameterInt> (pid, juce::String (d.name), (int) d.minValue, (int) d.maxValue, (int) d.defaultValue));
                break;
        }
    }
    return layout;
}

PhysikaProcessor::PhysikaProcessor()
    : AudioProcessor (BusesProperties()
                          .withInput ("Input", juce::AudioChannelSet::stereo(), true)
                          .withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, &undoManager, "PHYSIKA_STATE", createLayout()),
      presets (*this)
{
    const auto& reg = ParamRegistry::get();
    for (int i = 0; i < reg.size(); ++i)
    {
        auto* p = apvts.getParameter (juce::String (reg[i].id));
        jassert (p != nullptr);
        params.push_back (p);
        raw.push_back (apvts.getRawParameterValue (juce::String (reg[i].id)));
    }
    for (auto& c : ccMap) c.store (-1);
    for (auto& c : lastCC) c.store (0.0f);
    setLatencySamples (engine.latencySamples());
    presets.refresh();
    startTimerHz (30);
}

PhysikaProcessor::~PhysikaProcessor() { stopTimer(); }

bool PhysikaProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    const auto in = layouts.getMainInputChannelSet(), out = layouts.getMainOutputChannelSet();
    const bool inOk  = in == juce::AudioChannelSet::mono() || in == juce::AudioChannelSet::stereo();
    const bool outOk = out == juce::AudioChannelSet::mono() || out == juce::AudioChannelSet::stereo();
    return inOk && outOk; // mono->mono, mono->stereo, stereo->stereo, stereo->mono
}

void PhysikaProcessor::prepareToPlay (double sampleRate, int samplesPerBlock)
{
    for (size_t i = 0; i < raw.size(); ++i) engine.setParameter ((int) i, raw[i]->load());
    engine.prepare (sampleRate, std::max (32, samplesPerBlock));
    scratch.setSize (2, std::max (32, samplesPerBlock), false, true, false);
    setLatencySamples (engine.latencySamples());
}

//==============================================================================
void PhysikaProcessor::handleMidi (const juce::MidiBuffer& midi) noexcept
{
    const auto& reg = ParamRegistry::get();
    const int modCC = (int) raw[(size_t) reg.ccNumber]->load();
    for (const auto meta : midi)
    {
        const auto msg = meta.getMessage();
        if (! msg.isController()) continue;
        const int cc = msg.getControllerNumber();
        const float v = (float) msg.getControllerValue() / 127.0f;
        lastCC[(size_t) cc].store (v);
        if (cc == modCC) engine.setModCCValue (v);

        const int learn = learnTarget.load();
        if (learn >= 0)
        {
            for (auto& m : ccMap) if (m.load() == learn) m.store (-1); // one CC per parameter
            ccMap[(size_t) cc].store (learn);
            learnTarget.store (-1);
        }
        const int target = ccMap[(size_t) cc].load();
        if (target >= 0)
        {
            int s1, n1, s2, n2;
            ccFifo.prepareToWrite (1, s1, n1, s2, n2);
            if (n1 > 0) { ccEvents[(size_t) s1] = { target, v }; ccFifo.finishedWrite (1); }
        }
    }
}

void PhysikaProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi)
{
    juce::ScopedNoDenormals noDenormals;
    handleMidi (midi);

    for (size_t i = 0; i < raw.size(); ++i) engine.setParameter ((int) i, raw[i]->load (std::memory_order_relaxed));

    TransportInfo t;
    if (auto* ph = getPlayHead())
        if (auto pos = ph->getPosition())
        {
            if (auto bpm = pos->getBpm()) t.bpm = *bpm;
            if (auto ppq = pos->getPpqPosition()) t.ppqPosition = *ppq;
            t.isPlaying = pos->getIsPlaying();
        }

    const int numIn = getTotalNumInputChannels(), numOut = getTotalNumOutputChannels();
    const int total = buffer.getNumSamples();
    for (int ch = numIn; ch < numOut; ++ch) buffer.clear (ch, 0, total);

    const int chunk = scratch.getNumSamples();
    for (int start = 0; start < total; start += chunk)
    {
        const int n = std::min (chunk, total - start);
        float* L = scratch.getWritePointer (0);
        float* R = scratch.getWritePointer (1);
        juce::FloatVectorOperations::copy (L, buffer.getReadPointer (0, start), n);
        juce::FloatVectorOperations::copy (R, buffer.getReadPointer (numIn > 1 ? 1 : 0, start), n); // mono -> both
        engine.process (L, R, n, t);
        t.ppqPosition += n / getSampleRate() * t.bpm / 60.0;
        if (numOut > 1)
        {
            buffer.copyFrom (0, start, L, n);
            buffer.copyFrom (1, start, R, n);
        }
        else
        {
            juce::FloatVectorOperations::copy (buffer.getWritePointer (0, start), L, n);
            juce::FloatVectorOperations::add (buffer.getWritePointer (0, start), R, n);
            juce::FloatVectorOperations::multiply (buffer.getWritePointer (0, start), 0.5f, n);
        }
    }
}

//==============================================================================
void PhysikaProcessor::timerCallback()
{
    // apply MIDI-learned CC values on the message thread (host-visible automation)
    int s1, n1, s2, n2;
    const int ready = ccFifo.getNumReady();
    if (ready <= 0) return;
    ccFifo.prepareToRead (ready, s1, n1, s2, n2);
    auto apply = [this] (const CCEvent& e)
    {
        if (auto* p = parameter (e.param)) p->setValueNotifyingHost (e.value);
    };
    for (int i = 0; i < n1; ++i) apply (ccEvents[(size_t) (s1 + i)]);
    for (int i = 0; i < n2; ++i) apply (ccEvents[(size_t) (s2 + i)]);
    ccFifo.finishedRead (n1 + n2);
}

int PhysikaProcessor::getMidiMappingFor (int paramIndex) const noexcept
{
    for (int cc = 0; cc < 128; ++cc) if (ccMap[(size_t) cc].load() == paramIndex) return cc;
    return -1;
}

void PhysikaProcessor::clearMidiMapping (int paramIndex) noexcept
{
    for (auto& m : ccMap) if (m.load() == paramIndex) m.store (-1);
}

void PhysikaProcessor::clearAllMidiMappings() noexcept
{
    for (auto& m : ccMap) m.store (-1);
}

//==============================================================================
juce::ValueTree PhysikaProcessor::captureState()
{
    auto state = apvts.copyState();
    state.setProperty ("stateVersion", kStateVersion, nullptr);
    state.setProperty ("presetName", presets.getCurrentPresetName(), nullptr);
    juce::ValueTree map ("MidiMap");
    const auto& reg = ParamRegistry::get();
    for (int cc = 0; cc < 128; ++cc)
    {
        const int p = ccMap[(size_t) cc].load();
        if (p >= 0 && p < reg.size())
        {
            juce::ValueTree e ("Map");
            e.setProperty ("cc", cc, nullptr);
            e.setProperty ("param", juce::String (reg[p].id), nullptr);
            map.appendChild (e, nullptr);
        }
    }
    auto old = state.getChildWithName ("MidiMap");
    if (old.isValid()) state.removeChild (old, nullptr);
    state.appendChild (map, nullptr);
    return state;
}

void PhysikaProcessor::restoreState (const juce::ValueTree& stateIn, bool undoable)
{
    if (! stateIn.isValid() || ! stateIn.hasType (apvts.state.getType())) return;
    auto state = stateIn.createCopy();

    // MIDI map (stored by parameter ID so it survives registry changes)
    clearAllMidiMappings();
    const auto& reg = ParamRegistry::get();
    auto map = state.getChildWithName ("MidiMap");
    for (int i = 0; i < map.getNumChildren(); ++i)
    {
        const auto e = map.getChild (i);
        const int cc = (int) e.getProperty ("cc", -1);
        const int p = reg.indexOf (e.getProperty ("param").toString().toStdString());
        if (cc >= 0 && cc < 128 && p >= 0) ccMap[(size_t) cc].store (p);
    }
    if (state.hasProperty ("presetName")) presets.setCurrentName (state.getProperty ("presetName").toString());

    // Parameters missing from older states fall back to their defaults; unknown ones are ignored.
    if (undoable) undoManager.beginNewTransaction ("Load state");
    for (int i = 0; i < reg.size(); ++i)
    {
        const juce::String id (reg[i].id);
        float plain = reg[i].defaultValue;
        for (int c = 0; c < state.getNumChildren(); ++c)
        {
            const auto child = state.getChild (c);
            if (child.hasType ("PARAM") && child.getProperty ("id").toString() == id) { plain = (float) child.getProperty ("value"); break; }
        }
        auto* p = params[(size_t) i];
        p->beginChangeGesture();
        p->setValueNotifyingHost (p->convertTo0to1 (plain));
        p->endChangeGesture();
    }
    if (undoable) undoManager.beginNewTransaction();
}

void PhysikaProcessor::resetToDefaults()
{
    for (auto* p : params)
    {
        p->beginChangeGesture();
        p->setValueNotifyingHost (p->getDefaultValue());
        p->endChangeGesture();
    }
}

void PhysikaProcessor::getStateInformation (juce::MemoryBlock& destData)
{
    auto state = captureState();
    // the other A/B slot is saved with the session
    juce::ValueTree ab ("ABCompare");
    ab.setProperty ("isB", abIsB, nullptr);
    if (abOther.isValid()) ab.appendChild (abOther.createCopy(), nullptr);
    state.appendChild (ab, nullptr);
    if (auto xml = state.createXml()) copyXmlToBinary (*xml, destData);
}

void PhysikaProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    if (auto xml = getXmlFromBinary (data, sizeInBytes))
    {
        auto state = juce::ValueTree::fromXml (*xml);
        auto ab = state.getChildWithName ("ABCompare");
        if (ab.isValid())
        {
            abIsB = (bool) ab.getProperty ("isB", false);
            abOther = ab.getNumChildren() > 0 ? ab.getChild (0).createCopy() : juce::ValueTree();
            state.removeChild (ab, nullptr);
        }
        restoreState (state, false);
    }
}

//==============================================================================
void PhysikaProcessor::switchAB()
{
    auto current = captureState();
    if (abOther.isValid()) restoreState (abOther, true);
    abOther = current;
    abIsB = ! abIsB;
}

void PhysikaProcessor::copyCurrentToOther()
{
    abOther = captureState();
}

juce::AudioProcessorEditor* PhysikaProcessor::createEditor() { return new PhysikaEditor (*this); }

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new PhysikaProcessor(); }
