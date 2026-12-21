#include "PluginEditor.h"

PhysikaEditor::Canvas::Canvas (PhysikaProcessor& p)
    : header (p), rack (p), screen (p), params (p), bottom (p), modulation (p), io (p)
{
    for (auto* c : std::initializer_list<juce::Component*> { &header, &rack, &screen, &params, &bottom, &io }) addAndMakeVisible (c);
    addChildComponent (modulation);
}

void PhysikaEditor::Canvas::paint (juce::Graphics& g)
{
    g.fillAll (theme::caseBg);
    // case rails between header and modules and at the bottom edge
    theme::drawRail (g, { 0.0f, 64.0f, (float) getWidth(), 6.0f });
    theme::drawRail (g, { 0.0f, (float) getHeight() - 6.0f, (float) getWidth(), 6.0f });
}

void PhysikaEditor::Canvas::resized()
{
    header.setBounds (0, 0, 1200, 64);
    rack.setBounds (8, 76, 208, 716);
    screen.setBounds (224, 76, 512, 516);
    params.setBounds (744, 76, 380, 516);
    modulation.setBounds (224, 76, 900, 516);
    bottom.setBounds (224, 600, 900, 192);
    io.setBounds (1132, 76, 60, 716);
}

//==============================================================================
PhysikaEditor::PhysikaEditor (PhysikaProcessor& p) : AudioProcessorEditor (p), proc (p), canvas (p)
{
    setLookAndFeel (&lnf);
    addAndMakeVisible (canvas);
    canvas.setBounds (0, 0, kWidth, kHeight);
    canvas.rack.onSelect = [this] (int m) { selectModule (m); };
    canvas.bottom.onModulationToggle = [this] { setModulationVisible (! canvas.modulation.isVisible()); };
    canvas.header.onScale = [this] (float s) { setScale (s); };

    constrainer.setFixedAspectRatio ((double) kWidth / kHeight);
    constrainer.setSizeLimits (kWidth / 2, kHeight / 2, kWidth * 3 / 2, kHeight * 3 / 2);
    setConstrainer (&constrainer);
    setResizable (true, true);
    setSize (kWidth, kHeight);
    selectModule (0);
    startTimerHz (30);
}

PhysikaEditor::~PhysikaEditor()
{
    stopTimer();
    setLookAndFeel (nullptr);
}

void PhysikaEditor::setScale (float s) { setSize (juce::roundToInt (kWidth * s), juce::roundToInt (kHeight * s)); }

void PhysikaEditor::selectModule (int m)
{
    canvas.rack.setSelected (m);
    canvas.screen.setModule (m);
    canvas.params.setModule (m);
    setModulationVisible (false);
}

void PhysikaEditor::setModulationVisible (bool v)
{
    canvas.modulation.setVisible (v);
    canvas.screen.setVisible (! v);
    canvas.params.setVisible (! v);
    canvas.bottom.setModulationOpen (v);
}

void PhysikaEditor::paint (juce::Graphics& g) { g.fillAll (theme::caseBg); }

void PhysikaEditor::resized()
{
    const float s = (float) getWidth() / (float) kWidth;
    canvas.setTransform (juce::AffineTransform::scale (s));
}

void PhysikaEditor::timerCallback()
{
    canvas.rack.refresh();
    if (canvas.screen.isVisible()) canvas.screen.tick();
    if (canvas.params.isVisible()) canvas.params.refresh();
    if (canvas.modulation.isVisible()) canvas.modulation.refresh();
    canvas.bottom.refresh();
    canvas.io.refresh();
    if (++ticks % 6 == 0)
    {
        canvas.header.refresh();
        // close an undo transaction when the user is not in the middle of a gesture
        if (! juce::Desktop::getInstance().getMainMouseSource().isDragging())
            proc.undoManager.beginNewTransaction();
    }
}
