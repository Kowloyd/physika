#include "ModuleRack.h"

using namespace physika;

static float paramValue (PhysikaProcessor& p, int idx)
{
    return p.parameter (idx)->convertFrom0to1 (p.parameter (idx)->getValue());
}

static void setParam (PhysikaProcessor& p, int idx, float plain)
{
    auto* prm = p.parameter (idx);
    prm->beginChangeGesture();
    prm->setValueNotifyingHost (prm->convertTo0to1 (plain));
    prm->endChangeGesture();
}

//==============================================================================
class ModuleRack::Tile : public juce::Component
{
public:
    Tile (ModuleRack& o, int m) : owner (o), module (m),
        onSwitch (o.proc, ParamRegistry::get().module (m).enabledParam, {}, false)
    {
        addAndMakeVisible (onSwitch);
        onSwitch.setTooltip ("Module on / off");
        getProperties().set ("paramIndex", ParamRegistry::get().module (m).orderParam); // drag & drop sets the processing order
        setRepaintsOnMouseActivity (true);
    }

    void resized() override { onSwitch.setBounds (getWidth() - 30, (getHeight() - 26) / 2, 24, 26); }

    juce::Rectangle<int> badgeArea() const { return { getWidth() - 74, (getHeight() - 18) / 2, 38, 18 }; }

    void paint (juce::Graphics& g) override
    {
        using namespace theme;
        const auto& mi = ParamRegistry::get().module (module);
        auto r = getLocalBounds().toFloat().reduced (1.0f, 1.5f);
        const bool sel = owner.selected == module;
        const bool on = onSwitch.getToggleState();
        g.setColour (sel ? juce::Colour (0xff221a12) : (isMouseOver() ? juce::Colour (0xff1b1c1f) : juce::Colour (0xff141517)));
        g.fillRoundedRectangle (r, 3.0f);
        g.setColour (sel ? copper : panelEdge);
        g.drawRoundedRectangle (r, 3.0f, sel ? 1.4f : 1.0f);

        // activity LED: brightness follows the module's output level
        const float act = owner.proc.engine.module (module).activity();
        drawLed (g, { r.getX() + 13, r.getCentreY() }, 4.0f, on ? amber : red, on ? juce::jlimit (0.15f, 1.0f, 0.15f + act * 4.0f) : 0.0f);

        g.setColour (on ? print : printDim);
        g.setFont (font (11.5f, true));
        g.drawFittedText (mi.shortName, juce::Rectangle<float> (r.getX() + 26, r.getY() + 3, r.getWidth() - 104, 18).toNearestInt(), juce::Justification::centredLeft, 1, 0.8f);
        g.setColour (printDim);
        g.setFont (font (9.5f));
        g.drawText (juce::String (module + 1).paddedLeft ('0', 2) + (on ? "  ACTIVE" : "  BYPASSED"),
                    juce::Rectangle<float> (r.getX() + 26, r.getY() + 21, r.getWidth() - 100, 14), juce::Justification::centredLeft);

        const int lane = (int) paramValue (owner.proc, mi.laneParam);
        auto b = badgeArea().toFloat();
        g.setColour (laneColour (lane).withAlpha (0.18f));
        g.fillRoundedRectangle (b, 3.0f);
        g.setColour (laneColour (lane));
        g.drawRoundedRectangle (b, 3.0f, 1.0f);
        g.setFont (font (10.0f, true));
        g.drawText (ParamRegistry::get().laneNames()[(size_t) lane], b, juce::Justification::centred);
    }

    void mouseDown (const juce::MouseEvent& e) override
    {
        dragging = false;
        if (badgeArea().contains (e.getPosition()))
        {
            const auto& mi = ParamRegistry::get().module (module);
            const int lane = ((int) paramValue (owner.proc, mi.laneParam) + 1) % kNumLanes;
            ModuleRack::moveModule (owner.proc, module, lane, 99);
            return;
        }
        if (owner.onSelect) owner.onSelect (module);
    }

    void mouseDrag (const juce::MouseEvent& e) override
    {
        if (! dragging && e.getDistanceFromDragStart() > 6)
            if (auto* dnd = juce::DragAndDropContainer::findParentDragContainerFor (this))
            {
                dragging = true;
                dnd->startDragging (juce::var (module), this);
            }
    }

    ModuleRack& owner;
    const int module;
    Switch onSwitch;
    bool dragging = false;
};

//==============================================================================
ModuleRack::ModuleRack (PhysikaProcessor& p) : proc (p)
{
    for (int m = 0; m < kNumModules; ++m) addAndMakeVisible (tiles.add (new Tile (*this, m)));
    laneCache.fill (-1);
    computeOrder();
}

ModuleRack::~ModuleRack() = default;

void ModuleRack::setSelected (int m) { selected = m; for (auto* t : tiles) t->repaint(); }

void ModuleRack::computeOrder()
{
    const auto& reg = ParamRegistry::get();
    for (int m = 0; m < kNumModules; ++m) order[(size_t) m] = m;
    std::stable_sort (order.begin(), order.end(), [&] (int a, int b)
    {
        const int la = (int) paramValue (proc, reg.module (a).laneParam), lb = (int) paramValue (proc, reg.module (b).laneParam);
        if (la != lb) return la < lb;
        const int oa = (int) paramValue (proc, reg.module (a).orderParam), ob = (int) paramValue (proc, reg.module (b).orderParam);
        return oa != ob ? oa < ob : a < b;
    });
}

void ModuleRack::refresh()
{
    const auto& reg = ParamRegistry::get();
    bool changed = false;
    for (int m = 0; m < kNumModules; ++m)
    {
        const int l = (int) paramValue (proc, reg.module (m).laneParam), o = (int) paramValue (proc, reg.module (m).orderParam);
        if (l != laneCache[(size_t) m] || o != orderCache[(size_t) m]) { laneCache[(size_t) m] = l; orderCache[(size_t) m] = o; changed = true; }
    }
    if (changed) { computeOrder(); resized(); repaint(); }
    for (auto* t : tiles) t->repaint();
}

void ModuleRack::resized()
{
    auto r = getLocalBounds().reduced (10, 0);
    r.removeFromTop (30);
    r.removeFromBottom (12);
    const int laneGap = 6;
    int lanesUsed = 0, prevLane = -1;
    for (int i = 0; i < kNumModules; ++i) { const int l = laneCache[(size_t) order[(size_t) i]]; if (l != prevLane) { ++lanesUsed; prevLane = l; } }
    const int h = (r.getHeight() - laneGap * (lanesUsed - 1)) / kNumModules;
    int y = r.getY(); prevLane = -1;
    for (int i = 0; i < kNumModules; ++i)
    {
        const int m = order[(size_t) i];
        const int l = laneCache[(size_t) m];
        if (prevLane >= 0 && l != prevLane) y += laneGap;
        prevLane = l;
        tiles[m]->setBounds (r.getX(), y, r.getWidth(), h);
        y += h;
    }
}

void ModuleRack::paint (juce::Graphics& g)
{
    theme::drawPanel (g, getLocalBounds().toFloat(), "MODULES  /  SIGNAL FLOW", false);
    // lane rails on the left edge
    for (int i = 0; i < kNumModules; ++i)
    {
        auto* t = tiles[order[(size_t) i]];
        g.setColour (theme::laneColour (laneCache[(size_t) order[(size_t) i]]));
        g.fillRect (4, t->getY() + 3, 3, t->getHeight() - 6);
    }
    if (dropMarkerY >= 0)
    {
        g.setColour (theme::amber);
        g.fillRect (10, dropMarkerY - 1, getWidth() - 20, 3);
    }
}

int ModuleRack::dropTargetAt (int y, int& lane, int& position) const
{
    // find the tile under y; drop before it (upper half) or after it (lower half)
    for (int i = 0; i < kNumModules; ++i)
    {
        auto* t = tiles[order[(size_t) i]];
        if (y < t->getBottom() || i == kNumModules - 1)
        {
            const int m = order[(size_t) i];
            lane = laneCache[(size_t) m];
            int pos = 0;
            for (int j = 0; j < i; ++j) if (laneCache[(size_t) order[(size_t) j]] == lane) ++pos;
            const bool after = y > t->getBounds().getCentreY();
            position = pos + (after ? 1 : 0);
            return after ? t->getBottom() : t->getY();
        }
    }
    lane = LanePost; position = 99;
    return getHeight() - 10;
}

void ModuleRack::itemDragMove (const SourceDetails& d)
{
    int lane, pos;
    dropMarkerY = dropTargetAt (d.localPosition.y, lane, pos);
    repaint();
}

void ModuleRack::itemDropped (const SourceDetails& d)
{
    int lane, pos;
    dropTargetAt (d.localPosition.y, lane, pos);
    dropMarkerY = -1;
    const int m = (int) d.description;
    if (m >= 0 && m < kNumModules) moveModule (proc, m, lane, pos);
    repaint();
}

void ModuleRack::moveModule (PhysikaProcessor& p, int module, int lane, int position)
{
    const auto& reg = ParamRegistry::get();
    p.undoManager.beginNewTransaction ("Move module");
    const int oldLane = (int) paramValue (p, reg.module (module).laneParam);
    // current chain of the target lane, without the moved module
    std::vector<int> chain;
    for (int m = 0; m < kNumModules; ++m)
        if (m != module && (int) paramValue (p, reg.module (m).laneParam) == lane) chain.push_back (m);
    std::stable_sort (chain.begin(), chain.end(), [&] (int a, int b)
                      { return paramValue (p, reg.module (a).orderParam) < paramValue (p, reg.module (b).orderParam); });
    if (oldLane == lane)
    {
        // positions were computed with the module still in the chain
        int cur = 0;
        std::vector<int> full;
        for (int m = 0; m < kNumModules; ++m) if ((int) paramValue (p, reg.module (m).laneParam) == lane) full.push_back (m);
        std::stable_sort (full.begin(), full.end(), [&] (int a, int b) { return paramValue (p, reg.module (a).orderParam) < paramValue (p, reg.module (b).orderParam); });
        for (size_t i = 0; i < full.size(); ++i) if (full[i] == module) cur = (int) i;
        if (position > cur) --position;
    }
    position = juce::jlimit (0, (int) chain.size(), position);
    chain.insert (chain.begin() + position, module);
    setParam (p, reg.module (module).laneParam, (float) lane);
    for (size_t i = 0; i < chain.size(); ++i) setParam (p, reg.module (chain[i]).orderParam, (float) i);
    // compact the lane it left
    if (oldLane != lane)
    {
        std::vector<int> rest;
        for (int m = 0; m < kNumModules; ++m) if (m != module && (int) paramValue (p, reg.module (m).laneParam) == oldLane) rest.push_back (m);
        std::stable_sort (rest.begin(), rest.end(), [&] (int a, int b) { return paramValue (p, reg.module (a).orderParam) < paramValue (p, reg.module (b).orderParam); });
        for (size_t i = 0; i < rest.size(); ++i) setParam (p, reg.module (rest[i]).orderParam, (float) i);
    }
    p.undoManager.beginNewTransaction();
}
