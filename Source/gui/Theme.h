// PHYSIKA - Theme.h
// Visual identity: a Eurorack-style instrument case - anthracite case, black module panels with
// screws, brushed-aluminium rails, black knobs with white pointer lines, amber LEDs, muted copper
// accents and an amber phosphor measuring screen.
#pragma once

#include <JuceHeader.h>

namespace theme
{
    const juce::Colour caseBg     { 0xff1a1b1d };
    const juce::Colour panel      { 0xff111213 };
    const juce::Colour panelHi    { 0xff1d1e20 };
    const juce::Colour panelEdge  { 0xff2c2d30 };
    const juce::Colour print      { 0xffe9e6df };   // panel silkscreen
    const juce::Colour printDim   { 0xff8d8a84 };
    const juce::Colour copper     { 0xffb4733f };
    const juce::Colour copperDim  { 0xff6e4a2e };
    const juce::Colour amber      { 0xffffa52e };
    const juce::Colour amberDim   { 0xff5a3a12 };
    const juce::Colour red        { 0xffe0442c };
    const juce::Colour green      { 0xff7fd46a };
    const juce::Colour screen     { 0xff0a0b0a };
    const juce::Colour grid       { 0xff2b2416 };
    const juce::Colour alu1       { 0xffc6c9cd };
    const juce::Colour alu2       { 0xff80848a };

    juce::Colour laneColour (int lane);
    juce::Font font (float height, bool bold = false);
    juce::Font mono (float height);

    void drawScrew (juce::Graphics& g, juce::Point<float> c, float r);
    void drawRail (juce::Graphics& g, juce::Rectangle<float> r);
    /** Black module panel with screws and an optional silkscreen title. */
    void drawPanel (juce::Graphics& g, juce::Rectangle<float> r, const juce::String& title = {}, bool screws = true);
    void drawLed (juce::Graphics& g, juce::Point<float> c, float r, juce::Colour colour, float brightness);
    void drawScreen (juce::Graphics& g, juce::Rectangle<float> r);
}

class PhysikaLookAndFeel : public juce::LookAndFeel_V4
{
public:
    PhysikaLookAndFeel();
    void drawRotarySlider (juce::Graphics&, int x, int y, int w, int h, float pos, float start, float end, juce::Slider&) override;
    void drawLinearSlider (juce::Graphics&, int x, int y, int w, int h, float pos, float minPos, float maxPos, juce::Slider::SliderStyle, juce::Slider&) override;
    void drawButtonBackground (juce::Graphics&, juce::Button&, const juce::Colour&, bool over, bool down) override;
    void drawButtonText (juce::Graphics&, juce::TextButton&, bool over, bool down) override;
    void drawToggleButton (juce::Graphics&, juce::ToggleButton&, bool over, bool down) override;
    void drawComboBox (juce::Graphics&, int w, int h, bool down, int bx, int by, int bw, int bh, juce::ComboBox&) override;
    juce::Font getComboBoxFont (juce::ComboBox&) override { return theme::font (12.0f); }
    juce::Font getPopupMenuFont() override { return theme::font (13.0f); }
    juce::Font getTextButtonFont (juce::TextButton&, int) override { return theme::font (11.0f, true); }
    void positionComboBoxText (juce::ComboBox&, juce::Label&) override;
    void drawPopupMenuBackground (juce::Graphics&, int w, int h) override;
};
