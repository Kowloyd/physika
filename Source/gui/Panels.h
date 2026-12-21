// PHYSIKA - Panels.h : right parameter panel, bottom routing/global panel, modulation matrix
// overlay, header (presets, A/B, undo/redo, settings) and the I/O strip.
#pragma once

#include "Widgets.h"

//==============================================================================
class ParameterPanel : public juce::Component
{
public:
    explicit ParameterPanel (PhysikaProcessor& p);
    void setModule (int m);
    void refresh();
    void paint (juce::Graphics&) override;
    void resized() override;
private:
    PhysikaProcessor& proc;
    int module = -1;
    std::unique_ptr<Switch> onSwitch;
    std::unique_ptr<ChoiceSelector> lane;
    juce::OwnedArray<Knob> knobs;
    juce::OwnedArray<juce::Component> choices;
};

//==============================================================================
class BottomPanel : public juce::Component
{
public:
    explicit BottomPanel (PhysikaProcessor& p);
    std::function<void()> onModulationToggle;
    void setModulationOpen (bool open) { modButton.setToggleState (open, juce::dontSendNotification); }
    void refresh();
    void paint (juce::Graphics&) override;
    void resized() override;
private:
    PhysikaProcessor& proc;
    juce::OwnedArray<Knob> branchKnobs, loopKnobs, globalKnobs;
    juce::OwnedArray<ParamButton> branchButtons;
    std::unique_ptr<ChoiceBox> sumMode;
    juce::TextButton modButton { "MODULATION" };
};

//==============================================================================
class ModulationPanel : public juce::Component
{
public:
    explicit ModulationPanel (PhysikaProcessor& p);
    void refresh();
    void paint (juce::Graphics&) override;
    void paintOverChildren (juce::Graphics&) override;
    void resized() override;
private:
    void showSource (int s);
    PhysikaProcessor& proc;
    int source = 1;
    juce::OwnedArray<juce::TextButton> sourceButtons;
    juce::OwnedArray<Knob> sourceKnobs;
    juce::OwnedArray<juce::Component> sourceOthers;
    struct SlotRow { std::unique_ptr<ChoiceBox> src, dst; std::unique_ptr<juce::Slider> depth; std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> att; };
    std::vector<SlotRow> rows;
    juce::Rectangle<int> sourceArea, matrixArea;
};

//==============================================================================
class HeaderBar : public juce::Component
{
public:
    explicit HeaderBar (PhysikaProcessor& p);
    std::function<void (float)> onScale;
    void refresh();
    void paint (juce::Graphics&) override;
    void resized() override;
private:
    void showPresetMenu();
    void showSaveDialog();
    void showFileMenu();
    void showSettings();
    PhysikaProcessor& proc;
    SegmentDisplay number;
    juce::TextButton presetName, prev { "<" }, next { ">" }, save { "SAVE" }, file { "FILE" },
                     a { "A" }, b { "B" }, copy { "COPY" }, undo { "UNDO" }, redo { "REDO" }, settings { "SETUP" };
    std::unique_ptr<juce::AlertWindow> dialog;
    std::unique_ptr<juce::FileChooser> chooser;
};

//==============================================================================
class IoStrip : public juce::Component
{
public:
    explicit IoStrip (PhysikaProcessor& p);
    void refresh();
    void paint (juce::Graphics&) override;
    void resized() override;
private:
    PhysikaProcessor& proc;
    LedMeter inMeter { "IN" }, outMeter { "OUT" };
    Switch bypass;
    Knob inGain;
};
