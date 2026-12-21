#include "Panels.h"
#include "../plugin/PresetManager.h"

using namespace physika;

namespace
{
    /** ComboBox with a silkscreen label above it. */
    class LabelledBox : public juce::Component
    {
    public:
        LabelledBox (PhysikaProcessor& p, int idx, juce::String lbl) : box (p, idx), label (std::move (lbl)) { addAndMakeVisible (box); }
        void resized() override { box.setBounds (getLocalBounds().withTrimmedTop (14)); }
        void paint (juce::Graphics& g) override
        {
            g.setColour (theme::print); g.setFont (theme::font (10.5f, true));
            g.drawText (label.toUpperCase(), getLocalBounds().removeFromTop (14), juce::Justification::centredLeft);
        }
        ChoiceBox box;
        juce::String label;
    };

    juce::String shortLabel (const ParamDef& d)
    {
        juce::String n (d.name);
        for (auto prefix : { "LFO 1 ", "LFO 2 ", "LFO 3 ", "LFO 4 ", "Env 1 ", "Env 2 ", "Random 1 ", "Random 2 ", "Step Seq ", "Mod CC ", "Branch A ", "Branch B ", "Branch C ", "Branch D " })
            if (n.startsWith (prefix)) return n.fromFirstOccurrenceOf (prefix, false, false);
        return n;
    }
}

//==============================================================================
ParameterPanel::ParameterPanel (PhysikaProcessor& p) : proc (p) { setModule (0); }

void ParameterPanel::setModule (int m)
{
    if (m == module) return;
    module = m;
    knobs.clear(); choices.clear(); onSwitch.reset(); lane.reset();
    const auto& reg = ParamRegistry::get();
    const auto& mi = reg.module (m);
    onSwitch = std::make_unique<Switch> (proc, mi.enabledParam, "MODULE ON");
    addAndMakeVisible (*onSwitch);
    lane = std::make_unique<ChoiceSelector> (proc, mi.laneParam, "Routing lane");
    addAndMakeVisible (*lane);
    for (int i = 0; i < mi.numParams; ++i)
    {
        const int gi = mi.firstParam + i;
        const auto& d = reg[gi];
        if (d.kind == ParamKind::Float) addAndMakeVisible (knobs.add (new Knob (proc, gi)));
        else if (d.choices.size() <= 5) addAndMakeVisible (choices.add (new ChoiceSelector (proc, gi)));
        else addAndMakeVisible (choices.add (new LabelledBox (proc, gi, juce::String (d.name))));
    }
    resized();
    repaint();
}

void ParameterPanel::refresh() { for (auto* k : knobs) k->refresh(); }

void ParameterPanel::paint (juce::Graphics& g)
{
    const auto& mi = ParamRegistry::get().module (module);
    theme::drawPanel (g, getLocalBounds().toFloat(), mi.shortName + "  -  PARAMETERS");
}

void ParameterPanel::resized()
{
    auto r = getLocalBounds().reduced (16, 0);
    r.removeFromTop (30);
    r.removeFromBottom (18);
    auto top = r.removeFromTop (40);
    if (onSwitch) onSwitch->setBounds (top.removeFromLeft (110).withSizeKeepingCentre (110, 28));
    top.removeFromLeft (8);
    if (lane) lane->setBounds (top);
    r.removeFromTop (6);
    for (auto* c : choices) { c->setBounds (r.removeFromTop (40)); r.removeFromTop (6); }
    const int cols = 3;
    const int rows = (knobs.size() + cols - 1) / cols;
    if (rows == 0) return;
    const int h = r.getHeight() / rows, w = r.getWidth() / cols;
    for (int i = 0; i < knobs.size(); ++i)
        knobs[i]->setBounds (r.getX() + (i % cols) * w, r.getY() + (i / cols) * h, w, juce::jmin (h, 118));
}

//==============================================================================
BottomPanel::BottomPanel (PhysikaProcessor& p) : proc (p)
{
    const auto& reg = ParamRegistry::get();
    for (int b = 0; b < kNumBranches; ++b)
    {
        addAndMakeVisible (branchKnobs.add (new Knob (proc, reg.branch[b].gain, "Gain")));
        addAndMakeVisible (branchKnobs.add (new Knob (proc, reg.branch[b].pan, "Pan")));
        addAndMakeVisible (branchKnobs.add (new Knob (proc, reg.branch[b].mix, "Mix")));
        addAndMakeVisible (branchButtons.add (new ParamButton (proc, reg.branch[b].mute, "M")));
        addAndMakeVisible (branchButtons.add (new ParamButton (proc, reg.branch[b].solo, "S")));
    }
    for (int id : { reg.loopFeedback, reg.loopTime, reg.loopTone })
        addAndMakeVisible (loopKnobs.add (new Knob (proc, id, shortLabel (reg[id]).replace ("Loop ", ""))));
    addAndMakeVisible (globalKnobs.add (new Knob (proc, reg.dryWet, "Dry/Wet")));
    addAndMakeVisible (globalKnobs.add (new Knob (proc, reg.masterMix, "Master Mix")));
    addAndMakeVisible (globalKnobs.add (new Knob (proc, reg.width, "Width")));
    addAndMakeVisible (globalKnobs.add (new Knob (proc, reg.outputGain, "Output")));
    sumMode = std::make_unique<ChoiceBox> (proc, reg.sumMode);
    addAndMakeVisible (*sumMode);
    modButton.setClickingTogglesState (false);
    modButton.onClick = [this] { if (onModulationToggle) onModulationToggle(); };
    addAndMakeVisible (modButton);
}

void BottomPanel::refresh()
{
    for (auto* k : branchKnobs) k->refresh();
    for (auto* k : loopKnobs) k->refresh();
    for (auto* k : globalKnobs) k->refresh();
    repaint (0, 0, getWidth(), 40);
}

void BottomPanel::paint (juce::Graphics& g)
{
    theme::drawPanel (g, getLocalBounds().toFloat(), "ROUTING  /  FEEDBACK LOOP  /  GLOBAL");
    g.setFont (theme::font (10.5f, true));
    // section headers + branch activity (does the branch carry modules?)
    const auto& reg = ParamRegistry::get();
    for (int b = 0; b < kNumBranches; ++b)
    {
        auto* k = branchKnobs[b * 3];
        int count = 0;
        for (int m = 0; m < kNumModules; ++m) count += proc.engine.laneOf (m) == LaneA + b ? 1 : 0;
        const auto col = theme::laneColour (LaneA + b);
        g.setColour (col);
        g.drawText ("BRANCH " + juce::String::charToString ((juce::juce_wchar) ('A' + b)) + (count ? "  (" + juce::String (count) + ")" : "  empty"),
                    k->getX(), 28, 140, 14, juce::Justification::centredLeft);
        g.fillRect (k->getX(), 43, 98, 2);
    }
    g.setColour (theme::print);
    g.drawText ("FEEDBACK LOOP", loopKnobs[0]->getX(), 28, 140, 14, juce::Justification::centredLeft);
    g.drawText ("GLOBAL", globalKnobs[0]->getX(), 28, 140, 14, juce::Justification::centredLeft);
    g.drawText ("PARALLEL SUM", sumMode->getX(), sumMode->getY() - 15, 120, 14, juce::Justification::centredLeft);
    g.setColour (theme::copperDim);
    for (auto* k : { loopKnobs[0], globalKnobs[0] }) g.drawVerticalLine (k->getX() - 8, 30, (float) getHeight() - 16);
    (void) reg;
}

void BottomPanel::resized()
{
    auto r = getLocalBounds().reduced (16, 0);
    r.removeFromTop (46);
    r.removeFromBottom (14);
    auto left = r.removeFromLeft (92);
    modButton.setBounds (left.removeFromTop (44).reduced (0, 4));
    left.removeFromTop (24);
    sumMode->setBounds (left.removeFromTop (24));
    r.removeFromLeft (10);
    for (int b = 0; b < kNumBranches; ++b)
    {
        auto strip = r.removeFromLeft (100);
        r.removeFromLeft (4);
        auto buttons = strip.removeFromBottom (22);
        for (int k = 0; k < 3; ++k) branchKnobs[b * 3 + k]->setBounds (strip.removeFromLeft (33));
        branchButtons[b * 2]->setBounds (buttons.removeFromLeft (50).reduced (2, 0));
        branchButtons[b * 2 + 1]->setBounds (buttons.removeFromLeft (50).reduced (2, 0));
    }
    r.removeFromLeft (12);
    for (auto* k : loopKnobs) k->setBounds (r.removeFromLeft (44));
    r.removeFromLeft (14);
    const int gw = r.getWidth() / globalKnobs.size();
    for (auto* k : globalKnobs) k->setBounds (r.removeFromLeft (gw));
}

//==============================================================================
ModulationPanel::ModulationPanel (PhysikaProcessor& p) : proc (p)
{
    const auto& reg = ParamRegistry::get();
    for (int s = 1; s < kNumModSources; ++s)
    {
        auto* b = sourceButtons.add (new juce::TextButton (juce::String (reg.modSourceNames()[(size_t) s]).toUpperCase()));
        b->onClick = [this, s] { showSource (s); };
        addAndMakeVisible (b);
    }
    rows.resize (kNumModSlots);
    for (int k = 0; k < kNumModSlots; ++k)
    {
        auto& row = rows[(size_t) k];
        row.src = std::make_unique<ChoiceBox> (proc, reg.slot[k].source);
        row.dst = std::make_unique<ChoiceBox> (proc, reg.slot[k].destination);
        row.depth = std::make_unique<juce::Slider> (juce::Slider::LinearHorizontal, juce::Slider::TextBoxRight);
        row.depth->setTextBoxStyle (juce::Slider::TextBoxRight, false, 44, 18);
        row.depth->setColour (juce::Slider::textBoxTextColourId, theme::amber);
        row.depth->setColour (juce::Slider::textBoxOutlineColourId, juce::Colours::transparentBlack);
        row.depth->setDoubleClickReturnValue (true, 0.0);
        row.att = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (proc.apvts, juce::String (reg[reg.slot[k].depth].id), *row.depth);
        row.depth->getProperties().set ("paramIndex", reg.slot[k].depth);
        addAndMakeVisible (*row.src); addAndMakeVisible (*row.dst); addAndMakeVisible (*row.depth);
    }
    showSource (1);
}

void ModulationPanel::showSource (int s)
{
    source = s;
    sourceKnobs.clear(); sourceOthers.clear();
    const auto& reg = ParamRegistry::get();
    for (int i = 0; i < sourceButtons.size(); ++i) sourceButtons[i]->setToggleState (i + 1 == s, juce::dontSendNotification);
    auto knob = [&] (int id) { addAndMakeVisible (sourceKnobs.add (new Knob (proc, id, shortLabel (reg[id])))); };
    auto other = [&] (juce::Component* c) { addAndMakeVisible (sourceOthers.add (c)); };
    if (s >= SrcLfo1 && s <= SrcLfo4)
    {
        const auto& l = reg.lfo[s - SrcLfo1];
        knob (l.rate); knob (l.phase); knob (l.smooth);
        other (new LabelledBox (proc, l.wave, "Wave")); other (new LabelledBox (proc, l.division, "Sync division"));
        other (new Switch (proc, l.sync, "TEMPO SYNC")); other (new ChoiceSelector (proc, l.polarity, "Polarity"));
    }
    else if (s == SrcEnv1 || s == SrcEnv2)
    {
        const auto& e = reg.env[s - SrcEnv1];
        knob (e.attack); knob (e.release); knob (e.gain);
        other (new ChoiceSelector (proc, e.source, "Follows"));
    }
    else if (s == SrcRnd1 || s == SrcRnd2)
    {
        const auto& r = reg.rnd[s - SrcRnd1];
        knob (r.rate); knob (r.smooth);
        other (new LabelledBox (proc, r.division, "Sync division")); other (new Switch (proc, r.sync, "TEMPO SYNC"));
    }
    else if (s == SrcSeq)
    {
        for (int i = 0; i < kSeqSteps; ++i) knob (reg.seq.step[i]);
        knob (reg.seq.rate); knob (reg.seq.smooth); knob (reg.seq.length);
        other (new LabelledBox (proc, reg.seq.division, "Sync division")); other (new Switch (proc, reg.seq.sync, "TEMPO SYNC"));
        other (new ChoiceSelector (proc, reg.seq.polarity, "Polarity"));
    }
    else
    {
        knob (reg.ccNumber); knob (reg.ccSmooth);
    }
    resized();
    repaint();
}

void ModulationPanel::refresh()
{
    for (auto* k : sourceKnobs) k->refresh();
    repaint (sourceArea.withHeight (90));
}

void ModulationPanel::paintOverChildren (juce::Graphics& g)
{
    // live source LEDs on the source buttons
    for (int i = 0; i < sourceButtons.size(); ++i)
    {
        auto* b = sourceButtons[i];
        const float v = proc.engine.sourceValue (i + 1);
        theme::drawLed (g, { (float) b->getRight() - 8.0f, (float) b->getY() + 7.0f }, 2.6f, theme::amber, std::abs (v));
    }
}

void ModulationPanel::paint (juce::Graphics& g)
{
    theme::drawPanel (g, getLocalBounds().toFloat(), "MODULATION  -  SOURCES  /  MATRIX (16 SLOTS)");
    auto bar = juce::Rectangle<float> ((float) sourceArea.getX(), (float) sourceArea.getY() + 64, (float) sourceArea.getWidth(), 10);
    g.setColour (juce::Colour (0xff070708)); g.fillRoundedRectangle (bar, 2.0f);
    const float v = juce::jlimit (-1.0f, 1.0f, proc.engine.sourceValue (source));
    g.setColour (theme::amber);
    const float mid = bar.getCentreX();
    g.fillRoundedRectangle (juce::Rectangle<float> (juce::jmin (mid, mid + v * bar.getWidth() * 0.5f), bar.getY(), std::abs (v) * bar.getWidth() * 0.5f, bar.getHeight()), 2.0f);
    g.setColour (theme::print); g.setFont (theme::font (10.5f, true));
    g.drawText ("SOURCE OUTPUT  " + juce::String (v, 2), bar.translated (0, -14).withHeight (14).toNearestInt(), juce::Justification::centredLeft);
    g.drawText ("SLOT   SOURCE                 DESTINATION                                     DEPTH", matrixArea.getX(), matrixArea.getY() - 16, matrixArea.getWidth(), 14, juce::Justification::centredLeft);
    g.setFont (theme::mono (10.0f));
    for (int k = 0; k < kNumModSlots; ++k)
    {
        auto* src = rows[(size_t) k].src.get();
        g.setColour (src->getSelectedId() > 1 ? theme::amber : theme::printDim);
        g.drawText (juce::String (k + 1).paddedLeft ('0', 2), matrixArea.getX(), src->getY(), 24, src->getHeight(), juce::Justification::centredLeft);
    }
    g.setColour (theme::copperDim);
    g.drawVerticalLine (matrixArea.getX() - 14, 30, (float) getHeight() - 16);
}

void ModulationPanel::resized()
{
    auto r = getLocalBounds().reduced (16, 0);
    r.removeFromTop (32);
    r.removeFromBottom (16);
    sourceArea = r.removeFromLeft (330);
    r.removeFromLeft (28);
    matrixArea = r.withTrimmedTop (16);
    auto s = sourceArea;
    auto buttons = s.removeFromTop (52);
    const int bw = buttons.getWidth() / 5;
    for (int i = 0; i < sourceButtons.size(); ++i)
        sourceButtons[i]->setBounds (buttons.getX() + (i % 5) * bw, buttons.getY() + (i / 5) * 26, bw - 3, 23);
    s.removeFromTop (34);
    if (source == SrcSeq)
    {
        auto steps = s.removeFromTop (88);
        const int w = steps.getWidth() / kSeqSteps;
        for (int i = 0; i < kSeqSteps; ++i) sourceKnobs[i]->setBounds (steps.getX() + i * w, steps.getY(), w, 88);
        s.removeFromTop (6);
        auto rowK = s.removeFromTop (88);
        for (int i = kSeqSteps; i < sourceKnobs.size(); ++i) sourceKnobs[i]->setBounds (rowK.removeFromLeft (rowK.getWidth() / (sourceKnobs.size() - i)));
    }
    else
    {
        auto rowK = s.removeFromTop (96);
        const int n = sourceKnobs.size();
        for (int i = 0; i < n; ++i) sourceKnobs[i]->setBounds (rowK.removeFromLeft (rowK.getWidth() / (n - i)));
    }
    s.removeFromTop (10);
    for (auto* c : sourceOthers) { c->setBounds (s.removeFromTop (40)); s.removeFromTop (6); }

    const int rh = juce::jmin (26, matrixArea.getHeight() / kNumModSlots);
    auto m = matrixArea;
    for (int k = 0; k < kNumModSlots; ++k)
    {
        auto row = m.removeFromTop (rh).reduced (0, 2);
        row.removeFromLeft (28);
        rows[(size_t) k].src->setBounds (row.removeFromLeft (96));
        row.removeFromLeft (6);
        rows[(size_t) k].dst->setBounds (row.removeFromLeft (220));
        row.removeFromLeft (8);
        rows[(size_t) k].depth->setBounds (row);
    }
}

//==============================================================================
HeaderBar::HeaderBar (PhysikaProcessor& p) : proc (p)
{
    addAndMakeVisible (number);
    for (auto* btn : { &presetName, &prev, &next, &save, &file, &a, &b, &copy, &undo, &redo, &settings }) addAndMakeVisible (btn);
    presetName.onClick = [this] { showPresetMenu(); };
    prev.onClick = [this] { proc.presets.loadNext (-1); };
    next.onClick = [this] { proc.presets.loadNext (1); };
    save.onClick = [this] { showSaveDialog(); };
    file.onClick = [this] { showFileMenu(); };
    a.onClick = [this] { if (proc.isOnB()) proc.switchAB(); };
    b.onClick = [this] { if (! proc.isOnB()) proc.switchAB(); };
    copy.onClick = [this] { proc.copyCurrentToOther(); };
    undo.onClick = [this] { proc.undoManager.undo(); };
    redo.onClick = [this] { proc.undoManager.redo(); };
    settings.onClick = [this] { showSettings(); };
    copy.setTooltip ("Copy the current settings into the other A/B slot");
    refresh();
}

void HeaderBar::refresh()
{
    const int idx = proc.presets.getCurrentIndex();
    number.setText (idx >= 0 ? juce::String (idx + 1).paddedLeft ('0', 3).getLastCharacters (3) : juce::String ("---"));
    presetName.setButtonText (proc.presets.getCurrentPresetName());
    a.setToggleState (! proc.isOnB(), juce::dontSendNotification);
    b.setToggleState (proc.isOnB(), juce::dontSendNotification);
    undo.setEnabled (proc.undoManager.canUndo());
    redo.setEnabled (proc.undoManager.canRedo());
}

void HeaderBar::paint (juce::Graphics& g)
{
    theme::drawRail (g, getLocalBounds().toFloat());
    auto logo = juce::Rectangle<float> (16, 8, 210, (float) getHeight() - 16);
    g.setColour (juce::Colour (0xff121314));
    g.fillRoundedRectangle (logo, 3.0f);
    g.setColour (theme::print);
    g.setFont (theme::font (24.0f, true));
    g.drawText ("PHYSIKA", logo.withTrimmedLeft (12).withTrimmedTop (2), juce::Justification::centredLeft);
    // signature: a steepening wave in copper
    juce::Path w;
    for (int i = 0; i <= 60; ++i)
    {
        const float ph = juce::MathConstants<float>::twoPi * i / 60.0f;
        float y = std::sin (ph); for (int it = 0; it < 6; ++it) y = std::sin (ph + 0.7f * y);
        const float x = logo.getRight() - 70 + i;
        if (i == 0) w.startNewSubPath (x, logo.getCentreY() - y * 10); else w.lineTo (x, logo.getCentreY() - y * 10);
    }
    g.setColour (theme::copper); g.strokePath (w, juce::PathStrokeType (1.8f));
    g.setColour (theme::printDim); g.setFont (theme::font (8.5f, true));
    g.drawText ("ADVANCED ACOUSTIC PHENOMENA PROCESSOR", logo.withTrimmedLeft (12).withTrimmedBottom (3), juce::Justification::bottomLeft);
    // A/B LEDs
    theme::drawLed (g, { (float) a.getX() + 6, (float) a.getY() - 4 }, 2.5f, theme::amber, a.getToggleState() ? 1.0f : 0.0f);
    theme::drawLed (g, { (float) b.getX() + 6, (float) b.getY() - 4 }, 2.5f, theme::amber, b.getToggleState() ? 1.0f : 0.0f);
}

void HeaderBar::resized()
{
    auto r = getLocalBounds().reduced (0, 14);
    r.removeFromLeft (240);
    number.setBounds (r.removeFromLeft (60));
    r.removeFromLeft (8);
    prev.setBounds (r.removeFromLeft (26)); r.removeFromLeft (3);
    presetName.setBounds (r.removeFromLeft (280)); r.removeFromLeft (3);
    next.setBounds (r.removeFromLeft (26)); r.removeFromLeft (10);
    save.setBounds (r.removeFromLeft (56)); r.removeFromLeft (4);
    file.setBounds (r.removeFromLeft (52)); r.removeFromLeft (18);
    a.setBounds (r.removeFromLeft (32)); r.removeFromLeft (4);
    b.setBounds (r.removeFromLeft (32)); r.removeFromLeft (4);
    copy.setBounds (r.removeFromLeft (52)); r.removeFromLeft (18);
    undo.setBounds (r.removeFromLeft (56)); r.removeFromLeft (4);
    redo.setBounds (r.removeFromLeft (56)); r.removeFromLeft (18);
    settings.setBounds (r.removeFromLeft (62));
}

void HeaderBar::showPresetMenu()
{
    juce::PopupMenu menu;
    const auto& list = proc.presets.getPresets();
    juce::PopupMenu factory, user;
    for (const auto& cat : PresetManager::categories())
    {
        juce::PopupMenu f, u;
        for (int i = 0; i < list.size(); ++i)
            if (list[i].category == cat)
                (list[i].isFactory ? f : u).addItem (i + 1, list[i].name, true, i == proc.presets.getCurrentIndex());
        if (f.getNumItems() > 0) factory.addSubMenu (cat, f);
        if (u.getNumItems() > 0) user.addSubMenu (cat, u);
    }
    menu.addSubMenu ("Factory", factory);
    menu.addSubMenu ("User", user, user.getNumItems() > 0);
    menu.addSeparator();
    menu.addItem (-1, "Init (all defaults)");
    menu.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (&presetName), [this] (int r)
    {
        if (r > 0) proc.presets.loadPreset (r - 1);
        else if (r == -1) { proc.resetToDefaults(); proc.presets.setCurrentName ("Init"); }
    });
}

void HeaderBar::showSaveDialog()
{
    dialog = std::make_unique<juce::AlertWindow> ("Save preset", "Saves the complete state: modules, routing, modulation and MIDI mappings.", juce::MessageBoxIconType::NoIcon);
    dialog->addTextEditor ("name", proc.presets.getCurrentPresetName(), "Name:");
    dialog->addComboBox ("category", PresetManager::categories(), "Category:");
    dialog->addButton ("Save", 1, juce::KeyPress (juce::KeyPress::returnKey));
    dialog->addButton ("Cancel", 0, juce::KeyPress (juce::KeyPress::escapeKey));
    dialog->enterModalState (true, juce::ModalCallbackFunction::create ([this] (int result)
    {
        if (result == 1 && dialog != nullptr)
        {
            const auto err = proc.presets.saveUserPreset (dialog->getTextEditorContents ("name"), dialog->getComboBoxComponent ("category")->getText());
            if (err.isNotEmpty()) juce::AlertWindow::showMessageBoxAsync (juce::MessageBoxIconType::WarningIcon, "PHYSIKA", err);
        }
        dialog.reset();
    }), false);
}

void HeaderBar::showFileMenu()
{
    const int idx = proc.presets.getCurrentIndex();
    const bool isUser = idx >= 0 && ! proc.presets.getPresets()[idx].isFactory;
    juce::PopupMenu m;
    m.addItem (1, "Rename current user preset...", isUser);
    m.addItem (2, "Delete current user preset", isUser);
    m.addSeparator();
    m.addItem (3, "Export preset...");
    m.addItem (4, "Import preset...");
    m.addItem (5, "Rescan user folder");
    m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (&file), [this, idx] (int r)
    {
        if (r == 1)
        {
            dialog = std::make_unique<juce::AlertWindow> ("Rename preset", juce::String(), juce::MessageBoxIconType::NoIcon);
            dialog->addTextEditor ("name", proc.presets.getCurrentPresetName(), "New name:");
            dialog->addButton ("Rename", 1); dialog->addButton ("Cancel", 0);
            dialog->enterModalState (true, juce::ModalCallbackFunction::create ([this, idx] (int res)
            {
                if (res == 1 && dialog) { auto e = proc.presets.renameUserPreset (idx, dialog->getTextEditorContents ("name")); if (e.isNotEmpty()) juce::AlertWindow::showMessageBoxAsync (juce::MessageBoxIconType::WarningIcon, "PHYSIKA", e); }
                dialog.reset();
            }), false);
        }
        else if (r == 2)
        {
            juce::AlertWindow::showOkCancelBox (juce::MessageBoxIconType::QuestionIcon, "Delete preset", "Delete \"" + proc.presets.getCurrentPresetName() + "\"? This cannot be undone.",
                                                "Delete", "Cancel", this, juce::ModalCallbackFunction::create ([this, idx] (int res) { if (res == 1) proc.presets.deleteUserPreset (idx); }));
        }
        else if (r == 3)
        {
            chooser = std::make_unique<juce::FileChooser> ("Export preset", juce::File::getSpecialLocation (juce::File::userDocumentsDirectory).getChildFile (proc.presets.getCurrentPresetName() + ".physika"), "*.physika");
            chooser->launchAsync (juce::FileBrowserComponent::saveMode | juce::FileBrowserComponent::canSelectFiles, [this] (const juce::FileChooser& fc)
            { if (fc.getResult() != juce::File()) proc.presets.exportPreset (fc.getResult()); });
        }
        else if (r == 4)
        {
            chooser = std::make_unique<juce::FileChooser> ("Import preset", juce::File::getSpecialLocation (juce::File::userDocumentsDirectory), "*.physika");
            chooser->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles, [this] (const juce::FileChooser& fc)
            {
                if (fc.getResult() != juce::File()) { auto e = proc.presets.importPreset (fc.getResult()); if (e.isNotEmpty()) juce::AlertWindow::showMessageBoxAsync (juce::MessageBoxIconType::WarningIcon, "PHYSIKA", e); }
            });
        }
        else if (r == 5) proc.presets.refresh();
    });
}

void HeaderBar::showSettings()
{
    juce::PopupMenu m, scale;
    for (int s : { 50, 75, 100, 125, 150 }) scale.addItem (100 + s, juce::String (s) + " %");
    m.addSubMenu ("Interface size", scale);
    m.addItem (1, "Clear all MIDI mappings");
    m.addItem (2, "Reset all parameters");
    m.addItem (3, "Show user preset folder");
    m.addSeparator();
    m.addItem (4, "About PHYSIKA");
    m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (&settings), [this] (int r)
    {
        if (r > 100 && onScale) onScale ((float) (r - 100) / 100.0f);
        else if (r == 1) proc.clearAllMidiMappings();
        else if (r == 2) proc.resetToDefaults();
        else if (r == 3) { auto d = PresetManager::userPresetDirectory(); d.createDirectory(); d.revealToUser(); }
        else if (r == 4)
            juce::AlertWindow::showMessageBoxAsync (juce::MessageBoxIconType::InfoIcon, "PHYSIKA " JucePlugin_VersionString,
                "Advanced Acoustic Phenomena Processor\n\n12 physical modules, hybrid serial/parallel routing,\n16-slot modulation matrix.\n\nConstant latency: "
                + juce::String (proc.engine.latencySamples()) + " samples\nSample rate: " + juce::String (juce::roundToInt (proc.engine.getSampleRate())) + " Hz");
    });
}

//==============================================================================
IoStrip::IoStrip (PhysikaProcessor& p) : proc (p), bypass (p, ParamRegistry::get().bypass, {}, false),
    inGain (p, ParamRegistry::get().inputGain, "Input")
{
    addAndMakeVisible (inGain);
    addAndMakeVisible (inMeter);
    addAndMakeVisible (outMeter);
    addAndMakeVisible (bypass);
    bypass.setTooltip ("Global bypass (latency compensated)");
}

void IoStrip::refresh()
{
    const auto& im = proc.engine.inputMeter();
    const auto& om = proc.engine.outputMeter();
    inMeter.setLevels (im.peakL.load(), im.peakR.load());
    inGain.refresh();
    outMeter.setLevels (om.peakL.load(), om.peakR.load());
}

void IoStrip::paint (juce::Graphics& g)
{
    auto r = getLocalBounds().toFloat();
    theme::drawPanel (g, r, {}, false);
    theme::drawScrew (g, { r.getCentreX(), r.getY() + 10 }, 4.2f);
    theme::drawScrew (g, { r.getCentreX(), r.getBottom() - 10 }, 4.2f);
    g.setColour (theme::print);
    g.setFont (theme::font (9.0f, true));
    g.drawText ("BYPASS", juce::Rectangle<float> (0, 20, r.getWidth(), 12), juce::Justification::centred);
    theme::drawLed (g, { r.getCentreX(), 84.0f }, 3.5f, theme::red, bypass.getToggleState() ? 1.0f : 0.0f);
    // vertical brand, as on the case side panel
    g.saveState();
    g.addTransform (juce::AffineTransform::rotation (juce::MathConstants<float>::halfPi, r.getCentreX(), 190.0f));
    g.setColour (theme::print.withAlpha (0.85f));
    g.setFont (theme::font (30.0f, true));
    g.drawText ("physika", juce::Rectangle<float> (r.getCentreX() - 90, 172.0f, 180, 36), juce::Justification::centred);
    g.restoreState();
}

void IoStrip::resized()
{
    bypass.setBounds ((getWidth() - 18) / 2, 36, 18, 36);
    auto r = getLocalBounds().reduced (4, 0);
    inGain.setBounds (r.getX(), 286, r.getWidth(), 76);
    r.removeFromTop (372);
    r.removeFromBottom (24);
    const int h = (r.getHeight() - 12) / 2;
    inMeter.setBounds (r.removeFromTop (h));
    r.removeFromTop (12);
    outMeter.setBounds (r.removeFromTop (h));
}
