// PHYSIKA - ModuleRack.h : left panel. One tile per module, shown in processing order and grouped
// by lane (PRE -> A..D -> POST). Drag a tile onto another tile to move it into that lane at that
// position; click the lane badge to cycle lanes. All changes go through parameters (automatable,
// undoable, saved in presets).
#pragma once

#include "Widgets.h"

class ModuleRack : public juce::Component, public juce::DragAndDropTarget
{
public:
    ModuleRack (PhysikaProcessor& p);
    ~ModuleRack() override;
    std::function<void (int)> onSelect;
    void setSelected (int m);
    int  getSelected() const noexcept { return selected; }
    void refresh();                 // timer: activity LEDs + re-layout on routing changes
    void paint (juce::Graphics&) override;
    void resized() override;

    bool isInterestedInDragSource (const SourceDetails&) override { return true; }
    void itemDragMove (const SourceDetails&) override;
    void itemDragExit (const SourceDetails&) override { dropMarkerY = -1; repaint(); }
    void itemDropped (const SourceDetails&) override;

    /** Moves module m into lane at position (index inside that lane's chain). Public for tests. */
    static void moveModule (PhysikaProcessor& p, int module, int lane, int position);

private:
    class Tile;
    void computeOrder();
    int dropTargetAt (int y, int& lane, int& position) const;
    PhysikaProcessor& proc;
    juce::OwnedArray<Tile> tiles;
    std::array<int, physika::kNumModules> order {};
    std::array<int, physika::kNumModules> laneCache {}, orderCache {};
    int selected = 0, dropMarkerY = -1;
};
