#pragma once

#include "raylib.h"

struct ToolbarUpdate
{
    bool pointerOverToolbar = false;
    bool floorChanged = false;
    bool resetViewRequested = false;
    bool openStlRequested = false;
    bool modelColorChanged = false;
};

class ViewerToolbar
{
public:
    ToolbarUpdate Update(Color& modelColor);
    void SetShowFloor(bool showFloor);
    void Draw() const;
    bool ShouldDrawFloor() const;

private:
    Rectangle GetBounds() const;
    Rectangle GetOpenButtonBounds() const;
    Rectangle GetFloorControlBounds() const;
    Rectangle GetFloorSwitchBounds() const;
    Rectangle GetResetButtonBounds() const;
    Rectangle GetColorButtonBounds() const;
    Rectangle GetColorPaletteBounds() const;
    Rectangle GetColorGridBounds() const;

    bool showFloor_ = true;
    bool colorPaletteOpen_ = false;
};
