// PHYSIKA - PluginEditor.h
// 1200 x 800 design canvas, scalable 50 % - 150 %. Layout:
//   header rail (presets, A/B, undo/redo, settings)
//   left: module rack | centre: measuring screen | right: parameters | far right: I/O strip
//   bottom: routing branches, feedback loop, global controls, modulation access
#pragma once

#include "ModuleRack.h"
#include "Visualizer.h"
#include "Panels.h"

class PhysikaEditor : public juce::AudioProcessorEditor,
                      public juce::DragAndDropContainer,
                      private juce::Timer
{
public:
    explicit PhysikaEditor (PhysikaProcessor&);
    ~PhysikaEditor() override;
    void paint (juce::Graphics&) override;
    void resized() override;

    static constexpr int kWidth = 1200, kHeight = 800;
    void setScale (float s);
    /** Test hook: selects a module as if its tile had been clicked. */
    void selectModule (int m);
    void setModulationVisible (bool v);

private:
    class Canvas : public juce::Component
    {
    public:
        explicit Canvas (PhysikaProcessor& p);
        void paint (juce::Graphics&) override;
        void resized() override;
        HeaderBar header;
        ModuleRack rack;
        Visualizer screen;
        ParameterPanel params;
        BottomPanel bottom;
        ModulationPanel modulation;
        IoStrip io;
    };

    void timerCallback() override;
    PhysikaProcessor& proc;
    PhysikaLookAndFeel lnf;
    Canvas canvas;
    juce::TooltipWindow tooltips { this, 600 };
    int ticks = 0;
    juce::ComponentBoundsConstrainer constrainer;
};
