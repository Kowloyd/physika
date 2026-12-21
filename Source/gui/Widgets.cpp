#include "Widgets.h"

using namespace physika;

static juce::String paramId (int i) { return juce::String (ParamRegistry::get()[i].id); }

//==============================================================================
Knob::Knob (PhysikaProcessor& p, int idx, juce::String lbl, bool value)
    : proc (p), paramIndex (idx), label (std::move (lbl)), showValue (value)
{
    const auto& d = ParamRegistry::get()[idx];
    if (label.isEmpty()) label = juce::String (d.name);
    slider.setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
    slider.setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0);
    slider.setRotaryParameters (juce::degreesToRadians (225.0f), juce::degreesToRadians (495.0f), true);
    slider.getProperties().set ("bipolar", d.minValue < 0 && d.maxValue > 0);
    slider.setDoubleClickReturnValue (true, d.defaultValue);
    slider.setMouseDragSensitivity (220);
    slider.setVelocityBasedMode (false);
    slider.onContextMenu = [this] { showMenu(); };
    addAndMakeVisible (slider);
    attachment = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (proc.apvts, paramId (idx), slider);
    getProperties().set ("paramIndex", idx);
    setTooltip (juce::String (d.name) + " - right-click for MIDI learn, double-click for default");
    refresh();
}

Knob::~Knob() = default;

void Knob::refresh()
{
    const auto& d = ParamRegistry::get()[paramIndex];
    auto* p = proc.parameter (paramIndex);
    const auto text = p->getCurrentValueAsText();
    double mod = -1.0;
    if (d.modulatable) mod = proc.engine.modulatedNormalised (paramIndex);
    const double old = slider.getProperties().getWithDefault ("modPos", -1.0);
    const bool nowLearning = proc.getMidiLearnTarget() == paramIndex;
    const int cc = proc.getMidiMappingFor (paramIndex);
    if (std::abs (old - mod) > 0.001 || text != valueText || nowLearning != learning || cc != mappedCC)
    {
        slider.getProperties().set ("modPos", mod);
        valueText = text; learning = nowLearning; mappedCC = cc;
        repaint();
        slider.repaint();
    }
}

void Knob::resized()
{
    auto r = getLocalBounds();
    r.removeFromTop (14);
    if (showValue) r.removeFromBottom (14);
    const int s = juce::jmin (r.getWidth(), r.getHeight());
    slider.setBounds (r.withSizeKeepingCentre (s, s));
}

void Knob::paint (juce::Graphics& g)
{
    auto r = getLocalBounds().toFloat();
    g.setColour (theme::print);
    g.setFont (theme::font (10.5f, true));
    g.drawFittedText (label.toUpperCase(), r.removeFromTop (14).toNearestInt(), juce::Justification::centred, 1);
    if (showValue)
    {
        auto v = r.removeFromBottom (14);
        g.setColour (learning ? theme::red : theme::amber);
        g.setFont (theme::mono (11.0f));
        g.drawFittedText (learning ? juce::String ("LEARN...") : valueText, v.toNearestInt(), juce::Justification::centred, 1);
    }
    if (mappedCC >= 0)
    {
        g.setColour (theme::copper);
        g.setFont (theme::font (8.5f, true));
        g.drawText ("CC" + juce::String (mappedCC), getLocalBounds().removeFromTop (28).removeFromRight (30), juce::Justification::topRight);
    }
    if (learning)
    {
        g.setColour (theme::red.withAlpha (0.8f));
        g.drawEllipse (slider.getBounds().toFloat().reduced (1.0f), 1.5f);
    }
}

void Knob::showMenu()
{
    juce::PopupMenu m;
    const int cc = proc.getMidiMappingFor (paramIndex);
    m.addSectionHeader (juce::String (ParamRegistry::get()[paramIndex].name));
    m.addItem (1, "MIDI Learn");
    m.addItem (2, cc >= 0 ? "Clear MIDI mapping (CC " + juce::String (cc) + ")" : juce::String ("Clear MIDI mapping"), cc >= 0);
    m.addItem (3, "Reset to default");
    m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (&slider), [this] (int r)
    {
        if (r == 1) proc.startMidiLearn (paramIndex);
        else if (r == 2) proc.clearMidiMapping (paramIndex);
        else if (r == 3) { auto* p = proc.parameter (paramIndex); p->beginChangeGesture(); p->setValueNotifyingHost (p->getDefaultValue()); p->endChangeGesture(); }
    });
}

//==============================================================================
ChoiceSelector::ChoiceSelector (PhysikaProcessor& p, int idx, juce::String lbl) : label (std::move (lbl))
{
    const auto& d = ParamRegistry::get()[idx];
    if (label.isEmpty()) label = juce::String (d.name);
    param = p.parameter (idx);
    getProperties().set ("paramIndex", idx);
    for (int i = 0; i < (int) d.choices.size(); ++i)
    {
        auto* b = buttons.add (new juce::TextButton (juce::String (d.choices[(size_t) i])));
        b->setClickingTogglesState (false);
        b->onClick = [this, i] { select (i); };
        addAndMakeVisible (b);
    }
    attachment = std::make_unique<juce::ParameterAttachment> (*param, [this] (float v)
    {
        const int sel = juce::roundToInt (v);
        for (int i = 0; i < buttons.size(); ++i) buttons[i]->setToggleState (i == sel, juce::dontSendNotification);
    }, nullptr);
    attachment->sendInitialUpdate();
}

void ChoiceSelector::select (int i) { attachment->setValueAsCompleteGesture ((float) i); }

void ChoiceSelector::resized()
{
    auto r = getLocalBounds();
    r.removeFromTop (14);
    const int n = buttons.size();
    const int w = r.getWidth() / juce::jmax (1, n);
    for (int i = 0; i < n; ++i) buttons[i]->setBounds (r.getX() + i * w, r.getY(), (i == n - 1 ? r.getWidth() - i * w : w) - 2, r.getHeight());
}

void ChoiceSelector::paint (juce::Graphics& g)
{
    g.setColour (theme::print);
    g.setFont (theme::font (10.5f, true));
    g.drawText (label.toUpperCase(), getLocalBounds().removeFromTop (14), juce::Justification::centredLeft);
}

ChoiceBox::ChoiceBox (PhysikaProcessor& p, int idx)
{
    const auto& d = ParamRegistry::get()[idx];
    for (int i = 0; i < (int) d.choices.size(); ++i) addItem (juce::String (d.choices[(size_t) i]), i + 1);
    attachment = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment> (p.apvts, paramId (idx), *this);
    getProperties().set ("paramIndex", idx);
}

Switch::Switch (PhysikaProcessor& p, int idx, juce::String text, bool led)
{
    setButtonText (text);
    getProperties().set ("led", led);
    getProperties().set ("paramIndex", idx);
    attachment = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (p.apvts, paramId (idx), *this);
}

ParamButton::ParamButton (PhysikaProcessor& p, int idx, juce::String text)
{
    setButtonText (text);
    setClickingTogglesState (true);
    getProperties().set ("paramIndex", idx);
    attachment = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (p.apvts, paramId (idx), *this);
}

//==============================================================================
void SegmentDisplay::paint (juce::Graphics& g)
{
    auto r = getLocalBounds().toFloat();
    g.setColour (juce::Colour (0xff070605));
    g.fillRoundedRectangle (r, 3.0f);
    g.setColour (theme::panelEdge);
    g.drawRoundedRectangle (r.reduced (0.5f), 3.0f, 1.0f);
    // segment map: a b c d e f g
    static const uint8_t digits[10] = { 0x3f, 0x06, 0x5b, 0x4f, 0x66, 0x6d, 0x7d, 0x07, 0x7f, 0x6f };
    const int n = text.length();
    const float dw = (r.getWidth() - 8) / (float) juce::jmax (1, n);
    for (int i = 0; i < n; ++i)
    {
        const juce::juce_wchar ch = text[i];
        uint8_t mask = ch >= '0' && ch <= '9' ? digits[ch - '0'] : (ch == '-' ? 0x40 : (ch == 'A' ? 0x77 : (ch == 'b' ? 0x7c : (ch == 'U' ? 0x3e : 0))));
        auto d = juce::Rectangle<float> (r.getX() + 4 + i * dw, r.getY() + 4, dw, r.getHeight() - 8).reduced (dw * 0.14f, 0);
        const float t = juce::jmax (2.0f, d.getWidth() * 0.16f), x0 = d.getX(), x1 = d.getRight(), y0 = d.getY(), ym = d.getCentreY(), y1 = d.getBottom();
        const juce::Line<float> seg[7] = { { x0 + t, y0, x1 - t, y0 }, { x1, y0 + t, x1, ym - t * 0.5f }, { x1, ym + t * 0.5f, x1, y1 - t },
                                           { x0 + t, y1, x1 - t, y1 }, { x0, ym + t * 0.5f, x0, y1 - t }, { x0, y0 + t, x0, ym - t * 0.5f }, { x0 + t, ym, x1 - t, ym } };
        for (int s = 0; s < 7; ++s)
        {
            const bool on = (mask >> s) & 1;
            g.setColour (on ? theme::amber : theme::amberDim.withAlpha (0.35f));
            g.drawLine (seg[s], t);
        }
    }
}

void LedMeter::setLevels (float peakL, float peakR)
{
    const float in[2] = { peakL, peakR };
    for (int ch = 0; ch < 2; ++ch)
    {
        const float db = juce::Decibels::gainToDecibels (in[ch], -100.0f);
        levelDb[ch] = db > levelDb[ch] ? db : juce::jmax (db, levelDb[ch] - 1.6f); // ~48 dB/s fall at 30 fps
        if (db >= holdDb[ch]) { holdDb[ch] = db; holdTicks[ch] = 45; }
        else if (--holdTicks[ch] <= 0) holdDb[ch] = juce::jmax (-100.0f, holdDb[ch] - 1.0f);
    }
    repaint();
}

void LedMeter::paint (juce::Graphics& g)
{
    auto r = getLocalBounds().toFloat();
    g.setColour (theme::print);
    g.setFont (theme::font (10.0f, true));
    g.drawText (label, r.removeFromTop (14), juce::Justification::centred);
    auto peakText = r.removeFromBottom (13);
    g.setColour (theme::amber);
    g.setFont (theme::mono (9.5f));
    const float hold = juce::jmax (holdDb[0], holdDb[1]);
    g.drawText (hold <= -99 ? juce::String ("-inf") : juce::String (hold, 1), peakText, juce::Justification::centred);
    const int segs = 24;
    const float segH = r.getHeight() / segs;
    for (int ch = 0; ch < 2; ++ch)
    {
        auto col = r.withWidth (r.getWidth() * 0.5f).translated (ch * r.getWidth() * 0.5f, 0).reduced (2.0f, 0);
        for (int s = 0; s < segs; ++s)
        {
            const float db = -48.0f + 54.0f * (float) s / (segs - 1);   // -48 .. +6 dBFS
            const bool lit = levelDb[ch] >= db;
            const bool isHold = std::abs (holdDb[ch] - db) < 54.0f / segs * 0.5f;
            const auto c = db > 0 ? theme::red : (db > -9 ? theme::amber : theme::copper);
            g.setColour (lit || isHold ? c : c.withMultipliedBrightness (0.18f));
            g.fillRoundedRectangle (col.getX(), col.getBottom() - (s + 1) * segH + 1, col.getWidth(), segH - 2, 1.0f);
        }
    }
}
