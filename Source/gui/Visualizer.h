// PHYSIKA - Visualizer.h : the central measuring screen. Every view is computed from the module's
// current (modulated) parameter values and live engine telemetry, using the same static model
// functions the DSP uses - nothing on this screen is decorative.
#pragma once

#include "Widgets.h"

class Visualizer : public juce::Component
{
public:
    explicit Visualizer (PhysikaProcessor& p);
    void setModule (int m) { module = m; history.clear(); repaint(); }
    void tick();                         // 30 Hz
    void paint (juce::Graphics&) override;

private:
    void getParams (float* out) const;   // modulated plain values of the module's parameters
    juce::Rectangle<float> plotArea() const;
    float xForHz (float hz, juce::Rectangle<float> r) const;
    void drawFreqGrid (juce::Graphics&, juce::Rectangle<float> r, float minDb, float maxDb) const;
    void drawCurve (juce::Graphics&, juce::Rectangle<float> r, std::function<float (float)> dbAtHz, float minDb, float maxDb, juce::Colour c) const;
    void caption (juce::Graphics&, juce::Rectangle<float> r, const juce::String& text, int line) const;

    void drawDoppler (juce::Graphics&, juce::Rectangle<float>, const float*);
    void drawHelmholtz (juce::Graphics&, juce::Rectangle<float>, const float*);
    void drawLarsen (juce::Graphics&, juce::Rectangle<float>, const float*);
    void drawInterference (juce::Graphics&, juce::Rectangle<float>, const float*);
    void drawDispersion (juce::Graphics&, juce::Rectangle<float>, const float*);
    void drawDiffraction (juce::Graphics&, juce::Rectangle<float>, const float*);
    void drawRefraction (juce::Graphics&, juce::Rectangle<float>, const float*);
    void drawBeating (juce::Graphics&, juce::Rectangle<float>, const float*);
    void drawAbsorption (juce::Graphics&, juce::Rectangle<float>, const float*);
    void drawDiffusion (juce::Graphics&, juce::Rectangle<float>, const float*);
    void drawShockwave (juce::Graphics&, juce::Rectangle<float>, const float*);
    void drawCavitation (juce::Graphics&, juce::Rectangle<float>, const float*);

    PhysikaProcessor& proc;
    int module = 0;
    double time = 0.0;
    struct Point3 { float x, y, age; };
    std::vector<Point3> history;   // Doppler wavefront emission points
    struct Bubble { float x, y, r, age, amp; };
    std::vector<Bubble> bubbles;
    float lastEvents = 0.0f;
    juce::Random rng;
    std::vector<float> scope;
};
