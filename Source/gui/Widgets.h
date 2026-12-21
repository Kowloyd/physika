// PHYSIKA - Widgets.h : parameter-bound controls. Every widget is attached to a real parameter
// through JUCE attachments, so GUI, host automation, presets, undo and the DSP always agree.
#pragma once

#include "Theme.h"
#include "../plugin/PluginProcessor.h"

//==============================================================================
/** Rotary knob + silkscreen label + live value read-out + modulation ring + MIDI learn menu. */
class Knob : public juce::Component, public juce::SettableTooltipClient
{
public:
    Knob (PhysikaProcessor& p, int registryIndex, juce::String label = {}, bool showValue = true);
    ~Knob() override;
    void refresh();              // called by the editor timer: modulation ring, learn state, value
    int  index() const noexcept { return paramIndex; }
    void paint (juce::Graphics&) override;
    void resized() override;

private:
    struct KnobSlider : public juce::Slider
    {
        std::function<void()> onContextMenu;
        void mouseDown (const juce::MouseEvent& e) override
        {
            if (e.mods.isPopupMenu() && onContextMenu) onContextMenu();
            else juce::Slider::mouseDown (e);
        }
    };
    void showMenu();
    PhysikaProcessor& proc;
    const int paramIndex;
    juce::String label;
    bool showValue;
    KnobSlider slider;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> attachment;
    juce::String valueText;
    bool learning = false;
    int mappedCC = -1;
};

//==============================================================================
/** Segmented selector for a choice parameter (e.g. trajectory, material, oversampling). */
class ChoiceSelector : public juce::Component
{
public:
    ChoiceSelector (PhysikaProcessor& p, int registryIndex, juce::String label = {});
    void resized() override;
    void paint (juce::Graphics&) override;
private:
    void select (int i);
    juce::String label;
    juce::OwnedArray<juce::TextButton> buttons;
    std::unique_ptr<juce::ParameterAttachment> attachment;
    juce::RangedAudioParameter* param;
};

/** ComboBox bound to a choice parameter. */
class ChoiceBox : public juce::ComboBox
{
public:
    ChoiceBox (PhysikaProcessor& p, int registryIndex);
private:
    std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> attachment;
};

/** Toggle switch bound to a bool parameter. */
class Switch : public juce::ToggleButton
{
public:
    Switch (PhysikaProcessor& p, int registryIndex, juce::String text = {}, bool led = true);
private:
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> attachment;
};

/** Small square push button bound to a bool parameter (mute/solo style). */
class ParamButton : public juce::TextButton
{
public:
    ParamButton (PhysikaProcessor& p, int registryIndex, juce::String text);
private:
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> attachment;
};

//==============================================================================
/** Amber 7-segment display (preset number). */
class SegmentDisplay : public juce::Component
{
public:
    void setText (const juce::String& t) { if (t != text) { text = t; repaint(); } }
    void paint (juce::Graphics&) override;
private:
    juce::String text { "--" };
};

/** Vertical LED ladder meter with peak hold. */
class LedMeter : public juce::Component
{
public:
    explicit LedMeter (juce::String label) : label (std::move (label)) {}
    void setLevels (float peakL, float peakR);
    void paint (juce::Graphics&) override;
private:
    juce::String label;
    float levelDb[2] { -100, -100 }, holdDb[2] { -100, -100 };
    int holdTicks[2] {};
};
