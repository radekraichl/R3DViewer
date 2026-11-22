#pragma once

#include "raylib.h"

struct ToolbarUpdate
{
    bool pointerOverToolbar = false;
    bool floorChanged = false;
    bool resetViewRequested = false;
    bool openModelRequested = false;
    bool previousModelRequested = false;
    bool nextModelRequested = false;
    bool modelColorChanged = false;
    bool floorColorChanged = false;
};

class ViewerToolbar
{
public:
    ToolbarUpdate Update(Color& modelColor, Color& floorColor);
    void SetShowFloor(bool showFloor);
    void SetFloorControlEnabled(bool enabled);
    void SetModelNavigationState(bool hasPreviousModel, bool hasNextModel);
    void Draw(const Color& modelColor, const Color& floorColor) const;
    bool ShouldDrawFloor() const;

private:
    enum class ActivePalette
    {
        None,
        Model,
        Floor
    };

    Rectangle GetBounds() const;
    Rectangle GetPreviousModelButtonBounds() const;
    Rectangle GetNextModelButtonBounds() const;
    Rectangle GetOpenButtonBounds() const;
    Rectangle GetModelColorButtonBounds() const;
    Rectangle GetFloorColorButtonBounds() const;
    Rectangle GetFloorControlBounds() const;
    Rectangle GetFloorSwitchBounds() const;
    Rectangle GetResetButtonBounds() const;
    Rectangle GetPaletteBounds(
        const Rectangle& buttonBounds,
        bool includeFloorControl = false) const;
    Rectangle GetPaletteGridBounds(const Rectangle& paletteBounds) const;

    bool showFloor_ = true;
    bool floorControlEnabled_ = true;
    bool hasPreviousModel_ = false;
    bool hasNextModel_ = false;
    ActivePalette activePalette_ = ActivePalette::None;
};
