#include "Visualizer.h"

using namespace physika;

static const juce::Colour kTrace { 0xffffb347 }, kTrace2 { 0xffb4733f }, kText { 0xffd9a35a }, kGhost { 0x66ffb347 };

Visualizer::Visualizer (PhysikaProcessor& p) : proc (p) { scope.resize (1024); }

void Visualizer::getParams (float* out) const
{
    const auto& reg = ParamRegistry::get();
    const auto& mi = reg.module (module);
    for (int i = 0; i < mi.numParams; ++i)
    {
        const int gi = mi.firstParam + i;
        out[i] = reg[gi].modulatable ? proc.engine.modulatedPlain (gi)
                                      : proc.parameter (gi)->convertFrom0to1 (proc.parameter (gi)->getValue());
    }
}

void Visualizer::tick()
{
    time += 1.0 / 30.0;
    if (module == Doppler)
    {
        for (auto& h : history) h.age += 1.0f / 30.0f;
        history.erase (std::remove_if (history.begin(), history.end(), [] (const Point3& h) { return h.age > 0.9f; }), history.end());
        history.push_back ({ proc.engine.module (Doppler).telemetry (2), proc.engine.module (Doppler).telemetry (3), 0.0f });
    }
    if (module == Cavitation)
    {
        const float ev = proc.engine.module (Cavitation).telemetry (3);
        const int spawn = juce::jlimit (0, 12, (int) (ev - lastEvents));
        if (ev < lastEvents) lastEvents = ev;
        const float rMm = CavitationModule::minnaertRadiusMm (proc.engine.module (Cavitation).telemetry (1));
        for (int i = 0; i < spawn; ++i)
            bubbles.push_back ({ rng.nextFloat(), 0.15f + 0.6f * rng.nextFloat(), juce::jlimit (2.0f, 22.0f, rMm * 4.0f * (0.6f + 0.8f * rng.nextFloat())), 0.0f,
                                 juce::jlimit (0.2f, 1.0f, proc.engine.module (Cavitation).telemetry (2) * 2.0f) });
        lastEvents += (float) spawn;
        for (auto& b : bubbles) b.age += 1.0f / 30.0f;
        bubbles.erase (std::remove_if (bubbles.begin(), bubbles.end(), [] (const Bubble& b) { return b.age > 0.6f; }), bubbles.end());
        if (bubbles.size() > 200) bubbles.erase (bubbles.begin(), bubbles.begin() + (long) (bubbles.size() - 200));
    }
    repaint();
}

juce::Rectangle<float> Visualizer::plotArea() const { return getLocalBounds().toFloat().reduced (14.0f).withTrimmedTop (34.0f).withTrimmedBottom (40.0f); }

float Visualizer::xForHz (float hz, juce::Rectangle<float> r) const
{
    return r.getX() + r.getWidth() * std::log (hz / 20.0f) / std::log (1000.0f);
}

void Visualizer::drawFreqGrid (juce::Graphics& g, juce::Rectangle<float> r, float minDb, float maxDb) const
{
    g.setFont (theme::mono (9.0f));
    for (float hz : { 50.0f, 100.0f, 200.0f, 500.0f, 1000.0f, 2000.0f, 5000.0f, 10000.0f })
    {
        const float x = xForHz (hz, r);
        g.setColour (theme::grid.brighter (0.25f));
        g.drawVerticalLine ((int) x, r.getY(), r.getBottom());
        g.setColour (kText.withAlpha (0.6f));
        g.drawText (hz >= 1000 ? juce::String ((int) (hz / 1000)) + "k" : juce::String ((int) hz), (int) x - 15, (int) r.getBottom() + 1, 30, 11, juce::Justification::centred);
    }
    for (float db = minDb; db <= maxDb + 0.1f; db += (maxDb - minDb) / 4.0f)
    {
        const float y = juce::jmap (db, minDb, maxDb, r.getBottom(), r.getY());
        g.setColour (theme::grid.brighter (0.25f));
        g.drawHorizontalLine ((int) y, r.getX(), r.getRight());
        g.setColour (kText.withAlpha (0.6f));
        g.drawText (juce::String ((int) db), (int) r.getX() + 2, (int) y - 11, 30, 10, juce::Justification::left);
    }
}

void Visualizer::drawCurve (juce::Graphics& g, juce::Rectangle<float> r, std::function<float (float)> dbAtHz, float minDb, float maxDb, juce::Colour c) const
{
    juce::Path p;
    for (int i = 0; i <= 300; ++i)
    {
        const float hz = 20.0f * std::pow (1000.0f, (float) i / 300.0f);
        const float y = juce::jmap (juce::jlimit (minDb, maxDb, dbAtHz (hz)), minDb, maxDb, r.getBottom(), r.getY());
        const float x = r.getX() + r.getWidth() * (float) i / 300.0f;
        if (i == 0) p.startNewSubPath (x, y); else p.lineTo (x, y);
    }
    g.setColour (c.withAlpha (0.25f));
    g.strokePath (p, juce::PathStrokeType (5.0f));
    g.setColour (c);
    g.strokePath (p, juce::PathStrokeType (1.6f));
}

void Visualizer::caption (juce::Graphics& g, juce::Rectangle<float>, const juce::String& text, int line) const
{
    auto b = getLocalBounds().toFloat().reduced (16.0f, 8.0f);
    g.setColour (kText);
    g.setFont (theme::mono (10.5f));
    g.drawText (text, b.removeFromBottom (32).withTrimmedTop (line * 15.0f).withHeight (15.0f), juce::Justification::centredLeft);
}

void Visualizer::paint (juce::Graphics& g)
{
    const auto bounds = getLocalBounds().toFloat();
    theme::drawScreen (g, bounds.reduced (4.0f));
    const auto& mi = ParamRegistry::get().module (module);
    g.setColour (theme::amber);
    g.setFont (theme::font (14.0f, true));
    g.drawText (juce::String (module + 1).paddedLeft ('0', 2) + "  " + mi.shortName, bounds.reduced (16, 10).removeFromTop (18), juce::Justification::centredLeft);
    g.setColour (kText.withAlpha (0.75f));
    g.setFont (theme::font (11.0f));
    g.drawText (mi.description, bounds.reduced (16, 10).removeFromTop (18), juce::Justification::centredRight);

    const bool on = proc.parameter (mi.enabledParam)->getValue() > 0.5f;
    float p[kMaxModuleParams];
    getParams (p);
    const auto r = plotArea();
    g.saveState();
    g.reduceClipRegion (bounds.reduced (6).toNearestInt());
    switch (module)
    {
        case Doppler:      drawDoppler (g, r, p); break;
        case Helmholtz:    drawHelmholtz (g, r, p); break;
        case Larsen:       drawLarsen (g, r, p); break;
        case Interference: drawInterference (g, r, p); break;
        case Dispersion:   drawDispersion (g, r, p); break;
        case Diffraction:  drawDiffraction (g, r, p); break;
        case Refraction:   drawRefraction (g, r, p); break;
        case Beating:      drawBeating (g, r, p); break;
        case Absorption:   drawAbsorption (g, r, p); break;
        case Diffusion:    drawDiffusion (g, r, p); break;
        case Shockwave:    drawShockwave (g, r, p); break;
        case Cavitation:   drawCavitation (g, r, p); break;
        default: break;
    }
    g.restoreState();
    if (! on)
    {
        g.setColour (theme::red.withAlpha (0.85f));
        g.setFont (theme::font (11.0f, true));
        g.drawText ("MODULE BYPASSED  -  model preview", bounds.reduced (16, 30).removeFromTop (16), juce::Justification::centredRight);
    }
}

//==============================================================================
void Visualizer::drawDoppler (juce::Graphics& g, juce::Rectangle<float> r, const float* p)
{
    const int traj = (int) p[DopplerModule::Trajectory];
    float minX = -2, maxX = 2, minY = -2, maxY = 2;
    juce::Path path;
    for (int i = 0; i <= 200; ++i)
    {
        float x, y; DopplerModule::sourcePosition (traj, i / 200.0, p[DopplerModule::Distance], p[DopplerModule::Direction], x, y);
        minX = juce::jmin (minX, x); maxX = juce::jmax (maxX, x); minY = juce::jmin (minY, y); maxY = juce::jmax (maxY, y);
    }
    const float span = juce::jmax (maxX - minX, maxY - minY) * 1.1f;
    const float scale = juce::jmin (r.getWidth(), r.getHeight()) / span;
    const auto centre = r.getCentre();
    const float cx = (minX + maxX) * 0.5f, cy = (minY + maxY) * 0.5f;
    auto toScreen = [&] (float x, float y) { return juce::Point<float> (centre.x + (x - cx) * scale, centre.y - (y - cy) * scale); };
    for (int i = 0; i <= 200; ++i)
    {
        float x, y; DopplerModule::sourcePosition (traj, i / 200.0, p[DopplerModule::Distance], p[DopplerModule::Direction], x, y);
        auto s = toScreen (x, y);
        if (i == 0) path.startNewSubPath (s); else path.lineTo (s);
    }
    g.setColour (kTrace2.withAlpha (0.6f));
    g.strokePath (path, juce::PathStrokeType (1.2f, juce::PathStrokeType::curved), juce::AffineTransform());
    // wavefronts emitted from past source positions: radius = c * age (compressed ahead = higher pitch)
    for (auto& h : history)
    {
        const auto s = toScreen (h.x, h.y);
        const float rad = kSpeedOfSound * h.age * scale * juce::jmax (0.05f, p[DopplerModule::Pitch] * 0.01f > 0 ? 1.0f / (p[DopplerModule::Pitch] * 0.01f) : 20.0f);
        g.setColour (kTrace.withAlpha (juce::jlimit (0.0f, 0.5f, 0.5f - h.age * 0.55f)));
        g.drawEllipse (s.x - rad, s.y - rad, rad * 2, rad * 2, 1.0f);
    }
    // listener (two ears) and source
    const auto L = toScreen (0, 0);
    g.setColour (theme::print);
    g.fillEllipse (L.x - 7, L.y - 7, 14, 14);
    g.setColour (theme::screen);
    g.fillEllipse (L.x - 3, L.y - 3, 6, 6);
    const auto S = toScreen (proc.engine.module (Doppler).telemetry (2), proc.engine.module (Doppler).telemetry (3));
    g.setColour (theme::amber);
    g.fillEllipse (S.x - 6, S.y - 6, 12, 12);
    const float ratio = proc.engine.module (Doppler).telemetry (1);
    caption (g, r, "v " + juce::String (p[DopplerModule::Speed], 1) + " m/s   closest " + juce::String (p[DopplerModule::Distance], 1) + " m   path " +
             juce::String (juce::roundToInt (DopplerModule::pathLength (traj, p[DopplerModule::Distance]))) + " m", 0);
    caption (g, r, "pitch ratio " + juce::String (ratio, 3) + "  (" + juce::String (juce::roundToInt (1200.0f * std::log2 (juce::jmax (0.01f, ratio)))) + " cents)   theory +/-: " +
             juce::String (343.0f / (343.0f - p[DopplerModule::Speed] * p[DopplerModule::Pitch] * 0.01f), 3) + " / " +
             juce::String (343.0f / (343.0f + p[DopplerModule::Speed] * p[DopplerModule::Pitch] * 0.01f), 3), 1);
}

void Visualizer::drawHelmholtz (juce::Graphics& g, juce::Rectangle<float> r, const float* p)
{
    const auto modes = HelmholtzModule::computeModes (p);
    drawFreqGrid (g, r, -48.0f, 6.0f);
    drawCurve (g, r, [&] (float hz) { return juce::Decibels::gainToDecibels (HelmholtzModule::magnitudeAt (modes, hz), -100.0f); }, -48.0f, 6.0f, kTrace);
    for (int k = 0; k < 3; ++k)
    {
        if (modes.gain[k] < 0.01f) continue;
        const float x = xForHz (modes.freq[k], r);
        g.setColour (kTrace2);
        g.drawVerticalLine ((int) x, r.getY(), r.getBottom());
        g.setFont (theme::mono (9.5f));
        g.drawText (k == 0 ? "f0" : "m" + juce::String (k + 1), (int) x + 3, (int) r.getY() + 2, 30, 11, juce::Justification::left);
    }
    // resonator sketch: neck + cavity scaled by body size
    const float s = juce::jlimit (0.4f, 1.6f, std::sqrt (p[HelmholtzModule::Size]));
    auto box = juce::Rectangle<float> (r.getRight() - 90, r.getY() + 10, 80, 90);
    const float bodyR = 26.0f * s;
    g.setColour (kTrace.withAlpha (0.8f));
    g.drawEllipse (box.getCentreX() - bodyR, box.getBottom() - 2 * bodyR, 2 * bodyR, 2 * bodyR, 1.5f);
    g.drawRect (box.getCentreX() - 5 * s, box.getBottom() - 2 * bodyR - 22 * s, 10 * s, 22 * s, 1.5f);
    caption (g, r, "f0 = " + juce::String (modes.freq[0], 1) + " Hz  (freq / size)   Q " + juce::String (modes.q[0], 1) +
             "   modes " + juce::String (juce::roundToInt (modes.freq[1])) + " / " + juce::String (juce::roundToInt (modes.freq[2])) + " Hz", 0);
    caption (g, r, "Helmholtz: f = c/2pi * sqrt(A / (V L))  -  scaling all dimensions by s gives f ~ 1/s", 1);
}

void Visualizer::drawLarsen (juce::Graphics& g, juce::Rectangle<float> r, const float* p)
{
    drawFreqGrid (g, r, -36.0f, 6.0f);
    const float gain = p[LarsenModule::Feedback] * 0.01f, fc = p[LarsenModule::Freq], q = p[LarsenModule::Resonance];
    const float dampHz = 18000.0f * std::pow (0.04f, p[LarsenModule::Damping] * 0.01f);
    auto loopDb = [&] (float hz)
    {
        const float x = hz / fc - fc / hz;
        const float bp = 1.0f / std::sqrt (1.0f + q * q * x * x);
        const float lp = 1.0f / std::sqrt (1.0f + (hz / dampHz) * (hz / dampHz));
        return juce::Decibels::gainToDecibels (gain * bp * lp, -100.0f);
    };
    // howl region: loop gain >= 0 dB
    const float y0 = juce::jmap (0.0f, -36.0f, 6.0f, r.getBottom(), r.getY());
    for (int i = 0; i < 300; ++i)
    {
        const float hz = 20.0f * std::pow (1000.0f, i / 300.0f);
        if (loopDb (hz) >= 0.0f)
        {
            g.setColour (theme::red.withAlpha (0.25f));
            g.fillRect (r.getX() + r.getWidth() * i / 300.0f, r.getY(), r.getWidth() / 300.0f + 1, r.getHeight());
        }
    }
    g.setColour (theme::red.withAlpha (0.8f));
    g.drawHorizontalLine ((int) y0, r.getX(), r.getRight());
    drawCurve (g, r, loopDb, -36.0f, 6.0f, kTrace);
    const float level = proc.engine.module (Larsen).telemetry (0), gr = proc.engine.module (Larsen).telemetry (1);
    auto bar = juce::Rectangle<float> (r.getRight() - 18, r.getY() + 10, 8, r.getHeight() - 20);
    g.setColour (theme::grid); g.fillRect (bar);
    g.setColour (theme::amber); g.fillRect (bar.withTop (bar.getBottom() - bar.getHeight() * juce::jlimit (0.0f, 1.0f, level * 2.0f)));
    caption (g, r, "loop gain " + juce::String (juce::Decibels::gainToDecibels (gain), 1) + " dB   room " + juce::String (juce::roundToInt (fc)) + " Hz  Q " + juce::String (q, 1) +
             "   loop delay " + juce::String (p[LarsenModule::Delay], 1) + " ms", 0);
    caption (g, r, "red = frequencies where |loop gain| >= 1 (self-oscillation)   AGC " + juce::String (juce::Decibels::gainToDecibels (gr), 1) + " dB", 1);
}

void Visualizer::drawInterference (juce::Graphics& g, juce::Rectangle<float> r, const float* p)
{
    auto top = r.removeFromTop (r.getHeight() * 0.45f);
    r.removeFromTop (8);
    const float theta = proc.engine.module (Interference).telemetry (0);
    const float delayMs = proc.engine.module (Interference).telemetry (1);
    const float depth = p[InterferenceModule::Depth] * 0.01f;
    const float fDisp = 500.0f;
    juce::Path a, b, s;
    for (int i = 0; i <= 200; ++i)
    {
        const float t = (float) i / 200.0f * 4.0f / fDisp;
        const float x = top.getX() + top.getWidth() * i / 200.0f;
        const float wa = std::sin (kTwoPi * fDisp * t);
        const float wb = depth * std::sin (kTwoPi * fDisp * (t - delayMs * 0.001f) + theta);
        const float ws = (wa + wb) / (1.0f + depth);
        auto yy = [&] (float v) { return top.getCentreY() - v * top.getHeight() * 0.42f; };
        if (i == 0) { a.startNewSubPath (x, yy (wa)); b.startNewSubPath (x, yy (wb)); s.startNewSubPath (x, yy (ws)); }
        else { a.lineTo (x, yy (wa)); b.lineTo (x, yy (wb)); s.lineTo (x, yy (ws)); }
    }
    g.setColour (kGhost); g.strokePath (a, juce::PathStrokeType (1.0f));
    g.setColour (kTrace2); g.strokePath (b, juce::PathStrokeType (1.0f));
    g.setColour (kTrace); g.strokePath (s, juce::PathStrokeType (2.0f));
    drawFreqGrid (g, r, -30.0f, 3.0f);
    drawCurve (g, r, [&] (float hz) { return juce::Decibels::gainToDecibels (InterferenceModule::combMagnitude (hz, delayMs, juce::radiansToDegrees (theta), depth), -100.0f); }, -30.0f, 3.0f, kTrace);
    caption (g, r, "phase " + juce::String (juce::roundToInt (juce::radiansToDegrees (theta))) + " deg   path delay " + juce::String (delayMs, 2) + " ms   offset " + juce::String (p[InterferenceModule::Offset], 2) + " Hz", 0);
    caption (g, r, "top: wave 1, wave 2, sum at 500 Hz   bottom: resulting comb response |1 + d e^-j(wt+phi)|", 1);
}

void Visualizer::drawDispersion (juce::Graphics& g, juce::Rectangle<float> r, const float* p)
{
    const float sr = (float) proc.engine.getSampleRate();
    float maxMs = 1.0f;
    for (int i = 0; i <= 100; ++i) maxMs = juce::jmax (maxMs, DispersionModule::groupDelayMs (p, 20.0f * std::pow (1000.0f, i / 100.0f), sr));
    maxMs = std::ceil (maxMs);
    g.setFont (theme::mono (9.0f));
    for (float hz : { 100.0f, 1000.0f, 10000.0f }) { g.setColour (theme::grid.brighter (0.25f)); g.drawVerticalLine ((int) xForHz (hz, r), r.getY(), r.getBottom()); }
    // arrival map: each frequency arrives at its group delay -> the chirp
    for (int i = 0; i <= 60; ++i)
    {
        const float hz = 20.0f * std::pow (1000.0f, i / 60.0f);
        const float ms = DispersionModule::groupDelayMs (p, hz, sr);
        const float x = r.getX() + r.getWidth() * ms / maxMs;
        const float y = r.getBottom() - r.getHeight() * i / 60.0f;
        g.setColour (kTrace.withAlpha (0.85f));
        g.fillEllipse (x - 2.5f, y - 2.5f, 5, 5);
    }
    g.setColour (kText.withAlpha (0.7f));
    g.drawText ("0 ms", (int) r.getX(), (int) r.getBottom() + 1, 40, 11, juce::Justification::left);
    g.drawText (juce::String (juce::roundToInt (maxMs)) + " ms", (int) r.getRight() - 50, (int) r.getBottom() + 1, 50, 11, juce::Justification::right);
    g.drawText ("20k", (int) r.getX() - 2, (int) r.getY(), 30, 11, juce::Justification::left);
    g.drawText ("20 Hz", (int) r.getX() + 2, (int) r.getBottom() - 12, 40, 11, juce::Justification::left);
    caption (g, r, "arrival time (x) of each frequency (y): group delay of the dispersive all-pass medium", 0);
    caption (g, r, juce::String (p[DispersionModule::Direction] < 0 ? "lows delayed (falling chirp)" : "highs delayed (rising chirp)") +
             "   recirculation " + juce::String (juce::roundToInt (p[DispersionModule::Time])) + " ms x " + juce::String (juce::roundToInt (p[DispersionModule::Resonance] * 0.8f)) + " %", 1);
}

void Visualizer::drawDiffraction (juce::Graphics& g, juce::Rectangle<float> r, const float* p)
{
    const auto geo = DiffractionModule::computeGeometry (p);
    const float wallX = r.getX() + r.getWidth() * 0.38f;
    const float scale = r.getHeight() / juce::jmax (2.0f, p[DiffractionModule::Obstacle] * 1.6f + p[DiffractionModule::Aperture]);
    const float apPx = juce::jmax (3.0f, p[DiffractionModule::Aperture] * scale);
    const float cy = r.getCentreY();
    // incident plane waves
    g.setColour (kGhost);
    for (float x = r.getX() + 8; x < wallX - 4; x += 16) g.drawVerticalLine ((int) x, r.getY() + 10, r.getBottom() - 10);
    // wall with aperture (obstacle size sets wall extent drawn solid)
    g.setColour (theme::print.withAlpha (0.8f));
    g.fillRect (wallX - 3, r.getY(), 6.0f, cy - apPx * 0.5f - r.getY());
    g.fillRect (wallX - 3, cy + apPx * 0.5f, 6.0f, r.getBottom() - cy - apPx * 0.5f);
    // transmitted wavefronts: angular spread sin(theta) = lambda / aperture
    const float hzs[3] = { 250.0f, 1000.0f, 4000.0f };
    for (int k = 0; k < 3; ++k)
    {
        const float lambda = kSpeedOfSound / hzs[k];
        const float spread = std::asin (juce::jmin (1.0f, lambda / juce::jmax (0.01f, p[DiffractionModule::Aperture])));
        const float step = juce::jlimit (6.0f, 40.0f, lambda * scale);
        g.setColour (kTrace.withAlpha (0.25f + 0.25f * k));
        for (float rad = step; rad < r.getRight() - wallX; rad += step)
        {
            juce::Path arc;
            arc.addCentredArc (wallX, cy, rad, rad, 0, juce::MathConstants<float>::halfPi - spread, juce::MathConstants<float>::halfPi + spread, true);
            g.strokePath (arc, juce::PathStrokeType (1.0f));
        }
    }
    caption (g, r, "shadow above " + juce::String (juce::roundToInt (geo.shadowHz)) + " Hz   aperture passes above " + juce::String (juce::roundToInt (geo.apertureHz)) +
             " Hz   edge waves +" + juce::String (geo.edgeDelayMs[0], 2) + " / +" + juce::String (geo.edgeDelayMs[1], 2) + " ms", 0);
    caption (g, r, "wavefront spread at 250 Hz / 1 kHz / 4 kHz: sin(theta) = lambda / aperture", 1);
}

void Visualizer::drawRefraction (juce::Graphics& g, juce::Rectangle<float> r, const float* p)
{
    const float curvature = proc.engine.module (Refraction).telemetry (0);
    const float extra = proc.engine.module (Refraction).telemetry (2);
    // temperature profile background
    juce::ColourGradient grad (kTrace.withAlpha (curvature > 0 ? 0.18f : 0.03f), r.getX(), r.getY(),
                               kTrace.withAlpha (curvature > 0 ? 0.03f : 0.18f), r.getX(), r.getBottom(), false);
    g.setGradientFill (grad); g.fillRect (r);
    const float ground = r.getBottom() - 10;
    g.setColour (kTrace2); g.drawHorizontalLine ((int) ground, r.getX(), r.getRight());
    const juce::Point<float> src (r.getX() + 30, ground - r.getHeight() * 0.35f), lis (r.getRight() - 30, ground - r.getHeight() * 0.35f);
    // direct ray
    const float shadow = curvature < 0 ? juce::jlimit (0.2f, 1.0f, 1.0f + curvature) : 1.0f;
    g.setColour (kTrace.withAlpha (0.9f * shadow));
    g.drawLine ({ src, lis }, 1.8f);
    // refracted rays: bent by the gradient (downward for inversion, upward for lapse)
    for (int k = 1; k <= 3; ++k)
    {
        juce::Path ray;
        const float bend = curvature * r.getHeight() * 0.9f * (float) k / 3.0f;
        ray.startNewSubPath (src);
        ray.quadraticTo ((src.x + lis.x) * 0.5f, src.y - bend * 2.0f, lis.x, lis.y);
        g.setColour (kTrace2.withAlpha (0.8f / k));
        g.strokePath (ray, juce::PathStrokeType (1.3f));
    }
    g.setColour (theme::print);
    g.fillEllipse (src.x - 5, src.y - 5, 10, 10);
    g.fillEllipse (lis.x - 5, lis.y - 5, 10, 10);
    const float c = RefractionModule::speedOfSound (20.0f, p[RefractionModule::Density]);
    caption (g, r, "c = " + juce::String (c, 1) + " m/s (20 degC, density " + juce::String (p[RefractionModule::Density], 2) + "x)   curvature " +
             juce::String (curvature, 2) + "   refracted ray +" + juce::String (extra, 2) + " ms", 0);
    caption (g, r, curvature >= 0 ? "temperature inversion: rays bend down, second arrival reinforces" : "lapse gradient: rays bend up, listener in shadow zone (HF loss)", 1);
}

void Visualizer::drawBeating (juce::Graphics& g, juce::Rectangle<float> r, const float* p)
{
    const float seconds = juce::jlimit (0.5f, 8.0f, 6.0f / juce::jmax (0.1f, p[BeatingModule::Diff]));
    juce::Path upper, fill;
    const float cy = r.getCentreY(), amp = r.getHeight() * 0.45f;
    for (int i = 0; i <= 400; ++i)
    {
        const float x = r.getX() + r.getWidth() * i / 400.0f;
        const float e = BeatingModule::beatEnvelope (p, seconds * i / 400.0f);
        if (i == 0) upper.startNewSubPath (x, cy - e * amp); else upper.lineTo (x, cy - e * amp);
        // carrier inside the envelope
        const float c = std::sin (kTwoPi * 60.0f * (float) i / 400.0f);
        g.setColour (kGhost);
        g.drawLine (x, cy, x, cy - e * c * amp, 1.0f);
    }
    auto lower = upper;
    lower.applyTransform (juce::AffineTransform::verticalFlip (cy * 2.0f));
    g.setColour (kTrace);
    g.strokePath (upper, juce::PathStrokeType (1.8f));
    g.strokePath (lower, juce::PathStrokeType (1.8f));
    caption (g, r, "beat frequency " + juce::String (proc.engine.module (Beating).telemetry (1), 2) + " Hz (drifting)   second layer x" +
             juce::String (p[BeatingModule::Ratio], 2) + "   binaural offset " + juce::String (p[BeatingModule::Stereo], 2) + " Hz", 0);
    caption (g, r, "envelope of |1 + d e^(j 2pi df t) + d/2 e^(j 2pi r df t)| over " + juce::String (seconds, 1) + " s", 1);
}

void Visualizer::drawAbsorption (juce::Graphics& g, juce::Rectangle<float> r, const float* p)
{
    const float sr = (float) proc.engine.getSampleRate();
    Biquad f[AbsorptionModule::kFilters];
    AbsorptionModule::designFilters (p, sr, f);
    float alpha[AbsorptionModule::kBands];
    AbsorptionModule::absorptionCoefficients (p, alpha);
    drawFreqGrid (g, r, -36.0f, 6.0f);
    for (int b = 0; b < AbsorptionModule::kBands; ++b)
    {
        const float x = xForHz (AbsorptionModule::bandCentres()[b], r);
        const float h = r.getHeight() * alpha[b];
        g.setColour (kTrace2.withAlpha (0.35f));
        g.fillRect (x - 9, r.getBottom() - h, 18.0f, h);
        g.setColour (kText);
        g.setFont (theme::mono (9.0f));
        g.drawText (juce::String (alpha[b], 2), (int) x - 16, (int) (r.getBottom() - h) - 12, 32, 11, juce::Justification::centred);
    }
    drawCurve (g, r, [&] (float hz) { float m = 1; for (auto& b : f) m *= b.magnitudeAt (hz, sr); return juce::Decibels::gainToDecibels (m, -100.0f); }, -36.0f, 6.0f, kTrace);
    const juce::StringArray mats { "Concrete", "Wood Panel", "Carpet", "Heavy Curtain", "Glass", "Acoustic Foam", "Mineral Wool", "Brick" };
    caption (g, r, mats[(int) p[AbsorptionModule::Material]] + "  " + juce::String (juce::roundToInt (p[AbsorptionModule::Thickness])) + " mm  " +
             juce::String (juce::roundToInt (p[AbsorptionModule::Density])) + " kg/m3   bars: absorption coefficient alpha per octave", 0);
    caption (g, r, "curve: resulting energy loss (reflections L/M/H " + juce::String (p[0] * 0.04f, 1) + " / " + juce::String (p[1] * 0.04f, 1) + " / " + juce::String (p[2] * 0.04f, 1) + ") + air damping", 1);
}

void Visualizer::drawDiffusion (juce::Graphics& g, juce::Rectangle<float> r, const float* p)
{
    // Schroeder-style diffuser profile (well depths of a quadratic-residue sequence), scaled by Scatter
    auto profile = r.removeFromLeft (70);
    const float sc = p[DiffusionModule::Scatter] * 0.01f;
    for (int n = 0; n < 14; ++n)
    {
        const float depth = (float) ((n * n) % 7) / 6.0f * sc;
        const float y = profile.getY() + profile.getHeight() * n / 14.0f;
        g.setColour (kTrace2.withAlpha (0.8f));
        g.fillRect (profile.getX() + 6, y + 1, 10 + depth * 40.0f, profile.getHeight() / 14.0f - 2);
    }
    r.removeFromLeft (10);
    const float tMax = juce::jmax (10.0f, p[DiffusionModule::Time] * 1.15f);
    g.setColour (theme::grid.brighter (0.3f));
    g.drawHorizontalLine ((int) r.getCentreY(), r.getX(), r.getRight());
    for (int ch = 0; ch < 2; ++ch)
        for (int i = 0; i < DiffusionModule::kTaps; ++i)
        {
            float t, gain; DiffusionModule::tap (p, ch, i, t, gain);
            const float x = r.getX() + r.getWidth() * t / tMax;
            const float h = std::abs (gain) * r.getHeight() * 0.45f * (ch == 0 ? -1.0f : 1.0f);
            g.setColour (gain > 0 ? kTrace : kTrace2);
            g.drawLine (x, r.getCentreY(), x, r.getCentreY() + h, 2.0f);
            g.fillEllipse (x - 3, r.getCentreY() + h - 3, 6, 6);
        }
    g.setColour (kText.withAlpha (0.7f));
    g.setFont (theme::mono (9.0f));
    g.drawText ("L", (int) r.getX(), (int) r.getY(), 20, 12, juce::Justification::left);
    g.drawText ("R", (int) r.getX(), (int) r.getBottom() - 12, 20, 12, juce::Justification::left);
    g.drawText (juce::String (juce::roundToInt (tMax)) + " ms", (int) r.getRight() - 50, (int) r.getCentreY() + 2, 50, 11, juce::Justification::right);
    caption (g, r, "scattered early reflections per ear (polarity, level) + " + juce::String (1 + (int) (p[DiffusionModule::Density] * 0.06f)) +
             " all-pass diffusers, g = " + juce::String (p[DiffusionModule::Diffusion] * 0.0072f, 2), 0);
    caption (g, r, "energy " + juce::String (juce::Decibels::gainToDecibels (proc.engine.module (Diffusion).telemetry (0), -100.0f), 1) + " dBFS   width " +
             juce::String (juce::roundToInt (p[DiffusionModule::Width])) + " %", 1);
}

void Visualizer::drawShockwave (juce::Graphics& g, juce::Rectangle<float> r, const float* p)
{
    auto left = r.removeFromLeft (juce::jmin (r.getHeight(), r.getWidth() * 0.42f)).reduced (6);
    r.removeFromLeft (14);
    g.setColour (theme::grid.brighter (0.3f));
    g.drawHorizontalLine ((int) left.getCentreY(), left.getX(), left.getRight());
    g.drawVerticalLine ((int) left.getCentreX(), left.getY(), left.getBottom());
    juce::Path tf;
    for (int i = 0; i <= 200; ++i)
    {
        const float x = -1.5f + 3.0f * i / 200.0f;
        const float y = ShockwaveModule::shape (p, x);
        const auto pt = juce::Point<float> (left.getX() + left.getWidth() * i / 200.0f, left.getCentreY() - juce::jlimit (-1.5f, 1.5f, y) / 1.5f * left.getHeight() * 0.5f);
        if (i == 0) tf.startNewSubPath (pt); else tf.lineTo (pt);
    }
    g.setColour (kTrace); g.strokePath (tf, juce::PathStrokeType (1.8f));
    float cyc[256];
    ShockwaveModule::renderCycle (p, cyc, 256);
    juce::Path ref, wave;
    for (int i = 0; i < 256; ++i)
    {
        const float x = r.getX() + r.getWidth() * i / 255.0f;
        const float s = std::sin (kTwoPi * i / 256.0f);
        if (i == 0) { ref.startNewSubPath (x, r.getCentreY() - s * r.getHeight() * 0.4f); wave.startNewSubPath (x, r.getCentreY() - cyc[i] * r.getHeight() * 0.4f); }
        else { ref.lineTo (x, r.getCentreY() - s * r.getHeight() * 0.4f); wave.lineTo (x, r.getCentreY() - juce::jlimit (-1.2f, 1.2f, cyc[i]) * r.getHeight() * 0.4f); }
    }
    g.setColour (kGhost); g.strokePath (ref, juce::PathStrokeType (1.0f));
    g.setColour (kTrace); g.strokePath (wave, juce::PathStrokeType (2.0f));
    const int q = (int) p[ShockwaveModule::Quality];
    caption (g, r, "left: transfer curve   right: steepened cycle (Burgers: y = sin(phi + beta y)) vs. sine", 0);
    caption (g, r, "GR " + juce::String (proc.engine.module (Shockwave).telemetry (0), 1) + " dB   transient x" + juce::String (proc.engine.module (Shockwave).telemetry (1), 2) +
             "   oversampling " + juce::String (1 << q) + "x (latency " + juce::String (Oversampler::latencyFor (1 << q) + ShockwaveModule::kSteepeningSamples) + " smp)", 1);
}

void Visualizer::drawCavitation (juce::Graphics& g, juce::Rectangle<float> r, const float* p)
{
    auto field = r.removeFromTop (r.getHeight() * 0.55f);
    for (auto& b : bubbles)
    {
        const float grow = juce::jmin (1.0f, b.age / 0.15f);
        const float x = field.getX() + b.x * field.getWidth(), y = field.getY() + b.y * field.getHeight();
        if (b.age < 0.15f)
        {
            const float rad = b.r * grow;
            g.setColour (kTrace.withAlpha (0.7f));
            g.drawEllipse (x - rad, y - rad, rad * 2, rad * 2, 1.2f);
        }
        else
        {
            const float ring = b.r + (b.age - 0.15f) * 160.0f;   // collapse shock ring
            g.setColour (kTrace.withAlpha (juce::jlimit (0.0f, 0.8f, b.amp * (0.6f - b.age))));
            g.drawEllipse (x - ring, y - ring, ring * 2, ring * 2, 1.0f);
            g.fillEllipse (x - 1.5f, y - 1.5f, 3, 3);
        }
    }
    proc.engine.copyScope (scope.data(), (int) scope.size());
    const float thr = juce::Decibels::decibelsToGain (p[CavitationModule::Threshold]);
    r.removeFromTop (6);
    const float yThr = r.getCentreY() + thr * r.getHeight() * 0.5f;
    g.setColour (theme::red.withAlpha (0.6f));
    g.drawHorizontalLine ((int) yThr, r.getX(), r.getRight());
    juce::Path w;
    for (int i = 0; i < (int) scope.size(); i += 2)
    {
        const float x = r.getX() + r.getWidth() * i / (float) scope.size();
        const float y = r.getCentreY() - juce::jlimit (-1.0f, 1.0f, scope[(size_t) i]) * r.getHeight() * 0.5f;
        if (i == 0) w.startNewSubPath (x, y); else w.lineTo (x, y);
    }
    g.setColour (kTrace); g.strokePath (w, juce::PathStrokeType (1.2f));
    const float f = proc.engine.module (Cavitation).telemetry (1);
    caption (g, r, "bubbles alive " + juce::String ((int) proc.engine.module (Cavitation).telemetry (0)) + "   last Minnaert f " + juce::String (juce::roundToInt (f)) + " Hz (R = " +
             juce::String (CavitationModule::minnaertRadiusMm (f), 2) + " mm)", 0);
    caption (g, r, "red line: rarefaction threshold " + juce::String (p[CavitationModule::Threshold], 1) + " dBFS - output scope below", 1);
}
