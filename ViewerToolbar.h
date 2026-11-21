#pragma once

#include "raylib.h"

struct ToolbarUpdate
{
    bool pointerOverToolbar = false;
    bool floorChanged = false;
    bool resetViewRequested = false;
};

class ViewerToolbar
{
public:
    ToolbarUpdate Update();
    void SetShowFloor(bool showFloor);
    void Draw() const;
    bool ShouldDrawFloor() const;

private:
    Rectangle GetBounds() const;
    Rectangle GetFloorControlBounds() const;
    Rectangle GetFloorSwitchBounds() const;
    Rectangle GetResetButtonBounds() const;

    bool showFloor_ = true;
};
