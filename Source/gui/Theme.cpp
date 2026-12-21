#include "Theme.h"

namespace theme
{
juce::Colour laneColour (int lane)
{
    static const juce::Colour c[] = { juce::Colour (0xffb4733f), juce::Colour (0xffd9a441), juce::Colour (0xff8fb3a0),
                                      juce::Colour (0xff9aa4c9), juce::Colour (0xffc98f9a), juce::Colour (0xffe9e6df) };
    return c[juce::jlimit (0, 5, lane)];
}

juce::Font font (float h, bool bold)
{
    return juce::Font (juce::FontOptions().withHeight (h).withStyle (bold ? "Bold" : "Regular"));
}

juce::Font mono (float h)
{
    return juce::Font (juce::FontOptions().withName (juce::Font::getDefaultMonospacedFontName()).withHeight (h));
}

void drawScrew (juce::Graphics& g, juce::Point<float> c, float r)
{
    juce::ColourGradient grad (alu1, c.x - r, c.y - r, alu2.darker (0.4f), c.x + r, c.y + r, false);
    g.setGradientFill (grad);
    g.fillEllipse (c.x - r, c.y - r, 2 * r, 2 * r);
    g.setColour (juce::Colours::black.withAlpha (0.6f));
    g.drawEllipse (c.x - r, c.y - r, 2 * r, 2 * r, 0.8f);
    g.setColour (juce::Colour (0xff3a3b3e));
    const float k = r * 0.62f;
    g.drawLine (c.x - k, c.y, c.x + k, c.y, r * 0.32f);
    g.drawLine (c.x, c.y - k, c.x, c.y + k, r * 0.32f);
}

void drawRail (juce::Graphics& g, juce::Rectangle<float> r)
{
    juce::ColourGradient grad (alu1, r.getX(), r.getY(), alu2, r.getX(), r.getBottom(), false);
    grad.addColour (0.5, alu1.darker (0.15f));
    g.setGradientFill (grad);
    g.fillRect (r);
    // brushed texture
    juce::Random rnd (42);
    for (int i = 0; i < (int) r.getHeight(); i += 1)
    {
        g.setColour (juce::Colours::white.withAlpha (0.03f + 0.04f * rnd.nextFloat()));
        g.drawHorizontalLine ((int) r.getY() + i, r.getX(), r.getRight());
    }
    g.setColour (juce::Colours::black.withAlpha (0.45f));
    g.drawHorizontalLine ((int) r.getBottom() - 1, r.getX(), r.getRight());
    // mounting slots
    if (r.getHeight() < 12.0f)
        for (float x = r.getX() + 18.0f; x < r.getRight() - 10.0f; x += 60.0f)
        {
            g.setColour (juce::Colour (0xff2a2b2e));
            g.fillRoundedRectangle (x, r.getCentreY() - 1.5f, 16.0f, 3.0f, 1.5f);
        }
}

void drawPanel (juce::Graphics& g, juce::Rectangle<float> r, const juce::String& title, bool screws)
{
    g.setColour (juce::Colours::black.withAlpha (0.5f));
    g.fillRoundedRectangle (r.translated (0, 2), 3.0f);
    juce::ColourGradient grad (panelHi, r.getX(), r.getY(), panel, r.getX(), r.getBottom(), false);
    g.setGradientFill (grad);
    g.fillRoundedRectangle (r, 3.0f);
    g.setColour (panelEdge);
    g.drawRoundedRectangle (r.reduced (0.5f), 3.0f, 1.0f);
    if (screws)
    {
        const float s = 4.2f;
        drawScrew (g, { r.getX() + 9, r.getY() + 9 }, s);
        drawScrew (g, { r.getRight() - 9, r.getY() + 9 }, s);
        drawScrew (g, { r.getX() + 9, r.getBottom() - 9 }, s);
        drawScrew (g, { r.getRight() - 9, r.getBottom() - 9 }, s);
    }
    if (title.isNotEmpty())
    {
        g.setColour (print);
        g.setFont (font (11.0f, true));
        g.drawText (title, r.withHeight (22.0f).reduced (22.0f, 0), juce::Justification::centredLeft);
        g.setColour (copperDim);
        g.drawHorizontalLine ((int) r.getY() + 22, r.getX() + 20, r.getRight() - 20);
    }
}

void drawLed (juce::Graphics& g, juce::Point<float> c, float r, juce::Colour colour, float b)
{
    b = juce::jlimit (0.0f, 1.0f, b);
    if (b > 0.05f)
    {
        g.setColour (colour.withAlpha (0.25f * b));
        g.fillEllipse (c.x - r * 2.4f, c.y - r * 2.4f, r * 4.8f, r * 4.8f);
    }
    const auto on = colour.interpolatedWith (juce::Colours::white, 0.3f * b);
    const auto off = colour.withMultipliedBrightness (0.22f);
    juce::ColourGradient grad (off.interpolatedWith (on, b).brighter (0.3f), c.x - r * 0.4f, c.y - r * 0.5f,
                               off.interpolatedWith (colour, b), c.x + r, c.y + r, true);
    g.setGradientFill (grad);
    g.fillEllipse (c.x - r, c.y - r, 2 * r, 2 * r);
    g.setColour (juce::Colours::black.withAlpha (0.7f));
    g.drawEllipse (c.x - r, c.y - r, 2 * r, 2 * r, 0.8f);
}

void drawScreen (juce::Graphics& g, juce::Rectangle<float> r)
{
    g.setColour (juce::Colour (0xff050505));
    g.fillRoundedRectangle (r.expanded (3), 6.0f);
    juce::ColourGradient grad (juce::Colour (0xff15140f), r.getCentreX(), r.getCentreY(), screen, r.getX(), r.getY(), true);
    g.setGradientFill (grad);
    g.fillRoundedRectangle (r, 5.0f);
    g.setColour (grid);
    for (int i = 1; i < 10; ++i) g.drawVerticalLine ((int) (r.getX() + r.getWidth() * i / 10.0f), r.getY() + 4, r.getBottom() - 4);
    for (int i = 1; i < 6; ++i) g.drawHorizontalLine ((int) (r.getY() + r.getHeight() * i / 6.0f), r.getX() + 4, r.getRight() - 4);
}
} // namespace theme

//==============================================================================
PhysikaLookAndFeel::PhysikaLookAndFeel()
{
    using namespace theme;
    setColour (juce::PopupMenu::backgroundColourId, panel);
    setColour (juce::PopupMenu::textColourId, print);
    setColour (juce::PopupMenu::highlightedBackgroundColourId, copperDim);
    setColour (juce::PopupMenu::highlightedTextColourId, amber);
    setColour (juce::PopupMenu::headerTextColourId, copper);
    setColour (juce::ComboBox::textColourId, amber);
    setColour (juce::ComboBox::backgroundColourId, juce::Colour (0xff0b0b0c));
    setColour (juce::ComboBox::outlineColourId, panelEdge);
    setColour (juce::ComboBox::arrowColourId, copper);
    setColour (juce::Label::textColourId, print);
    setColour (juce::TextEditor::backgroundColourId, juce::Colour (0xff0b0b0c));
    setColour (juce::TextEditor::textColourId, amber);
    setColour (juce::TextEditor::outlineColourId, panelEdge);
    setColour (juce::AlertWindow::backgroundColourId, panel);
    setColour (juce::AlertWindow::textColourId, print);
    setColour (juce::AlertWindow::outlineColourId, copper);
    setColour (juce::TextButton::textColourOffId, print);
    setColour (juce::TextButton::textColourOnId, amber);
    setColour (juce::TooltipWindow::backgroundColourId, panel);
    setColour (juce::TooltipWindow::textColourId, print);
}

void PhysikaLookAndFeel::drawRotarySlider (juce::Graphics& g, int x, int y, int w, int h, float pos, float start, float end, juce::Slider& s)
{
    using namespace theme;
    const auto bounds = juce::Rectangle<float> ((float) x, (float) y, (float) w, (float) h).reduced (2.0f);
    const float radius = juce::jmin (bounds.getWidth(), bounds.getHeight()) * 0.5f;
    const auto c = bounds.getCentre();
    const float angle = start + pos * (end - start);
    const bool bipolar = (bool) s.getProperties().getWithDefault ("bipolar", false);

    // value track
    const float tr = radius - 1.5f;
    juce::Path track; track.addCentredArc (c.x, c.y, tr, tr, 0, start, end, true);
    g.setColour (juce::Colour (0xff2a2724));
    g.strokePath (track, juce::PathStrokeType (2.6f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    const float from = bipolar ? (start + end) * 0.5f : start;
    juce::Path val; val.addCentredArc (c.x, c.y, tr, tr, 0, juce::jmin (from, angle), juce::jmax (from, angle), true);
    g.setColour (copper);
    g.strokePath (val, juce::PathStrokeType (2.6f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

    // modulation indicator (modulated value published by the audio engine)
    const float mod = (float) s.getProperties().getWithDefault ("modPos", -1.0);
    if (mod >= 0.0f && std::abs (mod - pos) > 0.002f)
    {
        const float ma = start + mod * (end - start);
        juce::Path mp; mp.addCentredArc (c.x, c.y, tr + 3.2f, tr + 3.2f, 0, juce::jmin (angle, ma), juce::jmax (angle, ma), true);
        g.setColour (amber.withAlpha (0.85f));
        g.strokePath (mp, juce::PathStrokeType (1.6f));
        g.fillEllipse (c.x + (tr + 3.2f) * std::sin (ma) - 2.2f, c.y - (tr + 3.2f) * std::cos (ma) - 2.2f, 4.4f, 4.4f);
    }

    // knob body: knurled skirt + cap (black knob, white pointer - like the hardware)
    const float kr = radius * 0.78f;
    g.setColour (juce::Colours::black.withAlpha (0.55f));
    g.fillEllipse (c.x - kr, c.y - kr + 2.5f, 2 * kr, 2 * kr);
    juce::ColourGradient skirt (juce::Colour (0xff2f3033), c.x, c.y - kr, juce::Colour (0xff09090a), c.x, c.y + kr, false);
    g.setGradientFill (skirt);
    g.fillEllipse (c.x - kr, c.y - kr, 2 * kr, 2 * kr);
    g.setColour (juce::Colour (0xff3b3c40));
    for (int i = 0; i < 24; ++i)
    {
        const float a = angle + juce::MathConstants<float>::twoPi * (float) i / 24.0f;
        g.drawLine (c.x + kr * 0.86f * std::sin (a), c.y - kr * 0.86f * std::cos (a), c.x + kr * 0.98f * std::sin (a), c.y - kr * 0.98f * std::cos (a), 1.0f);
    }
    const float cr = kr * 0.72f;
    juce::ColourGradient cap (juce::Colour (0xff3a3b3f), c.x - cr * 0.5f, c.y - cr, juce::Colour (0xff0d0d0e), c.x + cr * 0.4f, c.y + cr, false);
    g.setGradientFill (cap);
    g.fillEllipse (c.x - cr, c.y - cr, 2 * cr, 2 * cr);
    g.setColour (juce::Colours::white.withAlpha (0.07f));
    g.drawEllipse (c.x - cr, c.y - cr, 2 * cr, 2 * cr, 1.0f);
    // pointer
    const float px = std::sin (angle), py = -std::cos (angle);
    g.setColour (print);
    g.drawLine (c.x + px * cr * 0.15f, c.y + py * cr * 0.15f, c.x + px * kr * 0.95f, c.y + py * kr * 0.95f, juce::jmax (2.0f, kr * 0.13f));
    if (! s.isEnabled()) { g.setColour (caseBg.withAlpha (0.6f)); g.fillEllipse (bounds); }
}

void PhysikaLookAndFeel::drawLinearSlider (juce::Graphics& g, int x, int y, int w, int h, float pos, float, float, juce::Slider::SliderStyle style, juce::Slider& s)
{
    using namespace theme;
    const bool vertical = style == juce::Slider::LinearVertical;
    auto r = juce::Rectangle<float> ((float) x, (float) y, (float) w, (float) h);
    g.setColour (juce::Colour (0xff070708));
    if (vertical)
    {
        auto slot = r.withSizeKeepingCentre (4.0f, r.getHeight());
        g.fillRoundedRectangle (slot, 2.0f);
        g.setColour (copper);
        g.fillRoundedRectangle (slot.withTop (pos), 2.0f);
        auto cap = juce::Rectangle<float> (r.getCentreX() - 8, pos - 4, 16, 8);
        g.setColour (juce::Colour (0xff1c1d20)); g.fillRoundedRectangle (cap, 1.5f);
        g.setColour (print); g.drawHorizontalLine ((int) pos, cap.getX() + 2, cap.getRight() - 2);
    }
    else
    {
        auto slot = r.withSizeKeepingCentre (r.getWidth(), 4.0f);
        g.fillRoundedRectangle (slot, 2.0f);
        const bool bipolar = s.getMinimum() < 0 && s.getMaximum() > 0;
        const float zero = bipolar ? (float) s.getPositionOfValue (0.0) : r.getX();
        g.setColour (copper);
        g.fillRoundedRectangle (juce::Rectangle<float> (juce::jmin (zero, pos), slot.getY(), std::abs (pos - zero), 4.0f), 2.0f);
        auto cap = juce::Rectangle<float> (pos - 4, r.getCentreY() - 7, 8, 14);
        g.setColour (juce::Colour (0xff1c1d20)); g.fillRoundedRectangle (cap, 1.5f);
        g.setColour (print); g.drawVerticalLine ((int) pos, cap.getY() + 2, cap.getBottom() - 2);
    }
}

void PhysikaLookAndFeel::drawButtonBackground (juce::Graphics& g, juce::Button& b, const juce::Colour&, bool over, bool down)
{
    using namespace theme;
    auto r = b.getLocalBounds().toFloat().reduced (1.0f);
    const bool on = b.getToggleState();
    juce::ColourGradient grad (juce::Colour (on ? 0xff3a2c1e : 0xff2b2c2f), r.getX(), r.getY(), juce::Colour (on ? 0xff22190f : 0xff161719), r.getX(), r.getBottom(), false);
    g.setGradientFill (grad);
    g.fillRoundedRectangle (r, 3.0f);
    g.setColour (on ? copper : (over ? panelEdge.brighter (0.4f) : panelEdge));
    g.drawRoundedRectangle (r, 3.0f, down ? 1.6f : 1.0f);
}

void PhysikaLookAndFeel::drawButtonText (juce::Graphics& g, juce::TextButton& b, bool, bool)
{
    g.setFont (getTextButtonFont (b, b.getHeight()));
    g.setColour (b.getToggleState() ? theme::amber : (b.isEnabled() ? theme::print : theme::printDim));
    g.drawFittedText (b.getButtonText(), b.getLocalBounds().reduced (3, 1), juce::Justification::centred, 1);
}

void PhysikaLookAndFeel::drawToggleButton (juce::Graphics& g, juce::ToggleButton& b, bool over, bool)
{
    // miniature bat-handle toggle switch (as on hardware modules) + LED
    using namespace theme;
    auto r = b.getLocalBounds().toFloat();
    const bool on = b.getToggleState();
    const bool led = (bool) b.getProperties().getWithDefault ("led", true);
    const float h = juce::jmin (r.getHeight(), 26.0f);
    auto sw = juce::Rectangle<float> (r.getX() + 2, r.getCentreY() - h * 0.5f, h * 0.62f, h);
    g.setColour (juce::Colour (0xff050505)); g.fillRoundedRectangle (sw, 2.5f);
    g.setColour (panelEdge); g.drawRoundedRectangle (sw, 2.5f, 1.0f);
    const auto hub = sw.getCentre();
    g.setColour (alu2); g.fillEllipse (hub.x - 3.5f, hub.y - 3.5f, 7.0f, 7.0f);
    const float ty = on ? sw.getY() + 3.0f : sw.getBottom() - 3.0f;
    g.setColour (over ? alu1.brighter (0.2f) : alu1);
    g.drawLine (hub.x, hub.y, hub.x, ty, 3.2f);
    g.fillEllipse (hub.x - 2.6f, ty - 2.6f, 5.2f, 5.2f);
    float textX = sw.getRight() + 5;
    if (led) { drawLed (g, { sw.getRight() + 8.0f, r.getCentreY() }, 3.2f, b.findColour (juce::ToggleButton::tickColourId) == juce::Colour() ? amber : amber, on ? 1.0f : 0.0f); textX += 12; }
    if (b.getButtonText().isNotEmpty())
    {
        g.setColour (print);
        g.setFont (font (11.0f, true));
        g.drawText (b.getButtonText(), juce::Rectangle<float> (textX, r.getY(), r.getRight() - textX, r.getHeight()), juce::Justification::centredLeft);
    }
}

void PhysikaLookAndFeel::drawComboBox (juce::Graphics& g, int w, int h, bool, int, int, int, int, juce::ComboBox& box)
{
    using namespace theme;
    auto r = juce::Rectangle<float> (0, 0, (float) w, (float) h).reduced (0.5f);
    g.setColour (box.findColour (juce::ComboBox::backgroundColourId));
    g.fillRoundedRectangle (r, 3.0f);
    g.setColour (box.hasKeyboardFocus (false) ? copper : panelEdge);
    g.drawRoundedRectangle (r, 3.0f, 1.0f);
    juce::Path arrow;
    const float ax = (float) w - 11.0f, ay = (float) h * 0.5f;
    arrow.addTriangle (ax - 4, ay - 2, ax + 4, ay - 2, ax, ay + 3);
    g.setColour (copper); g.fillPath (arrow);
}

void PhysikaLookAndFeel::positionComboBoxText (juce::ComboBox& box, juce::Label& label)
{
    label.setBounds (4, 1, box.getWidth() - 20, box.getHeight() - 2);
    label.setFont (getComboBoxFont (box));
}

void PhysikaLookAndFeel::drawPopupMenuBackground (juce::Graphics& g, int w, int h)
{
    g.fillAll (theme::panel);
    g.setColour (theme::copperDim);
    g.drawRect (0, 0, w, h);
}
